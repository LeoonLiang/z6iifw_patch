/* SPDX-License-Identifier: MIT */
#ifndef Z62_MOVIE_LIMIT_H
#define Z62_MOVIE_LIMIT_H
#include "z62.h"

#ifndef Z62_RAW12_VIDEO
#define Z62_RAW12_VIDEO 0
#endif
#if Z62_RAW12_VIDEO
#include "raw12_config.h"
#endif

#define ML_WORD(a) (*(volatile z62_u32 *)(a))
#define ML_BYTE(a) (*(volatile unsigned char *)(a))
#define ML_CALL(a,r,...) ((r (*)(__VA_ARGS__))(a))
#define ML_STOCK_MS 1799000u
#define ML_MAX_MS 359999000u
#define ML_DISPLAY_MAX_MS 59999000u
#define ML_UI_SLOT 0xc296e254u
#define ML_UI_NATIVE 0x1045aafbu
#define ML_RECORD_SLOT 0xc1f5926cu
#define ML_RECORD_NATIVE 0x104a83f3u
/* Native movie-format table lookup (0x10523e0a, Thumb pointer). */
#define ML_FORMAT_LOOKUP 0x10523e0bu
/* ZRV v13 compressed 12-bit RAW estimate: 37/64 (~57.8%) of packed 12-bit
 * frames, 64-byte frame header, 4 KiB alignment and 48 kHz stereo PCM. */
#define ML_RAW12_COMPRESSION_NUM 37u
#define ML_RAW12_COMPRESSION_SHIFT 6u
#define ML_RAW12_FRAME_HEADER 64u
#define ML_RAW12_ALIGNMENT 4096u
#define ML_RAW12_PCM_BYTES_PER_SECOND 192000u

#if Z62_RAW12_VIDEO
static z62_u32 movie_limit_raw_enabled(void)
{
    return z62_user_config_get(Z62_RAW12_CONFIG_KEY,1u)!=0u;
}

static z62_u32 movie_limit_raw_suppress_mov(void)
{
    return z62_raw12_suppress_mov() ? 1u : 0u;
}

static z62_u32 movie_limit_selector0(z62_u32 value)
{
    return value<=2u ? value : 1u;
}

static z62_u32 movie_limit_selector1(z62_u32 config)
{
    z62_u32 rate=ML_BYTE(config+5);
    z62_u32 index=rate<7u ? rate : 0u;
    if(ML_WORD(config+8)==1u) {
        z62_u32 mode=ML_BYTE(config+6);
        if(mode==2u) index=7u;
        else if(mode==3u) index=8u;
        else if(mode==4u) index=9u;
    }
    return index;
}

static z62_u32 movie_limit_selector2(z62_u32 config)
{
    return ML_BYTE(config+0xc) ? 1u : 0u;
}

static z62_u32 movie_limit_audio_mode(z62_u32 config)
{
    z62_u32 mode=ML_BYTE(config+0xd);
    return mode<=2u ? mode : 0u;
}

static z62_u32 movie_limit_format(z62_u32 config,z62_u32 entry[8])
{
    const unsigned char selector[4]={
        (unsigned char)movie_limit_selector0(ML_BYTE(config+4)),
        (unsigned char)movie_limit_selector1(config),
        (unsigned char)movie_limit_selector2(config),
        0
    };
    for(z62_u32 i=0;i<8u;++i) entry[i]=0;
    ML_CALL(ML_FORMAT_LOOKUP,void,const unsigned char *,z62_u32 *)(selector,entry);
    return (entry[0]&0xffffu) && (entry[0]>>16) && entry[1] && entry[2];
}

static z62_u32 movie_limit_raw_rate(const z62_u32 entry[8],z62_u32 audio_mode)
{
    typedef unsigned long long u64;
    z62_u32 width=entry[0]&0xffffu,height=entry[0]>>16;
    z62_u32 numerator=entry[1],denominator=entry[2];
    if(!width || !height || !numerator || !denominator) return 0;
    z62_u32 raw=(width*height*3u)>>1;
    z62_u32 payload=(z62_u32)(((u64)raw*ML_RAW12_COMPRESSION_NUM)>>
        ML_RAW12_COMPRESSION_SHIFT);
    z62_u32 frame=(payload+ML_RAW12_FRAME_HEADER+ML_RAW12_ALIGNMENT-1u) &
        ~(ML_RAW12_ALIGNMENT-1u);
    z62_u32 rate=(z62_u32)ML_CALL(0x10439580u,u64,u64,u64)(
        (u64)frame*numerator,(u64)denominator);
    if(audio_mode) rate+=ML_RAW12_PCM_BYTES_PER_SECOND;
    return rate;
}

