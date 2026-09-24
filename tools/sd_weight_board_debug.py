from __future__ import annotations

import argparse
import json
import struct
import sys
import time
from pathlib import Path

PROJECT_ROOT = Path(__file__).resolve().parents[1]
if str(PROJECT_ROOT) not in sys.path:
    sys.path.insert(0, str(PROJECT_ROOT))

from orin_runtime.fpga_runtime_client import FpgaRuntimeClient
from orin_runtime.protocol import (
    FPGA_SD_WEIGHT_KIND_RMS_FINAL,
    FPGA_SD_WEIGHT_KIND_RMS_INPUT,
    FPGA_SD_WEIGHT_KIND_RMS_POST,
    KV_GQA_FLAG_DEBUG_REPEAT,
    KV_GQA_FLAG_RESET_SESSION,
    QWEN_LAYER_FULL_FLAG_CAUSAL,
    QWEN_LAYER_FULL_FLAG_LOAD_HIDDEN,
    QWEN_LAYER_FULL_FLAG_RESET_KV,
    QWEN_LAYER_FULL_FLAG_RETURN_HIDDEN,
    FpgaOpcode,
    FpgaStatus,
    make_sd_weight_flags,
    pack_attention_out_proj_payload,
    pack_embedding_run_tokens_payload,
    pack_kv_gqa_payload,
    pack_lm_head_run_token_payload,
    pack_qkv_projection_payload,
    pack_qwen_layer_full_payload,
    pack_qwen_layer_tail_payload,
    pack_rmsnorm_payload,
    pack_swiglu_mlp_payload,
    unpack_embedding_response_payload,
    unpack_kv_gqa_response_payload,
    unpack_lm_head_response_payload,
    unpack_qkv_projection_response_payload,
    unpack_qwen_layer_full_response_payload,
    unpack_qwen_layer_tail_response_payload,
    unpack_swiglu_mlp_response_payload,
)

HIDDEN_SIZE = 896
VOCAB_SIZE = 151936
NUM_HEADS = 14
NUM_KV_HEADS = 2
HEAD_DIM = 64
INTERMEDIATE_SIZE = 4864
SHARED_WEIGHT_BYTES = 272269312
DEFAULT_SHARED_CHUNK_BYTES = 16 * 1024 * 1024


def _json_payload(payload: bytes) -> dict[str, object]:
    if not payload:
        return {}
    text = payload.decode("utf-8", errors="replace")
    try:
        parsed = json.loads(text)
    except json.JSONDecodeError:
        return {
            "raw_text": text,
            "raw_hex": payload[:64].hex(),
            "raw_bytes": len(payload),
        }
    if isinstance(parsed, dict):
        return parsed
    return {"value": parsed}


def _record_response(name: str, response, extra: dict[str, object] | None = None) -> dict[str, object]:
    item: dict[str, object] = {
        "step": name,
        "status": response.status.name,
        "status_code": int(response.status),
        "response_payload_bytes": len(response.payload),
        "avg_hw_time_us": response.hw_time_us,
        "avg_total_time_us": response.total_time_us,
    }
    if extra:
        item.update(extra)
    return item


def _request_checked(client: FpgaRuntimeClient, opcode: FpgaOpcode, payload: bytes = b"", flags: int = 0):
    response = client.request(opcode, payload, flags=flags)
    if response.status != FpgaStatus.OK:
        detail: object
        try:
            detail = _json_payload(response.payload)
        except Exception:
            detail = response.payload.decode("utf-8", errors="replace")
        raise RuntimeError(f"{opcode.name} failed: {response.status.name} {detail}")
    return response


