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
#ifndef Z62_OPENGATE_PHOTO_QUIET
#define Z62_OPENGATE_PHOTO_QUIET 1
#endif
#ifndef Z62_OPENGATE_BSS_PAD
#define Z62_OPENGATE_BSS_PAD 0
#endif
#ifndef Z62_OPENGATE_NO_PHOTO_APPLY
#define Z62_OPENGATE_NO_PHOTO_APPLY 0
#endif
#ifndef Z62_OPENGATE_MOV_PHOTO_APPLY
#define Z62_OPENGATE_MOV_PHOTO_APPLY 0
#endif

#ifndef Z62_OPENGATE_DIAG
#define Z62_OPENGATE_DIAG 0
#endif

#if Z62_WITH_OPENGATE

#define OG_TABLE_BASE 0xc7f00000u
#define OG_WBYTE (OG_TABLE_BASE+0xd0797u)
#define OG_R50_DESC_RAM 0xc185f468u
#define OG_R50_ACTIVE_PTR_RAM 0xc18a77acu
#define OG_ENC_REC_VA 0xc2974dd0u

#if Z62_OPENGATE_MOV
enum { OG_PAGE_COUNT=26u, OG_SECTION_COUNT=7u, OG_CAPTURE_PAGES=19u,
       OG_CAPTURE_SECTIONS=5u, OG_POOL_PAGES=OG_PAGE_COUNT+OG_SECTION_COUNT+3u,
       OG_PREVIEW_PAGE_INDEX=0xffffffffu };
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

/* Hide the native 16:9 movie frame guide while OpenGate is selected. The
 * native UI draws the frame guide as four filled rectangles into its own
 * 720x480 ARGB live view layer (surface pointer at 0xc181d3a8+8); the rest of
 * that layer is transparent. When the movie live view is active and OpenGate
 * is selected, clear the guide pixels (color 0xff464646) in that layer after
 * the native update and flush the changed lines to memory. */
#define OG_FRAME_LAYER_SLOT 0xc181d3b0u
#define OG_FRAME_LAYER_WIDTH 720u
#define OG_FRAME_LAYER_HEIGHT 480u
#define OG_FRAME_LAYER_BYTES (OG_FRAME_LAYER_WIDTH*OG_FRAME_LAYER_HEIGHT*4u)
#define OG_FRAME_GUIDE_COLOR 0xff464646u
#define OG_OVERLAY_SIZE 0x1063839bu
#define OG_LIVE_UPDATE_SLOT 0xc1821b6cu
#define OG_LIVE_UPDATE_STOCK 0x104e9845u

static void og_dcache_clean_range(const void *address,z62_u32 length)
{
    z62_u32 start=((z62_u32)address)&~31u;
    z62_u32 end=(((z62_u32)address)+length+31u)&~31u;
    __asm__ volatile("dsb sy" ::: "memory");
    for(z62_u32 p=start;p<end;p+=32u)
        __asm__ volatile("mcr p15, 0, %0, c7, c10, 1" :: "r"(p) : "memory");
    __asm__ volatile("dsb sy" ::: "memory");
}

static z62_u32 og_overlay_video_live(void)
{
    if(og_read_u32(0xc253dab8u)>1u) return 0u;
    if(*(const volatile unsigned char *)0xc1821b4cu!=0u) return 0u;
    if(og_read_u32(0xc202f7e4u)!=0xc1821b50u) return 0u;
    if(og_read_u32(0xc181dae8u)) return 0u;
    unsigned menu=*(const volatile unsigned char *)(0xc1824eb4u+0x6cu);
    unsigned playback=*(const volatile unsigned char *)(0xc182814cu+0x6cu);
    if((menu>=1u && menu<=3u) || (playback>=1u && playback<=3u)) return 0u;
    if(*(const volatile unsigned char *)(0xc202bf40u+0x1a6u)) return 0u;
    unsigned snapshot=*(const volatile unsigned char *)0xc202bf40u;
    if(snapshot!=0u) {
        if((snapshot!=2u && snapshot!=5u) ||
           *(const volatile unsigned char *)(0xc202bf40u+0x19eu)) return 0u;
    }
    if(*(const volatile unsigned char *)0xc181dabdu!=0u) return 0u;
    if(!(og_read_u32(0xc181d3ccu)&1u) || !og_read_u32(0xc181d3acu)) return 0u;
    const unsigned short *size=((const unsigned short *(*)(z62_u32))OG_OVERLAY_SIZE)(0u);
    if(!size || size[0]!=720u || size[1]!=480u) return 0u;
    return 1u;
}

static z62_u32 og_frame_layer_surface(void)
{
    z62_u32 surface=*(const volatile z62_u32 *)OG_FRAME_LAYER_SLOT;
    if((surface&3u) || surface<0x80000000u || surface>0xe0000000u-OG_FRAME_LAYER_BYTES)
        return 0u;
    return surface;
}

static void og_frame_border_clear_row(volatile z62_u32 *pixels,z62_u32 row,unsigned *changed)
{
    volatile z62_u32 *rowp=pixels+row*OG_FRAME_LAYER_WIDTH;
    for(z62_u32 x=0;x<OG_FRAME_LAYER_WIDTH;++x) {
        if(rowp[x]==OG_FRAME_GUIDE_COLOR) {
            rowp[x]=0u;
            *changed=1u;
        }
    }
}

static void og_frame_border_update(void)
{
    if(!z62_opengate_mode()) return;
    if(og_read_u32(0xc253dab8u)!=1u) return;
    if(!og_overlay_video_live()) return;
    z62_u32 surface=og_frame_layer_surface();
    if(!surface) return;
    volatile z62_u32 *pixels=(volatile z62_u32 *)surface;
    unsigned changed=0u;
    og_frame_border_clear_row(pixels,36u,&changed);
    og_frame_border_clear_row(pixels,37u,&changed);
    og_frame_border_clear_row(pixels,442u,&changed);
    og_frame_border_clear_row(pixels,443u,&changed);
    for(z62_u32 y=36u;y<=443u;++y) {
        volatile z62_u32 *row=pixels+y*OG_FRAME_LAYER_WIDTH;
        if(row[0]==OG_FRAME_GUIDE_COLOR) { row[0]=0u; changed=1u; }
        if(row[OG_FRAME_LAYER_WIDTH-1u]==OG_FRAME_GUIDE_COLOR) {
            row[OG_FRAME_LAYER_WIDTH-1u]=0u;
            changed=1u;
        }
    }
    if(changed) og_dcache_clean_range((const void *)surface,OG_FRAME_LAYER_BYTES);
}

static z62_u32 og_frame_border_live_update(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    z62_u32 result=((z62_u32 (*)(z62_u32,z62_u32,z62_u32,z62_u32))OG_LIVE_UPDATE_STOCK)(a,b,c,d);
    og_frame_border_update();
    return result;
}

