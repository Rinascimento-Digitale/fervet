"""Unit tests for the Fervet Home Assistant local API client."""

from __future__ import annotations

import asyncio
import importlib.util
import sys
from pathlib import Path
from typing import Any

_API_PATH = Path(__file__).resolve().parents[1] / "custom_components" / "fervet" / "api.py"
_SPEC = importlib.util.spec_from_file_location("fervet_api", _API_PATH)
assert _SPEC and _SPEC.loader
_MOD = importlib.util.module_from_spec(_SPEC)
sys.modules["fervet_api"] = _MOD
_SPEC.loader.exec_module(_MOD)
FervetState = _MOD.FervetState
FervetClient = _MOD.FervetClient


class _FakeResponse:
    def __init__(self, payload: dict[str, Any]) -> None:
        self._payload = payload

    def raise_for_status(self) -> None:
        return None

    async def json(self) -> dict[str, Any]:
        return self._payload

    async def __aenter__(self) -> _FakeResponse:
        return self

    async def __aexit__(self, *args: Any) -> None:
        return None


class _FakeSession:
    def __init__(self, payload: dict[str, Any]) -> None:
        self._payload = payload
        self.requests: list[tuple[str, str, dict[str, Any] | None]] = []

    def get(self, url: str, **kwargs: Any) -> _FakeResponse:
        self.requests.append(("GET", url, None))
        return _FakeResponse(self._payload)

    def post(self, url: str, json: dict[str, Any] | None = None, **kwargs: Any) -> _FakeResponse:
        self.requests.append(("POST", url, json))
        return _FakeResponse({"ok": True})


def test_fervet_state_parsing() -> None:
    raw = {
        "device_id": "fervet-4a2b",
        "driver": "opentherm",
        "connected": True,
        "ch_enabled": True,
        "dhw_enabled": True,
        "ch_active": True,
        "dhw_active": False,
        "flame_on": True,
        "fault_active": False,
        "anti_freeze_active": False,
        "max_temp_clamped": False,
        "ch_setpoint_c": 55.0,
        "dhw_setpoint_c": 48.0,
        "max_flow_temp_c": 70.0,
        "flow_temp_c": 53.5,
        "return_temp_c": 45.2,
        "dhw_temp_c": 47.0,
        "modulation_pct": 46.5,
        "water_pressure_bar": 1.65,
        "fault_code": 0,
        "status": "heating",
    }
    st = FervetState.from_dict(raw)
    assert st.device_id == "fervet-4a2b"
    assert st.driver == "opentherm"
    assert st.connected is True
    assert st.ch_enabled is True
    assert st.flame_on is True
    assert st.ch_setpoint_c == 55.0
    assert st.dhw_setpoint_c == 48.0
    assert st.flow_temp_c == 53.5
    assert st.return_temp_c == 45.2
    assert st.modulation_pct == 46.5
    assert st.water_pressure_bar == 1.65
    assert st.status == "heating"


def test_fervet_client_state_and_command() -> None:
    sample = {
        "device_id": "fervet-4a2b",
        "driver": "ebus",
        "connected": True,
        "ch_enabled": False,
        "dhw_enabled": True,
        "ch_active": False,
        "dhw_active": False,
        "flame_on": False,
        "fault_active": True,
        "anti_freeze_active": False,
        "max_temp_clamped": False,
        "ch_setpoint_c": 50.0,
        "dhw_setpoint_c": 48.0,
        "max_flow_temp_c": 75.0,
        "flow_temp_c": 24.0,
        "return_temp_c": 22.0,
        "dhw_temp_c": 41.0,
        "modulation_pct": 0.0,
        "water_pressure_bar": 0.5,
        "fault_code": 22,
        "status": "fault",
    }
    session = _FakeSession(sample)
    client = FervetClient("192.168.1.77", session, port=80)

    st = asyncio.run(client.get_state())
    assert st.status == "fault"
    assert st.fault_active is True
    assert st.fault_code == 22
    assert st.water_pressure_bar == 0.5
    assert session.requests[0] == ("GET", "http://192.168.1.77:80/api/v1/state", None)

    asyncio.run(
        client.send_command({"ch_enabled": True, "ch_setpoint_c": 58.0, "dhw_setpoint_c": 50.0})
    )
    assert session.requests[1] == (
        "POST",
        "http://192.168.1.77:80/api/v1/command",
        {"ch_enabled": True, "ch_setpoint_c": 58.0, "dhw_setpoint_c": 50.0},
    )
