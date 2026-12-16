#include "gnmx_init.h"
#include "ui.h"
#include "font.h"
#include "config_ui.h"
#include "ini_rw.h"
#include "gyro_preview.h"
#include "game_list.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <kernel.h>
#include <libsysmodule.h>
#include <pad.h>
#include <video_out.h>

// Screen dimensions
#define SCREEN_W 1280
#define SCREEN_H 720

// Config path
#define CONFIG_PATH "/data/GoldHEN/gyroaim.ini"

// Tab indices
enum {
    TAB_GENERAL = 0,
    TAB_RESPONSE,
    TAB_DRIFT,
    TAB_FLICK,
    TAB_STICK,
    TAB_BINDINGS,
    TAB_GAMES,
    TAB_PREVIEW,
    TAB_COUNT
};

const char* tab_names[TAB_COUNT] = {
    "General", "Response", "Drift", "Flick",
    "Stick", "Bindings", "Games", "Preview"
};

// Global state
GnmxContext g_gnmx;
FontAtlas g_font;
UIContext g_ui;
GyroProfile g_profile;
GyroPreviewState g_preview;
GameList g_games;

int g_current_tab = TAB_GENERAL;
bool g_unsaved_changes = false;
bool g_show_button_picker = false;
int g_button_picker_target = 0;  // Which combo editor opened picker
bool g_running = true;

// Button definitions for picker
const char* button_names[] = {
    "CROSS", "CIRCLE", "SQUARE", "TRIANGLE",
    "L1", "R1", "L2", "R2", "L3", "R3",
    "UP", "DOWN", "LEFT", "RIGHT",
    "TOUCHPAD", "OPTIONS"
};
const int button_masks[] = {
    SCE_PAD_BUTTON_CROSS, SCE_PAD_BUTTON_CIRCLE, SCE_PAD_BUTTON_SQUARE, SCE_PAD_BUTTON_TRIANGLE,
    SCE_PAD_BUTTON_L1, SCE_PAD_BUTTON_R1, SCE_PAD_BUTTON_L2, SCE_PAD_BUTTON_R2,
    SCE_PAD_BUTTON_L3, SCE_PAD_BUTTON_R3,
    SCE_PAD_BUTTON_UP, SCE_PAD_BUTTON_DOWN, SCE_PAD_BUTTON_LEFT, SCE_PAD_BUTTON_RIGHT,
    SCE_PAD_BUTTON_TOUCH_PAD, SCE_PAD_BUTTON_OPTIONS
};
const int button_count = 16;

int selected_button_mask = 0;

// Forward declarations
void read_pad_input(UIInput* input);
void render_general_tab();
void render_response_tab();
void render_drift_tab();
void render_flick_tab();
void render_stick_tab();
void render_bindings_tab();
void render_games_tab();
void render_preview_tab();
void render_button_picker();
void save_config();
void load_config();

