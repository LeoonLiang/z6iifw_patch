/* SPDX-License-Identifier: MIT */
#ifndef Z62_RAW12_HOOK_ONLY_H
#define Z62_RAW12_HOOK_ONLY_H
#include "z62.h"
#include "user_config.h"
#include "raw12_config.h"
#if Z62_RAW12_VIDEO
#include "movie_sink.h"
#include "exposure_index.h"
#endif

#ifndef Z62_RAW12_VIDEO
#define Z62_RAW12_VIDEO 0
#endif
#ifndef Z62_RAW12_VIDEO_ZRV13
#define Z62_RAW12_VIDEO_ZRV13 Z62_RAW12_VIDEO
#endif
#ifndef Z62_RAW12_VIDEO_AUDIO
#define Z62_RAW12_VIDEO_AUDIO Z62_RAW12_VIDEO
#endif
#ifndef Z62_RAW12_VIDEO_PREVIEW_RING
#define Z62_RAW12_VIDEO_PREVIEW_RING Z62_RAW12_VIDEO
#endif
#ifndef Z62_RAW12_VIDEO_WRITE_CHUNK
#define Z62_RAW12_VIDEO_WRITE_CHUNK 2097152u
#endif
#ifndef Z62_RAW12_VIDEO_MXIC_TEST
#define Z62_RAW12_VIDEO_MXIC_TEST 0
#endif
#ifndef Z62_RAW12_WRITE_ZRV_BENCH
#define Z62_RAW12_WRITE_ZRV_BENCH 0
#endif
#ifndef Z62_RAW12_VIDEO_DIRECT_WRITE
#define Z62_RAW12_VIDEO_DIRECT_WRITE 0
#endif
#ifndef Z62_RAW12_HOOK_PRIORITY
#define Z62_RAW12_HOOK_PRIORITY 0
#endif
#ifndef Z62_RAW12_CARD_PRIORITY
#define Z62_RAW12_CARD_PRIORITY 0
#endif
#ifndef Z62_RAW12_CARD_CORE
#define Z62_RAW12_CARD_CORE 1
#endif
#ifndef Z62_RAW12_HOOK_CORE
#define Z62_RAW12_HOOK_CORE 1
#endif
#ifndef Z62_RAW12_VIDEO_WIDE_DMA
#define Z62_RAW12_VIDEO_WIDE_DMA 0
#endif
#ifndef Z62_RAW12_VIDEO_ADVANCE2
#define Z62_RAW12_VIDEO_ADVANCE2 0
#endif
#ifndef Z62_RAW12_VIDEO_POOL_PROBE
#define Z62_RAW12_VIDEO_POOL_PROBE 0
#endif
#ifndef Z62_RAW12_VIDEO_STANDBY_TEST
#define Z62_RAW12_VIDEO_STANDBY_TEST 0
#endif
#ifndef Z62_RAW12_STANDBY_PROBE
#define Z62_RAW12_STANDBY_PROBE 0
#endif
#ifndef Z62_RAW12_VIDEO_HPLUS_TABLE
#define Z62_RAW12_VIDEO_HPLUS_TABLE 0
#endif
#ifndef Z62_RAW12_VIDEO_SOURCE_TRACE
#define Z62_RAW12_VIDEO_SOURCE_TRACE 1
#endif
#ifndef Z62_RAW12_VIDEO_SOURCE_TRACE_EXPORT
#define Z62_RAW12_VIDEO_SOURCE_TRACE_EXPORT 0
#endif
#ifndef Z62_RAW12_VIDEO_QUEUE_TRACE
#define Z62_RAW12_VIDEO_QUEUE_TRACE 0
#endif
#ifndef Z62_RAW12_VIDEO_STABLE_PHASE
#define Z62_RAW12_VIDEO_STABLE_PHASE 0
#endif
#ifndef Z62_RAW12_WRITE_ZRV_BENCH_DUAL
#define Z62_RAW12_WRITE_ZRV_BENCH_DUAL 0
#endif
#ifndef Z62_RAW12_VIDEO_MXIC_WINDOW
#define Z62_RAW12_VIDEO_MXIC_WINDOW 0
#endif
#ifndef Z62_RAW12_VIDEO_CLASS_POOL
#define Z62_RAW12_VIDEO_CLASS_POOL 0
#endif
#ifndef Z62_RAW12_VIDEO_LARGE_SLOTS
#define Z62_RAW12_VIDEO_LARGE_SLOTS 1
#endif

#define RH_WORD(a) (*(volatile z62_u32 *)(a))
#define RH_BYTE(a) (*(volatile unsigned char *)(a))
#define RH_CALL(a,r,...) ((r (*)(__VA_ARGS__))(a))
#define RH_MIPU_SLOT 0xc1801ed4u
#define RH_MOVIE_ACTIVE 0xc18117a8u
#define RH_TICK 0x04266008u
#define RH_RAW12_CONFIG_KEY 0x5a620100u

#if Z62_RAW12_VIDEO
#define RV_SOURCE_EVENT_COUNT 8u
struct rv_source_event {
    z62_u32 frame, tick, code, status, source_before, source_after;
};
static struct rv_source_event rv_source_events[RV_SOURCE_EVENT_COUNT];
#endif

