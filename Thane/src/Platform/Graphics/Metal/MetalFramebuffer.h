#pragma once

#include <Graphics/Framebuffer.h>
#include <Metal/MTLRenderCommandEncoder.hpp>
#include <Metal/MTLRenderPass.hpp>
#include <Metal/MTLTexture.hpp>

namespace MTK {
    class View;
}

namespace MTL {
    class RenderPipelineColorAttachmentDescriptor;
    class RenderPassColorAttachmentDescriptor;
    class RenderPassDepthAttachmentDescriptor;
    class RenderPassStencilAttachmentDescriptor;
    class RenderPassDescriptor;
    class Texture;
}

namespace Thane {
    class MetalFramebuffer : public Framebuffer
    {
    public:
        MetalFramebuffer(const FramebufferSpecification& spec);
        virtual ~MetalFramebuffer();

        virtual void Bind() override;
        virtual void Unbind() override;

        virtual void Resize(uint32 width, uint32 height) override;
        virtual int ReadPixel(uint32 colorAttachmentID, int x, int y) override;
        
        void ClearTextureAttachment(uint32 attachmentID, const int value) override;
        void ClearTextureAttachment(uint32 attachmentID, const float value) override;
		
        void* GetRendererID() const override;
		void* GetDepthAttachmentRendererID() const override;
		std::vector<void*> GetColorAttachmentsRendererID() const override;
		Ref<Texture2D> GetColorTexture(uint32 index = 0) const override;
		
        const FramebufferSpecification& GetSpecification() const override;

    private:
        void Invalidate();
        void ReleaseAttachments();
        MTL::Texture* CreateTexture(MTL::PixelFormat format, uint32 samples, MTL::TextureUsage usage, MTL::StorageMode storage);
        void AddColorAttachment(MTL::PixelFormat format, MTL::ClearColor clearColor);

        FramebufferSpecification m_Specification;

        std::vector<MTL::Texture*> m_ColorAttachments;
        std::vector<MTL::Texture*> m_MultisampledAttachments;
        MTL::Texture* m_DepthAttachment = nullptr;
        MTL::Viewport m_Viewport;

        MTL::RenderPassDescriptor* m_RenderPassDescriptor = nullptr;
    };
}
