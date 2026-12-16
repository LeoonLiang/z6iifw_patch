import shutil
import sys
import unittest
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
import nef_lossless
from pixel_shift_merge import (
    GRID_POSITIONS, NOMINAL_16, PXCAL_BYTES, PXCAL_MAGIC, PXCAL_VERSION,
    grid_d7_target, load_pxcal, make_affine_transform, pxcal_checksum,
    quantize_calibration, write_pxcal,
)
from verify_raw_compress import NEF14_CODES, NEF14_LENGTHS


def encode_nef14(raw, seeds=(2048, 2048, 2048, 2048)):
    height, width = raw.shape
    vertical = [[seeds[0], seeds[1]], [seeds[2], seeds[3]]]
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
            length = NEF14_LENGTHS[category]
            prefix = NEF14_CODES[category] >> (14 - length)
            encoded += f'{prefix:0{length}b}'
            if category:
                encoded += f'{payload:0{category}b}'
            if x < 2:
                vertical[y & 1][x] = value
            horizontal[x & 1] = value
    encoded += '0' * (-len(encoded) % 8)
    return int(encoded, 2).to_bytes(len(encoded) // 8, 'big') if encoded else b''


class PixelShiftMergeTests(unittest.TestCase):
    def test_grid_positions_cover_four_by_four(self):
        self.assertEqual(len(GRID_POSITIONS), 16)
        self.assertEqual(set(GRID_POSITIONS),
                         {(x, y) for x in range(4) for y in range(4)})
        self.assertEqual(NOMINAL_16[0], (0.0, 0.0))
        self.assertEqual(NOMINAL_16[15], (0.0, 1.5))

    def test_affine_transform_translation_is_identity_plus_offset(self):
        info = {'width': 6064, 'height': 4040}
        matrix, offset = make_affine_transform(
            {'dx': 1.25, 'dy': -0.5, 'rotation_deg': 0.0,
             'scale_percent': 0.0, 'shear_percent': 0.0}, info)
        np.testing.assert_allclose(matrix, np.eye(2), atol=1e-12)
        np.testing.assert_allclose(offset, [1.25, -0.5], atol=1e-12)

    def test_affine_transform_nominal_uses_nominal_shift(self):
        info = {'width': 6064, 'height': 4040}
        matrix, offset = make_affine_transform(None, info, nominal=(-0.5, 1.5))
        np.testing.assert_allclose(matrix, np.eye(2), atol=1e-12)
        np.testing.assert_allclose(offset, [-0.5, 1.5], atol=1e-12)

    def test_d7_targets_match_firmware_grid(self):
        self.assertEqual(grid_d7_target(0, 16), (0, 0))
        self.assertEqual(grid_d7_target(1, 16), (25, 0))
        self.assertEqual(grid_d7_target(2, 16), (25, 24))
        self.assertEqual(grid_d7_target(3, 16), (0, 24))
        self.assertEqual(grid_d7_target(10, 16), (37, 36))
        self.assertEqual(grid_d7_target(15, 16), (0, 36))
        self.assertEqual(grid_d7_target(1, 4), (25, 0))
        self.assertEqual(grid_d7_target(3, 4), (0, 24))

    def test_pxcal_round_trip_and_checksum(self):
        import tempfile
        profile = {
            'mask': 3,
            'dx4': [0, 1, -1, 2], 'dy4': [0, -2, 1, 0],
            'dx16': [0] + list(range(1, 16)),
            'dy16': [0] + list(range(-1, -16, -1)),
        }
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / 'Z62PXCAL.BIN'
            write_pxcal(path, profile)
            data = path.read_bytes()
            self.assertEqual(len(data), PXCAL_BYTES)
            self.assertEqual(int.from_bytes(data[0:4], 'little'), PXCAL_MAGIC)
            self.assertEqual(int.from_bytes(data[4:8], 'little'), PXCAL_VERSION)
            self.assertEqual(int.from_bytes(data[12:16], 'little'), pxcal_checksum(data))
            loaded = load_pxcal(path)
            self.assertEqual(loaded, profile)
            corrupted = bytearray(data)
            corrupted[20] ^= 1
            broken = Path(directory) / 'broken.bin'
            broken.write_bytes(corrupted)
            self.assertIsNone(load_pxcal(broken))
            self.assertIsNone(load_pxcal(Path(directory) / 'missing.bin'))

    def test_quantize_calibration_keeps_zero_reference_and_phase_sum(self):
        desired = np.array([
            [0.0, 0.0], [0.4, -0.4], [0.2, 0.2], [-0.3, 0.1],
            [-0.2, 0.3], [0.3, -0.2], [-0.4, 0.4], [0.1, -0.1],
            [0.5, 0.2], [-0.5, -0.2], [0.2, 0.3], [-0.2, -0.3],
            [0.3, 0.4], [-0.3, -0.4], [0.1, 0.1], [-0.1, -0.1],
        ])
        offsets = quantize_calibration(desired, 16)
        self.assertEqual(offsets[0].tolist(), [0, 0])
        self.assertEqual(offsets.shape, (16, 2))
        for phase in range(4):
            indices = list(range(4 * phase, 4 * phase + 4))
            for axis in range(2):
                self.assertEqual(int(offsets[indices, axis].sum()),
                                 int(round(float(desired[indices, axis].sum()))))

    @unittest.skipUnless(shutil.which('cc'), 'C compiler unavailable')
    def test_lossless_decoder_round_trip(self):
        rng = np.random.default_rng(1234)
        raw = (1200 + rng.integers(-80, 81, size=(8, 12))).astype(np.uint16)
        stream = encode_nef14(raw)
        decoded = nef_lossless.decode_lossless(stream, raw.shape[1], raw.shape[0],
                                               (2048, 2048, 2048, 2048))
        np.testing.assert_array_equal(decoded, raw)
        with self.assertRaisesRegex(ValueError, 'predictor'):
            nef_lossless.parse_predictor(b'XX' + bytes(8))


if __name__ == '__main__':
    unittest.main()
