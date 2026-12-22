/* SPDX-License-Identifier: MIT */
#ifndef Z62_NEF_DUMP_H
#define Z62_NEF_DUMP_H
#include "menu.h"

#if Z62_NEF_DUMP
#define ND_GLOBAL 0xc180963cu

static struct z62_menu_storage nef_dump_menu;
static z62_u32 nef_dump_menu_installed;
static const char *nef_dump_menu_current;
static z62_u32 nef_dump_wait;
static z62_u32 nef_dump_done;
static z62_u32 nef_dump_next_name;
static z62_u32 nef_dump_presets[3][21];
static z62_u32 nef_dump_tables[6][15];
static z62_u32 nef_dump_luts[2][128];
static z62_u32 nef_dump_mmio[128];
static z62_u32 nef_dump_buffers[10];
static z62_u32 nef_dump_context_matches;
static z62_u32 nef_dump_context_count;
static z62_u32 nef_dump_context_addresses[8];
static z62_u32 nef_dump_contexts[8][128];

static z62_u32 nef_dump_menu_callback(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d)
{
    (void)a; (void)b; (void)c; (void)d;
    return 0;
}

static void nef_dump_menu_label(const char *label)
{
    if(nef_dump_menu_installed && nef_dump_menu_current!=label) {
        z62_menu_set_label(0,label);
        nef_dump_menu_current=label;
    }
}

static void nef_dump_menu_install(void)
{
    if(nef_dump_menu_installed) return;
    const struct z62_menu_row row={"NEF dump: loaded",nef_dump_menu_callback,0xd7,0u};
    if(!z62_menu_prepare_rows(&nef_dump_menu,&row,1)) {
        z62_menu_publish_rows(&nef_dump_menu,1);
        nef_dump_menu_installed=1;
    }
}

static z62_u32 nef_dump_address(z62_u32 address)
{
    return address && address<0xd1000000u;
}

static void nef_dump_words(z62_u32 address,z62_u32 *output,z62_u32 count)
{
    for(z62_u32 i=0;i<count;++i)
        output[i]=nef_dump_address(address) ? RH_WORD(address+i*4) : 0;
}

static void nef_dump_scan_contexts(z62_u32 preset)
{
    nef_dump_context_matches=0;
    nef_dump_context_count=0;
    if(!preset) return;
    for(z62_u32 address=0xc1800000u;address<=0xc6100000u-0x200u;address+=4) {
        if(RH_WORD(address+0x10)!=0x42192c42u || RH_WORD(address+0x14)!=preset) continue;
        z62_u32 index=nef_dump_context_matches++;
        if(index>=8) continue;
        nef_dump_context_addresses[index]=address;
        for(z62_u32 i=0;i<128;++i) nef_dump_contexts[index][i]=RH_WORD(address+i*4);
        ++nef_dump_context_count;
    }
}

static int nef_dump_open_unique(void)
{
    char path[16]={'B',':','\\','N','E','F','D','0','0','0','.','B','I','N',0,0};
    z62_u32 start=nef_dump_next_name;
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
            nef_dump_next_name=index+1;
            return file;
        }
    }
    return -1;
}

