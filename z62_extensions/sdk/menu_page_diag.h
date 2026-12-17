/* SPDX-License-Identifier: MIT */
#ifndef Z62_MENU_PAGE_DIAG_H
#define Z62_MENU_PAGE_DIAG_H
#include "z62.h"

#define MPD_CALL(address, result, ...) ((result (*)(__VA_ARGS__))(address))
#define MPD_MAGIC 0x3144504du
#define MPD_SAMPLES 60u
#define MPD_TICK 0x04266008u

struct mpd_record {
    z62_u32 tick;
    unsigned short values[8];
    z62_u32 reserved[3];
};

struct mpd_report {
    z62_u32 magic, version, bytes, sample_count, table_address, period_ticks;
    z62_u32 write_result, close_result, volume, file_index;
    z62_u32 reserved[6];
    struct mpd_record records[MPD_SAMPLES];
};

static z62_u32 mpd_task[8];
static _Alignas(4) unsigned char mpd_task_descriptor[28];
static struct mpd_report mpd_report;
static volatile z62_u32 mpd_done;

static z62_u32 mpd_exists(const char *path)
{
    z62_u32 file_info[10];
    for(z62_u32 i=0;i<10;++i) file_info[i]=0;
    MPD_CALL(0x104d67a5u,void,z62_u32 *,const char *)(file_info,path);
    z62_u32 result=MPD_CALL(0x104d67a9u,z62_u32,z62_u32 *,z62_u32,z62_u32)(file_info,0,0);
    if(result!=0x043a0080u) return 0;
    MPD_CALL(0x104d6835u,z62_u32,z62_u32 *)(file_info);
    return 1;
}

static int mpd_open_unique(char *path,z62_u32 *volume_out,z62_u32 *index_out)
{
    for(z62_u32 index=0;index<1000u;++index) {
        path[6]=(char)('0'+index/100u);
        path[7]=(char)('0'+index/10u%10u);
        path[8]=(char)('0'+index%10u);
        char result_path[16];
        for(z62_u32 i=0;i<sizeof(result_path);++i) result_path[i]=path[i];
        result_path[12]='S';
        for(z62_u32 volume=0;volume<2u;++volume) {
            path[0]=result_path[0]=volume ? 'A' : 'B';
            if(mpd_exists(path) || mpd_exists(result_path)) continue;
            int file=MPD_CALL(0x105c1897u,int,const char *,z62_u32)(path,0);
            if(file>=0) {
                *volume_out=volume ? 'A' : 'B';
                *index_out=index;
                return file;
            }
        }
    }
    return -1;
}

static z62_u32 mpd_write(int file,const void *buffer,z62_u32 size)
{
    z62_u32 offset=0;
    while(offset<size) {
        z62_u32 count=size-offset;
        if(count>65536u) count=65536u;
        z62_u32 actual=0;
        struct { z62_u32 kind; const void *buffer; z62_u32 capacity; } request={1,(const unsigned char *)buffer+offset,count};
        MPD_CALL(0x1034bdadu,void,void *,z62_u32)((void *)((const unsigned char *)buffer+offset),count);
        z62_u32 result=MPD_CALL(0x105c17e5u,z62_u32,int,void *,z62_u32,z62_u32 *)(file,&request,count,&actual);
        if(result || actual!=count) return result ? result : 1u;
        offset+=actual;
    }
    return 0;
}

static void mpd_worker(void *ignored)
{
    (void)ignored;
    volatile const unsigned short *table=(volatile const unsigned short *)0xc2033520u;
    mpd_report.magic=MPD_MAGIC;
    mpd_report.version=1;
    mpd_report.bytes=sizeof(mpd_report);
    mpd_report.sample_count=MPD_SAMPLES;
    mpd_report.table_address=0xc2033520u;
    for(z62_u32 i=0;i<MPD_SAMPLES;++i) {
        MPD_CALL(0x103dec95u,void,z62_u32)(1000u);
        mpd_report.records[i].tick=*(volatile z62_u32 *)MPD_TICK;
        for(z62_u32 j=0;j<8u;++j) mpd_report.records[i].values[j]=table[j];
    }

    char path[16]={'B',':','\\','M','P','D','0','0','0','.','R','S','T',0,0};
    char result_path[16]={'B',':','\\','M','P','D','0','0','0','.','R','S','S',0,0};
    z62_u32 volume=0,index=0;
    int file=mpd_open_unique(path,&volume,&index);
    if(file>=0) {
        mpd_report.volume=volume;
        mpd_report.file_index=index;
        z62_u32 write_result=mpd_write(file,&mpd_report,sizeof(mpd_report));
        z62_u32 close_result=MPD_CALL(0x105c1749u,z62_u32,int)(file);
        result_path[0]=(char)volume;
        int result_file=MPD_CALL(0x105c1897u,int,const char *,z62_u32)(result_path,0);
        if(result_file>=0) {
            z62_u32 result[4]={MPD_MAGIC,write_result,close_result,sizeof(mpd_report)};
            mpd_write(result_file,result,sizeof(result));
            MPD_CALL(0x105c1749u,z62_u32,int)(result_file);
        }
    }
    __asm__ volatile("dmb sy" ::: "memory");
    mpd_done=1;
    for(;;) MPD_CALL(0x103dec95u,void,z62_u32)(1000u);
}

static z62_u32 menu_page_diag_install(void)
{
    const unsigned char *original=(const unsigned char *)MPD_CALL(0x103d655bu,z62_u32,z62_u32)(0x10005u);
    for(z62_u32 i=0;i<sizeof(mpd_task_descriptor);++i) mpd_task_descriptor[i]=original[i];
    mpd_task_descriptor[0]=1;
    *(z62_u32 *)(mpd_task_descriptor+8)=8192;
    *(unsigned short *)(mpd_task_descriptor+26)=0;
    if(MPD_CALL(0x103debc7u,int,void *,void (*)(void *),void *)(mpd_task,mpd_worker,mpd_task_descriptor)) return 1;
    if((int)mpd_task[0]<=0) return 2;
    if(MPD_CALL(0x1035c987u,int,void *)(mpd_task)) return 3;
    return 0;
}
#endif
