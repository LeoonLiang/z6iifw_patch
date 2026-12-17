#!/usr/bin/env python3
"""Exercise the RAW video class-pool allocator helpers in Unicorn."""
import argparse
import struct
import sys
from pathlib import Path

from unicorn import UC_ARCH_ARM, UC_HOOK_CODE, UC_MODE_THUMB, Uc
from unicorn.arm_const import (UC_ARM_REG_CPSR, UC_ARM_REG_LR, UC_ARM_REG_PC,
                               UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2,
                               UC_ARM_REG_R3, UC_ARM_REG_SP)

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
from qemu_module_image import convert  # noqa: E402

MODULE_BASE = 0xd1000000
CLASS_TABLE_BASE = 0xc1d6b6ac
CLASS_STRIDE = 0x2f70
CLASS_TABLE_SIZE = 0x130000
HEAP_BASE = 0xc3000000
HEAP_SIZE = 0x01000000
STACK_TOP = HEAP_BASE + HEAP_SIZE - 0x1000
SENTINEL = 0x10298f00

STUB_QUERY = 0x10299f75 & ~1
STUB_ALLOC = 0x10299e4b & ~1
STUB_FREE = 0x10299ec1 & ~1
STUB_POOL_FREE = 0x1034c2b7 & ~1
STUB_POOL_LARGEST = 0x1034c2d9 & ~1
STUB_POOL_ALLOC = 0x1034c1f1 & ~1
STUB_POOL_RELEASE = 0x1034c23f & ~1

SYMBOLS = ('rv_class_try_allocate', 'rv_allocate_slot', 'rv_free_slot_buffer',
           'rv_alloc_log', 'rv_alloc_count', 'rv_frame_bytes', 'rv_preview_slots',
           'rv_class_tokens')


