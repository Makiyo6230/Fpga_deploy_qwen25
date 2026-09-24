from __future__ import annotations

import numpy as np
import torch

try:
    from .fpga_runtime_client import FpgaRuntimeClient
    from .protocol import (
        LM_HEAD_FLAG_FIRST_CHUNK,
        LM_HEAD_FLAG_LAST_CHUNK,
        LM_HEAD_FLAG_WANT_LOGITS,
        LM_HEAD_STATUS_NOT_READY,
        LM_HEAD_STATUS_OK,
        pack_lm_head_load_weight_payload,
        pack_lm_head_query_payload,
        pack_lm_head_run_token_payload,
        unpack_lm_head_response_payload,
    )
    from .rmsnorm_backend import float32_to_u32_bits
except ImportError:
    from fpga_runtime_client import FpgaRuntimeClient
    from protocol import (
        LM_HEAD_FLAG_FIRST_CHUNK,
        LM_HEAD_FLAG_LAST_CHUNK,
        LM_HEAD_FLAG_WANT_LOGITS,
        LM_HEAD_STATUS_NOT_READY,
        LM_HEAD_STATUS_OK,
        pack_lm_head_load_weight_payload,
        pack_lm_head_query_payload,
        pack_lm_head_run_token_payload,
        unpack_lm_head_response_payload,
    )
    from rmsnorm_backend import float32_to_u32_bits


DEFAULT_HIDDEN_SIZE = 896
DEFAULT_VOCAB_SIZE = 151936
DEFAULT_WEIGHT_CHUNK_BYTES = 4 * 1024 * 1024
SUPPORTED_PROTOCOLS = {"generic"}


def _tensor_to_fp16_le_numpy(tensor: torch.Tensor) -> np.ndarray:
    array = tensor.detach().to(device="cpu", dtype=torch.float16).contiguous().numpy()
    return array.astype("<f2", copy=False)


def _u32_bits_to_float32(bits: int) -> float:
    return float(np.asarray([bits], dtype="<u4").view("<f4")[0])


class GenericLmHeadRuntimeClient:
    """Client for lm_head_argmax over the framework-level OFQWNRQ1 runtime."""

    def __init__(self, host: str, port: int = 50052, timeout: float = 30.0) -> None:
        self.client = FpgaRuntimeClient(host=host, port=port, timeout=timeout)

    @property
    def last_hw_time_us(self) -> int | None:
        return self.client.last_hw_time_us

    @property
    def last_total_time_us(self) -> int | None:
        return self.client.last_total_time_us

    def ping(self) -> None:
        self.client.ping()

    def query(self, hidden_size: int, vocab_size: int):
        payload = pack_lm_head_query_payload(hidden_size=hidden_size, vocab_size=vocab_size)
        return unpack_lm_head_response_payload(self.client.run_lm_head_raw(payload))

    def load_weight_chunk(
        self,
        flags: int,
        hidden_size: int,
        vocab_size: int,
        total_bytes: int,
        offset: int,
        weight_chunk: bytes,
    ):
        payload = pack_lm_head_load_weight_payload(
            flags=flags,
            hidden_size=hidden_size,
            vocab_size=vocab_size,
            total_bytes=total_bytes,
            offset=offset,
            weight_chunk=weight_chunk,
        )
        return unpack_lm_head_response_payload(self.client.run_lm_head_raw(payload))

    def run_token(
        self,
        flags: int,
        hidden_size: int,
        vocab_size: int,
        repetition_penalty_bits: int,
        hidden_payload: bytes,
        history_payload: bytes = b"",
    ):
        payload = pack_lm_head_run_token_payload(
            flags=flags,
            hidden_size=hidden_size,
            vocab_size=vocab_size,
            repetition_penalty_bits=repetition_penalty_bits,
            hidden_payload=hidden_payload,
            history_payload=history_payload,
        )
        return unpack_lm_head_response_payload(self.client.run_lm_head_raw(payload))

    def summary(self) -> dict[str, object]:
        return self.client.summary()