#if Z62_RAW12_VIDEO
static z62_u32 rv_card_write_calls;
static z62_u32 rv_card_write_bytes;
static z62_u32 rv_card_write_total_ticks;
static z62_u32 rv_card_write_max_ticks;
static z62_u32 rv_card_write_failures;
static z62_u32 rv_card_clean_total_ticks;
static z62_u32 rv_card_clean_max_ticks;
static z62_u32 rv_card_write_buckets[4];
static z62_u32 rv_write_trace[12][9];
static z62_u32 rv_write_trace_next;
static z62_u32 rv_write_trace_count;
static z62_u32 rv_write_trace_stage;
static z62_u32 rv_write_trace_ordinal;
static z62_u32 rv_write_trace_slot;
static z62_u32 rv_write_trace_offset;
static z62_u32 rv_file_offset;
static z62_u32 rv_write_stage_stats[5][8];
#if Z62_RAW12_VIDEO_MXIC_TEST
static z62_u32 rv_mxic_calls,rv_mxic_hd_calls,rv_mxic_control_nonvideo;
static z62_u32 rv_mxic_first[4],rv_mxic_last[4];
static z62_u32 rv_mxic_write_before[4],rv_mxic_write_after[4];
static z62_u32 rv_mxic_write_samples,rv_mxic_write_hd_samples;
#if Z62_RAW12_VIDEO_HPLUS_TABLE
#define RV_HPLUS_MODE_INDEX 1u
#define RV_HPLUS_BLOCK_BYTES 0x28cu
#define RV_HPLUS_BLOCK_WORDS (RV_HPLUS_BLOCK_BYTES/4u)
static z62_u32 rv_hplus_table_applied,rv_hplus_block_valid,rv_hplus_before[4],rv_hplus_after[4];
static z62_u32 rv_hplus_entry[9],rv_hplus_block[RV_HPLUS_BLOCK_WORDS];
static z62_u32 rv_hplus_block_pointer;
#endif
#endif

static void raw12_write_trace_context(z62_u32 stage,z62_u32 ordinal,z62_u32 slot)
{
    rv_write_trace_stage=stage;
    rv_write_trace_ordinal=ordinal;
    rv_write_trace_slot=slot;
    rv_write_trace_offset=rv_file_offset;
}
#endif

static z62_u32 raw12_hook_task[8];
static _Alignas(4) unsigned char raw12_hook_descriptor[28];
static z62_u32 raw12_hook_native;
static z62_u32 raw12_hook_installs;
static z62_u32 raw12_hook_notifications;
static z62_u32 raw12_hook_frames;
static z62_u32 raw12_hook_last_code;
static z62_u32 raw12_hook_last_status;
static z62_u32 raw12_hook_last_movie;
static z62_u32 raw12_hook_worker_iterations;

static z62_u32 raw12_hook_rom_function(z62_u32 address)
{
    return (address&1u) && (address&~1u)>=0x10020000u && (address&~1u)<0x12520000u;
}

static z62_u32 raw12_hook_event(z62_u32 code,z62_u32 status)
{
#if Z62_RAW12_VIDEO
    z62_u32 source_before=0;
    if(status&0x1000u) source_before=RH_WORD(0x20380310u);
#endif
    z62_u32 result=RH_CALL(raw12_hook_native,z62_u32,z62_u32,z62_u32)(code,status);
    ++raw12_hook_notifications;
    if(status&0x1000u) {
#if Z62_RAW12_VIDEO
        z62_u32 frame=__atomic_load_n(&raw12_hook_frames,__ATOMIC_RELAXED)+1u;
        volatile struct rv_source_event *event=&rv_source_events[frame%RV_SOURCE_EVENT_COUNT];
        event->frame=~frame;
        __asm__ volatile("dmb sy" ::: "memory");
        event->tick=RH_WORD(RH_TICK);
        event->code=code;
        event->status=status;
        event->source_before=source_before;
        event->source_after=RH_WORD(0x20380310u);
        __asm__ volatile("dmb sy" ::: "memory");
        event->frame=frame;
        __atomic_store_n(&raw12_hook_frames,frame,__ATOMIC_RELEASE);
#else
        ++raw12_hook_frames;
#endif
    }
    raw12_hook_last_code=code;
    raw12_hook_last_status=status;
    raw12_hook_last_movie=RH_BYTE(RH_MOVIE_ACTIVE);
    return result;
}

#if Z62_RAW12_VIDEO || Z62_RAW12_STANDBY_PROBE
static z62_u32 raw12_single_width;
static z62_u32 raw12_single_height;
static z62_u32 raw12_single_pitch;
static z62_u32 raw12_single_frame_bytes;
static z62_u32 raw12_single_fps_numerator;
static z62_u32 raw12_single_fps_denominator;
static z62_u32 raw12_single_movie_width;
static z62_u32 raw12_single_movie_height;
static z62_u32 raw12_single_fps_code;

static z62_u32 __attribute__((unused)) raw12_single_ram(z62_u32 address,z62_u32 size)
{
    return address>=0x80000000u && size && address+size>=address;
}

