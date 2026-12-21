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

#ifndef Z62_OPENGATE_MOV
#define Z62_OPENGATE_MOV 0
#endif

#if Z62_WITH_OPENGATE

#define OG_TABLE_BASE 0xc7f00000u
#define OG_WBYTE (OG_TABLE_BASE+0xd0797u)
#define OG_R50_DESC_RAM 0xc185f468u
#define OG_R50_ACTIVE_PTR_RAM 0xc18a77acu
#define OG_ENC_REC_VA 0xc2974dd0u

#if Z62_OPENGATE_MOV
enum { OG_PAGE_COUNT=17u, OG_SECTION_COUNT=6u, OG_POOL_PAGES=OG_PAGE_COUNT+OG_SECTION_COUNT+3u,
       OG_PREVIEW_PAGE_INDEX=5u };
#else
enum { OG_PAGE_COUNT=6u, OG_SECTION_COUNT=2u, OG_POOL_PAGES=OG_PAGE_COUNT+OG_SECTION_COUNT+3u,
       OG_PREVIEW_PAGE_INDEX=5u };
#endif
#define OG_PREVIEW_PAGE 0x103e4000u
#define OG_PREVIEW_CALL_SITE 0x103e4546u
#define OG_LV_DIAG_RECORDS 16u
#define OG_LV_DIAG_WORDS 40u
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
#if Z62_OPENGATE_MOV
static const z62_u32 og_sections[OG_SECTION_COUNT]={0x103u,0x119u,0x102u,0x104u,0x109u,0x106u};
static const z62_u32 og_pages[OG_PAGE_COUNT][4]={
    {0x10306000u,0x25394e16u,0x3e47ad92u,0x9feu},
    {0x119c7000u,0x5f1327eeu,0xb2c6ca0du,0xeccu},
    {0x119c8000u,0x5a153922u,0x53614bf7u,0x624u},
    {0x119c9000u,0x681af9e5u,0x65d44f3bu,0xfaeu},
    {0x119ca000u,0x30a39a42u,0x87e52333u,0x292u},
    {OG_PREVIEW_PAGE,0x2242e4e2u,0u,0u},
    {0x119c5000u,0x9709ea60u,0xdab3dd82u,0u},
    {0x11992000u,0x7d8e8e61u,0xb36c0b82u,0u},
    {0x10266000u,0xc7786d12u,0x6dbc0b40u,0u},
    {0x10309000u,0xa0a0c88cu,0xa21246d9u,0u},
    {0x104a4000u,0xf6087f88u,0x03b3551eu,0u},
    {0x10477000u,0xb2b814bfu,0xaec355b7u,0u},
    {0x104be000u,0xe23f5c25u,0x32d823dcu,0u},
    {0x1091d000u,0xb51ea1c2u,0x0247bdb0u,0u},
    {0x10488000u,0x7ba55845u,0x551d365au,0u},
    {0x104a7000u,0xff786314u,0xcdf1c914u,0u},
    {0x106be000u,0xe3d23406u,0xbf056761u,0u}
};
#else
static const z62_u32 og_sections[OG_SECTION_COUNT]={0x103u,0x119u};
static const z62_u32 og_pages[OG_PAGE_COUNT][4]={
    {0x10306000u,0x25394e16u,0x3e47ad92u,0x9feu},
    {0x119c7000u,0x5f1327eeu,0xb2c6ca0du,0xeccu},
    {0x119c8000u,0x5a153922u,0x53614bf7u,0x624u},
    {0x119c9000u,0x681af9e5u,0x65d44f3bu,0xfaeu},
    {0x119ca000u,0x30a39a42u,0x077d20cfu,0x292u},
    {OG_PREVIEW_PAGE,0x2242e4e2u,0u,0u}
};
#endif
static const z62_u32 og_changes[][3]={
    {OG_WBYTE,0x77u,0x3fu},{OG_WBYTE+1u,1u,0u},{OG_WBYTE+2u,0x39u,0xa1u},
    {OG_TABLE_BASE+0x1408u,0x72u,0x42u},{OG_TABLE_BASE+0x1409u,4u,5u},
    {OG_TABLE_BASE+0x5346u,0x72u,0x42u},{OG_TABLE_BASE+0x5347u,4u,5u},
    {OG_TABLE_BASE+0xce286u,0x8au,0x5au},{OG_TABLE_BASE+0xce287u,5u,6u}
};

static z62_u32 og_preview_code_crc;
static z62_u32 og_mov_106_trial_crc;
static z62_u32 og_preview_l1_address;
static z62_u32 og_preview_l1_original;
static z62_u32 og_preview_desc;
static z62_u32 og_preview_stub_va;
static z62_u32 og_lv_diag[OG_LV_DIAG_RECORDS][OG_LV_DIAG_WORDS];
static volatile z62_u32 og_lv_diag_count;
static volatile z62_u32 og_lv_hook_calls;
static z62_u32 og_lv_diag_written;
static z62_u32 og_lv_diag_first_tick;
static z62_u32 og_lv_diag_file_index;
static z62_u32 og_lv_submit_hook(z62_u32 device,z62_u32 *p);

static z62_u32 og_section_alias_ok(z62_u32 index,z62_u32 value)
{
    if((value&0x40003u)!=2u) return 0u;
    z62_u32 section=og_sections[index],pa=value>>20;
    if(pa==section) return 1u;
    if(section==0x103u && pa==0xcc5u) return 1u;
#if Z62_OPENGATE_MOV
    if(section==0x102u && pa==0xcc4u) return 1u;
    if(section==0x104u && pa==0xcc6u) return 1u;
    if(section==0x106u && ((pa>=0xcc0u && pa<=0xccfu) || (pa>=0x100u && pa<=0x124u))) return 1u;
#endif
    return 0u;
}

static z62_u32 og_sections_ok(z62_u32 tt,z62_u32 trial)
{
    for(z62_u32 i=0;i<OG_SECTION_COUNT;++i) {
        z62_u32 value=og_read_u32(tt+4u*og_sections[i]);
        if(trial) {
            if(!og_alternate_desc[i] || value!=og_alternate_desc[i]) return 0u;
        } else if(og_original_desc[i]) {
            if(value!=og_original_desc[i]) return 0u;
        } else if(!og_section_alias_ok(i,value)) {
            return 0u;
        }
    }
    return 1u;
}

static z62_u32 og_page_section(z62_u32 address)
{
    z62_u32 section=address>>20;
    for(z62_u32 i=0;i<OG_SECTION_COUNT;++i)
        if(og_sections[i]==section) return i;
    return 0xffffffffu;
}

