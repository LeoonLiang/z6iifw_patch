/* SPDX-License-Identifier: MIT */
#ifndef Z62_WRITE_ZRV_BENCH_H
#define Z62_WRITE_ZRV_BENCH_H

#if Z62_RAW12_WRITE_ZRV_BENCH
#ifndef Z62_RAW12_WRITE_ZRV_BENCH_VIDEO
#define Z62_RAW12_WRITE_ZRV_BENCH_VIDEO 0
#endif
#ifndef Z62_RAW12_WRITE_ZRV_BENCH_DIRECT
#define Z62_RAW12_WRITE_ZRV_BENCH_DIRECT 0
#endif
#ifndef Z62_RAW12_BENCH_VOLUME
#define Z62_RAW12_BENCH_VOLUME 65
#endif

#define WZ_ABORT 0x00574241u
#define WZ_TICK 0x04266008u
#define WZ_CASES 4u
#define WZ_RECORD_WORDS 32u
#define WZ_MAGIC 0x31525a57u
#define WZ_VERSION 1u
#define WZ_FRAME_BYTES 1572864u
#define WZ_PAGE_BYTES 4096u
#define WZ_FRAME_PERIOD 800000u

static z62_u32 write_zrv_done;
static z62_u32 write_zrv_wait;
static z62_u32 write_zrv_next_name;
static z62_u32 write_zrv_status_next_name;
static void *write_zrv_allocation;
static _Alignas(64) z62_u32 write_zrv_records[WZ_CASES][WZ_RECORD_WORDS];
static const z62_u32 write_zrv_pattern[14]={
    0xab36adffu,0xaa1a9a9au,0x9b353aaau,0xd69ab6b6u,0x5a96199au,0x9a9a9ad5u,
    0xb5d736b5u,0xaaaaaaaau,0xb5d6aa9au,0xdaba9d1au,0x96b5b6a6u,0x2a5a9a95u,
    0x2eae9695u,0x00b95a9au
};

static int write_zrv_open_unique(z62_u32 forced_volume)
{
    char path[16]={'A',':','\\','W','Z','B','0','0','0','.','B','I','N',0,0,0};
    z62_u32 start=write_zrv_next_name;
    for(z62_u32 n=0;n<1000;++n) {
        z62_u32 index=(start+n)%1000u;
        path[7]=(char)('0'+index/100);
        path[8]=(char)('0'+index/10%10);
        path[9]=(char)('0'+index%10);
        for(z62_u32 volume=0;volume<2u;++volume) {
            if(forced_volume) {
                if(volume) break;
                path[0]=(char)forced_volume;
            } else {
                path[0]=volume ? 'B' : 'A';
            }
            if(raw12_export_exists(path)) continue;
            int file=RH_CALL(0x105c1897,int,const char *,z62_u32)(path,0);
            if(file<0) continue;
            write_zrv_next_name=index+1u;
            return file;
        }
    }
    return -1;
}

static int write_zrv_status_open_unique(void)
{
    char path[16]={'A',':','\\','W','Z','S','0','0','0','.','B','I','N',0,0,0};
    z62_u32 start=write_zrv_status_next_name;
    for(z62_u32 n=0;n<1000;++n) {
        z62_u32 index=(start+n)%1000u;
        path[7]=(char)('0'+index/100);
        path[8]=(char)('0'+index/10%10);
        path[9]=(char)('0'+index%10);
        for(z62_u32 volume=0;volume<2u;++volume) {
            path[0]=volume ? 'B' : 'A';
            if(raw12_export_exists(path)) continue;
            int file=RH_CALL(0x105c1897,int,const char *,z62_u32)(path,0);
            if(file<0) continue;
            write_zrv_status_next_name=index+1u;
            return file;
        }
    }
    return -1;
}

static int write_zrv_pattern_big(z62_u32 record)
{
    return (int)((write_zrv_pattern[record>>5]>>(record&31u))&1u);
}

