// Shared button/axis definitions between plugin and app
#pragma once

#include <stdint.h>

// Button bitmasks (matching SCE_PAD_BUTTON_*)
#define SCE_PAD_BUTTON_CROSS        0x00000001
#define SCE_PAD_BUTTON_CIRCLE       0x00000002
#define SCE_PAD_BUTTON_SQUARE       0x00000004
#define SCE_PAD_BUTTON_TRIANGLE     0x00000008
#define SCE_PAD_BUTTON_L1           0x00000010
#define SCE_PAD_BUTTON_R1           0x00000020
#define SCE_PAD_BUTTON_L2           0x00000040
#define SCE_PAD_BUTTON_R2           0x00000080
#define SCE_PAD_BUTTON_L3           0x00000100
#define SCE_PAD_BUTTON_R3           0x00000200
#define SCE_PAD_BUTTON_UP           0x00000400
#define SCE_PAD_BUTTON_DOWN         0x00000800
#define SCE_PAD_BUTTON_LEFT         0x00001000
#define SCE_PAD_BUTTON_RIGHT        0x00002000
#define SCE_PAD_BUTTON_TOUCH_PAD    0x00004000
#define SCE_PAD_BUTTON_OPTIONS      0x00008000

// Analog button indices
#define SCE_PAD_ANALOG_L2           0
#define SCE_PAD_ANALOG_R2           1

// Stick axes
#define SCE_PAD_STICK_LEFT_X        0
#define SCE_PAD_STICK_LEFT_Y        1
#define SCE_PAD_STICK_RIGHT_X       2
#define SCE_PAD_STICK_RIGHT_Y       3

// Button name to mask mapping
static const struct {
    const char* name;
    uint32_t mask;
} button_name_map[] = {
    {"CROSS",        SCE_PAD_BUTTON_CROSS},
    {"CIRCLE",       SCE_PAD_BUTTON_CIRCLE},
    {"SQUARE",       SCE_PAD_BUTTON_SQUARE},
    {"TRIANGLE",     SCE_PAD_BUTTON_TRIANGLE},
    {"L1",           SCE_PAD_BUTTON_L1},
    {"R1",           SCE_PAD_BUTTON_R1},
    {"L2",           SCE_PAD_BUTTON_L2},
    {"R2",           SCE_PAD_BUTTON_R2},
    {"L3",           SCE_PAD_BUTTON_L3},
    {"R3",           SCE_PAD_BUTTON_R3},
    {"UP",           SCE_PAD_BUTTON_UP},
    {"DOWN",         SCE_PAD_BUTTON_DOWN},
    {"LEFT",         SCE_PAD_BUTTON_LEFT},
    {"RIGHT",        SCE_PAD_BUTTON_RIGHT},
    {"TOUCH_PAD",    SCE_PAD_BUTTON_TOUCH_PAD},
    {"TOUCHPAD",     SCE_PAD_BUTTON_TOUCH_PAD},
    {"OPTIONS",      SCE_PAD_BUTTON_OPTIONS},
};

// Parse space-separated button names to mask
static inline uint32_t button_names_to_mask(const char* str) {
    uint32_t mask = 0;
    char buf[128];
    strncpy(buf, str, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = 0;

    char* token = strtok(buf, " \t\n");
    while (token) {
        for (size_t i = 0; i < sizeof(button_name_map) / sizeof(button_name_map[0]); i++) {
            if (strcasecmp(token, button_name_map[i].name) == 0) {
                mask |= button_name_map[i].mask;
                break;
            }
        }
        token = strtok(NULL, " \t\n");
    }
    return mask;
}

// Convert mask to space-separated names
static inline void button_mask_to_names(uint32_t mask, char* out, size_t out_size) {
    out[0] = 0;
    bool first = true;
    for (size_t i = 0; i < sizeof(button_name_map) / sizeof(button_name_map[0]); i++) {
        if (mask & button_name_map[i].mask) {
            if (!first) strncat(out, " ", out_size - strlen(out) - 1);
            strncat(out, button_name_map[i].name, out_size - strlen(out) - 1);
            first = false;
        }
    }
}