class FpgaLmHeadBackend:
    """Drop-in backend for qwen2_module_reference.lm_head().

    The HLS IP computes one hidden vector at a time. This wrapper keeps the
    Python model interface unchanged by issuing one RUN_TOKEN request per row
    and stacking the returned full-vocabulary logits.
    """

    def __init__(
        self,
        host: str,
        port: int = 50052,
        timeout: float = 30.0,
        protocol: str = "generic",
        hidden_size: int = DEFAULT_HIDDEN_SIZE,
        vocab_size: int = DEFAULT_VOCAB_SIZE,
        weight_chunk_bytes: int = DEFAULT_WEIGHT_CHUNK_BYTES,
        force_weight_reload: bool = False,
        use_sd_weight: bool = False,
    ) -> None:
        if protocol not in SUPPORTED_PROTOCOLS:
            supported = ", ".join(sorted(SUPPORTED_PROTOCOLS))
            raise ValueError(f"unsupported LM_HEAD FPGA protocol: {protocol}; supported: {supported}")
        if weight_chunk_bytes <= 0:
            raise ValueError("weight_chunk_bytes must be positive")
        if weight_chunk_bytes % 2 != 0:
            raise ValueError("weight_chunk_bytes must be even for fp16 weight data")

        self.protocol = protocol
        self.hidden_size = hidden_size
        self.vocab_size = vocab_size
        self.weight_chunk_bytes = weight_chunk_bytes
        self.force_weight_reload = force_weight_reload
        self.use_sd_weight = use_sd_weight
        self.client = GenericLmHeadRuntimeClient(host=host, port=port, timeout=timeout)
        self._weight_loaded = False
        self._weight_key: tuple[int, int] | None = None
        self._weight_bytes = hidden_size * vocab_size * 2
        self._weight_upload_bytes = 0
        self._run_count = 0
        self._total_wire_bytes = 0
        self._last_selected_token: int | None = None
        self._last_selected_score: float | None = None

    def _validate_weight(self, weight: torch.Tensor) -> tuple[int, int]:
        if weight.ndim != 2:
            raise ValueError(f"LM_HEAD weight must be 2-D [vocab, hidden], got {tuple(weight.shape)}")
        vocab_size = int(weight.shape[0])
        hidden_size = int(weight.shape[1])
        if hidden_size != self.hidden_size or vocab_size != self.vocab_size:
            raise ValueError(
                f"LM_HEAD weight shape {(vocab_size, hidden_size)} does not match "
                f"expected {(self.vocab_size, self.hidden_size)}"
            )
        return vocab_size, hidden_size

    def ensure_weight_loaded(self, weight: torch.Tensor) -> None:
        vocab_size, hidden_size = self._validate_weight(weight)
        weight_key = (vocab_size, hidden_size)
        if self._weight_loaded and self._weight_key == weight_key:
            return

        if self.use_sd_weight and not self.force_weight_reload:
            self.client.client.sd_weight_load_shared()
            state = self.client.query(hidden_size=hidden_size, vocab_size=vocab_size)
            if (
                state.status == LM_HEAD_STATUS_OK
                and state.hidden_size == hidden_size
                and state.vocab_size == vocab_size
                and state.weight_bytes == self._weight_bytes
            ):
                self._weight_loaded = True
                self._weight_key = weight_key
                return
            raise RuntimeError(f"LM_HEAD SD shared weight load did not become ready: status={state.status}")

        if not self.force_weight_reload:
            state = self.client.query(hidden_size=hidden_size, vocab_size=vocab_size)
            if (
                state.status == LM_HEAD_STATUS_OK
                and state.hidden_size == hidden_size
                and state.vocab_size == vocab_size
                and state.weight_bytes == self._weight_bytes
            ):
                self._weight_loaded = True
                self._weight_key = weight_key
                return

        weight_np = _tensor_to_fp16_le_numpy(weight)
        weight_payload = memoryview(weight_np.reshape(-1)).cast("B")
        total_bytes = len(weight_payload)
        if total_bytes != self._weight_bytes:
            raise ValueError(f"LM_HEAD weight byte count {total_bytes} != expected {self._weight_bytes}")

        offset = 0
        while offset < total_bytes:
            end = min(offset + self.weight_chunk_bytes, total_bytes)
            flags = 0
            if offset == 0:
                flags |= LM_HEAD_FLAG_FIRST_CHUNK
            if end == total_bytes:
                flags |= LM_HEAD_FLAG_LAST_CHUNK
            chunk = weight_payload[offset:end].tobytes()
            response = self.client.load_weight_chunk(
                flags=flags,
                hidden_size=hidden_size,
                vocab_size=vocab_size,
                total_bytes=total_bytes,
                offset=offset,
                weight_chunk=chunk,
            )
            if end == total_bytes and response.status != LM_HEAD_STATUS_OK:
                raise RuntimeError(f"LM_HEAD weight upload did not finish: status={response.status}")
            if end != total_bytes and response.status not in {LM_HEAD_STATUS_OK, LM_HEAD_STATUS_NOT_READY}:
                raise RuntimeError(f"LM_HEAD weight upload failed: status={response.status}")
            self._weight_upload_bytes += len(chunk)
            self._total_wire_bytes += len(chunk)
            offset = end

        self._weight_loaded = True
        self._weight_key = weight_key

    def _run_one_hidden(self, hidden_row: np.ndarray) -> np.ndarray:
        hidden_payload = hidden_row.astype("<f2", copy=False).reshape(-1).tobytes()
        response = self.client.run_token(
            flags=LM_HEAD_FLAG_WANT_LOGITS,
            hidden_size=self.hidden_size,
            vocab_size=self.vocab_size,
            repetition_penalty_bits=float32_to_u32_bits(1.0),
            hidden_payload=hidden_payload,
            history_payload=b"",
        )
        if response.status == LM_HEAD_STATUS_NOT_READY:
            raise RuntimeError("LM_HEAD weight is not loaded on the board")
        if response.status != LM_HEAD_STATUS_OK:
            raise RuntimeError(f"LM_HEAD run failed with module status={response.status}")
        expected_logits_bytes = self.vocab_size * 2
        if response.logits_bytes != expected_logits_bytes:
            raise RuntimeError(f"LM_HEAD logits byte count {response.logits_bytes} != {expected_logits_bytes}")

        self._run_count += 1
        self._total_wire_bytes += len(hidden_payload) + len(response.logits_payload)
        self._last_selected_token = response.selected_token
        self._last_selected_score = _u32_bits_to_float32(response.selected_score_bits)
        return np.frombuffer(response.logits_payload, dtype="<f2").astype("<f2", copy=True)

    def __call__(
        self,
        hidden_states: torch.Tensor,
        weight: torch.Tensor,
        bias: torch.Tensor | None = None,
    ) -> torch.Tensor:
        if bias is not None:
            raise ValueError("LM_HEAD FPGA backend does not support bias")
        hidden_shape = tuple(int(dim) for dim in hidden_states.shape)
        if not hidden_shape or hidden_shape[-1] != self.hidden_size:
            raise ValueError(f"hidden_states must end with hidden_size={self.hidden_size}, got {hidden_shape}")

        self.ensure_weight_loaded(weight)
        hidden_np = _tensor_to_fp16_le_numpy(hidden_states).reshape(-1, self.hidden_size)
        logits_rows = [self._run_one_hidden(hidden_np[row]) for row in range(hidden_np.shape[0])]
        logits_np = np.stack(logits_rows, axis=0).reshape(hidden_shape[:-1] + (self.vocab_size,))
        return torch.from_numpy(np.ascontiguousarray(logits_np)).to(
            device=hidden_states.device,
            dtype=hidden_states.dtype,
        )

    def summary(self) -> dict[str, object]:
        return {
            "protocol": self.protocol,
            "hidden_size": self.hidden_size,
            "vocab_size": self.vocab_size,
            "weight_chunk_bytes": self.weight_chunk_bytes,
            "use_sd_weight": self.use_sd_weight,
            "weight_loaded": self._weight_loaded,
            "weight_upload_bytes": self._weight_upload_bytes,
            "run_count": self._run_count,
            "total_wire_bytes": self._total_wire_bytes,
            "last_selected_token": self._last_selected_token,
            "last_selected_score": self._last_selected_score,
            "transport": self.client.summary(),
        }