def _wait_for_sd_status(
    client: FpgaRuntimeClient,
    expected_key: str,
    expected_value: object,
    *,
    wait_seconds: float,
    poll_seconds: float = 5.0,
) -> tuple[object, dict[str, object]]:
    deadline = time.monotonic() + max(0.0, wait_seconds)
    last_error: str | None = None
    while time.monotonic() <= deadline:
        try:
            probe = FpgaRuntimeClient(client.host, client.port, min(10.0, client.timeout))
            response = _request_checked(probe, FpgaOpcode.SD_WEIGHT_STATUS)
            sd_status = _json_payload(response.payload)
            if sd_status.get(expected_key) == expected_value:
                return response, sd_status
            last_error = f"{expected_key}={sd_status.get(expected_key)!r}, expected {expected_value!r}"
        except (ConnectionResetError, BrokenPipeError, TimeoutError, OSError, RuntimeError) as exc:
            last_error = str(exc)
        time.sleep(poll_seconds)
    raise TimeoutError(
        f"board did not report {expected_key}={expected_value!r} within {wait_seconds:.1f}s; last_error={last_error}"
    )


def cmd_status(client: FpgaRuntimeClient) -> dict[str, object]:
    response = _request_checked(client, FpgaOpcode.SD_WEIGHT_STATUS)
    return _record_response("status", response, {"sd_status": _json_payload(response.payload)})


def cmd_clear(client: FpgaRuntimeClient) -> dict[str, object]:
    response = client.request(FpgaOpcode.SD_WEIGHT_CLEAR_CACHE)
    return _record_response("clear", response, {"sd_status": _json_payload(response.payload)})


def _preload_progress(message: str) -> None:
    """Keep long SD operations observable without changing the JSON on stdout."""
    print(f"[preload] {message}", file=sys.stderr, flush=True)


def cmd_load_shared(client: FpgaRuntimeClient) -> dict[str, object]:
    try:
        _preload_progress("load-shared reading 272269312-byte shared_embedding_lm_head.fp16.bin from SD to board DDR")
        response = client.request(FpgaOpcode.SD_WEIGHT_LOAD_SHARED)
        _preload_progress("load-shared response received")
        return _record_response("load_shared", response, {"sd_status": _json_payload(response.payload)})
    except (ConnectionResetError, BrokenPipeError, TimeoutError, OSError, RuntimeError) as exc:
        _preload_progress(f"load-shared response interrupted: {exc}; checking board status")
        status_response, sd_status = _wait_for_sd_status(
            client,
            "shared_loaded",
            1,
            wait_seconds=client.timeout,
        )
        record = _record_response(
            "load_shared",
            status_response,
            {
                "sd_status": sd_status,
                "load_shared_response_lost": True,
                "transport_error": str(exc),
            },
        )
        if sd_status.get("shared_loaded") != 1:
            raise RuntimeError(f"SD_WEIGHT_LOAD_SHARED response lost and board status is not loaded: {record}") from exc
        record["note"] = "SD shared weight load completed on board, but the load-shared TCP response was reset."
        return record


def _shared_chunk_payload(offset: int, byte_count: int) -> bytes:
    return struct.pack("<III", offset, byte_count, 0)


def cmd_shared_stat(client: FpgaRuntimeClient) -> dict[str, object]:
    response = _request_checked(client, FpgaOpcode.SD_WEIGHT_PROBE_SHARED)
    return _record_response("shared_stat", response, {"sd_status": _json_payload(response.payload)})


def cmd_read_shared_prefix(client: FpgaRuntimeClient, byte_count: int) -> dict[str, object]:
    byte_count = max(1, min(byte_count, DEFAULT_SHARED_CHUNK_BYTES))
    _preload_progress(f"read-shared-prefix reading {byte_count} bytes without writing LM_HEAD")
    response = _request_checked(
        client,
        FpgaOpcode.SD_WEIGHT_READ_SHARED_CHUNK,
        _shared_chunk_payload(0, byte_count),
    )
    return _record_response(
        "read_shared_prefix",
        response,
        {
            "offset": 0,
            "bytes": byte_count,
            "write_lm_head": False,
            "sd_status": _json_payload(response.payload),
        },
    )


