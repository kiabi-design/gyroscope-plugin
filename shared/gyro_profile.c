#include "gyro_profile.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include <ctype.h>

// Default gain curve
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
    p->gyro_toggle_buttons = BUTTON_L3 | BUTTON_R3;

    // Activation (default R2 analog)
    p->activation_button_mask = BUTTON_R2;
    p->activation_type = 0;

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
    p->menu_buttons = BUTTON_R1 | BUTTON_LEFT;
    p->menu_select_buttons = BUTTON_TOUCHPAD;
    p->menu_back_buttons = BUTTON_OPTIONS;
    p->menu_render = 0;
}

void gyro_profile_validate(GyroProfile* p) {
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

    if (p->gain_count_h < 2) p->gain_count_h = 2;
    if (p->gain_count_h > MAX_GAIN_POINTS) p->gain_count_h = MAX_GAIN_POINTS;

    for (int i = 1; i < p->gain_count_h; i++) {
        if (p->gain_rates_h[i] <= p->gain_rates_h[i-1]) {
            p->gain_rates_h[i] = p->gain_rates_h[i-1] + 0.001f;
        }
    }
    for (int i = 0; i < p->gain_count_h; i++) {
        p->gain_values_h[i] = fmaxf(0.1f, fminf(500.0f, p->gain_values_h[i]));
    }
}

// ==================== INI Parsing (shared) ====================

typedef struct {
    char section[64];
    char key[64];
    char value[256];
} IniEntry;

static IniEntry* parse_ini_file(const char* path, int* count) {
    FILE* f = fopen(path, "r");
    if (!f) return NULL;

    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);

    char* buf = malloc(size + 1);
    fread(buf, 1, size, f);
    buf[size] = 0;
    fclose(f);

    int lines = 1;
    for (int i = 0; i < size; i++) if (buf[i] == '\n') lines++;

    IniEntry* entries = calloc(lines, sizeof(IniEntry));
    *count = 0;

    char current_section[64] = "default";
    char* line = strtok(buf, "\n");

    while (line && *count < lines) {
        while (*line && isspace(*line)) line++;
        char* end = line + strlen(line) - 1;
        while (end > line && isspace(*end)) *end-- = 0;

        if (!*line || *line == ';' || *line == '#') {
            line = strtok(NULL, "\n");
            continue;
        }

        if (*line == '[') {
            char* close = strchr(line, ']');
            if (close) {
                *close = 0;
                strncpy(current_section, line + 1, 63);
            }
        } else {
            char* eq = strchr(line, '=');
            if (eq) {
                *eq = 0;
                char* key = line;
                char* val = eq + 1;

                end = key + strlen(key) - 1;
                while (end > key && isspace(*end)) *end-- = 0;

                while (*val && isspace(*val)) val++;
                end = val + strlen(val) - 1;
                while (end > val && isspace(*end)) *end-- = 0;

                strncpy(entries[*count].section, current_section, 63);
                strncpy(entries[*count].key, key, 63);
                strncpy(entries[*count].value, val, 255);
                (*count)++;
            }
        }
        line = strtok(NULL, "\n");
    }

    free(buf);
    return entries;
}

static bool write_ini_file(const char* path, IniEntry* entries, int count) {
    FILE* f = fopen(path, "w");
    if (!f) return false;

    char current_section[64] = "";
    for (int i = 0; i < count; i++) {
        if (strcmp(entries[i].section, current_section) != 0) {
            fprintf(f, "\n[%s]\n", entries[i].section);
            strcpy(current_section, entries[i].section);
        }
        fprintf(f, "%s=%s\n", entries[i].key, entries[i].value);
    }
    fclose(f);
    return true;
}

typedef struct {
    const char* key;
    int offset;
    int type;  // 0=bool, 1=int, 2=float
} FieldMap;

