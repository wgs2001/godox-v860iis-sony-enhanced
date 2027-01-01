"""Run isolated Sony control branches and the C adapter under AVR GDB's CPU simulator."""
import argparse
from pathlib import Path
import subprocess
import tempfile

from sony_image import original_image

ROOT = Path(__file__).resolve().parent
MCU = "atxmega128a1u"


def simulate(elf, commands):
    script = elf.with_suffix(".gdb")
    script.write_text("set pagination off\ntarget sim\nload\n" + commands)
    run = subprocess.run(["avr-gdb", "-nx", "-batch", str(elf), "-x", str(script)],
                         capture_output=True, text=True, timeout=45)
    if run.returncode or "CHECK_PASSED" not in run.stdout:
        raise ValueError((run.stdout + run.stderr)[-900:])


def check_adapter(folder):
    elf = folder / "test.elf"
    subprocess.run(["avr-gcc", "-mmcu=" + MCU, "-Os", "-fno-tree-switch-conversion", "-g", "-std=c99",
                    "-Wall", "-Wextra", "-Werror", "-pedantic", "control.c",
                    "input.c", "adapter.c", "sony.c", "test_sony.c", "-o", elf],
                   cwd=ROOT, check=True)
    simulate(elf, """break exit
break abort
run
if $_hit_bpnum != 1 || $r24 != 0 || $r25 != 0
  quit 1
end
echo CHECK_PASSED
""")
    print("AVR CPU simulation: adapter tests reached exit(0)")


def check_storage(folder, image):
    # GDB simulator only. Stub both storage calls, never include their bodies.
    source = folder / "storage.S"
    elf = folder / "storage.elf"
    lines = [".text", "ldi r16, 0x3f", "out 0x3e, r16", "ldi r16, 0xff",
             "out 0x3d, r16", "clr r1", "clr r18", "load_next:", "call load_fec",
             "lds r24, 0x2f79", "mov r30, r18", "clr r31", "subi r30, lo8(-expected)",
             "sbci r31, hi8(-expected)", "lpm r25, Z", "cp r24, r25", "brne failed",
             "inc r18", "brne load_next",
             "ldi r18, 238", "stored_next:", "ldi r19, 238", "live_next:",
             "sts 0x2f79, r19", "clr r21", "call compare_fec", "clr r23",
             "cp r18, r19", "breq 1f", "inc r23", "1:", "cp r21, r23", "brne failed",
             "subi r19, 254", "cpi r19, 20", "brne live_next",
             "subi r18, 254", "cpi r18, 20", "brne stored_next",
             "sts 0x2ea8, r1", "call reset_timer", "ldi r26, lo8(600)",
             "ldi r27, hi8(600)", "tick:", "call countdown", "sbiw r26, 1",
             "lds r24, 0x2ea8", "breq elapsed", "tst r24", "brne failed", "rjmp tick",
             "elapsed:", "cpi r24, 1", "brne failed", "sts 0x2ea8, r1",
             "call countdown", "lds r24, 0x2ea8", "tst r24", "brne failed",
             "passed: rjmp passed", "failed: rjmp failed", "expected:",
             ".byte " + ",".join(str(i if i % 2 == 0 and (i <= 18 or i >= 238)
                                    else 0) for i in range(256))]
    for pc, body in [(0x17f6, ["mov r24, r18"]), (0x1870, ["cp r20, r19",
                     "breq 2f", "jmp failed", "2:", "inc r21"])]:
        lines += [f".org {pc}", "tst r24", "brne 1f", "cpi r22, 23", "brne 1f",
                  *body, "ret", "1: jmp failed"]
    for name, start, end in [("load_fec", 0x63c8, 0x6440), ("reset_timer", 0x66a8, 0x66b6),
                             ("countdown", 0x66b6, 0x66d8), ("compare_fec", 0x684c, 0x6868)]:
        part = folder / (name + ".bin")
        part.write_bytes(image[start:end])
        lines += [f".org {start}", name + ":", f'.incbin "{part.name}"']
        if name == "load_fec":
            lines.append("ret")
    lines += [".org 0x6a9a", "ret"]
    source.write_text("\n".join(lines) + "\n")
    subprocess.run(["avr-gcc", "-mmcu=" + MCU, "-nostdlib", source, "-o", elf],
                   check=True, cwd=folder)
    simulate(elf, """break passed
break failed
run
if $_hit_bpnum != 1
  quit 1
end
echo CHECK_PASSED
""")
    print("AVR CPU simulation: 256 load codes, 361 save decisions, 600 ticks + idle matched")


