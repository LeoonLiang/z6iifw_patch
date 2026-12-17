/* SPDX-License-Identifier: MIT */
#include "z62.h"

#define PSP_CALL(address, result, ...) ((result (*)(__VA_ARGS__))(address))
#define PSP_WORD(address) (*(volatile z62_u32 *)(address))
#define PSP_HALF(address) (*(volatile unsigned short *)(address))
#define PSP_BYTE(address) (*(volatile unsigned char *)(address))

#define PSP_MAGIC 0x31505350u
#define PSP_VERSION 1u
#define PSP_SAMPLES 10u
#define PSP_INTERVAL_MS 1000u
#define PSP_PROPERTIES 13u
#ifndef Z62_PIXEL_SHIFT_PROBE_SAFE
#define Z62_PIXEL_SHIFT_PROBE_SAFE 0
#endif
#define PSP_TICK_ADDRESS 0x04266008u
#ifndef Z62_PIXEL_SHIFT_PROBE_MOVE
#define Z62_PIXEL_SHIFT_PROBE_MOVE 0
#endif
#ifndef Z62_PIXEL_SHIFT_PROBE_CAPTURE
#define Z62_PIXEL_SHIFT_PROBE_CAPTURE 0
#endif
#ifndef Z62_PIXEL_SHIFT_PROBE_SEQUENCE
#define Z62_PIXEL_SHIFT_PROBE_SEQUENCE 0
#endif

/* Z6II C1.70 mappings of the Z7II pixel_shift BodyVR layout. */
#define PSP_BODY_VR_STATE 0xc1866c38u
#define PSP_BODY_VR_QUEUE 0xc1866b84u
#define PSP_BODY_VR_PENDING (PSP_BODY_VR_QUEUE + 0x0cu)
#define PSP_BODY_VR_CALLBACK 0xc1866a3cu
#define PSP_VR_D2_CACHE 0xc23b0870u
#define PSP_VR_D2_SETTINGS 0xc23aa38cu
#define PSP_VR_D4_CACHE 0xc1866a78u
#define PSP_VR_WRITE_CONTEXT 0xc1866aa0u
#define PSP_VR_QUEUE_LOCK (PSP_BODY_VR_QUEUE + 0x10u)
#define PSP_VR_QUEUE_SLOTS 0xc23b0db4u
#define PSP_VR_QUEUE_SLOT_BYTES 0x4cu
#define PSP_VR_COMMAND 0xc23aa1a0u
#define PSP_VR_REQUEST 0xc23b0ae0u
#define PSP_VR_READ (PSP_VR_REQUEST + 0x28u)
#define PSP_VR_REQUEST_META 0xc23aa4a0u
#define PSP_VR_WRITE_DATA (PSP_VR_COMMAND + 0x144u)

#define PSP_FN_BUILD_READ 0x103acd99u
#define PSP_FN_BUILD_SLOT 0x103ae67fu
#define PSP_FN_SUBMIT 0x103ae2bfu
#define PSP_FN_QUEUE_SLOT 0x103ae237u
#define PSP_FN_UNLOCK 0x103deb5bu
#define PSP_FN_READ_TARGET 0x103bb539u
#define PSP_FN_WRITE_CALLBACK 0x103bb30du
#define PSP_FN_WRITE_TARGET 0x103b9fd1u

#define PSP_VR_RESPONSE_EVENT 0x04300021u
#define PSP_VR_TELEMETRY_ADDRESS 0x0fe0u
#define PSP_VR_TELEMETRY_BYTES 0x2au

struct psp_vr_request {
    unsigned short opcode, reserved;
    z62_u32 address, length;
    z62_u32 reserved_words[4];
    const void *payload;
    z62_u32 reserved_word;
    void *output;
};

_Static_assert(sizeof(struct psp_vr_request) == 0x28u, "VR request layout");

struct psp_sample {
    z62_u32 tick;
    z62_u32 vr_status;
    z62_u32 d2_cache;
    z62_u32 vr_state[8];
    z62_u32 vr_queue[6];
    z62_u32 vr_misc[8];
    unsigned char telemetry[PSP_VR_TELEMETRY_BYTES];
    unsigned char pad[2];
    z62_u32 property_values[PSP_PROPERTIES][2];
    z62_u32 d2_settings[4];
    z62_u32 d2_cache_words[4];
};

struct psp_report {
    z62_u32 magic, version, bytes, sample_count, sample_interval_ms;
    z62_u32 vr_queue_ready;
    z62_u32 vr_choices_status, vr_choices_factory, vr_choices_read_only, vr_choices_count;
    z62_u32 vr_choices_values[4];
    z62_u32 write_result, close_result, volume, file_index;
    z62_u32 property_ids[PSP_PROPERTIES];
    z62_u32 addresses[12];
    z62_u32 reserved[4];
    struct psp_sample samples[PSP_SAMPLES];
    z62_u32 move_status[8];
#if Z62_PIXEL_SHIFT_PROBE_SEQUENCE
    z62_u32 sequence_data[64];
#endif
};

