/* SPDX-License-Identifier: MIT */
#ifndef Z62_WRITE_ZRV_DUAL_BENCH_H
#define Z62_WRITE_ZRV_DUAL_BENCH_H

#if Z62_RAW12_WRITE_ZRV_BENCH_DUAL
#define WDB_MAGIC 0x31534457u
#define WDB_FRAME_BYTES 1900000u
#define WDB_FRAMES 240u
#define WDB_TICK 0x04266008u
#define WDB_RESULT_WORDS 32u
#define WDB_TASK_WORDS (16u+2u*WDB_RESULT_WORDS)

struct wdb_result {
    z62_u32 opened,completed,aborted,failed,bytes,calls;
    z62_u32 sum_ticks,max_ticks,over_ticks,clean_ticks,loop_ticks;
    z62_u32 result,close_ticks,close_result;
    z62_u32 reserved[WDB_RESULT_WORDS-14u];
};

static struct wdb_result wdb_results[2];
static z62_u32 wdb_status_data[WDB_TASK_WORDS];
static z62_u32 wdb_task[8];
static _Alignas(4) unsigned char wdb_descriptor[28];
static volatile z62_u32 wdb_go;
static volatile z62_u32 wdb_done;
static z62_u32 wdb_status_written;
static z62_u32 wdb_wait;

static int wdb_open_unique(char prefix,z62_u32 volume)
{
    char path[16]={'A',':','\\','W','Z','D','0','0','0','.','B','I','N',0};
    path[0]=volume ? 'B' : 'A';
    path[5]=prefix;
    for(z62_u32 n=0;n<1000u;++n) {
        path[6]=(char)('0'+n/100u);
        path[7]=(char)('0'+n/10u%10u);
        path[8]=(char)('0'+n%10u);
        if(raw12_export_exists(path)) continue;
        int file=RH_CALL(0x105c1897,int,const char *,z62_u32)(path,0);
        if(file>=0) return file;
    }
    return -1;
}

static void wdb_write_status(void)
{
    z62_u32 *data=wdb_status_data;
    for(z62_u32 i=0;i<WDB_TASK_WORDS;++i) data[i]=0;
    data[0]=WDB_MAGIC;
    data[1]=1u;
    data[2]=48000000u;
    data[3]=WDB_FRAME_BYTES;
    data[4]=WDB_FRAMES;
    data[5]=wdb_results[0].completed;
    data[6]=wdb_results[1].completed;
    data[7]=(wdb_results[0].failed?1u:0u)|(wdb_results[1].failed?2u:0u)|
            (wdb_results[0].aborted?4u:0u)|(wdb_results[1].aborted?8u:0u);
    for(z62_u32 w=0;w<2u;++w) {
        z62_u32 *dst=data+16u+w*WDB_RESULT_WORDS;
        const z62_u32 *src=(const z62_u32 *)&wdb_results[w];
        for(z62_u32 i=0;i<WDB_RESULT_WORDS;++i) dst[i]=src[i];
    }
    int file=wdb_open_unique('S',0u);
    if(file<0) return;
    raw12_export_write(file,data,sizeof(wdb_status_data));
    RH_CALL(0x105c1749,z62_u32,int)(file);
    wdb_status_written=1;
}

static void wdb_run(unsigned writer)
{
    struct wdb_result *res=&wdb_results[writer];
    for(z62_u32 i=0;i<WDB_RESULT_WORDS;++i) ((z62_u32 *)res)[i]=0;
    unsigned char *allocation=RH_CALL(0x1034c1f1,void *,z62_u32,z62_u32)((2u<<20)+63u,0);
    if(!allocation) {
        res->failed=1;
        res->result=1;
        goto complete;
    }
    unsigned char *buffer=(unsigned char *)(((z62_u32)allocation+63u)&~63u);
    for(z62_u32 i=0;i<WDB_FRAME_BYTES/4u;++i)
        ((z62_u32 *)buffer)[i]=(i*0x9e3779b9u) ^ (writer ? 0x55555555u : 0xaaaaaaaaau);
    int file=wdb_open_unique(writer ? 'F' : 'D',0u);
    res->opened=file>=0 ? 1u : 0u;
    if(file<0) {
        res->failed=1;
        res->result=2;
        RH_CALL(0x1034c23f,void,void *)(allocation);
        goto complete;
    }
    z62_u32 loop_start=RH_WORD(WDB_TICK);
    for(z62_u32 n=0;n<WDB_FRAMES;++n) {
        if(RH_BYTE(RH_MOVIE_ACTIVE)!=1u) {
            res->aborted=1;
            break;
        }
        z62_u32 clean_start=RH_WORD(WDB_TICK);
        RH_CALL(0x1034bdad,void,void *,z62_u32)(buffer,WDB_FRAME_BYTES);
        res->clean_ticks+=RH_WORD(WDB_TICK)-clean_start;
        z62_u32 actual=0;
        z62_u32 start=RH_WORD(WDB_TICK);
        struct { z62_u32 kind; void *buffer; z62_u32 capacity; } request={1,buffer,WDB_FRAME_BYTES};
        if(writer==0u) {
            res->result=RH_CALL(0x104739c9,z62_u32,int,const void *,z62_u32,z62_u32 *)(file,buffer,WDB_FRAME_BYTES,&actual);
        } else {
            res->result=RH_CALL(0x105c17e5,z62_u32,int,void *,z62_u32,z62_u32 *)(file,&request,WDB_FRAME_BYTES,&actual);
        }
        z62_u32 elapsed=RH_WORD(WDB_TICK)-start;
        res->sum_ticks+=elapsed;
        if(elapsed>res->max_ticks) res->max_ticks=elapsed;
        if(elapsed>800000u) ++res->over_ticks;
        ++res->calls;
        if(res->result || actual!=WDB_FRAME_BYTES) {
            res->failed=1;
            break;
        }
        res->bytes+=actual;
        ++res->completed;
    }
    res->loop_ticks=RH_WORD(WDB_TICK)-loop_start;
    z62_u32 close_start=RH_WORD(WDB_TICK);
    res->close_result=RH_CALL(0x105c1749,z62_u32,int)(file);
    res->close_ticks=RH_WORD(WDB_TICK)-close_start;
    RH_CALL(0x1034c23f,void,void *)(allocation);
complete:
    __asm__ volatile("dmb sy" ::: "memory");
    if(__atomic_add_fetch(&wdb_done,1u,__ATOMIC_ACQ_REL)==2u && !wdb_status_written)
        wdb_write_status();
}

static void wdb_worker(void *ignored)
{
    (void)ignored;
    while(!wdb_go) RH_CALL(0x103dec95,void,z62_u32)(1);
    wdb_run(1u);
    for(;;) RH_CALL(0x103dec95,void,z62_u32)(1000);
}

static void wdb_step(void)
{
    if(wdb_done) return;
    if(wdb_go) return;
    if(RH_BYTE(RH_MOVIE_ACTIVE)!=1) {
        wdb_wait=0;
        return;
    }
    if(++wdb_wait<20) return;
    wdb_go=1;
    __asm__ volatile("dmb sy" ::: "memory");
    wdb_run(0u);
}
#endif
#endif
