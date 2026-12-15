#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "config_ui.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct GyroPreviewState {
    // Raw gyro (rad/s)
    float raw[3];

    // Current bias estimate
    float bias[3];

    // Processed output
    float yaw;
    float pitch;
    int stick_x;
    int stick_y;

    // Magnitude
    float magnitude;
    float direction;  // degrees

    // Flick state
    bool flick_active;
    int suppression_timer;

    // Damping
    float damping_factor;

    // Stick center
    float stick_center[2];

    // Stillness detection
    bool stillness;
    int window_count;
    int bias_active;
} GyroPreviewState;

// Initialize preview state
void gyro_preview_init(GyroPreviewState* state);

// Update preview by reading DS4 and running gyro processing
void gyro_preview_update(GyroPreviewState* state, const GyroProfile* profile, float dt);

// Shutdown
void gyro_preview_shutdown(GyroPreviewState* state);

#ifdef __cplusplus
}
#endif