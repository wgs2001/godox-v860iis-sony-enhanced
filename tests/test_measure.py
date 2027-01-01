import io
import unittest
from tools.measure import analyze

HEADER = "series,setting,reference,sample,ambient,miss\n"


def read(data):
    return analyze(io.StringIO(HEADER + data))


class Measurements(unittest.TestCase):
    def test_stock_and_miss(self):
        low, missing = read("a,1/128+0,210,210,10,0\nb,1/128+0,,,,1\n")
        self.assertEqual(low["error_ev"], 0)
        self.assertEqual(missing["missed_lines"], [3])
        self.assertNotIn("median_ev", missing)

    def test_ttl_conservative(self):
        pair = "a,TTL,210,110,10,0\n"
        self.assertEqual(read(pair*3)[0]["candidate_thirds"], 3)
        for data in [pair*2, pair*3+"a,TTL,,,,1\n", pair*3+"a,TTL,210,210,10,0\n"]:
            self.assertNotIn("candidate_thirds", read(data)[0])

    def test_reject_extended_power(self):
        for level in ("1/128-1/3", "1/128-2/3", "1/256"):
            with self.assertRaises(ValueError):
                read(f"a,{level},210,110,10,0")

    def test_invalid(self):
        for data in ["", "a,TTL,110,2,10,0", "a,TTL,110,nan,10,0", "a,TTL"]:
            with self.assertRaises(ValueError):
                read(data)
