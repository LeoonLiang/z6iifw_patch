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

#if Z62_WITH_MODULE_CONFIG && (Z62_RAW12_VIDEO || Z62_WITH_WAVEFORM || Z62_WITH_PIXEL_SHIFT)
#include "native_menu.h"
#endif
#if Z62_RAW12_VIDEO
#include "exposure_index.h"
#endif
#if Z62_RAW12_VIDEO && Z62_WITH_MODULE_CONFIG
#define MODULE_CONFIG_RAW_MENU_ROW (Z62_WITH_LOADED_INDICATOR ? 1u : 0u)
#define MODULE_CONFIG_RAW_OFF_SLOT 15u
#define MODULE_CONFIG_RAW_VOLUME_SLOT 6u
#define MODULE_CONFIG_RAW_MOV_SLOT 7u
#define MODULE_CONFIG_RAW_VOLUME_AUTO_SLOT 9u
#define MODULE_CONFIG_RAW_VOLUME_A_SLOT 23u
#define MODULE_CONFIG_RAW_VOLUME_B_SLOT 29u
#define MODULE_CONFIG_RAW_MOV_ON_SLOT 37u
#endif

#if Z62_WITH_MODULE_CONFIG
static struct z62_menu_storage module_config_menu;
static z62_u32 module_config_installed;
#if Z62_RAW12_VIDEO
static struct z62_native_menu module_config_raw_page;
static struct z62_native_menu module_config_raw_volume_page;
static struct z62_native_menu module_config_raw_mov_page;
static z62_u32 module_config_raw_ready;
static struct z62_native_menu module_config_ei_page;
static z62_u32 module_config_ei_ready;
static const char *const module_config_raw_volume_labels[3]={
    "ZRV card: Auto","ZRV card: A (CFB)","ZRV card: B (SD)"
};
static const char *const module_config_raw_mov_labels[2]={
    "Suppress MOV: Off","Suppress MOV: On"
};
#if Z62_RAW12_MENU_TEST
static z62_u32 module_config_raw_test_enabled=1;
static z62_u32 module_config_raw_test_volume=0;
static z62_u32 module_config_raw_test_suppress=0;
#endif
#endif
static z62_u32 module_config_task[8];
static _Alignas(4) unsigned char module_config_descriptor[28];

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

static z62_u32 module_config_raw_apply(z62_u32 enabled)
{
#if Z62_RAW12_MENU_TEST
    module_config_raw_test_enabled=!!enabled;
    z62_u32 result=Z62_USER_CONFIG_OK;
#else
    const z62_u32 keys[2]={Z62_RAW12_CONFIG_KEY,Z62_RAW12_BIT_DEPTH_CONFIG_KEY};
    const z62_u32 values[2]={!!enabled,12u};
    z62_u32 result=z62_user_config_set_many(keys,values,2);
#endif
    if(result!=Z62_USER_CONFIG_OK) return result;
    z62_menu_update_row_value(&module_config_menu,MODULE_CONFIG_RAW_MENU_ROW,
                             enabled ? 0xd2u : 0xd1u);
    return 0;
}

static z62_u32 module_config_raw_off(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return module_config_raw_apply(0); }
static z62_u32 module_config_raw_12(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return module_config_raw_apply(1); }

static z62_u32 module_config_raw_volume(void)
{
#if Z62_RAW12_MENU_TEST
    return module_config_raw_test_volume;
#else
    return z62_raw12_volume_mode();
#endif
}

static z62_u32 module_config_raw_suppress(void)
{
#if Z62_RAW12_MENU_TEST
    return module_config_raw_test_suppress;
#else
    return z62_raw12_suppress_mov() ? 1u : 0u;
#endif
}

static z62_u32 module_config_raw_show(struct z62_native_menu *page,z62_u32 selected)
{
    page->selected=selected;
    return z62_native_menu_show(page);
}

static z62_u32 module_config_raw_set_volume(z62_u32 mode)
{
    if(mode>2u) mode=0u;
#if Z62_RAW12_MENU_TEST
    module_config_raw_test_volume=mode;
    z62_u32 result=Z62_USER_CONFIG_OK;
#else
    z62_u32 result=z62_user_config_set(Z62_RAW12_VOLUME_CONFIG_KEY,mode);
#endif
    if(result!=Z62_USER_CONFIG_OK) return result;
    z62_menu_set_label(MODULE_CONFIG_RAW_VOLUME_SLOT,module_config_raw_volume_labels[mode]);
    return module_config_raw_show(&module_config_raw_page,2u);
}

