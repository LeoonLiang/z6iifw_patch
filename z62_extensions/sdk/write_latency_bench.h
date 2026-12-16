/* SPDX-License-Identifier: MIT */
#ifndef Z62_WRITE_LATENCY_BENCH_H
#define Z62_WRITE_LATENCY_BENCH_H

#if Z62_RAW12_WRITE_LATENCY_BENCH
#ifndef Z62_RAW12_BENCH_VOLUME
#define Z62_RAW12_BENCH_VOLUME 0
#endif

#define LB_ABORT 0x00574241u
#define LB_TICK 0x04266008u
#define LB_CASES 7u
#define LB_MAX_CALLS 64u
#define LB_RECORD_WORDS 48u
#define LB_BUCKETS 12u
#define LB_MAGIC 0x4232314cu
#define LB_VERSION 1u
/* 48 MHz * 1001 / 30000: one 29.97 fps frame period. */
#define LB_PACE_PERIOD 1601600u

static z62_u32 write_latency_done;
static z62_u32 write_latency_wait;
static z62_u32 write_latency_next_name;
static z62_u32 write_latency_status_next_name;
static z62_u32 write_latency_last_volume;
static void *write_latency_allocation;
static _Alignas(64) z62_u32 write_latency_records[LB_CASES][LB_RECORD_WORDS];
static _Alignas(64) z62_u32 write_latency_calls[LB_CASES][LB_MAX_CALLS];

static int write_latency_open_unique(z62_u32 forced_volume)
{
    char path[16]={'B',':','\\','L','A','T','0','0','0','.','B','I','N',0,0,0};
    z62_u32 start=write_latency_next_name;
    write_latency_last_volume=0;
    for(z62_u32 n=0;n<1000;++n) {
        z62_u32 index=(start+n)%1000u;
        path[6]=(unsigned char)('0'+index/100);
        path[7]=(unsigned char)('0'+index/10%10);
        path[8]=(unsigned char)('0'+index%10);
        for(z62_u32 volume=0;volume<2;++volume) {
            if(forced_volume) {
                if(volume) break;
                path[0]=(char)forced_volume;
            } else {
                path[0]=volume ? 'B' : 'A';
            }
            if(raw12_export_exists(path)) continue;
            int file=RH_CALL(0x105c1897,int,const char *,z62_u32)(path,0);
            if(file<0) continue;
            write_latency_next_name=index+1;
            write_latency_last_volume=path[0];
            return file;
        }
    }
    return -1;
}

static int write_latency_status_open_unique(void)
{
    char path[16]={'B',':','\\','L','1','2','S','0','0','0','.','B','I','N',0,0};
    z62_u32 start=write_latency_status_next_name;
    for(z62_u32 n=0;n<1000;++n) {
        z62_u32 index=(start+n)%1000u;
        path[7]=(unsigned char)('0'+index/100);
        path[8]=(unsigned char)('0'+index/10%10);
        path[9]=(unsigned char)('0'+index%10);
        for(z62_u32 volume=0;volume<2;++volume) {
            path[0]=volume ? 'A' : 'B';
            if(raw12_export_exists(path)) continue;
            int file=RH_CALL(0x105c1897,int,const char *,z62_u32)(path,0);
            if(file<0) continue;
            write_latency_status_next_name=index+1;
            return file;
        }
    }
    return -1;
}

static z62_u32 write_latency_bucket(z62_u32 ticks)
{
    static const z62_u32 thresholds[LB_BUCKETS]={
        12000u,24000u,48000u,96000u,240000u,480000u,960000u,
        2400000u,4800000u,9600000u,24000000u,0xffffffffu
    };
    for(z62_u32 i=0;i<LB_BUCKETS;++i)
        if(ticks<=thresholds[i]) return i;
    return LB_BUCKETS-1;
}

static void write_latency_wait_until(z62_u32 due)
{
    while((int)(RH_WORD(LB_TICK)-due)<0) {
        z62_u32 now=RH_WORD(LB_TICK);
        if((int)(due-now)<0) break;
        z62_u32 remaining=due-now;
        if(remaining>24000u) RH_CALL(0x103dec95,void,z62_u32)(1);
        else {
            for(volatile z62_u32 spin=0;spin<200u && (int)(RH_WORD(LB_TICK)-due)<0;++spin) {}
        }
    }
}

