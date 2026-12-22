/* SPDX-License-Identifier: MIT */
#ifndef Z62_PIXEL_SHIFT_H
#define Z62_PIXEL_SHIFT_H
#include "z62.h"
#ifndef Z62_PIXEL_SHIFT_DIAG
#define Z62_PIXEL_SHIFT_DIAG 0
#endif
#ifndef Z62_PIXEL_SHIFT_WAIT_PROBE
#define Z62_PIXEL_SHIFT_WAIT_PROBE 0
#endif
#ifndef Z62_PIXEL_SHIFT_WAIT_LEGACY
#define Z62_PIXEL_SHIFT_WAIT_LEGACY 0
#endif

#define Z62_PIXEL_SHIFT_CONFIG_KEY 0x5a62001cu
#define Z62_PIXEL_SHIFT_DELAY_CONFIG_KEY 0x5a62001du
#define Z62_PIXEL_SHIFT_GAP_CONFIG_KEY 0x5a62001eu
#define Z62_PIXEL_SHIFT_D7_X 25
#define Z62_PIXEL_SHIFT_D7_Y 24
#define Z62_PIXEL_SHIFT_HALF_X 13
#define Z62_PIXEL_SHIFT_HALF_Y 12
#define Z62_PIXEL_SHIFT_DELAY_MS 2000u
#define Z62_PIXEL_SHIFT_TIMING_CHOICES 6u
#define Z62_PIXEL_SHIFT_DEFAULT_DELAY_INDEX 2u
#define Z62_PIXEL_SHIFT_DEFAULT_GAP_INDEX 0u
#define Z62_PIXEL_SHIFT_CAL_MAGIC 0x4c435850u
#define Z62_PIXEL_SHIFT_CAL_VERSION 1u
#define Z62_PIXEL_SHIFT_CAL_BYTES 96u
#define PXS_NEF_MIN_BYTES 0x100000u
#define Z62_PIXEL_SHIFT_MAX_SHOTS 16u
#define Z62_PIXEL_SHIFT_FORMAT_CAMERA 0u
#define Z62_PIXEL_SHIFT_FORMAT_UNCOMPRESSED 1u
#define Z62_PIXEL_SHIFT_FORMAT_LOSSLESS 2u

z62_u32 pixel_shift_install(void);
z62_u32 pixel_shift_state(void);
z62_u32 pixel_shift_arm(z62_u32 shots,z62_u32 format);
z62_u32 pixel_shift_armed_shots(void);
z62_u32 pixel_shift_shots(void);
z62_u32 pixel_shift_format(void);
z62_u32 pixel_shift_delay_index(void);
z62_u32 pixel_shift_gap_index(void);
z62_u32 pixel_shift_set_shots(z62_u32 shots);
z62_u32 pixel_shift_set_format(z62_u32 format);
z62_u32 pixel_shift_set_delay(z62_u32 index);
z62_u32 pixel_shift_set_gap(z62_u32 index);
z62_u32 pixel_shift_cancel(void);
z62_u32 pixel_shift_close_menu(void);

/* SPDX-License-Identifier: MIT */
#include "user_config.h"
#include "pixel_shift_nef.h"

#define PXS_CALL(address, result, ...) ((result (*)(__VA_ARGS__))(address))
#define PXS_WORD(address) (*(volatile z62_u32 *)(address))
#define PXS_HALF(address) (*(volatile unsigned short *)(address))
#define PXS_BYTE(address) (*(volatile unsigned char *)(address))

/* Z6II C1.70 BodyVR layout verified by the pixel-shift probe. */
#define PXS_BODY_VR_STATE 0xc1866c38u
#define PXS_BODY_VR_QUEUE 0xc1866b84u
#define PXS_BODY_VR_PENDING (PXS_BODY_VR_QUEUE + 0x0cu)
#define PXS_BODY_VR_CALLBACK 0xc1866a3cu
#define PXS_VR_D2_CACHE 0xc23b0870u
#define PXS_VR_D2_SETTINGS 0xc23aa38cu
#define PXS_VR_D4_CACHE 0xc1866a78u
#define PXS_VR_WRITE_CONTEXT 0xc1866aa0u
#define PXS_VR_QUEUE_LOCK (PXS_BODY_VR_QUEUE + 0x10u)
#define PXS_VR_QUEUE_SLOTS 0xc23b0db4u
#define PXS_VR_QUEUE_SLOT_BYTES 0x4cu
#define PXS_VR_COMMAND 0xc23aa1a0u
#define PXS_VR_REQUEST 0xc23b0ae0u
#define PXS_VR_READ (PXS_VR_REQUEST + 0x28u)
#define PXS_VR_REQUEST_META 0xc23aa4a0u
#define PXS_VR_WRITE_DATA (PXS_VR_COMMAND + 0x144u)

#define PXS_FN_BUILD_READ 0x103acd99u
#define PXS_FN_BUILD_SLOT 0x103ae67fu
#define PXS_FN_SUBMIT 0x103ae2bfu
#define PXS_FN_QUEUE_SLOT 0x103ae237u
#define PXS_FN_UNLOCK 0x103deb5bu
#define PXS_FN_READ_TARGET 0x103bb539u
#define PXS_FN_WRITE_CALLBACK 0x103bb30du
#define PXS_FN_WRITE_TARGET 0x103b9fd1u
#define PXS_FN_RELEASE 0x103bcb0bu
#define PXS_FN_D2_CLEAR 0x103ba0ffu
#define PXS_FN_D2_RESTORE 0x10395da9u
#define PXS_FN_SET_PROPERTY 0x10637533u
#define PXS_FN_GET_PROPERTY 0x1063f9e9u
#define PXS_FN_SLEEP 0x103dec95u

#define PXS_VR_RESPONSE_EVENT 0x04300021u
#define PXS_VR_TELEMETRY_ADDRESS 0x0fe0u
#define PXS_VR_TELEMETRY_BYTES 0x2au
#define PXS_VR_NORMAL 0x01u
#define PXS_VR_HOLD 0x40u

#define PXS_PROP_VR_MODE 0x056du
#define PXS_PROP_VR_EFFECTIVE 0x1698u
#define PXS_PROP_SILENT 0x057au
#define PXS_PROP_RAW_COMPRESSION 0x0506u
#define PXS_PROP_RAW_DEPTH 0x0507u
#define PXS_PROP_SELF_TIMER 0x0008u
#define PXS_PROP_RELEASE_MODE 0x0209u

