#include "gnmx_init.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include <stdint.h>
#include <stddef.h>

// GNM/GNMX includes (PS4 SDK)
#include <gnmx.h>
#include <gnmx/context.h>
#include <gnmx/pssl.h>
#include <gnmx/gpu_address.h>
#include <gnmx/buffer.h>
#include <gnmx/texture.h>
#include <gnmx/sampler.h>
#include <gnmx/draw.h>
#include <gnmx/pm4.h>
#include <gnmx/heap.h>
#include <gnmx/event.h>
#include <gnmx/perf.h>
#include <gnmx/register.h>

// SCE system modules
#include <kernel.h>
#include <libsysmodule.h>
#include <video_out.h>
#include <pad.h>

// Type casts for real SDK compatibility
#define DEVICE_PTR(p)       ((sce::Gnmx::Device*)(p))
#define CMD_BUFFER_PTR(p)   ((sce::Gnmx::CommandBuffer*)(p))
#define TEXTURE_PTR(p)      ((sce::Gnmx::Texture*)(p))
#define BUFFER_PTR(p)       ((sce::Gnmx::Buffer*)(p))
#define SAMPLER_PTR(p)      ((sce::Gnmx::Sampler*)(p))
#define GRAPHICS_PIPELINE_PTR(p) ((sce::Gnmx::GraphicsPipeline*)(p))
#define FENCE_PTR(p)        ((sce::Gnmx::Fence*)(p))
#define SEMAPHORE_PTR(p)    ((sce::Gnmx::Semaphore*)(p))

// Simple linear allocator for GNMX resources
static uint8_t* g_garlic_heap = NULL;
static uint8_t* g_onion_heap = NULL;
static size_t g_garlic_offset = 0;
static size_t g_onion_offset = 0;
static const size_t GARLIC_HEAP_SIZE = 64 * 1024 * 1024;  // 64 MB
static const size_t ONION_HEAP_SIZE = 64 * 1024 * 1024;   // 64 MB

static void* garlic_alloc(size_t size, size_t alignment) {
    uintptr_t addr = (uintptr_t)(g_garlic_heap + g_garlic_offset);
    addr = (addr + alignment - 1) & ~(alignment - 1);
    g_garlic_offset = (addr - (uintptr_t)g_garlic_heap) + size;
    if (g_garlic_offset > GARLIC_HEAP_SIZE) return NULL;
    return (void*)addr;
}

static void* onion_alloc(size_t size, size_t alignment) {
    uintptr_t addr = (uintptr_t)(g_onion_heap + g_onion_offset);
    addr = (addr + alignment - 1) & ~(alignment - 1);
    g_onion_offset = (addr - (uintptr_t)g_onion_heap) + size;
    if (g_onion_offset > ONION_HEAP_SIZE) return NULL;
    return (void*)addr;
}

// Shader bytecode (embedded at compile time via psslc)
extern const uint8_t ui_vertex_shader_pssl[];
extern const uint32_t ui_vertex_shader_pssl_size;
extern const uint8_t ui_fragment_shader_pssl[];
extern const uint32_t ui_fragment_shader_pssl_size;
extern const uint8_t text_vertex_shader_pssl[];
extern const uint32_t text_vertex_shader_pssl_size;
extern const uint8_t text_fragment_shader_pssl[];
extern const uint32_t text_fragment_shader_pssl_size;

