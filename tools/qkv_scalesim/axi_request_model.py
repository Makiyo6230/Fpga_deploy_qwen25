"""Small AXI beat/burst model used by the QKV HLS trace adapter.

This module is intentionally independent from SCALE-Sim.  SCALE-Sim models
regular GEMM operand demand, while this model consumes the address stream
generated from the HLS loop order.
"""

from __future__ import annotations

from dataclasses import dataclass
from typing import Hashable, Iterable


@dataclass(frozen=True)
class AxiRequest:
    """One logical memory request issued by the HLS loop."""

    kind: str
    byte_address: int
    bus_bytes: int
    useful_bytes: int
    logical_elements: int
    burst_group: Hashable | None = None


@dataclass(frozen=True)
class AxiPortConfig:
    """Bus properties for one logical HLS port."""

    bus_bytes: int
    burst_len: int = 1
    burst_enabled: bool = False
    beats_per_cycle: int = 1
    burst_setup_cycles: int = 0


class AxiRequestAccumulator:
    """Accumulate beat, burst and address-continuity statistics."""

    def __init__(self, config: AxiPortConfig) -> None:
        self.config = config
        self.logical_elements = 0
        self.beats = 0
        self.bursts = 0
        self.useful_bytes = 0
        self.bus_bytes = 0
        self.contiguous_beats = 0
        self.address_jumps = 0
        self._last_group: Hashable | None = None
        self._last_address: int | None = None
        self._current_burst_beats = 0

    def add(self, request: AxiRequest) -> None:
        if request.bus_bytes != self.config.bus_bytes:
            raise ValueError(
                f"{request.kind} request uses {request.bus_bytes} bytes, "
                f"but the port is configured for {self.config.bus_bytes}"
            )

        self.logical_elements += request.logical_elements
        self.beats += 1
        self.useful_bytes += request.useful_bytes
        self.bus_bytes += request.bus_bytes

        same_sequence = (
            request.burst_group == self._last_group
            and self._last_address is not None
        )
        if same_sequence:
            if request.byte_address == self._last_address + self.config.bus_bytes:
                self.contiguous_beats += 1
            else:
                self.address_jumps += 1

        if not self.config.burst_enabled:
            self.bursts += 1
            self._current_burst_beats = 1
        elif not same_sequence or request.byte_address != self._last_address + self.config.bus_bytes:
            self.bursts += 1
            self._current_burst_beats = 1
        elif self._current_burst_beats >= self.config.burst_len:
            self.bursts += 1
            self._current_burst_beats = 1
        else:
            self._current_burst_beats += 1

        self._last_group = request.burst_group
        self._last_address = request.byte_address

    def report(self) -> dict[str, int]:
        beat_cycles = (self.beats + self.config.beats_per_cycle - 1) // self.config.beats_per_cycle
        return {
            "logical_elements": self.logical_elements,
            "axi_beats": self.beats,
            "axi_bursts": self.bursts,
            "useful_bytes": self.useful_bytes,
            "bus_bytes": self.bus_bytes,
            "beat_cycles": beat_cycles,
            "burst_setup_cycles": self.bursts * self.config.burst_setup_cycles,
            "cycles": beat_cycles + self.bursts * self.config.burst_setup_cycles,
            "contiguous_beats": self.contiguous_beats,
            "address_jumps": self.address_jumps,
        }


def summarize_requests(
    requests: Iterable[AxiRequest],
    port_configs: dict[str, AxiPortConfig],
) -> dict[str, dict[str, int]]:
    """Consume an HLS request stream and return one report per port."""

    accumulators = {
        kind: AxiRequestAccumulator(config) for kind, config in port_configs.items()
    }
    for request in requests:
        try:
            accumulators[request.kind].add(request)
        except KeyError as exc:
            raise KeyError(f"no AXI port config for request kind {request.kind}") from exc
    return {kind: accumulator.report() for kind, accumulator in accumulators.items()}
