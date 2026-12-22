/* SPDX-License-Identifier: MIT */
#ifndef Z62_PIXEL_SHIFT_NEF_H
#define Z62_PIXEL_SHIFT_NEF_H
#include "z62.h"

#define PXN_CALL(address, result, ...) ((result (*)(__VA_ARGS__))(address))
#define PXN_OK 0x043a0080u
#define PXN_FIND_STATUS 0x042b0080u
#define PXN_ENTRY 12u
#define PXN_SCAN_BYTES 2048u
#define PXN_NOTE_LIMIT (512u * 1024u)
#define PXN_GROWTH 36u
#define PXN_EXTRA 104u
#define PXN_RAW_WIDTH 6064u
#define PXN_RAW_HEIGHT 4040u
#define PXN_ROW_BYTES ((PXN_RAW_WIDTH * 14u / 8u + 15u) & ~15u)
#define PXN_PACKED_BYTES (PXN_ROW_BYTES * PXN_RAW_HEIGHT)
#define PXN_NOTE_BUFFER (PXN_NOTE_LIMIT + 64u)
#define PXN_MAX_SHOTS 16u

static _Alignas(64) unsigned char pxn_scan[PXN_SCAN_BYTES];

struct pxn_request {
    z62_u32 kind;
    void *buffer;
    z62_u32 capacity;
};

struct pxn_cursor {
    z62_u32 card;
    unsigned short folder;
    z62_u32 id;
};

static unsigned pxn_u16(const unsigned char *p)
{
    return p[0] | (unsigned)p[1] << 8;
}

static z62_u32 pxn_u32(const unsigned char *p)
{
    return pxn_u16(p) | (z62_u32)pxn_u16(p + 2) << 16;
}

static void pxn_put(unsigned char *p, z62_u32 value, unsigned size)
{
    for (unsigned i = 0; i < size; ++i) p[i] = (unsigned char)(value >> (8 * i));
}

static int pxn_equal(const unsigned char *a, const unsigned char *b, unsigned size)
{
    for (unsigned i = 0; i < size; ++i)
        if (a[i] != b[i]) return 0;
    return 1;
}

static unsigned char *pxn_entry(unsigned char *ifd, unsigned tag)
{
    unsigned count = pxn_u16(ifd);
    for (unsigned i = 0; i < count; ++i) {
        unsigned char *entry = ifd + 2 + i * PXN_ENTRY;
        if (pxn_u16(entry) == tag) return entry;
    }
    return 0;
}

static int pxn_match(const unsigned char *entry, unsigned kind, z62_u32 count)
{
    return entry && pxn_u16(entry + 2) == kind && pxn_u32(entry + 4) == count;
}

static int pxn_open(z62_u32 *file, const char *path)
{
    for (unsigned i = 0; i < 10; ++i) file[i] = 0;
    PXN_CALL(0x104d67a5u, void, z62_u32 *, const char *)(file, path);
    return PXN_CALL(0x104d67a9u, z62_u32, z62_u32 *, z62_u32, z62_u32)(file, 2, 0x20u) == PXN_OK;
}

static int pxn_close(z62_u32 *file)
{
    return PXN_CALL(0x104d6835u, z62_u32, z62_u32 *)(file) == PXN_OK;
}

static int pxn_seek(z62_u32 *file, z62_u32 offset)
{
    z62_u32 position = ~0u;
    return PXN_CALL(0x104d6935u, int, z62_u32 *, z62_u32, z62_u32, z62_u32 *)(
        file, offset, 0, &position) && position == offset;
}

static int pxn_io(z62_u32 *file, int write, void *data, z62_u32 bytes)
{
    z62_u32 actual = 0;
    struct pxn_request request = {1, data, (bytes + 7u) & ~7u};
    z62_u32 result;
    if (write) {
        PXN_CALL(0x1034bdadu, void, void *, z62_u32)(data, (bytes + 63u) & ~63u);
        result = PXN_CALL(0x104d68e7u, z62_u32, z62_u32 *, void *, z62_u32, z62_u32 *)(
            file, &request, bytes, &actual);
    } else {
        PXN_CALL(0x1034bde9u, void, void *, z62_u32)(data, (bytes + 63u) & ~63u);
        result = PXN_CALL(0x104d6927u, z62_u32, z62_u32 *, void *, z62_u32, z62_u32 *)(
            file, &request, bytes, &actual);
        PXN_CALL(0x1034bde9u, void, void *, z62_u32)(data, (bytes + 63u) & ~63u);
    }
    return result == PXN_OK && actual == bytes;
}

