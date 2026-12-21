#!/usr/bin/env python3
"""Compare Z62 v13 frame payloads with an optional RST1 capture trace."""

import argparse
from collections import Counter, defaultdict
import hashlib
import json
import mmap
from pathlib import Path
from statistics import median
import struct

from zrv_to_dng import PAGE_BYTES, Z62_TARGET, ZRV_MAGIC, stream_frames


WORD_MASK = 0xffffffff
ROW = struct.Struct('<16I')
TRACE_CAPACITY = 512
FRONTEND = struct.Struct('<32I')
PIPELINE = struct.Struct('<16I')
SLOT4_ORDINAL = struct.Struct('<I')
QUEUE_TRACE = struct.Struct('<2I')
SLOT_EXTRA = struct.Struct('<7I')
HASH_DIAG = struct.Struct('<8I')
BENCH_HEADER = struct.Struct('<16I')
BENCH_RECORDS = struct.Struct('<32I')
BENCH_MAGIC = 0x4e454257
PIPELINE_OFFSET = ROW.size + FRONTEND.size
TRACE_V5_BYTES = PIPELINE_OFFSET + PIPELINE.size
TRACE_V6_BYTES = TRACE_V5_BYTES + SLOT4_ORDINAL.size
TRACE_V8_BYTES = TRACE_V6_BYTES + QUEUE_TRACE.size
TRACE_V10_BYTES = TRACE_V6_BYTES + SLOT_EXTRA.size
TRACE_V12_BYTES = TRACE_V8_BYTES + SLOT_EXTRA.size
TRACE_V14_BYTES = TRACE_V10_BYTES + HASH_DIAG.size
TRACE_V16_BYTES = TRACE_V12_BYTES + HASH_DIAG.size
DMA_DIAG = struct.Struct('<4I')
TRACE_V18_BYTES = TRACE_V16_BYTES + DMA_DIAG.size
TRACE_V18_NOQUEUE_BYTES = TRACE_V14_BYTES + DMA_DIAG.size
DMA_HW = struct.Struct('<6I')
TRACE_V22_BYTES = TRACE_V18_BYTES + DMA_HW.size
TRACE_V22_NOQUEUE_BYTES = TRACE_V18_NOQUEUE_BYTES + DMA_HW.size
TRACE_MAX_BYTES = TRACE_V22_BYTES
TRACE_DMA, TRACE_SUBMIT, TRACE_CALLBACK, TRACE_WRITE, TRACE_BLOCKED = (1, 2, 4, 8, 16)
SLOT_STATES = ('free', 'capturing', 'encoding', 'ready', 'writing')
ALLOC_RECORD = struct.Struct('<4I')
ALLOC_STAGES = ('', 'page', 'slot1_input', 'slot1_output', 'slot2_input', 'slot2_output',
                'slot3_input', 'slot3_output', 'trace', 'slot4_input', 'slot4_output',
                'slot5_input', 'slot5_output', 'slot6_input', 'slot6_output',
                'slot7_input', 'slot7_output', 'slot8_input', 'slot8_output',
                'slot9_input', 'slot9_output', 'slot10_input', 'slot10_output', 'arena')
ALLOC_RESULTS = ('allocated', 'allocator_failed', 'insufficient_headroom')


def read_allocations(data, offset):
    count, = struct.unpack_from('<I', data, offset)
    offset += 4
    if count > 10 or offset + count * ALLOC_RECORD.size > len(data):
        raise ValueError('Invalid allocation log length')
    allocations = []
    for index in range(count):
        tag, requested, available, largest = ALLOC_RECORD.unpack_from(data, offset + index * ALLOC_RECORD.size)
        stage, pool_raw, result = tag & 0xff, (tag >> 8) & 0xff, tag >> 16
        if not 0 < stage < len(ALLOC_STAGES) or result >= len(ALLOC_RESULTS):
            raise ValueError('Invalid allocation log entry')
        if pool_raw & 0x80:
            pool = pool_raw & 0x7f
            if pool >= 64:
                raise ValueError('Invalid allocation log class pool')
            backend = 'class'
        elif pool_raw <= 1:
            pool = pool_raw
            backend = 'generic'
        else:
            raise ValueError('Invalid allocation log entry')
        allocations.append(dict(stage=ALLOC_STAGES[stage], pool=pool, backend=backend,
                                result=ALLOC_RESULTS[result],
                                requested_bytes=requested, free_bytes=available, largest_block=largest))
    return allocations


