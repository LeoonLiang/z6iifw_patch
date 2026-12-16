import struct
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from analyze_write_bench import MAGIC, describe, parse_status


def status_v3():
    span = 12443648
    header = [0] * 32
    header[0] = MAGIC
    header[1] = 3
    header[2] = 0
    header[3] = 4
    header[4] = 0
    header[5] = 4
    header[6] = 8
    header[7] = span
    header[8] = 48000000
    header[9] = 12441600
    header[10] = 64
    header[11] = 4096
    header[13] = ord('A')
    header[14] = 4 * 8 * span
    header[15] = 4 * 8 * span
    header[24] = 1
    header[25] = 24
    header[26] = span * 24
    header[31] = (~MAGIC) & 0xffffffff
    data = bytearray(struct.pack('<32I', *header))
    for index, chunk in enumerate((2097152, 4194304, 8388608, span)):
        ticks = 48000000
        record = [index, chunk, chunk, ticks, ticks + 100, 0, 0, 0,
                  8 * span, ord('A'), ticks // 4, ticks // 2, 8, 8, 100, ticks + 100]
        data.extend(struct.pack('<16I', *record))
    return bytes(data)


class WriteBenchParseTests(unittest.TestCase):
    def test_parse_v3_status_and_metrics(self):
        parsed = parse_status(status_v3())
        header = parsed['header']
        self.assertEqual(header['version'], 3)
        self.assertEqual(header['cases'], 4)
        self.assertEqual(header['completed'], 4)
        first = parsed['records'][0]
        self.assertEqual(first['volume'], 'A')
        self.assertAlmostEqual(first['data_mb_s'], 99.549184, places=6)
        self.assertAlmostEqual(first['fps_for_frame_span'], 8.0, places=6)
        self.assertIn('case 3', describe(parsed))

    def test_rejects_bad_footer(self):
        data = bytearray(status_v3())
        struct.pack_into('<I', data, 124, 0)
        with self.assertRaises(ValueError):
            parse_status(bytes(data))


if __name__ == '__main__':
    unittest.main()
