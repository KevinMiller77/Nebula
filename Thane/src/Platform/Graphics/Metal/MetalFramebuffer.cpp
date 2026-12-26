#include "MetalFramebuffer.h"

#include <Graphics/Framebuffer.h>
#include <Graphics/RenderPass.h>

#include <AppKit/AppKit.hpp>
#include <Graphics/RendererConfig.h>
#include <Metal/MTLPixelFormat.hpp>
#include <Metal/MTLRenderPass.hpp>
#include <Metal/Metal.hpp>
#include <MetalKit/MetalKit.hpp>

#include <Platform/Graphics/Metal/MetalRendererAPI.h>
#include <Platform/Graphics/Metal/MetalContext.h>
#include <Platform/Graphics/Metal/MetalTexture2D.h>
#include <cstddef>
#include <objc/NSObjCRuntime.h>

namespace Thane {
    MetalFramebuffer::MetalFramebuffer(const FramebufferSpecification& spec)
        : m_Specification(spec)
    {
        Invalidate();
    }

    MetalFramebuffer::~MetalFramebuffer() {
        ReleaseAttachments();
    }

    void MetalFramebuffer::Invalidate() {
        m_Viewport = {
            .originX = 0,
            .originY = 0,
            .width = (double)m_Specification.Width,
            .height = (double)m_Specification.Height,
            .znear = 0.0f, // TODO: Add to spec
            .zfar = 1.0f   // TODO: Add to spec
        };
        
        ReleaseAttachments();

        m_RenderPassDescriptor = MTL::RenderPassDescriptor::alloc()->init();
        for (auto att: m_Specification.Attachments.TextureAttachments) {
            switch (att.TextureFormat) {
                case FramebufferTextureFormat::RGBA8: {
                    Vec4f clear = m_Specification.ClearColor;
                    AddColorAttachment(MTL::PixelFormatBGRA8Unorm, MTL::ClearColor::Make(clear.X, clear.Y, clear.Z, clear.W));
                    break;
                }
                case FramebufferTextureFormat::RED_INT: {
                    AddColorAttachment(MTL::PixelFormatR32Sint, MTL::ClearColor::Make(-1, 0.0f, 0.0f, 0.0f));
                    break;
                }
                case FramebufferTextureFormat::DEPTH24STENCIL8: {
                    m_DepthAttachment = CreateTexture(MetalRendererAPI::DepthFormat, m_Specification.Samples, MTL::TextureUsageRenderTarget, MTL::StorageModePrivate);

                    MTL::RenderPassDepthAttachmentDescriptor* depthAttachmentDescriptor = m_RenderPassDescriptor->depthAttachment();
                    depthAttachmentDescriptor->setTexture(m_DepthAttachment);
                    depthAttachmentDescriptor->setLoadAction(MTL::LoadActionClear);
                    depthAttachmentDescriptor->setStoreAction(MTL::StoreActionDontCare);
                    depthAttachmentDescriptor->setClearDepth(1.0f);
                    break;
                }
                case FramebufferTextureFormat::None: {
                    LOG_ERR("[Metal][Framebuffer] FramebufferTextureFormat::NONE is currently not supported\n");
                    break;
                }
            }
        }
    }

    void MetalFramebuffer::ReleaseAttachments() {
        for (auto colorAttachment : m_ColorAttachments)
            colorAttachment->release();
        m_ColorAttachments.clear();

        for (auto multisampled : m_MultisampledAttachments) {
            if (multisampled)
                multisampled->release();
        }
        m_MultisampledAttachments.clear();

        if (m_DepthAttachment) {
            m_DepthAttachment->release();
            m_DepthAttachment = nullptr;
        }

        if (m_RenderPassDescriptor) {
            m_RenderPassDescriptor->release();
            m_RenderPassDescriptor = nullptr;
        }
    }

    MTL::Texture* MetalFramebuffer::CreateTexture(MTL::PixelFormat format, uint32 samples, MTL::TextureUsage usage, MTL::StorageMode storage) {
        MTL::TextureDescriptor* desc = MTL::TextureDescriptor::texture2DDescriptor(format, m_Specification.Width, m_Specification.Height, false);
        desc->setTextureType(samples > 1 ? MTL::TextureType2DMultisample : MTL::TextureType2D);
        desc->setSampleCount(samples);
        desc->setUsage(usage);
        desc->setStorageMode(storage);

        return MetalRendererAPI::GetDevice()->newTexture(desc);
    }

    void MetalFramebuffer::AddColorAttachment(MTL::PixelFormat format, MTL::ClearColor clearColor) {
        uint32 samples = m_Specification.Samples;
        bool multisampled = samples > 1;
        bool isInt = format == MTL::PixelFormatR32Sint;

        MTL::TextureUsage resolvedUsage = MTL::TextureUsageRenderTarget | MTL::TextureUsageShaderRead;
        if (multisampled && isInt)
            resolvedUsage = MTL::TextureUsageShaderWrite | MTL::TextureUsageShaderRead;

        MTL::Texture* resolved = CreateTexture(format, 1, resolvedUsage, MTL::StorageModeShared);

        MTL::RenderPassColorAttachmentDescriptor* attachment = m_RenderPassDescriptor->colorAttachments()->object(m_ColorAttachments.size());
        attachment->setLoadAction(MTL::LoadActionClear);
        attachment->setClearColor(clearColor);

        if (multisampled) {
            MTL::Texture* msaa = CreateTexture(format, samples, MTL::TextureUsageRenderTarget | MTL::TextureUsageShaderRead, MTL::StorageModePrivate);
            attachment->setTexture(msaa);

            if (isInt) {
                attachment->setStoreAction(MTL::StoreActionStore);
            } else {
                attachment->setResolveTexture(resolved);
                attachment->setStoreAction(MTL::StoreActionMultisampleResolve);
            }

            m_MultisampledAttachments.push_back(msaa);
        } else {
            attachment->setTexture(resolved);
            attachment->setStoreAction(MTL::StoreActionStore);

            m_MultisampledAttachments.push_back(nullptr);
        }

        m_ColorAttachments.push_back(resolved);
    }