#define PXS_SHOOTING_MODE 0xc253dab8u
#define PXS_APP_ROOTS 0xc202f7e4u
#define PXS_APP_CURRENT 0xc1821b4cu
#define PXS_LIVE_APP 0xc1821b50u
#define PXS_MENU_REQUEST 0xc181dae8u
#define PXS_MENU_TASK_STATE (0xc1824eb4u + 0x6cu)
#define PXS_PLAYBACK_TASK_STATE (0xc182814cu + 0x6cu)
#define PXS_DISPLAY_SNAPSHOT 0xc202bf40u
#define PXS_DISPLAY_SCENE 0xc181dabdu
#define PXS_DISPLAY_OUTPUTS 0xc181d3ccu
#define PXS_DISPLAY_ACTIVE 0xc181d3acu
/* Z6II equivalents of Z7II photo_capture_idle, verified in QEMU at idle. */
#define PXS_CAPTURE_PHASE 0xc23e2b80u
#define PXS_CAPTURE_BUSY1 0xc23e2b81u
#define PXS_CAPTURE_FLAG8 0xc18692dcu
#define PXS_CAPTURE_FLAG9 0xc18692ddu
#define PXS_CAPTURE_FLAG15 0xc18692e3u
#define PXS_CAPTURE_WORD4C 0xc1869320u
#define PXS_CAPTURE_WORD50 0xc1869324u

#define PXS_STATE_IDLE 0u
#define PXS_STATE_ARMED 1u
#define PXS_STATE_RUNNING 2u

struct pxs_vr_request {
    unsigned short opcode, reserved;
    z62_u32 address, length;
    z62_u32 reserved_words[4];
    const void *payload;
    z62_u32 reserved_word;
    void *output;
};

_Static_assert(sizeof(struct pxs_vr_request) == 0x28u, "VR request layout");

static z62_u32 pxs_task[8];
static _Alignas(4) unsigned char pxs_task_descriptor[28];
static volatile z62_u32 pxs_state;
static volatile z62_u32 pxs_cancel;
static volatile z62_u32 pxs_shots;
static unsigned char pxs_response[PXS_VR_TELEMETRY_BYTES];
static volatile z62_u32 pxs_reply;
static z62_u32 pxs_saved_state28, pxs_saved_command78, pxs_saved_write_context8;
static unsigned char pxs_d2_selection[2], pxs_d2_flags;
static int pxs_d2_valid;
static volatile z62_u32 pxs_release_callbacks, pxs_release_event;
static volatile z62_u32 pxs_format;
static signed short pxs_cal_dx[Z62_PIXEL_SHIFT_MAX_SHOTS];
static signed short pxs_cal_dy[Z62_PIXEL_SHIFT_MAX_SHOTS];
static z62_u32 pxs_cal_shots;
static _Alignas(64) unsigned char pxs_cal_file[Z62_PIXEL_SHIFT_CAL_BYTES];
static const z62_u32 pxs_timing_ms[Z62_PIXEL_SHIFT_TIMING_CHOICES]={
    0u, 1000u, 2000u, 3000u, 5000u, 10000u
};

#if Z62_RAW12_MENU_TEST
static volatile z62_u32 pxs_test_config;
static volatile z62_u32 pxs_test_delay=Z62_PIXEL_SHIFT_DEFAULT_DELAY_INDEX;
static volatile z62_u32 pxs_test_gap=Z62_PIXEL_SHIFT_DEFAULT_GAP_INDEX;
static z62_u32 pxs_config_value(void)
{
    return pxs_test_config;
}
static z62_u32 pxs_set_config_value(z62_u32 value)
{
    pxs_test_config = value;
    return 0u;
}
static z62_u32 pxs_delay_value(void)
{
    return pxs_test_delay;
}
static z62_u32 pxs_gap_value(void)
{
    return pxs_test_gap;
}
static z62_u32 pxs_set_delay_value(z62_u32 value)
{
    pxs_test_delay = value;
    return 0u;
}
static z62_u32 pxs_set_gap_value(z62_u32 value)
{
    pxs_test_gap = value;
    return 0u;
}
#else
static z62_u32 pxs_config_value(void)
{
    return z62_user_config_get(Z62_PIXEL_SHIFT_CONFIG_KEY, 0u);
}
static z62_u32 pxs_set_config_value(z62_u32 value)
{
    return z62_user_config_set(Z62_PIXEL_SHIFT_CONFIG_KEY, value) == Z62_USER_CONFIG_OK ? 0u : 1u;
}
static z62_u32 pxs_delay_value(void)
{
    z62_u32 value = z62_user_config_get(Z62_PIXEL_SHIFT_DELAY_CONFIG_KEY,
                                        Z62_PIXEL_SHIFT_DEFAULT_DELAY_INDEX);
    return value < Z62_PIXEL_SHIFT_TIMING_CHOICES ? value : Z62_PIXEL_SHIFT_DEFAULT_DELAY_INDEX;
}
static z62_u32 pxs_gap_value(void)
{
    z62_u32 value = z62_user_config_get(Z62_PIXEL_SHIFT_GAP_CONFIG_KEY,
                                        Z62_PIXEL_SHIFT_DEFAULT_GAP_INDEX);
    return value < Z62_PIXEL_SHIFT_TIMING_CHOICES ? value : Z62_PIXEL_SHIFT_DEFAULT_GAP_INDEX;
}
static z62_u32 pxs_set_delay_value(z62_u32 value)
{
    return z62_user_config_set(Z62_PIXEL_SHIFT_DELAY_CONFIG_KEY, value) == Z62_USER_CONFIG_OK ? 0u : 1u;
}
static z62_u32 pxs_set_gap_value(z62_u32 value)
{
    return z62_user_config_set(Z62_PIXEL_SHIFT_GAP_CONFIG_KEY, value) == Z62_USER_CONFIG_OK ? 0u : 1u;
}
#endif

static z62_u32 pxs_delay_ms(void)
{
    return pxs_timing_ms[pxs_delay_value()];
}

static z62_u32 pxs_gap_ms(void)
{
    return pxs_timing_ms[pxs_gap_value()];
}

static void pxs_copy_bytes(void *destination, const void *source, z62_u32 bytes)
{
    volatile unsigned char *out = (volatile unsigned char *)destination;
    const volatile unsigned char *in = (const volatile unsigned char *)source;
    for (z62_u32 i = 0; i < bytes; ++i) out[i] = in[i];
}

static void pxs_zero(void *destination, z62_u32 bytes)
{
    volatile unsigned char *out = (volatile unsigned char *)destination;
    for (z62_u32 i = 0; i < bytes; ++i) out[i] = 0;
}

static void pxs_sleep(z62_u32 milliseconds)
{
    PXS_CALL(PXS_FN_SLEEP, void, z62_u32)(milliseconds);
}

