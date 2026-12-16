#!/usr/bin/env python3
"""Parse Z62 card-write benchmark status files (B12Sxxx.BIN)."""
import argparse
import json
import struct
from pathlib import Path

MAGIC = 0x42323152
TICK_HZ = 48000000
RECORD_FIELDS = (
    'index', 'write_chunk', 'clean_chunk', 'data_ticks', 'total_ticks',
    'open_result', 'write_result', 'close_result', 'written_bytes', 'volume',
    'clean_ticks', 'write_ticks', 'write_calls', 'clean_calls', 'start_tick', 'end_tick',
)
STAGES = {
    0: 'completed',
    1: 'allocation failed',
    2: 'open failed',
    3: 'write failed',
    4: 'close failed',
    5: 'aborted because movie recording became active',
}


def _volume(value):
    return chr(value) if 0 < value < 256 else None


def parse_status(data):
    if len(data) < 128:
        raise ValueError('status file shorter than 128 bytes')
    words = struct.unpack_from('<32I', data, 0)
    if words[0] != MAGIC or words[31] != ((~MAGIC) & 0xffffffff):
        raise ValueError('bad magic or footer')
    version = words[1]
    if version == 3:
        cases = words[5]
        header = {
            'version': 3, 'stage': words[2], 'completed': words[3], 'failed': words[4],
            'cases': cases, 'frames_per_case': words[6], 'frame_span': words[7],
            'tick_hz': words[8], 'raw_frame_bytes': words[9], 'header_bytes': words[10],
            'page_alignment': words[11], 'allocation': words[12],
            'requested_volume': _volume(words[13]),
            'total_actual_bytes': words[14], 'total_success_bytes': words[15],
            'write_calls': words[16], 'clean_calls': words[17], 'clean_ticks': words[18],
            'write_ticks': words[19], 'data_ticks': words[20], 'wall_ticks': words[21],
            'start_tick': words[22], 'end_tick': words[23], 'profile': words[24],
            'fps': words[25], 'required_bytes_per_second': words[26],
        }
    elif version == 2:
        cases = words[19]
        header = {
            'version': 2, 'stage': words[2], 'completed': words[18], 'failed': 0,
            'cases': cases, 'tick_hz': words[8], 'total_success_bytes': words[20],
        }
    else:
        raise ValueError(f'unsupported status version {version}')
    if not cases or len(data) < 128 + cases * 64:
        raise ValueError('missing case records')
    tick_hz = header.get('tick_hz') or TICK_HZ
    records = []
    for index in range(cases):
        values = struct.unpack_from('<16I', data, 128 + index * 64)
        record = dict(zip(RECORD_FIELDS, values))
        record['volume'] = _volume(record['volume'])
        data_ticks = record['data_ticks']
        write_ticks = record['write_ticks']
        record['data_s'] = data_ticks / tick_hz
        record['total_s'] = record['total_ticks'] / tick_hz
        record['clean_s'] = record['clean_ticks'] / tick_hz
        record['write_s'] = write_ticks / tick_hz
        record['data_mb_s'] = (record['written_bytes'] * tick_hz / data_ticks / 1e6
                               if data_ticks else None)
        record['write_call_mb_s'] = (record['written_bytes'] * tick_hz / write_ticks / 1e6
                                     if write_ticks else None)
        record['avg_write_call_ms'] = (write_ticks / tick_hz * 1000 / record['write_calls']
                                       if record['write_calls'] else None)
        record['avg_clean_call_ms'] = (record['clean_ticks'] / tick_hz * 1000 / record['clean_calls']
                                       if record['clean_calls'] else None)
        if version == 3 and header['frame_span'] and data_ticks:
            record['fps_for_frame_span'] = (record['written_bytes'] * tick_hz / data_ticks
                                             / header['frame_span'])
        records.append(record)
    return {'header': header, 'records': records}


def describe(parsed, name=''):
    header = parsed['header']
    lines = []
    version = header['version']
    title = 'v3 4K24 frame write benchmark' if version == 3 else 'v2 standard write benchmark'
    lines.append(f'{name + ": " if name else ""}{title}')
    stage = header['stage']
    lines.append(f"stage={stage} ({STAGES.get(stage, 'unknown')}), "
                 f"completed={header['completed']}/{header['cases']}, "
                 f"failed={header.get('failed', 0)}")
    if version == 3:
        span = header['frame_span']
        required = header['required_bytes_per_second']
        lines.append(
            f"frame_span={span} bytes, raw_12bit={header['raw_frame_bytes']} bytes, "
            f"frames/case={header['frames_per_case']}, "
            f"required={required / 1e6:.3f} MB/s at {header['fps']} fps")
        lines.append(
            f"volume requested={header['requested_volume'] or 'auto'}, "
            f"total written={header['total_actual_bytes']} bytes, "
            f"wall={header['wall_ticks'] / TICK_HZ:.3f} s")
    for record in parsed['records']:
        if not record['written_bytes'] and not record['open_result'] and record['write_result'] == 0:
            continue
        chunk = record['write_chunk']
        rate = record['data_mb_s']
        parts = [f"case {record['index']}: chunk={chunk} bytes ({chunk / 1048576:.3f} MiB)",
                 f"vol={record['volume'] or '?'}",
                 f"written={record['written_bytes']} bytes",
                 f"data={record['data_s']:.4f} s"]
        if rate is not None:
            parts.append(f"speed={rate:.3f} MB/s")
        if record['write_call_mb_s'] is not None:
            parts.append(f"write_call_speed={record['write_call_mb_s']:.3f} MB/s")
        parts.extend([
            f"clean={record['clean_s'] * 1000:.2f} ms",
            f"write={record['write_s'] * 1000:.2f} ms",
            f"calls={record['write_calls']}/{record['clean_calls']}",
            f"avg_write_call={record['avg_write_call_ms'] or 0:.3f} ms",
            f"result={record['write_result']}",
            f"close={record['close_result']}",
        ])
        if 'fps_for_frame_span' in record:
            fps = record['fps_for_frame_span']
            parts.append(f"equiv_fps={fps:.2f} ({fps / header['fps']:.2f}x required)")
        lines.append('  ' + ', '.join(parts))
    return '\n'.join(lines)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('files', nargs='+', type=Path, help='B12Sxxx.BIN status files')
    parser.add_argument('--json', action='store_true', help='emit JSON instead of text')
    args = parser.parse_args()
    results = []
    for path in args.files:
        parsed = parse_status(path.read_bytes())
        parsed['file'] = str(path)
        results.append(parsed)
        if not args.json:
            print(describe(parsed, str(path)))
    if args.json:
        print(json.dumps(results, indent=2))


if __name__ == '__main__':
    main()
