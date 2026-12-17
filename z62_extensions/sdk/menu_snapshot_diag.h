/* SPDX-License-Identifier: MIT */
#ifndef Z62_MENU_SNAPSHOT_DIAG_H
#define Z62_MENU_SNAPSHOT_DIAG_H
#include "z62.h"

#define MSD_CALL(address, result, ...) ((result (*)(__VA_ARGS__))(address))
#define MSD_MAGIC 0x3144534du
#define MSD_SAMPLES 60u
#define MSD_CURRENT_GLOBAL 0xc181c598u
#define MSD_SETUP_PAGE 0xb2bbc6c8u
#define MSD_SETUP_HEADER 0xc1853e24u
#define MSD_INDEX_TABLE 0xc2033520u

struct msd_record {
    z62_u32 tick, current_global;
    z62_u32 setup_page[11];
    z62_u32 setup_header[6];
    unsigned short index_table[8];
};
struct msd_report {
    z62_u32 magic, version, bytes, sample_count;
    z62_u32 current_global_address, setup_page_address, setup_header_address, index_table_address;
    z62_u32 write_result, close_result, volume, file_index;
    z62_u32 reserved[4];
    struct msd_record records[MSD_SAMPLES];
};

_Static_assert(sizeof(struct msd_record)==92u,"MSD record size");
_Static_assert(sizeof(struct msd_report)==64u+MSD_SAMPLES*92u,"MSD report size");
static z62_u32 msd_task[8];
static _Alignas(4) unsigned char msd_task_descriptor[28];
static struct msd_report msd_report;

static z62_u32 msd_exists(const char *path)
{
    z62_u32 file_info[10];
    for(z62_u32 i=0;i<10u;++i) file_info[i]=0;
    MSD_CALL(0x104d67a5u,void,z62_u32 *,const char *)(file_info,path);
    z62_u32 result=MSD_CALL(0x104d67a9u,z62_u32,z62_u32 *,z62_u32,z62_u32)(file_info,0,0);
    if(result!=0x043a0080u) return 0;
    MSD_CALL(0x104d6835u,z62_u32,z62_u32 *)(file_info);
    return 1;
}

static int msd_open_unique(char *path,z62_u32 *volume_out,z62_u32 *index_out)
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
            if(msd_exists(path) || msd_exists(result_path)) continue;
            int file=MSD_CALL(0x105c1897u,int,const char *,z62_u32)(path,0);
            if(file>=0) {
                *volume_out=volume ? 'A' : 'B';
                *index_out=index;
                return file;
            }
        }
    }
    return -1;
}

static z62_u32 msd_write(int file,const void *buffer,z62_u32 size)
{
    z62_u32 offset=0;
    while(offset<size) {
        z62_u32 actual=0;
        z62_u32 count=size-offset;
        struct { z62_u32 kind; const void *buffer; z62_u32 capacity; } request={1,(const unsigned char *)buffer+offset,count};
        MSD_CALL(0x1034bdadu,void,void *,z62_u32)((void *)((const unsigned char *)buffer+offset),count);
        z62_u32 result=MSD_CALL(0x105c17e5u,z62_u32,int,void *,z62_u32,z62_u32 *)(file,&request,count,&actual);
        if(result || actual!=count) return result ? result : 1u;
        offset+=actual;
    }
    return 0;
}

static void msd_worker(void *ignored)
{
    (void)ignored;
    msd_report.magic=MSD_MAGIC;
    msd_report.version=1;
    msd_report.bytes=sizeof(msd_report);
    msd_report.sample_count=MSD_SAMPLES;
    msd_report.current_global_address=MSD_CURRENT_GLOBAL;
    msd_report.setup_page_address=MSD_SETUP_PAGE;
    msd_report.setup_header_address=MSD_SETUP_HEADER;
    msd_report.index_table_address=MSD_INDEX_TABLE;
    for(z62_u32 i=0;i<MSD_SAMPLES;++i) {
        MSD_CALL(0x103dec95u,void,z62_u32)(1000u);
        struct msd_record *record=&msd_report.records[i];
        record->tick=*(volatile const z62_u32 *)0x04266008u;
        record->current_global=*(volatile const z62_u32 *)MSD_CURRENT_GLOBAL;
        for(z62_u32 j=0;j<11u;++j)
            record->setup_page[j]=((volatile const z62_u32 *)MSD_SETUP_PAGE)[j];
        for(z62_u32 j=0;j<6u;++j)
            record->setup_header[j]=((volatile const z62_u32 *)MSD_SETUP_HEADER)[j];
        for(z62_u32 j=0;j<8u;++j)
            record->index_table[j]=((volatile const unsigned short *)MSD_INDEX_TABLE)[j];
    }
    char path[16]={'B',':','\\','M','S','D','0','0','0','.','R','S','T',0,0};
    char result_path[16]={'B',':','\\','M','S','D','0','0','0','.','R','S','S',0,0};
    z62_u32 volume=0,index=0;
    int file=msd_open_unique(path,&volume,&index);
    if(file>=0) {
        msd_report.volume=volume;
        msd_report.file_index=index;
        z62_u32 write_result=msd_write(file,&msd_report,sizeof(msd_report));
        z62_u32 close_result=MSD_CALL(0x105c1749u,z62_u32,int)(file);
        result_path[0]=(char)volume;
        result_path[6]=path[6];
        result_path[7]=path[7];
        result_path[8]=path[8];
        int result_file=MSD_CALL(0x105c1897u,int,const char *,z62_u32)(result_path,0);
        if(result_file>=0) {
            z62_u32 result[4]={MSD_MAGIC,write_result,close_result,sizeof(msd_report)};
            msd_write(result_file,result,sizeof(result));
            MSD_CALL(0x105c1749u,z62_u32,int)(result_file);
        }
    }
    for(;;) MSD_CALL(0x103dec95u,void,z62_u32)(1000u);
}

static z62_u32 menu_snapshot_diag_install(void)
{
    const unsigned char *original=(const unsigned char *)MSD_CALL(0x103d655bu,z62_u32,z62_u32)(0x10005u);
    for(z62_u32 i=0;i<sizeof(msd_task_descriptor);++i) msd_task_descriptor[i]=original[i];
    msd_task_descriptor[0]=1;
    *(z62_u32 *)(msd_task_descriptor+8)=8192;
    *(unsigned short *)(msd_task_descriptor+26)=0;
    if(MSD_CALL(0x103debc7u,int,void *,void (*)(void *),void *)(msd_task,msd_worker,msd_task_descriptor)) return 1;
    if((int)msd_task[0]<=0) return 2;
    if(MSD_CALL(0x1035c987u,int,void *)(msd_task)) return 3;
    return 0;
}
#endif
