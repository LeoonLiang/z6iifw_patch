/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 JKWTCN (z7ii-extensions)
 */
#ifndef Z62_SLAVE_PEER_H
#define Z62_SLAVE_PEER_H

#include <stdint.h>

/* The dual host publishes the relocated slave image after its module entry returns. */
enum {
    Z62_SLAVE_RAM=0xc0000000u, Z62_SLAVE_RAM_BYTES=0x10000000u,
    Z62_SLAVE_ALIAS=0x40000000u, Z62_SLAVE_BOOT_STATE=0xc1017de0u, Z62_SLAVE_MAX_IMAGE=12u<<20
};

struct z62_slave_peer_header {
    uint32_t protocol,version,bytes;
    const void *mailbox;
};

static inline void z62_slave_peer_clean(const volatile void *data,uint32_t bytes)
{
    uint32_t address=(uint32_t)data;
    __asm__ volatile("dsb sy" ::: "memory");
    for (uint32_t i=0;i<bytes;i+=32u)
        __asm__ volatile("mcr p15,0,%0,c7,c10,1" :: "r"(address+i) : "memory");
    __asm__ volatile("dsb sy" ::: "memory");
}

static inline void z62_slave_peer_invalidate(const volatile void *data,uint32_t bytes)
{
    uint32_t address=(uint32_t)data;
    __asm__ volatile("dsb sy" ::: "memory");
    for (uint32_t i=0;i<bytes;i+=32u)
        __asm__ volatile("mcr p15,0,%0,c7,c6,1" :: "r"(address+i) : "memory");
    __asm__ volatile("dsb sy" ::: "memory");
}

static inline void *z62_slave_peer_alias(uint32_t local,uint32_t bytes)
{
    if ((local&63u) || bytes>Z62_SLAVE_RAM_BYTES ||
        local-Z62_SLAVE_RAM>Z62_SLAVE_RAM_BYTES-bytes) return 0;
    return (void *)(Z62_SLAVE_ALIAS+local-Z62_SLAVE_RAM);
}

/* Call only after recognizing the dual master host. Each field has one writer. */
static inline const volatile struct z62_slave_peer_header *z62_slave_peer_image(void)
{
    const volatile struct {
        uint32_t request;
        int status;
        uint32_t image;
    } *state=(const void *)(Z62_SLAVE_ALIAS+Z62_SLAVE_BOOT_STATE-Z62_SLAVE_RAM);
    z62_slave_peer_invalidate(state,sizeof(*state));
    uint32_t request=state->request;
    if ((request&63u) || request-Z62_SLAVE_ALIAS>=Z62_SLAVE_RAM_BYTES || state->status) return 0;
    return z62_slave_peer_alias(state->image,64u);
}
#endif
