/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 JKWTCN (z7ii-extensions)
 */
#ifndef Z62_SLAVE_LOADER_H
#define Z62_SLAVE_LOADER_H

#include "slave.h"
#include "dual_host.h"

#define Z62_SLAVE_MAX_FILE Z62_HOST_MAX_FILE
#define Z62_SLAVE_MAX_MEMORY Z62_HOST_MAX_MEMORY

enum z62_slave_status {
    Z62_SLAVE_LOADED,
    Z62_SLAVE_BAD_HEADER,
    Z62_SLAVE_BAD_CRC,
    Z62_SLAVE_BAD_RELOC,
    Z62_SLAVE_BAD_MEMORY,
    Z62_SLAVE_ENTRY_FAILED,
    Z62_SLAVE_TRANSFER_FAILED
};

/* Read the memory requirement from a complete 64-byte header. */
z62_slave_u32 z62_slave_image_memory(const void *header, z62_slave_u32 file_size);

/* The caller supplies an immutable, trusted file and exclusive 64-byte-aligned
 * executable storage, or reuses the file body itself as executable storage.
 * The platform publishes the prepared image to its CPUs.
 * Keep storage resident after either result that called the module entry. */
enum z62_slave_status z62_slave_load(const void *file, z62_slave_u32 file_size,
                                   void *image, z62_slave_u32 capacity,
                                   void (*publish)(void *, z62_slave_u32));
#endif
