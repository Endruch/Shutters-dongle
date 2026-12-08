from __future__ import annotations

import asyncio
from dataclasses import dataclass
import hashlib
import hmac
import json
import secrets
from typing import Any

import aiohttp

from .secure import SecureChannel, SecureChannelError

KDF_ROUNDS = 50000
TIMEOUT = aiohttp.ClientTimeout(total=10)
UPLOAD_TIMEOUT = aiohttp.ClientTimeout(total=180)


class DongleError(Exception):
    pass


class DongleConnectionError(DongleError):
    pass


class DongleRateLimited(DongleConnectionError):
    pass


class DongleAuthError(DongleError):
    pass


class DongleTooOld(DongleError):
    pass


class DongleSessionRejected(DongleError):
    pass


@dataclass(frozen=True)
class DongleInfo:
    mac: str
    name: str
    fw: str
    model: str
    pw_set: bool
    board: str = "esp32"
    proto: int = 1


@dataclass(frozen=True)
class Channel:
    ch: int
    name: str
    proto: int
    state: int
    remote_id: str | None = None
    code: int | None = None
    enabled: bool = True
    pos_en: bool = False
    pos_ready: bool = False


@dataclass(frozen=True)
class DongleState:
    radio_ok: bool
    channels: dict[int, Channel]
    rssi: int | None = None
    ip: str | None = None
    ap: bool | None = None
    web: bool | None = None


