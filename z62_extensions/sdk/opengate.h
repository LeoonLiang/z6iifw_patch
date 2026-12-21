/* SPDX-License-Identifier: MIT */
/* Z6II C1.70 OpenGate geometry switch adapted from OG27 (MIT, JKWTCN).
 * The stock FX 1080p sensor mode uses the native 3x3 readout; this code
 * follows OG27's verified R50/table and MMU shadow-page patch to extend the
 * readout window from 2022x1138 to 2022x1346 (3:2). It does not touch the
 * sensor mode number or add a software scaler. */
#ifndef Z62_OPENGATE_H
#define Z62_OPENGATE_H
#include "z62.h"
#include "raw12_config.h"

#ifndef Z62_WITH_OPENGATE
#define Z62_WITH_OPENGATE 0
#endif

#if Z62_WITH_OPENGATE

#define OG_TABLE_BASE 0xc7f00000u
#define OG_WBYTE (OG_TABLE_BASE+0xd0797u)
#define OG_R50_DESC_RAM 0xc185f468u
#define OG_R50_ACTIVE_PTR_RAM 0xc18a77acu
#define OG_ENC_REC_VA 0xc2974dd0u

enum { OG_PAGE_COUNT=5u, OG_SECTION_COUNT=2u, OG_POOL_PAGES=OG_PAGE_COUNT+OG_SECTION_COUNT+1u };
enum {
    OG_STATUS_OFF=0, OG_STATUS_WAIT=1, OG_STATUS_ACTIVE=2,
    OG_STATUS_ERR_POOL=10, OG_STATUS_ERR_STOCK_PAGES=11,
    OG_STATUS_ERR_STOCK_TABLE=12, OG_STATUS_ERR_APPLY=13, OG_STATUS_ERR_RESTORE=14,
    OG_STATUS_ERR_REAPPLY=15, OG_STATUS_ERR_MENU=16
};

static inline z62_u32 og_read_u32(z62_u32 address)
{
    return *(const volatile z62_u32 *)address;
}

static inline z62_u32 og_byte_at(z62_u32 address)
{
    return *(const volatile unsigned char *)address;
}

static inline z62_u32 og_half_at(z62_u32 address)
{
    return *(const volatile unsigned short *)address;
}

static inline void og_write_u8(z62_u32 address,z62_u32 value)
{
    *(volatile unsigned char *)address=(unsigned char)value;
}

static z62_u32 og_crc32(const unsigned char *data,z62_u32 length)
{
    z62_u32 crc=0xffffffffu;
    for(z62_u32 i=0;i<length;++i) {
        crc^=data[i];
        for(z62_u32 bit=0;bit<8u;++bit)
            crc=(crc>>1)^((crc&1u) ? 0xedb88320u : 0u);
    }
    return ~crc;
}

static z62_u32 og_table_base(void)
{
    z62_u32 value;
    __asm__ volatile("mrc p15, 0, %0, c2, c0, 0":"=r"(value));
    return value&~0x3fffu;
}

static void og_dcache_clean_range(const void *address,z62_u32 length)
{
    z62_u32 start=((z62_u32)address)&~31u;
    z62_u32 end=(((z62_u32)address)+length+31u)&~31u;
    __asm__ volatile("dsb sy" ::: "memory");
    for(z62_u32 p=start;p<end;p+=32u)
        __asm__ volatile("mcr p15, 0, %0, c7, c10, 1" :: "r"(p) : "memory");
    __asm__ volatile("dsb sy" ::: "memory");
}

static void og_icache_tlb_invalidate(void)
{
    z62_u32 zero=0u;
    __asm__ volatile(
        "dsb sy\n\t"
        "mcr p15, 0, %0, c7, c1, 0\n\t"
        "mcr p15, 0, %0, c7, c5, 0\n\t"
        "mcr p15, 0, %0, c7, c5, 6\n\t"
        "mcr p15, 0, %0, c8, c3, 0\n\t"
        "mcr p15, 0, %0, c8, c7, 0\n\t"
        "dsb sy\n\t"
        "isb sy\n\t"
        :: "r"(zero) : "memory");
}

static z62_u32 og_section_pa(z62_u32 tt,z62_u32 va)
{
    z62_u32 entry=og_read_u32(tt+4u*(va>>20));
    if((entry&0x40003u)!=2u) return 0u;
    return (entry&0xfff00000u)|(va&0x000fffffu);
}

static z62_u32 og_pte_from_sec(z62_u32 section_desc,z62_u32 physical_4k)
{
    z62_u32 b=(section_desc>>2)&1u;
    z62_u32 c=(section_desc>>3)&1u;
    z62_u32 xn=(section_desc>>4)&1u;
    z62_u32 ap=(section_desc>>10)&3u;
    z62_u32 tex=(section_desc>>12)&7u;
    z62_u32 apx=(section_desc>>15)&1u;
    z62_u32 s=(section_desc>>16)&1u;
    z62_u32 ng=(section_desc>>17)&1u;
    return (physical_4k&~4095u)|(ng<<11)|(s<<10)|(apx<<9)|
           (tex<<6)|(ap<<4)|(c<<3)|(b<<2)|2u|xn;
}