static z62_u32 raw12_single_fps(z62_u32 code)
{
    return code==23 || code==24 || code==25 || code==29 || code==30 ||
           code==50 || code==59 || code==60 ||
           code==99 || code==100 || code==119 || code==120;
}

static z62_u32 raw12_single_geometry(void)
{
    z62_u32 movie_width=RH_WORD(0x24070e00u)&0x7fffu;
    z62_u32 movie_height=RH_WORD(0x24070e04u)&0x1fffu;
    z62_u32 fps=RH_WORD(0x24070e0cu)&0xffffu;
#if Z62_RAW12_VIDEO_STANDBY_TEST
    if(!movie_width && !movie_height && !fps &&
       (RH_WORD(0x20380300u)&255u)==2u && (RH_WORD(0x203800a0u)&2u)!=0u) {
        movie_width=1920u;
        movie_height=1080u;
        fps=59u;
    }
#endif
    z62_u32 uhd=movie_width==3840u && movie_height==2160u;
    z62_u32 og=z62_opengate_mode()!=0u;
    z62_u32 og_movie=og && movie_width==2016u && movie_height==1344u;
    if((!uhd && movie_width!=1920u && !og_movie) ||
       (!uhd && movie_height!=1080u && !og_movie) ||
       !raw12_single_fps(fps)) return 0;
    if((RH_WORD(0x20380300u)&255u)!=2 || (RH_WORD(0x203800a0u)&2u)==0) return 0;
    z62_u32 dimensions=RH_WORD(0x20380048u);
    raw12_single_width=dimensions>>16;
    raw12_single_height=dimensions&0xffffu;
    raw12_single_pitch=RH_WORD(0x2038030cu)&0xffffu;
    if((raw12_single_width|raw12_single_height)&1u) return 0;
    if(uhd) {
        if(raw12_single_width<3800u || raw12_single_width>4096u ||
           raw12_single_height<2136u || raw12_single_height>2304u) return 0;
    } else {
        if(raw12_single_width<movie_width || raw12_single_width>2100u ||
           raw12_single_height<movie_height || raw12_single_height>(og ? 1400u : 1200u)) return 0;
        if(og && (raw12_single_width!=2022u || raw12_single_height!=1346u)) return 0;
    }
    if(raw12_single_pitch&15u) return 0;
    z62_u32 packed=(raw12_single_width*12u+7u)>>3;
    if(raw12_single_pitch<packed || raw12_single_pitch>8192) return 0;
    raw12_single_frame_bytes=raw12_single_pitch*raw12_single_height;
    raw12_single_movie_width=movie_width;
    raw12_single_movie_height=movie_height;
    raw12_single_fps_code=fps;
    raw12_single_fps_denominator=(fps==23 || fps==29 || fps==59 || fps==99 || fps==119) ? 1001u : 1u;
    raw12_single_fps_numerator=fps==23 ? 24000u : fps==29 ? 30000u : fps==59 ? 60000u :
        fps==99 ? 100000u : fps==119 ? 120000u : fps;
    return raw12_single_frame_bytes && raw12_single_frame_bytes<=((uhd ? 16u : 4u)<<20);
}
#endif

#if Z62_RAW12_SINGLE_EXPORT || Z62_RAW12_VIDEO
static z62_u32 raw12_export_exists(const char *path)
{
    z62_u32 file[10];
    for(z62_u32 i=0;i<10;++i) ((volatile z62_u32 *)file)[i]=0;
    RH_CALL(0x104d67a5,void,z62_u32 *,const char *)(file,path);
    z62_u32 result=RH_CALL(0x104d67a9,z62_u32,z62_u32 *,z62_u32,z62_u32)(file,0,0);
    if(result!=0x043a0080u) return 0;
    RH_CALL(0x104d6835,z62_u32,z62_u32 *)(file);
    return 1;
}
#endif

#if Z62_RAW12_VIDEO_MXIC_WINDOW
#define RVM_CONTROL 0x20012618u
#define RVM_VIDEO 0x01000002u
#define RVM_HD_PEER 0x00500002u
#define RVM_SUBMIT 0x10518471u
struct rv_mxic_snapshot { z62_u32 control,a,b,group; };
struct rv_mxic_win_stats {
    z62_u32 checked,windows,confirmed,handoffs,faults,restored,disabled;
    z62_u32 bytes,ms,submits,first[4],last[4];
    z62_u32 probe_done,probe_hits,controller,slot,slot_off,mode;
    z62_u32 active_calls,accepted,rej_caller,rej_event,rej_stack,inside;
    z62_u32 last_caller,last_bytes,last_address,last_event,last_status;
};
static struct rv_mxic_win_stats rv_mxic_win;
static z62_u32 rv_mxic_orig_submit;
static volatile z62_u32 *rv_mxic_slot;
static volatile z62_u32 rv_mxic_active;
static z62_u32 rv_mxic_anchor;
static z62_u32 rv_mxic_buf_begin,rv_mxic_buf_end;
static z62_u32 rv_mxic_restore_control;
static volatile z62_u32 rv_mxic_gate;
static z62_u32 rv_mxic_foreign;

static z62_u32 rv_mxic_sp(void)
{
    z62_u32 sp;
    __asm__ volatile("mov %0, sp" : "=r"(sp));
    return sp;
}

