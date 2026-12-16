#include "font.h"
#include "gnmx_init.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include <stdint.h>

// GNM/GNMX includes (PS4 SDK)
#include <gnmx.h>
#include <gnmx/texture.h>
#include <gnmx/sampler.h>

// stb_truetype for font rasterization
#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"

// SDF generation (simple 4-tap distance approximation)
static float compute_sdf(const uint8_t* bitmap, int w, int h, int x, int y, int spread) {
    if (x < 0 || x >= w || y < 0 || y >= h) return -spread;
    if (bitmap[y * w + x] > 128) {
        // Inside: find distance to nearest edge
        float min_dist = spread;
        for (int dy = -spread; dy <= spread; dy++) {
            for (int dx = -spread; dx <= spread; dx++) {
                int nx = x + dx, ny = y + dy;
                if (nx >= 0 && nx < w && ny >= 0 && ny < h) {
                    if (bitmap[ny * w + nx] <= 128) {
                        float dist = sqrtf(dx * dx + dy * dy);
                        if (dist < min_dist) min_dist = dist;
                    }
                }
            }
        }
        return min_dist;
    } else {
        // Outside: find distance to nearest filled pixel
        float min_dist = spread;
        for (int dy = -spread; dy <= spread; dy++) {
            for (int dx = -spread; dx <= spread; dx++) {
                int nx = x + dx, ny = y + dy;
                if (nx >= 0 && nx < w && ny >= 0 && ny < h) {
                    if (bitmap[ny * w + nx] > 128) {
                        float dist = sqrtf(dx * dx + dy * dy);
                        if (dist < min_dist) min_dist = dist;
                    }
                }
            }
        }
        return -min_dist;
    }
}

