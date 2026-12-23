/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 JKWTCN. See ../host/LICENSE.z7ii-extensions.
 * Adapted from JKWTCN/z7ii-extensions battery_percent/display.c.
 * Z6II C1.70, included by portrait_menu.c in the live GUI callback.
 * Chain the stock battery painters and draw our label last in the LCD list.
 */
static u32 battery_depth, battery_output;
/* A spare regular-object slot in the native live GUI's own container. Its
 * normal teardown releases the text object and font cache with the other HUD
 * controls. Never replace a slot occupied by another native control. */
#define BATTERY_POOL_SLOT 1199u
#define BATTERY_LABEL_SLOT 286u
#define BATTERY_TEXT_ID 0x2f20u
static u32 battery_sampled,battery_sample_tick,battery_sample_source;
static u32 battery_percent=0xffffffffu;
static u32 battery_text_value=0xffffffffu,battery_text_object,battery_text_orientation;

static u32 battery_owned_object(void)
{
    /* Revalidate ownership after a native GUI container rebuild. */
    u32 container=WORD(0xc202cef0u);
    if (!ram_words(container,3) ||
        *(volatile unsigned short *)(container+4)<=BATTERY_POOL_SLOT) return 0;
    u32 slots=WORD(container+8);
    if (!ram_words(slots,BATTERY_POOL_SLOT+1)) return 0;
    u32 object=WORD(slots+4*BATTERY_POOL_SLOT);
    return ram_words(object,40) && object==battery_text_object && WORD(object)==BATTERY_TEXT_ID ? object : 0;
}

#define BATTERY_LAYERS 0xc2b922e8u
#define BATTERY_LAYER_COUNT 10u
#define BATTERY_LAYER_BYTES 48u
#define BATTERY_STOCK_TEXT 0x10653fb1u
#define BATTERY_STOCK_RECT 0x106f22a7u
static u32 battery_bound;

static int battery_icon_visible(void)
{
    /* The live display selects a layer independently of the REC state.
     * An allocated object alone does not mean its icon is showing. */
    for (u32 i=0;i<BATTERY_LAYER_COUNT;++i)
        if (BYTE(BATTERY_LAYERS+i*BATTERY_LAYER_BYTES+1)) return 1;
    return 0;
}

static void battery_dirty(void)
{
    if (!battery_enabled() || (WORD(DISPLAY_OUTPUTS)&7u)!=1 ||
        BYTE(DISPLAY_SCENE) || !battery_icon_visible()) return;
    u32 object=battery_owned_object();
    if (object && WORD(object+0x28)) WORD(object+0x44)=1;
}

static u32 battery_native_text(u32 a,u32 b,u32 c,u32 d)
{
    u32 result=CALL(BATTERY_STOCK_TEXT,u32,u32,u32,u32,u32)(a,b,c,d);
    battery_dirty();
    return result;
}

static u32 battery_native_rect(u32 a,u32 b,u32 c,u32 d)
{
    u32 result=CALL(BATTERY_STOCK_RECT,u32,u32,u32,u32,u32)(a,b,c,d);
    battery_dirty();
    return result;
}

static u32 battery_bind_native(u32 enable)
{
    /* Constructors may rebuild either child. Re-read live slots instead of
     * retaining pointers across GUI teardown. Never replace another painter. */
    u32 changed=0;
    for (u32 i=0;i<BATTERY_LAYER_COUNT;++i) {
        u32 layer=BATTERY_LAYERS+i*BATTERY_LAYER_BYTES;
        for (u32 j=0;j<2;++j) {
            u32 slot=layer+0x24+4*j, object=WORD(slot);
            if (!ram_words(object,20) || object==battery_text_object) continue;
            u32 current=WORD(object+0x4c), replacement;
            if (enable) {
                if (current==BATTERY_STOCK_TEXT) replacement=(u32)battery_native_text;
                else if (current==BATTERY_STOCK_RECT) replacement=(u32)battery_native_rect;
                else continue;
            } else {
                if (current==(u32)battery_native_text) replacement=BATTERY_STOCK_TEXT;
                else if (current==(u32)battery_native_rect) replacement=BATTERY_STOCK_RECT;
                else continue;
            }
            if (WORD(slot)==object &&
                __atomic_compare_exchange_n(&WORD(object+0x4c),&current,replacement,0,
                                            __ATOMIC_ACQ_REL,__ATOMIC_RELAXED))
                changed=1;
        }
    }
    battery_bound=enable;
    return changed;
}

static void battery_retire(u32 object)
{
    if (!object || !WORD(object+0x28)) return;
    if ((WORD(DISPLAY_OUTPUTS)&7u)==1 && current_page()==LIVE && !BYTE(DISPLAY_SCENE))
        battery_clear(battery_text_orientation);
    CALL(0x1063940bu,u32,u32,u32)(object,0);
    /* A final dirty text node would cover the restored native hatch. */
    WORD(object+0x44)=0;
    CALL(0x10557a09u,void,void)();
}