static struct rv_mxic_snapshot rv_mxic_take(void)
{
    struct rv_mxic_snapshot s;
    s.control=RH_WORD(RVM_CONTROL);
    s.a=RH_WORD(0x20012490u);
    s.b=RH_WORD(0x200124a0u);
    s.group=RH_WORD(0x20015010u);
    return s;
}

static z62_u32 rv_mxic_is_video(const struct rv_mxic_snapshot *s)
{
    if(s->a==RVM_HD_PEER && s->b==RVM_HD_PEER &&
       (s->group==0xfcfcfc00u || s->group==0xfcfcfcf0u)) return 1u;
    if(s->a==0x00940002u && s->b==0x00940002u &&
       (s->group==0xf8f8fc00u || s->group==0xf8f8fcf0u ||
        s->group==0xfcfcfc00u || s->group==0xfcfcfcf0u)) return 1u;
    if(s->a==s->b && (s->a==0x00a00002u || s->a==0x008c0002u) &&
       (s->group==0xf8f8fc00u || s->group==0xf8f8fcf0u)) return 1u;
    return 0u;
}

static z62_u32 rv_mxic_video_control(const struct rv_mxic_snapshot *s)
{
    if(s->a==0x00940002u && s->b==0x00940002u) return s->control;
    return rv_mxic_is_video(s) ? RVM_VIDEO : 0u;
}

static z62_u32 rv_mxic_is_menu(const struct rv_mxic_snapshot *s)
{
    return !s->a && !s->b && (s->group==0xfef8fc00u || s->group==0xfef8fcf0u);
}

static void rv_mxic_set(z62_u32 value)
{
    RH_WORD(RVM_CONTROL)=value;
    __asm__ volatile("dsb sy" ::: "memory");
}

static void rv_mxic_end(z62_u32 bytes,z62_u32 elapsed)
{
    struct rv_mxic_snapshot s=rv_mxic_take();
    z62_u32 target=rv_mxic_restore_control;
    z62_u32 held=rv_mxic_is_video(&s) && s.control==0;
    z62_u32 wrote=0;
    for(z62_u32 i=0;i<3u;++i) {
        if(target && rv_mxic_is_video(&s) && s.control!=target && !(s.control&~target)) {
            rv_mxic_set(target);
            wrote=1;
        } else if(wrote && rv_mxic_is_menu(&s) && s.control==target) {
            rv_mxic_set(0);
        } else {
            break;
        }
        s=rv_mxic_take();
    }
    rv_mxic_win.last[0]=s.control;
    rv_mxic_win.last[1]=s.a;
    rv_mxic_win.last[2]=s.b;
    rv_mxic_win.last[3]=s.group;
    rv_mxic_restore_control=0;
    if((target && rv_mxic_is_video(&s) && s.control!=target) ||
       (wrote && rv_mxic_is_menu(&s) && s.control!=0u)) {
        ++rv_mxic_win.faults;
        rv_mxic_win.disabled=1;
        return;
    }
    if(!wrote || !rv_mxic_is_video(&s)) {
        ++rv_mxic_win.handoffs;
        return;
    }
    ++rv_mxic_win.restored;
    if(held && bytes) {
        ++rv_mxic_win.confirmed;
        rv_mxic_win.bytes+=bytes;
        rv_mxic_win.ms+=elapsed;
    }
}

static int rv_mxic_begin(void)
{
    if(rv_mxic_win.disabled || !rv_mxic_active) return 0;
    struct rv_mxic_snapshot s=rv_mxic_take();
    if(!rv_mxic_win.checked) {
        rv_mxic_win.first[0]=s.control;
        rv_mxic_win.first[1]=s.a;
        rv_mxic_win.first[2]=s.b;
        rv_mxic_win.first[3]=s.group;
    }
    ++rv_mxic_win.checked;
    z62_u32 target=rv_mxic_video_control(&s);
    if(!target || s.control!=target) return 0;
    rv_mxic_restore_control=target;
    ++rv_mxic_win.windows;
    rv_mxic_set(0);
    if(RH_WORD(RVM_CONTROL)==0) return 1;
    rv_mxic_end(0u,0u);
    return 0;
}

static z62_u32 rv_mxic_gate_take(void)
{
    for(z62_u32 i=0;i<4096u;++i) {
        if(!__atomic_exchange_n(&rv_mxic_gate,1u,__ATOMIC_ACQUIRE)) return 1;
    }
    return 0;
}

static void rv_mxic_gate_give(void)
{
    __atomic_store_n(&rv_mxic_gate,0u,__ATOMIC_RELEASE);
}

static int rv_mxic_foreign_submit(void *protocol,z62_u32 ns,void *packet,void *event)
{
    int gated=rv_mxic_gate_take();
    ++rv_mxic_foreign;
    z62_u32 target=rv_mxic_active ? rv_mxic_restore_control : 0u;
    if(target && RH_WORD(RVM_CONTROL)==0u) rv_mxic_set(target);
    if(gated) rv_mxic_gate_give();
    int status=RH_CALL(rv_mxic_orig_submit,int,void *,z62_u32,void *,void *)(protocol,ns,packet,event);
    gated=rv_mxic_gate_take();
    if(rv_mxic_foreign) --rv_mxic_foreign;
    if(gated) rv_mxic_gate_give();
    return status;
}

