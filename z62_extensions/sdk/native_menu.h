/* SPDX-License-Identifier: MIT */
#ifndef Z62_NATIVE_MENU_H
#define Z62_NATIVE_MENU_H
#include "menu.h"

#define Z62_NATIVE_MENU_ID 0u
#define Z62_NATIVE_MENU_SETUP_ID 0x1edu
#define Z62_NATIVE_MENU_TEMPLATE_ID 0x1fu
#define Z62_NATIVE_MENU_MAX_ROWS 8u
#define Z62_NATIVE_MENU_EVENTS 16u
#define Z62_NATIVE_MENU_CALL(address,result,...) ((result (*)(__VA_ARGS__))(address))

struct z62_native_menu_item {
    z62_u32 text_id;
    z62_u32 row_id;
    z62_menu_callback action;
    z62_u32 destination;
};
struct z62_native_menu {
    z62_u32 header[6],title[24];
    z62_u32 rows[Z62_NATIVE_MENU_MAX_ROWS][7];
    z62_u32 maps[Z62_NATIVE_MENU_MAX_ROWS];
    z62_u32 events[Z62_NATIVE_MENU_MAX_ROWS][Z62_NATIVE_MENU_EVENTS][4];
    z62_u32 callbacks[5];
    const struct z62_native_menu_item *items;
    z62_u32 count,selected,ready;
};

static struct z62_native_menu *z62_native_menu_active;

static z62_u32 z62_native_menu_dispatch(struct z62_native_menu *menu,z62_u32 row)
{
    if(!menu || row>=menu->count || !menu->items[row].action) return 1;
    z62_u32 result=menu->items[row].action(0,row,0,0);
    if(!result) menu->selected=row;
    return result;
}

#define Z62_NATIVE_MENU_SELECT(N) \
static z62_u32 z62_native_menu_select##N(z62_u32 a,z62_u32 b,z62_u32 c,z62_u32 d) \
{ (void)a;(void)b;(void)c;(void)d;return z62_native_menu_dispatch(z62_native_menu_active,N); }
Z62_NATIVE_MENU_SELECT(0) Z62_NATIVE_MENU_SELECT(1)
Z62_NATIVE_MENU_SELECT(2) Z62_NATIVE_MENU_SELECT(3)
Z62_NATIVE_MENU_SELECT(4) Z62_NATIVE_MENU_SELECT(5)
Z62_NATIVE_MENU_SELECT(6) Z62_NATIVE_MENU_SELECT(7)
#undef Z62_NATIVE_MENU_SELECT

static void z62_native_menu_init(const z62_u32 *page)
{
    struct z62_native_menu *menu=z62_native_menu_active;
    if(!menu || !menu->ready || menu->selected>=menu->count) return;
    z62_u32 id=menu->items[menu->selected].row_id;
    if(Z62_NATIVE_MENU_CALL(0x1063f18fu,z62_u32,void)()!=1)
        Z62_NATIVE_MENU_CALL(0x1063bb9bu,void,const z62_u32 *,z62_u32)(page,id);
    Z62_NATIVE_MENU_CALL(0x1063de25u,void,const z62_u32 *,z62_u32,z62_u32)(page,id,1);
}

