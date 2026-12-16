/* SPDX-License-Identifier: MIT */
#ifndef Z62_STANDBY_PROBE_H
#define Z62_STANDBY_PROBE_H

#if Z62_RAW12_STANDBY_PROBE
#define SBP_MAGIC 0x31504253u
#define SBP_VERSION 1u
#define SBP_SAMPLES 400u
#define SBP_INTERVAL_TICKS 4800000u
#define SBP_WORDS 28u

static z62_u32 standby_probe_start;
static z62_u32 standby_probe_count;
static z62_u32 standby_probe_done;
static z62_u32 standby_probe_snapshot_done;
static z62_u32 standby_probe_next_name;
static _Alignas(64) z62_u32 standby_probe_data[16+SBP_SAMPLES*SBP_WORDS];

static int standby_probe_open_unique(void)
{
    char path[16]={'A',':','\\','S','B','P','0','0','0','.','B','I','N',0,0,0};
    z62_u32 start=standby_probe_next_name;
    for(z62_u32 n=0;n<1000u;++n) {
        z62_u32 index=(start+n)%1000u;
        path[7]=(char)('0'+index/100u);
        path[8]=(char)('0'+index/10u%10u);
        path[9]=(char)('0'+index%10u);
        for(z62_u32 volume=0;volume<2u;++volume) {
            path[0]=volume ? 'A' : 'B';
            if(raw12_export_exists(path)) continue;
            int file=RH_CALL(0x105c1897,int,const char *,z62_u32)(path,0);
            if(file<0) continue;
            standby_probe_next_name=index+1u;
            return file;
        }
    }
    return -1;
}

static void standby_probe_write_file(void)
{
    z62_u32 now=RH_WORD(RH_TICK);
    z62_u32 *head=standby_probe_data;
    for(z62_u32 i=0;i<16u;++i) head[i]=0;
    head[0]=SBP_MAGIC;
    head[1]=SBP_VERSION;
    head[2]=standby_probe_count;
    head[3]=SBP_INTERVAL_TICKS;
    head[4]=standby_probe_start;
    head[5]=now;
    head[6]=RH_WORD(RH_MIPU_SLOT);
    head[7]=raw12_hook_installs;
    head[8]=raw12_hook_notifications;
    head[9]=raw12_hook_frames;
    head[10]=raw12_hook_last_code;
    head[11]=raw12_hook_last_status;
    head[12]=raw12_hook_last_movie;
    head[13]=raw12_hook_worker_iterations;
    head[14]=2u;
    head[15]=~SBP_MAGIC;
    int file=standby_probe_open_unique();
    if(file<0) return;
    raw12_export_write(file,standby_probe_data,
                       (16u+standby_probe_count*SBP_WORDS)*sizeof(z62_u32));
    RH_CALL(0x105c1749,z62_u32,int)(file);
}

static void standby_probe_write(void)
{
    if(standby_probe_done) return;
    standby_probe_done=1;
    standby_probe_write_file();
}

static void standby_probe_sample(z62_u32 tick)
{
    if(standby_probe_count>=SBP_SAMPLES) {
        standby_probe_write();
        return;
    }
    z62_u32 *row=standby_probe_data+16u+standby_probe_count*SBP_WORDS;
    ++standby_probe_count;
    z62_u32 geometry=raw12_single_geometry();
    row[0]=tick;
    row[1]=RH_BYTE(RH_MOVIE_ACTIVE);
    row[2]=raw12_hook_installs;
    row[3]=raw12_hook_notifications;
    row[4]=raw12_hook_frames;
    row[5]=RH_WORD(0x24070e00u);
    row[6]=RH_WORD(0x24070e04u);
    row[7]=RH_WORD(0x24070e0cu);
    row[8]=RH_WORD(0x20380300u);
    row[9]=RH_WORD(0x203800a0u);
    row[10]=RH_WORD(0x20380048u);
    row[11]=RH_WORD(0x2038030cu);
    row[12]=RH_WORD(0x20069a70u);
    row[13]=RH_WORD(0x20069a74u);
    row[14]=RH_WORD(0x20069a78u);
    row[15]=RH_WORD(0x20069a7cu);
    for(z62_u32 i=0;i<4u;++i) row[16u+i]=RH_WORD(0x20069a50u+4u*i);
    row[20]=geometry;
    row[21]=raw12_single_width;
    row[22]=raw12_single_height;
    row[23]=raw12_single_pitch;
    row[24]=raw12_single_fps_numerator;
    row[25]=raw12_single_fps_denominator;
    row[26]=raw12_hook_last_code;
    row[27]=raw12_hook_last_status;
}

static void standby_probe_step(void)
{
    if(standby_probe_done) return;
    z62_u32 tick=RH_WORD(RH_TICK);
    if(!standby_probe_start) standby_probe_start=tick;
    if(standby_probe_count>=SBP_SAMPLES) {
        standby_probe_write();
        return;
    }
    z62_u32 due=standby_probe_start+standby_probe_count*SBP_INTERVAL_TICKS;
    if((int)(tick-due)>=0) {
        standby_probe_sample(tick);
        if(!standby_probe_snapshot_done && standby_probe_count) {
            standby_probe_snapshot_done=1;
            standby_probe_write_file();
        }
    }
}
#endif
#endif
