/* SPDX-License-Identifier: MIT */
#ifndef Z62_LOADED_INDICATOR_H
#define Z62_LOADED_INDICATOR_H
#include "menu.h"

#if Z62_WITH_LOADED_INDICATOR
#define LI_CALL(a,r,...) ((r (*)(__VA_ARGS__))(a))
#define LI_DELAY(a) LI_CALL(0x103dec95,void,z62_u32)(a)

static struct z62_menu_storage loaded_indicator_menu;
static z62_u32 loaded_indicator_task[8];
static _Alignas(4) unsigned char loaded_indicator_descriptor[28];
static z62_u32 loaded_indicator_installed;

static z62_u32 loaded_indicator_callback(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)a; (void)b; (void)c; (void)d;
    return 0;
}

static void loaded_indicator_worker(void *ignored)
{
    (void)ignored;
    for(;;) {
        if(!loaded_indicator_installed) {
            const struct z62_menu_row row={"hacked by imjiong",loaded_indicator_callback,0xd7,0u};
            if(!z62_menu_prepare_rows(&loaded_indicator_menu,&row,1)) {
                z62_menu_publish_rows(&loaded_indicator_menu,1);
                loaded_indicator_installed=1;
            }
        }
        LI_DELAY(loaded_indicator_installed ? 100 : 10);
    }
}

static z62_u32 loaded_indicator_install(void)
{
    const unsigned char *original=(const unsigned char *)LI_CALL(0x103d655b,z62_u32,z62_u32)(0x10005);
    for(z62_u32 i=0;i<28;++i) loaded_indicator_descriptor[i]=original[i];
    loaded_indicator_descriptor[0]=1;
    *(z62_u32 *)(loaded_indicator_descriptor+8)=8192;
    *(unsigned short *)(loaded_indicator_descriptor+26)=0;
    LI_CALL(0x103debc7,int,void *,void (*)(void *),void *)(loaded_indicator_task,loaded_indicator_worker,loaded_indicator_descriptor);
    if((int)loaded_indicator_task[0]<=0) return 1;
    if(LI_CALL(0x1035c987,int,void *)(loaded_indicator_task)) return 2;
    return 0;
}
#endif
#endif