class DongleClient:
    def __init__(self, session: aiohttp.ClientSession, host: str, password: str) -> None:
        self._session = session
        self._base = f"http://{host}"
        self._password = password
        self._token: str | None = None
        self._channel: SecureChannel | None = None
        self._key: bytes | None = None
        self._proto = 1
        self._auth_lock = asyncio.Lock()

    async def _send_raw(
        self,
        method: str,
        path: str,
        data: dict[str, Any] | bytes | None = None,
        headers: dict[str, str] | None = None,
        timeout: aiohttp.ClientTimeout = TIMEOUT,
    ) -> tuple[int, bytes, str | None]:
        try:
            async with self._session.request(
                method,
                self._base + path,
                data=data,
                headers=headers,
                timeout=timeout,
                allow_redirects=False,
            ) as resp:
                return resp.status, await resp.read(), resp.headers.get("X-Sig")
        except (aiohttp.ClientError, asyncio.TimeoutError) as err:
            raise DongleConnectionError(str(err) or type(err).__name__) from err

    async def _send(
        self,
        method: str,
        path: str,
        data: dict[str, Any] | bytes | None = None,
        headers: dict[str, str] | None = None,
        timeout: aiohttp.ClientTimeout = TIMEOUT,
    ) -> tuple[int, str]:
        status, body, _ = await self._send_raw(method, path, data, headers, timeout)
        return status, body.decode(errors="replace")

    @staticmethod
    def _check(status: int, body: str) -> str:
        if status == 401 or 300 <= status < 400:
            raise DongleAuthError(body or f"HTTP {status}")
        if status == 429:
            raise DongleRateLimited(body)
        if status != 200:
            raise DongleConnectionError(f"HTTP {status}: {body}")
        return body

    @staticmethod
    def _field(body: str, key: str) -> str:
        try:
            return str(json.loads(body)[key])
        except (ValueError, KeyError, TypeError) as err:
            raise DongleConnectionError("unexpected auth reply") from err

    async def _auth_key(self) -> bytes:
        if self._key is None:
            mac = (await self.get_info()).mac
            raw = await asyncio.get_running_loop().run_in_executor(
                None, hashlib.pbkdf2_hmac, "sha256", self._password.encode(), f"shuttersdongle:{mac}".encode(), KDF_ROUNDS
            )
            self._key = raw.hex().encode()
        return self._key

    async def _handshake(self, scope: str | None = None) -> tuple[str, SecureChannel]:
        status, body = await self._send("GET", "/api/auth/challenge")
        if status == 404:
            raise DongleTooOld("the dongle needs newer firmware")
        nonce = self._field(self._check(status, body), "n")
        key = await self._auth_key()
        cnonce = secrets.token_hex(16)
        proof = hmac.new(key, f"shuttersdongle-auth:{nonce}:{cnonce}".encode(), hashlib.sha256).hexdigest()
        data = {"n": nonce, "c": cnonce, "h": proof}
        if scope:
            data["scope"] = scope
        status, body = await self._send("POST", "/api/auth/token", data=data)
        body = self._check(status, body)
        token = self._field(body, "t")
        expected = hmac.new(key, f"shuttersdongle-dongle:{nonce}:{cnonce}:{token}".encode(), hashlib.sha256).hexdigest()
        if not hmac.compare_digest(self._field(body, "p"), expected):
            raise DongleConnectionError("the device at this address could not prove it is the dongle")
        return token, SecureChannel(key, nonce, cnonce, token)

    async def _login(self, stale: str | None) -> str:
        async with self._auth_lock:
            if self._token and self._token != stale:
                return self._token
            if self._proto < 2:
                await self.get_info()
            self._token, channel = await self._handshake()
            self._channel = channel if self._proto >= 2 else None
            return self._token

    async def _request(
        self,
        method: str,
        path: str,
        data: dict[str, Any] | None = None,
        auth: bool = True,
        headers: dict[str, str] | None = None,
        timeout: aiohttp.ClientTimeout = TIMEOUT,
    ) -> str:
        if not auth:
            return self._check(*await self._send(method, path, data, headers, timeout))
        token = self._token or await self._login(None)
        for retry in (False, True):
            auth_headers = {**(headers or {}), "Authorization": f"Bearer {token}"}
            if self._channel is None:
                status, body = await self._send(method, path, data, auth_headers, timeout)
            else:
                status, body = await self._send_sealed(self._channel, method, path, data, auth_headers, timeout)
            if status != 401:
                return self._check(status, body)
            if retry:
                raise DongleSessionRejected("the dongle accepted the password but refused the session: update the Shutters Dongle integration to match the dongle firmware")
            token = await self._login(token)
        raise DongleAuthError("unreachable")

    async def _send_sealed(
        self,
        channel: SecureChannel,
        method: str,
        path: str,
        data: dict[str, Any] | None,
        headers: dict[str, str],
        timeout: aiohttp.ClientTimeout,
    ) -> tuple[int, str]:
        seq, sealed, sig_headers = channel.seal(method, path, data)
        status, raw, sig = await self._send_raw(method, path, sealed, {**headers, **sig_headers}, timeout)
        if status == 401:
            return status, raw.decode(errors="replace")
        try:
            return status, channel.open(seq, status, raw, sig)
        except SecureChannelError as err:
            raise DongleConnectionError(str(err)) from err

    async def _json(self, path: str, auth: bool = True) -> Any:
        body = await self._request("GET", path, auth=auth)
        try:
            return json.loads(body)
        except ValueError as err:
            raise DongleConnectionError(f"bad JSON from {path}") from err

    async def get_info(self) -> DongleInfo:
        j = await self._json("/api/info", auth=False)
        try:
            info = DongleInfo(
                mac=str(j["mac"]).lower(),
                name=str(j["name"]),
                fw=str(j["fw"]),
                model=str(j["model"]),
                pw_set=bool(j["pw_set"]),
                board=str(j.get("board") or "esp32"),
                proto=int(j.get("proto") or 1),
            )
        except (KeyError, TypeError, ValueError) as err:
            raise DongleConnectionError("not a Shutters Dongle") from err
        self._proto = max(self._proto, info.proto)
        return info

    async def get_state(self) -> DongleState:
        j = await self._json("/api/state")
        try:
            listed = [(c, True) for c in j["ch"]] + [(c, False) for c in j.get("off", [])]
            channels = {
                int(c["ch"]): Channel(
                    int(c["ch"]),
                    str(c["name"]),
                    int(c["proto"]),
                    int(c["state"]),
                    str(c["id"]) if "id" in c else None,
                    int(c["code"]) if "code" in c else None,
                    enabled,
                    bool(c.get("pe")),
                    bool(c.get("pos")),
                )
                for c, enabled in listed
            }
            rssi = int(j["rssi"]) if j.get("rssi") else None
            return DongleState(
                radio_ok=bool(j["radio"]),
                channels=channels,
                rssi=rssi,
                ip=j.get("ip") or None,
                ap=bool(j["ap"]) if "ap" in j else None,
                web=bool(j["web"]) if "web" in j else None,
            )
        except (KeyError, TypeError, ValueError) as err:
            raise DongleConnectionError("unexpected /api/state reply") from err

    async def link(self) -> None:
        await self._request("POST", "/api/ha/link")

    async def reboot(self) -> None:
        await self._request("POST", "/api/reboot")

    async def set_access_point(self, on: bool) -> None:
        await self._request("POST", "/api/ap", data={"on": int(on)})

    async def set_web(self, on: bool) -> None:
        await self._request("POST", "/api/web", data={"on": int(on)})

    async def send_command(self, ch: int, cmd: str) -> None:
        await self._request("POST", "/api/shutter/cmd", data={"ch": ch, "cmd": cmd})

    async def set_position(self, ch: int, closed: int) -> None:
        await self._request("POST", "/api/shutter/cmd", data={"ch": ch, "cmd": "POS", "pos": closed})

    async def set_position_mode(self, ch: int, on: bool) -> None:
        await self._request("POST", "/api/shutter/pos", data={"ch": ch, "on": int(on)})

    async def get_backup(self) -> dict[str, Any]:
        j = await self._json("/api/backup")
        if not isinstance(j, dict) or not isinstance(j.get("ch"), list) or not isinstance(j.get("rooms"), list):
            raise DongleConnectionError("unexpected /api/backup reply")
        return j

    async def restore(self, rooms: list[dict[str, Any]], channels: list[dict[str, Any]]) -> None:
        await self._request("POST", "/api/restore/begin")
        for room in rooms:
            await self._request("POST", "/api/restore/room", data={"room": room["room"], "name": room["name"]})
        for c in channels:
            await self._request(
                "POST",
                "/api/restore/ch",
                data={k: c[k] for k in ("ch", "en", "name", "proto", "pair", "id", "code", "state", "room", "grp", "pe", "dm", "um") if k in c},
            )
        await self._request("POST", "/api/restore/end")

    async def upload_firmware(self, image: bytes, filename: str) -> None:
        boundary = "----ShuttersDongleFirmware"
        body = (
            f'--{boundary}\r\nContent-Disposition: form-data; name="fw"; filename="{filename}"\r\n'
            "Content-Type: application/octet-stream\r\n\r\n"
        ).encode() + image + f"\r\n--{boundary}--\r\n".encode()
        ticket, _ = await self._handshake("update")
        reply = self._check(
            *await self._send(
                "POST",
                "/update",
                body,
                {"Content-Type": f"multipart/form-data; boundary={boundary}", "Authorization": f"Bearer {ticket}"},
                UPLOAD_TIMEOUT,
            )
        )
        if not reply.startswith("OK"):
            raise DongleError(f"the dongle rejected the firmware: {reply}")
