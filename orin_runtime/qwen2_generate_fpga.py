"""Qwen2.5-0.5B greedy inference with optional FPGA module backends.

This script keeps the full Orin-side generation flow: tokenizer, weight loading,
prefill, decode, KV cache, final RMSNorm, lm_head, and greedy token selection.
Individual module functions can be replaced by FPGA backends while the rest of
the model continues to run in PyTorch.

Tokenizer loading still uses Transformers because tokenization is CPU input
preparation, not an FPGA compute module.
"""

from __future__ import annotations

import argparse
import json
import time
from dataclasses import dataclass
from pathlib import Path

import torch
import torch.nn.functional as F

try:
    from .qwen2_module_reference import (
        Qwen2Shape,
        apply_rotary_pos_emb,
        attention_core,
        attention_output_projection,
        greedy_next_token,
        lm_head,
        project_qkv,
        residual_add,
        rmsnorm,
        set_attention_out_proj_backend,
        set_lm_head_backend,
        set_mlp_backend,
        set_qkv_projection_backend,
        set_residual_add_backend,
        set_rmsnorm_backend,
        swiglu_mlp,
    )
    from .embedding_backend import FpgaEmbeddingBackend
    from .fpga_runtime_client import FpgaRuntimeClient
    from .kv_gqa_backend import FpgaKvGqaMirror
    from .layer_tail_backend import FpgaLayerTailBackend
    from .lm_head_backend import FpgaLmHeadBackend
    from .qwen_layer_backend import FpgaQwenLayerBackend
    from .protocol import FPGA_SD_WEIGHT_KIND_RMS_FINAL, FPGA_SD_WEIGHT_KIND_RMS_INPUT, FPGA_SD_WEIGHT_KIND_RMS_POST
    from .projection_backends import FpgaAttentionOutProjBackend, FpgaQkvProjectionBackend, FpgaResidualAddBackend
    from .rmsnorm_backend import FpgaRMSNormBackend
    from .rope_qk_backends import FpgaQKSoftmaxBackend, FpgaRopeBackend
    from .swiglu_mlp_backend import FpgaSwiGLUMLPBackend
except ImportError:
    from qwen2_module_reference import (
        Qwen2Shape,
        apply_rotary_pos_emb,
        attention_core,
        attention_output_projection,
        greedy_next_token,
        lm_head,
        project_qkv,
        residual_add,
        rmsnorm,
        set_attention_out_proj_backend,
        set_lm_head_backend,
        set_mlp_backend,
        set_qkv_projection_backend,
        set_residual_add_backend,
        set_rmsnorm_backend,
        swiglu_mlp,
    )
    from embedding_backend import FpgaEmbeddingBackend
    from fpga_runtime_client import FpgaRuntimeClient
    from kv_gqa_backend import FpgaKvGqaMirror
    from layer_tail_backend import FpgaLayerTailBackend
    from lm_head_backend import FpgaLmHeadBackend
    from qwen_layer_backend import FpgaQwenLayerBackend
    from protocol import FPGA_SD_WEIGHT_KIND_RMS_FINAL, FPGA_SD_WEIGHT_KIND_RMS_INPUT, FPGA_SD_WEIGHT_KIND_RMS_POST
    from projection_backends import FpgaAttentionOutProjBackend, FpgaQkvProjectionBackend, FpgaResidualAddBackend
    from rmsnorm_backend import FpgaRMSNormBackend
    from rope_qk_backends import FpgaQKSoftmaxBackend, FpgaRopeBackend
    from swiglu_mlp_backend import FpgaSwiGLUMLPBackend