static const z62_u32 psp_property_ids[PSP_PROPERTIES] = {
    0x056du, /* VR mode */
    0x1698u, /* VR effective */
    0x057au, /* silent photography */
    0x0506u, /* RAW compression */
    0x0507u, /* RAW bit depth */
    0x0008u, /* self-timer */
    0x0209u, /* release mode */
    0x020au, /* continuous mode */
    0x056fu, /* bracketing type */
    0x0570u, /* bracketing count */
    0x057du, /* bracketing program */
    0x168cu, /* native mode property */
    0x112cu, /* native mode property */
};

static z62_u32 psp_task[8];
static _Alignas(4) unsigned char psp_task_descriptor[28];
static struct psp_report psp_report;
static unsigned char psp_response[PSP_VR_TELEMETRY_BYTES];
static volatile z62_u32 psp_reply;
static z62_u32 psp_saved_state28, psp_saved_command78, psp_saved_write_context8;
static unsigned char psp_d2_selection[2], psp_d2_flags;
static int psp_d2_valid;
static volatile z62_u32 psp_release_callbacks, psp_release_event;

static void psp_copy_bytes(void *destination, const void *source, z62_u32 bytes)
{
    volatile unsigned char *out = (volatile unsigned char *)destination;
    const volatile unsigned char *in = (const volatile unsigned char *)source;
    for (z62_u32 i = 0; i < bytes; ++i) out[i] = in[i];
}

static void psp_zero(void *destination, z62_u32 bytes)
{
    volatile unsigned char *out = (volatile unsigned char *)destination;
    for (z62_u32 i = 0; i < bytes; ++i) out[i] = 0;
}

static z62_u32 psp_tick(void)
{
    return PSP_WORD(PSP_TICK_ADDRESS);
}

static void psp_sleep(z62_u32 milliseconds)
{
    PSP_CALL(0x103dec95u, void, z62_u32)(milliseconds);
}

static int psp_vr_queue_ready(void)
{
    return PSP_HALF(0x103deb5au) == 0xb510u &&
           PSP_HALF(0x103ae67eu) == 0xf000u &&
           PSP_HALF(0x103acd98u) == 0xb530u &&
           PSP_HALF(0x103b9fd0u) == 0x491cu &&
           PSP_HALF(0x103ae2beu) == 0xe92du &&
           PSP_HALF(0x103ae236u) == 0xb570u &&
           PSP_HALF(0x103bb538u) == 0xb570u &&
           PSP_HALF(0x103bb30cu) == 0xb570u;
}

static z62_u32 psp_queue_depth(void)
{
    z62_u32 head = PSP_WORD(PSP_BODY_VR_QUEUE);
    return PSP_WORD(PSP_BODY_VR_QUEUE + 4u) - head;
}

static int psp_bus_idle(void)
{
    return PSP_BYTE(PSP_BODY_VR_STATE) == 1 &&
           !psp_queue_depth() &&
           !PSP_WORD(PSP_BODY_VR_PENDING) &&
           !PSP_WORD(PSP_BODY_VR_CALLBACK) &&
           !PSP_WORD(PSP_BODY_VR_STATE + 0x2cu) &&
           !PSP_WORD(PSP_BODY_VR_STATE + 0x30u);
}

static int psp_vr_admission_ready(void)
{
    return psp_bus_idle() &&
           !PSP_WORD(PSP_BODY_VR_STATE + 0x20u) &&
           !PSP_WORD(PSP_BODY_VR_STATE + 8u) &&
           !PSP_WORD(PSP_BODY_VR_STATE + 0x0cu) &&
           !PSP_WORD(PSP_BODY_VR_STATE + 0x10u) &&
           !PSP_WORD(PSP_BODY_VR_STATE + 0x18u);
}

static void psp_read_complete(z62_u32 event, const unsigned char *result)
{
    z62_u32 status = event == PSP_VR_RESPONSE_EVENT && result ? result[0] : 0x103u;
    __atomic_store_n(&psp_reply, status, __ATOMIC_RELEASE);
}

