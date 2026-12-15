#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "config_ui.h"

#ifdef __cplusplus
extern "C" {
#endif

// Load profile from INI file (section = title_id or "default")
bool ini_load(const char* path, const char* section, GyroProfile* profile);

// Save profile to INI file
bool ini_save(const char* path, const char* section, const GyroProfile* profile);

// Add/update a title-specific section
bool ini_add_title_section(const char* path, const char* title_id, const GyroProfile* profile);

// Check if title section exists
bool ini_has_title_section(const char* path, const char* title_id);

#ifdef __cplusplus
}
#endif