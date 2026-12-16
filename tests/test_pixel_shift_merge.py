import shutil
import sys
import unittest
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
import nef_lossless
from pixel_shift_merge import GRID_POSITIONS, NOMINAL_16, make_affine_transform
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