static z62_u32 module_config_raw_set_suppress(z62_u32 suppress)
{
    suppress=suppress ? 1u : 0u;
#if Z62_RAW12_MENU_TEST
    module_config_raw_test_suppress=suppress;
    z62_u32 result=Z62_USER_CONFIG_OK;
#else
    z62_u32 result=z62_user_config_set(Z62_RAW12_SUPPRESS_MOV_CONFIG_KEY,suppress);
#endif
    if(result!=Z62_USER_CONFIG_OK) return result;
#ifdef Z62_MOVIE_SINK_H
    movie_sink_refresh();
#endif
    z62_menu_set_label(MODULE_CONFIG_RAW_MOV_SLOT,module_config_raw_mov_labels[suppress]);
    return module_config_raw_show(&module_config_raw_page,3u);
}

static z62_u32 module_config_raw_volume_option(z62_u32 mode)
{
    return module_config_raw_set_volume(mode);
}
static z62_u32 module_config_raw_volume_auto(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return module_config_raw_volume_option(0u); }
static z62_u32 module_config_raw_volume_a(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return module_config_raw_volume_option(1u); }
static z62_u32 module_config_raw_volume_b(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return module_config_raw_volume_option(2u); }
static z62_u32 module_config_raw_mov_off(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return module_config_raw_set_suppress(0u); }
static z62_u32 module_config_raw_mov_on(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return module_config_raw_set_suppress(1u); }

static z62_u32 module_config_raw_open_volume(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)a;(void)b;(void)c;(void)d;
    return module_config_raw_show(&module_config_raw_volume_page,module_config_raw_volume());
}
static z62_u32 module_config_raw_open_mov(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)a;(void)b;(void)c;(void)d;
    return module_config_raw_show(&module_config_raw_mov_page,module_config_raw_suppress());
}
static z62_u32 module_config_raw_back_volume(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)a;(void)b;(void)c;(void)d;
    return module_config_raw_show(&module_config_raw_page,2u);
}
static z62_u32 module_config_raw_back_mov(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)a;(void)b;(void)c;(void)d;
    return module_config_raw_show(&module_config_raw_page,3u);
}

static const struct z62_native_menu_item module_config_raw_items[]={
    {Z62_MENU_SLOT+MODULE_CONFIG_RAW_OFF_SLOT,0x2f60u,module_config_raw_off,0u},
    {Z62_MENU_SLOT+8u,0x2f61u,module_config_raw_12,0u},
    {Z62_MENU_SLOT+MODULE_CONFIG_RAW_VOLUME_SLOT,0x2f8au,module_config_raw_open_volume,0x435u},
    {Z62_MENU_SLOT+MODULE_CONFIG_RAW_MOV_SLOT,0x2f8bu,module_config_raw_open_mov,0x435u}
};
#define MODULE_CONFIG_RAW_ITEM_COUNT 4u

static const struct z62_native_menu_item module_config_raw_volume_items[]={
    {Z62_MENU_SLOT+MODULE_CONFIG_RAW_VOLUME_AUTO_SLOT,0x2f8cu,module_config_raw_volume_auto,0x435u},
    {Z62_MENU_SLOT+MODULE_CONFIG_RAW_VOLUME_A_SLOT,0x2f8du,module_config_raw_volume_a,0x435u},
    {Z62_MENU_SLOT+MODULE_CONFIG_RAW_VOLUME_B_SLOT,0x2f8eu,module_config_raw_volume_b,0x435u}
};

static const struct z62_native_menu_item module_config_raw_mov_items[]={
    {Z62_MENU_SLOT+MODULE_CONFIG_RAW_OFF_SLOT,0x2f8fu,module_config_raw_mov_off,0x435u},
    {Z62_MENU_SLOT+MODULE_CONFIG_RAW_MOV_ON_SLOT,0x2f90u,module_config_raw_mov_on,0x435u}
};

static z62_u32 module_config_open_raw(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)a; (void)b; (void)c; (void)d;
    module_config_raw_page.selected=module_config_raw_enabled() ? 1u : 0u;
    return z62_native_menu_show(&module_config_raw_page);
}

#define MODULE_CONFIG_EI_ROW ((Z62_WITH_LOADED_INDICATOR ? 1u : 0u) + 1u + (Z62_WITH_WAVEFORM ? 2u : 0u))

static z62_u32 module_config_ei_label_base=100u;

static void module_config_ei_set_labels(z62_u32 base)
{
    static const char *const labels_100[7]={"EI 100","EI 125","EI 160","EI 200","EI 250","EI 320","EI 400"};
    static const char *const labels_800[7]={"EI 800","EI 1000","EI 1250","EI 1600","EI 2000","EI 2500","EI 3200"};
    const char *const *labels=base==800u ? labels_800 : labels_100;
    for(z62_u32 i=0;i<7u;++i) z62_menu_set_label(16u+i,labels[i]);
    module_config_ei_label_base=base;
}

static void module_config_ei_refresh_labels(void)
{
    z62_u32 base=z62_ei_base_iso();
    if(base && base!=module_config_ei_label_base) module_config_ei_set_labels(base);
}