static void write_latency_write_status(z62_u32 stage,z62_u32 completed,z62_u32 failed,
                                       z62_u32 bench_start,z62_u32 bench_end)
{
    _Alignas(64) z62_u32 data[32];
    for(z62_u32 i=0;i<32;++i) data[i]=0;
    z62_u32 total_bytes=0,write_calls=0,clean_calls=0,clean_ticks=0,write_ticks=0,data_ticks=0;
    for(z62_u32 i=0;i<LB_CASES;++i) {
        z62_u32 *record=write_latency_records[i];
        total_bytes+=record[5];
        data_ticks+=record[11];
        write_ticks+=record[12];
        clean_ticks+=record[13];
        write_calls+=record[18];
        clean_calls+=record[19];
    }
    data[0]=LB_MAGIC;
    data[1]=LB_VERSION;
    data[2]=stage;
    data[3]=completed;
    data[4]=failed;
    data[5]=LB_CASES;
    data[6]=LB_MAX_CALLS;
    data[7]=LB_RECORD_WORDS;
    data[8]=48000000;
    data[9]=(z62_u32)write_latency_allocation;
    data[10]=Z62_RAW12_BENCH_VOLUME;
    data[11]=total_bytes;
    data[12]=write_calls;
    data[13]=clean_calls;
    data[14]=clean_ticks;
    data[15]=write_ticks;
    data[16]=data_ticks;
    data[17]=bench_start;
    data[18]=bench_end;
    data[19]=LB_PACE_PERIOD;
    data[31]=~LB_MAGIC;
    int file=write_latency_status_open_unique();
    if(file<0) return;
    raw12_export_write(file,data,sizeof(data));
    raw12_export_write(file,write_latency_records,sizeof(write_latency_records));
    raw12_export_write(file,write_latency_calls,sizeof(write_latency_calls));
    RH_CALL(0x105c1749,z62_u32,int)(file);
}