static void write_zrv_status(z62_u32 stage,z62_u32 completed,z62_u32 failed,
                             z62_u32 bench_start,z62_u32 bench_end)
{
    _Alignas(64) z62_u32 data[32];
    for(z62_u32 i=0;i<32u;++i) data[i]=0;
    z62_u32 total_bytes=0,write_calls=0,clean_ticks=0,write_ticks=0,data_ticks=0;
    for(z62_u32 i=0;i<WZ_CASES;++i) {
        z62_u32 *record=write_zrv_records[i];
        total_bytes+=record[7];
        data_ticks+=record[14];
        write_ticks+=record[16];
        clean_ticks+=record[15];
        write_calls+=record[6];
    }
    data[0]=WZ_MAGIC;
    data[1]=WZ_VERSION;
    data[2]=stage;
    data[3]=completed;
    data[4]=failed;
    data[5]=WZ_CASES;
    data[6]=48000000u;
    data[7]=(z62_u32)write_zrv_allocation;
    data[8]=Z62_RAW12_BENCH_VOLUME;
    data[9]=total_bytes;
    data[10]=write_calls;
    data[11]=clean_ticks;
    data[12]=write_ticks;
    data[13]=data_ticks;
    data[14]=bench_start;
    data[15]=bench_end;
    data[16]=WZ_FRAME_BYTES;
    data[17]=WZ_PAGE_BYTES;
    data[31]=~WZ_MAGIC;
    int file=write_zrv_status_open_unique();
    if(file<0) return;
    raw12_export_write(file,data,sizeof(data));
    raw12_export_write(file,write_zrv_records,sizeof(write_zrv_records));
    RH_CALL(0x105c1749,z62_u32,int)(file);
}

static z62_u32 write_zrv_one(int file,unsigned char *data,z62_u32 count,
                             z62_u32 *clean_ticks,z62_u32 *write_ticks,
                             z62_u32 *max_clean,z62_u32 *first_write,int *have_first)
{
    z62_u32 clean_start=RH_WORD(WZ_TICK);
    RH_CALL(0x1034bdad,void,void *,z62_u32)(data,count);
    z62_u32 clean=RH_WORD(WZ_TICK)-clean_start;
    *clean_ticks+=clean;
    if(clean>*max_clean) *max_clean=clean;
    z62_u32 actual=0;
    z62_u32 write_start=RH_WORD(WZ_TICK);
#if Z62_RAW12_WRITE_ZRV_BENCH_DIRECT
    z62_u32 result=RH_CALL(0x104739c9,z62_u32,int,const void *,z62_u32,z62_u32 *)(file,data,count,&actual);
#else
    struct { z62_u32 kind; void *buffer; z62_u32 capacity; } request={1,data,count};
    z62_u32 result=RH_CALL(0x105c17e5,z62_u32,int,void *,z62_u32,z62_u32 *)(file,&request,count,&actual);
#endif
    z62_u32 elapsed=RH_WORD(WZ_TICK)-write_start;
    *write_ticks+=elapsed;
    if(!*have_first) { *first_write=elapsed; *have_first=1; }
    return result || actual!=count ? (result ? result : 1u) : 0u;
}

