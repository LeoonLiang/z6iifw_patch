/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 JKWTCN (z7ii-extensions)
 */
#ifndef Z62_SLAVE_H
#define Z62_SLAVE_H

typedef unsigned int z62_slave_u32;
#define Z62_SLAVE_ABI 1u
#define Z62_SLAVE_TARGET 0x01700062u

/* Lifetime extends through the loaded module's lifetime. */
struct z62_slave_api {
    z62_slave_u32 abi, size, target;
};

z62_slave_u32 z62_main(const struct z62_slave_api *api);
#endif