int main(int argc, char* argv[]) {
    (void)argc; (void)argv;

    // Initialize system modules
    sceSysmoduleLoadModule(SCE_SYSMODULE_PAD);
    sceSysmoduleLoadModule(SCE_SYSMODULE_VIDEO_OUT);

    // Initialize GNMX
    if (!gnmx_init(&g_gnmx, SCREEN_W, SCREEN_H)) {
        printf("Failed to initialize GNMX\n");
        return -1;
    }

    // Initialize font (use embedded default if TTF not found)
    if (!font_init(&g_font, "/app/assets/Inter-Regular.ttf", 24.0f, 512, 512)) {
        printf("Warning: Could not load TTF font, using fallback\n");
        // Font init will create a white placeholder texture
    }

    // Initialize UI
    gnmx_begin_frame(&g_gnmx);
    ui_init(&g_ui, gnmx_get_cmd_buffer(&g_gnmx), &g_font, SCREEN_W, SCREEN_H);
    ui_style_dark(&g_ui.style);
    gnmx_end_frame(&g_gnmx);

    // Load config
    load_config();

    // Initialize gyro preview
    gyro_preview_init(&g_preview);

    // Scan for games
    game_list_scan(&g_games);

    // Main loop
    uint64_t last_time = sceKernelGetProcessTime();

    while (g_running) {
        uint64_t current_time = sceKernelGetProcessTime();
        float dt = (current_time - last_time) / 1000000.0f;  // microseconds to seconds
        last_time = current_time;

        // Begin frame
        gnmx_begin_frame(&g_gnmx);
        void* cmd = gnmx_get_cmd_buffer(&g_gnmx);

        // Read input
        UIInput input = {};
        read_pad_input(&input);

        // Update UI
        ui_begin(&g_ui, &input, dt);

        // Handle quit (Options button)
        if (input.btn_options && input.prev && !input.prev->btn_options) {
            if (g_unsaved_changes) {
                // Show confirmation dialog (simplified - just quit for now)
            }
            g_running = false;
        }

        // Tab bar
        g_current_tab = ui_tab_bar(&g_ui, tab_names, TAB_COUNT, g_current_tab);

        // Render current tab
        switch (g_current_tab) {
            case TAB_GENERAL: render_general_tab(); break;
            case TAB_RESPONSE: render_response_tab(); break;
            case TAB_DRIFT: render_drift_tab(); break;
            case TAB_FLICK: render_flick_tab(); break;
            case TAB_STICK: render_stick_tab(); break;
            case TAB_BINDINGS: render_bindings_tab(); break;
            case TAB_GAMES: render_games_tab(); break;
            case TAB_PREVIEW: render_preview_tab(); break;
        }

        // Render button picker modal if open
        if (g_show_button_picker) {
            render_button_picker();
        }

        // Status bar
        UIRect status_rect = {0, SCREEN_H - 28, SCREEN_W, 28};
        ui_panel_begin(&g_ui, NULL, status_rect);
        ui_label(&g_ui, "Gyro Aim Config");
        // Right-aligned status
        ui_layout_pop(&g_ui);
        ui_panel_end(&g_ui);

        ui_end(&g_ui);

        // Update gyro preview
        gyro_preview_update(&g_preview, &g_profile, dt);

        // End frame
        gnmx_end_frame(&g_gnmx);
    }

    // Cleanup
    game_list_free(&g_games);
    gyro_preview_shutdown(&g_preview);
    font_shutdown(&g_font);
    gnmx_shutdown(&g_gnmx);

    sceSysmoduleUnloadModule(SCE_SYSMODULE_VIDEO_OUT);
    sceSysmoduleUnloadModule(SCE_SYSMODULE_PAD);

    return 0;
}

