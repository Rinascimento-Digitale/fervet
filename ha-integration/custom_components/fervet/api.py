"""Async local HTTP client for Fervet modulating boiler controllers."""

from __future__ import annotations

from dataclasses import dataclass
from typing import Any

try:
    from aiohttp import ClientTimeout

    _DEFAULT_TIMEOUT: Any = ClientTimeout(total=5)
except ImportError:  # pragma: no cover - standalone test env without aiohttp
    _DEFAULT_TIMEOUT = 5


@dataclass(slots=True)
class FervetState:
    """Normalized modulating boiler state returned by /api/v1/state."""

    device_id: str
    driver: str
    connected: bool
    ch_enabled: bool
    dhw_enabled: bool
    ch_active: bool
    dhw_active: bool
    flame_on: bool
    fault_active: bool
    anti_freeze_active: bool
    max_temp_clamped: bool
    ch_setpoint_c: float
    dhw_setpoint_c: float
    max_flow_temp_c: float
    flow_temp_c: float
    return_temp_c: float
    dhw_temp_c: float
    modulation_pct: float
    water_pressure_bar: float
    fault_code: int
    status: str

    @classmethod
    def from_dict(cls, data: dict[str, Any]) -> FervetState:
        return cls(
            device_id=str(data.get("device_id", "")),
            driver=str(data.get("driver", "opentherm")),
            connected=bool(data.get("connected", False)),
            ch_enabled=bool(data.get("ch_enabled", False)),
            dhw_enabled=bool(data.get("dhw_enabled", True)),
            ch_active=bool(data.get("ch_active", False)),
            dhw_active=bool(data.get("dhw_active", False)),
            flame_on=bool(data.get("flame_on", False)),
            fault_active=bool(data.get("fault_active", False)),
            anti_freeze_active=bool(data.get("anti_freeze_active", False)),
            max_temp_clamped=bool(data.get("max_temp_clamped", False)),
            ch_setpoint_c=float(data.get("ch_setpoint_c", 50.0)),
            dhw_setpoint_c=float(data.get("dhw_setpoint_c", 48.0)),
            max_flow_temp_c=float(data.get("max_flow_temp_c", 75.0)),
            flow_temp_c=float(data.get("flow_temp_c", 22.0)),
            return_temp_c=float(data.get("return_temp_c", 20.0)),
            dhw_temp_c=float(data.get("dhw_temp_c", 42.0)),
            modulation_pct=float(data.get("modulation_pct", 0.0)),
            water_pressure_bar=float(data.get("water_pressure_bar", 1.5)),
            fault_code=int(data.get("fault_code", 0)),
            status=str(data.get("status", "idle")),
        )


class FervetClient:
    """Talks to a Fervet board directly over local LAN HTTP."""

    def __init__(self, host: str, session: Any, port: int = 80) -> None:
        self._base_url = f"http://{host}:{port}"
        self._session = session

    async def get_info(self) -> dict[str, Any]:
        async with self._session.get(
            f"{self._base_url}/api/v1/info", timeout=_DEFAULT_TIMEOUT
        ) as resp:
            resp.raise_for_status()
            return await resp.json()

    async def get_state(self) -> FervetState:
        async with self._session.get(
            f"{self._base_url}/api/v1/state", timeout=_DEFAULT_TIMEOUT
        ) as resp:
            resp.raise_for_status()
            return FervetState.from_dict(await resp.json())

    async def send_command(self, payload: dict[str, Any]) -> None:
        async with self._session.post(
            f"{self._base_url}/api/v1/command",
            json=payload,
            headers={"Content-Type": "application/json"},
            timeout=_DEFAULT_TIMEOUT,
        ) as resp:
            resp.raise_for_status()
