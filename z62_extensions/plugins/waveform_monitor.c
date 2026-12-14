/* SPDX-License-Identifier: MIT */
#include "z62.h"
#include "user_config.h"

#ifndef WORD
#define WORD(a) (*(volatile z62_u32 *)(a))
#define CALL(a, result, ...) ((result (*)(__VA_ARGS__))(a))
#endif

#define HISTOGRAM_CONFIG_KEY 0x5a620019u
#define HISTOGRAM_MODE_SHOW 0u
#define HISTOGRAM_MODE_BLANK 1u
#define GUI_UPDATE_SLOT 0xc1821b6cu
#define GUI_UPDATE 0x104e9845u
#define HIST_OBJECT_SLOT 0xc181f8ccu
#define HIST_STOCK_PAINT 0x105249a5u
#define HIST_BYTE(a) (*(volatile unsigned char *)(a))
#define HIST_ORIGIN 0xc181f8acu
#define HIST_CORNER 0xc181f8b0u
#define HIST_X 475u
#define HIST_Y 269u
#define HIST_XY(x,y) ((x)|((y)<<16))
#define HIST_FULL HIST_XY(675u,370u)
#define HIST_SMALL HIST_XY(477u,271u)

static volatile z62_u32 hist_blank_active, hist_updating, hist_in_gui, hist_small;
volatile z62_u32 histogram_trace[16];

#define WAVE_ROOT 0xc1d697dcu
static unsigned char wave_plot[2][32][64];
static unsigned wave_bank, wave_tick, wave_lock, wave_enabled, wave_generation;
static unsigned char wave_display[32][64];
static unsigned wave_x[64];
static unsigned char wave_luma[64][64];

static void wave_count(unsigned i)
{
    if (histogram_trace[i]<15) ++histogram_trace[i];
}

static int wave_span(unsigned address,unsigned bytes)
{
    if (address<0x40000000u || !bytes || address>0xffffffffu-bytes) return 0;
    for (unsigned i=address>>20;i<=((address+bytes-1)>>20);++i) {
        unsigned entry=WORD(0x10030000u+4*i)^(i<<20);
        if (entry!=0x14422u && entry!=0x14426u) return 0;
    }
    return 1;
}

static int wave_stable(unsigned holder,unsigned frame,const unsigned *snapshot,unsigned callback)
{
    __asm__ volatile("dmb sy" ::: "memory");
    for (unsigned i=0;i<8;++i) if (WORD(frame+4*i)!=snapshot[i]) return 0;
    return WORD(frame+0x84)==callback && WORD(holder)==frame;
}

static int wave_sample(void)
{
    wave_count(0);
    unsigned holder=WAVE_ROOT+0x714, frame=WORD(holder);
    if (!frame) {
        holder=WAVE_ROOT+0x718;
        frame=WORD(holder);
    }
    if (!frame) { wave_count(8); return 0; }
    wave_count(1);
    unsigned offset=frame-(WAVE_ROOT+0xf8);
    if (offset>=8*0x88 || offset%0x88) { wave_count(9); return 0; }
    wave_count(2);
    unsigned s[8];
    for (unsigned i=0;i<8;++i) s[i]=WORD(frame+4*i);
    unsigned callback=WORD(frame+0x84);
    if (s[0]!=1 || (s[1]&65535)!=2 || !(callback&1) || callback<0x10020000u || callback>=0x12000000u) return 0;
    wave_count(3);
    unsigned pitch=s[1]>>16,rows=s[3]&65535,width=s[3]>>16,height=s[4]&65535;
    unsigned left=s[4]>>16,top=s[5]&65535,y=s[6],uv=s[7];
    if (width<64 || height<64 || pitch>4096 || rows>4096 || left+width>(s[2]>>16) ||
        left+width>pitch || top+height>rows || uv<=y || uv-y<pitch*rows) return 0;
    wave_count(4);
    if (!wave_span(y,pitch*rows)) return 0;
    wave_count(5);
    for (unsigned x=0;x<64;++x) wave_x[x]=left+((2*x+1)*width>>7);
    if (!wave_stable(holder,frame,s,callback)) { wave_count(10); return 0; }
    wave_count(6);
    for (unsigned row=0;row<64;++row) {
        if (WORD(holder)!=frame) { wave_count(10); return 0; }
        unsigned line=y+(top+((2*row+1)*height>>7))*pitch;
        for (unsigned x=0;x<64;++x) wave_luma[row][x]=HIST_BYTE(line+wave_x[x]);
    }
    if (!wave_stable(holder,frame,s,callback)) { wave_count(10); return 0; }
    unsigned char (*plot)[64]=wave_plot[wave_bank^1];
    for (unsigned l=0;l<32;++l)
        for (unsigned x=0;x<64;++x) plot[l][x]=0;
    unsigned lo=255,hi=0;
    for (unsigned row=0;row<64;++row) {
        for (unsigned x=0;x<64;++x) {
            unsigned v=wave_luma[row][x];
            if (v<lo) lo=v;
            if (v>hi) hi=v;
            unsigned level=v<=16 ? 0 : v>=235 ? 31 : (v-16)*31/219;
            ++plot[level][x];
        }
    }
    histogram_trace[12]=lo>>4; histogram_trace[13]=lo&15;
    histogram_trace[14]=hi>>4; histogram_trace[15]=hi&15;
    wave_count(7);
    return 1;
}