#if Z62_OPENGATE_MOV
static void og_mov_size_override(void);
static void og_store_u16(z62_u32 address,z62_u32 value)
{
    *(volatile unsigned short *)address=(unsigned short)value;
}

static void og_store_u32(z62_u32 address,z62_u32 value)
{
    *(volatile z62_u32 *)address=value;
}
#endif

static z62_u32 og_pages_match(z62_u32 trial)
{
    for(z62_u32 i=0;i<OG_PAGE_COUNT;++i) {
        z62_u32 expected;
        if(trial && i==OG_PREVIEW_PAGE_INDEX) {
            expected=og_preview_code_crc;
            if(!expected) return 0u;
        } else if(trial && og_pages[i][0]==0x106be000u) {
            expected=og_mov_106_trial_crc;
            if(!expected) return 0u;
        } else expected=trial ? og_pages[i][2] : og_pages[i][1];
        if(og_crc32((const unsigned char *)og_pages[i][0],4096u)!=expected) return 0u;
    }
    return 1u;
}

static z62_u32 og_table_match(z62_u32 tt,z62_u32 trial)
{
    if(!og_owner_ok(tt) || !og_sections_ok(tt,trial)) return 0u;
    z62_u32 height=trial ? 1346u : 1138u;
    if(!(og_half_at(OG_TABLE_BASE+0x1408u)==height &&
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
           !og_half_at(0x119ca290u) &&
           og_half_at(0x119ca004u)==(trial ? 1010u : 854u))) return 0u;
#if Z62_OPENGATE_MOV
    if(trial) {
        if(!(og_half_at(0x119ca292u)==1344u && og_half_at(0x119ca294u)==2u &&
             og_half_at(0x119ca296u)==2016u &&
             og_half_at(0x119c58e8u)==2016u && og_half_at(0x119c58eau)==1344u &&
             og_half_at(0x119921e8u)==504u && og_half_at(0x119921eau)==336u &&
             og_half_at(0x119921f8u)==504u && og_half_at(0x119921fau)==336u &&
             og_half_at(0x119922e4u)==252u && og_half_at(0x119922e6u)==168u &&
             og_half_at(0x119922f4u)==252u && og_half_at(0x119922f6u)==168u &&
             og_half_at(0x119927e0u)==2016u && og_half_at(0x119927e2u)==1344u &&
             og_half_at(0x11992804u)==2u && og_half_at(0x11992806u)==0u &&
             og_half_at(0x11992828u)==2016u && og_half_at(0x1199282au)==1344u &&
             og_half_at(0x1199284cu)==0u && og_half_at(0x1199284eu)==0u &&
             og_half_at(0x11992894u)==2016u && og_half_at(0x11992896u)==1344u &&
             og_half_at(0x119928b8u)==2u && og_half_at(0x119928bau)==0u &&
             og_half_at(0x119928dcu)==2016u && og_half_at(0x119928deu)==1344u &&
             og_half_at(0x11992900u)==0u && og_half_at(0x11992902u)==0u &&
             og_read_u32(0x10309a88u)==0x3e3000u &&
             og_byte_at(0x1047727eu)==0x2eu && og_byte_at(0x1047727fu)==0x26u &&
             (og_byte_at(0x10488446u)==0x02u && og_byte_at(0x10488447u)==0x25u) &&
             (og_byte_at(0x10266b3cu)==0xb4u && og_byte_at(0x10266b3du)==0x21u) &&
             og_read_u32(0x104a4f04u)==0x3e3000u &&
             og_read_u32(0x104a4f08u)==0xbdd800u &&
             og_read_u32(0x1048886cu)==0xbd8000u &&
             og_read_u32(0x10488870u)==0x3e3000u &&
             og_read_u32(0x10488874u)==0xba9000u &&
             og_read_u32(0x104a75dcu)==0xbd8000u &&
             og_read_u32(0x104a7506u)==0x6000f04fu &&
             og_read_u32(0x106be768u)==0x3e3000u &&
             og_read_u32(0x106be5e4u)==((z62_u32)og_mov_size_override|1u) &&
             og_byte_at(0x104be46au)==0x4fu && og_byte_at(0x104be46bu)==0xf0u &&
             og_byte_at(0x104be46cu)==0x33u && og_byte_at(0x104be46du)==0x02u &&
             og_byte_at(0x104be488u)==0x33u && og_byte_at(0x104be489u)==0x22u &&
             og_byte_at(0x104be48cu)==0x33u && og_byte_at(0x104be48du)==0x22u &&
             og_half_at(0x1091d6d4u)==2016u && og_half_at(0x1091d6d6u)==1344u &&
             og_half_at(0x1091d6e4u)==1u && og_half_at(0x1091d7f4u)==2016u &&
             og_half_at(0x1091d7f6u)==1344u && og_half_at(0x1091d804u)==1u)) return 0u;
    } else if(!(og_half_at(0x119ca292u)==1138u && og_half_at(0x119ca294u)==0u &&
                og_half_at(0x119ca296u)==2022u)) return 0u;
#else
    if(og_half_at(0x119ca292u)!=height) return 0u;
#endif
    return 1u;
}

#if Z62_OPENGATE_MOV
__attribute__((used,naked,noinline,aligned(4))) static void og_mov_size_override(void)
{
    __asm__ volatile(
        "movw r0, #0x5800\n"
        "movt r0, #0x29\n"
        "movw r1, #0x540\n"
        "movw r12, #0xe5e9\n"
        "movt r12, #0x106b\n"
        "bx r12\n");
}

