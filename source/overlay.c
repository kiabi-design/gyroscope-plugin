// Software drawing of the settings menu into a plain 32-bit pixel buffer.
// No PS4 dependencies -- compiled unmodified into the host test, which
// renders a preview image of the exact same pixels the console would get.
#include "overlay.h"

#include <stdio.h>
#include <string.h>

#include "font8x8_basic.h"

#define COL_PANEL   0x14141E
#define COL_TITLE   0x6A1B9A
#define COL_SEL     0x2F4BD8
#define COL_TEXT    0xF0F0F0
#define COL_DIM     0x9A9AAA
#define COL_ON      0x4CE06A
#define COL_OFF     0xFF6060
#define COL_STATUS  0xFFD54A
#define COL_BORDER  0x3A3A52

#define PANEL_CELLS_W 46      // panel width in character cells
#define MAX_VISIBLE   12      // item rows shown at once (list scrolls)

static uint32_t pack(const OverlaySurface* s, uint32_t rgb) {
    uint32_t r = (rgb >> 16) & 0xFF, g = (rgb >> 8) & 0xFF, b = rgb & 0xFF;
    return s->rgba_order ? (0xFF000000u | (b << 16) | (g << 8) | r)
                         : (0xFF000000u | (r << 16) | (g << 8) | b);
}

static void fill_rect(const OverlaySurface* s, int x, int y, int w, int h, uint32_t rgb) {
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > s->width) w = s->width - x;
    if (y + h > s->height) h = s->height - y;
    if (w <= 0 || h <= 0) return;
    uint32_t c = pack(s, rgb);
    for (int j = 0; j < h; j++) {
        uint32_t* row = s->pixels + (size_t)(y + j) * (size_t)s->pitch_px + (size_t)x;
        for (int i = 0; i < w; i++) row[i] = c;
    }
}

static void draw_char(const OverlaySurface* s, int x, int y, int scale, char ch, uint32_t rgb) {
    unsigned char c = (unsigned char)ch;
    if (c >= 128) c = '?';
    const unsigned char* g = font8x8_basic[c];
    uint32_t col = pack(s, rgb);
    for (int row = 0; row < 8; row++) {
        for (int bit = 0; bit < 8; bit++) {
            if (!(g[row] & (1u << bit))) continue;   // bit 0 = leftmost pixel
            int px = x + bit * scale, py = y + row * scale;
            for (int dy = 0; dy < scale; dy++) {
                int yy = py + dy;
                if (yy < 0 || yy >= s->height) continue;
                for (int dx = 0; dx < scale; dx++) {
                    int xx = px + dx;
                    if (xx < 0 || xx >= s->width) continue;
                    s->pixels[(size_t)yy * (size_t)s->pitch_px + (size_t)xx] = col;
                }
            }
        }
    }
}

// Draws at most max_chars characters; returns number drawn.
static int draw_text(const OverlaySurface* s, int x, int y, int scale, const char* t,
                     int max_chars, uint32_t rgb) {
    int n = 0;
    for (; t[n] != '\0' && n < max_chars; n++) {
        draw_char(s, x + n * 8 * scale, y, scale, t[n], rgb);
    }
    return n;
}

static uint32_t value_color(const MenuViewItem* it) {
    if (strcmp(it->value, "ON") == 0) return COL_ON;
    if (strcmp(it->value, "OFF") == 0) return COL_OFF;
    return COL_TEXT;
}

void overlay_draw_menu(const OverlaySurface* s, const MenuView* v,
                       int* out_x, int* out_y, int* out_w, int* out_h) {
    if (s == NULL || s->pixels == NULL || v == NULL || !v->open || v->count <= 0) return;

    int scale = s->height / 540;
    if (scale < 1) scale = 1;
    if (scale > 4) scale = 4;
    const int cell = 8 * scale;
    const int row_h = cell + 2 * scale;
    const int pad = 2 * scale;

    int visible = v->count < MAX_VISIBLE ? v->count : MAX_VISIBLE;
    int first = v->selected - visible / 2;
    if (first < 0) first = 0;
    if (first > v->count - visible) first = v->count - visible;

    const int panel_w = PANEL_CELLS_W * cell + 2 * pad;
    const int title_h = row_h + pad;
    const int footer_h = 2 * row_h + pad;
    const int panel_h = title_h + visible * row_h + footer_h + pad;
    const int x0 = 4 * cell;
    const int y0 = 4 * cell;

    fill_rect(s, x0 - scale, y0 - scale, panel_w + 2 * scale, panel_h + 2 * scale, COL_BORDER);
    fill_rect(s, x0, y0, panel_w, panel_h, COL_PANEL);
    fill_rect(s, x0, y0, panel_w, title_h, COL_TITLE);

    char title[64];
    snprintf(title, sizeof(title), "GYRO AIM MENU%s   %d/%d", v->unsaved ? " *" : "",
             v->selected + 1, v->count);
    draw_text(s, x0 + pad, y0 + pad / 2 + scale, scale, title, PANEL_CELLS_W, COL_TEXT);

    int y = y0 + title_h;
    for (int r = 0; r < visible; r++) {
        int idx = first + r;
        const MenuViewItem* it = &v->items[idx];
        bool sel = (idx == v->selected);
        if (sel) fill_rect(s, x0, y, panel_w, row_h, COL_SEL);
        int tx = x0 + pad;
        int ty = y + scale;
        const char* mark = (r == 0 && first > 0) ? "^" : (r == visible - 1 && first + visible < v->count) ? "v" : " ";
        draw_text(s, tx, ty, scale, mark, 1, COL_DIM);
        draw_text(s, tx + cell, ty, scale, it->label, 26, sel ? COL_TEXT : COL_DIM);
        if (it->is_action) {
            if (sel) draw_text(s, x0 + panel_w - pad - 8 * cell, ty, scale, "[SELECT]", 8, COL_TEXT);
        } else {
            char val[48];
            if (sel) snprintf(val, sizeof(val), "< %s >", it->value);
            else snprintf(val, sizeof(val), "%s", it->value);
            int len = (int)strlen(val);
            if (len > 18) len = 18;
            draw_text(s, x0 + panel_w - pad - len * cell, ty, scale, val, len,
                      sel ? COL_TEXT : value_color(it));
        }
        y += row_h;
    }

    // Footer: status line (transient) + button legend.
    y += pad;
    if (v->status[0] != '\0') {
        draw_text(s, x0 + pad, y + scale, scale, v->status, PANEL_CELLS_W, COL_STATUS);
    }
    y += row_h;
    draw_text(s, x0 + pad, y + scale, scale, v->hint, PANEL_CELLS_W, COL_DIM);

    if (out_x) *out_x = x0 - scale;
    if (out_y) *out_y = y0 - scale;
    if (out_w) *out_w = panel_w + 2 * scale;
    if (out_h) *out_h = panel_h + 2 * scale;
}