def cmd_load_shared_chunks(client: FpgaRuntimeClient, chunk_bytes: int) -> dict[str, object]:
    substeps: list[dict[str, object]] = []
    chunk_bytes = max(1, min(chunk_bytes, DEFAULT_SHARED_CHUNK_BYTES))
    total_steps = (SHARED_WEIGHT_BYTES + chunk_bytes - 1) // chunk_bytes

    for step, offset in enumerate(range(0, SHARED_WEIGHT_BYTES, chunk_bytes), start=1):
        current_bytes = min(chunk_bytes, SHARED_WEIGHT_BYTES - offset)
        _preload_progress(
            f"{step}/{total_steps} load-shared-chunk offset={offset} bytes={current_bytes}"
        )
        response = _request_checked(
            client,
            FpgaOpcode.SD_WEIGHT_LOAD_SHARED_CHUNK,
            _shared_chunk_payload(offset, current_bytes),
        )
        substeps.append(
            _record_response(
                "load_shared_chunk",
                response,
                {
                    "offset": offset,
                    "bytes": current_bytes,
                    "write_lm_head": True,
                    "sd_status": _json_payload(response.payload),
                },
            )
        )

    _preload_progress("checking shared_loaded status")
    status = cmd_status(client)
    return {
        "step": "load_shared_chunks",
        "chunk_bytes": chunk_bytes,
        "substep_count": len(substeps),
        "substeps": substeps,
        "sd_status": status["sd_status"],
    }


def cmd_preload_all(
    client: FpgaRuntimeClient,
    force: bool = False,
    shared_chunk_bytes: int = DEFAULT_SHARED_CHUNK_BYTES,
) -> dict[str, object]:
    substeps: list[dict[str, object]] = []
    initial_status = cmd_status(client)
    initial_sd_status = initial_status["sd_status"]
    shared_already_loaded = (
        not force and isinstance(initial_sd_status, dict) and initial_sd_status.get("shared_loaded") == 1
    )
    shared_steps = 0 if shared_already_loaded else (SHARED_WEIGHT_BYTES + shared_chunk_bytes - 1) // shared_chunk_bytes
    total_steps = (1 if force else 0) + shared_steps + 24 + 1 + 1
    step = 0
    if force:
        step += 1
        _preload_progress(f"{step}/{total_steps} clear-cache")
        substeps.append(cmd_clear(client))
    if shared_already_loaded:
        _preload_progress("shared weights already loaded; skipping load-shared-chunks")
        substeps.append(
            {
                "step": "load_shared_chunks",
                "status": "SKIPPED",
                "reason": "shared_loaded is already 1",
                "sd_status": initial_sd_status,
            }
        )
    else:
        for offset in range(0, SHARED_WEIGHT_BYTES, shared_chunk_bytes):
            step += 1
            current_bytes = min(shared_chunk_bytes, SHARED_WEIGHT_BYTES - offset)
            _preload_progress(
                f"{step}/{total_steps} load-shared-chunk offset={offset} bytes={current_bytes}"
            )
            response = _request_checked(
                client,
                FpgaOpcode.SD_WEIGHT_LOAD_SHARED_CHUNK,
                _shared_chunk_payload(offset, current_bytes),
            )
            substeps.append(
                _record_response(
                    "load_shared_chunk",
                    response,
                    {
                        "offset": offset,
                        "bytes": current_bytes,
                        "write_lm_head": True,
                        "sd_status": _json_payload(response.payload),
                    },
                )
            )
    for layer_id in range(24):
        step += 1
        _preload_progress(f"{step}/{total_steps} preload-layer layer={layer_id:02d}")
        substeps.append(cmd_preload_layer(client, layer_id))
    step += 1
    _preload_progress(f"{step}/{total_steps} preload-final")
    substeps.append(cmd_preload_final(client))
    step += 1
    _preload_progress(f"{step}/{total_steps} preload-rope")
    substeps.append(cmd_preload_rope(client))
    _preload_progress("checking final SD status")
    status = cmd_status(client)
    _preload_progress("complete")
    return {
        "step": "preload_all",
        "mode": "host_sequenced_requests",
        "force": force,
        "shared_chunk_bytes": shared_chunk_bytes,
        "shared_already_loaded": shared_already_loaded,
        "substep_count": len(substeps),
        "substeps": substeps,
        "sd_status": status["sd_status"],
    }


def cmd_preload_layer(client: FpgaRuntimeClient, layer: int) -> dict[str, object]:
    payload = int(layer).to_bytes(4, "little", signed=False)
    response = _request_checked(client, FpgaOpcode.SD_WEIGHT_PRELOAD_LAYER, payload)
    return _record_response(
        "preload_layer",
        response,
        {"layer": layer, "sd_status": _json_payload(response.payload)},
    )


