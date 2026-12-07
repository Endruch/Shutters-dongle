from __future__ import annotations

from collections.abc import Awaitable, Callable
from typing import Any

from homeassistant.components.switch import SwitchEntity
from homeassistant.const import EntityCategory
from homeassistant.core import HomeAssistant
from homeassistant.exceptions import HomeAssistantError
from homeassistant.helpers import entity_registry as er
from homeassistant.helpers.entity_platform import AddConfigEntryEntitiesCallback

from . import DongleConfigEntry
from .api import DongleError, DongleState
from .const import DOMAIN
from .entity import DongleChannelEntity, DongleDeviceEntity


async def async_setup_entry(hass: HomeAssistant, entry: DongleConfigEntry, async_add_entities: AddConfigEntryEntitiesCallback) -> None:
    coordinator = entry.runtime_data
    client = coordinator.client
    reg = er.async_get(hass)
    if old := reg.async_get_entity_id("button", DOMAIN, f"{coordinator.info.mac}_access_point"):
        reg.async_remove(old)
    async_add_entities(
        [
            DongleSwitch(coordinator, "web_interface", "mdi:web", client.set_web, lambda s: s.web),
            DongleSwitch(coordinator, "access_point", "mdi:access-point", client.set_access_point, lambda s: s.ap),
            *(DonglePositionSwitch(coordinator, ch) for ch in coordinator.data.channels),
        ]
    )


class DongleSwitch(DongleDeviceEntity, SwitchEntity):
    _attr_entity_category = EntityCategory.CONFIG

    def __init__(
        self,
        coordinator,
        key: str,
        icon: str,
        action: Callable[[bool], Awaitable[None]],
        value: Callable[[DongleState], bool | None],
    ) -> None:
        super().__init__(coordinator, key)
        self._attr_icon = icon
        self._action = action
        self._value = value

    @property
    def available(self) -> bool:
        return super().available and self._value(self.coordinator.data) is not None

    @property
    def is_on(self) -> bool | None:
        return self._value(self.coordinator.data)

    async def async_turn_on(self, **kwargs: Any) -> None:
        await self._set(True)

    async def async_turn_off(self, **kwargs: Any) -> None:
        await self._set(False)

    async def _set(self, on: bool) -> None:
        try:
            await self._action(on)
        except DongleError as err:
            raise HomeAssistantError(f"{self.coordinator.info.name}: {err}") from err
        await self.coordinator.async_request_refresh()


class DonglePositionSwitch(DongleChannelEntity, SwitchEntity):
    _attr_entity_category = EntityCategory.CONFIG
    _attr_translation_key = "position"
    _attr_icon = "mdi:arrow-expand-vertical"

    def __init__(self, coordinator, ch: int) -> None:
        super().__init__(coordinator, ch)
        self._attr_unique_id = f"{coordinator.info.mac}_{ch}_position"

    @property
    def is_on(self) -> bool | None:
        c = self.channel
        return c.pos_en if c else None

    async def async_turn_on(self, **kwargs: Any) -> None:
        await self._call("position", self.coordinator.client.set_position_mode(self.ch, True))

    async def async_turn_off(self, **kwargs: Any) -> None:
        await self._call("position", self.coordinator.client.set_position_mode(self.ch, False))
