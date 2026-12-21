#!/usr/bin/env python3
"""Parse P4Kxxx.BIN pool/class probe reports from 4K video mode."""
import argparse
import json
import struct
from pathlib import Path

MAGIC = 0x314B3450
WORDS = 16 + 8 + 64 * 10


def parse(path):
    data = Path(path).read_bytes()
    if len(data) != WORDS * 4:
        raise ValueError(f'unexpected P4K size {len(data)}, expected {WORDS * 4}')
    w = struct.unpack('<%dI' % WORDS, data)
    if w[0] != MAGIC or w[1] != 1:
        raise ValueError('invalid P4K header')
    report = {
        'geometry': {
            'source_width': w[2], 'source_height': w[3], 'source_pitch': w[4],
            'frame_bytes': w[5], 'width': w[6], 'height': w[7],
            'crop_x': w[8], 'crop_y': w[9],
        },
        'buffers': {
            'input_bytes': w[10], 'capacity': w[11], 'output_size': w[12],
            'input_request': w[13], 'output_request': w[14], 'slots': w[15],
            'pair_request_bytes': w[13] + w[14],
            'total_slots_request_bytes': (w[13] + w[14]) * w[15],
        },
        'generic_pools': [
            {'pool': w[16 + i * 4], 'free_bytes': w[17 + i * 4],
             'largest_block': w[18 + i * 4]}
            for i in range(2)
        ],
        'classes': [],
    }
    for cls in range(64):
        e = w[24 + cls * 10:24 + cls * 10 + 7]
        if not any(e):
            continue
        flags = e[4]
        report['classes'].append({
            'class': e[0], 'base': f'0x{e[1]:08x}', 'size': e[2], 'block': e[3],
            'enabled': bool(flags & 1), 'table_type': (flags >> 8) & 0xff,
            'disabled': (flags >> 16) & 0xffff,
            'avail_input_blocks': e[5], 'avail_output_blocks': e[6],
        })
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('probe', type=Path)
    parser.add_argument('--json', action='store_true')
    args = parser.parse_args()
    report = parse(args.probe)
    if args.json:
        print(json.dumps(report, indent=2))
        return
    g, b = report['geometry'], report['buffers']
    print(f"source {g['source_width']}x{g['source_height']} pitch={g['source_pitch']} "
          f"frame_bytes={g['frame_bytes']}")
    print(f"crop {g['width']}x{g['height']} at ({g['crop_x']},{g['crop_y']})")
    print(f"input {b['input_bytes']} (+63={b['input_request']}), "
          f"output {b['output_size']} (+4095={b['output_request']})")
    print(f"per-slot request {b['pair_request_bytes']} B, "
          f"{b['slots']} slots total {b['total_slots_request_bytes']} B")
    for pool in report['generic_pools']:
        print(f"generic pool{pool['pool']}: free={pool['free_bytes']} "
              f"largest={pool['largest_block']}")
    print('enabled class pools with nonzero free blocks or block >= input_request:')
    for c in report['classes']:
        if c['enabled'] and not c['disabled'] and (
                c['block'] >= b['input_request'] or c['avail_input_blocks'] or c['avail_output_blocks']):
            need_in = (b['input_request'] + c['block'] - 1) // c['block'] if c['block'] else 0
            need_out = (b['output_request'] + c['block'] - 1) // c['block'] if c['block'] else 0
            pairs = c['avail_input_blocks'] // (need_in + need_out) if need_in + need_out else 0
            print(f"  class {c['class']:2d} base={c['base']} size={c['size']} "
                  f"block={c['block']} free_blocks={c['avail_input_blocks']} "
                  f"need_in={need_in} need_out={need_out} slot_pairs={pairs}")
    big_disabled = [c for c in report['classes']
                    if c['block'] >= b['input_request'] and (not c['enabled'] or c['disabled'])]
    if big_disabled:
        print('disabled classes with block >= input_request:')
        for c in big_disabled:
            print(f"  class {c['class']:2d} base={c['base']} size={c['size']} "
                  f"block={c['block']} enabled={c['enabled']} disabled={c['disabled']}")


if __name__ == '__main__':
    main()
