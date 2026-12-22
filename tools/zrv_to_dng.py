#!/usr/bin/env python3
"""Convert a ZRV raw-video stream to a sequence of uncompressed DNG files.

Z7II-style Z62 ZRV v13 layout:
  64-byte file header (16 LE u32):
    [0] magic 0x3153525a 'ZRV1'  [1] format version  [2] target  [3] 64
    [4] source width  [5] source height  [6] source stride  [7] code bits
    [8] fps numerator  [9] frame step  [10] cfa  [11] frame width
    [12] frame height  [13] crop x  [14] crop y
    [15] effective bits (0 means 12), [22..27] optional ZWB1 initial gains,
    [28..33] optional ZEI1 exposure index (magic, version, EI, base ISO,
             exposure offset in 1/3 stops, preview gain in Q12)
  per frame, 64-byte packet header (16 LE u32) then payload:
    [0] magic 0x3152465a 'ZFR1'  [1] 64  [2] payload_bytes  [3] ordinal
    [4] address  [5] start_tick  [6] copy_ms  [7] tail_token
    [8..13] optional ZWB1 update (magic, version, R, Gr, Gb, B), [15] encoding
  payload is one NEF lossless-compressed 12-bit code stream (seed 512).
  payload is one NEF lossless-compressed 12-bit code stream (seed 512).
  Effective 10-bit frames contain right-shifted samples in that 12-bit stream.
  v13 pads the file header and each frame record to 4096 bytes. Frame word 15
  identifies NEF (1) or a missing frame (3). ZAV1 records carry write timing.
  The stream ends with a 0x444e455a 'ZEND' footer.
"""
import argparse
import hashlib
import json
import math
import struct
import mmap
import wave
from pathlib import Path

import numpy as np

from verify_raw_compress import prefix_table, Bits

ZRV_MAGIC = 0x3153525A
ZRV_FRAME_MAGIC = 0x3152465A
ZRV_END_MAGIC = 0x444E455A
ZRV_AUDIO_MAGIC = 0x3156415A
Z62_TARGET = 0x01700062
PAGE_BYTES = 4096
DEFAULT_COLOR_PROFILE = Path(__file__).with_name('z62_liveview_color_profile.json')
TYPE_SIZES = {1: 1, 2: 1, 3: 2, 4: 4, 5: 8, 10: 8}


def decode_nef(stream, width, height, seed, version):
    table = prefix_table(version)
    bits = Bits(stream)
    vertical = [[seed, seed], [seed, seed]]
    raw = np.empty((height, width), dtype=np.uint16)
    for y in range(height):
        horizontal = [0, 0]
        for x in range(width):
            length, category = table[bits.peek(8)]
            if not length:
                raise ValueError(f'Invalid F0 prefix at sample {y * width + x}')
            bits.read(length)
            payload = bits.read(category)
            difference = payload
            if category and not (payload & (1 << (category - 1))):
                difference -= (1 << category) - 1
            predictor = vertical[y & 1][x] if x < 2 else horizontal[x & 1]
            value = predictor + difference
            if x < 2:
                vertical[y & 1][x] = value
            horizontal[x & 1] = value
            raw[y, x] = value
    return raw


def pack_values(kind, values):
    if isinstance(values, (bytes, bytearray)):
        return bytes(values)
    if isinstance(values, str):
        return values.encode('ascii') + b'\0'
    if isinstance(values, (int, np.integer)):
        values = [values]
    values = list(values)
    if kind == 1:
        return bytes(values)
    if kind == 2:
        raise ValueError('ASCII value must be str')
    if kind in (3, 4):
        return struct.pack('<' + ('H' if kind == 3 else 'I') * len(values), *values)
    if kind in (5, 10):
        fmt = '<' + ('I' if kind == 5 else 'i') * (2 * len(values))
        return struct.pack(fmt, *(x for pair in values for x in pair))
    raise ValueError(f'Unsupported TIFF field type {kind}')


