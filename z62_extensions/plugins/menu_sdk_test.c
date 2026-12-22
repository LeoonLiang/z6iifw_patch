/* SPDX-License-Identifier: MIT */
#include "native_menu.h"

static struct z62_menu_storage menu_sdk_test_root;
static struct z62_native_menu menu_sdk_test_page;
static z62_u32 menu_sdk_test_enabled;
static z62_u32 menu_sdk_test_installed;
static z62_u32 menu_sdk_test_task[8];
static _Alignas(4) unsigned char menu_sdk_test_descriptor[28];

static z62_u32 menu_sdk_test_set(z62_u32 enabled)
{
    menu_sdk_test_enabled=enabled;
    menu_sdk_test_root.rows[0][5]=enabled ? 0xd2u : 0xd1u;
    return 0;
}

static z62_u32 menu_sdk_test_on(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return menu_sdk_test_set(1); }
static z62_u32 menu_sdk_test_off(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return menu_sdk_test_set(0); }

static z62_u32 menu_sdk_test_open(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)a;(void)b;(void)c;(void)d;
    menu_sdk_test_page.selected=menu_sdk_test_enabled ? 0u : 1u;
    return z62_native_menu_show(&menu_sdk_test_page);
}

static void menu_sdk_test_worker(void *ignored)
{
    (void)ignored;
    for(;;) {
        if(!menu_sdk_test_installed) {
            const struct z62_menu_row row={"SDK menu test",menu_sdk_test_open,0xd1u,0u};
            const struct z62_native_menu_item items[2]={
                {0x35du,0x2f60u,menu_sdk_test_on,0u},
                {0x35eu,0x2f61u,menu_sdk_test_off,0u}
            };
            if(!z62_native_menu_prepare(&menu_sdk_test_page,0,items,2) &&
               !z62_menu_install_rows(&menu_sdk_test_root,&row,1))
                menu_sdk_test_installed=1;
        }
        ((void (*)(z62_u32))0x103dec95u)(menu_sdk_test_installed ? 100u : 10u);
    }
}

static z62_u32 menu_sdk_test_install(void)
{
    const unsigned char *original=(const unsigned char *)((z62_u32 (*)(z62_u32))0x103d655bu)(0x10005u);
    for(z62_u32 i=0;i<sizeof(menu_sdk_test_descriptor);++i) menu_sdk_test_descriptor[i]=original[i];
    menu_sdk_test_descriptor[0]=1;
    *(z62_u32 *)(menu_sdk_test_descriptor+8)=8192;
    *(unsigned short *)(menu_sdk_test_descriptor+26)=0;
    if(((int (*)(void *,void (*)(void *),void *))0x103debc7u)(menu_sdk_test_task,menu_sdk_test_worker,menu_sdk_test_descriptor)) return 1;
    if((int)menu_sdk_test_task[0]<=0) return 2;
    if(((int (*)(void *))0x1035c987u)(menu_sdk_test_task)) return 3;
    return 0;
}