void read_pad_input(UIInput* input) {
    // Copy previous state for edge detection
    static UIInput prev_input = {0};
    input->prev = &prev_input;
    prev_input->btn_up = input->btn_up;
    prev_input->btn_down = input->btn_down;
    prev_input->btn_left = input->btn_left;
    prev_input->btn_right = input->btn_right;
    prev_input->btn_cross = input->btn_cross;
    prev_input->btn_circle = input->btn_circle;
    prev_input->btn_square = input->btn_square;
    prev_input->btn_triangle = input->btn_triangle;
    prev_input->btn_l1 = input->btn_l1;
    prev_input->btn_r1 = input->btn_r1;
    prev_input->btn_l2 = input->btn_l2;
    prev_input->btn_r2 = input->btn_r2;
    prev_input->btn_l3 = input->btn_l3;
    prev_input->btn_r3 = input->btn_r3;
    prev_input->btn_touchpad = input->btn_touchpad;
    prev_input->btn_options = input->btn_options;
    prev_input->lx = input->lx;
    prev_input->ly = input->ly;
    prev_input->rx = input->rx;
    prev_input->ry = input->ry;
    prev_input->l2_analog = input->l2_analog;
    prev_input->r2_analog = input->r2_analog;
    prev_input->touch_x = input->touch_x;
    prev_input->touch_y = input->touch_y;
    prev_input->touch_active = input->touch_active;
    memset(input, 0, sizeof(UIInput));

    // Read DS4 state
    ScePadData pad_data;
    int32_t handle = 0;
    scePadReadState(handle, &pad_data);

    // Digital buttons
    input->btn_cross = (pad_data.buttons & SCE_PAD_BUTTON_CROSS) != 0;
    input->btn_circle = (pad_data.buttons & SCE_PAD_BUTTON_CIRCLE) != 0;
    input->btn_square = (pad_data.buttons & SCE_PAD_BUTTON_SQUARE) != 0;
    input->btn_triangle = (pad_data.buttons & SCE_PAD_BUTTON_TRIANGLE) != 0;
    input->btn_l1 = (pad_data.buttons & SCE_PAD_BUTTON_L1) != 0;
    input->btn_r1 = (pad_data.buttons & SCE_PAD_BUTTON_R1) != 0;
    input->btn_l2 = (pad_data.buttons & SCE_PAD_BUTTON_L2) != 0;
    input->btn_r2 = (pad_data.buttons & SCE_PAD_BUTTON_R2) != 0;
    input->btn_l3 = (pad_data.buttons & SCE_PAD_BUTTON_L3) != 0;
    input->btn_r3 = (pad_data.buttons & SCE_PAD_BUTTON_R3) != 0;
    input->btn_touchpad = (pad_data.buttons & SCE_PAD_BUTTON_TOUCH_PAD) != 0;
    input->btn_options = (pad_data.buttons & SCE_PAD_BUTTON_OPTIONS) != 0;
    input->btn_up = (pad_data.buttons & SCE_PAD_BUTTON_UP) != 0;
    input->btn_down = (pad_data.buttons & SCE_PAD_BUTTON_DOWN) != 0;
    input->btn_left = (pad_data.buttons & SCE_PAD_BUTTON_LEFT) != 0;
    input->btn_right = (pad_data.buttons & SCE_PAD_BUTTON_RIGHT) != 0;

    // Analog sticks (normalized -1 to 1)
    input->lx = (pad_data.leftStick.x - 128) / 128.0f;
    input->ly = (pad_data.leftStick.y - 128) / 128.0f;
    input->rx = (pad_data.rightStick.x - 128) / 128.0f;
    input->ry = (pad_data.rightStick.y - 128) / 128.0f;

    // Analog triggers (0 to 1)
    input->l2_analog = pad_data.analogButtons[SCE_PAD_ANALOG_L2] / 255.0f;
    input->r2_analog = pad_data.analogButtons[SCE_PAD_ANALOG_R2] / 255.0f;

    // Touchpad (simplified - first touch)
    if (pad_data.touch[0].active) {
        input->touch_active = true;
        input->touch_x = pad_data.touch[0].x * (1280.0f / 1920.0f);
        input->touch_y = pad_data.touch[0].y * (720.0f / 1080.0f);
    }

    // Restore previous for edge detection
    // Note: we already copied at start, but need to preserve prev buttons
    // This is simplified - real impl would track prev properly
}

void load_config() {
    if (!ini_load(CONFIG_PATH, "default", &g_profile)) {
        // Use defaults
        gyro_profile_set_defaults(&g_profile);
    }
    g_unsaved_changes = false;
}

void save_config() {
    if (ini_save(CONFIG_PATH, "default", &g_profile)) {
        g_unsaved_changes = false;
    }
}

void mark_unsaved() {
    g_unsaved_changes = true;
}

// ==================== TAB RENDERERS ====================

void render_general_tab() {
    UIRect panel = {16, 60, 400, 640};
    ui_panel_begin(&g_ui, "General", panel);

    ui_section(&g_ui, "Core Settings");
    ui_toggle(&g_ui, "Enabled", &g_profile.enabled);
    ui_slider_int(&g_ui, "Trigger Threshold", &g_profile.trigger_threshold, 1, 255);

    ui_section(&g_ui, "Activation Button");
    const char* act_buttons[] = {"L2", "R2", "R1", "L1", "CROSS", "CIRCLE", "SQUARE", "TRIANGLE", "L3", "R3"};
    int act_idx = 0;
    // Map current mask to index (simplified)
    ui_combo(&g_ui, "Button", act_buttons, 10, &act_idx);

    const char* act_modes[] = {"Analog", "Digital"};
    int act_mode = g_profile.activation_type;
    ui_combo(&g_ui, "Mode", act_modes, 2, &act_mode);
    if (act_mode != g_profile.activation_type) {
        g_profile.activation_type = act_mode;
        mark_unsaved();
    }

    ui_section(&g_ui, "Toggle Combo");
    ui_button_combo_editor(&g_ui, "Disable Gyro", &g_profile.gyro_toggle_buttons, NULL);

    ui_spacing(&g_ui, 20);
    if (ui_button(&g_ui, "Save Config", 0)) save_config();
    if (ui_button(&g_ui, "Reload Config", 0)) load_config();

    ui_panel_end(&g_ui);
}