static const FieldMap field_map[] = {
    {"Enabled", offsetof(GyroProfile, enabled), 0},
    {"DeadZone", offsetof(GyroProfile, dead_zone), 2},
    {"DeadZoneBias", offsetof(GyroProfile, dead_zone_bias), 1},
    {"DeadZoneBiasRampScale", offsetof(GyroProfile, dead_zone_bias_ramp_scale), 2},
    {"TriggerThreshold", offsetof(GyroProfile, trigger_threshold), 1},
    {"GyroToggleButtons", offsetof(GyroProfile, gyro_toggle_buttons), 1},
    {"ActivationButtonMask", offsetof(GyroProfile, activation_button_mask), 1},
    {"ActivationType", offsetof(GyroProfile, activation_type), 1},
    {"LowPassAlpha", offsetof(GyroProfile, lowpass_alpha), 2},
    {"DampingFactor", offsetof(GyroProfile, damping_factor), 2},
    {"SaturationStrength", offsetof(GyroProfile, saturation_strength), 2},
    {"InvertX", offsetof(GyroProfile, invert_x), 0},
    {"InvertY", offsetof(GyroProfile, invert_y), 0},
    {"YawFromZ", offsetof(GyroProfile, yaw_from_z), 0},
    {"YawTiltWeight", offsetof(GyroProfile, yaw_tilt_weight), 2},
    {"SensitivityH", offsetof(GyroProfile, sensitivity_h), 2},
    {"SensitivityV", offsetof(GyroProfile, sensitivity_v), 2},
    {"DriftCorrectionEnabled", offsetof(GyroProfile, drift_correction_enabled), 0},
    {"BiasAlpha", offsetof(GyroProfile, bias_alpha), 2},
    {"BiasMaxCorrectionStep", offsetof(GyroProfile, bias_max_correction_step), 2},
    {"BiasStationarySamples", offsetof(GyroProfile, bias_stationary_samples), 1},
    {"BiasDeltaEmaAlpha", offsetof(GyroProfile, bias_delta_ema_alpha), 2},
    {"BiasStillnessDeltaThreshold", offsetof(GyroProfile, bias_stillness_delta_threshold), 2},
    {"BiasStillnessMagnitudeThreshold", offsetof(GyroProfile, bias_stillness_magnitude_threshold), 2},
    {"BiasSettleSamples", offsetof(GyroProfile, bias_settle_samples), 1},
    {"BiasDriftAccumThreshold", offsetof(GyroProfile, bias_drift_accum_threshold), 2},
    {"BiasMaxTotalDeviation", offsetof(GyroProfile, bias_max_total_deviation), 2},
    {"FlickMagThreshold", offsetof(GyroProfile, flick_mag_threshold), 2},
    {"FlickSuppressionSamples", offsetof(GyroProfile, flick_suppression_samples), 1},
    {"FlickSuppressionDeadzoneScale", offsetof(GyroProfile, flick_suppression_deadzone_scale), 2},
    {"FlickSuppressionGainCap", offsetof(GyroProfile, flick_suppression_gain_cap), 2},
    {"StickDriftCorrectionEnabled", offsetof(GyroProfile, stick_drift_correction_enabled), 0},
    {"StickCenterAlpha", offsetof(GyroProfile, stick_center_alpha), 2},
    {"StickCenterMaxCorrectionStep", offsetof(GyroProfile, stick_center_max_correction_step), 2},
    {"StickStationarySamples", offsetof(GyroProfile, stick_stationary_samples), 1},
    {"StickDeltaEmaAlpha", offsetof(GyroProfile, stick_delta_ema_alpha), 2},
    {"StickStillnessDeltaThreshold", offsetof(GyroProfile, stick_stillness_delta_threshold), 2},
    {"StickMaxPlausibleDrift", offsetof(GyroProfile, stick_max_plausible_drift), 2},
    {"StickCenterMaxDeviation", offsetof(GyroProfile, stick_center_max_deviation), 2},
    {"MenuEnabled", offsetof(GyroProfile, menu_enabled), 0},
    {"MenuButtons", offsetof(GyroProfile, menu_buttons), 1},
    {"MenuSelectButtons", offsetof(GyroProfile, menu_select_buttons), 1},
    {"MenuBackButtons", offsetof(GyroProfile, menu_back_buttons), 1},
    {"MenuRender", offsetof(GyroProfile, menu_render), 1},
};

static const int field_count = sizeof(field_map) / sizeof(FieldMap);

static void apply_entries(GyroProfile* p, IniEntry* entries, int count, const char* section) {
    for (int i = 0; i < count; i++) {
        if (strcmp(entries[i].section, section) == 0) {
            for (int f = 0; f < field_count; f++) {
                if (strcmp(entries[i].key, field_map[f].key) == 0) {
                    void* dst = (char*)p + field_map[f].offset;
                    if (field_map[f].type == 0) {
                        *(bool*)dst = (strcmp(entries[i].value, "true") == 0 ||
                                       strcmp(entries[i].value, "1") == 0);
                    } else if (field_map[f].type == 1) {
                        *(int*)dst = atoi(entries[i].value);
                    } else if (field_map[f].type == 2) {
                        *(float*)dst = atof(entries[i].value);
                    }
                }
            }
        }
    }
}

