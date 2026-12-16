#include "gyro_preview.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <kernel.h>
#include <pad.h>

// Internal state matching plugin's gyro.c
static struct {
    float g_bias[3];
    float g_drift_acc[3];
    int g_stationary_timer;
    int g_settle_timer;
    int g_flick_suppress_timer;
    float g_flick_dir_yaw, g_flick_dir_pitch;
    float g_float_stick[2];
    float g_stick_center[2];
    int g_stick_stationary_timer;
    float g_stick_drift_acc[2];
    bool g_calibrated;
    int g_calib_samples;
    float g_calib_acc[3];
    float g_calibrated_bias[3];
    int g_drift_fail_consecutive;
} g_state;

#define CALIB_SAMPLE_COUNT 500
#define FLICK_REVERSAL_DOT -0.5f
#define DRIFT_FAIL_FLASH_SAMPLES 60
#define BIAS_LOG_INTERVAL 60

static float gain_lookup(float rate, const GyroProfile* p) {
    if (rate <= p->gain_rates_h[0]) return p->gain_values_h[0];
    for (int i = 1; i < p->gain_count_h; i++) {
        if (rate <= p->gain_rates_h[i]) {
            float t = (rate - p->gain_rates_h[i-1]) / (p->gain_rates_h[i] - p->gain_rates_h[i-1]);
            return p->gain_values_h[i-1] + t * (p->gain_values_h[i] - p->gain_values_h[i-1]);
        }
    }
    return p->gain_values_h[p->gain_count_h - 1];
}

static void process_vector(float yaw, float pitch, const GyroProfile* p, float* out_x, float* out_y) {
    float mag = sqrtf(yaw * yaw + pitch * pitch);
    float dir_x = (mag > 0.0001f) ? yaw / mag : 0;
    float dir_y = (mag > 0.0001f) ? pitch / mag : 0;

    // Flick detection
    bool is_flick = mag >= p->flick_mag_threshold;
    bool is_reversal = false;
    if (g_state.g_flick_suppress_timer > 0) {
        float dot = dir_x * g_state.g_flick_dir_yaw + dir_y * g_state.g_flick_dir_pitch;
        is_reversal = dot < FLICK_REVERSAL_DOT;
    }
    if (is_flick && !is_reversal) {
        g_state.g_flick_suppress_timer = p->flick_suppression_samples;
        g_state.g_flick_dir_yaw = dir_x;
        g_state.g_flick_dir_pitch = dir_y;
    }
    bool cooling_down = g_state.g_flick_suppress_timer > 0;
    if (cooling_down) g_state.g_flick_suppress_timer--;

    // Effective dead zone
    float eff_dz = p->dead_zone;
    float gain_cap = 1e9f;
    if (cooling_down) {
        eff_dz *= p->flick_suppression_deadzone_scale;
        gain_cap = p->flick_suppression_gain_cap;
    }

    // Dead zone with hysteresis
    float enter_dz = eff_dz * 0.9f;
    float exit_dz = eff_dz * 1.2f;
    static bool was_in_dz = true;
    bool in_dz = mag < (was_in_dz ? enter_dz : exit_dz);
    was_in_dz = in_dz;
    if (in_dz) mag = 0;

    // Gain
    float gain = gain_lookup(mag, p);
    if (gain > gain_cap) gain = gain_cap;
    float out_mag = mag * gain;

    // Saturation
    out_mag = tanhf((out_mag / 128.0f) * p->saturation_strength) * 128.0f;

    // Dead zone bias ramp
    if (out_mag > 0 && p->dead_zone_bias > 0 && p->dead_zone_bias_ramp_scale > 1.0f) {
        float ramp_end = eff_dz * p->dead_zone_bias_ramp_scale;
        float t = (mag - eff_dz) / (ramp_end - eff_dz);
        t = fmaxf(0, fminf(1, t));
        float bias_floor = p->dead_zone_bias * t;
        if (out_mag < bias_floor) out_mag = bias_floor;
    }

    // Sensitivity
    out_mag *= p->sensitivity_h;  // simplified

    // EMA/Damping
    if (mag > 0) {
        g_state.g_float_stick[0] += p->lowpass_alpha * (out_mag * dir_x - g_state.g_float_stick[0]);
        g_state.g_float_stick[1] += p->lowpass_alpha * (out_mag * dir_y - g_state.g_float_stick[1]);
    } else {
        g_state.g_float_stick[0] += (0 - g_state.g_float_stick[0]) * p->damping_factor;
        g_state.g_float_stick[1] += (0 - g_state.g_float_stick[1]) * p->damping_factor;
    }

    *out_x = g_state.g_float_stick[0];
    *out_y = g_state.g_float_stick[1];
}

