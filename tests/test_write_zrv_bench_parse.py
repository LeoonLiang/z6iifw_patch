import struct
import unittest

from tools.analyze_write_zrv_bench import CASES, MAGIC, RECORD_WORDS, describe, parse_status


def status():
    data = bytearray(128 + CASES * RECORD_WORDS * 4)
    struct.pack_into('<32I', data, 0, MAGIC, 1, 0, 2, 0, CASES, 48000000, 0, ord('A'),
                     1000, 2, 48000, 1920000, 2400000, 100, 110,
                     1572864, 4096, *([0] * 13), (~MAGIC) & 0xffffffff)
    first = struct.pack_into
    first('<32I', data, 128, 0, 2, 1572864, 4096, 1, 1, 2, 1576960, ord('A'), 5, 0, 0,
          96000, 48000, 2400000, 4800, 1920000, 1, 960000, 960000, 960000,
          1, 480000, 480000, 480000, 0, 0, 960000, 480, 100, 110, 0)
    return bytes(data)


class ZrvBenchParserTest(unittest.TestCase):
    def test_parse_case(self):
        parsed = parse_status(status())
        self.assertEqual(parsed['header']['stage'], 0)
        record = parsed['records'][0]
        self.assertEqual(record['big_calls'], 1)
        self.assertEqual(record['small_calls'], 1)
        self.assertAlmostEqual(record['throughput_mb_s'], 1576960 / 2400000 * 48, places=3)
        self.assertAlmostEqual(record['big_avg_ms'], 20.0, places=6)
        self.assertAlmostEqual(record['small_avg_ms'], 10.0, places=6)
        text = describe(parsed, 'WZS000.BIN')
        self.assertIn('throughput=', text)
        self.assertIn('>16.67ms=', text)


if __name__ == '__main__':
    unittest.main()