DEFAULT_PROMPT = "你好，请用一句话介绍你自己。"
DEFAULT_SYSTEM = "You are Qwen, created by Alibaba Cloud. You are a helpful assistant."
SUPPORTED_FPGA_MODULES = {
    "embedding",
    "rmsnorm",
    "kv_gqa",
    "lm_head",
    "qkv_projection",
    "rope",
    "qk_softmax",
    "attention_out_proj",
    "residual_add",
    "swiglu_mlp",
    "layer_tail",
    "qwen_layer",
}


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description="Run Qwen2.5-0.5B inference with optional FPGA module backends.")
    parser.add_argument("--model-path", default="/home/nvidia/models/Qwen2.5-0.5B-Instruct")
    parser.add_argument("--prompt", default=DEFAULT_PROMPT)
    parser.add_argument("--system", default=DEFAULT_SYSTEM)
    parser.add_argument("--max-new-tokens", type=int, default=8)
    parser.add_argument("--device", default="cuda:0")
    parser.add_argument("--dtype", choices=["float16", "bfloat16", "float32"], default="float16")
    parser.add_argument("--output-json", default=None)
    parser.add_argument(
        "--prefill-chunk-size",
        type=int,
        default=0,
        help="Split prompt prefill into chunks; 0 keeps the original full-prefill path.",
    )
    parser.add_argument(
        "--fpga-modules",
        default="none",
        help=(
            "Comma-separated modules to run on FPGA. Supported: rmsnorm,kv_gqa,lm_head,"
            "embedding,qkv_projection,rope,qk_softmax,attention_out_proj,residual_add,swiglu_mlp,layer_tail,qwen_layer. "
            "Use 'none' for pure PyTorch."
        ),
    )
    parser.add_argument("--fpga-host", default="192.168.1.10", help="Zynq PS runtime TCP server IP.")
    parser.add_argument("--fpga-port", type=int, default=50052, help="Zynq PS runtime TCP server port.")
    parser.add_argument("--fpga-timeout", type=float, default=30.0, help="FPGA request timeout in seconds.")
    parser.add_argument("--fpga-ping", action="store_true", help="Ping PS runtime before generation.")
    parser.add_argument(
        "--fpga-use-sd-weights",
        action="store_true",
        help="Use board-side SD-loaded weights for supported FPGA modules instead of uploading weights over TCP.",
    )
    parser.add_argument(
        "--fpga-preload-sd-weights",
        action="store_true",
        help="Run SD_WEIGHT_PRELOAD_ALL before generation. Use with --fpga-use-sd-weights for DDR-resident weights.",
    )
    parser.add_argument(
        "--fpga-force-sd-preload",
        action="store_true",
        help="Clear board-side SD weight cache before --fpga-preload-sd-weights, forcing a fresh SD-to-DDR reload.",
    )
    parser.add_argument(
        "--fpga-kv-gqa-protocol",
        choices=["generic", "raw-kv-gqa"],
        default="generic",
        help="KV/GQA TCP protocol. generic shares --fpga-port; raw-kv-gqa uses the old OFKVRQ01 server.",
    )
    parser.add_argument(
        "--fpga-kv-gqa-port",
        type=int,
        default=0,
        help="KV/GQA port override. 0 means --fpga-port for generic, or 50053 for raw-kv-gqa.",
    )
    parser.add_argument(
        "--fpga-kv-gqa-max-update-tokens",
        type=int,
        default=64,
        help="Max K/V tokens per FPGA KV/GQA update request.",
    )
    parser.add_argument(
        "--fpga-kv-gqa-debug-repeat",
        action="store_true",
        help="Ask KV/GQA IP to return repeated K/V debug data when cache_len <= max_update_tokens.",
    )
    parser.add_argument(
        "--fpga-rmsnorm-hidden-size",
        type=int,
        default=896,
        help="Current board-verified RMSNorm IP hidden size.",
    )
    parser.add_argument(
        "--fpga-rmsnorm-max-rows",
        type=int,
        default=36,
        help="Runtime RMSNorm max row_count per request. Match this to the PS TCP build limit.",
    )
    parser.add_argument(
        "--fpga-lm-head-hidden-size",
        type=int,
        default=896,
        help="Current board-verified LM Head IP hidden size.",
    )
    parser.add_argument(
        "--fpga-lm-head-vocab-size",
        type=int,
        default=151936,
        help="Current board-verified LM Head IP vocab size.",
    )
    parser.add_argument(
        "--fpga-lm-head-weight-chunk-bytes",
        type=int,
        default=4 * 1024 * 1024,
        help="LM Head FP16 weight upload chunk size for RUN_LM_HEAD LOAD_WEIGHT.",
    )
    parser.add_argument(
        "--fpga-lm-head-force-weight-reload",
        action="store_true",
        help="Upload LM Head weight even if the board reports a matching cached weight.",
    )
    parser.add_argument(
        "--fpga-embedding-hidden-size",
        type=int,
        default=896,
        help="Current board-verified token embedding IP hidden size.",
    )
    parser.add_argument(
        "--fpga-embedding-vocab-size",
        type=int,
        default=151936,
        help="Current board-verified token embedding IP vocab size.",
    )
    parser.add_argument(
        "--fpga-embedding-max-tokens",
        type=int,
        default=36,
        help="Runtime token embedding max token_count per request.",
    )
    parser.add_argument(
        "--fpga-embedding-weight-chunk-bytes",
        type=int,
        default=4 * 1024 * 1024,
        help="Embedding FP16 weight upload chunk size for RUN_EMBEDDING LOAD_WEIGHT.",
    )
    parser.add_argument(
        "--fpga-embedding-force-weight-reload",
        action="store_true",
        help="Upload embedding weight even if the board reports a matching cached weight.",
    )
    parser.add_argument(
        "--fpga-projection-max-rows",
        type=int,
        default=36,
        help="Current board-verified Module04/10/11 max row_count per request.",
    )
    parser.add_argument(
        "--fpga-swiglu-mlp-layers",
        default="0",
        help="SwiGLU MLP layers to offload: 'all' or comma-separated layer indices. Default offloads layer 0 only.",
    )
    parser.add_argument(
        "--fpga-swiglu-mlp-max-rows",
        type=int,
        default=36,
        help="Current board-verified SwiGLU MLP max row_count per request.",
    )
    parser.add_argument(
        "--fpga-layer-tail-max-rows",
        type=int,
        default=36,
        help="Current board-verified RUN_QWEN_LAYER layer-tail max row_count per request.",
    )
    parser.add_argument(
        "--fpga-qwen-layer-send-rope",
        action="store_true",
        help="For qwen_layer, send cos/sin in every request instead of using SD-preloaded board RoPE tables.",
    )
    parser.add_argument(
        "--debug-logits-topk",
        type=int,
        default=0,
        help="Include final-step top-k logits in the output JSON for numerical ablation.",
    )
    return parser.parse_args()


def resolve_dtype(name: str) -> torch.dtype:
    if name == "float16":
        return torch.float16
    if name == "bfloat16":
        return torch.bfloat16
    if name == "float32":
        return torch.float32
    raise ValueError(f"Unsupported dtype: {name}")


def parse_fpga_modules(value: str) -> set[str]:
    normalized = value.strip().lower()
    if normalized in {"", "none", "cpu", "torch", "pytorch"}:
        return set()
    modules = {item.strip().lower() for item in normalized.split(",") if item.strip()}
    unsupported = sorted(modules - SUPPORTED_FPGA_MODULES)
    if unsupported:
        supported = ", ".join(sorted(SUPPORTED_FPGA_MODULES))
        raise ValueError(f"Unsupported FPGA modules: {unsupported}. Currently supported: {supported}")
    return modules


def resolve_kv_gqa_port(args: argparse.Namespace) -> int:
    if args.fpga_kv_gqa_port > 0:
        return args.fpga_kv_gqa_port
    if args.fpga_kv_gqa_protocol == "generic":
        return args.fpga_port
    return 50053


