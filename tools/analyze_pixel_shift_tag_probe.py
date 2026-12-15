#!/usr/bin/env python3
"""Parse PXTxxx.BIN pixel-shift tag probe reports."""
import argparse
import struct
from pathlib import Path

MAGIC = 0x31545850
VERSION = 1
CARDS = 2
ENTRIES = 4


def parse(data):
    if len(data) < 44:
        raise ValueError("file too short")
    fixed = struct.unpack_from("<3I" + "2I" * 4, data, 0)
    magic, version, size = fixed[:3]
    if magic != MAGIC or version != VERSION or size != len(data):
        raise ValueError(f"bad header magic={magic:#x} version={version} size={size} file={len(data)}")
    folder_status = fixed[3:5]
    folder_value = fixed[5:7]
    newest = fixed[7:9]
    counts = fixed[9:11]
    entries = [[], []]
    offset = 44
    for card in range(CARDS):
        for _ in range(ENTRIES):
            fields = struct.unpack_from("<2I64s8I", data, offset)
            offset += 104
            entry = {
                "id": fields[0], "path_ok": fields[1],
                "path": fields[2].split(b"\0", 1)[0].decode("ascii", "replace"),
                "open_ok": fields[3], "file_size": fields[4], "word7": fields[5],
                "patch": fields[6], "where": fields[7], "bytes": fields[8],
                "packed": fields[9], "expand_ok": fields[10],
            }
            entries[card].append(entry)
    return {
        "folder_status": folder_status, "folder_value": folder_value,
        "newest": newest, "counts": counts, "entries": entries,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("report", type=Path)
    args = parser.parse_args()
    report = parse(args.report.read_bytes())
    for card in range(CARDS):
        print(f"card {card}: folder_status={report['folder_status'][card]:#x} "
              f"folder_value={report['folder_value'][card]} newest={report['newest'][card]:#x} "
              f"count={report['counts'][card]}")
        for entry in report["entries"][card]:
            print(f"  id={entry['id']:#010x} path_ok={entry['path_ok']} path={entry['path']!r} "
                  f"open={entry['open_ok']} size={entry['file_size']} word7={entry['word7']} "
                  f"patch={entry['patch']:#x} where={entry['where']:#x} bytes={entry['bytes']} "
                  f"packed={entry['packed']} expand={entry['expand_ok']}")


if __name__ == "__main__":
    main()
