#!/usr/bin/env python3
"""Build a relocatable native Thumb module for the Z6II SD host."""
import argparse
import binascii
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
TARGET = 0x01700062
HEADER = 64
MAX_FILE = 1 << 20
MAX_MEMORY = 4 << 20


def tool(name):
    value = os.environ.get(name.upper())
    found = shutil.which(value or name)
    if found:
        return found
    candidate = Path('/opt/homebrew/opt/llvm/bin') / name
    if candidate.exists():
        return str(candidate)
    raise RuntimeError(f'Missing build tool: {name}')


def seal(data):
    data = bytearray(data)
    data[32:36] = bytes(4)
    struct.pack_into('<I', data, 32, binascii.crc32(data))
    return bytes(data)


def from_elf(data):
    if data[:7] != b'\x7fELF\x01\x01\x01' or struct.unpack_from('<H', data, 18)[0] != 40:
        raise ValueError('Expected little-endian ELF32 ARM')
    entry, _, shoff = struct.unpack_from('<III', data, 24)
    shsize, count = struct.unpack_from('<HH', data, 46)
    if shsize != 40:
        raise ValueError('Unexpected section format')
    sections = [struct.unpack_from('<10I', data, shoff + i * 40) for i in range(count)]
    symbols = {}
    for section in sections:
        if section[1] != 2:
            continue
        strings = sections[section[6]]
        names = data[strings[4]:strings[4] + strings[5]]
        for off in range(section[4], section[4] + section[5], 16):
            name, value, _, _, _, index = struct.unpack_from('<IIIBBH', data, off)
            label = names[name:].split(b'\0', 1)[0].decode()
            if index == 0 and label:
                raise ValueError('Undefined module symbol: ' + label)
            symbols[label] = value
    image_size, memory_size = symbols['__image_end'], symbols['__memory_end']
    if not 0 < image_size <= memory_size or not entry & 1 or entry & ~1 >= image_size:
        raise ValueError('Invalid module image or Thumb entry')
    if memory_size > MAX_MEMORY:
        raise ValueError('Module image and BSS exceed 4 MiB')
    image = bytearray(image_size)
    for _, kind, flags, addr, off, size, *_ in sections:
        if flags & 2 and kind != 8 and size:
            if addr + size > image_size:
                raise ValueError('Allocated section outside image')
            image[addr:addr + size] = data[off:off + size]
    relocations = []
    relative = {0, 3, 10, 25, 26, 28, 29, 30, 42, 45, 46, 49, 50, 51}
    for section in sections:
        if section[1] != 9 or not sections[section[7]][2] & 2:
            continue
        for off in range(section[4], section[4] + section[5], 8):
            address, info = struct.unpack_from('<II', data, off)
            kind = info & 255
            if kind == 2:
                if address % 4 or address + 4 > image_size:
                    raise ValueError('Unaligned or out-of-bounds pointer relocation')
                value, = struct.unpack_from('<I', image, address)
                if value >= memory_size:
                    raise ValueError('Absolute pointer outside module')
                relocations.append(address)
            elif kind not in relative:
                raise ValueError(f'Unsupported ARM relocation {kind} at {address:#x}')
    relocations.sort()
    if len(set(relocations)) != len(relocations):
        raise ValueError('Duplicate relocation')
    file_size = HEADER + image_size + 4 * len(relocations)
    if file_size > MAX_FILE:
        raise ValueError('Module exceeds 1 MiB')
    header = struct.pack('<4s15I', b'Z62M', 1, TARGET, file_size, image_size,
                         memory_size - image_size, entry & ~1, len(relocations), 0, *([0] * 7))
    packed = seal(header + image + b''.join(struct.pack('<I', off) for off in relocations))
    return packed, dict(image_bytes=image_size, bss_bytes=memory_size - image_size,
                        entry_offset=entry & ~1, relocations=relocations,
                        symbols={k: v for k, v in symbols.items() if k and not k.startswith('$')})


def build(source, defines=(), *, slave=False):
    with tempfile.TemporaryDirectory(prefix='z62-native-module-') as folder:
        obj, elf = Path(folder) / 'module.o', Path(folder) / 'module.elf'
        cpu = 'cortex-a7' if slave else 'cortex-a9'
        command = [tool('clang'), '--target=arm-none-eabi', '-mcpu='+cpu, '-mthumb',
                   '-mfloat-abi=soft', '-Os', '-fPIC', '-fvisibility=hidden',
                   '-ffreestanding', '-fno-builtin', '-fno-unwind-tables',
                   '-fno-asynchronous-unwind-tables', '-fno-stack-protector',
                   '-Wall', '-Wextra', '-Werror', '-I', str(ROOT / 'sdk')]
        command.extend('-D' + define for define in defines)
        command.extend(['-c', str(source), '-o', str(obj)])
        subprocess.run(command, check=True)
        subprocess.run([tool('arm-none-eabi-ld'), '-T', str(ROOT / 'sdk/module.ld'),
                        '--emit-relocs', '--no-undefined', str(obj), '-o', str(elf)], check=True)
        packed, report = from_elf(elf.read_bytes())
        if slave:
            packed = seal(b'Z62S' + packed[4:])
            report['engine'] = 'slave'
        return packed, report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', type=Path)
    parser.add_argument('--output', required=True, type=Path)
    parser.add_argument('--force', action='store_true')
    parser.add_argument('--slave', action='store_true', help='Build Z62S for the second EXPEED 6')
    args = parser.parse_args()
    if args.output.exists() and not args.force:
        raise ValueError('Output already exists; use --force to replace it')
    module, report = build(args.source, slave=args.slave)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_bytes(module)
    print(json.dumps(report, indent=2))


if __name__ == '__main__':
    main()
