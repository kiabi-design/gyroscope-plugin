#include "ui.h"
#include "gnmx_init.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include <stdint.h>

// Color constants
const UIColor UI_COLOR_WHITE = {1, 1, 1, 1};
const UIColor UI_COLOR_BLACK = {0, 0, 0, 1};
const UIColor UI_COLOR_TRANSPARENT = {0, 0, 0, 0};
const UIColor UI_COLOR_ACCENT_PURPLE = {0.73f, 0.53f, 0.98f, 1};  // #BB86FC
const UIColor UI_COLOR_ACCENT_TEAL = {0.01f, 0.85f, 0.78f, 1};    // #03DAC6
const UIColor UI_COLOR_ACCENT_GREEN = {0.30f, 0.69f, 0.31f, 1};   // #4CAF50
const UIColor UI_COLOR_ACCENT_ORANGE = {1.0f, 0.60f, 0.0f, 1};    // #FF9800
const UIColor UI_COLOR_ACCENT_RED = {0.96f, 0.26f, 0.21f, 1};     // #F44336

// Color helpers
static UIColor uicolor_lerp(UIColor a, UIColor b, float t) {
    return (UIColor){a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.a - a.a) * t, a.a + (b.a - a.a) * t};
}

static UIColor uicolor_mul(UIColor c, float m) {
    return (UIColor){c.r * m, c.g * m, c.b * m, c.a * m};
}

// Get widget ID
int ui_get_id(UIContext* ctx) {
    return ctx->next_widget_id++;
}

// Check widget state
bool ui_is_hot(UIContext* ctx, int id) { return ctx->hot_widget == id; }
bool ui_is_active(UIContext* ctx, int id) { return ctx->active_widget == id; }
bool ui_is_hovered(UIContext* ctx, int id) { return ctx->widget_hovered && ctx->hot_widget == id; }
bool ui_is_focused(UIContext* ctx, int id) { return ctx->focus.focused_id == id; }

// Focus navigation
void ui_focus_next(UIContext* ctx) {
    if (ctx->focus.focused_id >= 0) {
        // Find next focusable widget (simplified)
        ctx->focus.focused_id = ctx->focus.next_focus_id;
    }
}

void ui_focus_prev(UIContext* ctx) {
    // Simplified
}

// ==================== LAYOUT ====================

void ui_layout_push(UIContext* ctx, UIRect rect) {
    if (ctx->layout_depth < 16) {
        ctx->layout_stack[ctx->layout_depth++] = rect;
        ctx->cursor_x = rect.x + ctx->style.padding;
        ctx->cursor_y = rect.y + ctx->style.padding;
        ctx->current_width = rect.w - ctx->style.padding * 2;
    }
}

void ui_layout_pop(UIContext* ctx) {
    if (ctx->layout_depth > 0) {
        ctx->layout_depth--;
        if (ctx->layout_depth > 0) {
            UIRect r = ctx->layout_stack[ctx->layout_depth - 1];
            ctx->cursor_x = r.x + ctx->style.padding;
            ctx->cursor_y = r.y + ctx->style.padding;
            ctx->current_width = r.w - ctx->style.padding * 2;
        }
    }
}

UIRect ui_layout_current(UIContext* ctx) {
    if (ctx->layout_depth > 0) return ctx->layout_stack[ctx->layout_depth - 1];
    return (UIRect){0, 0, 1280, 720};
}

void ui_layout_advance(UIContext* ctx, float height) {
    ctx->cursor_y += height + ctx->style.item_spacing;
}

UIRect ui_layout_next(UIContext* ctx, float height, float width) {
    UIRect r = {ctx->cursor_x, ctx->cursor_y,
                width > 0 ? width : ctx->current_width, height};
    ui_layout_advance(ctx, height);
    return r;
}

// ==================== STYLE ====================