static int psp_vr_submit(const struct psp_vr_request *message)
{
    if ((message->opcode != 0xf040u && message->opcode != 0xf1f1u) ||
        !psp_vr_admission_ready()) return 0;
    if (message->opcode == 0xf1f1u && !message->payload) return 0;

    z62_u32 free = ~0u;
    if (!__atomic_compare_exchange_n((z62_u32 *)(PSP_VR_QUEUE_LOCK + 4u), &free, 0, 0,
                                     __ATOMIC_ACQUIRE, __ATOMIC_RELAXED)) return 0;
    int ready = psp_vr_admission_ready();
    if (ready) {
        z62_u32 channel, kind, packet, callback;
        if (message->opcode == 0xf040u) {
            channel = 0x40u;
            kind = 0x13u;
            packet = PSP_CALL(PSP_FN_BUILD_READ, z62_u32, unsigned, unsigned, unsigned, void *)(
                (unsigned short)message->length, 1, (unsigned short)message->address, message->output);
            callback = PSP_WORD(PSP_VR_COMMAND + 0x4cu);
        } else {
            channel = 0x80u;
            kind = 0x0au;
            packet = PSP_VR_WRITE_DATA;
            callback = PSP_FN_WRITE_CALLBACK;
            psp_copy_bytes((void *)packet, message->payload, 10u);
        }
        z62_u32 tail = PSP_WORD(PSP_BODY_VR_QUEUE + 4u);
        PSP_CALL(PSP_FN_BUILD_SLOT, void, z62_u32, unsigned, unsigned, z62_u32, z62_u32)(
            tail, channel, kind, packet, callback);
        z62_u32 empty = 0;
        ready = psp_vr_admission_ready() &&
            __atomic_compare_exchange_n((z62_u32 *)PSP_BODY_VR_CALLBACK, &empty,
                                        (z62_u32)(__UINTPTR_TYPE__)psp_read_complete, 0,
                                        __ATOMIC_ACQ_REL, __ATOMIC_RELAXED);
        if (ready) {
            psp_copy_bytes((void *)PSP_VR_REQUEST, message, sizeof(*message));
            PSP_HALF(PSP_VR_REQUEST_META + 0x2au) = message->opcode;
            PSP_HALF(PSP_VR_REQUEST_META + 0x2cu) = 0;
            PSP_WORD(PSP_VR_REQUEST_META + 0x30u) = (z62_u32)(__UINTPTR_TYPE__)message->output;
            if (message->opcode == 0xf040u) {
                PSP_HALF(PSP_VR_READ + 2u) = (unsigned short)message->address;
                PSP_HALF(PSP_VR_READ + 4u) = (unsigned short)message->length;
                PSP_HALF(PSP_VR_READ + 8u) = 0;
                PSP_WORD(PSP_VR_READ + 0x0cu) = (z62_u32)(__UINTPTR_TYPE__)message->output;
                PSP_WORD(PSP_BODY_VR_STATE + 0x28u) = 0;
                PSP_WORD(PSP_VR_COMMAND + 0x78u) = PSP_WORD(PSP_VR_WRITE_CONTEXT + 8u) = PSP_FN_READ_TARGET;
            } else {
                PSP_WORD(PSP_VR_WRITE_CONTEXT + 8u) = 0;
                PSP_WORD(PSP_VR_COMMAND + 0x28u) = callback;
                if (!PSP_WORD(PSP_VR_REQUEST_META + 0x30u))
                    PSP_WORD(PSP_VR_REQUEST_META + 0x30u) =
                        PSP_CALL(PSP_FN_WRITE_TARGET, z62_u32, unsigned)(kind);
            }
            __atomic_store_n(&psp_reply, 0x102u, __ATOMIC_RELAXED);
            PSP_WORD(PSP_BODY_VR_PENDING) = 1;
            __atomic_thread_fence(__ATOMIC_RELEASE);
            PSP_WORD(PSP_BODY_VR_QUEUE + 4u) = tail + 1u;
            if (PSP_BYTE(PSP_BODY_VR_STATE) == 1 &&
                PSP_CALL(PSP_FN_SUBMIT, int, unsigned, unsigned)(channel, kind)) {
                PSP_WORD(PSP_BODY_VR_STATE + 0x2cu) = 1;
                z62_u32 slot = PSP_VR_QUEUE_SLOTS + (tail & 31u) * PSP_VR_QUEUE_SLOT_BYTES;
                PSP_CALL(PSP_FN_QUEUE_SLOT, int, z62_u32)(slot);
            }
        }
    }
    PSP_CALL(PSP_FN_UNLOCK, void, z62_u32)(PSP_VR_QUEUE_LOCK);
    return ready;
}

static z62_u32 psp_vr_exchange(const struct psp_vr_request *message)
{
    if (!psp_vr_submit(message)) return 0x100u;
    z62_u32 status = 0x102u;
    for (z62_u32 attempt = 0; attempt < 200u; ++attempt) {
        status = __atomic_load_n(&psp_reply, __ATOMIC_ACQUIRE);
        if (status != 0x102u) break;
        psp_sleep(10);
    }
    return status;
}

static __attribute__((unused)) z62_u32 psp_read_position(unsigned char *telemetry)
{
    static const struct psp_vr_request request = {
        .opcode = 0xf040u,
        .address = PSP_VR_TELEMETRY_ADDRESS,
        .length = PSP_VR_TELEMETRY_BYTES,
        .output = psp_response,
    };
    if (!psp_bus_idle()) return 0x100u;
    for (z62_u32 i = 0; i < sizeof(psp_response); ++i) psp_response[i] = 0;
    z62_u32 status = psp_vr_exchange(&request);
    if (!status) psp_copy_bytes(telemetry, psp_response, sizeof(psp_response));
    return status;
}

static __attribute__((unused)) z62_u32 psp_send_position(const unsigned char *payload)
{
    struct psp_vr_request request;
    psp_zero(&request, sizeof(request));
    request.opcode = 0xf1f1u;
    request.payload = payload;
    z62_u32 status = psp_vr_exchange(&request);
    if (status != 0x100u && status != 0x104u) psp_sleep(200);
    return status;
}

