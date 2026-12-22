import json
import struct
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from verify_raw_compress import NEF12_CODES, NEF12_LENGTHS
from zrv_to_dng import (decode_nef, dng_levels, read_exposure_index, stream_frames, wb_neutral,
                       write_dng, zrv_effective_bits, ZRV_MAGIC, ZRV_FRAME_MAGIC,
                       Z62_TARGET, PAGE_BYTES, WB_MAGIC, WB_VERSION, EI_MAGIC,
                       EI_HEADER_WORD)


def encode_nef(raw, seed=512):
    height, width = raw.shape
    vertical = [[seed, seed], [seed, seed]]
    encoded = ''
    for y in range(height):
        horizontal = [0, 0]
        for x in range(width):
            value = int(raw[y, x])
            predictor = vertical[y & 1][x] if x < 2 else horizontal[x & 1]
            difference = value - predictor
            if difference > 0:
                category = difference.bit_length()
                payload = difference
            elif difference < 0:
                category = (-difference).bit_length()
                payload = difference + (1 << category) - 1
            else:
                category = 0
                payload = 0
            length = NEF12_LENGTHS[category]
            prefix = NEF12_CODES[category] >> (14 - length)
            encoded += f'{prefix:0{length}b}'
            if category:
                encoded += f'{payload:0{category}b}'
            if x < 2:
                vertical[y & 1][x] = value
            horizontal[x & 1] = value
    encoded += '0' * (-len(encoded) % 8)
    return int(encoded, 2).to_bytes(len(encoded) // 8, 'big') if encoded else b''


def dng_tags(path):
    data = path.read_bytes()
    offset = struct.unpack_from('<I', data, 4)[0]
    count = struct.unpack_from('<H', data, offset)[0]
    tags = {}
    for index in range(count):
        entry = offset + 2 + index * 12
        tag, kind = struct.unpack_from('<HH', data, entry)
        if kind == 4:
            tags[tag] = struct.unpack_from('<I', data, entry + 8)[0]
    return tags


def dng_field(path, wanted):
    data = path.read_bytes()
    offset = struct.unpack_from('<I', data, 4)[0]
    count = struct.unpack_from('<H', data, offset)[0]
    sizes = {1: 1, 2: 1, 3: 2, 4: 4, 5: 8, 10: 8}
    for index in range(count):
        entry = offset + 2 + index * 12
        tag, kind, n = struct.unpack_from('<HHI', data, entry)
        if tag != wanted:
            continue
        size = sizes[kind] * n
        if size <= 4:
            value = data[entry + 8:entry + 8 + size]
        else:
            pointer = struct.unpack_from('<I', data, entry + 8)[0]
            value = data[pointer:pointer + size]
        return kind, n, value
    return None


def synthetic_zrv():
    data = bytearray(PAGE_BYTES)
    header = [0] * 28
    header[:16] = [ZRV_MAGIC, 13, Z62_TARGET, 64, 24, 16, 36, 12,
                   30000, 1001, 0x02010100, 16, 8, 4, 4, 12]
    header[22:28] = [WB_MAGIC, WB_VERSION, 512, 500, 520, 600]
    struct.pack_into('<28I', data, 0, *header)
    for ordinal, gains, encoding in ((1, None, 1), (2, (600, 500, 520, 700), 1),
                                      (3, None, 3), (4, None, 1)):
        block = [0] * 16
        block[:4] = [ZRV_FRAME_MAGIC, 64, 8 if encoding == 1 else 0, ordinal]
        block[15] = encoding
        if gains:
            block[8:14] = [WB_MAGIC, WB_VERSION, *gains]
        offset = len(data)
        data.extend(bytes(64))
        struct.pack_into('<16I', data, offset, *block)
        data.extend(b'NEFTEST!' if encoding == 1 else bytes())
        data.extend(bytes((-len(data)) % PAGE_BYTES))
    return data


def tiff_rational_signed(path, wanted_tag):
    data = path.read_bytes()
    offset = struct.unpack_from('<I', data, 4)[0]
    count = struct.unpack_from('<H', data, offset)[0]
    for index in range(count):
        entry = offset + 2 + index * 12
        tag, kind, count, value = struct.unpack_from('<HHII', data, entry)
        if tag == wanted_tag:
            if kind != 10 or count != 1:
                raise AssertionError((kind, count))
            return struct.unpack_from('<ii', data, value)
    return None


class Zrv10Tests(unittest.TestCase):
    def test_zrv_white_balance_is_initial_then_per_frame(self):
        data = synthetic_zrv()
        summary = dict(records=0, missing_frames=0, timed_frames=0,
                       write_total_ms=0, write_max_ms=0, end_reason=None)
        frames = list(stream_frames(data, summary))
        self.assertEqual([ordinal for ordinal, _, _ in frames], [1, 2, 4])
        self.assertEqual(frames[0][2], (512, 500, 520, 600))
        self.assertEqual(frames[1][2], (600, 500, 520, 700))
        self.assertEqual(frames[2][2], (600, 500, 520, 700))
        self.assertEqual(summary['missing_frames'], 1)
        self.assertEqual(len(summary['white_balance_updates']), 1)
        self.assertEqual(wb_neutral(frames[0][2]), ((1020, 1024), (1, 1), (1020, 1200)))

    def test_opengate_header_is_supported(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            data = bytearray(PAGE_BYTES)
            header = [ZRV_MAGIC, 13, Z62_TARGET, 64, 2022, 1346, 3040, 12,
                      24, 1, 0x02010100, 2022, 1346, 0, 0, 12]
            struct.pack_into('<16I', data, 0, *header)
            footer = [0] * 16
            footer[:5] = [0x444E455A, 64, 2, 0, 0]
            data.extend(struct.pack('<16I', *footer))
            source = root / 'opengate.zrv'
            source.write_bytes(data)
            result = subprocess.run(
                [sys.executable, str(Path(__file__).resolve().parents[1] / 'tools' / 'zrv_to_dng.py'),
                 str(source), '--output', str(root / 'out.dng')],
                capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)

    def test_liveview_profile_calibrates_reference_white_balance(self):
        profile = json.loads((Path(__file__).resolve().parents[1] / 'tools' /
                              'z62_liveview_color_profile.json').read_text())
        neutral = wb_neutral((832, 512, 512, 832), profile)
        self.assertAlmostEqual(neutral[0][0] / neutral[0][1], 0.618)
        self.assertEqual(neutral[1], (1, 1))
        self.assertAlmostEqual(neutral[2][0] / neutral[2][1], 0.618)
        self.assertEqual(dng_levels(profile, None, 12), (252, 4095))

    def test_dng_accepts_per_frame_as_shot_neutral(self):
        raw = np.zeros((16, 16), dtype=np.uint16)
        with tempfile.TemporaryDirectory() as directory:
            output = Path(directory) / 'frame.dng'
            write_dng(output, raw, as_shot_neutral=((2, 3), (1, 1), (4, 5)))
            data = output.read_bytes()
            ifd = struct.unpack_from('<I', data, 4)[0]
            count = struct.unpack_from('<H', data, ifd)[0]
            entry = next(ifd + 2 + index * 12 for index in range(count)
                         if struct.unpack_from('<H', data, ifd + 2 + index * 12)[0] == 50728)
            offset = struct.unpack_from('<I', data, entry + 8)[0]
            self.assertEqual(struct.unpack_from('<6I', data, offset), (2, 3, 1, 1, 4, 5))

    def test_v13_effective_bits(self):
        header = [0] * 16
        header[1] = 13
        self.assertEqual(zrv_effective_bits(header), 12)
        header[15] = 10
        self.assertEqual(zrv_effective_bits(header), 10)
        header[15] = 12
        self.assertEqual(zrv_effective_bits(header), 12)

    def test_rejects_v1(self):
        header = [0] * 16
        header[1] = 1
        with self.assertRaisesRegex(ValueError, 'expected v13'):
            zrv_effective_bits(header)

    def test_scales_profile_levels_for_10bit(self):
        profile = {'black_level': 63, 'white_level': 4095}
        self.assertEqual(dng_levels(profile, None, 10), (15, 1023))
        self.assertEqual(dng_levels(profile, None, 12), (63, 4095))
        self.assertEqual(dng_levels(profile, 17, 10), (17, 1023))
        self.assertEqual(dng_levels(None, None, 10), (None, 1023))

    def test_nef_roundtrip_and_dng_levels(self):
        base = np.array([[0, 1023, 1, 1022], [1023, 0, 1022, 1]], dtype=np.uint16)
        expected = np.tile(base, (8, 4))
        stream = encode_nef(expected)
        decoded = decode_nef(stream, 16, 16, 512, 4)
        np.testing.assert_array_equal(decoded, expected)
        with tempfile.TemporaryDirectory() as directory:
            output = Path(directory) / 'frame.dng'
            write_dng(output, decoded, black_level=15, source_bits=10,
                      frame_rate=(60000, 1001))
            tags = dng_tags(output)
            self.assertEqual(tags[50714], 15)
            self.assertEqual(tags[50717], 1023)
            self.assertIn(b'NIKON Z 6_2 RAW10\0', output.read_bytes())
            self.assertNotIn(50830, tags)
            self.assertNotIn(50831, tags)
            self.assertEqual(dng_field(output, 50718),
                             (5, 2, struct.pack('<4I', 1, 1, 1, 1)))
            self.assertEqual(dng_field(output, 50719),
                             (4, 2, struct.pack('<2I', 0, 0)))
            self.assertEqual(dng_field(output, 50720),
                             (4, 2, struct.pack('<2I', 16, 16)))
            self.assertEqual(dng_field(output, 51044),
                             (10, 1, struct.pack('<2i', 60000, 1001)))

    def test_exposure_index_metadata_and_dng_baseline(self):
        data = bytearray(PAGE_BYTES)
        struct.pack_into('<6I', data, EI_HEADER_WORD * 4,
                         EI_MAGIC, 1, 200, 100, 3, 8192)
        info = read_exposure_index(data)
        self.assertEqual(info['ei'], 200)
        self.assertEqual(info['offset_thirds'], 3)
        self.assertAlmostEqual(info['exposure_offset_ev'], 1.0)
        self.assertEqual(info['preview_gain_q12'], 8192)
        struct.pack_into('<6I', data, EI_HEADER_WORD * 4,
                         EI_MAGIC, 1, 200, 100, 4, 8192)
        with self.assertRaisesRegex(ValueError, 'ZEI1'):
            read_exposure_index(data)
        struct.pack_into('<6I', data, EI_HEADER_WORD * 4,
                         EI_MAGIC, 1, 1600, 800, 3, 8192)
        info = read_exposure_index(data)
        self.assertEqual(info['base_iso'], 800)
        self.assertEqual(info['ei'], 1600)
        self.assertAlmostEqual(info['exposure_offset_ev'], 1.0)
        struct.pack_into('<6I', data, EI_HEADER_WORD * 4,
                         EI_MAGIC, 1, 1600, 100, 3, 8192)
        with self.assertRaisesRegex(ValueError, 'ZEI1'):
            read_exposure_index(data)
        raw = np.zeros((16, 16), dtype=np.uint16)
        with tempfile.TemporaryDirectory() as directory:
            output = Path(directory) / 'frame.dng'
            write_dng(output, raw, baseline_exposure=(1, 1))
            self.assertEqual(tiff_rational_signed(output, 50730), (1, 1))


if __name__ == '__main__':
    unittest.main()