void ui_style_default(UIStyle* s) {
    s->bg = (UIColor){0.18f, 0.18f, 0.27f, 1};      // #2D2D44
    s->border = (UIColor){0.24f, 0.24f, 0.33f, 1};  // #3D3D55
    s->text = (UIColor){0.88f, 0.88f, 0.88f, 1};    // #E0E0E0
    s->accent = UI_COLOR_ACCENT_PURPLE;
    s->hover = (UIColor){0.21f, 0.21f, 0.31f, 1};   // #353550
    s->active = (UIColor){0.30f, 0.22f, 0.40f, 1};
    s->rounding = 6.0f;
    s->border_width = 1.0f;
    s->padding = 12.0f;
    s->item_spacing = 8.0f;
}

void ui_style_dark(UIStyle* s) {
    ui_style_default(s);
    s->bg = (UIColor){0.10f, 0.10f, 0.18f, 1};      // #1A1A2E
    s->border = (UIColor){0.20f, 0.20f, 0.28f, 1};
}

// ==================== DRAWING PRIMITIVES ====================

void ui_draw_rect(UIContext* ctx, UIRect rect, UIColor color, float rounding) {
    // Stub - real impl uses gnmx_draw_quad
    (void)ctx; (void)rect; (void)color; (void)rounding;
}

void ui_draw_rect_outline(UIContext* ctx, UIRect rect, UIColor color, float rounding, float thickness) {
    // Stub - draw 4 quads for outline
    (void)ctx; (void)rect; (void)color; (void)rounding; (void)thickness;
}

void ui_draw_text(UIContext* ctx, const char* text, float x, float y, float scale, UIColor color) {
    // Stub - real impl uses font_draw_text
    (void)ctx; (void)text; (void)x; (void)y; (void)scale; (void)color;
}

void ui_draw_line(UIContext* ctx, float x1, float y1, float x2, float y2, UIColor color, float thickness) {
    (void)ctx; (void)x1; (void)y1; (void)x2; (void)y2; (void)color; (void)thickness;
}

// ==================== WIDGETS ====================

void ui_label(UIContext* ctx, const char* text) {
    int id = ui_get_id(ctx);
    UIRect r = ui_layout_next(ctx, 20, 0);

    UIColor c = ui_is_focused(ctx, id) ? ctx->style.accent : ctx->style.text;
    ui_draw_text(ctx, text, r.x, r.y + 14, 1.0f, c);
}

void ui_section(UIContext* ctx, const char* label) {
    ui_spacing(ctx, 8);
    int id = ui_get_id(ctx);
    UIRect r = ui_layout_next(ctx, 24, 0);

    // Draw accent dot
    ui_draw_rect(ctx, (UIRect){r.x, r.y + 8, 4, 4}, ctx->style.accent, 2);
    ui_draw_text(ctx, label, r.x + 10, r.y + 16, 0.8f, ctx->style.text);

    ui_spacing(ctx, 4);
}

void ui_separator(UIContext* ctx) {
    UIRect r = ui_layout_next(ctx, 1, 0);
    ui_draw_line(ctx, r.x, r.y, r.x + r.w, r.y, ctx->style.border, 1);
}

void ui_spacing(UIContext* ctx, float amount) {
    ui_layout_advance(ctx, amount);
}

bool ui_button(UIContext* ctx, const char* label, float width) {
    int id = ui_get_id(ctx);
    UIRect r = ui_layout_next(ctx, 36, width);

    bool hovered = false;
    bool pressed = false;

    // Touch/hover detection
    if (ctx->input.touch_active) {
        hovered = (ctx->input.touch_x >= r.x && ctx->input.touch_x <= r.x + r.w &&
                   ctx->input.touch_y >= r.y && ctx->input.touch_y <= r.y + r.h);
    }

    // Focus navigation (Cross to activate)
    if (ui_is_focused(ctx, id) && ctx->input.btn_cross && !ctx->input.prev.btn_cross) {
        pressed = true;
    }

    // Touch press
    if (hovered && ctx->input.touch_active && !ctx->input.prev.touch_active) {
        pressed = true;
    }

    // Visual state
    UIColor bg = ctx->style.bg;
    if (ui_is_active(ctx, id) || pressed) bg = ctx->style.active;
    else if (hovered || ui_is_focused(ctx, id)) bg = ctx->style.hover;

    ui_draw_rect(ctx, r, bg, ctx->style.rounding);
    ui_draw_rect_outline(ctx, r, ui_is_focused(ctx, id) ? ctx->style.accent : ctx->style.border,
                         ctx->style.rounding, ctx->style.border_width);

    // Text centered
    float tw = 0, th = 0;
    font_measure_text(ctx->font, label, 1.0f, &tw, &th);
    ui_draw_text(ctx, label, r.x + (r.w - tw) * 0.5f, r.y + (r.h + th) * 0.5f, 1.0f, ctx->style.text);

    // Update hot/active
    if (hovered) ctx->hot_widget = id;
    if (pressed) ctx->active_widget = id;

    return pressed;
}