#if Z62_PIXEL_SHIFT_DIAG
static z62_u32 pxs_diag_next;
static void pxs_diag_event(z62_u32 event,z62_u32 shot,z62_u32 grid,int x,int y,z62_u32 a,z62_u32 b)
{
    if(!pxs_diag_next) pxs_diag_next=(PXS_WORD(0x04266008u)/48000u)%1000u;
    char path[16]={'A',':','\\','P','S','X','0','0','0','.','B','I','N',0,0};
    for(z62_u32 attempt=0;attempt<50u;++attempt) {
        z62_u32 n=pxs_diag_next%1000u; ++pxs_diag_next;
        path[6]=(char)('0'+n/100u);
        path[7]=(char)('0'+(n/10u)%10u);
        path[8]=(char)('0'+n%10u);
        if(raw12_export_exists(path)) continue;
        int file=PXS_CALL(0x105c1897,int,const char *,z62_u32)(path,0);
        if(file<0) continue;
        _Alignas(64) z62_u32 data[16];
        for(z62_u32 i=0;i<16u;++i) data[i]=0u;
        data[0]=0x31585350u; data[1]=event; data[2]=shot; data[3]=grid;
        data[4]=(z62_u32)x; data[5]=(z62_u32)y; data[6]=a; data[7]=b;
        data[8]=PXS_WORD(0x04266008u); data[9]=PXS_WORD(0x04266008u);
        data[10]=PXS_WORD(PXS_BODY_VR_STATE); data[11]=PXS_WORD(PXS_BODY_VR_STATE+0x20u);
        data[12]=PXS_WORD(PXS_CAPTURE_PHASE); data[13]=PXS_WORD(PXS_CAPTURE_WORD4C);
        data[14]=PXS_WORD(PXS_CAPTURE_WORD50); data[15]=PXS_WORD(0xc1869324u);
        struct { z62_u32 kind; void *buffer; z62_u32 capacity; } req={1,data,sizeof(data)};
        z62_u32 actual=0;
        PXS_CALL(0x1034bdad,void,void *,z62_u32)(data,sizeof(data));
        PXS_CALL(0x105c17e5,z62_u32,int,void *,z62_u32,z62_u32 *)(file,&req,sizeof(data),&actual);
        PXS_CALL(0x105c1749,z62_u32,int)(file);
        return;
    }
}
#define PXS_DIAG(event,shot,grid,x,y,a,b) pxs_diag_event(event,shot,grid,x,y,a,b)
#else
#define PXS_DIAG(event,shot,grid,x,y,a,b) ((void)0)
#endif

static z62_u32 pxs_vr_queue_ready(void)
{
    return PXS_HALF(0x103deb5au) == 0xb510u &&
           PXS_HALF(0x103ae67eu) == 0xf000u &&
           PXS_HALF(0x103acd98u) == 0xb530u &&
           PXS_HALF(0x103b9fd0u) == 0x491cu &&
           PXS_HALF(0x103ae2beu) == 0xe92du &&
           PXS_HALF(0x103ae236u) == 0xb570u &&
           PXS_HALF(0x103bb538u) == 0xb570u &&
           PXS_HALF(0x103bb30cu) == 0xb570u;
}

static z62_u32 pxs_queue_depth(void)
{
    return PXS_WORD(PXS_BODY_VR_QUEUE + 4u) - PXS_WORD(PXS_BODY_VR_QUEUE);
}

static int pxs_bus_idle(void)
{
    return PXS_BYTE(PXS_BODY_VR_STATE) == 1 &&
           !pxs_queue_depth() &&
           !PXS_WORD(PXS_BODY_VR_PENDING) &&
           !PXS_WORD(PXS_BODY_VR_CALLBACK) &&
           !PXS_WORD(PXS_BODY_VR_STATE + 0x2cu) &&
           !PXS_WORD(PXS_BODY_VR_STATE + 0x30u);
}

static int pxs_admission_ready(void)
{
    return pxs_bus_idle() &&
           !PXS_WORD(PXS_BODY_VR_STATE + 0x20u) &&
           !PXS_WORD(PXS_BODY_VR_STATE + 8u) &&
           !PXS_WORD(PXS_BODY_VR_STATE + 0x0cu) &&
           !PXS_WORD(PXS_BODY_VR_STATE + 0x10u) &&
           !PXS_WORD(PXS_BODY_VR_STATE + 0x18u);
}

static void pxs_read_complete(z62_u32 event, const unsigned char *result)
{
    z62_u32 status = event == PXS_VR_RESPONSE_EVENT && result ? result[0] : 0x103u;
    __atomic_store_n(&pxs_reply, status, __ATOMIC_RELEASE);
}

