import unittest
from sony_image import read_records


def record(address, kind, data):
    packet = bytes([len(data), address >> 8, address & 255, kind]) + data
    packet += bytes([-sum(packet) & 255])
    return b":" + packet.hex().upper().encode() + b"\r\n"


class SonyRecords(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.image = bytes(i % 251 for i in range(79800))
        cls.lines = []
        for i in range(0, len(cls.image), 16):
            if i == 65536:
                cls.lines.append(record(0, 2, b"\x10\0"))
            cls.lines.append(record(i % 65536, 0, cls.image[i:i+16]))
        cls.lines.append(record(0, 1, b""))

    def test_segment_boundary(self):
        self.assertEqual(read_records(b"".join(self.lines)), self.image)

    def test_invalid_records(self):
        for index, replacement in [(0, b""), (1, self.lines[0]),
                                   (2, self.lines[2].replace(b"20", b"21", 1)),
                                   (4096, record(0, 2, b"\x20\0")),
                                   (-2, b""), (-1, b""), (5, self.lines[-1])]:
            with self.subTest(index=index):
                lines = self.lines.copy()
                lines[index] = replacement
                with self.assertRaises(ValueError):
                    read_records(b"".join(lines))
