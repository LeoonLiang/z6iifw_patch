/* SPDX-License-Identifier: MIT */
#include "z62.h"
#include "user_config.h"

#ifndef WORD
#define WORD(a) (*(volatile z62_u32 *)(a))
#define CALL(a, result, ...) ((result (*)(__VA_ARGS__))(a))
#endif
#define EI_IND_BYTE(a) (*(volatile unsigned char *)(a))

#define EI_IND_SHOOTING_MODE 0xc253dab8u
#define EI_IND_APP_ROOTS 0xc202f7e4u
#define EI_IND_APP_CURRENT 0xc1821b4cu
#define EI_IND_LIVE_APP 0xc1821b50u
#define EI_IND_MENU_REQUEST 0xc181dae8u
#define EI_IND_MENU_TASK_STATE (0xc1824eb4u+0x6cu)
#define EI_IND_PLAYBACK_TASK_STATE (0xc182814cu+0x6cu)
#define EI_IND_DISPLAY_SNAPSHOT 0xc202bf40u
#define EI_IND_DISPLAY_SCENE 0xc181dabdu
#define EI_IND_DISPLAY_OUTPUTS 0xc181d3ccu
#define EI_IND_DISPLAY_ACTIVE 0xc181d3acu

#define EI_IND_TILE 0x10524929u
#define EI_IND_FLUSH 0x1063acc1u
#define EI_IND_PRESENT 0x10524627u
#define EI_IND_PENDING 0x106387f5u
#define EI_IND_LCD_SIZE 0x1063839bu
#define EI_IND_TICK 0x106317d5u
#define EI_IND_INTERVAL 100u

#define EI_IND_LCD_W 720u
#define EI_IND_LCD_H 480u
#define EI_IND_VIDEO_Y 38u
#define EI_IND_VIDEO_H 404u

#define EI_IND_INK 0x2d7u
#define EI_IND_WARN 0x2dbu
#define EI_IND_SHADOW 0x2e3u
#define EI_IND_CLEAR 0x2edu

#define EI_IND_TEXT_X 16u
#define EI_IND_TEXT_Y 46u
#define EI_IND_TEXT_SCALE 2u
#define EI_IND_TEXT_BOX_X 14u
#define EI_IND_TEXT_BOX_Y 44u
#define EI_IND_TEXT_BOX_W 68u
#define EI_IND_TEXT_BOX_H 16u

#define EI_IND_WARN_X 696u
#define EI_IND_WARN_Y 418u
#define EI_IND_WARN_SCALE 3u
#define EI_IND_WARN_BOX_X 694u
#define EI_IND_WARN_BOX_Y 416u
#define EI_IND_WARN_BOX_W 14u
#define EI_IND_WARN_BOX_H 19u

static const unsigned char ei_ind_digits[10][5]={
    {7,5,5,5,7},{2,6,2,2,7},{7,4,7,1,7},{7,4,7,4,7},{5,5,7,4,4},
    {7,1,7,4,7},{7,1,7,5,7},{7,4,2,2,2},{7,5,7,5,7},{7,5,7,4,7}
};
static const unsigned char ei_ind_e[5]={7,1,3,1,7};
static const unsigned char ei_ind_i[5]={7,2,2,2,7};
static const unsigned char ei_ind_bang[5]={2,2,2,0,2};
static const unsigned char ei_ind_blank[5]={0,0,0,0,0};

static const unsigned char *ei_ind_glyph(char c)
{
    if(c>='0' && c<='9') return ei_ind_digits[c-'0'];
    if(c=='E') return ei_ind_e;
    if(c=='I') return ei_ind_i;
    if(c=='!') return ei_ind_bang;
    return ei_ind_blank;
}

static void ei_ind_tile(unsigned x,unsigned y,unsigned w,unsigned h,z62_u32 ink)
{
    _Alignas(4) unsigned short rect[4]={x,y,w,h};
    CALL(EI_IND_TILE,void,const unsigned short *,z62_u32)(rect,ink);
}

static void ei_ind_text_pass(unsigned x,unsigned y,const char *text,unsigned scale,z62_u32 ink)
{
    for(unsigned i=0;text[i];++i) {
        const unsigned char *glyph=ei_ind_glyph(text[i]);
        unsigned origin=x+i*4u*scale;
        for(unsigned row=0;row<5u;++row) {
            unsigned bits=glyph[row];
            for(unsigned col=0;col<3u;++col) {
                if(!(bits&(1u<<col))) continue;
                unsigned run=1u;
                while(col+run<3u && (bits&(1u<<(col+run)))) ++run;
                ei_ind_tile(origin+col*scale,y+row*scale,run*scale,scale,ink);
                col+=run-1u;
            }
        }
    }
}

static void ei_ind_text(unsigned x,unsigned y,const char *text,unsigned scale,z62_u32 ink)
{
    ei_ind_text_pass(x+1u,y+1u,text,scale,EI_IND_SHADOW);
    ei_ind_text_pass(x,y,text,scale,ink);
}

static void ei_ind_clear_box(unsigned x,unsigned y,unsigned w,unsigned h)
{
    ei_ind_tile(x,y,w,h,EI_IND_CLEAR);
}

