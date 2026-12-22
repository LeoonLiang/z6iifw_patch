/* SPDX-License-Identifier: MIT */
#ifndef Z62_MENU_H
#define Z62_MENU_H
#include "z62.h"

/* C 1.70 platform binding for owned rows prepended to the setup menu. */
#define Z62_SETUP_MENU 0xc1853e24u
#ifndef Z62_MENU_SLOT
#define Z62_MENU_SLOT 255u /* Grid labels use slots 250 through 254. */
#endif
#define Z62_MENU_ROW_ID 0x2fffu
#define Z62_MENU_ROWS 43u
#define Z62_MENU_EVENTS 61u
#ifndef Z62_MENU_EXTRA_ROWS
#define Z62_MENU_EXTRA_ROWS 2u
#endif
#define Z62_MENU_ROW_VALUE_FLAG 0x0008u
#define Z62_SETUP_PAGE_FIND 0x10620ccfu
#define Z62_SETUP_PAGE_ID 0x1edu
#define Z62_SETUP_WIDGET_EXISTS 0x106378a3u
#define Z62_SETUP_WIDGET_GET 0x106378c1u
#define Z62_SETUP_WIDGET_SET 0x10639421u
typedef z62_u32 (*z62_menu_callback)(z62_u32,z62_u32,z62_u32,z62_u32);
struct z62_menu_row {
    const char *label; /* NULL when the caller assigns a localized ID before publishing. */
    z62_menu_callback callback;
    z62_u32 value;
    z62_u32 value_text; /* dynamic label slot for text values instead of a status code. */
};
struct z62_menu_storage {
    z62_u32 rows[Z62_MENU_ROWS+Z62_MENU_EXTRA_ROWS][7];
    z62_u32 maps[Z62_MENU_ROWS+Z62_MENU_EXTRA_ROWS];
    z62_u32 events[Z62_MENU_EXTRA_ROWS][Z62_MENU_EVENTS][4];
};

static inline void z62_menu_dynamic_label(const char *label,z62_u32 id,z62_u32 style)
{
    ((void (*)(const char *,z62_u32,z62_u32))0x10639c5b)(label,id,style);
}

static inline void z62_menu_set_label(z62_u32 row,const char *label)
{
    z62_menu_dynamic_label(label,Z62_MENU_SLOT+row,0);
}

static inline void z62_menu_setup_row_value(z62_u32 row,z62_u32 value)
{
    z62_u32 page=((z62_u32 (*)(z62_u32,z62_u32))Z62_SETUP_PAGE_FIND)(2u,Z62_SETUP_PAGE_ID);
    if(!page) return;
    z62_u32 widgets=*(const volatile z62_u32 *)(page+0x24u);
    if(!widgets) return;
    if(!((z62_u32 (*)(z62_u32,z62_u32,z62_u32))Z62_SETUP_WIDGET_EXISTS)(
           widgets,row,0u)) return;
    z62_u32 widget=((z62_u32 (*)(z62_u32,z62_u32,z62_u32))Z62_SETUP_WIDGET_GET)(
        widgets,row,0u);
    if(!widget) return;
    void (*const set)(z62_u32,z62_u32)=(void (*)(z62_u32,z62_u32))Z62_SETUP_WIDGET_SET;
    /* Force a redraw even when a text value keeps the same dynamic slot. */
    set(widget,0u);
    set(widget,value);
}

static inline void z62_menu_update_row_value(struct z62_menu_storage *storage,
                                             z62_u32 row,z62_u32 value)
{
    if(!storage || row>=Z62_MENU_ROWS+Z62_MENU_EXTRA_ROWS) return;
    storage->rows[row][5]=value;
    z62_menu_setup_row_value(row,value);
}

/* Storage and callbacks must remain valid until power-off. */
static inline z62_u32 z62_menu_prepare_rows(struct z62_menu_storage *storage,
                                           const struct z62_menu_row *added,z62_u32 count)
{
    volatile z62_u32 *header=(volatile z62_u32 *)Z62_SETUP_MENU;
    const z62_u32 *rows=(const z62_u32 *)0x117d844c;
    const z62_u32 *maps=(const z62_u32 *)0x11816ecc;
    const z62_u32 *events=(const z62_u32 *)maps[Z62_MENU_ROWS-1];
    if(!count || count>Z62_MENU_EXTRA_ROWS || header[3]!=(z62_u32)rows ||
       header[4]!=(z62_u32)maps || header[5]!=0x8002b ||
       events[(Z62_MENU_EVENTS-1)*4]!=0x31b) return 1;
    for(z62_u32 row=0;row<count;++row)
        if(added[row].label && !*(volatile z62_u32 *)(0xc2028884+(Z62_MENU_SLOT+row)*12+4)) return 1;
    for(z62_u32 row=0;row<Z62_MENU_ROWS;++row) {
        for(z62_u32 col=0;col<7;++col) storage->rows[row+count][col]=rows[row*7+col];
        storage->maps[row+count]=maps[row];
    }
    for(z62_u32 row=0;row<count;++row) {
        for(z62_u32 col=0;col<7;++col) storage->rows[row][col]=rows[(Z62_MENU_ROWS-1)*7+col];
        storage->rows[row][0]=Z62_MENU_SLOT+row;
        storage->rows[row][4]=0x1201; /* Native dynamic ASCII label. */
        storage->rows[row][5]=added[row].value;
        if(added[row].value_text) {
            storage->rows[row][4]|=Z62_MENU_ROW_VALUE_FLAG;
            storage->rows[row][5]=added[row].value_text;
        }
        storage->rows[row][6]=Z62_MENU_ROW_ID-row;
        for(z62_u32 i=0;i<Z62_MENU_EVENTS;++i) {
            z62_u32 ev=events[i*4], fn=events[i*4+1], pred=events[i*4+2], dest=events[i*4+3];
            if(ev==0x258 || ev==0x25d || ev==0x27e) {
                fn=(z62_u32)added[row].callback; pred=0; dest=0x435;
            } else if(fn!=0x1063e0c1 && fn!=0x1063e0cd && fn!=0x1063e0d9 &&
                      fn!=0x1063e0dd && fn!=0x1063e0df && fn!=0x1063e105) {
                fn=0; pred=0; dest=dest==0x436 ? 0x436 : 0x435;
            }
            storage->events[row][i][0]=ev;
            storage->events[row][i][1]=fn;
            storage->events[row][i][2]=pred;
            storage->events[row][i][3]=dest;
        }
        storage->maps[row]=(z62_u32)storage->events[row];
        if(added[row].label) z62_menu_set_label(row,added[row].label);
    }
    return 0;
}

static inline void z62_menu_publish_rows(struct z62_menu_storage *storage,z62_u32 count)
{
    volatile z62_u32 *header=(volatile z62_u32 *)Z62_SETUP_MENU;
    __asm__ volatile("dmb sy" ::: "memory");
    header[3]=(z62_u32)storage->rows;
    header[4]=(z62_u32)storage->maps;
    header[5]=0x8002b+count;
}

static inline z62_u32 z62_menu_install_rows(struct z62_menu_storage *storage,
                                           const struct z62_menu_row *added,z62_u32 count)
{
    z62_u32 result=z62_menu_prepare_rows(storage,added,count);
    if(!result) z62_menu_publish_rows(storage,count);
    return result;
}

static inline z62_u32 z62_menu_install(struct z62_menu_storage *storage,
                                      const char *label,z62_menu_callback callback)
{
    const struct z62_menu_row row={label,callback,0xd7,0u};
    return z62_menu_install_rows(storage,&row,1);
}
#endif
