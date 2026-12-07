from __future__ import annotations

import hashlib
import hmac
from itertools import count
from typing import Any
from urllib.parse import urlencode

from cryptography.hazmat.primitives.ciphers import Cipher, algorithms, modes


class SecureChannelError(Exception):
    pass


def _crypt(key: bytes, direction: str, seq: int, data: bytes) -> bytes:
    iv = direction.encode() + seq.to_bytes(8, "big") + bytes(7)
    ctx = Cipher(algorithms.AES(key), modes.CTR(iv)).encryptor()
    return ctx.update(data) + ctx.finalize()


class SecureChannel:
    def __init__(self, auth_key: bytes, nonce: str, cnonce: str, token: str) -> None:
        ctx = f"{nonce}:{cnonce}:{token}".encode()
        self._enc = hmac.new(auth_key, b"shuttersdongle-api-enc:" + ctx, hashlib.sha256).digest()
        self._mac = hmac.new(auth_key, b"shuttersdongle-api-mac:" + ctx, hashlib.sha256).hexdigest().encode()
        self._seq = count(1)

    def _sig(self, head: str, data: bytes) -> str:
        return hmac.new(self._mac, head.encode() + data, hashlib.sha256).hexdigest()

    def seal(self, method: str, path: str, data: dict[str, Any] | None) -> tuple[int, dict[str, str] | None, dict[str, str]]:
        seq = next(self._seq)
        plain = urlencode(data).encode() if data else b""
        d = _crypt(self._enc, "q", seq, plain).hex() if plain else ""
        headers = {"X-Seq": str(seq), "X-Sig": self._sig(f"q:{seq}:{method}:{path}:", d.encode())}
        return seq, ({"d": d} if d else None), headers

    def open(self, seq: int, status: int, body: bytes, sig: str | None) -> str:
        if not sig or not hmac.compare_digest(sig, self._sig(f"r:{seq}:{status}:", body)):
            raise SecureChannelError("the reply is not signed by the dongle")
        return _crypt(self._enc, "r", seq, body).decode(errors="replace")
