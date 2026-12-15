#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Glyph metrics
typedef struct Glyph {
    float u0, v0;     // Atlas UV coordinates (top-left)
    float u1, v1;     // Atlas UV coordinates (bottom-right)
    float advance;    // Horizontal advance
    float bearing_x;  // Left bearing
    float bearing_y;  // Top bearing (negative = below baseline)
    float width;      // Glyph width in pixels
    float height;     // Glyph height in pixels
} Glyph;

// Font atlas
typedef struct FontAtlas {
    void* texture;           // GNM texture handle
    void* sampler;           // GNM sampler handle
    int atlas_width;
    int atlas_height;
    Glyph glyphs[256];       // ASCII 32-255
    float line_height;
    float base_size;         // Base font size in points
    float scale;             // Current render scale
} FontAtlas;

// Initialize font atlas from TTF (via stb_truetype baked into atlas)
bool font_init(FontAtlas* atlas, const char* ttf_path, float size_px, int atlas_w, int atlas_h);

// Shutdown font atlas
void font_shutdown(FontAtlas* atlas);

// Get glyph for character
const Glyph* font_get_glyph(FontAtlas* atlas, uint32_t codepoint);

// Measure text dimensions
void font_measure_text(FontAtlas* atlas, const char* text, float scale, float* out_width, float* out_height);

// Draw text using GNMX
void font_draw_text(void* cmd_buffer, FontAtlas* atlas, const char* text,
                    float x, float y, float scale,
                    float r, float g, float b, float a);

// Set font scale
void font_set_scale(FontAtlas* atlas, float scale);

#ifdef __cplusplus
}
#endif