void render_response_tab() {
    UIRect panel = {16, 60, 400, 640};
    ui_panel_begin(&g_ui, "Response", panel);

    ui_section(&g_ui, "Gain Curve");
    ui_gain_curve_editor(&g_ui, "Gain (Yaw)",
                         g_profile.gain_rates_h, g_profile.gain_values_h, &g_profile.gain_count_h, MAX_GAIN_POINTS);

    ui_section(&g_ui, "Response Shaping");
    ui_slider_float(&g_ui, "Sensitivity H", &g_profile.sensitivity_h, 0.05f, 5.0f, "%.2f");
    ui_slider_float(&g_ui, "Sensitivity V", &g_profile.sensitivity_v, 0.05f, 5.0f, "%.2f");
    ui_slider_float(&g_ui, "Dead Zone", &g_profile.dead_zone, 0.0f, 0.2f, "%.3f");
    ui_slider_int(&g_ui, "Dead Zone Bias", &g_profile.dead_zone_bias, 0, 60);
    ui_slider_float(&g_ui, "Bias Ramp Scale", &g_profile.dead_zone_bias_ramp_scale, 1.0f, 10.0f, "%.1f");
    ui_slider_float(&g_ui, "Smoothing (LowPass)", &g_profile.lowpass_alpha, 0.05f, 1.0f, "%.2f");
    ui_slider_float(&g_ui, "Damping", &g_profile.damping_factor, 0.0f, 1.0f, "%.2f");
    ui_slider_float(&g_ui, "Saturation", &g_profile.saturation_strength, 0.5f, 8.0f, "%.2f");

    ui_section(&g_ui, "Axis Options");
    ui_toggle(&g_ui, "Invert X", &g_profile.invert_x);
    ui_toggle(&g_ui, "Invert Y", &g_profile.invert_y);
    ui_toggle(&g_ui, "Yaw from Z", &g_profile.yaw_from_z);
    ui_slider_float(&g_ui, "Yaw Tilt Weight", &g_profile.yaw_tilt_weight, 0.0f, 1.0f, "%.2f");

    ui_panel_end(&g_ui);
}

void render_drift_tab() {
    UIRect panel = {16, 60, 400, 640};
    ui_panel_begin(&g_ui, "Gyro Drift Correction", panel);

    ui_toggle(&g_ui, "Enabled", &g_profile.drift_correction_enabled);
    ui_slider_float(&g_ui, "Bias Alpha", &g_profile.bias_alpha, 0.001f, 0.1f, "%.3f");
    ui_slider_float(&g_ui, "Max Step", &g_profile.bias_max_correction_step, 0.01f, 0.2f, "%.2f");
    ui_slider_int(&g_ui, "Stationary Samples", &g_profile.bias_stationary_samples, 10, 200);
    ui_slider_float(&g_ui, "Stillness Delta Thresh", &g_profile.bias_stillness_delta_threshold, 0.001f, 0.05f, "%.3f");
    ui_slider_float(&g_ui, "Stillness Mag Thresh", &g_profile.bias_stillness_magnitude_threshold, 0.05f, 0.5f, "%.2f");
    ui_slider_int(&g_ui, "Settle Samples", &g_profile.bias_settle_samples, 10, 200);
    ui_slider_float(&g_ui, "Drift Accum Thresh", &g_profile.bias_drift_accum_threshold, 0.001f, 0.05f, "%.3f");
    ui_slider_float(&g_ui, "Max Total Deviation", &g_profile.bias_max_total_deviation, 0.02f, 0.3f, "%.2f");

    ui_panel_end(&g_ui);
}

