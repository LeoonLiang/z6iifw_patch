#!/usr/bin/env python3
"""Parse Z62 standby probe status files (SBPxxx.BIN)."""
import argparse
import json
import struct
from pathlib import Path

MAGIC = 0x31504253
WORDS = 28


def parse(data):
    if len(data) < 64:
        raise ValueError('file shorter than 64 bytes')
    head = struct.unpack_from('<16I', data, 0)
    if head[0] != MAGIC or head[15] != ((~MAGIC) & 0xffffffff):
        raise ValueError('bad magic or footer')
    count = head[2]
    if count > 1000 or len(data) < (16 + count * WORDS) * 4:
        raise ValueError('invalid sample count/length')
    header = dict(magic='SBP1', version=head[1], samples=count,
                  interval_ticks=head[3], interval_ms=head[3] / 48000.0,
                  start_tick=head[4], end_tick=head[5], mipu_slot=hex(head[6]),
                  installs=head[7], notifications=head[8], frames=head[9],
                  last_code=head[10], last_status=hex(head[11]),
                  last_movie=head[12], worker_iterations=head[13], kind=head[14])
    rows = []
    for i in range(count):
        v = struct.unpack_from('<28I', data, (16 + i * WORDS) * 4)
        rows.append(dict(
            tick=v[0], movie_active=v[1], installs=v[2], notifications=v[3],
            frames=v[4], movie_w=v[5], movie_h=v[6], movie_fps=v[7],
            fmt=v[8], a0=v[9], dims=v[10], pitch=v[11], state=v[12],
            index=v[13], address=v[14], tail=v[15], slots=list(v[16:20]),
            geometry_ok=v[20], width=v[21], height=v[22], parsed_pitch=v[23],
            fps_num=v[24], fps_den=v[25], code=v[26], status=v[27]))
    return dict(header=header, samples=rows)


def describe(parsed, name=''):
    h = parsed['header']
    rows = parsed['samples']
    lines = [f'{name + ": " if name else ""}standby probe',
             f"samples={h['samples']} interval={h['interval_ms']:.1f} ms "
             f"mipu_slot={h['mipu_slot']} installs={h['installs']} "
             f"notifications={h['notifications']} frames={h['frames']} "
             f"last_code={h['last_code']} last_status={h['last_status']} "
             f"last_movie={h['last_movie']} worker_iterations={h['worker_iterations']}"]
    prev = None
    for idx, row in enumerate(rows):
        key = (row['movie_active'], row['geometry_ok'], row['width'], row['height'],
               row['pitch'], row['fps_num'], row['fps_den'], row['state'],
               row['dims'], row['fmt'], row['a0'], row['index'], row['slots'])
        if prev is not None and key == prev and idx != len(rows) - 1:
            continue
        prev = key
        lines.append(
            f"#{idx:03d} t={row['tick']} movie={row['movie_active']} "
            f"inst={row['installs']} notif={row['notifications']} frames={row['frames']} "
            f"geom_ok={row['geometry_ok']} movie_wh={row['movie_w']}/{row['movie_h']} "
            f"fps={row['movie_fps']} fmt={row['fmt']:#x} a0={row['a0']:#x} "
            f"dims={row['dims']:#x} pitch={row['pitch']:#x} "
            f"parsed={row['width']}x{row['height']} pitch={row['parsed_pitch']} "
            f"fps={row['fps_num']}/{row['fps_den']} state={row['state']} "
            f"index={row['index']} addr={row['address']:#x} tail={row['tail']:#x} "
            f"slots={[hex(x) for x in row['slots']]} code={row['code']} status={row['status']:#x}")
    return '\n'.join(lines)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('files', nargs='+', type=Path, help='SBPxxx.BIN files')
    parser.add_argument('--json', action='store_true')
    args = parser.parse_args()
    out = []
    for path in args.files:
        parsed = parse(path.read_bytes())
        out.append(dict(path=str(path), **parsed))
        if not args.json:
            print(describe(parsed, str(path)))
    if args.json:
        print(json.dumps(out, indent=2))


if __name__ == '__main__':
    main()
