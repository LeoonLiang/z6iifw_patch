/* SPDX-License-Identifier: MIT */
#include "z62.h"
#include "pixel_shift_nef.h"

#define PXT_CALL(address, result, ...) ((result (*)(__VA_ARGS__))(address))
#define PXT_MAGIC 0x31545850u
#define PXT_VERSION 1u
#define PXT_CARDS 2u
#define PXT_ENTRIES 4u

struct pxt_entry {
    z62_u32 id;
    z62_u32 path_ok;
    char path[64];
    z62_u32 open_ok;
    z62_u32 file_size;
    z62_u32 file_word7;
    z62_u32 patch;
    z62_u32 where;
    z62_u32 bytes;
    z62_u32 packed;
    z62_u32 expand_ok;
};

struct pxt_report {
    z62_u32 magic, version, bytes;
    z62_u32 folder_status[PXT_CARDS];
    z62_u32 folder_value[PXT_CARDS];
    z62_u32 newest[PXT_CARDS];
    z62_u32 count[PXT_CARDS];
    struct pxt_entry entries[PXT_CARDS][PXT_ENTRIES];
};

_Static_assert(sizeof(struct pxt_report) == 44u + PXT_CARDS * PXT_ENTRIES * 104u,
               "tag probe report layout");
static z62_u32 pxt_task[8];
static _Alignas(4) unsigned char pxt_descriptor[28];
static struct pxt_report pxt_report;

static void pxt_sleep(z62_u32 ms)
{
    PXT_CALL(0x103dec95u, void, z62_u32)(ms);
}

static void pxt_zero(void *destination, z62_u32 bytes)
{
    volatile unsigned char *out = (volatile unsigned char *)destination;
    for (z62_u32 i = 0; i < bytes; ++i) out[i] = 0;
}

static z62_u32 pxt_exists(const char *path)
{
    z62_u32 info[10];
    for (z62_u32 i = 0; i < 10; ++i) info[i] = 0;
    PXT_CALL(0x104d67a5u, void, z62_u32 *, const char *)(info, path);
    z62_u32 result = PXT_CALL(0x104d67a9u, z62_u32, z62_u32 *, z62_u32, z62_u32)(info, 0, 0);
    if (result != 0x043a0080u) return 0;
    PXT_CALL(0x104d6835u, z62_u32, z62_u32 *)(info);
    return 1;
}

static int pxt_open_unique(char *path, z62_u32 *volume_out, z62_u32 *index_out)
{
    for (z62_u32 index = 0; index < 1000u; ++index) {
        path[6] = (char)('0' + index / 100u);
        path[7] = (char)('0' + index / 10u % 10u);
        path[8] = (char)('0' + index % 10u);
        for (z62_u32 volume = 0; volume < 2u; ++volume) {
            path[0] = (char)(volume ? 'A' : 'B');
            if (pxt_exists(path)) continue;
            int file = PXT_CALL(0x105c1897u, int, const char *, z62_u32)(path, 0);
            if (file >= 0) {
                *volume_out = (z62_u32)path[0];
                *index_out = index;
                return file;
            }
        }
    }
    return -1;
}

static z62_u32 pxt_write_file(int file, const void *buffer, z62_u32 size)
{
    z62_u32 offset = 0;
    while (offset < size) {
        z62_u32 count = size - offset;
        if (count > 65536u) count = 65536u;
        z62_u32 actual = 0;
        struct { z62_u32 kind; const void *buffer; z62_u32 capacity; } request = {
            1, (const unsigned char *)buffer + offset, count
        };
        PXT_CALL(0x1034bdadu, void, void *, z62_u32)(
            (void *)((const unsigned char *)buffer + offset), count);
        z62_u32 result = PXT_CALL(0x105c17e5u, z62_u32, int, void *, z62_u32, z62_u32 *)(
            file, &request, count, &actual);
        if (result || actual != count) return result ? result : 1u;
        offset += actual;
    }
    return 0;
}

