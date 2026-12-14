/* SPDX-License-Identifier: MIT */
#include "slave.h"
#include "slave_peer.h"

static _Alignas(64) volatile uint32_t result[16];
__attribute__((used,section(".z62_peer")))
static const struct z62_slave_peer_header peer={0x36324550u,1,sizeof(result),(const void *)result};

z62_slave_u32 z62_main(const struct z62_slave_api *api)
{
    if (!api || api->abi!=Z62_SLAVE_ABI || api->target!=Z62_SLAVE_TARGET || api->size<sizeof(*api)) return 1;
    if (result[0]) return 2;
    result[0]=api->target;
    result[1]=0x36454b4fu;
    z62_slave_peer_clean(result,sizeof(result));
    return 0;
}
