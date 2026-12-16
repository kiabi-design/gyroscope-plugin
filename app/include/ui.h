#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "font.h"

#ifdef __cplusplus
extern "C" {
#endif

// UI Context - holds all UI state
typedef struct UIContext UIContext;

// UI Color
typedef struct UIColor {
    float r, g, b, a;
} UIColor;

// UI Rect
typedef struct UIRect {
    float x, y, w, h;
} UIRect;

// UI Style
typedef struct UIStyle {
    UIColor bg;
    UIColor border;
    UIColor text;
    UIColor accent;
    UIColor hover;
    UIColor active;
    float rounding;
    float border_width;
    float padding;
    float item_spacing;
} UIStyle;

// Input state
typedef struct UIInput {
    // Buttons
    bool btn_up, btn_down, btn_left, btn_right;
    bool btn_cross, btn_circle, btn_square, btn_triangle;
    bool btn_l1, btn_r1, btn_l2, btn_r2;
    bool btn_l3, btn_r3;
    bool btn_touchpad, btn_options;

    // Analog
    float lx, ly, rx, ry;
    float l2_analog, r2_analog;

    // Touchpad (mouse-like)
    float touch_x, touch_y;
    bool touch_active;

    // Previous frame for edge detection
    UIInput* prev;
} UIInput;

// Focus navigation
typedef struct UIFocus {
    int focused_id;
    int next_focus_id;
    int focus_stack[32];
    int focus_depth;
} UIFocus;

// UI Context
struct UIContext {
    void* cmd_buffer;
    FontAtlas* font;
    UIStyle style;
    UIInput input;
    UIFocus focus;

    // Layout stack
    UIRect layout_stack[16];
    int layout_depth;
    float cursor_x, cursor_y;
    float current_width;

    // ID stack for widget identification
    int id_stack[32];
    int id_depth;
    int next_widget_id;

    // Active widget state
    int hot_widget;
    int active_widget;
    bool widget_hovered;
    bool widget_active;

    // Scroll state
    float scroll_y;
    float scroll_target_y;

    // Animation time
    float time;
    float dt;
};

// Initialize UI
void ui_init(UIContext* ctx, void* cmd_buffer, FontAtlas* font, float width, float height);

// Begin frame
void ui_begin(UIContext* ctx, const UIInput* input, float dt);

// End frame
void ui_end(UIContext* ctx);

// ==================== LAYOUT ====================

// Push layout rect (for panels, windows)
void ui_layout_push(UIContext* ctx, UIRect rect);

// Pop layout
void ui_layout_pop(UIContext* ctx);

// Get current layout rect
UIRect ui_layout_current(UIContext* ctx);

// Advance cursor by item height + spacing
void ui_layout_advance(UIContext* ctx, float height);

// Allocate rect for next widget
UIRect ui_layout_next(UIContext* ctx, float height, float width);

// ==================== STYLE ====================

void ui_style_default(UIStyle* style);
void ui_style_dark(UIStyle* style);

// ==================== WIDGETS ====================

// Label
void ui_label(UIContext* ctx, const char* text);

// Section header
void ui_section(UIContext* ctx, const char* label);

// Button
bool ui_button(UIContext* ctx, const char* label, float width);

// Small button (icon/text)
bool ui_button_small(UIContext* ctx, const char* label);

// Toggle (checkbox style)
bool ui_toggle(UIContext* ctx, const char* label, bool* value);

// Slider float
bool ui_slider_float(UIContext* ctx, const char* label, float* value, float min, float max, const char* format);

// Slider int
bool ui_slider_int(UIContext* ctx, const char* label, int* value, int min, int max);

// Combo box
bool ui_combo(UIContext* ctx, const char* label, const char** items, int count, int* selected);

// Button combo editor (multi-button picker)
bool ui_button_combo_editor(UIContext* ctx, const char* label, int* buttons_mask, int* num_buttons);

// Gain curve editor
bool ui_gain_curve_editor(UIContext* ctx, const char* label,
                          float* rates, float* values, int* count, int max_points);

// Color picker
bool ui_color_picker(UIContext* ctx, const char* label, UIColor* color);

// Text input
bool ui_text_input(UIContext* ctx, const char* label, char* buffer, int max_len);

// Separator
void ui_separator(UIContext* ctx);

// Spacing
void ui_spacing(UIContext* ctx, float amount);

// ==================== TABS ====================

// Tab bar
int ui_tab_bar(UIContext* ctx, const char** tabs, int count, int current);

// ==================== PANELS ====================

// Begin scrollable panel
void ui_panel_begin(UIContext* ctx, const char* title, UIRect rect);
void ui_panel_end(UIContext* ctx);

// ==================== INPUT HELPERS ====================

bool ui_is_hot(UIContext* ctx, int id);
bool ui_is_active(UIContext* ctx, int id);
bool ui_is_hovered(UIContext* ctx, int id);
int ui_get_id(UIContext* ctx);

// Focus navigation
void ui_focus_next(UIContext* ctx);
void ui_focus_prev(UIContext* ctx);
bool ui_is_focused(UIContext* ctx, int id);

// ==================== DRAWING PRIMITIVES ====================

void ui_draw_rect(UIContext* ctx, UIRect rect, UIColor color, float rounding);
void ui_draw_rect_outline(UIContext* ctx, UIRect rect, UIColor color, float rounding, float thickness);
void ui_draw_text(UIContext* ctx, const char* text, float x, float y, float scale, UIColor color);
void ui_draw_line(UIContext* ctx, float x1, float y1, float x2, float y2, UIColor color, float thickness);

// Color constants
extern const UIColor UI_COLOR_WHITE;
extern const UIColor UI_COLOR_BLACK;
extern const UIColor UI_COLOR_TRANSPARENT;
extern const UIColor UI_COLOR_ACCENT_PURPLE;
extern const UIColor UI_COLOR_ACCENT_TEAL;
extern const UIColor UI_COLOR_ACCENT_GREEN;
extern const UIColor UI_COLOR_ACCENT_ORANGE;
extern const UIColor UI_COLOR_ACCENT_RED;

#ifdef __cplusplus
}
#endif