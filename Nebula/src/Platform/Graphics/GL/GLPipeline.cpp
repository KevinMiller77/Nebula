#include "GLPipeline.h"
#include <glad/glad.h>

namespace Nebula {
    GLPipeline::GLPipeline(const PipelineSpecification& spec)
        : m_Specification(spec) {}

    void GLPipeline::Bind() {
        m_Specification.Shader->Bind();

        if (m_Specification.Blend == BlendMode::Alpha) {
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        } else {
            glDisable(GL_BLEND);
        }

        if (m_Specification.DepthTest)
            glEnable(GL_DEPTH_TEST);
        else
            glDisable(GL_DEPTH_TEST);

        glDepthMask(m_Specification.DepthWrite ? GL_TRUE : GL_FALSE);
    }
}
