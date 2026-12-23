/* SPDX-License-Identifier: MIT */
/* Framing-grid port for Z6II C 1.70 (from z7ii-extensions grid_trace.c).
 *
 * Hooks the two native GUI dispatch slots, intercepts grid-drawing packets
 * and rewrites their 48-byte descriptors for the selected style. The stock
 * framing-grid menu page is rewritten by grid_menu.h; the selected style is
 * persisted through the module config (grid_settings.h).
 *
 * Not ported (phase 1): the CUSTOM_DISP display-follow path (z7ii
 * 0x1063644b is misaligned on that generation; Z6II candidates unverified)
 * and the card trace export (Z6II file-I/O service addresses unmapped).
 *
 * Verified constants (QEMU + static, docs/research-notes.md):
 *   dispatch slots 0xc1d02098/0xc1d0da44 hold 0x104dac73/0x10447d3f
 *   ("DispVH00" descriptor tables, slot = entry base + 0x24)
 *   mode byte 0xc1808554 (0 = LCD/photo), property getter 0x1063f9e9 (key 0x112d)
 */
#include "z62.h"
#include "grid_menu.h"
#include "grid_settings.h"
#ifndef Z62_GRID_GEOMETRY
#define Z62_GRID_GEOMETRY 1
#endif
#ifdef Z62_GRID_GEOMETRY
#include "grid_geometry.h"
#include "menu_locale.h"
#endif

typedef z62_u32 u32;
typedef u32 (*handler)(void *,u32,u32,u32);
#define PRIMARY_SLOT ((volatile u32 *)0xc1d02098u)
#define SECONDARY_SLOT ((volatile u32 *)0xc1d0da44u)
#define PRIMARY_HANDLER 0x104dac73u
#define SECONDARY_HANDLER 0x10447d3fu

#ifdef Z62_PHOTO_ZEBRA
static void zebra_packet_update(u32 channel,const void *message);
static void zebra_packet_complete(u32 command,u32 result);
static u32 zebra_packet_cancel(const void *message);
#ifdef Z62_GRID_WITH_PORTRAIT
static u32 grid_zebra_ready;
#endif
#endif

volatile u32 selected_style;

#ifdef Z62_GRID_PROBE
volatile struct z62_grid_pick_probe grid_pick_probe;
#endif

#ifdef Z62_GRID_PROBE
/* QEMU diagnostic: capture-path activity counters for a grid that does not
 * reach the screen. The struct lives in module BSS; the run script snapshots
 * it at several virtual seconds. Release builds compile every marker out.
 * Fields: hook invocations, the display message codes actually seen (the
 * 0x4206xxxx grid codes are inherited from the Z7II generator and were never
 * verified on this firmware), batch/entry/type-4 counts, transform outcomes,
 * and the native grid property read at install. */
static volatile struct {
    u32 primary_calls;
    u32 secondary_calls;
    u32 code_4206_any;
    u32 code_p_42061004;
    u32 code_s_42060004;
    u32 code_s_42062004;
    u32 code_ring[16];
    u32 ring_idx;
    u32 batches;
    u32 entries;
    u32 type4;
    u32 xform_ok;
    u32 xform_off;
    u32 xform_invalid;
    u32 style_at_last;
    u32 native_prop;
    u32 installed;
    /* v3 additions: the Z6II secondary channel was observed carrying
     * 0x4206001f, not the z7ii 0x42060004/0x42062004. Count the immediate+1
     * variants too, and ring the message code of every packet that actually
     * yields a parsed display batch. */
    u32 code_p_42061005;
    u32 code_s_42060005;
    u32 code_s_42062005;
    u32 batch_code_ring[8];
    u32 batch_code_idx;
    /* v4 additions: direct-enable diagnostic (bypasses menu navigation). The
     * stock ON stub at 0x106ce180 is `movs r1,#1; movw r0,#0x112d;
     * b.w 0x1063f9f4` — it ignores the menu-framework args and just writes
     * property 0x112d. prop_after_direct reads the property back. */
    u32 direct_enable;
    u32 prop_after_direct;
    /* v5 additions: the run #14 probe showed xform_invalid with style=FOUR,
     * i.e. the inherited z7ii geometry layout does not match the Z6II
     * type-4 descriptors. Snapshot the first three type-4 descriptors —
     * pointer, channel, style, 48 bytes before and after grid_transform,
     * and the return value — so the Z6II descriptor layout can be decoded
     * offline. Bounded: no growth past three snapshots; the transform
     * itself keeps running for every descriptor.
     * v5.1 (run #15 decoded the layout as identical): add a second
     * transform call per snapshot to prove idempotence — the second call
     * must return the same value and leave every byte unchanged. */
    u32 desc_count;
    u32 desc_ptr[3];
    u32 desc_chan[3];
    u32 desc_style[3];
    u32 desc_ret[3];
    u32 desc_ret2[3];
    u32 desc_delta2[3];
    u32 desc_before[3][12];
    u32 desc_after[3][12];
} grid_probe;
#define GRID_MARK(f)  do { grid_probe.f++; } while (0)
#define GRID_SET(f,v) do { grid_probe.f = (v); } while (0)
#define GRID_RING(c)  do { grid_probe.code_ring[grid_probe.ring_idx & 15u] = (c); \
                          grid_probe.ring_idx++; } while (0)