static int hist_lcd_page(void);

z62_u32 histogram_sample_worker(void)
{
    unsigned session=__atomic_load_n(&wave_enabled,__ATOMIC_ACQUIRE);
    if (!(session&1u) || !hist_lcd_page()) return 50;
    unsigned now=CALL(0x106317d5u,z62_u32,void)();
    if (!now) return 10;
    if (session==wave_generation && wave_tick && now-wave_tick<100) return 100-(now-wave_tick);
    if (!wave_sample()) return 2;
    if (__atomic_exchange_n(&wave_lock,1,__ATOMIC_ACQUIRE)) return 2;
    if (__atomic_load_n(&wave_enabled,__ATOMIC_ACQUIRE)==session && hist_lcd_page()) {
        wave_generation=session;
        wave_bank^=1;
        wave_tick=now;
    }
    __atomic_store_n(&wave_lock,0,__ATOMIC_RELEASE);
    return 100;
}

static int wave_ready(void)
{
#if !Z62_WITH_MODULE_CONFIG
    histogram_sample_worker();
#endif
    unsigned now=CALL(0x106317d5u,z62_u32,void)();
    if (!now || __atomic_exchange_n(&wave_lock,1,__ATOMIC_ACQUIRE)) return 0;
    int ready=wave_generation==__atomic_load_n(&wave_enabled,__ATOMIC_ACQUIRE) &&
              wave_tick && now-wave_tick<=400;
    if (ready) {
        for (unsigned l=0;l<32;++l)
            for (unsigned x=0;x<64;++x) wave_display[l][x]=wave_plot[wave_bank][l][x];
    }
    __atomic_store_n(&wave_lock,0,__ATOMIC_RELEASE);
    return ready;
}

z62_u32 histogram_mode(void)
{
    return z62_user_config_get(HISTOGRAM_CONFIG_KEY, HISTOGRAM_MODE_SHOW) ==
                   HISTOGRAM_MODE_BLANK;
}

z62_u32 histogram_set_mode(z62_u32 blank)
{
    z62_u32 value = blank ? HISTOGRAM_MODE_BLANK : HISTOGRAM_MODE_SHOW;
    return z62_user_config_set(HISTOGRAM_CONFIG_KEY, value) == Z62_USER_CONFIG_OK ? 0u : 1u;
}

static int hist_lcd_page(void)
{
    return WORD(0xc253dab8u)==0 && HIST_BYTE(0xc181dabdu)==0 &&
           (WORD(0xc181d3ccu)&1u) && HIST_BYTE(0xc202bf40u+0x19e)==2 &&
           HIST_BYTE(0xc202c2c4u+0x19e)==2;
}

static void hist_tile(unsigned x,unsigned y,unsigned w,unsigned h,z62_u32 ink)
{
    _Alignas(4) unsigned short rect[4]={HIST_X+x,HIST_Y+y,w,h};
    CALL(0x10524929u,void,const unsigned short *,z62_u32)(rect,ink);
}

static unsigned wave_ink(unsigned n)
{
    return n>=4 ? 1 : n>=2 ? 0x2d7 : n ? 0x2d9 : 0;
}

