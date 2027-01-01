"""Read-only control-flow checks for the four published Sony AVR excerpts."""
import argparse
import ast
import hashlib
import struct
import zlib
from pathlib import Path

from check_baseline import SAMPLES, check

# Byte addresses, exclusive end, expected exit, excerpt CRC32, RJMPs, exit RJMPs.
SPANS = {
    "dial_up": (0xB696, 0xB86E, 0xBE74, 0x7A4F23D4, 49, 24),
    "dial_dn": (0xC2FA, 0xC4DA, 0xCB12, 0x01505268, 50, 25),
    "fec_up_cave": (0xB97C, 0xBAF0, 0xBE74, 0x14439944, 43, 20),
    "fec_dn_cave": (0xC636, 0xC7A0, 0xCB12, 0x8D88EC41, 38, 20),
}


def read_reference(path):
    # Parse literals only. Never import or run the downloaded module.
    tree = ast.parse(path.read_text(encoding="utf-8-sig"))
    found = {}
    identity = False
    for node in ast.walk(tree):
        if not isinstance(node, ast.Dict):
            continue
        fields = {k.value: v.value for k, v in zip(node.keys, node.values)
                  if isinstance(k, ast.Constant) and isinstance(v, ast.Constant)}
        if fields.get("fri_sha256") == SAMPLES[224506][1]:
            identity = True
        for key, value in zip(node.keys, node.values):
            if isinstance(key, ast.Constant) and key.value in SPANS:
                if key.value in found:
                    raise ValueError("duplicate reference block")
                found[key.value] = ast.literal_eval(value)
    if found.keys() != SPANS.keys():
        raise ValueError("missing Sony reference blocks")
    if not identity:
        raise ValueError("reference does not identify the pinned FRI")
    return found


def relative(pc, field, bits):
    sign = 1 << (bits - 1)
    return pc + 2 + 2 * ((field ^ sign) - sign)


def inspect_block(name, block, image=None):
    start, end, out, crc, count, exits = SPANS[name]
    if tuple(block[k] for k in ("start", "end", "exit")) != (start, end, out):
        raise ValueError(name + ": changed address")
    data = bytes.fromhex(block["orig_hex"])
    if len(data) != end - start or zlib.crc32(data) != crc:
        raise ValueError(name + ": excerpt mismatch")
    if image is not None and image[start:end] != data:
        raise ValueError(name + ": application bytes differ")
    jumps = []
    for pc, (word,) in enumerate(struct.iter_unpack("<H", data)):
        addr = start + 2 * pc
        if (word & 0xFE0E) in (0x940C, 0x940E) or (word & 0xFE0F) in (0x9000, 0x9200):
            raise ValueError(name + ": unexpected two-word instruction")
        if word >> 12 == 0xC:
            target = relative(addr, word & 4095, 12)
            jumps.append(target)
        elif word & 0xF800 == 0xF000:
            target = relative(addr, (word >> 3) & 127, 7)
        else:
            continue
        if not (start <= target < end or target == out):
            raise ValueError(f"{name}: unexpected branch {addr:#x} -> {target:#x}")
    if (len(jumps), jumps.count(out)) != (count, exits):
        raise ValueError(name + ": unexpected RJMP distribution")
    return f"{name}: {len(data)} bytes, {exits}/{count} RJMP to {out:#06x}"


def audit(fri, reference, app=None):
    check(fri)
    if fri.stat().st_size != 224506:
        raise ValueError("FRI required")
    blocks = read_reference(reference)
    image = None
    if app is not None:
        if app.stat().st_size != 0x137B8:
            raise ValueError("expected a zero-based V1.7 application image")
        image = app.read_bytes()
    rows = [inspect_block(name, blocks[name], image) for name in SPANS]
    if image is None:
        rows.append("Reference only. Application bytes NOT checked.")
    else:
        rows.append("Four spans match only. Image SHA256 " + hashlib.sha256(image).hexdigest())
    return rows


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("fri", type=Path)
    p.add_argument("reference", type=Path, help="upstream keypatch/devices/v860iis.py")
    p.add_argument("--app", type=Path, help="optional raw application at byte address zero")
    args = p.parse_args()
    try:
        print(*audit(args.fri, args.reference, args.app), sep="\n")
    except (ValueError, OSError, SyntaxError, KeyError, TypeError) as exc:
        p.error(str(exc))