def write_dng(path, raw, force=False, profile=None, black_level=None, white_level=None,
              source_bits=12, as_shot_neutral=None, baseline_exposure=None,
              frame_rate=None):
    if path.exists() and not force:
        raise FileExistsError(f'{path} exists; use --force to replace it')
    height, width = raw.shape
    if width % 2 or height % 2:
        raise ValueError('Bayer dimensions must be even')
    pixels = raw.astype('<u2', copy=False).tobytes()
    matrix = profile['color_matrix'] if profile else ((1, 1), (0, 1), (0, 1), (0, 1),
                                                       (1, 1), (0, 1), (0, 1), (0, 1),
                                                       (1, 1))
    if len(matrix) != 9:
        raise ValueError('DNG ColorMatrix must contain nine rational values')
    if source_bits not in (10, 12):
        raise ValueError('Source bit depth must be 10 or 12')
    if white_level is None:
        white_level = ((1 << source_bits) - 1 if source_bits == 10 else
                       profile.get('white_level', 4095) if profile else 4095)
    illuminant = profile.get('calibration_illuminant', 21) if profile else 21
    entries = [
        (254, 4, 1, 0), (256, 4, 1, width), (257, 4, 1, height),
        (258, 3, 1, 16), (259, 3, 1, 1), (262, 3, 1, 32803),
        (271, 2, 0, 'NIKON CORPORATION'), (272, 2, 0, f'NIKON Z 6_2 (RAW{source_bits} probe)'),
        (273, 4, 1, 0), (274, 3, 1, 1), (277, 3, 1, 1), (278, 4, 1, height),
        (279, 4, 1, len(pixels)), (284, 3, 1, 1), (33421, 3, 2, (2, 2)),
        (33422, 1, 4, bytes((0, 1, 1, 2))), (50706, 1, 4, bytes((1, 4, 0, 0))),
        (50707, 1, 4, bytes((1, 1, 0, 0))), (50708, 2, 0, f'NIKON Z 6_2 RAW{source_bits}'),
        (50710, 1, 3, bytes((0, 1, 2))), (50711, 3, 1, 1), (50717, 4, 1, white_level),
        (50721, 10, 9, matrix), (50778, 3, 1, illuminant), (50829, 4, 4, (0, 0, height, width)),
        (50718, 5, 2, ((1, 1), (1, 1))), (50719, 4, 2, (0, 0)),
        (50720, 4, 2, (width, height)),
    ]
    if profile or black_level is not None:
        black_level = black_level if black_level is not None else profile['black_level']
        if not 0 <= black_level < white_level:
            raise ValueError('Black level must be between zero and the white level')
        entries.append((50714, 4, 1, black_level))
    neutral = as_shot_neutral if as_shot_neutral is not None else profile.get('as_shot_neutral') if profile else None
    if neutral is not None:
        if len(neutral) != 3:
            raise ValueError('AsShotNeutral must contain three rational values')
        entries.append((50728, 5, 3, neutral))
    if baseline_exposure is not None:
        numerator, denominator = baseline_exposure
        if not isinstance(numerator, int) or not isinstance(denominator, int) or denominator <= 0:
            raise ValueError('BaselineExposure must be an integer rational')
        entries.append((50730, 10, 1, [(numerator, denominator)]))
    if frame_rate is not None:
        numerator, denominator = frame_rate
        if not isinstance(numerator, int) or not isinstance(denominator, int) \
                or numerator <= 0 or denominator <= 0:
            raise ValueError('FrameRate must be a positive rational')
        entries.append((51044, 10, 1, [(numerator, denominator)]))
    entries.sort(key=lambda entry: entry[0])
    prepared = []
    external = bytearray()
    extra_base = 8 + 2 + len(entries) * 12 + 4
    for tag, kind, count, value in entries:
        if kind == 2:
            count = len(value) + 1
        payload = pack_values(kind, value)
        if len(payload) != count * TYPE_SIZES[kind]:
            raise ValueError(f'Bad TIFF field size for tag {tag}')
        if len(payload) <= 4:
            stored = payload + bytes(4 - len(payload))
        else:
            offset = extra_base + len(external)
            external += payload
            external += bytes(-len(external) % 4)
            stored = struct.pack('<I', offset)
        prepared.append([tag, kind, count, stored])
    prefix = bytearray(struct.pack('<2sHI', b'II', 42, 8))
    prefix += struct.pack('<H', len(prepared))
    for tag, kind, count, stored in prepared:
        prefix += struct.pack('<HHI', tag, kind, count) + stored
    prefix += struct.pack('<I', 0) + external
    pixel_offset = (len(prefix) + 63) & ~63
    prefix += bytes(pixel_offset - len(prefix))
    for index, entry in enumerate(prepared):
        if entry[0] == 273:
            struct.pack_into('<I', prefix, 8 + 2 + index * 12 + 8, pixel_offset)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(prefix + pixels)


