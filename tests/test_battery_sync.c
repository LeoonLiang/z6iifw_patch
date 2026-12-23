/* SPDX-License-Identifier: MIT
 * Linux host test. Build with clang -no-pie -Wno-pointer-to-int-cast
 * -Wno-int-to-pointer-cast tests/test_battery_sync.c -o /tmp/battery-sync
 * The mapped ranges are private anonymous pages in this process only.
 */
#define _GNU_SOURCE
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>

typedef uint32_t u32;
#define WORD(a) (*(volatile u32 *)(uintptr_t)(a))
#define BYTE(a) (*(volatile unsigned char *)(uintptr_t)(a))
#define CALL(a,r,...) ((r (*)(__VA_ARGS__))resolve(a))
enum {
    DISPLAY_OUTPUTS=0xc181d3ccu, DISPLAY_SCENE=0xc181dabdu,
    MENU_TASK_STATE=0xc1824f20u, PLAYBACK_TASK_STATE=0xc18281b8u,
    SHOOTING_MODE=0xc253dab8u, DISPLAY_SNAPSHOT=0xc202bf40u,
    APP_CURRENT=0xc1821b4cu, APP_ROOTS=0xc202f7e4u, LIVE_APP=0xc1821b50u,
    MENU_REQUEST=0xc181dae8u, LCD_W=720, LCD_H=480, LIVE=1,
    CONTAINER=0xc1801000u, SLOTS=0xc1802000u, OVERLAY=0xc1804000u,
    TEXT=0xc1805000u, RECT=0xc1806000u, OTHER=0xc1807000u
};
static u32 enabled=1, battery_painting, live_orientation, pending, clears, samples;
static u32 battery_enabled(void) { return enabled; }
static u32 orientation_read(void) { return 0; }
static u32 rotation_enabled(void) { return 1; }
static u32 current_page(void) { return LIVE; }
static u32 is_portrait(u32 n) { return n==1 || n==2; }
static u32 display_work_pending(void) { return pending; }
static void battery_clear(u32 n) { (void)n; ++clears; }
static int ram_words(u32 p,u32 count)
{ return p>=0xc1800000u && p<=0xd0000000u-count*4 && !(p&3u); }
static void (*resolve(u32 address))(void);
#include "../z62_extensions/plugins/battery_percent.c"

static u32 yes(void) { return 1; }
static u32 show(u32 p,u32 v) { WORD(p+0x28)=v; return 0; }
static void noop(void) {}
static void list(u32 p,u32 v) { (void)p; (void)v; }
static u32 label(u32 p,u32 v,u32 style) { (void)p;(void)style;return v; }
static void format(const char *s,u32 slot,u32 style)
{ (void)style; assert(slot==286 && !strcmp(s,"30%")); }
static const unsigned short *size(u32 ignored)
{ static const unsigned short wh[]={720,480}; (void)ignored; return wh; }
static void sample(u32 *info) { ++samples; info[1]=0; info[6]=30; }
static u32 stock(u32 p,u32 b,u32 c,u32 d)
{
    assert((p==TEXT || p==RECT) && b==2 && c==3 && d==4);
    assert(!WORD(OVERLAY+0x44)); /* stock first */
    return p+1;
}
static void (*resolve(u32 address))(void)
{
#define FN(f) return (void (*)(void))f
    switch(address) {
    case BATTERY_STOCK_TEXT: case BATTERY_STOCK_RECT: FN(stock);
    case 0x105260d7: case 0x106317d5: case 0x105254ab: FN(yes);
    case 0x1063839b: FN(size);
    case 0x1063940b: FN(show);
    case 0x10557a09: case 0x10524627: FN(noop);
    case 0x103fc16f: FN(sample);
    case 0x10639c5b: FN(format);
    case 0x1063941d: FN(label);
    case 0x106393df: FN(list);
    default: assert(0); FN(noop);
    }
}
static void frame(void) { battery_before_live(); battery_after_live(); }
static void draw(u32 p,u32 dirty)
{
    WORD(OVERLAY+0x44)=0;
    u32 (*fn)(u32,u32,u32,u32)=(void *)(uintptr_t)WORD(p+0x4c);
    assert(fn(p,2,3,4)==p+1);
    assert(WORD(OVERLAY+0x44)==dirty);
}
int main(void)
{
    void *start=(void *)(uintptr_t)0xc1800000u;
    assert(mmap(start,0x1400000,PROT_READ|PROT_WRITE,
                MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED_NOREPLACE,-1,0)==start);
    WORD(DISPLAY_OUTPUTS)=WORD(0xc181d3ac)=1;
    WORD(APP_ROOTS)=LIVE_APP;
    WORD(0xc202cef0)=CONTAINER;
    WORD(CONTAINER+4)=1200;
    WORD(CONTAINER+8)=SLOTS;
    WORD(SLOTS+4*1199)=battery_text_object=OVERLAY;
    WORD(OVERLAY)=BATTERY_TEXT_ID;
    WORD(0xc20295f0)=1;
    WORD(BATTERY_LAYERS+0x24)=TEXT;
    WORD(BATTERY_LAYERS+0x28)=RECT;
    WORD(BATTERY_LAYERS+48+0x24)=OTHER;
    WORD(BATTERY_LAYERS+48+0x28)=0xc1800001u;
    WORD(TEXT+0x4c)=BATTERY_STOCK_TEXT;
    WORD(RECT+0x4c)=BATTERY_STOCK_RECT;
    WORD(OTHER+0x4c)=0x12345679;
    frame();
    assert(!samples && !WORD(OVERLAY+0x28));
    BYTE(BATTERY_LAYERS+1)=1;
    frame();
    assert(samples==1 && WORD(OVERLAY+0x28));
    assert(WORD(TEXT+0x4c)==(u32)battery_native_text);
    assert(WORD(RECT+0x4c)==(u32)battery_native_rect);
    assert(WORD(OTHER+0x4c)==0x12345679);
    draw(TEXT,1); draw(RECT,1);
    WORD(SHOOTING_MODE)=1;
    BYTE(DISPLAY_SNAPSHOT+0x1a7)=2;
    battery_before_live();
    BYTE(BATTERY_LAYERS+1)=0; /* native pass hides the icon during REC */
    draw(RECT,0);
    assert(!battery_painter(OVERLAY,0,0,0));
    battery_after_live();
    assert(!WORD(OVERLAY+0x28) && clears==1);
    BYTE(BATTERY_LAYERS+9*48+1)=1;
    frame(); /* same REC state, native icon back */
    assert(WORD(OVERLAY+0x28) && samples==2);
    WORD(TEXT+0x4c)=BATTERY_STOCK_TEXT; /* constructor restored painter */
    frame(); draw(TEXT,1);
    WORD(DISPLAY_OUTPUTS)=4;
    draw(TEXT,0); frame();
    assert(!WORD(OVERLAY+0x28));
    WORD(DISPLAY_OUTPUTS)=1;
    frame();
    assert(WORD(OVERLAY+0x28));
    enabled=0; pending=1; frame(); draw(RECT,0);
    pending=0; frame();
    assert(!WORD(OVERLAY+0x28) && WORD(TEXT+0x4c)==BATTERY_STOCK_TEXT);
    assert(WORD(RECT+0x4c)==BATTERY_STOCK_RECT && !battery_bound);
    assert(WORD(OTHER+0x4c)==0x12345679);
    puts("Battery callback, visibility, rebind and restore checks passed");
}