static __attribute__((unused)) z62_u32 psp_send_position_retry(const unsigned char *payload)
{
    z62_u32 status = 0x100u;
    for (z62_u32 attempt = 0; attempt < 50u; ++attempt) {
        status = psp_send_position(payload);
        if (status != 0x100u && status != 0x104u) return status;
        psp_sleep(100);
    }
    return status;
}

static __attribute__((unused)) void psp_snapshot_vr_context(void)
{
    psp_saved_state28 = PSP_WORD(PSP_BODY_VR_STATE + 0x28u);
    psp_saved_command78 = PSP_WORD(PSP_VR_COMMAND + 0x78u);
    psp_saved_write_context8 = PSP_WORD(PSP_VR_WRITE_CONTEXT + 8u);
}

static __attribute__((unused)) void psp_restore_vr_context(void)
{
    for (z62_u32 attempt = 0; attempt < 50u && !psp_bus_idle(); ++attempt) psp_sleep(10);
    if (!PSP_WORD(PSP_BODY_VR_PENDING) &&
        PSP_WORD(PSP_BODY_VR_CALLBACK) == (z62_u32)(__UINTPTR_TYPE__)psp_read_complete)
        PSP_WORD(PSP_BODY_VR_CALLBACK) = 0;
    PSP_WORD(PSP_BODY_VR_STATE + 0x28u) = psp_saved_state28;
    PSP_WORD(PSP_VR_COMMAND + 0x78u) = psp_saved_command78;
    PSP_WORD(PSP_VR_WRITE_CONTEXT + 8u) = psp_saved_write_context8;
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
}

static __attribute__((unused)) void psp_snapshot_d2(void)
{
    psp_d2_valid = 0;
    if (PSP_WORD(PSP_VR_D2_CACHE) != 1) return;
    psp_d2_selection[0] = PSP_BYTE(PSP_VR_D2_CACHE + 4u);
    psp_d2_selection[1] = PSP_BYTE(PSP_VR_D2_CACHE + 5u);
    psp_d2_flags = PSP_BYTE(PSP_VR_D2_CACHE + 0x0cu);
    psp_d2_valid = psp_d2_selection[0] >= 1 && psp_d2_selection[0] <= 3;
}

static __attribute__((unused)) z62_u32 psp_restore_d2(void)
{
    if (!psp_d2_valid) return 0xffffffffu;
    PSP_CALL(0x103ba0ffu, void, z62_u32, z62_u32)(0x0au, 0x80u);
    return PSP_CALL(0x10395da9u, z62_u32, const unsigned char *, z62_u32, void *)(
        psp_d2_selection, psp_d2_flags, 0);
}

static z62_u32 psp_property(z62_u32 id, int alternate);

static __attribute__((unused)) int psp_set_property(z62_u32 id, z62_u32 value)
{
    z62_u32 result = PSP_CALL(0x10637533u, z62_u32, z62_u32, z62_u32)(id, value);
    return result == 0 && psp_property(id, 0) == value;
}

static z62_u32 psp_property(z62_u32 id, int alternate)
{
    if (alternate)
        return PSP_CALL(0x10100491u, z62_u32, z62_u32)(id);
    return PSP_CALL(0x1063f9e9u, z62_u32, z62_u32)(id);
}

static __attribute__((unused)) void psp_read_vr_mode_choices(void)
{
    z62_u32 values[4] = {0, 0, 0, 0};
    struct {
        z62_u32 factory, read_only, count;
        z62_u32 *values;
    } choices = {0, 0, 0, values};
    psp_report.vr_choices_status = PSP_CALL(0x101011f5u, int, z62_u32, void *, z62_u32)(
        0x056du, &choices, sizeof(values));
    psp_report.vr_choices_factory = choices.factory;
    psp_report.vr_choices_read_only = choices.read_only;
    psp_report.vr_choices_count = choices.count;
    for (z62_u32 i = 0; i < 4; ++i) psp_report.vr_choices_values[i] = values[i];
}

static z62_u32 psp_exists(const char *path)
{
    z62_u32 info[10];
    for (z62_u32 i = 0; i < 10; ++i) info[i] = 0;
    PSP_CALL(0x104d67a5u, void, z62_u32 *, const char *)(info, path);
    z62_u32 result = PSP_CALL(0x104d67a9u, z62_u32, z62_u32 *, z62_u32, z62_u32)(info, 0, 0);
    if (result != 0x043a0080u) return 0;
    PSP_CALL(0x104d6835u, z62_u32, z62_u32 *)(info);
    return 1;
}