static int pxs_vr_submit(const struct pxs_vr_request *message)
{
    if ((message->opcode != 0xf040u && message->opcode != 0xf1f1u) ||
        !pxs_admission_ready()) return 0;
    if (message->opcode == 0xf1f1u && !message->payload) return 0;

    z62_u32 free = ~0u;
    if (!__atomic_compare_exchange_n((z62_u32 *)(PXS_VR_QUEUE_LOCK + 4u), &free, 0, 0,
                                     __ATOMIC_ACQUIRE, __ATOMIC_RELAXED)) return 0;
    int ready = pxs_admission_ready();
    if (ready) {
        z62_u32 channel, kind, packet, callback;
        if (message->opcode == 0xf040u) {
            channel = 0x40u;
            kind = 0x13u;
            packet = PXS_CALL(PXS_FN_BUILD_READ, z62_u32, unsigned, unsigned, unsigned, void *)(
                (unsigned short)message->length, 1, (unsigned short)message->address, message->output);
            callback = PXS_WORD(PXS_VR_COMMAND + 0x4cu);
        } else {
            channel = 0x80u;
            kind = 0x0au;
            packet = PXS_VR_WRITE_DATA;
            callback = PXS_FN_WRITE_CALLBACK;
            pxs_copy_bytes((void *)packet, message->payload, 10u);
        }
        z62_u32 tail = PXS_WORD(PXS_BODY_VR_QUEUE + 4u);
        PXS_CALL(PXS_FN_BUILD_SLOT, void, z62_u32, unsigned, unsigned, z62_u32, z62_u32)(
            tail, channel, kind, packet, callback);
        z62_u32 empty = 0;
        ready = pxs_admission_ready() &&
            __atomic_compare_exchange_n((z62_u32 *)PXS_BODY_VR_CALLBACK, &empty,
                                        (z62_u32)(__UINTPTR_TYPE__)pxs_read_complete, 0,
                                        __ATOMIC_ACQ_REL, __ATOMIC_RELAXED);
        if (ready) {
            pxs_copy_bytes((void *)PXS_VR_REQUEST, message, sizeof(*message));
            PXS_HALF(PXS_VR_REQUEST_META + 0x2au) = message->opcode;
            PXS_HALF(PXS_VR_REQUEST_META + 0x2cu) = 0;
            PXS_WORD(PXS_VR_REQUEST_META + 0x30u) = (z62_u32)(__UINTPTR_TYPE__)message->output;
            if (message->opcode == 0xf040u) {
                PXS_HALF(PXS_VR_READ + 2u) = (unsigned short)message->address;
                PXS_HALF(PXS_VR_READ + 4u) = (unsigned short)message->length;
                PXS_HALF(PXS_VR_READ + 8u) = 0;
                PXS_WORD(PXS_VR_READ + 0x0cu) = (z62_u32)(__UINTPTR_TYPE__)message->output;
                PXS_WORD(PXS_BODY_VR_STATE + 0x28u) = 0;
                PXS_WORD(PXS_VR_COMMAND + 0x78u) = PXS_WORD(PXS_VR_WRITE_CONTEXT + 8u) = PXS_FN_READ_TARGET;
            } else {
                PXS_WORD(PXS_VR_WRITE_CONTEXT + 8u) = 0;
                PXS_WORD(PXS_VR_COMMAND + 0x28u) = callback;
                if (!PXS_WORD(PXS_VR_REQUEST_META + 0x30u))
                    PXS_WORD(PXS_VR_REQUEST_META + 0x30u) =
                        PXS_CALL(PXS_FN_WRITE_TARGET, z62_u32, unsigned)(kind);
            }
            __atomic_store_n(&pxs_reply, 0x102u, __ATOMIC_RELAXED);
            PXS_WORD(PXS_BODY_VR_PENDING) = 1;
            __atomic_thread_fence(__ATOMIC_RELEASE);
            PXS_WORD(PXS_BODY_VR_QUEUE + 4u) = tail + 1u;
            if (PXS_BYTE(PXS_BODY_VR_STATE) == 1 &&
                PXS_CALL(PXS_FN_SUBMIT, int, unsigned, unsigned)(channel, kind)) {
                PXS_WORD(PXS_BODY_VR_STATE + 0x2cu) = 1;
                z62_u32 slot = PXS_VR_QUEUE_SLOTS + (tail & 31u) * PXS_VR_QUEUE_SLOT_BYTES;
                PXS_CALL(PXS_FN_QUEUE_SLOT, int, z62_u32)(slot);
            }
        }
    }
    PXS_CALL(PXS_FN_UNLOCK, void, z62_u32)(PXS_VR_QUEUE_LOCK);
    return ready;
}

static z62_u32 pxs_vr_exchange(const struct pxs_vr_request *message)
{
    if (!pxs_vr_submit(message)) return 0x100u;
    z62_u32 status = 0x102u;
    for (z62_u32 attempt = 0; attempt < 200u; ++attempt) {
        status = __atomic_load_n(&pxs_reply, __ATOMIC_ACQUIRE);
        if (status != 0x102u) break;
        pxs_sleep(10);
    }
    return status;
}

static z62_u32 pxs_read_position(unsigned char *telemetry)
{
    static const struct pxs_vr_request request = {
        .opcode = 0xf040u,
        .address = PXS_VR_TELEMETRY_ADDRESS,
        .length = PXS_VR_TELEMETRY_BYTES,
        .output = pxs_response,
    };
    if (!pxs_bus_idle()) return 0x100u;
    pxs_zero(pxs_response, sizeof(pxs_response));
    z62_u32 status = pxs_vr_exchange(&request);
    if (!status) pxs_copy_bytes(telemetry, pxs_response, sizeof(pxs_response));
    return status;
}

static void pxs_make_payload(unsigned char *payload, int x, int y)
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

static z62_u32 pxs_send_position(const unsigned char *payload)
{
    struct pxs_vr_request request;
    pxs_zero(&request, sizeof(request));
    request.opcode = 0xf1f1u;
    request.payload = payload;
    z62_u32 status = pxs_vr_exchange(&request);
    if (status != 0x100u && status != 0x104u) pxs_sleep(200);
    return status;
}

static z62_u32 pxs_send_position_retry(const unsigned char *payload)
{
    z62_u32 status = 0x100u;
    for (z62_u32 attempt = 0; attempt < 50u; ++attempt) {
        if (pxs_cancel) return 0x101u;
        status = pxs_send_position(payload);
        if (status != 0x100u && status != 0x104u) return status;
        pxs_sleep(100);
    }
    return status;
}

static int pxs_signed16(const unsigned char *p)
{
    return (short)(p[0] | (p[1] << 8));
}

static int pxs_abs(int value)
{
    return value < 0 ? -value : value;
}

static int pxs_position_matches(const unsigned char *telemetry, const unsigned char *center,
                                int x_target, int y_target)
{
    if (telemetry[0x22] != PXS_VR_HOLD) return 0;
    for (unsigned i = 0; i < 3u; ++i) {
        int target = i == 0 ? x_target : y_target;
        int measured = pxs_signed16(telemetry + 0x24u + 2u * i);
        if (pxs_signed16(telemetry + 2u * i) != target ||
            pxs_abs(measured - target) > 24) return 0;
        if (center && target && i < 2u) {
            int origin = pxs_signed16(center + 0x24u + 2u * i);
            if (pxs_abs(measured - origin - target) > 28) return 0;
        }
    }
    return 1;
}

static int pxs_wait_position(const unsigned char *center, int x_target, int y_target,
                             unsigned char *telemetry)
{
    int consecutive = 0;
    for (z62_u32 attempt = 0; attempt < 30u; ++attempt) {
        if (pxs_cancel) return 0;
        unsigned char sample[PXS_VR_TELEMETRY_BYTES];
        z62_u32 status = pxs_read_position(sample);
        if (!status) {
            if (pxs_position_matches(sample, center, x_target, y_target)) {
                if (++consecutive >= 2) {
                    if (telemetry) pxs_copy_bytes(telemetry, sample, sizeof(sample));
                    return 1;
                }
            } else consecutive = 0;
        }
        pxs_sleep(100);
    }
    return 0;
}

static void pxs_snapshot_vr_context(void)
{
    pxs_saved_state28 = PXS_WORD(PXS_BODY_VR_STATE + 0x28u);
    pxs_saved_command78 = PXS_WORD(PXS_VR_COMMAND + 0x78u);
    pxs_saved_write_context8 = PXS_WORD(PXS_VR_WRITE_CONTEXT + 8u);
}

