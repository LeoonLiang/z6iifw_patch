/* SPDX-License-Identifier: MIT */
#ifndef Z62_RAW12_VIDEO_H
#define Z62_RAW12_VIDEO_H

#if Z62_RAW12_VIDEO
#include "raw12_config.h"
#include "raw10.h"
#include "raw12_white_balance.h"
#ifndef Z62_RAW12_VIDEO_WRITE_BENCH
#define Z62_RAW12_VIDEO_WRITE_BENCH 0
#endif
#ifndef Z62_RAW12_VIDEO_QUEUE_TRACE
#define Z62_RAW12_VIDEO_QUEUE_TRACE 0
#endif
#ifndef Z62_RAW12_VIDEO_HASH_ACCEPT
#define Z62_RAW12_VIDEO_HASH_ACCEPT 1
#endif
#ifndef Z62_RAW12_VIDEO_LARGE_SLOTS
#define Z62_RAW12_VIDEO_LARGE_SLOTS 0
#endif
#ifndef Z62_RAW12_VIDEO_COALESCE_GAPS
#define Z62_RAW12_VIDEO_COALESCE_GAPS 0
#endif
#ifndef Z62_RAW12_VIDEO_10BIT
#define Z62_RAW12_VIDEO_10BIT 0
#endif
#if Z62_RAW12_VIDEO_COALESCE_GAPS
#define RV_GAP_PREFIX_PAGES 16u
static z62_u32 rv_stats_gap_pages;
static z62_u32 rv_gap_write_pages;
#endif
/* Continuous RAW video MVP: capture each LiveView frame, submit it to the
 * native NEF task (0x103b7bc1, the path verified on camera for a single frame)
 * and write compressed frames through a separate card task. Frame ordinals
 * let the v13 writer preserve gaps on the output timeline. Each slot copies
 * only the cropped video region from the native preview ring. */
#define RV_SLOTS 10
#define RV_FILE_MAGIC 0x3153525au
#define RV_FRAME_MAGIC 0x3152465au
#define RV_END_MAGIC 0x444e455au
#define RV_NEF_POST 0x103b7bc1u
#define RV_NEF_QUEUE 0xc1d52d34u
#define RV_NEF_LOCK 0xc1809650u
#define RV_NEF_SEM_TAKE 0x1035d1d7u
#define RV_NEF_SEM_GIVE 0x1035d1bbu
#define RV_MODE0_CONTROL 0x05040017u
#define RV_OPCODE 0x42192c42u
#define RV_TICK 0x04266008u
/* Native raster DMA task (Z7II movie_raw_raster_copy equivalent): submit a
 * byte-copy descriptor to 0x1038c384 (queue 0xc1d533d8), completion codes
 * 0x42190c41/0x42190c48. Used instead of a CPU memcpy so capture can keep up
 * with the sensor frame rate. */
#define RV_RASTER_POST 0x1038c385u
#define RV_RASTER_QUEUE 0xc1d533d8u
/* Z6II 0x1038c3a0 loads the lock base 0xc180969c and uses base+0x14 as the
 * semaphore; the previous 0xc18096ac guess was wrong. RASTER_MODE was only a
 * guess too, so the readiness check now relies on the queue alone. */
#define RV_RASTER_LOCK 0xc18096b0u
#define RV_RASTER_OPCODE 0x42190c01u
#define RV_RASTER_SUCCESS 0x42190c41u
#define RV_RASTER_FAILURE 0x42190c48u

enum { RV_FREE=0, RV_CAPTURING=1, RV_ENCODING=2, RV_READY=3, RV_WRITING=4 };

enum { RV_TRACE_DMA=1, RV_TRACE_SUBMIT=2, RV_TRACE_CALLBACK=4,
       RV_TRACE_WRITE=8, RV_TRACE_BLOCKED=16 };

static unsigned char *rv_input[RV_SLOTS];
static unsigned char *rv_output[RV_SLOTS];
static void *rv_input_allocation[RV_SLOTS];
static void *rv_output_allocation[RV_SLOTS];
static z62_u32 rv_input_class[RV_SLOTS],rv_output_class[RV_SLOTS];
static z62_u32 rv_input_handle[RV_SLOTS],rv_output_handle[RV_SLOTS];
#if Z62_RAW12_VIDEO_CLASS_POOL
static z62_u32 rv_class_tokens[RV_SLOTS*2u];
#if Z62_RAW12_VIDEO_LARGE_SLOTS
#define RV_ARENAS 24u
struct rv_arena {
    z62_u32 handle, class_id, raw, allocated, cursor, end;
};
static z62_u32 rv_arena_tokens[RV_ARENAS];
static struct rv_arena rv_arenas[RV_ARENAS];
static z62_u32 rv_arena_count;
static z62_u32 rv_slot_carved[RV_SLOTS];
#endif
#endif
#if Z62_RAW12_VIDEO_ZRV13
enum { RV_PAGE_BYTES=4096, RV_STATS_GROUP=25 };
static void *rv_page_allocation;
static z62_u32 *rv_page;
#if Z62_RAW12_VIDEO_AUDIO
enum { RV_STATS_CAPACITY=3u*RV_STATS_GROUP };
#else
enum { RV_STATS_CAPACITY=RV_STATS_GROUP };
#endif
static z62_u32 rv_stats[RV_STATS_CAPACITY][3];
static z62_u32 rv_stats_count;
static z62_u32 rv_stats_total_ms;
static z62_u32 rv_stats_max_ms;
static z62_u32 rv_write_failed;
static z62_u32 rv_first_written_ordinal;
static z62_u32 rv_frame_origin;
#endif
static z62_u32 rv_desc[RV_SLOTS][27];
static z62_u32 rv_request[RV_SLOTS][7];
static z62_u32 rv_length[RV_SLOTS];
static volatile z62_u32 rv_state[RV_SLOTS];
static z62_u32 rv_ordinal[RV_SLOTS];
static z62_u32 rv_start_tick[RV_SLOTS];
static int rv_file;
static volatile z62_u32 rv_open;
static volatile z62_u32 rv_stop_requested;
static z62_u32 rv_stop_cause;
static z62_u32 rv_diag_start_entry,rv_diag_alloc_done,rv_diag_open_done,rv_diag_header_done,rv_diag_close_entry;
static z62_u32 rv_diag_pcm_done,rv_diag_exists_ticks,rv_diag_open_ticks,rv_diag_exists_calls,rv_diag_open_calls;
static z62_u32 rv_capture_active;
static z62_u32 rv_start_attempted;
static z62_u32 rv_capture_slot;
#if Z62_RAW12_VIDEO_STANDBY_TEST
static z62_u32 rv_standby_deadline;
static z62_u32 rv_standby_diag_written;
#endif
static z62_u32 rv_produced;
static z62_u32 rv_written;
static z62_u32 rv_dropped;
static z62_u32 rv_last_frame;
static z62_u32 rv_error;
static z62_u32 rv_capacity;
static z62_u32 rv_frame_bytes;
static z62_u32 rv_slot_input_bytes;
static z62_u32 rv_width;
static z62_u32 rv_height;
static z62_u32 rv_bit_depth;
static struct z62_white_balance rv_wb_initial,rv_wb_emitted,rv_wb_slot[RV_SLOTS];
static z62_u32 rv_wb_initial_valid,rv_wb_emitted_valid,rv_wb_slot_valid[RV_SLOTS];
static z62_u32 rv_crop_x,rv_crop_y;
static z62_u32 rv_input_pitch;
static z62_u32 rv_output_pitch;
static z62_u32 rv_copy_width;
static z62_u32 rv_dma_ok;
static z62_u32 rv_dma_fail;
static z62_u32 rv_sample_fail;
static z62_u32 rv_last_rc;
static z62_u32 rv_queue_state;
static z62_u32 rv_dma_ticks;
static z62_u32 rv_encode_ticks;
static z62_u32 rv_write_ticks;
static z62_u32 rv_open_volume;
static z62_u32 rv_open_a_fail;
static z62_u32 rv_file_index;
static z62_u32 rv_slot_ready_wait[RV_SLOTS];
static z62_u32 rv_slot_full_events;
static z62_u32 rv_slot_full_ticks;
static z62_u32 rv_slot_full_max_ticks;
static z62_u32 rv_slot_max_occupied;
static z62_u32 rv_slot_full_active;
static z62_u32 rv_slot_full_last_tick;
static z62_u32 rv_slot_byte_x[RV_SLOTS];
#if Z62_RAW12_VIDEO
static z62_u32 rv_hook_template_core,rv_hook_template_priority;
static z62_u32 rv_hook_applied_core,rv_hook_applied_priority;
#endif
#if Z62_RAW12_VIDEO_WIDE_DMA
static z62_u32 rv_dma_wide_ok,rv_dma_wide_fail,rv_dma_wide_disabled,rv_dma_wide_pending;
static z62_u32 rv_dma_wide_width,rv_dma_wide_rows;
#endif
static z62_u32 rv_raster_ctx_ptr,rv_raster_ctx_flag,rv_raster_ctx_mask;
#if Z62_RAW12_VIDEO_MXIC_TEST && !Z62_RAW12_VIDEO_SOURCE_TRACE_EXPORT
static z62_u32 rv_start_diag_seq,rv_start_seen,rv_start_result;
#endif

static struct {
    unsigned short format,src_pitch,dst_pitch,width,rows,padding;
    z62_u32 source,dest,options[5];
} rv_raster;
static z62_u32 rv_raster_msg[7];
static z62_u32 rv_raster_done,rv_raster_callback_tick,rv_dma_lock_ticks;
static z62_u32 rv_dma_post_tick,rv_dma_hw_before,rv_dma_hw_change_tick,rv_dma_hw_change_regs;
static z62_u32 rv_dma_hw_done_tick,rv_dma_hw_done_regs;
static unsigned char rv_sample[6][64];
#if Z62_RAW12_VIDEO_WRITE_BENCH
#define RV_BENCH_CASES 2u
#define RV_BENCH_BYTES (32u<<20)
#define RV_BENCH_BUF_BYTES (2u<<20)
#define RV_BENCH_CHUNK_SMALL (256u<<10)
#define RV_BENCH_CHUNK_LARGE (2u<<20)
#define RV_BENCH_CLEAN_CHUNK (256u<<10)
#define RV_BENCH_MAGIC 0x4e454257u
static _Alignas(64) z62_u32 rv_bench_records[RV_BENCH_CASES][16];
static void *rv_bench_allocation;
static z62_u32 rv_bench_file_seq;
static z62_u32 rv_bench_start_tick;
#endif

#if Z62_RAW12_VIDEO
#define RV_SOURCE_TRACE_CAPACITY 512u
struct rv_frontend_snapshot {
    z62_u32 irq[2], mask[2], state, index, address, tail, index_after;
};
struct rv_source_capture {
    struct rv_source_event event;
    z62_u32 start_tick, source, start_hash, copy_hash, end_tick, end_frame, end_source;
    z62_u32 result, event_valid, source_unchanged;
    struct rv_frontend_snapshot frontend_start, frontend_end;
    z62_u32 preview_slots[8];
    z62_u32 geometry[6];
    z62_u32 stages, slot, submit_tick, callback_tick, callback_code;
    z62_u32 write_begin, write_end, write_result, dma_begin, encoded_bytes;
    z62_u32 slot_states, slot_ordinals[2], card_ticks, clean_ticks, slot2_ordinal, slot3_ordinal;
#if Z62_RAW12_VIDEO_QUEUE_TRACE
    z62_u32 write_queue_before, write_queue_after;
#endif
    z62_u32 slot_states_hi, slot_ordinals_extra[6];
    z62_u32 diag_flags, diag_post_source_hash, diag_source_hash[3], diag_copy_hash[3];
    z62_u32 dma_lock_ticks, dma_callback_tick, dma_queue_state, dma_diag_flags;
    z62_u32 dma_post_tick, dma_hw_before, dma_hw_change_tick, dma_hw_change_regs;
    z62_u32 dma_hw_done_tick, dma_hw_done_regs;
};
_Static_assert(RV_SLOTS==10 && sizeof(struct rv_source_capture)==(Z62_RAW12_VIDEO_QUEUE_TRACE ? 368 : 360), "RAW source trace record size");

#if Z62_RAW12_VIDEO_STABLE_PHASE
static z62_u32 rv_stable_event(z62_u32 frame,z62_u32 source)
{
    const volatile struct rv_source_event *event=&rv_source_events[frame%RV_SOURCE_EVENT_COUNT];
    return __atomic_load_n(&raw12_hook_frames,__ATOMIC_ACQUIRE)==frame &&
           event->frame==frame && event->code==0u && event->status==0x18001700u &&
           event->source_before==source && event->source_after==source &&
           __atomic_load_n(&raw12_hook_frames,__ATOMIC_ACQUIRE)==frame;
}
#endif

static void rv_frontend_read(struct rv_frontend_snapshot *snapshot)
{
    snapshot->irq[0]=RH_WORD(0x20068210u);
    snapshot->irq[1]=RH_WORD(0x20068230u);
    snapshot->mask[0]=RH_WORD(0xc180681cu);
    snapshot->mask[1]=RH_WORD(0xc1806820u);
    snapshot->state=RH_WORD(0x20069a70u);
    snapshot->index=RH_WORD(0x20069a74u);
    snapshot->address=RH_WORD(0x20069a78u);
    snapshot->tail=RH_WORD(0x20069a7cu);
    snapshot->index_after=RH_WORD(0x20069a74u);
}
#if Z62_RAW12_VIDEO_PREVIEW_RING
static z62_u32 rv_preview_synced,rv_preview_phase,rv_preview_last_frame;
static z62_u32 rv_preview_run,rv_preview_reference_mode;
static z62_u32 rv_preview_slots[4];

static z62_u32 rv_preview_read_slots(z62_u32 slots[4])
{
    for(z62_u32 i=0;i<4;++i) {
        z62_u32 address=RH_WORD(0x20069a50u+4u*i);
        if(address<0x80100000u || address>0xc0000000u-rv_frame_bytes || (address&63u) ||
           RH_WORD(0x20069a60u+4u*i)!=address) return 0;
        for(z62_u32 j=0;j<i;++j)
            if(address<slots[j]+rv_frame_bytes && slots[j]<address+rv_frame_bytes) return 0;
        slots[i]=address;
    }
    return 1;
}

static z62_u32 rv_preview_geometry(const struct rv_frontend_snapshot *snapshot)
{
    if(snapshot->index>=4u || snapshot->index_after!=snapshot->index || snapshot->state!=3u ||
       snapshot->address!=rv_preview_slots[snapshot->index] ||
       snapshot->tail-snapshot->address>rv_frame_bytes ||
       RH_WORD(0x20069a08u)!=rv_input_pitch || RH_WORD(0x20069514u)!=2u ||
       RH_WORD(0x20069518u)!=(raw12_single_width<<16) ||
       RH_WORD(0x2006951cu)!=(raw12_single_height<<16) ||
       RH_WORD(0x20380048u)!=(raw12_single_width<<16|raw12_single_height) ||
       (RH_WORD(0x2038030cu)&0xffffu)!=rv_input_pitch) return 0;
    for(z62_u32 i=0;i<8;++i)
        if(RH_WORD(0x20069a50u+4u*i)!=rv_preview_slots[i%4u]) return 0;
    return 1;
}

static z62_u32 rv_preview_matches(const struct rv_frontend_snapshot *snapshot,z62_u32 index)
{
    if(index>=4u || snapshot->index!=index) return 0;
    return rv_preview_geometry(snapshot);
}

static z62_u32 __attribute__((unused)) rv_preview_matches_advanced(
    const struct rv_frontend_snapshot *snapshot,
    const struct rv_frontend_snapshot *before)
{
    if(snapshot->index==before->index ||
       ((snapshot->index-before->index)&3u)!=1u) return 0;
    return rv_preview_geometry(snapshot);
}

/* A slot can finish and advance the frontend index while the copy runs. The
 * source is the previous slot (index - 1), so one index advance leaves it
 * untouched; with crop sample validation two advances are also safe because
 * the four-slot ring does not reuse the source until the third advance. */
static z62_u32 __attribute__((unused)) rv_preview_matches_same_or_next(
    const struct rv_frontend_snapshot *snapshot,z62_u32 before_index)
{
    if(before_index>=4u) return 0;
    if(snapshot->index!=before_index &&
       ((snapshot->index-before_index)&3u)!=1u) return 0;
    return rv_preview_geometry(snapshot);
}

static z62_u32 __attribute__((unused)) rv_preview_matches_within(
                                         const struct rv_frontend_snapshot *snapshot,
                                         const struct rv_frontend_snapshot *before,
                                         z62_u32 max_step)
{
    if(before->index>=4u || snapshot->index>=4u || max_step>2u) return 0;
    if(((snapshot->index-before->index)&3u)>max_step) return 0;
    return rv_preview_geometry(snapshot);
}

static z62_u32 rv_preview_source(z62_u32 frame,const struct rv_frontend_snapshot *snapshot)
{
    const volatile struct rv_source_event *event=&rv_source_events[frame%RV_SOURCE_EVENT_COUNT];
    if(event->frame!=frame || event->code!=0u || !rv_preview_matches(snapshot,snapshot->index) ||
       __atomic_load_n(&raw12_hook_frames,__ATOMIC_ACQUIRE)!=frame) return 0;
    z62_u32 index=snapshot->index;
    if(rv_preview_reference_mode) {
        if(event->status!=(index==1u ? 0x18001700u : 0x18001000u)) return 0;
        if(!rv_preview_synced) {
            if(index!=1u) return 0;
            rv_preview_phase=(1u-frame)&3u;
            rv_preview_synced=1;
        }
        if(index!=((frame+rv_preview_phase)&3u)) return 0;
    } else {
        z62_u32 phase=(index-frame)&3u;
        if(phase!=rv_preview_phase) rv_preview_synced=rv_preview_run=0;
        if(!rv_preview_synced) {
            rv_preview_run=(rv_preview_run && frame-rv_preview_last_frame==1u) ? rv_preview_run+1u : 1u;
            rv_preview_phase=phase;
            rv_preview_last_frame=frame;
            rv_preview_synced=rv_preview_run>=4u;
        }
        if(!rv_preview_synced) return 0;
    }
    return rv_preview_slots[(index+3u)&3u];
}
#endif