static void apply_gain_curve(GyroProfile* p, IniEntry* entries, int count, const char* section) {
    int rate_idx = 0, val_idx = 0;
    for (int i = 0; i < count; i++) {
        if (strcmp(entries[i].section, section) == 0) {
            if (strncmp(entries[i].key, "GainRate_H", 10) == 0) {
                int idx = atoi(entries[i].key + 10);
                if (idx >= 0 && idx < MAX_GAIN_POINTS) {
                    p->gain_rates_h[idx] = atof(entries[i].value);
                    if (idx >= rate_idx) rate_idx = idx + 1;
                }
            } else if (strncmp(entries[i].key, "GainValue_H", 11) == 0) {
                int idx = atoi(entries[i].key + 11);
                if (idx >= 0 && idx < MAX_GAIN_POINTS) {
                    p->gain_values_h[idx] = atof(entries[i].value);
                    if (idx >= val_idx) val_idx = idx + 1;
                }
            }
        }
    }
    if (rate_idx > 0 || val_idx > 0) {
        p->gain_count_h = rate_idx > val_idx ? rate_idx : val_idx;
    }
}

bool gyro_profile_load(const char* ini_path, const char* title_id, GyroProfile* profile) {
    int count = 0;
    IniEntry* entries = parse_ini_file(ini_path, &count);
    if (!entries) return false;

    // Load [default]
    apply_entries(profile, entries, count, "default");
    apply_gain_curve(profile, entries, count, "default");

    // Overlay [title_id]
    if (strcmp(title_id, "default") != 0) {
        apply_entries(profile, entries, count, title_id);
        apply_gain_curve(profile, entries, count, title_id);
    }

    free(entries);
    gyro_profile_validate(profile);
    return true;
}

bool gyro_profile_save(const char* ini_path, const char* title_id, const GyroProfile* profile) {
    int count = 0;
    IniEntry* entries = parse_ini_file(ini_path, &count);
    if (!entries) {
        entries = calloc(200, sizeof(IniEntry));
        count = 0;
    }

    // Remove existing entries for this section
    for (int i = 0; i < count; i++) {
        if (strcmp(entries[i].section, title_id) == 0) {
            entries[i].key[0] = 0;
        }
    }

    // Add new entries
    for (int f = 0; f < field_count; f++) {
        if (count >= 200) break;
        IniEntry* e = &entries[count++];
        strncpy(e->section, title_id, 63);
        strncpy(e->key, field_map[f].key, 63);

        void* src = (char*)profile + field_map[f].offset;
        if (field_map[f].type == 0) {
            snprintf(e->value, 255, "%s", *(bool*)src ? "true" : "false");
        } else if (field_map[f].type == 1) {
            snprintf(e->value, 255, "%d", *(int*)src);
        } else if (field_map[f].type == 2) {
            snprintf(e->value, 255, "%.6f", *(float*)src);
        }
    }

    // Gain curve
    for (int i = 0; i < profile->gain_count_h; i++) {
        if (count >= 200) break;
        IniEntry* e = &entries[count++];
        strncpy(e->section, title_id, 63);
        snprintf(e->key, 63, "GainRate_H%d", i);
        snprintf(e->value, 255, "%.6f", profile->gain_rates_h[i]);
    }
    for (int i = 0; i < profile->gain_count_h; i++) {
        if (count >= 200) break;
        IniEntry* e = &entries[count++];
        strncpy(e->section, title_id, 63);
        snprintf(e->key, 63, "GainValue_H%d", i);
        snprintf(e->value, 255, "%.6f", profile->gain_values_h[i]);
    }

    // Compact
    int write_idx = 0;
    for (int i = 0; i < count; i++) {
        if (entries[i].key[0] != 0) {
            if (write_idx != i) entries[write_idx] = entries[i];
            write_idx++;
        }
    }
    count = write_idx;

    bool ok = write_ini_file(ini_path, entries, count);
    free(entries);
    return ok;
}