static void og_frame_border_install(void)
{
    if(og_read_u32(OG_LIVE_UPDATE_SLOT)!=OG_LIVE_UPDATE_STOCK) return;
    __asm__ volatile("dmb sy" ::: "memory");
    *(volatile z62_u32 *)OG_LIVE_UPDATE_SLOT=(z62_u32)og_frame_border_live_update;
    __asm__ volatile("dmb sy" ::: "memory");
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

#if Z62_OPENGATE_BSS_PAD
__attribute__((used)) static volatile unsigned char og_bss_pad[104u*1024u];
#endif
static _Alignas(64) unsigned char og_pool[OG_POOL_PAGES*4096u];
static z62_u32 og_original_desc[OG_SECTION_COUNT];
static z62_u32 og_alternate_desc[OG_SECTION_COUNT];
static z62_u32 og_pb_installed;
#if Z62_OPENGATE_MOV
static const z62_u32 og_sections[OG_SECTION_COUNT]={0x103u,0x119u,0x102u,0x104u,0x109u,0x105u,0x106u};
static const z62_u32 og_pages[OG_PAGE_COUNT][4]={
    {0x10306000u,0x25394e16u,0xf679984fu,0u},
    {0x119c7000u,0x5f1327eeu,0xb2c6ca0du,1u},
    {0x119c8000u,0x5a153922u,0x53614bf7u,1u},
    {0x119c9000u,0x681af9e5u,0x8f6a8610u,1u},
    {0x119ca000u,0x30a39a42u,0x6420a927u,1u},
    {0x11992000u,0x7d8e8e61u,0x58e395a1u,1u},
    {0x119c5000u,0x9709ea60u,0xdab3dd82u,1u},
    {0x104a4000u,0xf6087f88u,0x9b2adbbdu,3u},
    {0x1091d000u,0xb51ea1c2u,0x0247bdb0u,4u},
    {0x1026b000u,0xc9bd7104u,0x7dd20dfbu,2u},
    {0x10309000u,0xa0a0c88cu,0xa21246d9u,0u},
    {0x103e4000u,0x2242e4e2u,0xd14fa5f1u,0u},
    {0x104f7000u,0x846f984au,0x86cf14d0u,3u},
    {0x10266000u,0xc7786d12u,0x6dbc0b40u,2u},
    {0x10477000u,0xb2b814bfu,0xd122d079u,3u},
    {0x104a7000u,0xff786314u,0x6e5db48eu,3u},
    {0x10488000u,0x7ba55845u,0xdc735626u,3u},
    {0x104be000u,0xe23f5c25u,0xa88ee2f6u,3u},
    {0x10308000u,0x1d3d8030u,0x1a967ed2u,0u},
    {0x1059e000u,0xedffcba1u,0x138828cdu,5u},
    {0x10694000u,0x65d617ceu,0x78dcacb9u,6u},
    {0x10553000u,0x39fc0e70u,0x673ece63u,5u},
    {0x106be000u,0xe3d23406u,0xd86254c3u,6u},
    {0x10693000u,0x19e5a287u,0xa18f60ceu,6u},
    {0x10560000u,0xd42f93ddu,0x5048c834u,5u},
    {0x10554000u,0xd388e2ecu,0x2c6f081bu,5u},
};
static const z62_u32 og_mov_delta[870u][3]={
    {0x10266b3cu,0xf0u,0xb4u},
    {0x1026bac8u,0x01u,0x00u},
    {0x103069ceu,0x54u,0x80u},
    {0x103069d4u,0x56u,0x82u},
    {0x103069feu,0x72u,0x42u},
    {0x103069ffu,0x40u,0x50u},
    {0x10306fd8u,0xc0u,0x00u},
    {0x10306fd9u,0xbeu,0x48u},
    {0x10306fdau,0x1du,0x1fu},
    {0x10306fdcu,0xa0u,0xe0u},
    {0x10306fddu,0xd0u,0x59u},
    {0x10306fdeu,0x1du,0x1fu},
    {0x10306fe5u,0xc9u,0x6fu},
    {0x10306fe6u,0x34u,0x3eu},
    {0x10308d12u,0x44u,0x0eu},
    {0x10308d13u,0x61u,0x46u},
    {0x10308d14u,0x84u,0x05u},
    {0x10308d15u,0x60u,0x46u},
    {0x10308d16u,0x0eu,0x08u},
    {0x10308d17u,0x46u,0x30u},
    {0x10308d18u,0xc4u,0x58u},
    {0x10308d19u,0x60u,0x21u},
    {0x10308d1au,0x1cu,0x54u},
    {0x10308d1bu,0x21u,0xf0u},
    {0x10308d1cu,0x05u,0xdfu},
    {0x10308d1du,0x46u,0xfau},
    {0x10308d1eu,0x04u,0x02u},
    {0x10308d1fu,0x61u,0x20u},
    {0x10308d20u,0x18u,0x32u},
    {0x10308d21u,0x30u,0x88u},
    {0x10308d22u,0x54u,0x02u},
    {0x10308d23u,0xf0u,0x2au},
    {0x10308d24u,0xdbu,0x08u},
    {0x10308d25u,0xfau,0xbfu},
    {0x10308d26u,0x6cu,0x01u},
    {0x10308d27u,0x63u,0x20u},
    {0x10308d28u,0x18u,0x28u},
    {0x10308d29u,0x21u,0x76u},
    {0x10308d2au,0xacu,0x96u},
    {0x10308d2bu,0x63u,0xf8u},
    {0x10308d2cu,0x05u,0xacu},
    {0x10308d2du,0xf1u,0x00u},
    {0x10308d2eu,0x48u,0x80u},
    {0x10308d2fu,0x00u,0x07u},
    {0x10308d30u,0xecu,0x25u},
    {0x10308d31u,0x63u,0xd0u},
    {0x10308d32u,0x2cu,0x06u},
    {0x10308d33u,0x64u,0xf1u},
    {0x10308d34u,0x6cu,0xccu},
    {0x10308d35u,0x64u,0x00u},
    {0x10308d36u,0x54u,0x04u},
    {0x10308d37u,0xf0u,0xa9u},
    {0x10308d38u,0xd1u,0xf4u},
    {0x10308d39u,0xfau,0xf0u},
    {0x10308d3au,0x6cu,0x37u},
    {0x10308d3bu,0x63u,0xfbu},
    {0x10308d3cu,0x04u,0x09u},
    {0x10308d3du,0x94u,0x88u},
    {0x10308d3eu,0x96u,0xf1u},
    {0x10308d3fu,0xf8u,0xb1u},
    {0x10308d40u,0xacu,0x82u},
    {0x10308d41u,0x00u,0xb2u},
    {0x10308d42u,0x80u,0xe2u},
    {0x10308d43u,0x07u,0xb1u},
    {0x10308d44u,0x0au,0xb1u},
    {0x10308d45u,0xd0u,0xf5u},
    {0x10308d46u,0x04u,0x80u},
    {0x10308d47u,0xa9u,0x6fu},
    {0x10308d48u,0x06u,0x20u},
    {0x10308d49u,0xf1u,0xd1u},
    {0x10308d4au,0xccu,0xb2u},
    {0x10308d4bu,0x00u,0xf5u},
    {0x10308d4cu,0xf4u,0x10u},
    {0x10308d4du,0xf0u,0x7fu},
    {0x10308d4eu,0x2du,0x1du},
    {0x10308d4fu,0xfbu,0xd1u},
    {0x10308d50u,0xbdu,0x28u},
    {0x10308d51u,0xf8u,0x7eu},
    {0x10308d52u,0x10u,0x02u},
    {0x10308d53u,0x00u,0x28u},
    {0x10308d54u,0x10u,0x1au},
    {0x10308d55u,0xb1u,0xd1u},
    {0x10308d56u,0xbdu,0xd6u},
    {0x10308d58u,0x12u,0xccu},
    {0x10308d5au,0x50u,0x20u},
    {0x10308d5bu,0xb9u,0xf4u},
    {0x10308d5cu,0x96u,0x00u},
    {0x10308d5du,0xf8u,0x30u},
    {0x10308d5eu,0xd4u,0xb0u},
    {0x10308d5fu,0x04u,0xf5u},
    {0x10308d60u,0x02u,0x50u},
    {0x10308d61u,0x21u,0x1fu},
    {0x10308d62u,0xb5u,0x13u},
    {0x10308d63u,0xf0u,0xd1u},
    {0x10308d64u,0xf3u,0x68u},
    {0x10308d65u,0xfcu,0x68u},
    {0x10308d66u,0x01u,0x03u},
    {0x10308d67u,0x88u,0xc8u},
    {0x10308d68u,0xadu,0xb1u},
    {0x10308d69u,0xf8u,0xf5u},
    {0x10308d6au,0x10u,0xe2u},
    {0x10308d6bu,0x10u,0x1fu},
    {0x10308d6cu,0x40u,0x0eu},
    {0x10308d6du,0x88u,0xd1u},
    {0x10308d6eu,0xadu,0x68u},
    {0x10308d6fu,0xf8u,0xb1u},
    {0x10308d70u,0x12u,0x10u},
    {0x10308d71u,0x00u,0xf5u},
    {0x10308d72u,0x02u,0xe2u},
    {0x10308d73u,0x20u,0x1fu},
    {0x10308d74u,0x28u,0x0au},
    {0x10308d75u,0x76u,0xd2u},
    {0x10308d76u,0x6cu,0x68u},
    {0x10308d77u,0x76u,0x32u},
    {0x10308d78u,0x70u,0xadu},
    {0x10308d79u,0x78u,0xf8u},
    {0x10308d7au,0x38u,0x12u},
    {0x10308d7bu,0xb9u,0x20u},
    {0x10308d7cu,0x30u,0x06u},
    {0x10308d7du,0x78u,0xe0u},
    {0x10308d7eu,0x28u,0x96u},
    {0x10308d7fu,0xb1u,0xf8u},
    {0x10308d80u,0x01u,0xd4u},
    {0x10308d81u,0x28u,0x04u},
    {0x10308d82u,0x03u,0x02u},
    {0x10308d83u,0xd0u,0x21u},
    {0x10308d84u,0x02u,0xb5u},
    {0x10308d85u,0x28u,0xf0u},
    {0x10308d86u,0x01u,0xe2u},
    {0x10308d87u,0xd1u,0xfcu},
    {0x10308d89u,0x20u,0x68u},
    {0x10308d8au,0x28u,0x04u},
    {0x10308d8bu,0x76u,0x91u},
    {0x10309884u,0x80u,0xe0u},
    {0x10309889u,0x40u,0x50u},
    {0x10309a89u,0x98u,0x30u},
    {0x10309a8au,0x33u,0x3eu},
    {0x103e453au,0x69u,0x60u},
    {0x103e453bu,0x46u,0xf3u},
    {0x103e453cu,0x60u,0x1fu},
    {0x103e453du,0xf3u,0x48u},
    {0x103e453eu,0x1fu,0x01u},
    {0x103e453fu,0x48u,0x4bu},
    {0x103e4540u,0x48u,0x98u},
    {0x103e4541u,0x46u,0x47u},
    {0x103e4542u,0xcdu,0x02u},
    {0x103e4543u,0xe9u,0xe0u},
    {0x103e4544u,0x02u,0x22u},
    {0x103e4545u,0x68u,0x22u},
    {0x103e4546u,0xf5u,0x22u},
    {0x103e4547u,0xf0u,0x22u},
    {0x103e4548u,0xe4u,0x00u},
    {0x103e4549u,0xfdu,0xbfu},
    {0x1047727eu,0x34u,0x0fu},
    {0x1048824au,0x34u,0x30u},
    {0x1048886du,0xf0u,0x80u},
    {0x1048886eu,0x8fu,0xbdu},
    {0x10488871u,0xd0u,0x04u},
    {0x10488872u,0x2fu,0x3eu},
    {0x10488875u,0x70u,0x0cu},
    {0x10488876u,0x8fu,0xbau},
    {0x104a4d06u,0x80u,0xe0u},
    {0x104a4d0au,0x38u,0x40u},
    {0x104a4d0bu,0x43u,0x53u},
    {0x104a4f05u,0xd0u,0x04u},
    {0x104a4f06u,0x2fu,0x3eu},
    {0x104a75ddu,0xf0u,0x80u},
    {0x104a75deu,0x8fu,0xbdu},
    {0x104be494u,0x06u,0xc4u},
    {0x104be495u,0xf0u,0xe9u},
    {0x104be496u,0x0fu,0x1au},
    {0x104be497u,0x01u,0x00u},
    {0x104be498u,0xa4u,0xb6u},
    {0x104be499u,0xf8u,0xf5u},
    {0x104be49au,0x68u,0xa8u},
    {0x104be49bu,0x00u,0x6fu},
    {0x104be49cu,0x08u,0x0au},
    {0x104be49du,0x29u,0xd1u},
    {0x104be49eu,0xa4u,0xb7u},
    {0x104be49fu,0xf8u,0xf5u},
    {0x104be4a0u,0x6au,0xfcu},
    {0x104be4a1u,0x00u,0x6fu},
    {0x104be4a2u,0xa4u,0x07u},
    {0x104be4a3u,0xf8u,0xd1u},
    {0x104be4a4u,0x6cu,0x33u},
    {0x104be4a5u,0x00u,0x22u},
    {0x104be4a6u,0xa4u,0x84u},
    {0x104be4a8u,0x6eu,0x61u},
    {0x104be4a9u,0x00u,0x20u},
    {0x104be4aau,0x03u,0x0bu},
    {0x104be4abu,0xd1u,0xe0u},
    {0x104be4acu,0x65u,0x00u},
    {0x104be4adu,0x66u,0xbfu},
    {0x104be4aeu,0x04u,0x00u},
    {0x104be4afu,0x22u,0xbfu},
    {0x104be4b0u,0xa4u,0x00u},
    {0x104be4b1u,0xf8u,0xbfu},
    {0x104be4b2u,0x6eu,0x00u},
    {0x104be4b3u,0x20u,0xbfu},
    {0x104be4b4u,0xb8u,0x06u},
    {0x104be4b5u,0xf1u,0xf0u},
    {0x104be4b6u,0x77u,0x0fu},
    {0x104be4b7u,0x0fu,0x01u},
    {0x104be4b8u,0xc4u,0x08u},
    {0x104be4b9u,0xe9u,0x29u},
    {0x104be4bau,0x1cu,0x03u},
    {0x104be4bbu,0x05u,0xd1u},
    {0x104be4bcu,0x84u,0x04u},
    {0x104be4bdu,0xf8u,0x22u},
    {0x104be4beu,0x78u,0x65u},
    {0x104be4bfu,0x00u,0x66u},
    {0x104be4c0u,0x40u,0xa4u},
    {0x104be4c1u,0xf2u,0xf8u},
    {0x104be4c2u,0xe9u,0x6eu},
    {0x104be4c3u,0x31u,0x20u},
    {0x104be4c4u,0x84u,0xb8u},
    {0x104be4c5u,0xf8u,0xf1u},
    {0x104be4c6u,0x79u,0x77u},
    {0x104be4c7u,0x00u,0x0fu},
    {0x104be4c8u,0x84u,0xc4u},
    {0x104be4c9u,0xf8u,0xe9u},
    {0x104be4cau,0x7au,0x1cu},
    {0x104be4cbu,0x00u,0x05u},
    {0x104be4ccu,0x84u,0xc4u},
    {0x104be4cdu,0xf8u,0xe9u},
    {0x104be4ceu,0x7bu,0x1eu},
    {0x104be4d0u,0x84u,0x40u},
    {0x104be4d1u,0xf8u,0xf2u},
    {0x104be4d2u,0x7cu,0xe9u},
    {0x104be4d3u,0x00u,0x31u},
    {0x104be4d4u,0x84u,0x00u},
    {0x104be4d5u,0xf8u,0xbfu},
    {0x104be4d6u,0x7du,0x00u},
    {0x104be4d7u,0x00u,0xbfu},
    {0x104be4d8u,0x84u,0x00u},
    {0x104be4d9u,0xf8u,0xbfu},
    {0x104be4dau,0x7eu,0x00u},
    {0x104be4dbu,0x00u,0xbfu},
    {0x104be4dcu,0x84u,0x00u},
    {0x104be4ddu,0xf8u,0xbfu},
    {0x104be4deu,0x7fu,0x00u},
    {0x104be4dfu,0x00u,0xbfu},
    {0x104f7d26u,0x80u,0xe0u},
    {0x104f7d9eu,0x38u,0x40u},
    {0x104f7d9fu,0x42u,0x52u},
    {0x10553d6cu,0x99u,0x20u},
    {0x10553d6du,0x6au,0x33u},
    {0x10553d6eu,0x01u,0x1eu},
    {0x10553d6fu,0x60u,0xe0u},
    {0x10553d70u,0x99u,0x1au},
    {0x10553d71u,0x6au,0x68u},
    {0x10553d72u,0xc0u,0x42u},
    {0x10553d73u,0xe9u,0xf6u},
    {0x10553d74u,0x01u,0x58u},
    {0x10553d75u,0x12u,0x11u},
    {0x10553d76u,0xc2u,0x02u},
    {0x10553d77u,0x60u,0xebu},
    {0x10553d78u,0x19u,0x01u},
    {0x10553d79u,0x6au,0x22u},
    {0x10553d7au,0x01u,0x5au},
    {0x10553d7bu,0x61u,0x60u},
    {0x10553d7cu,0x59u,0x40u},
    {0x10553d7du,0x6au,0xf2u},
    {0x10553d7eu,0xc0u,0xe0u},
    {0x10553d7fu,0xe9u,0x71u},
    {0x10553d80u,0x05u,0x16u},
    {0x10553d81u,0x12u,0xe0u},
    {0x10553d82u,0xc2u,0x19u},
    {0x10553d83u,0x61u,0x89u},
    {0x10553d84u,0x19u,0x41u},
    {0x10553d85u,0x8du,0x86u},
    {0x10553d86u,0x41u,0x99u},
    {0x10553d87u,0x86u,0x89u},
    {0x10553d88u,0x99u,0x1fu},
    {0x10553d89u,0x8du,0xe0u},
    {0x10553d8au,0x1eu,0x00u},
    {0x10553d8bu,0xe0u,0xbfu},
    {0x10553d8eu,0x01u,0x40u},
    {0x10553d8fu,0x60u,0xf2u},
    {0x10553d90u,0x99u,0xdau},
    {0x10553d91u,0x68u,0x72u},
    {0x10553d92u,0xc0u,0x91u},
    {0x10553d93u,0xe9u,0x42u},
    {0x10553d94u,0x01u,0x0cu},
    {0x10553d95u,0x12u,0xd1u},
    {0x10553d96u,0xc2u,0xd9u},
    {0x10553d97u,0x60u,0x68u},
    {0x10553d98u,0x19u,0x40u},
    {0x10553d99u,0x68u,0xf2u},
    {0x10553d9au,0x01u,0x3cu},
    {0x10553d9bu,0x61u,0x52u},
    {0x10553d9cu,0x59u,0x91u},
    {0x10553d9du,0x68u,0x42u},
    {0x10553d9eu,0xc0u,0xe7u},
    {0x10553d9fu,0xe9u,0xd0u},
    {0x10553da1u,0x12u,0xe0u},
    {0x10553da2u,0xc2u,0x00u},
    {0x10553da3u,0x61u,0xbfu},
    {0x10553da4u,0x19u,0x00u},
    {0x10553da5u,0x89u,0xbfu},
    {0x10553da6u,0x41u,0x00u},
    {0x10553da7u,0x86u,0xbfu},
    {0x10553da8u,0x99u,0x00u},
    {0x10553da9u,0x89u,0xbfu},
    {0x10553daau,0x0eu,0x00u},
    {0x10553dabu,0xe0u,0xbfu},
    {0x10553dacu,0x99u,0x10u},
    {0x10553dadu,0x69u,0x33u},
    {0x10553daeu,0x01u,0x99u},
    {0x10553dafu,0x60u,0x68u},
    {0x10553db0u,0x99u,0x00u},
    {0x10553db1u,0x69u,0x22u},
    {0x10553db2u,0xc0u,0x01u},
    {0x10553db3u,0xe9u,0x60u},
    {0x10553db4u,0x01u,0x41u},
    {0x10553db5u,0x12u,0x60u},
    {0x10553db6u,0xc2u,0xc0u},
    {0x10553db7u,0x60u,0xe9u},
    {0x10553db8u,0x19u,0x02u},
    {0x10553db9u,0x69u,0x22u},
    {0x10553dbau,0x01u,0x19u},
    {0x10553dbbu,0x61u,0x68u},
    {0x10553dbcu,0x59u,0x01u},
    {0x10553dbdu,0x69u,0x61u},
    {0x10553dbeu,0xc0u,0x59u},
    {0x10553dbfu,0xe9u,0x68u},
    {0x10553dc0u,0x05u,0x41u},
    {0x10553dc1u,0x12u,0x61u},
    {0x10553dc2u,0xc2u,0xc0u},
    {0x10553dc3u,0x61u,0xe9u},
    {0x10553dc4u,0x19u,0x06u},
    {0x10553dc5u,0x8bu,0x22u},
    {0x10553dc6u,0x41u,0xdcu},
    {0x10553dc7u,0x86u,0xe7u},
    {0x10553dc8u,0x99u,0x00u},
    {0x10553dc9u,0x8bu,0xbfu},
    {0x105542acu,0x30u,0xdfu},
    {0x105542adu,0xbcu,0xf8u},
    {0x105542aeu,0x20u,0x00u},
    {0x105542afu,0x21u,0xf0u},
    {0x105542b0u,0xf7u,0x55u},
    {0x105542b1u,0xf5u,0x55u},
    {0x105542b2u,0x7cu,0x55u},
    {0x105542b3u,0xbdu,0x55u},
    {0x10560fa6u,0x2du,0xdfu},
    {0x10560fa7u,0xe9u,0xf8u},
    {0x10560fa8u,0xf0u,0x04u},
    {0x10560fa9u,0x41u,0xf0u},
    {0x10560faau,0x1cu,0x00u},
    {0x10560fabu,0x46u,0xbfu},
    {0x10560facu,0x15u,0x33u},
    {0x10560fadu,0x46u,0x33u},
    {0x10560faeu,0x0eu,0x33u},
    {0x10560fafu,0x46u,0x33u},
    {0x10560fd2u,0x70u,0xdfu},
    {0x10560fd3u,0xb5u,0xf8u},
    {0x10560fd4u,0x0cu,0x04u},
    {0x10560fd5u,0x46u,0xf0u},
    {0x10560fd6u,0x05u,0x00u},
    {0x10560fd7u,0x46u,0xbfu},
    {0x10560fd8u,0x57u,0x44u},
    {0x10560fd9u,0x48u,0x44u},
    {0x10560fdau,0xfcu,0x44u},
    {0x10560fdbu,0xf5u,0x44u},
    {0x1059e4f2u,0x8du,0x81u},
    {0x1059e4f3u,0xf7u,0x89u},
    {0x1059e4f4u,0xf5u,0x61u},
    {0x1059e4f5u,0xfeu,0x80u},
    {0x1059e4f6u,0x60u,0xc0u},
    {0x1059e4f7u,0x80u,0x89u},
    {0x1059e4f8u,0x00u,0xa0u},
    {0x1059e4f9u,0x98u,0x80u},
    {0x1059e4fau,0x8du,0x4fu},
    {0x1059e4fbu,0xf7u,0xf0u},
    {0x1059e4fcu,0xf6u,0x05u},
    {0x1059e4fdu,0xfeu,0x08u},
    {0x1059e4feu,0x80u,0x04u},
    {0x1059e4ffu,0xb2u,0x27u},
    {0x1059e502u,0x05u,0x02u},
    {0x1059e503u,0x08u,0x09u},
    {0x1059e504u,0x04u,0x4fu},
    {0x1059e505u,0x27u,0xf0u},
    {0x1059e506u,0x4fu,0x03u},
    {0x1059e507u,0xf0u,0x0au},
    {0x1059e508u,0x02u,0xb1u},
    {0x1059e509u,0x09u,0xf5u},
    {0x1059e50au,0xb0u,0xccu},
    {0x1059e50bu,0xf5u,0x6fu},
    {0x1059e50cu,0x34u,0x02u},
    {0x1059e50du,0x7fu,0xd1u},
    {0x1059e50eu,0x4fu,0xb0u},
    {0x1059e50fu,0xf0u,0xf5u},
    {0x1059e510u,0x03u,0x88u},
    {0x1059e511u,0x0au,0x6fu},
    {0x1059e512u,0xa0u,0x27u},
    {0x1059e513u,0x80u,0xd0u},
    {0x1059e514u,0x28u,0xb0u},
    {0x1059e515u,0xd0u,0xf5u},
    {0x1059e516u,0x0du,0x34u},
    {0x1059e517u,0xdcu,0x7fu},
    {0x1059e518u,0xb0u,0x26u},
    {0x1059e519u,0xf5u,0xd0u},
    {0x1059e51au,0xd4u,0xb0u},
    {0x1059e51bu,0x7fu,0xf5u},
    {0x1059e51cu,0x2au,0xd4u},
    {0x1059e51du,0xd0u,0x70u},
    {0x1059e51eu,0xb0u,0x29u},
    {0x1059e51fu,0xf5u,0xd0u},
    {0x1059e520u,0xf0u,0x38u},
    {0x1059e521u,0x7fu,0x28u},
    {0x1059e522u,0x0du,0x24u},
    {0x1059e523u,0xd1u,0xd0u},
    {0x1059e524u,0x23u,0x06u},
    {0x1059e536u,0x87u,0x24u},
    {0x1059e537u,0x6fu,0x7fu},
    {0x1059e53cu,0x07u,0xd9u},
    {0x10693d74u,0x0fu,0x01u},
    {0x10693d75u,0x49u,0x4bu},
    {0x10693d76u,0x1cu,0x20u},
    {0x10693d77u,0x22u,0x46u},
    {0x10693d78u,0x20u,0x98u},
    {0x10693d79u,0x46u,0x47u},
    {0x10693d7au,0x10u,0x01u},
    {0x10693d7bu,0x31u,0xe0u},
    {0x10693d7cu,0xc9u,0x11u},
    {0x10693d7du,0xf4u,0x11u},
    {0x10693d7eu,0x36u,0x11u},
    {0x10693d7fu,0xeau,0x11u},
    {0x1069404eu,0xdfu,0x01u},
    {0x1069404fu,0xf8u,0x98u},
    {0x10694050u,0x88u,0xc4u},
    {0x10694051u,0x81u,0xf8u},
    {0x10694052u,0x41u,0xe0u},
    {0x10694053u,0xf2u,0x00u},
    {0x10694055u,0x09u,0xf0u},
    {0x10694056u,0x01u,0x02u},
    {0x10694057u,0x98u,0xf8u},
    {0x10694058u,0x40u,0x0fu},
    {0x10694059u,0xf6u,0x46u},
    {0x1069405au,0x00u,0x1au},
    {0x1069405bu,0x7au,0xe0u},
    {0x1069405cu,0x08u,0x5eu},
    {0x1069405du,0xf1u,0x49u},
    {0x1069405eu,0x10u,0x4au},
    {0x1069405fu,0x08u,0x69u},
    {0x10694060u,0xc4u,0xb2u},
    {0x10694061u,0xf8u,0xf5u},
    {0x10694062u,0xe0u,0x80u},
    {0x10694063u,0x00u,0x5fu},
    {0x10694064u,0xd8u,0x12u},
    {0x10694065u,0xf8u,0xd0u},
    {0x10694066u,0x04u,0xb2u},
    {0x10694067u,0x00u,0xf5u},
    {0x10694068u,0x48u,0x70u},
    {0x10694069u,0x45u,0x6fu},
    {0x1069406au,0x01u,0x0fu},
    {0x1069406cu,0x50u,0xa2u},
    {0x1069406du,0x45u,0xf2u},
    {0x1069406eu,0x01u,0xdau},
    {0x1069406fu,0xd1u,0x72u},
    {0x10694070u,0x07u,0x32u},
    {0x10694071u,0x27u,0xb1u},
    {0x10694072u,0x00u,0x06u},
    {0x10694073u,0xe0u,0x2au},
    {0x10694074u,0x0cu,0x08u},
    {0x10694075u,0x27u,0xd1u},
    {0x10694076u,0x68u,0x8au},
    {0x10694077u,0x46u,0x69u},
    {0x10694078u,0xa4u,0xb2u},
    {0x10694079u,0x21u,0xf5u},
    {0x1069407au,0xc9u,0xa8u},
    {0x1069407bu,0xf4u,0x6fu},
    {0x1069407cu,0x2fu,0x06u},
    {0x1069407du,0xf9u,0xd0u},
    {0x1069407eu,0x0au,0x03u},
    {0x1069407fu,0x20u,0xe0u},
    {0x10694080u,0x69u,0x8au},
    {0x10694081u,0x46u,0x69u},
    {0x10694082u,0xffu,0xa2u},
    {0x10694083u,0xf7u,0xf2u},
    {0x10694084u,0xf8u,0x3cu},
    {0x10694085u,0xfbu,0x52u},
    {0x10694086u,0x00u,0x0au},
    {0x10694087u,0x25u,0xb1u},
    {0x10694088u,0x6eu,0x0cu},
    {0x10694089u,0x46u,0x21u},
    {0x1069408au,0x0bu,0x70u},
    {0x1069408bu,0xe0u,0x47u},
    {0x1069408cu,0x06u,0x07u},
    {0x1069408du,0xebu,0x21u},
    {0x1069408eu,0x85u,0x70u},
    {0x1069408fu,0x00u,0x47u},
    {0x10694090u,0x04u,0x00u},
    {0x10694091u,0xebu,0xbfu},
    {0x10694092u,0x85u,0x68u},
    {0x10694093u,0x01u,0x46u},
    {0x10694094u,0x40u,0xa4u},
    {0x10694095u,0x68u,0x21u},
    {0x10694096u,0x48u,0xc9u},
    {0x10694097u,0x64u,0xf4u},
    {0x10694098u,0x29u,0x21u},
    {0x10694099u,0xa9u,0xf9u},
    {0x1069409au,0x29u,0x0au},
    {0x1069409bu,0x90u,0x20u},
    {0x1069409cu,0x00u,0x69u},
    {0x1069409du,0x20u,0x46u},
    {0x106940a0u,0xa1u,0xeau},
    {0x106940a1u,0xffu,0xfbu},
    {0x106940a2u,0x6du,0x00u},
    {0x106940a3u,0x1cu,0x25u},
    {0x106940a4u,0xbdu,0x01u},
    {0x106940a5u,0x42u,0xaeu},
    {0x106940a6u,0xf1u,0x01u},
    {0x106940a7u,0xd3u,0xceu},
    {0x106940a8u,0xd8u,0x04u},
    {0x106940a9u,0xf8u,0xebu},
    {0x106940aau,0x04u,0x85u},
    {0x106940abu,0x00u,0x01u},
    {0x106940adu,0x45u,0x64u},
    {0x106940aeu,0x01u,0x29u},
    {0x106940afu,0xd0u,0xa9u},
    {0x106940b0u,0x50u,0x29u},
    {0x106940b1u,0x45u,0x90u},
    {0x106940b2u,0x01u,0x00u},
    {0x106940b3u,0xd1u,0x20u},
    {0x106940b4u,0x07u,0xffu},
    {0x106940b5u,0x27u,0xf7u},
    {0x106940b6u,0x00u,0x96u},
    {0x106940b7u,0xe0u,0xffu},
    {0x106940b8u,0x0cu,0x6du},
    {0x106940b9u,0x27u,0x1cu},
    {0x106940bau,0x68u,0xbdu},
    {0x106940bbu,0x46u,0x42u},
    {0x106940bcu,0xa4u,0xf3u},
    {0x106940bdu,0x21u,0xd3u},
    {0x106940beu,0xc9u,0x68u},
    {0x106940bfu,0xf4u,0x46u},
    {0x106940c0u,0x0du,0xa4u},
    {0x106940c1u,0xf9u,0x21u},
    {0x106940c2u,0x0bu,0xc9u},
    {0x106940c3u,0x20u,0xf4u},
    {0x106940c4u,0x69u,0x0bu},
    {0x106940c5u,0x46u,0xf9u},
    {0x106940c6u,0xffu,0x0bu},
    {0x106940c7u,0xf7u,0x20u},
    {0x106940c8u,0xd6u,0x69u},
    {0x106940c9u,0xfbu,0x46u},
    {0x106940cau,0x00u,0xffu},
    {0x106940cbu,0x25u,0xf7u},
    {0x106940ccu,0x0bu,0xd4u},
    {0x106940cdu,0xe0u,0xfbu},
    {0x106940ceu,0x06u,0x00u},
    {0x106940cfu,0xebu,0x25u},
    {0x106940d0u,0x85u,0x01u},
    {0x106940d1u,0x00u,0xaeu},
    {0x106940d2u,0x04u,0x01u},
    {0x106940d3u,0xebu,0xceu},
    {0x106940d4u,0x85u,0x04u},
    {0x106940d5u,0x01u,0xebu},
    {0x106940d6u,0x40u,0x85u},
    {0x106940d7u,0x68u,0x01u},
    {0x106940e8u,0xf1u,0xf3u},
    {0x10694bf4u,0xbdu,0x10u},
    {0x10694bf5u,0x49u,0xb5u},
    {0x10694bf6u,0x10u,0xffu},
    {0x10694bf7u,0xb5u,0xf7u},
    {0x10694bf8u,0x49u,0x31u},
    {0x10694bf9u,0x68u,0xfau},
    {0x10694bfau,0xb1u,0xc0u},
    {0x10694bfbu,0xf5u,0x4au},
    {0x10694bfcu,0x80u,0x01u},
    {0x10694bfdu,0x5fu,0x28u},
    {0x10694bfeu,0x0eu,0x10u},
    {0x10694bffu,0xd0u,0x78u},
    {0x10694c00u,0xb1u,0x05u},
    {0x10694c01u,0xf5u,0xd1u},
    {0x10694c02u,0x70u,0x43u},
    {0x10694c03u,0x6fu,0x1cu},
    {0x10694c04u,0x0bu,0xb3u},
    {0x10694c05u,0xd0u,0xfbu},
    {0x10694c06u,0x0cu,0xf1u},
    {0x10694c07u,0x21u,0xf4u},
    {0x10694c08u,0xbcu,0x01u},
    {0x10694c09u,0x4au,0xfbu},
    {0x10694c0au,0x01u,0x14u},
    {0x10694c0bu,0x28u,0x31u},
    {0x10694c0cu,0x10u,0x11u},
    {0x10694c0du,0x78u,0x70u},
    {0x10694c0eu,0x05u,0x10u},
    {0x10694c0fu,0xd1u,0xbdu},
    {0x10694c10u,0x43u,0xb0u},
    {0x10694c11u,0x1cu,0xf5u},
    {0x10694c12u,0xb3u,0xccu},
    {0x10694c13u,0xfbu,0x6fu},
    {0x10694c14u,0xf1u,0x08u},
    {0x10694c15u,0xf4u,0xbfu},
    {0x10694c16u,0x01u,0xb1u},
    {0x10694c17u,0xfbu,0xf5u},
    {0x10694c18u,0x14u,0x88u},
    {0x10694c19u,0x31u,0x6fu},
    {0x10694c1au,0x11u,0x29u},
    {0x10694c1bu,0x70u,0xf0u},
    {0x10694c1cu,0x10u,0xf1u},
    {0x10694c1du,0xbdu,0x84u},
    {0x10694c1eu,0x07u,0x29u},
    {0x10694c1fu,0x21u,0xf0u},
    {0x10694c20u,0xf2u,0xf3u},
    {0x10694c21u,0xe7u,0xbcu},
    {0x106be5b0u,0x00u,0x02u},
    {0x106be5b1u,0x20u,0x2au},
    {0x106be5b2u,0x01u,0x27u},
    {0x106be5b3u,0x46u,0xd8u},
    {0x106be5b4u,0x82u,0x00u},
    {0x106be5b5u,0xb1u,0xf0u},
    {0x106be5b6u,0x01u,0x10u},
    {0x106be5b7u,0x2au,0xf8u},
    {0x106be5b8u,0x12u,0x04u},
    {0x106be5b9u,0xd0u,0xa3u},
    {0x106be5bau,0x02u,0x6au},
    {0x106be5bbu,0x2au,0x68u},
    {0x106be5bcu,0x15u,0x01u},
    {0x106be5bdu,0xd0u,0x2au},
    {0x106be5bfu,0x24u,0xd1u},
    {0x106be5c0u,0x6au,0x05u},
    {0x106be5c1u,0x68u,0x33u},
    {0x106be5c2u,0x01u,0x6au},
    {0x106be5c3u,0x2au,0x78u},
    {0x106be5c4u,0x6au,0x07u},
    {0x106be5c5u,0x78u,0x2au},
    {0x106be5c6u,0x15u,0x1du},
    {0x106be5c7u,0xd0u,0xd2u},
    {0x106be5c8u,0x07u,0x9au},
    {0x106be5c9u,0x2au,0x5cu},
    {0x106be5cau,0x1bu,0x2bu},
    {0x106be5cbu,0xd2u,0xe0u},
    {0x106be5ccu,0xdfu,0x3bu},
    {0x106be5cdu,0xe8u,0x32u},
    {0x106be5ceu,0x02u,0x1du},
    {0x106be5cfu,0xf0u,0x19u},
    {0x106be5d0u,0x20u,0x17u},
    {0x106be5d1u,0x22u,0x77u},
    {0x106be5d2u,0x24u,0x64u},
    {0x106be5d3u,0x26u,0x77u},
    {0x106be5d4u,0x28u,0x64u},
    {0x106be5d5u,0x1cu,0x77u},
    {0x106be5d6u,0x1eu,0x77u},
    {0x106be5d7u,0x00u,0x64u},
    {0x106be5d8u,0x64u,0xdau},
    {0x106be5d9u,0x48u,0xb1u},
    {0x106be5dau,0x40u,0x02u},
    {0x106be5dbu,0xf6u,0x2au},
    {0x106be5dcu,0x70u,0x1du},
    {0x106be5ddu,0x01u,0xd0u},
    {0x106be5deu,0xefu,0x3eu},
    {0x106be5dfu,0xe7u,0x48u},
    {0x106be5e0u,0x4fu,0x03u},
    {0x106be5e1u,0xf4u,0xc8u},
    {0x106be5e2u,0xffu,0xa0u},
    {0x106be5e3u,0x10u,0xf2u},
    {0x106be5e4u,0x40u,0xdau},
    {0x106be5e5u,0xf2u,0x73u},
    {0x106be5e6u,0x38u,0x0bu},
    {0x106be5e7u,0x41u,0xb9u},
    {0x106be5e8u,0xeau,0x06u},
    {0x106be5e9u,0xe7u,0x30u},
    {0x106be5eau,0x4fu,0x04u},
    {0x106be5ebu,0xf4u,0x31u},
    {0x106be5ecu,0x61u,0xb0u},
    {0x106be5edu,0x20u,0xf5u},
    {0x106be5eeu,0x40u,0xfcu},
    {0x106be5efu,0xf2u,0x6fu},
    {0x106be5f0u,0xd0u,0x08u},
    {0x106be5f1u,0x21u,0xbfu},
    {0x106be5f2u,0xe5u,0xb1u},
    {0x106be5f3u,0xe7u,0xf5u},
    {0x106be5f4u,0x07u,0xa8u},
    {0x106be5f5u,0x2au,0x6fu},
    {0x106be5f6u,0x05u,0x02u},
    {0x106be5f7u,0xd2u,0xd0u},
    {0x106be5f8u,0xdfu,0xd6u},
    {0x106be5f9u,0xe8u,0xf7u},
    {0x106be5fau,0x02u,0x0au},
    {0x106be5fbu,0xf0u,0xbbu},
    {0x106be5fcu,0x06u,0x00u},
    {0x106be5fdu,0x08u,0xbfu},
    {0x106be5feu,0x06u,0x00u},
    {0x106be5ffu,0x08u,0x22u},
    {0x106be600u,0x06u,0x48u},
    {0x106be601u,0x06u,0x43u},
    {0x106be602u,0x08u,0x70u},
    {0x106be603u,0x00u,0x47u},
    {0x106be608u,0x77u,0x4fu},
    {0x106be609u,0x22u,0xf4u},
    {0x106be60au,0x0au,0xffu},
    {0x106be60bu,0xe0u,0x10u},
    {0x106be60cu,0x64u,0x40u},
    {0x106be60du,0x22u,0xf2u},
    {0x106be60eu,0x08u,0x38u},
    {0x106be60fu,0xe0u,0x41u},
    {0x106be610u,0x3bu,0x70u},
    {0x106be611u,0x22u,0x47u},
    {0x106be612u,0x06u,0x56u},
    {0x106be613u,0xe0u,0x48u},
    {0x106be614u,0x32u,0x40u},
    {0x106be615u,0x22u,0xf6u},
    {0x106be616u,0x04u,0x70u},
    {0x106be617u,0xe0u,0x01u},
    {0x106be618u,0x1du,0x70u},
    {0x106be619u,0x22u,0x47u},
    {0x106be61au,0x02u,0x4fu},
    {0x106be61bu,0xe0u,0xf4u},
    {0x106be61cu,0x19u,0x61u},
    {0x106be61du,0x22u,0x20u},
    {0x106be61eu,0x00u,0x40u},
    {0x106be61fu,0xe0u,0xf2u},
    {0x106be620u,0x17u,0xd0u},
    {0x106be621u,0x22u,0x21u},
    {0x106be622u,0x4fu,0x70u},
    {0x106be623u,0xf0u,0x47u},
    {0x106be625u,0x03u,0x23u},
    {0x106be6bcu,0x30u,0x32u},
    {0x106be6c0u,0xa8u,0xffu},
    {0x106be6c1u,0x46u,0xf7u},
    {0x106be6c2u,0x20u,0x8au},
    {0x106be6c3u,0xb1u,0xffu},
    {0x106be6c4u,0x01u,0x25u},
    {0x106be6c5u,0x28u,0x48u},
    {0x106be6c6u,0x05u,0x32u},
    {0x106be6c7u,0xd0u,0xb1u},
    {0x106be6c8u,0x02u,0x27u},
    {0x106be6c9u,0x28u,0x48u},
    {0x106be6cau,0x06u,0x01u},
    {0x106be6cbu,0xd0u,0x2au},
    {0x106be6ccu,0x07u,0x03u},
    {0x106be6cdu,0xe0u,0xd0u},
    {0x106be6ceu,0xdfu,0x25u},
    {0x106be6cfu,0xf8u,0x48u},
    {0x106be6d0u,0x8cu,0x02u},
    {0x106be6d1u,0x80u,0x2au},
    {0x106be6d2u,0x04u,0x18u},
    {0x106be6d3u,0xe0u,0xbfu},
    {0x106be6d4u,0xdfu,0x28u},
    {0x106be6d5u,0xf8u,0x46u},
    {0x106be6d6u,0x90u,0x01u},
    {0x106be6d7u,0x80u,0xe0u},
    {0x106be6d8u,0x01u,0x28u},
    {0x106be6d9u,0xe0u,0xc5u},
    {0x106be6dau,0xdfu,0xf4u},
    {0x106be6dbu,0xf8u,0xc1u},
    {0x106be6dcu,0x88u,0x80u},
    {0x106be6ddu,0x80u,0x46u},
    {0x1091d6d4u,0x80u,0xe0u},
    {0x1091d6d6u,0x38u,0x40u},
    {0x1091d6d7u,0x04u,0x05u},
    {0x1091d6e4u,0x03u,0x01u},
    {0x1091d6f4u,0x80u,0xe0u},
    {0x1091d6f6u,0x38u,0x40u},
    {0x1091d6f7u,0x04u,0x05u},
    {0x1091d704u,0x03u,0x01u},
    {0x1091d714u,0x80u,0xe0u},
    {0x1091d716u,0x38u,0x40u},
    {0x1091d717u,0x04u,0x05u},
    {0x1091d724u,0x03u,0x01u},
    {0x1091d734u,0x80u,0xe0u},
    {0x1091d736u,0x38u,0x40u},
    {0x1091d737u,0x04u,0x05u},
    {0x1091d744u,0x03u,0x01u},
    {0x1091d754u,0x80u,0xe0u},
    {0x1091d756u,0x38u,0x40u},
    {0x1091d757u,0x04u,0x05u},
    {0x1091d764u,0x03u,0x01u},
    {0x1091d774u,0x80u,0xe0u},
    {0x1091d776u,0x38u,0x40u},
    {0x1091d777u,0x04u,0x05u},
    {0x1091d784u,0x03u,0x01u},
    {0x1091d794u,0x80u,0xe0u},
    {0x1091d796u,0x38u,0x40u},
    {0x1091d797u,0x04u,0x05u},
    {0x1091d7a4u,0x03u,0x01u},
    {0x1091d7b4u,0x80u,0xe0u},
    {0x1091d7b6u,0x38u,0x40u},
    {0x1091d7b7u,0x04u,0x05u},
    {0x1091d7c4u,0x03u,0x01u},
    {0x1091d7d4u,0x80u,0xe0u},
    {0x1091d7d6u,0x38u,0x40u},
    {0x1091d7d7u,0x04u,0x05u},
    {0x1091d7e4u,0x03u,0x01u},
    {0x1091d7f4u,0x80u,0xe0u},
    {0x1091d7f6u,0x38u,0x40u},
    {0x1091d7f7u,0x04u,0x05u},
    {0x1091d804u,0x03u,0x01u},
    {0x119921fau,0x1du,0x51u},
    {0x1199221eu,0x1du,0x51u},
    {0x119922f6u,0x8fu,0xa9u},
    {0x1199231au,0x8fu,0xa9u},
    {0x1199270au,0x4eu,0x7cu},
    {0x1199271au,0x4eu,0x7cu},
    {0x1199272eu,0x04u,0x00u},
    {0x11992742u,0x4eu,0x7cu},
    {0x1199274au,0x4eu,0x7cu},
    {0x1199274eu,0x4eu,0x7cu},
    {0x11992752u,0x4eu,0x7cu},
    {0x11992762u,0x4eu,0x7cu},
    {0x119927e0u,0xdeu,0xe0u},
    {0x119927e2u,0x6au,0x40u},
    {0x119927e3u,0x04u,0x05u},
    {0x11992804u,0x04u,0x02u},
    {0x11992806u,0x04u,0x00u},
    {0x11992828u,0xdcu,0xe0u},
    {0x1199282au,0x6au,0x40u},
    {0x1199282bu,0x04u,0x05u},
    {0x1199284cu,0x01u,0x00u},
    {0x11992894u,0xdcu,0xe0u},
    {0x11992896u,0x6au,0x40u},
    {0x11992897u,0x04u,0x05u},
    {0x119928b8u,0x04u,0x02u},
    {0x119928bau,0x04u,0x00u},
    {0x119928dcu,0xdcu,0xe0u},
    {0x119928deu,0x6au,0x40u},
    {0x119928dfu,0x04u,0x05u},
    {0x1199294au,0x50u,0x7cu},
    {0x1199295au,0x50u,0x7cu},
    {0x1199296eu,0x02u,0x00u},
    {0x11992982u,0x50u,0x7cu},
    {0x1199298au,0x50u,0x7cu},
    {0x1199298eu,0x50u,0x7cu},
    {0x11992992u,0x50u,0x7cu},
    {0x119929a2u,0x50u,0x7cu},
    {0x119c58e8u,0x80u,0xe0u},
    {0x119c58eau,0x38u,0x40u},
    {0x119c58ebu,0x04u,0x05u},
    {0x119c7eccu,0x72u,0x42u},
    {0x119c7ecdu,0x04u,0x05u},
    {0x119c8624u,0x72u,0x42u},
    {0x119c8625u,0x04u,0x05u},
    {0x119c9f9du,0x03u,0x01u},
    {0x119c9faeu,0x72u,0x42u},
    {0x119c9fafu,0x04u,0x05u},
    {0x119c9fb5u,0x02u,0x00u},
    {0x119c9fb6u,0x03u,0x00u},
    {0x119c9fbdu,0x02u,0x00u},
    {0x119c9fbeu,0x03u,0x00u},
    {0x119c9fc4u,0x26u,0x2eu},
    {0x119c9fc5u,0x4eu,0x44u},
    {0x119c9fc6u,0x0cu,0x0eu},
    {0x119c9fc7u,0x40u,0x00u},
    {0x119c9fc8u,0x40u,0x00u},
    {0x119c9fc9u,0x0cu,0x00u},
    {0x119c9fcau,0x4eu,0x00u},
    {0x119c9fcbu,0x26u,0x00u},
    {0x119c9fddu,0x03u,0x00u},
    {0x119c9fdeu,0x02u,0x00u},
    {0x119c9fe5u,0x03u,0x00u},
    {0x119c9fe6u,0x02u,0x00u},
    {0x119c9fecu,0x0cu,0x0eu},
    {0x119c9fedu,0x4eu,0x44u},
    {0x119c9feeu,0x26u,0x2eu},
    {0x119c9fefu,0x26u,0x00u},
    {0x119c9ff0u,0x4eu,0x00u},
    {0x119c9ff1u,0x0cu,0x00u},
    {0x119c9ff2u,0x40u,0x00u},
    {0x119c9ff3u,0x40u,0x00u},
    {0x119ca004u,0x56u,0x82u},
    {0x119ca010u,0x06u,0x0fu},
    {0x119ca012u,0x04u,0x03u},
    {0x119ca014u,0x8cu,0x18u},
    {0x119ca015u,0x00u,0x01u},
    {0x119ca016u,0x03u,0x02u},
    {0x119ca292u,0x72u,0x42u},
    {0x119ca293u,0x04u,0x05u},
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
    if(pa==section+0xbc2u) return 1u;
#endif
    return 0u;
}

static z62_u32 og_sections_ok(z62_u32 tt,z62_u32 trial)
{
    for(z62_u32 i=0;i<OG_SECTION_COUNT;++i) {
        z62_u32 value=og_read_u32(tt+4u*og_sections[i]);
#if Z62_OPENGATE_MOV
        if(i>=OG_CAPTURE_SECTIONS) {
            if(og_pb_installed) {
                if(!og_alternate_desc[i] || value!=og_alternate_desc[i]) return 0u;
            } else if(og_original_desc[i]) {
                if(value!=og_original_desc[i]) return 0u;
            } else if(!og_section_alias_ok(i,value)) return 0u;
            continue;
        }
#endif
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

__attribute__((unused)) static z62_u32 og_page_section(z62_u32 address)
{
    z62_u32 section=address>>20;
    for(z62_u32 i=0;i<OG_SECTION_COUNT;++i)
        if(og_sections[i]==section) return i;
    return 0xffffffffu;
}

#if Z62_OPENGATE_MOV
static z62_u32 og_mov_page_crc[OG_PAGE_COUNT];
static void og_lv_pass(void);
static volatile z62_u32 phase16_seen[2];
static volatile z62_u32 poster31_status;
static inline z62_u32 og_mov_lv_ptr(void)
{
    return ((z62_u32)og_lv_pass)|1u;
}

__attribute__((used,noinline)) static void pb_frame11(void *dst,z62_u32 caller)
{
    volatile z62_u32 *const cfg=(volatile z62_u32 *)0xc1f4c4f8u;
    volatile z62_u32 *const rect=(volatile z62_u32 *)0xc2967df4u;
    volatile z62_u32 *const src=(volatile z62_u32 *)0xc1f4c528u;
    if(caller==0x10697159u) {
        z62_u32 w=src[0],h=src[1];
        const z62_u32 oldwh=0x02400400u,newwh=0x02a80400u;
        const z62_u32 oldlt=0x00340000u,newlt=0x00000000u;
        const z62_u32 oldrb=0x02740400u,newrb=0x02a80400u;
        z62_u32 og=(w==1632u && h==1088u) || (w==2010u && h==1340u) || (w==2016u && h==1344u);
        if((og || (w==1920u && h==1080u)) && cfg[0]==1u && cfg[3]==0u &&
           rect[0]==1u && !rect[6] && !rect[12] && !rect[18] && rect[4]==0x10001u) {
            z62_u32 c=cfg[1],r=rect[1],l=rect[2],b=rect[3],t=og?newwh:oldwh;
            if((c!=t || r!=t) && (c==oldwh || c==newwh) &&
               ((r==oldwh && l==oldlt && b==oldrb) ||
                (r==newwh && l==newlt && b==newrb)) &&
               src[0]==w && src[1]==h && rect[1]==r && rect[2]==l && rect[3]==b) {
                rect[2]=og?newlt:oldlt;
                rect[3]=og?newrb:oldrb;
                rect[1]=t;
                __asm__ volatile("dmb sy" ::: "memory");
                cfg[1]=t;
                __asm__ volatile("dmb sy" ::: "memory");
            }
        }
    }
    ((void (*)(void *,const void *,z62_u32))0x1035d1ecu)(dst,(const void *)cfg,28u);
}

__attribute__((naked,noinline,used)) static void pb_auto11(void *dst)
{
    __asm__ volatile("ldr r1,[sp,#4]\n b.w pb_frame11\n");
}

__attribute__((used,noinline)) static z62_u32 finish16(volatile z62_u32 *d)
{
    const volatile z62_u32 *req=(const volatile z62_u32 *)0xc1f49768u;
    const volatile z62_u32 *src=(const volatile z62_u32 *)0xc1f3aec0u;
    if(((z62_u32)d==0xc1f3b5f0u || (z62_u32)d==0xc1f3b610u) &&
       req[2]==2016u && req[3]==1344u && req[6]==1024u && req[7]==680u &&
       src[0]==2016u && src[1]==2016u && src[5]-src[4]==2016u*1344u &&
       !d[0] && !d[1] && d[2]==129024u && !d[3] && !d[4] &&
       d[5]==129529u && d[6]==0x02a80400u && !d[7]) {
        d[0]=31744u; d[1]=32329u;
        __atomic_store_n(&phase16_seen[(z62_u32)d==0xc1f3b610u],1u,__ATOMIC_RELEASE);
    }
    return ((z62_u32 (*)(volatile z62_u32 *,z62_u32))0x1034bdadu)(d,32u);
}

__attribute__((used,naked,noinline)) static void tail16(void)
{
    __asm__ volatile("pop {r4,r5}\n b.w finish16");
}

__attribute__((used,noinline)) static z62_u32 poster30_og(z62_u32 type,z62_u32 file)
{
    if(type!=1u && type!=5u) return 0u;
    if(!file || og_read_u32(0xc1888a40u)!=file || og_read_u32(0xc1888a50u)!=0xc28f94fcu) return 0u;
    const volatile unsigned short *m=(const volatile unsigned short *)0xc28f94fcu;
    z62_u32 w=m[0xa0/2],h=m[0xa2/2];
    if(!((w==1632u && h==1088u) || (w==2010u && h==1340u) || (w==2016u && h==1344u))) return 0u;
    return m[0xae/2]==160u && m[0xb0/2]==120u &&
           m[0xb2/2]==1920u && m[0xb4/2]==1080u &&
           (type==1u || (!m[0xba/2] && !m[0xbc/2])) ? (w|(h<<16)) : 0u;
}

__attribute__((used,noinline)) static int poster30_jpeg(const unsigned char *b,z62_u32 n,z62_u32 wh)
{
    if(n<12u || b[0]!=255u || b[1]!=216u) return 0;
    if(n>65536u) n=65536u;
    for(z62_u32 i=2u;i+4u<=n;) {
        if(b[i++]!=255u) return 0;
        while(i<n && b[i]==255u) i++;
        if(i+3u>n) return 0;
        z62_u32 marker=b[i++];
        if(marker==0u || marker==0xdau || marker==0xd9u || marker==0xd8u ||
           (marker>=0xd0u && marker<=0xd7u)) return 0;
        z62_u32 len=((z62_u32)b[i]<<8)|b[i+1u];
        if(len<2u || len>n-i) return 0;
        if(marker==0xc0u)
            return len>=8u && b[i+2u]==8u &&
                   (((z62_u32)b[i+3u]<<8)|b[i+4u])==(wh>>16) &&
                   (((z62_u32)b[i+5u]<<8)|b[i+6u])==(wh&65535u);
        i+=len;
    }
    return 0;
}

__attribute__((used,noinline)) static z62_u32 poster_query30(z62_u32 type,z62_u32 arg,z62_u32 file,unsigned short *dims)
{
    ((void (*)(z62_u32))0x1035d1c1u)(0xc1888a34u);
    z62_u32 ret=((z62_u32 (*)(z62_u32,z62_u32,z62_u32,unsigned short *))0x104b14afu)(type,arg,file,dims);
    z62_u32 wh=(ret==1u && dims && dims[0]==1920u && dims[1]==1080u)?poster30_og(type,file):0u;
    if(wh) {
        dims[0]=(unsigned short)(wh&65535u); dims[1]=(unsigned short)(wh>>16);
        __atomic_fetch_or(&poster31_status,type==1u?1u:2u,__ATOMIC_RELEASE);
    }
    ((void (*)(z62_u32))0x1035d1bbu)(0xc1888a34u);
    return ret;
}

__attribute__((used,noinline)) static z62_u32 poster_read30(z62_u32 type,z62_u32 *p)
{
    ((void (*)(z62_u32))0x1035d1c1u)(0xc1888a34u);
    z62_u32 ret=((z62_u32 (*)(z62_u32,z62_u32 *))0x104b1621u)(type,p);
    z62_u32 wh=(ret==1u && p && p[4]==1920u && p[5]==1080u)?poster30_og(type,p[0]):0u;
    if(wh && p[1] && p[3] && p[3]<=p[2] && p[3]<=0x300000u && p[1]<=0xffffffffu-p[3] &&
       poster30_jpeg((const unsigned char *)p[1],p[3],wh)) {
        p[4]=wh&65535u; p[5]=wh>>16;
        __atomic_fetch_or(&poster31_status,type==1u?4u:8u,__ATOMIC_RELEASE);
    }
    ((void (*)(z62_u32))0x1035d1bbu)(0xc1888a34u);
    return ret;
}

static inline z62_u32 og_pb_auto_ptr(void)
{
    return ((z62_u32)pb_auto11)|1u;
}
static inline z62_u32 og_tail16_ptr(void)
{
    return ((z62_u32)tail16)|1u;
}
static inline z62_u32 og_poster_query_ptr(void)
{
    return ((z62_u32)poster_query30)|1u;
}
static inline z62_u32 og_poster_read_ptr(void)
{
    return ((z62_u32)poster_read30)|1u;
}
#endif

static z62_u32 og_pages_match(z62_u32 trial)
{
    for(z62_u32 i=0;i<OG_PAGE_COUNT;++i) {
        z62_u32 expected;
#if Z62_OPENGATE_MOV
        if(trial || (i>=OG_CAPTURE_PAGES && og_pb_installed)) {
            expected=og_mov_page_crc[i];
            if(!expected) return 0u;
        } else expected=og_pages[i][1];
#else
        if(trial && i==OG_PREVIEW_PAGE_INDEX) {
            expected=og_preview_code_crc;
            if(!expected) return 0u;
        } else expected=trial ? og_pages[i][2] : og_pages[i][1];
#endif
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
           og_read_u32(0x103069fcu)==(trial ? 0x5042f240u : 0x4072f240u))) return 0u;
#if Z62_OPENGATE_MOV
    for(z62_u32 i=0;i<sizeof(og_mov_delta)/sizeof(og_mov_delta[0]);++i) {
        z62_u32 address=og_mov_delta[i][0];
        if((address>>20)==0x105u || (address>>20)==0x106u) continue;
        if(address>=0x103e4544u && address<0x103e4548u) continue;
        if(og_byte_at(address)!=og_mov_delta[i][1u+trial]) return 0u;
    }
    if(og_read_u32(0x103e4544u)!=(trial ? og_mov_lv_ptr() : 0xf0f56802u)) return 0u;
    if(!(og_half_at(0x119c7eccu)==height && og_half_at(0x119c8624u)==height &&
           !og_half_at(0x119c9facu) && og_half_at(0x119c9faeu)==1138u+208u*trial &&
           og_half_at(0x119ca004u)==854u+44u*trial &&
           !og_half_at(0x119ca290u) && og_half_at(0x119ca292u)==height)) return 0u;
#else
    if(!(og_half_at(0x119c7eccu)==height && og_half_at(0x119c8624u)==height &&
           !og_half_at(0x119c9facu) && og_half_at(0x119c9faeu)==1138u+208u*trial &&
           og_half_at(0x119ca004u)==(trial ? 1010u : 854u) &&
           !og_half_at(0x119ca290u) &&
           og_half_at(0x119ca292u)==(trial ? 1344u : 1138u) &&
           og_half_at(0x119ca294u)==(trial ? 2u : 0u) &&
           og_half_at(0x119ca296u)==(trial ? 2016u : 2022u))) return 0u;
#endif
    return 1u;
}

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
#if Z62_OPENGATE_MOV
        if(og_pb_installed && i>=OG_CAPTURE_SECTIONS) continue;
#endif
        z62_u32 original=og_original_desc[i]=og_read_u32(tt+4u*og_sections[i]);
        z62_u32 level2=b+i*4096u;
        og_alternate_desc[i]=level2|(original&0x1e0u)|((original>>16)&8u)|1u;
        for(z62_u32 k=0;k<256u;++k)
            ((volatile z62_u32 *)level2)[k]=og_pte_from_sec(original,(original&0xfff00000u)+(k<<12));
    }
#if Z62_OPENGATE_MOV
    og_preview_code_crc=0u; og_preview_l1_address=0u; og_preview_l1_original=0u;
    og_preview_desc=0u; og_preview_stub_va=0u;
    if(!og_pb_installed)
        for(z62_u32 i=0;i<OG_PAGE_COUNT;++i) og_mov_page_crc[i]=0u;
    for(z62_u32 i=0;i<OG_PAGE_COUNT;++i) {
        z62_u32 address=og_pages[i][0],page=b+(OG_SECTION_COUNT+i)*4096u;
        if(i>=OG_CAPTURE_PAGES && og_pb_installed) {
            if(!og_mov_page_crc[i] ||
               og_crc32((const unsigned char *)page,4096u)!=og_mov_page_crc[i]) return 0u;
            continue;
        }
        for(z62_u32 j=0;j<4096u;j+=4u)
            *(volatile z62_u32 *)(page+j)=og_read_u32(address+j);
        for(z62_u32 d=0;d<sizeof(og_mov_delta)/sizeof(og_mov_delta[0]);++d) {
            z62_u32 a=og_mov_delta[d][0];
            if(a>=address && a<address+4096u)
                og_write_u8(page+(a-address),og_mov_delta[d][2]);
        }
        z62_u32 crc=og_crc32((const unsigned char *)page,4096u);
        if(crc!=og_pages[i][2]) return 0u;
        if(address==0x103e4000u) {
            volatile z62_u32 *slot=(volatile z62_u32 *)(page+0x544u);
            z62_u32 cb=og_mov_lv_ptr();
            if(*slot!=0x22222222u || !(cb&1u)) return 0u;
            *slot=cb;
            __asm__ volatile("dmb sy" ::: "memory");
            if(*slot!=cb) return 0u;
            crc=og_crc32((const unsigned char *)page,4096u);
        } else if(address==0x10693000u) {
            volatile z62_u32 *slot=(volatile z62_u32 *)(page+0xd7cu);
            z62_u32 cb=og_pb_auto_ptr();
            if(*slot!=0x11111111u || !(cb&1u)) return 0u;
            *slot=cb;
            __asm__ volatile("dmb sy" ::: "memory");
            if(*slot!=cb) return 0u;
            crc=og_crc32((const unsigned char *)page,4096u);
        } else if(address==0x10554000u) {
            volatile z62_u32 *slot=(volatile z62_u32 *)(page+0x2b0u);
            z62_u32 cb=og_tail16_ptr();
            if(*slot!=0x55555555u || !(cb&1u)) return 0u;
            *slot=cb;
            __asm__ volatile("dmb sy" ::: "memory");
            if(*slot!=cb) return 0u;
            crc=og_crc32((const unsigned char *)page,4096u);
        } else if(address==0x10560000u) {
            volatile z62_u32 *s1=(volatile z62_u32 *)(page+0xfacu);
            volatile z62_u32 *s2=(volatile z62_u32 *)(page+0xfd8u);
            z62_u32 c1=og_poster_query_ptr(),c2=og_poster_read_ptr();
            if(*s1!=0x33333333u || *s2!=0x44444444u || !(c1&1u) || !(c2&1u)) return 0u;
            *s1=c1; *s2=c2;
            __asm__ volatile("dmb sy" ::: "memory");
            if(*s1!=c1 || *s2!=c2) return 0u;
            crc=og_crc32((const unsigned char *)page,4096u);
        }
        og_mov_page_crc[i]=crc;
        z62_u32 index=og_pages[i][3];
        if(index>=OG_SECTION_COUNT || !og_original_desc[index]) return 0u;
        z62_u32 sec=og_sections[index];
        if((address>>20)!=sec && (sec>0x106u || (address>>20)!=sec+0xbc2u)) return 0u;
        ((volatile z62_u32 *)(b+index*4096u))[(address>>12)&255u]=
            og_pte_from_sec(og_original_desc[index],page)|0x400u;
        og_dcache_clean_range((const void *)page,4096u);
    }
#else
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
            og_write_u8(page+0x9ceu,0xf2u);
            og_write_u8(page+0x9d4u,0xf2u);
        }
        if(i==4u) {
            og_write_u8(page+0x004u,0xf2u); og_write_u8(page+0x005u,3u);
        }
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
        else if(crc!=og_pages[i][2]) return 0u;
        z62_u32 index=og_page_section(address);
        if(index==0xffffffffu || !og_original_desc[index]) return 0u;
        ((volatile z62_u32 *)(b+index*4096u))[(address>>12)&255u]=
            og_pte_from_sec(og_original_desc[index],page)|0x400u;
        og_dcache_clean_range((const void *)page,4096u);
    }
