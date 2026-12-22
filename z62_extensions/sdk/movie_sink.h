/* SPDX-License-Identifier: MIT */
#ifndef Z62_MOVIE_SINK_H
#define Z62_MOVIE_SINK_H
#include "raw12_config.h"

#define MS_CALLBACKS 0xc1f2d598u
#define MS_OPEN_RETURN 0x1053995eu
#define MS_SINK_HANDLE 0x5a360001u
#define MS_CALL(a,r,...) ((r (*)(__VA_ARGS__))(a))

static const z62_u32 ms_original[6]={
    0x105b091fu,0x105b08d5u,0x105b088bu,0x105b083fu,0x105b07f5u,0x105b07d1u
};
static volatile z62_u32 ms_enabled;
static z62_u32 ms_installed;
static z62_u32 ms_discarded_bytes;
static z62_u32 ms_opens;

static z62_u32 ms_want(void)
{
    return z62_raw12_suppress_mov() &&
           z62_user_config_get(Z62_RAW12_CONFIG_KEY,1u);
}

static int ms_open(const void *context,z62_u32 mode)
{
    const z62_u32 caller=(z62_u32)__builtin_return_address(0)&~1u;
    if(caller==MS_OPEN_RETURN && mode==1u && ms_want()) {
        ++ms_opens;
        return (int)MS_SINK_HANDLE;
    }
    return MS_CALL(ms_original[0],int,const void *,z62_u32)(context,mode);
}

static int ms_close(int handle)
{
    if(handle==(int)MS_SINK_HANDLE) return 0;
    return MS_CALL(ms_original[1],int,int)(handle);
}

static int ms_write(int handle,const void *data,z62_u32 bytes,z62_u32 *actual)
{
    if(handle!=(int)MS_SINK_HANDLE)
        return MS_CALL(ms_original[3],int,int,const void *,z62_u32,z62_u32 *)(handle,data,bytes,actual);
    if(actual) *actual=bytes;
    ms_discarded_bytes+=bytes;
    return 0;
}

static int ms_seek(int handle,long long offset,z62_u32 origin)
{
    if(handle!=(int)MS_SINK_HANDLE)
        return MS_CALL(ms_original[4],int,int,long long,z62_u32)(handle,offset,origin);
    return 0;
}

static int ms_flush(int handle)
{
    if(handle!=(int)MS_SINK_HANDLE) return MS_CALL(ms_original[5],int,int)(handle);
    return handle;
}

static z62_u32 movie_sink_install(void)
{
    if(ms_installed) return 0;
    volatile z62_u32 *slots=(volatile z62_u32 *)MS_CALLBACKS;
    for(z62_u32 i=0;i<6u;++i)
        if(slots[i]!=ms_original[i]) return 1;
    slots[1]=(z62_u32)ms_close;
    slots[3]=(z62_u32)ms_write;
    slots[4]=(z62_u32)ms_seek;
    slots[5]=(z62_u32)ms_flush;
    slots[0]=(z62_u32)ms_open;
    __asm__ volatile("dmb sy" ::: "memory");
    ms_installed=1;
    return 0;
}

static void movie_sink_refresh(void)
{
    z62_u32 enabled=ms_want();
    if(enabled && !ms_installed) movie_sink_install();
    ms_enabled=enabled ? 1u : 0u;
    __asm__ volatile("dmb sy" ::: "memory");
}
#endif
