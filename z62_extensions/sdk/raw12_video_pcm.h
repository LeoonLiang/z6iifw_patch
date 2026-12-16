/* SPDX-License-Identifier: MIT */
enum {
    RV_PCM_RING=0xc21de2f0u, RV_PCM_LOCK=0xc18645e8u,
    RV_PCM_ACTIVE=0xc21de2b5u, RV_PCM_POOL=0xc1f720a4u,
    RV_PCM_RATE=48000u, RV_PCM_HISTORY=4u*RV_PCM_RATE,
    RV_PCM_BLOCK=96096u, RV_PCM_POOL_BYTES=5u*RV_PCM_BLOCK,
    RV_PCM_MEDIA_BYTES=208896u,
    RV_PCM_BYTES=RV_PCM_HISTORY*5u+RV_PCM_MEDIA_BYTES
};

static void *rv_pcm_owner;
static z62_u32 *rv_pcm_samples,*rv_pcm_media;
static unsigned char *rv_pcm_valid;
static z62_u32 rv_pcm_slot_ms[RV_SLOTS];
static struct {
    z62_u32 anchored,anchor,last_poll,position,phase,last_tick,last_slot,last_end,last_length,last_address;
    z62_u32 emitted,blocks,partial,rejected;
} rv_pcm;

static z62_u32 rv_pcm_now(void)
{
    return RH_CALL(0x106317d5,z62_u32,void)();
}

static void rv_pcm_start(void)
{
    rv_pcm.anchored=rv_pcm.last_poll=rv_pcm.emitted=rv_pcm.blocks=rv_pcm.partial=rv_pcm.rejected=0;
    rv_pcm.position=rv_pcm.phase=rv_pcm.last_length=0;
    const z62_u32 pool=1u;
    const z62_u32 request=RV_PCM_BYTES+RV_PAGE_BYTES-1u;
    if(RH_CALL(0x1034c2b7,z62_u32,z62_u32)(pool)<request+(2u<<20) ||
       RH_CALL(0x1034c2d9,z62_u32,z62_u32)(pool)<request) return;
    rv_pcm_owner=RH_CALL(0x1034c1f1,void *,z62_u32,z62_u32)(request,pool);
    if(!rv_pcm_owner) return;
    rv_pcm_samples=(z62_u32 *)(((z62_u32)rv_pcm_owner+RV_PAGE_BYTES-1u)&~(RV_PAGE_BYTES-1u));
    rv_pcm_media=rv_pcm_samples+RV_PCM_HISTORY;
    rv_pcm_valid=(unsigned char *)rv_pcm_media+RV_PCM_MEDIA_BYTES;
    for(z62_u32 i=0;i<RV_PCM_HISTORY;++i) rv_pcm_valid[i]=0;
}

static void rv_pcm_release(void)
{
    if(rv_pcm_owner) RH_CALL(0x1034c23f,void,void *)(rv_pcm_owner);
    rv_pcm_owner=0;
}

static z62_u32 rv_pcm_span(z62_u32 addr,z62_u32 bytes,z62_u32 base)
{
    return base>=0xc7f00000u && base<=0xcc200000u-RV_PCM_POOL_BYTES && !(base&63u) &&
           RH_WORD(RV_PCM_POOL+4u)==RV_PCM_POOL_BYTES && RH_WORD(RV_PCM_POOL+8u)==RV_PCM_BLOCK &&
           RH_WORD(RV_PCM_POOL+12u)==5u && !(addr&3u) && bytes && !(bytes&3u) && bytes<=RV_PCM_BLOCK &&
           addr>=base && addr-base<=RV_PCM_POOL_BYTES-bytes;
}

