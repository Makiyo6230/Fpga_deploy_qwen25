"""Module-level Qwen2 reference code for FPGA implementation.

This file is intentionally small and explicit. It mirrors the computation
order used by Qwen2.5 decoder layers, so each function can be compared against
the exported .npy golden tensors.
"""

from __future__ import annotations

import math
from dataclasses import dataclass
from typing import Callable, Optional, Tuple

import torch
import torch.nn.functional as F

RMSNormBackend = Callable[[torch.Tensor, torch.Tensor, float, Optional[int], int], torch.Tensor]
LMHeadBackend = Callable[[torch.Tensor, torch.Tensor, Optional[torch.Tensor]], torch.Tensor]
QKVProjectionBackend = Callable[
    [
        torch.Tensor,
        torch.Tensor,
        torch.Tensor,
        torch.Tensor,
        Optional[torch.Tensor],
        Optional[torch.Tensor],
        Optional[torch.Tensor],
        object,
        Optional[int],
    ],
    Tuple[torch.Tensor, torch.Tensor, torch.Tensor],
]
AttentionOutProjBackend = Callable[[torch.Tensor, torch.Tensor, Optional[torch.Tensor], Optional[int]], torch.Tensor]
ResidualAddBackend = Callable[[torch.Tensor, torch.Tensor], torch.Tensor]
MLPBackend = Callable[
    [torch.Tensor, torch.Tensor, torch.Tensor, torch.Tensor, Optional[int]],
    Optional[torch.Tensor],
]
_RMSNORM_BACKEND: RMSNormBackend | None = None
_LM_HEAD_BACKEND: LMHeadBackend | None = None
_QKV_PROJECTION_BACKEND: QKVProjectionBackend | None = None
_ATTENTION_OUT_PROJ_BACKEND: AttentionOutProjBackend | None = None
_RESIDUAL_ADD_BACKEND: ResidualAddBackend | None = None
_MLP_BACKEND: MLPBackend | None = None


@dataclass(frozen=True)
class Qwen2Shape:
    hidden_size: int = 896
    num_attention_heads: int = 14
    num_key_value_heads: int = 2
    head_dim: int = 64
    vocab_size: int = 151936


QWEN25_0P5B_SHAPE = Qwen2Shape()


def set_rmsnorm_backend(backend: RMSNormBackend | None) -> None:
    global _RMSNORM_BACKEND
    _RMSNORM_BACKEND = backend


def set_lm_head_backend(backend: LMHeadBackend | None) -> None:
    global _LM_HEAD_BACKEND
    _LM_HEAD_BACKEND = backend


def set_qkv_projection_backend(backend: QKVProjectionBackend | None) -> None:
    global _QKV_PROJECTION_BACKEND
    _QKV_PROJECTION_BACKEND = backend


def set_attention_out_proj_backend(backend: AttentionOutProjBackend | None) -> None:
    global _ATTENTION_OUT_PROJ_BACKEND
    _ATTENTION_OUT_PROJ_BACKEND = backend


def set_residual_add_backend(backend: ResidualAddBackend | None) -> None:
    global _RESIDUAL_ADD_BACKEND
    _RESIDUAL_ADD_BACKEND = backend


def set_mlp_backend(backend: MLPBackend | None) -> None:
    global _MLP_BACKEND
    _MLP_BACKEND = backend


def rmsnorm(
    hidden_states: torch.Tensor,
    weight: torch.Tensor,
    eps: float,
    layer_index: int | None = None,
    weight_kind: int = 0,
) -> torch.Tensor:
    """Qwen2 RMSNorm.

    Golden tensors:
      *_rmsnorm_input.npy -> hidden_states
      *_rmsnorm_output.npy -> return value
    """

    if _RMSNORM_BACKEND is not None:
        return _RMSNORM_BACKEND(hidden_states, weight, eps, layer_index, weight_kind)

    input_dtype = hidden_states.dtype
    hidden_states = hidden_states.to(torch.float32)
    variance = hidden_states.pow(2).mean(dim=-1, keepdim=True)
    hidden_states = hidden_states * torch.rsqrt(variance + eps)
    return (weight * hidden_states).to(input_dtype)


