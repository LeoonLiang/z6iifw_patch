/* SPDX-License-Identifier: MIT */
#ifndef Z62_USER_CONFIG_H
#define Z62_USER_CONFIG_H
#include "z62.h"

#define Z62_USER_CONFIG_MAGIC 0x314d435au
#define Z62_USER_CONFIG_VERSION 2u
#define Z62_USER_CONFIG_SLOTS 512u
#define Z62_USER_CONFIG_V1_VERSION 1u
#define Z62_USER_CONFIG_V1_SLOTS 32u
#define Z62_USER_CONFIG_OK 0x043a0080u
#define Z62_USER_CONFIG_CALL(a,r,...) ((r (*)(__VA_ARGS__))(a))

void __aeabi_memcpy4(void *dst,const void *src,z62_u32 size)
{
    ((void *(*)(void *,const void *,z62_u32))0x1035d254u)(dst,src,size);
}

void __aeabi_memcpy8(void *dst,const void *src,z62_u32 size)
    __attribute__((alias("__aeabi_memcpy4")));

struct z62_user_config_record {
    z62_u32 magic;
    z62_u32 version;
    z62_u32 slots;
    z62_u32 checksum;
    z62_u32 keys[Z62_USER_CONFIG_SLOTS];
    z62_u32 values[Z62_USER_CONFIG_SLOTS];
};

struct z62_user_config_record_v1 {
    z62_u32 magic;
    z62_u32 version;
    z62_u32 slots;
    z62_u32 checksum;
    z62_u32 keys[Z62_USER_CONFIG_V1_SLOTS];
    z62_u32 values[Z62_USER_CONFIG_V1_SLOTS];
};

static struct z62_user_config_record z62_user_config_data;
static struct z62_user_config_record z62_user_config_pending;
static _Alignas(64) z62_u32 z62_user_config_raw[
    (sizeof(struct z62_user_config_record)+4u+3u)/4u];
static volatile z62_u32 z62_user_config_state; /* 0=unloaded, 1=loading, 2=ready */
static z62_u32 z62_user_config_status;
static z62_u32 z62_user_config_volume;

static inline z62_u32 z62_user_config_checksum_parts(const z62_u32 *header,
                                                     const z62_u32 *keys,
                                                     const z62_u32 *values,
                                                     z62_u32 slots)
{
    z62_u32 value=0x9e3779b9u;
    for(z62_u32 i=0;i<3u;++i) value=((value<<5)|(value>>27))^header[i];
    for(z62_u32 i=0;i<slots;++i) value=((value<<5)|(value>>27))^keys[i];
    for(z62_u32 i=0;i<slots;++i) value=((value<<5)|(value>>27))^values[i];
    return value;
}

static inline z62_u32 z62_user_config_checksum(const struct z62_user_config_record *record)
{
    return z62_user_config_checksum_parts(&record->magic,record->keys,record->values,
                                          Z62_USER_CONFIG_SLOTS);
}

static inline z62_u32 z62_user_config_checksum_v1(const struct z62_user_config_record_v1 *record)
{
    return z62_user_config_checksum_parts(&record->magic,record->keys,record->values,
                                          Z62_USER_CONFIG_V1_SLOTS);
}

static inline void z62_user_config_defaults(void)
{
    z62_user_config_data.magic=Z62_USER_CONFIG_MAGIC;
    z62_user_config_data.version=Z62_USER_CONFIG_VERSION;
    z62_user_config_data.slots=Z62_USER_CONFIG_SLOTS;
    z62_user_config_data.checksum=0;
    for(z62_u32 i=0;i<Z62_USER_CONFIG_SLOTS;++i) {
        z62_user_config_data.keys[i]=0;
        z62_user_config_data.values[i]=0;
    }
    z62_user_config_data.checksum=z62_user_config_checksum(&z62_user_config_data);
}