static void rv_pcm_poll(z62_u32 tail)
{
    if(!rv_pcm_owner || !rv_pcm.anchored) return;
    z62_u32 now=rv_pcm_now();
    if(!tail && (now-rv_pcm.last_poll<10u || RH_BYTE(RV_PCM_ACTIVE)!=1u)) return;
    rv_pcm.last_poll=now;
    if((int)RH_WORD(RV_PCM_LOCK)<=0 || !RH_CALL(0x1035d1d7,int,z62_u32,z62_u32)(RV_PCM_LOCK,0u)) return;
    z62_u32 head=RH_WORD(RV_PCM_RING+96u),valid=RH_WORD(RV_PCM_RING+100u);
    if(head<4u && valid<=4u) for(z62_u32 back=valid;back;--back) {
        z62_u32 slot=(head+5u-back)&3u;
        if(slot==head && (!tail || RH_BYTE(RV_PCM_ACTIVE)!=1u)) continue;
        z62_u32 entry=RV_PCM_RING+24u*slot;
        z62_u32 stamp=RH_WORD(entry+16u),bytes=RH_WORD(entry+4u),addr=RH_WORD(entry);
        if((int)(now-stamp)<-20 || (int)(now-stamp)>1200 ||
           (rv_pcm.last_length && (int)(stamp-rv_pcm.last_tick)<=0)) continue;
        z62_u32 base=RH_WORD(RV_PCM_POOL);
        if(!rv_pcm_span(addr,bytes,base)) { ++rv_pcm.rejected; continue; }
        z62_u32 length=bytes/4u;
        z62_u32 start=(stamp-rv_pcm.anchor)*48u;
        int adjacent=0;
        if(rv_pcm.last_length && slot==((rv_pcm.last_slot+1u)&3u)) {
            int drift=(int)(stamp-rv_pcm.last_tick)-(int)(rv_pcm.last_length/48u);
            adjacent=drift>=-34 && drift<=34;
            if(adjacent) start=rv_pcm.last_end;
        }
        if(slot==head && (!adjacent || rv_pcm.last_address<base ||
                          (rv_pcm.last_address-base)%RV_PCM_BLOCK ||
                          addr!=base+(rv_pcm.last_address-base+RV_PCM_BLOCK)%RV_PCM_POOL_BYTES)) continue;
        rv_pcm.last_tick=stamp;
        rv_pcm.last_slot=slot;
        rv_pcm.last_end=start+length;
        rv_pcm.last_length=length;
        rv_pcm.last_address=addr;
        ++rv_pcm.blocks;
        int relative=(int)(start-rv_pcm.position);
        z62_u32 skip=relative<0 ? (z62_u32)(-relative) : 0u;
        if(skip>=length || relative>=(int)RV_PCM_HISTORY) continue;
        z62_u32 at=(start+skip)%RV_PCM_HISTORY;
        z62_u32 room=RV_PCM_HISTORY-(relative>0 ? (z62_u32)relative : 0u);
        const z62_u32 *source=(const z62_u32 *)addr;
        for(z62_u32 i=skip;i<length && room; ++i,--room) {
            if(!rv_pcm_valid[at]) {
                rv_pcm_samples[at]=source[i];
                rv_pcm_valid[at]=1;
            }
            if(++at==RV_PCM_HISTORY) at=0;
        }
    }
    RH_CALL(0x1035d1bb,void,z62_u32)(RV_PCM_LOCK);
}

static z62_u32 rv_pcm_duration(z62_u32 count)
{
    switch(raw12_single_fps_numerator) {
    case 24u: return count*2000u;
    case 25u: return count*1920u;
    case 30u: return count*1600u;
    case 50u: return count*960u;
    case 60u: return count*800u;
    case 24000u: return count*2002u;
    case 30000u: return count*1601u+(rv_pcm.phase+count*3u)/5u;
    case 60000u: return count*800u+(rv_pcm.phase+count*4u)/5u;
    case 100000u: return count*480u+(rv_pcm.phase+count*12u)/25u;
    case 100u: return count*480u;
    case 120000u: return count*400u+(rv_pcm.phase+count*2u)/5u;
    case 120u: return count*400u;
    default: return 0;
    }
}

static z62_u32 rv_pcm_ready(z62_u32 count)
{
    return !rv_pcm_owner || !rv_pcm.anchored ||
           (rv_pcm.last_length && (int)(rv_pcm.last_end-rv_pcm.position)>= (int)rv_pcm_duration(count));
}

static z62_u32 *rv_pcm_group(z62_u32 count,z62_u32 *lead,z62_u32 *samples,z62_u32 *status)
{
    *lead=*samples=0;
    *status=1;
    if(!rv_pcm_owner) return rv_page;
    const z62_u32 duration=rv_pcm_duration(count);
    z62_u32 *pcm=rv_pcm_media+16u+3u*count;
    z62_u32 first=duration,last=0,available=0;
    z62_u32 at=rv_pcm.position%RV_PCM_HISTORY;
    for(z62_u32 i=0;i<duration;++i) {
        if(rv_pcm_valid[at]) {
            if(first==duration) first=i;
            last=i+1u;
            ++available;
            rv_pcm_valid[at]=0;
            pcm[i-first]=rv_pcm_samples[at];
        } else if(first!=duration) pcm[i-first]=0;
        if(++at==RV_PCM_HISTORY) at=0;
    }
    rv_pcm.position+=duration;
    if(raw12_single_fps_numerator==30000u) rv_pcm.phase=(rv_pcm.phase+count*3u)%5u;
    if(raw12_single_fps_numerator==60000u) rv_pcm.phase=(rv_pcm.phase+count*4u)%5u;
    if(raw12_single_fps_numerator==100000u) rv_pcm.phase=(rv_pcm.phase+count*12u)%25u;
    if(raw12_single_fps_numerator==120000u) rv_pcm.phase=(rv_pcm.phase+count*2u)%5u;
    if(available) {
        *lead=first;
        *samples=last-first;
        *status=available==duration ? 0u : 3u;
        rv_pcm.emitted+=available;
    }
    if(*status) ++rv_pcm.partial;
    return rv_pcm_media;
}