static void *rv_source_trace_allocation;
static struct rv_source_capture *rv_source_trace;
static z62_u32 rv_source_trace_count, rv_source_trace_overflow, rv_source_trace_next;
static z62_u32 rv_trace_blocked_frame;
static z62_u32 rv_start_alloc_failure,rv_active_slots;
#if Z62_RAW12_VIDEO
static struct rv_source_capture *rv_slot_trace[RV_SLOTS];
#endif
static z62_u32 rv_start_result;
#if Z62_RAW12_VIDEO_SOURCE_TRACE_EXPORT || Z62_RAW12_VIDEO_MXIC_TEST
static z62_u32 rv_start_seen,rv_start_diag_seq,rv_geom_diag_done,rv_geom_fail_tick;
#endif
enum { RV_ALLOC_LOG_CAPACITY=10, RV_OPTIONAL_POOL_RESERVE=2u<<20 };
static z62_u32 rv_alloc_count;
static struct rv_alloc_record {
    z62_u32 tag, bytes, free_bytes, largest_block;
} rv_alloc_log[RV_ALLOC_LOG_CAPACITY];
_Static_assert(76u+sizeof(rv_alloc_log)<=sizeof(struct rv_source_capture), "RAW allocation log fits RST header");

static void *rv_allocate(z62_u32 stage,z62_u32 bytes,z62_u32 pool,z62_u32 reserve)
{
    z62_u32 free_bytes=RH_CALL(0x1034c2b7,z62_u32,z62_u32)(pool);
    z62_u32 largest=RH_CALL(0x1034c2d9,z62_u32,z62_u32)(pool);
    void *owner=0;
    z62_u32 result=2;
    if(!reserve || (largest>=bytes && free_bytes>=bytes+reserve)) {
        owner=RH_CALL(0x1034c1f1,void *,z62_u32,z62_u32)(bytes,pool);
        result=owner ? 0u : 1u;
    }
    if(rv_alloc_count<RV_ALLOC_LOG_CAPACITY)
        rv_alloc_log[rv_alloc_count++]=(struct rv_alloc_record){stage|(pool<<8)|(result<<16),bytes,free_bytes,largest};
    return owner;
}

#if Z62_RAW12_VIDEO_CLASS_POOL
enum { RV_CLASS_TABLE_BASE=0xc1d6b6acu, RV_CLASS_STRIDE=0x2f70u, RV_CLASS_COUNT=64u };
static z62_u32 rv_class_order[RV_CLASS_COUNT];
static z62_u32 rv_class_order_ready;

static void rv_class_order_prepare(void)
{
    if(rv_class_order_ready) return;
    static const z62_u32 preferred[8]={15u,44u,46u,52u,14u,34u,0x22u,0x0eu};
    z62_u32 count=0;
    for(z62_u32 i=0;i<8u;++i) rv_class_order[count++]=preferred[i];
    for(z62_u32 cls=0;cls<RV_CLASS_COUNT && count<RV_CLASS_COUNT;++cls) {
        z62_u32 seen=0;
        for(z62_u32 i=0;i<count;++i) if(rv_class_order[i]==cls) { seen=1; break; }
        if(!seen) rv_class_order[count++]=cls;
    }
    rv_class_order_ready=1;
}

static int rv_class_overlaps(z62_u32 raw,z62_u32 allocated)
{
#if Z62_RAW12_VIDEO_PREVIEW_RING
    z62_u32 end=raw+allocated;
    for(z62_u32 i=0;i<4u;++i) {
        z62_u32 slot=rv_preview_slots[i];
        if(!slot || !rv_frame_bytes) continue;
        if(raw<slot+rv_frame_bytes && slot<end) return 1;
    }
#else
    (void)raw; (void)allocated;
#endif
    return 0;
}

static int rv_class_handle_ok(z62_u32 address,z62_u32 size)
{
    return address>=0xc1800000u && address<0xc6100000u &&
           size<=0xc6100000u-address && (address&3u)==0u;
}

static int rv_class_data_ok(z62_u32 address,z62_u32 size)
{
    return size && address>=0x80000000u && size-1u<=0xffffffffu-address;
}

static __attribute__((used,noinline)) int rv_class_try_allocate(
    z62_u32 stage,z62_u32 bytes,z62_u32 align,z62_u32 need,z62_u32 token,
    void **allocation,z62_u32 *class_id,z62_u32 *handle)
{
    rv_class_order_prepare();
    for(z62_u32 idx=0;idx<RV_CLASS_COUNT;++idx) {
        z62_u32 cls=rv_class_order[idx];
        z62_u32 table=RV_CLASS_TABLE_BASE+cls*RV_CLASS_STRIDE;
        if(RH_WORD(table+0x2f6cu)!=0u) continue;
        if(RH_BYTE(table+0x0du)==0u) continue;
        z62_u32 base=RH_WORD(table);
        z62_u32 size=RH_WORD(table+4u);
        z62_u32 block=RH_WORD(table+8u);
        if(!rv_class_data_ok(base,size) || (base&3u)!=0u) continue;
        if(size<bytes) continue;
        if(!block || block>size) continue;
        z62_u32 available=RH_CALL(0x10299f75u,z62_u32,z62_u32,z62_u32)(cls,bytes);
        if(!available) continue;
        z62_u32 h=RH_CALL(0x10299e4bu,z62_u32,z62_u32,z62_u32,z62_u32)(
            (z62_u32)&rv_class_tokens[token],cls,bytes);
        if(!h) continue;
        if(!rv_class_handle_ok(h,8u)) continue;
        z62_u32 q=RH_WORD(h+4u);
        if(!rv_class_handle_ok(q,12u) || RH_WORD(q+8u)!=h) {
            RH_CALL(0x10299ec1u,z62_u32,z62_u32,z62_u32)(h,cls);
            continue;
        }
        z62_u32 raw=RH_WORD(q);
        z62_u32 allocated=RH_WORD(q+4u);
        if(raw<base || allocated<bytes || allocated>size ||
           raw>base+size-allocated || !rv_class_data_ok(raw,allocated) ||
           rv_class_overlaps(raw,allocated)) {
            RH_CALL(0x10299ec1u,z62_u32,z62_u32,z62_u32)(h,cls);
            continue;
        }
        z62_u32 aligned=(raw+align-1u)&~(align-1u);
        if(aligned<raw || aligned-raw>allocated || need>allocated-(aligned-raw)) {
            RH_CALL(0x10299ec1u,z62_u32,z62_u32,z62_u32)(h,cls);
            continue;
        }
        if(rv_alloc_count<RV_ALLOC_LOG_CAPACITY)
            rv_alloc_log[rv_alloc_count++]=(struct rv_alloc_record){
                stage|((0x80u|cls)<<8),bytes,available,block};
        *allocation=(void *)raw;
        *class_id=cls;
        *handle=h;
        return 1;
    }
    return 0;
}

#if Z62_RAW12_VIDEO_LARGE_SLOTS
static z62_u32 rv_arena_order[RV_CLASS_COUNT];
static z62_u32 rv_arena_order_ready;

static void rv_arena_order_prepare(void)
{
    if(rv_arena_order_ready) return;
    static const z62_u32 preferred[12]={48u,55u,57u,56u,52u,45u,15u,46u,16u,28u,44u,14u};
    z62_u32 count=0;
    for(z62_u32 i=0;i<12u;++i) rv_arena_order[count++]=preferred[i];
    for(z62_u32 cls=0;cls<RV_CLASS_COUNT && count<RV_CLASS_COUNT;++cls) {
        z62_u32 seen=0;
        for(z62_u32 i=0;i<count;++i) if(rv_arena_order[i]==cls) { seen=1; break; }
        if(!seen) rv_arena_order[count++]=cls;
    }
    rv_arena_order_ready=1;
}

static int rv_arena_overlaps(z62_u32 raw,z62_u32 allocated)
{
    z62_u32 end=raw+allocated;
    for(z62_u32 i=0;i<rv_arena_count;++i) {
        if(raw<rv_arenas[i].end && rv_arenas[i].raw<end) return 1;
    }
    return 0;
}

static int rv_arena_try_class(z62_u32 cls,z62_u32 request,z62_u32 token,
                              z62_u32 *out_handle,z62_u32 *out_raw,z62_u32 *out_allocated)
{
    z62_u32 table=RV_CLASS_TABLE_BASE+cls*RV_CLASS_STRIDE;
    if(RH_WORD(table+0x2f6cu)!=0u) return 0;
    z62_u32 base=RH_WORD(table);
    z62_u32 size=RH_WORD(table+4u);
    z62_u32 block=RH_WORD(table+8u);
    if(!rv_class_data_ok(base,size) || (base&3u)!=0u) return 0;
    if(size<request || !block || block>size) return 0;
    z62_u32 available=RH_CALL(0x10299f75u,z62_u32,z62_u32,z62_u32)(cls,request);
    if(!available) return 0;
    z62_u32 h=RH_CALL(0x10299e4bu,z62_u32,z62_u32,z62_u32,z62_u32)(token,cls,request);
    if(!h) return 0;
    if(!rv_class_handle_ok(h,8u)) return 0;
    z62_u32 q=RH_WORD(h+4u);
    if(!rv_class_handle_ok(q,12u) || RH_WORD(q+8u)!=h) {
        RH_CALL(0x10299ec1u,z62_u32,z62_u32,z62_u32)(h,cls);
        return 0;
    }
    z62_u32 raw=RH_WORD(q);
    z62_u32 allocated=RH_WORD(q+4u);
    if(raw<base || allocated<request || allocated>size ||
       raw>base+size-allocated || !rv_class_data_ok(raw,allocated) ||
       rv_class_overlaps(raw,allocated) || rv_arena_overlaps(raw,allocated)) {
        RH_CALL(0x10299ec1u,z62_u32,z62_u32,z62_u32)(h,cls);
        return 0;
    }
    if(rv_alloc_count<RV_ALLOC_LOG_CAPACITY)
        rv_alloc_log[rv_alloc_count++]=(struct rv_alloc_record){
            23u|((0x80u|cls)<<8),request,available,block};
    *out_handle=h;
    *out_raw=raw;
    *out_allocated=allocated;
    return 1;
}

static int rv_arena_new(z62_u32 request)
{
    if(rv_arena_count>=RV_ARENAS) return 0;
    rv_arena_order_prepare();
    for(z62_u32 idx=0;idx<RV_CLASS_COUNT;++idx) {
        z62_u32 cls=rv_arena_order[idx];
        z62_u32 h=0,raw=0,allocated=0;
        if(!rv_arena_try_class(cls,request,rv_arena_tokens[rv_arena_count],
                               &h,&raw,&allocated)) continue;
        struct rv_arena *arena=&rv_arenas[rv_arena_count++];
        arena->handle=h;
        arena->class_id=cls;
        arena->raw=raw;
        arena->allocated=allocated;
        arena->cursor=raw;
        arena->end=raw+allocated;
        return 1;
    }
    return 0;
}

static z62_u32 rv_arena_try_carve(z62_u32 align,z62_u32 bytes)
{
    for(z62_u32 i=0;i<rv_arena_count;++i) {
        struct rv_arena *arena=&rv_arenas[i];
        z62_u32 start=arena->cursor;
        if(align>1u) {
            z62_u32 mask=align-1u;
            if(start>0xffffffffu-mask) continue;
            start=(start+mask)&~mask;
        }
        if(start<arena->raw || start>arena->end || bytes>arena->end-start) continue;
        arena->cursor=start+bytes;
        return start;
    }
    return 0;
}

static z62_u32 rv_arena_carve(z62_u32 align,z62_u32 bytes,z62_u32 request)
{
    for(z62_u32 attempt=0;attempt<=RV_ARENAS;++attempt) {
        z62_u32 address=rv_arena_try_carve(align,bytes);
        if(address) return address;
        if(!rv_arena_new(request)) return 0;
    }
    return 0;
}

static __attribute__((used,noinline)) void rv_large_release(void)
{
    for(z62_u32 i=0;i<rv_arena_count;++i) {
        if(rv_arenas[i].handle)
            RH_CALL(0x10299ec1u,z62_u32,z62_u32,z62_u32)(rv_arenas[i].handle,rv_arenas[i].class_id);
        rv_arenas[i].handle=0;
        rv_arenas[i].class_id=0;
        rv_arenas[i].raw=0;
        rv_arenas[i].allocated=0;
        rv_arenas[i].cursor=0;
        rv_arenas[i].end=0;
    }
    rv_arena_count=0;
}

static __attribute__((used,noinline)) z62_u32 rv_large_allocate_slots(
    z62_u32 input_bytes,z62_u32 output_size,z62_u32 output_prefix,z62_u32 output_alignment)
{
    rv_large_release();
    for(z62_u32 i=0;i<RV_SLOTS;++i) rv_slot_carved[i]=0;
    z62_u32 input_request=input_bytes+63u;
    z62_u32 output_request=output_size+output_alignment-1u;
    z62_u32 request=input_request>output_request ? input_request : output_request;
    for(z62_u32 i=0;i<RV_SLOTS;++i) {
        z62_u32 input=rv_arena_carve(64u,input_bytes,request);
        if(!input) goto fail;
        z62_u32 output_base=rv_arena_carve(output_alignment,output_size,request);
        if(!output_base) goto fail;
        rv_input[i]=(unsigned char *)input;
        rv_output[i]=(unsigned char *)(output_base+output_prefix);
        rv_input_allocation[i]=0;
        rv_output_allocation[i]=0;
        rv_input_class[i]=rv_output_class[i]=0;
        rv_input_handle[i]=rv_output_handle[i]=0;
        rv_slot_carved[i]=1;
    }
    return RV_SLOTS;
fail:
    for(z62_u32 i=0;i<RV_SLOTS;++i) {
        rv_slot_carved[i]=0;
        rv_input[i]=rv_output[i]=0;
    }
    rv_large_release();
    return 0;
}
#endif

static void rv_allocate_slot(z62_u32 stage,z62_u32 bytes,z62_u32 align,z62_u32 need,
                             z62_u32 token,z62_u32 pool,z62_u32 reserve,
                             void **allocation,z62_u32 *class_id,z62_u32 *handle)
{
    *allocation=0; *class_id=0; *handle=0;
    if(rv_class_try_allocate(stage,bytes,align,need,token,allocation,class_id,handle)) return;
    *allocation=rv_allocate(stage,bytes,pool,reserve);
}

static __attribute__((used,noinline)) void rv_free_slot_buffer(
    void **allocation,z62_u32 *class_id,z62_u32 *handle)
{
    if(*handle) {
        RH_CALL(0x10299ec1u,z62_u32,z62_u32,z62_u32)(*handle,*class_id);
        *handle=0; *class_id=0; *allocation=0;
        return;
    }
    if(*allocation) RH_CALL(0x1034c23fu,void,void *)(*allocation);
    *allocation=0;
}
#else
static __attribute__((used,noinline)) void rv_free_slot_buffer(
    void **allocation,z62_u32 *class_id,z62_u32 *handle)
{
    (void)class_id; (void)handle;
    if(*allocation) RH_CALL(0x1034c23fu,void,void *)(*allocation);
    *allocation=0;
}
#endif

#if Z62_RAW12_VIDEO_SOURCE_TRACE_EXPORT
static void rv_copy_alloc_log(z62_u32 *dest)
{
    for(z62_u32 i=0;i<rv_alloc_count;++i) {
        dest[0]=rv_alloc_log[i].tag;
        dest[1]=rv_alloc_log[i].bytes;
        dest[2]=rv_alloc_log[i].free_bytes;
        dest[3]=rv_alloc_log[i].largest_block;
        dest+=4;
    }
}
#endif

