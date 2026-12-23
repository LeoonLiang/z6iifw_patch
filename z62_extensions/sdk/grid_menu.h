/* SPDX-License-Identifier: MIT */
#ifndef Z62_GRID_MENU_H
#define Z62_GRID_MENU_H
#include "z62.h"

/* C 1.70 native framing-grid page. This storage remains live until power-off.
 *
 * The stock page is a two-row On/Off radio (row labels are stock text IDs
 * 0x264/0x265 under title ID 0x707, layout word 2 at 0x118827bc, header[5]
 * 0x20002). publish() replaces it with a 4-row (or 5-row with 2x2) style
 * selector whose labels are dynamic ASCII pool slots 250..254.
 *
 * Runtime-verified constants (QEMU C 1.70 + static cross-check, see
 * docs/research-notes.md "阶段 1 QEMU 动态验证"):
 *   page object 0xc2b9b58c: [0]=0x01880002 [4]=0x1096daf8 [10]=0xc18509a4
 *   header 0xc18509a4: [0x1028, 0x118827bc, 0x116dee5c, 0x116e6598,
 *                      0x117237e4, 0x20002]
 *   event codes are Z7II+1 on this generation: select/OK 0x258/0x27e,
 *   ready sentinel 0x31b; stock row handlers 0x106ce181 (on) / 0x106ce18b.
 */
enum {
    Z62_GRID_OFF = 0,
    Z62_GRID_FOUR = 1,
    Z62_GRID_THIRDS = 2,
    Z62_GRID_GOLDEN = 3,
    Z62_GRID_TWO = 4
};

/* Provided by the module: return zero only after applying the requested style. */
extern volatile z62_u32 selected_style;

#ifdef Z62_GRID_PROBE
/* QEMU diagnostic: whether the rewritten page's row handlers are actually
 * reached by menu input, and what the stock property handler returns. */
struct z62_grid_pick_probe {
    z62_u32 calls;
    z62_u32 last_style;
    z62_u32 apply_ret;
    z62_u32 stock_ret;
};
extern volatile struct z62_grid_pick_probe grid_pick_probe;
#define Z62_GRID_PICK_MARK(f) (grid_pick_probe.f++)
#define Z62_GRID_PICK_SET(f,v) (grid_pick_probe.f=(v))
#else
#define Z62_GRID_PICK_MARK(f) ((void)0)
#define Z62_GRID_PICK_SET(f,v) ((void)0)
#endif
extern z62_u32 grid_apply(z62_u32 style);

#if Z62_GRID_2X2
#define Z62_GRID_STYLE_MAX Z62_GRID_TWO
#define Z62_GRID_MENU_ROWS 5u
#define Z62_GRID_MENU_LAYOUT 0x118827fcu /* row-count word == 5 */
static const unsigned char z62_grid_style_order[Z62_GRID_MENU_ROWS]={
    Z62_GRID_OFF,Z62_GRID_TWO,Z62_GRID_THIRDS,Z62_GRID_FOUR,Z62_GRID_GOLDEN
};
#else
#define Z62_GRID_STYLE_MAX Z62_GRID_GOLDEN
#define Z62_GRID_MENU_ROWS 4u
#define Z62_GRID_MENU_LAYOUT 0x118827ecu /* row-count word == 4 */
#endif
#define Z62_GRID_MENU_EVENTS 17u
#define Z62_GRID_MENU_SLOT 250u /* menu.h reserves 255/256 for setup rows. */
#define Z62_GRID_MENU_ID 0x2ff8u

typedef z62_u32 (*z62_grid_menu_fn)(z62_u32,z62_u32,z62_u32,z62_u32);

/* Label pool entry (12 bytes, base 0xc2028884): {+0 length/result,
 * +4 active text box, +8 stock-carved 51-byte region}. QEMU C 1.70 stock
 * leaves +4 empty for slots 250+ while +8 holds a pre-carved 0x33-byte
 * box region (contiguous, 0x33-spaced); z7ii stock keeps +4 allocated.
 * The native setter memsets/copies through +4, so adopt the carved
 * region into +4 when empty; both stock states then stay safe. The
 * setter later overwrites +8 with its style flag, so adoption is
 * one-way per boot. */