static void pxs_restore_vr_context(void)
{
    for (z62_u32 attempt = 0; attempt < 50u && !pxs_bus_idle(); ++attempt) pxs_sleep(10);
    if (!PXS_WORD(PXS_BODY_VR_PENDING) &&
        PXS_WORD(PXS_BODY_VR_CALLBACK) == (z62_u32)(__UINTPTR_TYPE__)pxs_read_complete)
        PXS_WORD(PXS_BODY_VR_CALLBACK) = 0;
    PXS_WORD(PXS_BODY_VR_STATE + 0x28u) = pxs_saved_state28;
    PXS_WORD(PXS_VR_COMMAND + 0x78u) = pxs_saved_command78;
    PXS_WORD(PXS_VR_WRITE_CONTEXT + 8u) = pxs_saved_write_context8;
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
}

static void pxs_snapshot_d2(void)
{
    pxs_d2_valid = 0;
    if (PXS_WORD(PXS_VR_D2_CACHE) != 1) return;
    pxs_d2_selection[0] = PXS_BYTE(PXS_VR_D2_CACHE + 4u);
    pxs_d2_selection[1] = PXS_BYTE(PXS_VR_D2_CACHE + 5u);
    pxs_d2_flags = PXS_BYTE(PXS_VR_D2_CACHE + 0x0cu);
    pxs_d2_valid = pxs_d2_selection[0] >= 1 && pxs_d2_selection[0] <= 3;
}

static z62_u32 pxs_restore_d2(void)
{
    if (!pxs_d2_valid) return 0xffffffffu;
    for (z62_u32 attempt = 0; attempt < 50u && !pxs_bus_idle(); ++attempt) pxs_sleep(10);
    PXS_CALL(PXS_FN_D2_CLEAR, void, z62_u32, z62_u32)(0x0au, 0x80u);
    return PXS_CALL(PXS_FN_D2_RESTORE, z62_u32, const unsigned char *, z62_u32, void *)(
        pxs_d2_selection, pxs_d2_flags, 0);
}

static z62_u32 pxs_property(z62_u32 id)
{
    return PXS_CALL(PXS_FN_GET_PROPERTY, z62_u32, z62_u32)(id);
}

static int pxs_set_property(z62_u32 id, z62_u32 value)
{
    z62_u32 result = PXS_CALL(PXS_FN_SET_PROPERTY, z62_u32, z62_u32, z62_u32)(id, value);
    return result == 0 && pxs_property(id) == value;
}

static z62_u32 pxs_release_done(z62_u32 event, z62_u32 a, z62_u32 b, z62_u32 c)
{
    (void)a;
    (void)b;
    (void)c;
    pxs_release_event = event;
    __atomic_add_fetch(&pxs_release_callbacks, 1u, __ATOMIC_ACQ_REL);
    return 0;
}

static z62_u32 pxs_capture_release(void)
{
    static const z62_u32 settings[5] = {0x100u, 0, 0, 1, 1};
    __atomic_store_n(&pxs_release_callbacks, 0u, __ATOMIC_RELAXED);
    pxs_release_event = 0;
    return PXS_CALL(PXS_FN_RELEASE, z62_u32, const z62_u32 *,
                    z62_u32 (*)(z62_u32, z62_u32, z62_u32, z62_u32))(
        settings, pxs_release_done);
}

static int pxs_live_view(void)
{
    if (PXS_WORD(PXS_SHOOTING_MODE) != 0u) return 0;
    if (PXS_BYTE(PXS_APP_CURRENT) != 0u || PXS_WORD(PXS_APP_ROOTS) != PXS_LIVE_APP) return 0;
    if (PXS_WORD(PXS_MENU_REQUEST)) return 0;
    unsigned menu = PXS_BYTE(PXS_MENU_TASK_STATE);
    unsigned playback = PXS_BYTE(PXS_PLAYBACK_TASK_STATE);
    if ((menu >= 1u && menu <= 3u) || (playback >= 1u && playback <= 3u)) return 0;
    if (PXS_BYTE(PXS_DISPLAY_SNAPSHOT + 0x1a6u)) return 0;
    unsigned snapshot = PXS_BYTE(PXS_DISPLAY_SNAPSHOT);
    if (snapshot != 0u) {
        if ((snapshot != 2u && snapshot != 5u) ||
            PXS_BYTE(PXS_DISPLAY_SNAPSHOT + 0x19eu)) return 0;
    }
    if (PXS_BYTE(PXS_DISPLAY_SCENE) != 0u) return 0;
    if (!(PXS_WORD(PXS_DISPLAY_OUTPUTS) & 1u) || !PXS_WORD(PXS_DISPLAY_ACTIVE)) return 0;
    return 1;
}

struct pxs_saved_properties {
    z62_u32 ids[6], values[6];
    z62_u32 count, changed;
    int vr_enabled;
};

static int pxs_prepare_capture(struct pxs_saved_properties *saved, z62_u32 format)
{
    saved->count = 0;
    saved->changed = 0;
    saved->vr_enabled = 0;
    const z62_u32 ids[5] = {
        PXS_PROP_RAW_DEPTH, PXS_PROP_RAW_COMPRESSION, PXS_PROP_SILENT,
        PXS_PROP_SELF_TIMER, PXS_PROP_RELEASE_MODE,
    };
    for (z62_u32 i = 0; i < 5u; ++i) {
        saved->ids[i] = ids[i];
        saved->values[i] = pxs_property(ids[i]);
    }
    z62_u32 targets[5] = {1u, 0u, 1u, 0u, 0u};
    if (format == Z62_PIXEL_SHIFT_FORMAT_CAMERA) {
        targets[0] = saved->values[0];
        targets[1] = saved->values[1];
    } else if (format == Z62_PIXEL_SHIFT_FORMAT_LOSSLESS) {
        targets[1] = 1u;
    }
    if (pxs_property(PXS_PROP_VR_MODE) == 0u) {
        saved->vr_enabled = 1;
        saved->ids[5] = PXS_PROP_VR_MODE;
        saved->values[5] = 0u;
    }
    for (z62_u32 i = 0; i < 5u; ++i) {
        if (saved->values[i] == targets[i]) continue;
        if (!pxs_set_property(saved->ids[i], targets[i])) goto fail;
        saved->changed |= 1u << i;
    }
    if (saved->vr_enabled) {
        if (!pxs_set_property(PXS_PROP_VR_MODE, 1u)) goto fail;
        pxs_sleep(250);
    }
    if (pxs_property(PXS_PROP_VR_EFFECTIVE) == 0u) goto fail;
    return 1;
fail:
    if (saved->vr_enabled && saved->values[5] != pxs_property(PXS_PROP_VR_MODE))
        pxs_set_property(PXS_PROP_VR_MODE, saved->values[5]);
    for (z62_u32 i = 5u; i-- > 0u;)
        if (saved->changed & (1u << i))
            pxs_set_property(saved->ids[i], saved->values[i]);
    return 0;
}

