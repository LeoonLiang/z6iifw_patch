#!/usr/bin/env python3
"""Parse Z62 dual concurrent write benchmark status files (WDSxxx.BIN)."""
import argparse
import struct
from pathlib import Path

MAGIC = 0x31534457
HEADER_WORDS = 16
RESULT_WORDS = 32


def parse(data):
    if len(data) < (HEADER_WORDS + 2 * RESULT_WORDS) * 4:
        raise ValueError('WDS file too short')
    h = struct.unpack_from('<16I', data, 0)
    if h[0] != MAGIC:
        raise ValueError(f'bad WDS magic {h[0]:#x}')
    tick_rate = h[2] or 48000000
    results = []
    for w in range(2):
        v = struct.unpack_from(f'<{RESULT_WORDS}I', data, (HEADER_WORDS + w * RESULT_WORDS) * 4)
        sum_ticks = v[6]
        bytes_written = v[4]
        calls = v[5]
        results.append(dict(
            writer='direct' if w == 0 else 'file_service',
            opened=v[0], completed=v[1], aborted=v[2], failed=v[3],
            bytes=bytes_written, calls=calls,
            sum_ms=sum_ticks * 1000.0 / tick_rate,
            max_ms=v[7] * 1000.0 / tick_rate,
            over_16_67ms=v[8],
            clean_ms=v[9] * 1000.0 / tick_rate,
            loop_ms=v[10] * 1000.0 / tick_rate,
            result=v[11],
            close_ms=v[12] * 1000.0 / tick_rate,
            close_result=v[13],
            throughput_mb_s=(bytes_written / 1e6) / (sum_ticks / tick_rate) if sum_ticks else 0.0,
            loop_mb_s=(bytes_written / 1e6) / (v[10] / tick_rate) if v[10] else 0.0,
            avg_ms=(sum_ticks * 1000.0 / tick_rate) / calls if calls else 0.0,
        ))
    return dict(version=h[1], tick_rate=tick_rate, frame_bytes=h[3],
                planned_frames=h[4], flags=h[7], results=results)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('files', nargs='+', type=Path)
    parser.add_argument('--json', action='store_true')
    args = parser.parse_args()
    import json
    out = []
    for path in args.files:
        p = parse(path.read_bytes())
        out.append(dict(path=str(path), **p))
        if not args.json:
            print(f'{path}: WDS version={p["version"]} frame_bytes={p["frame_bytes"]} '
                  f'planned={p["planned_frames"]} flags={p["flags"]:#x}')
            for r in p['results']:
                print(f"  {r['writer']:12s} completed={r['completed']}/{p['planned_frames']} "
                      f"aborted={r['aborted']} failed={r['failed']} result={r['result']} close={r['close_result']}")
                print(f"    bytes={r['bytes']} calls={r['calls']} write_sum={r['sum_ms']:.1f} ms "
                      f"avg={r['avg_ms']:.2f} ms max={r['max_ms']:.2f} ms over16.67={r['over_16_67ms']} "
                      f"clean={r['clean_ms']:.1f} ms")
                print(f"    throughput={r['throughput_mb_s']:.2f} MB/s "
                      f"loop={r['loop_mb_s']:.2f} MB/s loop_time={r['loop_ms']:.1f} ms")
    if args.json:
        print(json.dumps(out, indent=2))


if __name__ == '__main__':
    main()