static void write_zrv_run_case(z62_u32 index,z62_u32 kind,z62_u32 big_bytes,z62_u32 small_bytes,
                               z62_u32 planned_big,z62_u32 planned_small,
                               unsigned char *buffer,z62_u32 *stage,z62_u32 *completed,z62_u32 *failed,
                               z62_u32 bench_start)
{
    z62_u32 *record=write_zrv_records[index];
    record[0]=index;
    record[1]=kind;
    record[2]=big_bytes;
    record[3]=small_bytes;
    record[4]=planned_big;
    record[5]=planned_small;
    record[8]=Z62_RAW12_BENCH_VOLUME;
    record[19]=record[23]=0xffffffffu;
    record[29]=RH_WORD(WZ_TICK);
    int file=write_zrv_open_unique(Z62_RAW12_BENCH_VOLUME);
    record[9]=(z62_u32)file;
    if(file<0) {
        *stage=2;
        ++*failed;
        record[30]=RH_WORD(WZ_TICK);
        write_zrv_status(*stage,*completed,*failed,bench_start,RH_WORD(WZ_TICK));
        return;
    }
    record[12]=RH_WORD(WZ_TICK)-record[29];
    z62_u32 clean_sum=0,write_sum=0,max_clean=0,first_write=0;
    int have_first=0;
    z62_u32 big_calls=0,big_sum=0,big_min=0xffffffffu,big_max=0,big_over=0;
    z62_u32 small_calls=0,small_sum=0,small_min=0xffffffffu,small_max=0,small_over=0;
    z62_u32 written=0,calls=0,result=0;
    z62_u32 loop_start=RH_WORD(WZ_TICK);
    z62_u32 total_records=planned_big+planned_small;
    if(kind==2u) total_records=440u;
    for(z62_u32 call=0;call<total_records;++call) {
#if Z62_RAW12_WRITE_ZRV_BENCH_VIDEO
        if(RH_BYTE(RH_MOVIE_ACTIVE)!=1) { result=WZ_ABORT; break; }
#else
        if(RH_BYTE(RH_MOVIE_ACTIVE)==1) { result=WZ_ABORT; break; }
#endif
        int is_big=1;
        z62_u32 count=big_bytes;
        if(kind==2u) {
            is_big=write_zrv_pattern_big(call);
            count=is_big ? big_bytes : small_bytes;
        } else if(kind==0u || kind==1u || kind==3u) {
            is_big=1;
        }
        if(kind==2u && (is_big ? big_calls>=planned_big : small_calls>=planned_small)) continue;
        unsigned char *data=buffer+(call&3u)*(2u<<20);
        z62_u32 clean_this=0,write_this=0;
        z62_u32 rc=write_zrv_one(file,data,count,&clean_this,&write_this,&max_clean,&first_write,&have_first);
        clean_sum+=clean_this;
        write_sum+=write_this;
        ++calls;
        if(is_big) {
            ++big_calls; big_sum+=write_this;
            if(write_this<big_min) big_min=write_this;
            if(write_this>big_max) big_max=write_this;
            if(write_this>WZ_FRAME_PERIOD) ++big_over;
        } else {
            ++small_calls; small_sum+=write_this;
            if(write_this<small_min) small_min=write_this;
            if(write_this>small_max) small_max=write_this;
            if(write_this>WZ_FRAME_PERIOD) ++small_over;
        }
        if(rc) { result=rc; break; }
        written+=count;
    }
    z62_u32 loop_end=RH_WORD(WZ_TICK);
    z62_u32 close_start=RH_WORD(WZ_TICK);
    z62_u32 closed=RH_CALL(0x105c1749,z62_u32,int)(file);
    z62_u32 close_end=RH_WORD(WZ_TICK);
    record[6]=calls;
    record[7]=written;
    record[10]=closed;
    record[11]=result;
    record[13]=close_end-close_start;
    record[14]=loop_end-loop_start;
    record[15]=clean_sum;
    record[16]=write_sum;
    record[17]=big_calls;
    record[18]=big_sum;
    record[19]=big_min;
    record[20]=big_max;
    record[21]=small_calls;
    record[22]=small_sum;
    record[23]=small_min;
    record[24]=small_max;
    record[25]=big_over;
    record[26]=small_over;
    record[27]=first_write;
    record[28]=max_clean;
    record[30]=close_end;
    if(result==WZ_ABORT) {
        *stage=5;
        ++*failed;
    } else if(result) {
        if(!*stage) *stage=3;
        ++*failed;
    } else if(closed) {
        if(!*stage) *stage=4;
        ++*failed;
    } else {
        ++*completed;
    }
    write_zrv_status(*stage,*completed,*failed,bench_start,RH_WORD(WZ_TICK));
}

static void write_zrv_bench_step(void)
{
    if(write_zrv_done) return;
#if Z62_RAW12_WRITE_ZRV_BENCH_VIDEO
    if(RH_BYTE(RH_MOVIE_ACTIVE)!=1) {
        write_zrv_wait=0;
        return;
    }
    if(++write_zrv_wait<20) return;
#else
    if(RH_BYTE(RH_MOVIE_ACTIVE)==1) {
        write_zrv_wait=0;
        return;
    }
    if(++write_zrv_wait<500) return;
#endif
    write_zrv_done=1;
    z62_u32 bench_start=RH_WORD(WZ_TICK);
    write_zrv_allocation=RH_CALL(0x1034c1f1,void *,z62_u32,z62_u32)((8u<<20)+63u,0);
    if(!write_zrv_allocation) {
        write_zrv_status(1,0,0,bench_start,RH_WORD(WZ_TICK));
        return;
    }
    unsigned char *buffer=(unsigned char *)(((z62_u32)write_zrv_allocation+63u)&~63u);
    for(z62_u32 i=0;i<(8u<<20)/4u;++i)
        ((z62_u32 *)buffer)[i]=(i&((1u<<20)/4u-1u))*0x9e3779b9u;
    z62_u32 stage=0,completed=0,failed=0;
    write_zrv_run_case(0,0u,2u<<20,0u,32u,0u,buffer,&stage,&completed,&failed,bench_start);
#if !Z62_RAW12_WRITE_ZRV_BENCH_VIDEO
    write_zrv_run_case(1,1u,WZ_FRAME_BYTES,0u,240u,0u,buffer,&stage,&completed,&failed,bench_start);
#endif
    write_zrv_run_case(2,2u,WZ_FRAME_BYTES,WZ_PAGE_BYTES,240u,200u,buffer,&stage,&completed,&failed,bench_start);
#if !Z62_RAW12_WRITE_ZRV_BENCH_VIDEO
    write_zrv_run_case(3,3u,WZ_FRAME_BYTES+WZ_PAGE_BYTES,0u,240u,0u,buffer,&stage,&completed,&failed,bench_start);
#endif
    RH_CALL(0x1034c23f,void,void *)(write_zrv_allocation);
    write_zrv_allocation=0;
}
#endif
#endif
