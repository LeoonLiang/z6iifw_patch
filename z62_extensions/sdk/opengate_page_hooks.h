/* SPDX-License-Identifier: MIT */
#ifndef Z62_OPENGATE_PAGE_HOOKS_H
#define Z62_OPENGATE_PAGE_HOOKS_H
#include "z62.h"
#include "menu.h"
#include "opengate_menu.h"
#include "opengate_icon_assets.h"

#define OG_MOVIE_PAGE_HEADER 0xc18526ccu
#define OG_MOVIE_PAGE_CALLBACKS 0x1096cfe0u
#define OG_SIZE_PAGE_CALLBACKS 0x1096d01cu
#define OG_MOVIE_FRAME_ROW_ID 0x196cu
#define OG_SIZE_FHD60_ROW_ID 0x196du
#define OG_SIZE_FHD50_ROW_ID 0x196eu
#define OG_SIZE_FHD30_ROW_ID 0x196fu
#define OG_SIZE_FHD25_ROW_ID 0x1970u
#define OG_SIZE_FHD24_ROW_ID 0x1971u
#define OG_SIZE_NATIVE_INIT 0x10595741u
#define OG_MOVIE_NATIVE_VALUE 0x105989c9u

static z62_u32 og_movie_callbacks[5];
static z62_u32 og_size_callbacks[5];
static z62_u32 og_page_hooks_installed;

#define OG_NATIVE_ATLAS 0x1105e418u
#define OG_ATLAS_SLOT 0xc18107b4u
#define OG_ICON_MAP_SLOT 0xc18107b8u
#define OG_FACTORY_ICONS 0x15e4u
#define OG_CUSTOM_ICONS 5u
#define OG_ICON_ENTRY_BYTES 20u

static _Alignas(64) unsigned char og_icon_atlas[(OG_FACTORY_ICONS+OG_CUSTOM_ICONS)*OG_ICON_ENTRY_BYTES];
static z62_u32 og_icon_installed;

static void og_icons_install(void)
{
    if(og_icon_installed) return;
    if(og_read_u32(OG_ATLAS_SLOT)!=OG_NATIVE_ATLAS) return;
    if(OG_ICON_ID_24!=OG_FACTORY_ICONS || OG_ICON_ID_60!=OG_FACTORY_ICONS+1u ||
       OG_ICON_ID_25!=OG_FACTORY_ICONS+2u || OG_ICON_ID_30!=OG_FACTORY_ICONS+3u ||
       OG_ICON_ID_50!=OG_FACTORY_ICONS+4u) return;
    ((void (*)(void *,const void *,z62_u32))0x1035d254u)(
        og_icon_atlas,(const void *)OG_NATIVE_ATLAS,
        OG_FACTORY_ICONS*OG_ICON_ENTRY_BYTES);
    volatile z62_u32 *entry=(volatile z62_u32 *)(og_icon_atlas+
        OG_FACTORY_ICONS*OG_ICON_ENTRY_BYTES);
    entry[0]=0x100u;
    entry[1]=(z62_u32)sizeof(og_icon_badge);
    entry[2]=0u;
    entry[3]=0u;
    entry[4]=(z62_u32)og_icon_badge;
    entry+=5;
    entry[0]=0x100u;
    entry[1]=(z62_u32)sizeof(og_icon_badge_60p);
    entry[2]=0u;
    entry[3]=0u;
    entry[4]=(z62_u32)og_icon_badge_60p;
    entry+=5;
    entry[0]=0x100u;
    entry[1]=(z62_u32)sizeof(og_icon_badge_25p);
    entry[2]=0u;
    entry[3]=0u;
    entry[4]=(z62_u32)og_icon_badge_25p;
    entry+=5;
    entry[0]=0x100u;
    entry[1]=(z62_u32)sizeof(og_icon_badge_30p);
    entry[2]=0u;
    entry[3]=0u;
    entry[4]=(z62_u32)og_icon_badge_30p;
    entry+=5;
    entry[0]=0x100u;
    entry[1]=(z62_u32)sizeof(og_icon_badge_50p);
    entry[2]=0u;
    entry[3]=0u;
    entry[4]=(z62_u32)og_icon_badge_50p;
    __asm__ volatile("dmb sy" ::: "memory");
    *(volatile z62_u32 *)OG_ATLAS_SLOT=(z62_u32)og_icon_atlas;
    __asm__ volatile("dmb sy" ::: "memory");
    og_icon_installed=1u;
}

