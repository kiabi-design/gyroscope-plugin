#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Shared GyroProfile (matches plugin's shared/gyro_profile.h)
#define MAX_GAIN_POINTS 8

typedef struct GyroProfile {
    // Core
    bool enabled;
    float dead_zone;
    int dead_zone_bias;
    float dead_zone_bias_ramp_scale;
    int trigger_threshold;
    int gyro_toggle_buttons;

    // Activation button remapping
    int activation_button_mask;
    int activation_type;  // 0=analog, 1=digital

    // Gain curve
    float gain_rates_h[MAX_GAIN_POINTS];
    float gain_values_h[MAX_GAIN_POINTS];
    int gain_count_h;

    // Response shaping
    float lowpass_alpha;
    float damping_factor;
    float saturation_strength;
    bool invert_x;
    bool invert_y;
    bool yaw_from_z;
    float yaw_tilt_weight;
    float sensitivity_h;
    float sensitivity_v;

    // Drift correction
    bool drift_correction_enabled;
    float bias_alpha;
    float bias_max_correction_step;
    int bias_stationary_samples;
    float bias_delta_ema_alpha;
    float bias_stillness_delta_threshold;
    float bias_stillness_magnitude_threshold;
    int bias_settle_samples;
    float bias_drift_accum_threshold;
    float bias_max_total_deviation;

    // Flick suppression
    float flick_mag_threshold;
    int flick_suppression_samples;
    float flick_suppression_deadzone_scale;
    float flick_suppression_gain_cap;

    // Stick drift
    bool stick_drift_correction_enabled;
    float stick_center_alpha;
    float stick_center_max_correction_step;
    int stick_stationary_samples;
    float stick_delta_ema_alpha;
    float stick_stillness_delta_threshold;
    float stick_max_plausible_drift;
    float stick_center_max_deviation;

    // Menu bindings
    bool menu_enabled;
    int menu_buttons;
    int menu_select_buttons;
    int menu_back_buttons;
    int menu_render;
} GyroProfile;

// Default profile values
void gyro_profile_set_defaults(GyroProfile* profile);

// Profile validation/clamping
void gyro_profile_validate(GyroProfile* profile);

#ifdef __cplusplus
}
#endif