void render_flick_tab() {
    UIRect panel = {16, 60, 400, 640};
    ui_panel_begin(&g_ui, "Post-Flick Suppression", panel);

    ui_slider_float(&g_ui, "Flick Magnitude", &g_profile.flick_mag_threshold, 0.2f, 3.0f, "%.2f");
    ui_slider_int(&g_ui, "Suppression Samples", &g_profile.flick_suppression_samples, 3, 30);
    ui_slider_float(&g_ui, "Deadzone Scale", &g_profile.flick_suppression_deadzone_scale, 1.0f, 10.0f, "%.1f");
    ui_slider_float(&g_ui, "Gain Cap", &g_profile.flick_suppression_gain_cap, 5.0f, 100.0f, "%.1f");

    ui_panel_end(&g_ui);
}

void render_stick_tab() {
    UIRect panel = {16, 60, 400, 640};
    ui_panel_begin(&g_ui, "Stick Drift Correction", panel);

    ui_toggle(&g_ui, "Enabled", &g_profile.stick_drift_correction_enabled);
    ui_slider_float(&g_ui, "Alpha", &g_profile.stick_center_alpha, 0.001f, 0.1f, "%.3f");
    ui_slider_float(&g_ui, "Max Step", &g_profile.stick_center_max_correction_step, 0.1f, 2.0f, "%.1f");
    ui_slider_int(&g_ui, "Stationary Samples", &g_profile.stick_stationary_samples, 10, 200);
    ui_slider_float(&g_ui, "Stillness Delta", &g_profile.stick_stillness_delta_threshold, 0.1f, 5.0f, "%.1f");
    ui_slider_float(&g_ui, "Max Plausible Drift", &g_profile.stick_max_plausible_drift, 5.0f, 60.0f, "%.1f");
    ui_slider_float(&g_ui, "Max Deviation", &g_profile.stick_center_max_deviation, 10.0f, 80.0f, "%.1f");

    ui_panel_end(&g_ui);
}

void render_bindings_tab() {
    UIRect panel = {16, 60, 400, 640};
    ui_panel_begin(&g_ui, "In-Game Menu Hotkey", panel);

    ui_toggle(&g_ui, "Enabled", &g_profile.menu_enabled);
    ui_button_combo_editor(&g_ui, "Open Combo", &g_profile.menu_buttons, NULL);
    ui_button_combo_editor(&g_ui, "Select Button", &g_profile.menu_select_buttons, NULL);
    ui_button_combo_editor(&g_ui, "Back Button", &g_profile.menu_back_buttons, NULL);

    ui_section(&g_ui, "Menu Render Mode");
    const char* render_modes[] = {"Notifications", "Overlay"};
    int render_mode = g_profile.menu_render;
    ui_combo(&g_ui, "Renderer", render_modes, 2, &render_mode);
    g_profile.menu_render = render_mode;

    ui_panel_end(&g_ui);
}

