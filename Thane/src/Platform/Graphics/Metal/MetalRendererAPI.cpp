#include "MetalRendererAPI.h"

#include <Core/EngineAssets.h>
#include <Debugging/Instrumentor.h>
#include <Debugging/FrameCapture.h>
#include <AppKit/NSView.hpp>
#include <AppKit/NSWindow.hpp>
#include <Foundation/NSTypes.hpp>
#include <Graphics/RendererConfig.h>
#include <Graphics/ShaderNames.h>
#include <Metal/MTLBuffer.hpp>
#include <Metal/MTLCommandBuffer.hpp>
#include <Metal/MTLDevice.hpp>
#include <Metal/MTLRenderCommandEncoder.hpp>
#include <Metal/MTLRenderPass.hpp>
#include <Metal/MTLRenderPipeline.hpp>
#include <Metal/MTLTexture.hpp>
#include <Platform/OS/MacOS/MacWindow.h>
#include <QuartzCore/CAMetalDrawable.hpp>
#include <Utils/Logging.h>
#include <Metal/Metal.hpp>
#include <objc/NSObjCRuntime.h>

#include <fstream>
#include <sstream>

namespace Thane {
    static constexpr char s_ResolveIntFunction[] = "resolveSample0";

    Ref<MetalContext> MetalRendererAPI::s_Context = nullptr;

    MTL::Device* MetalRendererAPI::GetDevice() {
        if (s_Context == nullptr) {
            LOG_ERR("[Metal][RendererAPI] Attempted to get device without a context [MetalRendererAPI::GetDevice]\n");
            abort();
        }

        return s_Context->m_Device;
    }

    void MetalRendererAPI::Init(Ref<GraphicsContext> context)
    {
        s_Context = CastRef<MetalContext>(context);
        
        s_Context->m_Device = MTL::CreateSystemDefaultDevice();
        s_Context->m_CommandQueue = s_Context->m_Device->newCommandQueue();

        s_Context->m_CommandBuffer = s_Context->m_CommandQueue->commandBuffer();
        s_Context->m_CommandBuffer->retain();

        CreateIntResolvePipeline();

        s_Context->m_MSAAEnabled = false;
    }

    void MetalRendererAPI::CreateIntResolvePipeline()
    {
        std::string path = EngineAssets::ShaderFilePath(ShaderPaths::ResolveInt);
        std::ifstream file(path);
        if (!file) {
            LOG_ERR("[Metal][RendererAPI] Could not open %s\n", path.c_str());
            abort();
        }

        std::stringstream source;
        source << file.rdbuf();

        NS::Error* error = nullptr;
        MTL::Library* library = s_Context->m_Device->newLibrary(NS::String::string(source.str().c_str(), NS::UTF8StringEncoding), nullptr, &error);
        if (!library) {
            LOG_ERR("[Metal][RendererAPI] Failed to compile int resolve kernel: %s\n", error ? error->localizedDescription()->utf8String() : "unknown error");
            abort();
        }

        MTL::Function* function = library->newFunction(NS::String::string(s_ResolveIntFunction, NS::UTF8StringEncoding));
        s_Context->m_ResolveIntPipeline = s_Context->m_Device->newComputePipelineState(function, &error);
        if (!s_Context->m_ResolveIntPipeline) {
            LOG_ERR("[Metal][RendererAPI] Failed to create int resolve pipeline: %s\n", error ? error->localizedDescription()->utf8String() : "unknown error");
            abort();
        }

        function->release();
        library->release();
    }

    void MetalRendererAPI::QueueIntResolve(MTL::Texture* multisampled, MTL::Texture* resolved)
    {
        s_Context->m_PendingIntResolves.emplace_back(multisampled, resolved);
    }

    void MetalRendererAPI::EncodeIntResolves()
    {
        THN_PROFILE_FUNCTION();
        MTL::ComputeCommandEncoder* encoder = s_Context->m_CommandBuffer->computeCommandEncoder();
        encoder->setComputePipelineState(s_Context->m_ResolveIntPipeline);

        for (auto& [src, dst] : s_Context->m_PendingIntResolves) {
            encoder->setTexture(src, 0);
            encoder->setTexture(dst, 1);

            MTL::Size threadgroup = MTL::Size::Make(16, 16, 1);
            MTL::Size groups = MTL::Size::Make((dst->width() + 15) / 16, (dst->height() + 15) / 16, 1);
            encoder->dispatchThreadgroups(groups, threadgroup);
        }

        encoder->endEncoding();
        s_Context->m_PendingIntResolves.clear();
    }

