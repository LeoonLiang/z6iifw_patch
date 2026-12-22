/* SPDX-License-Identifier: MIT */
#include "z62.h"
#include "user_config.h"

#ifndef WORD
#define WORD(a) (*(volatile z62_u32 *)(a))
#define CALL(a, result, ...) ((result (*)(__VA_ARGS__))(a))
#endif
#define GUIDE_BYTE(a) (*(volatile unsigned char *)(a))

#define FRAME_GUIDE_CONFIG_KEY 0x5a62001au
enum {
    FRAME_GUIDE_OFF=0u,
    FRAME_GUIDE_2_35=1u,
    FRAME_GUIDE_4_3=2u,
    FRAME_GUIDE_3_1=3u,
    FRAME_GUIDE_1_1=4u,
    FRAME_GUIDE_2_1=5u,
    FRAME_GUIDE_MODES=6u
};

#define GUIDE_LCD_W 720u
#define GUIDE_LCD_H 480u
#define GUIDE_VIDEO_Y 38u
#define GUIDE_VIDEO_H 404u
#define GUIDE_THICKNESS 2u
#define GUIDE_INK 0x2d7u
#define GUIDE_CLEAR 0x2edu

#define GUIDE_SHOOTING_MODE 0xc253dab8u
#define GUIDE_APP_ROOTS 0xc202f7e4u
#define GUIDE_APP_CURRENT 0xc1821b4cu
#define GUIDE_LIVE_APP 0xc1821b50u
#define GUIDE_MENU_REQUEST 0xc181dae8u
#define GUIDE_MENU_TASK_STATE (0xc1824eb4u+0x6cu)
#define GUIDE_PLAYBACK_TASK_STATE (0xc182814cu+0x6cu)
#define GUIDE_DISPLAY_SNAPSHOT 0xc202bf40u
#define GUIDE_DISPLAY_SCENE 0xc181dabdu
#define GUIDE_DISPLAY_OUTPUTS 0xc181d3ccu
#define GUIDE_DISPLAY_ACTIVE 0xc181d3acu

#define GUIDE_TILE 0x10524929u
#define GUIDE_FLUSH 0x1063acc1u
#define GUIDE_PRESENT 0x10524627u
#define GUIDE_PENDING 0x106387f5u
#define GUIDE_LCD_SIZE 0x1063839bu
#define GUIDE_TICK 0x106317d5u
#define GUIDE_INTERVAL 100u

struct guide_rect { unsigned short x,y,w,h; };

static const struct guide_rect guide_rects_photo[FRAME_GUIDE_MODES][2]={
    [FRAME_GUIDE_OFF ]={{0,0,0,0},{0,0,0,0}},
    [FRAME_GUIDE_2_35]={{0,87,GUIDE_LCD_W,GUIDE_THICKNESS},{0,391,GUIDE_LCD_W,GUIDE_THICKNESS}},
    [FRAME_GUIDE_4_3 ]={{40,0,GUIDE_THICKNESS,GUIDE_LCD_H},{678,0,GUIDE_THICKNESS,GUIDE_LCD_H}},
    [FRAME_GUIDE_3_1 ]={{0,120,GUIDE_LCD_W,GUIDE_THICKNESS},{0,358,GUIDE_LCD_W,GUIDE_THICKNESS}},
    [FRAME_GUIDE_1_1 ]={{120,0,GUIDE_THICKNESS,GUIDE_LCD_H},{598,0,GUIDE_THICKNESS,GUIDE_LCD_H}},
    [FRAME_GUIDE_2_1 ]={{0,60,GUIDE_LCD_W,GUIDE_THICKNESS},{0,418,GUIDE_LCD_W,GUIDE_THICKNESS}}
};

static const struct guide_rect guide_rects_video[FRAME_GUIDE_MODES][2]={
    [FRAME_GUIDE_OFF ]={{0,0,0,0},{0,0,0,0}},
    [FRAME_GUIDE_2_35]={{0,87,GUIDE_LCD_W,GUIDE_THICKNESS},{0,391,GUIDE_LCD_W,GUIDE_THICKNESS}},
    [FRAME_GUIDE_4_3 ]={{90,GUIDE_VIDEO_Y,GUIDE_THICKNESS,GUIDE_VIDEO_H},{628,GUIDE_VIDEO_Y,GUIDE_THICKNESS,GUIDE_VIDEO_H}},
    [FRAME_GUIDE_3_1 ]={{0,120,GUIDE_LCD_W,GUIDE_THICKNESS},{0,358,GUIDE_LCD_W,GUIDE_THICKNESS}},
    [FRAME_GUIDE_1_1 ]={{158,GUIDE_VIDEO_Y,GUIDE_THICKNESS,GUIDE_VIDEO_H},{560,GUIDE_VIDEO_Y,GUIDE_THICKNESS,GUIDE_VIDEO_H}},
    [FRAME_GUIDE_2_1 ]={{0,60,GUIDE_LCD_W,GUIDE_THICKNESS},{0,418,GUIDE_LCD_W,GUIDE_THICKNESS}}
};