static void ei_ind_format(char *out,unsigned capacity,z62_u32 value)
{
    char digits[5];
    unsigned count=0;
    if(!value) digits[count++]='0';
    while(value && count<5u) {
        digits[count++]=(char)('0'+value%10u);
        value/=10u;
    }
    unsigned p=0;
    if(capacity>=3u) {
        out[p++]='E';
        out[p++]='I';
        out[p++]=' ';
    }
    while(count && p+1u<capacity) out[p++]=digits[--count];
    if(p<capacity) out[p]=0;
    else if(capacity) out[capacity-1u]=0;
}

static int ei_ind_live_view(void)
{
    if(WORD(EI_IND_SHOOTING_MODE)!=1u) return 0;
    if(EI_IND_BYTE(EI_IND_APP_CURRENT)!=0u || WORD(EI_IND_APP_ROOTS)!=EI_IND_LIVE_APP) return 0;
    if(WORD(EI_IND_MENU_REQUEST)) return 0;
    unsigned menu=EI_IND_BYTE(EI_IND_MENU_TASK_STATE);
    unsigned playback=EI_IND_BYTE(EI_IND_PLAYBACK_TASK_STATE);
    if((menu>=1u && menu<=3u) || (playback>=1u && playback<=3u)) return 0;
    if(EI_IND_BYTE(EI_IND_DISPLAY_SNAPSHOT+0x1a6u)) return 0;
    unsigned snapshot=EI_IND_BYTE(EI_IND_DISPLAY_SNAPSHOT);
    if(snapshot!=0u) {
        if((snapshot!=2u && snapshot!=5u) ||
           EI_IND_BYTE(EI_IND_DISPLAY_SNAPSHOT+0x19eu)) return 0;
    }
    if(EI_IND_BYTE(EI_IND_DISPLAY_SCENE)!=0u) return 0;
    if(!(WORD(EI_IND_DISPLAY_OUTPUTS)&1u) || !WORD(EI_IND_DISPLAY_ACTIVE)) return 0;
    return 1;
}

static z62_u32 ei_ind_drawn,ei_ind_drawn_value,ei_ind_drawn_warn,ei_ind_tick;

void ei_indicator_update(void)
{
    z62_u32 step=z62_ei_raw_step();
    z62_u32 enabled=step && z62_user_config_get(Z62_RAW12_CONFIG_KEY,1u) && ei_ind_live_view();
    z62_u32 value=z62_ei_display_value();
    z62_u32 base=z62_ei_base_iso();
    z62_u32 warn=enabled && base==0u;
    if(!enabled) {
        if(!ei_ind_drawn) return;
        if(CALL(EI_IND_PENDING,z62_u32,void)()) return;
        ei_ind_clear_box(EI_IND_TEXT_BOX_X,EI_IND_TEXT_BOX_Y,EI_IND_TEXT_BOX_W,EI_IND_TEXT_BOX_H);
        if(ei_ind_drawn_warn)
            ei_ind_clear_box(EI_IND_WARN_BOX_X,EI_IND_WARN_BOX_Y,EI_IND_WARN_BOX_W,EI_IND_WARN_BOX_H);
        CALL(EI_IND_FLUSH,void,z62_u32)(0);
        CALL(EI_IND_PRESENT,void,void)();
        ei_ind_drawn=0;
        ei_ind_drawn_value=0;
        ei_ind_drawn_warn=0;
        ei_ind_tick=0;
        return;
    }
    if(CALL(EI_IND_PENDING,z62_u32,void)()) return;
    const unsigned short *size=CALL(EI_IND_LCD_SIZE,const unsigned short *,z62_u32)(0);
    if(!size || size[0]!=EI_IND_LCD_W || size[1]!=EI_IND_LCD_H) return;
    z62_u32 changed=ei_ind_drawn && (ei_ind_drawn_value!=value || ei_ind_drawn_warn!=warn);
    z62_u32 now=CALL(EI_IND_TICK,z62_u32,void)();
    if(ei_ind_drawn && !changed && ei_ind_tick && now && now-ei_ind_tick<EI_IND_INTERVAL) return;
    if(changed || !ei_ind_drawn) {
        if(ei_ind_drawn)
            ei_ind_clear_box(EI_IND_TEXT_BOX_X,EI_IND_TEXT_BOX_Y,EI_IND_TEXT_BOX_W,EI_IND_TEXT_BOX_H);
        if(warn || (ei_ind_drawn && ei_ind_drawn_warn))
            ei_ind_clear_box(EI_IND_WARN_BOX_X,EI_IND_WARN_BOX_Y,EI_IND_WARN_BOX_W,EI_IND_WARN_BOX_H);
    }
    char text[8];
    ei_ind_format(text,sizeof(text),value);
    ei_ind_text(EI_IND_TEXT_X,EI_IND_TEXT_Y,text,EI_IND_TEXT_SCALE,EI_IND_INK);
    if(warn) ei_ind_text(EI_IND_WARN_X,EI_IND_WARN_Y,"!",EI_IND_WARN_SCALE,EI_IND_WARN);
    CALL(EI_IND_FLUSH,void,z62_u32)(0);
    CALL(EI_IND_PRESENT,void,void)();
    ei_ind_drawn=1;
    ei_ind_drawn_value=value;
    ei_ind_drawn_warn=warn;
    ei_ind_tick=now;
}