static void nef_dump_write(z62_u32 state)
{
    _Alignas(64) z62_u32 global[16];
    _Alignas(64) z62_u32 header[16];
    _Alignas(64) z62_u32 status[3]={0,0,0};
    for(z62_u32 i=0;i<16;++i) {
        global[i]=RH_WORD(ND_GLOBAL+i*4);
        header[i]=0;
    }
    z62_u32 pointers[3]={global[2],global[3],global[4]};
    z62_u32 nonzero=(pointers[0]!=0)+(pointers[1]!=0)+(pointers[2]!=0);
    for(z62_u32 i=0;i<3;++i) nef_dump_words(pointers[i],nef_dump_presets[i],21);
    z62_u32 mode0=pointers[1],mode1=pointers[0];
    z62_u32 table_addresses[6]={
        mode0 ? RH_WORD(mode0+0x18) : 0, mode0 ? RH_WORD(mode0+0x1c) : 0,
        mode0 ? RH_WORD(mode0+0x24) : 0, mode0 ? RH_WORD(mode0+0x28) : 0,
        mode0 ? RH_WORD(mode0+0x2c) : 0, mode1 ? RH_WORD(mode1+0x18) : 0
    };
    for(z62_u32 i=0;i<6;++i) nef_dump_words(table_addresses[i],nef_dump_tables[i],15);
    nef_dump_words(mode0 ? RH_WORD(mode0+0x3c) : 0,nef_dump_luts[0],128);
    nef_dump_words(mode1 ? RH_WORD(mode1+0x40) : 0,nef_dump_luts[1],128);
    for(z62_u32 offset=0;offset<0x200;offset+=4) nef_dump_mmio[offset/4]=RH_WORD(0x20204000u+offset);
    for(z62_u32 offset=0x400;offset<=0x424;offset+=4)
        nef_dump_buffers[(offset-0x400)/4]=RH_WORD(0x20204000u+offset);
    nef_dump_scan_contexts(mode0);
    if(global[1]) RH_CALL(0x103b28c1,void,void *,z62_u32 *)((void *)global[1],status);
    header[0]=0x4446464eu;
    header[1]=1;
    header[2]=state;
    header[3]=nonzero;
    header[4]=global[1];
    header[5]=pointers[0];
    header[6]=pointers[1];
    header[7]=pointers[2];
    header[8]=status[0];
    header[9]=status[1];
    header[10]=status[2];
    header[11]=nef_dump_mmio[0x2c/4];
    header[12]=nef_dump_mmio[0x198/4];
    header[13]=nef_dump_mmio[0x19c/4];
    header[14]=nef_dump_wait;
    header[15]=~0x4446464eu;
    int file=nef_dump_open_unique();
    if(file<0) {
        nef_dump_menu_label("NEF dump: write error");
        return;
    }
    nef_dump_menu_label("NEF dump: writing");
    raw12_export_write(file,header,sizeof(header));
    raw12_export_write(file,global,sizeof(global));
    raw12_export_write(file,nef_dump_presets,sizeof(nef_dump_presets));
    raw12_export_write(file,nef_dump_tables,sizeof(nef_dump_tables));
    raw12_export_write(file,nef_dump_luts,sizeof(nef_dump_luts));
    raw12_export_write(file,nef_dump_mmio,sizeof(nef_dump_mmio));
    raw12_export_write(file,nef_dump_buffers,sizeof(nef_dump_buffers));
    _Alignas(64) z62_u32 context_header[4]={0x4346454eu,1,nef_dump_context_matches,nef_dump_context_count};
    raw12_export_write(file,context_header,sizeof(context_header));
    raw12_export_write(file,nef_dump_context_addresses,sizeof(nef_dump_context_addresses));
    raw12_export_write(file,nef_dump_contexts,nef_dump_context_count*sizeof(nef_dump_contexts[0]));
    RH_CALL(0x105c1749,z62_u32,int)(file);
    nef_dump_menu_label(state==1 ? "NEF dump: saved" : "NEF dump: timeout");
    nef_dump_done=1;
}

static void nef_dump_step(void)
{
    nef_dump_menu_install();
    if(nef_dump_done) return;
    ++nef_dump_wait;
    if(nef_dump_wait<100) return;
    nef_dump_menu_label("NEF dump: take NEF");
    z62_u32 nonzero=(RH_WORD(ND_GLOBAL+8)!=0)+(RH_WORD(ND_GLOBAL+0xc)!=0)+(RH_WORD(ND_GLOBAL+0x10)!=0);
    if(nonzero) {
        nef_dump_write(1);
        return;
    }
    if(nef_dump_wait>=60000) nef_dump_write(2);
}
#endif
#endif