static z62_u32 movie_limit_mov_rate(const z62_u32 entry[8],z62_u32 audio_mode)
{
    z62_u32 rate=entry[5]>>3;
    if(audio_mode==1u) rate+=ML_RAW12_PCM_BYTES_PER_SECOND;
    else if(audio_mode==2u) rate+=38400u;
    return rate;
}

static unsigned long long movie_limit_raw_overhead(z62_u32 config)
{
    typedef unsigned long long u64;
    z62_u32 first=movie_limit_selector0(ML_BYTE(config+4));
    z62_u32 second=movie_limit_selector1(config);
    u64 overhead=(u64)ML_WORD(config+0xcc)*0x3200000u;
    if(!first) overhead+=second<=1u ? 0x80befc0u : 0x405f7e0u;
    else if(second>=5u && second<=9u) overhead+=0x405f7e0u;
    else overhead+=0xfa56eau;
    return overhead;
}

static z62_u32 movie_limit_raw_duration(z62_u32 config,z62_u32 lo,z62_u32 hi,
                                        z62_u32 volume_word,const z62_u32 entry[8])
{
    typedef unsigned long long u64;
    z62_u32 audio_mode=movie_limit_audio_mode(config);
    z62_u32 mov_rate=movie_limit_mov_rate(entry,audio_mode);
    z62_u32 raw_rate=movie_limit_raw_rate(entry,audio_mode);
    if(!raw_rate) return 0;
    u64 total_rate=(u64)raw_rate+
        (movie_limit_raw_suppress_mov() ? 0u : (u64)mov_rate);
    if(!total_rate) return 0;
    u64 available=((u64)hi<<32)|(u64)lo;
    u64 overhead=movie_limit_raw_overhead(config);
    if(available<=overhead) return 0;
    u64 duration=ML_CALL(0x10439580u,u64,u64,u64)(available-overhead,total_rate);
    if(duration) --duration;
    if(duration>362439u) duration=362439u;
    if(!volume_word || volume_word>0x2000000u) return 0;
    return (z62_u32)(duration*1000u);
}
#endif

static z62_u32 movie_limit_normal(z62_u32 config)
{
    z62_u32 index=14u*ML_BYTE(config+4)+2u*ML_BYTE(config+5)+ML_BYTE(config+12);
    return !ML_BYTE(0xc188ab6au) && ML_WORD(config)==1 && index<32 &&
        ML_WORD(config+8)!=1 && ML_WORD(config+16)!=1;
}

static z62_u32 movie_limit_capacity(z62_u32 config)
{
    z62_u32 selected=ML_BYTE(config+0x88),volumes=config+0x40;
    if (!movie_limit_normal(config) || selected>1 || !ML_WORD(volumes)) return 0;
    z62_u32 volume=volumes+32u*selected;
    z62_u32 reserve=ML_WORD(config+0x94),files=ML_WORD(config+0xcc);
    if (ML_BYTE(volume+8)!=5 || ML_WORD(volume+0x20)<files+ML_WORD(config+0x90)) return 0;
    z62_u32 lo=ML_WORD(volume+0x10),hi=ML_WORD(volume+0x14);
    if (!hi && lo<=reserve) return 0;
    hi-=lo<reserve;
    lo-=reserve;
    z62_u32 raw_lo=lo,raw_hi=hi;
    if (!ML_BYTE(config+4) && ML_BYTE(config+6)<=1 && !ML_BYTE(volume+0x1c) && hi) {
        lo=0xffffffffu;
        hi=0;
    }
    z62_u32 volume_word=ML_WORD(volume+0x18);
    z62_u32 request[8]={0,config,lo,hi,volume_word,files,0,0};
    z62_u32 duration=ML_CALL(0x1049261du,z62_u32,z62_u32)((z62_u32)request);
#if Z62_RAW12_VIDEO
    if(movie_limit_raw_enabled()) {
        z62_u32 entry[8];
        if(movie_limit_format(config,entry))
            duration=movie_limit_raw_duration(config,raw_lo,raw_hi,volume_word,entry);
    }
#endif
    return duration>ML_MAX_MS ? ML_MAX_MS : duration;
}

