"""Binary sensors for Fervet Modulating Boiler (flame, fault, anti-freeze)."""

from __future__ import annotations

from collections.abc import Callable
from dataclasses import dataclass

from homeassistant.components.binary_sensor import (
    BinarySensorDeviceClass,
    BinarySensorEntity,
    BinarySensorEntityDescription,
)
from homeassistant.config_entries import ConfigEntry
from homeassistant.core import HomeAssistant
from homeassistant.helpers.device_registry import DeviceInfo
from homeassistant.helpers.entity_platform import AddEntitiesCallback
from homeassistant.helpers.update_coordinator import CoordinatorEntity

from .api import FervetState
from .const import DOMAIN
from .coordinator import FervetCoordinator


@dataclass(frozen=True, kw_only=True)
class FervetBinarySensorDescription(BinarySensorEntityDescription):
    """Describes a Fervet binary sensor."""

    value_fn: Callable[[FervetState], bool]


BINARY_SENSORS: tuple[FervetBinarySensorDescription, ...] = (
    FervetBinarySensorDescription(
        key="flame_on",
        name="Burner Flame",
        device_class=BinarySensorDeviceClass.HEAT,
        value_fn=lambda st: st.flame_on,
    ),
    FervetBinarySensorDescription(
        key="fault_active",
        name="Boiler Fault",
        device_class=BinarySensorDeviceClass.PROBLEM,
        value_fn=lambda st: st.fault_active,
    ),
    FervetBinarySensorDescription(
        key="anti_freeze_active",
        name="Anti-Freeze Protection",
        device_class=BinarySensorDeviceClass.COLD,
        value_fn=lambda st: st.anti_freeze_active,
    ),
)


async def async_setup_entry(
    hass: HomeAssistant,
    entry: ConfigEntry,
    async_add_entities: AddEntitiesCallback,
) -> None:
    coordinator: FervetCoordinator = hass.data[DOMAIN][entry.entry_id]["coordinator"]
    async_add_entities(
        FervetBinarySensorEntity(coordinator, entry, desc) for desc in BINARY_SENSORS
    )


class FervetBinarySensorEntity(CoordinatorEntity[FervetCoordinator], BinarySensorEntity):
    """Binary sensor backed by FervetCoordinator."""

    _attr_has_entity_name = True
    entity_description: FervetBinarySensorDescription

    def __init__(
        self,
        coordinator: FervetCoordinator,
        entry: ConfigEntry,
        description: FervetBinarySensorDescription,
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
    def is_on(self) -> bool | None:
        st = self.coordinator.data
        return self.entity_description.value_fn(st) if st else None