static z62_u32 z62_grid_label_box(z62_u32 slot,z62_u32 adopt)
{
    volatile z62_u32 *entry=(volatile z62_u32 *)(0xc2028884u+slot*12u);
    z62_u32 box=entry[1];
    if(!box) {
        if(!adopt) return 0;
        box=entry[2];
        if(box<0xc0000000u || box>0xd0000000u-0x33u) return 0;
        entry[1]=box;
    }
    if(box<0xc0000000u || box>0xd0000000u-0x33u) return 0;
    return box;
}

static struct {
    z62_u32 rows[Z62_GRID_MENU_ROWS][7];
    z62_u32 maps[Z62_GRID_MENU_ROWS];
    z62_u32 events[Z62_GRID_MENU_ROWS][Z62_GRID_MENU_EVENTS][4];
    z62_u32 callbacks[5];
} z62_grid_menu;

static z62_u32 z62_grid_menu_pick(z62_u32 style, z62_u32 a, z62_u32 b,
                                 z62_u32 c, z62_u32 d)
{
    z62_u32 result=grid_apply(style);
    Z62_GRID_PICK_MARK(calls);
    Z62_GRID_PICK_SET(last_style,style);
    Z62_GRID_PICK_SET(apply_ret,result);
    if(result) return result;
    selected_style=style;
    __asm__ volatile("dmb sy" ::: "memory");
    /* Preserve the stock property notification and persistence behavior. */
    z62_grid_menu_fn stock=(z62_grid_menu_fn)(style==Z62_GRID_OFF ? 0x106ce18bu : 0x106ce181u);
    z62_u32 stock_ret=stock(a,b,c,d);
    Z62_GRID_PICK_SET(stock_ret,stock_ret);
    return stock_ret;
}

static z62_u32 z62_grid_menu_off(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ return z62_grid_menu_pick(Z62_GRID_OFF,a,b,c,d); }
static z62_u32 z62_grid_menu_four(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ return z62_grid_menu_pick(Z62_GRID_FOUR,a,b,c,d); }
static z62_u32 z62_grid_menu_thirds(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ return z62_grid_menu_pick(Z62_GRID_THIRDS,a,b,c,d); }
static z62_u32 z62_grid_menu_golden(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ return z62_grid_menu_pick(Z62_GRID_GOLDEN,a,b,c,d); }

#if Z62_GRID_2X2
static z62_u32 z62_grid_menu_two(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ return z62_grid_menu_pick(Z62_GRID_TWO,a,b,c,d); }
#endif

static z62_u32 z62_grid_menu_init(z62_u32 page,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)b; (void)c; (void)d;
    z62_u32 row=selected_style;
#if Z62_GRID_2X2
    z62_u32 style=row;
    for(row=0;row<Z62_GRID_MENU_ROWS && z62_grid_style_order[row]!=style;++row) {}
    if(row==Z62_GRID_MENU_ROWS) row=0;
#endif
    z62_u32 id=Z62_GRID_MENU_ID+row;
    /* Match the original initializer's cursor-restoration condition. */
    if(((z62_u32 (*)(void))0x1063f18f)()!=1)
        ((void (*)(z62_u32,z62_u32))0x1063bb9b)(page,id);
    return ((z62_u32 (*)(z62_u32,z62_u32,z62_u32))0x1063de25)(page,id,1);
}

static volatile z62_u32 *const grid_menu_header=(volatile z62_u32 *)0xc18509a4u;
static volatile z62_u32 *const grid_menu_page=(volatile z62_u32 *)0xc2b9b58cu;
static const z62_u32 *const stock_grid_rows=(const z62_u32 *)0x116e6598u;
static const z62_u32 *const stock_grid_maps=(const z62_u32 *)0x117237e4u;
static const z62_u32 *const stock_grid_callbacks=(const z62_u32 *)0x1096daf8u;