void render_games_tab() {
    UIRect panel = {16, 60, 400, 640};
    ui_panel_begin(&g_ui, "Installed Games", panel);

    // Toolbar
    if (ui_button(&g_ui, "Refresh Games", 150)) {
        game_list_scan(&g_games);
    }
    ui_spacing(&g_ui, 4);
    if (ui_button(&g_ui, "Add Plugin to Selected", 200)) {
        if (g_games.selected >= 0 && g_games.selected < g_games.count) {
            // Add plugin to this game's config
            GameInfo* game = &g_games.games[g_games.selected];
            ini_add_title_section(CONFIG_PATH, game->title_id, &g_profile);
            game->has_gyro_config = true;
            mark_unsaved();
        }
    }

    ui_separator(&g_ui);

    // Game list
    for (int i = 0; i < g_games.count; i++) {
        GameInfo* game = &g_games.games[i];
        bool selected = (i == g_games.selected);

        // Game item as button
        UIRect item = ui_layout_next(&g_ui, 56, 0);

        // Draw background
        UIColor bg = selected ? g_ui.style.accent : g_ui.style.bg;
        if (g_ui.hot_widget == 1000 + i) bg = g_ui.style.hover;
        ui_draw_rect(&g_ui, item, bg, 8);
        ui_draw_rect_outline(&g_ui, item, selected ? g_ui.style.accent : g_ui.style.border, 8, 1);

        // Icon placeholder
        UIRect icon = {item.x + 8, item.y + 4, 48, 48};
        ui_draw_rect(&g_ui, icon, g_ui.style.accent, 8);

        // Title
        ui_draw_text(&g_ui, game->title, item.x + 64, item.y + 18, 1.0f, g_ui.style.text);

        // Title ID
        char tid[32];
        snprintf(tid, sizeof(tid), "%s", game->title_id);
        ui_draw_text(&g_ui, tid, item.x + 64, item.y + 36, 0.75f, (UIColor){0.5f, 0.5f, 0.6f, 1});

        // Status badge
        UIRect badge = {item.x + item.w - 100, item.y + 8, 90, 20};
        ui_draw_rect(&g_ui, badge, game->has_gyro_config ? UI_COLOR_ACCENT_GREEN : UI_COLOR_ACCENT_ORANGE, 4);
        ui_draw_text(&g_ui, game->has_gyro_config ? "Gyro: ON" : "Gyro: OFF",
                     badge.x + 10, badge.y + 13, 0.7f, UI_COLOR_BLACK);

        // Action button
        UIRect action = {item.x + item.w - 100, item.y + 34, 90, 20};
        ui_draw_rect(&g_ui, action, g_ui.style.accent, 4);
        ui_draw_text(&g_ui, game->has_gyro_config ? "Edit" : "Add",
                     action.x + 25, action.y + 13, 0.75f, UI_COLOR_BLACK);

        // Interaction
        if (g_ui.input.touch_active) {
            if (g_ui.input.touch_x >= item.x && g_ui.input.touch_x <= item.x + item.w &&
                g_ui.input.touch_y >= item.y && g_ui.input.touch_y <= item.y + item.h) {
                g_ui.hot_widget = 1000 + i;
                if (!g_ui.input.prev || !g_ui.input.prev->touch_active) {
                    g_games.selected = i;
                }
            }
        }
    }

    ui_panel_end(&g_ui);
}

void render_preview_tab() {
    UIRect panel = {16, 60, 400, 640};
    ui_panel_begin(&g_ui, "Live Preview", panel);

    ui_label(&g_ui, "Move controller to test gyro response");

    ui_spacing(&g_ui, 8);
    ui_section(&g_ui, "Raw Gyro (rad/s)");
    char buf[64];
    snprintf(buf, sizeof(buf), "X: %.3f  Y: %.3f  Z: %.3f",
             g_preview.raw[0], g_preview.raw[1], g_preview.raw[2]);
    ui_label(&g_ui, buf);

    ui_section(&g_ui, "Bias Correction");
    snprintf(buf, sizeof(buf), "X: %.3f  Y: %.3f  Z: %.3f",
             g_preview.bias[0], g_preview.bias[1], g_preview.bias[2]);
    ui_label(&g_ui, buf);
    snprintf(buf, sizeof(buf), "Stillness: %s  Window: %d/60",
             g_preview.stillness ? "Yes" : "No", g_preview.window_count);
    ui_label(&g_ui, buf);

    ui_section(&g_ui, "Processed Output");
    snprintf(buf, sizeof(buf), "Yaw: %.3f  Pitch: %.3f", g_preview.yaw, g_preview.pitch);
    ui_label(&g_ui, buf);
    snprintf(buf, sizeof(buf), "Stick X: %d  Y: %d", g_preview.stick_x, g_preview.stick_y);
    ui_label(&g_ui, buf);

    // Magnitude bar
    float mag = g_preview.magnitude;
    float bar_w = 300 * fminf(1.0f, mag / 2.0f);
    UIRect bar_bg = {20, g_ui.cursor_y, 300, 12};
    ui_draw_rect(&g_ui, bar_bg, g_ui.style.bg, 4);
    UIRect bar_fg = {20, g_ui.cursor_y, bar_w, 12};
    ui_draw_rect(&g_ui, bar_fg, UI_COLOR_ACCENT_TEAL, 4);
    ui_layout_advance(&g_ui, 20);
    snprintf(buf, sizeof(buf), "Magnitude: %.2f rad/s", mag);
    ui_label(&g_ui, buf);

    // Direction indicator
    UIRect dir_bg = {20, g_ui.cursor_y, 80, 80};
    ui_draw_rect(&g_ui, dir_bg, g_ui.style.bg, 40);
    ui_draw_rect_outline(&g_ui, dir_bg, g_ui.style.border, 40, 2);
    // Needle (simplified)
    float angle = g_preview.direction * 3.14159f / 180.0f;
    float cx = 60, cy = g_ui.cursor_y + 40;
    float nx = cx + cosf(angle) * 30;
    float ny = cy + sinf(angle) * 30;
    ui_draw_line(&g_ui, cx, cy, nx, ny, UI_COLOR_ACCENT_PURPLE, 3);
    ui_layout_advance(&g_ui, 100);
    snprintf(buf, sizeof(buf), "Direction: %.0f deg", g_preview.direction);
    ui_label(&g_ui, buf);

    ui_panel_end(&g_ui);
}