def zrv_effective_bits(header):
    if header[1] != 13:
        raise ValueError(f'Unsupported ZRV version {header[1]}; expected v13')
    return header[15] or 12


def dng_levels(profile, black_level, effective_bits):
    white_level = (1 << effective_bits) - 1 if effective_bits == 10 or profile is None else profile.get('white_level', 4095)
    if black_level is not None:
        return black_level, white_level
    if profile is None:
        return None, white_level
    return profile['black_level'] >> (12 - effective_bits), white_level


WB_MAGIC = 0x3142575A
WB_VERSION = 1
EI_HEADER_WORD = 28
EI_MAGIC = 0x3149455A
EI_VERSION = 1
EI_GROUPS = {
    100: (100, 125, 160, 200, 250, 320, 400),
    800: (800, 1000, 1250, 1600, 2000, 2500, 3200),
}
EI_GAINS_Q12 = (4096, 5161, 6502, 8192, 10321, 13004, 16384)


def wb_neutral(gains, profile=None):
    r, gr, gb, b = gains
    green = gr + gb
    neutral = ((green, 2 * r), (1, 1), (green, 2 * b))
    if not profile or 'white_balance_reference_gains' not in profile:
        return neutral
    reference = profile['white_balance_reference_gains']
    if any(not 16 <= value <= 4096 for value in (*gains, *reference)):
        raise ValueError('White-balance gain is outside the calibrated range')
    reference_neutral = wb_neutral(reference)
    target = profile['as_shot_neutral']
    result = []
    for value, ref_value, target_value in zip(neutral, reference_neutral, target):
        numerator = target_value[0] * value[0] * ref_value[1]
        denominator = target_value[1] * value[1] * ref_value[0]
        divisor = math.gcd(numerator, denominator)
        result.append((numerator // divisor, denominator // divisor))
    result[1] = (1, 1)
    return tuple(result)


def read_exposure_index(data):
    if len(data) < (EI_HEADER_WORD + 6) * 4:
        return None
    record = struct.unpack_from('<6I', data, EI_HEADER_WORD * 4)
    if record[0] == 0 and any(record[1:]):
        raise ValueError('Invalid ZEI1 exposure-index metadata')
    if record[0] == 0:
        return None
    magic, version, ei, base_iso, offset_thirds, gain = record
    if magic != EI_MAGIC or version != EI_VERSION or base_iso not in EI_GROUPS:
        raise ValueError('Invalid ZEI1 exposure-index metadata')
    values = EI_GROUPS[base_iso]
    if ei not in values:
        raise ValueError('Invalid ZEI1 exposure-index metadata')
    index = values.index(ei)
    if offset_thirds != index or gain != EI_GAINS_Q12[index]:
        raise ValueError('Invalid ZEI1 exposure-index metadata')
    return {'ei': ei, 'base_iso': base_iso, 'offset_thirds': offset_thirds,
            'exposure_offset_ev': offset_thirds / 3.0, 'preview_gain_q12': gain}


def read_wb(record):
    magic, version, r, gr, gb, b = record
    gains = (r, gr, gb, b)
    if magic != WB_MAGIC or version != WB_VERSION or any(value < 16 or value > 4096 for value in gains):
        raise ValueError('Invalid ZWB1 white-balance metadata')
    return gains


def stream_frames(data, summary, audio=None):
    summary['exposure_index'] = read_exposure_index(data)
    initial = struct.unpack_from('<6I', data, 22 * 4)
    current_wb = read_wb(initial) if initial[0] == WB_MAGIC else None
    if ((initial[0] == 0 and any(initial[1:])) or initial[0] not in (0, WB_MAGIC)
            or (initial[0] == WB_MAGIC and initial[1] != WB_VERSION)):
        raise ValueError('Invalid ZWB1 white-balance header')
    summary['white_balance_initial'] = list(current_wb) if current_wb else None
    summary['white_balance_updates'] = []
    width, height = struct.unpack_from('<2I', data, 44)
    max_payload = width * height * 19 // 8
    fps_num, fps_den = struct.unpack_from('<2I', data, 32)
    if not fps_num or not fps_den:
        raise ValueError('Invalid v13 frame rate')

    def samples_at(frame):
        return frame * 48000 * fps_den // fps_num
    offset = PAGE_BYTES
    while offset + 64 <= len(data):
        block = struct.unpack_from('<16I', data, offset)
        magic, header_bytes, size, ordinal = block[:4]
        if header_bytes != 64:
            raise ValueError(f'Invalid v13 block header at offset {offset}')
        if magic == 0x3144584D:
            if (size != PAGE_BYTES or offset + size > len(data)
                    or block[1] != 64 or block[3] != 1):
                raise ValueError(f'Invalid MXIC diagnostic block at offset {offset}')
            wmagic = struct.unpack_from('<I', data, offset + 256 * 4)[0]
            if wmagic == 0x314D5857:
                w = struct.unpack_from('<24I', data, offset + 257 * 4)
                summary['mxic_window'] = {
                    'checked': w[0], 'windows': w[1], 'confirmed': w[2],
                    'handoffs': w[3], 'faults': w[4], 'restored': w[5],
                    'disabled': w[6], 'bytes': w[7],
                    'ms': w[8], 'submits': w[9],
                    'first': list(w[10:14]), 'last': list(w[14:18]),
                    'probe_done': w[18], 'probe_hits': w[19],
                    'controller': hex(w[20]), 'slot': hex(w[21]),
                    'slot_off': w[22], 'mode': w[23],
                }
                w2 = struct.unpack_from('<11I', data, offset + 281 * 4)
                summary['mxic_window'].update({
                    'active_calls': w2[0], 'accepted': w2[1],
                    'rej_caller': w2[2], 'rej_event': w2[3], 'rej_stack': w2[4],
                    'inside': w2[5], 'last_caller': hex(w2[6]),
                    'last_bytes': w2[7], 'last_address': hex(w2[8]),
                    'last_event': hex(w2[9]), 'last_status': w2[10],
                })
            summary['mxic_diagnostic'] = {
                'version': block[3], 'page_bytes': block[2], 'slots': block[4],
                'calls': block[5], 'hd_calls': block[6],
                'control_nonvideo': block[7], 'write_samples': block[8],
                'write_hd_samples': block[9],
                'first': list(struct.unpack_from('<4I', data, offset + 40)),
                'last': list(struct.unpack_from('<4I', data, offset + 56)),
                'write_before': list(struct.unpack_from('<4I', data, offset + 72)),
                'write_after': list(struct.unpack_from('<4I', data, offset + 88)),
            }
            hplus_magic = struct.unpack_from('<I', data, offset + 27 * 4)[0]
            if hplus_magic == 0x31504c48:
                summary['hplus_table'] = {
                    'diagnostic_version': 1,
                    'mode_index': struct.unpack_from('<I', data, offset + 28 * 4)[0],
                    'applied': struct.unpack_from('<I', data, offset + 29 * 4)[0],
                    'registers_before': list(struct.unpack_from('<4I', data, offset + 30 * 4)),
                    'registers_after': list(struct.unpack_from('<4I', data, offset + 34 * 4)),
                }
            elif hplus_magic == 0x32504c48:
                mode_index, applied, block_pointer = struct.unpack_from('<3I', data, offset + 28 * 4)
                block_valid = struct.unpack_from('<I', data, offset + 39 * 4)[0]
                entry = struct.unpack_from('<9I', data, offset + 40 * 4)
                raw_config = data[offset + 64 * 4:offset + 64 * 4 + 0x28c]
                summary['hplus_table'] = {
                    'diagnostic_version': 2, 'mode_index': mode_index,
                    'applied': applied, 'config_pointer': f'0x{block_pointer:08x}',
                    'config_valid': bool(block_valid),
                    'registers_before': list(struct.unpack_from('<4I', data, offset + 31 * 4)),
                    'registers_after': list(struct.unpack_from('<4I', data, offset + 35 * 4)),
                    'entry_words': [f'0x{word:08x}' for word in entry],
                    'config_bytes_captured': len(raw_config),
                    'config_sha256': hashlib.sha256(raw_config).hexdigest() if block_valid else None,
                    'config_words': [f'0x{word:08x}' for word in struct.unpack('<163I', raw_config)]
                    if block_valid else [],
                    'register_snapshot_only': True,
                }
            offset += size
            continue
        if magic == ZRV_END_MAGIC:
            if (offset + 64 != len(data) or block[2] not in range(1, 9)
                    or block[3] != block[4] or block[3] != summary['records']
                    or block[3] != summary['timed_frames']
                    or block[11:13] != (summary['write_total_ms'] & 0xffffffff, summary['write_max_ms'])):
                raise ValueError('Invalid v13 footer')
            summary['end_reason'] = block[2]
            return
        if magic == ZRV_AUDIO_MAGIC:
            count, lead, pcm_samples, status = block[4:8]
            duration = samples_at(ordinal + count) - samples_at(ordinal)
            aligned_size = (64 + 12 * count + 4 * pcm_samples + PAGE_BYTES - 1) & -PAGE_BYTES
            if (not 1 <= count <= 25 or size != aligned_size or ordinal != summary['timed_frames']
                    or ordinal + count > summary['records'] or status > 4 or block[8:11] != (48000, 2, 16)
                    or lead + pcm_samples > duration or (status == 0 and pcm_samples != duration)):
                raise ValueError(f'Invalid v13 timing block at offset {offset}')
            if offset + size > len(data):
                break
            for _, elapsed, queued in struct.iter_unpack('<3I', data[offset + 64:offset + 64 + 12 * count]):
                if not 1 <= queued <= 3:
                    raise ValueError(f'Invalid v13 queue depth at offset {offset}')
                summary['write_total_ms'] += elapsed
                summary['write_max_ms'] = max(summary['write_max_ms'], elapsed)
            summary['timed_frames'] += count
            summary['pcm_samples'] = summary.get('pcm_samples', 0) + pcm_samples
            summary['pcm_partial_groups'] = summary.get('pcm_partial_groups', 0) + bool(status)
            if audio is not None:
                start = offset + 64 + 12 * count
                audio.append((start, pcm_samples, lead, duration))
            offset += size
            continue
        encoding = block[15]
        if (magic != ZRV_FRAME_MAGIC or ordinal != summary['records'] + 1
                or encoding not in (1, 3) or (size == 0) != (encoding == 3)
                or size > max_payload):
            raise ValueError(f'Invalid v13 frame record at offset {offset}')
        frame_wb = None
        if block[8] == 0:
            if any(block[index] for index in range(9, 15)):
                raise ValueError(f'Invalid reserved frame metadata at offset {offset}')
        elif block[8] == WB_MAGIC:
            frame_wb = read_wb(block[8:14])
            current_wb = frame_wb
            summary['white_balance_updates'].append({'ordinal': ordinal, 'gains': list(frame_wb)})
        else:
            raise ValueError(f'Invalid ZWB1 frame metadata at offset {offset}')
        span = (64 + size + PAGE_BYTES - 1) & -PAGE_BYTES
        if offset + span > len(data):
            break
        summary['records'] += 1
        if encoding == 1:
            yield ordinal, data[offset + 64:offset + 64 + size], current_wb
        else:
            summary['missing_frames'] += 1
        offset += span


def export_wav(source, output, force):
    if source.resolve() == output.resolve():
        raise ValueError('WAV output would overwrite the input ZRV')
    with source.open('rb') as movie:
        if movie.seek(0, 2) < PAGE_BYTES:
            raise ValueError('ZRV too short')
        with mmap.mmap(movie.fileno(), 0, access=mmap.ACCESS_READ) as data:
            if struct.unpack_from('<4I', data) != (ZRV_MAGIC, 13, Z62_TARGET, 64):
                raise ValueError('WAV export requires a Z62 v13 ZRV')
            summary = dict(records=0, missing_frames=0, timed_frames=0,
                           write_total_ms=0, write_max_ms=0, end_reason=None)
            audio = []
            for _ in stream_frames(data, summary, audio):
                pass
            if not summary.get('pcm_samples'):
                raise ValueError('ZRV contains no complete PCM payloads')
            fps_num, fps_den = struct.unpack_from('<2I', data, 32)
            duration = summary['records'] * 48000 * fps_den // fps_num
            if duration * 4 + 36 >= 1 << 32:
                raise ValueError('Audio exceeds the WAV size limit')
            with output.open('wb' if force else 'xb') as file, wave.open(file, 'wb') as wav:
                wav.setparams((2, 2, 48000, duration, 'NONE', 'not compressed'))
                for offset, samples, lead, wanted in audio:
                    wav.writeframesraw(bytes(4 * lead))
                    wav.writeframesraw(data[offset:offset + 4 * samples])
                    wav.writeframesraw(bytes(4 * (wanted - lead - samples)))
                remaining = duration - sum(block[3] for block in audio)
                while remaining:
                    count = min(remaining, 48000)
                    wav.writeframesraw(bytes(4 * count))
                    remaining -= count
    return dict(output=str(output), sample_frames=duration, **summary)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('input', type=Path)
    parser.add_argument('--output', type=Path, help='output DNG path or prefix')
    parser.add_argument('--wav', type=Path, help='export the embedded PCM as a stereo WAV')
    parser.add_argument('--color-profile', type=Path, default=DEFAULT_COLOR_PROFILE,
                        help=f'DNG color profile JSON (default: {DEFAULT_COLOR_PROFILE.name})')
    parser.add_argument('--black-level', type=int, help='override black level in output code values')
    parser.add_argument('--limit', type=int, default=0, help='max frames to convert (0 = all)')
    parser.add_argument('--force', action='store_true')
    args = parser.parse_args()

    if args.output is None:
        if args.wav is None:
            parser.error('provide --output or --wav')
        print(json.dumps(export_wav(args.input, args.wav, args.force), indent=2))
        return

    data = args.input.read_bytes()
    if len(data) < 64:
        raise ValueError('ZRV too short')
    header = struct.unpack_from('<16I', data, 0)
    if header[0] != ZRV_MAGIC or header[3] != 64:
        raise ValueError('Invalid ZRV header')
    src_w, src_h, src_stride, code_bits = header[4:8]
    fps_num, frame_step, cfa = header[8:11]
    width, height, crop_x, crop_y = header[11:15]
    effective_bits = zrv_effective_bits(header)
    exposure_index = read_exposure_index(data)
    if code_bits != 12 or effective_bits not in (10, 12) or width % 2 or height % 2:
        raise ValueError('Unsupported ZRV geometry or effective bit depth')

    profile = json.loads(args.color_profile.read_text(encoding='utf-8')) if args.color_profile else None
    black_level, white_level = dng_levels(profile, args.black_level, effective_bits)
    fhd = (width, height) == (1920, 1080) and src_w <= 2100 and src_h <= 1200
    uhd = (3800 <= width <= 3840 and 2136 <= height <= 2160
           and src_w <= 4096 and src_h <= 2304)
    opengate = ((width, height) == (2022, 1346)
                and (src_w, src_h) == (2022, 1346) and crop_x == 0 and crop_y == 0)
    max_frame_bytes = (16 if (uhd or opengate) else 4) * 1024 * 1024
    supported_rates = ((24, 1), (25, 1), (30, 1), (50, 1), (60, 1), (100, 1), (120, 1),
                       (24000, 1001), (30000, 1001), (60000, 1001),
                       (100000, 1001), (120000, 1001))
    if (header[2] != Z62_TARGET or len(data) < PAGE_BYTES or not (fhd or uhd or opengate)
            or cfa != 0x02010100 or (src_w | src_h | crop_x | crop_y) & 1
            or crop_x + width > src_w or crop_y + height > src_h
            or not src_w * 3 // 2 <= src_stride <= 8192 or src_stride * src_h > max_frame_bytes
            or (fps_num, frame_step) not in supported_rates):
        raise ValueError('Unsupported Z62 v13 header')
    stream_summary = dict(records=0, missing_frames=0, timed_frames=0,
                          write_total_ms=0, write_max_ms=0, end_reason=None)
    frames = stream_frames(data, stream_summary)

    outputs = []
    ordinals = []
    for ordinal, payload, gains in frames:
        raw = decode_nef(payload, width, height, 512, 4)
        if int(raw.max()) > white_level:
            raise ValueError(f'Frame {ordinal} exceeds its declared {effective_bits}-bit range')
        path = args.output.with_name(f'{args.output.stem}-{ordinal:04d}{args.output.suffix}')
        neutral = wb_neutral(gains, profile) if gains is not None else None
        baseline = ((exposure_index['offset_thirds'], 3)
                    if exposure_index is not None else None)
        write_dng(path, raw, args.force, profile, black_level, white_level, effective_bits, neutral,
                  baseline, frame_rate=(fps_num, frame_step))
        outputs.append(path)
        ordinals.append(ordinal)
        if args.limit and len(outputs) >= args.limit:
            break

    report = {
        'input': str(args.input), 'input_sha256': hashlib.sha256(data).hexdigest(),
        'source': [src_w, src_h, src_stride], 'code_bits': code_bits,
        'effective_bits': effective_bits,
        'frame': [width, height], 'crop': [crop_x, crop_y], 'fps_numerator': fps_num,
        'frame_step': frame_step, 'cfa': 'RGGB', 'dng_bits': 16,
        'zrv_version': header[1], 'frames': len(outputs), 'ordinals': ordinals,
        'color_matrix': profile.get('name', 'custom') if profile else 'identity (not calibrated)',
        'color_profile': str(args.color_profile) if args.color_profile else None,
        'color_profile_sha256': hashlib.sha256(args.color_profile.read_bytes()).hexdigest() if args.color_profile else None,
        'black_level': black_level, 'white_level': white_level,
        'as_shot_neutral': (wb_neutral(stream_summary['white_balance_initial'], profile)
                            if stream_summary.get('white_balance_initial') else
                            profile.get('as_shot_neutral') if profile else None),
        'exposure_index': exposure_index,
        'outputs': [str(p) for p in outputs],
        'output_sha256': [hashlib.sha256(p.read_bytes()).hexdigest() for p in outputs],
    }
    report['stream'] = stream_summary
    if args.wav is not None:
        report['wav'] = export_wav(args.input, args.wav, args.force)
    print(json.dumps(report, indent=2))


if __name__ == '__main__':
    main()
