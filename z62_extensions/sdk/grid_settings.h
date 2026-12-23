/* SPDX-License-Identifier: MIT */
#ifndef Z62_GRID_SETTINGS_H
#define Z62_GRID_SETTINGS_H
#include "config.h"

#ifndef Z62_GRID_QEMU_TEST
#define Z62_GRID_QEMU_TEST 0
#endif

volatile z62_u32 grid_saved_style=Z62_CFG_NO_GRID;
volatile z62_u32 grid_save_status;

static void z62_grid_settings_save(z62_u32 style)
{
#if Z62_GRID_QEMU_TEST
    /* QEMU isolated test: the native file services behind the config backend
     * do not complete in the idle-hijacked context. Stay in memory; this mode
     * does not demonstrate persistence. */
    grid_saved_style=style;
    grid_save_status=Z62_USER_CONFIG_OK;
#else
#if Z62_HUB
    /* Do not rewrite unrelated settings from a stale startup snapshot. */
    const z62_u32 keys[]={Z62_CONFIG_USER_KEY_BASE,Z62_CONFIG_USER_KEY_BASE+1};
    const z62_u32 values[]={Z62_CONFIG_USER_MARKER,style};
    z62_u32 result=z62_user_config_set_many(keys,values,2);
    if(result==Z62_USER_CONFIG_OK) z62_config_current.grid_style=style;
#else
    struct z62_config config=z62_config_current;
    config.grid_style=style;
    z62_u32 result=z62_config_save(config);
#endif
    grid_saved_style=result==Z62_USER_CONFIG_OK ? style : Z62_CFG_NO_GRID;
    grid_save_status=result;
#endif
}
#endif