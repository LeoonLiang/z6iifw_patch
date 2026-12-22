/* SPDX-License-Identifier: MIT */
#ifndef Z62_OPENGATE_PRESET_GUARD_H
#define Z62_OPENGATE_PRESET_GUARD_H
#include "z62.h"

#if Z62_WITH_OPENGATE

#define OG_GUARD_I_STATE 0xc1821998u
#define OG_GUARD_SCENE 0xc202f700u
#define OG_GUARD_INPUT_SLOT 0xc1821a50u

static z62_u32 og_guard_prev_input;
static z62_u32 og_guard_installed;

static z62_u32 og_guard_input(z62_u32 key)
{
    if(og_active) {
        z62_u32 state=og_read_u32(OG_GUARD_I_STATE);
        z62_u32 low=state&0xffu,high=(state>>8)&0xffu;
        z62_u32 scene=og_read_u32(OG_GUARD_SCENE);
        z62_u32 imenu=(high==0x31u || high==0x33u);
        if((imenu && scene==3u) ||
           (low==1u && high==0x33u) ||
           (low==2u && high==0x31u &&
            (key==0x1bu || key==0x41u || key==0x42u)))
            og_external_preset_release(og_table_base());
    }
    return ((z62_u32 (*)(z62_u32))og_guard_prev_input)(key);
}

static void og_preset_guard_install(void)
{
    z62_u32 input=og_read_u32(OG_GUARD_INPUT_SLOT);
    if(!input || input==(z62_u32)og_guard_input) return;
    og_guard_prev_input=input;
    __asm__ volatile("dmb sy" ::: "memory");
    *(volatile z62_u32 *)OG_GUARD_INPUT_SLOT=(z62_u32)og_guard_input;
    __asm__ volatile("dmb sy" ::: "memory");
    og_guard_installed=1u;
}

#endif
#endif
