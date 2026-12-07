from __future__ import annotations

from typing import Any

from homeassistant.components.repairs import RepairsFlow
from homeassistant.config_entries import ConfigEntryState
from homeassistant.core import HomeAssistant
from homeassistant.data_entry_flow import FlowResult

from .backup import async_get_store, async_run_restore, restore_schema


class EmptyDongleRepairFlow(RepairsFlow):
    def __init__(self, entry_id: str) -> None:
        self._entry_id = entry_id

    async def async_step_init(self, user_input: dict[str, Any] | None = None) -> FlowResult:
        return await self.async_step_restore()

    async def async_step_restore(self, user_input: dict[str, Any] | None = None) -> FlowResult:
        entry = self.hass.config_entries.async_get_entry(self._entry_id)
        if entry is None or entry.state is not ConfigEntryState.LOADED:
            return self.async_abort(reason="not_loaded")
        store = await async_get_store(self.hass)
        if not store.snapshots():
            return self.async_abort(reason="no_backups")
        coordinator = entry.runtime_data
        errors: dict[str, str] = {}
        if user_input is not None:
            error = await async_run_restore(store, coordinator.client, user_input)
            if error:
                errors["base"] = error
            else:
                await coordinator.async_request_refresh()
                return self.async_create_entry(data={})
        return self.async_show_form(
            step_id="restore",
            data_schema=self.add_suggested_values_to_schema(restore_schema(store, coordinator.info.mac), user_input),
            errors=errors,
            description_placeholders={"name": coordinator.info.name},
        )


async def async_create_fix_flow(hass: HomeAssistant, issue_id: str, data: dict[str, Any] | None) -> RepairsFlow:
    return EmptyDongleRepairFlow(str((data or {}).get("entry_id", "")))
