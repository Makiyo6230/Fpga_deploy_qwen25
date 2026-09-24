#!/usr/bin/env python3
"""Compare the current QKV HLS address stream with a 4-way packed stream.

The HLS address stream and AXI request model are independent from SCALE-Sim.
The script keeps the Qwen2.5-0.5B dimensions from module 04, optionally
consumes a real golden-trace input, runs a functional B0/B1 packing check with
deterministic weights, and can launch SCALE-Sim for the abstract GEMM part.
"""

from __future__ import annotations

import argparse
import csv
import json
import math
import subprocess
import sys
from dataclasses import asdict, dataclass
from pathlib import Path
from typing import Any

try:
    from hls_trace_adapter import summarize_qkv_memory
except ImportError:  # pragma: no cover - package-style imports
    from .hls_trace_adapter import summarize_qkv_memory


H = 896
Q_OUT = 896
K_OUT = 128
V_OUT = 128
OUT_PAR = 4
ELEMENT_BYTES = 2  # BF16 storage
DEFAULT_II_VALUES = (1, 4)
DEFAULT_CASES = (
    "00_prefill_full_prompt",
    "01_decode_token_01",
)
LAYER_DIR = "layer_00_transformer_block"
INPUT_NAME = "attention_input_after_rmsnorm.npy"
OUTPUT_NAMES = (
    "attention_q_projection.npy",
    "attention_k_projection.npy",
    "attention_v_projection.npy",
)


@dataclass(frozen=True)
class Variant:
    name: str
    weight_pack: int
    weight_bus_bytes: int
    weight_burst_len: int
    weight_burst_enabled: bool
    x_bus_bytes: int = 4
    x_burst_len: int = 1
    x_burst_enabled: bool = False


VARIANTS = (
    Variant(
        name="B0_current_hls",
        weight_pack=1,
        weight_bus_bytes=4,
        weight_burst_len=1,
        weight_burst_enabled=False,
    ),
    Variant(
        name="B1_packed_w4",
        weight_pack=OUT_PAR,
        weight_bus_bytes=8,
        weight_burst_len=16,
        weight_burst_enabled=True,
    ),
)

PROJECTIONS = (
    ("q", Q_OUT),
    ("k", K_OUT),
    ("v", V_OUT),
)


def ceil_div(value: int, divisor: int) -> int:
    return (value + divisor - 1) // divisor


def burst_count(beats_per_sequence: int, sequence_count: int, burst_len: int) -> int:
    if not beats_per_sequence or not sequence_count:
        return 0
    return sequence_count * ceil_div(beats_per_sequence, burst_len)


def projection_stats(
    t: int,
    out: int,
    variant: Variant,
    compute_ii: int,
    memory_stats: dict[str, Any] | None = None,
) -> dict[str, Any]:
    if memory_stats is not None:
        compute_cycles = t * ceil_div(out, OUT_PAR) * H * compute_ii
        report = dict(memory_stats)
        report.update(
            {
                "projection": None,
                "out": out,
                "tiles": ceil_div(out, OUT_PAR),
                "macs": t * out * H,
                "compute_cycles": compute_cycles,
                "estimated_cycles": max(compute_cycles, memory_stats["memory_cycles"]),
            }
        )
        return report

    tiles = ceil_div(out, OUT_PAR)
    x_elements = t * tiles * H
    weight_elements = t * out * H
    bias_elements = t * out
    output_elements = t * out

    # B0 issues scalar BF16 reads from the exported 32-bit master.  B1 reads
    # one packed word containing OUT_PAR BF16 values for each h iteration.
    x_beats = x_elements
    weight_beats = t * tiles * H if variant.weight_pack == OUT_PAR else weight_elements
    bias_beats = bias_elements
    output_beats = output_elements

    x_sequences = t * tiles
    weight_sequences = t * tiles
    x_bursts = (
        burst_count(H, x_sequences, variant.x_burst_len)
        if variant.x_burst_enabled
        else x_beats
    )
    weight_bursts = (
        burst_count(H, weight_sequences, variant.weight_burst_len)
        if variant.weight_burst_enabled
        else weight_beats
    )

    useful_bytes = {
        "x": x_elements * ELEMENT_BYTES,
        "weight": weight_elements * ELEMENT_BYTES,
        "bias": bias_elements * ELEMENT_BYTES,
        "output": output_elements * ELEMENT_BYTES,
    }
    bus_bytes = {
        "x": x_beats * variant.x_bus_bytes,
        "weight": weight_beats * variant.weight_bus_bytes,
        "bias": bias_beats * 4,
        "output": output_beats * 4,
    }
    memory_cycles = max(x_beats, weight_beats, bias_beats, output_beats)
    compute_cycles = t * tiles * H * compute_ii

    return {
        "projection": None,
        "out": out,
        "tiles": tiles,
        "macs": t * out * H,
        "compute_cycles": compute_cycles,
        "memory_cycles": memory_cycles,
        "estimated_cycles": max(compute_cycles, memory_cycles),
        "logical_elements": {
            "x": x_elements,
            "weight": weight_elements,
            "bias": bias_elements,
            "output": output_elements,
        },
        "axi_beats": {
            "x": x_beats,
            "weight": weight_beats,
            "bias": bias_beats,
            "output": output_beats,
        },
        "axi_bursts": {
            "x": x_bursts,
            "weight": weight_bursts,
            "bias": bias_beats,
            "output": output_beats,
        },
        "useful_bytes": useful_bytes,
        "bus_bytes": bus_bytes,
        "max_weight_contiguous_bf16": variant.weight_pack,
    }


