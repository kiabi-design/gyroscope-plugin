#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// GNMX initialization context
typedef struct GnmxContext {
    // Device & queues
    void* device;
    void* graphics_queue;
    void* compute_queue;

    // Command buffers
    void* cmd_buffers[3];  // Triple buffering
    int current_buffer;

    // Render targets
    void* render_targets[3];
    void* depth_targets[3];
    uint32_t rt_width;
    uint32_t rt_height;

    // Shader programs
    void* ui_vertex_shader;
    void* ui_fragment_shader;
    void* text_vertex_shader;
    void* text_fragment_shader;

    // Pipeline states
    void* ui_pipeline;
    void* text_pipeline;

    // Constant buffers
    void* view_proj_buffer;

    // Font atlas
    void* font_atlas_texture;
    void* font_atlas_sampler;

    // Sync
    void* fences[3];
    void* semaphores[3];

    // Frame timing
    uint64_t frame_count;
    float delta_time;
} GnmxContext;

// Initialize GNMX and create all resources
bool gnmx_init(GnmxContext* ctx, uint32_t width, uint32_t height);

// Shutdown and cleanup
void gnmx_shutdown(GnmxContext* ctx);

// Begin frame: acquire next buffer, reset command buffer
bool gnmx_begin_frame(GnmxContext* ctx);

// End frame: submit commands, present
void gnmx_end_frame(GnmxContext* ctx);

// Get current command buffer for recording
void* gnmx_get_cmd_buffer(GnmxContext* ctx);

// Set viewport and scissor
void gnmx_set_viewport(GnmxContext* ctx, float x, float y, float w, float h);

// Clear render target
void gnmx_clear(GnmxContext* ctx, float r, float g, float b, float a);

// Draw UI quad (for panels, sliders, etc.)
void gnmx_draw_quad(GnmxContext* ctx, float x, float y, float w, float h,
                    float r, float g, float b, float a, float rounding);

// Draw text using font atlas
void gnmx_draw_text(GnmxContext* ctx, const char* text, float x, float y,
                    float scale, float r, float g, float b, float a);

// Update view-projection matrix (orthographic for UI)
void gnmx_update_viewproj(GnmxContext* ctx, float width, float height);

#ifdef __cplusplus
}
#endif