static inline z62_u32 z62_user_config_read_file(z62_u32 *file,z62_u32 size,z62_u32 *actual)
{
    for(z62_u32 i=0;i<(sizeof(z62_user_config_raw)/sizeof(z62_user_config_raw[0]));++i)
        z62_user_config_raw[i]=0;
    struct { z62_u32 kind; void *buffer; z62_u32 capacity; } request={
        1,z62_user_config_raw,size+1u
    };
    Z62_USER_CONFIG_CALL(0x1034bde9u,void,void *,z62_u32)(z62_user_config_raw,
                                                           sizeof(z62_user_config_raw));
    z62_u32 result=Z62_USER_CONFIG_CALL(0x104d6927u,z62_u32,z62_u32 *,void *,z62_u32,z62_u32 *)(
        file,&request,size+1u,actual);
    Z62_USER_CONFIG_CALL(0x1034bde9u,void,void *,z62_u32)(z62_user_config_raw,
                                                           sizeof(z62_user_config_raw));
    return result;
}

static inline void z62_user_config_read(void)
{
    z62_user_config_status=0;
    z62_user_config_defaults();
    z62_u32 file[10],actual=0,found=0;
    char path[16]={'B',':','\\','Z','6','2','M','O','D','.','C','F','G',0,0,0};
    for(z62_u32 volume=0;volume<2u;++volume) {
        path[0]=volume ? 'A' : 'B';
        for(z62_u32 i=0;i<10u;++i) ((volatile z62_u32 *)file)[i]=0;
        Z62_USER_CONFIG_CALL(0x104d67a5u,void,z62_u32 *,const char *)(file,path);
        if(Z62_USER_CONFIG_CALL(0x104d67a9u,z62_u32,z62_u32 *,z62_u32,z62_u32)(file,0,0)==Z62_USER_CONFIG_OK) {
            z62_user_config_volume=(z62_u32)path[0];
            found=1;
            break;
        }
    }
    if(!found) return;
    z62_u32 size=file[6],result=1;
    z62_u32 new_size=sizeof(struct z62_user_config_record);
    z62_u32 old_size=sizeof(struct z62_user_config_record_v1);
    if(file[7]==0 && (size==new_size || size==old_size))
        result=z62_user_config_read_file(file,size,&actual);
    z62_u32 closed=Z62_USER_CONFIG_CALL(0x104d6835u,z62_u32,z62_u32 *)(file);
    if(result!=Z62_USER_CONFIG_OK || closed!=Z62_USER_CONFIG_OK || actual!=size) {
        z62_user_config_defaults();
        z62_user_config_status=1;
        return;
    }
    if(size==new_size) {
        const struct z62_user_config_record *candidate=
            (const struct z62_user_config_record *)z62_user_config_raw;
        if(candidate->magic!=Z62_USER_CONFIG_MAGIC ||
           candidate->version!=Z62_USER_CONFIG_VERSION ||
           candidate->slots!=Z62_USER_CONFIG_SLOTS ||
           candidate->checksum!=z62_user_config_checksum(candidate)) {
            z62_user_config_defaults();
            z62_user_config_status=1;
            return;
        }
        __aeabi_memcpy4(&z62_user_config_data,candidate,sizeof(z62_user_config_data));
        return;
    }
    const struct z62_user_config_record_v1 *old=
        (const struct z62_user_config_record_v1 *)z62_user_config_raw;
    if(old->magic!=Z62_USER_CONFIG_MAGIC ||
       old->version!=Z62_USER_CONFIG_V1_VERSION ||
       old->slots!=Z62_USER_CONFIG_V1_SLOTS ||
       old->checksum!=z62_user_config_checksum_v1(old)) {
        z62_user_config_defaults();
        z62_user_config_status=1;
        return;
    }
    z62_u32 slot=0;
    for(z62_u32 i=0;i<Z62_USER_CONFIG_V1_SLOTS && slot<Z62_USER_CONFIG_SLOTS;++i) {
        if(!old->keys[i]) continue;
        z62_user_config_data.keys[slot]=old->keys[i];
        z62_user_config_data.values[slot]=old->values[i];
        ++slot;
    }
    z62_user_config_data.checksum=z62_user_config_checksum(&z62_user_config_data);
}