def aggregate_stats(
    t: int,
    variant: Variant,
    compute_ii: int,
    memory_report: dict[str, Any] | None = None,
) -> dict[str, Any]:
    projections: list[dict[str, Any]] = []
    memory_by_projection = {
        item["projection"]: item
        for item in (memory_report or {}).get("projections", [])
    }
    for name, out in PROJECTIONS:
        item = projection_stats(
            t,
            out,
            variant,
            compute_ii,
            memory_by_projection.get(name),
        )
        item["projection"] = name
        projections.append(item)

    metric_names = ("x", "weight", "bias", "output")
    aggregate: dict[str, Any] = {
        "T": t,
        "variant": variant.name,
        "compute_ii": compute_ii,
        "projections": projections,
        "macs": sum(item["macs"] for item in projections),
        "compute_cycles": sum(item["compute_cycles"] for item in projections),
        "memory_cycles": sum(item["memory_cycles"] for item in projections),
        "estimated_cycles": sum(item["estimated_cycles"] for item in projections),
        "logical_elements": {key: 0 for key in metric_names},
        "axi_beats": {key: 0 for key in metric_names},
        "axi_bursts": {key: 0 for key in metric_names},
        "useful_bytes": {key: 0 for key in metric_names},
        "bus_bytes": {key: 0 for key in metric_names},
        "address_jumps": {key: 0 for key in metric_names},
        "contiguous_beats": {key: 0 for key in metric_names},
    }
    for key in aggregate["logical_elements"]:
        aggregate["logical_elements"][key] = sum(
            item["logical_elements"][key] for item in projections
        )
    for key in aggregate["axi_beats"]:
        aggregate["axi_beats"][key] = sum(item["axi_beats"][key] for item in projections)
    for key in aggregate["axi_bursts"]:
        aggregate["axi_bursts"][key] = sum(item["axi_bursts"][key] for item in projections)
    for key in aggregate["useful_bytes"]:
        aggregate["useful_bytes"][key] = sum(item["useful_bytes"][key] for item in projections)
    for key in aggregate["bus_bytes"]:
        aggregate["bus_bytes"][key] = sum(item["bus_bytes"][key] for item in projections)
    for key in aggregate["address_jumps"]:
        aggregate["address_jumps"][key] = sum(
            item.get("address_jumps", {}).get(key, 0) for item in projections
        )
    for key in aggregate["contiguous_beats"]:
        aggregate["contiguous_beats"][key] = sum(
            item.get("contiguous_beats", {}).get(key, 0) for item in projections
        )
    return aggregate


def load_golden_input(golden_root: Path, case: str):
    try:
        import numpy as np
    except ImportError as exc:  # pragma: no cover - exercised on minimal hosts
        raise RuntimeError("numpy is required for --golden-root functional checks") from exc

    input_path = golden_root / case / LAYER_DIR / INPUT_NAME
    if not input_path.exists():
        raise FileNotFoundError(input_path)
    value = np.load(input_path).astype(np.float32)
    if value.ndim != 3 or value.shape[0] != 1 or value.shape[2] != H:
        raise ValueError(f"unexpected golden input shape: {value.shape}")
    outputs: dict[str, tuple[int, ...]] = {}
    for output_name in OUTPUT_NAMES:
        output_path = golden_root / case / LAYER_DIR / output_name
        if output_path.exists():
            outputs[output_name] = tuple(np.load(output_path, mmap_mode="r").shape)
    return value.reshape(value.shape[1], H), outputs


