#!/usr/bin/env python3
"""Parse P4Kxxx.BIN pool/class probe reports from 4K video mode."""
import argparse
import json
import struct
from pathlib import Path

MAGIC_V1 = 0x314B3450
MAGIC_V2 = 0x324B3450
CLASS_WORDS_V1 = 10
CLASS_WORDS_V2 = 20
EXTRA_WORDS_V2 = 64
WORDS_V1 = 16 + 8 + 64 * CLASS_WORDS_V1
WORDS_V2 = 16 + 8 + 64 * CLASS_WORDS_V2 + EXTRA_WORDS_V2


def parse(path):
    data = Path(path).read_bytes()
    if len(data) < 16:
        raise ValueError('truncated P4K header')
    magic = struct.unpack_from('<I', data, 0)[0]
    if magic == MAGIC_V1:
        if len(data) != WORDS_V1 * 4:
            raise ValueError(f'unexpected P4K v1 size {len(data)}, expected {WORDS_V1 * 4}')
        version, words, class_words, extra_words = 1, WORDS_V1, CLASS_WORDS_V1, 0
    elif magic == MAGIC_V2:
        if len(data) != WORDS_V2 * 4:
            raise ValueError(f'unexpected P4K v2 size {len(data)}, expected {WORDS_V2 * 4}')
        version, words, class_words, extra_words = 2, WORDS_V2, CLASS_WORDS_V2, EXTRA_WORDS_V2
    else:
        raise ValueError(f'invalid P4K magic {magic:#x}')
    w = struct.unpack('<%dI' % words, data)
    if w[1] != version:
        raise ValueError('invalid P4K version word')
    report = {
        'version': version,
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
        e = w[24 + cls * class_words:24 + cls * class_words + class_words]
        if not any(e):
            continue
        flags = e[4]
        item = {
            'class': e[0], 'base': f'0x{e[1]:08x}', 'size': e[2], 'block': e[3],
            'mode': flags & 0xff, 'enabled': bool(flags & 1),
            'table_type': (flags >> 8) & 0xff,
            'disabled': (flags >> 16) & 0xffff,
            'avail_input_blocks': e[5] if version == 1 else 0,
            'avail_output_blocks': e[6] if version == 1 else 0,
        }
        if version == 2:
            item.update({
                'word_10': e[5], 'word_14': e[6], 'word_2c': e[7],
                'word_2f1c': e[8], 'word_2f24': e[9],
                'flag_2f28': e[10], 'word_2f2c': e[11],
                'query_request': e[12], 'query_zero': e[13],
                'alloc_handle': f'0x{e[14]:08x}' if e[14] else None,
                'alloc_q': f'0x{e[15]:08x}' if e[15] else None,
                'alloc_raw': f'0x{e[16]:08x}' if e[16] else None,
                'alloc_allocated': e[17],
                'free_result': e[18],
                'alloc_flags': e[19],
            })
        report['classes'].append(item)
    if version == 2:
        x = w[24 + 64 * class_words:24 + 64 * class_words + extra_words]
        report['extra'] = {
            'magic': f'0x{x[0]:08x}',
            'tier': x[1],
            'word_26a0ccc': f'0x{x[2]:08x}',
            'word_26a0d40': f'0x{x[3]:08x}',
            'handle_2c': f'0x{x[4]:08x}',
            'base_2e': f'0x{x[5]:08x}',
            'base_34': f'0x{x[6]:08x}',
            'handle_1a': f'0x{x[7]:08x}',
            'handle_1b': f'0x{x[8]:08x}',
            'handle_1c': f'0x{x[9]:08x}',
            'handle_20': f'0x{x[10]:08x}',
            'handle_22': f'0x{x[11]:08x}',
            'word_1888174': f'0x{x[12]:08x}',
            'cache_de': x[13], 'cache_f': x[14], 'cache_h3': x[15],
            'reg2c': [f'0x{v:08x}' for v in x[16:32]],
            'words_26a0cc0': [f'0x{v:08x}' for v in x[32:48]],
        }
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
    print(f"P4K v{report['version']}: source {g['source_width']}x{g['source_height']} "
          f"pitch={g['source_pitch']} frame_bytes={g['frame_bytes']}")
    print(f"crop {g['width']}x{g['height']} at ({g['crop_x']},{g['crop_y']})")
    print(f"input {b['input_bytes']} (+63={b['input_request']}), "
          f"output {b['output_size']} (+4095={b['output_request']})")
    print(f"per-slot request {b['pair_request_bytes']} B, "
          f"{b['slots']} slots total {b['total_slots_request_bytes']} B")
    for pool in report['generic_pools']:
        print(f"generic pool{pool['pool']}: free={pool['free_bytes']} "
              f"largest={pool['largest_block']}")
    if report['version'] == 1:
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
    else:
        print('candidate classes (disabled=0 and size >= input_request, or with free count):')
        for c in report['classes']:
            if c['disabled'] == 0 and (c['size'] >= b['input_request'] or c['word_14'] or c['query_request']):
                print(f"  class {c['class']:2d} base={c['base']} size={c['size']} block={c['block']} "
                      f"mode={c['mode']} w10={c['word_10']} w14={c['word_14']} w2c={c['word_2c']} "
                      f"w2f1c={c['word_2f1c']} flag2f28={c['flag_2f28']} "
                      f"query_req={c['query_request']} query0={c['query_zero']} "
                      f"h={c['alloc_handle']} raw={c['alloc_raw']} allocated={c['alloc_allocated']} "
                      f"free_rc={c['free_result']} flags={c['alloc_flags']:#x}")
        print('disabled classes with size >= input_request:')
        for c in report['classes']:
            if c['disabled'] and c['size'] >= b['input_request']:
                print(f"  class {c['class']:2d} base={c['base']} size={c['size']} block={c['block']} "
                      f"mode={c['mode']} w10={c['word_10']} w14={c['word_14']} w2c={c['word_2c']} "
                      f"w2f1c={c['word_2f1c']} flag2f28={c['flag_2f28']}")
        x = report['extra']
        print('extra:', {k: v for k, v in x.items() if k not in ('reg2c', 'words_26a0cc0')})
        print('reg2c:', ' '.join(x['reg2c']))
        print('words_26a0cc0:', ' '.join(x['words_26a0cc0']))


if __name__ == '__main__':
    main()