bool gnmx_init(GnmxContext* ctx, uint32_t width, uint32_t height) {
    memset(ctx, 0, sizeof(GnmxContext));
    ctx->rt_width = width;
    ctx->rt_height = height;

    // Initialize system modules
    sceSysmoduleLoadModule(SCE_SYSMODULE_GNM);
    sceSysmoduleLoadModule(SCE_SYSMODULE_VIDEO_OUT);

    // Allocate heaps
    g_garlic_heap = (uint8_t*)garlic_alloc(GARLIC_HEAP_SIZE, 256 * 1024);
    g_onion_heap = (uint8_t*)onion_alloc(ONION_HEAP_SIZE, 256 * 1024);
    if (!g_garlic_heap || !g_onion_heap) {
        printf("Failed to allocate GNM heaps\n");
        return false;
    }

    // Create GNMX device
    sce::Gnmx::DeviceCreateParams device_params = {};
    device_params.garlicHeap = g_garlic_heap;
    device_params.garlicHeapSize = GARLIC_HEAP_SIZE;
    device_params.onionHeap = g_onion_heap;
    device_params.onionHeapSize = ONION_HEAP_SIZE;
    device_params.flags = 0;

    sce::Gnmx::Result result = sce::Gnmx::CreateDevice(&device_params, (void**)&ctx->device);
    if (result != sce::Gnmx::kResultOk) {
        printf("Failed to create GNMX device: %d\n", result);
        return false;
    }

    // Get graphics queue
    ctx->graphics_queue = sce::Gnmx::GetGraphicsQueue(DEVICE_PTR(ctx->device));
    ctx->compute_queue = sce::Gnmx::GetComputeQueue(DEVICE_PTR(ctx->device));

    // Create command buffers (triple buffered)
    for (int i = 0; i < 3; i++) {
        sce::Gnmx::CommandBufferCreateParams cb_params = {};
        cb_params.queueType = sce::Gnmx::kQueueTypeGraphics;
        cb_params.commandBufferSize = 64 * 1024 * 1024;  // 64 MB per buffer
        result = sce::Gnmx::CreateCommandBuffer(&cb_params, (void**)&ctx->cmd_buffers[i]);
        if (result != sce::Gnmx::kResultOk) {
            printf("Failed to create command buffer %d: %d\n", i, result);
            return false;
        }
    }
    ctx->current_buffer = 0;

    // Create render targets (via VideoOut)
    SceVideoOutBufferAttribute buffer_attr = {};
    buffer_attr.format = SCE_VIDEO_OUT_PIXEL_FORMAT_A8B8G8R8;
    buffer_attr.type = SCE_VIDEO_OUT_BUFFER_TYPE_GAME;
    buffer_attr.width = width;
    buffer_attr.height = height;
    buffer_attr.scanMode = SCE_VIDEO_OUT_SCAN_MODE_PROGRESSIVE;

    for (int i = 0; i < 3; i++) {
        void* buffer_mem = garlic_alloc(4 * width * height, 256 * 1024);
        SceVideoOutBuffer buffer = {};
        buffer.attribute = buffer_attr;
        buffer.address = buffer_mem;
        buffer.pitch = width * 4;

        // Note: sceVideoOutRegisterBuffers returns buffer ID in 5th param
        // We cast void** to uint32_t* for the real SDK
        uint32_t buffer_id = 0;
        result = (sce::Gnmx::Result)sceVideoOutRegisterBuffers(0, &buffer, 1, SCE_VIDEO_OUT_FLIP_MODE_VSYNC, &buffer_id);
        if (result != sce::Gnmx::kResultOk) {
            printf("Failed to register video buffer %d: 0x%x\n", i, result);
            return false;
        }
        ctx->render_targets[i] = (void*)(uintptr_t)buffer_id;  // Store buffer ID

        // Create GNM texture from buffer
        sce::Gnm::TextureCreateParams tex_params = {};
        tex_params.width = width;
        tex_params.height = height;
        tex_params.format = sce::Gnm::kDataFormatB8G8R8A8UnormSrgb;
        tex_params.mipLevel = 1;
        tex_params.tiling = sce::Gnm::kTilingModeLinear;
        tex_params.flags = sce::Gnm::kResourceFlagTexture;
        tex_params.baseAddress = buffer_mem;
        tex_params.baseAddressHi = 0;

        result = sce::Gnmx::CreateTexture(&tex_params, (void**)&ctx->render_targets[i]);
        if (result != sce::Gnmx::kResultOk) {
            printf("Failed to create render target texture %d: %d\n", i, result);
            return false;
        }
    }

    // Create depth targets
    for (int i = 0; i < 3; i++) {
        sce::Gnm::TextureCreateParams depth_params = {};
        depth_params.width = width;
        depth_params.height = height;
        depth_params.format = sce::Gnm::kDataFormatD24UnormS8Uint;
        depth_params.mipLevel = 1;
        depth_params.tiling = sce::Gnm::kTilingModeDepthStencil;
        depth_params.flags = sce::Gnm::kResourceFlagDepthStencilTarget;

        result = sce::Gnmx::CreateTexture(&depth_params, (void**)&ctx->depth_targets[i]);
        if (result != sce::Gnmx::kResultOk) {
            printf("Failed to create depth target %d: %d\n", i, result);
            return false;
        }
    }

    // Load shaders
    sce::Gnm::Shader ui_vs = sce::Gnmx::ParseShader(ui_vertex_shader_pssl, ui_vertex_shader_pssl_size);
    sce::Gnm::Shader ui_fs = sce::Gnmx::ParseShader(ui_fragment_shader_pssl, ui_fragment_shader_pssl_size);
    sce::Gnm::Shader text_vs = sce::Gnmx::ParseShader(text_vertex_shader_pssl, text_vertex_shader_pssl_size);
    sce::Gnm::Shader text_fs = sce::Gnmx::ParseShader(text_fragment_shader_pssl, text_fragment_shader_pssl_size);

    // Create pipeline states
    sce::Gnmx::GraphicsPipelineCreateParams pipeline_params = {};
    pipeline_params.vs = &ui_vs;
    pipeline_params.ps = &ui_fs;
    pipeline_params.primitiveType = sce::Gnm::kPrimitiveTypeTriangleStrip;
    pipeline_params.rasterizerState = sce::Gnmx::kRasterizerStateDefault;
    pipeline_params.blendState = sce::Gnmx::kBlendStateAlphaBlend;
    pipeline_params.depthStencilState = sce::Gnmx::kDepthStencilStateDisabled;
    pipeline_params.renderTargetCount = 1;
    pipeline_params.renderTargetFormats[0] = sce::Gnm::kDataFormatB8G8R8A8UnormSrgb;
    pipeline_params.depthStencilFormat = sce::Gnm::kDataFormatD24UnormS8Uint;

    result = sce::Gnmx::CreateGraphicsPipeline(&pipeline_params, (void**)&ctx->ui_pipeline);
    if (result != sce::Gnmx::kResultOk) {
        printf("Failed to create UI pipeline: %d\n", result);
        return false;
    }

    // Text pipeline (same but with different shader)
    pipeline_params.vs = &text_vs;
    pipeline_params.ps = &text_fs;
    result = sce::Gnmx::CreateGraphicsPipeline(&pipeline_params, (void**)&ctx->text_pipeline);
    if (result != sce::Gnmx::kResultOk) {
        printf("Failed to create text pipeline: %d\n", result);
        return false;
    }

    // Create constant buffer for view-projection
    sce::Gnm::BufferCreateParams cb_params = {};
    cb_params.size = 64 * 1024;  // 64 KB
    cb_params.type = sce::Gnm::kBufferTypeConstant;
    cb_params.alignment = 256;
    result = sce::Gnmx::CreateBuffer(&cb_params, (void**)&ctx->view_proj_buffer);
    if (result != sce::Gnmx::kResultOk) {
        printf("Failed to create view-proj buffer: %d\n", result);
        return false;
    }

    // Create font atlas texture (placeholder - will be replaced by font.c)
    sce::Gnm::TextureCreateParams font_tex_params = {};
    font_tex_params.width = 512;
    font_tex_params.height = 512;
    font_tex_params.format = sce::Gnm::kDataFormatR8Unorm;
    font_tex_params.mipLevel = 1;
    font_tex_params.tiling = sce::Gnm::kTilingModeLinear;
    font_tex_params.flags = sce::Gnm::kResourceFlagTexture;

    uint8_t* font_data = (uint8_t*)garlic_alloc(512 * 512, 256);
    memset(font_data, 255, 512 * 512);  // White placeholder
    font_tex_params.baseAddress = font_data;
    font_tex_params.baseAddressHi = 0;

    result = sce::Gnmx::CreateTexture(&font_tex_params, (void**)&ctx->font_atlas_texture);
    if (result != sce::Gnmx::kResultOk) {
        printf("Failed to create font atlas: %d\n", result);
        return false;
    }

    // Create sampler
    sce::Gnm::SamplerCreateParams samp_params = {};
    samp_params.filterMode = sce::Gnm::kFilterModeLinear;
    samp_params.addressModeU = sce::Gnm::kAddressModeClamp;
    samp_params.addressModeV = sce::Gnm::kAddressModeClamp;
    samp_params.addressModeW = sce::Gnm::kAddressModeClamp;
    result = sce::Gnmx::CreateSampler(&samp_params, (void**)&ctx->font_atlas_sampler);
    if (result != sce::Gnmx::kResultOk) {
        printf("Failed to create font sampler: %d\n", result);
        return false;
    }

    // Create fences and semaphores
    for (int i = 0; i < 3; i++) {
        sce::Gnmx::FenceCreateParams fence_params = {};
        fence_params.initialValue = 0;
        result = sce::Gnmx::CreateFence(&fence_params, (void**)&ctx->fences[i]);
        if (result != sce::Gnmx::kResultOk) {
            printf("Failed to create fence %d: %d\n", i, result);
            return false;
        }

        sce::Gnmx::SemaphoreCreateParams sem_params = {};
        result = sce::Gnmx::CreateSemaphore(&sem_params, (void**)&ctx->semaphores[i]);
        if (result != sce::Gnmx::kResultOk) {
            printf("Failed to create semaphore %d: %d\n", i, result);
            return false;
        }
    }

    // Initial view-projection matrix
    gnmx_update_viewproj(ctx, width, height);

    printf("GNMX initialized: %dx%d\n", width, height);
    return true;
}

