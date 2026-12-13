// On-screen drawing of the settings menu.
//
// overlay.c      platform independent: draws a MenuView into any 32-bit
//                pixel buffer (also used by the host-side preview/test).
// overlay_ps4.c  PS4 backend: captures the game's video-out frame buffers
//                and stamps the menu onto the buffer that is currently on
//                screen from a small background thread.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "menu.h"

typedef struct OverlaySurface {
    uint32_t* pixels;
    int width;
    int height;
    int pitch_px;       // row pitch in PIXELS (not bytes)
    bool rgba_order;    // false: word = 0xAARRGGBB (A8R8G8B8), true: 0xAABBGGRR (A8B8G8R8)
} OverlaySurface;

// Draws the menu panel (top-left). Fully opaque and write-only (never reads
// the surface), because frame buffers are often write-combined memory.
// Returns the panel rectangle via x/y/w/h if non-NULL.
void overlay_draw_menu(const OverlaySurface* surf, const MenuView* view,
                       int* x, int* y, int* w, int* h);

// ---- backend (overlay_ps4.c; stubbed in the host test) ----
// Installs the video-out hook + render thread. Call only when the user
// asked for MenuRender = overlay. Safe to call once from plugin_load.
void overlay_init(void);
void overlay_shutdown(void);
// True once at least one supported (linear, 8888) buffer was registered by
// the game. menu.c falls back to notifications while this is false.
bool overlay_is_active(void);