static inline void z62_user_config_load(void)
{
    for(;;) {
        z62_u32 state=__atomic_load_n(&z62_user_config_state,__ATOMIC_ACQUIRE);
        if(state==2u) return;
        if(state==0u) {
            z62_u32 expected=0u;
            if(__atomic_compare_exchange_n(&z62_user_config_state,&expected,1u,0,
                                           __ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE)) break;
            continue;
        }
        /* Another task is still reading the file; wait until its data is visible. */
        for(volatile z62_u32 spin=0;spin<256u;++spin) __asm__ volatile("dmb sy" ::: "memory");
    }
    z62_user_config_read();
    __atomic_store_n(&z62_user_config_state,2u,__ATOMIC_RELEASE);
}

static inline z62_u32 z62_user_config_get(z62_u32 key,z62_u32 fallback)
{
    if(!key) return fallback;
    z62_user_config_load();
    for(z62_u32 i=0;i<Z62_USER_CONFIG_SLOTS;++i)
        if(z62_user_config_data.keys[i]==key) return z62_user_config_data.values[i];
    return fallback;
}

static inline z62_u32 z62_user_config_set_many(const z62_u32 *keys,const z62_u32 *values,z62_u32 count)
{
    if(!keys || !values || !count || count>Z62_USER_CONFIG_SLOTS) return 1;
    z62_user_config_load();
    struct z62_user_config_record *updated=&z62_user_config_pending;
    __aeabi_memcpy4(updated,&z62_user_config_data,sizeof(*updated));
    for(z62_u32 item=0;item<count;++item) {
        if(!keys[item]) return 1;
        z62_u32 slot=Z62_USER_CONFIG_SLOTS;
        for(z62_u32 i=0;i<Z62_USER_CONFIG_SLOTS;++i) {
            if(updated->keys[i]==keys[item]) { slot=i; break; }
            if(!updated->keys[i] && slot==Z62_USER_CONFIG_SLOTS) slot=i;
        }
        if(slot==Z62_USER_CONFIG_SLOTS) return 2;
        updated->keys[slot]=keys[item];
        updated->values[slot]=values[item];
    }
    updated->checksum=z62_user_config_checksum(updated);
    char path[16]={'B',':','\\','Z','6','2','M','O','D','.','C','F','G',0,0,0};
    z62_u32 preferred=z62_user_config_volume;
    int opened=-1;
    if(preferred) {
        path[0]=(char)preferred;
        opened=Z62_USER_CONFIG_CALL(0x105c1897u,int,const char *,z62_u32)(path,0);
    }
    if(opened<0) {
        for(z62_u32 volume=0;volume<2u;++volume) {
            char letter=volume ? 'A' : 'B';
            if(preferred && letter==(char)preferred) continue;
            path[0]=letter;
            opened=Z62_USER_CONFIG_CALL(0x105c1897u,int,const char *,z62_u32)(path,0);
            if(opened>=0) {
                z62_user_config_volume=(z62_u32)letter;
                break;
            }
        }
    }
    if(opened<0) return (z62_u32)opened;
    struct { z62_u32 kind; void *buffer; z62_u32 capacity; } request={
        1,updated,sizeof(*updated)
    };
    Z62_USER_CONFIG_CALL(0x1034bdadu,void,void *,z62_u32)(updated,sizeof(*updated));
    z62_u32 actual=0;
    z62_u32 result=Z62_USER_CONFIG_CALL(0x105c17e5u,z62_u32,int,void *,z62_u32,z62_u32 *)(
        opened,&request,sizeof(*updated),&actual);
    z62_u32 closed=Z62_USER_CONFIG_CALL(0x105c1749u,z62_u32,int)(opened);
    if(result) return result;
    if(closed) return closed;
    if(actual!=sizeof(*updated)) return 3;
    __aeabi_memcpy4(&z62_user_config_data,updated,sizeof(z62_user_config_data));
    Z62_USER_CONFIG_CALL(0x1034bdadu,void,void *,z62_u32)(&z62_user_config_data,
                                                            sizeof(z62_user_config_data));
    z62_user_config_status=0;
    return Z62_USER_CONFIG_OK;
}

static inline z62_u32 z62_user_config_set(z62_u32 key,z62_u32 value)
{
    return z62_user_config_set_many(&key,&value,1);
}

static inline z62_u32 z62_user_config_last_status(void)
{
    return z62_user_config_status;
}

#endif