static z62_u32 og_mapped(z62_u32 tt,z62_u32 section)
{
    if(tt!=0xc2b54000u) return 0u;
    z62_u32 desc=og_read_u32(tt+4u*section);
    z62_u32 tex=(desc>>12)&7u;
    z62_u32 cb=(desc>>2)&3u;
    return (desc>>20)==section && (desc&0x40003u)==2u && (desc&0xc00u) &&
           !((tex==0u && cb<2u) || (tex==1u && (cb==1u || cb==2u)) || tex==2u || tex==3u);
}

static z62_u32 og_mapped_io(z62_u32 tt,z62_u32 section)
{
    return og_read_u32(tt+4u*section)==((section<<20)|0x432u);
}

static z62_u32 og_enc_handles_active(void)
{
    for(z62_u32 i=0;i<8u;++i)
        if(og_read_u32(OG_ENC_REC_VA+i*0x14u+0x10u)!=0u) return 1u;
    return 0u;
}

static z62_u32 og_owner_ok(z62_u32 tt)
{
    return tt==0xc2b54000u && og_table_base()==tt && og_mapped(tt,0xc18u) &&
           og_read_u32(tt+4u*0xc7fu)==0xc7f14422u &&
           og_read_u32(OG_R50_DESC_RAM)==0x50u &&
           og_read_u32(OG_R50_DESC_RAM+8u)==OG_TABLE_BASE &&
           og_read_u32(OG_R50_DESC_RAM+12u)==0x168000u &&
           og_read_u32(OG_R50_ACTIVE_PTR_RAM)==OG_TABLE_BASE;
}

static z62_u32 og_photo_ok(void)
{
    return !og_enc_handles_active() &&
           (og_read_u32(0xc18a7694u)&255u)==11u &&
           ((og_read_u32(0xc1888080u)>>16)&255u)==3u &&
           (og_read_u32(0x2006123cu)&65535u)==1342u &&
           og_read_u32(0x2006850cu)==((1342u<<16)|2020u) &&
           (og_read_u32(0x20069518u)>>16)==1514u &&
           (og_read_u32(0x2006951cu)>>16)==1006u &&
           og_read_u32(0x20380048u)==((1514u<<16)|1006u);
}

static z62_u32 og_pool_state(void)
{
    if(og_enc_handles_active()) return 0u;
    z62_u32 a=og_read_u32(0xc26a0e10u),b=og_read_u32(0xc26a0e14u);
    z62_u32 c=og_read_u32(0xc26a0e18u),d=og_read_u32(0xc26a0e2cu);
    if(a || d) return 0u;
    if(!b && !c) return 1u;
    if(b==0x001b0000u && c==0x001c0000u) return 2u;
    return 0u;
}

static z62_u32 og_safe_photo(z62_u32 tt,z62_u32 ps)
{
    return ps && og_owner_ok(tt) && og_mapped(tt,0xc29u) && og_mapped(tt,0xc26u) &&
           og_mapped_io(tt,0x200u) && og_mapped_io(tt,0x203u) &&
           og_photo_ok() && og_pool_state()==ps;
}

static z62_u32 og_safe_video(z62_u32 tt,z62_u32 ps)
{
    if(!ps || !og_owner_ok(tt) || !og_mapped(tt,0xc29u) || !og_mapped(tt,0xc26u) ||
       !og_mapped_io(tt,0x200u) || !og_mapped_io(tt,0x203u) ||
       og_pool_state()!=ps || og_enc_handles_active()) return 0u;
    if((og_read_u32(0xc18a7694u)&255u)!=8u) return 0u;
#ifdef RH_MOVIE_ACTIVE
    if(*(const volatile unsigned char *)RH_MOVIE_ACTIVE==1u) return 0u;
#endif
#if Z62_RAW12_VIDEO
    if(__atomic_load_n(&rv_open,__ATOMIC_ACQUIRE)) return 0u;
#endif
    return 1u;
}

static z62_u32 og_safe_idle(z62_u32 tt,z62_u32 ps)
{
    if(!ps || !og_owner_ok(tt) || !og_mapped(tt,0xc29u) || !og_mapped(tt,0xc26u) ||
       !og_mapped_io(tt,0x200u) || !og_mapped_io(tt,0x203u) ||
       og_pool_state()!=ps || og_enc_handles_active()) return 0u;
#ifdef RH_MOVIE_ACTIVE
    if(*(const volatile unsigned char *)RH_MOVIE_ACTIVE==1u) return 0u;
#endif
#if Z62_RAW12_VIDEO
    if(__atomic_load_n(&rv_open,__ATOMIC_ACQUIRE)) return 0u;
#endif
    return 1u;
}

static z62_u32 og_safe_for(z62_u32 tt,z62_u32 ps,z62_u32 trial)
{
    if(og_safe_photo(tt,ps) || og_safe_video(tt,ps)) return 1u;
    if(trial) return 0u;
    z62_u32 mode=og_read_u32(0xc18a7694u)&255u;
    return mode!=8u && mode!=11u && og_safe_idle(tt,ps);
}

