import hashlib
import tempfile
import unittest
from pathlib import Path
from tools.inspect_firmware import inspect

class InspectorTests(unittest.TestCase):
    def check(self, payload, expected_kind):
        with tempfile.TemporaryDirectory() as d:
            p = Path(d) / "sample.bin"
            p.write_bytes(payload)
            result = inspect(p)
            self.assertEqual(result["sha256"], hashlib.sha256(payload).hexdigest())
            self.assertEqual(result["size_bytes"], len(payload))
            self.assertEqual(result["format_hint"], expected_kind)
            self.assertFalse(result["model_verified"])
            self.assertFalse(result["flash_safe"])
            self.assertEqual(p.read_bytes(), payload)

    def test_rar(self):
        self.check(b"Rar!\x1a\x07\x00dummy", "RAR archive")

    def test_unknown(self):
        self.check(b"\x00" * 32, "unknown; not identified as raw firmware")

    def test_empty_rejected(self):
        with tempfile.TemporaryDirectory() as d:
            p = Path(d) / "empty"
            p.touch()
            with self.assertRaises(ValueError):
                inspect(p)

    def test_missing_rejected(self):
        with tempfile.TemporaryDirectory() as d:
            with self.assertRaises(ValueError):
                inspect(Path(d) / "missing")

if __name__ == "__main__":
    unittest.main()