void gnmx_shutdown(GnmxContext* ctx) {
    // Wait for all fences
    for (int i = 0; i < 3; i++) {
        if (ctx->fences[i]) {
            sce::Gnmx::WaitForFence(FENCE_PTR(ctx->fences[i]), UINT64_MAX);
        }
    }

    // Cleanup resources
    for (int i = 0; i < 3; i++) {
        if (ctx->cmd_buffers[i]) sce::Gnmx::DestroyCommandBuffer(CMD_BUFFER_PTR(ctx->cmd_buffers[i]));
        if (ctx->render_targets[i]) sce::Gnmx::DestroyTexture(TEXTURE_PTR(ctx->render_targets[i]));
        if (ctx->depth_targets[i]) sce::Gnmx::DestroyTexture(TEXTURE_PTR(ctx->depth_targets[i]));
        if (ctx->fences[i]) sce::Gnmx::DestroyFence(FENCE_PTR(ctx->fences[i]));
        if (ctx->semaphores[i]) sce::Gnmx::DestroySemaphore(SEMAPHORE_PTR(ctx->semaphores[i]));
    }

    if (ctx->ui_pipeline) sce::Gnmx::DestroyGraphicsPipeline(GRAPHICS_PIPELINE_PTR(ctx->ui_pipeline));
    if (ctx->text_pipeline) sce::Gnmx::DestroyGraphicsPipeline(GRAPHICS_PIPELINE_PTR(ctx->text_pipeline));
    if (ctx->view_proj_buffer) sce::Gnmx::DestroyBuffer(BUFFER_PTR(ctx->view_proj_buffer));
    if (ctx->font_atlas_texture) sce::Gnmx::DestroyTexture(TEXTURE_PTR(ctx->font_atlas_texture));
    if (ctx->font_atlas_sampler) sce::Gnmx::DestroySampler(SAMPLER_PTR(ctx->font_atlas_sampler));

    if (ctx->device) sce::Gnmx::DestroyDevice(DEVICE_PTR(ctx->device));

    sceSysmoduleUnloadModule(SCE_SYSMODULE_VIDEO_OUT);
    sceSysmoduleUnloadModule(SCE_SYSMODULE_GNM);

    memset(ctx, 0, sizeof(GnmxContext));
}