static _Alignas(64) unsigned char og_pool[OG_POOL_PAGES*4096u];
static z62_u32 og_original_desc[OG_SECTION_COUNT];
static z62_u32 og_alternate_desc[OG_SECTION_COUNT];
static const z62_u32 og_sections[OG_SECTION_COUNT]={0x103u,0x119u};
static const z62_u32 og_pages[OG_PAGE_COUNT][4]={
    {0x10306000u,0x25394e16u,0x5ec8f9c3u,0x9feu},
    {0x119c7000u,0x5f1327eeu,0xb2c6ca0du,0xeccu},
    {0x119c8000u,0x5a153922u,0x53614bf7u,0x624u},
    {0x119c9000u,0x681af9e5u,0x65d44f3bu,0xfaeu},
    {0x119ca000u,0x30a39a42u,0x077d20cfu,0x292u}
};
static const z62_u32 og_changes[][3]={
    {OG_WBYTE,0x77u,0x3fu},{OG_WBYTE+1u,1u,0u},{OG_WBYTE+2u,0x39u,0xa1u},
    {OG_TABLE_BASE+0x1408u,0x72u,0x42u},{OG_TABLE_BASE+0x1409u,4u,5u},
    {OG_TABLE_BASE+0x5346u,0x72u,0x42u},{OG_TABLE_BASE+0x5347u,4u,5u},
    {OG_TABLE_BASE+0xce286u,0x8au,0x5au},{OG_TABLE_BASE+0xce287u,5u,6u}
};

static z62_u32 og_sections_ok(z62_u32 tt,z62_u32 trial)
{
    for(z62_u32 i=0;i<OG_SECTION_COUNT;++i) {
        z62_u32 value=og_read_u32(tt+4u*og_sections[i]);
        if(trial) {
            if(!og_alternate_desc[i] || value!=og_alternate_desc[i]) return 0u;
        } else if((og_original_desc[i] && value!=og_original_desc[i]) ||
                  (value&0x40003u)!=2u ||
                  ((value>>20)!=og_sections[i] &&
                   (i==1u || (value>>20)!=(i ? 0xcc4u : 0xcc5u)))) {
            return 0u;
        }
    }
    return 1u;
}

static z62_u32 og_pages_match(z62_u32 trial)
{
    for(z62_u32 i=0;i<OG_PAGE_COUNT;++i)
        if(og_crc32((const unsigned char *)og_pages[i][0],4096u)!=
           (trial ? og_pages[i][2] : og_pages[i][1])) return 0u;
    return 1u;
}

static z62_u32 og_table_match(z62_u32 tt,z62_u32 trial)
{
    if(!og_owner_ok(tt) || !og_sections_ok(tt,trial)) return 0u;
    z62_u32 height=trial ? 1346u : 1138u;
    return og_half_at(OG_TABLE_BASE+0x1408u)==height &&
           og_half_at(OG_TABLE_BASE+0x5346u)==height &&
           og_half_at(OG_TABLE_BASE+0x5342u)==120u &&
           og_half_at(OG_TABLE_BASE+0x1406u)==232u &&
           og_half_at(OG_TABLE_BASE+0xce286u)==1418u+208u*trial &&
           og_crc32((const unsigned char *)(OG_TABLE_BASE+0xd0770u),446u)==
               (trial ? 0x8f0387dcu : 0xdfe6efcdu) &&
           og_read_u32(0x10306fe4u)==(trial ? 0x3e6fc0u : 0x34c9c0u) &&
           og_read_u32(0x103069fcu)==(trial ? 0x5042f240u : 0x4072f240u) &&
           og_half_at(0x119c7eccu)==height && og_half_at(0x119c8624u)==height &&
           og_half_at(0x119c9facu)==0u && og_half_at(0x119c9faeu)==height &&
           !og_half_at(0x119ca290u) && og_half_at(0x119ca292u)==height &&
           og_half_at(0x119ca004u)==(trial ? 1010u : 854u);
}