static z62_u32 og_patch_mov_page(z62_u32 page,z62_u32 address)
{
    if(address==0x119c5000u) {
        og_store_u16(page+0x8e8u,2016u); og_store_u16(page+0x8eau,1344u);
        return 1u;
    }
    if(address==0x11992000u) {
        og_store_u16(page+0x1e8u,504u); og_store_u16(page+0x1eau,336u);
        og_store_u16(page+0x1f8u,504u); og_store_u16(page+0x1fau,336u);
        og_store_u16(page+0x2e4u,252u); og_store_u16(page+0x2e6u,168u);
        og_store_u16(page+0x2f4u,252u); og_store_u16(page+0x2f6u,168u);
        static const z62_u32 entries[2]={0x7e0u,0x894u};
        for(z62_u32 k=0;k<2u;++k) {
            z62_u32 off=entries[k];
            og_store_u16(page+off,2016u); og_store_u16(page+off+2u,1344u);
            og_store_u16(page+off+0x24u,2u); og_store_u16(page+off+0x26u,0u);
            og_store_u16(page+off+0x48u,2016u); og_store_u16(page+off+0x4au,1344u);
            og_store_u16(page+off+0x6cu,0u); og_store_u16(page+off+0x6eu,0u);
        }
        return 1u;
    }
    if(address==0x10266000u) {
        og_write_u8(page+0xb3cu,0xb4u);
        og_write_u8(page+0xb3du,0x21u);
        return 1u;
    }
    if(address==0x10309000u) {
        og_store_u32(page+0x882u,0x71e0f240u);
        og_store_u32(page+0x886u,0x5040f240u);
        og_store_u32(page+0xa88u,0x3e3000u);
        return 1u;
    }
    if(address==0x104a4000u) {
        og_store_u32(page+0xd04u,0x72e0f240u);
        og_store_u32(page+0xd08u,0x5340f240u);
        og_store_u32(page+0xf04u,0x3e3000u);
        return 1u;
    }
    if(address==0x10488000u) {
        og_store_u32(page+0x86cu,0xbd8000u);
        og_store_u32(page+0x870u,0x3e3000u);
        og_store_u32(page+0x874u,0xba9000u);
        og_write_u8(page+0x446u,0x02u); og_write_u8(page+0x447u,0x25u);
        return 1u;
    }
    if(address==0x104a7000u) {
        og_store_u32(page+0x506u,0x6000f04fu);
        og_store_u32(page+0x5dcu,0xbd8000u);
        return 1u;
    }
    if(address==0x106be000u) {
        og_store_u32(page+0x5e0u,0xf000f8dfu);
        og_store_u32(page+0x5e4u,((z62_u32)og_mov_size_override)|1u);
        og_store_u32(page+0x768u,0x3e3000u);
        return 1u;
    }
    if(address==0x10477000u) {
        og_write_u8(page+0x27eu,0x2eu); og_write_u8(page+0x27fu,0x26u);
        return 1u;
    }
    if(address==0x104be000u) {
        og_store_u32(page+0x46au,0x0233f04fu);
        og_write_u8(page+0x488u,0x33u); og_write_u8(page+0x489u,0x22u);
        og_write_u8(page+0x48cu,0x33u); og_write_u8(page+0x48du,0x22u);
        return 1u;
    }
    if(address==0x1091d000u) {
        for(z62_u32 k=0;k<10u;++k) {
            z62_u32 off=0x594u+(10u+k)*0x20u;
            og_store_u16(page+off,2016u);
            og_store_u16(page+off+2u,1344u);
            og_store_u16(page+off+16u,1u);
        }
        return 1u;
    }
    return 0u;
}
#endif

static z62_u32 og_prepare(z62_u32 tt)
{
    z62_u32 pool_addr=(z62_u32)og_pool;
    z62_u32 b=(pool_addr+4095u)&~4095u;
    z62_u32 used_pages=OG_SECTION_COUNT+OG_PAGE_COUNT+2u;
    if(b<0xc0000000u || b>=0xdff00000u || b<pool_addr || b-pool_addr>4096u) return 0u;
    for(z62_u32 address=b;address<b+used_pages*4096u;address+=4096u)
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
    og_preview_code_crc=0u; og_preview_l1_address=0u; og_preview_l1_original=0u;
    og_preview_desc=0u; og_preview_stub_va=0u;
    for(z62_u32 sec=0x0f5u;sec<=0x0ffu;++sec) {
        z62_u32 l1=tt+4u*sec;
        z62_u32 entry=og_read_u32(l1);
        if((entry&3u)==0u) {
            og_preview_l1_address=l1;
            og_preview_l1_original=entry;
            og_preview_stub_va=sec<<20;
            break;
        }
    }
    if(og_preview_l1_address && og_original_desc[0]) {
        z62_u32 l2_page=b+(OG_SECTION_COUNT+OG_PAGE_COUNT)*4096u;
        z62_u32 stub_page=l2_page+4096u;
        volatile z62_u32 *l2=(volatile z62_u32 *)l2_page;
        for(z62_u32 k=0;k<256u;++k) l2[k]=0u;
        l2[0]=og_pte_from_sec(og_original_desc[0],stub_page)|0x400u;
        volatile z62_u32 *stub=(volatile z62_u32 *)stub_page;
        stub[0]=0xf000f8dfu;
        stub[1]=(z62_u32)og_lv_submit_hook|1u;
        og_dcache_clean_range((const void *)l2_page,1024u);
        og_dcache_clean_range((const void *)stub_page,64u);
        og_preview_desc=l2_page|(og_original_desc[0]&0x1e0u)|((og_original_desc[0]>>16)&8u)|1u;
    }
    for(z62_u32 i=0;i<OG_PAGE_COUNT;++i) {
        z62_u32 address=og_pages[i][0],page=b+(OG_SECTION_COUNT+i)*4096u;
        for(z62_u32 j=0;j<4096u;j+=4u)
            *(volatile z62_u32 *)(page+j)=og_read_u32(address+j);
        if(i<=OG_PREVIEW_PAGE_INDEX) {
            z62_u32 offset=og_pages[i][3];
            og_write_u8(page+offset,0x42u);
            og_write_u8(page+offset+1u,i==0u ? 0x50u : 5u);
        }
        if(i==0u) {
            og_write_u8(page+0xfe5u,0x6fu); og_write_u8(page+0xfe6u,0x3eu);
            /* Preview constructor video branches: 854/852 -> 1010 (3:2). */
            og_write_u8(page+0x9ceu,0xf2u);
            og_write_u8(page+0x9d4u,0xf2u);
        }
        if(i==4u) {
#if Z62_OPENGATE_MOV
            og_store_u16(page+0x290u,0u);
            og_store_u16(page+0x292u,1344u);
            og_store_u16(page+0x294u,2u);
            og_store_u16(page+0x296u,2016u);
#endif
            og_write_u8(page+0x004u,0xf2u); og_write_u8(page+0x005u,3u);
        }
#if Z62_OPENGATE_MOV
        if(i>OG_PREVIEW_PAGE_INDEX && !og_patch_mov_page(page,address)) return 0u;
#endif
        if(i==OG_PREVIEW_PAGE_INDEX && og_preview_stub_va) {
            z62_u32 site=OG_PREVIEW_CALL_SITE;
            z62_u32 delta=(og_preview_stub_va&~1u)-(site+4u);
            z62_u32 s=(delta>>24)&1u,i1=(delta>>23)&1u,i2=(delta>>22)&1u;
            z62_u32 j1=(~(i1^s))&1u,j2=(~(i2^s))&1u;
            z62_u32 h1=0xf000u|(s<<10)|((delta>>12)&0x3ffu);
            z62_u32 h2=0xd000u|(j1<<13)|(j2<<11)|((delta>>1)&0x7ffu);
            z62_u32 off=site-address;
            og_write_u8(page+off,(z62_u32)(h1&0xffu));
            og_write_u8(page+off+1u,(z62_u32)((h1>>8)&0xffu));
            og_write_u8(page+off+2u,(z62_u32)(h2&0xffu));
            og_write_u8(page+off+3u,(z62_u32)((h2>>8)&0xffu));
        }
        z62_u32 crc=og_crc32((const unsigned char *)page,4096u);
        if(i==OG_PREVIEW_PAGE_INDEX) og_preview_code_crc=crc;
        else if(address==0x106be000u) og_mov_106_trial_crc=crc;
        else if(crc!=og_pages[i][2]) return 0u;
        z62_u32 index=og_page_section(address);
        if(index==0xffffffffu || !og_original_desc[index]) return 0u;
        ((volatile z62_u32 *)(b+index*4096u))[(address>>12)&255u]=
            og_pte_from_sec(og_original_desc[index],page)|0x400u;
        og_dcache_clean_range((const void *)page,4096u);
    }
    for(z62_u32 i=0;i<OG_SECTION_COUNT;++i)
        og_dcache_clean_range((const void *)(b+i*4096u),1024u);
    return 1u;
}

