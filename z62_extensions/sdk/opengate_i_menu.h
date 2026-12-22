/* SPDX-License-Identifier: MIT */
#ifndef Z62_OPENGATE_I_MENU_H
#define Z62_OPENGATE_I_MENU_H
#include "z62.h"
#include "raw12_config.h"

#if Z62_WITH_OPENGATE

/* The i-menu movie frame size wheel model on Z6II C1.70. Stock has 15
 * entries (same order as the movie frame size/frame rate menu rows). */
#define OG_IM_RUNNING 0xc253dab8u
#define OG_IM_APP 0xc1821998u
#define OG_IM_INPUT_SLOT 0xc1821a50u
#define OG_IM_UPDATE_SLOT 0xc1821a58u
#define OG_IM_WHEEL_MODEL 0xc202eee0u
#define OG_IM_WHEEL_SCENE 0xc202f700u
#define OG_IM_WHEEL_CURRENT 0xc1823ad8u
#define OG_IM_WHEEL_ICONS 0xc184fe34u
#define OG_IM_WHEEL_TITLES 0xc184fed4u
#define OG_IM_WHEEL_HINTS 0xc184fe98u
#define OG_IM_WHEEL_QUALITY 0xc202eefcu
#define OG_IM_WHEEL_ICON_SOURCE 0xc184fe52u
#define OG_IM_ROWS_SRC 0x1178f420u
#define OG_IM_ROWS_FHD25_MAP 0x11772950u
#define OG_IM_WHEEL_READY_TABLE 0x116d64a4u
#define OG_IM_WHEEL_READY_VALUE 0x105c8b27u
#define OG_IM_WHEEL_STOCK_COUNT 15u
#define OG_IM_WHEEL_OPEN_COUNT 5u
#define OG_IM_WHEEL_COUNT (OG_IM_WHEEL_STOCK_COUNT+OG_IM_WHEEL_OPEN_COUNT)
#define OG_IM_MEMCPY 0x1035d254u
#define OG_IM_GET_SETTING 0x1063f9e8u
#define OG_IM_SET_SETTING 0x1063f9f5u
#define OG_IM_WHEEL_GAP 0x105c8ab7u
#define OG_IM_WHEEL_DRAW_BG 0x1058e003u
#define OG_IM_WHEEL_DRAW_TITLE 0x105c5a07u
#define OG_IM_DIAL_COUNT 0x10545341u
#define OG_IM_UI_STATE 0xc1823ac0u
#define OG_IM_UI_SELECT 0x1058ef0cu
#define OG_IM_UI_CURRENT 0x1058ef00u
#define OG_IM_WIDGET_FIND 0x10638f42u
#define OG_IM_LABEL_WRITE 0x10639c5bu

static unsigned short og_im_icons[OG_IM_WHEEL_COUNT];
static z62_u32 og_im_titles[OG_IM_WHEEL_COUNT];
static z62_u32 og_im_hints[OG_IM_WHEEL_COUNT];
static z62_u32 og_im_quality[OG_IM_WHEEL_COUNT][5];
static z62_u32 og_im_prev_input;
static z62_u32 og_im_prev_update;
static z62_u32 og_im_installed;
static z62_u32 og_im_new_quality;

/* Same order as the OpenGate movie size menu rows: 24p, 25p, 30p, 50p, 60p. */
static const z62_u32 og_im_kind_order[OG_IM_WHEEL_OPEN_COUNT]={1u,3u,4u,5u,2u};
static const z62_u32 og_im_slot_order[OG_IM_WHEEL_OPEN_COUNT]={
    OG_VIDEO_LABEL_SLOT_24,OG_VIDEO_LABEL_SLOT_25,OG_VIDEO_LABEL_SLOT_30,
    OG_VIDEO_LABEL_SLOT_50,OG_VIDEO_LABEL_SLOT_60
};
static const z62_u32 og_im_icon_order[OG_IM_WHEEL_OPEN_COUNT]={
    OG_ICON_ID_24,OG_ICON_ID_25,OG_ICON_ID_30,OG_ICON_ID_50,OG_ICON_ID_60
};

