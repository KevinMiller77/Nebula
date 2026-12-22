#pragma once

#include <Graphics/Framebuffer.h>
#include <Core/NebulaCommon.h>

namespace Nebula{
    class GLFramebuffer : public Framebuffer
    {
    public:
        GLFramebuffer(const FramebufferSpecification& spec);
        virtual ~GLFramebuffer();

		virtual void Bind() override;
		virtual void Unbind() override;

		virtual void Resize(uint32 width, uint32 height) override;
        virtual int ReadPixel(uint32 colorAttachmentID, int x, int y) override;
        virtual void ClearTextureAttachment(uint32 attachmentID, const int value) override;
        virtual void ClearTextureAttachment(uint32 attachmentID, const float value) override;

        void Invalidate();

        // virtual void BindTexture(uint32_t slot = 0) const override;

		virtual void* GetRendererID() const override { return (void*)&ID; };
		virtual void* GetDepthAttachmentRendererID() const override { return (void*)&m_DepthAttachment; };
		virtual std::vector<void*> GetColorAttachmentsRendererID() const override { return m_ColorAttachments; }
		virtual Ref<Texture2D> GetColorTexture(uint32 index = 0) const override;

		virtual const FramebufferSpecification& GetSpecification() const override { return Spec; }
    private:
        uint32 ID;
      
        FramebufferSpecification Spec;

        std::vector<FramebufferTextureSpecification> m_ColorAttachmentSpecs;
        FramebufferTextureSpecification m_DepthAttachmentSpec = FramebufferTextureFormat::Depth; 

        std::vector<void*> m_ColorAttachments;
        uint32_t m_DepthAttachment;
    };
}