static int rv_mxic_submit_hook(void *protocol,z62_u32 ns,void *packet,void *event)
{
    if(!rv_mxic_orig_submit)
        return 0;
    if(!rv_mxic_active) {
        z62_u32 sp=rv_mxic_sp();
        if(rv_mxic_anchor-sp>=4096u)
            return rv_mxic_foreign_submit(protocol,ns,packet,event);
        return RH_CALL(rv_mxic_orig_submit,int,void *,z62_u32,void *,void *)(protocol,ns,packet,event);
    }
    ++rv_mxic_win.active_calls;
    z62_u32 caller=(z62_u32)__builtin_return_address(0)&~1u;
    z62_u32 bytes=packet ? RH_WORD((z62_u32)packet+0x0cu) : 0;
    z62_u32 address=packet ? RH_WORD((z62_u32)packet+8u) : 0;
    rv_mxic_win.last_caller=caller;
    rv_mxic_win.last_bytes=bytes;
    rv_mxic_win.last_address=address;
    rv_mxic_win.last_event=(z62_u32)event;
    z62_u32 sp=rv_mxic_sp();
    int foreign=rv_mxic_anchor-sp>=4096u;
    if(event) {
        ++rv_mxic_win.rej_event;
        return foreign ? rv_mxic_foreign_submit(protocol,ns,packet,event) :
            RH_CALL(rv_mxic_orig_submit,int,void *,z62_u32,void *,void *)(protocol,ns,packet,event);
    }
    if(caller!=0x1051676au) {
        ++rv_mxic_win.rej_caller;
        return foreign ? rv_mxic_foreign_submit(protocol,ns,packet,event) :
            RH_CALL(rv_mxic_orig_submit,int,void *,z62_u32,void *,void *)(protocol,ns,packet,event);
    }
    if(foreign) {
        ++rv_mxic_win.rej_stack;
        return rv_mxic_foreign_submit(protocol,ns,packet,event);
    }
    ++rv_mxic_win.accepted;
    if(rv_mxic_buf_end>rv_mxic_buf_begin && address>=rv_mxic_buf_begin &&
       address<=rv_mxic_buf_end && bytes && bytes<=rv_mxic_buf_end-address)
        ++rv_mxic_win.inside;
    int window=0;
    int gated=rv_mxic_gate_take();
    if(gated) {
        if(!rv_mxic_foreign) {
            window=rv_mxic_begin();
        } else {
            z62_u32 target=rv_mxic_restore_control;
            if(target && RH_WORD(RVM_CONTROL)==0u) rv_mxic_set(target);
            ++rv_mxic_win.handoffs;
        }
        rv_mxic_gate_give();
    } else {
        z62_u32 target=rv_mxic_restore_control;
        if(target && RH_WORD(RVM_CONTROL)==0u) rv_mxic_set(target);
        ++rv_mxic_win.handoffs;
    }
    z62_u32 start=RH_WORD(RH_TICK);
    int status=RH_CALL(rv_mxic_orig_submit,int,void *,z62_u32,void *,void *)(protocol,ns,packet,event);
    z62_u32 elapsed=RH_WORD(RH_TICK)-start;
    rv_mxic_win.last_status=(z62_u32)status;
    if(window) rv_mxic_end(status ? 0u : bytes,elapsed);
    ++rv_mxic_win.submits;
    return status;
}

static void rv_mxic_discover(void)
{
    if(rv_mxic_win.probe_done) return;
    rv_mxic_win.probe_done=1;
    const z62_u32 known=0xc2cf2c10u;
    z62_u32 candidates[2]={known,0};
    for(z62_u32 i=0;i<2u && candidates[i];++i) {
        z62_u32 addr=candidates[i];
        if(RH_WORD(addr)==0x454d564eu && RH_WORD(addr+0x34u)==RVM_SUBMIT) {
            rv_mxic_win.controller=addr;
            rv_mxic_win.slot=addr+0x34u;
            rv_mxic_win.slot_off=0x34u;
            rv_mxic_slot=(volatile z62_u32 *)(addr+0x34u);
            ++rv_mxic_win.probe_hits;
            return;
        }
    }
    /* Bounded fallback near the known NVMe controller, never a full-RAM scan. */
    for(z62_u32 addr=0xc2c00000u;addr<=0xc2d00000u-0x100u;addr+=4u) {
        if(RH_WORD(addr)!=0x454d564eu) continue;
        ++rv_mxic_win.probe_hits;
        if(RH_WORD(addr+0x34u)==RVM_SUBMIT) {
            rv_mxic_win.controller=addr;
            rv_mxic_win.slot=addr+0x34u;
            rv_mxic_win.slot_off=0x34u;
            rv_mxic_slot=(volatile z62_u32 *)(addr+0x34u);
            return;
        }
    }
    rv_mxic_win.mode=0;
}