static u32 battery_read_percent(void)
{
    u32 info[20];
    for (u32 i=0;i<20;++i) info[i]=0xffffffffu;
    const unsigned char *flags=(const unsigned char *)info;
    CALL(0x103fc16fu,void,u32 *)(info);
    /* Battery info selects the dual-slot page at +0x05. That page uses
     * +0x07 to highlight the supplying slot and checks validity per slot. */
    if (flags[0x05]!=1) return info[0x18/4];
    if (flags[0x07]==1 && flags[0x22]==1) return info[0x30/4];
    if (flags[0x07]==2 && flags[0x3a]==1) return info[0x48/4];
    return 0xffffffffu;
}

static u32 battery_painter(u32 object,u32 next,u32 c,u32 d)
{
    if (!battery_enabled() || (WORD(DISPLAY_OUTPUTS)&7u)!=1 || BYTE(DISPLAY_SCENE) ||
        !battery_icon_visible())
        return 0;
    if (WORD(object+0x28)) {
        /* Redraw the whole silhouette: the stock glyph's visible frame is
         * inset from its layout box, so an interior-only cover clips it.
         * Keep a two-pixel white frame with transparent padding. Native RGBA
         * zero clears the old OSD pixels and skips the fill, removing the
         * stock hatch and old digits rather than blending over them. */
        static const unsigned short rectangles[5][4]={
            {2,396,62,428},{8,398,60,426},{10,400,58,424},
            {3,405,8,419},{5,407,8,417}
        };
        u32 backdrop[24];
        for (u32 i=0;i<24;++i) backdrop[i]=WORD(object+4*i);
        backdrop[1]=6;
        backdrop[2]=0;
        backdrop[3]=6;
        backdrop[13]=2; /* Direct RGBA color, rather than a palette index. */
        for (u32 i=0;i<5;++i) {
            backdrop[4]=rectangles[i][0]|((u32)rectangles[i][1]<<16);
            backdrop[5]=rectangles[i][2]|((u32)rectangles[i][3]<<16);
            backdrop[14]=(i==1 || i==3) ? 0xffffffffu : 0u;
            backdrop[17]=1;
            CALL(BATTERY_STOCK_RECT,void,u32 *,u32,u32,u32)(backdrop,next,c,d);
        }
    }
    __atomic_store_n(&battery_painting,1,__ATOMIC_RELEASE);
    u32 result=CALL(BATTERY_STOCK_TEXT,u32,u32,u32,u32,u32)(object,next,c,d);
    __atomic_store_n(&battery_painting,0,__ATOMIC_RELEASE);
    return result;
}

