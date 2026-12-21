/* SPDX-License-Identifier: MIT */
#ifndef Z62_OPENGATE_MENU_H
#define Z62_OPENGATE_MENU_H
#include "z62.h"
#include "menu.h"
#include "raw12_config.h"

#define OG_VIDEO_HEADER 0xc1852744u
#define OG_VIDEO_ROWS_SRC 0x1176c33cu
#define OG_VIDEO_MAPS_SRC 0x1178f420u
#define OG_VIDEO_ROW_COUNT 15u
#define OG_VIDEO_FHD24_ROW 11u
#define OG_VIDEO_INSERT_ROW 12u
#define OG_VIDEO_COUNT 0x8000fu
#define OG_VIDEO_ITEM_ROW_ID 0x2fa0u
#define OG_VIDEO_LABEL_SLOT 5u
#define OG_VIDEO_EVENT_MAX 19u

#define OG_VIDEO_PICK_FHD24 0x10596f41u

enum {
    OG_VIDEO_ACTION_NONE=0, OG_VIDEO_ACTION_OPENGATE=1, OG_VIDEO_ACTION_STOCK=2
};

static const z62_u32 og_video_pick_original[OG_VIDEO_ROW_COUNT]={
    0x10596e3bu,0x10596e51u,0x10596e65u,0x10596e7bu,0x10596e91u,
    0x10596ea7u,0x10596ebdu,0x10596ed3u,0x10596f01u,0x10596f15u,
    0x10596f2bu,0x10596f41u,0x10596f57u,0x10596f6du,0x10596f83u
};

static z62_u32 og_video_rows[OG_VIDEO_ROW_COUNT+1u][7];
static z62_u32 og_video_maps[OG_VIDEO_ROW_COUNT+1u];
static z62_u32 og_video_events[OG_VIDEO_ROW_COUNT+1u][OG_VIDEO_EVENT_MAX][4];
static z62_u32 og_video_menu_installed;
static volatile z62_u32 og_video_pending_action;
static volatile z62_u32 og_video_pending_stock=0xffffffffu;
static volatile z62_u32 og_video_reapply_pending;
static volatile z62_u32 og_video_reapply_running;
static volatile z62_u32 og_video_reapply_result;
static volatile z62_u32 og_video_preset_switch_pending;

static inline z62_u32 og_video_property(z62_u32 id)
{
    return ((z62_u32 (*)(z62_u32))0x1063f9e9u)(id);
}

static inline void og_video_call_pick(z62_u32 address)
{
    if(address) ((z62_u32 (*)(z62_u32,z62_u32,z62_u32,z62_u32))address)(0,0,0,0);
}

static inline void og_video_label(const char *label)
{
    z62_menu_set_label(OG_VIDEO_LABEL_SLOT,label);
}

static void og_video_menu_refresh_label(void)
{
    static z62_u32 shown=0xffffffffu;
    if(og_video_menu_installed!=1u) return;
    z62_u32 want=z62_opengate_mode();
    z62_u32 state=want ? ((og_active || og_armed) ? 1u : 3u) : (og_active ? 2u : 0u);
    if(state==shown) return;
    shown=state;
    og_video_label(state==1u ? "OpenGate 24p On" :
                   state==2u ? "OpenGate 24p Off" :
                   state==3u ? "OpenGate 24p Wait" : "OpenGate 24p");
}

static z62_u32 og_video_stock_pick(z62_u32 index,z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    if(index>=OG_VIDEO_ROW_COUNT) return 1;
    if(!z62_opengate_mode() && !og_active && !og_armed && !og_video_pending_action)
        return ((z62_u32 (*)(z62_u32,z62_u32,z62_u32,z62_u32))
                og_video_pick_original[index])(a,b,c,d);
    z62_u32 result=z62_user_config_set(Z62_OPENGATE_CONFIG_KEY,0u);
    if(result!=Z62_USER_CONFIG_OK) return result;
    og_video_pending_stock=index;
    og_video_pending_action=OG_VIDEO_ACTION_STOCK;
    return 0;
}

#define OG_VIDEO_STOCK_PICK(N) \
static z62_u32 og_video_stock_pick_##N(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d) \
{ return og_video_stock_pick(N,a,b,c,d); }
OG_VIDEO_STOCK_PICK(0) OG_VIDEO_STOCK_PICK(1) OG_VIDEO_STOCK_PICK(2)
OG_VIDEO_STOCK_PICK(3) OG_VIDEO_STOCK_PICK(4) OG_VIDEO_STOCK_PICK(5)
OG_VIDEO_STOCK_PICK(6) OG_VIDEO_STOCK_PICK(7) OG_VIDEO_STOCK_PICK(8)
OG_VIDEO_STOCK_PICK(9) OG_VIDEO_STOCK_PICK(10) OG_VIDEO_STOCK_PICK(11)
OG_VIDEO_STOCK_PICK(12) OG_VIDEO_STOCK_PICK(13) OG_VIDEO_STOCK_PICK(14)
#undef OG_VIDEO_STOCK_PICK