static void write_latency_bench_step(void)
{
    static const z62_u32 chunks[LB_CASES]={262144u,524288u,1048576u,2097152u,4194304u,8388608u,2097152u};
    static const z62_u32 planned[LB_CASES]={64u,32u,32u,64u,8u,4u,32u};
    static const z62_u32 paced[LB_CASES]={0u,0u,0u,0u,0u,0u,1u};
    if(write_latency_done) return;
    if(RH_BYTE(RH_MOVIE_ACTIVE)==1) {
        write_latency_wait=0;
        return;
    }
    if(++write_latency_wait<500) return;
    write_latency_done=1;
    z62_u32 bench_start=RH_WORD(LB_TICK);
    write_latency_allocation=RH_CALL(0x1034c1f1,void *,z62_u32,z62_u32)((8u<<20)+63u,0);
    if(!write_latency_allocation) {
        write_latency_write_status(1,0,0,bench_start,RH_WORD(LB_TICK));
        return;
    }
    unsigned char *buffer=(unsigned char *)(((z62_u32)write_latency_allocation+63u)&~63u);
    for(z62_u32 i=0;i<(8u<<20)/4u;++i)
        ((z62_u32 *)buffer)[i]=(i&((1u<<20)/4u-1u))*0x9e3779b9u;
    z62_u32 stage=0,completed=0,failed=0;
    for(z62_u32 index=0;index<LB_CASES;++index) {
        z62_u32 *record=write_latency_records[index];
        z62_u32 count=chunks[index];
        z62_u32 calls=planned[index];
        z62_u32 is_paced=paced[index];
        record[0]=index;
        record[1]=is_paced;
        record[2]=count;
        record[3]=calls;
        record[14]=0xffffffffu;
        record[20]=is_paced ? LB_PACE_PERIOD : 0u;
        record[24]=RH_WORD(LB_TICK);
        int file=write_latency_open_unique(Z62_RAW12_BENCH_VOLUME);
        record[7]=(z62_u32)file;
        record[6]=write_latency_last_volume;
        if(file<0) {
            stage=2;
            ++failed;
            record[28]=0x4f50454eu;
            record[25]=RH_WORD(LB_TICK);
            record[23]=record[25]-record[24];
            write_latency_write_status(stage,completed,failed,bench_start,RH_WORD(LB_TICK));
            break;
        }
        record[8]=RH_WORD(LB_TICK)-record[24];
        z62_u32 write_sum=0,clean_sum=0,write_calls=0,clean_calls=0,written=0;
        z62_u32 min_write=0xffffffffu,max_write=0,max_write_index=0,first_write=0;
        z62_u32 max_clean=0,max_clean_index=0,overruns=0,max_late=0;
        z62_u32 result=0;
        z62_u32 loop_start=RH_WORD(LB_TICK);
        for(z62_u32 call=0;call<calls;++call) {
            if(is_paced && call>0)
                write_latency_wait_until(loop_start+call*LB_PACE_PERIOD);
            if(RH_BYTE(RH_MOVIE_ACTIVE)==1) {
                result=LB_ABORT;
                break;
            }
            unsigned char *data=buffer+((call*count)&((8u<<20)-1u));
            z62_u32 clean_start=RH_WORD(LB_TICK);
            RH_CALL(0x1034bdad,void,void *,z62_u32)(data,count);
            z62_u32 clean_ticks=RH_WORD(LB_TICK)-clean_start;
            clean_sum+=clean_ticks;
            ++clean_calls;
            if(clean_ticks>max_clean) {
                max_clean=clean_ticks;
                max_clean_index=call;
            }
            struct { z62_u32 kind; void *buffer; z62_u32 capacity; } request={1,data,count};
            z62_u32 actual=0,write_start=RH_WORD(LB_TICK);
            z62_u32 write_result=RH_CALL(0x105c17e5,z62_u32,int,void *,z62_u32,z62_u32 *)(file,&request,count,&actual);
            z62_u32 write_ticks=RH_WORD(LB_TICK)-write_start;
            write_sum+=write_ticks;
            ++write_calls;
            if(call<LB_MAX_CALLS) write_latency_calls[index][call]=write_ticks;
            if(call==0) first_write=write_ticks;
            if(write_ticks<min_write) min_write=write_ticks;
            if(write_ticks>max_write) {
                max_write=write_ticks;
                max_write_index=call;
            }
            ++record[32u+write_latency_bucket(write_ticks)];
            if(write_result) {
                result=write_result;
                break;
            }
            if(actual!=count) {
                result=1;
                break;
            }
            written+=count;
            if(is_paced) {
                z62_u32 slot_end=loop_start+(call+1u)*LB_PACE_PERIOD;
                z62_u32 end=RH_WORD(LB_TICK);
                if((int)(end-slot_end)>0) {
                    ++overruns;
                    z62_u32 late=end-slot_end;
                    if(late>max_late) max_late=late;
                }
            }
        }
        z62_u32 loop_end=RH_WORD(LB_TICK);
        z62_u32 close_start=RH_WORD(LB_TICK);
        z62_u32 closed=RH_CALL(0x105c1749,z62_u32,int)(file);
        z62_u32 close_end=RH_WORD(LB_TICK);
        record[4]=write_calls;
        record[5]=written;
        record[9]=closed;
        record[10]=close_end-close_start;
        record[11]=loop_end-loop_start;
        record[12]=write_sum;
        record[13]=clean_sum;
        record[14]=min_write;
        record[15]=max_write;
        record[16]=max_write_index;
        record[17]=first_write;
        record[18]=write_calls;
        record[19]=clean_calls;
        record[21]=overruns;
        record[22]=max_late;
        record[23]=close_end-record[24];
        record[25]=close_end;
        record[26]=max_clean;
        record[27]=max_clean_index;
        record[28]=result;
        if(result==LB_ABORT) {
            stage=5;
            ++failed;
        } else if(result) {
            if(!stage) stage=3;
            ++failed;
        } else if(closed) {
            if(!stage) stage=4;
            ++failed;
        } else {
            ++completed;
        }
        write_latency_write_status(stage,completed,failed,bench_start,RH_WORD(LB_TICK));
        if(result==LB_ABORT) break;
    }
    RH_CALL(0x1034c23f,void,void *)(write_latency_allocation);
    write_latency_allocation=0;
}
#endif
#endif