void gyro_preview_init(GyroPreviewState* state) {
    memset(state, 0, sizeof(GyroPreviewState));
    memset(&g_state, 0, sizeof(g_state));
    g_state.g_stick_center[0] = 128;
    g_state.g_stick_center[1] = 128;
    g_state.g_calibrated_bias[0] = g_state.g_calibrated_bias[1] = g_state.g_calibrated_bias[2] = 0;
}

void gyro_preview_shutdown(GyroPreviewState* state) {
    (void)state;
}

void gyro_preview_update(GyroPreviewState* state, const GyroProfile* profile, float dt) {
    (void)dt;

    // Read DS4 gyro
    ScePadData pad;
    scePadReadState(0, &pad);

    // Raw gyro (rad/s) - DS4 returns in some units, convert
    state->raw[0] = pad.angularVelocity[0] * 0.001f;  // pitch
    state->raw[1] = pad.angularVelocity[1] * 0.001f;  // yaw
    state->raw[2] = pad.angularVelocity[2] * 0.001f;  // roll

    // NaN/Inf check
    for (int i = 0; i < 3; i++) {
        if (isnan(state->raw[i]) || isinf(state->raw[i])) state->raw[i] = 0;
    }

    // Calibration
    if (!g_state.g_calibrated) {
        for (int i = 0; i < 3; i++) {
            g_state.g_calib_acc[i] += state->raw[i];
        }
        g_state.g_calib_samples++;
        if (g_state.g_calib_samples >= CALIB_SAMPLE_COUNT) {
            for (int i = 0; i < 3; i++) {
                g_state.g_bias[i] = g_state.g_calib_acc[i] / CALIB_SAMPLE_COUNT;
                g_state.g_calibrated_bias[i] = g_state.g_bias[i];
            }
            g_state.g_calibrated = true;
        }
        // During calibration, just show raw
        state->bias[0] = state->bias[1] = state->bias[2] = 0;
        state->yaw = state->pitch = 0;
        state->stick_x = state->stick_y = 128;
        state->magnitude = 0;
        state->direction = 0;
        return;
    }

    // Bias correction
    float corrected[3];
    for (int i = 0; i < 3; i++) {
        corrected[i] = state->raw[i] - g_state.g_bias[i];
        state->bias[i] = g_state.g_bias[i];
    }

    // Yaw/Pitch selection
    float yaw = profile->yaw_from_z ? corrected[2] : corrected[1];
    yaw += profile->yaw_tilt_weight * (profile->yaw_from_z ? corrected[1] : corrected[2]);
    float pitch = corrected[0];

    if (profile->invert_x) yaw = -yaw;
    if (profile->invert_y) pitch = -pitch;

    state->yaw = yaw;
    state->pitch = pitch;

    // Check if aiming (R2/L2 past threshold)
    bool aiming = pad.analogButtons[SCE_PAD_ANALOG_R2] > profile->trigger_threshold;

    // Process vector
    float out_x, out_y;
    process_vector(yaw, pitch, profile, &out_x, &out_y);

    // Apply to stick (relative to learned center)
    int stick_x = (int)(g_state.g_stick_center[0] + out_x + 0.5f);
    int stick_y = (int)(g_state.g_stick_center[1] - out_y + 0.5f);
    stick_x = stick_x < 0 ? 0 : (stick_x > 255 ? 255 : stick_x);
    stick_y = stick_y < 0 ? 0 : (stick_y > 255 ? 255 : stick_y);

    state->stick_x = stick_x;
    state->stick_y = stick_y;

    // Magnitude & direction
    state->magnitude = sqrtf(yaw * yaw + pitch * pitch);
    state->direction = atan2f(pitch, yaw) * 180.0f / 3.14159f;

    // Flick state
    state->flick_active = g_state.g_flick_suppress_timer > 0;
    state->suppression_timer = g_state.g_flick_suppress_timer;

    // Drift correction (when not aiming)
    if (!aiming && profile->drift_correction_enabled) {
        if (g_state.g_settle_timer > 0) {
            g_state.g_settle_timer--;
        } else {
            // Stillness detection
            static float delta_ema[3] = {0};
            bool still = true;
            for (int i = 0; i < 3; i++) {
                float delta = fabsf(corrected[i] - g_state.g_bias[i]);  // simplified
                delta_ema[i] += profile->bias_delta_ema_alpha * (delta - delta_ema[i]);
                if (delta_ema[i] > profile->bias_stillness_delta_threshold) still = false;
                if (fabsf(corrected[i]) > profile->bias_stillness_magnitude_threshold) still = false;
            }

            if (still) {
                g_state.g_stationary_timer++;
                for (int i = 0; i < 3; i++) {
                    g_state.g_drift_acc[i] += corrected[i];
                }

                if (g_state.g_stationary_timer >= profile->bias_stationary_samples) {
                    bool drift_ok = true;
                    for (int i = 0; i < 3; i++) {
                        float avg_err = g_state.g_drift_acc[i] / g_state.g_stationary_timer;
                        if (fabsf(avg_err) >= profile->bias_drift_accum_threshold) {
                            drift_ok = false;
                        }
                    }

                    if (drift_ok) {
                        for (int i = 0; i < 3; i++) {
                            float avg_err = g_state.g_drift_acc[i] / g_state.g_stationary_timer;
                            float step = profile->bias_alpha * avg_err;
                            step = fmaxf(-profile->bias_max_correction_step, fminf(profile->bias_max_correction_step, step));
                            float new_bias = g_state.g_bias[i] + step;
                            float max_dev = profile->bias_max_total_deviation;
                            new_bias = fmaxf(g_state.g_calibrated_bias[i] - max_dev, fminf(g_state.g_calibrated_bias[i] + max_dev, new_bias));
                            g_state.g_bias[i] = new_bias;
                        }
                        g_state.g_drift_fail_consecutive = 0;
                    } else {
                        g_state.g_drift_fail_consecutive++;
                    }

                    g_state.g_stationary_timer = 0;
                    for (int i = 0; i < 3; i++) g_state.g_drift_acc[i] = 0;
                }
            } else {
                g_state.g_stationary_timer = 0;
                for (int i = 0; i < 3; i++) g_state.g_drift_acc[i] = 0;
            }
        }
    } else {
        g_state.g_settle_timer = profile->bias_settle_samples;
    }

    // Stick drift correction (when not aiming)
    if (!aiming && profile->stick_drift_correction_enabled) {
        // Simplified - just track center
        float raw_x = pad.rightStick.x;
        float raw_y = pad.rightStick.y;

        static float stick_delta_ema[2] = {0};
        bool still = true;
        float delta_x = fabsf(raw_x - g_state.g_stick_center[0]);
        float delta_y = fabsf(raw_y - g_state.g_stick_center[1]);
        stick_delta_ema[0] += profile->stick_delta_ema_alpha * (delta_x - stick_delta_ema[0]);
        stick_delta_ema[1] += profile->stick_delta_ema_alpha * (delta_y - stick_delta_ema[1]);
        if (stick_delta_ema[0] > profile->stick_stillness_delta_threshold) still = false;
        if (stick_delta_ema[1] > profile->stick_stillness_delta_threshold) still = false;
        if (fabsf(raw_x - 128) > profile->stick_max_plausible_drift) still = false;
        if (fabsf(raw_y - 128) > profile->stick_max_plausible_drift) still = false;

        if (still) {
            g_state.g_stick_stationary_timer++;
            g_state.g_stick_drift_acc[0] += raw_x - g_state.g_stick_center[0];
            g_state.g_stick_drift_acc[1] += raw_y - g_state.g_stick_center[1];

            if (g_state.g_stick_stationary_timer >= profile->stick_stationary_samples) {
                for (int i = 0; i < 2; i++) {
                    float avg = g_state.g_stick_drift_acc[i] / g_state.g_stick_stationary_timer;
                    float step = profile->stick_center_alpha * avg;
                    step = fmaxf(-profile->stick_center_max_correction_step, fminf(profile->stick_center_max_correction_step, step));
                    float new_center = g_state.g_stick_center[i] + step;
                    float max_dev = profile->stick_center_max_deviation;
                    new_center = fmaxf(128 - max_dev, fminf(128 + max_dev, new_center));
                    g_state.g_stick_center[i] = new_center;
                }
                g_state.g_stick_stationary_timer = 0;
                g_state.g_stick_drift_acc[0] = g_state.g_stick_drift_acc[1] = 0;
            }
        } else {
            g_state.g_stick_stationary_timer = 0;
            g_state.g_stick_drift_acc[0] = g_state.g_stick_drift_acc[1] = 0;
        }
    }

    state->stick_center[0] = g_state.g_stick_center[0];
    state->stick_center[1] = g_state.g_stick_center[1];

    // Stillness flag
    state->stillness = (g_state.g_stationary_timer > 0);
    state->window_count = g_state.g_stationary_timer;
    state->bias_active = g_state.g_stationary_timer;
}