def configure_fpga_backends(
    args: argparse.Namespace,
) -> tuple[
    set[str],
    FpgaRMSNormBackend | None,
    FpgaEmbeddingBackend | None,
    FpgaKvGqaMirror | None,
    FpgaLmHeadBackend | None,
    FpgaQkvProjectionBackend | None,
    FpgaRopeBackend | None,
    FpgaQKSoftmaxBackend | None,
    FpgaAttentionOutProjBackend | None,
    FpgaResidualAddBackend | None,
    FpgaSwiGLUMLPBackend | None,
    FpgaLayerTailBackend | None,
    FpgaQwenLayerBackend | None,
]:
    modules = parse_fpga_modules(args.fpga_modules)
    set_rmsnorm_backend(None)
    set_lm_head_backend(None)
    set_qkv_projection_backend(None)
    set_attention_out_proj_backend(None)
    set_residual_add_backend(None)
    set_mlp_backend(None)
    rmsnorm_backend = None
    embedding_backend = None
    kv_gqa_mirror = None
    lm_head_backend = None
    qkv_backend = None
    rope_backend = None
    qk_softmax_backend = None
    attention_out_backend = None
    residual_add_backend = None
    swiglu_mlp_backend = None
    layer_tail_backend = None
    qwen_layer_backend = None
    generic_ping_done = False
    if "rmsnorm" in modules:
        rmsnorm_backend = FpgaRMSNormBackend(
            args.fpga_host,
            args.fpga_port,
            args.fpga_timeout,
            hidden_size=args.fpga_rmsnorm_hidden_size,
            max_rows=args.fpga_rmsnorm_max_rows,
            use_sd_weight=args.fpga_use_sd_weights,
        )
        if args.fpga_ping:
            rmsnorm_backend.client.ping()
            generic_ping_done = True
        set_rmsnorm_backend(rmsnorm_backend)
    if "embedding" in modules:
        embedding_backend = FpgaEmbeddingBackend(
            args.fpga_host,
            args.fpga_port,
            args.fpga_timeout,
            hidden_size=args.fpga_embedding_hidden_size,
            vocab_size=args.fpga_embedding_vocab_size,
            max_tokens=args.fpga_embedding_max_tokens,
            weight_chunk_bytes=args.fpga_embedding_weight_chunk_bytes,
            force_weight_reload=args.fpga_embedding_force_weight_reload,
            use_sd_weight=args.fpga_use_sd_weights,
        )
        if args.fpga_ping and not generic_ping_done:
            embedding_backend.ping()
            generic_ping_done = True
    if "kv_gqa" in modules:
        kv_gqa_mirror = FpgaKvGqaMirror(
            host=args.fpga_host,
            port=resolve_kv_gqa_port(args),
            timeout=args.fpga_timeout,
            protocol=args.fpga_kv_gqa_protocol,
            max_update_tokens=args.fpga_kv_gqa_max_update_tokens,
            debug_repeat=args.fpga_kv_gqa_debug_repeat,
        )
        if args.fpga_ping and args.fpga_kv_gqa_protocol == "generic" and not (
            generic_ping_done
            and (resolve_kv_gqa_port(args) == args.fpga_port)
        ):
            kv_gqa_mirror.client.ping()
            generic_ping_done = True
    if "lm_head" in modules:
        lm_head_backend = FpgaLmHeadBackend(
            args.fpga_host,
            args.fpga_port,
            args.fpga_timeout,
            hidden_size=args.fpga_lm_head_hidden_size,
            vocab_size=args.fpga_lm_head_vocab_size,
            weight_chunk_bytes=args.fpga_lm_head_weight_chunk_bytes,
            force_weight_reload=args.fpga_lm_head_force_weight_reload,
            use_sd_weight=args.fpga_use_sd_weights,
        )
        if args.fpga_ping and not generic_ping_done:
            lm_head_backend.client.ping()
            generic_ping_done = True
        set_lm_head_backend(lm_head_backend)
    if "qkv_projection" in modules:
        qkv_backend = FpgaQkvProjectionBackend(
            args.fpga_host,
            args.fpga_port,
            args.fpga_timeout,
            max_rows=args.fpga_projection_max_rows,
            use_sd_weight=args.fpga_use_sd_weights,
        )
        if args.fpga_ping and not generic_ping_done:
            qkv_backend.client.ping()
            generic_ping_done = True
        set_qkv_projection_backend(qkv_backend)
    if "rope" in modules:
        rope_backend = FpgaRopeBackend(
            args.fpga_host,
            args.fpga_port,
            args.fpga_timeout,
            num_heads=14,
            num_kv_heads=2,
            head_dim=64,
        )
        if args.fpga_ping and not generic_ping_done:
            rope_backend.client.ping()
            generic_ping_done = True
    if "qk_softmax" in modules:
        qk_softmax_backend = FpgaQKSoftmaxBackend(
            args.fpga_host,
            args.fpga_port,
            args.fpga_timeout,
            num_heads=14,
            num_kv_heads=2,
            head_dim=64,
            fixed_cache_len=64,
        )
        if args.fpga_ping and not generic_ping_done:
            qk_softmax_backend.client.ping()
            generic_ping_done = True
    if "attention_out_proj" in modules:
        attention_out_backend = FpgaAttentionOutProjBackend(
            args.fpga_host,
            args.fpga_port,
            args.fpga_timeout,
            max_rows=args.fpga_projection_max_rows,
            use_sd_weight=args.fpga_use_sd_weights,
        )
        if args.fpga_ping and not generic_ping_done:
            attention_out_backend.client.ping()
            generic_ping_done = True
        set_attention_out_proj_backend(attention_out_backend)
    if "residual_add" in modules:
        residual_add_backend = FpgaResidualAddBackend(
            args.fpga_host,
            args.fpga_port,
            args.fpga_timeout,
            max_rows=args.fpga_projection_max_rows,
        )
        if args.fpga_ping and not generic_ping_done:
            residual_add_backend.client.ping()
            generic_ping_done = True
        set_residual_add_backend(residual_add_backend)
    if "swiglu_mlp" in modules:
        swiglu_mlp_backend = FpgaSwiGLUMLPBackend(
            host=args.fpga_host,
            port=args.fpga_port,
            timeout=args.fpga_timeout,
            fpga_layers=args.fpga_swiglu_mlp_layers,
            max_rows=args.fpga_swiglu_mlp_max_rows,
            use_sd_weight=args.fpga_use_sd_weights,
        )
        if args.fpga_ping and not generic_ping_done:
            swiglu_mlp_backend.client.ping()
            generic_ping_done = True
        set_mlp_backend(swiglu_mlp_backend)
    if "layer_tail" in modules:
        layer_tail_backend = FpgaLayerTailBackend(
            host=args.fpga_host,
            port=args.fpga_port,
            timeout=args.fpga_timeout,
            max_rows=args.fpga_layer_tail_max_rows,
            use_sd_weight=args.fpga_use_sd_weights,
        )
        if args.fpga_ping and not generic_ping_done:
            layer_tail_backend.client.ping()
            generic_ping_done = True
    if "qwen_layer" in modules:
        qwen_layer_backend = FpgaQwenLayerBackend(
            host=args.fpga_host,
            port=args.fpga_port,
            timeout=args.fpga_timeout,
            max_rows=args.fpga_layer_tail_max_rows,
            use_sd_weight=args.fpga_use_sd_weights,
            use_board_rope=not args.fpga_qwen_layer_send_rope,
        )
        if args.fpga_ping and not generic_ping_done:
            qwen_layer_backend.client.ping()
            generic_ping_done = True
    return (
        modules,
        rmsnorm_backend,
        embedding_backend,
        kv_gqa_mirror,
        lm_head_backend,
        qkv_backend,
        rope_backend,
        qk_softmax_backend,
        attention_out_backend,
        residual_add_backend,
        swiglu_mlp_backend,
        layer_tail_backend,
        qwen_layer_backend,
    )


