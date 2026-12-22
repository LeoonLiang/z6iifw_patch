#!/usr/bin/env python3
"""Build the external OG27 RAW-review module source for the Z6II SD loader."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'z62_extensions' / 'tools'))
import module

LAYOUT = '''ENTRY(entry)

SECTIONS
{
    . = 0x00000000;
    .text : ALIGN(4) {
        KEEP(*(.text.entry))
        *(.text*)
    }
    .rodata : ALIGN(4) {
        *(.rodata*)
    }
    .got : { *(.got*) }
    .data : ALIGN(4) {
        *(.data*)
    }
    . = ALIGN(64);
    __bss_start = .;
    __image_end = .;
    .bss (NOLOAD) : ALIGN(4) {
        *(.bss*)
        *(COMMON)
    }
    . = ALIGN(4);
    __bss_end = .;
    __memory_end = .;
    /DISCARD/ : {
        *(.ARM.exidx*)
        *(.ARM.extab*)
        *(.comment)
        *(.note*)
        *(.eh_frame*)
    }
}

ASSERT(SIZEOF(.data) == 0, ".data must be empty for pure-RAM Z62M")

ASSERT(SIZEOF(.got)==0,"no GOT")
'''

FLAGS = [
    '--target=arm-none-eabi', '-mcpu=cortex-a9', '-mthumb', '-mfloat-abi=soft',
    '-Os', '-mrestrict-it', '-fPIC', '-fvisibility=hidden', '-ffreestanding',
    '-fno-builtin', '-fno-stack-protector', '-fno-unwind-tables',
    '-fno-asynchronous-unwind-tables', '-ffunction-sections', '-fdata-sections',
    '-Wall', '-Wextra', '-Werror',
]


def build(source):
    with tempfile.TemporaryDirectory(prefix='z62-og27-') as folder:
        folder = Path(folder)
        obj, elf, layout = folder / 'menu.o', folder / 'og27.elf', folder / 'layout.ld'
        layout.write_text(LAYOUT)
        subprocess.run([module.tool('clang'), *FLAGS, '-c', str(source / 'menu.c'),
                        '-o', str(obj)], check=True)
        subprocess.run([module.tool('arm-none-eabi-ld'), '-T', str(layout),
                        '--gc-sections', '--no-undefined', str(obj), '-o', str(elf)],
                       check=True, stderr=subprocess.DEVNULL)
        packed, report = module.from_elf(elf.read_bytes())
    if report['relocations'] or report['entry_offset'] != 0:
        raise ValueError('OG27 must be position-independent with a zero entry offset')
    return packed, report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', type=Path, help='OG27 source directory containing menu.c')
    parser.add_argument('--output', type=Path, required=True, help='output Z62APP.BIN path')
    parser.add_argument('--force', action='store_true', help='replace an existing module')
    args = parser.parse_args()
    if args.output.exists() and not args.force:
        raise ValueError('Output already exists; use --force to replace it')
    packed, report = build(args.source)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_bytes(packed)
    manifest = dict(source=str(args.source), sha256=hashlib.sha256(packed).hexdigest(),
                    file_bytes=len(packed), **report)
    args.output.with_suffix(args.output.suffix + '.json').write_text(
        json.dumps(manifest, indent=2) + '\n')
    print(json.dumps({k: manifest[k] for k in
                      ('sha256', 'file_bytes', 'image_bytes', 'bss_bytes',
                       'entry_offset', 'relocations')}, indent=2))


if __name__ == '__main__':
    main()
