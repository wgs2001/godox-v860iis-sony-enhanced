"""Read-only control-flow checks for the six published Sony AVR excerpts."""
import argparse
import ast
import hashlib
import struct
import zlib
from pathlib import Path

from check_baseline import SAMPLES
from sony_image import original_image
from native_checks import verify_native

# Byte addresses, exclusive end, expected exit, excerpt CRC32, RJMPs, exit RJMPs.
SPANS = {
    "dial_up": (0xB696, 0xB86E, 0xBE74, 0x7A4F23D4, 49, 24),
    "dial_dn": (0xC2FA, 0xC4DA, 0xCB12, 0x01505268, 50, 25),
    "fec_up_cave": (0xB97C, 0xBAF0, 0xBE74, 0x14439944, 43, 20),
    "fec_dn_cave": (0xC636, 0xC7A0, 0xCB12, 0x8D88EC41, 38, 20),
    "master_dial_up": (0xB45E, 0xB666, 0xBE74, 0x433E10D6, 49, 24),
    "master_dial_dn": (0xC0B8, 0xC2CA, 0xCB12, 0x6A568D02, 51, 25),
}


# These are small, known non-target sites, not the whole wireless/menu implementation.
GUARDS = {
    "sony_wireless": (0xAABE, 10),
    "cfn_up": (0xB36A, 4),
    "cfn_dn": (0xBFB6, 4),
}


def check_controls(flash, image=None):
    opt = flash["opt_btn"]
    if (opt["kind"] != "sony" or flash["wireless_ram"] != 0x3788
            or flash["cfn_sel_ram"] != 0x2F41):
        raise ValueError("wrong Sony controls")
    # LDS R24, wireless / SUBI R24, 255 / STS wireless, R24
    controls = {"sony_wireless": (opt["addr"], opt["orig_hex"],
                                  (0x9180, 0x3788, 0x5F8F, 0x9380, 0x3788))}
    for direction in ("up", "dn"):
        key = "cfn_val_" + direction
        controls["cfn_" + direction] = (flash[key], flash[key + "_orig"], (0x9180, 0x2F41))
    for name, (addr, raw, words) in controls.items():
        data = bytes.fromhex(raw)
        if (addr, len(data)) != GUARDS[name] or data != struct.pack("<%dH" % len(words), *words):
            raise ValueError(name + ": unexpected control instructions")
        if image is not None and image[addr:addr+len(data)] != data:
            raise ValueError(name + ": original image differs")


def changed_controls(original, candidate):
    if len(original) != 0x137B8 or len(candidate) != len(original):
        raise ValueError("two equal-sized raw Sony application images required")
    regions = {name: (start, end - start) for name, (start, end, *_) in SPANS.items()}
    regions.update(GUARDS)
    return [name for name, (addr, size) in regions.items()
            if original[addr:addr+size] != candidate[addr:addr+size]]


def join_master(name, head, tails):
    start, end, out = SPANS[name][:3]
    matches = [t for t in tails if t["start"] == start + 2 and t["end"] == end]
    if head["addr"] != start or len(bytes.fromhex(head["orig_hex"])) != 2 or len(matches) != 1:
        raise ValueError(name + ": missing or ambiguous contiguous instructions")
    return dict(start=start, end=end, exit=out,
                orig_hex=head["orig_hex"] + matches[0]["orig_hex"])


def read_reference(path, image=None):
    # Parse literals only. Never import or run the downloaded module.
    tree = ast.parse(path.read_text(encoding="utf-8-sig"))
    specs = [n.value for n in tree.body if isinstance(n, ast.Assign)
             and any(isinstance(t, ast.Name) and t.id == "SPEC" for t in n.targets)]
    if len(specs) != 1:
        raise ValueError("one literal Sony SPEC required")
    spec = ast.literal_eval(specs[0])
    if (spec.get("fri_sha256") != SAMPLES[224506][1] or spec.get("id") != "v860iis"
            or spec.get("payload_size") != 0x137B8):
        raise ValueError("unexpected Sony reference identity")
    power, flash = spec["power_spec"], spec["flash_ext"]
    if flash["kind"] != "famb":
        raise ValueError("unexpected device family")
    check_controls(flash, image)
    found = {}
    for name in SPANS:
        if name.startswith("master_"):
            found[name] = join_master(name, flash[name], flash["extra_caves"])
        elif name.startswith("dial_"):
            found[name] = power[name]
        else:
            found[name] = flash[name]
    return found