static struct rv_source_capture *rv_source_capture_begin(z62_u32 frame,z62_u32 slot,z62_u32 blocked_state)
{
    if(!rv_source_trace) return 0;
    z62_u32 index=rv_source_trace_next;
    if(rv_source_trace_count<RV_SOURCE_TRACE_CAPACITY) ++rv_source_trace_count;
    else ++rv_source_trace_overflow;
    rv_source_trace_next=(index+1u)%RV_SOURCE_TRACE_CAPACITY;
    struct rv_source_capture *record=&rv_source_trace[1u+index];
    record->stages=blocked_state ? RV_TRACE_BLOCKED : 0;
    record->slot=slot;
    record->submit_tick=record->callback_tick=record->callback_code=0;
    record->write_begin=record->write_end=record->write_result=0;
#if Z62_RAW12_VIDEO_QUEUE_TRACE
    record->write_queue_before=record->write_queue_after=0;
#endif
    record->dma_begin=record->encoded_bytes=record->card_ticks=record->clean_ticks=0;
    record->source=0;
    record->result=blocked_state ? 0x3309u : 0x3305u;
    record->slot_states=0;
    record->slot_states_hi=0;
    record->diag_flags=record->diag_post_source_hash=0;
    record->dma_lock_ticks=record->dma_callback_tick=0;
    record->dma_queue_state=record->dma_diag_flags=0;
    record->dma_post_tick=record->dma_hw_before=0;
    record->dma_hw_change_tick=record->dma_hw_change_regs=0;
    record->dma_hw_done_tick=record->dma_hw_done_regs=0;
    for(z62_u32 i=0;i<6u;++i) record->slot_ordinals_extra[i]=0;
    for(z62_u32 i=0;i<3u;++i) record->diag_source_hash[i]=record->diag_copy_hash[i]=0;
    for(z62_u32 i=0;i<RV_SLOTS;++i) {
        z62_u32 state=(blocked_state && i==slot) ? blocked_state : __atomic_load_n(&rv_state[i],__ATOMIC_ACQUIRE);
        if(i<8u) record->slot_states|=state<<(i*4u);
        else record->slot_states_hi|=state<<((i-8u)*4u);
        z62_u32 ordinal=state==RV_FREE ? 0u : __atomic_load_n(&rv_ordinal[i],__ATOMIC_RELAXED);
        if(i<2u) record->slot_ordinals[i]=ordinal;
        else if(i==2u) record->slot2_ordinal=ordinal;
        else if(i==3u) record->slot3_ordinal=ordinal;
        else record->slot_ordinals_extra[i-4u]=ordinal;
    }
    record->start_hash=record->copy_hash=0;
    record->end_tick=record->end_frame=record->end_source=0;
    record->source_unchanged=0;
    const volatile struct rv_source_event *event=&rv_source_events[frame%RV_SOURCE_EVENT_COUNT];
    record->event_valid=event->frame==frame;
    __asm__ volatile("dmb sy" ::: "memory");
    record->event=*event;
    __asm__ volatile("dmb sy" ::: "memory");
    record->event_valid=record->event_valid && event->frame==frame && record->event.frame==frame;
    record->event.frame=frame;
    record->start_tick=RH_WORD(RV_TICK);
    rv_frontend_read(&record->frontend_start);
    record->frontend_end=record->frontend_start;
    for(z62_u32 i=0;i<8;++i) record->preview_slots[i]=RH_WORD(0x20069a50u+4u*i);
    record->geometry[0]=RH_WORD(0x20069a08u);
    for(z62_u32 i=0;i<5;++i) record->geometry[1+i]=RH_WORD(0x20069514u+4u*i);
    return record;
}
#endif
static z62_u32 rv_writer_total_ticks;
static z62_u32 rv_writer_max_ticks;
static z62_u32 rv_writer_frames;
static z62_u32 rv_ready_wait_total;
static z62_u32 rv_ready_wait_max;
static void rv_state_set(z62_u32 slot,z62_u32 state)
{
    __atomic_store_n(&rv_state[slot],state,__ATOMIC_RELEASE);
}

static void rv_raster_complete(z62_u32 code,z62_u32 context)
{
    (void)context;
    __atomic_store_n(&rv_raster_callback_tick,RH_WORD(RV_TICK),__ATOMIC_RELAXED);
    __atomic_store_n(&rv_raster_done,(code==RV_RASTER_SUCCESS) ? 1u : 2u,__ATOMIC_RELEASE);
}

static z62_u32 rv_raster_copy_timeout(z62_u32 dest,z62_u32 source,z62_u32 source_pitch,
                                       z62_u32 dest_pitch,z62_u32 width,z62_u32 rows,
                                       z62_u32 timeout_ticks)
{
    rv_queue_state=RH_WORD(RV_RASTER_QUEUE+0x20u);
    if((int)rv_queue_state<=0) return 0x3301;
    z62_u32 lock_start=RH_WORD(RV_TICK);
    if(!RH_CALL(RV_NEF_SEM_TAKE,int,z62_u32)(RV_RASTER_LOCK)) return 0x3302;
    rv_dma_lock_ticks+=RH_WORD(RV_TICK)-lock_start;
    rv_raster.format=1;
    rv_raster.src_pitch=(unsigned short)source_pitch;
    rv_raster.dst_pitch=(unsigned short)dest_pitch;
    rv_raster.width=(unsigned short)width;
    rv_raster.rows=(unsigned short)rows;
    rv_raster.padding=0;
    rv_raster.source=source;
    rv_raster.dest=dest;
    for(z62_u32 i=0;i<5;++i) rv_raster.options[i]=0;
    for(z62_u32 i=0;i<7;++i) rv_raster_msg[i]=0;
    rv_raster_msg[3]=(z62_u32)rv_raster_complete;
    rv_raster_msg[4]=RV_RASTER_OPCODE;
    rv_raster_msg[5]=(z62_u32)&rv_raster;
    rv_raster_msg[6]=0;
    __atomic_store_n(&rv_raster_callback_tick,0u,__ATOMIC_RELAXED);
    __atomic_store_n(&rv_raster_done,0u,__ATOMIC_RELEASE);
    rv_dma_hw_before=(RH_WORD(0x20070010u)&0xffffu)|((RH_WORD(0x20070050u)&0xffffu)<<16);
    rv_dma_hw_change_tick=rv_dma_hw_change_regs=0;
    rv_dma_hw_done_tick=rv_dma_hw_done_regs=0;
    __asm__ volatile("dmb sy" ::: "memory");
    z62_u32 start=RH_WORD(RV_TICK);
    RH_CALL(RV_RASTER_POST,void,void *)(rv_raster_msg);
    rv_dma_post_tick=RH_WORD(RV_TICK);
    while(__atomic_load_n(&rv_raster_done,__ATOMIC_ACQUIRE)==0u) {
        z62_u32 now=RH_WORD(RV_TICK);
        if((z62_u32)(now-start)>=timeout_ticks) break;
        RH_CALL(0x103dec95,void,z62_u32)(1);
        z62_u32 hw=(RH_WORD(0x20070010u)&0xffffu)|((RH_WORD(0x20070050u)&0xffffu)<<16);
        if(!rv_dma_hw_change_tick && hw!=rv_dma_hw_before) {
            rv_dma_hw_change_tick=RH_WORD(RV_TICK);
            rv_dma_hw_change_regs=hw;
        } else if(rv_dma_hw_change_tick && !rv_dma_hw_done_tick) {
            z62_u32 low_changed=(rv_dma_hw_before&0xffffu)!=(rv_dma_hw_change_regs&0xffffu);
            z62_u32 high_changed=(rv_dma_hw_before>>16)!=(rv_dma_hw_change_regs>>16);
            if((!low_changed || (hw&3u)==2u) && (!high_changed || ((hw>>16)&3u)==2u)) {
                rv_dma_hw_done_tick=RH_WORD(RV_TICK);
                rv_dma_hw_done_regs=hw;
            }
        }
    }
    rv_dma_ticks=RH_WORD(RV_TICK)-start;
    RH_CALL(RV_NEF_SEM_GIVE,void,z62_u32)(RV_RASTER_LOCK);
    z62_u32 done=__atomic_load_n(&rv_raster_done,__ATOMIC_ACQUIRE);
    return done==1u ? 0 : (done==2u ? 0x3303 : 0x3304);
}

static z62_u32 rv_raster_copy(z62_u32 dest,z62_u32 source,z62_u32 source_pitch,
                               z62_u32 dest_pitch,z62_u32 width,z62_u32 rows)
{
    return rv_raster_copy_timeout(dest,source,source_pitch,dest_pitch,width,rows,48000u*100u);
}

static z62_u32 rv_sample_address(z62_u32 source,z62_u32 index);



#if Z62_RAW12_VIDEO_WIDE_DMA
static z62_u32 rv_wide_validate(z62_u32 dest,z62_u32 source)
{
    const z62_u32 rows[5]={0u,rv_height/4u,rv_height/2u,3u*rv_height/4u,rv_height-1u};
    const z62_u32 byte_x=rv_crop_x*12u/8u;
    const z62_u32 offsets[2]={0u,rv_width*12u/8u-64u};
    for(z62_u32 i=0;i<5u;++i) {
        for(z62_u32 j=0;j<2u;++j) {
            z62_u32 s=source+(rv_crop_y+rows[i])*rv_input_pitch+byte_x+offsets[j];
            z62_u32 c=dest+rows[i]*rv_input_pitch+byte_x+offsets[j];
            RH_CALL(0x1034bde9,void,void *,z62_u32)((unsigned char *)s,64);
            RH_CALL(0x1034bde9,void,void *,z62_u32)((unsigned char *)c,64);
            for(z62_u32 k=0;k<64u;++k)
                if(RH_BYTE(s+k)!=RH_BYTE(c+k)) return 0;
        }
    }
    return 1;
}
#endif

static z62_u32 rv_sample_address(z62_u32 source,z62_u32 index)
{
    const z62_u32 rows[3]={rv_crop_y,rv_crop_y+rv_height/2u,rv_crop_y+rv_height-1u};
    const z62_u32 byte_x=rv_crop_x*12u/8u;
    const z62_u32 last=(byte_x+rv_width*12u/8u-64u)&~31u;
    const z62_u32 cols[2]={byte_x,last};
    return source+rows[index/2u]*raw12_single_pitch+cols[index&1u];
}

static void rv_sample_save(z62_u32 source)
{
    for(z62_u32 i=0;i<6u;++i) {
        z62_u32 addr=rv_sample_address(source,i);
        RH_CALL(0x1034bde9,void,void *,z62_u32)((unsigned char *)addr,64);
        for(z62_u32 j=0;j<64;++j) rv_sample[i][j]=RH_BYTE(addr+j);
    }
}

static z62_u32 rv_sample_check(z62_u32 source)
{
    for(z62_u32 i=0;i<6u;++i) {
        z62_u32 addr=rv_sample_address(source,i);
        RH_CALL(0x1034bde9,void,void *,z62_u32)((unsigned char *)addr,64);
        for(z62_u32 j=0;j<64;++j) if(RH_BYTE(addr+j)!=rv_sample[i][j]) return 0;
    }
    return 1;
}

#if Z62_RAW12_VIDEO
static z62_u32 rv_hash_sample(z62_u32 hash,z62_u32 sample)
{
    RH_CALL(0x1034bde9,void,void *,z62_u32)((unsigned char *)sample,64);
    for(z62_u32 j=0;j<64;++j) hash=(hash^RH_BYTE(sample+j))*16777619u;
    return hash;
}

static z62_u32 rv_source_hash(z62_u32 frame)
{
    z62_u32 hash=2166136261u;
    const z62_u32 rows[3]={rv_height/4u,rv_height/2u,3u*rv_height/4u};
    const z62_u32 crop_byte_x=rv_crop_x*12u/8u;
    for(z62_u32 i=0;i<3;++i) {
        z62_u32 sample=frame+(rv_crop_y+rows[i])*rv_input_pitch+crop_byte_x+256u*(i+1u);
        hash=rv_hash_sample(hash,sample);
    }
    return hash;
}

static z62_u32 rv_copy_hash(z62_u32 copy,z62_u32 byte_x)
{
    z62_u32 hash=2166136261u;
    const z62_u32 rows[3]={rv_height/4u,rv_height/2u,3u*rv_height/4u};
    for(z62_u32 i=0;i<3;++i) {
        z62_u32 sample=copy+rows[i]*rv_input_pitch+byte_x+256u*(i+1u);
        hash=rv_hash_sample(hash,sample);
    }
    return hash;
}

static z62_u32 rv_hash_one(z62_u32 sample)
{
    return rv_hash_sample(2166136261u,sample);
}

static z62_u32 __attribute__((unused)) rv_source_sample_hash(z62_u32 frame,z62_u32 index)
{
    const z62_u32 row=(index+1u)*rv_height/4u;
    const z62_u32 sample=frame+(rv_crop_y+row)*rv_input_pitch+rv_crop_x*12u/8u+256u*(index+1u);
    return rv_hash_one(sample);
}

static z62_u32 __attribute__((unused)) rv_copy_sample_hash(z62_u32 copy,z62_u32 index,z62_u32 byte_x)
{
    const z62_u32 row=(index+1u)*rv_height/4u;
    const z62_u32 sample=copy+row*rv_input_pitch+byte_x+256u*(index+1u);
    return rv_hash_one(sample);
}
#endif

static void rv_callback(z62_u32 code,z62_u32 context)
{
    if(context>=RV_SLOTS) return;
    (void)code;
    rv_length[context]=rv_desc[context][25];
    rv_encode_ticks=RH_WORD(RV_TICK)-rv_start_tick[context];
    rv_slot_ready_wait[context]=RH_WORD(RV_TICK);
#if Z62_RAW12_VIDEO_SOURCE_TRACE
    struct rv_source_capture *trace=rv_slot_trace[context];
    if(trace) {
        trace->callback_tick=rv_slot_ready_wait[context];
        trace->callback_code=code;
        trace->encoded_bytes=rv_length[context];
        trace->stages|=RV_TRACE_CALLBACK;
    }
#endif
    __asm__ volatile("dmb sy" ::: "memory");
    rv_state_set(context,RV_READY);
}

static void rv_fill_job(z62_u32 slot,z62_u32 source)
{
    static const z62_u32 codes[15]={
        0x3c00,0x3800,0x3000,0x2000,0x1000,0,0x1800,0x2800,
        0x3400,0x3a00,0x3e00,0x3f00,0x3f80,0,0
    };
    static const z62_u32 lengths[15]={5,5,4,3,3,2,3,3,4,5,6,7,7,0,0};
    z62_u32 *d=rv_desc[slot];
    for(z62_u32 i=0;i<27;++i) d[i]=0;
    d[0]=0x00020001;
    d[1]=rv_width;
    d[2]=rv_height;
    d[4]=0x11;
    d[5]=0x200;
    d[6]=(z62_u32)codes;
    d[7]=(z62_u32)lengths;
    d[8]=rv_capacity;
    d[16]=source;
    d[17]=rv_input_pitch;
    d[18]=(z62_u32)rv_output[slot];
    d[19]=rv_output_pitch;
    d[20]=RV_MODE0_CONTROL;
    z62_u32 *r=rv_request[slot];
    for(z62_u32 i=0;i<7;++i) r[i]=0;
    r[3]=(z62_u32)rv_callback;
    r[4]=RV_OPCODE;
    r[5]=(z62_u32)d;
    r[6]=slot;
    rv_start_tick[slot]=RH_WORD(RV_TICK);
}

static z62_u32 rv_submit(z62_u32 slot)
{
    if((int)RH_WORD(RV_NEF_QUEUE+0x20u)<=0) return 0x3106;
    if(!RH_CALL(RV_NEF_SEM_TAKE,int,z62_u32)(RV_NEF_LOCK)) return 0x3107;
#if Z62_RAW12_VIDEO_SOURCE_TRACE
    struct rv_source_capture *trace=rv_slot_trace[slot];
    if(trace) {
        trace->submit_tick=RH_WORD(RV_TICK);
        trace->stages|=RV_TRACE_SUBMIT;
    }
#endif
    rv_state_set(slot,RV_ENCODING);
    __asm__ volatile("dmb sy" ::: "memory");
    RH_CALL(RV_NEF_POST,void,void *)(rv_request[slot]);
    RH_CALL(RV_NEF_SEM_GIVE,void,z62_u32)(RV_NEF_LOCK);
    return 0;
}

static z62_u32 rv_file_seq;
static z62_u32 rv_file_seq_loaded,rv_file_seq_saved;

static int rv_open_unique(void)
{
    if(!rv_file_seq_loaded) {
        rv_file_seq_loaded=1;
        z62_u32 saved=z62_user_config_get(Z62_RAW12_FILE_SEQ_CONFIG_KEY,0u);
        if(saved && saved<1000u) {
            rv_file_seq=saved;
            rv_file_seq_saved=saved;
        }
    }
    /* Mode 0: A then B (legacy), 1: A only (CFB), 2: B only (SD). */
    char path[16]={'A',':','\\','Z','6','2','V','0','0','0','.','Z','R','V',0,0};
    z62_u32 mode=z62_raw12_volume_mode();
    rv_open_a_fail=0;
    rv_diag_exists_ticks=rv_diag_open_ticks=rv_diag_exists_calls=rv_diag_open_calls=0;
    z62_u32 n=rv_file_seq;
    for(z62_u32 attempt=0;attempt<1000;++attempt,++n) {
        path[7]=(unsigned char)('0'+n/100%10);
        path[8]=(unsigned char)('0'+n/10%10);
        path[9]=(unsigned char)('0'+n%10);
        for(z62_u32 pass=0;pass<2u;++pass) {
            if(mode && pass) break;
            z62_u32 volume=(mode==1u) ? 0u : (mode==2u) ? 1u : pass;
            path[0]=volume ? 'B' : 'A';
            z62_u32 t0=RH_WORD(RV_TICK);
            z62_u32 exists=raw12_export_exists(path);
            rv_diag_exists_ticks+=RH_WORD(RV_TICK)-t0;
            ++rv_diag_exists_calls;
            if(exists) { if(!volume) rv_open_a_fail|=2u; continue; }
            t0=RH_WORD(RV_TICK);
            int file=RH_CALL(0x105c1897,int,const char *,z62_u32)(path,0);
            rv_diag_open_ticks+=RH_WORD(RV_TICK)-t0;
            ++rv_diag_open_calls;
            if(file>=0) { rv_open_volume=volume; rv_file_index=n%1000u; rv_file_seq=n+1; return file; }
            if(!volume) rv_open_a_fail|=1u;
        }
    }
    return -1;
}

static z62_u32 rv_wb_sample(struct z62_white_balance *wb)
{
    z62_u32 first=RH_WORD(0x20380708u),second=RH_WORD(0x2038070cu);
    z62_ei_logical_wb(&first,&second);
    return z62_white_balance_from_regs(wb,first,second);
}

