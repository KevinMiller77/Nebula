#pragma once

#include <Core/Ref.h>

#include "Shader.h"
#include "Buffer.h"

namespace Nebula{
    enum class BlendMode {
        None,
        Alpha,
    };

    struct PipelineSpecification
    {
        Ref<Nebula::Shader> Shader;
        BufferLayout        Layout;

        BlendMode           Blend = BlendMode::None;

        bool                DepthTest = true;
        bool                DepthWrite = true;
    };

    class Pipeline
    {
    public:
        virtual ~Pipeline() = default;

        virtual const PipelineSpecification& GetSpec() const = 0;

        virtual void Bind() = 0;

        static Ref<Pipeline> Create(const PipelineSpecification& spec);
    };
}
