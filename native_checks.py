"""Bounded checks of V1.7 control paths. All program counters use bytes."""
import struct


def word(image, pc):
    return struct.unpack_from("<H", image, pc)[0]


def expect(image, pc, *words):
    if struct.unpack_from(f"<{len(words)}H", image, pc) != words:
        raise ValueError(f"unexpected native instructions at {pc:#x}")


def immediate(op):
    return ((op >> 4) & 0xf0) | (op & 15)


def trace_fec(image, start, end, exit_pc, value):
    """Follow one byte through the two scalar comparisons, stopping at the shared exit."""
    expect(image, start, 0x9180, 0x2f79)
    pc = start + 4
    flags = {}
    written = None
    for _ in range(48):
        if pc == exit_pc:
            return written
        if not start < pc < end:
            raise ValueError(f"unexpected scalar branch to {pc:#x}")
        op = word(image, pc)
        pc += 2
        if op & 0xf0f0 == 0x3080:  # CPI r24,K
            flags = {0: value < immediate(op), 1: value == immediate(op)}
        elif op == 0x2388:  # AND r24,r24
            flags[1] = value == 0
        elif op & 0xf800 == 0xf000 and (op & 7) in flags:
            if flags[op & 7] != bool(op & 0x400):
                pc += 2 * (((op >> 3) & 127) - (128 if op & 0x200 else 0))
        elif op >> 12 == 12:  # RJMP
            pc += 2 * ((op & 4095) - (4096 if op & 2048 else 0))
        elif op & 0xf0f0 == 0xe080:
            value = immediate(op)
        elif op in (0x9380, 0x9210) and written is None:
            expect(image, pc, 0x2f79)
            pc += 2
            written = 0 if op == 0x9210 else value
        else:
            raise ValueError(f"unsupported scalar operation at {pc-2:#x}")
    raise ValueError("scalar path did not terminate")


def power_indices(image):
    # CPI 43; BRCS to table lookup, otherwise RJMP to the default store.
    expect(image, 0x6c78, 0xe090, 0x328b, 0x0591, 0xf008, 0xc05e,
           0x01fc, 0x2788, 0x53ed, 0x4ffc, 0x4f8f, 0x940c, 0x9493)
    expect(image, 0x6d3e, 0x9210, 0x3793, 0x9508)
    indices = []
    for code, target in enumerate(struct.unpack_from("<43H", image, 0x786)):
        pc = target * 2
        if code % 2:
            if pc != 0x6d3e:
                raise ValueError("odd power code has a different default")
            continue
        if pc == 0x6c90:
            expect(image, pc, 0x9210, 0x3793, 0x9508)
            indices.append(0)
        else:
            if not 0x6c96 <= pc <= 0x6d36 or word(image, pc) & 0xf0f0 != 0xe080:
                raise ValueError("unexpected power table target")
            expect(image, pc + 2, 0x9380, 0x3793, 0x9508)
            indices.append(immediate(word(image, pc)))
    if indices != list(range(21, -1, -1)):
        raise ValueError("unexpected power index sequence")
    return indices


def verify_native(image):
    power_indices(image)
    expect(image, 0xb130, 0x3088, 0xf081)
    expect(image, 0xb154, 0x9180, 0x2ed8, 0x1181, 0xc001, 0xdbec)
    expect(image, 0xb23a, 0x3018, 0xf009, 0xc04a, 0xc023)
    expect(image, 0xb290, 0xe081, 0x9190, 0x2ed8, 0x1191, 0xe080, 0x9380, 0x2ed8)
    expect(image, 0x63c8, 0xe167, 0xe080, 0x940e, 0x0bfb, 0x9380, 0x2f79)
    expect(image, 0x6854, 0x9140, 0x2f79, 0x1784, 0xf409)
    expect(image, 0x685e, 0xe167, 0xe080, 0x940e, 0x0c38)
    for start, end, exit_pc, step in ((0xbaf0, 0xbc0e, 0xbe74, -2),
                                      (0xc7a0, 0xc8be, 0xcb12, 2)):
        for value in range(-18, 19, 2):
            written = trace_fec(image, start, end, exit_pc, value & 255)
            expected = max(-18, min(18, value + step))
            actual = value & 255 if written is None else written
            if actual != expected & 255:
                raise ValueError(f"scalar transition differs at {start:#x}, input {value}")
    return "22 power indices, 38 scalar transitions and key/storage sites verified"