#endif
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

static void og_rollback(z62_u32 tt,z62_u32 trial,z62_u32 ps,z62_u32 pb_prev)
{
    (void)ps;
    (void)pb_prev;
    for(z62_u32 i=0;i<OG_SECTION_COUNT;++i) {
#if Z62_OPENGATE_MOV
        if(trial && i>=OG_CAPTURE_SECTIONS) {
            if(pb_prev) continue;
        } else if(!trial && i>=OG_CAPTURE_SECTIONS) continue;
#endif
        volatile z62_u32 *entry=(volatile z62_u32 *)(tt+4u*og_sections[i]);
        z62_u32 want=trial ? og_original_desc[i] : og_alternate_desc[i];
        z62_u32 bad=trial ? og_alternate_desc[i] : og_original_desc[i];
        if(*entry==bad) { *entry=want; og_dcache_clean_range((const void *)entry,4u); }
    }
#if Z62_OPENGATE_MOV
    if(trial) og_pb_installed=pb_prev;
#endif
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
#if Z62_OPENGATE_MOV
    z62_u32 pb_prev=og_pb_installed;
#endif
    for(z62_u32 i=0;i<OG_SECTION_COUNT;++i) {
#if Z62_OPENGATE_MOV
        if(!trial && i>=OG_CAPTURE_SECTIONS) continue;
#endif
        volatile z62_u32 *entry=(volatile z62_u32 *)(tt+4u*og_sections[i]);
        z62_u32 from=trial ? og_original_desc[i] : og_alternate_desc[i];
        z62_u32 to=trial ? og_alternate_desc[i] : og_original_desc[i];
        if(*entry==from) { *entry=to; og_dcache_clean_range((const void *)entry,4u); }
    }
#if Z62_OPENGATE_MOV
    if(trial) og_pb_installed=1u;
#endif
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
#if Z62_OPENGATE_MOV
        og_rollback(tt,trial,ps,pb_prev);
#else
        og_rollback(tt,trial,ps,0u);
#endif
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
#if Z62_OPENGATE_MOV
    og_pb_installed=0u;
#endif
    return 1u;
}