static z62_u32 module_config_ei_apply(z62_u32 step)
{
    if(z62_ei_set_step(step)) return 1;
    z62_menu_update_row_value(&module_config_menu,MODULE_CONFIG_EI_ROW,
                             step ? 0xd2u : 0xd1u);
    return 0;
}
static z62_u32 module_config_ei_off(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return module_config_ei_apply(0u); }
static z62_u32 module_config_ei_100(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return module_config_ei_apply(1u); }
static z62_u32 module_config_ei_125(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return module_config_ei_apply(2u); }
static z62_u32 module_config_ei_160(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return module_config_ei_apply(3u); }
static z62_u32 module_config_ei_200(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return module_config_ei_apply(4u); }
static z62_u32 module_config_ei_250(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return module_config_ei_apply(5u); }
static z62_u32 module_config_ei_320(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return module_config_ei_apply(6u); }
static z62_u32 module_config_ei_400(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return module_config_ei_apply(7u); }

static const struct z62_native_menu_item module_config_ei_items[]={
    {Z62_MENU_SLOT+15u,0x2f6bu,module_config_ei_off,0u},
    {Z62_MENU_SLOT+16u,0x2f6cu,module_config_ei_100,0u},
    {Z62_MENU_SLOT+17u,0x2f6du,module_config_ei_125,0u},
    {Z62_MENU_SLOT+18u,0x2f6eu,module_config_ei_160,0u},
    {Z62_MENU_SLOT+19u,0x2f6fu,module_config_ei_200,0u},
    {Z62_MENU_SLOT+20u,0x2f70u,module_config_ei_250,0u},
    {Z62_MENU_SLOT+21u,0x2f71u,module_config_ei_320,0u},
    {Z62_MENU_SLOT+22u,0x2f72u,module_config_ei_400,0u}
};

static z62_u32 module_config_ei_selected(void)
{
    return z62_ei_raw_step();
}

static z62_u32 module_config_open_ei(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)a;(void)b;(void)c;(void)d;
    module_config_ei_page.selected=module_config_ei_selected();
    return z62_native_menu_show(&module_config_ei_page);
}

static z62_u32 module_config_ei_value(void)
{
    return z62_ei_raw_step() ? 0xd2u : 0xd1u;
}
#endif

#if Z62_WITH_WAVEFORM
z62_u32 histogram_mode(void);
z62_u32 histogram_sample_worker(void);
z62_u32 histogram_set_mode(z62_u32 blank);
#define MODULE_CONFIG_HISTOGRAM_ROW ((Z62_WITH_LOADED_INDICATOR ? 1u : 0u) + 1u)
#define MODULE_CONFIG_HIST_VALUE_SLOT 299u
static struct z62_native_menu module_config_hist_page;
static z62_u32 module_config_hist_ready;
static z62_u32 module_config_hist_shown=0xffffffffu;

static z62_u32 module_config_hist_value_text(void)
{
    z62_u32 wave=histogram_mode() ? 1u : 0u;
    z62_menu_dynamic_label(wave ? "WAVE" : "HIST",
                           MODULE_CONFIG_HIST_VALUE_SLOT,2u);
    module_config_hist_shown=wave;
    return MODULE_CONFIG_HIST_VALUE_SLOT;
}

static z62_u32 module_config_hist_apply(z62_u32 blank)
{
    if (histogram_set_mode(blank)) return 1;
    z62_u32 value=module_config_hist_value_text();
    z62_menu_update_row_value(&module_config_menu,MODULE_CONFIG_HISTOGRAM_ROW,value);
    return 0;
}
static z62_u32 module_config_hist_show(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a; (void)b; (void)c; (void)d; return module_config_hist_apply(0); }
static z62_u32 module_config_hist_blank(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a; (void)b; (void)c; (void)d; return module_config_hist_apply(1); }

static const struct z62_native_menu_item module_config_hist_items[]={
    {Z62_MENU_SLOT+24u,0x2f63u,module_config_hist_show,0u},
    {Z62_MENU_SLOT+25u,0x2f64u,module_config_hist_blank,0u}
};

static z62_u32 module_config_open_hist(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)a; (void)b; (void)c; (void)d;
    module_config_hist_page.selected=histogram_mode() ? 1u : 0u;
    return z62_native_menu_show(&module_config_hist_page);
}


z62_u32 framing_guide_mode(void);
z62_u32 framing_guide_set_mode(z62_u32 mode);
#define MODULE_CONFIG_FRAME_GUIDE_ROW ((Z62_WITH_LOADED_INDICATOR ? 1u : 0u) + 2u)
static struct z62_native_menu module_config_guide_page;
static z62_u32 module_config_guide_ready;