def cmd_preload_final(client: FpgaRuntimeClient) -> dict[str, object]:
    response = _request_checked(client, FpgaOpcode.SD_WEIGHT_PRELOAD_FINAL)
    return _record_response("preload_final", response, {"sd_status": _json_payload(response.payload)})


def cmd_preload_rope(client: FpgaRuntimeClient) -> dict[str, object]:
    response = _request_checked(client, FpgaOpcode.SD_WEIGHT_PRELOAD_ROPE)
    return _record_response("preload_rope", response, {"sd_status": _json_payload(response.payload)})


def cmd_embedding(client: FpgaRuntimeClient, token_ids: list[int]) -> dict[str, object]:
    token_payload = struct.pack("<" + "I" * len(token_ids), *token_ids)
    payload = pack_embedding_run_tokens_payload(
        token_count=len(token_ids),
        hidden_size=HIDDEN_SIZE,
        vocab_size=VOCAB_SIZE,
        token_ids_payload=token_payload,
    )
    response = _request_checked(client, FpgaOpcode.RUN_EMBEDDING, payload)
    parsed = unpack_embedding_response_payload(response.payload)
    return _record_response(
        "embedding",
        response,
        {
            "tokens": token_ids,
            "embedding_status": parsed.status,
            "output_bytes": parsed.output_bytes,
            "weight_bytes": parsed.weight_bytes,
        },
    )


def cmd_lm_head(client: FpgaRuntimeClient) -> dict[str, object]:
    hidden_payload = bytes(HIDDEN_SIZE * 2)
    payload = pack_lm_head_run_token_payload(
        flags=0,
        hidden_size=HIDDEN_SIZE,
        vocab_size=VOCAB_SIZE,
        repetition_penalty_bits=0,
        hidden_payload=hidden_payload,
    )
    response = _request_checked(client, FpgaOpcode.RUN_LM_HEAD, payload)
    parsed = unpack_lm_head_response_payload(response.payload)
    return _record_response(
        "lm_head",
        response,
        {
            "lm_head_status": parsed.status,
            "selected_token": parsed.selected_token,
            "selected_score_bits": parsed.selected_score_bits,
            "logits_bytes": parsed.logits_bytes,
            "weight_bytes": parsed.weight_bytes,
        },
    )


def cmd_rmsnorm(client: FpgaRuntimeClient, layer: int, rows: int, kind: str) -> dict[str, object]:
    kinds = {
        "input": FPGA_SD_WEIGHT_KIND_RMS_INPUT,
        "post": FPGA_SD_WEIGHT_KIND_RMS_POST,
        "final": FPGA_SD_WEIGHT_KIND_RMS_FINAL,
    }
    input_payload = bytes(rows * HIDDEN_SIZE * 2)
    payload = pack_rmsnorm_payload(
        row_count=rows,
        hidden_size=HIDDEN_SIZE,
        eps_bits=0x358637BD,
        input_payload=input_payload,
        weight_payload=b"",
    )
    response = _request_checked(
        client,
        FpgaOpcode.RUN_RMSNORM,
        payload,
        flags=make_sd_weight_flags(layer, kinds[kind]),
    )
    return _record_response(
        "rmsnorm",
        response,
        {"layer": layer, "kind": kind, "rows": rows, "output_bytes": len(response.payload)},
    )


def cmd_qkv(client: FpgaRuntimeClient, layer: int, rows: int) -> dict[str, object]:
    x_payload = bytes(rows * HIDDEN_SIZE * 2)
    payload = pack_qkv_projection_payload(
        rows,
        HIDDEN_SIZE,
        NUM_HEADS,
        NUM_KV_HEADS,
        HEAD_DIM,
        x_payload,
        b"",
        b"",
        b"",
        b"",
        b"",
        b"",
    )
    response = _request_checked(
        client,
        FpgaOpcode.RUN_QKV_PROJECTION,
        payload,
        flags=make_sd_weight_flags(layer),
    )
    parsed = unpack_qkv_projection_response_payload(response.payload)
    return _record_response(
        "qkv_projection",
        response,
        {
            "layer": layer,
            "rows": rows,
            "q_bytes": len(parsed.q_payload),
            "k_bytes": len(parsed.k_payload),
            "v_bytes": len(parsed.v_payload),
        },
    )