static void wave_draw(void)
{
    hist_tile(0,0,200,101,0x2d9);
    hist_tile(1,1,198,99,0x2f4);
    for (unsigned y=26;y<=74;y+=24) hist_tile(1,y,198,1,0x2da);
    for (unsigned l=0;l<32;++l) {
        const unsigned char *row=wave_display[l];
        for (unsigned x=0;x<64;) {
            unsigned start=x,ink=wave_ink(row[x++]);
            while (x<64 && wave_ink(row[x])==ink) ++x;
            if (ink) hist_tile(4+3*start,95-3*l,3*(x-start),3,ink);
        }
    }
    CALL(0x1063acc1u,void,z62_u32)(0);
    wave_count(11);
}

static z62_u32 hist_panel_paint(z62_u32 obj,z62_u32 next,z62_u32 c,z62_u32 d)
{
    int clear=hist_blank_active && obj==WORD(HIST_OBJECT_SLOT) && !WORD(obj+0x28) && hist_lcd_page();
    z62_u32 result=CALL(HIST_STOCK_PAINT,z62_u32,z62_u32,z62_u32,z62_u32,z62_u32)(obj,next,c,d);
    if (!clear) return result;
    if (hist_in_gui!=obj || obj!=WORD(HIST_OBJECT_SLOT) || !hist_lcd_page() || hist_small) return result;
    if (!WORD(0xc181d3acu) || CALL(0x10623dadu,z62_u32,void)()!=0) return result;
    const unsigned short *size=CALL(0x1063839bu,const unsigned short *,z62_u32)(0);
    if (!size || size[0]!=720 || size[1]!=480) return result;
    if (WORD(HIST_ORIGIN)!=HIST_XY(HIST_X,HIST_Y) || WORD(HIST_CORNER)!=HIST_FULL) return result;
    if (!wave_ready() || !hist_lcd_page()) return result;
    wave_draw();
    z62_u32 expected=HIST_FULL;
    if (hist_lcd_page() && __atomic_compare_exchange_n(&WORD(HIST_CORNER),&expected,HIST_SMALL,0,
                                                      __ATOMIC_ACQ_REL,__ATOMIC_RELAXED)) {
        hist_small=1;
    }
    return result;
}

static z62_u32 hist_select_painter(z62_u32 blank)
{
    z62_u32 obj=WORD(HIST_OBJECT_SLOT);
    if (obj<0xc1800000u || obj>0xcfffffb0u || (obj&3u)) return 0;
    z62_u32 expected=blank ? HIST_STOCK_PAINT : (z62_u32)hist_panel_paint;
    z62_u32 desired=blank ? (z62_u32)hist_panel_paint : HIST_STOCK_PAINT;
    int swapped=__atomic_compare_exchange_n(&WORD(obj+0x4c),&expected,desired,0,
                                            __ATOMIC_ACQ_REL,__ATOMIC_RELAXED);
    return blank && (swapped || expected==desired) ? obj : 0;
}

static z62_u32 hist_gui_update(z62_u32 a, z62_u32 b, z62_u32 c, z62_u32 d)
{
    z62_u32 (*original)(z62_u32, z62_u32, z62_u32, z62_u32) =
        CALL(GUI_UPDATE, z62_u32, z62_u32, z62_u32, z62_u32, z62_u32);
    if (__atomic_exchange_n(&hist_updating, 1u, __ATOMIC_ACQUIRE)) return original(a,b,c,d);
    hist_blank_active=histogram_mode();
    z62_u32 obj=hist_select_painter(hist_blank_active && hist_lcd_page());
    unsigned session=__atomic_load_n(&wave_enabled,__ATOMIC_RELAXED);
    if ((session&1u)!=(obj!=0)) __atomic_store_n(&wave_enabled,session+1,__ATOMIC_RELEASE);
    hist_in_gui=obj;
    z62_u32 result=original(a,b,c,d);
    hist_in_gui=0;
    if (hist_small) {
        z62_u32 expected=HIST_SMALL;
        __atomic_compare_exchange_n(&WORD(HIST_CORNER),&expected,HIST_FULL,0,
                                    __ATOMIC_ACQ_REL,__ATOMIC_RELAXED);
        hist_small=0;
    }
    hist_select_painter(hist_blank_active && hist_lcd_page());
    __atomic_store_n(&hist_updating, 0u, __ATOMIC_RELEASE);
    return result;
}

z62_u32 histogram_monitor_ready(void)
{
    return WORD(GUI_UPDATE_SLOT)==GUI_UPDATE;
}

void histogram_monitor_install(void)
{
    __asm__ volatile("dmb sy" ::: "memory");
    WORD(GUI_UPDATE_SLOT)=(z62_u32)hist_gui_update;
}