static z62_u32 module_config_guide_apply(z62_u32 mode)
{
    if (framing_guide_set_mode(mode)) return 1;
    z62_menu_update_row_value(&module_config_menu,MODULE_CONFIG_FRAME_GUIDE_ROW,
                             mode ? 0xd2u : 0xd1u);
    return 0;
}
static z62_u32 module_config_guide_off(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return module_config_guide_apply(0); }
static z62_u32 module_config_guide_235(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return module_config_guide_apply(1); }
static z62_u32 module_config_guide_43(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return module_config_guide_apply(2); }
static z62_u32 module_config_guide_31(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return module_config_guide_apply(3); }
static z62_u32 module_config_guide_11(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return module_config_guide_apply(4); }
static z62_u32 module_config_guide_21(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{ (void)a;(void)b;(void)c;(void)d;return module_config_guide_apply(5); }

static const struct z62_native_menu_item module_config_guide_items[]={
    {Z62_MENU_SLOT+15u,0x2f65u,module_config_guide_off,0u},
    {Z62_MENU_SLOT+10u,0x2f66u,module_config_guide_11,0u},
    {Z62_MENU_SLOT+11u,0x2f67u,module_config_guide_43,0u},
    {Z62_MENU_SLOT+12u,0x2f68u,module_config_guide_21,0u},
    {Z62_MENU_SLOT+13u,0x2f69u,module_config_guide_235,0u},
    {Z62_MENU_SLOT+14u,0x2f6au,module_config_guide_31,0u}
};

static z62_u32 module_config_guide_selected(void)
{
    switch(framing_guide_mode()) {
    case 1u: return 4u;
    case 2u: return 2u;
    case 3u: return 5u;
    case 4u: return 1u;
    case 5u: return 3u;
    default: return 0u;
    }
}

static void module_config_guide_labels_write(void)
{
    z62_menu_set_label(15,"Off");
    z62_menu_set_label(10,"1:1");
    z62_menu_set_label(11,"4:3");
    z62_menu_set_label(12,"2:1");
    z62_menu_set_label(13,"2.35:1");
    z62_menu_set_label(14,"3:1");
}

static z62_u32 module_config_open_guide(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)a;(void)b;(void)c;(void)d;
    module_config_guide_labels_write();
    module_config_guide_page.selected=module_config_guide_selected();
    return z62_native_menu_show(&module_config_guide_page);
}

static z62_u32 module_config_guide_value(void)
{
    return framing_guide_mode()!=0u ? 0xd2u : 0xd1u;
}
#endif

#if Z62_WITH_PIXEL_SHIFT
#define MODULE_CONFIG_PIXEL_SHIFT_ROW ((Z62_WITH_LOADED_INDICATOR ? 1u : 0u) + 1u + (Z62_WITH_WAVEFORM ? 2u : 0u) + (Z62_RAW12_VIDEO ? 1u : 0u))
enum {
    MODULE_CONFIG_PIXEL_ROOT, MODULE_CONFIG_PIXEL_SHOTS_VIEW, MODULE_CONFIG_PIXEL_FORMAT_VIEW,
    MODULE_CONFIG_PIXEL_DELAY_VIEW, MODULE_CONFIG_PIXEL_GAP_VIEW, MODULE_CONFIG_PIXEL_VIEWS
};
static struct z62_native_menu module_config_pixel_views[MODULE_CONFIG_PIXEL_VIEWS];
static z62_u32 module_config_pixel_ready;
static z62_u32 module_config_pixel_root_selected;

static void module_config_pixel_refresh_labels(void)
{
    static const char *const shots[]={"Shots: 4","Shots: 16"};
    static const char *const formats[]={"Format: Camera","Format: Uncompressed","Format: Lossless"};
    static const char *const delays[]={"Delay: Off","Delay: 1 s","Delay: 2 s","Delay: 3 s","Delay: 5 s","Delay: 10 s"};
    static const char *const gaps[]={"Interval: ASAP","Interval: 1 s","Interval: 2 s","Interval: 3 s","Interval: 5 s","Interval: 10 s"};
    z62_menu_set_label(26,shots[pixel_shift_shots()==Z62_PIXEL_SHIFT_MAX_SHOTS]);
    z62_menu_set_label(27,formats[pixel_shift_format()]);
    z62_menu_set_label(35,delays[pixel_shift_delay_index()]);
    z62_menu_set_label(36,gaps[pixel_shift_gap_index()]);
}