static z62_u32 z62_grid_menu_ready(void)
{
    if(grid_menu_page[0]!=0x01880002 || grid_menu_page[4]!=(z62_u32)stock_grid_callbacks ||
       grid_menu_page[10]!=(z62_u32)grid_menu_header || grid_menu_header[1]!=0x118827bc ||
       grid_menu_header[3]!=(z62_u32)stock_grid_rows || grid_menu_header[4]!=(z62_u32)stock_grid_maps ||
       grid_menu_header[5]!=0x20002 || *(const z62_u32 *)Z62_GRID_MENU_LAYOUT!=Z62_GRID_MENU_ROWS ||
       stock_grid_callbacks[0]!=0x106c7ced) return 0;
    for(z62_u32 row=0;row<Z62_GRID_MENU_ROWS;++row)
        if(!z62_grid_label_box(Z62_GRID_MENU_SLOT+row,0))
            return 0;
    for(z62_u32 row=0;row<2;++row) {
        const z62_u32 *events=(const z62_u32 *)stock_grid_maps[row];
        if(events[(Z62_GRID_MENU_EVENTS-1)*4]!=0x31b) return 0;
    }
    return 1;
}

/* Publish only after all components have passed their compatibility checks. */
static void z62_grid_menu_publish(z62_u32 golden_text)
{
    const char *labels[Z62_GRID_MENU_ROWS]={
        "Off","4x4","3x3","Golden ratio",
#if Z62_GRID_2X2
        "2x2",
#endif
    };
    z62_grid_menu_fn handlers[Z62_GRID_MENU_ROWS]={
        z62_grid_menu_off,z62_grid_menu_four,z62_grid_menu_thirds,z62_grid_menu_golden,
#if Z62_GRID_2X2
        z62_grid_menu_two,
#endif
    };
    for(z62_u32 row=0;row<Z62_GRID_MENU_ROWS;++row) {
        z62_u32 style=row;
#if Z62_GRID_2X2
        style=z62_grid_style_order[row];
#endif
        z62_u32 stock_row=style==Z62_GRID_OFF ? 1u : 0u;
        const z62_u32 *events=(const z62_u32 *)stock_grid_maps[stock_row];
        for(z62_u32 col=0;col<7;++col)
            z62_grid_menu.rows[row][col]=stock_grid_rows[stock_row*7+col];
        if(style==Z62_GRID_GOLDEN && golden_text) {
            z62_grid_menu.rows[row][0]=golden_text;
        } else {
            z62_grid_menu.rows[row][0]=Z62_GRID_MENU_SLOT+row;
            z62_grid_menu.rows[row][4]=0x1200;
            if(z62_grid_label_box(Z62_GRID_MENU_SLOT+row,1))
                ((void (*)(const char *,z62_u32,z62_u32))0x10639c5b)(labels[style],Z62_GRID_MENU_SLOT+row,0);
        }
        z62_grid_menu.rows[row][6]=Z62_GRID_MENU_ID+row;
        for(z62_u32 ev=0;ev<Z62_GRID_MENU_EVENTS;++ev) {
            for(z62_u32 col=0;col<4;++col)
                z62_grid_menu.events[row][ev][col]=events[ev*4+col];
            if(events[ev*4]==0x258 || events[ev*4]==0x27e)
                z62_grid_menu.events[row][ev][1]=(z62_u32)handlers[style];
        }
        z62_grid_menu.maps[row]=(z62_u32)z62_grid_menu.events[row];
    }
    for(z62_u32 i=0;i<5;++i) z62_grid_menu.callbacks[i]=stock_grid_callbacks[i];
    z62_grid_menu.callbacks[0]=(z62_u32)z62_grid_menu_init;
    __asm__ volatile("dmb sy" ::: "memory");
    grid_menu_page[4]=(z62_u32)z62_grid_menu.callbacks;
    grid_menu_header[1]=Z62_GRID_MENU_LAYOUT;
    grid_menu_header[3]=(z62_u32)z62_grid_menu.rows;
    grid_menu_header[4]=(z62_u32)z62_grid_menu.maps;
    grid_menu_header[5]=(Z62_GRID_MENU_ROWS<<16)|Z62_GRID_MENU_ROWS;
}
#endif