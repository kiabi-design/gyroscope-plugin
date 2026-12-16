#include "ini_rw.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <stddef.h>

// Simple INI parser - section/key/value
typedef struct {
    char section[64];
    char key[64];
    char value[256];
} IniEntry;

static IniEntry* parse_ini(const char* path, int* count) {
    FILE* f = fopen(path, "r");
    if (!f) return NULL;

    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);

    char* buf = (char*)malloc(size + 1);
    fread(buf, 1, size, f);
    buf[size] = 0;
    fclose(f);

    // Count lines
    int lines = 1;
    for (int i = 0; i < size; i++) if (buf[i] == '\n') lines++;

    IniEntry* entries = (IniEntry*)calloc(lines, sizeof(IniEntry));
    *count = 0;

    char current_section[64] = "default";
    char* line = strtok(buf, "\n");

    while (line && *count < lines) {
        // Trim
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

                // Trim key
                end = key + strlen(key) - 1;
                while (end > key && isspace(*end)) *end-- = 0;

                // Trim value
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

static bool write_ini(const char* path, IniEntry* entries, int count) {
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

// Field mapping for GyroProfile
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

bool ini_load(const char* path, const char* section, GyroProfile* profile) {
    int count = 0;
    IniEntry* entries = parse_ini(path, &count);
    if (!entries) return false;

    // First load [default]
    for (int i = 0; i < count; i++) {
        if (strcmp(entries[i].section, "default") == 0) {
            for (int f = 0; f < field_count; f++) {
                if (strcmp(entries[i].key, field_map[f].key) == 0) {
                    void* dst = (char*)profile + field_map[f].offset;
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

    // Then overlay [section] if different from default
    if (strcmp(section, "default") != 0) {
        for (int i = 0; i < count; i++) {
            if (strcmp(entries[i].section, section) == 0) {
                for (int f = 0; f < field_count; f++) {
                    if (strcmp(entries[i].key, field_map[f].key) == 0) {
                        void* dst = (char*)profile + field_map[f].offset;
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

    // Gain curve arrays (special handling)
    // Parse GainRates_H and GainValues_H from default section
    int rate_idx = 0, val_idx = 0;
    for (int i = 0; i < count; i++) {
        if (strcmp(entries[i].section, "default") == 0) {
            if (strncmp(entries[i].key, "GainRate_H", 10) == 0) {
                int idx = atoi(entries[i].key + 10);
                if (idx >= 0 && idx < MAX_GAIN_POINTS) {
                    profile->gain_rates_h[idx] = atof(entries[i].value);
                    if (idx >= rate_idx) rate_idx = idx + 1;
                }
            } else if (strncmp(entries[i].key, "GainValue_H", 11) == 0) {
                int idx = atoi(entries[i].key + 11);
                if (idx >= 0 && idx < MAX_GAIN_POINTS) {
                    profile->gain_values_h[idx] = atof(entries[i].value);
                    if (idx >= val_idx) val_idx = idx + 1;
                }
            }
        }
    }
    profile->gain_count_h = rate_idx > val_idx ? rate_idx : val_idx;
    if (profile->gain_count_h == 0) profile->gain_count_h = 8;

    // Overlay title section gain curves
    if (strcmp(section, "default") != 0) {
        rate_idx = 0; val_idx = 0;
        for (int i = 0; i < count; i++) {
            if (strcmp(entries[i].section, section) == 0) {
                if (strncmp(entries[i].key, "GainRate_H", 10) == 0) {
                    int idx = atoi(entries[i].key + 10);
                    if (idx >= 0 && idx < MAX_GAIN_POINTS) {
                        profile->gain_rates_h[idx] = atof(entries[i].value);
                        if (idx >= rate_idx) rate_idx = idx + 1;
                    }
                } else if (strncmp(entries[i].key, "GainValue_H", 11) == 0) {
                    int idx = atoi(entries[i].key + 11);
                    if (idx >= 0 && idx < MAX_GAIN_POINTS) {
                        profile->gain_values_h[idx] = atof(entries[i].value);
                        if (idx >= val_idx) val_idx = idx + 1;
                    }
                }
            }
        }
        if (rate_idx > 0 || val_idx > 0) {
            profile->gain_count_h = rate_idx > val_idx ? rate_idx : val_idx;
        }
    }

    free(entries);
    return true;
}

bool ini_save(const char* path, const char* section, const GyroProfile* profile) {
    // Read existing to preserve other sections
    int count = 0;
    IniEntry* entries = parse_ini(path, &count);
    if (!entries) {
        entries = (IniEntry*)calloc(200, sizeof(IniEntry));
        count = 0;
    }

    // Update/remove entries for this section
    // First, mark entries in this section for removal
    for (int i = 0; i < count; i++) {
        if (strcmp(entries[i].section, section) == 0) {
            entries[i].key[0] = 0;  // Mark for removal
        }
    }

    // Add new entries for this section
    for (int f = 0; f < field_count; f++) {
        if (count >= 200) break;
        IniEntry* e = &entries[count++];
        strncpy(e->section, section, 63);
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

    // Gain curve arrays
    for (int i = 0; i < profile->gain_count_h; i++) {
        if (count >= 200) break;
        IniEntry* e = &entries[count++];
        strncpy(e->section, section, 63);
        snprintf(e->key, 63, "GainRate_H%d", i);
        snprintf(e->value, 255, "%.6f", profile->gain_rates_h[i]);
    }
    for (int i = 0; i < profile->gain_count_h; i++) {
        if (count >= 200) break;
        IniEntry* e = &entries[count++];
        strncpy(e->section, section, 63);
        snprintf(e->key, 63, "GainValue_H%d", i);
        snprintf(e->value, 255, "%.6f", profile->gain_values_h[i]);
    }

    // Compact entries (remove marked)
    int write_idx = 0;
    for (int i = 0; i < count; i++) {
        if (entries[i].key[0] != 0) {
            if (write_idx != i) entries[write_idx] = entries[i];
            write_idx++;
        }
    }
    count = write_idx;

    bool ok = write_ini(path, entries, count);
    free(entries);
    return ok;
}

bool ini_add_title_section(const char* path, const char* title_id, const GyroProfile* profile) {
    return ini_save(path, title_id, profile);
}

bool ini_has_title_section(const char* path, const char* title_id) {
    int count = 0;
    IniEntry* entries = parse_ini(path, &count);
    if (!entries) return false;

    for (int i = 0; i < count; i++) {
        if (strcmp(entries[i].section, title_id) == 0) {
            free(entries);
            return true;
        }
    }
    free(entries);
    return false;
}