static void rv_mxic_install(void)
{
    if(!rv_mxic_slot || rv_mxic_orig_submit) return;
    z62_u32 actual=*rv_mxic_slot;
    if(actual!=(RVM_SUBMIT&~1u) && actual!=RVM_SUBMIT) {
        rv_mxic_win.mode=1;
        return;
    }
    z62_u32 expected=actual;
    z62_u32 hook=((z62_u32)rv_mxic_submit_hook)|1u;
    if(__atomic_compare_exchange_n(rv_mxic_slot,&expected,hook,0,__ATOMIC_ACQ_REL,__ATOMIC_RELAXED)) {
        rv_mxic_orig_submit=actual;
        rv_mxic_win.mode=2;
    } else {
        rv_mxic_win.mode=1;
    }
}

static void rv_mxic_remove(void)
{
    if(rv_mxic_orig_submit && rv_mxic_slot) {
        z62_u32 ours=((z62_u32)rv_mxic_submit_hook)|1u;
        __atomic_compare_exchange_n(rv_mxic_slot,&ours,rv_mxic_orig_submit,0,__ATOMIC_ACQ_REL,__ATOMIC_RELAXED);
        rv_mxic_orig_submit=0;
    }
}
#endif

#if Z62_RAW12_SINGLE_EXPORT || Z62_RAW12_VIDEO
static z62_u32 raw12_export_write(int file,void *buffer,z62_u32 size)
{
    z62_u32 offset=0;
    while(offset<size) {
        z62_u32 count=size-offset,actual=0;
        z62_u32 limit=65536u;
#if Z62_RAW12_WRITE_BENCH
        limit=262144u;
#endif
#if Z62_RAW12_VIDEO
        limit=Z62_RAW12_VIDEO_WRITE_CHUNK;
#endif
        if(count>limit) count=limit;
        struct { z62_u32 kind; void *buffer; z62_u32 capacity; } request={1,(unsigned char *)buffer+offset,count};
#if Z62_RAW12_VIDEO
        z62_u32 clean_start=RH_WORD(RH_TICK);
#endif
        RH_CALL(0x1034bdad,void,void *,z62_u32)(request.buffer,count);
#if Z62_RAW12_VIDEO
        z62_u32 clean_elapsed=RH_WORD(RH_TICK)-clean_start;
        z62_u32 write_start=RH_WORD(RH_TICK);
#endif
#if Z62_RAW12_VIDEO_MXIC_TEST
        z62_u32 mxic_now[4]={RH_WORD(0x20012618u),RH_WORD(0x20012490u),RH_WORD(0x200124a0u),RH_WORD(0x20015010u)};
        ++rv_mxic_calls;
        if(mxic_now[1]==mxic_now[2] &&
           (mxic_now[1]==0x00500002u || mxic_now[1]==0x00940002u) &&
           (mxic_now[3]==0xfcfcfc00u || mxic_now[3]==0xfcfcfcf0u ||
            mxic_now[3]==0xf8f8fc00u || mxic_now[3]==0xf8f8fcf0u)) ++rv_mxic_hd_calls;
        if(mxic_now[0]!=0x01000002u) ++rv_mxic_control_nonvideo;
        if(rv_mxic_calls==1u) for(z62_u32 i=0;i<4u;++i) rv_mxic_first[i]=mxic_now[i];
        for(z62_u32 i=0;i<4u;++i) rv_mxic_write_before[i]=mxic_now[i];
#endif
#if Z62_RAW12_VIDEO_MXIC_WINDOW
        int rv_mxic_coarse=0;
        z62_u32 rv_mxic_t0=0;
        if(rv_mxic_win.probe_done) {
            rv_mxic_anchor=rv_mxic_sp();
            rv_mxic_buf_begin=(z62_u32)request.buffer;
            rv_mxic_buf_end=rv_mxic_buf_begin+count;
            __atomic_store_n(&rv_mxic_active,1u,__ATOMIC_RELEASE);
            if(!rv_mxic_orig_submit) {
                rv_mxic_coarse=rv_mxic_begin();
                rv_mxic_t0=RH_WORD(RH_TICK);
            }
        }
#endif
#if Z62_RAW12_VIDEO_DIRECT_WRITE
        z62_u32 result=RH_CALL(0x104739c9,z62_u32,int,const void *,z62_u32,z62_u32 *)(file,request.buffer,count,&actual);
#else
        z62_u32 result=RH_CALL(0x105c17e5,z62_u32,int,void *,z62_u32,z62_u32 *)(file,&request,count,&actual);
#endif
#if Z62_RAW12_VIDEO_MXIC_WINDOW
        if(rv_mxic_win.probe_done) {
            __atomic_store_n(&rv_mxic_active,0u,__ATOMIC_RELEASE);
            if(rv_mxic_coarse) rv_mxic_end((result || actual!=count) ? 0u : actual,RH_WORD(RH_TICK)-rv_mxic_t0);
        }
#endif
#if Z62_RAW12_VIDEO_MXIC_TEST
        mxic_now[0]=RH_WORD(0x20012618u);
        mxic_now[1]=RH_WORD(0x20012490u);
        mxic_now[2]=RH_WORD(0x200124a0u);
        mxic_now[3]=RH_WORD(0x20015010u);
        for(z62_u32 i=0;i<4u;++i) {
            rv_mxic_write_after[i]=mxic_now[i];
            rv_mxic_last[i]=mxic_now[i];
        }
        if(rv_mxic_write_samples<0xffffffffu) ++rv_mxic_write_samples;
        if(mxic_now[1]==mxic_now[2] &&
           (mxic_now[1]==0x00500002u || mxic_now[1]==0x00940002u) &&
           (mxic_now[3]==0xfcfcfc00u || mxic_now[3]==0xfcfcfcf0u ||
            mxic_now[3]==0xf8f8fc00u || mxic_now[3]==0xf8f8fcf0u)) ++rv_mxic_write_hd_samples;
#endif
#if Z62_RAW12_VIDEO
        z62_u32 write_elapsed=RH_WORD(RH_TICK)-write_start;
        z62_u32 trace_index=rv_write_trace_next;
        rv_write_trace_offset=rv_file_offset;
        z62_u32 *stage_stats=rv_write_stage_stats[rv_write_trace_stage<=4u ? rv_write_trace_stage : 0u];
        rv_write_trace[trace_index][0]=rv_write_trace_stage;
        rv_write_trace[trace_index][1]=rv_write_trace_ordinal;
        rv_write_trace[trace_index][2]=rv_write_trace_slot;
        rv_write_trace[trace_index][3]=rv_write_trace_offset;
        rv_write_trace[trace_index][4]=count;
        rv_write_trace[trace_index][5]=clean_elapsed;
        rv_write_trace[trace_index][6]=write_elapsed;
        rv_write_trace[trace_index][7]=result;
        rv_write_trace[trace_index][8]=actual;
        rv_write_trace_next=(trace_index+1u)%12u;
        if(rv_write_trace_count<12u) ++rv_write_trace_count;
        ++stage_stats[0];
        stage_stats[1]+=actual;
        stage_stats[2]+=clean_elapsed;
        if(clean_elapsed>stage_stats[3]) stage_stats[3]=clean_elapsed;
        stage_stats[4]+=write_elapsed;
        if(write_elapsed>stage_stats[5]) stage_stats[5]=write_elapsed;
        if(result || actual!=count) ++stage_stats[6];
        stage_stats[7]=rv_write_trace_offset+actual;
        rv_file_offset+=actual;
        ++rv_card_write_calls;
        rv_card_write_bytes+=actual;
        rv_card_clean_total_ticks+=clean_elapsed;
        if(clean_elapsed>rv_card_clean_max_ticks) rv_card_clean_max_ticks=clean_elapsed;
        rv_card_write_total_ticks+=write_elapsed;
        if(write_elapsed>rv_card_write_max_ticks) rv_card_write_max_ticks=write_elapsed;
        if(write_elapsed<24000u) ++rv_card_write_buckets[0];
        else if(write_elapsed<240000u) ++rv_card_write_buckets[1];
        else if(write_elapsed<2400000u) ++rv_card_write_buckets[2];
        else ++rv_card_write_buckets[3];
        if(result || actual!=count) ++rv_card_write_failures;
#endif
        if(result || actual!=count) return result ? result : 1;
        offset+=count;
    }
    return 0;
}
#endif