static void pxs_restore_properties(struct pxs_saved_properties *saved)
{
    if (saved->vr_enabled) {
        for (z62_u32 attempt = 0; attempt < 20u && !pxs_bus_idle(); ++attempt) pxs_sleep(50);
        if (pxs_property(PXS_PROP_VR_MODE) == 1u)
            pxs_set_property(PXS_PROP_VR_MODE, saved->values[5]);
    }
    for (z62_u32 i = 5u; i-- > 0u;)
        if (saved->changed & (1u << i))
            pxs_set_property(saved->ids[i], saved->values[i]);
}

#if Z62_PIXEL_SHIFT_WAIT_LEGACY
static int pxs_capture_idle(void)
{
    return PXS_BYTE(PXS_CAPTURE_PHASE) == 2u &&
           !PXS_BYTE(PXS_CAPTURE_BUSY1) &&
           !PXS_BYTE(PXS_CAPTURE_FLAG8) &&
           !PXS_BYTE(PXS_CAPTURE_FLAG9) &&
           !PXS_BYTE(PXS_CAPTURE_FLAG15) &&
           !PXS_WORD(PXS_CAPTURE_WORD4C) &&
           !PXS_WORD(PXS_CAPTURE_WORD50);
}

static z62_u32 pxs_new_nef_size(z62_u32 base_b, z62_u32 base_a)
{
    z62_u32 id_b = pxn_card_newest(1u);
    z62_u32 id_a = pxn_card_newest(0u);
    z62_u32 id = 0;
    if (id_b && id_b != base_b) id = id_b;
    else if (id_a && id_a != base_a) id = id_a;
    if (!id) return 0;
    char path[96];
    for (z62_u32 attempt = 0; attempt < 3u; ++attempt) {
        if (pxn_nef_path(id, path)) break;
        if (attempt == 2u) return 0;
        pxs_sleep(20);
    }
    z62_u32 file[10];
    if (!pxn_open(file, path)) return 0;
    z62_u32 size = file[6];
    pxn_close(file);
    return size;
}
#endif

static int pxs_wait_capture_done(z62_u32 gap_ms, z62_u32 base_b, z62_u32 base_a)
{
    for (z62_u32 attempt = 0; attempt < 30u; ++attempt) {
        if (__atomic_load_n(&pxs_release_callbacks, __ATOMIC_ACQUIRE)) break;
        pxs_sleep(100);
    }
    PXS_DIAG(10u,0xffffffffu,0u,0,0,pxs_release_callbacks,pxs_release_event);
    if (!__atomic_load_n(&pxs_release_callbacks, __ATOMIC_ACQUIRE)) {
        PXS_DIAG(11u,0xffffffffu,0u,0,0,pxs_release_event,0u);
        return 0;
    }
#if Z62_PIXEL_SHIFT_WAIT_LEGACY
    (void)gap_ms;
    z62_u32 last_size = 0, stable = 0, file_ok = 0;
    for (z62_u32 attempt = 0; attempt < 1500u; ++attempt) {
        if (__atomic_load_n(&pxs_cancel, __ATOMIC_ACQUIRE)) return 0;
        if ((attempt % 5u) == 0u) {
            z62_u32 size = pxs_new_nef_size(base_b, base_a);
            if (size >= PXS_NEF_MIN_BYTES) {
                if (size == last_size) {
                    if (++stable >= 2u) file_ok = 1;
                } else {
                    last_size = size;
                    stable = 1;
                }
            } else {
                last_size = 0;
                stable = 0;
            }
            if (file_ok && pxs_capture_idle() &&
                !PXS_WORD(PXS_BODY_VR_STATE + 0x20u) &&
                pxs_bus_idle()) {
                PXS_DIAG(11u,0xffffffffu,0u,1,0,last_size,attempt);
                return 1;
            }
        }
        pxs_sleep(20);
    }
    PXS_DIAG(11u,0xffffffffu,0u,0,0,last_size,0u);
    return 0;
#else
    (void)base_b;
    (void)base_a;
#if Z62_PIXEL_SHIFT_WAIT_PROBE
    z62_u32 wait_ms = gap_ms ? gap_ms : 1000u;
#else
    z62_u32 wait_ms = gap_ms > 3000u ? gap_ms : 3000u;
#endif
    pxs_sleep(wait_ms);
    PXS_DIAG(11u,0xffffffffu,0u,1,0,wait_ms,0u);
    return 1;
#endif
}

static z62_u32 pxs_cal_checksum(const unsigned char *data)
{
    z62_u32 value = 0x9e3779b9u;
    for (z62_u32 i = 0; i < Z62_PIXEL_SHIFT_CAL_BYTES / 4u; ++i) {
        if (i == 3u) continue;
        value = ((value << 5) | (value >> 27)) ^ pxn_u32(data + 4u * i);
    }
    return value;
}

static int pxs_cal_read_path(const char *path)
{
    z62_u32 file[10];
    for (z62_u32 i = 0; i < 10u; ++i) file[i] = 0;
    PXS_CALL(0x104d67a5u, void, z62_u32 *, const char *)(file, path);
    if (PXS_CALL(0x104d67a9u, z62_u32, z62_u32 *, z62_u32, z62_u32)(file, 0, 0) != PXN_OK)
        return 0;
    z62_u32 actual = 0;
    struct pxn_request request = {1, pxs_cal_file, Z62_PIXEL_SHIFT_CAL_BYTES};
    PXS_CALL(0x1034bde9u, void, void *, z62_u32)(pxs_cal_file, Z62_PIXEL_SHIFT_CAL_BYTES);
    z62_u32 result = PXS_CALL(0x104d6927u, z62_u32, z62_u32 *, void *, z62_u32, z62_u32 *)(
        file, &request, Z62_PIXEL_SHIFT_CAL_BYTES, &actual);
    PXS_CALL(0x1034bde9u, void, void *, z62_u32)(pxs_cal_file, Z62_PIXEL_SHIFT_CAL_BYTES);
    int ok = file[6] == Z62_PIXEL_SHIFT_CAL_BYTES && file[7] == 0 &&
             result == PXN_OK && actual == Z62_PIXEL_SHIFT_CAL_BYTES;
    pxn_close(file);
    return ok;
}