def cmd_kv_gqa(
    client: FpgaRuntimeClient,
    layer: int,
    start_pos: int,
    tokens: int,
    debug_repeat: bool,
    reset_session: bool,
) -> dict[str, object]:
    kv_bytes = NUM_KV_HEADS * tokens * HEAD_DIM * 2
    flags = 0
    if reset_session:
        flags |= KV_GQA_FLAG_RESET_SESSION
    if debug_repeat:
        flags |= KV_GQA_FLAG_DEBUG_REPEAT
    payload = pack_kv_gqa_payload(
        layer_id=layer,
        start_pos=start_pos,
        token_count=tokens,
        flags=flags,
        key_payload=bytes(kv_bytes),
        value_payload=bytes(kv_bytes),
    )
    response = _request_checked(client, FpgaOpcode.RUN_KV_CACHE_UPDATE, payload)
    cache_len, debug_payload = unpack_kv_gqa_response_payload(response.payload)
    return _record_response(
        "kv_gqa",
        response,
        {
            "layer": layer,
            "start_pos": start_pos,
            "tokens": tokens,
            "reset_session": reset_session,
            "debug_repeat": debug_repeat,
            "request_k_bytes": kv_bytes,
            "request_v_bytes": kv_bytes,
            "response_cache_len": cache_len,
            "response_debug_bytes": len(debug_payload),
        },
    )


def cmd_attention_out(client: FpgaRuntimeClient, layer: int, rows: int) -> dict[str, object]:
    x_payload = bytes(rows * HIDDEN_SIZE * 2)
    payload = pack_attention_out_proj_payload(rows, HIDDEN_SIZE, x_payload, b"")
    response = _request_checked(
        client,
        FpgaOpcode.RUN_ATTENTION_OUT_PROJ,
        payload,
        flags=make_sd_weight_flags(layer),
    )
    return _record_response(
        "attention_out_proj",
        response,
        {"layer": layer, "rows": rows, "output_bytes": len(response.payload)},
    )


def cmd_swiglu(client: FpgaRuntimeClient, layer: int, rows: int) -> dict[str, object]:
    input_payload = bytes(rows * HIDDEN_SIZE * 2)
    payload = pack_swiglu_mlp_payload(
        layer_id=layer,
        row_count=rows,
        hidden_size=HIDDEN_SIZE,
        intermediate_size=INTERMEDIATE_SIZE,
        input_payload=input_payload,
    )
    response = _request_checked(
        client,
        FpgaOpcode.RUN_SWIGLU_MLP,
        payload,
        flags=make_sd_weight_flags(layer),
    )
    response_rows, output_payload = unpack_swiglu_mlp_response_payload(response.payload)
    return _record_response(
        "swiglu_mlp",
        response,
        {
            "layer": layer,
            "rows": rows,
            "response_rows": response_rows,
            "output_bytes": len(output_payload),
        },
    )


def cmd_layer_tail(client: FpgaRuntimeClient, layer: int, rows: int) -> dict[str, object]:
    residual_payload = bytes(rows * HIDDEN_SIZE * 2)
    context_payload = bytes(rows * HIDDEN_SIZE * 2)
    payload = pack_qwen_layer_tail_payload(
        layer_id=layer,
        row_count=rows,
        hidden_size=HIDDEN_SIZE,
        eps_bits=0x358637BD,
        residual_payload=residual_payload,
        context_payload=context_payload,
    )
    response = _request_checked(
        client,
        FpgaOpcode.RUN_QWEN_LAYER,
        payload,
        flags=make_sd_weight_flags(layer),
    )
    parsed = unpack_qwen_layer_tail_response_payload(response.payload)
    return _record_response(
        "layer_tail",
        response,
        {
            "layer": layer,
            "rows": rows,
            "response_layer": parsed.layer_id,
            "response_rows": parsed.row_count,
            "stage_mask": f"0x{parsed.stage_mask:08x}",
            "output_bytes": len(parsed.output_payload),
        },
    )