    void MetalRendererAPI::SetViewport(uint32_t x, uint32_t y, uint32_t width, uint32_t height)
    {
        THN_PROFILE_FUNCTION();
        s_Context->m_Viewport = {
            (double)x,
            (double)y,
            (double)width,
            (double)height,
            0.0,
            1.0
        };
    }

    void MetalRendererAPI::SetClearColor(const Vec4f& color)
    {
        THN_PROFILE_FUNCTION();
        s_Context->m_ClearColor.red = color.X;
        s_Context->m_ClearColor.green = color.Y;
        s_Context->m_ClearColor.blue = color.Z;
        s_Context->m_ClearColor.alpha = color.W;

        s_Context->m_MainView->setClearColor(
            MTL::ClearColor(
                color.X,
                color.Y,
                color.Z,
                color.W
            )
        );
    }

    void MetalRendererAPI::Clear()
    {
        THN_PROFILE_FUNCTION();
        if (s_Context->m_RenderCommandEncoder == nullptr) {
            Prepare();
        }

        auto frameRenderColorAttatchment = s_Context->m_RenderPassDescriptor->colorAttachments()->object(0);
        // frameRenderColorAttatchment->setTexture(nullptr);
        frameRenderColorAttatchment->setLoadAction(MTL::LoadActionClear);
        frameRenderColorAttatchment->setClearColor(s_Context->m_ClearColor);
    }

    void MetalRendererAPI::Clear(Vec4f color)
    {
        THN_PROFILE_FUNCTION();
        SetClearColor(color);
        Clear();
    }

    void MetalRendererAPI::Prepare() {
        THN_PROFILE_FUNCTION();

        switch (s_Context->m_CommandBuffer->status()) {
            case(MTL::CommandBufferStatusNotEnqueued): {
                // Command buffer has never been used. Nothing to do
                break;
            }
            case(MTL::CommandBufferStatusEnqueued): {
                // Command buffer has been enqueued but not scheduled, we should commit
                Commit();
                Prepare();
                return;
            }
            case(MTL::CommandBufferStatusScheduled): {
                // Buffer is scheduled to be executed, wait until it is completed
                // then call this method again to catch any errors
                // s_Context->m_CommandBuffer->waitUntilCompleted();
                // return Prepare();
            }
            case(MTL::CommandBufferStatusCompleted): { 
                s_Context->m_CommandBuffer->release();

                s_Context->m_CommandBuffer = s_Context->m_CommandQueue->commandBuffer();
                s_Context->m_CommandBuffer->retain();
                break;
            }
            case(MTL::CommandBufferStatusCommitted): {
                // We should never reach this state, but if we do, log it and abort
                LOG_ERR("[Metal][RendererAPI] Command buffer status committed [MetalRendererAPI::Prepare]\n");
                abort();
                break;
            }
            case(MTL::CommandBufferStatusError): {
                // Log the error
                LOG_ERR("[Metal][RendererAPI] Command buffer status error: %s", s_Context->m_CommandBuffer->error()->description()->utf8String());
                abort();
                break;
            }
        }

        if (s_Context->m_RenderPassDescriptor == nullptr || s_Context->m_RenderPassDescriptor == s_Context->m_MainRenderPassDescriptor) {
            THN_PROFILE_SCOPE("MetalRendererAPI::Prepare::UpdateMainRenderPass");

            MTL::RenderPassDescriptor* newDescriptor = s_Context->m_MainView->currentRenderPassDescriptor();
            if (newDescriptor == nullptr) {
                // Drawable not ready yet — happens mid-resize. Skip this frame.
                return;
            }

            s_Context->m_MainRenderPassDescriptor = newDescriptor;
            s_Context->m_RenderPassDescriptor = s_Context->m_MainRenderPassDescriptor;

            MTL::RenderPassColorAttachmentDescriptor* color = newDescriptor->colorAttachments()->object(0);
            if (s_Context->m_MainPassClear) {
                color->setLoadAction(MTL::LoadActionClear);
                color->setClearColor(s_Context->m_MainPassClearColor);
            } else if (s_Context->m_MainPassFresh) {
                color->setLoadAction(MTL::LoadActionClear);
                color->setClearColor(MTL::ClearColor::Make(0.0, 0.0, 0.0, 1.0));
            } else {
                color->setLoadAction(MTL::LoadActionLoad);
            }
            s_Context->m_MainPassFresh = false;
            s_Context->m_MainPassClear = false;

            NS::Size drawableSize = s_Context->m_MainView->drawableSize();
            RendererConfig::SetViewport(0, 0, drawableSize.width, drawableSize.height);
        }

        {
            THN_PROFILE_SCOPE("MetalRendererAPI::Prepare::CreateRenderCommandEncoder");
            s_Context->m_RenderCommandEncoder = s_Context->m_CommandBuffer->renderCommandEncoder(s_Context->m_RenderPassDescriptor);
            s_Context->m_RenderCommandEncoder->retain();
        }
    }
    