static int psp_open_unique(char *path, z62_u32 *volume_out, z62_u32 *index_out)
{
    for (z62_u32 index = 0; index < 1000u; ++index) {
        path[6] = (char)('0' + index / 100u);
        path[7] = (char)('0' + index / 10u % 10u);
        path[8] = (char)('0' + index % 10u);
        for (z62_u32 volume = 0; volume < 2u; ++volume) {
            path[0] = (char)(volume ? 'A' : 'B');
            if (psp_exists(path)) continue;
            int file = PSP_CALL(0x105c1897u, int, const char *, z62_u32)(path, 0);
            if (file >= 0) {
                *volume_out = (z62_u32)path[0];
                *index_out = index;
                return file;
            }
        }
    }
    return -1;
}

static z62_u32 psp_write_file(int file, const void *buffer, z62_u32 size)
{
    z62_u32 offset = 0;
    while (offset < size) {
        z62_u32 count = size - offset;
        if (count > 65536u) count = 65536u;
        z62_u32 actual = 0;
        struct { z62_u32 kind; const void *buffer; z62_u32 capacity; } request = {
            1, (const unsigned char *)buffer + offset, count
        };
        PSP_CALL(0x1034bdadu, void, void *, z62_u32)(
            (void *)((const unsigned char *)buffer + offset), count);
        z62_u32 result = PSP_CALL(0x105c17e5u, z62_u32, int, void *, z62_u32, z62_u32 *)(
            file, &request, count, &actual);
        if (result || actual != count) return result ? result : 1u;
        offset += actual;
    }
    return 0;
}

static int psp_signed16(const unsigned char *p)
{
    return (short)(p[0] | (p[1] << 8));
}

static int psp_abs(int value)
{
    return value < 0 ? -value : value;
}

static int psp_position_matches(const unsigned char *telemetry, const unsigned char *center,
                                int x_target, int y_target)
{
    if (telemetry[0x22] != 0x40u) return 0;
    for (unsigned i = 0; i < 3u; ++i) {
        int target = i == 0 ? x_target : y_target;
        int measured = psp_signed16(telemetry + 0x24u + 2u * i);
        if (psp_signed16(telemetry + 2u * i) != target ||
            psp_abs(measured - target) > 24) return 0;
        if (center && target && i < 2u) {
            int origin = psp_signed16(center + 0x24u + 2u * i);
            if (psp_abs(measured - origin - target) > 28) return 0;
        }
    }
    return 1;
}

static __attribute__((unused)) int psp_wait_position(const unsigned char *center,
                                                     int x_target, int y_target,
                                                     unsigned char *telemetry)
{
    int consecutive = 0;
    for (z62_u32 attempt = 0; attempt < 25u; ++attempt) {
        unsigned char sample[PSP_VR_TELEMETRY_BYTES];
        z62_u32 status = psp_read_position(sample);
        if (!status) {
            if (psp_position_matches(sample, center, x_target, y_target)) {
                if (++consecutive >= 2) {
                    if (telemetry) psp_copy_bytes(telemetry, sample, sizeof(sample));
                    return 1;
                }
            } else consecutive = 0;
        }
        psp_sleep(100);
    }
    return 0;
}

static __attribute__((unused)) void psp_make_payload(unsigned char *payload, int x, int y)
{
    payload[0] = 0;
    payload[1] = (unsigned char)x;
    payload[2] = (unsigned char)((unsigned short)x >> 8);
    payload[3] = (unsigned char)y;
    payload[4] = (unsigned char)((unsigned short)y >> 8);
    payload[5] = 16;
    payload[6] = 16;
    payload[7] = 0;
    payload[8] = 0;
    payload[9] = 2;
}

static __attribute__((unused)) z62_u32 psp_release_done(z62_u32 event, z62_u32 a, z62_u32 b, z62_u32 c)
{
    (void)a;
    (void)b;
    (void)c;
    psp_release_event = event;
    __atomic_add_fetch(&psp_release_callbacks, 1u, __ATOMIC_ACQ_REL);
    return 0;
}

static __attribute__((unused)) z62_u32 psp_capture_release(void)
{
    static const z62_u32 settings[5] = {0x100u, 0, 0, 1, 1};
    __atomic_store_n(&psp_release_callbacks, 0u, __ATOMIC_RELAXED);
    psp_release_event = 0;
    return PSP_CALL(0x103bcb0bu, z62_u32, const z62_u32 *,
                    z62_u32 (*)(z62_u32, z62_u32, z62_u32, z62_u32))(
        settings, psp_release_done);
}