static void pxs_load_calibration(z62_u32 shots)
{
    for (z62_u32 i = 0; i < Z62_PIXEL_SHIFT_MAX_SHOTS; ++i) {
        pxs_cal_dx[i] = 0;
        pxs_cal_dy[i] = 0;
    }
    pxs_cal_shots = 0;
    if (shots != 4u && shots != Z62_PIXEL_SHIFT_MAX_SHOTS) return;
    if (!pxs_cal_read_path("B:\\Z62PXCAL.BIN") &&
        !pxs_cal_read_path("A:\\Z62PXCAL.BIN")) return;
    if (pxn_u32(pxs_cal_file) != Z62_PIXEL_SHIFT_CAL_MAGIC ||
        pxn_u32(pxs_cal_file + 4u) != Z62_PIXEL_SHIFT_CAL_VERSION ||
        pxn_u32(pxs_cal_file + 12u) != pxs_cal_checksum(pxs_cal_file)) return;
    z62_u32 mask = pxn_u32(pxs_cal_file + 8u);
    if (!(mask & (shots == 4u ? 1u : 2u))) return;
    z62_u32 dx_at = shots == 4u ? 16u : 32u;
    z62_u32 dy_at = shots == 4u ? 24u : 64u;
    for (z62_u32 i = 0; i < shots; ++i) {
        pxs_cal_dx[i] = (signed short)pxn_u16(pxs_cal_file + dx_at + 2u * i);
        pxs_cal_dy[i] = (signed short)pxn_u16(pxs_cal_file + dy_at + 2u * i);
    }
    pxs_cal_dx[0] = 0;
    pxs_cal_dy[0] = 0;
    pxs_cal_shots = shots;
}

static z62_u32 pxs_ticks_now(void)
{
    return PXS_WORD(0x04266008u);
}


static int pxs_wait_gap(z62_u32 started, z62_u32 gap_ms)
{
    if (!gap_ms) return 1;
    z62_u32 limit = gap_ms * 48000u;
    while ((z62_u32)(pxs_ticks_now() - started) < limit) {
        if (__atomic_load_n(&pxs_cancel, __ATOMIC_ACQUIRE)) return 0;
        pxs_sleep(20);
    }
    return 1;
}