    void MetalRendererAPI::EncodeFrameCapture(MTL::Texture* texture) {
        uint32_t width = (uint32_t)texture->width();
        uint32_t height = (uint32_t)texture->height();
        size_t rowBytes = (size_t)width * 4;

        MTL::Buffer* buffer = GetDevice()->newBuffer(rowBytes * height, MTL::ResourceStorageModeShared);

        MTL::BlitCommandEncoder* blit = s_Context->m_CommandBuffer->blitCommandEncoder();
        blit->copyFromTexture(texture, 0, 0, MTL::Origin(0, 0, 0), MTL::Size(width, height, 1), buffer, 0, rowBytes, rowBytes * height);
        blit->endEncoding();

        FrameCapture::Layout layout = texture->pixelFormat() == MTL::PixelFormatRGBA8Unorm ? FrameCapture::Layout::RGBA : FrameCapture::Layout::BGRA;
        // Metal runs completion handlers one at a time, and a slow one holds up later frames, so only hand off here
        s_Context->m_CommandBuffer->addCompletedHandler([buffer, width, height, layout](MTL::CommandBuffer*) {
            FrameCapture::Submit((uint8_t*)buffer->contents(), width, height, layout, false, [buffer] { buffer->release(); });
        });
    }

    void MetalRendererAPI::Commit() {
        THN_PROFILE_FUNCTION();

        if (s_Context->m_RenderCommandEncoder == nullptr) {
            LOG_ERR("[Metal][RendererAPI] Attempted to commit without a render command encoder [MetalRendererAPI::Commit]\n");
            return;
        }

        {
            THN_PROFILE_SCOPE("MetalRendererAPI::Commit::EndEncoding");
            s_Context->m_RenderCommandEncoder->endEncoding();
            if (s_Context->m_RenderCommandEncoder) {
                s_Context->m_RenderCommandEncoder->release();
            }
            s_Context->m_RenderCommandEncoder = nullptr;
        }

        if (!s_Context->m_PendingIntResolves.empty())
            EncodeIntResolves();

        bool presented = false;
        {
            THN_PROFILE_SCOPE("MetalRendererAPI::Commit::PresentDrawable");
            if (s_Context->m_RenderPassDescriptor == s_Context->m_MainRenderPassDescriptor) {
                CA::MetalDrawable* drawable = s_Context->m_MainView->currentDrawable();
                if (drawable) {
                    if (FrameCapture::ShouldCapture())
                        EncodeFrameCapture(drawable->texture());

                    s_Context->m_CommandBuffer->presentDrawable(drawable);
                    presented = true;
                }
            }
        }

        {
            THN_PROFILE_SCOPE("MetalRendererAPI::Commit::Commit&WaitUntilScheduled");
            s_Context->m_CommandBuffer->commit();
            s_Context->m_CommandBuffer->waitUntilScheduled();
        }

        // MTKView only releases currentDrawable in draw()
        if (presented) {
            s_Context->m_MainView->draw();
            s_Context->m_MainPassFresh = true;
        }
    }

    void MetalRendererAPI::BeginMainPass(bool clear, const Vec4f& color)
    {
        THN_PROFILE_FUNCTION();
        if (s_Context->m_RenderCommandEncoder) {
            LOG_ERR("[Metal][RendererAPI] BeginMainPass while another pass is encoding\n");
            abort();
        }

        s_Context->m_MainPassClear = clear;
        s_Context->m_MainPassClearColor = MTL::ClearColor::Make(color.X, color.Y, color.Z, color.W);
        s_Context->m_RenderPassDescriptor = s_Context->m_MainRenderPassDescriptor;
        Prepare();
    }

