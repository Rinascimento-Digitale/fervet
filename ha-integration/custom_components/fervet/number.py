"""Number entities for Fervet Modulating Boiler (DHW setpoint & max flow temp limit)."""

from __future__ import annotations

from homeassistant.components.number import NumberEntity, NumberMode
from homeassistant.config_entries import ConfigEntry
from homeassistant.const import UnitOfTemperature
from homeassistant.core import HomeAssistant
from homeassistant.helpers.device_registry import DeviceInfo
from homeassistant.helpers.entity_platform import AddEntitiesCallback
from homeassistant.helpers.update_coordinator import CoordinatorEntity

from .api import FervetClient
from .const import DOMAIN
from .coordinator import FervetCoordinator


async def async_setup_entry(
    hass: HomeAssistant,
    entry: ConfigEntry,
    async_add_entities: AddEntitiesCallback,
) -> None:
    data = hass.data[DOMAIN][entry.entry_id]
    async_add_entities(
        [
            FervetDhwSetpointEntity(data["coordinator"], data["client"], entry),
            FervetMaxFlowTempEntity(data["coordinator"], data["client"], entry),
        ]
    )


class FervetDhwSetpointEntity(CoordinatorEntity[FervetCoordinator], NumberEntity):
    """Domestic Hot Water (DHW) setpoint selector (35-60 C)."""

    _attr_has_entity_name = True
    _attr_name = "Hot Water Setpoint"
    _attr_icon = "mdi:water-thermometer"
    _attr_native_unit_of_measurement = UnitOfTemperature.CELSIUS
    _attr_native_min_value = 35.0
    _attr_native_max_value = 60.0
    _attr_native_step = 1.0
    _attr_mode = NumberMode.BOX

    def __init__(
        self,
        coordinator: FervetCoordinator,
        client: FervetClient,
        entry: ConfigEntry,
    ) -> None:
        super().__init__(coordinator)
        self._client = client
        st = coordinator.data
        dev_id = entry.unique_id or (st.device_id if st and st.device_id else entry.entry_id)
        self._attr_unique_id = f"{dev_id}_dhw_setpoint_c"
        self._attr_device_info = DeviceInfo(
            identifiers={(DOMAIN, dev_id)},
            name=f"Fervet ({dev_id})",
            manufacturer="Rinascimento Digitale",
            model=st.driver if st else "Universal Modulating Boiler Controller",
        )

    @property
    def available(self) -> bool:
        st = self.coordinator.data
        return super().available and st is not None and st.connected

    @property
    def native_value(self) -> float | None:
        st = self.coordinator.data
        return float(st.dhw_setpoint_c) if st else None

    async def async_set_native_value(self, value: float) -> None:
        clamped = max(35.0, min(60.0, float(value)))
        await self._client.send_command({"dhw_setpoint_c": clamped})
        await self.coordinator.async_request_refresh()


class FervetMaxFlowTempEntity(CoordinatorEntity[FervetCoordinator], NumberEntity):
    """Maximum central heating flow temperature safety limit (25-75 C)."""

    _attr_has_entity_name = True
    _attr_name = "Max Flow Temperature"
    _attr_icon = "mdi:thermometer-alert"
    _attr_native_unit_of_measurement = UnitOfTemperature.CELSIUS
    _attr_native_min_value = 25.0
    _attr_native_max_value = 75.0
    _attr_native_step = 1.0
    _attr_mode = NumberMode.BOX

    def __init__(
        self,
        coordinator: FervetCoordinator,
        client: FervetClient,
        entry: ConfigEntry,
    ) -> None:
        super().__init__(coordinator)
        self._client = client
        st = coordinator.data
        dev_id = entry.unique_id or (st.device_id if st and st.device_id else entry.entry_id)
        self._attr_unique_id = f"{dev_id}_max_flow_temp_c"
        self._attr_device_info = DeviceInfo(
            identifiers={(DOMAIN, dev_id)},
            name=f"Fervet ({dev_id})",
            manufacturer="Rinascimento Digitale",
            model=st.driver if st else "Universal Modulating Boiler Controller",
        )

    @property
    def available(self) -> bool:
        st = self.coordinator.data
        return super().available and st is not None and st.connected

    @property
    def native_value(self) -> float | None:
        st = self.coordinator.data
        return float(st.max_flow_temp_c) if st else None

    async def async_set_native_value(self, value: float) -> None:
        clamped = max(25.0, min(75.0, float(value)))
        await self._client.send_command({"max_flow_temp_c": clamped})
        await self.coordinator.async_request_refresh()
