import tempfile
import unittest
import zlib
from pathlib import Path
from unittest.mock import patch

from audit_avr import SAMPLES, SPANS, inspect_block, read_reference, relative


class AuditTest(unittest.TestCase):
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
            source = "raise RuntimeError()\nSPEC=" + repr({
                "fri_sha256": SAMPLES[224506][1],
                "power_spec": {name: {} for name in SPANS}})
            doc.write_text(source)
            self.assertEqual(read_reference(doc).keys(), SPANS.keys())
            doc.write_text(source.replace("dial_dn", "dial_up"))
            with self.assertRaises(ValueError):
                read_reference(doc)
            doc.write_text(source.replace(SAMPLES[224506][1], "wrong"))
            with self.assertRaises(ValueError):
                read_reference(doc)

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
