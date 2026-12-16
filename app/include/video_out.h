// Wrapper header for video_out.h - stub for CI compilation
// Defines SCE_VIDEO_OUT_* constants and structures used by the app
#ifndef VIDEO_OUT_H
#define VIDEO_OUT_H

#include <stdint.h>

// Pixel formats
#define SCE_VIDEO_OUT_PIXEL_FORMAT_A8R8G8B8     0
#define SCE_VIDEO_OUT_PIXEL_FORMAT_A8B8G8R8     1
#define SCE_VIDEO_OUT_PIXEL_FORMAT_R8G8B8A8     2
#define SCE_VIDEO_OUT_PIXEL_FORMAT_B8G8R8A8     3

// Buffer types
#define SCE_VIDEO_OUT_BUFFER_TYPE_GAME          0
#define SCE_VIDEO_OUT_BUFFER_TYPE_SYSTEM        1

// Scan modes
#define SCE_VIDEO_OUT_SCAN_MODE_PROGRESSIVE     0
#define SCE_VIDEO_OUT_SCAN_MODE_INTERLACED      1

// Flip modes
#define SCE_VIDEO_OUT_FLIP_MODE_VSYNC           0
#define SCE_VIDEO_OUT_FLIP_MODE_FREERUN         1

// Buffer attribute structure
typedef struct SceVideoOutBufferAttribute {
    uint32_t format;
    uint32_t type;
    uint32_t width;
    uint32_t height;
    uint32_t scanMode;
    uint32_t aspectRatio;
    uint32_t reserved[2];
} SceVideoOutBufferAttribute;

// Buffer structure
typedef struct SceVideoOutBuffer {
    SceVideoOutBufferAttribute attribute;
    void* address;
    uint32_t pitch;
    uint32_t reserved[3];
} SceVideoOutBuffer;

// Flip status structure
typedef struct SceVideoOutFlipStatus {
    uint32_t currentBuffer;
    uint32_t flipCount;
    uint32_t reserved[2];
} SceVideoOutFlipStatus;

// Function declarations (stubs for CI)
#ifdef __cplusplus
extern "C" {
#endif

int sceVideoOutOpen(uint32_t bus, uint32_t index, uint32_t config);
int sceVideoOutClose(int handle);
int sceVideoOutSetFlipRate(int handle, uint32_t flipRate);
int sceVideoOutRegisterBuffers(int handle, const SceVideoOutBuffer* buffers, uint32_t count, uint32_t flipMode, uint32_t* bufferId);
int sceVideoOutFlip(int handle, uint32_t bufferId, SceVideoOutFlipStatus* status);
int sceVideoOutGetFlipStatus(int handle, SceVideoOutFlipStatus* status);
int sceVideoOutWaitVblank(int handle);

#ifdef __cplusplus
}
#endif

#endif // VIDEO_OUT_H