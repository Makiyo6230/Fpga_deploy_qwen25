"""PS-scheduled single-request generation client.

The legacy qwen2_generate_fpga module remains unchanged. This entry point only
tokenizes on Orin and lets the PS execute the prefilling/decode state machine.
"""

from __future__ import annotations

import argparse
import json
from pathlib import Path
from typing import Any

from .fpga_runtime_client import FpgaRuntimeClient


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description="Run one PS-scheduled Qwen request")
    parser.add_argument("--model-path", required=True)
    parser.add_argument("--prompt", required=True)
    parser.add_argument("--fpga-host", required=True)
    parser.add_argument("--fpga-port", type=int, default=50052)
    parser.add_argument("--fpga-timeout", type=float, default=1800.0)
    parser.add_argument("--max-new-tokens", type=int, default=1)
    parser.add_argument("--stop-token-id", type=int, default=0xFFFFFFFF)
    parser.add_argument("--output-json", type=Path)
    parser.add_argument("--fpga-ping", action="store_true")
    parser.add_argument(
        "--disable-pl-kv-direct",
        action="store_true",
        help="Use the legacy PS compact shadow K/V path for A/B debugging on PL-KV bitstreams.",
    )
    parser.add_argument(
        "--debug-trace",
        action="store_true",
        help="Request a small PS scheduler trace trailer; does not return intermediate activations.",
    )
    return parser.parse_args()


def tokenize_prompt(model_path: str, prompt: str) -> list[int]:
    from transformers import AutoTokenizer

    tokenizer = AutoTokenizer.from_pretrained(model_path, local_files_only=True)
    messages = [{"role": "user", "content": prompt}]
    chat_text = tokenizer.apply_chat_template(messages, tokenize=False, add_generation_prompt=True)
    encoded = tokenizer(chat_text, add_special_tokens=False, return_tensors="np")
    input_ids = encoded["input_ids"]
    return [int(token_id) for token_id in input_ids.reshape(-1).tolist()]


def main() -> None:
    args = parse_args()
    input_ids = tokenize_prompt(args.model_path, args.prompt)
    client = FpgaRuntimeClient(args.fpga_host, args.fpga_port, args.fpga_timeout)
    if args.fpga_ping:
        client.ping()
    result = client.run_generate(
        input_ids,
        args.max_new_tokens,
        stop_token_id=args.stop_token_id,
        debug_trace=args.debug_trace,
        disable_pl_kv_direct=args.disable_pl_kv_direct,
    )

    from transformers import AutoTokenizer

    tokenizer = AutoTokenizer.from_pretrained(args.model_path, local_files_only=True)
    generated_ids = result["generated_tokens"]
    response_text = tokenizer.decode(generated_ids, skip_special_tokens=True)
    output: dict[str, Any] = {
        "mode": "ps_single_request_run_generate",
        "model_path": args.model_path,
        "prompt": args.prompt,
        "input_ids": input_ids,
        "generated_ids": generated_ids,
        "response": response_text,
        "max_new_tokens": args.max_new_tokens,
        "fpga": result,
        "transport": client.summary(include_requests=False),
    }
    print(json.dumps(output, ensure_ascii=False, indent=2))
    if args.output_json is not None:
        args.output_json.write_text(json.dumps(output, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