bool ui_button_small(UIContext* ctx, const char* label) {
    int id = ui_get_id(ctx);
    UIRect r = ui_layout_next(ctx, 28, 0);

    // Auto-width based on text
    float tw = 0, th = 0;
    font_measure_text(ctx->font, label, 0.85f, &tw, &th);
    r.w = tw + 20;

    bool hovered = false;
    bool pressed = false;

    if (ctx->input.touch_active) {
        hovered = (ctx->input.touch_x >= r.x && ctx->input.touch_x <= r.x + r.w &&
                   ctx->input.touch_y >= r.y && ctx->input.touch_y <= r.y + r.h);
    }

    if (ui_is_focused(ctx, id) && ctx->input.btn_cross && !ctx->input.prev.btn_cross) {
        pressed = true;
    }

    if (hovered && ctx->input.touch_active && !ctx->input.prev.touch_active) {
        pressed = true;
    }

    UIColor bg = ctx->style.bg;
    if (ui_is_active(ctx, id) || pressed) bg = ctx->style.active;
    else if (hovered || ui_is_focused(ctx, id)) bg = ctx->style.hover;

    ui_draw_rect(ctx, r, bg, 4);
    ui_draw_rect_outline(ctx, r, ui_is_focused(ctx, id) ? ctx->style.accent : ctx->style.border, 4, 1);
    ui_draw_text(ctx, label, r.x + 10, r.y + 18, 0.85f, ctx->style.text);

    if (hovered) ctx->hot_widget = id;
    if (pressed) ctx->active_widget = id;

    return pressed;
}

bool ui_toggle(UIContext* ctx, const char* label, bool* value) {
    int id = ui_get_id(ctx);
    UIRect r = ui_layout_next(ctx, 32, 0);

    bool changed = false;
    bool hovered = false;

    if (ctx->input.touch_active) {
        hovered = (ctx->input.touch_x >= r.x && ctx->input.touch_x <= r.x + r.w &&
                   ctx->input.touch_y >= r.y && ctx->input.touch_y <= r.y + r.h);
    }

    if (ui_is_focused(ctx, id) && ctx->input.btn_cross && !ctx->input.prev.btn_cross) {
        *value = !*value;
        changed = true;
    }

    if (hovered && ctx->input.touch_active && !ctx->input.prev.touch_active) {
        *value = !*value;
        changed = true;
    }

    // Draw toggle track
    UIRect track = {r.x + r.w - 52, r.y + 2, 52, 28};
    UIColor track_color = *value ? ctx->style.accent : ctx->style.bg;
    ui_draw_rect(ctx, track, track_color, 14);
    ui_draw_rect_outline(ctx, track, ctx->style.border, 14, 1);

    // Draw thumb
    float thumb_x = track.x + 3 + (*value ? 24 : 0);
    UIRect thumb = {thumb_x, track.y + 3, 20, 20};
    ui_draw_rect(ctx, thumb, UI_COLOR_WHITE, 10);

    // Label
    ui_draw_text(ctx, label, r.x, r.y + 20, 1.0f, ctx->style.text);

    if (hovered) ctx->hot_widget = id;

    return changed;
}