static void psp_fill_sample(z62_u32 index, int read_vr, z62_u32 forced_status)
{
    struct psp_sample *record = &psp_report.samples[index];
    record->tick = psp_tick();
    for (z62_u32 p = 0; p < PSP_PROPERTIES; ++p) {
        record->property_values[p][0] = psp_property(psp_property_ids[p], 0);
        record->property_values[p][1] = psp_property(psp_property_ids[p], 1);
    }
    if (read_vr)
        record->vr_status = psp_report.vr_queue_ready ?
            psp_read_position(record->telemetry) : 0x201u;
    else
        record->vr_status = forced_status;
    record->d2_cache = PSP_WORD(PSP_VR_D2_CACHE);
    for (z62_u32 i = 0; i < 8u; ++i)
        record->vr_state[i] = PSP_WORD(PSP_BODY_VR_STATE + 4u * i);
    for (z62_u32 i = 0; i < 6u; ++i)
        record->vr_queue[i] = PSP_WORD(PSP_BODY_VR_QUEUE + 4u * i);
    record->vr_misc[0] = PSP_WORD(PSP_BODY_VR_PENDING);
    record->vr_misc[1] = PSP_WORD(PSP_BODY_VR_CALLBACK);
    record->vr_misc[2] = PSP_WORD(PSP_VR_D4_CACHE);
    record->vr_misc[3] = PSP_WORD(PSP_VR_WRITE_CONTEXT);
    record->vr_misc[4] = PSP_WORD(PSP_BODY_VR_STATE + 0x20u);
    record->vr_misc[5] = PSP_WORD(PSP_BODY_VR_STATE + 0x28u);
    record->vr_misc[6] = PSP_WORD(PSP_BODY_VR_STATE + 0x2cu);
    record->vr_misc[7] = PSP_WORD(PSP_BODY_VR_STATE + 0x30u);
    for (z62_u32 i = 0; i < 4u; ++i) {
        record->d2_settings[i] = PSP_WORD(PSP_VR_D2_SETTINGS + 4u * i);
        record->d2_cache_words[i] = PSP_WORD(PSP_VR_D2_CACHE + 4u * i);
    }
}

