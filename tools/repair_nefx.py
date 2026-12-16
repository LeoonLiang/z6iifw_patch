#!/usr/bin/env python3
"""Repair NX Studio merged NEFX compression tag inherited from lossless NEFs."""
import argparse
import shutil
import struct
import sys
from pathlib import Path

NIKON_NOTE = b"Nikon\0\x02\x11\0\0II*\0\x08\0\0\0"


def u16(data, offset):
    return struct.unpack_from("<H", data, offset)[0]


def u32(data, offset):
    return struct.unpack_from("<I", data, offset)[0]


def read_ifd(handle, offset, limit):
    handle.seek(offset)
    count_bytes = handle.read(2)
    if len(count_bytes) != 2:
        raise ValueError("truncated IFD")
    count = struct.unpack("<H", count_bytes)[0]
    body = handle.read(count * 12)
    if len(body) != count * 12:
        raise ValueError("truncated IFD entries")
    entries = {}
    for index in range(count):
        entry = body[index * 12:(index + 1) * 12]
        tag, kind, number, value = struct.unpack("<HHII", entry)
        entries[tag] = (kind, number, value, offset + 2 + index * 12)
    return entries


def field(entries, tag):
    if tag not in entries:
        raise ValueError(f"NEFX missing metadata tag 0x{tag:04X}")
    return entries[tag]


def read_at(handle, offset, size):
    handle.seek(offset)
    data = handle.read(size)
    if len(data) != size:
        raise ValueError("truncated file")
    return data


def find_compression_tag(handle):
    size = handle.seek(0, 2)
    header = read_at(handle, 0, 8)
    if header[:4] != b"II*\0":
        raise ValueError("not a little-endian Nikon NEFX")
    root_offset = struct.unpack_from("<I", header, 4)[0]
    root = read_ifd(handle, root_offset, size)
    model_kind, model_count, model_offset, _ = field(root, 0x110)
    if (model_kind, model_count) != (2, 12):
        raise ValueError("unsupported camera model field")
    if read_at(handle, model_offset, 12) != b"NIKON Z 6_2\0":
        raise ValueError("only Nikon Z 6II NEFX files are supported")
    sub_kind, sub_count, sub_offset, _ = field(root, 0x14A)
    if sub_kind != 4 or not 2 <= sub_count <= 8:
        raise ValueError("unexpected SubIFD list")
    sub_offsets = struct.unpack(f"<{sub_count}I", read_at(handle, sub_offset, sub_count * 4))
    sensor = read_ifd(handle, sub_offsets[1], size)
    width = field(sensor, 0x100)[2]
    height = field(sensor, 0x101)[2]
    if width % 2 or height % 2:
        raise ValueError("unexpected NEFX dimensions")
    strip_kind, strip_count, strip_bytes, _ = field(sensor, 0x117)
    if strip_kind != 4 or strip_bytes != width * height * 21 // 4:
        raise ValueError("not a packed 14-bit RGB NEFX")
    if field(sensor, 0x103)[2] != 34713 or field(sensor, 0x106)[2] != 2 or field(sensor, 0x115)[2] != 3:
        raise ValueError("unexpected NEFX pixel format")

    exif = read_ifd(handle, field(root, 0x8769)[2], size)
    note_kind, note_size, note_offset, _ = field(exif, 0x927C)
    if note_kind != 7:
        raise ValueError("unsupported MakerNote field")
    if read_at(handle, note_offset, len(NIKON_NOTE)) != NIKON_NOTE:
        raise ValueError("unsupported MakerNote header")
    ifd_offset = note_offset + len(NIKON_NOTE)
    note_ifd = read_ifd(handle, ifd_offset, note_offset + note_size)
    raw_kind, raw_count, raw_offset, _ = field(note_ifd, 0x51)
    if (raw_kind, raw_count) != (7, 24):
        raise ValueError("unexpected pixel-shift MakerNote tag 0x51")
    format_entry = u16(read_at(handle, note_offset + 10 + raw_offset + 10, 2), 0)
    if format_entry != 10:
        raise ValueError(f"tag 0x51 format is {format_entry}, expected 10")
    comp_kind, comp_count, comp_value, comp_entry = field(note_ifd, 0x93)
    if (comp_kind, comp_count) != (3, 1) or comp_value not in (3, 10):
        raise ValueError("unexpected MakerNote compression tag 0x93")
    return comp_entry + 8, comp_value


def repair(path, in_place=False, output=None):
    source = Path(path)
    with source.open("rb") as handle:
        tag_offset, value = find_compression_tag(handle)
    if value == 10:
        print(f"{source}: already NX-compatible (tag 0x93=10)")
        return None
    if output is not None:
        target = Path(output)
    elif in_place:
        target = source
    else:
        target = source.with_name(source.stem + "_NX_compatible" + source.suffix)
    if not in_place and target.exists():
        raise FileExistsError(f"output already exists: {target}")
    if target != source:
        shutil.copyfile(source, target)
    with target.open("r+b") as handle:
        handle.seek(tag_offset)
        handle.write(struct.pack("<H", 10))
        handle.seek(tag_offset)
        if struct.unpack("<H", handle.read(2))[0] != 10:
            raise ValueError("failed to update compression tag")
    print(f"{source} -> {target}: tag 0x93 {value} -> 10")
    return target


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("files", nargs="+", type=Path)
    parser.add_argument("--in-place", action="store_true", help="modify input files in place")
    parser.add_argument("--output", type=Path, help="output path for a single input")
    args = parser.parse_args()
    if args.output and len(args.files) != 1:
        parser.error("--output requires exactly one input file")
    try:
        for path in args.files:
            repair(path, args.in_place, args.output)
    except (OSError, ValueError) as error:
        print(f"error: {error}", file=sys.stderr)
        raise SystemExit(1)


if __name__ == "__main__":
    main()