bool ui_slider_float(UIContext* ctx, const char* label, float* value, float min, float max, const char* format) {
    int id = ui_get_id(ctx);
    UIRect r = ui_layout_next(ctx, 40, 0);

    // Label + value
    char val_str[32];
    snprintf(val_str, sizeof(val_str), format, *value);

    float lw = 0, lh = 0;
    font_measure_text(ctx->font, label, 1.0f, &lw, &lh);
    float vw = 0, vh = 0;
    font_measure_text(ctx->font, val_str, 1.0f, &vw, &vh);

    ui_draw_text(ctx, label, r.x, r.y + 16, 1.0f, ctx->style.text);
    ui_draw_text(ctx, val_str, r.x + r.w - vw, r.y + 16, 1.0f, UI_COLOR_ACCENT_TEAL);

    // Slider track
    UIRect track = {r.x, r.y + 24, r.w - vw - 10, 6};
    ui_draw_rect(ctx, track, ctx->style.bg, 3);
    ui_draw_rect_outline(ctx, track, ctx->style.border, 3, 1);

    // Fill
    float t = (*value - min) / (max - min);
    t = fmaxf(0, fminf(1, t));
    UIRect fill = {track.x, track.y, track.w * t, track.h};
    ui_draw_rect(ctx, fill, ctx->style.accent, 3);

    // Thumb
    float thumb_x = track.x + track.w * t;
    UIRect thumb = {thumb_x - 9, track.y - 6, 18, 18};
    bool dragging = false;

    if (ctx->input.touch_active) {
        bool over_thumb = (ctx->input.touch_x >= thumb.x && ctx->input.touch_x <= thumb.x + thumb.w &&
                          ctx->input.touch_y >= thumb.y && ctx->input.touch_y <= thumb.y + thumb.h);
        bool over_track = (ctx->input.touch_x >= track.x && ctx->input.touch_x <= track.x + track.w &&
                          ctx->input.touch_y >= track.y && ctx->input.touch_y <= track.y + track.h);

        if ((over_thumb || over_track) && ctx->input.touch_active && !ctx->input.prev.touch_active) {
            ctx->active_widget = id;
        }

        if (ctx->active_widget == id && ctx->input.touch_active) {
            float local_x = ctx->input.touch_x - track.x;
            t = fmaxf(0, fminf(1, local_x / track.w));
            *value = min + t * (max - min);
            dragging = true;
        }
    }

    // D-pad support when focused
    if (ui_is_focused(ctx, id)) {
        if (ctx->input.btn_left) { *value = fmaxf(min, *value - (max - min) * 0.01f); changed = true; }
        if (ctx->input.btn_right) { *value = fminf(max, *value + (max - min) * 0.01f); changed = true; }
    }

    ui_draw_rect(ctx, thumb, UI_COLOR_WHITE, 9);
    ui_draw_rect_outline(ctx, thumb, ctx->style.accent, 9, 2);

    if (dragging || ui_is_focused(ctx, id)) ctx->hot_widget = id;

    return dragging;
}

bool ui_slider_int(UIContext* ctx, const char* label, int* value, int min, int max) {
    float fval = (float)*value;
    bool changed = ui_slider_float(ctx, label, &fval, (float)min, (float)max, "%d");
    *value = (int)fval;
    return changed;
}

bool ui_combo(UIContext* ctx, const char* label, const char** items, int count, int* selected) {
    int id = ui_get_id(ctx);
    UIRect r = ui_layout_next(ctx, 36, 0);

    // Label
    ui_draw_text(ctx, label, r.x, r.y + 22, 1.0f, ctx->style.text);

    // Combo box
    UIRect box = {r.x + r.w - 200, r.y, 200, 32};
    bool open = (ctx->active_widget == id);

    bool hovered = false;
    if (ctx->input.touch_active) {
        hovered = (ctx->input.touch_x >= box.x && ctx->input.touch_x <= box.x + box.w &&
                   ctx->input.touch_y >= box.y && ctx->input.touch_y <= box.y + box.h);
    }

    if (ui_is_focused(ctx, id) && ctx->input.btn_cross && !ctx->input.prev.btn_cross) {
        ctx->active_widget = open ? -1 : id;
    }

    if (hovered && ctx->input.touch_active && !ctx->input.prev.touch_active) {
        ctx->active_widget = open ? -1 : id;
    }

    UIColor bg = open ? ctx->style.active : (hovered || ui_is_focused(ctx, id) ? ctx->style.hover : ctx->style.bg);
    ui_draw_rect(ctx, box, bg, 6);
    ui_draw_rect_outline(ctx, box, ctx->style.border, 6, 1);

    // Selected item
    ui_draw_text(ctx, items[*selected], box.x + 10, box.y + 22, 1.0f, ctx->style.text);

    // Dropdown arrow
    ui_draw_text(ctx, "\x18", box.x + box.w - 24, box.y + 22, 1.0f, ctx->style.text);  // Down arrow

    // Dropdown list (simplified - just cycle with D-pad)
    if (ui_is_focused(ctx, id) && open) {
        if (ctx->input.btn_up && !ctx->input.prev.btn_up) {
            *selected = (*selected - 1 + count) % count;
        }
        if (ctx->input.btn_down && !ctx->input.prev.btn_down) {
            *selected = (*selected + 1) % count;
        }
    }

    if (hovered) ctx->hot_widget = id;

    return false;
}

