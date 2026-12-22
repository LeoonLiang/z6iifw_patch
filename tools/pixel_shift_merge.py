#!/usr/bin/env python3
"""Tag and merge Nikon Z 6II pixel-shift NEFs on a computer."""
import argparse
import json
import math
import struct
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import measure_pixel_shift as measure
import nef_lossless

NOMINAL_SHIFTS = ((0.0, 0.0), (-1.0, 0.0), (-1.0, 1.0), (0.0, 1.0))
GRID_POSITIONS = (
    (0, 0), (2, 0), (2, 2), (0, 2),
    (1, 0), (3, 0), (3, 2), (1, 2),
    (1, 1), (3, 1), (3, 3), (1, 3),
    (0, 1), (2, 1), (2, 3), (0, 3),
)
NOMINAL_16 = tuple((-0.5 * x, 0.5 * y) for x, y in GRID_POSITIONS)
D7_STEP_X = 25
D7_STEP_Y = 24
HALF_D7_X = 13
HALF_D7_Y = 12
PXCAL_MAGIC = 0x4c435850
PXCAL_VERSION = 1
PXCAL_BYTES = 96
PXCAL_WORDS = PXCAL_BYTES // 4
TYPE_WIDTHS = {1: 1, 2: 1, 3: 2, 4: 4, 5: 8, 7: 1, 8: 2, 9: 4, 10: 8, 11: 4, 12: 8}
DNG_HEADER_BYTES = 2048
DNG_STRIP_ROWS = 128


def u16(data, offset):
    return struct.unpack_from("<H", data, offset)[0]


def u32(data, offset):
    return struct.unpack_from("<I", data, offset)[0]


def put_u16(data, offset, value):
    struct.pack_into("<H", data, offset, value)


def put_u32(data, offset, value):
    struct.pack_into("<I", data, offset, value)


def find_entry(data, ifd, tag):
    count = u16(data, ifd)
    for index in range(count):
        offset = ifd + 2 + 12 * index
        if u16(data, offset) == tag:
            return offset
    return None


def entry_values(data, ifd, tag, data_base=0):
    entry = find_entry(data, ifd, tag)
    if entry is None:
        raise ValueError(f"missing TIFF tag 0x{tag:04x}")
    kind, count = u16(data, entry + 2), u32(data, entry + 4)
    width = TYPE_WIDTHS.get(kind)
    if width is None:
        raise ValueError(f"unsupported TIFF type {kind}")
    size = width * count
    offset = data_base + u32(data, entry + 8) if size > 4 else entry + 8
    return data[offset:offset + size], kind, count