static void og_preview_set(z62_u32 installed)
{
    if(!og_preview_desc || !og_preview_l1_address) return;
    volatile z62_u32 *entry=(volatile z62_u32 *)og_preview_l1_address;
    if(installed) {
        if(*entry==og_preview_l1_original) {
            *entry=og_preview_desc;
            og_dcache_clean_range((const void *)entry,4u);
        }
    } else if(*entry==og_preview_desc) {
        *entry=og_preview_l1_original;
        og_dcache_clean_range((const void *)entry,4u);
    }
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
    og_preview_set(trial ? 0u : 1u);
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
    og_preview_set(trial ? 1u : 0u);
    og_icache_tlb_invalidate();
    for(z62_u32 i=0;i<sizeof(og_changes)/sizeof(og_changes[0]);++i) {
        z62_u32 address=og_changes[i][0];
        if(og_byte_at(address)==og_changes[i][2u-trial])
            og_write_u8(address,og_changes[i][1u+trial]);
        if(i+1u==sizeof(og_changes)/sizeof(og_changes[0]) ||
           (og_changes[i+1u][0]&~63u)!=(address&~63u))
            og_dcache_clean_range((const void *)(address&~63u),64u);
    }
    if(!og_table_match(tt,trial) || !og_pages_match(trial) ||
       (og_preview_desc && og_read_u32(og_preview_l1_address)!=
            (trial ? og_preview_desc : og_preview_l1_original))) {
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
    og_preview_set(0u);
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

static volatile z62_u32 og_x_busy,og_x_rec_seen,og_x_rec_written,og_x_lv_written,og_x_file_index;
static volatile z62_u32 og_x_rec_tick,og_x_sample_index,og_x_lv_rec_count;
static z62_u32 og_standby_first_tick;
static z62_u32 og_x_last_lv[12];
static z62_u32 og_x_emit_buf[96];
static z62_u32 og_x_lv_buf[43];
static z62_u32 og_x_sample_buf[1280];

static void og_x_emit(char tag,const z62_u32 *data,z62_u32 count)
{
    if(!Z62_OPENGATE_MOV) return;
    if(__atomic_exchange_n(&og_x_busy,1u,__ATOMIC_ACQUIRE)) return;
    char path[16]={'A',':','\\','O','G','X','0','0','0','.','B','I','N',0,0,0};
    path[5]=tag;
    int file=-1;
    for(z62_u32 n=0;n<1000u && file<0;++n) {
        z62_u32 index=(og_x_file_index+n)%1000u;
        path[6]=(char)('0'+(index/100u));
        path[7]=(char)('0'+(index/10u)%10u);
        path[8]=(char)('0'+(index%10u));
        for(z62_u32 volume=0;volume<2u;++volume) {
            path[0]=volume ? 'B' : 'A';
            if(raw12_export_exists(path)) continue;
            file=RH_CALL(0x105c1897,int,const char *,z62_u32)(path,0);
            if(file>=0) { og_x_file_index=index+1u; break; }
        }
    }
    if(file>=0) {
        raw12_export_write(file,(void *)data,count*sizeof(z62_u32));
        RH_CALL(0x105c1749,z62_u32,int)(file);
    }
    __atomic_store_n(&og_x_busy,0u,__ATOMIC_RELEASE);
}

#if Z62_OPENGATE_MOV
static void og_x_record_emit(z62_u32 events)
{
    if(__atomic_exchange_n(&og_x_rec_written,1u,__ATOMIC_ACQ_REL)) return;
    z62_u32 tick=og_read_u32(0x04266008u);
    __atomic_store_n(&og_x_rec_tick,tick,__ATOMIC_RELEASE);
    __atomic_store_n(&og_x_rec_seen,1u,__ATOMIC_RELEASE);
    z62_u32 *b=og_x_emit_buf;
    for(z62_u32 i=0;i<96u;++i) b[i]=0u;
    b[0]=0x3147524fu; b[1]=tick; b[2]=events;
    b[3]=*(const volatile unsigned char *)RH_MOVIE_ACTIVE;
    b[4]=og_read_u32(0xc18a7694u)&255u; b[5]=og_status; b[6]=og_active;
    b[7]=z62_opengate_kind(); b[8]=og_lv_hook_calls;
    static const z62_u32 regs[12]={
        0x20069d00u,0x20069d04u,0x20069e78u,0x20069e7cu,0x20069ed4u,0x20069e80u,
        0x20069518u,0x2006951cu,0x20380048u,0x2038030cu,0x2006850cu,0x2006123cu
    };
    for(z62_u32 i=0;i<12u;++i) b[10u+i]=og_read_u32(regs[i]);
    for(z62_u32 i=0;i<74u;++i) b[22u+i]=og_read_u32(0xc1d41c40u+4u*i);
    og_x_emit('R',b,96u);
}

static void og_x_extra_diag(z62_u32 *b,z62_u32 *n);

static void og_x_sample_emit(z62_u32 tick,z62_u32 started,z62_u32 index)
{
    z62_u32 *b=og_x_sample_buf;
    for(z62_u32 i=0;i<1280u;++i) b[i]=0u;
    z62_u32 n=0;
    b[n++]=0x3154474fu; b[n++]=tick; b[n++]=tick-started; b[n++]=index;
    b[n++]=*(const volatile unsigned char *)RH_MOVIE_ACTIVE;
    b[n++]=og_read_u32(0xc18a7694u)&255u; b[n++]=og_status; b[n++]=og_active;
    b[n++]=z62_opengate_kind(); b[n++]=og_lv_hook_calls; b[n++]=og_x_lv_rec_count;
    for(z62_u32 i=0;i<12u;++i) b[n++]=og_x_last_lv[i];
    for(z62_u32 i=0;i<96u;++i) b[n++]=og_read_u32(0xc1d41c40u+4u*i);
    for(z62_u32 i=0;i<48u;++i) b[n++]=og_read_u32(0xc2974dd0u+4u*i);
    for(z62_u32 i=0;i<64u;++i) b[n++]=og_read_u32(0xc1808d40u+4u*i);
    for(z62_u32 i=0;i<64u;++i) b[n++]=og_read_u32(0xc1d41f08u+4u*i);
    static const z62_u32 regs[12]={
        0x20069d00u,0x20069d04u,0x20069e78u,0x20069e7cu,0x20069ed4u,0x20069e80u,
        0x20069518u,0x2006951cu,0x20380048u,0x2038030cu,0x2006850cu,0x2006123cu
    };
    for(z62_u32 i=0;i<12u;++i) b[n++]=og_read_u32(regs[i]);
    for(z62_u32 i=0;i<24u;++i) b[n++]=og_read_u32(0xc1f58da8u+4u*i);
    for(z62_u32 i=0;i<32u;++i) b[n++]=og_read_u32(0xc1f58e40u+4u*i);
    for(z62_u32 i=0;i<64u;++i) b[n++]=og_read_u32(0xc1d41b08u+4u*i);
    for(z62_u32 i=0;i<32u;++i) b[n++]=og_read_u32(0xc1f58ed0u+4u*i);
    static const z62_u32 classes[9]={0x2cu,0x2du,0x2eu,0x2fu,0x30u,0x31u,0x32u,0x33u,0x34u};
    for(z62_u32 c=0;c<9u;++c) {
        z62_u32 base=0xc1d6b6acu+classes[c]*0x2f70u;
        for(z62_u32 i=0;i<32u;++i) b[n++]=og_read_u32(base+4u*i);
        for(z62_u32 i=0;i<32u;++i) b[n++]=og_read_u32(base+0x2ef0u+4u*i);
    }
    og_x_extra_diag(b,&n);
    og_x_emit('T',b,n);
}
#endif

__attribute__((used,noinline)) static z62_u32 og_lv_submit_hook(z62_u32 device,z62_u32 *p)
{
    z62_u32 calls=__atomic_load_n(&og_lv_hook_calls,__ATOMIC_RELAXED);
    __atomic_store_n(&og_lv_hook_calls,calls+1u,__ATOMIC_RELAXED);
    if(device || (p[0]&255u) || p[4]!=1u || p[7]!=1u)
        return ((z62_u32 (*)(z62_u32,const z62_u32 *))0x104da113u)(
            device,(const z62_u32 *)p);
    z62_u32 active=(og_active && z62_opengate_mode() &&
                    (og_read_u32(0xc18a7694u)&255u)==8u) ? 1u : 0u;
    z62_u32 sw=(p[6]&65535u)-(p[5]&65535u);
    z62_u32 sh=(p[6]>>16)-(p[5]>>16);
    z62_u32 x=p[8]&65535u,y=p[8]>>16;
    z62_u32 w=(p[9]&65535u)-x,h=(p[9]>>16)-y;
    z62_u32 unit=(!p[10] ||
        (p[10]==1u && (p[11]==0x00010100u || p[11]==0x00010101u) &&
         (p[12]&65535u)==0x0101u)) ? 1u : 0u;
    z62_u32 direct=(sh==680u && p[3]==(1024u|(704u<<16)) &&
        (y==52u||y==54u) && p[61] && p[62]>p[61] &&
        p[62]-p[61]==0x12d400u) ? 1u : 0u;
    z62_u32 src=(sw==1024u && sh==576u) ? 1u :
                (sw==960u && sh==560u) ? 2u :
                (direct ? 3u : 0u);
    z62_u32 match=(!p[5] && !x && y>=52u && y<=54u && w==1024u && h==576u &&
        unit && src) ? 1u : 0u;
    z62_u32 x_take=0u;
    if(Z62_OPENGATE_MOV && __atomic_load_n(&og_x_rec_seen,__ATOMIC_ACQUIRE) &&
       !__atomic_load_n(&og_x_lv_written,__ATOMIC_ACQUIRE)) {
        if(!__atomic_exchange_n(&og_x_lv_written,1u,__ATOMIC_ACQ_REL)) {
            x_take=1u;
            z62_u32 *b=og_x_lv_buf;
            for(z62_u32 i=0;i<43u;++i) b[i]=0u;
            b[0]=0x314b474fu; b[1]=og_read_u32(0x04266008u); b[2]=calls+1u;
            b[3]=*(const volatile unsigned char *)RH_MOVIE_ACTIVE;
            b[4]=og_read_u32(0xc18a7694u)&255u; b[5]=og_status; b[6]=og_active;
            b[7]=z62_opengate_kind();
            for(z62_u32 i=0;i<16u;++i) b[8u+i]=p[i];
            b[24]=p[61]; b[25]=p[62];
            b[26]=sw; b[27]=sh; b[28]=w; b[29]=h; b[30]=x; b[31]=y;
            b[32]=(active?1u:0u)|(match?2u:0u)|(direct?4u:0u)|(unit?8u:0u)|(src<<4);
            b[33]=p[3]; b[34]=p[5]; b[35]=p[6]; b[36]=p[7]; b[37]=device;
        }
    }
    z62_u32 idx=0xffffffffu;
    if(active && !og_lv_diag_written) {
        idx=__atomic_load_n(&og_lv_diag_count,__ATOMIC_RELAXED);
        if(idx<OG_LV_DIAG_RECORDS) {
            z62_u32 *r=og_lv_diag[idx];
            r[0]=og_read_u32(0x04266008u);
            r[1]=device;
            for(z62_u32 i=0;i<16u;++i) r[2u+i]=p[i];
            r[18]=p[61]; r[19]=p[62];
            r[20]=sw; r[21]=sh; r[22]=w; r[23]=h; r[24]=x; r[25]=y;
            r[26]=(active?1u:0u)|(match?2u:0u)|(direct?4u:0u)|(unit?8u:0u)|(src<<4);
            r[27]=(og_read_u32(0xc18a7694u)&255u)|(og_active<<8)|(z62_opengate_kind()<<16);
            r[28]=p[8]; r[29]=p[9]; r[30]=p[10]; r[31]=p[11]; r[32]=p[12]; r[33]=p[3];
            for(z62_u32 i=34u;i<OG_LV_DIAG_WORDS;++i) r[i]=0u;
            __atomic_store_n(&og_lv_diag_count,idx+1u,__ATOMIC_RELEASE);
            if(idx==0u) og_lv_diag_first_tick=r[0];
        } else idx=0xffffffffu;
    }
    z62_u32 keep_stock=(*(const volatile unsigned char *)RH_MOVIE_ACTIVE==1u) ? 1u : 0u;
    if(match && !keep_stock) {
        p[8]=0u;
        p[9]=1024u|(680u<<16);
        p[10]=1u;
        if(src==3u) {
            p[11]=0x00010100u;
            p[12]=(p[12]&0xffff0000u)|0x0101u;
        } else if(src==2u) {
            p[11]=0x000f1001u;
            p[12]=(p[12]&0xffff0000u)|0x0e11u;
        } else {
            p[11]=0x00010101u;
            p[12]=(p[12]&0xffff0000u)|0x0b0du;
        }
    }
    z62_u32 result=((z62_u32 (*)(z62_u32,const z62_u32 *))0x104da113u)(
        device,(const z62_u32 *)p);
    if(idx!=0xffffffffu) {
        z62_u32 *r=og_lv_diag[idx];
        r[34]=p[8]; r[35]=p[9]; r[36]=p[10]; r[37]=p[11]; r[38]=p[12]; r[39]=result;
    }
    if(x_take) {
        z62_u32 *b=og_x_lv_buf;
        b[38]=p[8]; b[39]=p[9]; b[40]=p[10]; b[41]=p[11]; b[42]=result;
        og_x_emit('K',b,43u);
    }
    if(Z62_OPENGATE_MOV && __atomic_load_n(&og_x_rec_seen,__ATOMIC_ACQUIRE)) {
        __atomic_add_fetch(&og_x_lv_rec_count,1u,__ATOMIC_RELAXED);
        og_x_last_lv[0]=p[8]; og_x_last_lv[1]=p[9]; og_x_last_lv[2]=p[10];
        og_x_last_lv[3]=p[11]; og_x_last_lv[4]=p[12]; og_x_last_lv[5]=p[3];
        og_x_last_lv[6]=p[61]; og_x_last_lv[7]=p[62];
        og_x_last_lv[8]=result; og_x_last_lv[9]=sw|(sh<<16);
        og_x_last_lv[10]=x|(y<<16); og_x_last_lv[11]=p[4]|(p[7]<<16);
    }
    return result;
}

static void og_lv_diag_write(void)
{
    if(og_lv_diag_written) return;
    z62_u32 count=__atomic_load_n(&og_lv_diag_count,__ATOMIC_ACQUIRE);
    if(!count) return;
    z62_u32 now=og_read_u32(0x04266008u);
    if(count<8u && (z62_u32)(now-og_lv_diag_first_tick)<48000u*1000u) return;
    og_lv_diag_written=1u;
    z62_u32 hdr[32];
    for(z62_u32 i=0;i<32u;++i) hdr[i]=0u;
    hdr[0]=0x314c474fu; hdr[1]=1u; hdr[2]=count; hdr[3]=og_lv_hook_calls;
    hdr[4]=og_read_u32(0xc18a7694u)&255u; hdr[5]=og_active; hdr[6]=z62_opengate_kind();
    hdr[7]=og_status; hdr[8]=og_preview_stub_va; hdr[9]=og_preview_l1_address;
    hdr[10]=og_preview_l1_address ? og_read_u32(og_preview_l1_address) : 0u;
    hdr[11]=og_read_u32(0x20069518u); hdr[12]=og_read_u32(0x2006951cu);
    hdr[13]=og_read_u32(0x20380048u); hdr[14]=og_read_u32(0x20069e78u);
    hdr[15]=og_read_u32(0x20069e7cu); hdr[16]=og_read_u32(0x20069ed4u);
    hdr[17]=og_read_u32(0x20069d00u); hdr[18]=og_read_u32(0x20069d04u);
    hdr[19]=og_read_u32(0x2038030cu); hdr[20]=og_read_u32(0x20069e80u);
    hdr[21]=og_read_u32(0x2006850cu); hdr[22]=og_read_u32(0x2006123cu);
    hdr[23]=now; hdr[24]=og_preview_code_crc; hdr[25]=og_preview_desc;
    char path[16]={'A',':','\\','O','G','L','0','0','0','.','B','I','N',0,0,0};
    int file=-1;
    for(z62_u32 n=0;n<1000u && file<0;++n) {
        z62_u32 index=(og_lv_diag_file_index+n)%1000u;
        path[7]=(char)('0'+(index/100u));
        path[8]=(char)('0'+(index/10u)%10u);
        path[9]=(char)('0'+(index%10u));
        for(z62_u32 volume=0;volume<2u;++volume) {
            path[0]=volume ? 'B' : 'A';
            if(raw12_export_exists(path)) continue;
            file=RH_CALL(0x105c1897,int,const char *,z62_u32)(path,0);
            if(file>=0) { og_lv_diag_file_index=index+1u; break; }
        }
    }
    if(file<0) return;
    raw12_export_write(file,hdr,sizeof(hdr));
    raw12_export_write(file,og_lv_diag,count*OG_LV_DIAG_WORDS*sizeof(z62_u32));
    RH_CALL(0x105c1749,z62_u32,int)(file);
}

#if Z62_OPENGATE_MOV
static z62_u32 og_mov_diag[208];
static z62_u32 og_mov_seen,og_mov_diag_written,og_mov_file_index;
static z62_u32 og_mov_capture_pending;

static void og_mov_diag_write(void);

static void og_mov_diag_capture(void)
{
    if(og_mov_seen) return;
    og_mov_seen=1u;
    z62_u32 *w=og_mov_diag;
    for(z62_u32 i=0;i<208u;++i) w[i]=0u;
    w[0]=0x314d474fu; w[1]=1u;
    w[2]=z62_opengate_kind(); w[3]=og_status; w[4]=og_active;
    w[5]=og_read_u32(0x04266008u); w[6]=z62_opengate_mode();
    w[7]=*(const volatile unsigned char *)RH_MOVIE_ACTIVE;
    static const z62_u32 regs[12]={
        0x20069d00u,0x20069d04u,0x20069e78u,0x20069e7cu,0x20069ed4u,0x20069e80u,
        0x20069518u,0x2006951cu,0x20380048u,0x2038030cu,0x2006850cu,0x2006123cu
    };
    for(z62_u32 i=0;i<12u;++i) w[8u+i]=og_read_u32(regs[i]);
    for(z62_u32 i=0;i<64u;++i) w[24u+i]=og_read_u32(0xc1808d40u+4u*i);
    for(z62_u32 i=0;i<96u;++i) w[88u+i]=og_read_u32(0xc1d41c40u+4u*i);
    static const z62_u32 pool[6]={0xc26a0e10u,0xc26a0e14u,0xc26a0e18u,0xc26a0e20u,0xc26a0e28u,0xc26a0e2cu};
    for(z62_u32 i=0;i<6u;++i) w[184u+i]=og_read_u32(pool[i]);
    w[190]=og_read_u32(0x10309a88u);
    w[191]=og_read_u32(0x104a4f04u);
}

static void __attribute__((unused)) og_mov_diag_write(void)
{
    if(!og_mov_seen || og_mov_diag_written) return;
    og_mov_diag_written=1u;
    char path[16]={'A',':','\\','O','G','M','0','0','0','.','B','I','N',0,0,0};
    int file=-1;
    for(z62_u32 n=0;n<1000u && file<0;++n) {
        z62_u32 index=(og_mov_file_index+n)%1000u;
        path[6]=(char)('0'+(index/100u));
        path[7]=(char)('0'+(index/10u)%10u);
        path[8]=(char)('0'+(index%10u));
        for(z62_u32 volume=0;volume<2u;++volume) {
            path[0]=volume ? 'B' : 'A';
            if(raw12_export_exists(path)) continue;
            file=RH_CALL(0x105c1897,int,const char *,z62_u32)(path,0);
            if(file>=0) { og_mov_file_index=index+1u; break; }
        }
    }
    if(file<0) return;
    raw12_export_write(file,og_mov_diag,sizeof(og_mov_diag));
    RH_CALL(0x105c1749,z62_u32,int)(file);
}

static z62_u32 og_diag_dump[1024];
static z62_u32 og_diag_done,og_diag_file_index;
static void og_diag_emit(void)
{
    if(og_diag_done) return;
    og_diag_done=1u;
    z62_u32 *w=og_diag_dump;
    z62_u32 n=0;
    for(z62_u32 i=0;i<1024u;++i) w[i]=0u;
    w[n++]=0x3144474fu; w[n++]=1u;
    w[n++]=og_read_u32(0x04266008u);
    w[n++]=z62_opengate_kind(); w[n++]=og_status; w[n++]=og_active;
    w[n++]=*(const volatile unsigned char *)RH_MOVIE_ACTIVE;
    w[n++]=og_read_u32(0xc18a7694u);
    for(z62_u32 i=0;i<24u;++i) w[n++]=og_read_u32(0xc1f58da8u+4u*i);
    for(z62_u32 i=0;i<32u;++i) w[n++]=og_read_u32(0xc1f58e40u+4u*i);
    static const z62_u32 classes[9]={
        0x2cu,0x2du,0x2eu,0x2fu,0x30u,0x31u,0x32u,0x33u,0x34u
    };
    for(z62_u32 c=0;c<9u;++c)
        for(z62_u32 i=0;i<14u;++i)
            w[n++]=og_read_u32(0xc1e93ffcu+classes[c]*0x38u+4u*i);
    for(z62_u32 c=0;c<9u;++c) {
        z62_u32 base=0xc1d6b6acu+classes[c]*0x2f70u;
        for(z62_u32 i=0;i<32u;++i) w[n++]=og_read_u32(base+4u*i);
        for(z62_u32 i=0;i<32u;++i) w[n++]=og_read_u32(base+0x2ef0u+4u*i);
    }
    for(z62_u32 i=0;i<16u;++i) w[n++]=og_read_u32(0xc26a0e10u+4u*i);
    char path[16]={'A',':','\\','O','G','D','0','0','0','.','B','I','N',0,0,0};
    int file=-1;
    for(z62_u32 k=0;k<1000u && file<0;++k) {
        z62_u32 index=(og_diag_file_index+k)%1000u;
        path[6]=(char)('0'+(index/100u));
        path[7]=(char)('0'+(index/10u)%10u);
        path[8]=(char)('0'+(index%10u));
        for(z62_u32 volume=0;volume<2u;++volume) {
            path[0]=volume ? 'B' : 'A';
            if(raw12_export_exists(path)) continue;
            file=RH_CALL(0x105c1897,int,const char *,z62_u32)(path,0);
            if(file>=0) { og_diag_file_index=index+1u; break; }
        }
    }
    if(file<0) return;
    raw12_export_write(file,og_diag_dump,1000u*sizeof(z62_u32));
    RH_CALL(0x105c1749,z62_u32,int)(file);
}
#endif

#include "opengate_menu.h"
#include "opengate_page_hooks.h"

static z62_u32 og_video_preset_code(void)
{
    return (og_video_property(0xc01u)<<16)|(og_video_property(0xc02u)<<8)|og_video_property(0xc03u);
}

static z62_u32 og_video_target_rate(void)
{
    switch(z62_opengate_kind()) {
    case 2u: return 2u;
    case 3u: return 5u;
    case 4u: return 4u;
    case 5u: return 3u;
    default: return 6u;
    }
}

static z62_u32 og_video_target_pick(void)
{
    switch(z62_opengate_kind()) {
    case 2u: return OG_VIDEO_PICK_FHD60;
    case 3u: return OG_VIDEO_PICK_FHD25;
    case 4u: return OG_VIDEO_PICK_FHD30;
    case 5u: return OG_VIDEO_PICK_FHD50;
    default: return OG_VIDEO_PICK_FHD24;
    }
}

static z62_u32 og_video_preset_ok(void)
{
    return og_video_preset_code()==((1u<<16)|(og_video_target_rate()<<8));
}

static void og_x_extra_diag(z62_u32 *b,z62_u32 *n)
{
    z62_u32 tt=og_table_base();
    z62_u32 ps=og_pool_state();
    b[(*n)++]=og_video_preset_code();
    b[(*n)++]=og_video_pending_action;
    b[(*n)++]=og_video_preset_switch_pending;
    b[(*n)++]=og_video_count;
    b[(*n)++]=og_owner_ok(tt)?1u:0u;
    b[(*n)++]=og_staged;
    b[(*n)++]=og_video_target_rate();
    b[(*n)++]=og_armed;
    b[(*n)++]=ps;
    b[(*n)++]=og_enc_handles_active()?1u:0u;
    b[(*n)++]=og_safe_video(tt,ps)?1u:0u;
    b[(*n)++]=og_mapped(tt,0xc29u)?1u:0u;
    b[(*n)++]=og_mapped(tt,0xc26u)?1u:0u;
    b[(*n)++]=og_mapped_io(tt,0x200u)?1u:0u;
    b[(*n)++]=og_mapped_io(tt,0x203u)?1u:0u;
    b[(*n)++]=og_read_u32(0x2006123cu);
    for(z62_u32 i=0;i<8u;++i) b[(*n)++]=og_read_u32(0xc26a0e10u+4u*i);
}

static volatile z62_u32 og_x_standby_index;
static z62_u32 og_x_standby_buf[128];

static void og_x_standby_emit(z62_u32 tick,z62_u32 index)
{
    z62_u32 *b=og_x_standby_buf;
    for(z62_u32 i=0;i<128u;++i) b[i]=0u;
    z62_u32 n=0;
    b[n++]=0x3153474fu; b[n++]=tick; b[n++]=index;
    b[n++]=og_read_u32(0xc18a7694u)&255u;
    b[n++]=*(const volatile unsigned char *)RH_MOVIE_ACTIVE;
    b[n++]=og_status; b[n++]=og_active; b[n++]=z62_opengate_kind();
    og_x_extra_diag(b,&n);
    og_x_emit('S',b,n);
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
           og_byte_at(capture+0x4d6u)!=og_video_target_rate()) {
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
#if Z62_OPENGATE_MOV
    if(events&1u) og_x_record_emit(events);
#endif
    if((events&1u) && z62_opengate_mode()) {
#if Z62_OPENGATE_MOV
        if(og_active) og_mov_capture_pending=1u;
#endif
        if(*(const volatile unsigned char *)RH_MOVIE_ACTIVE!=1u)
            og_record_apply();
    }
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
        if(!og_video_preset_ok()) {
            if(!og_video_preset_switch_pending) {
                og_video_preset_switch_pending=1u;
                og_video_call_pick(og_video_target_pick());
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
        og_preview_refresh=0u;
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
            if(!og_video_preset_ok()) {
                if(!og_video_preset_switch_pending) {
                    og_video_preset_switch_pending=1u;
                    og_video_call_pick(og_video_target_pick());
                }
                og_armed=0u; og_status=OG_STATUS_WAIT; return;
            }
            og_video_preset_switch_pending=0u;
            if(!og_active) {
                if(!og_video_stable(tt,ps)) { og_status=OG_STATUS_WAIT; return; }
                if(!og_video_stage(tt)) return;
                if(!og_apply(tt,1u,ps)) { og_status=OG_STATUS_ERR_APPLY; return; }
                og_active=1u;
                og_preview_refresh=0u;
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
    og_lv_diag_write();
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
#if Z62_OPENGATE_MOV
    if((recording || og_mov_capture_pending) && og_active) {
        og_mov_capture_pending=0u;
        og_mov_diag_capture();
    } else if(!recording) og_mov_capture_pending=0u;
    {
        z62_u32 started=__atomic_load_n(&og_x_rec_tick,__ATOMIC_ACQUIRE);
        static const z62_u32 thresholds[4]={24000000u,48000000u,96000000u,144000000u};
        if(started && recording) {
            z62_u32 idx=__atomic_load_n(&og_x_sample_index,__ATOMIC_RELAXED);
            while(idx<4u && (z62_u32)(now-started)>=thresholds[idx]) {
                og_x_sample_emit(now,started,idx);
                idx++;
                __atomic_store_n(&og_x_sample_index,idx,__ATOMIC_RELEASE);
            }
        }
    }
    {
        z62_u32 mode_now=og_read_u32(0xc18a7694u)&255u;
        z62_u32 idx=__atomic_load_n(&og_x_standby_index,__ATOMIC_RELAXED);
        if(!recording && mode_now==8u && z62_opengate_mode() && idx<4u) {
            static const z62_u32 sth[4]={24000000u,48000000u,96000000u,144000000u};
            z62_u32 first=og_standby_first_tick;
            if(!first) { og_standby_first_tick=now; first=now; }
            if((z62_u32)(now-first)>=sth[idx]) {
                og_x_standby_emit(now,idx);
                idx++;
                __atomic_store_n(&og_x_standby_index,idx,__ATOMIC_RELEASE);
            }
        }
    }
    if(!recording && og_mov_seen) {
        og_mov_seen=0u; og_mov_diag_written=0u;
    }
#endif
    og_video_menu_refresh_label();
#if Z62_OPENGATE_MOV
    if(!recording && og_active && !og_diag_done) og_diag_emit();
#endif
    z62_u32 want=z62_opengate_mode();
    z62_u32 tt=og_table_base();
    z62_u32 mode=og_read_u32(0xc18a7694u)&255u;
    if(og_video_pending_action==OG_VIDEO_ACTION_OPENGATE && !og_video_preset_ok()) {
        if(!og_video_preset_switch_pending) {
            og_video_preset_switch_pending=1u;
            og_video_call_pick(og_video_target_pick());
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
            if(!og_video_preset_ok()) {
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
#if Z62_OPENGATE_MOV
    og_photo_count=0;
    if(og_active) {
        if(!og_photo_ok() || og_enc_handles_active()) { og_status=OG_STATUS_WAIT; return; }
        z62_u32 ps=og_pool_state();
        if(!ps || !og_safe_photo(tt,ps)) { og_status=OG_STATUS_WAIT; return; }
        if(og_apply(tt,0u,ps)) {
            og_active=0u; og_staged=0u; og_armed=0u; og_status=OG_STATUS_OFF;
        } else og_status=OG_STATUS_ERR_RESTORE;
        return;
    }
    if(og_video_pending_action==OG_VIDEO_ACTION_OPENGATE) {
        og_video_pending_action=OG_VIDEO_ACTION_NONE;
        og_video_preset_switch_pending=0u;
    }
    og_status=(want || og_video_pending_action) ? OG_STATUS_WAIT : OG_STATUS_OFF;
    return;
#else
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
#endif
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
