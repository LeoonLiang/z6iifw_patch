import struct
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from analyze_write_bench import (LATENCY_MAGIC, MAGIC, describe, describe_latency,
                                 parse_latency_status, parse_status)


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


def latency_v1():
    cases, max_calls, record_words = 2, 4, 48
    header = [0] * 32
    header[0] = LATENCY_MAGIC
    header[1] = 1
    header[2] = 0
    header[3] = 2
    header[5] = cases
    header[6] = max_calls
    header[7] = record_words
    header[8] = 48000000
    header[10] = ord('A')
    header[19] = 1601600
    header[31] = (~LATENCY_MAGIC) & 0xffffffff
    data = bytearray(struct.pack('<32I', *header))
    records = []
    for index in range(cases):
        record = [0] * record_words
        record[0] = index
        record[1] = 1 if index else 0
        record[2] = 2097152
        record[3] = 2
        record[4] = 2
        record[5] = 4194304
        record[6] = ord('A')
        record[11] = 1600000
        record[12] = 1000000
        record[14] = 400000
        record[15] = 600000
        record[16] = 1
        record[17] = 400000
        record[18] = 2
        record[19] = 2
        record[20] = 1601600 if index else 0
        record[28] = 0
        record[32 + 5] = 1
        record[32 + 6] = 1
        records.append(record)
        data.extend(struct.pack('<%dI' % record_words, *record))
    for index in range(cases):
        calls = [400000, 600000 if index == 0 else 400000, 0, 0]
        data.extend(struct.pack('<4I', *calls))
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

    def test_parse_latency_status_and_call_list(self):
        parsed = parse_latency_status(latency_v1())
        self.assertEqual(parsed['kind'], 'latency')
        self.assertEqual(parsed['header']['cases'], 2)
        first = parsed['records'][0]
        self.assertEqual(first['actual_calls'], 2)
        self.assertEqual(first['call_ticks'], [400000, 600000])
        self.assertAlmostEqual(first['max_write_ticks'] / 48e6 * 1000, 12.5, places=6)
        self.assertAlmostEqual(first['avg_write_ms'], 10.4166667, places=5)
        self.assertEqual(first['histogram'][5], 1)
        self.assertEqual(first['histogram'][6], 1)
        text = describe_latency(parsed, 'L12S000.BIN', True)
        self.assertIn('write_call_ms: 8.333 12.500', text)
        self.assertIn('overruns=0', text)

    def test_rejects_bad_footer(self):
        data = bytearray(status_v3())
        struct.pack_into('<I', data, 124, 0)
        with self.assertRaises(ValueError):
            parse_status(bytes(data))


if __name__ == '__main__':
    unittest.main()