static z62_u32 og_page_find(z62_u32 header)
{
    for(z62_u32 address=0xc2b00000u;address<0xc2c00000u;address+=4u) {
        if(og_read_u32(address)!=header) continue;
        z62_u32 page=address-0x28u;
        if((page&3u)==0u && og_read_u32(page+0x28u)==header &&
           (og_read_u32(page)==0x1020002u || og_read_u32(page)==0xfd0002u))
            return page;
    }
    return 0u;
}

static z62_u32 og_page_row(z62_u32 page,z62_u32 row_id)
{
    int index=((int (*)(z62_u32,z62_u32))0x1063bb6fu)(page,row_id);
    return index>=0 ? (z62_u32)index : 0xffffffffu;
}

static void og_size_page_init(z62_u32 page)
{
    ((void (*)(z62_u32))OG_SIZE_NATIVE_INIT)(page);
    og_video_labels_write();
    if(!(z62_opengate_mode() && (og_active || og_armed))) return;
    z62_u32 target=og_video_item_row_current();
    if(og_page_row(page,target)==0xffffffffu) return;
    static const z62_u32 stock_rows[5]={
        OG_SIZE_FHD60_ROW_ID,OG_SIZE_FHD50_ROW_ID,OG_SIZE_FHD30_ROW_ID,
        OG_SIZE_FHD25_ROW_ID,OG_SIZE_FHD24_ROW_ID
    };
    for(z62_u32 i=0;i<5u;++i)
        if(og_page_row(page,stock_rows[i])!=0xffffffffu)
            ((void (*)(z62_u32,z62_u32,z62_u32))0x1063de25u)(page,stock_rows[i],0u);
    if(((z62_u32 (*)(void))0x1063f18fu)()!=1u)
        ((void (*)(z62_u32,z62_u32))0x1063bb9bu)(page,target);
    ((void (*)(z62_u32,z62_u32,z62_u32))0x1063de25u)(page,target,1u);
}

static void og_movie_value(z62_u32 page)
{
    ((void (*)(z62_u32))OG_MOVIE_NATIVE_VALUE)(page);
    if(!(z62_opengate_mode() && (og_active || og_armed))) return;
    if(!page || !og_read_u32(page+0x24u)) return;
    z62_u32 row=og_page_row(page,OG_MOVIE_FRAME_ROW_ID);
    if(row==0xffffffffu) return;
    z62_u32 widget=((z62_u32 (*)(z62_u32,z62_u32,z62_u32))0x106378c1u)(
        og_read_u32(page+0x24u),row,0u);
    if(!widget) return;
    ((void (*)(z62_u32,z62_u32))0x1063942bu)(widget,0u);
    ((void (*)(z62_u32,z62_u32))0x10639421u)(widget,og_video_icon_current());
}

static void og_menu_hooks_install(void)
{
    if(og_page_hooks_installed) return;
    z62_u32 size_page=og_page_find(0xc1852744u);
    z62_u32 movie_page=og_page_find(OG_MOVIE_PAGE_HEADER);
    if(!size_page || !movie_page) return;
    if(og_read_u32(size_page+0x10u)!=OG_SIZE_PAGE_CALLBACKS ||
       og_read_u32(movie_page+0x10u)!=OG_MOVIE_PAGE_CALLBACKS) return;
    for(z62_u32 i=0;i<5u;++i) {
        og_size_callbacks[i]=og_read_u32(OG_SIZE_PAGE_CALLBACKS+i*4u);
        og_movie_callbacks[i]=og_read_u32(OG_MOVIE_PAGE_CALLBACKS+i*4u);
    }
    if(og_size_callbacks[0]!=OG_SIZE_NATIVE_INIT ||
       og_movie_callbacks[4]!=OG_MOVIE_NATIVE_VALUE) return;
    og_size_callbacks[0]=(z62_u32)og_size_page_init;
    og_movie_callbacks[4]=(z62_u32)og_movie_value;
    __asm__ volatile("dmb sy" ::: "memory");
    *(volatile z62_u32 *)(size_page+0x10u)=(z62_u32)og_size_callbacks;
    *(volatile z62_u32 *)(movie_page+0x10u)=(z62_u32)og_movie_callbacks;
    __asm__ volatile("dmb sy" ::: "memory");
    og_page_hooks_installed=1u;
}
#endif