static z62_u32 rv_write_header(void)
{
    raw12_write_trace_context(1u,0xffffffffu,0xffffffffu);
#if Z62_RAW12_VIDEO_ZRV13
    z62_u32 *header=rv_page;
    const z62_u32 header_bytes=RV_PAGE_BYTES;
#else
    _Alignas(64) z62_u32 header[16];
    const z62_u32 header_bytes=sizeof(header);
#endif
    for(z62_u32 i=0;i<header_bytes/4u;++i) header[i]=0;
    header[0]=RV_FILE_MAGIC;
    header[1]=Z62_RAW12_VIDEO_ZRV13 ? 13u : 1u;
    header[2]=Z62_TARGET;
    header[3]=64;
    header[4]=raw12_single_width;
    header[5]=raw12_single_height;
    header[6]=raw12_single_pitch;
    header[7]=12;
    header[8]=raw12_single_fps_numerator ? raw12_single_fps_numerator : 25;
    header[9]=raw12_single_fps_denominator ? raw12_single_fps_denominator : 1;
    header[10]=Z62_RAW12_VIDEO_ZRV13 ? 0x02010100u : 0u;
    header[11]=rv_width;
    header[12]=rv_height;
    header[13]=rv_crop_x;
    header[14]=rv_crop_y;
    header[15]=rv_bit_depth;
#if Z62_RAW12_VIDEO_ZRV13
    if(rv_wb_initial_valid)
        z62_white_balance_write(header+Z62_WHITE_BALANCE_HEADER_WORD,&rv_wb_initial);
    z62_ei_header_record(header+Z62_EI_HEADER_WORD);
#endif
    return raw12_export_write(rv_file,header,header_bytes);
}

#if Z62_RAW12_VIDEO_ZRV13
#if Z62_RAW12_VIDEO_AUDIO
#include "raw12_video_pcm.h"
#endif
static z62_u32 rv_flush_stats(void)
{
    if(!rv_stats_count) return 0;
    z62_u32 count=rv_stats_count<RV_STATS_GROUP ? rv_stats_count : RV_STATS_GROUP;
    z62_u32 lead=0,samples=0,status=1;
    z62_u32 *page=rv_page;
#if Z62_RAW12_VIDEO_AUDIO
    page=rv_pcm_group(count,&lead,&samples,&status);
#endif
    z62_u32 used=16u+3u*count+samples;
    z62_u32 span=(4u*used+RV_PAGE_BYTES-1u)&~(RV_PAGE_BYTES-1u);
    for(z62_u32 i=0;i<16u;++i) page[i]=0;
    for(z62_u32 i=used;i<span/4u;++i) page[i]=0;
    page[0]=0x3156415au;
    page[1]=64;
    page[2]=span;
    page[3]=rv_written-rv_stats_count;
    page[4]=count;
    page[5]=lead;
    page[6]=samples;
    page[7]=status;
    page[8]=48000;
    page[9]=2;
    page[10]=16;
    for(z62_u32 i=0;i<count;++i)
        for(z62_u32 j=0;j<3;++j) page[16u+3u*i+j]=rv_stats[i][j];
    raw12_write_trace_context(4u,0xffffffffu,0xffffffffu);
    z62_u32 result=raw12_export_write(rv_file,page,span);
    if(!result) {
        rv_stats_count-=count;
        for(z62_u32 i=0;i<rv_stats_count;++i)
            for(z62_u32 j=0;j<3;++j) rv_stats[i][j]=rv_stats[i+count][j];
    }
    return result;
}

static z62_u32 rv_service_stats(void)
{
#if Z62_RAW12_VIDEO_AUDIO
    rv_pcm_poll(0);
    if(rv_stats_count<RV_STATS_CAPACITY &&
       (rv_stats_count<RV_STATS_GROUP || !rv_pcm_ready(RV_STATS_GROUP))) return 0;
#else
    if(rv_stats_count<RV_STATS_GROUP) return 0;
#endif
    return rv_flush_stats();
}

static z62_u32 rv_write_stream_record(void *packet,z62_u32 span,z62_u32 ordinal,z62_u32 slot,z62_u32 depth)
{
    if(rv_write_failed) return 1;
    if(rv_service_stats()) {
        rv_write_failed=1;
        return 1;
    }
    z62_u32 start=RH_WORD(RV_TICK);
    raw12_write_trace_context(3u,ordinal,slot);
    z62_u32 result=raw12_export_write(rv_file,packet,span);
    if(result) {
        rv_write_failed=1;
        return result;
    }
    z62_u32 elapsed_ms=(RH_WORD(RV_TICK)-start)/48000u;
#if Z62_RAW12_VIDEO_COALESCE_GAPS
    for(z62_u32 g=0;g<rv_stats_gap_pages;++g) {
        z62_u32 *grow=rv_stats[rv_stats_count++];
        grow[0]=start/48000u;
        grow[1]=0;
        grow[2]=1;
        ++rv_written;
    }
#endif
    z62_u32 *row=rv_stats[rv_stats_count++];
    row[0]=start/48000u;
    row[1]=elapsed_ms;
    row[2]=depth>3u ? 3u : depth;
    rv_stats_total_ms+=elapsed_ms;
    if(elapsed_ms>rv_stats_max_ms) rv_stats_max_ms=elapsed_ms;
    ++rv_written;
    return 0;
}

static z62_u32 rv_write_missing(z62_u32 ordinal)
{
    if(rv_write_failed) return 1;
    if(rv_service_stats()) {
        rv_write_failed=1;
        return 1;
    }
    for(z62_u32 i=0;i<RV_PAGE_BYTES/4u;++i) rv_page[i]=0;
    rv_page[0]=RV_FRAME_MAGIC;
    rv_page[1]=64;
    rv_page[3]=ordinal;
    rv_page[15]=3;
    return rv_write_stream_record(rv_page,RV_PAGE_BYTES,ordinal,0xffffffffu,1);
}
#endif

static z62_u32 rv_write_packet(z62_u32 slot)
{
    z62_u32 start=RH_WORD(RV_TICK);
#if Z62_RAW12_VIDEO_COALESCE_GAPS
    z62_u32 gap_pages=rv_gap_write_pages;
    rv_gap_write_pages=0;
#endif
    z62_u32 queued=rv_slot_ready_wait[slot] ? start-rv_slot_ready_wait[slot] : 0;
    rv_ready_wait_total+=queued;
    if(queued>rv_ready_wait_max) rv_ready_wait_max=queued;
    if(!rv_length[slot] || rv_length[slot]>rv_capacity) return 1;
#if Z62_RAW12_VIDEO_ZRV13
    if(rv_write_failed) return 1;
    z62_u32 ordinal=rv_ordinal[slot]-rv_first_written_ordinal+1u;
#if Z62_RAW12_VIDEO_COALESCE_GAPS
    if(ordinal!=rv_written+gap_pages+1u) return 1;
#else
    if(ordinal!=rv_written+1u) return 1;
#endif
    z62_u32 *packet=(z62_u32 *)(rv_output[slot]-64u);
#else
    _Alignas(64) z62_u32 packet[16];
#endif
    RH_CALL(0x1034bde9,void,void *,z62_u32)(rv_output[slot],rv_length[slot]);
    for(z62_u32 i=0;i<16;++i) packet[i]=0;
    packet[0]=RV_FRAME_MAGIC;
    packet[1]=64;
    packet[2]=rv_length[slot];
    packet[3]=rv_ordinal[slot];
    packet[4]=(z62_u32)rv_input[slot];
    packet[5]=rv_start_tick[slot];
    packet[6]=0;
    packet[7]=0;
#if Z62_RAW12_VIDEO_ZRV13
    packet[3]=ordinal;
    if(rv_wb_slot_valid[slot] &&
       (!rv_wb_emitted_valid || !z62_white_balance_equal(&rv_wb_slot[slot],&rv_wb_emitted))) {
        z62_white_balance_write(packet+Z62_WHITE_BALANCE_FRAME_WORD,&rv_wb_slot[slot]);
    }
    packet[15]=1;
    z62_u32 size=64u+rv_length[slot];
    z62_u32 span=(size+RV_PAGE_BYTES-1u)&~(RV_PAGE_BYTES-1u);
    unsigned char *bytes=(unsigned char *)packet;
    for(z62_u32 i=size;i<span;++i) bytes[i]=0;
    unsigned char *write_bytes=bytes;
    z62_u32 write_span=span;
#if Z62_RAW12_VIDEO_COALESCE_GAPS
    rv_stats_gap_pages=gap_pages;
    if(rv_stats_gap_pages) {
        write_bytes=bytes-rv_stats_gap_pages*RV_PAGE_BYTES;
        write_span=span+rv_stats_gap_pages*RV_PAGE_BYTES;
        for(z62_u32 g=0;g<rv_stats_gap_pages;++g) {
            z62_u32 *gap=(z62_u32 *)(write_bytes+g*RV_PAGE_BYTES);
            for(z62_u32 i=0;i<RV_PAGE_BYTES/4u;++i) gap[i]=0;
            gap[0]=RV_FRAME_MAGIC;
            gap[1]=64;
            gap[3]=rv_written+g+1u;
            gap[15]=3;
        }
    }
#endif
    z62_u32 depth=1;
    for(z62_u32 i=0;i<RV_SLOTS;++i) {
        z62_u32 state=__atomic_load_n(&rv_state[i],__ATOMIC_ACQUIRE);
        if(i!=slot && state==RV_READY) ++depth;
    }
#if Z62_RAW12_VIDEO
    struct rv_source_capture *trace=rv_slot_trace[slot];
    z62_u32 card_before=rv_card_write_total_ticks, clean_before=rv_card_clean_total_ticks;
    if(trace) trace->write_begin=RH_WORD(RV_TICK);
#if Z62_RAW12_VIDEO_QUEUE_TRACE
    z62_u32 queue_before=0;
    for(z62_u32 i=0;i<RV_SLOTS;++i) {
        z62_u32 state=__atomic_load_n(&rv_state[i],__ATOMIC_ACQUIRE);
        if(state==RV_READY || state==RV_WRITING) ++queue_before;
    }
    if(trace) trace->write_queue_before=queue_before;
#endif
#endif
    z62_u32 result=rv_write_stream_record(write_bytes,write_span,ordinal,slot,depth);
#if Z62_RAW12_VIDEO_COALESCE_GAPS
    rv_stats_gap_pages=0;
#endif
    if(!result && rv_wb_slot_valid[slot] &&
       (!rv_wb_emitted_valid || !z62_white_balance_equal(&rv_wb_slot[slot],&rv_wb_emitted))) {
        rv_wb_emitted=rv_wb_slot[slot];
        rv_wb_emitted_valid=1;
    }
#if Z62_RAW12_VIDEO_SOURCE_TRACE
    if(trace) {
#if Z62_RAW12_VIDEO_QUEUE_TRACE
        z62_u32 queue_after=0;
        for(z62_u32 i=0;i<RV_SLOTS;++i) {
            z62_u32 state=__atomic_load_n(&rv_state[i],__ATOMIC_ACQUIRE);
            if(state==RV_READY || state==RV_WRITING) ++queue_after;
        }
        trace->write_queue_after=queue_after;
#endif
        trace->write_end=RH_WORD(RV_TICK);
        trace->write_result=result;
        trace->card_ticks=rv_card_write_total_ticks-card_before;
        trace->clean_ticks=rv_card_clean_total_ticks-clean_before;
        trace->stages|=RV_TRACE_WRITE;
    }
#endif
#else
    raw12_write_trace_context(2u,rv_ordinal[slot],slot);
    z62_u32 result=raw12_export_write(rv_file,packet,sizeof(packet));
    if(!result) {
        raw12_write_trace_context(3u,rv_ordinal[slot],slot);
        result=raw12_export_write(rv_file,rv_output[slot],rv_length[slot]);
    }
#endif
    rv_write_ticks=RH_WORD(RV_TICK)-start;
    rv_slot_ready_wait[slot]=0;
    ++rv_writer_frames;
    rv_writer_total_ticks+=rv_write_ticks;
    if(rv_write_ticks>rv_writer_max_ticks) rv_writer_max_ticks=rv_write_ticks;
    return result;
}

static z62_u32 rv_write_footer(void)
{
#if Z62_RAW12_VIDEO_ZRV13
    if(rv_write_failed) return 1;
#if Z62_RAW12_VIDEO_AUDIO
    rv_pcm_poll(1);
#endif
    while(rv_stats_count) if(rv_flush_stats()) return 1;
    for(z62_u32 i=0;i<16;++i) rv_page[i]=0;
    rv_page[0]=RV_END_MAGIC;
    rv_page[1]=64;
    rv_page[2]=rv_error ? 6u : 2u;
    rv_page[3]=rv_page[4]=rv_written;
    rv_page[11]=rv_stats_total_ms;
    rv_page[12]=rv_stats_max_ms;
#if Z62_RAW12_VIDEO_AUDIO
    rv_page[13]=rv_pcm.emitted;
    rv_page[14]=rv_pcm.partial;
#endif
#if Z62_RAW12_VIDEO_MXIC_TEST
    _Alignas(64) z62_u32 mxic_diag[RV_PAGE_BYTES/4u];
    for(z62_u32 i=0;i<RV_PAGE_BYTES/4u;++i) mxic_diag[i]=0;
    mxic_diag[0]=0x3144584du;
    mxic_diag[1]=64u;
    mxic_diag[2]=RV_PAGE_BYTES;
    mxic_diag[3]=1u;
    mxic_diag[4]=RV_SLOTS;
    mxic_diag[5]=rv_mxic_calls;
    mxic_diag[6]=rv_mxic_hd_calls;
    mxic_diag[7]=rv_mxic_control_nonvideo;
    mxic_diag[8]=rv_mxic_write_samples;
    mxic_diag[9]=rv_mxic_write_hd_samples;
#if Z62_RAW12_VIDEO_HPLUS_TABLE
    mxic_diag[27]=0x32504c48u;
    mxic_diag[28]=RV_HPLUS_MODE_INDEX;
    mxic_diag[29]=rv_hplus_table_applied;
    mxic_diag[30]=rv_hplus_block_pointer;
    mxic_diag[39]=rv_hplus_block_valid;
    for(z62_u32 i=0;i<4u;++i) {
        mxic_diag[31u+i]=rv_hplus_before[i];
        mxic_diag[35u+i]=rv_hplus_after[i];
    }
    for(z62_u32 i=0;i<9u;++i) mxic_diag[40u+i]=rv_hplus_entry[i];
    for(z62_u32 i=0;i<RV_HPLUS_BLOCK_WORDS;++i) mxic_diag[64u+i]=rv_hplus_block[i];
#endif
    for(z62_u32 i=0;i<4u;++i) {
        mxic_diag[10u+i]=rv_mxic_first[i];
        mxic_diag[14u+i]=rv_mxic_last[i];
        mxic_diag[18u+i]=rv_mxic_write_before[i];
        mxic_diag[22u+i]=rv_mxic_write_after[i];
    }
#if Z62_RAW12_VIDEO_MXIC_WINDOW
    mxic_diag[256]=0x314d5857u;
    mxic_diag[257]=rv_mxic_win.checked;
    mxic_diag[258]=rv_mxic_win.windows;
    mxic_diag[259]=rv_mxic_win.confirmed;
    mxic_diag[260]=rv_mxic_win.handoffs;
    mxic_diag[261]=rv_mxic_win.faults;
    mxic_diag[262]=rv_mxic_win.restored;
    mxic_diag[263]=rv_mxic_win.disabled;
    mxic_diag[264]=rv_mxic_win.bytes;
    mxic_diag[265]=rv_mxic_win.ms;
    mxic_diag[266]=rv_mxic_win.submits;
    for(z62_u32 i=0;i<4u;++i) {
        mxic_diag[267u+i]=rv_mxic_win.first[i];
        mxic_diag[271u+i]=rv_mxic_win.last[i];
    }
    mxic_diag[275]=rv_mxic_win.probe_done;
    mxic_diag[276]=rv_mxic_win.probe_hits;
    mxic_diag[277]=rv_mxic_win.controller;
    mxic_diag[278]=rv_mxic_win.slot;
    mxic_diag[279]=rv_mxic_win.slot_off;
    mxic_diag[280]=rv_mxic_win.mode;
    mxic_diag[281]=rv_mxic_win.active_calls;
    mxic_diag[282]=rv_mxic_win.accepted;
    mxic_diag[283]=rv_mxic_win.rej_caller;
    mxic_diag[284]=rv_mxic_win.rej_event;
    mxic_diag[285]=rv_mxic_win.rej_stack;
    mxic_diag[286]=rv_mxic_win.inside;
    mxic_diag[287]=rv_mxic_win.last_caller;
    mxic_diag[288]=rv_mxic_win.last_bytes;
    mxic_diag[289]=rv_mxic_win.last_address;
    mxic_diag[290]=rv_mxic_win.last_event;
    mxic_diag[291]=rv_mxic_win.last_status;
#endif
    raw12_write_trace_context(4u,0xffffffffu,0xffffffffu);
    if(raw12_export_write(rv_file,mxic_diag,sizeof(mxic_diag))) return 1;
#endif
    raw12_write_trace_context(4u,0xffffffffu,0xffffffffu);
    return raw12_export_write(rv_file,rv_page,64);
#else
    _Alignas(64) z62_u32 footer[16];
    for(z62_u32 i=0;i<16;++i) footer[i]=0;
    footer[0]=RV_END_MAGIC;
    footer[1]=rv_file_index;
    footer[3]=rv_produced;
    footer[4]=rv_written;
    footer[6]=rv_dropped;
    footer[7]=rv_dma_ok;
    footer[8]=rv_dma_fail;
    footer[9]=rv_sample_fail;
    footer[10]=rv_last_rc;
    footer[11]=rv_queue_state;
    footer[12]=rv_dma_ticks;
    footer[13]=rv_encode_ticks;
    footer[14]=rv_write_ticks;
    footer[5]=rv_open_a_fail;
    footer[15]=rv_open_volume;
    _Alignas(64) z62_u32 diag[192];
    for(z62_u32 i=0;i<192;++i) diag[i]=0;
    diag[0]=0x31474452u;
    diag[1]=2;
    diag[2]=RV_SLOTS;
    diag[3]=rv_slot_full_events;
    diag[4]=rv_slot_full_ticks;
    diag[5]=rv_slot_full_max_ticks;
    diag[6]=rv_slot_max_occupied;
    diag[7]=rv_writer_frames;
    diag[8]=rv_ready_wait_total;
    diag[9]=rv_ready_wait_max;
    diag[10]=rv_card_write_calls;
    diag[11]=rv_card_write_bytes;
    diag[12]=rv_card_clean_total_ticks;
    diag[13]=rv_card_clean_max_ticks;
    diag[14]=rv_card_write_total_ticks;
    diag[15]=rv_card_write_max_ticks;
    diag[16]=rv_card_write_failures;
    diag[17]=rv_card_write_buckets[0];
    diag[18]=rv_card_write_buckets[1];
    diag[19]=rv_card_write_buckets[2];
    diag[20]=rv_card_write_buckets[3];
    diag[21]=rv_writer_total_ticks;
    diag[22]=rv_writer_max_ticks;
    diag[23]=rv_error;
    diag[24]=rv_dma_ok;
    diag[25]=rv_dma_fail;
    diag[26]=rv_sample_fail;
    diag[27]=rv_last_rc;
    diag[28]=rv_queue_state;
    diag[29]=rv_dma_ticks;
    diag[30]=rv_encode_ticks;
    diag[31]=rv_write_ticks;
    diag[32]=0x34544752u;
    diag[33]=3;
    diag[34]=rv_write_trace_count;
    diag[35]=rv_write_trace_next;
    z62_u32 trace_start=rv_write_trace_count==12u ? rv_write_trace_next : 0u;
    for(z62_u32 i=0;i<12;++i) {
        z62_u32 source=(trace_start+i)%12u;
        for(z62_u32 field=0;field<9;++field)
            diag[36u+i*9u+field]=rv_write_trace[source][field];
    }
    for(z62_u32 stage=0;stage<5;++stage)
        for(z62_u32 field=0;field<8;++field)
            diag[144u+stage*8u+field]=rv_write_stage_stats[stage][field];
#if Z62_RAW12_VIDEO_MXIC_TEST
    diag[184]=0x3143494du;
    diag[185]=2u;
    diag[186]=rv_mxic_calls;
    diag[187]=rv_mxic_hd_calls;
    diag[188]=rv_mxic_control_nonvideo;
    diag[189]=rv_mxic_write_samples;
    diag[190]=rv_mxic_write_hd_samples;
    for(z62_u32 i=0;i<4u;++i) {
        diag[191u+i]=rv_mxic_first[i];
        diag[195u+i]=rv_mxic_last[i];
        diag[199u+i]=rv_mxic_write_before[i];
        diag[203u+i]=rv_mxic_write_after[i];
    }
#endif
    raw12_write_trace_context(4u,0xffffffffu,0xffffffffu);
    z62_u32 result=raw12_export_write(rv_file,footer,sizeof(footer));
    if(!result) result=raw12_export_write(rv_file,diag,sizeof(diag));
    return result;
#endif
}

