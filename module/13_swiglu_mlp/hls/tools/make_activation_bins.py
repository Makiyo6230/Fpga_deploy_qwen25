#!/usr/bin/env python
# -*- coding: utf-8 -*-
"""
Convert the module-13 (SwiGLU MLP) activation .npy golden data into raw
float32 .bin files that the Vitis HLS C testbench can read with fread().

Handles ONLY the activations that already exist in the trace:
  input  : mlp_input_after_rmsnorm.npy      -> x.bin
  golden : mlp_gate_projection.npy          -> gold_gate.bin
           mlp_up_projection.npy            -> gold_up.bin
           mlp_silu_gate_activation.npy     -> gold_silu.bin
           mlp_silu_gate_times_up.npy       -> gold_mid.bin
           mlp_module_output.npy            -> gold_out.bin

The three weight matrices (gate/up/down_proj) are NOT in the trace; export
them with export_mlp_weights.py on the machine that has the model, or with
export_mlp_weights_safetensors.py if you only have model.safetensors.

All outputs are little-endian float32, row-major, no header, batch dim removed.

Usage (run from anywhere):
  python make_activation_bins.py \
      --trace <...>/00_prefill_full_prompt/layer_00_transformer_block \
      --out   <...>/mlp_hls/data
"""
import argparse
from pathlib import Path

import numpy as np

# golden .npy name -> output .bin name
ACT_MAP = {
    "mlp_input_after_rmsnorm": "x.bin",
    "mlp_gate_projection": "gold_gate.bin",
    "mlp_up_projection": "gold_up.bin",
    "mlp_silu_gate_activation": "gold_silu.bin",
    "mlp_silu_gate_times_up": "gold_mid.bin",
    "mlp_module_output": "gold_out.bin",
}


def main():
    # default trace dir = 00_prefill / layer_00, resolved relative to this file
    here = Path(__file__).resolve()
    default_trace = (
        here.parents[2]  # .../LLM_FPGA
        / "qwen25_0p5b_instruct_full_generation_trace"
        / "00_prefill_full_prompt"
        / "layer_00_transformer_block"
    )
    default_out = here.parents[1] / "data"  # .../mlp_hls/data

    ap = argparse.ArgumentParser()
    ap.add_argument("--trace", default=str(default_trace),
                    help="layer_XX_transformer_block dir holding the .npy files")
    ap.add_argument("--out", default=str(default_out),
                    help="output dir for the .bin files (mlp_hls/data)")
    args = ap.parse_args()

    trace = Path(args.trace)
    out = Path(args.out)
    out.mkdir(parents=True, exist_ok=True)

    for npy_name, bin_name in ACT_MAP.items():
        arr = np.load(trace / (npy_name + ".npy"))
        arr = np.squeeze(arr, axis=0)          # drop batch dim -> [T, *]
        if bin_name == "x.bin":
            # the input feeds an fp16 port (the trace is already fp16: lossless)
            arr = np.ascontiguousarray(arr, dtype=np.float16)
        else:
            # goldens stay fp32 so the testbench comparison needs no change
            arr = np.ascontiguousarray(arr, dtype=np.float32)
        arr.tofile(out / bin_name)
        print(f"{npy_name}.npy {tuple(np.load(trace/(npy_name+'.npy')).shape)} "
              f"-> {bin_name}  ({arr.shape}, {arr.size} floats)")

    print(f"\nActivation .bin written to: {out}")
    print("Still missing (export from the model): w_gate.bin w_up.bin w_down.bin")


if __name__ == "__main__":
    main()
