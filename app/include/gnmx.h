// Comprehensive GNM/GNMX stub header for CI compilation
// NOTE: This is a stub for compilation only. Real GNMX/GNM headers from PS4 SDK are required for actual functionality.
#ifndef GNMX_H
#define GNMX_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
namespace sce {

// ============================================================================
// GNM namespace (low-level GPU API)
// ============================================================================
namespace Gnm {

// Data formats
enum DataFormat {
    kDataFormatInvalid = 0,
    kDataFormatR8Unorm = 1,
    kDataFormatR8Snorm = 2,
    kDataFormatR8Uint = 3,
    kDataFormatR8Sint = 4,
    kDataFormatR16Unorm = 5,
    kDataFormatR16Snorm = 6,
    kDataFormatR16Uint = 7,
    kDataFormatR16Sint = 8,
    kDataFormatR16Float = 9,
    kDataFormatR32Uint = 10,
    kDataFormatR32Sint = 11,
    kDataFormatR32Float = 12,
    kDataFormatR8G8Unorm = 13,
    kDataFormatR8G8Snorm = 14,
    kDataFormatR8G8Uint = 15,
    kDataFormatR8G8Sint = 16,
    kDataFormatR16G16Unorm = 17,
    kDataFormatR16G16Snorm = 18,
    kDataFormatR16G16Uint = 19,
    kDataFormatR16G16Sint = 20,
    kDataFormatR16G16Float = 21,
    kDataFormatR32G32Uint = 22,
    kDataFormatR32G32Sint = 23,
    kDataFormatR32G32Float = 24,
    kDataFormatR8G8B8A8Unorm = 25,
    kDataFormatR8G8B8A8Snorm = 26,
    kDataFormatR8G8B8A8Uint = 27,
    kDataFormatR8G8B8A8Sint = 28,
    kDataFormatB8G8R8A8Unorm = 29,
    kDataFormatB8G8R8A8Srgb = 30,
    kDataFormatB8G8R8A8UnormSrgb = 31,
    kDataFormatR10G10B10A2Unorm = 32,
    kDataFormatR10G10B10A2Uint = 33,
    kDataFormatR11G11B10Float = 34,
    kDataFormatD16Unorm = 35,
    kDataFormatD24UnormS8Uint = 36,
    kDataFormatD32FloatS8Uint = 37,
    kDataFormatX24G8Uint = 38,
    kDataFormatX32G8Uint = 39,
};

// Tiling modes
enum TilingMode {
    kTilingModeLinear = 0,
    kTilingModeTiled = 1,
    kTilingModeDepthStencil = 2,
};

// Resource flags
enum ResourceFlag {
    kResourceFlagTexture = 1 << 0,
    kResourceFlagDepthStencilTarget = 1 << 1,
    kResourceFlagRenderTarget = 1 << 2,
    kResourceFlagVertexBuffer = 1 << 3,
    kResourceFlagIndexBuffer = 1 << 4,
    kResourceFlagConstantBuffer = 1 << 5,
    kResourceFlagShaderResource = 1 << 6,
    kResourceFlagUnorderedAccess = 1 << 7,
};

// Buffer types
enum BufferType {
    kBufferTypeConstant = 0,
    kBufferTypeVertex = 1,
    kBufferTypeIndex = 2,
    kBufferTypeStructured = 3,
    kBufferTypeRaw = 4,
};

// Primitive types
enum PrimitiveType {
    kPrimitiveTypePointList = 0,
    kPrimitiveTypeLineList = 1,
    kPrimitiveTypeLineStrip = 2,
    kPrimitiveTypeTriangleList = 3,
    kPrimitiveTypeTriangleStrip = 4,
    kPrimitiveTypeTriangleFan = 5,
    kPrimitiveTypeLineListAdj = 6,
    kPrimitiveTypeLineStripAdj = 7,
    kPrimitiveTypeTriangleListAdj = 8,
    kPrimitiveTypeTriangleStripAdj = 9,
    kPrimitiveTypePatchList = 10,
};

// Filter modes
enum FilterMode {
    kFilterModePoint = 0,
    kFilterModeLinear = 1,
    kFilterModeMinMagMipPoint = 2,
    kFilterModeMinMagMipLinear = 3,
    kFilterModeAnisotropic = 4,
};

// Address modes
enum AddressMode {
    kAddressModeWrap = 0,
    kAddressModeMirror = 1,
    kAddressModeClamp = 2,
    kAddressModeBorder = 3,
    kAddressModeMirrorOnce = 4,
};

// Texture create parameters
struct TextureCreateParams {
    uint32_t width;
    uint32_t height;
    uint32_t depth;
    uint32_t arraySize;
    uint32_t format;
    uint32_t mipLevel;
    uint32_t tiling;
    uint32_t flags;
    void* baseAddress;
    uint32_t baseAddressHi;
    uint32_t pitch;
    uint32_t sliceSize;
};

// Sampler create parameters
struct SamplerCreateParams {
    uint32_t filterMode;
    uint32_t addressModeU;
    uint32_t addressModeV;
    uint32_t addressModeW;
    float minLod;
    float maxLod;
    float mipLodBias;
    uint32_t maxAnisotropy;
    float borderColor[4];
};

// Buffer create parameters
struct BufferCreateParams {
    uint32_t type;
    size_t size;
    uint32_t alignment;
    uint32_t flags;
    void* baseAddress;
    uint32_t baseAddressHi;
};

// Viewport
struct Viewport {
    float originX;
    float originY;
    float width;
    float height;
    float minDepth;
    float maxDepth;
};

// Scissor
struct Scissor {
    int32_t left;
    int32_t top;
    int32_t right;
    int32_t bottom;
};

// Shader
struct Shader {
    void* code;
    size_t size;
};

// Forward declarations
struct Texture;
struct Sampler;
struct Buffer;
struct GraphicsPipeline;
struct ComputePipeline;

} // namespace Gnm

// ============================================================================
// GNMX namespace (helper library)
// ============================================================================
namespace Gnmx {

// Bring Gnm types into scope
using Gnm::Shader;
using Gnm::Texture;
using Gnm::Sampler;
using Gnm::Buffer;
using Gnm::GraphicsPipeline;
using Gnm::ComputePipeline;
using Gnm::TextureCreateParams;
using Gnm::BufferCreateParams;
using Gnm::SamplerCreateParams;
using Gnm::Viewport;
using Gnm::Scissor;
using Gnm::Shader;

// Result codes
enum Result {
    kResultOk = 0,
    kResultError = -1,
    kResultInvalidParameter = -2,
    kResultOutOfMemory = -3,
    kResultNotSupported = -4,
    kResultNotInitialized = -5,
    kResultAlreadyInitialized = -6,
};

// Queue types
enum QueueType {
    kQueueTypeGraphics = 0,
    kQueueTypeCompute = 1,
};

// Blend states
enum BlendState {
    kBlendStateAlphaBlend = 0,
    kBlendStateDisabled = 1,
    kBlendStateAdditive = 2,
    kBlendStateOpaque = 3,
};

// Depth stencil states
enum DepthStencilState {
    kDepthStencilStateDisabled = 0,
    kDepthStencilStateEnabled = 1,
    kDepthStencilStateReadOnly = 2,
};

// Rasterizer states
enum RasterizerState {
    kRasterizerStateDefault = 0,
    kRasterizerStateCullNone = 1,
    kRasterizerStateCullFront = 2,
    kRasterizerStateCullBack = 3,
    kRasterizerStateWireframe = 4,
};

// Device create parameters
struct DeviceCreateParams {
    void* garlicHeap;
    size_t garlicHeapSize;
    void* onionHeap;
    size_t onionHeapSize;
    uint32_t flags;
};

// Command buffer create parameters
struct CommandBufferCreateParams {
    QueueType queueType;
    size_t commandBufferSize;
};

// Fence create parameters
struct FenceCreateParams {
    uint64_t initialValue;
};

// Semaphore create parameters
struct SemaphoreCreateParams {
    uint32_t initialCount;
};

// Graphics pipeline create parameters
struct GraphicsPipelineCreateParams {
    // Shader pointers
    const Shader* vs;
    const Shader* ps;
    const Shader* gs;
    const Shader* hs;
    const Shader* ds;

