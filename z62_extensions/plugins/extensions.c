/* SPDX-License-Identifier: MIT */
#define Z62_GRID_WITH_PORTRAIT 1
#ifndef Z62_WITH_GRID
#define Z62_WITH_GRID 0
#endif
#ifndef Z62_GRID_2X2
#define Z62_GRID_2X2 0
#endif
#define Z62_PORTRAIT_TRACE 0
#define Z62_PORTRAIT_NO_MENU 1
#define Z62_DISABLE_HISTOGRAM 1
#ifndef Z62_WITH_MOVIE
#define Z62_WITH_MOVIE 1
#endif
#ifndef Z62_WITH_PORTRAIT
#define Z62_WITH_PORTRAIT 1
#endif
#ifndef Z62_WITH_MOVIE_ROTATION
#define Z62_WITH_MOVIE_ROTATION 0
#endif
#ifndef Z62_WITH_RAW12
#define Z62_WITH_RAW12 0
#endif
#ifndef Z62_WITH_RAW12_HOOK_ONLY
#define Z62_WITH_RAW12_HOOK_ONLY 0
#endif
#ifndef Z62_WITH_WAVEFORM
#define Z62_WITH_WAVEFORM 0
#endif
#ifndef Z62_EVF_PORTRAIT
#define Z62_EVF_PORTRAIT Z62_WITH_PORTRAIT
#endif
#ifndef Z62_WITH_LOADED_INDICATOR
#define Z62_WITH_LOADED_INDICATOR 1
#endif
#ifndef Z62_WITH_MODULE_CONFIG
#define Z62_WITH_MODULE_CONFIG 1
#endif
#ifndef Z62_MENU_PAGE_DIAG
#define Z62_MENU_PAGE_DIAG 0
#endif
#if Z62_MENU_PAGE_DIAG
#include "menu_page_diag.h"
#endif
#ifndef Z62_MENU_SNAPSHOT_DIAG
#define Z62_MENU_SNAPSHOT_DIAG 0
#endif
#if Z62_MENU_SNAPSHOT_DIAG
#include "menu_snapshot_diag.h"
#endif
#ifndef Z62_MENU_SDK_TEST
#define Z62_MENU_SDK_TEST 0
#endif
#ifndef Z62_RAW12_MENU_TEST
#define Z62_RAW12_MENU_TEST 0
#endif
#ifndef Z62_RAW12_VIDEO
#define Z62_RAW12_VIDEO 0
#endif
#ifndef Z62_MENU_EXTRA_ROWS
#ifdef Z62_BATTERY_PERCENT
#define Z62_BATTERY_ROWS 1
#else
#define Z62_BATTERY_ROWS 0
#endif
#define Z62_MENU_EXTRA_ROWS ((Z62_WITH_WAVEFORM ? 4 : 2) + (Z62_RAW12_VIDEO ? 1 : 0) + Z62_BATTERY_ROWS)
#endif
#if Z62_WITH_MOVIE
#include "movie_limit.h"
#endif
#if Z62_WITH_MOVIE_ROTATION
#include "movie_rotation.h"
#endif
#if Z62_WITH_RAW12
#include "raw12.h"
#endif
#if Z62_PORTRAIT_POPUP_DIAG
static void portrait_popup_export_step(void);
#endif
#if Z62_WITH_RAW12_HOOK_ONLY
#include "raw12_hook_only.h"
#endif
#include "module_config.h"
#if Z62_MENU_SDK_TEST
#include "menu_sdk_test.c"
#endif
#if Z62_WITH_PORTRAIT
#include "portrait_menu.c"
#endif
#if Z62_WITH_WAVEFORM
#include "framing_guide.c"
#if Z62_RAW12_VIDEO
#include "ei_indicator.c"
#endif
#include "waveform_monitor.c"
#endif
#if Z62_WITH_GRID
#include "grid_trace.c"
#endif

z62_u32 z62_main(const struct z62_api *api)
{
    if (!api || api->abi!=Z62_ABI || api->target!=Z62_TARGET) return 1;
#if Z62_WITH_GRID
    if (!grid_ready(api) || !z62_grid_menu_ready()) return 5;
#endif
    z62_user_config_load();
#if Z62_WITH_MOVIE
    if (!movie_limit_ready()) return 2;
#endif
#if Z62_WITH_MOVIE_ROTATION
    if (!movie_rot_ready()) return 4;
#endif
#if Z62_WITH_PORTRAIT
    if (!histogram_horizon_ready(api)) return 3;
    z62_u32 result=portrait_init(api);
    if (result) {
#if Z62_WITH_GRID
        if (*PRIMARY_SLOT==(z62_u32)grid_primary) *PRIMARY_SLOT=PRIMARY_HANDLER;
        if (*SECONDARY_SLOT==(z62_u32)grid_secondary) *SECONDARY_SLOT=SECONDARY_HANDLER;
#endif
        return result;
    }
#endif
#if Z62_WITH_GRID
    /* Z62_PORTRAIT_NO_MENU compiles out the portrait-menu locale path, so
     * golden_text stays 0 and the golden-ratio row keeps its dynamic ASCII
     * label ("Golden ratio") -- the original port's non-localized fallback. */
    grid_install(0);
#endif
#if Z62_WITH_WAVEFORM
#if Z62_WITH_PORTRAIT && !Z62_PORTRAIT_NO_HOOKS && !Z62_PORTRAIT_LIVE_HOOK && (Z62_PORTRAIT_LIVE_PROBE_HOOK || Z62_PORTRAIT_LIVE_INVALIDATE_PROBE_HOOK)
    if (WORD(LIVE_UPDATE)!=(z62_u32)portrait_live_probe) return 5;
#else
    if (!histogram_monitor_ready()) return 5;
    histogram_monitor_install();
#endif
#endif
#if Z62_WITH_RAW12
    z62_u32 raw12_result=raw12_install();
    if (raw12_result) return 4+raw12_result;
#endif
#if Z62_WITH_RAW12_HOOK_ONLY
    z62_u32 raw12_hook_result=raw12_hook_only_install();
    if (raw12_hook_result) return 8+raw12_hook_result;
#endif
#if Z62_WITH_MOVIE
    movie_limit_install();
#endif
#if Z62_WITH_MOVIE_ROTATION
    movie_rot_install();
#endif
#if Z62_WITH_MODULE_CONFIG
    module_config_install();
#endif
#if Z62_MENU_PAGE_DIAG
    z62_u32 menu_page_diag_result=menu_page_diag_install();
    if(menu_page_diag_result) return 0x100u+menu_page_diag_result;
#endif
#if Z62_MENU_SNAPSHOT_DIAG
    z62_u32 menu_snapshot_diag_result=menu_snapshot_diag_install();
    if(menu_snapshot_diag_result) return 0x110u+menu_snapshot_diag_result;
#endif
#if Z62_MENU_SDK_TEST
    z62_u32 menu_sdk_test_result=menu_sdk_test_install();
    if(menu_sdk_test_result) return 0x120u+menu_sdk_test_result;
#endif
    return 0;
}