def read_start_diag(path):
    with path.open('rb') as source:
        data = source.read(229)
    if len(data) < ROW.size:
        raise ValueError('Truncated RVS header')
    magic, version, reason, failure, *details = ROW.unpack_from(data)
    if magic != 0x31535652 or (version, len(data)) not in ((1, ROW.size), (2, 228)):
        raise ValueError('Unsupported RVS layout')
    report = dict(version=version, reason=f'0x{reason:04x}', startup_allocation_failure=failure,
                  active_slots=details[8], input_frame_bytes=details[9], output_capacity=details[10])
    if version == 2:
        report['allocations'] = read_allocations(data, ROW.size)
    return report


def frontend_snapshot(words):
    irq0, irq1, mask0, mask1, state, index, address, tail, index_after = words
    return dict(irq=[irq0, irq1], mask=[mask0, mask1], masked_irq=[irq0 & mask0, irq1 & mask1],
                state=state, index=index & 0xff, index_stable=index == index_after,
                address=address, tail=tail)


def read_trace(path):
    with path.open('rb') as source:
        data = source.read((TRACE_CAPACITY + 1) * TRACE_MAX_BYTES + BENCH_HEADER.size + BENCH_RECORDS.size + 1)
    if len(data) < ROW.size:
        raise ValueError('Truncated RST header')
    header = ROW.unpack_from(data)
    magic, version, row_bytes, count, overflow, hz, origin, first, written = header[:9]
    if magic != 0x31545352 or (version, row_bytes) not in (
            (1, ROW.size), (2, ROW.size + FRONTEND.size),
            (3, TRACE_V5_BYTES), (4, TRACE_V5_BYTES), (5, TRACE_V5_BYTES),
            (6, TRACE_V6_BYTES), (7, TRACE_V6_BYTES), (8, TRACE_V8_BYTES),
            (9, TRACE_V8_BYTES), (10, TRACE_V10_BYTES), (11, TRACE_V10_BYTES),
            (12, TRACE_V12_BYTES), (13, TRACE_V12_BYTES),
            (14, TRACE_V14_BYTES), (15, TRACE_V14_BYTES),
            (16, TRACE_V16_BYTES), (17, TRACE_V16_BYTES),
            (18, TRACE_V18_NOQUEUE_BYTES), (19, TRACE_V18_NOQUEUE_BYTES),
            (20, TRACE_V18_BYTES), (21, TRACE_V18_BYTES),
            (22, TRACE_V22_NOQUEUE_BYTES), (23, TRACE_V22_NOQUEUE_BYTES),
            (24, TRACE_V22_BYTES), (25, TRACE_V22_BYTES)):
        raise ValueError('Unsupported RST layout')
    trace_bytes = (count + 1) * row_bytes
    if (count > TRACE_CAPACITY or len(data) < trace_bytes
            or hz != 48000000 or header[12] >= 1000 or header[13] > 1):
        raise ValueError('Invalid RST header or length')
    bench = None
    trailer_offset = trace_bytes
    if len(data) != trace_bytes:
        if len(data) != trailer_offset + BENCH_HEADER.size + BENCH_RECORDS.size:
            raise ValueError('Invalid RST trailer length')
        bench_header = BENCH_HEADER.unpack_from(data, trailer_offset)
        if (bench_header[0] != BENCH_MAGIC or bench_header[1:4] != (1, 16, 2)
                or bench_header[4] != header[13] or bench_header[5] != header[12]
                or bench_header[6] != 32 << 20 or bench_header[7] != 2 << 20
                or bench_header[8] != 256 << 10 or bench_header[15] != (BENCH_MAGIC ^ 0xffffffff)):
            raise ValueError('Invalid write benchmark header')
        records = BENCH_RECORDS.unpack_from(data, trailer_offset + BENCH_HEADER.size)
        cases = []
        for index, offset in enumerate(range(0, len(records), 16)):
            row = records[offset:offset + 16]
            if row[0] != index or row[1] not in (256 << 10, 2 << 20) or row[3] != 32 << 20:
                raise ValueError('Invalid write benchmark case')
            cases.append(dict(index=row[0], chunk_bytes=row[1], cache_clean_chunk_bytes=row[2],
                              target_bytes=row[3], data_ticks=row[4], open_ticks=row[5], close_ticks=row[6],
                              result=row[7], written_bytes=row[8], volume=chr(row[9]) if row[9] else None,
                              cache_clean_ticks=row[10], file_write_ticks=row[11],
                              write_calls=row[12], cache_clean_calls=row[13], filename_index=row[14],
                              completed_tick=row[15]))
        bench = dict(magic='WBEN', version=1, case_count=2, volume='AB'[bench_header[4]],
                     clip_index=bench_header[5], bytes_per_case=bench_header[6],
                     buffer_bytes=bench_header[7], cache_clean_chunk_bytes=bench_header[8],
                     start_tick=bench_header[9], first_end_tick=bench_header[10],
                     last_end_tick=bench_header[11], case_results=bench_header[12:14], cases=cases)
    slot_count = 10 if version >= 10 else 4 if version >= 6 else 3 if version >= 4 else 2
    if version >= 22 and row_bytes not in (TRACE_V22_NOQUEUE_BYTES, TRACE_V22_BYTES):
        raise ValueError('Invalid RST v22+ record size')
    if 18 <= version < 22 and row_bytes not in (TRACE_V18_NOQUEUE_BYTES, TRACE_V18_BYTES):
        raise ValueError('Invalid RST v18+ record size')
    if 14 <= version < 18 and row_bytes not in (TRACE_V14_BYTES, TRACE_V16_BYTES):
        raise ValueError('Invalid RST v14+ record size')
    if 10 <= version < 14 and row_bytes not in (TRACE_V10_BYTES, TRACE_V12_BYTES):
        raise ValueError('Invalid RST v10+ record size')
    if 8 <= version < 10 and row_bytes != TRACE_V8_BYTES:
        raise ValueError('Invalid RST v8+ record size')
    active_slots = slot_count
    if version >= 4:
        slots, failure = struct.unpack_from('<2I', data, ROW.size)
        active_slots = slots or slot_count
        if version >= 5 and not 2 <= slots <= slot_count:
            raise ValueError('Invalid active slot count')

    def elapsed_us(start, end):
        return round(((end - start) & WORD_MASK) * 1e6 / hz, 1)

    rows = {}
    previous = 0
    last = (header[15] - origin) & WORD_MASK
    for offset in range(row_bytes, trace_bytes, row_bytes):
        (frame, event_tick, code, status, before, after, start_tick, address, source_hash,
         copy_hash, end_tick, end_frame, end_address, result, event_valid, stable) = ROW.unpack_from(data, offset)
        relative = (frame - origin) & WORD_MASK
        if (not previous < relative <= last or event_valid > 1 or stable > 1
                or (event_valid and not status & 0x1000)):
            raise ValueError(f'Invalid RST record at notification {frame}')
        previous = relative
        ordinal = relative - first + 1 if first else None
        stages = 0
        if version >= 3:
            (stages, slot, submit, callback, callback_code, write_begin, write_end,
             write_result, dma_begin, encoded_bytes, states, slot0, slot1,
             card_ticks, clean_ticks, slot2) = PIPELINE.unpack_from(data, offset + PIPELINE_OFFSET)
            has_queue = version in (8, 9, 12, 13, 16, 17, 20, 21, 24, 25)
            if has_queue:
                queue_before, queue_after = QUEUE_TRACE.unpack_from(data, offset + TRACE_V6_BYTES)
                if queue_before > active_slots or queue_after > active_slots:
                    raise ValueError(f'Invalid RST queue depth at notification {frame}')
            else:
                queue_before = queue_after = None
            states_hi = 0
            slot_ordinals = (slot0, slot1, slot2)
            if version >= 6:
                slot_ordinals += SLOT4_ORDINAL.unpack_from(data, offset + TRACE_V5_BYTES)
            diag = None
            dma_diag = None
            dma_hw = None
            if version >= 10:
                extra_offset = TRACE_V8_BYTES if has_queue else TRACE_V6_BYTES
                states_hi, *extra_ordinals = SLOT_EXTRA.unpack_from(data, offset + extra_offset)
                slot_ordinals += tuple(extra_ordinals)
                if version >= 14:
                    diag = HASH_DIAG.unpack_from(data, offset + extra_offset + SLOT_EXTRA.size)
                if version >= 18:
                    dma_diag = DMA_DIAG.unpack_from(
                        data, offset + extra_offset + SLOT_EXTRA.size + HASH_DIAG.size)
                if version >= 22:
                    dma_hw = DMA_HW.unpack_from(
                        data, offset + extra_offset + SLOT_EXTRA.size + HASH_DIAG.size + DMA_DIAG.size)
            low_slots = min(slot_count, 8)
            slot_states = [(states >> (4 * i)) & 15 for i in range(low_slots)]
            slot_states += [(states_hi >> (4 * i)) & 15 for i in range(max(0, slot_count - 8))]
            state_bits_ok = (states >> (4 * active_slots) == 0) if active_slots < 8 else True
            hi_bits_ok = (states_hi == 0) if active_slots <= 8 and version >= 10 else (
                states_hi >> (4 * (active_slots - 8)) == 0 if active_slots > 8 else True)
            if (stages & ~31 or slot >= active_slots or not state_bits_ok or not hi_bits_ok
                    or len(slot_states) != slot_count
                    or max(slot_states) >= len(SLOT_STATES)
                    or bool(stages & TRACE_BLOCKED) != (result == 0x3309)
                    or (stages & TRACE_BLOCKED and stages != TRACE_BLOCKED)
                    or (stages & TRACE_CALLBACK and not stages & TRACE_SUBMIT)
                    or (stages & TRACE_WRITE and not stages & TRACE_CALLBACK)):
                raise ValueError(f'Invalid RST pipeline record at notification {frame}')
        dma_attempted = bool(stages & TRACE_DMA) if version >= 3 else result not in (0x3305, 0x3306, 0x3308)
        samples_available = dma_attempted and result in (0, 0x3307, 0x3106, 0x3107)
        rows[ordinal if ordinal is not None else relative] = row = {
            'notification': frame,
            'capture_result': result,
            'capture_source': address,
            'event_code': code if event_valid else None,
            'event_status': status if event_valid else None,
            'event_source_before': before if event_valid else None,
            'event_source_after': after if event_valid else None,
            'event_to_capture_us': elapsed_us(event_tick, start_tick)
            if event_valid and not stages & TRACE_BLOCKED else None,
            'capture_to_dma_return_us': elapsed_us(start_tick, end_tick)
            if dma_attempted else None,
            'notifications_during_capture': (end_frame - frame) & WORD_MASK if dma_attempted else None,
            'source_at_dma_return': end_address if dma_attempted else None,
            'source_sample': f'{source_hash:08x}' if samples_available else None,
            'copy_sample': f'{copy_hash:08x}' if samples_available else None,
            'source_edge_sample_unchanged': bool(stable) if samples_available else None,
        }
        if version >= 2:
            frontend = FRONTEND.unpack_from(data, offset + ROW.size)
            row.update(frontend_start=frontend_snapshot(frontend[:9]),
                                 frontend_end=frontend_snapshot(frontend[9:18]) if dma_attempted else None,
                                 frontend_slots=frontend[18:26], frontend_geometry=frontend[26:32])
        if version >= 14 and diag is not None and any(diag):
            row['hash_diag'] = dict(
                flags=diag[0],
                hash_mismatch=bool(diag[0] & 1),
                source_valid=bool(diag[0] & 2),
                source_unchanged=bool(diag[0] & 4),
                post_equals_start=bool(diag[0] & 8),
                post_equals_copy=bool(diag[0] & 16),
                sample_mismatch_mask=(diag[0] >> 5) & 7,
                accepted=bool(diag[0] & 256),
                post_source_hash=f'{diag[1]:08x}',
                source_samples=[f'{value:08x}' for value in diag[2:5]],
                copy_samples=[f'{value:08x}' for value in diag[5:8]],
            )
        if version >= 18 and dma_diag is not None:
            lock_ticks, callback_tick, queue_state, diag_flags = dma_diag
            row.update(
                dma_lock_us=elapsed_us(0, lock_ticks),
                dma_callback_us=elapsed_us(dma_begin, callback_tick)
                if dma_attempted and callback_tick else None,
                dma_wake_lag_us=elapsed_us(callback_tick, end_tick)
                if dma_attempted and callback_tick else None,
                dma_queue_state=queue_state,
                dma_diag_flags=diag_flags,
            )
        if version >= 22 and dma_hw is not None:
            post_tick, hw_before, change_tick, change_regs, done_tick, done_regs = dma_hw
            row.update(
                dma_post_us=elapsed_us(dma_begin, post_tick) if dma_attempted and post_tick else None,
                dma_hw_before=f'0x{hw_before:08x}' if hw_before else None,
                dma_hw_change_us=elapsed_us(dma_begin, change_tick)
                if dma_attempted and change_tick else None,
                dma_hw_change_regs=f'0x{change_regs:08x}' if change_regs else None,
                dma_hw_done_us=elapsed_us(dma_begin, done_tick)
                if dma_attempted and done_tick else None,
                dma_hw_done_regs=f'0x{done_regs:08x}' if done_regs else None,
                dma_post_to_hw_change_us=elapsed_us(post_tick, change_tick)
                if post_tick and change_tick else None,
                dma_hw_busy_us=elapsed_us(change_tick, done_tick)
                if change_tick and done_tick else None,
                dma_hw_done_to_callback_us=elapsed_us(done_tick, callback_tick)
                if done_tick and callback_tick else None,
            )
        if version >= 3:
            row.update(slot=slot, slot_states=[SLOT_STATES[state] for state in slot_states],
                       slot_notifications=[(origin + n) & WORD_MASK if state else None
                                           for n, state in zip(slot_ordinals, slot_states)],
                       blocked=bool(stages & TRACE_BLOCKED),
                       event_to_blocked_us=elapsed_us(event_tick, start_tick)
                       if event_valid and stages & TRACE_BLOCKED else None,
                       dma_call_us=elapsed_us(dma_begin, end_tick) if dma_attempted else None,
                       dma_return_to_nef_submit_us=elapsed_us(end_tick, submit) if stages & TRACE_SUBMIT else None,
                       nef_submit_to_callback_us=elapsed_us(submit, callback) if stages & TRACE_CALLBACK else None,
                       callback_code=callback_code if stages & TRACE_CALLBACK else None,
                       encoded_bytes=encoded_bytes if stages & TRACE_CALLBACK else None,
                       ready_to_write_us=elapsed_us(callback, write_begin) if stages & TRACE_WRITE else None,
                       write_us=elapsed_us(write_begin, write_end) if stages & TRACE_WRITE else None,
                       card_call_us=elapsed_us(0, card_ticks) if stages & TRACE_WRITE else None,
                       cache_clean_us=elapsed_us(0, clean_ticks) if stages & TRACE_WRITE else None,
                       write_result=write_result if stages & TRACE_WRITE else None,
                       write_queue_before=queue_before if version >= 8 and stages & TRACE_WRITE else None,
                       write_queue_after=queue_after if version >= 8 and stages & TRACE_WRITE else None)
    trace = dict(version=version, attempts=count, attempts_over_capacity=overflow, written_records=written,
                 submitted=header[9], dropped_notifications=header[10], clip_index=header[12],
                 volume='AB'[header[13]], capture_error=header[14])
    if bench is not None:
        trace['write_benchmark'] = bench
    if version >= 4:
        trace.update(active_slots=active_slots, startup_allocation_failure=failure)
    if version >= 5:
        trace['allocations'] = read_allocations(data, ROW.size + 8)
    if version >= 6 and struct.unpack_from('<I', data, 236)[0] == 0x314d4350:
        blocks, samples, partial, rejected, allocated = struct.unpack_from('<5I', data, 240)
        trace['audio'] = dict(native_blocks=blocks, pcm_sample_frames=samples,
                              partial_groups=partial, rejected_descriptors=rejected, buffer_allocated=bool(allocated))
    if len(data) >= 64 + 64 * 4:
        hook = struct.unpack_from('<13I', data, 64 + 51 * 4)
        if hook[0] == 0x31544852:
            trace['hook_task'] = dict(template_core=hook[1], template_priority=hook[2],
                                      applied_core=hook[3], applied_priority=hook[4])
            trace['dma_wide'] = dict(ok=hook[5], failed=hook[6])
            trace['dma_direct'] = dict(ok=hook[7], failed=hook[8],
                                       last_error=f'0x{hook[9]:04x}' if hook[9] else None)
            trace['raster_ctx'] = dict(pointer=f'0x{hook[10]:08x}', flag=hook[11], mask=hook[12])
    if version >= 8:
        sink_state, sink_bytes = struct.unpack_from('<2I', data, 260)
        if sink_state or sink_bytes:
            trace['movie_sink'] = dict(installed=bool(sink_state >> 31),
                                       opens=sink_state & 0x7fffffff,
                                       enabled=bool(sink_bytes >> 31),
                                       discarded_bytes=sink_bytes & 0x7fffffff)
        queue_write_samples = [row for row in rows.values() if row.get('write_us') is not None]
        buckets = {'lt_5ms': [], '5_20ms': [], '20_100ms': [], 'ge_100ms': []}
        for row in queue_write_samples:
            elapsed = row['write_us']
            key = 'lt_5ms' if elapsed < 5000 else '5_20ms' if elapsed < 20000 else '20_100ms' if elapsed < 100000 else 'ge_100ms'
            buckets[key].append(row)
        trace['write_queue_correlation'] = {
            key: dict(samples=len(group),
                      before_mean=round(sum(r['write_queue_before'] for r in group) / len(group), 2),
                      after_mean=round(sum(r['write_queue_after'] for r in group) / len(group), 2),
                      queue_growth_samples=sum(r['write_queue_after'] > r['write_queue_before'] for r in group))
            for key, group in buckets.items() if group
        }
    return trace, rows


