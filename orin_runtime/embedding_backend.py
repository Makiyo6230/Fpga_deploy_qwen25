from __future__ import annotations

import numpy as np
import torch

try:
    from .fpga_runtime_client import FpgaRuntimeClient
    from .protocol import (
        EMBEDDING_FLAG_FIRST_CHUNK,
        EMBEDDING_FLAG_LAST_CHUNK,
        EMBEDDING_STATUS_NOT_READY,
        EMBEDDING_STATUS_OK,
        pack_embedding_load_weight_payload,
        pack_embedding_query_payload,
        pack_embedding_run_tokens_payload,
        unpack_embedding_response_payload,
    )
except ImportError:
    from fpga_runtime_client import FpgaRuntimeClient
    from protocol import (
        EMBEDDING_FLAG_FIRST_CHUNK,
        EMBEDDING_FLAG_LAST_CHUNK,
        EMBEDDING_STATUS_NOT_READY,
        EMBEDDING_STATUS_OK,
        pack_embedding_load_weight_payload,
        pack_embedding_query_payload,
        pack_embedding_run_tokens_payload,
        unpack_embedding_response_payload,
    )


DEFAULT_HIDDEN_SIZE = 896
DEFAULT_VOCAB_SIZE = 151936
DEFAULT_MAX_TOKENS = 36
DEFAULT_WEIGHT_CHUNK_BYTES = 4 * 1024 * 1024


def _tensor_to_fp16_le_numpy(tensor: torch.Tensor) -> np.ndarray:
    array = tensor.detach().to(device="cpu", dtype=torch.float16).contiguous().numpy()
    return array.astype("<f2", copy=False)


def _token_ids_to_u32_le_bytes(token_ids: torch.Tensor) -> bytes:
    array = token_ids.detach().to(device="cpu", dtype=torch.int64).contiguous().numpy()
    if np.any(array < 0) or np.any(array > np.iinfo(np.uint32).max):
        raise ValueError("embedding token ids must fit in uint32")
    return array.astype("<u4", copy=False).reshape(-1).tobytes()


def _fp16_bytes_to_tensor(payload: bytes, shape: tuple[int, ...], device: torch.device, dtype: torch.dtype) -> torch.Tensor:
    array = np.frombuffer(payload, dtype="<f2").copy().reshape(shape)
    return torch.from_numpy(array).to(device=device, dtype=dtype)


