/* SPDX-License-Identifier: MIT */
#ifndef Z62_MODULE_CONFIG_H
#define Z62_MODULE_CONFIG_H
#include "menu.h"
#include "user_config.h"
#include "raw12_config.h"

#ifndef Z62_WITH_MODULE_CONFIG
#define Z62_WITH_MODULE_CONFIG 1
#endif
#ifndef Z62_WITH_LOADED_INDICATOR
#define Z62_WITH_LOADED_INDICATOR 1
#endif
#define MODULE_CONFIG_CALL(a,r,...) ((r (*)(__VA_ARGS__))(a))

#if Z62_WITH_MODULE_CONFIG && (Z62_RAW12_VIDEO || Z62_WITH_WAVEFORM)
#include "native_menu.h"
#endif
#if Z62_RAW12_VIDEO && Z62_WITH_MODULE_CONFIG
#define MODULE_CONFIG_RAW_MENU_ROW (Z62_WITH_LOADED_INDICATOR ? 1u : 0u)
#endif

#if Z62_WITH_MODULE_CONFIG
static struct z62_menu_storage module_config_menu;
static z62_u32 module_config_installed;
#if Z62_RAW12_VIDEO
static struct z62_native_menu module_config_raw_page;
static z62_u32 module_config_raw_ready;
#if Z62_RAW12_MENU_TEST
static z62_u32 module_config_raw_test_enabled=1;
static z62_u32 module_config_raw_test_depth=12;
#endif
#endif
static z62_u32 module_config_task[8];
static unsigned char module_config_descriptor[28];

#if Z62_RAW12_VIDEO
static z62_u32 module_config_raw_enabled(void)
{
#if Z62_RAW12_MENU_TEST
    return module_config_raw_test_enabled;
#else
    return z62_user_config_get(Z62_RAW12_CONFIG_KEY,1u)!=0;
#endif
}

static z62_u32 module_config_raw_value(void)
{
    return module_config_raw_enabled() ? 0xd2u : 0xd1u;
}

static z62_u32 module_config_raw_depth(void)
{
#if Z62_RAW12_MENU_TEST
    return module_config_raw_test_depth;
#else
    return z62_user_config_get(Z62_RAW12_BIT_DEPTH_CONFIG_KEY,12u)==10u ? 10u : 12u;
#endif
}

static z62_u32 module_config_raw_apply(z62_u32 enabled,z62_u32 depth)
{
#if Z62_RAW12_MENU_TEST
    module_config_raw_test_enabled=!!enabled;
    module_config_raw_test_depth=depth;
    z62_u32 result=Z62_USER_CONFIG_OK;
#else
    const z62_u32 keys[2]={Z62_RAW12_CONFIG_KEY,Z62_RAW12_BIT_DEPTH_CONFIG_KEY};
    const z62_u32 values[2]={!!enabled,depth};
    z62_u32 result=z62_user_config_set_many(keys,values,2);
#endif
    if(result!=Z62_USER_CONFIG_OK) return result;
    module_config_menu.rows[MODULE_CONFIG_RAW_MENU_ROW][5]=enabled ? 0xd2u : 0xd1u;
    return 0;
}

static z62_u32 module_config_raw_off(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return module_config_raw_apply(0,module_config_raw_depth()); }
static z62_u32 module_config_raw_12(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return module_config_raw_apply(1,12); }
static z62_u32 module_config_raw_10(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return module_config_raw_apply(1,10); }

static const struct z62_native_menu_item module_config_raw_items[]={
    {Z62_MENU_SLOT+2u,0x2f60u,module_config_raw_off},
    {Z62_MENU_SLOT+3u,0x2f61u,module_config_raw_12},
    {Z62_MENU_SLOT+4u,0x2f62u,module_config_raw_10}
};

static z62_u32 module_config_open_raw(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)a; (void)b; (void)c; (void)d;
    module_config_raw_page.selected=!module_config_raw_enabled() ? 0u : module_config_raw_depth()==10u ? 2u : 1u;
    return z62_native_menu_show(&module_config_raw_page);
}
#endif

#if Z62_WITH_WAVEFORM
z62_u32 histogram_mode(void);
z62_u32 histogram_sample_worker(void);
z62_u32 histogram_set_mode(z62_u32 blank);
#define MODULE_CONFIG_HISTOGRAM_ROW ((Z62_WITH_LOADED_INDICATOR ? 1u : 0u) + 1u)
static struct z62_native_menu module_config_hist_page;
static z62_u32 module_config_hist_ready;

static z62_u32 module_config_hist_apply(z62_u32 blank)
{
    if (histogram_set_mode(blank)) return 1;
    module_config_menu.rows[MODULE_CONFIG_HISTOGRAM_ROW][5]=blank ? 0xd1u : 0xd2u;
    return 0;
}
static z62_u32 module_config_hist_show(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a; (void)b; (void)c; (void)d; return module_config_hist_apply(0); }
static z62_u32 module_config_hist_blank(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a; (void)b; (void)c; (void)d; return module_config_hist_apply(1); }

