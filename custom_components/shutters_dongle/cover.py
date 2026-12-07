from __future__ import annotations

import asyncio
from dataclasses import replace
from typing import Any

from homeassistant.components.cover import ATTR_POSITION, CoverDeviceClass, CoverEntity, CoverEntityFeature
from homeassistant.core import HomeAssistant
from homeassistant.helpers.entity_platform import AddConfigEntryEntitiesCallback

from . import DongleConfigEntry
from .const import MIN_STEP, SMALL_MOVE_REFRESH
from .entity import DongleChannelEntity


async def async_setup_entry(hass: HomeAssistant, entry: DongleConfigEntry, async_add_entities: AddConfigEntryEntitiesCallback) -> None:
    coordinator = entry.runtime_data
    async_add_entities(DongleCover(coordinator, ch) for ch in coordinator.data.channels)


class DongleCover(DongleChannelEntity, CoverEntity):
    _attr_name = None
    _attr_device_class = CoverDeviceClass.SHUTTER
    _attr_assumed_state = True

    def __init__(self, coordinator, ch: int) -> None:
        super().__init__(coordinator, ch)
        self._attr_unique_id = f"{coordinator.info.mac}_{ch}"

    @property
    def supported_features(self) -> CoverEntityFeature:
        features = CoverEntityFeature.OPEN | CoverEntityFeature.CLOSE | CoverEntityFeature.STOP
        c = self.channel
        if c and c.pos_ready:
            features |= CoverEntityFeature.SET_POSITION
        return features

    @property
    def _state(self) -> int:
        c = self.channel
        return c.state if c else -1

    @property
    def current_cover_position(self) -> int | None:
        return None if self._state < 0 else 100 - self._state

    @property
    def is_closed(self) -> bool | None:
        return None if self._state < 0 else self._state == 100

    def _show(self, closed: int) -> None:
        data = self.coordinator.data
        c = data.channels.get(self.ch)
        if c is None:
            return
        self.coordinator.async_set_updated_data(replace(data, channels={**data.channels, self.ch: replace(c, state=closed)}))

    async def async_set_cover_position(self, **kwargs: Any) -> None:
        closed = 100 - int(kwargs[ATTR_POSITION])
        current = self._state
        await self._call("set position", self.coordinator.client.set_position(self.ch, closed), refresh=False)
        if current < 0 or closed in (0, 100) or abs(closed - current) >= MIN_STEP:
            self._show(closed)
            return
        await asyncio.sleep(SMALL_MOVE_REFRESH)
        await self.coordinator.async_request_refresh()

    async def async_open_cover(self, **kwargs: Any) -> None:
        await self._send("UP", refresh=False)
        self._show(0)

    async def async_close_cover(self, **kwargs: Any) -> None:
        await self._send("DOWN", refresh=False)
        self._show(100)

    async def async_stop_cover(self, **kwargs: Any) -> None:
        await self._send("STOP")