static int pxn_read(z62_u32 *file, z62_u32 offset, void *data, z62_u32 bytes)
{
    unsigned char *out = (unsigned char *)data;
    while (bytes) {
        z62_u32 chunk = bytes > 0x8000u ? 0x8000u : bytes;
        if (!pxn_seek(file, offset) || !pxn_io(file, 0, out, chunk)) return 0;
        out += chunk;
        offset += chunk;
        bytes -= chunk;
    }
    return 1;
}

static int pxn_write(z62_u32 *file, z62_u32 offset, const void *data, z62_u32 bytes)
{
    const unsigned char *in = (const unsigned char *)data;
    while (bytes) {
        z62_u32 chunk = bytes > 0x8000u ? 0x8000u : bytes;
        if (!pxn_seek(file, offset) || !pxn_io(file, 1, (void *)in, chunk)) return 0;
        in += chunk;
        offset += chunk;
        bytes -= chunk;
    }
    return 1;
}

static int pxn_directory(unsigned char *scan, z62_u32 *file, z62_u32 offset)
{
    if (offset < 8 || offset > file[6] || file[6] - offset < 6) return 0;
    z62_u32 bytes = file[6] - offset;
    if (bytes > PXN_SCAN_BYTES) bytes = PXN_SCAN_BYTES;
    return pxn_read(file, offset, scan, bytes) && pxn_u16(scan) <= (bytes - 6) / PXN_ENTRY;
}

static z62_u32 pxn_tag_value(unsigned char *scan, unsigned tag, unsigned kind)
{
    unsigned char *entry = pxn_entry(scan, tag);
    return pxn_match(entry, kind, 1) ? pxn_u32(entry + 8) : 0;
}

static z62_u32 pxn_find_note(unsigned char *scan, z62_u32 *file, z62_u32 *where, z62_u32 *bytes,
                             z62_u32 *root_ifd, int *packed_raw)
{
    if (file[7] || file[6] < PXN_SCAN_BYTES || file[6] > 0x7ff00000u ||
        !pxn_read(file, 0, scan, 8) || pxn_u32(scan) != 0x002a4949u) return 0;
    z62_u32 root = pxn_u32(scan + 4);
    if (root < 8 || !pxn_directory(scan, file, root)) return 0;
    *root_ifd = root;
    unsigned char *model = pxn_entry(scan, 0x110);
    unsigned char *sub = pxn_entry(scan, 0x14a);
    z62_u32 exif = pxn_tag_value(scan, 0x8769, 4);
    if (!pxn_match(model, 2, 12) || !sub || pxn_u16(sub + 2) != 4 || pxn_u32(sub + 4) < 2 || !exif)
        return 0;
    z62_u32 model_offset = pxn_u32(model + 8), sub_offset = pxn_u32(sub + 8);
    if (model_offset > file[6] - 12 || sub_offset > file[6] - 8 ||
        !pxn_read(file, model_offset, scan, 12) ||
        !pxn_equal(scan, (const unsigned char *)"NIKON Z 6_2", 12) ||
        !pxn_read(file, sub_offset, scan, 8)) return 0;
    z62_u32 raw = pxn_u32(scan + 4);
    if (!raw || !pxn_directory(scan, file, raw) || !pxn_match(pxn_entry(scan, 0xfe), 4, 1) ||
        pxn_tag_value(scan, 0xfe, 4) ||
        pxn_tag_value(scan, 0x100, 4) != PXN_RAW_WIDTH ||
        pxn_tag_value(scan, 0x101, 4) != PXN_RAW_HEIGHT ||
        (pxn_tag_value(scan, 0x102, 3) != 14 && pxn_tag_value(scan, 0x102, 3) != 12) ||
        pxn_tag_value(scan, 0x103, 3) != 34713) return 0;
    z62_u32 strip = pxn_tag_value(scan, 0x111, 4);
    z62_u32 strip_bytes = pxn_tag_value(scan, 0x117, 4);
    if (pxn_tag_value(scan, 0x106, 3) != 32803 ||
        pxn_tag_value(scan, 0x115, 3) != 1 ||
        pxn_tag_value(scan, 0x116, 4) != PXN_RAW_HEIGHT ||
        !strip_bytes || strip < 8 || strip > file[6] || strip_bytes > file[6] - strip) return 0;
    *packed_raw = strip_bytes == PXN_PACKED_BYTES;
    if (!pxn_directory(scan, file, exif)) return 0;
    unsigned char *desc = pxn_entry(scan, 0x927c);
    if (!desc || pxn_u16(desc + 2) != 7 || pxn_u32(desc + 4) < 3) return 0;
    *bytes = pxn_u32(desc + 4);
    *where = pxn_u32(desc + 8);
    if (*bytes < 24 || *bytes > PXN_NOTE_LIMIT || *where < 8 || *where > file[6] ||
        *bytes > file[6] - *where) return 0;
    z62_u32 exif_end = exif + 6 + PXN_ENTRY * pxn_u16(scan);
    if (*where < exif_end && exif < *where + *bytes) return 0;
    return exif + (z62_u32)(desc - scan) + 4;
}