def cmd_qwen_layer(
    client: FpgaRuntimeClient,
    layer: int,
    rows: int,
    cache_start: int,
    load_hidden: bool,
    return_hidden: bool,
    causal: bool,
    reset_kv: bool,
    send_rope: bool,
) -> dict[str, object]:
    hidden_payload = bytes(rows * HIDDEN_SIZE * 2) if load_hidden else b""
    table_payload = bytes(rows * HEAD_DIM * 2) if send_rope else b""
    flags = 0
    if load_hidden:
        flags |= QWEN_LAYER_FULL_FLAG_LOAD_HIDDEN
    if return_hidden:
        flags |= QWEN_LAYER_FULL_FLAG_RETURN_HIDDEN
    if reset_kv:
        flags |= QWEN_LAYER_FULL_FLAG_RESET_KV
    if causal:
        flags |= QWEN_LAYER_FULL_FLAG_CAUSAL
    payload = pack_qwen_layer_full_payload(
        layer_id=layer,
        row_count=rows,
        hidden_size=HIDDEN_SIZE,
        num_heads=NUM_HEADS,
        num_kv_heads=NUM_KV_HEADS,
        head_dim=HEAD_DIM,
        cache_start=cache_start,
        cache_len=cache_start + rows,
        eps_bits=0x358637BD,
        flags=flags,
        hidden_payload=hidden_payload,
        cos_payload=table_payload,
        sin_payload=table_payload,
    )
    response = _request_checked(
        client,
        FpgaOpcode.RUN_QWEN_LAYER,
        payload,
        flags=make_sd_weight_flags(layer),
    )
    parsed = unpack_qwen_layer_full_response_payload(response.payload)
    return _record_response(
        "qwen_layer",
        response,
        {
            "layer": layer,
            "rows": rows,
            "cache_start": cache_start,
            "cache_len": cache_start + rows,
            "load_hidden": load_hidden,
            "return_hidden": return_hidden,
            "causal": causal,
            "reset_kv": reset_kv,
            "rope_source": "request_payload" if send_rope else "board_sd_preloaded",
            "response_layer": parsed.layer_id,
            "response_rows": parsed.row_count,
            "response_cache_len": parsed.cache_len,
            "stage_mask": f"0x{parsed.stage_mask:08x}",
            "active_slot": parsed.active_slot,
            "output_bytes": len(parsed.output_payload),
        },
    )