static z62_u32 og_prepare(z62_u32 tt)
{
    z62_u32 pool_addr=(z62_u32)og_pool;
    z62_u32 b=(pool_addr+4095u)&~4095u;
    if(b<0xc0000000u || b>=0xdff00000u || b<pool_addr || b-pool_addr>4096u) return 0u;
    for(z62_u32 address=b;address<b+(OG_SECTION_COUNT+OG_PAGE_COUNT)*4096u;address+=4096u)
        if(!og_mapped(tt,address>>20) || og_section_pa(tt,address)!=address ||
           (address>=0xcc400000u && address<0xcc700000u) ||
           (address>=OG_TABLE_BASE && address<OG_TABLE_BASE+0x200000u)) return 0u;
    if(!og_sections_ok(tt,0u) || !og_pages_match(0u)) return 0u;
    for(z62_u32 i=0;i<OG_SECTION_COUNT;++i) {
        z62_u32 original=og_original_desc[i]=og_read_u32(tt+4u*og_sections[i]);
        z62_u32 level2=b+i*4096u;
        og_alternate_desc[i]=level2|(original&0x1e0u)|((original>>16)&8u)|1u;
        for(z62_u32 k=0;k<256u;++k)
            ((volatile z62_u32 *)level2)[k]=og_pte_from_sec(original,(original&0xfff00000u)+(k<<12));
    }
    for(z62_u32 i=0;i<OG_PAGE_COUNT;++i) {
        z62_u32 address=og_pages[i][0],page=b+(OG_SECTION_COUNT+i)*4096u;
        for(z62_u32 j=0;j<4096u;j+=4u)
            *(volatile z62_u32 *)(page+j)=og_read_u32(address+j);
        z62_u32 offset=og_pages[i][3];
        og_write_u8(page+offset,0x42u);
        og_write_u8(page+offset+1u,i==0u ? 0x50u : 5u);
        if(i==0u) { og_write_u8(page+0xfe5u,0x6fu); og_write_u8(page+0xfe6u,0x3eu); }
        if(i==4u) { og_write_u8(page+0x004u,0xf2u); og_write_u8(page+0x005u,3u); }
        if(og_crc32((const unsigned char *)page,4096u)!=og_pages[i][2]) return 0u;
        z62_u32 index=(address>>20)==0x119u ? 1u : 0u;
        ((volatile z62_u32 *)(b+index*4096u))[(address>>12)&255u]=
            og_pte_from_sec(og_original_desc[index],page)|0x400u;
        og_dcache_clean_range((const void *)page,4096u);
    }
    for(z62_u32 i=0;i<OG_SECTION_COUNT;++i)
        og_dcache_clean_range((const void *)(b+i*4096u),1024u);
    return 1u;
}

static void og_rollback(z62_u32 tt,z62_u32 trial,z62_u32 ps)
{
    (void)ps;
    for(z62_u32 i=0;i<OG_SECTION_COUNT;++i) {
        volatile z62_u32 *entry=(volatile z62_u32 *)(tt+4u*og_sections[i]);
        z62_u32 want=trial ? og_original_desc[i] : og_alternate_desc[i];
        z62_u32 bad=trial ? og_alternate_desc[i] : og_original_desc[i];
        if(*entry==bad) { *entry=want; og_dcache_clean_range((const void *)entry,4u); }
    }
    og_icache_tlb_invalidate();
    for(z62_u32 i=0;i<sizeof(og_changes)/sizeof(og_changes[0]);++i) {
        z62_u32 address=og_changes[i][0];
        if(og_byte_at(address)==og_changes[i][1u+trial])
            og_write_u8(address,og_changes[i][2u-trial]);
        if(i+1u==sizeof(og_changes)/sizeof(og_changes[0]) ||
           (og_changes[i+1u][0]&~63u)!=(address&~63u))
            og_dcache_clean_range((const void *)(address&~63u),64u);
    }
}

static z62_u32 og_apply(z62_u32 tt,z62_u32 trial,z62_u32 ps)
{
    if(!og_safe_for(tt,ps,trial)) return 0u;
    if(!og_pages_match(trial?0u:1u)) return 0u;
    if(!og_table_match(tt,trial?0u:1u)) return 0u;
    if(!og_safe_for(tt,ps,trial)) return 0u;
    for(z62_u32 i=0;i<OG_SECTION_COUNT;++i) {
        volatile z62_u32 *entry=(volatile z62_u32 *)(tt+4u*og_sections[i]);
        z62_u32 from=trial ? og_original_desc[i] : og_alternate_desc[i];
        z62_u32 to=trial ? og_alternate_desc[i] : og_original_desc[i];
        if(*entry==from) { *entry=to; og_dcache_clean_range((const void *)entry,4u); }
    }
    og_icache_tlb_invalidate();
    for(z62_u32 i=0;i<sizeof(og_changes)/sizeof(og_changes[0]);++i) {
        z62_u32 address=og_changes[i][0];
        if(og_byte_at(address)==og_changes[i][2u-trial])
            og_write_u8(address,og_changes[i][1u+trial]);
        if(i+1u==sizeof(og_changes)/sizeof(og_changes[0]) ||
           (og_changes[i+1u][0]&~63u)!=(address&~63u))
            og_dcache_clean_range((const void *)(address&~63u),64u);
    }
    if(!og_table_match(tt,trial) || !og_pages_match(trial) || !og_safe_for(tt,ps,trial)) {
        og_rollback(tt,trial,ps);
        return 0u;
    }
    return 1u;
}

static z62_u32 og_force_restore(z62_u32 tt)
{
    if(!og_pages_match(1u) || !og_table_match(tt,1u)) return 0u;
    for(z62_u32 i=0;i<OG_SECTION_COUNT;++i) {
        volatile z62_u32 *entry=(volatile z62_u32 *)(tt+4u*og_sections[i]);
        if(*entry==og_alternate_desc[i]) {
            *entry=og_original_desc[i];
            og_dcache_clean_range((const void *)entry,4u);
        }
    }
    og_icache_tlb_invalidate();
    for(z62_u32 i=0;i<sizeof(og_changes)/sizeof(og_changes[0]);++i) {
        z62_u32 address=og_changes[i][0];
        if(og_byte_at(address)==og_changes[i][2])
            og_write_u8(address,og_changes[i][1]);
        if(i+1u==sizeof(og_changes)/sizeof(og_changes[0]) ||
           (og_changes[i+1u][0]&~63u)!=(address&~63u))
            og_dcache_clean_range((const void *)(address&~63u),64u);
    }
    return 1u;
}