class FpgaEmbeddingBackend:
    def __init__(
        self,
        host: str,
        port: int = 50052,
        timeout: float = 30.0,
        hidden_size: int = DEFAULT_HIDDEN_SIZE,
        vocab_size: int = DEFAULT_VOCAB_SIZE,
        max_tokens: int = DEFAULT_MAX_TOKENS,
        weight_chunk_bytes: int = DEFAULT_WEIGHT_CHUNK_BYTES,
        force_weight_reload: bool = False,
        use_sd_weight: bool = False,
    ) -> None:
        if max_tokens <= 0:
            raise ValueError("embedding max_tokens must be positive")
        if weight_chunk_bytes <= 0:
            raise ValueError("embedding weight_chunk_bytes must be positive")
        if weight_chunk_bytes % 2 != 0:
            raise ValueError("embedding weight_chunk_bytes must be even for fp16 weight data")
        self.client = FpgaRuntimeClient(host=host, port=port, timeout=timeout)
        self.hidden_size = hidden_size
        self.vocab_size = vocab_size
        self.max_tokens = max_tokens
        self.weight_chunk_bytes = weight_chunk_bytes
        self.force_weight_reload = force_weight_reload
        self.use_sd_weight = use_sd_weight
        self._weight_loaded = False
        self._weight_key: tuple[int, int] | None = None
        self._weight_bytes = hidden_size * vocab_size * 2
        self._weight_upload_bytes = 0
        self._run_count = 0
        self._total_wire_bytes = 0

    def ping(self) -> None:
        self.client.ping()

    def _validate_weight(self, weight: torch.Tensor) -> tuple[int, int]:
        if weight.ndim != 2:
            raise ValueError(f"embedding weight must be 2-D [vocab, hidden], got {tuple(weight.shape)}")
        vocab_size = int(weight.shape[0])
        hidden_size = int(weight.shape[1])
        if hidden_size != self.hidden_size or vocab_size != self.vocab_size:
            raise ValueError(
                f"embedding weight shape {(vocab_size, hidden_size)} does not match "
                f"expected {(self.vocab_size, self.hidden_size)}"
            )
        return vocab_size, hidden_size

    def ensure_weight_loaded(self, weight: torch.Tensor) -> None:
        vocab_size, hidden_size = self._validate_weight(weight)
        weight_key = (vocab_size, hidden_size)
        if self._weight_loaded and self._weight_key == weight_key:
            return

        if self.use_sd_weight and not self.force_weight_reload:
            self.client.sd_weight_load_shared()
            state_payload = pack_embedding_query_payload(hidden_size=hidden_size, vocab_size=vocab_size)
            state = unpack_embedding_response_payload(self.client.run_embedding_raw(state_payload))
            if (
                state.status == EMBEDDING_STATUS_OK
                and state.hidden_size == hidden_size
                and state.vocab_size == vocab_size
                and state.weight_bytes == self._weight_bytes
            ):
                self._weight_loaded = True
                self._weight_key = weight_key
                return
            raise RuntimeError(f"embedding SD shared weight load did not become ready: status={state.status}")

        if not self.force_weight_reload:
            state_payload = pack_embedding_query_payload(hidden_size=hidden_size, vocab_size=vocab_size)
            state = unpack_embedding_response_payload(self.client.run_embedding_raw(state_payload))
            if (
                state.status == EMBEDDING_STATUS_OK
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
            raise ValueError(f"embedding weight byte count {total_bytes} != expected {self._weight_bytes}")

        offset = 0
        while offset < total_bytes:
            end = min(offset + self.weight_chunk_bytes, total_bytes)
            flags = 0
            if offset == 0:
                flags |= EMBEDDING_FLAG_FIRST_CHUNK
            if end == total_bytes:
                flags |= EMBEDDING_FLAG_LAST_CHUNK
            chunk = weight_payload[offset:end].tobytes()
            payload = pack_embedding_load_weight_payload(
                flags=flags,
                hidden_size=hidden_size,
                vocab_size=vocab_size,
                total_bytes=total_bytes,
                offset=offset,
                weight_chunk=chunk,
            )
            response = unpack_embedding_response_payload(self.client.run_embedding_raw(payload))
            if end == total_bytes and response.status != EMBEDDING_STATUS_OK:
                raise RuntimeError(f"embedding weight upload did not finish: status={response.status}")
            if end != total_bytes and response.status not in {EMBEDDING_STATUS_OK, EMBEDDING_STATUS_NOT_READY}:
                raise RuntimeError(f"embedding weight upload failed: status={response.status}")
            self._weight_upload_bytes += len(chunk)
            self._accumulate_wire_and_times()
            offset = end

        self._weight_loaded = True
        self._weight_key = weight_key

    def _accumulate_wire_and_times(self) -> None:
        if self.client.last_request_bytes is not None:
            self._total_wire_bytes += self.client.last_request_bytes
        if self.client.last_response_bytes is not None:
            self._total_wire_bytes += self.client.last_response_bytes

    def _run_chunk(self, token_ids: torch.Tensor) -> torch.Tensor:
        token_count = int(token_ids.numel())
        token_payload = _token_ids_to_u32_le_bytes(token_ids)
        payload = pack_embedding_run_tokens_payload(
            token_count=token_count,
            hidden_size=self.hidden_size,
            vocab_size=self.vocab_size,
            token_ids_payload=token_payload,
        )
        response = unpack_embedding_response_payload(self.client.run_embedding_raw(payload))
        if response.status == EMBEDDING_STATUS_NOT_READY:
            raise RuntimeError("embedding weight is not loaded on the board")
        if response.status != EMBEDDING_STATUS_OK:
            raise RuntimeError(f"embedding run failed with module status={response.status}")
        expected_output_bytes = token_count * self.hidden_size * 2
        if response.output_bytes != expected_output_bytes:
            raise RuntimeError(f"embedding output byte count {response.output_bytes} != {expected_output_bytes}")
        self._run_count += 1
        self._accumulate_wire_and_times()
        return _fp16_bytes_to_tensor(
            response.output_payload,
            (token_count, self.hidden_size),
            token_ids.device,
            torch.float16,
        )

    def __call__(self, input_ids: torch.Tensor, weight: torch.Tensor) -> torch.Tensor:
        if input_ids.ndim < 1:
            raise ValueError("input_ids must have at least one dimension")
        self.ensure_weight_loaded(weight)
        flat_ids = input_ids.reshape(-1)
        outputs = []
        for start in range(0, int(flat_ids.numel()), self.max_tokens):
            outputs.append(self._run_chunk(flat_ids[start : start + self.max_tokens]))
        output = torch.cat(outputs, dim=0).reshape(tuple(input_ids.shape) + (self.hidden_size,))
        return output.to(device=weight.device, dtype=weight.dtype)

    def summary(self) -> dict[str, object]:
        return {
            "hidden_size": self.hidden_size,
            "vocab_size": self.vocab_size,
            "max_tokens": self.max_tokens,
            "weight_chunk_bytes": self.weight_chunk_bytes,
            "use_sd_weight": self.use_sd_weight,
            "weight_loaded": self._weight_loaded,
            "weight_upload_bytes": self._weight_upload_bytes,
            "run_count": self._run_count,
            "total_wire_bytes": self._total_wire_bytes,
            "wire_dtype": "fp16_le",
            "transport": self.client.summary(),
        }