static z62_u32 guide_drawn,guide_drawn_mode,guide_drawn_video,guide_tick;

z62_u32 framing_guide_mode(void)
{
    z62_u32 mode=z62_user_config_get(FRAME_GUIDE_CONFIG_KEY,FRAME_GUIDE_OFF);
    return mode<FRAME_GUIDE_MODES ? mode : FRAME_GUIDE_OFF;
}

z62_u32 framing_guide_set_mode(z62_u32 mode)
{
    if(mode>=FRAME_GUIDE_MODES) return 1u;
    return z62_user_config_set(FRAME_GUIDE_CONFIG_KEY,mode)==Z62_USER_CONFIG_OK ? 0u : 1u;
}

static int guide_opengate_video(void)
{
#if Z62_RAW12_VIDEO && Z62_WITH_OPENGATE
    return z62_opengate_mode() && og_active;
#else
    return 0;
#endif
}

static int guide_live_view(z62_u32 *video)
{
    z62_u32 shooting=WORD(GUIDE_SHOOTING_MODE);
    if(shooting>1u) return 0;
    if(GUIDE_BYTE(GUIDE_APP_CURRENT)!=0u || WORD(GUIDE_APP_ROOTS)!=GUIDE_LIVE_APP) return 0;
    if(WORD(GUIDE_MENU_REQUEST)) return 0;
    unsigned menu=GUIDE_BYTE(GUIDE_MENU_TASK_STATE);
    unsigned playback=GUIDE_BYTE(GUIDE_PLAYBACK_TASK_STATE);
    if((menu>=1u && menu<=3u) || (playback>=1u && playback<=3u)) return 0;
    if(GUIDE_BYTE(GUIDE_DISPLAY_SNAPSHOT+0x1a6u)) return 0;
    unsigned snapshot=GUIDE_BYTE(GUIDE_DISPLAY_SNAPSHOT);
    if(snapshot!=0u) {
        if((snapshot!=2u && snapshot!=5u) ||
           GUIDE_BYTE(GUIDE_DISPLAY_SNAPSHOT+0x19eu)) return 0;
    }
    if(GUIDE_BYTE(GUIDE_DISPLAY_SCENE)!=0u) return 0;
    if(!(WORD(GUIDE_DISPLAY_OUTPUTS)&1u) || !WORD(GUIDE_DISPLAY_ACTIVE)) return 0;
    *video=shooting==1u && !guide_opengate_video();
    return 1;
}

static void guide_tile(unsigned x,unsigned y,unsigned w,unsigned h,z62_u32 ink)
{
    _Alignas(4) unsigned short rect[4]={x,y,w,h};
    CALL(GUIDE_TILE,void,const unsigned short *,z62_u32)(rect,ink);
}

static void guide_draw_mode(z62_u32 mode,z62_u32 video,z62_u32 ink)
{
    const struct guide_rect (*rects)[2]=video ? guide_rects_video : guide_rects_photo;
    for(unsigned i=0;i<2u;++i) {
        const struct guide_rect *rect=&rects[mode][i];
        guide_tile(rect->x,rect->y,rect->w,rect->h,ink);
    }
}

void framing_guide_update(void)
{
    z62_u32 mode=framing_guide_mode(),video=0u;
    int active=mode!=FRAME_GUIDE_OFF && guide_live_view(&video);
    if(!active) {
        if(!guide_drawn) return;
        if(CALL(GUIDE_PENDING,z62_u32,void)()) return;
        guide_draw_mode(guide_drawn_mode,guide_drawn_video,GUIDE_CLEAR);
        CALL(GUIDE_FLUSH,void,z62_u32)(0);
        CALL(GUIDE_PRESENT,void,void)();
        guide_drawn=0;
        guide_drawn_mode=FRAME_GUIDE_OFF;
        guide_drawn_video=0;
        guide_tick=0;
        return;
    }
    if(CALL(GUIDE_PENDING,z62_u32,void)()) return;
    const unsigned short *size=CALL(GUIDE_LCD_SIZE,const unsigned short *,z62_u32)(0);
    if(!size || size[0]!=GUIDE_LCD_W || size[1]!=GUIDE_LCD_H) return;
    unsigned changed=guide_drawn && (guide_drawn_mode!=mode || guide_drawn_video!=video);
    z62_u32 now=CALL(GUIDE_TICK,z62_u32,void)();
    if(guide_drawn && !changed && guide_tick && now && now-guide_tick<GUIDE_INTERVAL) return;
    if(changed) guide_draw_mode(guide_drawn_mode,guide_drawn_video,GUIDE_CLEAR);
    guide_draw_mode(mode,video,GUIDE_INK);
    CALL(GUIDE_FLUSH,void,z62_u32)(0);
    CALL(GUIDE_PRESENT,void,void)();
    guide_drawn=1;
    guide_drawn_mode=mode;
    guide_drawn_video=video;
    guide_tick=now;
}