#define GRID_RING_BATCH(c) do { grid_probe.batch_code_ring[grid_probe.batch_code_idx & 7u] = (c); \
                                grid_probe.batch_code_idx++; } while (0)
#else
#define GRID_MARK(f)  ((void)0)
#define GRID_SET(f,v) ((void)0)
#define GRID_RING(c)  ((void)0)
#define GRID_RING_BATCH(c) ((void)0)
#endif

/* Z6II display-task RAM window; every observed live structure lives in
 * 0xc18xxxxx-0xc2dxxxxx. The wide bound mirrors the z7ii generator's
 * generosity; the multi-stage packet filters below still guard dereferences. */
static u32 ram(u32 address,u32 bytes)
{
    return !(address&3u) && address>=0xc0000000u &&
           bytes<=0x10000000u && address<=0xd0000000u-bytes;
}

static void capture(u32 channel,void *message,u32 mode,u32 immediate)
{
    (void)channel;
    (void)mode;
    if(!ram((u32)message,24)) return;
    const volatile u32 *msg=message;
    u32 code=msg[4];
    GRID_RING(code);
    if((code>>16)==0x4206u) {
        GRID_MARK(code_4206_any);
        if(code==0x42061004u) GRID_MARK(code_p_42061004);
        else if(code==0x42061005u) GRID_MARK(code_p_42061005);
        else if(code==0x42060004u) GRID_MARK(code_s_42060004);
        else if(code==0x42060005u) GRID_MARK(code_s_42060005);
        else if(code==0x42062004u) GRID_MARK(code_s_42062004);
        else if(code==0x42062005u) GRID_MARK(code_s_42062005);
    }
    if(!immediate || (code!=immediate && code!=immediate+1)) return;
    u32 payload=msg[5];
    if(!ram(payload,8)) return;
    const volatile u32 *batch=(const volatile u32 *)payload;
    u32 count=batch[0],entries=batch[1];
    if(!count || count>5 || !ram(entries,count*8)) return;
    GRID_MARK(batches);
    GRID_RING_BATCH(code);
    for(u32 i=0;i<count;++i) {
        const volatile u32 *entry=(const volatile u32 *)(entries+i*8);
        GRID_MARK(entries);
        if((entry[0]&255u)!=4) continue;
        GRID_MARK(type4);
        u32 descriptor=entry[1];
        if(!ram(descriptor,48)) continue;
        u32 style=selected_style;
#ifdef Z62_GRID_GEOMETRY
        /* Keep the original pointer: deferred completion queues return it to
         * its producer. A stack or shared scratch replacement is not valid.
         */
#ifdef Z62_GRID_PROBE
        /* v5: snapshot the first three descriptors before/after the
         * transform (see the struct comment for the layout-decoding goal).
         */
        u32 slot=grid_probe.desc_count;
        u32 snapshot=slot<3u;
        const volatile u32 *dp=(const volatile u32 *)descriptor;
        if(snapshot) {
            for(u32 j=0;j<12;++j) grid_probe.desc_before[slot][j]=dp[j];
            grid_probe.desc_ptr[slot]=descriptor;
            grid_probe.desc_chan[slot]=channel;
            grid_probe.desc_style[slot]=style;
        }
        u32 done=grid_transform((void *)descriptor,style);
        if(snapshot) {
            u32 delta=0;
            for(u32 j=0;j<12;++j) grid_probe.desc_after[slot][j]=dp[j];
            grid_probe.desc_ret[slot]=done;
            /* v5.1: idempotence — a second transform of the same descriptor
             * must not change any byte (recompute from the untouched
             * endpoints yields identical values for every style). */
            grid_probe.desc_ret2[slot]=grid_transform((void *)descriptor,style);
            for(u32 j=0;j<12;++j) if(dp[j]!=grid_probe.desc_after[slot][j]) delta=1;
            grid_probe.desc_delta2[slot]=delta;
            grid_probe.desc_count=slot+1;
        }
        GRID_SET(style_at_last,style);
        if(!style || style>Z62_GRID_STYLE_MAX) GRID_MARK(xform_off);
        else if(done) GRID_MARK(xform_ok);
        else GRID_MARK(xform_invalid);
#else
        (void)grid_transform((void *)descriptor,style);
#endif
#endif
    }
}

u32 grid_primary(void *message,u32 a,u32 b,u32 c)
{
#ifdef Z62_PHOTO_ZEBRA
#ifdef Z62_GRID_WITH_PORTRAIT
    if (__atomic_load_n(&grid_zebra_ready,__ATOMIC_ACQUIRE))
#endif
    zebra_packet_update(0,message);
#endif
    GRID_MARK(primary_calls);
    capture(0,message,0xffffffffu,0x42061004);
    u32 result=((handler)PRIMARY_HANDLER)(message,a,b,c);
    return result;
}