    void MetalFramebuffer::Bind() {
        auto s_Context = MetalRendererAPI::s_Context;

        MetalRendererAPI::BindRenderPass(m_RenderPassDescriptor, m_Viewport);
        RendererConfig::Prepare();
        RendererConfig::Clear(m_Specification.ClearColor);
	};

    void MetalFramebuffer::Unbind() {
        for (size_t i = 0; i < m_ColorAttachments.size(); i++) {
            if (m_MultisampledAttachments[i] && m_ColorAttachments[i]->pixelFormat() == MTL::PixelFormatR32Sint)
                MetalRendererAPI::QueueIntResolve(m_MultisampledAttachments[i], m_ColorAttachments[i]);
        }

        RendererConfig::Commit();
        MetalRendererAPI::UnbindRenderPass();
	};

    void MetalFramebuffer::Resize(uint32 width, uint32 height) {
        m_Specification.Width = width;
        m_Specification.Height = height;

		Invalidate();
	};

    int MetalFramebuffer::ReadPixel(uint32 colorAttachmentID, int x, int y) {
        if (m_ColorAttachments.size() < colorAttachmentID) {
            LOG_ERR("[Metal][Framebuffer] Color attachment ID is out of bounds\n");
            return -1;
        }

        MTL::Texture* colorAttachment = m_ColorAttachments[colorAttachmentID];
        if (!colorAttachment) {
            LOG_ERR("[Metal][Framebuffer] Color attachment is null\n");
            return -1;
        }

        if (x < 0 || y < 0 || (NS::UInteger)x >= colorAttachment->width() || (NS::UInteger)y >= colorAttachment->height()) {
            return -1;
        }

        MTL::Region region = MTL::Region::Make2D(x, colorAttachment->height() - 1 - y, 1, 1);

        int pixel = -1;
        colorAttachment->getBytes(&pixel, colorAttachment->bufferBytesPerRow(), region, 0);
        return pixel;
	};

    void MetalFramebuffer::ClearTextureAttachment(uint32 attachmentID, const int value) {
        if (m_ColorAttachments.size() < attachmentID) {
            LOG_ERR("[Metal][Framebuffer] Color attachment ID is out of bounds\n");
            return;
        }

        MTL::Texture* colorAttachment = m_ColorAttachments[attachmentID];
        if (!colorAttachment) {
            LOG_ERR("[Metal][Framebuffer] Color attachment is null\n");
            return;
        }

        m_RenderPassDescriptor->colorAttachments()->object(attachmentID)->setClearColor(MTL::ClearColor::Make(value, 0.0f, 0.0f, 0.0f));
	};
    void MetalFramebuffer::ClearTextureAttachment(uint32 attachmentID, const float value) {
        if (m_ColorAttachments.size() < attachmentID) {
            LOG_ERR("[Metal][Framebuffer] Color attachment ID is out of bounds\n");
            return;
        }

        MTL::Texture* colorAttachment = m_ColorAttachments[attachmentID];
        if (!colorAttachment) {
            LOG_ERR("[Metal][Framebuffer] Color attachment is null\n");
            return;
        }

        m_RenderPassDescriptor->colorAttachments()->object(attachmentID)->setClearColor(MTL::ClearColor::Make(value, 0.0f, 0.0f, 0.0f));
	};

    void* MetalFramebuffer::GetRendererID() const {
        return nullptr;
	};
    void* MetalFramebuffer::GetDepthAttachmentRendererID() const {
        return m_DepthAttachment;
	};
    std::vector<void*> MetalFramebuffer::GetColorAttachmentsRendererID() const {
        std::vector<void*> out = {};
        for (auto colorAttachment : m_ColorAttachments) {
            out.push_back(colorAttachment);
        }
        return out;
	};
    Ref<Texture2D> MetalFramebuffer::GetColorTexture(uint32 index) const {
        if (index >= m_ColorAttachments.size()) {
            LOG_ERR("[Metal][Framebuffer] Color attachment index is out of bounds\n");
            return nullptr;
        }

        // Render targets start at the top row; loaded textures are flipped to start at the bottom
        Mat42f texCoords = { { 0.0f, 1.0f }, { 1.0f, 1.0f }, { 1.0f, 0.0f }, { 0.0f, 0.0f } };
        return CreateRef<MetalTexture2D>(m_ColorAttachments[index], texCoords);
    }

    const FramebufferSpecification& MetalFramebuffer::GetSpecification() const {
        return m_Specification;
	};
}
