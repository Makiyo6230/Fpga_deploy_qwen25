from __future__ import annotations

import sys
from pathlib import Path


REQUIRED_FIELDS = {
    "name:",
    "top_function:",
    "control_interface:",
    "data_interfaces:",
    "dtype:",
}


def main() -> int:
    if len(sys.argv) != 2:
        print("usage: python tools/validate_ip_manifest.py <manifest.yaml>")
        return 2

    path = Path(sys.argv[1])
    text = path.read_text(encoding="utf-8")
    missing = sorted(field for field in REQUIRED_FIELDS if field not in text)
    if missing:
        print(f"{path}: missing fields: {', '.join(missing)}")
        return 1

    print(f"{path}: manifest looks structurally complete")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

