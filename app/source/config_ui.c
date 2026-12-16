#include "config_ui.h"
#include "pad.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdbool.h>
#include <stdint.h>

// Default gain curve (matches plugin)
static const float kDefaultGainRates[] = {
    0.02f, 0.05f, 0.15f, 0.40f, 1.00f, 10.0f, 30.0f, 100.0f
};
static const float kDefaultGainValues[] = {
    140.0f, 100.0f, 70.0f, 50.0f, 35.0f, 25.0f, 20.0f, 18.0f
};
static const int kDefaultGainCount = 8;

void gyro_profile_set_defaults(GyroProfile* p) {
    memset(p, 0, sizeof(GyroProfile));

    // Core
    p->enabled = true;
    p->dead_zone = 0.02f;
    p->dead_zone_bias = 20;
    p->dead_zone_bias_ramp_scale = 4.0f;
    p->trigger_threshold = 250;
    p->gyro_toggle_buttons = SCE_PAD_BUTTON_L3 | SCE_PAD_BUTTON_R3;

    // Activation (default R2 analog)
    p->activation_button_mask = SCE_PAD_BUTTON_R2;
    p->activation_type = 0;  // analog

    // Gain curve
    memcpy(p->gain_rates_h, kDefaultGainRates, sizeof(kDefaultGainRates));
    memcpy(p->gain_values_h, kDefaultGainValues, sizeof(kDefaultGainValues));
    p->gain_count_h = kDefaultGainCount;

    // Response
    p->lowpass_alpha = 0.5f;
    p->damping_factor = 0.12f;
    p->saturation_strength = 2.0f;
    p->invert_x = false;
    p->invert_y = false;
    p->yaw_from_z = false;
    p->yaw_tilt_weight = 0.0f;
    p->sensitivity_h = 1.0f;
    p->sensitivity_v = 1.0f;

    // Drift correction
    p->drift_correction_enabled = true;
    p->bias_alpha = 0.01f;
    p->bias_max_correction_step = 0.05f;
    p->bias_stationary_samples = 60;
    p->bias_delta_ema_alpha = 0.2f;
    p->bias_stillness_delta_threshold = 0.01f;
    p->bias_stillness_magnitude_threshold = 0.20f;
    p->bias_settle_samples = 50;
    p->bias_drift_accum_threshold = 0.01f;
    p->bias_max_total_deviation = 0.10f;

    // Flick
    p->flick_mag_threshold = 1.00f;
    p->flick_suppression_samples = 12;
    p->flick_suppression_deadzone_scale = 5.0f;
    p->flick_suppression_gain_cap = 30.0f;

    // Stick drift
    p->stick_drift_correction_enabled = true;
    p->stick_center_alpha = 0.01f;
    p->stick_center_max_correction_step = 0.5f;
    p->stick_stationary_samples = 60;
    p->stick_delta_ema_alpha = 0.2f;
    p->stick_stillness_delta_threshold = 1.0f;
    p->stick_max_plausible_drift = 30.0f;
    p->stick_center_max_deviation = 40.0f;

    // Menu
    p->menu_enabled = true;
    p->menu_buttons = SCE_PAD_BUTTON_R1 | SCE_PAD_BUTTON_LEFT;
    p->menu_select_buttons = SCE_PAD_BUTTON_TOUCH_PAD;
    p->menu_back_buttons = SCE_PAD_BUTTON_OPTIONS;
    p->menu_render = 0;  // notify
}