class Harness:
    def __init__(self, module_path):
        manifest = Path(str(module_path) + '.json')
        import json
        symbols = json.loads(manifest.read_text())['symbols']
        self.sym = {name: MODULE_BASE + symbols[name] for name in SYMBOLS}
        data = Path(module_path).read_bytes()
        image, _ = convert(data, MODULE_BASE)
        self.uc = Uc(UC_ARCH_ARM, UC_MODE_THUMB)
        self.uc.mem_map((MODULE_BASE - 0x1000), 0x100000)
        self.uc.mem_write(MODULE_BASE, image)
        self.uc.mem_map(CLASS_TABLE_BASE & ~0xfff, CLASS_TABLE_SIZE)
        self.uc.mem_map(HEAP_BASE, HEAP_SIZE)
        for address in (SENTINEL, STUB_QUERY, STUB_ALLOC, STUB_FREE, STUB_POOL_FREE,
                        STUB_POOL_LARGEST, STUB_POOL_ALLOC, STUB_POOL_RELEASE):
            page = address & ~0xfff
            try:
                self.uc.mem_map(page, 0x1000)
            except Exception:
                pass
        self.classes = {}
        self.class_queries = []
        self.class_allocs = []
        self.class_frees = []
        self.pool_calls = []
        self.heap_next = HEAP_BASE + 0x100000
        self.handle_next = HEAP_BASE + 0x800000
        self.pool_alloc_next = HEAP_BASE + 0x400000
        self.generic_free = {}
        self.uc.hook_add(UC_HOOK_CODE, self._hook)
        for index in range(64):
            table = CLASS_TABLE_BASE + index * CLASS_STRIDE
            self.write32(table + 0x2f6c, 1)

    def write32(self, address, value):
        self.uc.mem_write(address, struct.pack('<I', value & 0xffffffff))

    def read32(self, address):
        return struct.unpack('<I', self.uc.mem_read(address, 4))[0]

    def add_class(self, cls, base, size, block, enabled=True, mode=1, available=8):
        table = CLASS_TABLE_BASE + cls * CLASS_STRIDE
        self.write32(table, base)
        self.write32(table + 4, size)
        self.write32(table + 8, block)
        self.uc.mem_write(table + 0x0d, bytes([mode]))
        self.write32(table + 0x2f6c, 0 if enabled else 1)
        self.classes[cls] = dict(base=base, size=size, block=block, available=available,
                                 mode=mode, enabled=enabled)

    def register_handle(self, cls, raw, allocated):
        h = self.handle_next
        q = h + 0x20
        self.handle_next += 0x40
        self.write32(h + 4, q)
        self.write32(q, raw)
        self.write32(q + 4, allocated)
        self.write32(q + 8, h)
        return h, q

    def _hook(self, uc, address, size, user_data):
        address &= ~1
        if address == SENTINEL:
            uc.emu_stop()
            return
        if address == STUB_QUERY:
            cls, size = uc.reg_read(UC_ARM_REG_R0), uc.reg_read(UC_ARM_REG_R1)
            self.class_queries.append((cls, size))
            info = self.classes.get(cls)
            uc.reg_write(UC_ARM_REG_R0, info['available'] if info and info['enabled'] else 0)
            uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
            return
        if address == STUB_ALLOC:
            token, cls, size = (uc.reg_read(UC_ARM_REG_R0), uc.reg_read(UC_ARM_REG_R1),
                                uc.reg_read(UC_ARM_REG_R2))
            self.class_allocs.append((token, cls, size))
            behavior = self.alloc_behavior(cls)
            if behavior is None:
                result = 0
            else:
                raw, allocated, good_metadata = behavior
                h, q = self.register_handle(cls, raw, allocated)
                if not good_metadata:
                    self.write32(q + 8, 0)
                else:
                    self.write32(h, token)
                result = h
            uc.reg_write(UC_ARM_REG_R0, result)
            uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
            return
        if address == STUB_FREE:
            handle, cls = uc.reg_read(UC_ARM_REG_R0), uc.reg_read(UC_ARM_REG_R1)
            self.class_frees.append((handle, cls))
            uc.reg_write(UC_ARM_REG_R0, 0)
            uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
            return
        if address == STUB_POOL_FREE:
            self.pool_calls.append(('free', uc.reg_read(UC_ARM_REG_R0)))
            uc.reg_write(UC_ARM_REG_R0, 0x400000)
            uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
            return
        if address == STUB_POOL_LARGEST:
            self.pool_calls.append(('largest', uc.reg_read(UC_ARM_REG_R0)))
            uc.reg_write(UC_ARM_REG_R0, 0x200000)
            uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
            return
        if address == STUB_POOL_ALLOC:
            size, pool = uc.reg_read(UC_ARM_REG_R0), uc.reg_read(UC_ARM_REG_R1)
            self.pool_calls.append(('alloc', pool, size))
            pointer = self.pool_alloc_next
            self.pool_alloc_next += (size + 0xfff) & ~0xfff
            self.generic_free[pointer] = True
            uc.reg_write(UC_ARM_REG_R0, pointer)
            uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
            return
        if address == STUB_POOL_RELEASE:
            pointer = uc.reg_read(UC_ARM_REG_R0)
            self.pool_calls.append(('release', pointer))
            uc.reg_write(UC_ARM_REG_R0, 0)
            uc.reg_write(UC_ARM_REG_PC, uc.reg_read(UC_ARM_REG_LR))
            return
        if MODULE_BASE <= address < MODULE_BASE + 0x100000:
            return
        raise RuntimeError(f'unexpected external call at {address:#x}')

    def alloc_behavior(self, cls):
        if cls not in self.classes or not self.classes[cls]['enabled']:
            return None
        info = self.classes[cls]
        if 'raw' in info:
            if isinstance(info['raw'], tuple):
                return info['raw']
            return info['raw'], info['allocated'], info.get('good_metadata', True)
        raw = info['base'] + 0x1000
        allocated = max(info['block'], 0x20000)
        return raw, allocated, True

    def call(self, name, args, timeout=5_000_000):
        address = self.sym[name]
        uc = self.uc
        sp = (STACK_TOP - 0x1000) & ~7
        for index, value in enumerate(args[4:]):
            self.write32(sp + index * 4, value)
        uc.reg_write(UC_ARM_REG_SP, sp)
        uc.reg_write(UC_ARM_REG_LR, SENTINEL | 1)
        for index, value in enumerate(args[:4]):
            uc.reg_write((UC_ARM_REG_R0, UC_ARM_REG_R1, UC_ARM_REG_R2, UC_ARM_REG_R3)[index],
                         value & 0xffffffff)
        uc.emu_start(address | 1, 0, timeout=timeout)
        return uc.reg_read(UC_ARM_REG_R0)

    def alloc_args(self, stage=2, bytes_=1087, align=64, need=1024, token=0):
        buffer = STACK_TOP - 0x800
        allocation = buffer
        class_id = buffer + 4
        handle = buffer + 8
        for address in (allocation, class_id, handle):
            self.write32(address, 0)
        args = [stage, bytes_, align, need, token, allocation, class_id, handle]
        return args, allocation, class_id, handle

    def reset_log(self):
        self.write32(self.sym['rv_alloc_count'], 0)

    def log_entries(self):
        count = self.read32(self.sym['rv_alloc_count'])
        log = self.sym['rv_alloc_log']
        return [struct.unpack('<4I', self.uc.mem_read(log + 16 * i, 16)) for i in range(count)]


