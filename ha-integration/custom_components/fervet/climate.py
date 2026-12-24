"""Climate entity for Fervet Modulating Boiler (Central Heating flow control)."""

from __future__ import annotations

from typing import Any

from homeassistant.components.climate import (
    ATTR_HVAC_MODE,
    ClimateEntity,
    ClimateEntityFeature,
    HVACAction,
    HVACMode,
)
from homeassistant.config_entries import ConfigEntry
from homeassistant.const import ATTR_TEMPERATURE, UnitOfTemperature
from homeassistant.core import HomeAssistant
from homeassistant.helpers.device_registry import DeviceInfo
from homeassistant.helpers.entity_platform import AddEntitiesCallback
from homeassistant.helpers.update_coordinator import CoordinatorEntity

from .api import FervetClient, FervetState
from .const import DOMAIN
from .coordinator import FervetCoordinator


async def async_setup_entry(
    hass: HomeAssistant,
    entry: ConfigEntry,
    async_add_entities: AddEntitiesCallback,
) -> None:
    data = hass.data[DOMAIN][entry.entry_id]
    async_add_entities([FervetClimateEntity(data["coordinator"], data["client"], entry)])


class FervetClimateEntity(CoordinatorEntity[FervetCoordinator], ClimateEntity):
    """Representation of a Fervet-controlled modulating boiler."""

    _attr_has_entity_name = True
    _attr_name = None
    _enable_turn_on_off_backwards_compatibility = False
    _attr_temperature_unit = UnitOfTemperature.CELSIUS
    _attr_min_temp = 25.0
    _attr_max_temp = 75.0
    _attr_target_temperature_step = 0.5
    _attr_hvac_modes = [HVACMode.OFF, HVACMode.HEAT]
    _attr_supported_features = (
        ClimateEntityFeature.TARGET_TEMPERATURE
        | ClimateEntityFeature.TURN_ON
        | ClimateEntityFeature.TURN_OFF
    )

    def __init__(
        self,
        coordinator: FervetCoordinator,
        client: FervetClient,
        entry: ConfigEntry,
    ) -> None:
        super().__init__(coordinator)
        self._client = client
        st = self._state
        dev_id = entry.unique_id or (st.device_id if st and st.device_id else entry.entry_id)
        self._attr_unique_id = f"{dev_id}_climate"
        self._attr_device_info = DeviceInfo(
            identifiers={(DOMAIN, dev_id)},
            name=f"Fervet ({dev_id})",
            manufacturer="Rinascimento Digitale",
            model=st.driver if st else "Universal Modulating Boiler Controller",
        )

    @property
    def _state(self) -> FervetState | None:
        return self.coordinator.data

    @property
    def available(self) -> bool:
        st = self._state
        return super().available and st is not None and st.connected

    @property
    def current_temperature(self) -> float | None:
        return self._state.flow_temp_c if self._state else None

    @property
    def target_temperature(self) -> float | None:
        return self._state.ch_setpoint_c if self._state else None

    @property
    def hvac_mode(self) -> HVACMode:
        if not self._state or not self._state.ch_enabled:
            return HVACMode.OFF
        return HVACMode.HEAT

    @property
    def hvac_action(self) -> HVACAction:
        if not self._state:
            return HVACAction.OFF
        if self._state.flame_on and (self._state.ch_active or self._state.anti_freeze_active):
            return HVACAction.HEATING
        if self._state.ch_enabled:
            return HVACAction.IDLE
        return HVACAction.OFF

    async def async_turn_on(self) -> None:
        await self._client.send_command({"ch_enabled": True})
        await self.coordinator.async_request_refresh()

    async def async_turn_off(self) -> None:
        await self._client.send_command({"ch_enabled": False})
        await self.coordinator.async_request_refresh()

    async def async_set_hvac_mode(self, hvac_mode: HVACMode) -> None:
        await self._client.send_command({"ch_enabled": hvac_mode == HVACMode.HEAT})
        await self.coordinator.async_request_refresh()

    async def async_set_temperature(self, **kwargs: Any) -> None:
        payload: dict[str, Any] = {}
        if ATTR_HVAC_MODE in kwargs:
            payload["ch_enabled"] = kwargs[ATTR_HVAC_MODE] == HVACMode.HEAT
        if ATTR_TEMPERATURE in kwargs:
            payload["ch_setpoint_c"] = float(kwargs[ATTR_TEMPERATURE])
        if payload:
            await self._client.send_command(payload)
            await self.coordinator.async_request_refresh()