def check_paths(folder, image):
    # Temporary harness only. Replace shared exits with RET in the harness,
    # leaving each tested span and its original byte address intact.
    elf = folder / "scalar.elf"
    source = folder / "scalar.S"
    # Set the simulated stack pointer above all fixture data.
    driver = [".text", "ldi r16, 0x3f", "out 0x3e, r16",
              "ldi r16, 0xff", "out 0x3d, r16", "clr r1"]
    spans = []
    paths = [(0xa9d2, 0xaa10), (0xb288, 0xb2a2), (0xb68c, 0xb86e),
             (0xbaf0, 0xbc0e), (0xc2f0, 0xc4da), (0xc7a0, 0xc8be)]
    for start, end in paths:
        part = folder / f"span{start}.bin"
        part.write_bytes(image[start:end])
        spans += [f".org {start}", f"path{start}:", f'.incbin "{part.name}"']
        if end in (0xaa10, 0xb2a2):
            spans.append("ret")
        elif end in (0xbc0e, 0xc8be):
            spans += [f".org {0xbe74 if end == 0xbc0e else 0xcb12}", "ret"]

    def check_byte(address, expected):
        driver.extend([f"lds r24, {address}", f"cpi r24, {expected & 255}",
                       "breq 1f", "jmp failed", "1:"])

    for selector in (0, 2):
        for mode in range(3):
            driver += [f"ldi r24, {0x10 + mode}", "sts 0x379e, r24",
                       f"ldi r24, {selector}", f"call path{0xa9d2}"]
            result = (mode + 1) % 3 if selector == 0 else int(mode == 0)
            check_byte(0x379e, 0x10 + result)
    for menu in (0, 1):
        for locked in (0, 1):
            driver += [f"ldi r24, {menu}", "sts 0x2f6c, r24",
                       f"ldi r24, {locked}", "sts 0x2ed8, r24", f"call path{0xb288}"]
            check_byte(0x2ed8, locked if menu else 1-locked)
    for start, step in [(0xb68c, -2), (0xc2f0, 2)]:
        for code in range(0, 43, 2):
            driver += [f"ldi r24, {code}", "sts 0x377d, r24", "ldi r30, 0",
                       "ldi r19, 0", f"call path{start}"]
            check_byte(0x377d, max(0, min(42, code + step)))
    for start, delta in [(0xbaf0, -2), (0xc7a0, 2)]:
        for value in range(-18, 19, 2):
            expected = max(-18, min(18, value + delta)) & 255
            driver += [f"ldi r24, {value & 255}", "sts 0x2f79, r24",
                       f"call path{start}"]
            check_byte(0x2f79, expected)
    driver += ["passed: rjmp passed", "failed: rjmp failed"]
    source.write_text("\n".join(driver + spans) + "\n")
    subprocess.run(["avr-gcc", "-mmcu=" + MCU, "-nostdlib", source, "-o", elf],
                   check=True, cwd=folder)
    simulate(elf, """break passed
break failed
run
if $_hit_bpnum != 1
  quit 1
end
echo CHECK_PASSED
""")
    print("AVR CPU simulation: 38 FEC, 44 power, 6 mode and 4 lock cases matched")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("fri", type=Path)
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as directory:
        original = original_image(args.fri)
        check_adapter(Path(directory))
        check_paths(Path(directory), original)
        check_storage(Path(directory), original)