static z62_u32 module_config_pixel_show(z62_u32 view)
{
    if(view==MODULE_CONFIG_PIXEL_ROOT) {
        module_config_pixel_refresh_labels();
        module_config_pixel_views[view].selected=module_config_pixel_root_selected;
    } else if(view==MODULE_CONFIG_PIXEL_SHOTS_VIEW) {
        module_config_pixel_views[view].selected=pixel_shift_shots()==Z62_PIXEL_SHIFT_MAX_SHOTS ? 1u : 0u;
    } else if(view==MODULE_CONFIG_PIXEL_FORMAT_VIEW) {
        module_config_pixel_views[view].selected=pixel_shift_format();
    } else if(view==MODULE_CONFIG_PIXEL_DELAY_VIEW) {
        module_config_pixel_views[view].selected=pixel_shift_delay_index();
    } else {
        module_config_pixel_views[view].selected=pixel_shift_gap_index();
    }
    return z62_native_menu_show(&module_config_pixel_views[view]);
}

static z62_u32 module_config_pixel_back(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)a;(void)b;(void)c;(void)d;
    return module_config_pixel_show(MODULE_CONFIG_PIXEL_ROOT);
}
static z62_u32 module_config_pixel_open_shots(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)a;(void)b;(void)c;(void)d;
    module_config_pixel_root_selected=0;
    return module_config_pixel_show(MODULE_CONFIG_PIXEL_SHOTS_VIEW);
}
static z62_u32 module_config_pixel_open_format(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)a;(void)b;(void)c;(void)d;
    module_config_pixel_root_selected=1;
    return module_config_pixel_show(MODULE_CONFIG_PIXEL_FORMAT_VIEW);
}
static z62_u32 module_config_pixel_open_delay(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)a;(void)b;(void)c;(void)d;
    module_config_pixel_root_selected=2;
    return module_config_pixel_show(MODULE_CONFIG_PIXEL_DELAY_VIEW);
}
static z62_u32 module_config_pixel_open_gap(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)a;(void)b;(void)c;(void)d;
    module_config_pixel_root_selected=3;
    return module_config_pixel_show(MODULE_CONFIG_PIXEL_GAP_VIEW);
}
static z62_u32 module_config_pixel_set_shots(z62_u32 shots)
{
    if(pixel_shift_set_shots(shots)) return 1;
    module_config_pixel_root_selected=0;
    return module_config_pixel_show(MODULE_CONFIG_PIXEL_ROOT);
}
static z62_u32 module_config_pixel_set4(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)a;(void)b;(void)c;(void)d;
    return module_config_pixel_set_shots(4u);
}
static z62_u32 module_config_pixel_set16(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)a;(void)b;(void)c;(void)d;
    return module_config_pixel_set_shots(Z62_PIXEL_SHIFT_MAX_SHOTS);
}
static z62_u32 module_config_pixel_set_format(z62_u32 format)
{
    if(pixel_shift_set_format(format)) return 1;
    module_config_pixel_root_selected=1;
    return module_config_pixel_show(MODULE_CONFIG_PIXEL_ROOT);
}
static z62_u32 module_config_pixel_set_camera(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)a;(void)b;(void)c;(void)d;
    return module_config_pixel_set_format(Z62_PIXEL_SHIFT_FORMAT_CAMERA);
}
static z62_u32 module_config_pixel_set_uncompressed(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)a;(void)b;(void)c;(void)d;
    return module_config_pixel_set_format(Z62_PIXEL_SHIFT_FORMAT_UNCOMPRESSED);
}
static z62_u32 module_config_pixel_set_lossless(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)a;(void)b;(void)c;(void)d;
    return module_config_pixel_set_format(Z62_PIXEL_SHIFT_FORMAT_LOSSLESS);
}
static z62_u32 module_config_pixel_set_delay(z62_u32 index)
{
    if(pixel_shift_set_delay(index)) return 1;
    module_config_pixel_root_selected=2;
    return module_config_pixel_show(MODULE_CONFIG_PIXEL_ROOT);
}
static z62_u32 module_config_pixel_set_gap(z62_u32 index)
{
    if(pixel_shift_set_gap(index)) return 1;
    module_config_pixel_root_selected=3;
    return module_config_pixel_show(MODULE_CONFIG_PIXEL_ROOT);
}
#define MODULE_CONFIG_PIXEL_DELAY_CALLBACK(N) \
static z62_u32 module_config_pixel_delay_##N(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d) \
{ (void)a;(void)b;(void)c;(void)d; return module_config_pixel_set_delay(N); }
#define MODULE_CONFIG_PIXEL_GAP_CALLBACK(N) \
static z62_u32 module_config_pixel_gap_##N(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d) \
{ (void)a;(void)b;(void)c;(void)d; return module_config_pixel_set_gap(N); }
MODULE_CONFIG_PIXEL_DELAY_CALLBACK(0u)
MODULE_CONFIG_PIXEL_DELAY_CALLBACK(1u)
MODULE_CONFIG_PIXEL_DELAY_CALLBACK(2u)
MODULE_CONFIG_PIXEL_DELAY_CALLBACK(3u)
MODULE_CONFIG_PIXEL_DELAY_CALLBACK(4u)
MODULE_CONFIG_PIXEL_DELAY_CALLBACK(5u)
MODULE_CONFIG_PIXEL_GAP_CALLBACK(0u)
MODULE_CONFIG_PIXEL_GAP_CALLBACK(1u)
MODULE_CONFIG_PIXEL_GAP_CALLBACK(2u)
MODULE_CONFIG_PIXEL_GAP_CALLBACK(3u)
MODULE_CONFIG_PIXEL_GAP_CALLBACK(4u)
MODULE_CONFIG_PIXEL_GAP_CALLBACK(5u)
#undef MODULE_CONFIG_PIXEL_DELAY_CALLBACK
#undef MODULE_CONFIG_PIXEL_GAP_CALLBACK
static z62_u32 module_config_pixel_shoot(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)a;(void)b;(void)c;(void)d;
    if(pixel_shift_arm(pixel_shift_shots(),pixel_shift_format())) return 1;
    z62_menu_update_row_value(&module_config_menu,MODULE_CONFIG_PIXEL_SHIFT_ROW,0xd2u);
    pixel_shift_close_menu();
    return 0;
}
static z62_u32 module_config_pixel_off(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)a;(void)b;(void)c;(void)d;
    pixel_shift_cancel();
    z62_menu_update_row_value(&module_config_menu,MODULE_CONFIG_PIXEL_SHIFT_ROW,0xd1u);
    return module_config_pixel_show(MODULE_CONFIG_PIXEL_ROOT);
}
static const struct z62_native_menu_item module_config_pixel_root_items[]={
    {Z62_MENU_SLOT+26u,0x2f73u,module_config_pixel_open_shots,0x435u},
    {Z62_MENU_SLOT+27u,0x2f74u,module_config_pixel_open_format,0x435u},
    {Z62_MENU_SLOT+35u,0x2f7cu,module_config_pixel_open_delay,0x435u},
    {Z62_MENU_SLOT+36u,0x2f7du,module_config_pixel_open_gap,0x435u},
    {Z62_MENU_SLOT+28u,0x2f75u,module_config_pixel_shoot,0x435u},
    {Z62_MENU_SLOT+15u,0x2f76u,module_config_pixel_off,0x435u}
};
static const struct z62_native_menu_item module_config_pixel_shots_items[]={
    {Z62_MENU_SLOT+30u,0x2f77u,module_config_pixel_set4,0x435u},
    {Z62_MENU_SLOT+31u,0x2f78u,module_config_pixel_set16,0x435u}
};
static const struct z62_native_menu_item module_config_pixel_format_items[]={
    {Z62_MENU_SLOT+32u,0x2f79u,module_config_pixel_set_camera,0x435u},
    {Z62_MENU_SLOT+33u,0x2f7au,module_config_pixel_set_uncompressed,0x435u},
    {Z62_MENU_SLOT+34u,0x2f7bu,module_config_pixel_set_lossless,0x435u}
};
static const struct z62_native_menu_item module_config_pixel_delay_items[]={
    {Z62_MENU_SLOT+15u,0x2f7eu,module_config_pixel_delay_0u,0x435u},
    {Z62_MENU_SLOT+38u,0x2f7fu,module_config_pixel_delay_1u,0x435u},
    {Z62_MENU_SLOT+39u,0x2f80u,module_config_pixel_delay_2u,0x435u},
    {Z62_MENU_SLOT+40u,0x2f81u,module_config_pixel_delay_3u,0x435u},
    {Z62_MENU_SLOT+41u,0x2f82u,module_config_pixel_delay_4u,0x435u},
    {Z62_MENU_SLOT+42u,0x2f83u,module_config_pixel_delay_5u,0x435u}
};
static const struct z62_native_menu_item module_config_pixel_gap_items[]={
    {Z62_MENU_SLOT+43u,0x2f84u,module_config_pixel_gap_0u,0x435u},
    {Z62_MENU_SLOT+38u,0x2f85u,module_config_pixel_gap_1u,0x435u},
    {Z62_MENU_SLOT+39u,0x2f86u,module_config_pixel_gap_2u,0x435u},
    {Z62_MENU_SLOT+40u,0x2f87u,module_config_pixel_gap_3u,0x435u},
    {Z62_MENU_SLOT+41u,0x2f88u,module_config_pixel_gap_4u,0x435u},
    {Z62_MENU_SLOT+42u,0x2f89u,module_config_pixel_gap_5u,0x435u}
};
static z62_u32 module_config_open_pixel(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)a;(void)b;(void)c;(void)d;
    module_config_pixel_root_selected=0;
    return module_config_pixel_show(MODULE_CONFIG_PIXEL_ROOT);
}
static z62_u32 module_config_pixel_value(void)
{
    return pixel_shift_state() ? 0xd2u : 0xd1u;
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
                z62_menu_set_label(MODULE_CONFIG_RAW_OFF_SLOT,"Off");
                z62_menu_set_label(8,"12-bit");
                z62_menu_set_label(MODULE_CONFIG_RAW_VOLUME_SLOT,
                                   module_config_raw_volume_labels[module_config_raw_volume()]);
                z62_menu_set_label(MODULE_CONFIG_RAW_MOV_SLOT,
                                   module_config_raw_mov_labels[module_config_raw_suppress()]);
                z62_menu_set_label(MODULE_CONFIG_RAW_VOLUME_AUTO_SLOT,"Auto");
                z62_menu_set_label(MODULE_CONFIG_RAW_VOLUME_A_SLOT,"A (CFB)");
                z62_menu_set_label(MODULE_CONFIG_RAW_VOLUME_B_SLOT,"B (SD)");
                z62_menu_set_label(MODULE_CONFIG_RAW_MOV_ON_SLOT,"On");
            }
            if(!module_config_raw_ready &&
               (z62_native_menu_prepare(&module_config_raw_page,0,
                                        module_config_raw_items,MODULE_CONFIG_RAW_ITEM_COUNT) ||
                z62_native_menu_prepare(&module_config_raw_volume_page,0,
                                        module_config_raw_volume_items,3) ||
                z62_native_menu_prepare(&module_config_raw_mov_page,0,
                                        module_config_raw_mov_items,2))) {
                MODULE_CONFIG_CALL(0x103dec95u,void,z62_u32)(10u);
                continue;
            }
            if(!module_config_raw_ready) {
                z62_native_menu_bind_back(&module_config_raw_volume_page,
                                          module_config_raw_back_volume);
                z62_native_menu_bind_back(&module_config_raw_mov_page,
                                          module_config_raw_back_mov);
            }
            module_config_raw_ready=1;
            if(!module_config_ei_ready) {
                z62_menu_set_label(15,"Off");
                module_config_ei_set_labels(z62_ei_base_iso()==800u ? 800u : 100u);
            }
            if(!module_config_ei_ready &&
               z62_native_menu_prepare(&module_config_ei_page,0,
                                       module_config_ei_items,8)) {
                MODULE_CONFIG_CALL(0x103dec95u,void,z62_u32)(10u);
                continue;
            }
            module_config_ei_ready=1;
