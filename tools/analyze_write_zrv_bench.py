#!/usr/bin/env python3
"""Parse Z62 idle ZRV-pattern write benchmark status files (WZSxxx.BIN)."""
import argparse
import json
import struct
from pathlib import Path

MAGIC = 0x31525A57
TICK_HZ = 48000000
CASES = 4
RECORD_WORDS = 32
RECORD_FIELDS = (
    'index', 'kind', 'big_bytes', 'small_bytes', 'planned_big', 'planned_small',
    'actual_calls', 'written_bytes', 'volume', 'open_result', 'close_result',
    'write_result', 'open_ticks', 'close_ticks', 'data_wall_ticks', 'clean_ticks',
    'write_ticks', 'big_calls', 'big_write_ticks', 'big_min_ticks', 'big_max_ticks',
    'small_calls', 'small_write_ticks', 'small_min_ticks', 'small_max_ticks',
    'big_over_16ms', 'small_over_16ms', 'first_write_ticks', 'max_clean_ticks',
    'start_tick', 'end_tick', 'reserved',
)
STAGES = {
    0: 'completed', 1: 'allocation failed', 2: 'open failed', 3: 'write failed',
    4: 'close failed', 5: 'aborted because movie recording became active',
}


def parse_status(data):
    if len(data) < 128 + CASES * RECORD_WORDS * 4:
        raise ValueError('status file too short')
    words = struct.unpack_from('<32I', data, 0)
    if words[0] != MAGIC or words[31] != ((~MAGIC) & 0xffffffff):
        raise ValueError('bad magic or footer')
    if words[1] != 1 or words[5] != CASES:
        raise ValueError('unsupported benchmark version or case count')
    header = {
        'version': 1, 'stage': words[2], 'completed': words[3], 'failed': words[4],
        'cases': words[5], 'tick_hz': words[6] or TICK_HZ,
        'allocation': words[7], 'volume': chr(words[8]) if 0 < words[8] < 256 else None,
        'total_bytes': words[9], 'write_calls': words[10],
        'clean_ticks': words[11], 'write_ticks': words[12],
        'data_wall_ticks': words[13], 'start_tick': words[14],
        'end_tick': words[15], 'frame_bytes': words[16], 'page_bytes': words[17],
    }
    hz = header['tick_hz']
    records = []
    for index in range(CASES):
        start = 128 + index * RECORD_WORDS * 4
        values = struct.unpack_from('<%dI' % RECORD_WORDS, data, start)
        record = dict(zip(RECORD_FIELDS, values))
        record['volume'] = chr(record['volume']) if 0 < record['volume'] < 256 else None
        wall = record['data_wall_ticks']
        record['wall_s'] = wall / hz
        record['throughput_mb_s'] = (record['written_bytes'] / wall / 1e6 * hz) if wall else None
        record['write_rate_mb_s'] = (record['written_bytes'] / record['write_ticks'] / 1e6 * hz
                                     if record['write_ticks'] else None)
        record['open_ms'] = record['open_ticks'] / hz * 1000
        record['close_ms'] = record['close_ticks'] / hz * 1000
        record['clean_ms'] = record['clean_ticks'] / hz * 1000
        record['max_clean_ms'] = record['max_clean_ticks'] / hz * 1000
        record['write_ms'] = record['write_ticks'] / hz * 1000
        record['big_avg_ms'] = (record['big_write_ticks'] / record['big_calls'] / hz * 1000
                                if record['big_calls'] else None)
        record['small_avg_ms'] = (record['small_write_ticks'] / record['small_calls'] / hz * 1000
                                  if record['small_calls'] else None)
        for prefix in ('big', 'small'):
            for suffix in ('min_ticks', 'max_ticks'):
                key = f'{prefix}_{suffix}'
                ticks = record[key]
                record[f'{prefix}_{suffix[:-6]}_ms'] = (
                    ticks / hz * 1000 if ticks != 0xffffffff else None)
        records.append(record)
    return {'header': header, 'records': records}


def describe(parsed, name=''):
    header = parsed['header']
    lines = [f'{name + ": " if name else ""}ZRV-pattern idle write benchmark',
             f"stage={header['stage']} ({STAGES.get(header['stage'], 'unknown')}), "
             f"completed={header['completed']}/{header['cases']}, "
             f"failed={header['failed']}, volume={header['volume'] or '?'}, "
             f"total={header['total_bytes']} bytes"]
    for record in parsed['records']:
        if not record['actual_calls'] and not any(record[k] for k in ('kind','big_bytes','small_bytes','planned_big','planned_small')):
            continue
        lines.append(
            f"case {record['index']} kind={record['kind']}: big={record['big_bytes']} B "
            f"x{record['big_calls']}/{record['planned_big']}, "
            f"small={record['small_bytes']} B x{record['small_calls']}/{record['planned_small']}, "
            f"calls={record['actual_calls']}, written={record['written_bytes']} B, "
            f"wall={record['wall_s']:.4f} s, throughput={record['throughput_mb_s'] or 0:.2f} MB/s, "
            f"write_rate={record['write_rate_mb_s'] or 0:.2f} MB/s")
        lines.append(
            f"  open={record['open_ms']:.3f} ms, close={record['close_ms']:.3f} ms, "
            f"write={record['write_ms']:.2f} ms, clean={record['clean_ms']:.2f} ms "
            f"(max {record['max_clean_ms']:.3f} ms), "
            f"result={record['write_result']}, close_result={record['close_result']}")
        if record['big_calls']:
            lines.append(
                f"  big: avg={record['big_avg_ms']:.3f} ms, min={record['big_min_ms']:.3f} ms, "
                f"max={record['big_max_ms']:.3f} ms, >16.67ms={record['big_over_16ms']}")
        if record['small_calls']:
            lines.append(
                f"  small: avg={record['small_avg_ms']:.3f} ms, min={record['small_min_ms']:.3f} ms, "
                f"max={record['small_max_ms']:.3f} ms, >16.67ms={record['small_over_16ms']}")
    return '\n'.join(lines)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('files', nargs='+', type=Path, help='WZSxxx.BIN status files')
    parser.add_argument('--json', action='store_true', help='emit JSON instead of text')
    args = parser.parse_args()
    results = []
    for path in args.files:
        parsed = parse_status(path.read_bytes())
        results.append(dict(path=str(path), **parsed))
        if not args.json:
            print(describe(parsed, str(path)))
    if args.json:
        print(json.dumps(results, indent=2))


if __name__ == '__main__':
    main()