static void psp_worker(void *ignored)
{
    (void)ignored;
    psp_zero(&psp_report, sizeof(psp_report));
    psp_report.magic = PSP_MAGIC;
    psp_report.version = PSP_VERSION;
    psp_report.bytes = sizeof(psp_report);
    psp_report.sample_count = PSP_SAMPLES;
    psp_report.sample_interval_ms = PSP_INTERVAL_MS;
    for (z62_u32 i = 0; i < PSP_PROPERTIES; ++i)
        psp_report.property_ids[i] = psp_property_ids[i];
    const z62_u32 addresses[12] = {
        PSP_BODY_VR_STATE, PSP_BODY_VR_QUEUE, PSP_BODY_VR_PENDING, PSP_BODY_VR_CALLBACK,
        PSP_VR_D2_CACHE, PSP_VR_D2_SETTINGS, PSP_VR_D4_CACHE, PSP_VR_WRITE_CONTEXT,
        PSP_VR_QUEUE_SLOTS, PSP_VR_COMMAND, PSP_VR_REQUEST, PSP_VR_REQUEST_META,
    };
    for (z62_u32 i = 0; i < 12; ++i) psp_report.addresses[i] = addresses[i];

    psp_sleep(1500);
    psp_report.vr_queue_ready = psp_vr_queue_ready() ? 1u : 0u;
#if !Z62_PIXEL_SHIFT_PROBE_SAFE
    psp_snapshot_vr_context();
    psp_report.reserved[0] = psp_saved_state28;
    psp_report.reserved[1] = psp_saved_command78;
    psp_report.reserved[2] = psp_saved_write_context8;
    psp_read_vr_mode_choices();
#else
    psp_report.vr_choices_status = 0xffffffffu;
#endif

#if Z62_PIXEL_SHIFT_PROBE_SEQUENCE
    /* Let the user frame and focus before the automatic series starts. */
    psp_sleep(10000u);
    psp_snapshot_d2();
    z62_u32 original_depth = psp_property(0x0507u, 0);
    z62_u32 original_compression = psp_property(0x0506u, 0);
    z62_u32 original_silent = psp_property(0x057au, 0);
    int depth_ok = psp_set_property(0x0507u, 1u);
    int compression_ok = psp_set_property(0x0506u, 0u);
    int silent_ok = psp_set_property(0x057au, 1u);
    psp_report.sequence_data[29] = (depth_ok ? 1u : 0u) |
                                   (compression_ok ? 2u : 0u) |
                                   (silent_ok ? 4u : 0u);
    psp_sleep(300);
    psp_fill_sample(0, 1, 0);
    psp_report.sequence_data[24] = psp_report.samples[0].vr_status;
    static const unsigned char center_payload[10] = {0, 0, 0, 0, 0, 16, 16, 0, 0, 2};
    unsigned char center_telemetry[PSP_VR_TELEMETRY_BYTES];
    psp_report.sequence_data[31] = psp_send_position_retry(center_payload);
    psp_report.sequence_data[32] = psp_wait_position(0, 0, 0, center_telemetry) ? 1u : 0u;
    if (!psp_report.sequence_data[32])
        psp_copy_bytes(center_telemetry, psp_report.samples[0].telemetry, sizeof(center_telemetry));
    static const int corner_x[4] = {0, 21, 21, 0};
    static const int corner_y[4] = {0, 0, 18, 18};
    for (z62_u32 shot = 0; shot < 4u; ++shot) {
        unsigned char payload[10];
        psp_make_payload(payload, corner_x[shot], corner_y[shot]);
        psp_report.sequence_data[8u + shot] = psp_send_position_retry(payload);
        unsigned char hold[PSP_VR_TELEMETRY_BYTES];
        int settled = psp_wait_position(center_telemetry,
                                        -4 * corner_x[shot], -4 * corner_y[shot], hold);
        psp_report.sequence_data[12u + shot] = settled ? 1u : 0u;
        psp_fill_sample(1u + shot, 1, 0);
        psp_report.sequence_data[shot] = psp_capture_release();
        for (z62_u32 attempt = 0; attempt < 10u; ++attempt) {
            if (__atomic_load_n(&psp_release_callbacks, __ATOMIC_ACQUIRE)) break;
            psp_sleep(100);
        }
        psp_sleep(2500);
        psp_report.sequence_data[4u + shot] =
            __atomic_load_n(&psp_release_callbacks, __ATOMIC_ACQUIRE);
        psp_report.sequence_data[16u + shot] = psp_release_event;
        unsigned char post[PSP_VR_TELEMETRY_BYTES];
        z62_u32 post_status = 0x100u;
        for (z62_u32 attempt = 0; attempt < 10u; ++attempt) {
            post_status = psp_read_position(post);
            if (!post_status) break;
            psp_sleep(100);
        }
        psp_report.sequence_data[53u + shot] = post_status;
        if (!post_status) {
            psp_report.sequence_data[33u + shot] = post[0x22];
            psp_report.sequence_data[37u + shot] = post[0] | ((z62_u32)post[1] << 8);
            psp_report.sequence_data[41u + shot] = post[0x24] | ((z62_u32)post[0x25] << 8);
            psp_report.sequence_data[45u + shot] = post[2] | ((z62_u32)post[3] << 8);
            psp_report.sequence_data[49u + shot] = post[0x26] | ((z62_u32)post[0x27] << 8);
        }
    }
    psp_report.sequence_data[25] = psp_send_position_retry(center_payload);
    psp_sleep(500);
    psp_fill_sample(5, 1, 0);
    psp_report.sequence_data[26] = psp_restore_d2();
    psp_sleep(300);
    psp_fill_sample(6, 1, 0);
    psp_report.sequence_data[27] = psp_report.samples[6].vr_status;
    psp_report.sequence_data[28] = psp_report.samples[6].telemetry[0x22];
    int depth_restored = psp_set_property(0x0507u, original_depth);
    int compression_restored = psp_set_property(0x0506u, original_compression);
    int silent_restored = psp_set_property(0x057au, original_silent);
    psp_report.sequence_data[30] = (depth_restored ? 1u : 0u) |
                                   (compression_restored ? 2u : 0u) |
                                   (silent_restored ? 4u : 0u);
    psp_sleep(300);
    psp_fill_sample(7, 1, 0);
    psp_sleep(1000);
    psp_fill_sample(8, 1, 0);
    psp_sleep(1000);
    psp_fill_sample(9, 1, 0);
#elif Z62_PIXEL_SHIFT_PROBE_CAPTURE
    psp_fill_sample(0, 0, 0x203u);
    z62_u32 original_depth = psp_property(0x0507u, 0);
    z62_u32 original_compression = psp_property(0x0506u, 0);
    z62_u32 original_silent = psp_property(0x057au, 0);
    int depth_ok = psp_set_property(0x0507u, 1u);
    int compression_ok = psp_set_property(0x0506u, 0u);
    int silent_ok = psp_set_property(0x057au, 1u);
    psp_report.move_status[2] = (depth_ok ? 1u : 0u) | (compression_ok ? 2u : 0u) |
                                (silent_ok ? 4u : 0u);
    psp_sleep(300);
    psp_fill_sample(1, 0, 0x203u);
    psp_report.move_status[4] = psp_property(0x0507u, 0);
    psp_report.move_status[5] = psp_property(0x0506u, 0);
    psp_report.move_status[6] = psp_property(0x057au, 0);
    psp_report.move_status[0] = psp_capture_release();
    psp_sleep(3000);
    psp_report.move_status[1] = __atomic_load_n(&psp_release_callbacks, __ATOMIC_ACQUIRE);
    psp_report.move_status[7] = psp_release_event;
    psp_fill_sample(2, 0, 0x203u);
    int depth_restored = psp_set_property(0x0507u, original_depth);
    int compression_restored = psp_set_property(0x0506u, original_compression);
    int silent_restored = psp_set_property(0x057au, original_silent);
    psp_report.move_status[3] = (depth_restored ? 1u : 0u) |
                                (compression_restored ? 2u : 0u) |
                                (silent_restored ? 4u : 0u);
    psp_sleep(300);
    psp_fill_sample(3, 0, 0x203u);
    for (z62_u32 sample = 4; sample < PSP_SAMPLES; ++sample) {
        psp_sleep(1000);
        psp_fill_sample(sample, 0, 0x203u);
    }
#elif Z62_PIXEL_SHIFT_PROBE_MOVE
    psp_snapshot_d2();
    psp_fill_sample(0, 1, 0);
    psp_report.move_status[0] = psp_report.samples[0].vr_status;
    unsigned char move_payload[10] = {0, 0, 0, 0, 0, 16, 16, 0, 0, 2};
    move_payload[1] = 5;
    move_payload[2] = 0;
    move_payload[3] = 5;
    move_payload[4] = 0;
    psp_report.move_status[1] = psp_send_position(move_payload);
    psp_sleep(500);
    psp_fill_sample(1, 1, 0);
    psp_sleep(1000);
    psp_fill_sample(2, 1, 0);
    psp_report.move_status[2] = psp_report.samples[2].vr_status;
    static const unsigned char center_payload[10] = {0, 0, 0, 0, 0, 16, 16, 0, 0, 2};
    psp_report.move_status[3] = psp_send_position(center_payload);
    psp_sleep(500);
    psp_fill_sample(3, 1, 0);
    psp_report.move_status[4] = psp_restore_d2();
    psp_sleep(300);
    psp_fill_sample(4, 1, 0);
    psp_report.move_status[5] = psp_report.samples[4].vr_status;
    psp_report.move_status[6] = psp_report.samples[4].telemetry[0x22];
    psp_sleep(1000);
    psp_fill_sample(5, 1, 0);
    psp_sleep(1000);
    psp_fill_sample(6, 1, 0);

    z62_u32 original_depth = psp_property(0x0507u, 0);
    z62_u32 original_compression = psp_property(0x0506u, 0);
    z62_u32 original_silent = psp_property(0x057au, 0);
    int depth_ok = psp_set_property(0x0507u, 1);
    int compression_ok = psp_set_property(0x0506u, 0);
    int silent_ok = psp_set_property(0x057au, 1);
    psp_report.move_status[7] = (depth_ok ? 1u : 0u) | (compression_ok ? 2u : 0u) |
                                (silent_ok ? 4u : 0u);
    psp_sleep(300);
    psp_fill_sample(7, 1, 0);
    int depth_restored = psp_set_property(0x0507u, original_depth);
    int compression_restored = psp_set_property(0x0506u, original_compression);
    int silent_restored = psp_set_property(0x057au, original_silent);
    if (depth_restored && compression_restored && silent_restored)
        psp_report.move_status[7] |= 8u;
    psp_sleep(300);
    psp_fill_sample(8, 1, 0);
    psp_sleep(1000);
    psp_fill_sample(9, 1, 0);
#else
    for (z62_u32 sample = 0; sample < PSP_SAMPLES; ++sample) {
        if (sample) psp_sleep(PSP_INTERVAL_MS);
#if Z62_PIXEL_SHIFT_PROBE_SAFE
        psp_fill_sample(sample, 0, 0x202u);
#else
        psp_fill_sample(sample, 1, 0);
#endif
    }
#endif

#if !Z62_PIXEL_SHIFT_PROBE_SAFE
    psp_restore_vr_context();
    psp_report.reserved[3] = 1u;
#endif
    char path[16] = {'B', ':', '\\', 'P', 'S', 'P', '0', '0', '0', '.', 'B', 'I', 'N', 0, 0, 0};
    int file = psp_open_unique(path, &psp_report.volume, &psp_report.file_index);
    if (file >= 0) {
        psp_report.write_result = psp_write_file(file, &psp_report, sizeof(psp_report));
        psp_report.close_result = PSP_CALL(0x105c1749u, z62_u32, int)(file);
    } else {
        psp_report.write_result = 1u;
    }
    for (;;) psp_sleep(1000);
}