#endif
#if Z62_WITH_WAVEFORM
            if(!module_config_hist_ready) {
                z62_menu_set_label(24,"HIST");
                z62_menu_set_label(25,"WAVE");
            }
            if(!module_config_hist_ready &&
               z62_native_menu_prepare(&module_config_hist_page,0,
                                       module_config_hist_items,2)) {
                MODULE_CONFIG_CALL(0x103dec95u,void,z62_u32)(10u);
                continue;
            }
            module_config_hist_ready=1;
            /* The guide labels share dynamic slots 10-14 with the OpenGate
             * movie-size rows. Write them only when the guide page opens
             * (module_config_open_guide) so a cold boot into the movie-size
             * page keeps the OpenGate labels prepared at boot. */
            if(!module_config_guide_ready &&
               z62_native_menu_prepare(&module_config_guide_page,0,
                                       module_config_guide_items,6)) {
                MODULE_CONFIG_CALL(0x103dec95u,void,z62_u32)(10u);
                continue;
            }
            module_config_guide_ready=1;
#endif
#if Z62_WITH_PIXEL_SHIFT
            if(!module_config_pixel_ready) {
                z62_menu_set_label(15,"Off");
                z62_menu_set_label(26,"Shots: 4");
                z62_menu_set_label(27,"Format: Camera");
                z62_menu_set_label(28,"Shoot");
                z62_menu_set_label(30,"4 shots");
                z62_menu_set_label(31,"16 shots");
                z62_menu_set_label(32,"Camera setting");
                z62_menu_set_label(33,"Uncompressed");
                z62_menu_set_label(34,"Lossless");
                z62_menu_set_label(35,"Delay: 2 s");
                z62_menu_set_label(36,"Interval: ASAP");
                z62_menu_set_label(38,"1 s");
                z62_menu_set_label(39,"2 s");
                z62_menu_set_label(40,"3 s");
                z62_menu_set_label(41,"5 s");
                z62_menu_set_label(42,"10 s");
                z62_menu_set_label(43,"As Soon As Possible");
            }
            if(!module_config_pixel_ready &&
               (z62_native_menu_prepare(&module_config_pixel_views[MODULE_CONFIG_PIXEL_ROOT],0,
                                        module_config_pixel_root_items,6) ||
                z62_native_menu_prepare(&module_config_pixel_views[MODULE_CONFIG_PIXEL_SHOTS_VIEW],0,
                                        module_config_pixel_shots_items,2) ||
                z62_native_menu_prepare(&module_config_pixel_views[MODULE_CONFIG_PIXEL_FORMAT_VIEW],0,
                                        module_config_pixel_format_items,3) ||
                z62_native_menu_prepare(&module_config_pixel_views[MODULE_CONFIG_PIXEL_DELAY_VIEW],0,
                                        module_config_pixel_delay_items,6) ||
                z62_native_menu_prepare(&module_config_pixel_views[MODULE_CONFIG_PIXEL_GAP_VIEW],0,
                                        module_config_pixel_gap_items,6))) {
                MODULE_CONFIG_CALL(0x103dec95u,void,z62_u32)(10u);
                continue;
            }
            if(!module_config_pixel_ready) {
                z62_native_menu_bind_back(&module_config_pixel_views[MODULE_CONFIG_PIXEL_SHOTS_VIEW],
                                          module_config_pixel_back);
                z62_native_menu_bind_back(&module_config_pixel_views[MODULE_CONFIG_PIXEL_FORMAT_VIEW],
                                          module_config_pixel_back);
                z62_native_menu_bind_back(&module_config_pixel_views[MODULE_CONFIG_PIXEL_DELAY_VIEW],
                                          module_config_pixel_back);
                z62_native_menu_bind_back(&module_config_pixel_views[MODULE_CONFIG_PIXEL_GAP_VIEW],
                                          module_config_pixel_back);
                module_config_pixel_refresh_labels();
            }
            module_config_pixel_ready=1;
