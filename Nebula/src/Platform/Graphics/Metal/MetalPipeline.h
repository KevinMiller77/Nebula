#pragma once

#include <Graphics/Pipeline.h>

#include <map>
#include <vector>

namespace MTL {
    class RenderPipelineDescriptor;
    class RenderPipelineState;
    class DepthStencilState;
}

namespace Nebula {
    class MetalPipeline : public Pipeline {
    public:
        MetalPipeline(const PipelineSpecification& spec);
        virtual ~MetalPipeline() override;

        virtual const PipelineSpecification& GetSpec() const override { return m_Specification; }

        virtual void Bind() override;

    private:
        void Invalidate();
        void ReleaseStates();
        MTL::RenderPipelineState* GetState();

        PipelineSpecification m_Specification;
        MTL::RenderPipelineDescriptor* m_Descriptor = nullptr;
        MTL::DepthStencilState* m_DepthState = nullptr;
        // Keyed by the bound pass: sample count, depth format, then each color format
        std::map<std::vector<uint64_t>, MTL::RenderPipelineState*> m_States;
        uint32_t m_ShaderVersion = 0;
    };
}