bool gnmx_begin_frame(GnmxContext* ctx) {
    // Wait for fence
    sce::Gnmx::WaitForFence(FENCE_PTR(ctx->fences[ctx->current_buffer]), UINT64_MAX);
    sce::Gnmx::ResetFence(FENCE_PTR(ctx->fences[ctx->current_buffer]));

    // Reset command buffer
    sce::Gnmx::ResetCommandBuffer(CMD_BUFFER_PTR(ctx->cmd_buffers[ctx->current_buffer]));

    // Begin command buffer
    sce::Gnmx::BeginCommandBuffer(CMD_BUFFER_PTR(ctx->cmd_buffers[ctx->current_buffer]));

    return true;
}

void gnmx_end_frame(GnmxContext* ctx) {
    // End command buffer
    sce::Gnmx::EndCommandBuffer(CMD_BUFFER_PTR(ctx->cmd_buffers[ctx->current_buffer]));

    // Submit
    sce::Gnmx::SubmitCommandBuffer(
        CMD_BUFFER_PTR(ctx->graphics_queue),
        CMD_BUFFER_PTR(ctx->cmd_buffers[ctx->current_buffer]),
        FENCE_PTR(ctx->fences[ctx->current_buffer]),
        SEMAPHORE_PTR(ctx->semaphores[ctx->current_buffer])
    );

    // Flip
    SceVideoOutFlipStatus flip_status = {};
    // current_buffer holds the buffer ID from sceVideoOutRegisterBuffers
    uint32_t buffer_id = (uint32_t)(uintptr_t)ctx->render_targets[ctx->current_buffer];
    sceVideoOutFlip(0, buffer_id, &flip_status);

    // Advance buffer
    ctx->current_buffer = (ctx->current_buffer + 1) % 3;
    ctx->frame_count++;
}