def run(args: argparse.Namespace) -> dict[str, object]:
    client = FpgaRuntimeClient(args.host, args.port, args.timeout)
    records: list[dict[str, object]] = []

    if args.command == "status":
        records.append(cmd_status(client))
    elif args.command == "clear":
        records.append(cmd_clear(client))
    elif args.command == "load-shared":
        records.append(cmd_load_shared(client))
    elif args.command == "shared-stat":
        records.append(cmd_shared_stat(client))
    elif args.command == "read-shared-prefix":
        records.append(cmd_read_shared_prefix(client, args.bytes))
    elif args.command == "load-shared-chunks":
        records.append(cmd_load_shared_chunks(client, args.chunk_bytes))
    elif args.command == "preload-layer":
        records.append(cmd_preload_layer(client, args.layer))
    elif args.command == "preload-final":
        records.append(cmd_preload_final(client))
    elif args.command == "preload-rope":
        records.append(cmd_preload_rope(client))
    elif args.command == "preload-all":
        records.append(cmd_preload_all(client, force=args.force, shared_chunk_bytes=args.chunk_bytes))
    elif args.command == "embedding":
        if args.load_shared_first:
            records.append(cmd_load_shared(client))
        records.append(cmd_embedding(client, args.tokens))
    elif args.command == "lm-head":
        if args.load_shared_first:
            records.append(cmd_load_shared(client))
        records.append(cmd_lm_head(client))
    elif args.command == "rmsnorm":
        records.append(cmd_rmsnorm(client, args.layer, args.rows, args.rms_kind))
    elif args.command == "qkv":
        records.append(cmd_qkv(client, args.layer, args.rows))
    elif args.command == "kv-gqa":
        records.append(cmd_kv_gqa(
            client,
            args.layer,
            args.start_pos,
            args.kv_tokens,
            args.debug_repeat,
            args.reset_session,
        ))
    elif args.command == "attention-out":
        records.append(cmd_attention_out(client, args.layer, args.rows))
    elif args.command == "swiglu":
        records.append(cmd_swiglu(client, args.layer, args.rows))
    elif args.command == "layer-tail":
        records.append(cmd_layer_tail(client, args.layer, args.rows))
    elif args.command == "qwen-layer":
        records.append(cmd_qwen_layer(
            client,
            args.layer,
            args.rows,
            args.cache_start,
            args.load_hidden,
            args.return_hidden,
            args.causal,
            args.reset_kv,
            args.send_rope,
        ))
    elif args.command == "smoke":
        records.append(cmd_status(client))
        records.append(cmd_preload_all(client, force=args.force, shared_chunk_bytes=args.chunk_bytes))
        records.append(cmd_embedding(client, args.tokens))
        records.append(cmd_lm_head(client))
        records.append(cmd_rmsnorm(client, args.layer, args.rows, "input"))
        records.append(cmd_qkv(client, args.layer, args.rows))
        records.append(cmd_attention_out(client, args.layer, args.rows))
        records.append(cmd_swiglu(client, args.layer, args.rows))
        records.append(cmd_layer_tail(client, args.layer, args.rows))
        records.append(cmd_qwen_layer(client, args.layer, args.rows, 0, True, True, True, True, args.send_rope))

    return {
        "host": args.host,
        "port": args.port,
        "records": records,
        "transport": client.summary(),
    }


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description="Debug board-side SD weight loading over OFQWNRQ1 TCP.")
    parser.add_argument("command", choices=[
        "status",
        "clear",
        "load-shared",
        "shared-stat",
        "read-shared-prefix",
        "load-shared-chunks",
        "preload-layer",
        "preload-final",
        "preload-rope",
        "preload-all",
        "embedding",
        "lm-head",
        "rmsnorm",
        "qkv",
        "kv-gqa",
        "attention-out",
        "swiglu",
        "layer-tail",
        "qwen-layer",
        "smoke",
    ])
    parser.add_argument("--host", default="192.168.8.190")
    parser.add_argument("--port", type=int, default=50052)
    parser.add_argument("--timeout", type=float, default=600.0)
    parser.add_argument("--layer", type=int, default=0)
    parser.add_argument("--rows", type=int, default=1)
    parser.add_argument("--rms-kind", choices=["input", "post", "final"], default="input")
    parser.add_argument("--start-pos", type=int, default=0)
    parser.add_argument("--kv-tokens", type=int, default=36)
    parser.add_argument("--debug-repeat", action="store_true")
    parser.add_argument("--reset-session", action="store_true")
    parser.add_argument("--cache-start", type=int, default=0)
    parser.add_argument("--load-hidden", action="store_true")
    parser.add_argument("--return-hidden", action="store_true")
    parser.add_argument("--causal", action="store_true")
    parser.add_argument("--reset-kv", action="store_true")
    parser.add_argument(
        "--send-rope",
        action="store_true",
        help="Send zero-filled cos/sin payload in qwen-layer requests instead of using SD-preloaded board RoPE tables.",
    )
    parser.add_argument("--tokens", type=int, nargs="+", default=[151643])
    parser.add_argument("--load-shared-first", action="store_true")
    parser.add_argument("--force", action="store_true", help="For preload-all/smoke, clear board SD cache before loading.")
    parser.add_argument("--bytes", type=int, default=DEFAULT_SHARED_CHUNK_BYTES)
    parser.add_argument("--chunk-bytes", type=int, default=DEFAULT_SHARED_CHUNK_BYTES)
    parser.add_argument("--out-json", type=Path)
    return parser.parse_args()


def main() -> int:
    args = parse_args()
    result = run(args)
    text = json.dumps(result, indent=2, ensure_ascii=False)
    print(text)
    if args.out_json is not None:
        args.out_json.parent.mkdir(parents=True, exist_ok=True)
        args.out_json.write_text(text + "\n", encoding="utf-8")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
