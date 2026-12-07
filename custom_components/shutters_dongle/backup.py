from __future__ import annotations

import asyncio
from typing import Any

import voluptuous as vol

from homeassistant.core import HomeAssistant
from homeassistant.helpers import issue_registry as ir
from homeassistant.helpers.selector import SelectSelector, SelectSelectorConfig, SelectSelectorMode
from homeassistant.helpers.storage import Store
from homeassistant.util import dt as dt_util

from .api import DongleClient, DongleError, DongleState
from .const import DOMAIN, PROTO_SOMFY, RESTORE_CODE_MARGIN

STORAGE_KEY = f"{DOMAIN}.backups"
STORAGE_VERSION = 1
SAVE_DELAY = 30
DATA_KEY = "backups"
CONF_BACKUP = "backup"
CONF_CONFIRM = "confirm"


class BackupStore:
    def __init__(self, hass: HomeAssistant) -> None:
        self._store: Store[dict[str, dict[str, Any]]] = Store(hass, STORAGE_VERSION, STORAGE_KEY)
        self._data: dict[str, dict[str, Any]] = {}

    async def async_load(self) -> None:
        self._data = await self._store.async_load() or {}

    def _save(self) -> None:
        self._store.async_delay_save(lambda: self._data, SAVE_DELAY)

    async def async_flush(self) -> None:
        await self._store.async_save(self._data)

    def get(self, mac: str) -> dict[str, Any] | None:
        return self._data.get(mac)

    def snapshots(self) -> list[dict[str, Any]]:
        return sorted(self._data.values(), key=lambda s: s.get("saved", ""), reverse=True)

    def put(self, mac: str, backup: dict[str, Any]) -> None:
        self._data[mac] = {**backup, "mac": mac, "saved": dt_util.utcnow().isoformat()}
        self._save()

    def remove(self, mac: str) -> None:
        if self._data.pop(mac, None) is not None:
            self._save()

    def track(self, mac: str, state: DongleState) -> None:
        snap = self._data.get(mac)
        if not snap:
            return
        changed = False
        for c in snap["ch"]:
            live = state.channels.get(c["ch"])
            if live is None:
                continue
            if live.code is not None and live.code != c.get("code"):
                c["code"] = live.code
                changed = True
            if live.state != c.get("state"):
                c["state"] = live.state
                changed = True
        if changed:
            snap["saved"] = dt_util.utcnow().isoformat()
            self._save()

    def set_codes(self, mac: str, channels: list[dict[str, Any]]) -> None:
        snap = self._data.get(mac)
        if not snap:
            return
        codes = {c["ch"]: c["code"] for c in channels}
        for c in snap["ch"]:
            if c["ch"] in codes:
                c["code"] = codes[c["ch"]]
        self._save()


_LOCK = asyncio.Lock()


async def async_get_store(hass: HomeAssistant) -> BackupStore:
    data = hass.data.setdefault(DOMAIN, {})
    async with _LOCK:
        if DATA_KEY not in data:
            store = BackupStore(hass)
            await store.async_load()
            data[DATA_KEY] = store
    return data[DATA_KEY]


def snapshot_label(snap: dict[str, Any]) -> str:
    saved = dt_util.parse_datetime(snap.get("saved", ""))
    when = dt_util.as_local(saved).strftime("%Y-%m-%d %H:%M") if saved else "unknown date"
    return f"{snap.get('name', '?')} ({snap['mac']}), {len(snap['ch'])} channels, {when}"


def snapshot_options(store: BackupStore) -> list[dict[str, str]]:
    return [{"value": s["mac"], "label": snapshot_label(s)} for s in store.snapshots()]


def prepare_channels(snap: dict[str, Any]) -> list[dict[str, Any]]:
    out = []
    for c in snap["ch"]:
        c = dict(c)
        if c.get("proto") == PROTO_SOMFY:
            c["code"] = (int(c.get("code", 1)) + RESTORE_CODE_MARGIN) & 0xFFFF
        out.append(c)
    return out


async def async_restore(store: BackupStore, client: DongleClient, source_mac: str) -> None:
    snap = store.get(source_mac)
    if snap is None:
        raise KeyError(source_mac)
    channels = prepare_channels(snap)
    await client.restore(snap["rooms"], channels)
    store.set_codes(source_mac, channels)
    await store.async_flush()


def issue_id(mac: str) -> str:
    return f"empty_dongle_{mac}"


def update_empty_issue(hass: HomeAssistant, store: BackupStore, entry_id: str, mac: str, name: str, empty: bool) -> None:
    if empty and store.snapshots():
        ir.async_create_issue(
            hass,
            DOMAIN,
            issue_id(mac),
            is_fixable=True,
            is_persistent=False,
            severity=ir.IssueSeverity.WARNING,
            translation_key="empty_dongle",
            translation_placeholders={"name": name},
            data={"entry_id": entry_id},
        )
    else:
        ir.async_delete_issue(hass, DOMAIN, issue_id(mac))


def restore_schema(store: BackupStore, own_mac: str) -> vol.Schema:
    options = snapshot_options(store)
    default = own_mac if store.get(own_mac) else options[0]["value"]
    return vol.Schema(
        {
            vol.Required(CONF_BACKUP, default=default): SelectSelector(SelectSelectorConfig(options=options, mode=SelectSelectorMode.DROPDOWN)),
            vol.Required(CONF_CONFIRM, default=False): bool,
        }
    )


async def async_run_restore(store: BackupStore, client: DongleClient, user_input: dict[str, Any]) -> str | None:
    if not user_input.get(CONF_CONFIRM):
        return "confirm_required"
    try:
        await async_restore(store, client, user_input[CONF_BACKUP])
    except KeyError:
        return "backup_missing"
    except DongleError:
        return "restore_failed"
    return None