// Button combo editor - visual multi-button picker
bool ui_button_combo_editor(UIContext* ctx, const char* label, int* buttons_mask, int* num_buttons) {
    int id = ui_get_id(ctx);
    UIRect r = ui_layout_next(ctx, 50, 0);

    // Label
    ui_draw_text(ctx, label, r.x, r.y + 16, 1.0f, ctx->style.text);

    // Button tags area
    UIRect tags_area = {r.x, r.y + 24, r.w, 24};

    // Draw existing buttons as tags (simplified - just show count)
    char buf[64];
    snprintf(buf, sizeof(buf), "[%d buttons] + Add", *num_buttons);
    ui_draw_text(ctx, buf, tags_area.x, tags_area.y + 16, 0.9f, ctx->style.text);

    // "+ Add" button
    UIRect add_btn = {r.x + r.w - 80, r.y + 24, 70, 24};
    bool hovered = false;
    if (ctx->input.touch_active) {
        hovered = (ctx->input.touch_x >= add_btn.x && ctx->input.touch_x <= add_btn.x + add_btn.w &&
                   ctx->input.touch_y >= add_btn.y && ctx->input.touch_y <= add_btn.y + add_btn.h);
    }

    if (hovered && ctx->input.touch_active && !ctx->input.prev.touch_active) {
        // Open button picker modal (would set a global state)
        // For now just toggle a placeholder
    }

    ui_draw_rect(ctx, add_btn, hovered ? ctx->style.hover : ctx->style.bg, 4);
    ui_draw_rect_outline(ctx, add_btn, ctx->style.border, 4, 1);
    ui_draw_text(ctx, "+ Add", add_btn.x + 15, add_btn.y + 16, 0.85f, ctx->style.text);

    if (hovered) ctx->hot_widget = id;

    return false;
}

// Gain curve editor
bool ui_gain_curve_editor(UIContext* ctx, const char* label,
                          float* rates, float* values, int* count, int max_points) {
    int id = ui_get_id(ctx);
    UIRect r = ui_layout_next(ctx, 180, 0);

    // Label
    ui_draw_text(ctx, label, r.x, r.y + 16, 1.0f, ctx->style.text);

    // Graph area
    UIRect graph = {r.x, r.y + 28, r.w, 140};
    ui_draw_rect(ctx, graph, ctx->style.bg, 6);
    ui_draw_rect_outline(ctx, graph, ctx->style.border, 6, 1);

    // Draw grid lines (stub)
    // Draw curve (stub)
    // Draw draggable points (stub)

    // Touch interaction for dragging points
    if (ctx->input.touch_active && ctx->active_widget == id) {
        // Handle point dragging
    }

    if (ctx->input.touch_active) {
        bool in_graph = (ctx->input.touch_x >= graph.x && ctx->input.touch_x <= graph.x + graph.w &&
                         ctx->input.touch_y >= graph.y && ctx->input.touch_y <= graph.y + graph.h);
        if (in_graph && !ctx->input.prev.touch_active) {
            ctx->active_widget = id;
        }
    }

    if (ctx->active_widget == id) ctx->hot_widget = id;

    return false;
}