def linear(hidden_states: torch.Tensor, weight: torch.Tensor, bias: torch.Tensor | None = None) -> torch.Tensor:
    """Linear projection used by Q/K/V/O/MLP/lm_head."""

    return F.linear(hidden_states, weight, bias)


def rotate_half(x: torch.Tensor) -> torch.Tensor:
    """Rotate half of the hidden dims for RoPE."""

    x1 = x[..., : x.shape[-1] // 2]
    x2 = x[..., x.shape[-1] // 2 :]
    return torch.cat((-x2, x1), dim=-1)


def apply_rotary_pos_emb(
    query: torch.Tensor,
    key: torch.Tensor,
    cos: torch.Tensor,
    sin: torch.Tensor,
    unsqueeze_dim: int = 1,
) -> tuple[torch.Tensor, torch.Tensor]:
    """Apply Qwen2 RoPE to query and key.

    Expected shapes:
      query: [batch, q_heads, seq, head_dim]
      key:   [batch, kv_heads, seq, head_dim]
      cos:   [batch, seq, head_dim]
      sin:   [batch, seq, head_dim]
    """

    cos = cos.unsqueeze(unsqueeze_dim)
    sin = sin.unsqueeze(unsqueeze_dim)
    q_embed = (query * cos) + (rotate_half(query) * sin)
    k_embed = (key * cos) + (rotate_half(key) * sin)
    return q_embed, k_embed


def repeat_kv(hidden_states: torch.Tensor, n_rep: int) -> torch.Tensor:
    """Repeat KV heads for grouped-query attention.

    Input shape:  [batch, kv_heads, seq, head_dim]
    Output shape: [batch, kv_heads * n_rep, seq, head_dim]
    """

    batch, num_key_value_heads, seq_len, head_dim = hidden_states.shape
    if n_rep == 1:
        return hidden_states
    hidden_states = hidden_states[:, :, None, :, :].expand(batch, num_key_value_heads, n_rep, seq_len, head_dim)
    return hidden_states.reshape(batch, num_key_value_heads * n_rep, seq_len, head_dim)


def project_qkv(
    hidden_states: torch.Tensor,
    q_weight: torch.Tensor,
    k_weight: torch.Tensor,
    v_weight: torch.Tensor,
    q_bias: torch.Tensor | None,
    k_bias: torch.Tensor | None,
    v_bias: torch.Tensor | None,
    shape: Qwen2Shape = QWEN25_0P5B_SHAPE,
    layer_index: int | None = None,
) -> tuple[torch.Tensor, torch.Tensor, torch.Tensor]:
    """Compute Q/K/V projections and reshape to attention layout."""

    if _QKV_PROJECTION_BACKEND is not None:
        return _QKV_PROJECTION_BACKEND(
            hidden_states,
            q_weight,
            k_weight,
            v_weight,
            q_bias,
            k_bias,
            v_bias,
            shape,
            layer_index,
        )

    batch_size, seq_len, _ = hidden_states.shape
    query = linear(hidden_states, q_weight, q_bias)
    key = linear(hidden_states, k_weight, k_bias)
    value = linear(hidden_states, v_weight, v_bias)

    query = query.view(batch_size, seq_len, shape.num_attention_heads, shape.head_dim).transpose(1, 2)
    key = key.view(batch_size, seq_len, shape.num_key_value_heads, shape.head_dim).transpose(1, 2)
    value = value.view(batch_size, seq_len, shape.num_key_value_heads, shape.head_dim).transpose(1, 2)
    return query, key, value


def attention_core(
    query: torch.Tensor,
    key_cache: torch.Tensor,
    value_cache: torch.Tensor,
    attention_mask: torch.Tensor | None,
    num_attention_heads: int,
    num_key_value_heads: int,
) -> tuple[
    torch.Tensor | None,
    torch.Tensor | None,
    torch.Tensor | None,
    torch.Tensor | None,
    torch.Tensor,
]:
    """Qwen2 eager attention core.

    Returns:
      key_repeated
      value_repeated
      scores_after_mask
      softmax_weights
      weighted_value_sum
    """

    num_key_value_groups = num_attention_heads // num_key_value_heads
    key_repeated = repeat_kv(key_cache, num_key_value_groups)
    value_repeated = repeat_kv(value_cache, num_key_value_groups)

    scores = torch.matmul(query, key_repeated.transpose(2, 3)) / math.sqrt(query.shape[-1])
    if attention_mask is not None:
        scores = scores + attention_mask[:, :, :, : key_repeated.shape[-2]]

    softmax_weights = F.softmax(scores, dim=-1, dtype=torch.float32).to(query.dtype)
    weighted_value_sum = torch.matmul(softmax_weights, value_repeated)
    return key_repeated, value_repeated, scores, softmax_weights, weighted_value_sum


def tiled_attention_core(
    query: torch.Tensor,
    key_cache: torch.Tensor,
    value_cache: torch.Tensor,
    attention_mask: torch.Tensor | None,
    num_attention_heads: int,
    num_key_value_heads: int,
    tile_size: int = 16,
) -> torch.Tensor:
    """FlashAttention-style tiled attention core for FPGA RTL golden alignment.

    This function splits the sequence dimension of K and V into tiles of size `tile_size`,
    simulating the hardware streaming DMA read and on-chip register updates:
      - reg_m: Running maximum score (to prevent exponent overflow).
      - reg_d: Running denominator sum (sum of exponentials).
      - reg_o: Running unnormalized output vector sum.

    This matches the low-overhead hardware architecture where division is performed 
    ONLY ONCE at the very end of the sequence loop.
    """
    num_key_value_groups = num_attention_heads // num_key_value_heads
    key_repeated = repeat_kv(key_cache, num_key_value_groups)
    value_repeated = repeat_kv(value_cache, num_key_value_groups)

    batch_size, num_heads, q_len, head_dim = query.shape
    kv_len = key_repeated.shape[2]
    device = query.device
    dtype = query.dtype

    # Initialize hardware registers
    # reg_m: Running max. Initialized to negative infinity
    reg_m = torch.full((batch_size, num_heads, q_len, 1), float('-inf'), device=device, dtype=torch.float32)
    # reg_d: Running denominator. Initialized to zero
    reg_d = torch.zeros((batch_size, num_heads, q_len, 1), device=device, dtype=torch.float32)
    # reg_o: Running accumulator for unnormalized output. Initialized to zero
    reg_o = torch.zeros((batch_size, num_heads, q_len, head_dim), device=device, dtype=torch.float32)

    # Cast inputs to float32 for high-precision intermediate accumulator (typical in hardware DSPs)
    query_f32 = query.to(torch.float32)
    key_f32 = key_repeated.to(torch.float32)
    value_f32 = value_repeated.to(torch.float32)

    scale = 1.0 / math.sqrt(head_dim)

    # Loop over the sequence dimension in chunks of tile_size
    if tile_size <= 0:
        raise ValueError(f"tile_size must be positive, got {tile_size}")

    for start in range(0, kv_len, tile_size):
        end = min(start + tile_size, kv_len)

        # 1. Load current tile of key and value (Simulating hardware SRAM buffer load)
        k_tile = key_f32[:, :, start:end, :]  # Shape: [B, H, tile_len, D]
        v_tile = value_f32[:, :, start:end, :]  # Shape: [B, H, tile_len, D]

        # 2. Compute local scores: S_tile = (Q * K_tile^T) * scale
        # Shape: [B, H, q_len, tile_len]
        s_tile = torch.matmul(query_f32, k_tile.transpose(2, 3)) * scale

        # Apply mask slice if present
        if attention_mask is not None:
            mask_slice = attention_mask[:, :, :, start:end]
            s_tile = s_tile + mask_slice.to(torch.float32)

        # 3. Find local max for this tile along the column dimension
        m_tile, _ = torch.max(s_tile, dim=-1, keepdim=True)

        # 4. Update the running max register
        m_new = torch.maximum(reg_m, m_tile)

        # 5. Compute scaling factors (represented as hardware shift/exp lookups)
        # alpha_prev = exp(reg_m - m_new)
        empty_rows = torch.isneginf(m_new)
        safe_m_new = torch.where(empty_rows, torch.zeros_like(m_new), m_new)
        alpha_prev = torch.exp(reg_m - safe_m_new)
        # alpha_curr = exp(s_tile - m_new)
        alpha_curr = torch.exp(s_tile - safe_m_new)

        # 6. Accumulate and update registers
        # Update running denominator: reg_d = reg_d * alpha_prev + sum(alpha_curr)
        curr_d = torch.sum(alpha_curr, dim=-1, keepdim=True)
        reg_d = reg_d * alpha_prev + curr_d

        # Update running unnormalized output: reg_o = reg_o * alpha_prev + alpha_curr * V_tile
        curr_o = torch.matmul(alpha_curr, v_tile)
        reg_o = reg_o * alpha_prev + curr_o

        # Update running max
        reg_m = m_new

    # 7. Final division / normalization (performed once at the end)
    reg_d = torch.where(reg_d == 0.0, 1.0, reg_d)
    context = reg_o / reg_d

    return context.to(dtype)


def attention_output_projection(
    context: torch.Tensor,
    o_weight: torch.Tensor,
    o_bias: torch.Tensor | None,
    layer_index: int | None = None,
) -> torch.Tensor:
    """Merge heads and apply output projection."""

    if _ATTENTION_OUT_PROJ_BACKEND is not None:
        return _ATTENTION_OUT_PROJ_BACKEND(context, o_weight, o_bias, layer_index)

    batch_size, num_heads, seq_len, head_dim = context.shape
    context = context.transpose(1, 2).contiguous().reshape(batch_size, seq_len, num_heads * head_dim)
    return linear(context, o_weight, o_bias)


def residual_add(residual: torch.Tensor, update: torch.Tensor) -> torch.Tensor:
    """Residual addition hook used after attention and MLP blocks."""

    if _RESIDUAL_ADD_BACKEND is not None:
        return _RESIDUAL_ADD_BACKEND(residual, update)
    return residual + update


def swiglu_mlp(
    hidden_states: torch.Tensor,
    gate_weight: torch.Tensor,
    up_weight: torch.Tensor,
    down_weight: torch.Tensor,
    gate_bias: torch.Tensor | None = None,
    up_bias: torch.Tensor | None = None,
    down_bias: torch.Tensor | None = None,
    layer_index: int | None = None,
) -> tuple[
    torch.Tensor | None,
    torch.Tensor | None,
    torch.Tensor | None,
    torch.Tensor | None,
    torch.Tensor,
]:
    """Qwen2 SwiGLU MLP.

    Returns:
      gate_proj
      up_proj
      silu_gate
      gate_up_mul
      down_proj
    """

    if (
        _MLP_BACKEND is not None
        and gate_bias is None
        and up_bias is None
        and down_bias is None
    ):
        backend_output = _MLP_BACKEND(
            hidden_states,
            gate_weight,
            up_weight,
            down_weight,
            layer_index,
        )
        if backend_output is not None:
            return None, None, None, None, backend_output

    gate_proj = linear(hidden_states, gate_weight, gate_bias)
    up_proj = linear(hidden_states, up_weight, up_bias)
    silu_gate = F.silu(gate_proj)
    gate_up_mul = silu_gate * up_proj
    down_proj = linear(gate_up_mul, down_weight, down_bias)
    return gate_proj, up_proj, silu_gate, gate_up_mul, down_proj


def lm_head(hidden_states: torch.Tensor, weight: torch.Tensor, bias: torch.Tensor | None = None) -> torch.Tensor:
    """Compute vocabulary logits."""

    if _LM_HEAD_BACKEND is not None:
        return _LM_HEAD_BACKEND(hidden_states, weight, bias)
    return linear(hidden_states, weight, bias)


def greedy_next_token(logits: torch.Tensor) -> torch.Tensor:
    """Greedy decode token selection."""

    return torch.argmax(logits[:, -1, :], dim=-1)


def layer_flow_order() -> list[str]:
    """Canonical FPGA module implementation order for one Qwen2 decoder layer."""

    return [
        "transformer_block_input",
        "attention_rmsnorm",
        "qkv_projection",
        "rope",
        "kv_cache_update",
        "gqa_kv_repeat",
        "qk_matmul_scale",
        "causal_mask",
        "softmax",
        "weighted_value_sum",
        "attention_output_projection",
        "attention_residual_add",
        "mlp_rmsnorm",
        "mlp_gate_up_projection",
        "silu",
        "gate_times_up",
        "mlp_down_projection",
        "mlp_residual_add",
        "transformer_block_output",
    ]