static z62_u32 og_im_stock_index_for_kind(z62_u32 kind)
{
    switch(kind) {
    case 2u: return 7u;   /* FHD 60p */
    case 5u: return 8u;   /* FHD 50p */
    case 4u: return 9u;   /* FHD 30p */
    case 3u: return 10u;  /* FHD 25p */
    case 1u: return 11u;  /* FHD 24p */
    default: return 10u;
    }
}

static z62_u32 og_im_kind_for_index(z62_u32 index)
{
    if(index<OG_IM_WHEEL_STOCK_COUNT || index>=OG_IM_WHEEL_COUNT) return 0u;
    return og_im_kind_order[index-OG_IM_WHEEL_STOCK_COUNT];
}

static z62_u32 og_im_index_for_kind(z62_u32 kind)
{
    for(z62_u32 i=0;i<OG_IM_WHEEL_OPEN_COUNT;++i)
        if(og_im_kind_order[i]==kind) return OG_IM_WHEEL_STOCK_COUNT+i;
    return OG_IM_WHEEL_STOCK_COUNT;
}

static z62_u32 og_im_stock_wheel(void)
{
    if(*(const volatile unsigned char *)OG_IM_RUNNING!=1u) return 0u;
    if(*(const volatile unsigned char *)OG_IM_APP!=2u) return 0u;
    if(og_read_u32(OG_IM_WHEEL_CURRENT)!=OG_IM_WHEEL_SCENE) return 0u;
    if(*(const volatile unsigned char *)OG_IM_WHEEL_SCENE!=3u) return 0u;
    if(og_read_u32(OG_IM_WHEEL_SCENE+0x10u)!=OG_IM_WHEEL_MODEL) return 0u;
    return 1u;
}

static z62_u32 og_im_wheel_active(void)
{
    return og_im_stock_wheel() &&
           og_read_u32(OG_IM_WHEEL_MODEL+0x14u)==(z62_u32)og_im_icons;
}

static void og_im_labels_write(void)
{
    static const char *const labels[OG_IM_WHEEL_OPEN_COUNT]={
        "OpenGate 24p","OpenGate 25p","OpenGate 30p","OpenGate 50p","OpenGate 60p"
    };
    for(z62_u32 i=0;i<OG_IM_WHEEL_OPEN_COUNT;++i)
        ((void (*)(const char *,z62_u32,z62_u32))OG_IM_LABEL_WRITE)(
            labels[i],Z62_MENU_SLOT+og_im_slot_order[i],0u);
}

static z62_u32 og_im_title_widget(z62_u32 display)
{
    ((void (*)(z62_u32))OG_IM_UI_SELECT)(display);
    z62_u32 ui=((z62_u32 (*)(void))OG_IM_UI_CURRENT)();
    if(!ui) return 0u;
    z62_u32 key=og_read_u32(OG_IM_APP+(display==2u ? 0x18u : 0x14u));
    if(!key) return 0u;
    return ((z62_u32 (*)(z62_u32,z62_u32))OG_IM_WIDGET_FIND)(key,ui);
}

/* The wheel title widget keeps its text mode across updates. Mode 1 resolves
 * native text IDs, mode 0 resolves dynamic label slots written above. */
static void og_im_title_mode(z62_u32 dynamic)
{
    unsigned char saved=*(const volatile unsigned char *)OG_IM_UI_STATE;
    for(z62_u32 i=0;i<2u;++i) {
        z62_u32 widget=og_im_title_widget(i ? 2u : 0u);
        if(widget) *(volatile z62_u32 *)(widget+0xcu)=dynamic;
    }
    ((void (*)(z62_u32))OG_IM_UI_SELECT)(saved);
}

static void og_im_wheel_draw(void)
{
    z62_u32 index=og_read_u32(OG_IM_WHEEL_MODEL+8u);
    if(index>=OG_IM_WHEEL_COUNT) return;
    if(index>=OG_IM_WHEEL_STOCK_COUNT) {
        og_im_labels_write();
        og_im_title_mode(0u);
    } else {
        og_im_title_mode(1u);
    }
    ((void (*)(void))OG_IM_WHEEL_DRAW_BG)();
    ((void (*)(z62_u32))OG_IM_WHEEL_DRAW_TITLE)(og_im_titles[index]);
}