static const z62_u32 og_video_stock_wrappers[OG_VIDEO_ROW_COUNT]={
    (z62_u32)og_video_stock_pick_0,(z62_u32)og_video_stock_pick_1,(z62_u32)og_video_stock_pick_2,
    (z62_u32)og_video_stock_pick_3,(z62_u32)og_video_stock_pick_4,(z62_u32)og_video_stock_pick_5,
    (z62_u32)og_video_stock_pick_6,(z62_u32)og_video_stock_pick_7,(z62_u32)og_video_stock_pick_8,
    (z62_u32)og_video_stock_pick_9,(z62_u32)og_video_stock_pick_10,(z62_u32)og_video_stock_pick_11,
    (z62_u32)og_video_stock_pick_12,(z62_u32)og_video_stock_pick_13,(z62_u32)og_video_stock_pick_14
};

static z62_u32 og_video_opengate_pick(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)a;(void)b;(void)c;(void)d;
    z62_u32 result=z62_user_config_set(Z62_OPENGATE_CONFIG_KEY,1u);
    if(result!=Z62_USER_CONFIG_OK) return 1;
    og_video_pending_stock=0xffffffffu;
    og_video_pending_action=OG_VIDEO_ACTION_OPENGATE;
    return 0;
}

static z62_u32 og_video_copy_events(z62_u32 dest,z62_u32 events_address,z62_u32 stock_index)
{
    const volatile z62_u32 *src=(const volatile z62_u32 *)events_address;
    for(z62_u32 i=0;i<OG_VIDEO_EVENT_MAX;++i) {
        z62_u32 ev=src[i*4u],fn=src[i*4u+1u],pred=src[i*4u+2u],dest_word=src[i*4u+3u];
        if(stock_index<OG_VIDEO_ROW_COUNT && fn==og_video_pick_original[stock_index])
            fn=og_video_stock_wrappers[stock_index];
        else if(stock_index==0xffffffffu && fn==OG_VIDEO_PICK_FHD24)
            fn=(z62_u32)og_video_opengate_pick;
        og_video_events[dest][i][0]=ev;
        og_video_events[dest][i][1]=fn;
        og_video_events[dest][i][2]=pred;
        og_video_events[dest][i][3]=dest_word;
        if(ev==0x31bu) return 0;
    }
    return 1;
}

static void og_video_copy_row(z62_u32 dest,const volatile z62_u32 *src)
{
    for(z62_u32 col=0;col<7u;++col) og_video_rows[dest][col]=src[col];
}

static int og_video_menu_prepare(void)
{
    volatile z62_u32 *header=(volatile z62_u32 *)OG_VIDEO_HEADER;
    if(header[3]==(z62_u32)og_video_rows && header[4]==(z62_u32)og_video_maps &&
       header[5]==0x80010u) return 0;
    if(header[0]!=0x1000u || header[3]!=OG_VIDEO_ROWS_SRC ||
       header[4]!=OG_VIDEO_MAPS_SRC || header[5]!=OG_VIDEO_COUNT) return 1;
    const volatile z62_u32 *src_rows=(const volatile z62_u32 *)OG_VIDEO_ROWS_SRC;
    const volatile z62_u32 *src_maps=(const volatile z62_u32 *)OG_VIDEO_MAPS_SRC;
    if(src_rows[0]!=0x806u || src_rows[11u*7u+0u]!=0x6e9u ||
       src_rows[11u*7u+6u]!=0x1971u) return 1;
    for(z62_u32 i=0;i<OG_VIDEO_ROW_COUNT;++i) {
        z62_u32 events=src_maps[i];
        if(events<0x11000000u || events>=0x12600000u) return 1;
        z62_u32 dest=i+(i>=OG_VIDEO_INSERT_ROW ? 1u : 0u);
        og_video_copy_row(dest,src_rows+i*7u);
        if(og_video_copy_events(dest,events,i)) return 1;
        og_video_maps[dest]=(z62_u32)og_video_events[dest];
    }
    og_video_copy_row(OG_VIDEO_INSERT_ROW,src_rows+OG_VIDEO_FHD24_ROW*7u);
    og_video_rows[OG_VIDEO_INSERT_ROW][0]=Z62_MENU_SLOT+OG_VIDEO_LABEL_SLOT;
    og_video_rows[OG_VIDEO_INSERT_ROW][4]=0x1201u;
    og_video_rows[OG_VIDEO_INSERT_ROW][6]=OG_VIDEO_ITEM_ROW_ID;
    if(og_video_copy_events(OG_VIDEO_INSERT_ROW,src_maps[OG_VIDEO_FHD24_ROW],0xffffffffu)) return 1;
    og_video_maps[OG_VIDEO_INSERT_ROW]=(z62_u32)og_video_events[OG_VIDEO_INSERT_ROW];
    og_video_label("OpenGate 24p");
    __asm__ volatile("dmb sy" ::: "memory");
    header[3]=(z62_u32)og_video_rows;
    header[4]=(z62_u32)og_video_maps;
    __asm__ volatile("dmb sy" ::: "memory");
    header[5]=0x80010u;
    __asm__ volatile("dmb sy" ::: "memory");
    return 0;
}
#endif