static z62_u32 psp_install(void)
{
    const unsigned char *original = (const unsigned char *)PSP_CALL(
        0x103d655bu, z62_u32, z62_u32)(0x10005u);
    if (!original) return 4u;
    for (z62_u32 i = 0; i < sizeof(psp_task_descriptor); ++i)
        psp_task_descriptor[i] = original[i];
    psp_task_descriptor[0] = 1;
    *(z62_u32 *)(psp_task_descriptor + 8) = 8192;
    *(unsigned short *)(psp_task_descriptor + 26) = 0;
    if (PSP_CALL(0x103debc7u, int, void *, void (*)(void *), void *)(psp_task, psp_worker, psp_task_descriptor)) return 1u;
    if ((int)psp_task[0] <= 0) return 2u;
    if (PSP_CALL(0x1035c987u, int, void *)(psp_task)) return 3u;
    return 0u;
}

z62_u32 z62_main(const struct z62_api *api)
{
    if (!api || api->abi != Z62_ABI || api->size < sizeof(*api) || api->target != Z62_TARGET) return 1u;
    return psp_install();
}

_Static_assert(sizeof(struct psp_sample) == 280u, "sample layout");
#if Z62_PIXEL_SHIFT_PROBE_SEQUENCE
_Static_assert(sizeof(struct psp_report) == 188u + PSP_SAMPLES * 280u + 32u + 256u, "report layout");
#else
_Static_assert(sizeof(struct psp_report) == 188u + PSP_SAMPLES * 280u + 32u, "report layout");
#endif
_Static_assert(sizeof(struct psp_sample) % 4u == 0u, "sample alignment");