static z62_u32 z62_native_menu_prepare(struct z62_native_menu *menu,z62_u32 title_id,
                                       const struct z62_native_menu_item *items,z62_u32 count)
{
    static const z62_u32 template_header[6]={0x100au,0x118827dcu,0x117bb06cu,0x117c06f8u,0x117c88dcu,0x30003u};
    static const z62_u32 template_callbacks[5]={0x106e33f5u,0x106e343fu,0x1063e3fdu,0x106e3443u,0};
    static const z62_menu_callback actions[Z62_NATIVE_MENU_MAX_ROWS]={
        z62_native_menu_select0,z62_native_menu_select1,z62_native_menu_select2,z62_native_menu_select3,
        z62_native_menu_select4,z62_native_menu_select5,z62_native_menu_select6,z62_native_menu_select7};
    static const z62_u32 layouts[Z62_NATIVE_MENU_MAX_ROWS-1u]={
        0x118827bcu,0x118827dcu,0x118827ecu,0x118827fcu,
        0x1188280cu,0x1188281cu,0x1188282cu};
    if(!menu || !items || count<2u || count>Z62_NATIVE_MENU_MAX_ROWS) return 1;
    const z62_u32 *page=(const z62_u32 *)Z62_NATIVE_MENU_CALL(0x10620ccfu,z62_u32,z62_u32,z62_u32)(2,Z62_NATIVE_MENU_ID);
    const z62_u32 *setup=(const z62_u32 *)Z62_NATIVE_MENU_CALL(0x10620ccfu,z62_u32,z62_u32,z62_u32)(2,Z62_NATIVE_MENU_SETUP_ID);
    if(!page || !setup || setup[0]!=0x01ed0002u || setup[10]!=Z62_SETUP_MENU) return 1;
    for(z62_u32 i=0;i<11u;++i) if(page[i]) return 2;
    const z62_u32 *stock_header=(const z62_u32 *)0xc1853a7cu;
    const z62_u32 *stock_callbacks=(const z62_u32 *)0x1096be9cu;
    for(z62_u32 i=0;i<6u;++i) if(stock_header[i]!=template_header[i]) return 1;
    for(z62_u32 i=0;i<5u;++i) if(stock_callbacks[i]!=template_callbacks[i]) return 1;
    for(z62_u32 row=0;row<3u;++row)
        if(*(const z62_u32 *)(stock_header[4]+row*4) &&
           *(const z62_u32 *)(*(const z62_u32 *)(stock_header[4]+row*4)+14u*16u)!=0x31bu) return 1;
    const z62_u32 *setup_header=(const z62_u32 *)setup[10];
    const z62_u32 *stock_title=(const z62_u32 *)setup_header[2];
    const z62_u32 *stock_rows=(const z62_u32 *)stock_header[3];
    const z62_u32 *stock_events=(const z62_u32 *)*(const z62_u32 *)stock_header[4];
    for(z62_u32 i=0;i<6u;++i) menu->header[i]=stock_header[i];
    for(z62_u32 i=0;i<16u;++i) menu->title[i]=stock_title[i];
    for(z62_u32 i=16u;i<24u;++i) menu->title[i]=0;
    for(z62_u32 i=0;i<5u;++i) menu->callbacks[i]=stock_callbacks[i];
    menu->title[0]=title_id;
    menu->title[1]=1;
    if(!title_id) for(z62_u32 i=0;i<24u;++i) menu->title[i]=0;
    menu->header[0]=setup_header[0];
    menu->header[1]=layouts[count-2u];
    menu->header[2]=(z62_u32)menu->title;
    menu->header[3]=(z62_u32)menu->rows;
    menu->header[4]=(z62_u32)menu->maps;
    menu->header[5]=count|(count<<16);
    menu->callbacks[0]=(z62_u32)z62_native_menu_init;
    for(z62_u32 row=0;row<count;++row) {
        for(z62_u32 col=0;col<7u;++col) menu->rows[row][col]=stock_rows[col];
        menu->rows[row][0]=items[row].text_id;
        if(items[row].text_id>=Z62_MENU_SLOT) menu->rows[row][4]=0x1200u;
        menu->rows[row][6]=items[row].row_id;
        for(z62_u32 i=0;i<Z62_NATIVE_MENU_EVENTS;++i) {
            const z62_u32 *event=stock_events+i*4u;
            z62_u32 *entry=menu->events[row][i];
            for(z62_u32 col=0;col<4u;++col) entry[col]=event[col];
            z62_u32 ev=event[0];
            if(ev==0x258u || ev==0x25cu || ev==0x25du || ev==0x27eu) {
                entry[1]=(z62_u32)actions[row];
                entry[2]=0;
                entry[3]=items[row].destination ? items[row].destination : 0x436u;
            }
        }
        menu->maps[row]=(z62_u32)menu->events[row];
    }
    menu->items=items;
    menu->count=count;
    menu->selected=0;
    menu->ready=1;
    return 0;
}

static z62_u32 z62_native_menu_show(struct z62_native_menu *menu)
{
    if(!menu || !menu->ready || menu->selected>=menu->count) return 1;
    z62_u32 page_address=Z62_NATIVE_MENU_CALL(0x10620ccfu,z62_u32,z62_u32,z62_u32)(2,Z62_NATIVE_MENU_ID);
    z62_u32 setup=Z62_NATIVE_MENU_CALL(0x10620ccfu,z62_u32,z62_u32,z62_u32)(2,Z62_NATIVE_MENU_SETUP_ID);
    if(*(const z62_u32 *)setup!=0x01ed0002u) return 1;
    volatile z62_u32 *page=(volatile z62_u32 *)page_address;
    z62_native_menu_active=menu;
    page[1]=setup;
    page[4]=(z62_u32)menu->callbacks;
    page[10]=(z62_u32)menu->header;
    *(volatile unsigned short *)(page_address+0x16u)=0;
    *(volatile unsigned short *)(page_address+0x18u)=0;
    __asm__ volatile("dmb sy" ::: "memory");
    page[0]=2u;
    Z62_NATIVE_MENU_CALL(0x1063dd8bu,void,z62_u32,z62_u32)(2,Z62_NATIVE_MENU_ID);
    return 0;
}

static void __attribute__((unused))
z62_native_menu_bind_back(struct z62_native_menu *menu,z62_menu_callback action)
{
    if(!menu || !menu->ready) return;
    for(z62_u32 row=0;row<menu->count;++row)
        for(z62_u32 i=0;i<Z62_NATIVE_MENU_EVENTS;++i) {
            z62_u32 *entry=menu->events[row][i];
            if(entry[0]==0x257u || entry[0]==0x272u) {
                entry[1]=(z62_u32)action;
                entry[2]=0;
                entry[3]=0x435u;
            }
        }
}
#endif