def read_nef(path):
    data = Path(path).read_bytes()
    if len(data) < 16 or data[:2] != b"II" or u16(data, 2) != 42:
        raise ValueError(f"{path}: not a little-endian TIFF/NEF")
    root = u32(data, 4)
    model, _, _ = entry_values(data, root, 0x110)
    model = model.split(b"\0", 1)[0].decode("ascii", "replace")
    if not model.startswith("NIKON Z 6_2"):
        raise ValueError(f"{path}: unsupported model {model!r}")
    orientation_raw, _, _ = entry_values(data, root, 0x112)
    orientation = struct.unpack_from("<H", orientation_raw, 0)[0] if len(orientation_raw) >= 2 else 1
    exif_entry = find_entry(data, root, 0x8769)
    if exif_entry is None:
        raise ValueError(f"{path}: missing Exif IFD")
    exif = u32(data, exif_entry + 8)
    sub_raw, _, _ = entry_values(data, root, 0x14A)
    subifds = struct.unpack_from(f"<{len(sub_raw) // 4}I", sub_raw, 0)
    if len(subifds) < 2:
        raise ValueError(f"{path}: missing RAW SubIFD")
    raw_ifd = subifds[1]
    width = u32(data, find_entry(data, raw_ifd, 0x100) + 8)
    height = u32(data, find_entry(data, raw_ifd, 0x101) + 8)
    bits = u32(data, find_entry(data, raw_ifd, 0x102) + 8) & 0xFFFF
    compression = u32(data, find_entry(data, raw_ifd, 0x103) + 8) & 0xFFFF
    photometric = u32(data, find_entry(data, raw_ifd, 0x106) + 8) & 0xFFFF
    strip = u32(data, find_entry(data, raw_ifd, 0x111) + 8)
    strip_bytes = u32(data, find_entry(data, raw_ifd, 0x117) + 8)
    row_bytes = (width * 14 // 8 + 15) & ~15
    if width != 6064 or height != 4040 or bits not in (12, 14) or compression != 34713 or photometric != 32803:
        raise ValueError(f"{path}: unsupported RAW layout")
    if strip_bytes <= 0 or strip + strip_bytes > len(data):
        raise ValueError(f"{path}: unexpected RAW strip size")
    maker = find_entry(data, exif, 0x927C)
    if maker is None:
        raise ValueError(f"{path}: missing MakerNote")
    note_entry = maker
    note_size = u32(data, maker + 4)
    note_offset = u32(data, maker + 8)
    note = data[note_offset:note_offset + note_size]
    if note[:18] != b"Nikon\0\2\x11\0\0II*\0\10\0\0\0" or len(note) < 24:
        raise ValueError(f"{path}: unsupported MakerNote header")
    ifd = 18
    def note_tag(tag):
        return find_entry(note, ifd, tag)
    def note_entry_values(tag):
        return entry_values(note, ifd, tag, 10)
    crop_raw, _, _ = note_entry_values(0x45)
    left, top, crop_width, crop_height = struct.unpack_from("<4H", crop_raw, 0)
    black_raw, _, _ = note_entry_values(0x3D)
    black = struct.unpack_from("<4H", black_raw, 0)
    wb_raw, _, _ = note_entry_values(0x0C)
    wb = [struct.unpack_from("<2I", wb_raw, 8 * i) for i in range(4)]
    fmt_raw, _, _ = note_entry_values(0x93)
    packed_format = struct.unpack_from("<H", fmt_raw, 0)[0]
    if (left, top, crop_width, crop_height) != (8, 8, 6048, 4024):
        raise ValueError(f"{path}: unsupported crop {(left, top, crop_width, crop_height)}")
    predictor = None
    if packed_format == 10:
        if bits != 14 or strip_bytes != row_bytes * height:
            raise ValueError(f"{path}: unexpected packed 14-bit RAW strip size")
    elif packed_format == 3:
        if bits != 14:
            raise ValueError(f"{path}: lossless merge requires 14-bit NEFs, got {bits}-bit")
        pred_entry = note_tag(0x96)
        if pred_entry is None:
            raise ValueError(f"{path}: missing lossless predictor MakerNote tag 0x96")
        pred_raw, _, _ = note_entry_values(0x96)
        predictor = nef_lossless.parse_predictor(pred_raw)
    else:
        raise ValueError(f"{path}: expected MakerNote format 3 (lossless) or 10 (packed 14-bit), got {packed_format}")
    if not all(value == 1008 for value in black):
        raise ValueError(f"{path}: unexpected black level {black}")
    if not all(denominator and numerator for numerator, denominator in wb):
        raise ValueError(f"{path}: invalid white-balance rationals")
    group = frame = shots = None
    sequence = note_tag(0x56)
    shot = note_tag(0x5E)
    if sequence is not None and shot is not None:
        try:
            seq_raw, _, _ = note_entry_values(0x56)
            shot_raw, _, _ = note_entry_values(0x5E)
            if seq_raw[:4] == b"0100" and shot_raw[:4] == b"0100":
                group = struct.unpack_from("<I", seq_raw, 4)[0]
                frame = struct.unpack_from("<I", seq_raw, 8)[0]
                if struct.unpack_from("<I", seq_raw, 12)[0] != 1:
                    raise ValueError
                mode = shot_raw[4]
                if mode not in (1, 2, 3, 4) or not 1 <= frame <= (4 << (mode - 1)):
                    raise ValueError
                shots = 4 << (mode - 1)
        except ValueError:
            group = frame = shots = None
    return {
        "path": Path(path), "data": data, "model": model, "orientation": orientation,
        "width": width, "height": height, "row_bytes": row_bytes, "bits": bits,
        "strip": strip, "strip_bytes": strip_bytes, "note_format": packed_format,
        "left": left, "top": top, "crop_width": crop_width, "crop_height": crop_height,
        "black": black, "wb": wb, "note": note, "note_entry": note_entry,
        "note_offset": note_offset, "note_size": note_size, "predictor": predictor,
        "group": group, "frame": frame, "shots": shots,
    }


def decode_raw(info):
    data = info["data"]
    width, height, row_bytes = info["width"], info["height"], info["row_bytes"]
    if info["note_format"] == 3:
        strip = memoryview(data)[info["strip"]:info["strip"] + info["strip_bytes"]]
        return nef_lossless.decode_lossless(strip, width, height, info["predictor"])
    width4 = width // 4
    out = np.empty((height, width), dtype=np.uint16)
    for row0 in range(0, height, 512):
        row1 = min(row0 + 512, height)
        offset = info["strip"] + row0 * row_bytes
        raw = np.frombuffer(data, dtype=np.uint8, count=(row1 - row0) * row_bytes, offset=offset)
        raw = raw.reshape(row1 - row0, row_bytes)[:, :width4 * 7]
        g = raw.reshape(row1 - row0, width4, 7).astype(np.uint32)
        pixels = np.empty((row1 - row0, width4, 4), dtype=np.uint16)
        pixels[..., 0] = (g[..., 0] | (g[..., 1] << 8)) & 0x3FFF
        pixels[..., 1] = ((g[..., 1] >> 6) | (g[..., 2] << 2) | (g[..., 3] << 10)) & 0x3FFF
        pixels[..., 2] = ((g[..., 3] >> 4) | (g[..., 4] << 4) | (g[..., 5] << 12)) & 0x3FFF
        pixels[..., 3] = (g[..., 5] >> 2) | (g[..., 6] << 6)
        out[row0:row1] = pixels.reshape(row1 - row0, width)
    return out


def relocate_note_fields(note, base, first, size, pointer_tag, growth):
    count = u16(note, base)
    for index in range(count):
        offset = base + 2 + 12 * index
        tag, kind, number = struct.unpack_from("<HHI", note, offset)
        value = u32(note, offset + 8)
        width = TYPE_WIDTHS.get(kind)
        if width is None:
            raise ValueError(f"unsupported MakerNote type {kind}")
        nbytes = number * width
        if nbytes > 4 or tag == pointer_tag:
            if not (first - 10 <= value <= size - 10 and nbytes <= size - 10 - value):
                raise ValueError(f"MakerNote tag 0x{tag:04x} pointer outside note")
            put_u32(note, offset + 8, value + growth)


def insert_note_entry(note, tag, kind, count, offset):
    ifd = 18
    total = u16(note, ifd)
    end = ifd + 2 + 12 * total
    position = end
    index = total
    while index and u16(note, position - 12) > tag:
        note[position:position + 12] = note[position - 12:position]
        position -= 12
        index -= 1
    struct.pack_into("<HHII", note, position, tag, kind, count, offset)
    put_u16(note, ifd, total + 1)


def append_pixel_shift_note(info, group, frame, shots):
    if shots not in (4, 8, 16, 32):
        raise ValueError("shots must be 4, 8, 16 or 32")
    if not 1 <= frame <= shots:
        raise ValueError("frame is outside the shot count")
    note = bytearray(info["note"])
    size = len(note)
    ifd = 18
    count = u16(note, ifd)
    end = 24 + 12 * count
    if end > size or u32(note, end - 4) != 0:
        raise ValueError("unexpected MakerNote IFD end")
    for tag in (0x51, 0x56, 0x5E):
        if find_entry(note, ifd, tag) is not None:
            raise ValueError(f"MakerNote already contains 0x{tag:02x}")
    preview_entry = find_entry(note, ifd, 0x11)
    position_entry = find_entry(note, ifd, 0x54)
    if preview_entry is None or position_entry is None:
        raise ValueError("missing preview or position MakerNote tag")
    position_at = 10 + u32(note, position_entry + 8)
    if position_at + 20 > size or note[position_at:position_at + 4] != b"0100":
        raise ValueError("invalid position block")
    if u32(note, position_at + 8) == 0 or u32(note, position_at + 16) == 0:
        raise ValueError("empty position block")
    preview_at = 10 + u32(note, preview_entry + 8)
    if preview_at + 6 > size:
        raise ValueError("invalid preview pointer")
    preview_count = u16(note, preview_at)
    preview_bytes = 6 + 12 * preview_count
    if preview_at + preview_bytes > size or u32(note, preview_at + preview_bytes - 4) != 0:
        raise ValueError("invalid preview IFD")
    growth = 36
    relocate_note_fields(note, preview_at, end, size, 0x201, growth)
    relocate_note_fields(note, ifd, end, size, 0x11, growth)
    note = note[:end] + bytearray(growth) + note[end:]
    data_at = len(note)
    note.extend(bytearray(68))
    insert_note_entry(note, 0x51, 7, 24, data_at - 10)
    insert_note_entry(note, 0x56, 7, 16, data_at + 24 - 10)
    insert_note_entry(note, 0x5E, 7, 28, data_at + 40 - 10)
    note[data_at:data_at + 4] = b"0102"
    put_u16(note, data_at + 10, info["note_format"])
    note[data_at + 24:data_at + 28] = b"0100"
    put_u32(note, data_at + 28, group)
    put_u32(note, data_at + 32, frame)
    put_u32(note, data_at + 36, 1)
    note[data_at + 40:data_at + 44] = b"0100"
    note[data_at + 44] = {4: 1, 8: 2, 16: 3, 32: 4}[shots]
    note[data_at + 45] = frame + 12 if shots == 8 and frame > 4 else frame
    return bytes(note)


def group_from_path(path, card=0):
    digits = []
    for char in Path(path).parent.name:
        if not char.isdigit():
            break
        digits.append(char)
    folder = int("".join(digits)) if digits else 0
    stem = Path(path).stem
    digits = []
    for char in reversed(stem):
        if char.isdigit():
            digits.append(char)
        else:
            break
    number = int("".join(reversed(digits))) if digits else 0
    if not 1 <= number <= 9999:
        raise ValueError(f"{path}: cannot derive file number; pass --group")
    return ((card & 1) << 29) | (folder << 19) | (number << 5) | 2


def tag_file(info, group, frame, shots, output):
    new_note = append_pixel_shift_note(info, group, frame, shots)
    data = bytearray(info["data"])
    file_end = len(data)
    offset = (file_end + 1) & ~1
    if offset > file_end:
        data.append(0)
    data.extend(new_note)
    put_u32(data, info["note_entry"] + 4, len(new_note))
    put_u32(data, info["note_entry"] + 8, offset)
    Path(output).write_bytes(data)


def command_tag(args):
    paths = args.nef
    if args.in_place and args.output_dir:
        raise SystemExit("use either --in-place or --output-dir")
    if not args.in_place and not args.output_dir:
        raise SystemExit("specify --in-place or --output-dir")
    first = read_nef(paths[0])
    group = args.group if args.group is not None else group_from_path(paths[0], args.card)
    shots = args.shots if args.shots is not None else len(paths)
    if len(paths) > shots:
        raise SystemExit("too many files for the shot count")
    if args.output_dir:
        Path(args.output_dir).mkdir(parents=True, exist_ok=True)
    for index, path in enumerate(paths):
        info = first if index == 0 else read_nef(path)
        if info["group"] is not None:
            raise SystemExit(f"{path}: already has pixel-shift tags")
        frame = index + 1
        if args.output_dir:
            output = Path(args.output_dir) / Path(path).name
        else:
            output = Path(path)
        tag_file(info, group, frame, shots, output)
        print(f"{output}: group={group:#010x} frame={frame}/{shots}")


def command_info(args):
    for path in args.nef:
        info = read_nef(path)
        print(f"{path}: group={info['group']} frame={info['frame']}/{info['shots']} "
              f"crop=({info['left']},{info['top']},{info['crop_width']},{info['crop_height']}) "
              f"black={info['black']} wb={info['wb']}")


def dng_color_profile():
    profile_path = Path(__file__).with_name("z62_canoe_color_profile.json")
    if not profile_path.exists():
        return [(1, 1), (0, 1), (0, 1), (0, 1), (1, 1), (0, 1), (0, 1), (0, 1), (1, 1)]
    profile = json.loads(profile_path.read_text(encoding="utf-8"))
    return [(numerator, denominator) for numerator, denominator in profile["color_matrix"]]


def as_shot_neutral(wb):
    r_n, r_d = wb[0]
    b_n, b_d = wb[1]
    g1_n, g1_d = wb[2]
    g2_n, g2_d = wb[3]
    green = (g1_n * g2_d + g2_n * g1_d, 2 * g1_d * g2_d)
    def ratio(num):
        numerator = green[0] * num[1]
        denominator = green[1] * num[0]
        divisor = math.gcd(numerator, denominator)
        return numerator // divisor, denominator // divisor
    return [ratio(wb[0]), (1, 1), ratio(wb[1])]


def pack_tiff_entry(kind, values):
    if kind == 1:
        return bytes(values)
    if kind == 2:
        if isinstance(values, str):
            values = values.encode("ascii") + b"\0"
        return bytes(values)
    if kind == 3:
        return struct.pack("<" + "H" * len(values), *values)
    if kind == 4:
        return struct.pack("<" + "I" * len(values), *values)
    if kind in (5, 10):
        fmt = "<" + ("I" if kind == 5 else "i") * (2 * len(values))
        return struct.pack(fmt, *(part for pair in values for part in pair))
    raise ValueError(f"unsupported TIFF kind {kind}")


def build_header(entries, size):
    entries = sorted(entries, key=lambda item: item[0])
    external = bytearray()
    base = 8 + 2 + 12 * len(entries) + 4
    prepared = []
    for tag, kind, count, values in entries:
        payload = pack_tiff_entry(kind, values)
        if kind == 2:
            count = len(payload)
        if len(payload) != count * TYPE_WIDTHS[kind]:
            raise ValueError(f"TIFF tag {tag} payload size mismatch")
        if len(payload) <= 4:
            stored = payload.ljust(4, b"\0")
        else:
            offset = base + len(external)
            external.extend(payload)
            external.extend(b"\0" * (-len(external) % 4))
            stored = struct.pack("<I", offset)
        prepared.append((tag, kind, count, stored))
    header = bytearray(struct.pack("<2sHI", b"II", 42, 8))
    header.extend(struct.pack("<H", len(prepared)))
    for tag, kind, count, stored in prepared:
        header.extend(struct.pack("<HHI", tag, kind, count))
        header.extend(stored)
    header.extend(struct.pack("<I", 0))
    header.extend(external)
    if len(header) > size:
        raise ValueError("DNG header does not fit")
    header.extend(bytes(size - len(header)))
    return bytes(header)


def dng_header(width, height, strip_offsets, strip_byte_counts, strip_rows, info):
    black = info["black"]
    neutral = as_shot_neutral(info["wb"])
    strips = len(strip_byte_counts)
    entries = [
        (254, 4, 1, [0]),
        (256, 4, 1, [width]),
        (257, 4, 1, [height]),
        (258, 3, 3, [16, 16, 16]),
        (259, 3, 1, [1]),
        (262, 3, 1, [34892]),
        (271, 2, 0, "NIKON CORPORATION"),
        (272, 2, 0, "NIKON Z 6_2"),
        (273, 4, strips, strip_offsets),
        (274, 3, 1, [info["orientation"]]),
        (277, 3, 1, [3]),
        (278, 4, 1, [strip_rows]),
        (279, 4, strips, strip_byte_counts),
        (284, 3, 1, [1]),
        (305, 2, 0, "z62 pixel_shift_merge"),
        (50706, 1, 4, [1, 4, 0, 0]),
        (50707, 1, 4, [1, 1, 0, 0]),
        (50708, 2, 0, "NIKON Z 6_2"),
        (50714, 3, 3, [4 * black[0], 4 * ((black[1] + black[2]) // 2), 4 * black[3]]),
        (50717, 3, 3, [65532, 65532, 65532]),
        (50721, 10, 9, dng_color_profile()),
        (50728, 5, 3, neutral),
        (50778, 3, 1, [21]),
    ]
    return build_header(entries, DNG_HEADER_BYTES)


def dng_strip_layout(width, height):
    strips = (height + DNG_STRIP_ROWS - 1) // DNG_STRIP_ROWS
    strip_byte_counts = []
    for strip in range(strips):
        rows = min(DNG_STRIP_ROWS, height - strip * DNG_STRIP_ROWS)
        strip_byte_counts.append(rows * width * 6)
    strip_offsets = []
    offset = DNG_HEADER_BYTES
    for count in strip_byte_counts:
        strip_offsets.append(offset)
        offset += count
    return strip_offsets, strip_byte_counts


def write_dng(path, raw_frames, measured, info):
    left, top = info["left"], info["top"]
    width, height = info["crop_width"], info["crop_height"]
    raw_width, raw_height = info["width"], info["height"]
    strip_offsets, strip_byte_counts = dng_strip_layout(width, height)
    strips = len(strip_byte_counts)
    header = dng_header(width, height, strip_offsets, strip_byte_counts, DNG_STRIP_ROWS, info)
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("wb") as output:
        output.write(header)
        x_out = np.arange(left, left + width, dtype=np.int32)
        written_rows = 0
        for strip in range(strips):
            rows = min(DNG_STRIP_ROWS, height - written_rows)
            y_out = np.arange(top + written_rows, top + written_rows + rows, dtype=np.int32)
            r_acc = np.zeros((rows, width), dtype=np.float32)
            g_acc = np.zeros((rows, width), dtype=np.float32)
            b_acc = np.zeros((rows, width), dtype=np.float32)
            for frame, (sx, sy) in enumerate(measured):
                raw = raw_frames[frame]
                nominal_x, nominal_y = NOMINAL_SHIFTS[frame]
                rx, ry = sx - nominal_x, sy - nominal_y
                tx, ty = abs(rx) / 2.0, abs(ry) / 2.0
                step_x = 2 if rx > 0 else -2 if rx < 0 else 0
                step_y = 2 if ry > 0 else -2 if ry < 0 else 0
                u0 = x_out + int(round(nominal_x))
                v0 = y_out + int(round(nominal_y))
                u1 = u0 + step_x
                v1 = v0 + step_y
                if u1.min() < 0 or u1.max() >= raw_width or v1.min() < 0 or v1.max() >= raw_height:
                    raise ValueError("aligned sample window leaves the RAW area")
                a = raw[v0[:, None], u0[None, :]].astype(np.float32)
                if tx:
                    b = raw[v0[:, None], u1[None, :]].astype(np.float32)
                    c = raw[v1[:, None], u0[None, :]].astype(np.float32)
                    d = raw[v1[:, None], u1[None, :]].astype(np.float32)
                    value = ((1 - tx) * (1 - ty) * a + tx * (1 - ty) * b +
                             (1 - tx) * ty * c + tx * ty * d)
                elif ty:
                    c = raw[v1[:, None], u0[None, :]].astype(np.float32)
                    value = (1 - ty) * a + ty * c
                else:
                    value = a
                channel = ((u0[None, :] & 1) + (v0[:, None] & 1))
                mask_r = channel == 0
                mask_g = channel == 1
                mask_b = channel == 2
                r_acc[mask_r] += value[mask_r]
                g_acc[mask_g] += value[mask_g]
                b_acc[mask_b] += value[mask_b]
            rgb = np.empty((rows, width, 3), dtype="<u2")
            rgb[..., 0] = np.clip(np.rint(r_acc * 4.0), 0, 65532).astype(np.uint16)
            rgb[..., 1] = np.clip(np.rint(g_acc * 2.0), 0, 65532).astype(np.uint16)
            rgb[..., 2] = np.clip(np.rint(b_acc * 4.0), 0, 65532).astype(np.uint16)
            output.write(rgb.tobytes())
            written_rows += rows
        if written_rows != height:
            raise ValueError("incomplete DNG output")
    return path


def make_affine_transform(result, info, translation_only=False, nominal=None):
    if nominal is not None:
        return np.eye(2, dtype=np.float64), np.array(nominal, dtype=np.float64)
    rotation = 0.0 if translation_only else math.radians(result["rotation_deg"])
    scale = 0.0 if translation_only else result["scale_percent"] / 100.0
    shear = 0.0 if translation_only else result["shear_percent"] / 100.0
    cosine, sine = math.cos(rotation), math.sin(rotation)
    matrix = np.array([
        [(1.0 + scale) * cosine, -(1.0 + scale) * sine + shear],
        [(1.0 + scale) * sine, (1.0 + scale) * cosine],
    ], dtype=np.float64)
    translation = np.array([-result["dx"], -result["dy"]], dtype=np.float64)
    inverse = np.linalg.inv(matrix)
    high_width = info["width"] // 4 - 32
    high_height = info["height"] // 4 - 32
    center = np.array([
        4.0 * (high_width / 2.0) + 65.5,
        4.0 * (high_height / 2.0) + 65.5,
    ], dtype=np.float64)
    offset = center - inverse @ (center + translation)
    return inverse, offset


def write_dng_16(path, raw_frames, transforms, nominal, info):
    scale = 2
    width = info["crop_width"] * scale
    height = info["crop_height"] * scale
    left, top = info["left"], info["top"]
    raw_width, raw_height = info["width"], info["height"]
    if len(raw_frames) != 16 or len(transforms) != 16:
        raise ValueError("16-shot merge needs 16 frames")
    strip_offsets, strip_byte_counts = dng_strip_layout(width, height)
    strips = len(strip_byte_counts)
    header = dng_header(width, height, strip_offsets, strip_byte_counts, DNG_STRIP_ROWS, info)
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    x_selected = [np.arange(subx, width, 2, dtype=np.int32) for subx in (0, 1)]
    with path.open("wb") as output:
        output.write(header)
        for strip in range(strips):
            row_start = strip * DNG_STRIP_ROWS
            rows = min(DNG_STRIP_ROWS, height - row_start)
            r_acc = np.zeros((rows, width), dtype=np.float32)
            g_acc = np.zeros((rows, width), dtype=np.float32)
            b_acc = np.zeros((rows, width), dtype=np.float32)
            for frame in range(16):
                xidx, yidx = GRID_POSITIONS[frame]
                subx, suby = xidx & 1, yidx & 1
                nominal_x, nominal_y = nominal[frame]
                local_start = (suby - (row_start & 1)) & 1
                if local_start >= rows:
                    continue
                local_rows = np.arange(local_start, rows, 2, dtype=np.int32)
                local_cols = x_selected[subx]
                qx = left + local_cols.astype(np.float64) * 0.5
                qy = top + (row_start + local_rows).astype(np.float64) * 0.5
                matrix, offset = transforms[frame]
                px = matrix[0, 0] * qx[None, :] + matrix[0, 1] * qy[:, None] + offset[0]
                py = matrix[1, 0] * qx[None, :] + matrix[1, 1] * qy[:, None] + offset[1]
                u_nominal = qx[None, :] + nominal_x
                v_nominal = qy[:, None] + nominal_y
                u0 = np.rint(u_nominal).astype(np.int32)
                v0 = np.rint(v_nominal).astype(np.int32)
                rx = px - u_nominal
                ry = py - v_nominal
                if max(np.max(np.abs(rx)), np.max(np.abs(ry))) >= 1.9:
                    raise ValueError(
                        f"frame {frame + 1}: alignment residual exceeds same-color interpolation range")
                step_x = np.where(rx > 0, 2, np.where(rx < 0, -2, 0)).astype(np.int32)
                step_y = np.where(ry > 0, 2, np.where(ry < 0, -2, 0)).astype(np.int32)
                tx = (np.abs(rx) * 0.5).astype(np.float32)
                ty = (np.abs(ry) * 0.5).astype(np.float32)
                u1 = u0 + step_x
                v1 = v0 + step_y
                if (min(int(u0.min()), int(u1.min())) < 0 or
                        max(int(u0.max()), int(u1.max())) >= raw_width or
                        min(int(v0.min()), int(v1.min())) < 0 or
                        max(int(v0.max()), int(v1.max())) >= raw_height):
                    raise ValueError(f"frame {frame + 1}: aligned sample window leaves the RAW area")
                raw = raw_frames[frame]
                a = raw[v0, u0].astype(np.float32)
                b = raw[v0, u1].astype(np.float32)
                c = raw[v1, u0].astype(np.float32)
                d = raw[v1, u1].astype(np.float32)
                value = ((1.0 - tx) * (1.0 - ty) * a + tx * (1.0 - ty) * b +
                         (1.0 - tx) * ty * c + tx * ty * d)
                channel = ((u0 & 1) + (v0 & 1))
                r_view = r_acc[local_start::2, subx::2]
                g_view = g_acc[local_start::2, subx::2]
                b_view = b_acc[local_start::2, subx::2]
                r_view[channel == 0] += value[channel == 0]
                g_view[channel == 1] += value[channel == 1]
                b_view[channel == 2] += value[channel == 2]
            rgb = np.empty((rows, width, 3), dtype="<u2")
            rgb[..., 0] = np.clip(np.rint(r_acc * 4.0), 0, 65532).astype(np.uint16)
            rgb[..., 1] = np.clip(np.rint(g_acc * 2.0), 0, 65532).astype(np.uint16)
            rgb[..., 2] = np.clip(np.rint(b_acc * 4.0), 0, 65532).astype(np.uint16)
            output.write(rgb.tobytes())
    return path


def command_merge(args):
    if len(args.nef) not in (4, 16):
        raise SystemExit("merge expects four or sixteen NEF files")
    if len(args.nef) == 16:
        command_merge_16(args)
        return
    infos = [read_nef(path) for path in args.nef]
    raw_frames = [decode_raw(info) for info in infos]
    cells = [raw.reshape(raw.shape[0] // 2, 2, raw.shape[1] // 2, 2)
             .mean(axis=(1, 3)).astype(np.float32) for raw in raw_frames]
    high = [measure.high_pass(cell) for cell in cells]
    measured = [(0.0, 0.0)]
    if args.no_align:
        measured = list(NOMINAL_SHIFTS)
    else:
        for frame in range(1, 4):
            result = measure.register(high[0], high[frame], True)
            measured.append((result["dx"], result["dy"]))
    print("frame  measured_dx  measured_dy  residual_dx  residual_dy")
    for frame, (sx, sy) in enumerate(measured):
        nx, ny = NOMINAL_SHIFTS[frame]
        print(f"{frame + 1:5d}  {sx:+11.3f}  {sy:+11.3f}  {sx - nx:+11.3f}  {sy - ny:+11.3f}")
    if args.json:
        Path(args.json).write_text(json.dumps({
            "inputs": [str(path) for path in args.nef],
            "nominal": NOMINAL_SHIFTS,
            "measured": measured,
        }, indent=2) + "\n")
    output = args.output or Path(args.nef[0]).with_name(Path(args.nef[0]).stem + "_merge.dng")
    write_dng(output, raw_frames, measured, infos[0])
    print(f"wrote {output}")


def grid_d7_target(grid, shots):
    corners = ((0, 0), (1, 0), (1, 1), (0, 1))
    coarse = corners[grid & 3]
    phase = corners[(grid >> 2) & 3] if shots >= 16 else (0, 0)
    x = D7_STEP_X * coarse[0] + phase[0] * (HALF_D7_X - coarse[0])
    y = D7_STEP_Y * coarse[1] + phase[1] * HALF_D7_Y
    return x, y


def pxcal_checksum(data):
    words = struct.unpack_from(f"<{PXCAL_WORDS}I", data, 0)
    value = 0x9e3779b9
    for index, word in enumerate(words):
        if index == 3:
            continue
        value = (((value << 5) | (value >> 27)) & 0xffffffff) ^ word
    return value


def load_pxcal(path):
    path = Path(path)
    if not path.exists():
        return None
    data = path.read_bytes()
    if len(data) != PXCAL_BYTES:
        return None
    if (u32(data, 0) != PXCAL_MAGIC or u32(data, 4) != PXCAL_VERSION or
            u32(data, 12) != pxcal_checksum(data)):
        return None
    def signed16(offset, count):
        return list(struct.unpack_from(f"<{count}h", data, offset))
    return {
        "mask": u32(data, 8),
        "dx4": signed16(16, 4), "dy4": signed16(24, 4),
        "dx16": signed16(32, 16), "dy16": signed16(64, 16),
    }


def write_pxcal(path, profile):
    data = bytearray(PXCAL_BYTES)
    struct.pack_into("<IIII", data, 0, PXCAL_MAGIC, PXCAL_VERSION, profile["mask"], 0)
    struct.pack_into("<4h", data, 16, *profile["dx4"])
    struct.pack_into("<4h", data, 24, *profile["dy4"])
    struct.pack_into("<16h", data, 32, *profile["dx16"])
    struct.pack_into("<16h", data, 64, *profile["dy16"])
    struct.pack_into("<I", data, 12, pxcal_checksum(data))
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(data)


def quantize_calibration(desired, shots):
    desired = np.asarray(desired, dtype=np.float64)
    offsets = np.rint(desired).astype(np.int32)
    if shots == 16:
        for phase in range(4):
            indices = list(range(4 * phase, 4 * phase + 4))
            for axis in range(2):
                values = desired[indices, axis]
                total = int(round(float(np.sum(values))))
                chosen = np.floor(values).astype(np.int32)
                difference = total - int(chosen.sum())
                for _ in range(abs(difference)):
                    error = values - chosen
                    index = int(np.argmax(error) if difference > 0 else np.argmin(error))
                    chosen[index] += 1 if difference > 0 else -1
                offsets[indices, axis] = chosen
    offsets[0, :] = 0
    return offsets


def command_calibrate(args):
    shots = len(args.nef)
    if shots not in (4, 16):
        raise SystemExit("calibrate expects four or sixteen NEF files in capture order")
    infos = [read_nef(path) for path in args.nef]
    tagged = all(info["shots"] == shots and info["frame"] is not None for info in infos)
    if tagged:
        groups = {info["group"] for info in infos}
        if len(groups) != 1 or None in groups:
            raise SystemExit("calibration inputs do not share one pixel-shift group")
        if sorted(info["frame"] for info in infos) != list(range(1, shots + 1)):
            raise SystemExit("calibration inputs need one complete frame series")
        grid_to_input = {info["frame"] - 1: index for index, info in enumerate(infos)}
    elif shots == 4:
        grid_to_input = {index: index for index in range(4)}
    else:
        raise SystemExit("16-shot calibration requires camera-tagged frames 1/16..16/16")
    ordered_infos = [infos[grid_to_input[grid]] for grid in range(shots)]
    chrono = [grid_to_input[grid] for grid in range(shots)]
    raw_frames = [decode_raw(info) for info in ordered_infos]
    for info in ordered_infos:
        info["data"] = b""
    cells = [raw.reshape(raw.shape[0] // 2, 2, raw.shape[1] // 2, 2)
             .mean(axis=(1, 3)).astype(np.float32) for raw in raw_frames]
    high = [measure.high_pass(cell) for cell in cells]
    measured = [(0.0, 0.0)]
    for grid in range(1, shots):
        result = measure.register(high[0], high[grid], True)
        measured.append((result["dx"], result["dy"]))
    nominal = NOMINAL_16 if shots == 16 else NOMINAL_SHIFTS
    times = np.array([chrono[grid] - chrono[0] for grid in range(shots)], dtype=np.float64)
    d7 = np.array([grid_d7_target(grid, shots) for grid in range(shots)], dtype=np.float64)
    measured_array = np.array(measured, dtype=np.float64)
    residual = measured_array - np.array(nominal, dtype=np.float64)
    if np.max(np.abs(residual)) > 0.75:
        raise SystemExit("measured positions do not match the expected pixel-shift grid")
    denominator = float(np.sum(times * times))
    drift = (times @ residual / denominator) if denominator else np.zeros(2)
    static_error = residual - times[:, None] * drift[None, :]
    response = []
    expected = (-1.0 / D7_STEP_X, 1.0 / D7_STEP_Y)
    for axis in range(2):
        matrix = np.column_stack([d7[:, axis], times])
        try:
            slope, _ = np.linalg.lstsq(matrix, measured_array[:, axis], rcond=None)[0]
        except np.linalg.LinAlgError:
            slope = expected[axis]
        if (not np.isfinite(slope) or slope * expected[axis] <= 0 or
                not 0.5 < slope / expected[axis] < 1.5):
            slope = expected[axis]
        response.append(float(slope))
    desired = -static_error / np.array(response, dtype=np.float64)[None, :]
    offsets = quantize_calibration(desired, shots)
    offsets[0] = 0
    max_x = int(d7[:, 0].max())
    max_y = int(d7[:, 1].max())
    for grid in range(shots):
        offsets[grid, 0] = np.clip(offsets[grid, 0], -int(d7[grid, 0]), max_x - int(d7[grid, 0]))
        offsets[grid, 1] = np.clip(offsets[grid, 1], -int(d7[grid, 1]), max_y - int(d7[grid, 1]))
    output = args.output or Path("Z62PXCAL.BIN")
    profile = load_pxcal(output) or {
        "mask": 0,
        "dx4": [0] * 4, "dy4": [0] * 4,
        "dx16": [0] * 16, "dy16": [0] * 16,
    }
    if shots == 4:
        profile["dx4"] = [int(value) for value in offsets[:, 0]]
        profile["dy4"] = [int(value) for value in offsets[:, 1]]
        profile["mask"] |= 1
    else:
        profile["dx16"] = [int(value) for value in offsets[:, 0]]
        profile["dy16"] = [int(value) for value in offsets[:, 1]]
        profile["mask"] |= 2
    write_pxcal(output, profile)
    print("grid frame  d7_x d7_y  measured_dx measured_dy  static_x static_y  offset_dx offset_dy")
    frames = [infos[grid_to_input[grid]]["frame"] or (grid + 1) for grid in range(shots)]
    for grid in range(shots):
        print(f"{grid:4d} {frames[grid]:5d}  {int(d7[grid, 0]):4d} {int(d7[grid, 1]):4d}  "
              f"{measured[grid][0]:+11.4f} {measured[grid][1]:+11.4f}  "
              f"{static_error[grid, 0]:+8.4f} {static_error[grid, 1]:+8.4f}  "
              f"{offsets[grid, 0]:+9d} {offsets[grid, 1]:+9d}")
    print(f"drift_px_per_shot=({drift[0]:+.5f}, {drift[1]:+.5f}) "
          f"response_px_per_d7=({response[0]:+.6f}, {response[1]:+.6f})")
    print(f"wrote {output} (profile: {'4' if shots == 4 else '16'}-shot, mask=0x{profile['mask']:x})")
    if args.json:
        Path(args.json).write_text(json.dumps({
            "inputs": [str(path) for path in args.nef],
            "shots": shots,
            "nominal": nominal,
            "measured": measured,
            "d7_target": d7.tolist(),
            "static_error_px": static_error.tolist(),
            "drift_px_per_shot": drift.tolist(),
            "response_px_per_d7": response,
            "d7_offset": offsets.tolist(),
            "output": str(output),
        }, indent=2) + "\n")


def command_merge_16(args):
    infos = [read_nef(path) for path in args.nef]
    if any(info["shots"] != 16 or info["frame"] is None for info in infos):
        raise SystemExit("16-shot merge requires camera-tagged frames 1/16..16/16")
    groups = {info["group"] for info in infos}
    if len(groups) != 1 or None in groups:
        raise SystemExit("16-shot merge inputs do not share one pixel-shift group")
    infos.sort(key=lambda info: info["frame"])
    if [info["frame"] for info in infos] != list(range(1, 17)):
        raise SystemExit("16-shot merge needs one complete series of frames 1..16")
    reference = infos[0]
    for info in infos[1:]:
        if (info["crop_width"], info["crop_height"], info["left"], info["top"]) != (
                reference["crop_width"], reference["crop_height"], reference["left"], reference["top"]):
            raise SystemExit("16-shot merge inputs have different crop geometry")
        if info["black"] != reference["black"] or info["wb"] != reference["wb"]:
            raise SystemExit("16-shot merge inputs have different black level or white balance")
    raw_frames = [decode_raw(info) for info in infos]
    for info in infos:
        info["data"] = b""
    cells = [raw.reshape(raw.shape[0] // 2, 2, raw.shape[1] // 2, 2)
             .mean(axis=(1, 3)).astype(np.float32) for raw in raw_frames]
    high = [measure.high_pass(cell) for cell in cells]
    transforms = []
    measurements = []
    for frame in range(16):
        if args.no_align:
            result = {
                "dx": NOMINAL_16[frame][0], "dy": NOMINAL_16[frame][1],
                "rotation_deg": 0.0, "scale_percent": 0.0, "shear_percent": 0.0,
                "residual": 0.0,
            }
            transform = make_affine_transform(result, reference, nominal=NOMINAL_16[frame])
        elif frame == 0:
            result = {
                "dx": 0.0, "dy": 0.0, "rotation_deg": 0.0,
                "scale_percent": 0.0, "shear_percent": 0.0, "residual": 0.0,
            }
            transform = make_affine_transform(result, reference)
        else:
            result = measure.register(high[0], high[frame], True)
            transform = make_affine_transform(
                result, reference, translation_only=args.translation_only)
        transforms.append(transform)
        measurements.append({
            "frame": frame + 1, "nominal": list(NOMINAL_16[frame]),
            "dx": result["dx"], "dy": result["dy"],
            "rotation_deg": result["rotation_deg"],
            "scale_percent": result["scale_percent"],
            "shear_percent": result["shear_percent"],
            "residual": result["residual"],
        })
    print("frame  measured_dx  measured_dy  residual_dx  residual_dy  rot_deg    scale_%   shear_%")
    for item in measurements:
        nx, ny = item["nominal"]
        print(f"{item['frame']:5d}  {item['dx']:+11.3f}  {item['dy']:+11.3f}  "
              f"{item['dx'] - nx:+11.3f}  {item['dy'] - ny:+11.3f}  "
              f"{item['rotation_deg']:+8.4f}  {item['scale_percent']:+8.4f}  "
              f"{item['shear_percent']:+8.4f}")
    if args.json:
        Path(args.json).write_text(json.dumps({
            "inputs": [str(info["path"]) for info in infos],
            "nominal": NOMINAL_16,
            "measured": measurements,
            "translation_only": args.translation_only,
        }, indent=2) + "\n")
    output = args.output or Path(args.nef[0]).with_name(Path(args.nef[0]).stem + "_merge.dng")
    write_dng_16(output, raw_frames, transforms, NOMINAL_16, reference)
    print(f"wrote {output}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="command", required=True)
    tag = sub.add_parser("tag", help="append Nikon pixel-shift MakerNote tags")
    tag.add_argument("nef", nargs="+", type=Path)
    tag.add_argument("--group", type=int, help="override group id (default: derive from folder/number)")
    tag.add_argument("--card", type=int, choices=(0, 1), default=0)
    tag.add_argument("--shots", type=int, choices=(4, 8, 16, 32), help="default: number of input files")
    tag.add_argument("--in-place", action="store_true")
    tag.add_argument("--output-dir", type=Path)
    tag.set_defaults(function=command_tag)
    info = sub.add_parser("info", help="show pixel-shift MakerNote tags")
    info.add_argument("nef", nargs="+", type=Path)
    info.set_defaults(function=command_info)
    merge = sub.add_parser("merge", help="merge four or sixteen NEFs to a 16-bit linear RGB DNG")
    merge.add_argument("nef", nargs="+", type=Path)
    merge.add_argument("--output", type=Path)
    merge.add_argument("--no-align", action="store_true")
    merge.add_argument("--translation-only", action="store_true",
                       help="ignore measured rotation/scale/shear for 16-shot merge")
    merge.add_argument("--json", type=Path)
    merge.set_defaults(function=command_merge)
    calibrate = sub.add_parser("calibrate", help="measure NEFs and write Z62PXCAL.BIN D7 offsets")
    calibrate.add_argument("nef", nargs="+", type=Path)
    calibrate.add_argument("--output", type=Path, default=Path("Z62PXCAL.BIN"))
    calibrate.add_argument("--json", type=Path)
    calibrate.set_defaults(function=command_calibrate)
    args = parser.parse_args()
    args.function(args)
    return 0


if __name__ == "__main__":
    sys.exit(main())
