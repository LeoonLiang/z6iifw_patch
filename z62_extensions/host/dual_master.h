/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 JKWTCN (z7ii-extensions)
 */
#include "dual_host.h"

static const struct z62_slave_state *const slave_state =
    (const void *)(Z62_PEER_BASE + (Z62_SLAVE_STATE - 0xc0000000u));

static u8 *slave_destination(u32 request, u32 size)
{
    for (u32 attempt=0; attempt<200; ++attempt) {
        z62_invalidate_from_poc(slave_state,sizeof(*slave_state));
        if (slave_state->request==request) {
            int status=slave_state->status;
            if (status==Z62_SLAVE_RECEIVING) {
                __asm__ volatile("dmb sy" ::: "memory");
                u32 address=slave_state->image;
                if ((address&63) || address<0xc0000000u || address>0xd0000000u-size) return 0;
                return (u8 *)(Z62_PEER_BASE+(address-0xc0000000u));
            }
            if (status>0) return 0;
        }
        delay(10);
    }
    return 0;
}

static int slave_read(u32 *file, u8 *buffer, u32 count, u32 final)
{
    u32 actual=0, capacity=count+final;
    struct { u32 kind; u8 *buffer; u32 capacity; } request={1,buffer,capacity};
    invalidate(buffer,576);
    u32 rc=FN(0x104d6927,u32,u32 *,void *,u32,u32 *)(file,&request,capacity,&actual);
    invalidate(buffer,576);
    return rc==FS_OK && actual==count;
}

static void start_slave_module(u32 slot)
{
    z62_invalidate_from_poc(slave_state,sizeof(*slave_state));
    if (slave_state->request!=Z62_SLAVE_AVAILABLE) return;
    u32 file[10];
    for (u32 i=0;i<10;++i) ((volatile u32 *)file)[i]=0;
    FN(0x104d67a5,void,u32 *,const char *)(file,slot ? "B:\\Z62SLV.BIN" : "A:\\Z62SLV.BIN");
    if (FN(0x104d67a9,u32,u32 *,u32,u32)(file,0,0)!=FS_OK) return;
    _Alignas(64) u8 buffer[576];
    void *allocation=0;
    struct z62_slave_transfer *transfer=0;
    int sent=0;
    u32 size=file[6], offset=0;
    if (!file[7] && size>=128 && size<=Z62_HOST_MAX_FILE &&
        slave_read(file,buffer,HEADER,0) && *(u32 *)buffer==0x5332365au) {
        allocation=allocate(sizeof(*transfer)+63);
        u32 address=((u32)allocation+63)&~63u;
        if (address>=0xc0000000u && address<=0xd0000000u-sizeof(*transfer)) {
            transfer=(void *)address;
            transfer->result=Z62_TRANSFER_PENDING;
            transfer->file_size=size;
            transfer->slot=slot;
            copy(transfer->header,buffer,HEADER);
            z62_clean_to_poc(transfer,sizeof(*transfer));
            u32 request=Z62_PEER_BASE+(address-0xc0000000u);
            sent=FN(0x1038aa6f,int,u32,u32,u32,const u32 *)(8,Z62_SLAVE_REQUEST,4,&request);
            u8 *dest=sent ? slave_destination(request,size) : 0;
            if (dest) {
                copy(dest,transfer->header,HEADER);
                offset=HEADER;
                while (offset<size) {
                    u32 count=size-offset;
                    if (count>512) count=512;
                    if (!slave_read(file,buffer,count,offset+count==size)) break;
                    copy(dest+offset,buffer,count);
                    offset+=count;
                }
                z62_clean_to_poc(dest,offset);
            }
        }
    }
    u32 closed=FN(0x104d6835,u32,u32 *)(file);
    if (sent) {
        transfer->result=offset==size && closed==FS_OK ? Z62_TRANSFER_DONE : Z62_TRANSFER_ABORTED;
        z62_clean_to_poc(transfer,32);
    } else if (allocation) release(allocation);
}
