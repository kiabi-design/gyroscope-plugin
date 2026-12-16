#include "game_list.h"
#include "gnmx_init.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#include <kernel.h>
#include <stdbool.h>
#include <stdint.h>

// Param.sfo parsing (simplified)
static bool parse_param_sfo(const char* path, char* title, int title_len) {
    FILE* f = fopen(path, "rb");
    if (!f) return false;

    // SFO header
    char magic[4];
    fread(magic, 1, 4, f);
    if (memcmp(magic, "\x00PSF", 4) != 0) {
        fclose(f);
        return false;
    }

    uint32_t version, key_ofs, val_ofs, count;
    fread(&version, 4, 1, f);
    fread(&key_ofs, 4, 1, f);
    fread(&val_ofs, 4, 1, f);
    fread(&count, 4, 1, f);

    // Read index table
    for (uint32_t i = 0; i < count; i++) {
        uint16_t key_off, fmt;
        uint32_t val_len, val_max, val_off;
        fread(&key_off, 2, 1, f);
        fread(&fmt, 2, 1, f);
        fread(&val_len, 4, 1, f);
        fread(&val_max, 4, 1, f);
        fread(&val_off, 4, 1, f);

        // Read key name
        long pos = ftell(f);
        fseek(f, key_ofs + key_off, SEEK_SET);
        char key[64];
        fread(key, 1, 63, f);
        key[63] = 0;
        fseek(f, pos, SEEK_SET);

        if (strcmp(key, "TITLE") == 0) {
            fseek(f, val_ofs + val_off, SEEK_SET);
            fread(title, 1, title_len - 1, f);
            title[title_len - 1] = 0;
            fclose(f);
            return true;
        }
    }

    fclose(f);
    return false;
}

// Load icon0.png as texture (stub - real impl uses libpng or PS4 PNG decoder)
static void* load_icon_texture(GnmxContext* ctx, const char* path) {
    // Stub - would use libpng to decode and upload to GNM
    (void)ctx; (void)path;
    return NULL;
}

bool game_list_scan(GameList* list) {
    if (!list) return false;

    // Initialize
    if (!list->games) {
        list->capacity = 32;
        list->games = (GameInfo*)calloc(list->capacity, sizeof(GameInfo));
    }
    list->count = 0;
    list->selected = -1;

    // Scan /user/home/*/
    DIR* home_dir = opendir("/user/home");
    if (!home_dir) return false;

    struct dirent* entry;
    while ((entry = readdir(home_dir)) != NULL) {
        if (entry->d_name[0] == '.') continue;

        char user_path[512];
        snprintf(user_path, sizeof(user_path), "/user/home/%s", entry->d_name);

        DIR* user_dir = opendir(user_path);
        if (!user_dir) continue;

        struct dirent* title_entry;
        while ((title_entry = readdir(user_dir)) != NULL) {
            if (title_entry->d_name[0] == '.') continue;

            // Check if it's a title ID (CUSAxxxxx format)
            if (strlen(title_entry->d_name) < 9) continue;
            if (strncmp(title_entry->d_name, "CUSA", 4) != 0 &&
                strncmp(title_entry->d_name, "NPXX", 4) != 0) continue;

            char title_path[512];
            snprintf(title_path, sizeof(title_path), "%s/%s", user_path, title_entry->d_name);

            struct stat st;
            if (stat(title_path, &st) != 0 || !S_ISDIR(st.st_mode)) continue;

            // Read param.sfo
            char param_path[512];
            snprintf(param_path, sizeof(param_path), "%s/sce_sys/param.sfo", title_path);

            char title[128] = "";
            if (!parse_param_sfo(param_path, title, sizeof(title))) {
                strncpy(title, title_entry->d_name, sizeof(title) - 1);
            }

            // Check for icon0.png
            char icon_path[512];
            snprintf(icon_path, sizeof(icon_path), "%s/sce_sys/icon0.png", title_path);
            bool has_icon = (access(icon_path, F_OK) == 0);

            // Check if gyro config exists
            char ini_path[512];
            snprintf(ini_path, sizeof(ini_path), "/data/GoldHEN/gyroaim.ini");
            bool has_config = false;
            // Would check ini_has_title_section here

            // Resize if needed
            if (list->count >= list->capacity) {
                list->capacity *= 2;
                list->games = (GameInfo*)realloc(list->games, list->capacity * sizeof(GameInfo));
            }

            GameInfo* g = &list->games[list->count++];
            strncpy(g->title_id, title_entry->d_name, 15);
            strncpy(g->title, title, 127);
            strncpy(g->icon_path, has_icon ? icon_path : "", 255);
            g->has_gyro_config = has_config;
            g->icon_texture = NULL;  // Would load texture here
        }
        closedir(user_dir);
    }
    closedir(home_dir);

    // Select first game if any
    if (list->count > 0) list->selected = 0;

    return true;
}

void game_list_free(GameList* list) {
    if (list->games) {
        for (int i = 0; i < list->count; i++) {
            if (list->games[i].icon_texture) {
                // Destroy texture
            }
        }
        free(list->games);
        list->games = NULL;
    }
    list->count = 0;
    list->capacity = 0;
    list->selected = -1;
}

GameInfo* game_list_get(GameList* list, int index) {
    if (index >= 0 && index < list->count) {
        return &list->games[index];
    }
    return NULL;
}

bool game_list_has_config(GameList* list, const char* title_id) {
    for (int i = 0; i < list->count; i++) {
        if (strcmp(list->games[i].title_id, title_id) == 0) {
            return list->games[i].has_gyro_config;
        }
    }
    return false;
}