static z62_u32 og_status=OG_STATUS_OFF;
static z62_u32 og_active=0u,og_staged=0u,og_armed=0u;
static z62_u32 og_photo_count,og_photo_start,og_photo_last,og_photo_seq_start,og_photo_seq_last,og_photo_pools;
static z62_u32 og_video_count,og_video_pools,og_video_last;
static z62_u32 og_was_recording,og_restore_after_record;
static z62_u32 og_last_tick;
static z62_u32 og_preview_refresh;
static z62_u32 og_preview_refresh_tick;

#include "opengate_menu.h"
#include "opengate_page_hooks.h"

static z62_u32 og_video_preset_code(void)
{
    return (og_video_property(0xc01u)<<16)|(og_video_property(0xc02u)<<8)|og_video_property(0xc03u);
}

static z62_u32 og_video_fhd24(void)
{
    return og_video_preset_code()==((1u<<16)|(6u<<8));
}

static z62_u32 og_video_stable(z62_u32 tt,z62_u32 ps)
{
    if(!og_safe_video(tt,ps)) { og_video_count=0; return 0u; }
    z62_u32 now=og_read_u32(0x04266008u);
    if(!og_video_count || (z62_u32)(now-og_video_last)>48000u*200u || ps!=og_video_pools) {
        og_video_count=1u; og_video_pools=ps;
    } else ++og_video_count;
    og_video_last=now;
    return og_video_count>=4u;
}

static void og_video_reapply_task(void)
{
    const z62_u32 driver=0xc1868a70u;
    const z62_u32 current=og_read_u32(driver+0x8cu);
    z62_u32 result=0xffffffffu;
    if(!og_safe_video(og_table_base(),og_pool_state())) {
        og_video_reapply_result=0xfffffffdu;
        og_video_reapply_running=0u;
        return;
    }
    if(og_byte_at(driver+0x12u)==6u || og_byte_at(driver+6u)==3u ||
       og_byte_at(driver+1u)==6u || og_byte_at(driver+0x29u) ||
       og_read_u32(driver+0x90u) || og_read_u32(driver+0x94u) ||
       (current && (current<0xc0000000u || current>=0xd0000000u || (current&3u)))) goto done;
    {
        z62_u32 capture=((z62_u32 (*)(void))0x103066efu)();
        if(!capture) goto done;
        ((void (*)(z62_u32))0x10315cc9u)(capture);
        if(og_byte_at(capture)!=1u || og_byte_at(capture+1u) ||
           og_byte_at(capture+0x4d4u)!=4u || og_byte_at(capture+0x4d5u)!=1u ||
           og_byte_at(capture+0x4d6u)!=5u) {
            ((void (*)(z62_u32,z62_u32))0x10306821u)(capture,0x51a0u);
            result=0xfffffffeu;
            goto done;
        }
        ((void (*)(void))0x1031647fu)();
        og_write_u8(driver+4u,og_byte_at(driver+3u));
        result=((z62_u32 (*)(z62_u32))0x10321e21u)(capture);
        ((void (*)(z62_u32))0x1031f669u)(result);
    }
done:
    og_video_reapply_result=result;
    if(result!=0x12u) og_status=OG_STATUS_ERR_REAPPLY;
    else if(og_status==OG_STATUS_ERR_REAPPLY)
        og_status=og_active ? OG_STATUS_ACTIVE : OG_STATUS_OFF;
    og_video_reapply_running=0u;
}

static z62_u32 og_video_schedule_reapply(void)
{
    if(og_video_reapply_running) return 0u;
    og_video_reapply_running=1u;
    ((void (*)(void (*)(void),const void *,z62_u32,z62_u32))0x1031624du)
        (og_video_reapply_task,0,0,0);
    return 1u;
}

#define OG_RECORD_SLOT 0xc1f5926cu
static volatile z62_u32 og_record_native;

static void og_record_apply(void)
{
    if(og_active) return;
    z62_u32 tt=og_table_base();
    z62_u32 ps=og_pool_state();
    if(!og_safe_video(tt,ps)) return;
    if(!og_staged) {
        if(!og_prepare(tt)) {
            og_status=OG_STATUS_ERR_STOCK_PAGES;
            if(!og_table_match(tt,0u)) og_status=OG_STATUS_ERR_STOCK_TABLE;
            else if(!og_sections_ok(tt,0u) || !og_owner_ok(tt)) og_status=OG_STATUS_ERR_POOL;
            return;
        }
        og_staged=1u;
    }
    if(!og_apply(tt,1u,ps)) {
        og_status=OG_STATUS_ERR_APPLY; og_staged=0u; return;
    }
    og_active=1u; og_armed=0u; og_status=OG_STATUS_ACTIVE;
    og_video_pending_action=OG_VIDEO_ACTION_NONE;
    og_video_reapply_pending=0u;
}

static void og_record_handler(z62_u32 events)
{
    if((events&1u) && z62_opengate_mode() &&
       *(const volatile unsigned char *)RH_MOVIE_ACTIVE!=1u)
        og_record_apply();
    z62_u32 native=og_record_native;
    if(native) ((void (*)(z62_u32))native)(events);
}

