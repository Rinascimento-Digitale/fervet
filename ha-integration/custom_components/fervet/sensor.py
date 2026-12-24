"""Sensor entities for Fervet Modulating Boiler."""

from __future__ import annotations

from collections.abc import Callable
from dataclasses import dataclass
from typing import Any

from homeassistant.components.sensor import (
    SensorDeviceClass,
    SensorEntity,
    SensorEntityDescription,
    SensorStateClass,
)
from homeassistant.config_entries import ConfigEntry
from homeassistant.const import PERCENTAGE, UnitOfPressure, UnitOfTemperature
from homeassistant.core import HomeAssistant
from homeassistant.helpers.device_registry import DeviceInfo
from homeassistant.helpers.entity_platform import AddEntitiesCallback
from homeassistant.helpers.update_coordinator import CoordinatorEntity

from .api import FervetState
from .const import DOMAIN
from .coordinator import FervetCoordinator


@dataclass(frozen=True, kw_only=True)
class FervetSensorDescription(SensorEntityDescription):
    """Describes a Fervet boiler telemetry sensor."""

    value_fn: Callable[[FervetState], Any]


SENSORS: tuple[FervetSensorDescription, ...] = (
    FervetSensorDescription(
        key="status",
        name="Boiler Status",
        icon="mdi:water-boiler",
        value_fn=lambda st: st.status,
    ),
    FervetSensorDescription(
        key="flow_temp_c",
        name="Flow Temperature",
        device_class=SensorDeviceClass.TEMPERATURE,
        state_class=SensorStateClass.MEASUREMENT,
        native_unit_of_measurement=UnitOfTemperature.CELSIUS,
        value_fn=lambda st: st.flow_temp_c,
    ),
    FervetSensorDescription(
        key="return_temp_c",
        name="Return Temperature",
        device_class=SensorDeviceClass.TEMPERATURE,
        state_class=SensorStateClass.MEASUREMENT,
        native_unit_of_measurement=UnitOfTemperature.CELSIUS,
        value_fn=lambda st: st.return_temp_c,
    ),
    FervetSensorDescription(
        key="dhw_temp_c",
        name="Hot Water Temperature",
        device_class=SensorDeviceClass.TEMPERATURE,
        state_class=SensorStateClass.MEASUREMENT,
        native_unit_of_measurement=UnitOfTemperature.CELSIUS,
        value_fn=lambda st: st.dhw_temp_c,
    ),
    FervetSensorDescription(
        key="modulation_pct",
        name="Burner Modulation",
        icon="mdi:fire",
        state_class=SensorStateClass.MEASUREMENT,
        native_unit_of_measurement=PERCENTAGE,
        value_fn=lambda st: st.modulation_pct,
    ),
    FervetSensorDescription(
        key="water_pressure_bar",
        name="Water Pressure",
        device_class=SensorDeviceClass.PRESSURE,
        state_class=SensorStateClass.MEASUREMENT,
        native_unit_of_measurement=UnitOfPressure.BAR,
        value_fn=lambda st: st.water_pressure_bar,
    ),
    FervetSensorDescription(
        key="fault_code",
        name="Fault Code",
        icon="mdi:alert-circle-outline",
        value_fn=lambda st: st.fault_code,
    ),
)


async def async_setup_entry(
    hass: HomeAssistant,
    entry: ConfigEntry,
    async_add_entities: AddEntitiesCallback,
) -> None:
    coordinator: FervetCoordinator = hass.data[DOMAIN][entry.entry_id]["coordinator"]
    async_add_entities(FervetSensorEntity(coordinator, entry, desc) for desc in SENSORS)


class FervetSensorEntity(CoordinatorEntity[FervetCoordinator], SensorEntity):
    """Telemetry sensor backed by FervetCoordinator."""

    _attr_has_entity_name = True
    entity_description: FervetSensorDescription

    def __init__(
        self,
        coordinator: FervetCoordinator,
        entry: ConfigEntry,
        description: FervetSensorDescription,
    ) -> None:
        super().__init__(coordinator)
        self.entity_description = description
        st = coordinator.data
        dev_id = entry.unique_id or (st.device_id if st and st.device_id else entry.entry_id)
        self._attr_unique_id = f"{dev_id}_{description.key}"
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
    def native_value(self) -> Any:
        st = self.coordinator.data
        return self.entity_description.value_fn(st) if st else None