#if Z62_RAW12_VIDEO_SOURCE_TRACE_EXPORT || Z62_RAW12_VIDEO_MXIC_TEST
static void rv_start_diag_write(z62_u32 reason)
{
#if Z62_RAW12_VIDEO_SOURCE_TRACE_EXPORT
    _Alignas(64) z62_u32 data[17u+4u*RV_ALLOC_LOG_CAPACITY]={0x31535652u,2u,reason,rv_start_alloc_failure,
        RH_WORD(0x24070e00u),RH_WORD(0x24070e04u),RH_WORD(0x24070e0cu),
        RH_WORD(0x20380048u),RH_WORD(0x2038030cu),RH_WORD(0x20380300u),
        RH_WORD(0x20069a70u),RH_WORD(0x20069a74u),rv_active_slots,
        rv_frame_bytes,rv_capacity,rv_open_a_fail,rv_alloc_count};
    rv_copy_alloc_log(data+17);
#elif Z62_RAW12_VIDEO_MXIC_TEST
    _Alignas(64) z62_u32 data[24]={0x31535652u,3u,reason,
        RH_WORD(0x24070e00u),RH_WORD(0x24070e04u),RH_WORD(0x24070e0cu),
        RH_WORD(0x20380048u),RH_WORD(0x2038030cu),RH_WORD(0x20380300u),
        RH_WORD(0x203800a0u),RH_WORD(0x20069a70u),RH_WORD(0x20069a74u),
        RH_WORD(0x20012618u),RH_WORD(0x20012490u),RH_WORD(0x200124a0u),RH_WORD(0x20015010u),
        rv_width,rv_height,rv_crop_x,rv_crop_y,rv_frame_bytes,rv_capacity,rv_error};
#else
    (void)reason;
#endif
#if Z62_RAW12_VIDEO_SOURCE_TRACE_EXPORT || Z62_RAW12_VIDEO_MXIC_TEST
    char path[16]={'A',':','\\','R','V','S','0','0','0','.','B','I','N',0};
    for(z62_u32 attempt=0;attempt<1000u;++attempt) {
        z62_u32 n=rv_start_diag_seq++%1000u;
        path[6]=(char)('0'+n/100u);
        path[7]=(char)('0'+n/10u%10u);
        path[8]=(char)('0'+n%10u);
        z62_u32 occupied=0;
        for(z62_u32 volume=0;volume<2u;++volume) {
            path[0]=volume ? 'B' : 'A';
            if(raw12_export_exists(path)) { ++occupied; continue; }
            int file=RH_CALL(0x105c1897,int,const char *,z62_u32)(path,0);
            if(file<0) continue;
            z62_u32 result=raw12_export_write(file,data,sizeof(data));
            RH_CALL(0x105c1749,z62_u32,int)(file);
            if(!result) return;
        }
        if(!occupied) return;
    }
#endif
}
#endif

#if Z62_RAW12_VIDEO_WRITE_BENCH
static int rv_bench_open_unique(z62_u32 *index_out)
{
    char path[16]={'A',':','\\','Z','6','2','B','0','0','0','.','B','I','N',0,0};
    for(z62_u32 attempt=0;attempt<1000u;++attempt) {
        z62_u32 index=(rv_bench_file_seq+attempt)%1000u;
        path[0]=rv_open_volume ? 'B' : 'A';
        path[7]=(char)('0'+index/100u);
        path[8]=(char)('0'+index/10u%10u);
        path[9]=(char)('0'+index%10u);
        if(raw12_export_exists(path)) continue;
        int file=RH_CALL(0x105c1897,int,const char *,z62_u32)(path,0);
        if(file>=0) {
            rv_bench_file_seq=(index+1u)%1000u;
            *index_out=index;
            return file;
        }
    }
    return -1;
}

static void rv_write_bench_run(void)
{
    static const z62_u32 chunks[RV_BENCH_CASES]={RV_BENCH_CHUNK_SMALL,RV_BENCH_CHUNK_LARGE};
    rv_bench_start_tick=RH_WORD(RV_TICK);
    for(z62_u32 index=0;index<RV_BENCH_CASES;++index) {
        z62_u32 *record=rv_bench_records[index];
        for(z62_u32 field=0;field<16u;++field) record[field]=0;
        record[0]=index;
        record[1]=chunks[index];
        record[2]=RV_BENCH_CLEAN_CHUNK;
        record[3]=RV_BENCH_BYTES;
        record[15]=RH_WORD(RV_TICK);
    }
    rv_bench_allocation=RH_CALL(0x1034c1f1,void *,z62_u32,z62_u32)(RV_BENCH_BUF_BYTES+63u,0);
    if(!rv_bench_allocation) {
        for(z62_u32 i=0;i<RV_BENCH_CASES;++i) {
            for(z62_u32 field=0;field<16u;++field) rv_bench_records[i][field]=0;
            rv_bench_records[i][0]=i;
            rv_bench_records[i][1]=chunks[i];
            rv_bench_records[i][2]=RV_BENCH_CLEAN_CHUNK;
            rv_bench_records[i][3]=RV_BENCH_BYTES;
            rv_bench_records[i][7]=0x414c4c4fu;
        }
        return;
    }
    unsigned char *buffer=(unsigned char *)(((z62_u32)rv_bench_allocation+63u)&~63u);
    for(z62_u32 i=0;i<RV_BENCH_BUF_BYTES/4u;++i)
        ((z62_u32 *)buffer)[i]=i*0x9e3779b9u+0x62b00f13u;
    for(z62_u32 index=0;index<RV_BENCH_CASES;++index) {
        z62_u32 *record=rv_bench_records[index];
        record[15]=RH_WORD(RV_TICK);
        z62_u32 file_index=0;
        z62_u32 open_start=RH_WORD(RV_TICK);
        int file=rv_bench_open_unique(&file_index);
        record[5]=RH_WORD(RV_TICK)-open_start;
        record[9]=rv_open_volume ? 'B' : 'A';
        record[14]=file_index;
        if(file<0) {
            record[7]=0x4f50454eu;
            record[15]=RH_WORD(RV_TICK);
            break;
        }
        z62_u32 written=0,clean_calls=0,write_calls=0,result=0;
        z62_u32 clean_total=0,write_total=0;
        z62_u32 data_start=RH_WORD(RV_TICK);
        while(written<RV_BENCH_BYTES) {
            z62_u32 count=chunks[index];
            if(count>RV_BENCH_BYTES-written) count=RV_BENCH_BYTES-written;
            z62_u32 buffer_offset=written&(RV_BENCH_BUF_BYTES-1u);
            for(z62_u32 clean_offset=0;clean_offset<count;clean_offset+=RV_BENCH_CLEAN_CHUNK) {
                z62_u32 clean_count=count-clean_offset;
                if(clean_count>RV_BENCH_CLEAN_CHUNK) clean_count=RV_BENCH_CLEAN_CHUNK;
                z62_u32 clean_start=RH_WORD(RV_TICK);
                RH_CALL(0x1034bdad,void,void *,z62_u32)(buffer+buffer_offset+clean_offset,clean_count);
                clean_total+=RH_WORD(RV_TICK)-clean_start;
                ++clean_calls;
            }
            struct { z62_u32 kind; void *buffer; z62_u32 capacity; } request={1,buffer+buffer_offset,count};
            z62_u32 actual=0,write_start=RH_WORD(RV_TICK);
            result=RH_CALL(0x105c17e5,z62_u32,int,void *,z62_u32,z62_u32 *)(file,&request,count,&actual);
            write_total+=RH_WORD(RV_TICK)-write_start;
            ++write_calls;
            if(result || actual!=count) {
                if(!result) result=1u;
                break;
            }
            written+=actual;
        }
        z62_u32 data_end=RH_WORD(RV_TICK);
        z62_u32 close_start=data_end;
        z62_u32 close_result=RH_CALL(0x105c1749,z62_u32,int)(file);
        z62_u32 done=RH_WORD(RV_TICK);
        record[4]=data_end-data_start;
        record[6]=done-close_start;
        record[7]=result ? result : close_result;
        record[8]=written;
        record[10]=clean_total;
        record[11]=write_total;
        record[12]=write_calls;
        record[13]=clean_calls;
        record[15]=done;
        if(record[7]) break;
    }
    RH_CALL(0x1034c23f,void,void *)(rv_bench_allocation);
    rv_bench_allocation=0;
}
#endif

#if Z62_RAW12_VIDEO_SOURCE_TRACE_EXPORT
static void rv_source_trace_write(void)
{
    if(!rv_source_trace) return;
    char path[16]={'A',':','\\','Z','6','2','V','0','0','0','.','R','S','T',0,0};
    path[0]=rv_open_volume ? 'B' : 'A';
    path[7]=(char)('0'+rv_file_index/100u);
    path[8]=(char)('0'+rv_file_index/10u%10u);
    path[9]=(char)('0'+rv_file_index%10u);
    if(raw12_export_exists(path)) return;
    int file=RH_CALL(0x105c1897,int,const char *,z62_u32)(path,0);
    if(file<0) return;
    z62_u32 header[16]={0x31545352u,
        22u+(Z62_RAW12_VIDEO_QUEUE_TRACE ? 2u : 0u)+(Z62_RAW12_VIDEO_WRITE_BENCH ? 1u : 0u),
        sizeof(*rv_source_trace),rv_source_trace_count,rv_source_trace_overflow,
        48000000u,rv_frame_origin,rv_first_written_ordinal,rv_written,rv_produced,
        rv_dropped,rv_sample_fail,rv_file_index,rv_open_volume,rv_error,
        __atomic_load_n(&raw12_hook_frames,__ATOMIC_ACQUIRE)};
    unsigned char *bytes=(unsigned char *)rv_source_trace;
    for(z62_u32 i=0;i<sizeof(header);++i) bytes[i]=((const unsigned char *)header)[i];
    for(z62_u32 i=sizeof(header);i<sizeof(*rv_source_trace);++i) bytes[i]=0;
    z62_u32 *extra=(z62_u32 *)(bytes+sizeof(header));
    extra[0]=rv_active_slots;
    extra[1]=rv_start_alloc_failure;
    extra[2]=rv_alloc_count;
    rv_copy_alloc_log(extra+3);
#if Z62_RAW12_VIDEO_AUDIO
    extra[43]=0x314d4350u;
    extra[44]=rv_pcm.blocks;
    extra[45]=rv_pcm.emitted;
    extra[46]=rv_pcm.partial;
    extra[47]=rv_pcm.rejected;
    extra[48]=!!rv_pcm_owner;
#endif
#if Z62_RAW12_VIDEO_QUEUE_TRACE
    extra[49]=(ms_opens&0x7fffffffu)|(ms_installed?0x80000000u:0u);
    extra[50]=(ms_discarded_bytes&0x7fffffffu)|(ms_enabled?0x80000000u:0u);
#endif
    extra[51]=0x31544852u;
    extra[52]=rv_hook_template_core;
    extra[53]=rv_hook_template_priority;
    extra[54]=rv_hook_applied_core;
    extra[55]=rv_hook_applied_priority;
#if Z62_RAW12_VIDEO_WIDE_DMA
    extra[56]=rv_dma_wide_ok;
    extra[57]=rv_dma_wide_fail;
#else
    extra[56]=0;
    extra[57]=0;
#endif
    extra[58]=rv_diag_pcm_done;
    extra[59]=rv_diag_exists_ticks;
    extra[60]=rv_diag_open_ticks;
    extra[61]=rv_raster_ctx_ptr;
    extra[62]=rv_raster_ctx_flag;
    extra[63]=rv_raster_ctx_mask;
    extra[64]=rv_stop_cause;
    extra[65]=rv_diag_start_entry;
    extra[66]=rv_diag_alloc_done;
    extra[67]=rv_diag_open_done;
    extra[68]=rv_diag_header_done;
    extra[69]=rv_diag_close_entry;
    extra[70]=RH_WORD(RV_TICK);
    extra[71]=rv_source_trace_next;
    extra[72]=rv_last_frame;
    extra[73]=RH_BYTE(RH_MOVIE_ACTIVE);
    extra[74]=rv_diag_exists_calls;
    extra[75]=rv_diag_open_calls;
    z62_u32 trace_result=raw12_export_write(file,rv_source_trace,sizeof(*rv_source_trace));
    if(!trace_result && rv_source_trace_count) {
        z62_u32 start=rv_source_trace_count==RV_SOURCE_TRACE_CAPACITY ? rv_source_trace_next : 0u;
        z62_u32 first=RV_SOURCE_TRACE_CAPACITY-start;
        if(first>rv_source_trace_count) first=rv_source_trace_count;
        trace_result=raw12_export_write(file,&rv_source_trace[1u+start],first*sizeof(*rv_source_trace));
        if(!trace_result && rv_source_trace_count>first)
            trace_result=raw12_export_write(file,&rv_source_trace[1u],(rv_source_trace_count-first)*sizeof(*rv_source_trace));
    }
#if Z62_RAW12_VIDEO_WRITE_BENCH
    _Alignas(64) z62_u32 bench_header[16]={RV_BENCH_MAGIC,1u,16u,RV_BENCH_CASES,
        rv_open_volume,rv_file_index,RV_BENCH_BYTES,RV_BENCH_BUF_BYTES,RV_BENCH_CLEAN_CHUNK,
        rv_bench_start_tick,0u,0u,0u,0u,0u,~RV_BENCH_MAGIC};
    bench_header[10]=rv_bench_records[0][15];
    bench_header[11]=rv_bench_records[RV_BENCH_CASES-1u][15];
    bench_header[12]=rv_bench_records[0][7];
    bench_header[13]=rv_bench_records[1][7];
    z62_u32 bench_result=trace_result;
    if(!bench_result) bench_result=raw12_export_write(file,bench_header,sizeof(bench_header));
    if(!bench_result) bench_result=raw12_export_write(file,rv_bench_records,sizeof(rv_bench_records));
    if(bench_result) {
        char error_path[16]={'A',':','\\','Z','6','2','E','0','0','0','.','B','I','N',0,0};
        error_path[0]=rv_open_volume ? 'B' : 'A';
        error_path[7]=(char)('0'+rv_file_index/100u);
        error_path[8]=(char)('0'+rv_file_index/10u%10u);
        error_path[9]=(char)('0'+rv_file_index%10u);
        error_path[10]='.'; error_path[11]='E'; error_path[12]='R'; error_path[13]='R'; error_path[14]=0;
        if(!raw12_export_exists(error_path)) {
            int error_file=RH_CALL(0x105c1897,int,const char *,z62_u32)(error_path,0);
            if(error_file>=0) {
                _Alignas(64) z62_u32 error_record[4]={0x31525245u,1u,bench_result,RV_BENCH_MAGIC};
                raw12_export_write(error_file,error_record,sizeof(error_record));
                RH_CALL(0x105c1749,z62_u32,int)(error_file);
            }
        }
    }
#else
    (void)trace_result;
#endif
    RH_CALL(0x105c1749,z62_u32,int)(file);
}
#endif

