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
#define OG_VIDEO_OPEN_COUNT 5u
#define OG_VIDEO_TOTAL_ROWS (OG_VIDEO_ROW_COUNT+OG_VIDEO_OPEN_COUNT)
#define OG_VIDEO_SLOW_ROW 12u
#define OG_VIDEO_FHD60_ROW 7u
#define OG_VIDEO_FHD50_ROW 8u
#define OG_VIDEO_FHD30_ROW 9u
#define OG_VIDEO_FHD25_ROW 10u
#define OG_VIDEO_FHD24_ROW 11u
#define OG_VIDEO_OPEN24_ROW 12u
#define OG_VIDEO_OPEN25_ROW 13u
#define OG_VIDEO_OPEN30_ROW 14u
#define OG_VIDEO_OPEN50_ROW 15u
#define OG_VIDEO_OPEN60_ROW 16u
#define OG_VIDEO_COUNT 0x8000fu
#define OG_VIDEO_COUNT_FINAL (OG_VIDEO_COUNT+OG_VIDEO_OPEN_COUNT)
#define OG_VIDEO_ITEM_ROW_ID_24 0x2fa0u
#define OG_VIDEO_ITEM_ROW_ID_60 0x2fa1u
#define OG_VIDEO_ITEM_ROW_ID_25 0x2fa2u
#define OG_VIDEO_ITEM_ROW_ID_30 0x2fa3u
#define OG_VIDEO_ITEM_ROW_ID_50 0x2fa4u
#define OG_VIDEO_LABEL_SLOT_24 10u
#define OG_VIDEO_LABEL_SLOT_25 11u
#define OG_VIDEO_LABEL_SLOT_30 12u
#define OG_VIDEO_LABEL_SLOT_50 13u
#define OG_VIDEO_LABEL_SLOT_60 14u
#define OG_ICON_ID_24 0x15e4u
#define OG_ICON_ID_60 0x15e5u
#define OG_ICON_ID_25 0x15e6u
#define OG_ICON_ID_30 0x15e7u
#define OG_ICON_ID_50 0x15e8u
#define OG_VIDEO_EVENT_MAX 19u

#define OG_VIDEO_PICK_FHD24 0x10596f41u
#define OG_VIDEO_PICK_FHD60 0x10596ed3u
#define OG_VIDEO_PICK_FHD25 0x10596f2bu
#define OG_VIDEO_PICK_FHD30 0x10596f15u
#define OG_VIDEO_PICK_FHD50 0x10596f01u
#define OG_OPEN_SENTINEL_24 0xffffffffu
#define OG_OPEN_SENTINEL_60 0xfffffffeu
#define OG_OPEN_SENTINEL_25 0xfffffffdu
#define OG_OPEN_SENTINEL_30 0xfffffffcu
#define OG_OPEN_SENTINEL_50 0xfffffffbu

enum {
    OG_VIDEO_ACTION_NONE=0, OG_VIDEO_ACTION_OPENGATE=1, OG_VIDEO_ACTION_STOCK=2
};

static const z62_u32 og_video_pick_original[OG_VIDEO_ROW_COUNT]={
    0x10596e3bu,0x10596e51u,0x10596e65u,0x10596e7bu,0x10596e91u,
    0x10596ea7u,0x10596ebdu,0x10596ed3u,0x10596f01u,0x10596f15u,
    0x10596f2bu,0x10596f41u,0x10596f57u,0x10596f6du,0x10596f83u
};

static z62_u32 og_video_rows[OG_VIDEO_TOTAL_ROWS][7];
static z62_u32 og_video_maps[OG_VIDEO_TOTAL_ROWS];
static z62_u32 og_video_events[OG_VIDEO_TOTAL_ROWS][OG_VIDEO_EVENT_MAX][4];
static z62_u32 og_video_menu_installed;
static volatile z62_u32 og_video_pending_action;
static volatile z62_u32 og_video_pending_stock=0xffffffffu;
static volatile z62_u32 og_video_reapply_pending;
static volatile z62_u32 og_video_reapply_running;
static volatile z62_u32 og_video_reapply_result;
static volatile z62_u32 og_video_preset_switch_pending;
static z62_u32 og_preset_bypass;
static z62_u32 og_external_preset_count;

static inline z62_u32 og_video_property(z62_u32 id)
{
    return ((z62_u32 (*)(z62_u32))0x1063f9e9u)(id);
}

static inline void og_video_call_pick(z62_u32 address)
{
    if(address) ((z62_u32 (*)(z62_u32,z62_u32,z62_u32,z62_u32))address)(0,0,0,0);
}

static inline void og_video_label(z62_u32 slot,const char *label)
{
    ((void (*)(const char *,z62_u32,z62_u32))0x10639c5bu)(label,Z62_MENU_SLOT+slot,0);
}