static void og_record_install(void)
{
    volatile z62_u32 *slot=(volatile z62_u32 *)OG_RECORD_SLOT;
    z62_u32 current=*slot;
    if(current==(z62_u32)og_record_handler) return;
    if(!current || current==0xffffffffu) return;
    og_record_native=current;
    __asm__ volatile("dmb sy" ::: "memory");
    *slot=(z62_u32)og_record_handler;
    __asm__ volatile("dmb sy" ::: "memory");
}

static z62_u32 og_video_stage(z62_u32 tt)
{
    if(og_staged) return 1u;
    if(!og_prepare(tt)) {
        og_status=OG_STATUS_ERR_STOCK_PAGES;
        if(!og_table_match(tt,0u)) og_status=OG_STATUS_ERR_STOCK_TABLE;
        else if(!og_sections_ok(tt,0u) || !og_owner_ok(tt)) og_status=OG_STATUS_ERR_POOL;
        return 0u;
    }
    og_staged=1u;
    return 1u;
}

static void og_video_step(z62_u32 tt,z62_u32 want)
{
    z62_u32 action=og_video_pending_action;
    z62_u32 mode=og_read_u32(0xc18a7694u)&255u;
    if(action==OG_VIDEO_ACTION_OPENGATE) {
        if(!og_video_fhd24()) {
            if(!og_video_preset_switch_pending) {
                og_video_preset_switch_pending=1u;
                og_video_call_pick(OG_VIDEO_PICK_FHD24);
            }
            og_video_count=0u; og_status=OG_STATUS_WAIT;
            return;
        }
        og_video_preset_switch_pending=0u;
        if(mode!=8u) { og_video_count=0u; og_status=OG_STATUS_WAIT; return; }
        z62_u32 ps=og_pool_state();
        if(!og_video_stable(tt,ps)) { og_status=OG_STATUS_WAIT; return; }
        if(!og_video_stage(tt)) return;
        if(!og_active) {
            if(!og_apply(tt,1u,ps)) { og_status=OG_STATUS_ERR_APPLY; return; }
            og_active=1u;
        }
        og_armed=1u;
        og_restore_after_record=0u;
        og_preview_refresh=1u;
        og_video_pending_action=OG_VIDEO_ACTION_NONE;
        og_video_count=0u;
        if(og_status!=OG_STATUS_ERR_REAPPLY) og_status=OG_STATUS_ACTIVE;
    } else if(action==OG_VIDEO_ACTION_STOCK) {
        if(mode==8u) {
            z62_u32 ps=og_pool_state();
            if(!og_video_stable(tt,ps)) { og_status=OG_STATUS_WAIT; return; }
        } else if(og_active) {
            og_status=OG_STATUS_WAIT; return;
        }
        if(og_active || !og_table_match(tt,0u)) {
            z62_u32 ps=og_pool_state();
            if(!og_apply(tt,0u,ps)) { og_status=OG_STATUS_ERR_RESTORE; return; }
            og_active=0u; og_staged=0u;
        }
        og_armed=0u;
        og_restore_after_record=0u;
        z62_u32 before=og_video_preset_code();
        z62_u32 index=og_video_pending_stock;
        if(index<OG_VIDEO_ROW_COUNT) og_video_call_pick(og_video_pick_original[index]);
        z62_u32 after=og_video_preset_code();
        if(before==after) og_video_reapply_pending=1u;
        og_video_pending_stock=0xffffffffu;
        og_video_pending_action=OG_VIDEO_ACTION_NONE;
        og_status=OG_STATUS_OFF;
        og_video_count=0u;
    } else if(mode==8u || want || og_active) {
        z62_u32 ps=og_pool_state();
        if(want) {
            if(mode!=8u) { og_status=OG_STATUS_WAIT; return; }
            if(!og_video_fhd24()) {
                og_armed=0u; og_status=OG_STATUS_WAIT; return;
            }
            if(!og_active) {
                if(!og_video_stable(tt,ps)) { og_status=OG_STATUS_WAIT; return; }
                if(!og_video_stage(tt)) return;
                if(!og_apply(tt,1u,ps)) { og_status=OG_STATUS_ERR_APPLY; return; }
                og_active=1u;
                og_preview_refresh=1u;
                og_video_count=0u;
            }
            og_armed=1u;
            og_restore_after_record=0u;
            if(og_status!=OG_STATUS_ERR_REAPPLY) og_status=OG_STATUS_ACTIVE;
        } else if(og_active) {
            if(mode!=8u) { og_status=OG_STATUS_WAIT; return; }
            if(!og_video_stable(tt,ps)) { og_status=OG_STATUS_WAIT; return; }
            if(!og_apply(tt,0u,ps)) { og_status=OG_STATUS_ERR_RESTORE; return; }
            og_active=0u; og_armed=0u; og_staged=0u; og_status=OG_STATUS_OFF;
            og_video_reapply_pending=1u;
            og_video_count=0u;
        } else {
            og_armed=0u; og_status=OG_STATUS_OFF;
        }
    }
    if(og_video_reapply_pending && !og_video_reapply_running) {
        if(og_video_schedule_reapply()) og_video_reapply_pending=0u;
    }
}