bool ui_color_picker(UIContext* ctx, const char* label, UIColor* color) {
    int id = ui_get_id(ctx);
    UIRect r = ui_layout_next(ctx, 40, 0);

    ui_draw_text(ctx, label, r.x, r.y + 22, 1.0f, ctx->style.text);

    // Color preview
    UIRect preview = {r.x + r.w - 100, r.y, 90, 32};
    ui_draw_rect(ctx, preview, *color, 4);
    ui_draw_rect_outline(ctx, preview, ctx->style.border, 4, 1);

    // Click to open picker (stub)
    if (ctx->input.touch_active) {
        bool over = (ctx->input.touch_x >= preview.x && ctx->input.touch_x <= preview.x + preview.w &&
                     ctx->input.touch_y >= preview.y && ctx->input.touch_y <= preview.y + preview.h);
        if (over && !ctx->input.prev.touch_active) {
            ctx->active_widget = id;
        }
    }

    return false;
}

bool ui_text_input(UIContext* ctx, const char* label, char* buffer, int max_len) {
    int id = ui_get_id(ctx);
    UIRect r = ui_layout_next(ctx, 36, 0);

    ui_draw_text(ctx, label, r.x, r.y + 22, 1.0f, ctx->style.text);

    UIRect box = {r.x + r.w - 200, r.y, 200, 32};
    bool focused = (ctx->active_widget == id);

    ui_draw_rect(ctx, box, focused ? ctx->style.active : ctx->style.bg, 6);
    ui_draw_rect_outline(ctx, box, focused ? ctx->style.accent : ctx->style.border, 6, focused ? 2 : 1);

    ui_draw_text(ctx, buffer, box.x + 10, box.y + 22, 1.0f, ctx->style.text);

    // Cursor blink
    if (focused && (int)(ctx->time * 2) % 2 == 0) {
        float tw = 0, th = 0;
        font_measure_text(ctx->font, buffer, 1.0f, &tw, &th);
        ui_draw_line(ctx, box.x + 10 + tw, box.y + 6, box.x + 10 + tw, box.y + 26, ctx->style.accent, 2);
    }

    return false;
}

// Tab bar
int ui_tab_bar(UIContext* ctx, const char** tabs, int count, int current) {
    UIRect r = ui_layout_next(ctx, 40, 0);
    float tab_w = r.w / count;

    for (int i = 0; i < count; i++) {
        UIRect tab = {r.x + i * tab_w, r.y, tab_w, r.h};
        bool is_current = (i == current);
        bool hovered = false;

        if (ctx->input.touch_active) {
            hovered = (ctx->input.touch_x >= tab.x && ctx->input.touch_x <= tab.x + tab.w &&
                       ctx->input.touch_y >= tab.y && ctx->input.touch_y <= tab.y + tab.h);
        }

        if (hovered && ctx->input.touch_active && !ctx->input.prev.touch_active) {
            return i;
        }

        // D-pad left/right
        if (ui_is_focused(ctx, ui_get_id(ctx) + i) && ctx->input.btn_right && !ctx->input.prev.btn_right) {
            return (i + 1) % count;
        }
        if (ui_is_focused(ctx, ui_get_id(ctx) + i) && ctx->input.btn_left && !ctx->input.prev.btn_left) {
            return (i - 1 + count) % count;
        }

        // Draw tab
        UIColor bg = is_current ? ctx->style.accent : (hovered ? ctx->style.hover : ctx->style.bg);
        ui_draw_rect(ctx, tab, bg, is_current ? 6 : 0);

        if (is_current) {
            // Bottom accent line
            UIRect line = {tab.x, tab.y + tab.h - 2, tab.w, 2};
            ui_draw_rect(ctx, line, ctx->style.accent, 0);
        }

        float tw = 0, th = 0;
        font_measure_text(ctx->font, tabs[i], 1.0f, &tw, &th);
        ui_draw_text(ctx, tabs[i], tab.x + (tab.w - tw) * 0.5f, tab.y + (tab.h + th) * 0.5f, 1.0f,
                     is_current ? UI_COLOR_BLACK : ctx->style.text);
    }

    return current;
}

// Panels
void ui_panel_begin(UIContext* ctx, const char* title, UIRect rect) {
    ui_layout_push(ctx, rect);
    if (title) {
        ui_section(ctx, title);
    }
}

void ui_panel_end(UIContext* ctx) {
    ui_layout_pop(ctx);
}