    // Pipeline state
    uint32_t blendState;
    uint32_t depthStencilState;
    uint32_t rasterizerState;
    uint32_t primitiveType;
    uint32_t depthStencilFormat;
    uint32_t renderTargetFormats[8];
    uint32_t renderTargetCount;

    // Shader sizes (for direct shader bytecode)
    uint32_t vertexShaderSize;
    uint32_t fragmentShaderSize;
    uint32_t geometryShaderSize;
    uint32_t hullShaderSize;
    uint32_t domainShaderSize;
};

// Forward declarations for Gnmx-specific types
class Device;
class CommandBuffer;
class Fence;
class Semaphore;
class ConstantBuffer;

// Device management
Result CreateDevice(const DeviceCreateParams* params, Device** device);
void DestroyDevice(Device* device);

// Queue access
CommandBuffer* GetGraphicsQueue(Device* device);
CommandBuffer* GetComputeQueue(Device* device);

// Command buffer management
Result CreateCommandBuffer(const CommandBufferCreateParams* params, CommandBuffer** buffer);
void DestroyCommandBuffer(CommandBuffer* buffer);
void BeginCommandBuffer(CommandBuffer* buffer);
void EndCommandBuffer(CommandBuffer* buffer);
void ResetCommandBuffer(CommandBuffer* buffer);

// Texture management
Result CreateTexture(const TextureCreateParams* params, Texture** texture);
void DestroyTexture(Texture* texture);

// Buffer management
Result CreateBuffer(const BufferCreateParams* params, Buffer** buffer);
void DestroyBuffer(Buffer* buffer);
void* MapBuffer(Buffer* buffer, size_t offset, size_t size);
void UnmapBuffer(Buffer* buffer);

// Sampler management
Result CreateSampler(const SamplerCreateParams* params, Sampler** sampler);
void DestroySampler(Sampler* sampler);

// Pipeline management
Result CreateGraphicsPipeline(const GraphicsPipelineCreateParams* params, GraphicsPipeline** pipeline);
void DestroyGraphicsPipeline(GraphicsPipeline* pipeline);
Result CreateComputePipeline(const void* shaderCode, size_t shaderSize, ComputePipeline** pipeline);
void DestroyComputePipeline(ComputePipeline* pipeline);

// Synchronization
Result CreateFence(const FenceCreateParams* params, Fence** fence);
void DestroyFence(Fence* fence);
void ResetFence(Fence* fence, uint64_t value = 0);
void WaitForFence(Fence* fence, uint64_t value);

Result CreateSemaphore(const SemaphoreCreateParams* params, Semaphore** semaphore);
void DestroySemaphore(Semaphore* semaphore);

// Command buffer submission
void SubmitCommandBuffer(CommandBuffer* queue, CommandBuffer* buffer, Fence* fence = nullptr, Semaphore* semaphore = nullptr);

// Render state
void SetGraphicsPipeline(CommandBuffer* buffer, GraphicsPipeline* pipeline);
void SetComputePipeline(CommandBuffer* buffer, ComputePipeline* pipeline);
void SetRenderTarget(CommandBuffer* buffer, uint32_t index, Texture* texture);
void SetRenderTargets(CommandBuffer* buffer, uint32_t count, Texture** textures, Texture* depthStencil);
void SetViewport(CommandBuffer* buffer, const Viewport* viewport);
void SetScissor(CommandBuffer* buffer, const Scissor* scissor);
void SetVertexBuffer(CommandBuffer* cmdBuffer, uint32_t slot, Buffer* buffer, uint32_t offset, uint32_t stride);
void SetIndexBuffer(CommandBuffer* cmdBuffer, Buffer* buffer, uint32_t offset, uint32_t indexSize);
void SetConstantBuffer(CommandBuffer* cmdBuffer, uint32_t slot, Buffer* buffer, uint32_t offset, uint32_t size);
void SetShaderResource(CommandBuffer* buffer, uint32_t slot, Texture* texture);
void SetSampler(CommandBuffer* buffer, uint32_t slot, Sampler* sampler);

// Draw commands
void Draw(CommandBuffer* buffer, uint32_t vertexCount, uint32_t startVertex, uint32_t instanceCount, uint32_t startInstance);
void DrawIndexed(CommandBuffer* buffer, uint32_t indexCount, uint32_t startIndex, int32_t baseVertex, uint32_t instanceCount, uint32_t startInstance);
void DrawInstanced(CommandBuffer* buffer, uint32_t vertexCount, uint32_t instanceCount, uint32_t startVertex, uint32_t startInstance);
void DrawIndexedInstanced(CommandBuffer* buffer, uint32_t indexCount, uint32_t instanceCount, uint32_t startIndex, int32_t baseVertex, uint32_t startInstance);

// Clear commands
void ClearRenderTarget(CommandBuffer* buffer, Texture* texture, const float color[4]);
void ClearDepthStencil(CommandBuffer* buffer, Texture* texture, float depth, uint32_t stencil);

// Shader parsing
Shader ParseShader(const void* data, size_t size);

} // namespace Gnmx
} // namespace sce
#endif // __cplusplus

#endif // GNMX_H