#if Z62_RAW12_VIDEO_WRITE_BENCH
static void rv_release_bench_buffers(void)
{
    for(z62_u32 i=0;i<RV_SLOTS;++i) {
#if Z62_RAW12_VIDEO_CLASS_POOL && Z62_RAW12_VIDEO_LARGE_SLOTS
        if(rv_slot_carved[i]) {
            rv_slot_carved[i]=0;
            rv_input_class[i]=rv_output_class[i]=0;
            rv_input_handle[i]=rv_output_handle[i]=0;
            rv_input_allocation[i]=rv_output_allocation[i]=0;
            rv_input[i]=rv_output[i]=0;
            continue;
        }
#endif
        rv_free_slot_buffer(&rv_input_allocation[i],&rv_input_class[i],&rv_input_handle[i]);
        rv_free_slot_buffer(&rv_output_allocation[i],&rv_output_class[i],&rv_output_handle[i]);
        rv_input_allocation[i]=rv_output_allocation[i]=0;
        rv_input[i]=rv_output[i]=0;
    }
#if Z62_RAW12_VIDEO_CLASS_POOL && Z62_RAW12_VIDEO_LARGE_SLOTS
    rv_large_release();
#endif
#if Z62_RAW12_VIDEO_ZRV13
    if(rv_page_allocation) RH_CALL(0x1034c23f,void,void *)(rv_page_allocation);
    rv_page_allocation=0;
    rv_page=0;
#endif
}
#endif

static void rv_release(void)
{
#if Z62_RAW12_VIDEO_AUDIO
    rv_pcm_release();
#endif
#if Z62_RAW12_VIDEO
    if(rv_source_trace_allocation)
        RH_CALL(0x1034c23f,void,void *)(rv_source_trace_allocation);
    rv_source_trace_allocation=0;
    rv_source_trace=0;
#endif
    for(z62_u32 i=0;i<RV_SLOTS;++i) {
#if Z62_RAW12_VIDEO_CLASS_POOL && Z62_RAW12_VIDEO_LARGE_SLOTS
        if(rv_slot_carved[i]) {
            rv_slot_carved[i]=0;
            rv_input_class[i]=rv_output_class[i]=0;
            rv_input_handle[i]=rv_output_handle[i]=0;
            rv_input_allocation[i]=rv_output_allocation[i]=0;
            rv_input[i]=rv_output[i]=0;
            continue;
        }
#endif
        rv_free_slot_buffer(&rv_input_allocation[i],&rv_input_class[i],&rv_input_handle[i]);
        rv_free_slot_buffer(&rv_output_allocation[i],&rv_output_class[i],&rv_output_handle[i]);
        rv_input_allocation[i]=rv_output_allocation[i]=0;
        rv_input[i]=rv_output[i]=0;
    }
#if Z62_RAW12_VIDEO_CLASS_POOL && Z62_RAW12_VIDEO_LARGE_SLOTS
    rv_large_release();
#endif
#if Z62_RAW12_VIDEO_ZRV13
    if(rv_page_allocation) RH_CALL(0x1034c23f,void,void *)(rv_page_allocation);
    rv_page_allocation=0;
    rv_page=0;
#endif
}

static void rv_close(void)
{
    if(__atomic_load_n(&rv_open,__ATOMIC_ACQUIRE)) {
        rv_diag_close_entry=RH_WORD(RV_TICK);
#if Z62_RAW12_VIDEO_WRITE_BENCH
        for(z62_u32 i=0;i<RV_BENCH_CASES;++i)
            for(z62_u32 field=0;field<16u;++field) rv_bench_records[i][field]=0;
#endif
#if Z62_RAW12_VIDEO_ZRV13
        if(rv_write_failed) {
            rv_error=0x3203;
        } else
#endif
        if(rv_write_footer()) rv_error=0x3203;
        RH_CALL(0x105c1749,z62_u32,int)(rv_file);
#if Z62_RAW12_VIDEO_WRITE_BENCH
        rv_release_bench_buffers();
        rv_write_bench_run();
#endif
#if Z62_RAW12_VIDEO_SOURCE_TRACE_EXPORT
        if(rv_source_trace) rv_source_trace_write();
        else rv_start_diag_write(0x3002u);
#endif
    }
    rv_file=-1;
#if Z62_RAW12_VIDEO
    if(rv_file_seq && rv_file_seq!=rv_file_seq_saved &&
       z62_user_config_set(Z62_RAW12_FILE_SEQ_CONFIG_KEY,rv_file_seq)==Z62_USER_CONFIG_OK)
        rv_file_seq_saved=rv_file_seq;
#endif
#if Z62_RAW12_VIDEO_MXIC_WINDOW
    rv_mxic_remove();
#endif
    rv_release();
    __asm__ volatile("dmb sy" ::: "memory");
    __atomic_store_n(&rv_open,0,__ATOMIC_RELEASE);
}

static z62_u32 rv_start(void)
{
    rv_diag_start_entry=RH_WORD(RV_TICK);
    rv_diag_alloc_done=rv_diag_open_done=rv_diag_header_done=rv_diag_close_entry=0;
    rv_diag_pcm_done=rv_diag_exists_ticks=rv_diag_open_ticks=rv_diag_exists_calls=rv_diag_open_calls=0;
    rv_stop_cause=0;
#if Z62_RAW12_VIDEO_10BIT
    rv_bit_depth=10u;
#else
    rv_bit_depth=12u;
#endif
#if Z62_RAW12_VIDEO_MXIC_WINDOW
    rv_mxic_win.checked=rv_mxic_win.windows=rv_mxic_win.confirmed=0;
    rv_mxic_win.handoffs=rv_mxic_win.faults=rv_mxic_win.restored=rv_mxic_win.disabled=0;
    rv_mxic_win.bytes=rv_mxic_win.ms=rv_mxic_win.submits=0;
    rv_mxic_win.active_calls=rv_mxic_win.accepted=rv_mxic_win.rej_caller=0;
    rv_mxic_win.rej_event=rv_mxic_win.rej_stack=rv_mxic_win.inside=0;
    rv_mxic_win.last_caller=rv_mxic_win.last_bytes=rv_mxic_win.last_address=0;
    rv_mxic_win.last_event=rv_mxic_win.last_status=0;
    for(z62_u32 i=0;i<4u;++i) rv_mxic_win.first[i]=rv_mxic_win.last[i]=0;
    rv_mxic_restore_control=0;
    rv_mxic_discover();
    rv_mxic_install();
#endif
    rv_raster_ctx_ptr=RH_WORD(0xc18096a8u);
    rv_raster_ctx_flag=rv_raster_ctx_mask=0;
    if(rv_raster_ctx_ptr>=0x80000000u && rv_raster_ctx_ptr<0xf0000000u) {
        rv_raster_ctx_flag=RH_BYTE(rv_raster_ctx_ptr+4u);
        rv_raster_ctx_mask=RH_WORD(rv_raster_ctx_ptr+8u);
    }
    rv_wb_initial_valid=rv_wb_sample(&rv_wb_initial);
    rv_wb_emitted=rv_wb_initial;
    rv_wb_emitted_valid=rv_wb_initial_valid;
    for(z62_u32 i=0;i<RV_SLOTS;++i) rv_wb_slot_valid[i]=0;
    rv_error=0;
    rv_produced=0;
    rv_written=0;
    rv_dropped=0;
    rv_dma_ok=0;
    rv_dma_fail=0;
    rv_sample_fail=0;
    rv_last_rc=0;
    rv_capture_slot=0;
    rv_slot_full_events=rv_slot_full_ticks=rv_slot_full_max_ticks=rv_slot_max_occupied=0;
    rv_slot_full_active=0;
    rv_slot_full_last_tick=0;
    rv_writer_total_ticks=rv_writer_max_ticks=rv_writer_frames=0;
    rv_ready_wait_total=rv_ready_wait_max=0;
    for(z62_u32 i=0;i<RV_SLOTS;++i) {
        rv_slot_ready_wait[i]=0;
        rv_slot_byte_x[i]=0;
    }
#if Z62_RAW12_VIDEO_WIDE_DMA
    rv_dma_wide_ok=rv_dma_wide_fail=rv_dma_wide_disabled=rv_dma_wide_pending=0;
    rv_dma_wide_width=rv_dma_wide_rows=0;
#endif
    rv_card_write_calls=rv_card_write_bytes=rv_card_write_total_ticks=0;
    rv_card_write_max_ticks=rv_card_write_failures=0;
    rv_card_clean_total_ticks=rv_card_clean_max_ticks=0;
    rv_write_trace_next=rv_write_trace_count=0;
#if Z62_RAW12_VIDEO_MXIC_TEST
    rv_mxic_calls=rv_mxic_hd_calls=rv_mxic_control_nonvideo=0;
    rv_mxic_write_samples=rv_mxic_write_hd_samples=0;
    for(z62_u32 i=0;i<4u;++i) {
        rv_mxic_first[i]=rv_mxic_last[i]=0;
        rv_mxic_write_before[i]=rv_mxic_write_after[i]=0;
    }
#endif
    rv_file_offset=0;
#if Z62_RAW12_VIDEO_HPLUS_TABLE
    rv_hplus_table_applied=0;
    rv_hplus_block_valid=0;
    rv_hplus_block_pointer=0;
    for(z62_u32 i=0;i<4u;++i) rv_hplus_before[i]=rv_hplus_after[i]=0;
    for(z62_u32 i=0;i<9u;++i) rv_hplus_entry[i]=0;
    for(z62_u32 i=0;i<RV_HPLUS_BLOCK_WORDS;++i) rv_hplus_block[i]=0;
#endif
    raw12_write_trace_context(0u,0xffffffffu,0xffffffffu);
    for(z62_u32 i=0;i<12;++i)
        for(z62_u32 field=0;field<9;++field) rv_write_trace[i][field]=0;
    for(z62_u32 stage=0;stage<5;++stage)
        for(z62_u32 field=0;field<8;++field) rv_write_stage_stats[stage][field]=0;
    for(z62_u32 i=0;i<4;++i) rv_card_write_buckets[i]=0;
#if Z62_RAW12_VIDEO_MXIC_TEST
    rv_mxic_calls=rv_mxic_hd_calls=rv_mxic_control_nonvideo=0;
    rv_mxic_write_samples=rv_mxic_write_hd_samples=0;
    for(z62_u32 i=0;i<4u;++i) {
        rv_mxic_first[i]=rv_mxic_last[i]=0;
        rv_mxic_write_before[i]=rv_mxic_write_after[i]=0;
    }
#endif
    rv_last_frame=raw12_hook_frames;
#if Z62_RAW12_VIDEO_ZRV13
    rv_frame_origin=rv_last_frame;
#endif
    rv_width=1920;
    rv_height=1080;
    rv_crop_x=64;
    rv_crop_y=28;
#if Z62_WITH_OPENGATE
    const z62_u32 opengate=z62_opengate_mode()!=0u &&
        raw12_single_width==2022u && raw12_single_height==1346u;
    if(opengate) {
        rv_width=raw12_single_width;
        rv_height=raw12_single_height;
        rv_crop_x=0;
        rv_crop_y=0;
    }
#endif
#if Z62_RAW12_VIDEO_PREVIEW_RING
#if Z62_WITH_OPENGATE
    if(!opengate)
#endif
    {
        if(raw12_single_movie_width==3840u) {
            rv_width=raw12_single_width<3840u ? raw12_single_width : 3840u;
            rv_height=raw12_single_height<2160u ? raw12_single_height : 2160u;
            rv_crop_x=((raw12_single_width-rv_width)/2u)&~63u;
            rv_crop_y=((raw12_single_height-rv_height)/2u)&~1u;
        } else if(raw12_single_width!=2022u || raw12_single_height!=1138u) {
            rv_crop_x=((raw12_single_width-rv_width)/2u)&~63u;
            rv_crop_y=((raw12_single_height-rv_height)/2u)&~1u;
        }
    }
#endif
    rv_input_pitch=raw12_single_pitch;
    rv_output_pitch=rv_input_pitch;
#if Z62_WITH_OPENGATE
    rv_copy_width=opengate ? rv_input_pitch : rv_width*12u/8u;
#else
    rv_copy_width=rv_width*12u/8u;
#endif
    rv_capacity=rv_output_pitch*rv_height;
    rv_frame_bytes=raw12_single_frame_bytes;
    rv_slot_input_bytes=rv_input_pitch*rv_height;
#if Z62_RAW12_VIDEO_WIDE_DMA
    if(rv_slot_input_bytes==3283200u && rv_input_pitch==3040u) {
        rv_dma_wide_width=30400u;
        rv_dma_wide_rows=108u;
    }
#endif
#if Z62_RAW12_VIDEO_PREVIEW_RING
    rv_preview_reference_mode=raw12_single_fps_numerator==30000u && raw12_single_fps_denominator==1001u &&
        raw12_single_width==2022u && raw12_single_height==1138u && rv_input_pitch==3040u;
    struct rv_frontend_snapshot snapshot;
    rv_frontend_read(&snapshot);
    if(!rv_preview_read_slots(rv_preview_slots) || !rv_preview_matches(&snapshot,snapshot.index)) return 0x3308u;
#endif
#if Z62_RAW12_VIDEO_ZRV13
    const z62_u32 output_alignment=RV_PAGE_BYTES;
#if Z62_RAW12_VIDEO_COALESCE_GAPS
    const z62_u32 output_prefix=64u+RV_GAP_PREFIX_PAGES*RV_PAGE_BYTES;
#else
    const z62_u32 output_prefix=64u;
#endif
    const z62_u32 output_size=(rv_capacity+output_prefix+RV_PAGE_BYTES-1u)&~(RV_PAGE_BYTES-1u);
#if Z62_RAW12_VIDEO_SOURCE_TRACE
    rv_page_allocation=rv_allocate(1u,2u*RV_PAGE_BYTES-1u,0,0);
#else
    rv_page_allocation=RH_CALL(0x1034c1f1,void *,z62_u32,z62_u32)(2u*RV_PAGE_BYTES-1u,0);
#endif
    if(!rv_page_allocation) {
#if Z62_RAW12_VIDEO_SOURCE_TRACE
        rv_start_alloc_failure=1u;
#endif
        return 0x3002;
    }
    rv_page=(z62_u32 *)(((z62_u32)rv_page_allocation+RV_PAGE_BYTES-1u)&~(RV_PAGE_BYTES-1u));
    rv_stats_count=rv_stats_total_ms=rv_stats_max_ms=rv_write_failed=0;
#else
    const z62_u32 output_alignment=64u;
    const z62_u32 output_prefix=0;
    const z62_u32 output_size=rv_capacity+64u;
#endif
#if Z62_RAW12_VIDEO_CLASS_POOL
    for(z62_u32 i=0;i<RV_SLOTS;++i) {
        rv_input_class[i]=rv_output_class[i]=0;
        rv_input_handle[i]=rv_output_handle[i]=0;
    }
#if Z62_RAW12_VIDEO_LARGE_SLOTS
    z62_u32 large_slots=0;
    if(rv_width>=3840u && rv_height>=2160u) {
        large_slots=rv_large_allocate_slots(rv_slot_input_bytes,output_size,
                                            output_prefix,output_alignment);
    }
    if(large_slots) {
#if Z62_RAW12_VIDEO
        rv_source_trace_allocation=rv_allocate(8u,(RV_SOURCE_TRACE_CAPACITY+1u)*sizeof(*rv_source_trace)+63u,0,0);
        if(rv_source_trace_allocation)
            rv_source_trace=(struct rv_source_capture *)(((z62_u32)rv_source_trace_allocation+63u)&~63u);
        else rv_start_alloc_failure=8u;
#endif
        for(z62_u32 i=0;i<RV_SLOTS;++i) {
            rv_state[i]=RV_FREE;
#if Z62_RAW12_VIDEO_SOURCE_TRACE
            ++rv_active_slots;
#endif
        }
    }
    if(!large_slots)
#endif
#endif
    for(z62_u32 i=0;i<RV_SLOTS;++i) {
#if Z62_RAW12_VIDEO
        if(i==2u) {
            rv_source_trace_allocation=rv_allocate(8u,(RV_SOURCE_TRACE_CAPACITY+1u)*sizeof(*rv_source_trace)+63u,0,0);
            if(rv_source_trace_allocation)
                rv_source_trace=(struct rv_source_capture *)(((z62_u32)rv_source_trace_allocation+63u)&~63u);
            else rv_start_alloc_failure=8u;
        }
        const z62_u32 input_stage=i<3u ? 2u+i*2u : i==3u ? 9u : 11u+(i-4u)*2u;
        const z62_u32 pool=i>=2u;
        const z62_u32 reserve=pool ? RV_OPTIONAL_POOL_RESERVE : 0u;
#if Z62_RAW12_VIDEO_CLASS_POOL
        rv_allocate_slot(input_stage,rv_slot_input_bytes+63u,64u,rv_slot_input_bytes,2u*i,
                         pool,reserve,&rv_input_allocation[i],&rv_input_class[i],&rv_input_handle[i]);
        if(rv_input_allocation[i])
            rv_allocate_slot(input_stage+1u,output_size+output_alignment-1u,output_alignment,
                             output_prefix+rv_capacity,2u*i+1u,
                             pool,reserve,&rv_output_allocation[i],&rv_output_class[i],&rv_output_handle[i]);
#else
        rv_input_allocation[i]=rv_allocate(input_stage,rv_slot_input_bytes+63u,pool,reserve);
        if(rv_input_allocation[i])
            rv_output_allocation[i]=rv_allocate(input_stage+1u,output_size+output_alignment-1u,pool,reserve);
#endif
#else
        rv_input_allocation[i]=RH_CALL(0x1034c1f1,void *,z62_u32,z62_u32)(rv_slot_input_bytes+63u,0);
        if(rv_input_allocation[i])
            rv_output_allocation[i]=RH_CALL(0x1034c1f1,void *,z62_u32,z62_u32)(output_size+output_alignment-1u,0);
#endif
        if(!rv_input_allocation[i] || !rv_output_allocation[i]) {
#if Z62_RAW12_VIDEO_SOURCE_TRACE
            rv_start_alloc_failure=input_stage+!!rv_input_allocation[i];
            if(i>=2u) {
                rv_free_slot_buffer(&rv_input_allocation[i],&rv_input_class[i],&rv_input_handle[i]);
                rv_free_slot_buffer(&rv_output_allocation[i],&rv_output_class[i],&rv_output_handle[i]);
                rv_input_allocation[i]=rv_output_allocation[i]=0;
                break;
            }
#endif
            rv_release();
            return 0x3002;
        }
        rv_input[i]=(unsigned char *)(((z62_u32)rv_input_allocation[i]+63u)&~63u);
        z62_u32 output_base=((z62_u32)rv_output_allocation[i]+output_alignment-1u)&~(output_alignment-1u);
        rv_output[i]=(unsigned char *)(output_base+output_prefix);
        rv_state[i]=RV_FREE;
#if Z62_RAW12_VIDEO_SOURCE_TRACE
        ++rv_active_slots;
#endif
    }
#if Z62_RAW12_VIDEO
    rv_source_trace_count=rv_source_trace_overflow=rv_source_trace_next=0;
    rv_trace_blocked_frame=rv_last_frame;
#if Z62_RAW12_VIDEO_PREVIEW_RING
    rv_preview_synced=rv_preview_run=0;
#endif
    rv_first_written_ordinal=0;
    rv_diag_alloc_done=RH_WORD(RV_TICK);
#endif
#if Z62_RAW12_VIDEO_AUDIO
    rv_pcm_start();
#endif
    rv_diag_pcm_done=RH_WORD(RV_TICK);
    rv_file=rv_open_unique();
    if(rv_file<0) {
        rv_release();
        return 0x3201;
    }
    rv_diag_open_done=RH_WORD(RV_TICK);
#if Z62_RAW12_VIDEO_HPLUS_TABLE
    z62_u32 hplus_addrs[4]={0x20012490u,0x200124a0u,0x20012618u,0x20015010u};
    z62_u32 hplus_table=0xc18a96acu+RV_HPLUS_MODE_INDEX*0x24u;
    for(z62_u32 i=0;i<9u;++i) rv_hplus_entry[i]=RH_WORD(hplus_table+i*4u);
    rv_hplus_block_pointer=rv_hplus_entry[0];
    if((rv_hplus_block_pointer&3u)==0u && rv_hplus_block_pointer>=0xc1800000u &&
       rv_hplus_block_pointer<=0xc6100000u-RV_HPLUS_BLOCK_BYTES) {
        for(z62_u32 i=0;i<RV_HPLUS_BLOCK_WORDS;++i) rv_hplus_block[i]=RH_WORD(rv_hplus_block_pointer+i*4u);
        rv_hplus_block_valid=1u;
    }
    for(z62_u32 i=0;i<4u;++i) {
        rv_hplus_before[i]=RH_WORD(hplus_addrs[i]);
        rv_hplus_after[i]=rv_hplus_before[i];
    }
#endif
    if(rv_write_header()) {
        RH_CALL(0x105c1749,z62_u32,int)(rv_file);
        rv_file=-1;
        rv_release();
        return 0x3202;
    }
    rv_diag_header_done=RH_WORD(RV_TICK);
    __atomic_store_n(&rv_open,1,__ATOMIC_RELEASE);
    return 0;
}