def analyze(zrv, rst=None):
    stream = dict(records=0, missing_frames=0, timed_frames=0,
                  write_total_ms=0, write_max_ms=0, end_reason=None)
    with zrv.open('rb') as source:
        if source.seek(0, 2) < PAGE_BYTES:
            raise ValueError('Truncated ZRV header')
        with mmap.mmap(source.fileno(), 0, access=mmap.ACCESS_READ) as data:
            if ROW.unpack_from(data)[:4] != (ZRV_MAGIC, 13, Z62_TARGET, ROW.size):
                raise ValueError('Expected a Z62 v13 ZRV')
            frames = {ordinal: hashlib.sha256(payload).hexdigest()
                      for ordinal, payload, _ in stream_frames(data, stream)}
    trace, rows = read_trace(rst) if rst else (None, {})
    valid_matches = {ordinal: rows[ordinal] for ordinal in frames
                     if ordinal in rows and rows[ordinal]['capture_result'] == 0}
    if trace and stream['end_reason'] is not None:
        if trace['written_records'] != stream['records'] or any(
                ordinal in rows and rows[ordinal]['capture_result'] != 0 for ordinal in frames):
            raise ValueError('RST counters or failed captures disagree with the ZRV')
    runs = []
    repeated_pairs = []
    pair_samples = Counter()
    previous = None
    for ordinal, digest in frames.items():
        if previous is not None and ordinal == previous + 1 and digest == frames[previous]:
            runs[-1].append(ordinal)
            if trace:
                first, second = valid_matches.get(previous), valid_matches.get(ordinal)
                if first is None or second is None:
                    signature = 'trace_missing'
                else:
                    signature = ('source_same' if first['source_sample'] == second['source_sample'] else 'source_changed')
                    signature += '_copy_same' if first['copy_sample'] == second['copy_sample'] else '_copy_changed'
                pair_samples[signature] += 1
                repeated_pairs.append(dict(ordinals=[previous, ordinal], samples=signature))
        else:
            runs.append([ordinal])
        previous = ordinal
    occurrences = defaultdict(list)
    for ordinal, digest in frames.items():
        occurrences[digest].append(ordinal)
    repeat_intervals = Counter(b - a for group in occurrences.values() for a, b in zip(group, group[1:]))
    report = dict(stream=stream, valid_frames=len(frames), distinct_payloads=len(occurrences),
                  repeated_payload_intervals=dict(sorted(repeat_intervals.items())),
                  repeated_payload_groups=[group for group in occurrences.values() if len(group) > 1],
                  contiguous_run_lengths=dict(sorted(Counter(map(len, runs)).items())),
                  repeated_runs=[run for run in runs if len(run) > 1])
    if trace:
        report.update(trace=trace, matched_valid_frames=len(valid_matches),
                      unpaired_valid_frames=len(frames) - len(valid_matches),
                      repeated_pairs_by_sample=dict(pair_samples), repeated_pairs=repeated_pairs,
                      captures=[dict(zrv_ordinal=ordinal if 1 <= ordinal <= stream['records'] else None,
                                     payload_sha256=frames.get(ordinal), **row)
                                for ordinal, row in rows.items()])
    if trace and trace['version'] >= 2:
        source_slots = Counter()
        source_addresses = Counter()
        previous_slot_reads = 0
        for row in valid_matches.values():
            slots = row['frontend_slots'][:4]
            address = row['capture_source']
            source_addresses[f'0x{address:08x}'] += 1
            if address and slots.count(address) == 1:
                slot = slots.index(address)
                source_slots[slot] += 1
                before = row['frontend_start']
                if before['index_stable'] and before['index'] < 4 and slot == (before['index'] - 1) % 4:
                    previous_slot_reads += 1
        report['frontend'] = dict(source_addresses=dict(source_addresses),
                                  source_slots=dict(sorted(source_slots.items())),
                                  previous_slot_reads=previous_slot_reads,
                                  capture_results={f'0x{code:04x}': count for code, count in sorted(
                                      Counter(row['capture_result'] for row in rows.values()).items())})
    if trace and trace['version'] >= 3:
        metrics = ('event_to_capture_us', 'capture_to_dma_return_us', 'dma_call_us',
                   'dma_lock_us', 'dma_post_us', 'dma_post_to_hw_change_us',
                   'dma_hw_change_us', 'dma_hw_busy_us', 'dma_hw_done_us',
                   'dma_hw_done_to_callback_us', 'dma_callback_us', 'dma_wake_lag_us',
                   'dma_return_to_nef_submit_us', 'nef_submit_to_callback_us',
                   'ready_to_write_us', 'write_us', 'card_call_us', 'cache_clean_us')
        timing = {}
        for metric in metrics:
            values = sorted(row[metric] for row in rows.values() if row[metric] is not None)
            if values:
                timing[metric] = dict(count=len(values), total=round(sum(values), 1),
                                      median=median(values), p95=values[(95 * len(values) - 1) // 100],
                                      maximum=values[-1])
        blocked = Counter(row['slot_states'][row['slot']] for row in rows.values() if row['blocked'])
        missing = [ordinal for ordinal in range(1, stream['records'] + 1) if ordinal not in frames]
        captured_by_slot = Counter(row['slot'] for row in valid_matches.values())
        hash_diag_rows = [row for row in rows.values() if row.get('hash_diag')]
        report['pipeline'] = dict(timing_us=timing, blocked_by_selected_slot=dict(blocked),
                                  captured_by_slot=dict(sorted(captured_by_slot.items())),
                                  zrv_missing_ordinals=missing,
                                  missing_without_trace=[ordinal for ordinal in missing if ordinal not in rows],
                                  hash_diagnostics=[dict(ordinal=ordinal, **rows[ordinal]['hash_diag'])
                                                    for ordinal in sorted(rows) if rows[ordinal].get('hash_diag')])
        if hash_diag_rows:
            report['pipeline']['hash_mismatch_events'] = len(hash_diag_rows)
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('zrv', type=Path, help='ZRV clip, standalone RST trace or RVS startup diagnostic')
    parser.add_argument('rst', nargs='?', type=Path, help='matching RST trace from the same clip')
    args = parser.parse_args()
    try:
        suffix = args.zrv.suffix.lower()
        if args.rst is None and suffix == '.rst':
            report, rows = read_trace(args.zrv)
            writes = Counter(row['slot'] for row in rows.values() if row.get('write_result') == 0)
            report['successful_writes_by_slot'] = dict(sorted(writes.items()))
        elif args.rst is None and suffix == '.bin':
            report = read_start_diag(args.zrv)
        else:
            report = analyze(args.zrv, args.rst)
    except (OSError, ValueError) as error:
        parser.error(str(error))
    print(json.dumps(report, indent=2))


if __name__ == '__main__':
    main()