#if Z62_NEF_DUMP
#include "nef_dump.h"
#endif
#if Z62_RAW12_WRITE_BENCH
#include "raw12_write_bench.h"
#endif
#if Z62_RAW12_WRITE_LATENCY_BENCH
#include "write_latency_bench.h"
#endif
#if Z62_RAW12_WRITE_ZRV_BENCH && !Z62_RAW12_WRITE_ZRV_BENCH_DUAL
#include "write_zrv_bench.h"
#endif
#if Z62_RAW12_WRITE_ZRV_BENCH_DUAL
#include "write_zrv_dual_bench.h"
#endif
#if Z62_RAW12_STANDBY_PROBE
#include "standby_probe.h"
#endif
#if Z62_RAW12_VIDEO
#include "raw12_video.h"
#endif
#if Z62_RAW12_VIDEO && Z62_WITH_OPENGATE
#include "opengate.h"
#endif

#if Z62_RAW12_VIDEO || Z62_NEF_DUMP || Z62_RAW12_WRITE_BENCH || Z62_RAW12_WRITE_LATENCY_BENCH || Z62_RAW12_WRITE_ZRV_BENCH
static void raw12_capture_step(void)
{
#if Z62_RAW12_VIDEO
    rv_step();
#elif Z62_NEF_DUMP
    nef_dump_step();
#elif Z62_RAW12_WRITE_LATENCY_BENCH
    write_latency_bench_step();
#elif Z62_RAW12_WRITE_ZRV_BENCH
#if Z62_RAW12_WRITE_ZRV_BENCH_DUAL
    wdb_step();
#else
    write_zrv_bench_step();
#endif
#elif Z62_RAW12_WRITE_BENCH
    raw12_write_bench_step();
#endif
}
#endif