#endif
            struct z62_menu_row rows[6];
            z62_u32 count=0;
#if Z62_WITH_LOADED_INDICATOR
            rows[count++]=(struct z62_menu_row){"hacked by imjiong",module_config_callback,0xd7,0u};
#endif
#if Z62_RAW12_VIDEO
            rows[count++]=(struct z62_menu_row){"RAW video recording",module_config_open_raw,module_config_raw_value(),0u};
#else
            rows[count++]=(struct z62_menu_row){"Module config: ready",module_config_callback,0xd7,0u};
#endif
#if Z62_WITH_WAVEFORM
            rows[count++]=(struct z62_menu_row){"Histogram display",module_config_open_hist,0xd7u,
                                             module_config_hist_value_text()};
            rows[count++]=(struct z62_menu_row){"Framing guide",module_config_open_guide,module_config_guide_value(),0u};
#endif
#if Z62_RAW12_VIDEO
            rows[count++]=(struct z62_menu_row){"Exposure index",module_config_open_ei,module_config_ei_value(),0u};
#endif
#if Z62_WITH_PIXEL_SHIFT
            rows[count++]=(struct z62_menu_row){"Pixel shift shooting",module_config_open_pixel,module_config_pixel_value(),0u};
#endif
            if(!z62_menu_prepare_rows(&module_config_menu,rows,count)) {
                z62_menu_publish_rows(&module_config_menu,count);
                module_config_installed=1;
            }
        }