// ==================== BUTTON PICKER MODAL ====================

void render_button_picker() {
    // Modal overlay
    UIRect overlay = {0, 0, SCREEN_W, SCREEN_H};
    ui_draw_rect(&g_ui, overlay, (UIColor){0, 0, 0, 0.8f}, 0);

    // Modal window
    UIRect modal = {SCREEN_W/2 - 240, SCREEN_H/2 - 200, 480, 400};
    ui_draw_rect(&g_ui, modal, g_ui.style.bg, 12);
    ui_draw_rect_outline(&g_ui, modal, g_ui.style.accent, 12, 2);

    ui_layout_push(&g_ui, (UIRect){modal.x + 20, modal.y + 20, modal.w - 40, modal.h - 40});

    ui_section(&g_ui, "Select Buttons");
    ui_label(&g_ui, "Click buttons to add/remove. All must be held together.");

    // Button grid (4 columns)
    for (int i = 0; i < button_count; i++) {
        if (i % 4 == 0 && i > 0) ui_spacing(&g_ui, 4);

        bool sel = (selected_button_mask & button_masks[i]) != 0;
        UIRect btn = ui_layout_next(&g_ui, 50, 110);

        UIColor bg = sel ? g_ui.style.accent : g_ui.style.bg;
        if (g_ui.hot_widget == 2000 + i) bg = g_ui.style.hover;
        ui_draw_rect(&g_ui, btn, bg, 8);
        ui_draw_rect_outline(&g_ui, btn, sel ? g_ui.style.accent : g_ui.style.border, 8, 1);
        ui_draw_text(&g_ui, button_names[i], btn.x + 15, btn.y + 30, 0.9f,
                     sel ? UI_COLOR_BLACK : g_ui.style.text);

        if (g_ui.input.touch_active) {
            if (g_ui.input.touch_x >= btn.x && g_ui.input.touch_x <= btn.x + btn.w &&
                g_ui.input.touch_y >= btn.y && g_ui.input.touch_y <= btn.y + btn.h) {
                g_ui.hot_widget = 2000 + i;
                if (!g_ui.input.prev || !g_ui.input.prev->touch_active) {
                    if (sel) selected_button_mask &= ~button_masks[i];
                    else selected_button_mask |= button_masks[i];
                }
            }
        }
    }

    ui_spacing(&g_ui, 16);
    if (ui_button(&g_ui, "Done", 100)) {
        // Apply selected buttons to target combo editor
        switch (g_button_picker_target) {
            case 0: g_profile.gyro_toggle_buttons = selected_button_mask; break;
            case 1: g_profile.menu_buttons = selected_button_mask; break;
            case 2: g_profile.menu_select_buttons = selected_button_mask; break;
            case 3: g_profile.menu_back_buttons = selected_button_mask; break;
        }
        mark_unsaved();
        g_show_button_picker = false;
        selected_button_mask = 0;
    }

    ui_layout_pop(&g_ui);
}