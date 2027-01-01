"""Read-only binary inventory; no device access, extraction or patching."""
import argparse
import hashlib
import json
import math
from collections import Counter
from pathlib import Path

MAX_SIZE = 64 * 1024 * 1024

def inspect(path):
    path = Path(path)
    if not path.is_file():
        raise ValueError("Input must be a regular file")
    with path.open("rb") as f:
        data = f.read(MAX_SIZE + 1)
    if not data or len(data) > MAX_SIZE:
        raise ValueError("Input must be 1 byte to 64 MiB")
    n = len(data)
    entropy = -sum((c/n)*math.log2(c/n) for c in Counter(data).values())
    signatures = {
        b"Rar!\x1a\x07": "RAR archive",
        b"PK\x03\x04": "ZIP archive",
        b"7z\xbc\xaf\x27\x1c": "7z archive",
        b"\x7fELF": "ELF executable",
    }
    kind = next((label for sig, label in signatures.items() if data.startswith(sig)), "unknown; not identified as raw firmware")
    return {
        "filename": path.name,
        "size_bytes": n,
        "sha256": hashlib.sha256(data).hexdigest(),
        "format_hint": kind,
        "entropy_bits_per_byte": round(entropy, 4),
        "first_32_bytes_hex": data[:32].hex(),
        "model_verified": False,
        "flash_safe": False,
        "note": "Fingerprint only. Entropy and signatures do not prove firmware compatibility or encryption.",
    }

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("file", type=Path)
    args = parser.parse_args()
    try:
        print(json.dumps(inspect(args.file), indent=2, ensure_ascii=False))
    except (OSError, ValueError) as exc:
        parser.exit(2, f"error: {exc}\n")

if __name__ == "__main__":
    main()