u32 grid_secondary(void *message,u32 a,u32 b,u32 c)
{
#ifdef Z62_PHOTO_ZEBRA
#ifdef Z62_GRID_WITH_PORTRAIT
    u32 zebra_ready=__atomic_load_n(&grid_zebra_ready,__ATOMIC_ACQUIRE);
#else
    const u32 zebra_ready=1;
#endif
    u32 zebra_command=0;
    if (zebra_ready) {
        zebra_packet_update(1,message);
        if (zebra_packet_cancel(message)) return 1;
        if (ram((u32)message,24)) zebra_command=((const volatile u32 *)message)[4];
    }
#endif
    GRID_MARK(secondary_calls);
    u32 mode=*(const volatile unsigned char *)0xc1808554u;
    capture(1,message,mode,mode==0 ? 0x42060004u : mode==1 ? 0x42062004u : 0);
    u32 result=((handler)SECONDARY_HANDLER)(message,a,b,c);
#ifdef Z62_PHOTO_ZEBRA
    if (zebra_ready) zebra_packet_complete(zebra_command,result);
#endif
    return result;
}

z62_u32 grid_apply(z62_u32 style)
{
    if(style>Z62_GRID_STYLE_MAX) return 1;
    z62_grid_settings_save(style);
    return 0;
}

static z62_u32 grid_ready(const struct z62_api *api)
{
    return api->abi==Z62_ABI && api->target==Z62_TARGET && api->size>=sizeof(*api) &&
           *PRIMARY_SLOT==PRIMARY_HANDLER && *SECONDARY_SLOT==SECONDARY_HANDLER;
}

static void grid_restore_style(void)
{
    u32 native_grid=((z62_u32 (*)(z62_u32))0x1063f9e9)(0x112d);
#ifdef Z62_GRID_PROBE
    GRID_SET(native_prop,native_grid);
#endif
    selected_style=native_grid==1 ? Z62_GRID_FOUR : Z62_GRID_OFF;
    if(z62_config_current.grid_style<=Z62_GRID_STYLE_MAX)
        grid_saved_style=z62_config_current.grid_style;
    if(selected_style && grid_saved_style>=Z62_GRID_FOUR && grid_saved_style<=Z62_GRID_STYLE_MAX)
        selected_style=grid_saved_style;
}

static void grid_bind_display(void)
{
    __asm__ volatile("dmb sy" ::: "memory");
    *PRIMARY_SLOT=(u32)grid_primary;
    *SECONDARY_SLOT=(u32)grid_secondary;
    __asm__ volatile("dmb sy" ::: "memory");
}

/* Called from z62_main after portrait_init: the module config is (re)loaded
 * here so persistence also works in builds without the portrait menu path. */
z62_u32 grid_install(z62_u32 golden_text)
{
#if Z62_GRID_QEMU_TEST
    /* QEMU isolated test: the native file services behind B:\Z62MOD.CFG do
     * not complete in the idle-hijacked context; keep default in-memory
     * state. Persistence is not demonstrated by this mode. */
    struct z62_config defaults=Z62_CONFIG_DEFAULTS;
    z62_config_current=defaults;
#else
    z62_config_current=z62_config_load();
#endif
    grid_restore_style();
#if Z62_HUB
    (void)golden_text;
    (void)z62_grid_menu_publish;
#else
    z62_grid_menu_publish(golden_text);
#endif
    grid_bind_display();
#ifdef Z62_GRID_DIRECT_TEST
#ifndef Z62_GRID_DIRECT_STYLE
#define Z62_GRID_DIRECT_STYLE Z62_GRID_FOUR
#endif
    /* Diagnostic only: bypass menu navigation and turn the native grid ON by
     * calling the stock ON row stub directly (it ignores its args and writes
     * property 0x112d=1). selected_style is set so capture() rewrites the
     * geometry. Tells us whether the grid reaches the screen at all.
     * --grid-direct-style N overrides the forced style for the run #16
     * style sweep (default 4x4). */
    selected_style=Z62_GRID_DIRECT_STYLE;
    __asm__ volatile("dmb sy" ::: "memory");
    ((z62_u32 (*)(z62_u32,z62_u32,z62_u32,z62_u32))0x106ce181u)(0,0,0,0);
    GRID_MARK(direct_enable);
    GRID_SET(prop_after_direct,((z62_u32 (*)(z62_u32))0x1063f9e9)(0x112d));
#elif defined(Z62_GRID_DIRECT_OFF)
    /* Diagnostic baseline: force the native grid OFF via the stock OFF row
     * stub (property 0x112d=0). A screendump of this build diffed against the
     * Z62_GRID_DIRECT_TEST build isolates exactly the grid overlay pixels,
     * telling us whether qemu-expeed composites the grid layer at all. */
    __asm__ volatile("dmb sy" ::: "memory");
    ((z62_u32 (*)(z62_u32,z62_u32,z62_u32,z62_u32))0x106ce18bu)(0,0,0,0);
    GRID_MARK(direct_enable);
    GRID_SET(prop_after_direct,((z62_u32 (*)(z62_u32))0x1063f9e9)(0x112d));
#endif
    GRID_MARK(installed);
    return 0;
}