def relative(pc, field, bits):
    sign = 1 << (bits - 1)
    return pc + 2 + 2 * ((field ^ sign) - sign)


def indexed_bases(data):
    # Adjacent SUBI / SBCI on X or Z yield a base, not an absolute RAM address.
    words = [w for w, in struct.iter_unpack("<H", data)]
    counts = {}
    for lo, hi in zip(words, words[1:]):
        reg = (lo >> 4) & 15
        if (lo >> 12 != 5 or hi >> 12 != 4 or reg not in (10, 14)
                or ((hi >> 4) & 15) != reg + 1):
            continue
        low = (lo & 15) | ((lo >> 4) & 240)
        high = (hi & 15) | ((hi >> 4) & 240)
        base = -(low + 256 * high) & 65535
        counts[base] = counts.get(base, 0) + 1
    return counts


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
    if name.startswith(("dial_", "master_", "fec_")):
        expected = {0x2F24: 20} if name.startswith("fec_") else {0x377D: 24, 0x37A7: 10}
        if indexed_bases(data) != expected:
            raise ValueError(name + ": indexed base mismatch")
    return f"{name}: {len(data)} bytes, {exits}/{count} RJMP to {out:#06x}"


def check_dispatch(image):
    # Flash byte addresses. CALL stores an absolute word address, RCALL a
    # signed displacement in words relative to the following instruction.
    for site, expected in ((0xCC14, 0xB308), (0xCC1E, 0xBF52),
                           (0xCC2A, 0xB308), (0xCC34, 0xBF52)):
        word, operand = struct.unpack_from("<HH", image, site)
        if word == 0x940E:
            target = operand * 2
        elif word >> 12 == 0xD:
            target = relative(site, word & 4095, 12)
        else:
            raise ValueError(f"expected a direct call at {site:#x}")
        if target != expected:
            raise ValueError(f"unexpected target at {site:#x}")
    for site, exit_pc in ((0xB334, 0xBF50), (0xBF7E, 0xCBDA)):
        load, address, compare, branch, jump = struct.unpack_from("<5H", image, site)
        if ((load, address, compare, branch) != (0x9180, 0x2ED8, 0x3081, 0xF409)
                or jump >> 12 != 0xC or relative(site + 8, jump & 4095, 12) != exit_pc
                or struct.unpack_from("<H", image, exit_pc)[0] != 0x9508):
            raise ValueError(f"unexpected early return at {site:#x}")


def audit(fri, reference, app=None, candidate=None):
    image = original_image(fri)
    if app is not None and app.read_bytes() != image:
        raise ValueError("supplied application differs from the pinned FRI")
    blocks = read_reference(reference, image)
    rows = [inspect_block(name, blocks[name], image) for name in SPANS]
    check_dispatch(image)
    rows.append(verify_native(image))
    for table, start, end in ((0x7DC, 0xB3CA, 0xBE74), (0x83E, 0xC01C, 0xCB12)):
        targets = [word * 2 for word in struct.unpack_from("<24H", image, table)]
        if not all(start <= pc <= end for pc in targets):
            raise ValueError(f"out-of-range dispatch table at {table:#x}")
        rows.append(f"Flash {table:#x} (byte targets): " +
                    " ".join(f"{i}={pc:04X}" for i, pc in enumerate(targets)))
    rows.append("Four calls and two conditional returns verified in original image.")
    rows.append("Shared exits include wireless master. No on-camera entry verified.")
    rows.append(f"Verified {len(image)} application bytes from FRI, six spans and three controls. "
                f"SHA256 {hashlib.sha256(image).hexdigest()}")
    if candidate is not None:
        changes = changed_controls(image, candidate.read_bytes())
        if changes:
            raise ValueError("shared or non-target code changed: " + ", ".join(changes))
        rows.append("Nine regions unchanged. Other bytes and hardware behavior NOT verified.")
    return rows


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("fri", type=Path)
    p.add_argument("reference", type=Path, help="upstream keypatch/devices/v860iis.py")
    p.add_argument("--app", type=Path, help="optional raw application at byte address zero")
    p.add_argument("--candidate", type=Path, help="optional same-layout raw image for comparison")
    args = p.parse_args()
    try:
        print(*audit(args.fri, args.reference, args.app, args.candidate), sep="\n")
    except (ValueError, OSError, SyntaxError, KeyError, TypeError, AttributeError) as exc:
        p.error(str(exc))
