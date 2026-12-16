#!/usr/bin/env python3
"""Parse Z62 card-write benchmark status files (B12Sxxx.BIN)."""
import argparse
import json
import struct
from pathlib import Path

MAGIC = 0x42323152
LATENCY_MAGIC = 0x4232314c
TICK_HZ = 48000000
RECORD_FIELDS = (
    'index', 'write_chunk', 'clean_chunk', 'data_ticks', 'total_ticks',
    'open_result', 'write_result', 'close_result', 'written_bytes', 'volume',
    'clean_ticks', 'write_ticks', 'write_calls', 'clean_calls', 'start_tick', 'end_tick',
)
LATENCY_RECORD_FIELDS = (
    'index', 'mode', 'chunk_bytes', 'planned_calls', 'actual_calls', 'written_bytes',
    'volume', 'open_result', 'open_ticks', 'close_result', 'close_ticks',
    'data_wall_ticks', 'write_ticks', 'clean_ticks', 'min_write_ticks', 'max_write_ticks',
    'max_write_index', 'first_write_ticks', 'write_calls', 'clean_calls',
    'pace_period_ticks', 'overrun_calls', 'max_lateness_ticks', 'total_ticks',
    'start_tick', 'end_tick', 'max_clean_ticks', 'max_clean_index', 'write_result',
)
LATENCY_BUCKET_LABELS = (
    '<=0.25ms', '0.25-0.5ms', '0.5-1ms', '1-2ms', '2-5ms', '5-10ms',
    '10-20ms', '20-50ms', '50-100ms', '100-200ms', '200-500ms', '>500ms',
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
    return {'kind': 'write', 'header': header, 'records': records}


def parse_latency_status(data):
    if len(data) < 128:
        raise ValueError('status file shorter than 128 bytes')
    words = struct.unpack_from('<32I', data, 0)
    if words[0] != LATENCY_MAGIC or words[31] != ((~LATENCY_MAGIC) & 0xffffffff):
        raise ValueError('bad latency-benchmark magic or footer')
    if words[1] != 1:
        raise ValueError(f'unsupported latency benchmark version {words[1]}')
    cases, max_calls, record_words = words[5], words[6], words[7]
    if not cases or record_words < 44 or not max_calls or max_calls > 1024:
        raise ValueError('invalid latency-benchmark dimensions')
    tick_hz = words[8] or TICK_HZ
    records_bytes = cases * record_words * 4
    calls_bytes = cases * max_calls * 4
    if len(data) < 128 + records_bytes + calls_bytes:
        raise ValueError('missing latency-benchmark records')
    header = {
        'version': 1, 'stage': words[2], 'completed': words[3], 'failed': words[4],
        'cases': cases, 'max_calls': max_calls, 'record_words': record_words,
        'tick_hz': tick_hz, 'allocation': words[9],
        'requested_volume': _volume(words[10]),
        'total_bytes': words[11], 'write_calls': words[12], 'clean_calls': words[13],
        'clean_ticks': words[14], 'write_ticks': words[15],
        'data_wall_ticks': words[16], 'start_tick': words[17], 'end_tick': words[18],
        'pace_period_ticks': words[19],
    }
    records = []
    call_offset = 128 + records_bytes
    for index in range(cases):
        start = 128 + index * record_words * 4
        values = struct.unpack_from('<%dI' % len(LATENCY_RECORD_FIELDS), data, start)
        record = dict(zip(LATENCY_RECORD_FIELDS, values))
        record['volume'] = _volume(record['volume'])
        record['mode_name'] = 'paced' if record['mode'] else 'burst'
        record['histogram'] = list(struct.unpack_from('<12I', data, start + 32 * 4))
        calls = struct.unpack_from('<%dI' % max_calls, data, call_offset + index * max_calls * 4)
        record['call_ticks'] = list(calls[:record['actual_calls']])
        tick_hz = header['tick_hz']
        write_ticks = record['write_ticks']
        wall_ticks = record['data_wall_ticks']
        record['write_rate_mb_s'] = (record['written_bytes'] * tick_hz / write_ticks / 1e6
                                     if write_ticks else None)
        record['wall_rate_mb_s'] = (record['written_bytes'] * tick_hz / wall_ticks / 1e6
                                    if wall_ticks else None)
        record['avg_write_ms'] = (write_ticks / record['write_calls'] / tick_hz * 1000
                                  if record['write_calls'] else None)
        records.append(record)
    return {'kind': 'latency', 'header': header, 'records': records}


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


def describe_latency(parsed, name='', show_calls=False):
    header = parsed['header']
    tick_hz = header['tick_hz']
    lines = [f'{name + ": " if name else ""}v1 write latency benchmark',
             f"stage={header['stage']} ({STAGES.get(header['stage'], 'unknown')}), "
             f"completed={header['completed']}/{header['cases']}, failed={header['failed']}",
             f"volume requested={header['requested_volume'] or 'auto'}, "
             f"total written={header['total_bytes']} bytes, "
             f"wall={header['end_tick'] - header['start_tick'] if header['end_tick'] else 0} ticks"]
    for record in parsed['records']:
        if not record['actual_calls'] and record['write_result'] == 0 and not record['open_result']:
            continue
        lines.append(
            f"case {record['index']}: {record['mode_name']} chunk={record['chunk_bytes']} B "
            f"({record['chunk_bytes'] / 1048576:.3f} MiB), calls={record['actual_calls']}/"
            f"{record['planned_calls']}, written={record['written_bytes']} B, "
            f"vol={record['volume'] or '?'}, result={record['write_result']}, "
            f"close={record['close_result']}")
        lines.append(
            f"  open={record['open_ticks'] / tick_hz * 1000:.3f} ms, "
            f"close={record['close_ticks'] / tick_hz * 1000:.3f} ms, "
            f"data_wall={record['data_wall_ticks'] / tick_hz:.4f} s, "
            f"write={record['write_ticks'] / tick_hz * 1000:.2f} ms, "
            f"clean={record['clean_ticks'] / tick_hz * 1000:.2f} ms")
        if record['write_calls']:
            lines.append(
                f"  write_call avg={record['avg_write_ms']:.3f} ms, "
                f"min={record['min_write_ticks'] / tick_hz * 1000:.3f} ms, "
                f"max={record['max_write_ticks'] / tick_hz * 1000:.3f} ms "
                f"(call #{record['max_write_index']}), "
                f"first={record['first_write_ticks'] / tick_hz * 1000:.3f} ms, "
                f"max_clean={record['max_clean_ticks'] / tick_hz * 1000:.3f} ms "
                f"(call #{record['max_clean_index']})")
            rates = []
            if record['write_rate_mb_s'] is not None:
                rates.append(f"write_rate={record['write_rate_mb_s']:.3f} MB/s")
            if record['wall_rate_mb_s'] is not None:
                rates.append(f"wall_rate={record['wall_rate_mb_s']:.3f} MB/s")
            lines.append('  ' + ', '.join(rates))
        if record['mode']:
            lines.append(
                f"  pace={record['pace_period_ticks'] / tick_hz * 1000:.3f} ms, "
                f"overruns={record['overrun_calls']}, "
                f"max_late={record['max_lateness_ticks'] / tick_hz * 1000:.3f} ms")
        hist = ' '.join(f'{label}={count}' for label, count in
                        zip(LATENCY_BUCKET_LABELS, record['histogram']))
        lines.append(f"  latency_buckets: {hist}")
        if show_calls and record['call_ticks']:
            ms = ' '.join(f'{ticks / tick_hz * 1000:.3f}' for ticks in record['call_ticks'])
            lines.append(f"  write_call_ms: {ms}")
    return '\n'.join(lines)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('files', nargs='+', type=Path, help='B12Sxxx.BIN or L12Sxxx.BIN status files')
    parser.add_argument('--json', action='store_true', help='emit JSON instead of text')
    parser.add_argument('--calls', action='store_true', help='show per-call latency in ms')
    args = parser.parse_args()
    results = []
    for path in args.files:
        data = path.read_bytes()
        magic = struct.unpack_from('<I', data, 0)[0] if len(data) >= 4 else None
        if magic == LATENCY_MAGIC:
            parsed = parse_latency_status(data)
        else:
            parsed = parse_status(data)
        parsed['file'] = str(path)
        results.append(parsed)
        if not args.json:
            if parsed['kind'] == 'latency':
                print(describe_latency(parsed, str(path), args.calls))
            else:
                print(describe(parsed, str(path)))
    if args.json:
        print(json.dumps(results, indent=2))


if __name__ == '__main__':
    main()
