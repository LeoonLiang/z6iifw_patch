/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 JKWTCN (z7ii-extensions)
 */
.syntax unified
.thumb
.section .text.entry,"ax",%progbits
.global z62_slave_request_hook
.thumb_func
z62_slave_request_hook:
    push.w {r0-r3, r12, lr}
    bl z62_slave_receive_request
    cmp r0, #0
    pop.w {r0-r3, r12, lr}
    bne 1f
    push.w {r0-r8, lr}
    ldr pc, =0x100b5d2f
1:  bx lr
.ltorg