static z62_u32 og_im_wheel_extend(void)
{
    if(og_im_wheel_active()) return 1u;
    if(!og_im_stock_wheel()) return 0u;
    if(og_read_u32(OG_IM_WHEEL_MODEL)!=OG_IM_WHEEL_STOCK_COUNT ||
       og_read_u32(OG_IM_WHEEL_MODEL+0x10u)!=OG_IM_WHEEL_HINTS ||
       og_read_u32(OG_IM_WHEEL_MODEL+0x14u)!=OG_IM_WHEEL_ICONS ||
       og_read_u32(OG_IM_WHEEL_MODEL+0x18u)!=OG_IM_WHEEL_QUALITY ||
       og_read_u32(OG_IM_WHEEL_MODEL+8u)>=OG_IM_WHEEL_STOCK_COUNT ||
       og_read_u32(OG_IM_APP+0x1cu)!=OG_IM_WHEEL_TITLES) return 0u;
    ((void (*)(void *,const void *,z62_u32))OG_IM_MEMCPY)(
        og_im_icons,(const void *)OG_IM_WHEEL_ICONS,
        OG_IM_WHEEL_STOCK_COUNT*sizeof(og_im_icons[0]));
    ((void (*)(void *,const void *,z62_u32))OG_IM_MEMCPY)(
        og_im_titles,(const void *)OG_IM_WHEEL_TITLES,
        OG_IM_WHEEL_STOCK_COUNT*sizeof(og_im_titles[0]));
    ((void (*)(void *,const void *,z62_u32))OG_IM_MEMCPY)(
        og_im_hints,(const void *)OG_IM_WHEEL_HINTS,
        OG_IM_WHEEL_STOCK_COUNT*sizeof(og_im_hints[0]));
    ((void (*)(void *,const void *,z62_u32))OG_IM_MEMCPY)(
        og_im_quality,(const void *)OG_IM_WHEEL_QUALITY,
        OG_IM_WHEEL_STOCK_COUNT*sizeof(og_im_quality[0]));
    for(z62_u32 i=0;i<OG_IM_WHEEL_OPEN_COUNT;++i) {
        z62_u32 index=OG_IM_WHEEL_STOCK_COUNT+i;
        og_im_icons[index]=(unsigned short)og_im_icon_order[i];
        og_im_titles[index]=Z62_MENU_SLOT+og_im_slot_order[i];
        og_im_hints[index]=og_im_hints[10];
        for(z62_u32 k=0;k<5u;++k) og_im_quality[index][k]=og_im_quality[10][k];
    }
    og_im_new_quality=!!((z62_u32 (*)(z62_u32))OG_IM_GET_SETTING)(0xc04u);
    __asm__ volatile("dmb sy" ::: "memory");
    *(volatile z62_u32 *)(OG_IM_APP+0x1cu)=(z62_u32)og_im_titles;
    *(volatile z62_u32 *)(OG_IM_WHEEL_MODEL+0x10u)=(z62_u32)og_im_hints;
    *(volatile z62_u32 *)(OG_IM_WHEEL_MODEL+0x14u)=(z62_u32)og_im_icons;
    *(volatile z62_u32 *)(OG_IM_WHEEL_MODEL+0x18u)=(z62_u32)og_im_quality;
    if(z62_opengate_mode()) {
        z62_u32 kind=z62_opengate_kind();
        *(volatile z62_u32 *)(OG_IM_WHEEL_MODEL+8u)=og_im_index_for_kind(kind);
    }
    __asm__ volatile("dmb sy" ::: "memory");
    *(volatile z62_u32 *)OG_IM_WHEEL_MODEL=OG_IM_WHEEL_COUNT;
    __asm__ volatile("dmb sy" ::: "memory");
    return 1u;
}

static z62_u32 og_im_wheel_gap(z62_u32 index)
{
    if(index>=OG_IM_WHEEL_STOCK_COUNT) return 0u;
    return ((z62_u32 (*)(z62_u32))OG_IM_WHEEL_GAP)(index);
}

