// Wrapper header for pad.h - stub for CI compilation
// Defines SCE_PAD_BUTTON_* constants used by the app
#ifndef PAD_H
#define PAD_H

#include <stdint.h>

// Button bitmasks (matching PS4 SDK definitions)
#define SCE_PAD_BUTTON_SELECT        (1u << 0)
#define SCE_PAD_BUTTON_L3            (1u << 1)
#define SCE_PAD_BUTTON_R3            (1u << 2)
#define SCE_PAD_BUTTON_START         (1u << 3)
#define SCE_PAD_BUTTON_UP            (1u << 4)
#define SCE_PAD_BUTTON_RIGHT         (1u << 5)
#define SCE_PAD_BUTTON_DOWN          (1u << 6)
#define SCE_PAD_BUTTON_LEFT          (1u << 7)
#define SCE_PAD_BUTTON_L2            (1u << 8)
#define SCE_PAD_BUTTON_R2            (1u << 9)
#define SCE_PAD_BUTTON_L1            (1u << 10)
#define SCE_PAD_BUTTON_R1            (1u << 11)
#define SCE_PAD_BUTTON_TRIANGLE      (1u << 12)
#define SCE_PAD_BUTTON_CIRCLE        (1u << 13)
#define SCE_PAD_BUTTON_CROSS         (1u << 14)
#define SCE_PAD_BUTTON_SQUARE        (1u << 15)
#define SCE_PAD_BUTTON_PS            (1u << 16)
#define SCE_PAD_BUTTON_TOUCH_PAD     (1u << 17)
#define SCE_PAD_BUTTON_OPTIONS       SCE_PAD_BUTTON_START  // Alias

// Analog button indices
#define SCE_PAD_ANALOG_LEFT_X        0
#define SCE_PAD_ANALOG_LEFT_Y        1
#define SCE_PAD_ANALOG_RIGHT_X       2
#define SCE_PAD_ANALOG_RIGHT_Y       3
#define SCE_PAD_ANALOG_L2            4
#define SCE_PAD_ANALOG_R2            5
#define SCE_PAD_ANALOG_L1            6
#define SCE_PAD_ANALOG_R1            7
#define SCE_PAD_ANALOG_TRIANGLE      8
#define SCE_PAD_ANALOG_CIRCLE        9
#define SCE_PAD_ANALOG_CROSS         10
#define SCE_PAD_ANALOG_SQUARE        11

// ScePadData structure (matching PS4 SDK)
typedef struct ScePadStick {
    uint8_t x;
    uint8_t y;
} ScePadStick;

typedef struct ScePadTouch {
    uint8_t active;
    uint16_t x;
    uint16_t y;
    uint8_t reserved[6];
} ScePadTouch;

typedef struct ScePadData {
    uint32_t buttons;
    ScePadStick leftStick;
    ScePadStick rightStick;
    uint8_t  analogButtons[12];
    int16_t  angularVelocity[3];
    int16_t  acceleration[3];
    uint8_t  connected;
    ScePadTouch touch[2];
    uint8_t  reserved[7];
} ScePadData;

// Function declarations (stubs for CI)
#ifdef __cplusplus
extern "C" {
#endif

int scePadInit(void);
int scePadOpen(uint32_t port, uint32_t handle, uint32_t timeout, void* params);
int scePadRead(uint32_t port, ScePadData* data, int count);
int scePadReadState(uint32_t port, ScePadData* data);
int scePadReadExt(uint32_t port, ScePadData* data, int count);
int scePadReadStateExt(uint32_t port, ScePadData* data);
int scePadClose(uint32_t handle);
int scePadSetLightBar(uint32_t handle, uint8_t r, uint8_t g, uint8_t b);

#ifdef __cplusplus
}
#endif

#endif // PAD_H