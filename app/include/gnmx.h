// Minimal GNMX stub header for CI compilation
// NOTE: This is a stub for compilation only. Real GNMX headers from PS4 SDK are required for actual functionality.
#ifndef GNMX_H
#define GNMX_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
namespace sce {
namespace Gnmx {

enum Result {
    kResultOk = 0,
    kResultError = -1,
};

enum QueueType {
    kQueueTypeGraphics = 0,
    kQueueTypeCompute = 1,
};

enum BlendState {
    kBlendStateAlphaBlend = 0,
    kBlendStateDisabled = 1,
};

enum DepthStencilState {
    kDepthStencilStateDisabled = 0,
};

enum RasterizerState {
    kRasterizerStateDefault = 0,
};

struct DeviceCreateParams {
    void* garlicHeap;
    size_t garlicHeapSize;
    void* onionHeap;
    size_t onionHeapSize;
    uint32_t flags;
};

struct CommandBufferCreateParams {
    QueueType queueType;
    size_t commandBufferSize;
};

struct FenceCreateParams {
    uint64_t initialValue;
};

struct SemaphoreCreateParams {
    uint32_t initialCount;
};

struct TextureCreateParams {
    uint32_t width;
    uint32_t height;
    uint32_t format;
    uint32_t mipLevel;
    uint32_t tiling;
    uint32_t flags;
    void* baseAddress;
    uint32_t baseAddressHi;
};

struct BufferCreateParams {
    uint32_t type;
    size_t size;
    uint32_t alignment;
    uint32_t flags;
};

struct SamplerCreateParams {
    uint32_t addressModeU;
    uint32_t addressModeV;
    uint32_t addressModeW;
    uint32_t filterMode;
    float minLod;
    float maxLod;
    float mipLodBias;
    uint32_t maxAnisotropy;
    float borderColor[4];
};

struct GraphicsPipelineCreateParams {
    uint32_t blendState;
    uint32_t depthStencilState;
    uint32_t rasterizerState;
    uint32_t primitiveType;
    uint32_t depthStencilFormat;
    uint32_t renderTargetFormats[8];
    uint32_t renderTargetCount;
    void* vertexShader;
    void* fragmentShader;
    uint32_t vertexShaderSize;
    uint32_t fragmentShaderSize;
};

struct Shader {
    void* code;
    size_t size;
};

struct Viewport {
    float x, y, width, height;
    float minDepth, maxDepth;
};

struct Scissor {
    uint32_t x, y, width, height;
};

class Device;
class CommandBuffer;
class Texture;
class Buffer;
class Sampler;
class GraphicsPipeline;
class Fence;
class Semaphore;

Result CreateDevice(const DeviceCreateParams* params, Device** device);
void DestroyDevice(Device* device);
CommandBuffer* GetGraphicsQueue(Device* device);
CommandBuffer* GetComputeQueue(Device* device);
Result CreateCommandBuffer(const CommandBufferCreateParams* params, CommandBuffer** buffer);
void DestroyCommandBuffer(CommandBuffer* buffer);
Result CreateTexture(const TextureCreateParams* params, Texture** texture);
void DestroyTexture(Texture* texture);
Result CreateBuffer(const BufferCreateParams* params, Buffer** buffer);
void DestroyBuffer(Buffer* buffer);
Result CreateSampler(const SamplerCreateParams* params, Sampler** sampler);
void DestroySampler(Sampler* sampler);
Result CreateGraphicsPipeline(const GraphicsPipelineCreateParams* params, GraphicsPipeline** pipeline);
void DestroyGraphicsPipeline(GraphicsPipeline* pipeline);
Result CreateFence(const FenceCreateParams* params, Fence** fence);
void DestroyFence(Fence* fence);
Result CreateSemaphore(const SemaphoreCreateParams* params, Semaphore** semaphore);
void DestroySemaphore(Semaphore* semaphore);
Shader ParseShader(const void* data, size_t size);
void* MapBuffer(Buffer* buffer, size_t offset, size_t size);
void UnmapBuffer(Buffer* buffer);
void BeginCommandBuffer(CommandBuffer* buffer);
void EndCommandBuffer(CommandBuffer* buffer);
void ResetCommandBuffer(CommandBuffer* buffer);
void ResetFence(Fence* fence, uint64_t value = 0);
void WaitForFence(Fence* fence, uint64_t value);
void SubmitCommandBuffer(CommandBuffer* queue, CommandBuffer* buffer, Fence* fence = nullptr);
void SetGraphicsPipeline(CommandBuffer* buffer, GraphicsPipeline* pipeline);
void SetRenderTarget(CommandBuffer* buffer, uint32_t index, Texture* texture);
void SetViewport(CommandBuffer* buffer, const Viewport* viewport);
void SetScissor(CommandBuffer* buffer, const Scissor* scissor);
void ClearRenderTarget(CommandBuffer* buffer, Texture* texture, const float color[4]);
void ClearDepthStencil(CommandBuffer* buffer, Texture* texture, float depth, uint32_t stencil);

} // namespace Gnmx
} // namespace sce
#endif // __cplusplus

#endif // GNMX_H