static z62_u32 rv_drain_ready(void)
{
    z62_u32 slot=0;
    for(z62_u32 i=1;i<RV_SLOTS;++i) {
        if(__atomic_load_n(&rv_state[slot],__ATOMIC_ACQUIRE)==RV_FREE ||
           (__atomic_load_n(&rv_state[i],__ATOMIC_ACQUIRE)!=RV_FREE &&
            __atomic_load_n(&rv_ordinal[i],__ATOMIC_RELAXED)<
            __atomic_load_n(&rv_ordinal[slot],__ATOMIC_RELAXED))) slot=i;
    }
    if(__atomic_load_n(&rv_state[slot],__ATOMIC_ACQUIRE)!=RV_READY) return 0;
    __asm__ volatile("dmb sy" ::: "memory");
#if Z62_RAW12_VIDEO_ZRV13
    if(!rv_write_failed && rv_length[slot] && rv_length[slot]<=rv_capacity) {
        if(!rv_written) {
            rv_first_written_ordinal=rv_ordinal[slot];
#if Z62_RAW12_VIDEO_AUDIO
            rv_pcm.anchor=rv_pcm_slot_ms[slot];
            rv_pcm.anchored=1;
#endif
        }
        z62_u32 ordinal=rv_ordinal[slot]-rv_first_written_ordinal+1u;
        if(rv_written+1u<ordinal) {
            rv_state_set(slot,RV_WRITING);
#if Z62_RAW12_VIDEO_COALESCE_GAPS
            z62_u32 gaps=ordinal-rv_written-1u;
            if(gaps<=RV_GAP_PREFIX_PAGES &&
               rv_stats_count+gaps+1u<=RV_STATS_CAPACITY) {
                rv_gap_write_pages=gaps;
            } else {
                while(rv_written+1u<ordinal) {
                    if(rv_write_missing(rv_written+1u)) {
                        rv_state_set(slot,RV_READY);
                        return 0;
                    }
                }
            }
#else
            while(rv_written+1u<ordinal) {
                if(rv_write_missing(rv_written+1u)) {
                    rv_state_set(slot,RV_READY);
                    return 0;
                }
            }
#endif
        }
    }
#endif
    rv_state_set(slot,RV_WRITING);
    if(rv_write_packet(slot)) {
        rv_error=0x3203;
#if Z62_RAW12_VIDEO_ZRV13
        if(rv_write_failed) { rv_stop_cause=2u; __atomic_store_n(&rv_stop_requested,1,__ATOMIC_SEQ_CST); }
#endif
    }
#if !Z62_RAW12_VIDEO_ZRV13
    else ++rv_written;
#endif
    __asm__ volatile("dmb sy" ::: "memory");
    rv_state_set(slot,RV_FREE);
    return 1;
}

static void rv_stop(void)
{
    while(rv_drain_ready()) {}
    if(__atomic_load_n(&rv_capture_active,__ATOMIC_SEQ_CST)) return;
    for(z62_u32 i=0;i<RV_SLOTS;++i)
        if(__atomic_load_n(&rv_state[i],__ATOMIC_ACQUIRE)!=RV_FREE) return;
    if(rv_slot_full_active) {
        z62_u32 duration=RH_WORD(RV_TICK)-rv_slot_full_last_tick;
        rv_slot_full_ticks+=duration;
        if(duration>rv_slot_full_max_ticks) rv_slot_full_max_ticks=duration;
        rv_slot_full_active=0;
    }
    rv_close();
}

static z62_u32 rv_card_task[8];
static _Alignas(4) unsigned char rv_card_descriptor[28];

static void rv_card_writer(void *ignored)
{
    (void)ignored;
    for(;;) {
        if(__atomic_load_n(&rv_open,__ATOMIC_ACQUIRE)) {
#if Z62_RAW12_VIDEO_AUDIO
            rv_pcm_poll(0);
#endif
            while(rv_drain_ready()) {}
            if(__atomic_load_n(&rv_stop_requested,__ATOMIC_SEQ_CST)) {
                rv_stop();
                if(!__atomic_load_n(&rv_open,__ATOMIC_ACQUIRE)) __atomic_store_n(&rv_stop_requested,0,__ATOMIC_SEQ_CST);
            }
        }
        RH_CALL(0x103dec95,void,z62_u32)(1);
    }
}

static inline z62_u32 rv_load_unaligned(const unsigned char *p)
{
    z62_u32 value;
    __builtin_memcpy(&value,p,4);
    return value;
}

static inline void rv_store_unaligned(unsigned char *p,z62_u32 value)
{
    __builtin_memcpy(p,&value,4);
}

static void rv_reduce_to_10(unsigned char *base,z62_u32 row_offset)
{
    if(rv_bit_depth!=10u) return;
    for(z62_u32 y=0;y<rv_height;++y) {
        unsigned char *row=base+y*rv_input_pitch+row_offset;
        z62_u32 chunks=rv_width/8u;
        for(z62_u32 c=0;c<chunks;++c) {
            unsigned char *p=row+c*12u;
            z62_u32 v0=rv_load_unaligned(p);
            z62_u32 v1=rv_load_unaligned(p+3);
            z62_u32 v2=rv_load_unaligned(p+6);
            z62_u32 v3=rv_load_unaligned(p+9);
            rv_store_unaligned(p,((v0>>2)&0x3FF3FFu));
            rv_store_unaligned(p+3,((v1>>2)&0x3FF3FFu));
            rv_store_unaligned(p+6,((v2>>2)&0x3FF3FFu));
            rv_store_unaligned(p+9,((v3>>2)&0x3FF3FFu));
        }
        for(z62_u32 x=chunks*8u;x<rv_width;x+=2u) {
            unsigned char *pair=row+(x/2u)*3u;
            z62_raw12_pair_to_10(pair);
        }
    }
    RH_CALL(0x1034bdadu,void,void *,z62_u32)(base,rv_height*rv_input_pitch);
    __asm__ volatile("dmb sy" ::: "memory");
}

static void rv_capture_step(void)
{
#if Z62_RAW12_VIDEO_MXIC_WINDOW
    if(rv_mxic_win.disabled) { rv_stop_cause=3u; __atomic_store_n(&rv_stop_requested,1,__ATOMIC_SEQ_CST); }
#endif
    if(__atomic_load_n(&rv_stop_requested,__ATOMIC_SEQ_CST)) return;
    z62_u32 preferred=rv_capture_slot;
    z62_u32 slot=RV_SLOTS;
    for(z62_u32 i=0;i<RV_SLOTS;++i) {
        z62_u32 candidate=(preferred+i)%RV_SLOTS;
        if(__atomic_load_n(&rv_state[candidate],__ATOMIC_ACQUIRE)==RV_FREE) {
            slot=candidate;
            break;
        }
    }
    if(slot==RV_SLOTS) {
        slot=preferred;
        z62_u32 state=__atomic_load_n(&rv_state[slot],__ATOMIC_ACQUIRE);
#if Z62_RAW12_VIDEO_SOURCE_TRACE
        z62_u32 frame=__atomic_load_n(&raw12_hook_frames,__ATOMIC_ACQUIRE);
        if(frame!=rv_last_frame && frame!=rv_trace_blocked_frame) {
            rv_trace_blocked_frame=frame;
            rv_source_capture_begin(frame,slot,state);
        }
#endif
        if(!rv_slot_full_active) {
            rv_slot_full_active=1;
            rv_slot_full_last_tick=RH_WORD(RV_TICK);
            ++rv_slot_full_events;
        }
        z62_u32 occupied=0;
        for(z62_u32 i=0;i<RV_SLOTS;++i) if(rv_state[i]!=RV_FREE) ++occupied;
        if(occupied>rv_slot_max_occupied) rv_slot_max_occupied=occupied;
        return;
    }
    if(rv_slot_full_active) {
        z62_u32 duration=RH_WORD(RV_TICK)-rv_slot_full_last_tick;
        rv_slot_full_ticks+=duration;
        if(duration>rv_slot_full_max_ticks) rv_slot_full_max_ticks=duration;
        rv_slot_full_active=0;
    }
#if Z62_RAW12_VIDEO_SOURCE_TRACE
    z62_u32 frame=__atomic_load_n(&raw12_hook_frames,__ATOMIC_ACQUIRE);
#else
    z62_u32 frame=raw12_hook_frames;
#endif
    if(frame==rv_last_frame) return;
    rv_wb_slot_valid[slot]=rv_wb_sample(&rv_wb_slot[slot]);
    z62_u32 ordinal=rv_produced;
#if Z62_RAW12_VIDEO_ZRV13
    ordinal=frame-rv_frame_origin;
#endif
    __atomic_store_n(&rv_ordinal[slot],ordinal,__ATOMIC_RELAXED);
    rv_state_set(slot,RV_CAPTURING);
    if(frame-rv_last_frame>1u) rv_dropped+=frame-rv_last_frame-1u;
    rv_last_frame=frame;
#if Z62_RAW12_VIDEO_SOURCE_TRACE
    if(frame==rv_trace_blocked_frame && rv_source_trace_count) {
        z62_u32 last_index=rv_source_trace_next ? rv_source_trace_next-1u : RV_SOURCE_TRACE_CAPACITY-1u;
        if(rv_source_trace[1u+last_index].event.frame==frame &&
           rv_source_trace[1u+last_index].stages==RV_TRACE_BLOCKED) {
            rv_source_trace_next=last_index;
            if(rv_source_trace_overflow) --rv_source_trace_overflow;
            else --rv_source_trace_count;
        }
    }
    struct rv_source_capture *trace=rv_source_capture_begin(frame,slot,0);
    rv_slot_trace[slot]=trace;
#if Z62_RAW12_VIDEO_AUDIO
    z62_u32 capture_ms=rv_pcm_now();
    if(trace && trace->event_valid) capture_ms-=(RH_WORD(RV_TICK)-trace->event.tick)/48000u;
    rv_pcm_slot_ms[slot]=capture_ms;
#endif
#endif
#if Z62_RAW12_VIDEO_PREVIEW_RING
    struct rv_frontend_snapshot before;
    if(trace) before=trace->frontend_start;
    else rv_frontend_read(&before);
    z62_u32 source=rv_preview_source(frame,&before);
    if(!source) {
        if(trace) { trace->source=0; trace->result=0x3308u; }
        ++rv_dropped;
        rv_state_set(slot,RV_FREE);
        return;
    }
#else
    z62_u32 source=RH_WORD(0x20380310u);
#endif
#if Z62_RAW12_VIDEO_SOURCE_TRACE
    if(trace) { trace->source=source; trace->result=0x3305u; }
#endif
#if Z62_RAW12_VIDEO_STABLE_PHASE
    if(!rv_stable_event(frame,source)) {
        if(trace) trace->result=0x3306u;
        ++rv_dropped;
        rv_state_set(slot,RV_FREE);
        return;
    }
#endif
    if(!raw12_single_ram(source,rv_frame_bytes)) {
        ++rv_dropped;
        rv_state_set(slot,RV_FREE);
        return;
    }
    z62_u32 crop_offset=rv_crop_y*rv_input_pitch+rv_crop_x*12u/8u;
    if((source+crop_offset)&31u) {
        ++rv_dropped;
        rv_state_set(slot,RV_FREE);
        return;
    }
    rv_sample_save(source);
#if Z62_RAW12_VIDEO_STABLE_PHASE || Z62_RAW12_VIDEO_PREVIEW_RING
    z62_u32 start_hash=rv_source_hash(source);
    if(trace) trace->start_hash=start_hash;
#elif Z62_RAW12_VIDEO_SOURCE_TRACE
    if(trace) trace->start_hash=rv_source_hash(source);
#endif
#if Z62_RAW12_VIDEO_SOURCE_TRACE
    if(trace) trace->dma_begin=RH_WORD(RV_TICK);
#endif
    z62_u32 slot_byte_x=0;
    z62_u32 rc=0;
    z62_u32 dma_diag_flags=0;
    int need_safe=1;
    rv_dma_lock_ticks=0;
    rv_dma_post_tick=rv_dma_hw_before=0;
    rv_dma_hw_change_tick=rv_dma_hw_change_regs=0;
    rv_dma_hw_done_tick=rv_dma_hw_done_regs=0;
#if Z62_RAW12_VIDEO_WIDE_DMA
    if(rv_dma_wide_width && rv_dma_wide_rows) {
        if(rv_dma_wide_pending) {
            z62_u32 wstart=RH_WORD(RV_TICK);
            while(__atomic_load_n(&rv_raster_done,__ATOMIC_ACQUIRE)==0u &&
                  (z62_u32)(RH_WORD(RV_TICK)-wstart)<48000u*100u)
                RH_CALL(0x103dec95,void,z62_u32)(1);
            if(__atomic_load_n(&rv_raster_done,__ATOMIC_ACQUIRE)!=0u) rv_dma_wide_pending=0;
            else { rc=0x3304u; need_safe=0; }
        }
        if(need_safe && !rv_dma_wide_disabled) {
            dma_diag_flags|=1u;
            z62_u32 wide_rc=rv_raster_copy_timeout((z62_u32)rv_input[slot],
                                                   source+rv_crop_y*rv_input_pitch,
                                                   rv_dma_wide_width,rv_dma_wide_width,
                                                   rv_dma_wide_width,rv_dma_wide_rows,
                                                   48000u*50u);
            if(!wide_rc && rv_wide_validate((z62_u32)rv_input[slot],source)) {
                ++rv_dma_wide_ok;
                slot_byte_x=rv_crop_x*12u/8u;
                need_safe=0;
                dma_diag_flags|=2u;
            } else {
                ++rv_dma_wide_fail;
                rv_dma_wide_disabled=1;
                dma_diag_flags|=4u;
                if(wide_rc==0x3304u) {
                    rv_dma_wide_pending=1;
                    rc=wide_rc;
                    need_safe=0;
                    dma_diag_flags|=16u;
                }
            }
        }
    }
#endif
    if(need_safe) {
        slot_byte_x=0;
        dma_diag_flags|=8u;
        rc=rv_raster_copy((z62_u32)rv_input[slot],source+crop_offset,
                          rv_input_pitch,rv_input_pitch,rv_copy_width,rv_height);
    }
    rv_slot_byte_x[slot]=slot_byte_x;
#if Z62_RAW12_VIDEO_SOURCE_TRACE
    if(trace) {
        trace->end_tick=RH_WORD(RV_TICK);
        trace->stages|=RV_TRACE_DMA;
        trace->end_frame=__atomic_load_n(&raw12_hook_frames,__ATOMIC_ACQUIRE);
        trace->end_source=RH_WORD(0x20380310u);
        rv_frontend_read(&trace->frontend_end);
        trace->result=rc;
        trace->dma_lock_ticks=rv_dma_lock_ticks;
        trace->dma_callback_tick=__atomic_load_n(&rv_raster_callback_tick,__ATOMIC_ACQUIRE);
        trace->dma_queue_state=rv_queue_state;
        trace->dma_diag_flags=dma_diag_flags;
        trace->dma_post_tick=rv_dma_post_tick;
        trace->dma_hw_before=rv_dma_hw_before;
        trace->dma_hw_change_tick=rv_dma_hw_change_tick;
        trace->dma_hw_change_regs=rv_dma_hw_change_regs;
        trace->dma_hw_done_tick=rv_dma_hw_done_tick;
        trace->dma_hw_done_regs=rv_dma_hw_done_regs;
    }
#endif
    if(rc) { ++rv_dma_fail; rv_last_rc=rc; ++rv_dropped; rv_state_set(slot,RV_FREE); return; }
#if Z62_RAW12_VIDEO_SOURCE_TRACE
    z62_u32 source_unchanged=rv_sample_check(source);
    if(!source_unchanged) ++rv_sample_fail;
#if Z62_RAW12_VIDEO_STABLE_PHASE || Z62_RAW12_VIDEO_PREVIEW_RING
    z62_u32 copy_hash=rv_copy_hash((z62_u32)rv_input[slot],slot_byte_x);
#endif
    if(trace) {
        trace->source_unchanged=source_unchanged;
#if Z62_RAW12_VIDEO_STABLE_PHASE || Z62_RAW12_VIDEO_PREVIEW_RING
        trace->copy_hash=copy_hash;
#else
        trace->copy_hash=rv_copy_hash((z62_u32)rv_input[slot],slot_byte_x);
#endif
    }
#else
    if(!rv_sample_check(source)) ++rv_sample_fail;
#endif
    ++rv_dma_ok;
#if Z62_RAW12_VIDEO_STABLE_PHASE || Z62_RAW12_VIDEO_PREVIEW_RING
#if Z62_RAW12_VIDEO_PREVIEW_RING
    struct rv_frontend_snapshot after;
    rv_frontend_read(&after);
    z62_u32 end_frame=__atomic_load_n(&raw12_hook_frames,__ATOMIC_ACQUIRE);
#if Z62_RAW12_VIDEO_ADVANCE2
    z62_u32 end_delta=(end_frame-frame)&0xffffffffu;
    z62_u32 source_valid=end_delta<=2u &&
        rv_preview_matches_within(&after,&before,2u);
#else
    z62_u32 source_valid=end_frame==frame ? rv_preview_matches_same_or_next(&after,before.index) :
        (end_frame==frame+1u && rv_preview_matches_advanced(&after,&before));
#endif
#else
    z62_u32 source_valid=RH_WORD(0x20380310u)==source && rv_stable_event(frame,source);
#endif
    z62_u32 hash_mismatch=start_hash!=copy_hash;
    z62_u32 fail=(!source_unchanged || !source_valid ||
                  (hash_mismatch && !Z62_RAW12_VIDEO_HASH_ACCEPT));
    if(fail || hash_mismatch) {
        z62_u32 post_source_hash=rv_source_hash(source);
        z62_u32 source_samples[3],copy_samples[3],sample_mask=0;
        for(z62_u32 i=0;i<3u;++i) {
            source_samples[i]=rv_source_sample_hash(source,i);
            copy_samples[i]=rv_copy_sample_hash((z62_u32)rv_input[slot],i,slot_byte_x);
            if(source_samples[i]!=copy_samples[i]) sample_mask|=1u<<i;
        }
        if(trace) {
            trace->diag_post_source_hash=post_source_hash;
            z62_u32 flags=0;
            if(hash_mismatch) flags|=1u;
            if(source_valid) flags|=2u;
            if(source_unchanged) flags|=4u;
            if(post_source_hash==start_hash) flags|=8u;
            if(post_source_hash==copy_hash) flags|=16u;
            flags|=sample_mask<<5;
            if(!fail && hash_mismatch) flags|=1u<<8;
            trace->diag_flags=flags;
            for(z62_u32 i=0;i<3u;++i) {
                trace->diag_source_hash[i]=source_samples[i];
                trace->diag_copy_hash[i]=copy_samples[i];
            }
        }
    }
    if(fail) {
        if(trace) trace->result=0x3307u;
        ++rv_dropped;
        rv_state_set(slot,RV_FREE);
        return;
    }
#endif
    rv_reduce_to_10(rv_input[slot],slot_byte_x);
    rv_fill_job(slot,(z62_u32)rv_input[slot]+slot_byte_x);
    z62_u32 rc_submit=rv_submit(slot);
    if(rc_submit) {
#if Z62_RAW12_VIDEO_SOURCE_TRACE
        if(trace) trace->result=rc_submit;
#endif
        rv_error=rc_submit;
        rv_stop_cause=4u;
        __atomic_store_n(&rv_stop_requested,1,__ATOMIC_SEQ_CST);
        rv_state_set(slot,RV_FREE);
        return;
    }
    ++rv_produced;
    rv_capture_slot=(slot+1u)%RV_SLOTS;
}