static void og_im_wheel_move(z62_u32 key,z62_u32 count)
{
    z62_u32 index=og_read_u32(OG_IM_WHEEL_MODEL+8u);
    if(index>=OG_IM_WHEEL_COUNT) index=0;
    if(key==0x41u || key==0x42u) {
        z62_u32 stride=key==0x41u ? OG_IM_WHEEL_COUNT-1u : 1u;
        if(!count) count=1u;
        if(count>OG_IM_WHEEL_COUNT) count=OG_IM_WHEEL_COUNT;
        for(z62_u32 step=0;step<count;++step) {
            do {
                index=(index+stride)%OG_IM_WHEEL_COUNT;
            } while(og_im_wheel_gap(index));
        }
        *(volatile z62_u32 *)(OG_IM_WHEEL_MODEL+8u)=index;
    } else if(index>=7u && index<=11u && (count&1u)) {
        og_im_new_quality^=1u;
        for(z62_u32 i=7u;i<=11u;++i) {
            og_im_icons[i]=*(const volatile unsigned short *)
                (OG_IM_WHEEL_ICON_SOURCE+4u*i+2u*og_im_new_quality);
            og_im_quality[i][2]=og_im_new_quality;
        }
    }
    og_im_wheel_draw();
}

static z62_u32 og_im_confirm(z62_u32 key)
{
    z62_u32 index=og_read_u32(OG_IM_WHEEL_MODEL+8u);
    z62_u32 kind=og_im_kind_for_index(index);
    if(kind) {
        og_video_opengate_pick_kind(kind);
        *(volatile z62_u32 *)(OG_IM_WHEEL_MODEL+8u)=og_im_stock_index_for_kind(kind);
        og_im_title_mode(1u);
        __asm__ volatile("dmb sy" ::: "memory");
    }
    return ((z62_u32 (*)(z62_u32))og_im_prev_input)(key);
}

static z62_u32 og_im_input(z62_u32 key)
{
    if(og_im_stock_wheel()) {
        og_im_wheel_extend();
        if(og_im_wheel_active()) {
            if(key==0x41u || key==0x42u) {
                z62_u32 count=((z62_u32 (*)(void))OG_IM_DIAL_COUNT)();
                og_im_wheel_move(key,count);
                return 0u;
            }
            if(key==0x1bu) return og_im_confirm(key);
        }
    }
    return ((z62_u32 (*)(z62_u32))og_im_prev_input)(key);
}

static z62_u32 og_im_update(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    if(og_im_stock_wheel()) {
        if(og_im_wheel_extend() && og_im_wheel_active()) {
            z62_u32 index=og_read_u32(OG_IM_WHEEL_MODEL+8u);
            if(index>=OG_IM_WHEEL_STOCK_COUNT && index<OG_IM_WHEEL_COUNT) {
                og_im_labels_write();
                og_im_title_mode(0u);
            } else if(index<OG_IM_WHEEL_STOCK_COUNT) {
                og_im_title_mode(1u);
            }
        }
    }
    return ((z62_u32 (*)(z62_u32,z62_u32,z62_u32,z62_u32))og_im_prev_update)(a,b,c,d);
}

static void og_i_menu_install(void)
{
    if(og_im_installed) return;
    if(og_read_u32(OG_IM_WHEEL_READY_TABLE)!=OG_IM_WHEEL_READY_VALUE) return;
    if(og_read_u32(OG_IM_WHEEL_TITLES+4u*10u)!=0x6e8u) return;
    if(og_read_u32(OG_IM_ROWS_SRC+4u*10u)!=OG_IM_ROWS_FHD25_MAP) return;
    z62_u32 input=og_read_u32(OG_IM_INPUT_SLOT);
    z62_u32 update=og_read_u32(OG_IM_UPDATE_SLOT);
    if(!input || input==(z62_u32)og_im_input ||
       !update || update==(z62_u32)og_im_update) return;
    og_im_prev_input=input;
    og_im_prev_update=update;
    __asm__ volatile("dmb sy" ::: "memory");
    *(volatile z62_u32 *)OG_IM_INPUT_SLOT=(z62_u32)og_im_input;
    *(volatile z62_u32 *)OG_IM_UPDATE_SLOT=(z62_u32)og_im_update;
    __asm__ volatile("dmb sy" ::: "memory");
    og_im_installed=1u;
}

#endif
#endif