bool font_init(FontAtlas* atlas, const char* ttf_path, float size_px, int atlas_w, int atlas_h) {
    memset(atlas, 0, sizeof(FontAtlas));
    atlas->atlas_width = atlas_w;
    atlas->atlas_height = atlas_h;
    atlas->base_size = size_px;
    atlas->scale = 1.0f;

    // Load TTF file
    FILE* f = fopen(ttf_path, "rb");
    if (!f) {
        printf("Failed to open font: %s\n", ttf_path);
        return false;
    }
    fseek(f, 0, SEEK_END);
    long fsize = ftell(f);
    fseek(f, 0, SEEK_SET);
    unsigned char* ttf_buffer = (unsigned char*)malloc(fsize);
    fread(ttf_buffer, 1, fsize, f);
    fclose(f);

    stbtt_fontinfo font;
    if (!stbtt_InitFont(&font, ttf_buffer, stbtt_GetFontOffsetForIndex(ttf_buffer, 0))) {
        printf("Failed to init font\n");
        free(ttf_buffer);
        return false;
    }

    // Calculate scale
    float scale = stbtt_ScaleForPixelHeight(&font, size_px);

    // Get font metrics
    int ascent, descent, line_gap;
    stbtt_GetFontVMetrics(&font, &ascent, &descent, &line_gap);
    atlas->line_height = (ascent - descent + line_gap) * scale;

    // Temporary bitmap for each glyph
    uint8_t* glyph_bitmap = (uint8_t*)malloc(atlas_w * atlas_h);
    memset(glyph_bitmap, 0, atlas_w * atlas_h);

    // Pack glyphs into atlas (simple row-based packer)
    int pen_x = 1, pen_y = 1, row_h = 0;
    const int padding = 2;
    const int spread = 8;  // SDF spread in pixels

    for (int c = 32; c < 256; c++) {
        int glyph_index = stbtt_FindGlyphIndex(&font, c);
        if (glyph_index == 0) continue;

        int gw, gh, gx, gy;
        stbtt_GetGlyphBitmapBox(&font, glyph_index, scale, scale, &gx, &gy, &gw, &gh);

        if (gw <= 0 || gh <= 0) {
            // Empty glyph (space, etc.)
            int advance_int, lsb_int;
            stbtt_GetGlyphHMetrics(&font, glyph_index, &advance_int, &lsb_int);
            atlas->glyphs[c].advance = (float)advance_int * scale;
            atlas->glyphs[c].width = 0;
            atlas->glyphs[c].height = 0;
            continue;
        }

        // Check if we need new row
        if (pen_x + gw + padding * 2 > atlas_w) {
            pen_x = 1;
            pen_y += row_h + padding;
            row_h = 0;
        }

        if (pen_y + gh + padding * 2 > atlas_h) {
            printf("Font atlas too small!\n");
            free(ttf_buffer);
            free(glyph_bitmap);
            return false;
        }

        // Render glyph to temporary bitmap
        uint8_t* temp_bitmap = (uint8_t*)malloc(gw * gh);
        stbtt_MakeGlyphBitmap(&font, temp_bitmap, gw, gh, gw, scale, scale, glyph_index);

        // Generate SDF and write to atlas bitmap
        for (int y = 0; y < gh; y++) {
            for (int x = 0; x < gw; x++) {
                float sdf = compute_sdf(temp_bitmap, gw, gh, x, y, spread);
                // Map [-spread, spread] to [0, 255]
                uint8_t val = (uint8_t)(128 + (sdf / spread) * 127);
                int ax = pen_x + padding + x;
                int ay = pen_y + padding + y;
                if (ax < atlas_w && ay < atlas_h) {
                    glyph_bitmap[ay * atlas_w + ax] = val;
                }
            }
        }
        free(temp_bitmap);

        // Store glyph metrics
        int advance_int, lsb_int;
        stbtt_GetGlyphHMetrics(&font, glyph_index, &advance_int, &lsb_int);
        float advance = (float)advance_int * scale;

        atlas->glyphs[c].u0 = (float)(pen_x + padding) / atlas_w;
        atlas->glyphs[c].v0 = (float)(pen_y + padding) / atlas_h;
        atlas->glyphs[c].u1 = (float)(pen_x + padding + gw) / atlas_w;
        atlas->glyphs[c].v1 = (float)(pen_y + padding + gh) / atlas_h;
        atlas->glyphs[c].advance = advance;
        atlas->glyphs[c].bearing_x = gx * scale;
        atlas->glyphs[c].bearing_y = gy * scale;
        atlas->glyphs[c].width = gw;
        atlas->glyphs[c].height = gh;

        pen_x += gw + padding * 2;
        if (gh > row_h) row_h = gh;
    }

    // Create GNM texture from atlas bitmap
    sce::Gnm::TextureCreateParams tex_params = {};
    tex_params.width = atlas_w;
    tex_params.height = atlas_h;
    tex_params.format = sce::Gnm::kDataFormatR8Unorm;
    tex_params.mipLevel = 1;
    tex_params.tiling = sce::Gnm::kTilingModeLinear;
    tex_params.flags = sce::Gnm::kResourceFlagTexture;
    tex_params.baseAddress = glyph_bitmap;
    tex_params.baseAddressHi = 0;

    sce::Gnmx::Result result = sce::Gnmx::CreateTexture(&tex_params, &atlas->texture);
    if (result != sce::Gnmx::kResultOk) {
        printf("Failed to create font atlas texture: %d\n", result);
        free(ttf_buffer);
        free(glyph_bitmap);
        return false;
    }

    // Create sampler
    sce::Gnm::SamplerCreateParams samp_params = {};
    samp_params.filterMode = sce::Gnm::kFilterModeLinear;
    samp_params.addressModeU = sce::Gnm::kAddressModeClamp;
    samp_params.addressModeV = sce::Gnm::kAddressModeClamp;
    samp_params.addressModeW = sce::Gnm::kAddressModeClamp;
    result = sce::Gnmx::CreateSampler(&samp_params, &atlas->sampler);
    if (result != sce::Gnmx::kResultOk) {
        printf("Failed to create font sampler: %d\n", result);
        free(ttf_buffer);
        free(glyph_bitmap);
        return false;
    }

    free(ttf_buffer);
    free(glyph_bitmap);

    printf("Font atlas created: %dx%d, %d glyphs\n", atlas_w, atlas_h, 256 - 32);
    return true;
}

void font_shutdown(FontAtlas* atlas) {
    if (atlas->texture) sce::Gnmx::DestroyTexture(atlas->texture);
    if (atlas->sampler) sce::Gnmx::DestroySampler(atlas->sampler);
    memset(atlas, 0, sizeof(FontAtlas));
}

const Glyph* font_get_glyph(FontAtlas* atlas, uint32_t codepoint) {
    if (codepoint < 256) return &atlas->glyphs[codepoint];
    return &atlas->glyphs['?'];
}

void font_measure_text(FontAtlas* atlas, const char* text, float scale, float* out_width, float* out_height) {
    float x = 0, max_width = 0;
    float line_height = atlas->line_height * scale;

    for (const char* p = text; *p; p++) {
        if (*p == '\n') {
            max_width = fmaxf(max_width, x);
            x = 0;
            continue;
        }
        const Glyph* g = font_get_glyph(atlas, (uint8_t)*p);
        x += g->advance * scale;
    }
    max_width = fmaxf(max_width, x);

    if (out_width) *out_width = max_width;
    if (out_height) *out_height = line_height;
}

void font_draw_text(void* cmd_buffer, FontAtlas* atlas, const char* text,
                    float x, float y, float scale,
                    float r, float g, float b, float a) {
    // Stub - real implementation binds pipeline, sets constants, draws glyph quads
    (void)cmd_buffer; (void)atlas; (void)text; (void)x; (void)y; (void)scale; (void)r; (void)g; (void)b; (void)a;
}

void font_set_scale(FontAtlas* atlas, float scale) {
    atlas->scale = scale;
}