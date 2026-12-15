#!/usr/bin/env python3
"""Generate experimental RAW exposure-assist Picture Controls from RawLinear.NCP."""
import argparse
import hashlib
import json
import math
from pathlib import Path
import struct

TEMPLATE_SHA256 = 'e941d9fbac71e289beee6a19113551cd9cdc05ace6f975f5aae9227f5d7c73db'
LUT_ENTRIES = 256
LUT_MAX = 32767
PROFILE_NAMES = {'linear': 'RAW ASSIST LIN', 'flat': 'RAW ASSIST FLAT'}


def response(mode, linear, flat_k):
    if mode == 'linear':
        return linear
    if mode == 'flat':
        return math.log1p(flat_k * linear) / math.log1p(flat_k)
    raise ValueError(f'unsupported mode: {mode}')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--template', type=Path, required=True,
                        help='Horshack_RawLinear.NCP from NikonPictureControlsDev')
    parser.add_argument('--mode', choices=('linear', 'flat'), required=True,
                        help='linear follows normalized raw linear response; flat adds a log-like viewing curve')
    parser.add_argument('--flat-k', type=float, default=8.0,
                        help='log lift parameter for flat mode (default: 8)')
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--report', type=Path)
    parser.add_argument('--force', action='store_true',
                        help='replace an existing output or report')
    args = parser.parse_args()
    if args.flat_k <= 0:
        parser.error('--flat-k must be positive')
    if not args.force and (args.output.exists() or (args.report and args.report.exists())):
        parser.error('output or report already exists; use --force to replace them')

    source = args.template.read_bytes()
    if hashlib.sha256(source).hexdigest() != TEMPLATE_SHA256:
        raise ValueError('Template does not match the reviewed Horshack_RawLinear.NCP')
    if len(source) != 638 or source[:4] != b'NCP\0' or source[-4:] != bytes(4):
        raise ValueError('Unexpected NCP container')
    lut_offset = source.find(bytes.fromhex('000c001800250031'))
    if lut_offset < 0 or lut_offset + 2 * LUT_ENTRIES != len(source) - 4:
        raise ValueError('Unexpected RawLinear LUT location')

    source_lut = struct.unpack_from('>256H', source, lut_offset)
    output_lut = []
    rows = []
    for index, raw_value in enumerate(source_lut):
        linear = raw_value / LUT_MAX
        normalized = response(args.mode, linear, args.flat_k)
        encoded = min(LUT_MAX, max(0, round(normalized * LUT_MAX)))
        output_lut.append(encoded)
        rows.append(dict(index=index, raw_linear=linear,
                         normalized=normalized,
                         pc_8bit_full=round(normalized * 255.0),
                         video_y_8bit=round(16.0 + 219.0 * normalized)))
    if any(b < a for a, b in zip(output_lut, output_lut[1:])):
        raise ValueError('Generated LUT is not monotonic')
    if output_lut[-1] != LUT_MAX:
        raise ValueError('Generated LUT white endpoint is not full scale')
    if args.mode == 'linear' and output_lut[0] != source_lut[0]:
        raise ValueError('Linear mode did not preserve the template black endpoint')

    output = bytearray(source)
    profile = PROFILE_NAMES[args.mode]
    output[16:36] = profile.encode('ascii').ljust(20, b'\0')
    output[40] = 0x80
    struct.pack_into('>256H', output, lut_offset, *output_lut)
    if len(output) != len(source) or output[:16] != source[:16] or output[-4:] != bytes(4):
        raise ValueError('Generated container failed validation')
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_bytes(output)

    gray = next(rows[i] for i in range(LUT_ENTRIES) if rows[i]['raw_linear'] >= 0.18)
    report = dict(
        profile=profile, mode=args.mode, flat_k=args.flat_k if args.mode == 'flat' else None,
        template_sha256=TEMPLATE_SHA256,
        output_sha256=hashlib.sha256(output).hexdigest(),
        output_bytes=len(output), lut_entries=LUT_ENTRIES, lut_max=LUT_MAX,
        sharpening=0, saturation=0,
        mapping=('normalized linear raw-luminance response' if args.mode == 'linear' else
                 'log(1 + flat_k * x) / log(1 + flat_k), endpoints 0 and full white'),
        notes='Approximate post-ISP luminance mapping, not per-channel Bayer RAW clipping; '
              'calibrate LiveView black/white anchoring on camera.',
        gray_reference=dict(raw_linear=gray['raw_linear'],
                            pc_8bit_full=gray['pc_8bit_full'],
                            video_y_8bit=gray['video_y_8bit']),
        samples=[rows[i] for i in (0, 32, 64, 96, 128, 160, 192, 224, 255)],
    )
    text = json.dumps(report, indent=2) + '\n'
    if args.report:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(text, encoding='utf-8')
    print(text, end='')


if __name__ == '__main__':
    main()