void* gnmx_get_cmd_buffer(GnmxContext* ctx) {
    return ctx->cmd_buffers[ctx->current_buffer];
}

void gnmx_set_viewport(GnmxContext* ctx, float x, float y, float w, float h) {
    sce::Gnm::Viewport viewport = {};
    viewport.originX = x;
    viewport.originY = y;
    viewport.width = w;
    viewport.height = h;
    viewport.minDepth = 0.0f;
    viewport.maxDepth = 1.0f;
    sce::Gnmx::SetViewport(CMD_BUFFER_PTR(ctx->cmd_buffers[ctx->current_buffer]), &viewport);

    sce::Gnm::Scissor scissor = {};
    scissor.left = (int)x;
    scissor.top = (int)y;
    scissor.right = (int)(x + w);
    scissor.bottom = (int)(y + h);
    sce::Gnmx::SetScissor(CMD_BUFFER_PTR(ctx->cmd_buffers[ctx->current_buffer]), &scissor);
}

void gnmx_clear(GnmxContext* ctx, float r, float g, float b, float a) {
    sce::Gnmx::SetRenderTarget(
        CMD_BUFFER_PTR(ctx->cmd_buffers[ctx->current_buffer]),
        TEXTURE_PTR(ctx->render_targets[ctx->current_buffer]),
        TEXTURE_PTR(ctx->depth_targets[ctx->current_buffer])
    );

    sce::Gnmx::ClearRenderTarget(
        CMD_BUFFER_PTR(ctx->cmd_buffers[ctx->current_buffer]),
        TEXTURE_PTR(ctx->render_targets[ctx->current_buffer]), r, g, b, a);
    sce::Gnmx::ClearDepthStencil(
        CMD_BUFFER_PTR(ctx->cmd_buffers[ctx->current_buffer]),
        TEXTURE_PTR(ctx->depth_targets[ctx->current_buffer]), 1.0f, 0);
}

void gnmx_draw_quad(GnmxContext* ctx, float x, float y, float w, float h,
                    float r, float g, float b, float a, float rounding) {
    // Simple quad drawing - vertices in NDC space
    // This is a placeholder; real implementation uses vertex buffer
    (void)rounding;  // Unused for now

    // Set UI pipeline
    sce::Gnmx::SetGraphicsPipeline(
        CMD_BUFFER_PTR(ctx->cmd_buffers[ctx->current_buffer]),
        GRAPHICS_PIPELINE_PTR(ctx->ui_pipeline)
    );

    // Set vertex buffer with quad vertices
    // For now, just a stub - real impl in ui_draw.c
    (void)x; (void)y; (void)w; (void)h; (void)r; (void)g; (void)b; (void)a;
}

void gnmx_draw_text(GnmxContext* ctx, const char* text, float x, float y,
                    float scale, float r, float g, float b, float a) {
    // Text drawing using font atlas - stub
    (void)text; (void)x; (void)y; (void)scale; (void)r; (void)g; (void)b; (void)a;
}

void gnmx_update_viewproj(GnmxContext* ctx, float width, float height) {
    // Orthographic projection: [0, width] x [0, height], origin top-left
    float proj[16] = {
        2.0f / width, 0, 0, 0,
        0, -2.0f / height, 0, 0,
        0, 0, 1.0f, 0,
        -1.0f, 1.0f, 0, 1.0f
    };

    // Upload to constant buffer
    void* mapped = sce::Gnmx::MapBuffer(BUFFER_PTR(ctx->view_proj_buffer), 0, 64);
    memcpy(mapped, proj, 64);
    sce::Gnmx::UnmapBuffer(BUFFER_PTR(ctx->view_proj_buffer));
}