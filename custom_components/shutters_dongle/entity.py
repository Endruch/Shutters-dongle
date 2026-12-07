from __future__ import annotations

from collections.abc import Awaitable

from homeassistant.exceptions import HomeAssistantError
from homeassistant.helpers.device_registry import DeviceInfo
from homeassistant.helpers.update_coordinator import CoordinatorEntity

from .api import Channel, DongleError
from .const import DOMAIN, PROTO_SOMFY
from .coordinator import DongleCoordinator


class DongleChannelEntity(CoordinatorEntity[DongleCoordinator]):
    _attr_has_entity_name = True

    def __init__(self, coordinator: DongleCoordinator, ch: int) -> None:
        super().__init__(coordinator)
        self.ch = ch
        mac = coordinator.info.mac
        channel = coordinator.data.channels[ch]
        self._attr_device_info = DeviceInfo(
            identifiers={(DOMAIN, f"{mac}_{ch}")},
            name=channel.name,
            manufacturer="DIY",
            model=f"{'Somfy RTS' if channel.proto == PROTO_SOMFY else 'A-OK'} channel {ch}",
            via_device_id=coordinator.hub_device_id,
        )

    @property
    def channel(self) -> Channel | None:
        return self.coordinator.data.channels.get(self.ch)

    @property
    def available(self) -> bool:
        c = self.channel
        return super().available and self.coordinator.data.radio_ok and c is not None and c.enabled

    async def _send(self, cmd: str, refresh: bool = True) -> None:
        await self._call(cmd, self.coordinator.client.send_command(self.ch, cmd), refresh)

    async def _call(self, what: str, action: Awaitable[None], refresh: bool = True) -> None:
        try:
            await action
        except DongleError as err:
            raise HomeAssistantError(f"{self.coordinator.info.name}: {what} failed: {err}") from err
        if refresh:
            await self.coordinator.async_request_refresh()


class DongleDeviceEntity(CoordinatorEntity[DongleCoordinator]):
    _attr_has_entity_name = True

    def __init__(self, coordinator: DongleCoordinator, key: str) -> None:
        super().__init__(coordinator)
        self._attr_unique_id = f"{coordinator.info.mac}_{key}"
        self._attr_translation_key = key
        self._attr_device_info = DeviceInfo(identifiers={(DOMAIN, coordinator.info.mac)})