static int pxn_relocate_valid(unsigned char *ifd, z62_u32 first, z62_u32 size, unsigned pointer_tag)
{
    static const unsigned char widths[] = {0, 1, 1, 2, 4, 8, 1, 1, 2, 4, 8, 4, 8};
    unsigned count = pxn_u16(ifd), last = 0;
    for (unsigned i = 0; i < count; ++i) {
        unsigned char *entry = ifd + 2 + i * PXN_ENTRY;
        unsigned tag = pxn_u16(entry), kind = pxn_u16(entry + 2);
        z62_u32 n = pxn_u32(entry + 4), value = pxn_u32(entry + 8);
        if (tag <= last || !kind || kind >= sizeof(widths) || n > size) return 0;
        last = tag;
        z62_u32 bytes = n * widths[kind];
        if (bytes > 4 || tag == pointer_tag) {
            if (value < first - 10 || value > size - 10 || bytes > size - 10 - value) return 0;
            pxn_put(entry + 8, value + PXN_GROWTH, 4);
        }
    }
    return 1;
}

static void pxn_insert(unsigned char *ifd, unsigned tag, z62_u32 size, z62_u32 offset)
{
    unsigned count = pxn_u16(ifd), i = count;
    unsigned char *e = ifd + 2 + PXN_ENTRY * count;
    while (i && pxn_u16(e - PXN_ENTRY) > tag) {
        for (unsigned j = 0; j < PXN_ENTRY; ++j) e[j] = e[(int)j - (int)PXN_ENTRY];
        e -= PXN_ENTRY;
        --i;
    }
    pxn_put(e, tag, 2);
    pxn_put(e + 2, 7, 2);
    pxn_put(e + 4, size, 4);
    pxn_put(e + 8, offset, 4);
    pxn_put(ifd, count + 1, 2);
}

static int pxn_expand_note(unsigned char *note, z62_u32 size, z62_u32 group, unsigned frame,
                           unsigned shots, int packed_raw)
{
    static const unsigned char header[] = {'N','i','k','o','n',0,2,0x11,0,0,'I','I',42,0,8,0,0,0};
    static const unsigned char version[] = {'0','1','0','0'};
    if (size < 24 || !pxn_equal(note, header, sizeof(header))) return 0;
    unsigned char *ifd = note + 18;
    z62_u32 end = 24 + pxn_u16(ifd) * PXN_ENTRY;
    if (end > size || pxn_u32(note + end - 4) || pxn_entry(ifd, 0x51) ||
        pxn_entry(ifd, 0x56) || pxn_entry(ifd, 0x5e)) return 0;
    unsigned char *position = pxn_entry(ifd, 0x54);
    unsigned char *preview = pxn_entry(ifd, 0x11);
    unsigned char *compression = pxn_entry(ifd, 0x93);
    if (!pxn_match(position, 7, 20) || !pxn_match(preview, 4, 1) ||
        !pxn_match(compression, 3, 1)) return 0;
    unsigned format = pxn_u16(compression + 8);
    if ((format != 10u && format != 3u) || (format == 10u && !packed_raw)) return 0;
    z62_u32 pos = pxn_u32(position + 8), prev = pxn_u32(preview + 8);
    if (pos < end - 10 || pos > size - 30 || prev < end - 10 || prev > size - 16) return 0;
    if (!pxn_equal(note + pos + 10, version, 4) || !pxn_u32(note + pos + 18) ||
        !pxn_u32(note + pos + 26)) return 0;
    unsigned char *preview_ifd = note + prev + 10;
    z62_u32 preview_bytes = 6 + pxn_u16(preview_ifd) * PXN_ENTRY;
    if (preview_bytes > size - 10 - prev ||
        pxn_u32(preview_ifd + preview_bytes - 4) ||
        !pxn_relocate_valid(preview_ifd, end, size, 0x201) ||
        !pxn_relocate_valid(ifd, end, size, 0x11)) return 0;
    for (z62_u32 i = size; i > end; --i) note[i + PXN_GROWTH - 1] = note[i - 1];
    for (z62_u32 i = 0; i < PXN_GROWTH; ++i) note[end + i] = 0;
    z62_u32 data = size + PXN_GROWTH;
    pxn_insert(ifd, 0x51, 24, data - 10);
    pxn_insert(ifd, 0x56, 16, data + 24 - 10);
    pxn_insert(ifd, 0x5e, 28, data + 40 - 10);
    pxn_put(note + end + PXN_GROWTH - 4, 0, 4);
    for (unsigned i = 0; i < 68; ++i) note[data + i] = 0;
    pxn_put(note + data, 0x32303130u, 4);
    pxn_put(note + data + 10, format, 2);
    pxn_put(note + data + 24, 0x30303130u, 4);
    pxn_put(note + data + 28, group, 4);
    pxn_put(note + data + 32, frame, 4);
    pxn_put(note + data + 36, 1, 4);
    pxn_put(note + data + 40, 0x30303130u, 4);
    note[data + 44] = (unsigned char)(shots == 4 ? 1 : shots == 8 ? 2 : shots == 16 ? 3 : 4);
    note[data + 45] = (unsigned char)(shots == 8 && frame > 4 ? frame + 12 : frame);
    return 1;
}