static z62_u32 og_video_icon_current(void)
{
    switch(z62_opengate_kind()) {
    case 2u: return OG_ICON_ID_60;
    case 3u: return OG_ICON_ID_25;
    case 4u: return OG_ICON_ID_30;
    case 5u: return OG_ICON_ID_50;
    default: return OG_ICON_ID_24;
    }
}

static z62_u32 og_video_item_row_current(void)
{
    switch(z62_opengate_kind()) {
    case 2u: return OG_VIDEO_ITEM_ROW_ID_60;
    case 3u: return OG_VIDEO_ITEM_ROW_ID_25;
    case 4u: return OG_VIDEO_ITEM_ROW_ID_30;
    case 5u: return OG_VIDEO_ITEM_ROW_ID_50;
    default: return OG_VIDEO_ITEM_ROW_ID_24;
    }
}

static void og_video_labels_write(void)
{
    if(og_video_menu_installed!=1u) return;
    og_video_label(OG_VIDEO_LABEL_SLOT_24,"OpenGate 24p");
    og_video_label(OG_VIDEO_LABEL_SLOT_25,"OpenGate 25p");
    og_video_label(OG_VIDEO_LABEL_SLOT_30,"OpenGate 30p");
    og_video_label(OG_VIDEO_LABEL_SLOT_50,"OpenGate 50p");
    og_video_label(OG_VIDEO_LABEL_SLOT_60,"OpenGate 60p");
}

static void og_video_menu_refresh_label(void)
{
    static z62_u32 shown;
    if(og_video_menu_installed!=1u || shown) return;
    shown=1u;
    og_video_labels_write();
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

static z62_u32 og_video_opengate_pick_kind(z62_u32 kind)
{
    z62_u32 result=z62_user_config_set(Z62_OPENGATE_CONFIG_KEY,kind);
    if(result!=Z62_USER_CONFIG_OK) return 1;
    og_video_pending_stock=0xffffffffu;
    og_video_pending_action=OG_VIDEO_ACTION_OPENGATE;
    og_preset_bypass=0u;
    og_external_preset_count=0u;
    return 0;
}

static z62_u32 og_video_opengate_pick_24(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)a;(void)b;(void)c;(void)d;
    return og_video_opengate_pick_kind(1u);
}

static z62_u32 og_video_opengate_pick_60(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)a;(void)b;(void)c;(void)d;
    return og_video_opengate_pick_kind(2u);
}

static z62_u32 og_video_opengate_pick_25(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)a;(void)b;(void)c;(void)d;
    return og_video_opengate_pick_kind(3u);
}

static z62_u32 og_video_opengate_pick_30(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)a;(void)b;(void)c;(void)d;
    return og_video_opengate_pick_kind(4u);
}

static z62_u32 og_video_opengate_pick_50(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)a;(void)b;(void)c;(void)d;
    return og_video_opengate_pick_kind(5u);
}