    void MetalRendererAPI::EndMainPass()
    {
        THN_PROFILE_FUNCTION();
        if (!s_Context->m_RenderCommandEncoder)
            return;

        s_Context->m_RenderCommandEncoder->endEncoding();
        s_Context->m_RenderCommandEncoder->release();
        s_Context->m_RenderCommandEncoder = nullptr;
    }

    MTL::RenderPassDescriptor* MetalRendererAPI::GetCurrentRenderPass()
    {
        return s_Context->m_RenderPassDescriptor;
    }

    bool MetalRendererAPI::IsEncoding()
    {
        return s_Context->m_RenderCommandEncoder != nullptr;
    }

    uint32_t MetalRendererAPI::GetRenderPassSampleCount()
    {
        MTL::Texture* target = s_Context->m_RenderPassDescriptor->colorAttachments()->object(0)->texture();
        return target ? (uint32_t)target->sampleCount() : 1;
    }

    void MetalRendererAPI::SetMSAA(bool enabled)
    {
        THN_PROFILE_FUNCTION();
        s_Context->m_MSAAEnabled = enabled;
    }

    Mat4f MetalRendererAPI::ToClipSpace(const Mat4f& viewProj) const
    {
        // Metal clips depth to 0..1
        Mat4f result = viewProj;
        for (int column = 0; column < 4; column++)
            result[2][column] = (viewProj[2][column] + viewProj[3][column]) * 0.5f;

        return result;
    }

    void MetalRendererAPI::DrawIndexed(const int numIndices, PrimativeType type)
    {
        THN_PROFILE_FUNCTION();
        if (s_Context->m_RenderCommandEncoder == nullptr) {
            Prepare();
        }

        // No drawable yet (mid-resize): skip the draw
        if (s_Context->m_RenderCommandEncoder == nullptr)
            return;

        {
            THN_PROFILE_SCOPE("MetalRendererAPI::DrawIndexed::SetVertexBuffer");
            s_Context->m_RenderCommandEncoder->setVertexBuffer(s_Context->m_VertexBuffer, 0, 0);
        }

        switch (type)
        {
            case PrimativeType::TRIANGLES:
                s_Context->m_RenderCommandEncoder->drawIndexedPrimitives(MTL::PrimitiveTypeTriangle, numIndices, MTL::IndexTypeUInt32, s_Context->m_IndexBuffer, 0, 3);
                break;

            case PrimativeType::LINES:
                s_Context->m_RenderCommandEncoder->drawIndexedPrimitives(MTL::PrimitiveTypeLine, numIndices, MTL::IndexTypeUInt32, s_Context->m_IndexBuffer, 0, 2);
                break;

            default:
                break;
        }
    }

    void MetalRendererAPI::DrawElementsBaseVertex(PrimativeType mode, uint32_t size, PrimativeDataType type, void* indices, uint32_t base)
    {
        THN_PROFILE_FUNCTION();
        if (s_Context->m_RenderCommandEncoder == nullptr) {
            Prepare();
        }

        // No drawable yet (mid-resize): skip the draw
        if (s_Context->m_RenderCommandEncoder == nullptr)
            return;

        {
            THN_PROFILE_SCOPE("MetalRendererAPI::DrawIndexed::SetVertexBuffer");
            s_Context->m_RenderCommandEncoder->setVertexBuffer(s_Context->m_VertexBuffer, 0, 0);
        }
        
        MTL::IndexType indexType;
        NS::UInteger instanceCount = 1;
        switch (type)
        {
            case PrimativeDataType::UNSIGNED_BYTE:
                // TODO: Figure out how to get 8 bit boys
                indexType = MTL::IndexTypeUInt16;
                break;
            case PrimativeDataType::UNSIGNED_SHORT:
                indexType = MTL::IndexTypeUInt16;
                break;
            case PrimativeDataType::UNSIGNED_INT:
                indexType = MTL::IndexTypeUInt32;
                break;
            default:
                indexType = MTL::IndexTypeUInt16;
                break;
        }
        
        switch (mode)
        {
            case PrimativeType::TRIANGLES:
                s_Context->m_RenderCommandEncoder->drawIndexedPrimitives(MTL::PrimitiveTypeTriangle, size, indexType, s_Context->m_IndexBuffer, (NS::UInteger)indices, 1, base, 0);
                break;

            case PrimativeType::LINES:
                s_Context->m_RenderCommandEncoder->drawIndexedPrimitives(MTL::PrimitiveTypeLine, size, indexType, s_Context->m_IndexBuffer, (NS::UInteger)indices, 1, base, 0);
                break;

            default:
                break;
        }
    }


