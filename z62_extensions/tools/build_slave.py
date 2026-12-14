#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 JKWTCN (z7ii-extensions)
"""Build the optional Z6II C1.70 second-engine host member."""
import argparse
import binascii
import json
from pathlib import Path
import struct
import subprocess
import tempfile

if __package__:
    from .build_host import BASE, ROOT, sha, tool
else:
    from build_host import BASE, ROOT, sha, tool

STOCK_SHA = '3fd8c2cbdf57fadb03f6d69b596b58a8703efdd61ae82572d5afeea0241a9ed5'
APPEND = 0x1088c4c0
HOOK = 0x100b5d2a
STATE = 0xc1017de0


def branch(site, target):
    delta = target - site - 4
    if delta & 1 or not 0 <= delta < (1 << 24):
        raise ValueError('Expected forward Thumb branch within 16 MiB')
    j1 = 1 ^ ((delta >> 23) & 1)
    j2 = 1 ^ ((delta >> 22) & 1)
    return struct.pack('<HH', 0xf000 | ((delta >> 12) & 1023),
                       0x9000 | j1 << 13 | j2 << 11 | ((delta >> 1) & 2047))


def build_slave(stock):
    if sha(stock) != STOCK_SHA or binascii.crc_hqx(stock, 0) or len(stock)-2 != APPEND-BASE:
        raise ValueError('Expected original Z6II C1.70 SLA member including CRC')
    if stock[HOOK-BASE:HOOK-BASE+4] != bytes.fromhex('2de9ff41'):
        raise ValueError('Unexpected service prologue')
    src, dest, size = struct.unpack_from('<III', stock, 0x14000)
    if struct.unpack_from('<III', stock, 0xc018) != (src, dest, size):
        raise ValueError('Inconsistent startup tables')
    limit = struct.unpack_from('<I', stock, 0x14010)[0]
    bss = struct.unpack_from('<I', stock, 0x14094)[0]
    end = STATE + 12 - dest
    if not (size <= STATE-dest and dest+end <= bss and src+end <= limit
            and not any(stock[src-BASE+size:src-BASE+end])):
        raise ValueError('No room for slave state')
    with tempfile.TemporaryDirectory(prefix='z62-sla-') as folder:
        work = Path(folder)
        objects = []
        for unit in ('slave_entry.S', 'slave_startup.c', 'slave_loader.c'):
            obj = work / (unit + '.o')
            subprocess.run([tool('clang'), '--target=arm-none-eabi', '-mcpu=cortex-a7', '-mthumb',
                            '-mfloat-abi=soft', '-Os', '-ffreestanding', '-fno-builtin',
                            '-fno-unwind-tables', '-fno-asynchronous-unwind-tables',
                            '-fno-stack-protector', '-Wall', '-Wextra', '-Werror', '-I', ROOT/'sdk',
                            '-c', ROOT/'host'/unit, '-o', obj], check=True)
            objects.append(obj)
        script = work/'slave.ld'
        script.write_text('''ENTRY(z62_slave_request_hook)
SECTIONS {
    .extension : { *(.text.entry) *(.text .text.*) *(.rodata .rodata.*) }
    .data : { *(.data .data.*) *(.bss .bss.* COMMON) }
    /DISCARD/ : { *(.ARM.exidx*) *(.ARM.extab*) *(.comment*) }
    ASSERT(SIZEOF(.data) == 0, "unexpected writable slave data")
}
''')
        elf, binary = work/'slave.elf', work/'slave.bin'
        subprocess.run([tool('arm-none-eabi-ld'), '-T', script, f'--section-start=.extension={APPEND:#x}',
                        '--no-undefined', *objects, '-o', elf], check=True)
        subprocess.run([tool('llvm-objcopy', True), '-O', 'binary', '--only-section=.extension', elf, binary], check=True)
        code = binary.read_bytes()
        if not 0 < len(code) <= 8192 or struct.unpack_from('<I', elf.read_bytes(), 24)[0] != APPEND+1:
            raise ValueError('Unexpected slave host layout')
    data = bytearray(stock[:-2])
    data[HOOK-BASE:HOOK-BASE+4] = branch(HOOK, APPEND)
    for offset in (0xc018, 0x14000):
        struct.pack_into('<I', data, offset+8, end)
    struct.pack_into('<I', data, src-BASE+STATE-dest, 0x5a363241)
    data.extend(code)
    data.extend(binascii.crc_hqx(data, 0).to_bytes(2, 'big'))
    return bytes(data), dict(stock_sha256=STOCK_SHA, slave_sha256=sha(data), host_bytes=len(code),
                            append=hex(APPEND), hook=hex(HOOK), state=hex(STATE), camera_verified=False)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--stock-slave', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    data, report = build_slave(args.stock_slave.read_bytes())
    args.output.parent.mkdir(parents=True, exist_ok=True)
    with args.output.open('xb') as output:
        output.write(data)
    print(json.dumps(report, indent=2))