#if Z62_RAW12_VIDEO_POOL_PROBE
#define RV_POOL_PROBE_CLASS_WORDS 20u
#define RV_POOL_PROBE_EXTRA_WORDS 64u
static _Alignas(64) z62_u32 rv_pool_probe_report[16u+8u+64u*RV_POOL_PROBE_CLASS_WORDS+RV_POOL_PROBE_EXTRA_WORDS];
static z62_u32 rv_pool_probe_tokens[64u];
static z62_u32 rv_pool_probe_done,rv_pool_probe_seq;

static void rv_pool_probe_step(void)
{
    if(rv_pool_probe_done) return;
    if(!raw12_single_geometry()) return;
    if(raw12_single_movie_width!=3840u || raw12_single_movie_height!=2160u) return;
    rv_pool_probe_done=1;
    z62_u32 width=raw12_single_width<3840u ? raw12_single_width : 3840u;
    z62_u32 height=raw12_single_height<2160u ? raw12_single_height : 2160u;
    z62_u32 crop_x=((raw12_single_width-width)/2u)&~63u;
    z62_u32 crop_y=((raw12_single_height-height)/2u)&~1u;
    z62_u32 pitch=raw12_single_pitch;
    z62_u32 capacity=pitch*height;
    z62_u32 input_bytes=pitch*height;
#if Z62_RAW12_VIDEO_ZRV13
    const z62_u32 output_prefix=64u;
    const z62_u32 output_size=(capacity+output_prefix+RV_PAGE_BYTES-1u)&~(RV_PAGE_BYTES-1u);
#else
    const z62_u32 output_size=capacity+64u;
#endif
    z62_u32 input_request=input_bytes+63u;
    z62_u32 output_request=output_size+4095u;
    z62_u32 *r=rv_pool_probe_report;
    for(z62_u32 i=0;i<16u+8u+64u*RV_POOL_PROBE_CLASS_WORDS+RV_POOL_PROBE_EXTRA_WORDS;++i) r[i]=0;
    r[0]=0x324b3450u;
    r[1]=2u;
    r[2]=raw12_single_width;
    r[3]=raw12_single_height;
    r[4]=pitch;
    r[5]=raw12_single_frame_bytes;
    r[6]=width;
    r[7]=height;
    r[8]=crop_x;
    r[9]=crop_y;
    r[10]=input_bytes;
    r[11]=capacity;
    r[12]=output_size;
    r[13]=input_request;
    r[14]=output_request;
    r[15]=RV_SLOTS;
    for(z62_u32 pool=0;pool<2u;++pool) {
        r[16u+pool*4u]=pool;
        r[17u+pool*4u]=RH_CALL(0x1034c2b7u,z62_u32,z62_u32)(pool);
        r[18u+pool*4u]=RH_CALL(0x1034c2d9u,z62_u32,z62_u32)(pool);
    }
    for(z62_u32 cls=0;cls<64u;++cls) {
        z62_u32 table=0xc1d6b6acu+cls*0x2f70u;
        z62_u32 base=RH_WORD(table);
        z62_u32 size=RH_WORD(table+4u);
        z62_u32 block=RH_WORD(table+8u);
        z62_u32 mode=RH_BYTE(table+0x0du);
        z62_u32 table_type=RH_BYTE(table+0x0cu);
        z62_u32 disabled=RH_WORD(table+0x2f6cu);
        z62_u32 *e=r+24u+cls*RV_POOL_PROBE_CLASS_WORDS;
        e[0]=cls;
        e[1]=base;
        e[2]=size;
        e[3]=block;
        e[4]=mode|(table_type<<8)|(disabled<<16);
        e[5]=RH_WORD(table+0x10u);
        e[6]=RH_WORD(table+0x14u);
        e[7]=RH_WORD(table+0x2cu);
        e[8]=RH_WORD(table+0x2f1cu);
        e[9]=RH_WORD(table+0x2f24u);
        e[10]=RH_BYTE(table+0x2f28u);
        e[11]=RH_WORD(table+0x2f2cu);
        if(!disabled && size>=input_request) {
            z62_u32 qreq=RH_CALL(0x10299f75u,z62_u32,z62_u32,z62_u32)(cls,input_request);
            z62_u32 qzero=RH_CALL(0x10299f75u,z62_u32,z62_u32,z62_u32)(cls,0u);
            e[12]=qreq;
            e[13]=qzero;
            if(qreq) {
                z62_u32 flags=1u;
                z62_u32 h=RH_CALL(0x10299e4bu,z62_u32,z62_u32,z62_u32,z62_u32)(
                    (z62_u32)&rv_pool_probe_tokens[cls],cls,input_request);
                e[14]=h;
                if(h) {
                    flags|=2u;
                    if(h>=0xc1800000u && h<0xc6100000u && (h&3u)==0u) {
                        flags|=4u;
                        z62_u32 q=RH_WORD(h+4u);
                        e[15]=q;
                        if(q>=0xc1800000u && q<0xc6100000u && (q&3u)==0u) {
                            flags|=8u;
                            e[16]=RH_WORD(q);
                            e[17]=RH_WORD(q+4u);
                            if(RH_WORD(q+8u)==h) flags|=16u;
                        }
                        e[18]=RH_CALL(0x10299ec1u,z62_u32,z62_u32,z62_u32)(h,cls);
                        flags|=32u;
                    }
                }
                e[19]=flags;
            }
        }
    }
    z62_u32 *x=r+24u+64u*RV_POOL_PROBE_CLASS_WORDS;
    x[0]=0x324b3451u;
    x[1]=RH_BYTE(0xc26a0ddcu);
    x[2]=RH_WORD(0xc26a0cccu);
    x[3]=RH_WORD(0xc26a0d40u);
    x[4]=RH_WORD(0xc26a0e2cu);
    x[5]=RH_WORD(0xc26a0d48u);
    x[6]=RH_WORD(0xc26a0d60u);
    x[7]=RH_WORD(0xc26a0e10u);
    x[8]=RH_WORD(0xc26a0e14u);
    x[9]=RH_WORD(0xc26a0e18u);
    x[10]=RH_WORD(0xc26a0e20u);
    x[11]=RH_WORD(0xc26a0e28u);
    x[12]=RH_WORD(0xc1888174u);
    x[13]=RH_BYTE(0xc1888082u);
    x[14]=RH_BYTE(0xc1888083u);
    x[15]=RH_BYTE(0xc1888084u);
    z62_u32 reg2c=0xc1e93ffcu+56u*44u;
    for(z62_u32 i=0;i<16u;++i) x[16u+i]=RH_WORD(reg2c+4u*i);
    for(z62_u32 i=0;i<16u;++i) x[32u+i]=RH_WORD(0xc26a0cc0u+4u*i);
    char path[16]={'A',':','\\','P','4','K','0','0','0','.','B','I','N',0,0};
    for(z62_u32 attempt=0;attempt<1000u;++attempt) {
        z62_u32 n=rv_pool_probe_seq++%1000u;
        path[6]=(char)('0'+n/100u);
        path[7]=(char)('0'+n/10u%10u);
        path[8]=(char)('0'+n%10u);
        for(z62_u32 pass=0;pass<2u;++pass) {
            path[0]=pass ? 'B' : 'A';
            if(raw12_export_exists(path)) continue;
            int file=RH_CALL(0x105c1897,int,const char *,z62_u32)(path,0);
            if(file>=0) {
                raw12_write_trace_context(0u,0xffffffffu,0xffffffffu);
                raw12_export_write(file,rv_pool_probe_report,sizeof(rv_pool_probe_report));
                RH_CALL(0x105c1749,z62_u32,int)(file);
                return;
            }
        }
    }
}
#endif

static void rv_step(void)
{
#if Z62_RAW12_VIDEO_POOL_PROBE
    rv_pool_probe_step();
    return;
#endif
#if Z62_RAW12_VIDEO_STANDBY_TEST
    if(RH_BYTE(RH_MOVIE_ACTIVE)==1) {
        if(__atomic_load_n(&rv_open,__ATOMIC_ACQUIRE)) __atomic_store_n(&rv_stop_requested,1,__ATOMIC_SEQ_CST);
        return;
    }
#else
    if(RH_BYTE(RH_MOVIE_ACTIVE)!=1) {
        if(__atomic_load_n(&rv_open,__ATOMIC_ACQUIRE) && !rv_stop_cause) rv_stop_cause=1u;
        rv_start_attempted=0;
#if Z62_RAW12_VIDEO_SOURCE_TRACE_EXPORT || Z62_RAW12_VIDEO_MXIC_TEST
        if(rv_start_seen && rv_start_result) rv_start_diag_write(rv_start_result);
        rv_start_seen=0;
        rv_geom_diag_done=0;
        rv_geom_fail_tick=0;
#endif
        if(__atomic_load_n(&rv_open,__ATOMIC_ACQUIRE)) __atomic_store_n(&rv_stop_requested,1,__ATOMIC_SEQ_CST);
        return;
    }
#endif
    if(!__atomic_load_n(&rv_open,__ATOMIC_ACQUIRE)) {
        if(__atomic_load_n(&rv_stop_requested,__ATOMIC_SEQ_CST) || rv_start_attempted) return;
#if Z62_RAW12_VIDEO_SOURCE_TRACE_EXPORT
        if(!rv_start_seen) {
            rv_start_alloc_failure=rv_active_slots=rv_alloc_count=0;
            rv_frame_bytes=rv_capacity=rv_open_a_fail=0;
            rv_start_result=0x330au;
        }
        rv_start_seen=1;
#elif Z62_RAW12_VIDEO_MXIC_TEST
        if(!rv_start_seen) rv_start_result=0x330au;
        rv_start_seen=1;
#endif
        if(!raw12_single_geometry()) {
#if Z62_RAW12_VIDEO_MXIC_TEST
            rv_start_result=0x330au;
#endif
#if Z62_RAW12_VIDEO_SOURCE_TRACE_EXPORT || Z62_RAW12_VIDEO_MXIC_TEST
            z62_u32 tick=RH_WORD(RV_TICK);
            if(!rv_geom_fail_tick) rv_geom_fail_tick=tick;
            if(!rv_geom_diag_done && (z62_u32)(tick-rv_geom_fail_tick)>=48000000u) {
                rv_geom_diag_done=1;
                rv_start_diag_write(0x330au);
            }
#endif
            return;
        }
#if Z62_RAW12_VIDEO_STABLE_PHASE
        if(raw12_single_fps_numerator!=30000u || raw12_single_fps_denominator!=1001u ||
           raw12_single_width!=2022u || raw12_single_height!=1138u || raw12_single_pitch!=3040u) return;
#endif
#if Z62_RAW12_VIDEO_SOURCE_TRACE_EXPORT
        rv_start_alloc_failure=rv_active_slots=rv_alloc_count=0;
#endif
        z62_u32 result=rv_start();
        rv_start_result=result;
#if Z62_RAW12_VIDEO_PREVIEW_RING
#if Z62_RAW12_VIDEO_STANDBY_TEST
        if(result==0x3308u) {
            static z62_u32 standby_tries;
            if(++standby_tries==100u) {
                rv_standby_diag_written=1;
#if Z62_RAW12_VIDEO_SOURCE_TRACE_EXPORT || Z62_RAW12_VIDEO_MXIC_TEST
                rv_start_diag_write(result);
#endif
            }
            return;
        }
#else
        if(result==0x3308u) return;
#endif
#endif
        rv_start_attempted=1;
#if Z62_RAW12_VIDEO_STANDBY_TEST
        if(!result && !rv_standby_deadline) rv_standby_deadline=RH_WORD(RV_TICK)+3u*48000000u;
        if(result && !rv_standby_diag_written) {
            rv_standby_diag_written=1;
#if Z62_RAW12_VIDEO_SOURCE_TRACE_EXPORT || Z62_RAW12_VIDEO_MXIC_TEST
            rv_start_diag_write(result);
#endif
        }
#endif
        if(result) rv_error=result;
        return;
    }
#if Z62_RAW12_VIDEO_STANDBY_TEST
    if(rv_standby_deadline && (int)(RH_WORD(RV_TICK)-rv_standby_deadline)>=0)
        __atomic_store_n(&rv_stop_requested,1,__ATOMIC_SEQ_CST);
#endif
    __atomic_store_n(&rv_capture_active,1,__ATOMIC_SEQ_CST);
    if(__atomic_load_n(&rv_open,__ATOMIC_ACQUIRE) && !__atomic_load_n(&rv_stop_requested,__ATOMIC_SEQ_CST))
        rv_capture_step();
    __atomic_store_n(&rv_capture_active,0,__ATOMIC_SEQ_CST);
}
#endif
#endif