def functional_packing_check(x, seed: int = 20260923) -> dict[str, Any]:
    import numpy as np

    rng = np.random.default_rng(seed)
    results: dict[str, Any] = {"seed": seed, "projections": {}}
    for name, out in PROJECTIONS:
        weights = (rng.standard_normal((out, H), dtype=np.float32) * 0.01).astype(np.float32)
        bias = np.zeros(out, dtype=np.float32)
        baseline = x @ weights.T + bias

        packed = weights.reshape(out // OUT_PAR, OUT_PAR, H).transpose(0, 2, 1)
        optimized = np.empty_like(baseline)
        for tile in range(out // OUT_PAR):
            optimized[:, tile * OUT_PAR : (tile + 1) * OUT_PAR] = (
                x @ packed[tile] + bias[tile * OUT_PAR : (tile + 1) * OUT_PAR]
            )

        diff = np.abs(baseline - optimized)
        results["projections"][name] = {
            "max_abs_diff": float(diff.max(initial=0.0)),
            "allclose": bool(np.allclose(baseline, optimized, rtol=1e-6, atol=1e-6)),
        }
    results["allclose"] = all(item["allclose"] for item in results["projections"].values())
    return results


def write_topology(path: Path, t: int) -> None:
    path.write_text(
        "Layer Name, M, N, K,\n"
        f"q_t{t},{t},{Q_OUT},{H},\n"
        f"k_t{t},{t},{K_OUT},{H},\n"
        f"v_t{t},{t},{V_OUT},{H},\n",
        encoding="utf-8",
    )


def write_scalesim_config(path: Path, run_name: str, bandwidth: int) -> None:
    path.write_text(
        "[general]\n"
        f"run_name = {run_name}\n\n"
        "[architecture_presets]\n"
        "ArrayHeight: 1\n"
        "ArrayWidth: 4\n"
        "IfmapSramSzkB: 64\n"
        "FilterSramSzkB: 256\n"
        "OfmapSramSzkB: 64\n"
        "IfmapOffset: 0\n"
        "FilterOffset: 10000000\n"
        "OfmapOffset: 20000000\n"
        f"Bandwidth: {bandwidth}\n"
        "Dataflow: os\n"
        "MemoryBanks: 1\n"
        "ReadRequestBuffer: 32\n"
        "WriteRequestBuffer: 32\n\n"
        "[layout]\n"
        "IfmapCustomLayout: False\n"
        "IfmapSRAMBankBandwidth: 10\n"
        "IfmapSRAMBankNum: 10\n"
        "IfmapSRAMBankPort: 2\n"
        "FilterCustomLayout: False\n"
        "FilterSRAMBankBandwidth: 10\n"
        "FilterSRAMBankNum: 10\n"
        "FilterSRAMBankPort: 2\n\n"
        "[run_presets]\n"
        "InterfaceBandwidth: USER\n",
        encoding="utf-8",
    )


def run_scalesim(
    python_executable: str,
    scalesim_root: Path,
    config: Path,
    topology: Path,
    output_dir: Path,
) -> dict[str, Any]:
    output_dir.mkdir(parents=True, exist_ok=True)
    layout = scalesim_root / "layouts" / "GEMM_mnk" / "vit_s_MK_NK.csv"
    if not layout.exists():
        layout = scalesim_root / "layouts" / "conv_nets" / "test.csv"
    command = [
        python_executable,
        "-m",
        "scalesim.scale",
        "-c",
        str(config),
        "-t",
        str(topology),
        "-l",
        str(layout),
        "-p",
        str(output_dir),
        "-i",
        "gemm",
        "-s",
        "N",
    ]
    completed = subprocess.run(
        command,
        cwd=scalesim_root,
        text=True,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        check=False,
    )
    (output_dir / "scalesim.stdout.txt").write_text(completed.stdout, encoding="utf-8")
    return {
        "command": command,
        "returncode": completed.returncode,
        "stdout": completed.stdout[-4000:],
    }


def flatten_rows(reports: list[dict[str, Any]]) -> list[dict[str, Any]]:
    rows: list[dict[str, Any]] = []
    for report in reports:
        row = {
            "case": report["case"],
            "T": report["T"],
            "variant": report["variant"],
            "compute_ii": report["compute_ii"],
            "macs": report["macs"],
            "compute_cycles": report["compute_cycles"],
            "memory_cycles": report["memory_cycles"],
            "estimated_cycles": report["estimated_cycles"],
        }
        for name in ("x", "weight", "bias", "output"):
            row[f"{name}_elements"] = report["logical_elements"][name]
            row[f"{name}_axi_beats"] = report["axi_beats"][name]
            row[f"{name}_axi_bursts"] = report["axi_bursts"][name]
            row[f"{name}_useful_bytes"] = report["useful_bytes"][name]
            row[f"{name}_bus_bytes"] = report["bus_bytes"][name]
            row[f"{name}_address_jumps"] = report.get("address_jumps", {}).get(name, 0)
            row[f"{name}_contiguous_beats"] = report.get("contiguous_beats", {}).get(name, 0)
        rows.append(row)
    return rows


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--golden-root", type=Path, default=None)
    parser.add_argument("--cases", nargs="+", default=list(DEFAULT_CASES))
    parser.add_argument("--out-dir", type=Path, default=Path("qkv_scalesim_results"))
    parser.add_argument("--ii", nargs="+", type=int, default=list(DEFAULT_II_VALUES))
    parser.add_argument("--run-scalesim", action="store_true")
    parser.add_argument("--scalesim-python", default=sys.executable)
    parser.add_argument("--scalesim-root", type=Path, default=Path.cwd())
    return parser.parse_args()


def main() -> int:
    args = parse_args()
    args.out_dir.mkdir(parents=True, exist_ok=True)
    all_reports: list[dict[str, Any]] = []
    functional_reports: dict[str, Any] = {}
    scalesim_reports: dict[str, Any] = {}
    memory_reports: dict[str, Any] = {}

    for case in args.cases:
        golden_outputs: dict[str, tuple[int, ...]] = {}
        if args.golden_root is not None:
            x, golden_outputs = load_golden_input(args.golden_root, case)
            t = int(x.shape[0])
            functional_reports[case] = {
                "input_shape": list(x.shape),
                "golden_output_shapes": {
                    key: list(value) for key, value in golden_outputs.items()
                },
                "packing_check": functional_packing_check(x),
            }
        else:
            t = 36 if "prefill" in case else 1

        case_dir = args.out_dir / case
        case_dir.mkdir(parents=True, exist_ok=True)
        topology = case_dir / "qkv_topology.csv"
        write_topology(topology, t)

        for variant in VARIANTS:
            memory_report = summarize_qkv_memory(t, variant)
            memory_reports[f"{case}/{variant.name}"] = memory_report
            variant_dir = case_dir / variant.name
            variant_dir.mkdir(parents=True, exist_ok=True)
            # II=1 is the optimistic pipeline target; II=4 reflects the
            # four-accumulator floating-point recurrence seen in the current
            # HLS report.  Keeping both prevents a fake memory-only speedup.
            for compute_ii in args.ii:
                report = aggregate_stats(t, variant, compute_ii, memory_report)
                report["case"] = case
                report["golden_outputs"] = {
                    key: list(value) for key, value in golden_outputs.items()
                }
                all_reports.append(report)

            bandwidth = 2 if variant.name == "B0_current_hls" else 4
            config = variant_dir / "scalesim.cfg"
            write_scalesim_config(config, f"{case}_{variant.name}", bandwidth)
            if args.run_scalesim:
                scalesim_reports[f"{case}/{variant.name}"] = run_scalesim(
                    args.scalesim_python,
                    args.scalesim_root,
                    config,
                    topology,
                    variant_dir / "scalesim_output",
                )

    payload = {
        "shape": {"H": H, "Q_OUT": Q_OUT, "K_OUT": K_OUT, "V_OUT": V_OUT},
        "out_par": OUT_PAR,
        "element_bytes": ELEMENT_BYTES,
        "variants": [asdict(item) for item in VARIANTS],
        "functional": functional_reports,
        "memory_reports": memory_reports,
        "reports": all_reports,
        "scalesim": scalesim_reports,
    }
    (args.out_dir / "qkv_benchmark.json").write_text(
        json.dumps(payload, indent=2), encoding="utf-8"
    )

    rows = flatten_rows(all_reports)
    with (args.out_dir / "qkv_benchmark.csv").open("w", newline="", encoding="utf-8") as handle:
        writer = csv.DictWriter(handle, fieldnames=list(rows[0].keys()))
        writer.writeheader()
        writer.writerows(rows)

    print("case,variant,ii,estimated_cycles,weight_axi_beats,weight_axi_bursts,weight_bus_bytes")
    for row in rows:
        print(
            f"{row['case']},{row['variant']},{row['compute_ii']},"
            f"{row['estimated_cycles']},{row['weight_axi_beats']},"
            f"{row['weight_axi_bursts']},{row['weight_bus_bytes']}"
        )
    if functional_reports:
        print(json.dumps({"functional": functional_reports}, indent=2))
    if scalesim_reports:
        failures = [key for key, value in scalesim_reports.items() if value["returncode"]]
        print(f"SCALESIM_FAILURES={len(failures)}")
        if failures:
            print("\n".join(failures))
        return 1 if failures else 0
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