static void pxs_target(z62_u32 shot, z62_u32 shots, int *x, int *y)
{
    static const unsigned char corners[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
    const unsigned char *coarse = corners[shot & 3u];
    const unsigned char *phase = corners[shots >= 16u ? (shot >> 2) & 3u : 0u];
    *x = Z62_PIXEL_SHIFT_D7_X * coarse[0] +
         phase[0] * (Z62_PIXEL_SHIFT_HALF_X - coarse[0]);
    *y = Z62_PIXEL_SHIFT_D7_Y * coarse[1] +
         phase[1] * Z62_PIXEL_SHIFT_HALF_Y;
    if (pxs_cal_shots == shots && shot < Z62_PIXEL_SHIFT_MAX_SHOTS) {
        int dx = pxs_cal_dx[shot], dy = pxs_cal_dy[shot];
        if (dx > 8) dx = 8; else if (dx < -8) dx = -8;
        if (dy > 8) dy = 8; else if (dy < -8) dy = -8;
        *x += dx;
        *y += dy;
    }
}

static int pxs_run_sequence(void)
{
    struct pxs_saved_properties saved;
    z62_u32 shots = __atomic_load_n(&pxs_shots, __ATOMIC_ACQUIRE);
    if (shots != 4u && shots != Z62_PIXEL_SHIFT_MAX_SHOTS) return 0;
    if (!pxs_vr_queue_ready()) return 0;
    pxs_load_calibration(shots);
    z62_u32 gap_ms = pxs_gap_ms();
    z62_u32 frame_started = 0;
    z62_u32 base_b = pxn_card_newest(1u);
    z62_u32 base_a = pxn_card_newest(0u);
    pxs_snapshot_vr_context();
    pxs_snapshot_d2();
    z62_u32 format = __atomic_load_n(&pxs_format, __ATOMIC_ACQUIRE);
    if (!pxs_prepare_capture(&saved, format)) {
        pxs_restore_vr_context();
        return 0;
    }
    int ok = 1, cancelled = 0;
    z62_u32 captured = 0;
    static const unsigned char center_payload[10] = {0, 0, 0, 0, 0, 16, 16, 0, 0, 2};
    unsigned char center[PXS_VR_TELEMETRY_BYTES];
    if (pxs_send_position_retry(center_payload)) ok = 0;
    if (ok && !pxs_wait_position(0, 0, 0, center)) ok = 0;
    for (z62_u32 shot = 0; ok && shot < shots; ++shot) {
        if (__atomic_load_n(&pxs_cancel, __ATOMIC_ACQUIRE)) {
            cancelled = 1;
            break;
        }
        if (shot && !pxs_wait_gap(frame_started, gap_ms)) {
            cancelled = 1;
            break;
        }
#if Z62_PIXEL_SHIFT_WAIT_LEGACY
        z62_u32 shot_base_b = pxn_card_newest(1u);
        z62_u32 shot_base_a = pxn_card_newest(0u);
#else
        z62_u32 shot_base_b = 0, shot_base_a = 0;
#endif
        int x, y;
        z62_u32 grid = shots == Z62_PIXEL_SHIFT_MAX_SHOTS ? pxn_grid_index(shot) : shot;
        pxs_target(grid, shots, &x, &y);
        PXS_DIAG(1u,shot,grid,x,y,0u,0u);
        unsigned char payload[10];
        pxs_make_payload(payload, x, y);
        z62_u32 send_status=pxs_send_position_retry(payload);
        PXS_DIAG(2u,shot,grid,x,y,send_status,pxs_ticks_now());
        if (send_status) {
            ok = 0;
            break;
        }
        int settled=pxs_wait_position(center, -4 * x, -4 * y, 0);
        PXS_DIAG(3u,shot,grid,x,y,(z62_u32)settled,pxs_ticks_now());
        if (!settled) {
            ok = 0;
            break;
        }
        frame_started = pxs_ticks_now();
        z62_u32 release_status=pxs_capture_release();
        PXS_DIAG(4u,shot,grid,x,y,release_status,pxs_ticks_now());
        if (release_status) {
            ok = 0;
            break;
        }
        int done=pxs_wait_capture_done(gap_ms, shot_base_b, shot_base_a);
        PXS_DIAG(5u,shot,grid,x,y,(z62_u32)done,pxs_ticks_now());
        if (!done) {
            ok = 0;
            break;
        }
        ++captured;
    }
    if (__atomic_load_n(&pxs_cancel, __ATOMIC_ACQUIRE)) cancelled = 1;
    __atomic_store_n(&pxs_cancel, 0u, __ATOMIC_RELEASE);
    PXS_DIAG(6u,captured,0u,ok,cancelled,shots,0u);
    pxs_send_position_retry(center_payload);
    pxs_wait_position(0, 0, 0, center);
    pxs_sleep(300);
    pxs_restore_d2();
    pxs_sleep(300);
    pxs_restore_properties(&saved);
    pxs_restore_vr_context();
    PXS_DIAG(7u,captured,0u,ok,cancelled,0u,0u);
    if (ok && !cancelled && captured == shots) {
        pxs_sleep(1500);
        PXS_DIAG(8u,captured,0u,0u,0u,0u,0u);
#if Z62_PIXEL_SHIFT_DIAG
        z62_u32 tag=pxn_tag_series(base_b, base_a, shots);
        PXS_DIAG(9u,captured,0u,tag,0u,0u,0u);
#else
        pxn_tag_series(base_b, base_a, shots);
#endif
    }
    return ok;
}

static void pxs_worker(void *ignored)
{
    (void)ignored;
    z62_u32 remaining = pxs_delay_ms();
    for (;;) {
        if (PXS_STATE_ARMED != __atomic_load_n(&pxs_state, __ATOMIC_ACQUIRE)) {
            pxs_sleep(100);
            continue;
        }
        if (!pxs_live_view()) {
            remaining = pxs_delay_ms();
            pxs_sleep(100);
            continue;
        }
        if (remaining) {
            if (!pxs_live_view()) {
                remaining = pxs_delay_ms();
                pxs_sleep(100);
                continue;
            }
            pxs_sleep(100);
            remaining -= remaining >= 100u ? 100u : remaining;
            continue;
        }
        __atomic_store_n(&pxs_cancel, 0u, __ATOMIC_RELEASE);
        __atomic_store_n(&pxs_state, PXS_STATE_RUNNING, __ATOMIC_RELEASE);
        pxs_run_sequence();
        __atomic_store_n(&pxs_state, PXS_STATE_IDLE, __ATOMIC_RELEASE);
        pxs_cancel = 0;
        remaining = pxs_delay_ms();
        pxs_sleep(200);
    }
}

z62_u32 pixel_shift_state(void)
{
    return __atomic_load_n(&pxs_state, __ATOMIC_ACQUIRE);
}

z62_u32 pixel_shift_arm(z62_u32 shots, z62_u32 format)
{
    if (shots != 4u && shots != Z62_PIXEL_SHIFT_MAX_SHOTS) return 1u;
    if (format > Z62_PIXEL_SHIFT_FORMAT_LOSSLESS) return 1u;
    z62_u32 expected = PXS_STATE_IDLE;
    if (!__atomic_compare_exchange_n(&pxs_state, &expected, PXS_STATE_ARMED, 0,
                                     __ATOMIC_ACQ_REL, __ATOMIC_RELAXED)) return 1u;
    __atomic_store_n(&pxs_shots, shots, __ATOMIC_RELEASE);
    __atomic_store_n(&pxs_format, format, __ATOMIC_RELEASE);
    __atomic_store_n(&pxs_cancel, 0u, __ATOMIC_RELEASE);
    return 0u;
}

z62_u32 pixel_shift_armed_shots(void)
{
    return __atomic_load_n(&pxs_shots, __ATOMIC_ACQUIRE);
}

z62_u32 pixel_shift_shots(void)
{
    return (pxs_config_value() & 1u) ? Z62_PIXEL_SHIFT_MAX_SHOTS : 4u;
}

z62_u32 pixel_shift_format(void)
{
    z62_u32 format = (pxs_config_value() >> 1) & 3u;
    return format <= Z62_PIXEL_SHIFT_FORMAT_LOSSLESS ? format : Z62_PIXEL_SHIFT_FORMAT_CAMERA;
}

z62_u32 pixel_shift_delay_index(void)
{
    return pxs_delay_value();
}

z62_u32 pixel_shift_gap_index(void)
{
    return pxs_gap_value();
}

z62_u32 pixel_shift_set_shots(z62_u32 shots)
{
    if (shots != 4u && shots != Z62_PIXEL_SHIFT_MAX_SHOTS) return 1u;
    z62_u32 value = (pxs_config_value() & ~1u) | (shots == Z62_PIXEL_SHIFT_MAX_SHOTS ? 1u : 0u);
    return pxs_set_config_value(value);
}

z62_u32 pixel_shift_set_format(z62_u32 format)
{
    if (format > Z62_PIXEL_SHIFT_FORMAT_LOSSLESS) return 1u;
    z62_u32 value = (pxs_config_value() & ~6u) | (format << 1);
    return pxs_set_config_value(value);
}

z62_u32 pixel_shift_set_delay(z62_u32 index)
{
    if (index >= Z62_PIXEL_SHIFT_TIMING_CHOICES) return 1u;
    return pxs_set_delay_value(index);
}

z62_u32 pixel_shift_set_gap(z62_u32 index)
{
    if (index >= Z62_PIXEL_SHIFT_TIMING_CHOICES) return 1u;
    return pxs_set_gap_value(index);
}

z62_u32 pixel_shift_close_menu(void)
{
    /*
     * Stock MENU key input in menu mode maps to events 0x250/0x24b.
     * Two pairs unwind the custom child page to the menu base page and close
     * it back to live view. QEMU restored the same live-view frame as a stock
     * MENU close; camera verification is still required.
     */
    PXS_CALL(0x10450dcbu, z62_u32, z62_u32)(0x250u);
    PXS_CALL(0x10450dcbu, z62_u32, z62_u32)(0x24bu);
    PXS_CALL(0x10450dcbu, z62_u32, z62_u32)(0x250u);
    PXS_CALL(0x10450dcbu, z62_u32, z62_u32)(0x24bu);
    return 0u;
}

z62_u32 pixel_shift_cancel(void)
{
    z62_u32 state = __atomic_load_n(&pxs_state, __ATOMIC_ACQUIRE);
    if (state == PXS_STATE_ARMED)
        __atomic_store_n(&pxs_state, PXS_STATE_IDLE, __ATOMIC_RELEASE);
    else if (state == PXS_STATE_RUNNING)
        __atomic_store_n(&pxs_cancel, 1u, __ATOMIC_RELEASE);
    return 0u;
}

z62_u32 pixel_shift_install(void)
{
    if (!pxs_vr_queue_ready()) return 1u;
    const unsigned char *original = (const unsigned char *)PXS_CALL(
        0x103d655bu, z62_u32, z62_u32)(0x10005u);
    if (!original) return 2u;
    for (z62_u32 i = 0; i < sizeof(pxs_task_descriptor); ++i)
        pxs_task_descriptor[i] = original[i];
    pxs_task_descriptor[0] = 1;
    *(z62_u32 *)(pxs_task_descriptor + 8) = 8192;
    *(unsigned short *)(pxs_task_descriptor + 26) = 0;
    if (PXS_CALL(0x103debc7u, int, void *, void (*)(void *), void *)(pxs_task, pxs_worker, pxs_task_descriptor)) return 3u;
    if ((int)pxs_task[0] <= 0) return 4u;
    if (PXS_CALL(0x1035c987u, int, void *)(pxs_task)) return 5u;
    return 0u;
}

#endif
