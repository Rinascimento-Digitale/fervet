"""DataUpdateCoordinator for Fervet Modulating Boiler."""

from __future__ import annotations

from datetime import timedelta
import logging

import aiohttp

from homeassistant.core import HomeAssistant
from homeassistant.helpers.update_coordinator import DataUpdateCoordinator, UpdateFailed

from .api import FervetClient, FervetState
from .const import DOMAIN, SCAN_INTERVAL_SECONDS

_LOGGER = logging.getLogger(__name__)


class FervetCoordinator(DataUpdateCoordinator[FervetState]):
    """Polls a Fervet board over local HTTP."""

    def __init__(self, hass: HomeAssistant, client: FervetClient, host: str) -> None:
        super().__init__(
            hass,
            _LOGGER,
            name=f"{DOMAIN}_{host}",
            update_interval=timedelta(seconds=SCAN_INTERVAL_SECONDS),
        )
        self.client = client
        self._host = host

    async def _async_update_data(self) -> FervetState:
        try:
            return await self.client.get_state()
        except (aiohttp.ClientError, TimeoutError, ValueError) as err:
            raise UpdateFailed(f"Error communicating with Fervet at {self._host}: {err}") from err