static int pxn_nef_path(z62_u32 id, char path[96])
{
    void *image = PXN_CALL(0x10641e5fu, void *, z62_u32)(id);
    if (!image) return 0;
    const char *source = PXN_CALL(0x1056ac75u, const char *, void *)(image);
    unsigned i = 0;
    if (source) for (; i < 95 && source[i]; ++i) path[i] = source[i];
    path[i] = 0;
    PXN_CALL(0x1056a59fu, void, void *)(image);
    return i >= 16 && i < 95 && (path[0] == 'A' || path[0] == 'B') && path[1] == ':' &&
        pxn_equal((const unsigned char *)path + 2, (const unsigned char *)"\\DCIM\\", 6) &&
        pxn_equal((const unsigned char *)path + i - 4, (const unsigned char *)".NEF", 4);
}

static void pxn_sleep(z62_u32 ms)
{
    PXN_CALL(0x103dec95u, void, z62_u32)(ms);
}

static int pxn_tag_nef(z62_u32 id, z62_u32 group, unsigned frame, unsigned shots,
                       unsigned char *note, z62_u32 capacity)
{
    char path[96];
    for (unsigned i = 0; !pxn_nef_path(id, path); ++i) {
        if (i == 15) return 0;
        pxn_sleep(40);
    }
    z62_u32 file[10];
    if (!pxn_open(file, path)) return 0;
    z62_u32 where = 0, bytes = 0, root = 0;
    int packed_raw = 0;
    z62_u32 patch = pxn_find_note(pxn_scan, file, &where, &bytes, &root, &packed_raw);
    if (!patch || bytes + PXN_EXTRA > capacity) {
        pxn_close(file);
        return 0;
    }
    if (!pxn_read(file, where, note, bytes) ||
        !pxn_expand_note(note, bytes, group, frame, shots, packed_raw)) {
        pxn_close(file);
        return 0;
    }
    z62_u32 total = bytes + PXN_EXTRA, end = file[6];
    z62_u32 offset = (end + 1u) & ~1u, result = 0;
    if (offset > end) {
        unsigned char zero = 0;
        if (!pxn_write(file, end, &zero, 1)) goto finish;
    }
    if (!pxn_write(file, offset, note, total)) goto finish;
    if (!pxn_close(file)) {
        pxn_open(file, path);
        goto finish;
    }
    if (!pxn_open(file, path)) return 0;
    if (file[7] || file[6] != offset + total) goto finish;
    unsigned char ref[8];
    if (!pxn_read(file, patch, ref, 8) || pxn_u32(ref) != bytes || pxn_u32(ref + 4) != where)
        goto finish;
    pxn_put(ref, total, 4);
    pxn_put(ref + 4, offset, 4);
    if (!pxn_write(file, patch, ref, 8) || !pxn_read(file, patch, ref, 8) ||
        pxn_u32(ref) != total || pxn_u32(ref + 4) != offset) goto finish;
    result = 1;
finish:
    if (!pxn_close(file) && result) result = 0;
    return (int)result;
}

static int pxn_previous_folder(z62_u32 card, unsigned short *folder)
{
    unsigned short previous = *folder;
    z62_u32 status = PXN_CALL(0x1050a9bbu, z62_u32, z62_u32, unsigned short *, z62_u32)(
        card, folder, 1);
    return status == PXN_OK && *folder >= 100 && *folder < previous;
}