static void z62_opengate_step(void)
{
    if(*(const volatile unsigned char *)0xc1d1ae48u!=1u) {
        if(og_active && og_force_restore(og_table_base())) {
            og_active=0u; og_armed=0u; og_staged=0u;
            og_restore_after_record=0u;
            og_video_reapply_pending=0u;
            og_preview_refresh=0u;
            og_status=OG_STATUS_OFF;
        }
        return;
    }
    z62_u32 now=og_read_u32(0x04266008u);
    if((z62_u32)(now-og_last_tick)<48000u*50u) return;
    og_last_tick=now;
    og_icons_install();
    if(!og_video_menu_installed) {
        if(!og_video_menu_prepare()) og_video_menu_installed=1u;
        else if(og_status==OG_STATUS_OFF) og_status=OG_STATUS_ERR_MENU;
    }
    if(og_video_menu_installed) og_menu_hooks_install();
    og_record_install();
    z62_u32 recording=*(const volatile unsigned char *)RH_MOVIE_ACTIVE==1u;
    og_was_recording=recording;
    og_video_menu_refresh_label();
    z62_u32 want=z62_opengate_mode();
    z62_u32 tt=og_table_base();
    z62_u32 mode=og_read_u32(0xc18a7694u)&255u;
    if(og_video_pending_action==OG_VIDEO_ACTION_OPENGATE && !og_video_fhd24()) {
        if(!og_video_preset_switch_pending) {
            og_video_preset_switch_pending=1u;
            og_video_call_pick(OG_VIDEO_PICK_FHD24);
        }
        og_status=OG_STATUS_WAIT;
        return;
    }
    if(!og_owner_ok(tt)) {
        if(want) og_status=OG_STATUS_WAIT;
        else if(!og_active) og_status=OG_STATUS_OFF;
        return;
    }
    if(mode==8u && og_preview_refresh) {
        if(og_preview_refresh==1u) {
            og_preview_refresh=2u;
            og_preview_refresh_tick=now;
            og_video_call_pick(OG_VIDEO_PICK_FHD25);
            og_video_count=0u;
            og_status=OG_STATUS_WAIT;
            return;
        }
        if(og_preview_refresh==2u) {
            if((z62_u32)(now-og_preview_refresh_tick)>=48000u*500u) {
                og_preview_refresh=3u;
                og_preview_refresh_tick=now;
                og_video_call_pick(OG_VIDEO_PICK_FHD24);
                og_video_count=0u;
            }
            og_status=OG_STATUS_WAIT;
            return;
        }
        if((z62_u32)(now-og_preview_refresh_tick)>=48000u*500u) {
            if(!og_video_fhd24()) {
                og_preview_refresh_tick=now;
                og_video_call_pick(OG_VIDEO_PICK_FHD24);
            } else {
                og_preview_refresh=0u;
                og_status=OG_STATUS_ACTIVE;
            }
        }
        og_status=OG_STATUS_WAIT;
        return;
    }
    if(mode==8u) {
        og_video_step(tt,want);
        og_video_menu_refresh_label();
        return;
    }
    if(mode!=11u) {
        if(og_active) {
            z62_u32 ps=og_pool_state();
            if(og_safe_for(tt,ps,0u) && og_table_match(tt,1u) && og_pages_match(1u)) {
                if(og_apply(tt,0u,ps)) {
                    og_active=0u; og_staged=0u; og_armed=0u;
                    og_restore_after_record=0u; og_status=OG_STATUS_OFF;
                } else og_status=OG_STATUS_ERR_RESTORE;
            } else og_status=OG_STATUS_WAIT;
        } else if(og_video_pending_action || want) {
            og_status=OG_STATUS_WAIT;
        } else og_status=OG_STATUS_OFF;
        return;
    }
    if(og_active || want) {
        og_photo_count=0;
        if(og_active) {
            z62_u32 ps=og_pool_state();
            if(og_safe_for(tt,ps,0u) && og_table_match(tt,1u) && og_pages_match(1u)) {
                if(og_apply(tt,0u,ps)) {
                    og_active=0u; og_staged=0u; og_armed=0u;
                    og_restore_after_record=0u;
                } else og_status=OG_STATUS_ERR_RESTORE;
            } else og_status=OG_STATUS_WAIT;
        } else {
            og_status=OG_STATUS_WAIT;
        }
        return;
    }
    if(og_video_pending_action==OG_VIDEO_ACTION_STOCK) {
        og_photo_count=0;
        if(og_active || !og_table_match(tt,0u)) {
            if(!og_photo_ok() || og_enc_handles_active()) { og_status=OG_STATUS_WAIT; return; }
            z62_u32 ps=og_pool_state();
            if(!ps || !og_safe_photo(tt,ps)) { og_status=OG_STATUS_WAIT; return; }
            if(!og_apply(tt,0u,ps)) { og_status=OG_STATUS_ERR_RESTORE; return; }
            og_active=0u; og_staged=0u; og_armed=0u;
        }
        og_armed=0u; og_restore_after_record=0u;
        z62_u32 index=og_video_pending_stock;
        if(index<OG_VIDEO_ROW_COUNT) og_video_call_pick(og_video_pick_original[index]);
        og_video_pending_stock=0xffffffffu;
        og_video_pending_action=OG_VIDEO_ACTION_NONE;
        og_status=OG_STATUS_OFF;
        return;
    }
    if(!want) {
        og_photo_count=0;
        if(!og_active) { og_status=OG_STATUS_OFF; return; }
        if(!og_photo_ok() || og_enc_handles_active()) { og_status=OG_STATUS_WAIT; return; }
        z62_u32 ps=og_pool_state();
        if(!ps || !og_safe_photo(tt,ps)) { og_status=OG_STATUS_WAIT; return; }
        if(og_apply(tt,0u,ps)) {
            og_active=0u; og_staged=0u; og_armed=0u; og_status=OG_STATUS_OFF;
        } else og_status=OG_STATUS_ERR_RESTORE;
        return;
    }
    if(og_active) {
        og_armed=0u;
        if(og_video_pending_action==OG_VIDEO_ACTION_OPENGATE) {
            og_video_pending_action=OG_VIDEO_ACTION_NONE;
            og_video_preset_switch_pending=0u;
        }
        if(og_photo_ok() && og_pool_state()) {
            z62_u32 ps=og_pool_state();
            if(og_safe_photo(tt,ps)) {
                og_status=(og_table_match(tt,1u) && og_pages_match(1u)) ?
                    OG_STATUS_ACTIVE : OG_STATUS_ERR_STOCK_TABLE;
            } else og_status=OG_STATUS_ACTIVE;
        } else og_status=OG_STATUS_ACTIVE;
        return;
    }
    if(!og_photo_ok() || og_enc_handles_active()) {
        og_photo_count=0; og_status=OG_STATUS_WAIT; return;
    }
    z62_u32 ps=og_pool_state();
    if(!ps || !og_safe_photo(tt,ps)) {
        og_photo_count=0; og_status=OG_STATUS_WAIT; return;
    }
    z62_u32 seq=og_read_u32(0xc1868ad0u);
    if(!og_photo_count || (z62_u32)(now-og_photo_last)>48000u*200u || ps!=og_photo_pools) {
        og_photo_count=1u; og_photo_start=now; og_photo_seq_start=seq; og_photo_pools=ps;
    } else if(seq!=og_photo_seq_last) {
        ++og_photo_count;
    }
    og_photo_last=now; og_photo_seq_last=seq;
    if(og_photo_count<12u || (z62_u32)(now-og_photo_start)<24000000u ||
       (z62_u32)(seq-og_photo_seq_start)<4u) {
        og_status=OG_STATUS_WAIT; return;
    }
    if(!og_staged) {
        if(!og_prepare(tt)) {
            og_status=OG_STATUS_ERR_STOCK_PAGES;
            og_photo_count=0;
            if(!og_table_match(tt,0u)) og_status=OG_STATUS_ERR_STOCK_TABLE;
            else if(!og_sections_ok(tt,0u) || !og_owner_ok(tt)) og_status=OG_STATUS_ERR_POOL;
            return;
        }
        og_staged=1u;
    }
    if(!og_safe_photo(tt,ps)) { og_photo_count=0; return; }
    if(!og_apply(tt,1u,ps)) {
        og_status=OG_STATUS_ERR_APPLY; og_staged=0u; og_photo_count=0;
        return;
    }
    og_active=1u; og_armed=0u; og_status=OG_STATUS_ACTIVE;
    if(og_video_pending_action==OG_VIDEO_ACTION_OPENGATE) {
        og_video_pending_action=OG_VIDEO_ACTION_NONE;
        og_video_preset_switch_pending=0u;
    }
    og_video_menu_refresh_label();
}

