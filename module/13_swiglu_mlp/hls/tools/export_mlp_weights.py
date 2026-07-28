#!/usr/bin/env python
# -*- coding: utf-8 -*-
"""
Export the SwiGLU-MLP weights of ONE Qwen2.5-0.5B-Instruct layer to raw
float32 .bin files for the Vitis HLS C testbench.

The .npy trace only stores activations, so the three weight matrices must be
read directly from the model. This script needs torch + transformers, so run
it on the machine that has the model (e.g. the GPU server that generated the
trace), then copy the three .bin files into mlp_hls/data/.

If the model is in safetensors format and torch is not available locally, use
export_mlp_weights_safetensors.py instead (no deep learning framework needed).

Weight shapes (PyTorch nn.Linear.weight, layout [out, in]):
  model.layers[L].mlp.gate_proj.weight : [I=4864, H=896]  -> w_gate.bin
  model.layers[L].mlp.up_proj.weight   : [I=4864, H=896]  -> w_up.bin
  model.layers[L].mlp.down_proj.weight : [H=896, I=4864]  -> w_down.bin

Row-major float32, no header, matching the layout assumed in swiglu_mlp.h:
  w_gate[j*H+k]=W[j][k], w_down[i*I+j]=W[i][j].

Usage:
  python export_mlp_weights.py \
      --model-path /data3/models/Qwen2.5-0.5B-Instruct \
      --layer 0 \
      --out /path/to/mlp_hls/data
"""
import argparse
from pathlib import Path

import numpy as np
import torch
from transformers import AutoModelForCausalLM


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--model-path", default="/data3/models/Qwen2.5-0.5B-Instruct")
    ap.add_argument("--layer", type=int, default=0, help="transformer layer index")
    ap.add_argument("--out", required=True, help="output dir (mlp_hls/data)")
    args = ap.parse_args()

    out = Path(args.out)
    out.mkdir(parents=True, exist_ok=True)

    # load on CPU in fp32; the 0.5B model is small enough for this
    model = AutoModelForCausalLM.from_pretrained(
        args.model_path, torch_dtype=torch.float32, local_files_only=True
    )
    mlp = model.model.layers[args.layer].mlp

    tensors = {
        "w_gate.bin": mlp.gate_proj.weight,   # [I, H]
        "w_up.bin": mlp.up_proj.weight,       # [I, H]
        "w_down.bin": mlp.down_proj.weight,   # [H, I]
    }
    for name, w in tensors.items():
        arr = w.detach().cpu().to(torch.float32).numpy()
        arr = np.ascontiguousarray(arr, dtype=np.float32)
        arr.tofile(out / name)
        print(f"layer {args.layer} {name}: shape {tuple(arr.shape)}, "
              f"{arr.size} floats -> {out / name}")

    # sanity check: gate/up must be [I,H], down must be [H,I]
    print("\nExpected: w_gate/w_up = (4864, 896), w_down = (896, 4864)")
    print(f"Done. Copy these 3 .bin into: {out}")


if __name__ == "__main__":
    main()
