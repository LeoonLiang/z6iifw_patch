/* SPDX-License-Identifier: MIT */
#ifndef Z62_EXPOSURE_INDEX_H
#define Z62_EXPOSURE_INDEX_H
#include "z62.h"
#include "user_config.h"
#include "raw12_config.h"

#define Z62_EI_CONFIG_KEY 0x5a62001bu
#define Z62_EI_METADATA_MAGIC 0x3149455au
#define Z62_EI_METADATA_VERSION 1u
#define Z62_EI_HEADER_WORD 28u
#define Z62_EI_BASE_ISO 100u
#define Z62_EI_GAIN_Q12_ONE 4096u
#define Z62_EI_SHOOTING_MODE 0xc253dab8u

static const z62_u32 z62_ei_values[7]={100u,125u,160u,200u,250u,320u,400u};
static const z62_u32 z62_ei_gain_q12[7]={4096u,5161u,6502u,8192u,10321u,13004u,16384u};

static inline z62_u32 z62_ei_index(z62_u32 value)
{
    for(z62_u32 i=0;i<7u;++i) if(z62_ei_values[i]==value) return i;
    return 0xffffffffu;
}

static inline z62_u32 z62_ei_value(void)
{
    z62_u32 value=z62_user_config_get(Z62_EI_CONFIG_KEY,0u);
    return z62_ei_index(value)==0xffffffffu ? 0u : value;
}

static inline z62_u32 z62_ei_set_value(z62_u32 value)
{
    if(value && z62_ei_index(value)==0xffffffffu) return 1u;
    return z62_user_config_set(Z62_EI_CONFIG_KEY,value)==Z62_USER_CONFIG_OK ? 0u : 1u;
}

static inline z62_u32 z62_ei_active(void)
{
    z62_u32 value=z62_ei_value();
    if(!value) return 0u;
    if(!z62_user_config_get(Z62_RAW12_CONFIG_KEY,1u)) return 0u;
    if(*(volatile z62_u32 *)Z62_EI_SHOOTING_MODE!=1u) return 0u;
    return value;
}

static inline z62_u32 z62_ei_header_record(z62_u32 *record)
{
    z62_u32 value=z62_ei_active();
    z62_u32 index=z62_ei_index(value);
    if(!value || index==0xffffffffu) return 0u;
    record[0]=Z62_EI_METADATA_MAGIC;
    record[1]=Z62_EI_METADATA_VERSION;
    record[2]=value;
    record[3]=Z62_EI_BASE_ISO;
    record[4]=index;
    record[5]=z62_ei_gain_q12[index];
    return 1u;
}

#if Z62_WITH_RAW12_HOOK_ONLY && Z62_RAW12_VIDEO
static z62_u32 z62_ei_state_applied,z62_ei_state_factor;
static z62_u32 z62_ei_state_raw[4],z62_ei_state_scaled[4];

static inline void z62_ei_read_gains(z62_u32 gains[4])
{
    z62_u32 first=*(volatile z62_u32 *)0x20380708u;
    z62_u32 second=*(volatile z62_u32 *)0x2038070cu;
    gains[0]=first>>16;
    gains[1]=first&0xffffu;
    gains[2]=second>>16;
    gains[3]=second&0xffffu;
}

static inline void z62_ei_write_gains(const z62_u32 gains[4])
{
    __asm__ volatile("dmb sy" ::: "memory");
    *(volatile z62_u32 *)0x20380708u=(gains[0]<<16)|(gains[1]&0xffffu);
    *(volatile z62_u32 *)0x2038070cu=(gains[2]<<16)|(gains[3]&0xffffu);
    __asm__ volatile("dmb sy" ::: "memory");
}

static inline z62_u32 z62_ei_gains_valid(const z62_u32 gains[4])
{
    for(z62_u32 i=0;i<4u;++i) if(gains[i]<16u || gains[i]>4096u) return 0u;
    return 1u;
}

static inline z62_u32 z62_ei_gains_equal(const z62_u32 a[4],const z62_u32 b[4])
{
    return a[0]==b[0] && a[1]==b[1] && a[2]==b[2] && a[3]==b[3];
}

static inline void z62_ei_update(void)
{
    z62_u32 value=z62_ei_active();
    z62_u32 index=z62_ei_index(value);
    z62_u32 factor=Z62_EI_GAIN_Q12_ONE;
    if(value && index!=0xffffffffu) factor=z62_ei_gain_q12[index];
    z62_u32 current[4];
    z62_ei_read_gains(current);
    z62_u32 valid=z62_ei_gains_valid(current);
    if(!value || factor==Z62_EI_GAIN_Q12_ONE) {
        if(z62_ei_state_applied) {
            if(valid && z62_ei_gains_equal(current,z62_ei_state_scaled))
                z62_ei_write_gains(z62_ei_state_raw);
            z62_ei_state_applied=0;
        }
        z62_ei_state_factor=Z62_EI_GAIN_Q12_ONE;
        return;
    }
    if(!valid) return;
    const z62_u32 *base=current;
    if(z62_ei_state_applied) {
        if(factor==z62_ei_state_factor && z62_ei_gains_equal(current,z62_ei_state_scaled)) return;
        if(z62_ei_gains_equal(current,z62_ei_state_scaled)) base=z62_ei_state_raw;
        else base=current;
    }
    z62_u32 scaled[4],raw[4];
    for(z62_u32 i=0;i<4u;++i) {
        raw[i]=base[i];
        z62_u32 value_scaled=(base[i]*factor+Z62_EI_GAIN_Q12_ONE/2u)>>12;
        if(value_scaled<16u) value_scaled=16u;
        if(value_scaled>4096u) value_scaled=4096u;
        scaled[i]=value_scaled;
    }
    z62_ei_write_gains(scaled);
    for(z62_u32 i=0;i<4u;++i) {
        z62_ei_state_raw[i]=raw[i];
        z62_ei_state_scaled[i]=scaled[i];
    }
    z62_ei_state_factor=factor;
    z62_ei_state_applied=1u;
}

static inline void z62_ei_logical_wb(z62_u32 *first,z62_u32 *second)
{
    if(!z62_ei_state_applied) return;
    z62_u32 current[4];
    z62_ei_read_gains(current);
    if(!z62_ei_gains_equal(current,z62_ei_state_scaled)) return;
    *first=(z62_ei_state_raw[0]<<16)|(z62_ei_state_raw[1]&0xffffu);
    *second=(z62_ei_state_raw[2]<<16)|(z62_ei_state_raw[3]&0xffffu);
}
#endif
#endif