    void MetalRendererAPI::InvalidateMainRenderPass() {
        // Called from the notification thread when a zoom/fullscreen transition
        // invalidates the current drawable. Nulling both pointers forces
        // Prepare() to call currentRenderPassDescriptor() on the new drawable.
        // Safe to write from the notification thread — Prepare() checks for
        // null before dereferencing and skips the frame if not ready yet.
        if (s_Context) {
            s_Context->m_MainRenderPassDescriptor = nullptr;
            s_Context->m_RenderPassDescriptor = nullptr;
        }
    }

    void MetalRendererAPI::BindRenderPass(MTL::RenderPassDescriptor* renderPass, MTL::Viewport viewport) {
        THN_PROFILE_FUNCTION();
        if (s_Context->m_RenderCommandEncoder) {
            LOG_ERR("[MetalRendererAPI][BindRenderPass] Attempted to bind a render pass before committing the previous!\n");
            abort();
        }

        s_Context->m_RenderPassDescriptor = renderPass;
        s_Context->m_Viewport = viewport;
    }

    void MetalRendererAPI::UnbindRenderPass() {
        THN_PROFILE_FUNCTION();
        if (s_Context->m_RenderCommandEncoder) {
            RendererConfig::Commit();
        }


        s_Context->m_RenderPassDescriptor = nullptr;
    }

    void MetalRendererAPI::BindVertexBuffer(MTL::Buffer* vertexBuffer) {
        THN_PROFILE_FUNCTION();
        s_Context->m_VertexBuffer = vertexBuffer;
    }

    void MetalRendererAPI::BindIndexBuffer(MTL::Buffer* indexBuffer) {
        THN_PROFILE_FUNCTION();
        s_Context->m_IndexBuffer = indexBuffer;
    }

    void MetalRendererAPI::BindPipeline(MTL::RenderPipelineState* state, MTL::DepthStencilState* depthState) {
        THN_PROFILE_FUNCTION();
        if (!s_Context->m_RenderCommandEncoder)
            return;

        s_Context->m_RenderCommandEncoder->setRenderPipelineState(state);
        s_Context->m_RenderCommandEncoder->setCullMode(MTL::CullModeFront);

        if (s_Context->m_RenderPassDescriptor->depthAttachment()->texture())
            s_Context->m_RenderCommandEncoder->setDepthStencilState(depthState);
    }

    void MetalRendererAPI::BindShaderVertexBuffer(MTL::Buffer* buffer, uint32_t offset, uint32_t index) {
        THN_PROFILE_FUNCTION();
        if (!s_Context->m_RenderCommandEncoder)
            return;

        s_Context->m_RenderCommandEncoder->setVertexBuffer(buffer, offset, index);
    }

    void MetalRendererAPI::BindShaderFragmentBuffer(MTL::Buffer* buffer, uint32_t offset, uint32_t index) {
        THN_PROFILE_FUNCTION();
        if (!s_Context->m_RenderCommandEncoder)
            return;

        s_Context->m_RenderCommandEncoder->setFragmentBuffer(buffer, offset, index);
    }

    void MetalRendererAPI::BindShaderVertexBytes(const void* data, uint32_t size, uint32_t index) {
        THN_PROFILE_FUNCTION();
        if (!s_Context->m_RenderCommandEncoder)
            return;

        s_Context->m_RenderCommandEncoder->setVertexBytes(data, size, index);
    }

    void MetalRendererAPI::BindShaderFragmentBytes(const void* data, uint32_t size, uint32_t index) {
        THN_PROFILE_FUNCTION();
        if (!s_Context->m_RenderCommandEncoder)
            return;

        s_Context->m_RenderCommandEncoder->setFragmentBytes(data, size, index);
    }

    void MetalRendererAPI::BindTexture2D(MTL::Texture* texture, uint32_t slot) {
        THN_PROFILE_FUNCTION();
        if (!s_Context->m_RenderCommandEncoder)
            return;

        s_Context->m_RenderCommandEncoder->setFragmentTexture(texture, slot);
    }

    void MetalRendererAPI::BindShaderFragmentTexture(MTL::Texture* texture, uint32_t slot) {
        THN_PROFILE_FUNCTION();
        if (!s_Context->m_RenderCommandEncoder)
            return;

        s_Context->m_RenderCommandEncoder->setFragmentTexture(texture, slot);
    }

}