void gyro_profile_validate(GyroProfile* p) {
    // Clamp values to valid ranges
    p->dead_zone = fmaxf(0.0f, fminf(0.5f, p->dead_zone));
    p->dead_zone_bias = (int)fmaxf(0, fminf(127, p->dead_zone_bias));
    p->dead_zone_bias_ramp_scale = fmaxf(1.001f, p->dead_zone_bias_ramp_scale);
    p->trigger_threshold = (int)fmaxf(1, fminf(255, p->trigger_threshold));

    p->lowpass_alpha = fmaxf(0.01f, fminf(1.0f, p->lowpass_alpha));
    p->damping_factor = fmaxf(0.0f, fminf(1.0f, p->damping_factor));
    p->saturation_strength = fmaxf(0.1f, fminf(10.0f, p->saturation_strength));
    p->yaw_tilt_weight = fmaxf(0.0f, fminf(1.0f, p->yaw_tilt_weight));
    p->sensitivity_h = fmaxf(0.01f, fminf(10.0f, p->sensitivity_h));
    p->sensitivity_v = fmaxf(0.01f, fminf(10.0f, p->sensitivity_v));

    p->bias_alpha = fmaxf(0.0001f, fminf(0.5f, p->bias_alpha));
    p->bias_max_correction_step = fmaxf(0.001f, fminf(1.0f, p->bias_max_correction_step));
    p->bias_stationary_samples = (int)fmaxf(1, fminf(1000, p->bias_stationary_samples));
    p->bias_delta_ema_alpha = fmaxf(0.01f, fminf(1.0f, p->bias_delta_ema_alpha));
    p->bias_stillness_delta_threshold = fmaxf(0.0001f, fminf(1.0f, p->bias_stillness_delta_threshold));
    p->bias_stillness_magnitude_threshold = fmaxf(0.01f, fminf(2.0f, p->bias_stillness_magnitude_threshold));
    p->bias_settle_samples = (int)fmaxf(0, fminf(1000, p->bias_settle_samples));
    p->bias_drift_accum_threshold = fmaxf(0.0001f, fminf(0.5f, p->bias_drift_accum_threshold));
    p->bias_max_total_deviation = fmaxf(0.001f, fminf(1.0f, p->bias_max_total_deviation));

    p->flick_mag_threshold = fmaxf(0.01f, fminf(10.0f, p->flick_mag_threshold));
    p->flick_suppression_samples = (int)fmaxf(0, fminf(60, p->flick_suppression_samples));
    p->flick_suppression_deadzone_scale = fmaxf(1.0f, fminf(50.0f, p->flick_suppression_deadzone_scale));
    p->flick_suppression_gain_cap = fmaxf(1.0f, fminf(200.0f, p->flick_suppression_gain_cap));

    p->stick_center_alpha = fmaxf(0.0001f, fminf(0.5f, p->stick_center_alpha));
    p->stick_center_max_correction_step = fmaxf(0.01f, fminf(10.0f, p->stick_center_max_correction_step));
    p->stick_stationary_samples = (int)fmaxf(1, fminf(1000, p->stick_stationary_samples));
    p->stick_delta_ema_alpha = fmaxf(0.01f, fminf(1.0f, p->stick_delta_ema_alpha));
    p->stick_stillness_delta_threshold = fmaxf(0.01f, fminf(50.0f, p->stick_stillness_delta_threshold));
    p->stick_max_plausible_drift = fmaxf(1.0f, fminf(200.0f, p->stick_max_plausible_drift));
    p->stick_center_max_deviation = fmaxf(1.0f, fminf(200.0f, p->stick_center_max_deviation));

    // Gain curve validation
    if (p->gain_count_h < 2) p->gain_count_h = 2;
    if (p->gain_count_h > MAX_GAIN_POINTS) p->gain_count_h = MAX_GAIN_POINTS;

    // Ensure rates are strictly increasing
    for (int i = 1; i < p->gain_count_h; i++) {
        if (p->gain_rates_h[i] <= p->gain_rates_h[i-1]) {
            p->gain_rates_h[i] = p->gain_rates_h[i-1] + 0.001f;
        }
    }
    // Clamp values
    for (int i = 0; i < p->gain_count_h; i++) {
        p->gain_values_h[i] = fmaxf(0.1f, fminf(500.0f, p->gain_values_h[i]));
    }
}