static z62_u32 pxn_find_media(z62_u32 card, unsigned short folder, z62_u32 old, z62_u32 direction)
{
    struct {
        unsigned char slot, pad;
        unsigned short folder;
        z62_u32 reserved[2], formats;
        unsigned char sort, groups, extra, padding;
    } query = {(unsigned char)card, 0, folder, {0, 0}, 0x67u, 7, 1, 0, 0};
    z62_u32 id = old;
    z62_u32 status = PXN_CALL(0x106d6595u, z62_u32, const void *, const void *, z62_u32, z62_u32 *)(
        &query, 0, direction, &id);
    if (status != PXN_FIND_STATUS || (id >> 29) != card || ((id >> 19) & 0x3ffu) != folder ||
        (old && (direction ? id >= old : id <= old))) return 0;
    return id;
}

static z62_u32 pxn_card_previous(struct pxn_cursor *cursor)
{
    while (cursor->folder) {
        if (cursor->folder != 1000u) {
            cursor->id = pxn_find_media(cursor->card, cursor->folder, cursor->id, 1);
            if (cursor->id) return cursor->id;
        }
        if (!pxn_previous_folder(cursor->card, &cursor->folder)) {
            cursor->folder = 0;
            break;
        }
        cursor->id = 0;
    }
    return 0;
}

static z62_u32 pxn_next_nef(struct pxn_cursor *cursor)
{
    char path[96];
    for (unsigned i = 0; i < 256u; ++i) {
        z62_u32 id = pxn_card_previous(cursor);
        if (!id) return 0;
        if (pxn_nef_path(id, path)) return id;
    }
    return 0;
}

static z62_u32 pxn_card_newest(z62_u32 card)
{
    struct pxn_cursor cursor = {card, 1000u, 0};
    return pxn_next_nef(&cursor);
}

static int pxn_collect_new(z62_u32 card, z62_u32 baseline, z62_u32 *ids, unsigned shots)
{
    struct pxn_cursor cursor = {card, 1000u, 0};
    unsigned count = 0;
    int reached = 0;
    for (unsigned i = 0; i < 64u; ++i) {
        z62_u32 id = pxn_next_nef(&cursor);
        if (!id) break;
        if (baseline && id == baseline) {
            reached = 1;
            break;
        }
        if (count >= shots) return 0;
        ids[count++] = id;
    }
    if (count != shots) return 0;
    if (baseline && !reached) return 0;
    return 1;
}

static unsigned pxn_grid_index(unsigned index)
{
    /* Balanced 16-shot order: each output subpixel phase group (g>>2) has the
     * same sum of capture indices, so linear sequence drift cancels between
     * the four 2x2 merge phases. The newest frame stays frame 7 (grid 6). */
    static const unsigned char balanced_order[PXN_MAX_SHOTS] = {
        0, 12, 8, 4, 7, 11, 15, 3, 5, 9, 1, 13, 14, 2, 10, 6
    };
    return balanced_order[index];
}

static __attribute__((unused)) int pxn_tag_series(z62_u32 base_b, z62_u32 base_a, unsigned shots)
{
    if (shots != 4u && shots != PXN_MAX_SHOTS) return 0;
    z62_u32 ids[PXN_MAX_SHOTS];
    if (pxn_collect_new(1u, base_b, ids, shots)) {
    } else if (pxn_collect_new(0u, base_a, ids, shots)) {
    } else return 0;
    for (unsigned i = 0; i < shots / 2u; ++i) {
        z62_u32 temp = ids[i];
        ids[i] = ids[shots - 1u - i];
        ids[shots - 1u - i] = temp;
    }
    z62_u32 group = (ids[0] & 0x3fffffe0u) | 2u;
    void *allocation=PXN_CALL(0x1034c1f1u,void *,z62_u32,z62_u32)(PXN_NOTE_BUFFER+64u,0u);
    if (!allocation) return 0;
    unsigned char *note=(unsigned char *)(((z62_u32)allocation+63u)&~63u);
    int ok=1;
    for (unsigned i = 0; i < shots; ++i) {
        unsigned frame = shots == PXN_MAX_SHOTS ? pxn_grid_index(i) + 1u : i + 1u;
        if (!pxn_tag_nef(ids[i], group, frame, shots, note, PXN_NOTE_BUFFER)) { ok=0; break; }
    }
    PXN_CALL(0x1034c23fu,void,void *)(allocation);
    return ok;
}

#endif
