/* SPDX-License-Identifier: MIT */
/*
 * Histogram display monitor — mask-toggle (stable).
 *
 * Blank mode hides the native histogram by clearing HISTOGRAM_MASKS before the
 * native GUI update and restoring 0x444 afterwards; the histogram area then
 * shows the live view. Show mode leaves the native histogram untouched.
 * This is the previously verified stable mask-toggle mechanism.
 */
#include "z62.h"
#include "user_config.h"

#ifndef WORD
#define WORD(a) (*(volatile z62_u32 *)(a))
#define CALL(a, result, ...) ((result (*)(__VA_ARGS__))(a))
#endif

#define HISTOGRAM_CONFIG_KEY 0x5a620019u
#define HISTOGRAM_MODE_SHOW 0u
#define HISTOGRAM_MODE_BLANK 1u

#define GUI_UPDATE_SLOT 0xc1821b6cu
#define GUI_UPDATE 0x104e9845u
#define HISTOGRAM_MASKS 0xc181f8dcu
#define HISTOGRAM_MASK_NORMAL 0x444u
#define HISTOGRAM_MASK_WORDS 9u

static volatile z62_u32 hist_updating;
/* [0]=magic, [1]=ready, [2]=gui_update calls, [3]=blank passes */
static volatile z62_u32 hist_diag[4];

z62_u32 histogram_mode(void)
{
    return z62_user_config_get(HISTOGRAM_CONFIG_KEY, HISTOGRAM_MODE_SHOW) ==
                   HISTOGRAM_MODE_BLANK;
}

z62_u32 histogram_set_mode(z62_u32 blank)
{
    z62_u32 value = blank ? HISTOGRAM_MODE_BLANK : HISTOGRAM_MODE_SHOW;
    return z62_user_config_set(HISTOGRAM_CONFIG_KEY, value) == Z62_USER_CONFIG_OK ? 0u : 1u;
}

static void hist_set_masks(z62_u32 mask)
{
    for (z62_u32 i=0; i<HISTOGRAM_MASK_WORDS; ++i) WORD(HISTOGRAM_MASKS+4*i)=mask;
}

static z62_u32 hist_gui_update(z62_u32 a, z62_u32 b, z62_u32 c, z62_u32 d)
{
    z62_u32 (*original)(z62_u32, z62_u32, z62_u32, z62_u32) =
        CALL(GUI_UPDATE, z62_u32, z62_u32, z62_u32, z62_u32, z62_u32);
    if (__atomic_exchange_n(&hist_updating, 1u, __ATOMIC_ACQUIRE)) return original(a,b,c,d);
    ++hist_diag[2];

    z62_u32 blank = histogram_mode()==HISTOGRAM_MODE_BLANK;
    if (blank) {
        hist_set_masks(0);
        ++hist_diag[3];
    }

    z62_u32 result=original(a,b,c,d);

    if (blank) hist_set_masks(HISTOGRAM_MASK_NORMAL);

    __atomic_store_n(&hist_updating, 0u, __ATOMIC_RELEASE);
    return result;
}

z62_u32 histogram_monitor_ready(void)
{
    z62_u32 ok = WORD(GUI_UPDATE_SLOT)==GUI_UPDATE;
    hist_diag[0]=0x48475331u;
    hist_diag[1]=ok;
    return ok;
}

void histogram_monitor_install(void)
{
    hist_diag[0]|=0x100u;
    __asm__ volatile("dmb sy" ::: "memory");
    WORD(GUI_UPDATE_SLOT)=(z62_u32)hist_gui_update;
}
