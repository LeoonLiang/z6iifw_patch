/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 JKWTCN (z7ii-extensions)
 */
#ifndef Z62_DUAL_HOST_H
#define Z62_DUAL_HOST_H

#define Z62_HOST_MAX_FILE (4u << 20)
#define Z62_HOST_MAX_MEMORY (12u << 20)
#define Z62_HOST_HEADER 64u

#define Z62_SLAVE_REQUEST 0x5a363253u
#define Z62_SLAVE_AVAILABLE 0x5a363241u
#define Z62_SLAVE_STATE 0xc1017de0u
#define Z62_PEER_BASE 0x40000000u
#define Z62_PEER_SIZE 0x10000000u

enum { Z62_TRANSFER_PENDING, Z62_TRANSFER_DONE, Z62_TRANSFER_ABORTED };
enum { Z62_SLAVE_PENDING = -1, Z62_SLAVE_RECEIVING = -2 };

/* Each record has one writer. The other engine reads through its peer alias. */
struct z62_slave_transfer {
    volatile unsigned int result;
    unsigned int file_size, slot;
    _Alignas(64) unsigned char header[Z62_HOST_HEADER];
};

struct z62_slave_state {
    volatile unsigned int request;
    volatile int status;
    volatile unsigned int image;
};

static inline void z62_clean_to_poc(const volatile void *data, unsigned int size)
{
    unsigned int address = (unsigned int)data;
    __asm__ volatile("dsb sy" ::: "memory");
    for (unsigned int offset = 0; offset < size; offset += 32)
        __asm__ volatile("mcr p15,0,%0,c7,c10,1" :: "r"(address + offset) : "memory");
    __asm__ volatile("dsb sy" ::: "memory");
}

static inline void z62_invalidate_from_poc(const volatile void *data, unsigned int size)
{
    unsigned int address = (unsigned int)data;
    __asm__ volatile("dsb sy" ::: "memory");
    for (unsigned int offset = 0; offset < size; offset += 32)
        __asm__ volatile("mcr p15,0,%0,c7,c6,1" :: "r"(address + offset) : "memory");
    __asm__ volatile("dsb sy" ::: "memory");
}

#endif