static const char * __attribute__((unused)) z62_opengate_label(void)
{
    z62_u32 want=z62_opengate_mode();
    if(og_status==OG_STATUS_ERR_APPLY) return "OpenGate 24p: E4";
    if(og_status==OG_STATUS_ERR_RESTORE) return "OpenGate 24p: E5";
    if(og_status==OG_STATUS_ERR_REAPPLY) return "OpenGate 24p: E6";
    if(og_active) return want ? "OpenGate 24p: On" : "OpenGate 24p: Restore";
    if(want && og_armed) return "OpenGate 24p: On";
    if(!want) return "OpenGate 24p: Off";
    if(og_status==OG_STATUS_ERR_POOL) return "OpenGate 24p: E1";
    if(og_status==OG_STATUS_ERR_STOCK_PAGES) return "OpenGate 24p: E2";
    if(og_status==OG_STATUS_ERR_STOCK_TABLE) return "OpenGate 24p: E3";
    if(og_status==OG_STATUS_ERR_APPLY) return "OpenGate 24p: E4";
    if(og_status==OG_STATUS_ERR_RESTORE) return "OpenGate 24p: E5";
    if(og_status==OG_STATUS_ERR_REAPPLY) return "OpenGate 24p: E6";
    if(og_status==OG_STATUS_ERR_MENU) return "OpenGate 24p: E7";
    return "OpenGate 24p: Wait";
}

#endif
#endif