static void movie_limit_record(z62_u32 events)
{
    const z62_u32 config=0xc1f598c8u,parent=0xc1f59078u;
    z62_u32 extended=0;
    if ((events&1u) && !ML_BYTE(0xc18117a8u) && !ML_BYTE(config+0x58) &&
        !ML_BYTE(config+0x64) && ML_BYTE(config+0x67)<7 &&
        ML_WORD(config+0x5c)==ML_STOCK_MS && !ML_BYTE(parent+0x64) &&
        !ML_BYTE(parent+0x58) && ML_WORD(parent+0x5c)==ML_STOCK_MS) {
        z62_u32 duration=movie_limit_capacity(0xc296e658u);
        z62_u32 apply=duration>ML_STOCK_MS;
#if Z62_RAW12_VIDEO
        if (movie_limit_raw_enabled() && duration) apply=1;
#endif
        if (apply) {
            if (duration>ML_STOCK_MS) extended=duration;
            ML_WORD(config+0x5c)=duration;
            ML_WORD(parent+0x5c)=duration;
        }
    }
    ML_CALL(ML_RECORD_NATIVE,void,z62_u32)(events);
    z62_u32 budget=ML_WORD(0xc18117ecu);
    if (extended && ML_WORD(config+0x70)==1 && ML_BYTE(0xc18117a8u)==1 &&
        (budget==3596 || budget==3749)) {
        const z62_u32 format=0xc1f59958u;
        z62_u32 numerator=ML_WORD(format+4),denominator=ML_WORD(format+8);
        z62_u32 chunk=*(volatile unsigned short *)(format+0x12);
        if (numerator && denominator && chunk) {
            typedef unsigned long long u64;
            u64 divisor=(u64)denominator*chunk*1000u;
            u64 dividend=(u64)(extended+1000u)*numerator+divisor-1;
            u64 frames=ML_CALL(0x10439580u,u64,u64,u64)(dividend,divisor);
            if (frames>budget && frames<=0xffffffffu) ML_WORD(0xc18117ecu)=(z62_u32)frames;
        }
    }
}

static void movie_limit_ui(z62_u32 events)
{
    ML_CALL(ML_UI_NATIVE,void,z62_u32)(events);
    if (ML_BYTE(0xc188ab6au)) return;
    ML_CALL(0x1035d1c1u,void,z62_u32)(0xc188ab70u);
    const z62_u32 configs[2]={0xc296e2a0u,0xc296e658u};
    z62_u32 changed=0;
    for (z62_u32 i=0;i<2;++i) {
        z62_u32 config=configs[i];
        if (ML_WORD(config+0xd0)!=ML_STOCK_MS) continue;
        z62_u32 duration=movie_limit_capacity(config);
        if (duration<=ML_STOCK_MS) {
#if Z62_RAW12_VIDEO
            if (!movie_limit_raw_enabled() || !duration) continue;
#else
            continue;
#endif
        }
        if (duration>ML_DISPLAY_MAX_MS) duration=ML_DISPLAY_MAX_MS;
        ML_WORD(config+0xd0)=duration;
        changed|=1u<<i;
    }
    if (changed&1u)
        ML_CALL(0x10459921u,void,z62_u32)(configs[0]);
    ML_CALL(0x1035d1bbu,void,z62_u32)(0xc188ab70u);
    if ((changed&2u) && ML_BYTE(0xc188ab69u))
        ML_CALL(0x1045a253u,void,void)();
}

static z62_u32 movie_limit_ready(void)
{
    return ML_WORD(ML_UI_SLOT)==ML_UI_NATIVE && ML_WORD(ML_RECORD_SLOT)==ML_RECORD_NATIVE;
}

static void movie_limit_install(void)
{
    __asm__ volatile("dmb sy" ::: "memory");
    ML_WORD(ML_RECORD_SLOT)=(z62_u32)movie_limit_record;
    ML_WORD(ML_UI_SLOT)=(z62_u32)movie_limit_ui;
}
#endif