static const struct z62_native_menu_item module_config_hist_items[]={
    {Z62_MENU_SLOT+5u,0x2f63u,module_config_hist_show},
    {Z62_MENU_SLOT+6u,0x2f64u,module_config_hist_blank}
};

static z62_u32 module_config_open_hist(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)a; (void)b; (void)c; (void)d;
    extern volatile z62_u32 histogram_trace[16];
    char show[16]="Show  00000000";
    char blank[16]="Wave  00000000";
    for (unsigned i=0;i<8;++i) {
        show[6+i]="0123456789ABCDEF"[histogram_trace[i]&15u];
        blank[6+i]="0123456789ABCDEF"[histogram_trace[i+8]&15u];
    }
    z62_menu_set_label(5,show);
    z62_menu_set_label(6,blank);
    module_config_hist_page.selected=histogram_mode() ? 1u : 0u;
    return z62_native_menu_show(&module_config_hist_page);
}

static z62_u32 module_config_hist_value(void)
{
    return histogram_mode() ? 0xd1u : 0xd2u;
}
#endif

#if !Z62_RAW12_VIDEO || Z62_WITH_LOADED_INDICATOR
static z62_u32 module_config_callback(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)a; (void)b; (void)c; (void)d;
    return 0;
}
#endif

static void module_config_worker(void *ignored)
{
    (void)ignored;
    for(;;) {
        if(!module_config_installed) {
#if Z62_RAW12_VIDEO
            if(!module_config_raw_ready) {
                z62_menu_set_label(2,"OFF");
                z62_menu_set_label(3,"12-bit");
                z62_menu_set_label(4,"10-bit");
            }
            if(!module_config_raw_ready &&
               z62_native_menu_prepare(&module_config_raw_page,0,
                                       module_config_raw_items,3)) {
                MODULE_CONFIG_CALL(0x103dec95u,void,z62_u32)(10u);
                continue;
            }
            module_config_raw_ready=1;
#endif
#if Z62_WITH_WAVEFORM
            if(!module_config_hist_ready) {
                z62_menu_set_label(5,"Show");
                z62_menu_set_label(6,"Wave");
            }
            if(!module_config_hist_ready &&
               z62_native_menu_prepare(&module_config_hist_page,0,
                                       module_config_hist_items,2)) {
                MODULE_CONFIG_CALL(0x103dec95u,void,z62_u32)(10u);
                continue;
            }
            module_config_hist_ready=1;
#endif
            struct z62_menu_row rows[3];
            z62_u32 count=0;
#if Z62_WITH_LOADED_INDICATOR
            rows[count++]=(struct z62_menu_row){"hacked by imjiong",module_config_callback,0xd7};
#endif
#if Z62_RAW12_VIDEO
            rows[count++]=(struct z62_menu_row){"RAW video recording",module_config_open_raw,module_config_raw_value()};
#else
            rows[count++]=(struct z62_menu_row){"Module config: ready",module_config_callback,0xd7};
#endif
#if Z62_WITH_WAVEFORM
            rows[count++]=(struct z62_menu_row){"Histogram display",module_config_open_hist,module_config_hist_value()};
#endif
            if(!z62_menu_prepare_rows(&module_config_menu,rows,count)) {
                z62_menu_publish_rows(&module_config_menu,count);
                module_config_installed=1;
            }
        }
        z62_u32 delay_ticks=module_config_installed ? 100u : 10u;
#if Z62_WITH_WAVEFORM
        if (module_config_installed) delay_ticks=histogram_sample_worker();
#endif
        MODULE_CONFIG_CALL(0x103dec95u,void,z62_u32)(delay_ticks);
    }
}

static z62_u32 module_config_install(void)
{
#if !Z62_RAW12_MENU_TEST
    z62_user_config_load();
#endif

    const unsigned char *original=(const unsigned char *)MODULE_CONFIG_CALL(0x103d655bu,z62_u32,z62_u32)(0x10005u);
    for(z62_u32 i=0;i<28u;++i) module_config_descriptor[i]=original[i];
    module_config_descriptor[0]=1;
    *(z62_u32 *)(module_config_descriptor+8)=8192;
    *(unsigned short *)(module_config_descriptor+26)=0;
    MODULE_CONFIG_CALL(0x103debc7u,int,void *,void (*)(void *),void *)(module_config_task,module_config_worker,module_config_descriptor);
    if((int)module_config_task[0]<=0) return 1;
    if(MODULE_CONFIG_CALL(0x1035c987u,int,void *)(module_config_task)) return 2;
    return 0;
}
#endif
#endif