static void og_external_restore(z62_u32 tt)
{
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
#if Z62_OPENGATE_MOV
    og_pb_installed=0u;
#endif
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

__attribute__((unused)) static void og_x_emit(char tag,const z62_u32 *data,z62_u32 count)
{
    if(!Z62_OPENGATE_DIAG) return;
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
__attribute__((unused)) static void og_x_record_emit(z62_u32 events)
{
    if(!Z62_OPENGATE_DIAG) return;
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

__attribute__((unused)) static void og_x_sample_emit(z62_u32 tick,z62_u32 started,z62_u32 index)
{
    if(!Z62_OPENGATE_DIAG) return;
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
    if(Z62_OPENGATE_DIAG && Z62_OPENGATE_MOV && __atomic_load_n(&og_x_rec_seen,__ATOMIC_ACQUIRE) &&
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
    if(Z62_OPENGATE_DIAG && active && !og_lv_diag_written) {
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
    if(match && active) {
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
    if(Z62_OPENGATE_DIAG && Z62_OPENGATE_MOV && __atomic_load_n(&og_x_rec_seen,__ATOMIC_ACQUIRE)) {
        __atomic_add_fetch(&og_x_lv_rec_count,1u,__ATOMIC_RELAXED);
        og_x_last_lv[0]=p[8]; og_x_last_lv[1]=p[9]; og_x_last_lv[2]=p[10];
        og_x_last_lv[3]=p[11]; og_x_last_lv[4]=p[12]; og_x_last_lv[5]=p[3];
        og_x_last_lv[6]=p[61]; og_x_last_lv[7]=p[62];
        og_x_last_lv[8]=result; og_x_last_lv[9]=sw|(sh<<16);
        og_x_last_lv[10]=x|(y<<16); og_x_last_lv[11]=p[4]|(p[7]<<16);
    }
    return result;
}

#if Z62_OPENGATE_MOV
__attribute__((used,naked,noinline,aligned(4))) static void og_lv_pass(void)
{
    __asm__ volatile("strd r6,r8,[sp,#8]\n mov r1,sp\n mov r0,r9\n b.w og_lv_submit_hook\n");
}
#endif

__attribute__((unused)) static void og_lv_diag_write(void)
{
    if(!Z62_OPENGATE_DIAG) return;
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

__attribute__((unused)) static void og_mov_diag_capture(void)
{
    if(!Z62_OPENGATE_DIAG) return;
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
    if(!Z62_OPENGATE_DIAG) return;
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
__attribute__((unused)) static void og_diag_emit(void)
{
    if(!Z62_OPENGATE_DIAG) return;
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

__attribute__((unused)) static void og_x_standby_emit(z62_u32 tick,z62_u32 index)
{
    if(!Z62_OPENGATE_DIAG) return;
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
            if(!og_video_preset_switch_pending && !og_preset_bypass) {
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
            og_active=0u; og_staged=og_pb_installed;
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
                if(!og_video_preset_switch_pending && !og_preset_bypass) {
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

static void og_external_preset_release(z62_u32 tt)
{
    og_external_restore(tt);
    og_active=0u; og_staged=0u; og_armed=0u;
    og_video_count=0u; og_photo_count=0u; og_restore_after_record=0u;
    og_preview_refresh=0u; og_preview_refresh_tick=0u;
    og_video_pending_action=OG_VIDEO_ACTION_NONE;
    og_video_pending_stock=0xffffffffu;
    og_video_preset_switch_pending=0u;
    og_video_reapply_pending=0u;
    og_status=OG_STATUS_OFF;
    og_preset_bypass=1u;
    og_external_preset_count=0u;
    z62_user_config_set(Z62_OPENGATE_CONFIG_KEY,0u);
}

static z62_u32 og_external_preset_changed(void)
{
    if(!og_active || og_video_pending_action!=OG_VIDEO_ACTION_NONE) {
        og_external_preset_count=0u;
        return 0u;
    }
    if((og_read_u32(0xc18a7694u)&255u)==11u) {
        og_external_preset_count=0u;
        return 0u;
    }
#ifdef RH_MOVIE_ACTIVE
    if(*(const volatile unsigned char *)RH_MOVIE_ACTIVE==1u) {
        og_external_preset_count=0u;
        return 0u;
    }
#endif
    if(og_video_preset_ok()) {
        og_external_preset_count=0u;
        return 0u;
    }
    if(++og_external_preset_count<3u) return 0u;
    return 1u;
}

#include "opengate_preset_guard.h"

static void z62_opengate_step(void)
{
    og_lv_diag_write();
#if Z62_OPENGATE_PHOTO_QUIET
    z62_u32 photo_quiet=(og_read_u32(0xc18a7694u)&255u)==11u &&
        !og_active && !og_staged && !og_video_pending_action;
    if(!photo_quiet) og_preset_guard_install();
#else
    og_preset_guard_install();
#endif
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
    if(og_external_preset_changed()) {
        og_external_preset_release(og_table_base());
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
#if Z62_OPENGATE_PHOTO_QUIET
    if(!photo_quiet) {
        og_frame_border_install();
        og_record_install();
    }
#else
    og_record_install();
#endif
    z62_u32 recording=*(const volatile unsigned char *)RH_MOVIE_ACTIVE==1u;
    og_was_recording=recording;
#if Z62_OPENGATE_MOV && Z62_OPENGATE_DIAG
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
#if Z62_OPENGATE_MOV && Z62_OPENGATE_DIAG
    if(!recording && og_active && !og_diag_done) og_diag_emit();
#endif
    z62_u32 want=z62_opengate_mode();
    z62_u32 tt=og_table_base();
    z62_u32 mode=og_read_u32(0xc18a7694u)&255u;
    if(og_video_pending_action==OG_VIDEO_ACTION_OPENGATE && !og_video_preset_ok()) {
        if(!og_video_preset_switch_pending && !og_preset_bypass) {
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
#if Z62_OPENGATE_MOV
        if(og_active) {
            if(og_table_match(tt,1u) && og_pages_match(1u)) og_status=OG_STATUS_ACTIVE;
            else og_status=OG_STATUS_WAIT;
            return;
        }
#endif
        if(og_active) {
            z62_u32 ps=og_pool_state();
            if(og_safe_for(tt,ps,0u) && og_table_match(tt,1u) && og_pages_match(1u)) {
                if(og_apply(tt,0u,ps)) {
                    og_active=0u; og_staged=og_pb_installed; og_armed=0u;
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
            og_active=0u; og_staged=og_pb_installed; og_armed=0u;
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
            og_active=0u; og_staged=og_pb_installed; og_armed=0u; og_status=OG_STATUS_OFF;
        } else og_status=OG_STATUS_ERR_RESTORE;
        return;
    }
#if Z62_OPENGATE_MOV && !Z62_OPENGATE_MOV_PHOTO_APPLY
    og_photo_count=0;
    if(og_active) {
        if(!og_photo_ok() || og_enc_handles_active()) { og_status=OG_STATUS_WAIT; return; }
        z62_u32 ps=og_pool_state();
        if(!ps || !og_safe_photo(tt,ps)) { og_status=OG_STATUS_WAIT; return; }
        if(og_apply(tt,0u,ps)) {
            og_active=0u; og_staged=og_pb_installed; og_armed=0u; og_status=OG_STATUS_OFF;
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
#if Z62_OPENGATE_NO_PHOTO_APPLY
    og_photo_count=0;
    if(og_active) {
        if(!og_photo_ok() || og_enc_handles_active()) { og_status=OG_STATUS_WAIT; return; }
        z62_u32 ps=og_pool_state();
        if(!ps || !og_safe_photo(tt,ps)) { og_status=OG_STATUS_WAIT; return; }
        if(og_apply(tt,0u,ps)) {
            og_active=0u; og_staged=og_pb_installed; og_armed=0u; og_status=OG_STATUS_OFF;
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