static void raw12_hook_worker(void *ignored)
{
    (void)ignored;
#if Z62_RAW12_VIDEO
    z62_u32 maintenance_tick=RH_WORD(RH_TICK)-48000u*5u;
#endif
    for(;;) {
        ++raw12_hook_worker_iterations;
#if Z62_RAW12_VIDEO
#if Z62_WITH_OPENGATE
        z62_opengate_step();
#endif
        z62_u32 maintenance_now=RH_WORD(RH_TICK);
        if((z62_u32)(maintenance_now-maintenance_tick)>=48000u*5u) {
            maintenance_tick=maintenance_now;
            movie_sink_refresh();
            z62_ei_update();
        }
#endif
        z62_u32 callback=RH_WORD(RH_MIPU_SLOT);
        if(callback!=(z62_u32)raw12_hook_event && raw12_hook_rom_function(callback)) {
            raw12_hook_native=callback;
            __asm__ volatile("dmb sy" ::: "memory");
            RH_WORD(RH_MIPU_SLOT)=(z62_u32)raw12_hook_event;
            ++raw12_hook_installs;
        }
#if Z62_RAW12_STANDBY_PROBE
        standby_probe_step();
#endif
#if Z62_RAW12_VIDEO || Z62_NEF_DUMP || Z62_RAW12_WRITE_BENCH || Z62_RAW12_WRITE_LATENCY_BENCH || Z62_RAW12_WRITE_ZRV_BENCH
        if(RH_WORD(RH_MIPU_SLOT)==(z62_u32)raw12_hook_event) {
#if Z62_RAW12_VIDEO
            if(z62_user_config_get(RH_RAW12_CONFIG_KEY,1u)) raw12_capture_step();
            else if(RH_BYTE(RH_MOVIE_ACTIVE)!=1u) rv_start_attempted=0;
#else
            raw12_capture_step();
#endif
        }
#endif
#if Z62_PORTRAIT_POPUP_DIAG
        if(!rv_open && RH_BYTE(RH_MOVIE_ACTIVE)!=1u) portrait_popup_export_step();
#endif
        z62_u32 delay=10;
#if Z62_RAW12_VIDEO
        if(rv_open && (raw12_single_fps_numerator>=50u || raw12_single_fps_numerator==60000u))
            delay=(__atomic_load_n(&raw12_hook_frames,__ATOMIC_RELAXED)!=rv_last_frame) ? 0u : 1u;
#endif
        if(delay) RH_CALL(0x103dec95,void,z62_u32)(delay);
    }
}

static z62_u32 raw12_hook_only_install(void)
{
    const unsigned char *original=(const unsigned char *)RH_CALL(0x103d655b,z62_u32,z62_u32)(0x10005);
    for(z62_u32 i=0;i<28;++i) raw12_hook_descriptor[i]=original[i];
#if Z62_RAW12_VIDEO
    rv_hook_template_core=raw12_hook_descriptor[0];
    rv_hook_template_priority=*(z62_u32 *)(raw12_hook_descriptor+4);
#endif
    raw12_hook_descriptor[0]=Z62_RAW12_HOOK_CORE;
#if Z62_RAW12_HOOK_PRIORITY
    *(z62_u32 *)(raw12_hook_descriptor+4)=Z62_RAW12_HOOK_PRIORITY;
#endif
    *(z62_u32 *)(raw12_hook_descriptor+8)=8192;
    *(unsigned short *)(raw12_hook_descriptor+26)=0;
#if Z62_RAW12_VIDEO
    rv_hook_applied_core=raw12_hook_descriptor[0];
    rv_hook_applied_priority=*(z62_u32 *)(raw12_hook_descriptor+4);
#endif
    RH_CALL(0x103debc7,int,void *,void (*)(void *),void *)(raw12_hook_task,raw12_hook_worker,raw12_hook_descriptor);
    if((int)raw12_hook_task[0]<=0) return 1;
#if Z62_RAW12_VIDEO
    for(z62_u32 i=0;i<28;++i) rv_card_descriptor[i]=original[i];
    rv_card_descriptor[0]=Z62_RAW12_CARD_CORE;
#if Z62_RAW12_CARD_PRIORITY
    *(z62_u32 *)(rv_card_descriptor+4)=Z62_RAW12_CARD_PRIORITY;
#endif
    *(z62_u32 *)(rv_card_descriptor+8)=8192;
    *(unsigned short *)(rv_card_descriptor+26)=0;
    RH_CALL(0x103debc7,int,void *,void (*)(void *),void *)(rv_card_task,rv_card_writer,rv_card_descriptor);
    if((int)rv_card_task[0]<=0) return 5;
    if(RH_CALL(0x1035c987,int,void *)(rv_card_task)) return 6;
#endif
#if Z62_RAW12_WRITE_ZRV_BENCH_DUAL
    for(z62_u32 i=0;i<28;++i) wdb_descriptor[i]=original[i];
    wdb_descriptor[0]=2;
    *(z62_u32 *)(wdb_descriptor+8)=8192;
    *(unsigned short *)(wdb_descriptor+26)=0;
    RH_CALL(0x103debc7,int,void *,void (*)(void *),void *)(wdb_task,wdb_worker,wdb_descriptor);
    if((int)wdb_task[0]<=0) return 7;
    if(RH_CALL(0x1035c987,int,void *)(wdb_task)) return 9;
#endif
    if(RH_CALL(0x1035c987,int,void *)(raw12_hook_task)) return 2;
#if Z62_WITH_OPENGATE
    og_frame_border_install();
#endif
    return 0;
}
#endif