static void pxt_probe_card(z62_u32 card)
{
    unsigned short folder = 1000u;
    z62_u32 status = PXT_CALL(0x1050a9bbu, z62_u32, z62_u32, unsigned short *, z62_u32)(card, &folder, 1);
    pxt_report.folder_status[card] = status;
    pxt_report.folder_value[card] = folder;
    struct pxn_cursor cursor = {card, 1000u, 0};
    pxt_report.newest[card] = pxn_card_newest(card);
    cursor = (struct pxn_cursor){card, 1000u, 0};
    unsigned count = 0;
    for (unsigned i = 0; i < PXT_ENTRIES; ++i) {
        z62_u32 id = pxn_card_previous(&cursor);
        if (!id) break;
        struct pxt_entry *entry = &pxt_report.entries[card][count];
        entry->id = id;
        entry->path_ok = (z62_u32)pxn_nef_path(id, entry->path);
        if (entry->path_ok) {
            z62_u32 file[10];
            entry->open_ok = (z62_u32)pxn_open(file, entry->path);
            if (entry->open_ok) {
                entry->file_size = file[6];
                entry->file_word7 = file[7];
                z62_u32 where = 0, bytes = 0, root = 0;
                int packed = 0;
                entry->patch = pxn_find_note(pxn_scan, file, &where, &bytes, &root, &packed);
                entry->where = where;
                entry->bytes = bytes;
                entry->packed = (z62_u32)packed;
                if (entry->patch && bytes + PXN_EXTRA <= sizeof(pxn_note) &&
                    pxn_read(file, where, pxn_note, bytes))
                    entry->expand_ok = (z62_u32)pxn_expand_note(
                        pxn_note, bytes, 0u, 1u, 4u, packed);
                pxn_close(file);
            }
        }
        ++count;
    }
    pxt_report.count[card] = count;
}

static void pxt_worker(void *ignored)
{
    (void)ignored;
    pxt_zero(&pxt_report, sizeof(pxt_report));
    pxt_report.magic = PXT_MAGIC;
    pxt_report.version = PXT_VERSION;
    pxt_report.bytes = sizeof(pxt_report);
    pxt_sleep(1500);
    pxt_probe_card(1u);
    pxt_probe_card(0u);
    char path[16] = {'B', ':', '\\', 'P', 'X', 'T', '0', '0', '0', '.', 'B', 'I', 'N', 0, 0, 0};
    z62_u32 volume = 0, index = 0;
    int file = pxt_open_unique(path, &volume, &index);
    if (file >= 0) {
        pxt_write_file(file, &pxt_report, sizeof(pxt_report));
        PXT_CALL(0x105c1749u, z62_u32, int)(file);
    }
    for (;;) pxt_sleep(1000);
}

static z62_u32 pxt_install(void)
{
    const unsigned char *original = (const unsigned char *)PXT_CALL(
        0x103d655bu, z62_u32, z62_u32)(0x10005u);
    if (!original) return 4u;
    for (z62_u32 i = 0; i < sizeof(pxt_descriptor); ++i) pxt_descriptor[i] = original[i];
    pxt_descriptor[0] = 1;
    *(z62_u32 *)(pxt_descriptor + 8) = 8192;
    *(unsigned short *)(pxt_descriptor + 26) = 0;
    if (PXT_CALL(0x103debc7u, int, void *, void (*)(void *), void *)(pxt_task, pxt_worker, pxt_descriptor)) return 1u;
    if ((int)pxt_task[0] <= 0) return 2u;
    if (PXT_CALL(0x1035c987u, int, void *)(pxt_task)) return 3u;
    return 0u;
}

z62_u32 z62_main(const struct z62_api *api)
{
    if (!api || api->abi != Z62_ABI || api->size < sizeof(*api) || api->target != Z62_TARGET) return 1u;
    return pxt_install();
}