def check(condition, message):
    if not condition:
        raise AssertionError(message)


def run_tests(module_path):
    h = Harness(module_path)
    base = HEAP_BASE + 0x200000

    # Preferred class 15 succeeds; metadata and allocation log are correct.
    h.add_class(15, base, 0x1000000, 0x100000, available=7)
    h.reset_log()
    args, allocation, class_id, handle = h.alloc_args(bytes_=1087, token=3)
    result = h.call('rv_class_try_allocate', args)
    check(result == 1, f'class allocation failed: {result}')
    raw = h.read32(allocation)
    cls = h.read32(class_id)
    hd = h.read32(handle)
    check(raw == base + 0x1000, f'raw mismatch {raw:#x}')
    check(cls == 15, f'class mismatch {cls}')
    check(hd != 0, 'handle missing')
    check(h.read32(hd) == h.sym['rv_class_tokens'] + 3 * 4, 'token pointer not stored')
    entries = h.log_entries()
    check(len(entries) == 1, 'allocation log count mismatch')
    tag, requested, available, block = entries[0]
    check(tag == (2 | ((0x80 | 15) << 8)), f'tag mismatch {tag:#x}')
    check((requested, available, block) == (1087, 7, 0x100000), 'log payload mismatch')

    # Bad metadata (back-pointer mismatch) releases the lease and rejects.
    h.add_class(44, base + 0x1000000, 0x1000000, 0x100000, available=4)
    h.classes[15]['available'] = 0
    h.classes[44]['raw'] = (base + 0x1000000 + 0x1000, 0x20000, False)
    h.class_frees.clear()
    h.reset_log()
    args, allocation, class_id, handle = h.alloc_args()
    result = h.call('rv_class_try_allocate', args)
    check(result == 0, 'bad metadata accepted')
    check(h.read32(allocation) == 0, 'allocation written on failure')
    check(any(cls == 44 for _, cls in h.class_frees), 'bad metadata lease not released')
    check(not h.log_entries(), 'failed class attempt logged')

    # Too-small allocated block is rejected and released.
    h.classes[44]['raw'] = (base + 0x1000000 + 0x1000, 1024, True)
    h.class_frees.clear()
    args, allocation, class_id, handle = h.alloc_args(bytes_=1087)
    result = h.call('rv_class_try_allocate', args)
    check(result == 0, 'undersized allocation accepted')
    check(any(cls == 44 for _, cls in h.class_frees), 'undersized lease not released')

    # Overlap with a preview slot is rejected.
    raw = base + 0x1000000 + 0x1000
    h.classes[44]['raw'] = (raw, 0x20000, True)
    h.write32(h.sym['rv_frame_bytes'], 1024)
    h.write32(h.sym['rv_preview_slots'], raw + 512)
    h.class_frees.clear()
    args, allocation, class_id, handle = h.alloc_args()
    result = h.call('rv_class_try_allocate', args)
    check(result == 0, 'preview-overlapping allocation accepted')
    check(any(cls == 44 for _, cls in h.class_frees), 'overlapping lease not released')
    h.write32(h.sym['rv_preview_slots'], 0)

    # Preferred order: class 15 is chosen before class 44 when both work.
    h.classes[15]['available'] = 5
    h.classes[15]['raw'] = (base + 0x1000, 0x20000, True)
    h.classes[44]['raw'] = (raw, 0x20000, True)
    h.class_queries.clear()
    h.reset_log()
    args, allocation, class_id, handle = h.alloc_args()
    result = h.call('rv_class_try_allocate', args)
    check(result == 1 and h.read32(class_id) == 15, 'preferred order not used')
    check(h.class_queries and h.class_queries[0][0] == 15, 'unexpected query order')

    # Disabled class (non-zero invalid flag) is skipped without querying.
    h.add_class(15, base, 0x1000000, 0x100000, enabled=False, available=9)
    h.class_queries.clear()
    h.classes[44]['available'] = 3
    args, allocation, class_id, handle = h.alloc_args()
    result = h.call('rv_class_try_allocate', args)
    check(result == 1 and h.read32(class_id) == 44, 'disabled class used')
    check(all(cls != 15 for cls, _ in h.class_queries), 'disabled class queried')

    # Fallback to generic pool when all classes are unavailable.
    h.classes[15]['enabled'] = False
    h.classes[44]['enabled'] = False
    h.reset_log()
    calls_before = len(h.pool_calls)
    buffer = STACK_TOP - 0x800
    allocation, class_id, handle = buffer, buffer + 4, buffer + 8
    for address in (allocation, class_id, handle):
        h.write32(address, 0)
    args = [2, 1087, 64, 1024, 1, 0, 0, allocation, class_id, handle]
    h.call('rv_allocate_slot', args)
    check(h.read32(allocation) != 0, 'generic fallback did not allocate')
    check(h.read32(class_id) == 0 and h.read32(handle) == 0, 'fallback set class state')
    entries = h.log_entries()
    check(len(entries) == 1 and entries[0][0] == 2, 'generic log missing')
    check(any(call[0] == 'alloc' for call in h.pool_calls[calls_before:]), 'generic alloc not called')

    # free_slot_buffer dispatches class leases and generic allocations correctly.
    h.class_frees.clear()
    h.class_allocs.clear()
    h.add_class(15, base, 0x1000000, 0x100000, available=5)
    raw = base + 0x1000
    lease, _ = h.register_handle(15, raw, 0x20000)
    h.write32(allocation, raw)
    h.write32(class_id, 15)
    h.write32(handle, lease)
    h.pool_calls.clear()
    h.call('rv_free_slot_buffer', [allocation, class_id, handle])
    check(h.class_frees == [(lease, 15)], 'class fallback free not dispatched')
    check(h.read32(allocation) == 0 and h.read32(class_id) == 0 and h.read32(handle) == 0,
          'class slots not cleared')
    check(not any(call[0] == 'release' for call in h.pool_calls), 'generic free called for class lease')

    generic = HEAP_BASE + 0x300000
    h.write32(allocation, generic)
    h.write32(class_id, 0)
    h.write32(handle, 0)
    h.pool_calls.clear()
    h.call('rv_free_slot_buffer', [allocation, class_id, handle])
    check(('release', generic) in h.pool_calls, 'generic free not called')
    check(h.read32(allocation) == 0, 'generic allocation not cleared')

    print(f'class-pool Unicorn tests passed ({Path(module_path).name})')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('module', type=Path)
    args = parser.parse_args()
    run_tests(args.module)


if __name__ == '__main__':
    main()
