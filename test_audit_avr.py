import struct
import tempfile
import unittest
import zlib
from pathlib import Path
from unittest.mock import patch

from audit_avr import GUARDS, changed_controls, check_controls
from audit_avr import indexed_bases, join_master, SAMPLES, SPANS, inspect_block, read_reference, relative


def controls():
    return dict(kind="famb", wireless_ram=0x3788, cfn_sel_ram=0x2F41,
                opt_btn=dict(kind="sony", addr=0xAABE, orig_hex="809188378f5f80938837"),
                cfn_val_up=0xB36A, cfn_val_up_orig="8091412f",
                cfn_val_dn=0xBFB6, cfn_val_dn_orig="8091412f")


class AuditTest(unittest.TestCase):
    def test_control_sites(self):
        check_controls(controls())
        with self.assertRaises(ValueError):
            check_controls(controls(), bytes(0x137B8))
        with self.assertRaises(ValueError):
            check_controls(dict(controls(), cfn_val_dn_orig="80918837"))

    def test_protected_intervals(self):
        original = bytes(0x137B8)
        regions = list(GUARDS.items()) + [(name, (s, e-s)) for name, (s, e, *_) in SPANS.items()]
        self.assertEqual(len(regions), 9)
        for name, (start, size) in regions:
            for index in (start, start+size-1, start+size):
                candidate = bytearray(original)
                candidate[index] = 1
                self.assertEqual(changed_controls(original, candidate),
                                 [] if index == start+size else [name])
        with self.assertRaises(ValueError):
            changed_controls(original, original[:-1])

    def test_word_offsets(self):
        self.assertEqual(relative(0xB86C, 0x303, 12), 0xBE74)
        self.assertEqual(relative(0xC4D8, 0x31C, 12), 0xCB12)
        self.assertEqual(relative(0xBAEE, 0x1C2, 12), 0xBE74)
        self.assertEqual(relative(0xC79E, 0x1B9, 12), 0xCB12)
        self.assertEqual(relative(20, 0xffe, 12), 18)
        self.assertEqual(relative(20, 0x7f, 7), 20)

    def test_parse_without_execution(self):
        with tempfile.TemporaryDirectory() as tmp:
            doc = Path(tmp) / "ref.py"
            flash = dict(controls(), extra_caves=[], fec_up_cave={}, fec_dn_cave={})
            for name in ("master_dial_up", "master_dial_dn"):
                start, end = SPANS[name][:2]
                flash[name] = dict(addr=start, orig_hex="0000")
                flash["extra_caves"].append(dict(start=start+2, end=end, orig_hex="abcd"))
            source = "raise RuntimeError()\nSPEC=" + repr({
                "fri_sha256": SAMPLES[224506][1], "id": "v860iis", "payload_size": 0x137B8,
                "power_spec": dict(dial_up={}, dial_dn={}), "flash_ext": flash})
            doc.write_text(source)
            self.assertEqual(read_reference(doc)["master_dial_up"]["orig_hex"], "0000abcd")
            for bad in (source.replace("v860iis", "v860iin"),
                        source.replace(SAMPLES[224506][1], "wrong"),
                        source.replace("SPEC=", "SPEC=run()\nOTHER=")):
                doc.write_text(bad)
                with self.assertRaises(ValueError):
                    read_reference(doc)

    def test_master_requires_unique_continuation(self):
        start, end = SPANS["master_dial_up"][:2]
        head = dict(addr=start, orig_hex="0000")
        tail = dict(start=start+2, end=end, orig_hex="abcd")
        for tails in ([], [tail, tail], [dict(tail, start=start+4)]):
            with self.assertRaises(ValueError):
                join_master("master_dial_up", head, tails)

    def test_indexed_addresses(self):
        words = (0x58a3, 0x4cb8, 0x58e3, 0x4cf8, 0x55e9, 0x4cf8,
                 0x5dec, 0x4df0, 0x5dec, 0x4db0)
        self.assertEqual(indexed_bases(struct.pack("<10H", *words)),
                         {0x377d: 2, 0x37a7: 1, 0x2f24: 1})

    def test_image_and_control_flow(self):
        for code, valid in [(b'\x01\xc0', True), (b'\x02\xc0', False),
                            (b'\x0e\x94', False)]:
            span = (2, 4, 6, zlib.crc32(code), 1, 1)
            block = dict(start=2, end=4, exit=6, orig_hex=code.hex())
            with patch.dict(SPANS, {"fixture": span}):
                if valid:
                    inspect_block("fixture", block, bytes(2) + code)
                else:
                    with self.assertRaises(ValueError):
                        inspect_block("fixture", block)
                with self.assertRaises(ValueError):
                    inspect_block("fixture", block, bytes(4))
                with self.assertRaises(ValueError):
                    inspect_block("fixture", dict(block, orig_hex="0000"))
