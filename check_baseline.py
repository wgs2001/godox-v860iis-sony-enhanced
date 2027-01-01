"""Read-only comparison with the V860IIS V1.7 reference sample."""
import argparse
import hashlib
import re
from pathlib import Path

SAMPLES = {
    180973: ("RAR", "cf806531a0378ef1d57777bdf7168e133d8aa1ebaeffdabc5812f3c8f05dc66f"),
    224506: ("FRI", "4d09e5ec63d3e9789b2bbb26ba250bafd4fffe9018d11dcfd92f4293d14c598c"),
}


def check(path, reference=None):
    if not path.is_file() or path.stat().st_size not in SAMPLES:
        raise ValueError("unexpected file type or length")
    with path.open("rb") as stream:
        data = stream.read(max(SAMPLES) + 1)
    digest = hashlib.sha256(data).hexdigest()
    kind, expected = SAMPLES.get(len(data), ("unknown", None))
    if digest != expected:
        raise ValueError(f"sample mismatch: {digest}")
    if reference is not None:
        if kind != "FRI":
            raise ValueError("reference comparison requires the original FRI")
        doc = reference / "devices" / "v860iis" / "README.md"
        source = doc.read_text(encoding="utf-8")
        hashes = re.findall(r"(?i)\b[0-9a-f]{64}\b", source)
        if ("V860IIS_V1.7.fri" not in source or
                digest not in {h.lower() for h in hashes} or
                not re.search(r"\b224,?506\b", source)):
            raise ValueError("Sony V1.7 reference metadata missing or inconsistent")
    return f"V860IIS V1.7 {kind} sample match: {digest}"


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("file", type=Path)
    parser.add_argument("--reference", type=Path, help="local godox-firmware-lab root")
    args = parser.parse_args()
    try:
        print(check(args.file, args.reference))
    except (OSError, ValueError) as error:
        parser.error(str(error))
