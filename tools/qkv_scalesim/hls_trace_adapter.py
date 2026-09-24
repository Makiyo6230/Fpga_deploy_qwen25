"""Generate the QKV HLS address stream for the independent AXI model."""

from __future__ import annotations

from typing import Any, Iterator

try:
    from axi_request_model import AxiPortConfig, AxiRequest, summarize_requests
except ImportError:  # pragma: no cover - package-style imports
    from .axi_request_model import AxiPortConfig, AxiRequest, summarize_requests


ELEMENT_BYTES = 2  # BF16 storage
OUT_PAR = 4
PROJECTIONS = (("q", 896), ("k", 128), ("v", 128))


def _request(
    kind: str,
    element_index: int,
    bus_bytes: int,
    logical_elements: int = 1,
    burst_group: tuple[Any, ...] | None = None,
) -> AxiRequest:
    byte_address = element_index * ELEMENT_BYTES
    # An m_axi transaction is aligned to its exported bus width.  The
    # logical BF16 index remains represented by useful_bytes/logical_elements;
    # this address is the physical AXI beat address.
    byte_address -= byte_address % bus_bytes
    return AxiRequest(
        kind=kind,
        byte_address=byte_address,
        bus_bytes=bus_bytes,
        useful_bytes=logical_elements * ELEMENT_BYTES,
        logical_elements=logical_elements,
        burst_group=burst_group,
    )


def iter_projection_requests(
    t: int,
    out: int,
    projection: str,
    variant: Any,
    h: int = 896,
) -> Iterator[AxiRequest]:
    """Yield requests in the same order as ``linear_layer`` in qkv_kernel.cpp."""

    tiles = (out + OUT_PAR - 1) // OUT_PAR
    for token in range(t):
        for tile in range(tiles):
            output_base = tile * OUT_PAR
            burst_group = (projection, token, tile)
            for input_index in range(h):
                yield _request(
                    "x",
                    token * h + input_index,
                    variant.x_bus_bytes,
                    burst_group=None,
                )

                if variant.weight_pack == 1:
                    for lane in range(OUT_PAR):
                        output_channel = output_base + lane
                        yield _request(
                            "weight",
                            output_channel * h + input_index,
                            variant.weight_bus_bytes,
                            burst_group=burst_group,
                        )
                else:
                    # B1 layout is [OUT/4, H, 4].  One 64-bit word contains
                    # four adjacent BF16 output channels for this input.
                    packed_index = (tile * h + input_index) * OUT_PAR
                    yield _request(
                        "weight",
                        packed_index,
                        variant.weight_bus_bytes,
                        logical_elements=OUT_PAR,
                        burst_group=burst_group,
                    )

            for lane in range(OUT_PAR):
                output_channel = output_base + lane
                yield _request("bias", output_channel, 4)
                yield _request("output", token * out + output_channel, 4)


def _port_configs(variant: Any) -> dict[str, AxiPortConfig]:
    return {
        "x": AxiPortConfig(
            bus_bytes=variant.x_bus_bytes,
            burst_len=variant.x_burst_len,
            burst_enabled=variant.x_burst_enabled,
        ),
        "weight": AxiPortConfig(
            bus_bytes=variant.weight_bus_bytes,
            burst_len=variant.weight_burst_len,
            burst_enabled=variant.weight_burst_enabled,
        ),
        # The current HLS exports bias/output through 32-bit masters.
        "bias": AxiPortConfig(bus_bytes=4),
        "output": AxiPortConfig(bus_bytes=4),
    }


def summarize_projection(
    t: int,
    out: int,
    projection: str,
    variant: Any,
    h: int = 896,
    sample_limit: int = 8,
) -> dict[str, Any]:
    """Generate and consume one projection's concrete HLS address stream."""

    samples: list[int] = []

    def requests_with_samples() -> Iterator[AxiRequest]:
        for request in iter_projection_requests(t, out, projection, variant, h):
            if request.kind == "weight" and len(samples) < sample_limit:
                samples.append(request.byte_address)
            yield request

    by_kind = summarize_requests(requests_with_samples(), _port_configs(variant))
    tiles = (out + OUT_PAR - 1) // OUT_PAR
    logical = {kind: report["logical_elements"] for kind, report in by_kind.items()}
    beats = {kind: report["axi_beats"] for kind, report in by_kind.items()}
    bursts = {kind: report["axi_bursts"] for kind, report in by_kind.items()}
    useful = {kind: report["useful_bytes"] for kind, report in by_kind.items()}
    bus = {kind: report["bus_bytes"] for kind, report in by_kind.items()}
    memory_cycles = max(report["cycles"] for report in by_kind.values())

    return {
        "projection": projection,
        "out": out,
        "tiles": tiles,
        "macs": t * out * h,
        "memory_cycles": memory_cycles,
        "logical_elements": logical,
        "axi_beats": beats,
        "axi_bursts": bursts,
        "useful_bytes": useful,
        "bus_bytes": bus,
        "port_cycles": {kind: report["cycles"] for kind, report in by_kind.items()},
        "contiguous_beats": {
            kind: report["contiguous_beats"] for kind, report in by_kind.items()
        },
        "address_jumps": {
            kind: report["address_jumps"] for kind, report in by_kind.items()
        },
        "weight_sample_byte_addresses": samples,
        "max_weight_contiguous_bf16": variant.weight_pack,
    }


def summarize_qkv_memory(t: int, variant: Any, h: int = 896) -> dict[str, Any]:
    """Summarize Q/K/V memory traffic without materializing a trace file."""

    projections = [
        summarize_projection(t, out, name, variant, h=h)
        for name, out in PROJECTIONS
    ]
    metric_names = ("x", "weight", "bias", "output")
    aggregate = {
        "model": "hls_address_stream_plus_axi_request_model",
        "T": t,
        "variant": variant.name,
        "projections": projections,
        "memory_cycles": sum(item["memory_cycles"] for item in projections),
        "logical_elements": {
            key: sum(item["logical_elements"][key] for item in projections)
            for key in metric_names
        },
        "axi_beats": {
            key: sum(item["axi_beats"][key] for item in projections)
            for key in metric_names
        },
        "axi_bursts": {
            key: sum(item["axi_bursts"][key] for item in projections)
            for key in metric_names
        },
        "useful_bytes": {
            key: sum(item["useful_bytes"][key] for item in projections)
            for key in metric_names
        },
        "bus_bytes": {
            key: sum(item["bus_bytes"][key] for item in projections)
            for key in metric_names
        },
        "address_jumps": {
            key: sum(item["address_jumps"][key] for item in projections)
            for key in metric_names
        },
        "contiguous_beats": {
            key: sum(item["contiguous_beats"][key] for item in projections)
            for key in metric_names
        },
    }
    return aggregate