__attribute__((noinline)) static void battery_update(u32 output_before)
{
    /* battery_before_live retires the owned overlay before the native pass. No
     * container, icon, readiness or clock queries are needed while disabled. */
    if (!battery_enabled()) {
        battery_sampled=0;
        return;
    }
    u32 container=WORD(0xc202cef0u);
    if (!ram_words(container,3)) return;
    if (*(volatile unsigned short *)(container+4)<=BATTERY_POOL_SLOT) return;
    u32 slots=WORD(container+8);
    if (!ram_words(slots,BATTERY_POOL_SLOT+1)) return;
    u32 object=WORD(slots+4*BATTERY_POOL_SLOT);
    if (object && (!ram_words(object,40) ||
                   object!=battery_text_object || WORD(object)!=BATTERY_TEXT_ID)) return;
    u32 menu=BYTE(MENU_TASK_STATE),playback=BYTE(PLAYBACK_TASK_STATE);
    u32 mode=WORD(SHOOTING_MODE),state=BYTE(DISPLAY_SNAPSHOT+0x1a7),op=BYTE(DISPLAY_SNAPSHOT);
    /* Both photo (0) and movie (1) use the live LCD's native battery layers.
     * Native battery masks allow all four movie display states (0..3),
     * including the alternate layout used while recording. Requiring zero
     * here hid the percentage until the camera returned to standby. */
    u32 visible=output_before==1 && (WORD(DISPLAY_OUTPUTS)&7u)==1 &&
        !BYTE(DISPLAY_SCENE) && mode<=1 && !BYTE(APP_CURRENT) &&
        WORD(APP_ROOTS)==LIVE_APP &&
        (op==0 || op==2 || op==5) && !BYTE(DISPLAY_SNAPSHOT+0x1a6) &&
        (mode==1 ? state<=3 : !state) && !WORD(MENU_REQUEST) &&
        !(menu>=1 && menu<=3) &&
        !(playback>=1 && playback<=3);
    if (display_work_pending() || !CALL(0x105260d7u,u32,void)()) return;
    visible=visible && battery_icon_visible();
    if (visible) {
        const unsigned short *size=CALL(0x1063839bu,const unsigned short *,u32)(0);
        visible=WORD(0xc181d3acu) && size && size[0]==LCD_W && size[1]==LCD_H;
    }
    if (!visible) {
        battery_retire(object);
        battery_sampled=0;
        return;
    }
    u32 now=CALL(0x106317d5u,u32,void)();
    /* The native live battery painter uses this field for its slot label. */
    u32 source=BYTE(DISPLAY_SNAPSHOT+0x1c3);
    u32 refresh=!battery_sampled || source!=battery_sample_source || now-battery_sample_tick>=1000u;
    if (refresh) {
        battery_percent=battery_read_percent();
        battery_sample_tick=now;
        battery_sample_source=source;
        battery_sampled=1;
    }
    if (battery_percent>100) {
        battery_retire(object);
        return;
    }
    u32 label=0xc2028884u+12*BATTERY_LABEL_SLOT;
    if (!WORD(label+4)) return;
    u32 rebound=battery_bind_native(1);

    u32 created=!object;
    if (created) {
        if (WORD(label) && !battery_text_object) return;
        object=CALL(0x10637877u,u32,u32,u32,u32)(container,0,BATTERY_POOL_SLOT);
        if (!ram_words(object,40)) return;
        WORD(object)=BATTERY_TEXT_ID;
        *(volatile unsigned short *)(object+4)=2;
        WORD(object+8)=BATTERY_LABEL_SLOT;
        WORD(object+0xc)=2;
        WORD(object+0x10)=10u|(400u<<16);
        WORD(object+0x14)=60u|(424u<<16);
        WORD(object+0x18)=0; /* Native horizontal centering. */
        WORD(object+0x28)=0;
        WORD(object+0x2c)=1;
        WORD(object+0x34)=WORD(object+0x3c)=0x1000;
        WORD(object+0x38)=1;
        WORD(object+0x40)=0x2ed;
        WORD(object+0x48)=0xc202cef8u;
        WORD(object+0x98)=WORD(object+0x10);
        WORD(object+0x9c)=WORD(object+0x14);
        CALL(0x106543fbu,void,u32)(object);
        CALL(0x1065447bu,u32,u32,u32)(object,1); /* Measure before centering. */
        CALL(0x1073e301u,u32,u32,u32)(object,(u32)battery_painter);
        CALL(0x10638f3fu,u32,u32,u32)(0xc202cef8u,object);
    }
    u32 orientation=live_orientation;
    u32 changed=created || battery_percent!=battery_text_value ||
                orientation!=battery_text_orientation || !WORD(object+0x28);
    if (changed) {
        char text[8];
        u32 pos=0;
        if (battery_percent==100) text[pos++]='1';
        if (battery_percent>=10) text[pos++]='0'+battery_percent/10%10;
        text[pos++]='0'+battery_percent%10;
        text[pos++]='%';
        text[pos]=0;
        CALL(0x10639c5bu,void,const char *,u32,u32)(text,BATTERY_LABEL_SLOT,BYTE(0xc181dc6eu));
        CALL(0x1063941du,u32,u32,u32,u32)(object,BATTERY_LABEL_SLOT,2);
        CALL(0x1063940bu,u32,u32,u32)(object,1);
        battery_text_object=object;
        battery_text_value=battery_percent;
        battery_text_orientation=orientation;
    }
    /* Native callbacks dirty the label immediately. Keep the one-second
     * refresh for buffer flips with no painter call, only while visible. */
    if (changed || rebound || refresh) {
        WORD(object+0x44)=1;
        CALL(0x106393dfu,void,u32,u32)(0xc202cef8u,1);
        if (CALL(0x105254abu,u32,void)() && !display_work_pending())
            CALL(0x10524627u,void,void)();
    }
}

static void battery_before_live(void)
{
    if (++battery_depth!=1) return;
    battery_output=WORD(DISPLAY_OUTPUTS)&7u;
    if (!battery_enabled()) {
        if (battery_bound && !display_work_pending()) {
            battery_bind_native(0);
            battery_retire(battery_owned_object());
        }
        return;
    }
    u32 orientation=rotation_enabled() ? orientation_read() : 0;
    live_orientation=is_portrait(orientation) ? orientation : 0;
    u32 object=battery_owned_object();
    if (!object || !WORD(object+0x28) || display_work_pending()) return;
    if (!battery_icon_visible()) {
        battery_retire(object);
    } else if (battery_output==1 && current_page()==LIVE && !BYTE(DISPLAY_SCENE) &&
               live_orientation!=battery_text_orientation) {
        battery_clear(battery_text_orientation);
    }
}

static void battery_after_live(void)
{
    if (battery_depth==1) battery_update(battery_output);
    --battery_depth;
}