#if Z62_RAW12_VIDEO
        if(module_config_installed) {
            module_config_ei_refresh_labels();
            z62_u32 value=module_config_raw_value();
            if(module_config_menu.rows[MODULE_CONFIG_RAW_MENU_ROW][5]!=value)
                z62_menu_update_row_value(&module_config_menu,MODULE_CONFIG_RAW_MENU_ROW,value);
            z62_u32 ei=module_config_ei_value();
            if(module_config_menu.rows[MODULE_CONFIG_EI_ROW][5]!=ei)
                z62_menu_update_row_value(&module_config_menu,MODULE_CONFIG_EI_ROW,ei);
        }
#endif
#if Z62_WITH_WAVEFORM
        if(module_config_installed) {
            z62_u32 wave=histogram_mode() ? 1u : 0u;
            if(module_config_hist_shown!=wave ||
               module_config_menu.rows[MODULE_CONFIG_HISTOGRAM_ROW][5]!=MODULE_CONFIG_HIST_VALUE_SLOT) {
                z62_u32 value=module_config_hist_value_text();
                z62_menu_update_row_value(&module_config_menu,MODULE_CONFIG_HISTOGRAM_ROW,value);
            }
            z62_u32 guide=module_config_guide_value();
            if(module_config_menu.rows[MODULE_CONFIG_FRAME_GUIDE_ROW][5]!=guide)
                z62_menu_update_row_value(&module_config_menu,MODULE_CONFIG_FRAME_GUIDE_ROW,guide);
        }
#endif
#if Z62_WITH_PIXEL_SHIFT
        if(module_config_installed) {
            z62_u32 value=pixel_shift_state() ? 0xd2u : 0xd1u;
            if(module_config_menu.rows[MODULE_CONFIG_PIXEL_SHIFT_ROW][5]!=value)
                z62_menu_update_row_value(&module_config_menu,MODULE_CONFIG_PIXEL_SHIFT_ROW,value);
        }
#endif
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
