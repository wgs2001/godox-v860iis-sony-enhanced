"""Read-only V860IIS V1.7 reader. Format reference in AVR.md."""
import hashlib
import re

from check_baseline import SAMPLES


def read_records(body):
    image = bytearray()
    base = 0
    lines = body.split(b"\r\n")
    if lines[-2:] != [b":00000001FF", b""]:
        raise ValueError("missing final EOF record")
    for number, line in enumerate(lines[:-2], 1):
        if not re.fullmatch(rb":(?:[A-F0-9]{2}){5,21}", line):
            raise ValueError(f"invalid HEX syntax at line {number}")
        record = bytes.fromhex(line[1:].decode("ascii"))
        data = record[4:-1]
        if len(data) != record[0] or sum(record) % 256:
            raise ValueError(f"bad length or checksum at line {number}")
        address = int.from_bytes(record[1:3], "big")
        if record[3] == 2:
            if base or len(image) != 65536 or address or data != b"\x10\x00":
                raise ValueError("unexpected segment change")
            base = 65536
        elif record[3] == 0 and data:
            if address + base != len(image) or address + len(data) > 65536:
                raise ValueError(f"non-contiguous address at line {number}")
            image.extend(data)
        else:
            raise ValueError(f"unexpected record at line {number}")
    if len(image) != 0x137B8:
        raise ValueError("incomplete application")
    return bytes(image)


def original_image(path):
    with path.open("rb") as stream:
        raw = stream.read(224507)
    if len(raw) != 224506 or hashlib.sha256(raw).hexdigest() != SAMPLES[224506][1]:
        raise ValueError("expected pinned Sony V1.7 FRI")
    decoded = bytearray()
    for index, value in enumerate(raw):
        shift = 2 + index % 4
        decoded.append(((value << shift) | (value >> (8 - shift))) & 255)
    if decoded[:16] != b"V860IIS\0" + b"\xff" * 7 + b"\0":
        raise ValueError("unexpected Sony header")
    body = decoded[32:]
    if hashlib.md5(body, usedforsecurity=False).digest() != decoded[16:32]:
        raise ValueError("container digest mismatch")
    return read_records(body)
