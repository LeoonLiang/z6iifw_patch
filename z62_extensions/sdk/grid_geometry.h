/* SPDX-License-Identifier: MIT */
#ifndef Z62_GRID_GEOMETRY_H
#define Z62_GRID_GEOMETRY_H
#include "grid_menu.h"

/* The packet already contains the stock viewport, clipping and line color.
 * Only move its interior lines. The rectangle endpoints remain unchanged,
 * making repeated processing of a queued packet idempotent.
 * Descriptor layout is shared between the Z7II and Z6II display tasks —
 * verified field-by-field against the run #15 QEMU dump (research-notes.md):
 * x=0x14, right=0x18, y=0x22, bottom=0x26, step_y=0x10, lines_h=0x12,
 * y0=0x16, y1=0x1a, step_x=0x1c, lines_v=0x1e, x0=0x20, x1=0x24, u16 each.
 *
 * The z7ii line-count early return (style 4x4 with lines 3/3) is NOT ported:
 * the Z6II stock grid already carries 3+3 lines at 4x4 spacing (run #15),
 * so the count test fires on the untransformed stock descriptor. Recomputing
 * from the untouched endpoints is idempotent for every style, so the early
 * return is only an optimization — dropping it keeps the 4x4 style correct
 * even where stock spacing differs from the 4x4 computation.
 */
z62_u32 grid_transform(void *descriptor,z62_u32 style)
{
    unsigned char *p=descriptor;
    unsigned short *v=descriptor;
    if(style==Z62_GRID_OFF || style>Z62_GRID_STYLE_MAX) return 0;
    z62_u32 x=v[0x14/2], y=v[0x22/2];
    z62_u32 right=v[0x18/2], bottom=v[0x26/2];
    if(right<=x || bottom<=y || v[0x1a/2]<v[0x16/2] || v[0x24/2]<v[0x20/2]) return 0;
    z62_u32 width=right-x, height=bottom-y;
    z62_u32 horizontal_thickness=v[0x1a/2]-v[0x16/2];
    z62_u32 vertical_thickness=v[0x24/2]-v[0x20/2];
    if(width<8 || height<8) return 0;
    z62_u32 first_x,first_y,step_x,step_y,lines;
    if(style==Z62_GRID_FOUR) {
        first_x=((width+4)/8)*2;
        first_y=((height+4)/8)*2;
        step_x=first_x; step_y=first_y; lines=3;
    } else if(style==Z62_GRID_TWO) {
        /* Round the midpoint to the nearest even pixel, as for other styles. */
        first_x=((width+2)/4)*2;
        first_y=((height+2)/4)*2;
        step_x=first_x; step_y=first_y; lines=1;
    } else {
        if(style==Z62_GRID_THIRDS) {
            first_x=((width+3)/6)*2;
            first_y=((height+3)/6)*2;
        } else {
            /* 25033 / 65536 approximates 0.381966; round to even pixels. */
            first_x=((width*25033u+65536u)>>17)*2;
            first_y=((height*25033u+65536u)>>17)*2;
        }
        step_x=(width-2*first_x)&~1u;
        step_y=(height-2*first_y)&~1u;
        lines=2;
    }
    if(x+first_x+vertical_thickness>right || y+first_y+horizontal_thickness>bottom)
        return 0;
    v[0x16/2]=(unsigned short)(y+first_y);
    v[0x1a/2]=(unsigned short)(y+first_y+horizontal_thickness);
    v[0x20/2]=(unsigned short)(x+first_x);
    v[0x24/2]=(unsigned short)(x+first_x+vertical_thickness);
    v[0x10/2]=(unsigned short)step_y;
    v[0x1c/2]=(unsigned short)step_x;
    p[0x12]=(unsigned char)lines;
    p[0x1e]=(unsigned char)lines;
    return 1;
}

#endif