def load_config(model_path: Path) -> dict:
    return json.loads((model_path / "config.json").read_text(encoding="utf-8"))


def load_weights(model_path: Path, device: torch.device, dtype: torch.dtype) -> dict[str, torch.Tensor]:
    from safetensors.torch import load_file

    weights = load_file(str(model_path / "model.safetensors"), device="cpu")
    return {name: tensor.to(device=device, dtype=dtype) for name, tensor in weights.items()}


def make_shape(config: dict) -> Qwen2Shape:
    return Qwen2Shape(
        hidden_size=int(config["hidden_size"]),
        num_attention_heads=int(config["num_attention_heads"]),
        num_key_value_heads=int(config["num_key_value_heads"]),
        head_dim=int(config.get("head_dim", config["hidden_size"] // config["num_attention_heads"])),
        vocab_size=int(config["vocab_size"]),
    )


def rotary_cos_sin(
    position_ids: torch.Tensor,
    head_dim: int,
    rope_theta: float,
    dtype: torch.dtype,
    device: torch.device,
) -> tuple[torch.Tensor, torch.Tensor]:
    inv_freq = 1.0 / (rope_theta ** (torch.arange(0, head_dim, 2, device=device, dtype=torch.float32) / head_dim))
    freqs = torch.einsum("bs,d->bsd", position_ids.to(torch.float32), inv_freq)
    emb = torch.cat((freqs, freqs), dim=-1)
    return emb.cos().to(dtype=dtype), emb.sin().to(dtype=dtype)


def causal_mask(
    q_len: int,
    kv_len: int,
    device: torch.device,
    dtype: torch.dtype,
) -> torch.Tensor | None:
    if q_len == 1:
        return None
    mask = torch.full((q_len, kv_len), torch.finfo(dtype).min, device=device, dtype=dtype)
    past_len = kv_len - q_len
    query_positions = torch.arange(q_len, device=device).unsqueeze(1) + past_len
    key_positions = torch.arange(kv_len, device=device).unsqueeze(0)
    mask = mask.masked_fill(key_positions <= query_positions, 0)
    return mask.view(1, 1, q_len, kv_len)


@dataclass
class StaticKVCache:
    keys: list[torch.Tensor]
    values: list[torch.Tensor]
    cache_len: int
    max_seq_len: int

    def write(
        self,
        layer_idx: int,
        key: torch.Tensor,
        value: torch.Tensor,
        start: int,
        end: int,
    ) -> tuple[torch.Tensor, torch.Tensor]:
        if end > self.max_seq_len:
            raise ValueError(f"KV cache capacity exceeded: end={end}, max_seq_len={self.max_seq_len}")
        self.keys[layer_idx][:, :, start:end, :].copy_(key)
        self.values[layer_idx][:, :, start:end, :].copy_(value)
        return self.keys[layer_idx][:, :, :end, :], self.values[layer_idx][:, :, :end, :]


def make_static_kv_cache(
    batch_size: int,
    max_seq_len: int,
    num_layers: int,
    shape: Qwen2Shape,
    device: torch.device,
    dtype: torch.dtype,
) -> StaticKVCache:
    keys = [
        torch.empty(batch_size, shape.num_key_value_heads, max_seq_len, shape.head_dim, device=device, dtype=dtype)
        for _ in range(num_layers)
    ]
    values = [
        torch.empty(batch_size, shape.num_key_value_heads, max_seq_len, shape.head_dim, device=device, dtype=dtype)
        for _ in range(num_layers)
    ]
    return StaticKVCache(keys=keys, values=values, cache_len=0, max_seq_len=max_seq_len)


def logits_topk_summary(logits: torch.Tensor, k: int) -> list[dict[str, int | float]]:
    if k <= 0:
        return []
    final_logits = logits[:, -1, :].detach().to(device="cpu", dtype=torch.float32)
    topk = min(int(k), int(final_logits.shape[-1]))
    scores, indices = torch.topk(final_logits[0], k=topk)
    return [
        {"token_id": int(token_id), "score": float(score)}
        for token_id, score in zip(indices.tolist(), scores.tolist())
    ]


def decoder_layer(
    hidden_states: torch.Tensor,
    layer_idx: int,
    weights: dict[str, torch.Tensor],
    shape: Qwen2Shape,
    config: dict,
    position_ids: torch.Tensor,
    kv_cache: StaticKVCache,
    cache_start: int,
    cache_end: int,
    kv_gqa_mirror: FpgaKvGqaMirror | None = None,
    rope_backend: FpgaRopeBackend | None = None,
    qk_softmax_backend: FpgaQKSoftmaxBackend | None = None,
    layer_tail_backend: FpgaLayerTailBackend | None = None,
) -> torch.Tensor:
    prefix = f"model.layers.{layer_idx}"
    eps = float(config["rms_norm_eps"])
    rope_theta = float(config["rope_theta"])

    residual = hidden_states
    hidden_states = rmsnorm(
        hidden_states,
        weights[f"{prefix}.input_layernorm.weight"],
        eps,
        layer_index=layer_idx,
        weight_kind=FPGA_SD_WEIGHT_KIND_RMS_INPUT,
    )

    query, key, value = project_qkv(
        hidden_states,
        weights[f"{prefix}.self_attn.q_proj.weight"],
        weights[f"{prefix}.self_attn.k_proj.weight"],
        weights[f"{prefix}.self_attn.v_proj.weight"],
        weights.get(f"{prefix}.self_attn.q_proj.bias"),
        weights.get(f"{prefix}.self_attn.k_proj.bias"),
        weights.get(f"{prefix}.self_attn.v_proj.bias"),
        shape,
        layer_index=layer_idx,
    )
    cos, sin = rotary_cos_sin(position_ids, shape.head_dim, rope_theta, hidden_states.dtype, hidden_states.device)
    if rope_backend is not None:
        query, key = rope_backend(query, key, cos, sin)
    else:
        query, key = apply_rotary_pos_emb(query, key, cos, sin)

    if kv_gqa_mirror is not None:
        need_kv_debug_repeat = bool(kv_gqa_mirror.debug_repeat or qk_softmax_backend is None)
        kv_gqa_mirror.update(key, value, layer_idx, cache_start, debug_repeat=need_kv_debug_repeat)
        key, value = kv_cache.write(layer_idx, key, value, cache_start, cache_end)
        if need_kv_debug_repeat:
            if kv_gqa_mirror.last_repeated_key is None or kv_gqa_mirror.last_repeated_value is None:
                raise RuntimeError("KV/GQA FPGA path did not return repeated K/V for attention")
            attention_key = kv_gqa_mirror.last_repeated_key.to(device=hidden_states.device, dtype=hidden_states.dtype)
            attention_value = kv_gqa_mirror.last_repeated_value.to(device=hidden_states.device, dtype=hidden_states.dtype)
            if attention_key.shape[2] != cache_end or attention_value.shape[2] != cache_end:
                raise RuntimeError(
                    f"KV/GQA FPGA cache length mismatch: K={attention_key.shape[2]} V={attention_value.shape[2]} expected={cache_end}"
                )
            attention_num_kv_heads = shape.num_attention_heads
        else:
            attention_key = key
            attention_value = value
            attention_num_kv_heads = shape.num_key_value_heads
    else:
        key, value = kv_cache.write(layer_idx, key, value, cache_start, cache_end)
        attention_key = key
        attention_value = value
        attention_num_kv_heads = shape.num_key_value_heads

    context = qk_softmax_backend(query, key, value) if qk_softmax_backend is not None else None
    if context is None:
        mask = causal_mask(query.shape[2], attention_key.shape[2], hidden_states.device, hidden_states.dtype)
        _, _, _, _, context = attention_core(
            query,
            attention_key,
            attention_value,
            mask,
            shape.num_attention_heads,
            attention_num_kv_heads,
        )
    if layer_tail_backend is not None:
        return layer_tail_backend(
            layer_index=layer_idx,
            residual=residual,
            context=context,
            eps=eps,
        )
    attn_output = attention_output_projection(
        context,
        weights[f"{prefix}.self_attn.o_proj.weight"],
        weights.get(f"{prefix}.self_attn.o_proj.bias"),
        layer_index=layer_idx,
    )
    hidden_states = residual_add(residual, attn_output)

    residual = hidden_states
    hidden_states = rmsnorm(
        hidden_states,
        weights[f"{prefix}.post_attention_layernorm.weight"],
        eps,
        layer_index=layer_idx,
        weight_kind=FPGA_SD_WEIGHT_KIND_RMS_POST,
    )
    _, _, _, _, mlp_output = swiglu_mlp(
        hidden_states,
        weights[f"{prefix}.mlp.gate_proj.weight"],
        weights[f"{prefix}.mlp.up_proj.weight"],
        weights[f"{prefix}.mlp.down_proj.weight"],
        layer_index=layer_idx,
    )
    hidden_states = residual_add(residual, mlp_output)
    return hidden_states


def qwen2_forward(
    input_ids: torch.Tensor,
    weights: dict[str, torch.Tensor],
    shape: Qwen2Shape,
    config: dict,
    position_ids: torch.Tensor,
    kv_cache: StaticKVCache,
    logits_mode: str = "all",
    embedding_backend: FpgaEmbeddingBackend | None = None,
    kv_gqa_mirror: FpgaKvGqaMirror | None = None,
    rope_backend: FpgaRopeBackend | None = None,
    qk_softmax_backend: FpgaQKSoftmaxBackend | None = None,
    layer_tail_backend: FpgaLayerTailBackend | None = None,
    qwen_layer_backend: FpgaQwenLayerBackend | None = None,
) -> tuple[torch.Tensor | None, StaticKVCache]:
    if logits_mode not in {"all", "last", "none"}:
        raise ValueError(f"Unsupported logits_mode: {logits_mode}")

    hidden_states = (
        embedding_backend(input_ids, weights["model.embed_tokens.weight"])
        if embedding_backend is not None
        else F.embedding(input_ids, weights["model.embed_tokens.weight"])
    )
    num_layers = int(config["num_hidden_layers"])
    q_len = input_ids.shape[1]
    cache_start = kv_cache.cache_len
    cache_end = cache_start + q_len

    if qwen_layer_backend is not None:
        if qwen_layer_backend.use_board_rope:
            cos = None
            sin = None
        else:
            cos, sin = rotary_cos_sin(
                position_ids,
                shape.head_dim,
                float(config["rope_theta"]),
                hidden_states.dtype,
                hidden_states.device,
            )
        hidden_states = qwen_layer_backend.run_stack(
            hidden_states,
            num_layers=num_layers,
            cos=cos,
            sin=sin,
            eps=float(config["rms_norm_eps"]),
            cache_start=cache_start,
            cache_end=cache_end,
        )
    else:
        for layer_idx in range(num_layers):
            hidden_states = decoder_layer(
                hidden_states,
                layer_idx,
                weights,
                shape,
                config,
                position_ids,
                kv_cache,
                cache_start,
                cache_end,
                kv_gqa_mirror,
                rope_backend,
                qk_softmax_backend,
                layer_tail_backend,
            )

    kv_cache.cache_len = cache_end
    if logits_mode == "none":
        return None, kv_cache
    if logits_mode == "last":
        hidden_states = hidden_states[:, -1:, :]
    hidden_states = rmsnorm(
        hidden_states,
        weights["model.norm.weight"],
        float(config["rms_norm_eps"]),
        layer_index=0,
        weight_kind=FPGA_SD_WEIGHT_KIND_RMS_FINAL,
    )
    logits = lm_head(hidden_states, weights["model.embed_tokens.weight"])
    return logits, kv_cache


def run_prefill(
    input_ids: torch.Tensor,
    weights: dict[str, torch.Tensor],
    shape: Qwen2Shape,
    config: dict,
    kv_cache: StaticKVCache,
    chunk_size: int,
    embedding_backend: FpgaEmbeddingBackend | None = None,
    kv_gqa_mirror: FpgaKvGqaMirror | None = None,
    rope_backend: FpgaRopeBackend | None = None,
    qk_softmax_backend: FpgaQKSoftmaxBackend | None = None,
    layer_tail_backend: FpgaLayerTailBackend | None = None,
    qwen_layer_backend: FpgaQwenLayerBackend | None = None,
) -> tuple[torch.Tensor, StaticKVCache]:
    seq_len = input_ids.shape[1]
    if chunk_size <= 0 or chunk_size >= seq_len:
        position_ids = torch.arange(seq_len, device=input_ids.device, dtype=torch.long).unsqueeze(0)
        logits, kv_cache = qwen2_forward(
            input_ids,
            weights,
            shape,
            config,
            position_ids,
            kv_cache,
            logits_mode="last",
            embedding_backend=embedding_backend,
            kv_gqa_mirror=kv_gqa_mirror,
            rope_backend=rope_backend,
            qk_softmax_backend=qk_softmax_backend,
            layer_tail_backend=layer_tail_backend,
            qwen_layer_backend=qwen_layer_backend,
        )
        if logits is None:
            raise RuntimeError("full prefill unexpectedly returned no logits")
        return logits, kv_cache

    logits = None
    for start in range(0, seq_len, chunk_size):
        end = min(start + chunk_size, seq_len)
        chunk_input_ids = input_ids[:, start:end]
        position_ids = torch.arange(start, end, device=input_ids.device, dtype=torch.long).unsqueeze(0)
        logits, kv_cache = qwen2_forward(
            chunk_input_ids,
            weights,
            shape,
            config,
            position_ids,
            kv_cache,
            logits_mode="last" if end == seq_len else "none",
            embedding_backend=embedding_backend,
            kv_gqa_mirror=kv_gqa_mirror,
            rope_backend=rope_backend,
            qk_softmax_backend=qk_softmax_backend,
            layer_tail_backend=layer_tail_backend,
            qwen_layer_backend=qwen_layer_backend,
        )

    if logits is None:
        raise RuntimeError("chunked prefill produced no logits")
    return logits, kv_cache


def main() -> None:
    args = parse_args()
    model_path = Path(args.model_path)
    device = torch.device(args.device)
    dtype = resolve_dtype(args.dtype)
    (
        fpga_modules,
        rmsnorm_backend,
        embedding_backend,
        kv_gqa_mirror,
        lm_head_backend,
        qkv_backend,
        rope_backend,
        qk_softmax_backend,
        attention_out_backend,
        residual_add_backend,
        swiglu_mlp_backend,
        layer_tail_backend,
        qwen_layer_backend,
    ) = configure_fpga_backends(args)

    from transformers import AutoTokenizer

    tokenizer = AutoTokenizer.from_pretrained(str(model_path), local_files_only=True)
    messages = [
        {"role": "system", "content": args.system},
        {"role": "user", "content": args.prompt},
    ]
    chat_text = tokenizer.apply_chat_template(messages, tokenize=False, add_generation_prompt=True)
    model_inputs = tokenizer([chat_text], return_tensors="pt")
    input_ids = model_inputs.input_ids.to(device)
    fpga_kv_gqa_max_cache_len = input_ids.shape[1] + max(args.max_new_tokens - 1, 0)
    if kv_gqa_mirror is not None and fpga_kv_gqa_max_cache_len > args.fpga_kv_gqa_max_update_tokens:
        raise RuntimeError(
            "KV/GQA FPGA attention path currently requires total cache_len "
            f"<= {args.fpga_kv_gqa_max_update_tokens}, got {fpga_kv_gqa_max_cache_len}"
        )
    if qwen_layer_backend is not None and fpga_kv_gqa_max_cache_len > qwen_layer_backend.max_cache_len:
        raise RuntimeError(
            "RUN_QWEN_FULL_LAYER path currently requires total cache_len "
            f"<= {qwen_layer_backend.max_cache_len}, got {fpga_kv_gqa_max_cache_len}"
        )

    config = load_config(model_path)
    shape = make_shape(config)

    load_start = time.time()
    weights = load_weights(model_path, device, dtype)
    load_seconds = time.time() - load_start
    sd_preload_status = None
    sd_preload_seconds = None
    if fpga_modules and args.fpga_use_sd_weights and args.fpga_preload_sd_weights:
        sd_preload_start = time.time()
        sd_client = FpgaRuntimeClient(
            host=args.fpga_host,
            port=args.fpga_port,
            timeout=args.fpga_timeout,
        )
        if args.fpga_force_sd_preload:
            sd_client.sd_weight_clear_cache()
        sd_preload_status = sd_client.sd_weight_preload_all()
        sd_preload_seconds = time.time() - sd_preload_start

    generated_ids: list[int] = []
    next_token = None
    kv_cache = make_static_kv_cache(
        input_ids.shape[0],
        input_ids.shape[1] + args.max_new_tokens,
        int(config["num_hidden_layers"]),
        shape,
        device,
        dtype,
    )

    generate_start = time.time()
    with torch.no_grad():
        logits, kv_cache = run_prefill(
            input_ids,
            weights,
            shape,
            config,
            kv_cache,
            args.prefill_chunk_size,
            embedding_backend=embedding_backend,
            kv_gqa_mirror=kv_gqa_mirror,
            rope_backend=rope_backend,
            qk_softmax_backend=qk_softmax_backend,
            layer_tail_backend=layer_tail_backend,
            qwen_layer_backend=qwen_layer_backend,
        )
        next_token = greedy_next_token(logits).view(1, 1)
        generated_ids.append(int(next_token.item()))
        debug_prefill_topk = logits_topk_summary(logits, args.debug_logits_topk)

        for step_index in range(1, args.max_new_tokens):
            position_ids = torch.tensor([[input_ids.shape[1] + step_index - 1]], device=device, dtype=torch.long)
            logits, kv_cache = qwen2_forward(
                next_token,
                weights,
                shape,
                config,
                position_ids,
                kv_cache,
                embedding_backend=embedding_backend,
                kv_gqa_mirror=kv_gqa_mirror,
                rope_backend=rope_backend,
                qk_softmax_backend=qk_softmax_backend,
                layer_tail_backend=layer_tail_backend,
                qwen_layer_backend=qwen_layer_backend,
            )
            next_token = greedy_next_token(logits).view(1, 1)
            generated_ids.append(int(next_token.item()))
        debug_final_topk = logits_topk_summary(logits, args.debug_logits_topk)

    generate_seconds = time.time() - generate_start
    response = tokenizer.decode(generated_ids, skip_special_tokens=True)
    generated_tokens = tokenizer.convert_ids_to_tokens(generated_ids)
    metadata = {
        "model_path": str(model_path),
        "prompt": args.prompt,
        "messages": messages,
        "chat_text": chat_text,
        "input_token_count": int(input_ids.shape[1]),
        "input_ids": input_ids[0].detach().cpu().tolist(),
        "generated_token_count": len(generated_ids),
        "generated_ids": generated_ids,
        "generated_tokens": generated_tokens,
        "response": response,
        "debug_prefill_logits_topk": debug_prefill_topk if args.debug_logits_topk > 0 else None,
        "debug_final_logits_topk": debug_final_topk if args.debug_logits_topk > 0 else None,
        "load_seconds": round(load_seconds, 4),
        "generate_seconds": round(generate_seconds, 4),
        "tokens_per_second": round(len(generated_ids) / generate_seconds, 4) if generate_seconds > 0 else None,
        "dtype": args.dtype,
        "fpga_modules": sorted(fpga_modules),
        "fpga_host": args.fpga_host if fpga_modules else None,
        "fpga_port": args.fpga_port if fpga_modules else None,
        "fpga_runtime_protocol": "generic" if fpga_modules else None,
        "fpga_use_sd_weights": args.fpga_use_sd_weights if fpga_modules else None,
        "fpga_preload_sd_weights": args.fpga_preload_sd_weights if fpga_modules else None,
        "fpga_force_sd_preload": args.fpga_force_sd_preload if fpga_modules else None,
        "fpga_sd_preload_seconds": round(sd_preload_seconds, 4) if sd_preload_seconds is not None else None,
        "fpga_sd_preload_status": sd_preload_status,
        "fpga_embedding_protocol": "OFQWNRQ1/RUN_EMBEDDING" if "embedding" in fpga_modules else None,
        "fpga_embedding_hidden_size": args.fpga_embedding_hidden_size if "embedding" in fpga_modules else None,
        "fpga_embedding_vocab_size": args.fpga_embedding_vocab_size if "embedding" in fpga_modules else None,
        "fpga_embedding_max_tokens": args.fpga_embedding_max_tokens if "embedding" in fpga_modules else None,
        "fpga_embedding_weight_chunk_bytes": (
            args.fpga_embedding_weight_chunk_bytes if "embedding" in fpga_modules else None
        ),
        "fpga_embedding_force_weight_reload": (
            args.fpga_embedding_force_weight_reload if "embedding" in fpga_modules else None
        ),
        "fpga_embedding_summary": embedding_backend.summary() if embedding_backend is not None else None,
        "fpga_rmsnorm_protocol": (
            "OFQWNRQ1/RUN_RMSNORM"
            if "rmsnorm" in fpga_modules
            else None
        ),
        "fpga_rmsnorm_hidden_size": args.fpga_rmsnorm_hidden_size if "rmsnorm" in fpga_modules else None,
        "fpga_rmsnorm_max_rows": args.fpga_rmsnorm_max_rows if "rmsnorm" in fpga_modules else None,
        "fpga_rmsnorm_summary": rmsnorm_backend.summary() if rmsnorm_backend is not None else None,
        "fpga_kv_gqa_protocol": (
            "OFQWNRQ1/RUN_KV_CACHE_UPDATE"
            if "kv_gqa" in fpga_modules and args.fpga_kv_gqa_protocol == "generic"
            else "OFKVRQ01/OFKVRP01"
            if "kv_gqa" in fpga_modules
            else None
        ),
        "fpga_kv_gqa_port": resolve_kv_gqa_port(args) if "kv_gqa" in fpga_modules else None,
        "fpga_kv_gqa_max_update_tokens": (
            args.fpga_kv_gqa_max_update_tokens if "kv_gqa" in fpga_modules else None
        ),
        "fpga_kv_gqa_configured_debug_repeat": (
            args.fpga_kv_gqa_debug_repeat if "kv_gqa" in fpga_modules else None
        ),
        "fpga_kv_gqa_debug_repeat": (
            kv_gqa_mirror.last_debug_repeat if kv_gqa_mirror is not None else None
        ),
        "fpga_kv_gqa_attention_source": (
            "fpga_repeated_kv"
            if kv_gqa_mirror is not None and kv_gqa_mirror.last_debug_repeat
            else "board_cache_update_only"
            if kv_gqa_mirror is not None
            else None
        ),
        "fpga_kv_gqa_summary": kv_gqa_mirror.summary() if kv_gqa_mirror is not None else None,
        "fpga_lm_head_protocol": "OFQWNRQ1/RUN_LM_HEAD" if "lm_head" in fpga_modules else None,
        "fpga_lm_head_hidden_size": args.fpga_lm_head_hidden_size if "lm_head" in fpga_modules else None,
        "fpga_lm_head_vocab_size": args.fpga_lm_head_vocab_size if "lm_head" in fpga_modules else None,
        "fpga_lm_head_weight_chunk_bytes": (
            args.fpga_lm_head_weight_chunk_bytes if "lm_head" in fpga_modules else None
        ),
        "fpga_lm_head_force_weight_reload": (
            args.fpga_lm_head_force_weight_reload if "lm_head" in fpga_modules else None
        ),
        "fpga_lm_head_summary": lm_head_backend.summary() if lm_head_backend is not None else None,
        "fpga_qkv_projection_protocol": (
            "OFQWNRQ1/RUN_QKV_PROJECTION" if "qkv_projection" in fpga_modules else None
        ),
        "fpga_rope_protocol": "OFQWNRQ1/RUN_ROPE" if "rope" in fpga_modules else None,
        "fpga_rope_summary": rope_backend.summary() if rope_backend is not None else None,
        "fpga_qk_softmax_protocol": "OFQWNRQ1/RUN_QK_SOFTMAX" if "qk_softmax" in fpga_modules else None,
        "fpga_qk_softmax_summary": qk_softmax_backend.summary() if qk_softmax_backend is not None else None,
        "fpga_attention_out_proj_protocol": (
            "OFQWNRQ1/RUN_ATTENTION_OUT_PROJ" if "attention_out_proj" in fpga_modules else None
        ),
        "fpga_residual_add_protocol": "OFQWNRQ1/RUN_ADD" if "residual_add" in fpga_modules else None,
        "fpga_projection_max_rows": (
            args.fpga_projection_max_rows
            if {"qkv_projection", "attention_out_proj", "residual_add", "layer_tail", "qwen_layer"} & fpga_modules
            else None
        ),
        "fpga_qkv_projection_summary": (
            qkv_backend.summary_dict() if qkv_backend is not None else None
        ),
        "fpga_attention_out_proj_summary": (
            attention_out_backend.summary_dict() if attention_out_backend is not None else None
        ),
        "fpga_residual_add_summary": (
            residual_add_backend.summary_dict() if residual_add_backend is not None else None
        ),
        "fpga_swiglu_mlp_protocol": "OFQWNRQ1/RUN_SWIGLU_MLP" if "swiglu_mlp" in fpga_modules else None,
        "fpga_swiglu_mlp_layers": args.fpga_swiglu_mlp_layers if "swiglu_mlp" in fpga_modules else None,
        "fpga_swiglu_mlp_max_rows": args.fpga_swiglu_mlp_max_rows if "swiglu_mlp" in fpga_modules else None,
        "fpga_swiglu_mlp_summary": swiglu_mlp_backend.summary() if swiglu_mlp_backend is not None else None,
        "fpga_layer_tail_protocol": "OFQWNRQ1/RUN_QWEN_LAYER" if "layer_tail" in fpga_modules else None,
        "fpga_layer_tail_max_rows": args.fpga_layer_tail_max_rows if "layer_tail" in fpga_modules else None,
        "fpga_layer_tail_summary": layer_tail_backend.summary_dict() if layer_tail_backend is not None else None,
        "fpga_qwen_layer_protocol": "OFQWNRQ1/RUN_QWEN_FULL_LAYER" if "qwen_layer" in fpga_modules else None,
        "fpga_qwen_layer_rope_source": (
            "request_payload"
            if "qwen_layer" in fpga_modules and args.fpga_qwen_layer_send_rope
            else "board_sd_preloaded"
            if "qwen_layer" in fpga_modules
            else None
        ),
        "fpga_qwen_layer_summary": qwen_layer_backend.summary_dict() if qwen_layer_backend is not None else None,
        "prefill_chunk_size": args.prefill_chunk_size,
        "kv_cache_format": "static_preallocated",
        "kv_cache_final_len": int(kv_cache.cache_len),
        "kv_cache_max_seq_len": int(kv_cache.max_seq_len),
        "decode_mode": f"qwen2_module_reference greedy fpga_modules={sorted(fpga_modules)} max_new_tokens={args.max_new_tokens}",
    }

    if args.output_json:
        Path(args.output_json).write_text(json.dumps(metadata, ensure_ascii=False, indent=2), encoding="utf-8")
    print(json.dumps(metadata, ensure_ascii=False, indent=2))


if __name__ == "__main__":
    main()
