// PS4 backend for the on-screen menu (EXPERIMENTAL, opt-in via
// "MenuRender = overlay" in gyroaim.ini).
//
// How it works
// ------------
// A plugin cannot draw with the game's renderer, so this takes the simplest
// route that works in any game: it learns where the game's video-out frame
// buffers live (by hooking sceVideoOutRegisterBuffers, which every game
// calls once at start-up) and then, from a small background thread, writes
// the menu panel into the buffer that is CURRENTLY ON SCREEN (found with
// sceVideoOutGetFlipStatus). The panel is opaque and write-only, because
// frame buffers are typically write-combined memory where reads are slow.
// Every time the game flips to a fresh buffer the panel is stamped again
// within a couple of milliseconds; the game overwrites the buffer on its
// next frame, so nothing is ever corrupted permanently.
//
// Limits (be aware!)
//   * Only LINEAR 32-bit buffers (A8R8G8B8 / A8B8G8R8) are supported.
//     Many games use TILED buffers (tmode 0), and HDR games use 10-bit
//     formats; for those this backend reports "inactive" and the menu falls
//     back to notifications. Every registration is logged
//     ("overlay: buffer set ...") so unsupported cases can be diagnosed
//     from the GoldHEN log.
//   * Because the panel is stamped after the flip, it can flicker briefly
//     at the top of the screen right after each flip.
//   * Hooking sceVideoOutRegisterBuffers uses HOOK_CONTINUE (calls the real
//     function). The pad hooks in main.c avoid that on purpose because
//     those functions crashed games; if this one does too, set
//     MenuRender = notify.
#include <string.h>

#include <orbis/VideoOut.h>

#include "gyro_common.h"
#include "menu.h"
#include "overlay.h"
#include "platform.h"

#define OVERLAY_MAX_BUFFERS 16
#define OVERLAY_FORMAT_A8R8G8B8 0x80000000
#define OVERLAY_FORMAT_A8B8G8R8 0x80002200
#define OVERLAY_TMODE_LINEAR 1

typedef struct BufferInfo {
    uint32_t* addr;      // NULL = unknown / unsupported
    int width, height, pitch_px;
    bool rgba_order;
} BufferInfo;

HOOK_INIT(sceVideoOutRegisterBuffers);

static BufferInfo g_buf[OVERLAY_MAX_BUFFERS];
static volatile int g_supported = 0;
static volatile int32_t g_vo_handle = -1;
static volatile bool g_run = false;
static bool g_hooked = false;
static OrbisPthread g_thread;

bool overlay_is_active(void) {
    return g_supported > 0;
}

int32_t sceVideoOutRegisterBuffers_hook(int32_t handle, int32_t startIndex, void* const* addresses,
                                        int32_t bufferNum,
                                        const OrbisVideoOutBufferAttribute* attribute) {
    int32_t ret = HOOK_CONTINUE(sceVideoOutRegisterBuffers,
                                int32_t (*)(int32_t, int32_t, void* const*, int32_t,
                                            const OrbisVideoOutBufferAttribute*),
                                handle, startIndex, addresses, bufferNum, attribute);
    if (ret < 0 || addresses == NULL || attribute == NULL) return ret;

    bool linear = (attribute->tmode == OVERLAY_TMODE_LINEAR);
    bool fmt_ok = ((uint32_t)attribute->format == OVERLAY_FORMAT_A8R8G8B8 ||
                   (uint32_t)attribute->format == OVERLAY_FORMAT_A8B8G8R8);
    log_info("overlay: buffer set handle=%d start=%d num=%d format=0x%08x tmode=%d %ux%u pitch=%u -> %s\n",
             handle, startIndex, bufferNum, (uint32_t)attribute->format, attribute->tmode,
             attribute->width, attribute->height, attribute->pixelPitch,
             (linear && fmt_ok) ? "SUPPORTED" : "unsupported (needs linear A8R8G8B8/A8B8G8R8)");

    for (int i = 0; i < bufferNum; i++) {
        int idx = startIndex + i;
        if (idx < 0 || idx >= OVERLAY_MAX_BUFFERS) continue;
        BufferInfo* b = &g_buf[idx];
        if (linear && fmt_ok) {
            b->width = (int)attribute->width;
            b->height = (int)attribute->height;
            b->pitch_px = (int)(attribute->pixelPitch ? attribute->pixelPitch : attribute->width);
            b->rgba_order = ((uint32_t)attribute->format == OVERLAY_FORMAT_A8B8G8R8);
            b->addr = (uint32_t*)addresses[i];
        } else {
            b->addr = NULL;
        }
    }
    int n = 0;
    for (int i = 0; i < OVERLAY_MAX_BUFFERS; i++) if (g_buf[i].addr != NULL) n++;
    g_vo_handle = handle;
    g_supported = n;
    return ret;
}

static void* overlay_thread(void* arg) {
    (void)arg;
    MenuView view;
    memset(&view, 0, sizeof(view));
    uint32_t last_version = 0xFFFFFFFFu;
    uint64_t last_flip = ~0ull;
    int last_buf = -1;

    while (g_run) {
        if (menu_is_open() && g_supported > 0 && g_vo_handle >= 0) {
            OrbisVideoOutFlipStatus st;
            memset(&st, 0, sizeof(st));
            if (sceVideoOutGetFlipStatus(g_vo_handle, &st) == 0) {
                int idx = st.currentBuffer;
                uint32_t ver = menu_view_version();
                if (idx >= 0 && idx < OVERLAY_MAX_BUFFERS && g_buf[idx].addr != NULL &&
                    (st.num != last_flip || idx != last_buf || ver != last_version)) {
                    if (ver != last_version) {
                        menu_get_view(&view);
                        last_version = ver;
                    }
                    OverlaySurface s;
                    s.pixels = g_buf[idx].addr;
                    s.width = g_buf[idx].width;
                    s.height = g_buf[idx].height;
                    s.pitch_px = g_buf[idx].pitch_px;
                    s.rgba_order = g_buf[idx].rgba_order;
                    overlay_draw_menu(&s, &view, NULL, NULL, NULL, NULL);
                    last_flip = st.num;
                    last_buf = idx;
                }
            }
            sceKernelUsleep(1500);
        } else {
            last_version = 0xFFFFFFFFu;
            last_flip = ~0ull;
            last_buf = -1;
            sceKernelUsleep(20000);
        }
    }
    return NULL;
}

void overlay_init(void) {
    if (g_hooked) return;
    memset(g_buf, 0, sizeof(g_buf));
    HOOK32(sceVideoOutRegisterBuffers);
    g_hooked = true;
    g_run = true;
    if (scePthreadCreate(&g_thread, NULL, overlay_thread, NULL, "gyro_overlay") != 0) {
        log_info("overlay: failed to create render thread\n");
        g_run = false;
    }
    log_info("overlay: enabled (waiting for the game to register its frame buffers)\n");
}

void overlay_shutdown(void) {
    if (!g_hooked) return;
    g_run = false;
    scePthreadJoin(g_thread, NULL);
    UNHOOK(sceVideoOutRegisterBuffers);
    g_hooked = false;
    g_supported = 0;
}
