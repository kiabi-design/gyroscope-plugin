#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct GameInfo {
    char title_id[16];
    char title[128];
    char icon_path[256];
    bool has_gyro_config;
    void* icon_texture;  // GNM texture handle
} GameInfo;

typedef struct GameList {
    GameInfo* games;
    int count;
    int capacity;
    int selected;
} GameList;

// Scan /user/home/*/ for installed games
bool game_list_scan(GameList* list);

// Free game list resources
void game_list_free(GameList* list);

// Get game by index
GameInfo* game_list_get(GameList* list, int index);

// Check if game has gyro config
bool game_list_has_config(GameList* list, const char* title_id);

#ifdef __cplusplus
}
#endif