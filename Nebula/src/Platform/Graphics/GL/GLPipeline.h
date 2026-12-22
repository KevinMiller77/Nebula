#pragma once

#include <Graphics/Pipeline.h>

namespace Nebula {
    class GLPipeline : public Pipeline{
    public:
        GLPipeline(const PipelineSpecification& spec);
        virtual ~GLPipeline() override = default;

        virtual const PipelineSpecification& GetSpec() const override { return m_Specification; }

        virtual void Bind() override;

    private:
		PipelineSpecification m_Specification;
    };
}