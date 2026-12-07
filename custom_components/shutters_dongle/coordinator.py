from __future__ import annotations

import asyncio
from datetime import datetime
import logging

from homeassistant.config_entries import ConfigEntry
from homeassistant.core import HomeAssistant
from homeassistant.exceptions import ConfigEntryAuthFailed
from homeassistant.helpers.update_coordinator import DataUpdateCoordinator, UpdateFailed
from homeassistant.util import dt as dt_util

from .api import DongleAuthError, DongleConnectionError, DongleClient, DongleError, DongleInfo, DongleState
from .backup import BackupStore, update_empty_issue
from .const import BACKUP_REFRESH, DOMAIN, SCAN_INTERVAL

_LOGGER = logging.getLogger(__name__)


def _layout(state: DongleState) -> set[tuple[int, str, int]]:
    return {(c.ch, c.name, c.proto) for c in state.channels.values()}


def _backup_key(state: DongleState) -> frozenset:
    return frozenset((c.ch, c.name, c.proto, c.remote_id, c.enabled, c.pos_en, c.pos_ready) for c in state.channels.values())


class DongleCoordinator(DataUpdateCoordinator[DongleState]):
    config_entry: ConfigEntry

    def __init__(self, hass: HomeAssistant, entry: ConfigEntry, client: DongleClient, info: DongleInfo, store: BackupStore) -> None:
        super().__init__(hass, _LOGGER, config_entry=entry, name=f"{DOMAIN} {info.name}", update_interval=SCAN_INTERVAL)
        self.client = client
        self.info = info
        self.store = store
        self.hub_device_id: str | None = None
        self._backup_key: frozenset | None = None
        self._backup_at: datetime | None = None

    async def _async_update_data(self) -> DongleState:
        try:
            state = await self._get_state()
        except DongleConnectionError:
            await asyncio.sleep(1)
            try:
                state = await self._get_state()
            except DongleConnectionError as err:
                raise UpdateFailed(str(err)) from err
        if self.data is not None and _layout(state) != _layout(self.data):
            _LOGGER.debug("%s: channel layout changed, reloading", self.info.name)
            self.hass.config_entries.async_schedule_reload(self.config_entry.entry_id)
        await self._sync_backup(state)
        return state

    async def _get_state(self) -> DongleState:
        try:
            return await self.client.get_state()
        except DongleAuthError as err:
            raise ConfigEntryAuthFailed(str(err)) from err
        except DongleConnectionError:
            raise
        except DongleError as err:
            raise UpdateFailed(str(err)) from err

    async def _sync_backup(self, state: DongleState) -> None:
        mac = self.info.mac
        empty = not state.channels
        update_empty_issue(self.hass, self.store, self.config_entry.entry_id, mac, self.info.name, empty)
        if empty:
            return
        key = _backup_key(state)
        now = dt_util.utcnow()
        stale = self._backup_at is None or now - self._backup_at >= BACKUP_REFRESH
        if key == self._backup_key and not stale:
            self.store.track(mac, state)
            return
        self._backup_key = key
        self._backup_at = now
        try:
            backup = await self.client.get_backup()
        except DongleError as err:
            _LOGGER.debug("%s: backup not saved: %s", self.info.name, err)
            self.store.track(mac, state)
            return
        self.store.put(mac, backup)