static z62_u32 og_video_copy_events(z62_u32 dest,z62_u32 events_address,z62_u32 stock_index)
{
    const volatile z62_u32 *src=(const volatile z62_u32 *)events_address;
    for(z62_u32 i=0;i<OG_VIDEO_EVENT_MAX;++i) {
        z62_u32 ev=src[i*4u],fn=src[i*4u+1u],pred=src[i*4u+2u],dest_word=src[i*4u+3u];
        if(stock_index<OG_VIDEO_ROW_COUNT && fn==og_video_pick_original[stock_index])
            fn=og_video_stock_wrappers[stock_index];
        else if(stock_index==OG_OPEN_SENTINEL_24 && fn==OG_VIDEO_PICK_FHD24)
            fn=(z62_u32)og_video_opengate_pick_24;
        else if(stock_index==OG_OPEN_SENTINEL_60 && fn==OG_VIDEO_PICK_FHD60)
            fn=(z62_u32)og_video_opengate_pick_60;
        else if(stock_index==OG_OPEN_SENTINEL_25 && fn==OG_VIDEO_PICK_FHD25)
            fn=(z62_u32)og_video_opengate_pick_25;
        else if(stock_index==OG_OPEN_SENTINEL_30 && fn==OG_VIDEO_PICK_FHD30)
            fn=(z62_u32)og_video_opengate_pick_30;
        else if(stock_index==OG_OPEN_SENTINEL_50 && fn==OG_VIDEO_PICK_FHD50)
            fn=(z62_u32)og_video_opengate_pick_50;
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

static void og_video_fill_open_row(z62_u32 dest,z62_u32 src_row,
                                   z62_u32 slot,z62_u32 icon,z62_u32 row_id,
                                   z62_u32 events_address,z62_u32 sentinel)
{
    const volatile z62_u32 *src_rows=(const volatile z62_u32 *)OG_VIDEO_ROWS_SRC;
    og_video_copy_row(dest,src_rows+src_row*7u);
    og_video_rows[dest][0]=Z62_MENU_SLOT+slot;
    og_video_rows[dest][4]=0x1201u;
    og_video_rows[dest][5]=icon;
    og_video_rows[dest][6]=row_id;
    og_video_copy_events(dest,events_address,sentinel);
    og_video_maps[dest]=(z62_u32)og_video_events[dest];
}

static int og_video_menu_prepare(void)
{
    volatile z62_u32 *header=(volatile z62_u32 *)OG_VIDEO_HEADER;
    if(header[3]==(z62_u32)og_video_rows && header[4]==(z62_u32)og_video_maps &&
       header[5]==OG_VIDEO_COUNT_FINAL) return 0;
    if(header[0]!=0x1000u || header[3]!=OG_VIDEO_ROWS_SRC ||
       header[4]!=OG_VIDEO_MAPS_SRC || header[5]!=OG_VIDEO_COUNT) return 1;
    const volatile z62_u32 *src_rows=(const volatile z62_u32 *)OG_VIDEO_ROWS_SRC;
    const volatile z62_u32 *src_maps=(const volatile z62_u32 *)OG_VIDEO_MAPS_SRC;
    if(src_rows[0]!=0x806u ||
       src_rows[OG_VIDEO_FHD60_ROW*7u]!=0x6e5u ||
       src_rows[OG_VIDEO_FHD60_ROW*7u+6u]!=0x196du ||
       src_rows[OG_VIDEO_FHD24_ROW*7u]!=0x6e9u ||
       src_rows[OG_VIDEO_FHD24_ROW*7u+6u]!=0x1971u) return 1;
    for(z62_u32 i=0;i<OG_VIDEO_ROW_COUNT;++i) {
        z62_u32 events=src_maps[i];
        if(events<0x11000000u || events>=0x12600000u) return 1;
        z62_u32 dest=i+(i>=OG_VIDEO_SLOW_ROW ? OG_VIDEO_OPEN_COUNT : 0u);
        og_video_copy_row(dest,src_rows+i*7u);
        if(og_video_copy_events(dest,events,i)) return 1;
        og_video_maps[dest]=(z62_u32)og_video_events[dest];
    }
    og_video_fill_open_row(OG_VIDEO_OPEN24_ROW,OG_VIDEO_FHD24_ROW,
        OG_VIDEO_LABEL_SLOT_24,OG_ICON_ID_24,OG_VIDEO_ITEM_ROW_ID_24,
        src_maps[OG_VIDEO_FHD24_ROW],OG_OPEN_SENTINEL_24);
    og_video_fill_open_row(OG_VIDEO_OPEN25_ROW,OG_VIDEO_FHD25_ROW,
        OG_VIDEO_LABEL_SLOT_25,OG_ICON_ID_25,OG_VIDEO_ITEM_ROW_ID_25,
        src_maps[OG_VIDEO_FHD25_ROW],OG_OPEN_SENTINEL_25);
    og_video_fill_open_row(OG_VIDEO_OPEN30_ROW,OG_VIDEO_FHD30_ROW,
        OG_VIDEO_LABEL_SLOT_30,OG_ICON_ID_30,OG_VIDEO_ITEM_ROW_ID_30,
        src_maps[OG_VIDEO_FHD30_ROW],OG_OPEN_SENTINEL_30);
    og_video_fill_open_row(OG_VIDEO_OPEN50_ROW,OG_VIDEO_FHD50_ROW,
        OG_VIDEO_LABEL_SLOT_50,OG_ICON_ID_50,OG_VIDEO_ITEM_ROW_ID_50,
        src_maps[OG_VIDEO_FHD50_ROW],OG_OPEN_SENTINEL_50);
    og_video_fill_open_row(OG_VIDEO_OPEN60_ROW,OG_VIDEO_FHD60_ROW,
        OG_VIDEO_LABEL_SLOT_60,OG_ICON_ID_60,OG_VIDEO_ITEM_ROW_ID_60,
        src_maps[OG_VIDEO_FHD60_ROW],OG_OPEN_SENTINEL_60);
    og_video_label(OG_VIDEO_LABEL_SLOT_24,"OpenGate 24p");
    og_video_label(OG_VIDEO_LABEL_SLOT_25,"OpenGate 25p");
    og_video_label(OG_VIDEO_LABEL_SLOT_30,"OpenGate 30p");
    og_video_label(OG_VIDEO_LABEL_SLOT_50,"OpenGate 50p");
    og_video_label(OG_VIDEO_LABEL_SLOT_60,"OpenGate 60p");
    __asm__ volatile("dmb sy" ::: "memory");
    header[3]=(z62_u32)og_video_rows;
    header[4]=(z62_u32)og_video_maps;
    __asm__ volatile("dmb sy" ::: "memory");
    header[5]=OG_VIDEO_COUNT_FINAL;
    __asm__ volatile("dmb sy" ::: "memory");
    return 0;
}
#endif
