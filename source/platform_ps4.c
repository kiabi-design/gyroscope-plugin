// Real PS4 implementation of the platform_*() hooks declared in
// platform.h. Kept in its own translation unit (rather than inline in
// gyro.c / menu.c) so those files have zero PS4-specific includes and can
// be compiled unmodified into the macOS tuning harness (see
// SDL/examples/input/07-gyro-aim-tuner), which supplies its own
// platform_*() functions instead of linking this file.
#include <string.h>

#include "gyro_common.h"  // pulls in GoldHEN Common.h -> <orbis/libkernel.h>
#include "pad.h"
#include "platform.h"

void platform_set_lightbar(int32_t handle, uint8_t r, uint8_t g, uint8_t b) {
    ScePadColor color;
    color.r = r;
    color.g = g;
    color.b = b;
    color.reserve = 0;
    scePadSetLightBar(handle, &color);
}

uint32_t platform_time_ms(void) {
    return (uint32_t)(sceKernelGetProcessTime() / 1000ULL);
}

// Same mechanism the OpenOrbis samples / GoldHEN plugins use for toasts:
// sceKernelSendNotificationRequest() with a plain NotificationRequest.
void platform_notify(const char* message) {
    OrbisNotificationRequest req;
    memset(&req, 0, sizeof(req));
    req.type = NotificationRequest;
    req.useIconImageUri = 1;
    req.targetId = -1;
    strncpy(req.message, message, sizeof(req.message) - 1);
    strcpy(req.iconUri, "cxml://psnotification/tex_icon_system");
    sceKernelSendNotificationRequest(0, &req, sizeof(req), 0);
}
