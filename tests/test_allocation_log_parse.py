import struct
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from analyze_zrv_source import ALLOC_RECORD, read_allocations


class AllocationLogParseTest(unittest.TestCase):
    def test_generic_and_class_entries(self):
        entries = [
            (2 | (0 << 8) | (0 << 16), 13000000, 22000000, 12000000),
            (2 | ((0x80 | 15) << 8) | (0 << 16), 13000000, 4, 0xd320000),
            (5 | ((0x80 | 44) << 8) | (1 << 16), 13000000, 0, 0x34c800),
        ]
        data = struct.pack('<I', len(entries)) + b''.join(ALLOC_RECORD.pack(*entry) for entry in entries)
        allocations = read_allocations(data, 0)
        self.assertEqual([item['backend'] for item in allocations], ['generic', 'class', 'class'])
        self.assertEqual([item['pool'] for item in allocations], [0, 15, 44])
        self.assertEqual([item['stage'] for item in allocations],
                         ['slot1_input', 'slot1_input', 'slot2_output'])
        self.assertEqual(allocations[2]['result'], 'allocator_failed')

    def test_arena_stage_and_class(self):
        data = struct.pack('<I', 1) + ALLOC_RECORD.pack(
            23 | ((0x80 | 48) << 8), 13103103, 1, 92274688)
        allocation = read_allocations(data, 0)[0]
        self.assertEqual(allocation['stage'], 'arena')
        self.assertEqual(allocation['backend'], 'class')
        self.assertEqual(allocation['pool'], 48)
        self.assertEqual(allocation['requested_bytes'], 13103103)

    def test_class_63_and_rejects_out_of_range(self):
        data = struct.pack('<I', 1) + ALLOC_RECORD.pack(2 | ((0x80 | 63) << 8), 1, 2, 3)
        self.assertEqual(read_allocations(data, 0)[0]['pool'], 63)
        for bad in (0x80 | 64, 2, 0xff):
            data = struct.pack('<I', 1) + ALLOC_RECORD.pack(2 | (bad << 8), 1, 2, 3)
            with self.assertRaises(ValueError):
                read_allocations(data, 0)


if __name__ == '__main__':
    unittest.main()
