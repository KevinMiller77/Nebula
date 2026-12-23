#include "MetalPipeline.h"

#include <Platform/Graphics/Metal/MetalRendererAPI.h>
#include <Platform/Graphics/Metal/MetalShader.h>

#include <Metal/Metal.hpp>

namespace Thane {
    static constexpr uint32_t MaxColorAttachments = 4;

    static MTL::VertexFormat ToMetalVertexFormat(ShaderDataType type) {
        switch (type) {
            case ShaderDataType::Float:    return MTL::VertexFormatFloat;
            case ShaderDataType::Float2:   return MTL::VertexFormatFloat2;
            case ShaderDataType::Float3:   return MTL::VertexFormatFloat3;
            case ShaderDataType::Float4:   return MTL::VertexFormatFloat4;
            case ShaderDataType::Mat3:     return MTL::VertexFormatFloat3;
            case ShaderDataType::Mat4:     return MTL::VertexFormatFloat4;
            case ShaderDataType::Int:      return MTL::VertexFormatInt;
            case ShaderDataType::Int2:     return MTL::VertexFormatInt2;
            case ShaderDataType::Int3:     return MTL::VertexFormatInt3;
            case ShaderDataType::Int4:     return MTL::VertexFormatInt4;
            case ShaderDataType::Bool:     return MTL::VertexFormatChar;
            default: break;
        }

        LOG_ERR("[Metal][Pipeline] Unknown ShaderDataType!\n");
        abort();
    }

    static MTL::VertexDescriptor* CreateVertexDescriptor(const BufferLayout& layout) {
        MTL::VertexDescriptor* descriptor = MTL::VertexDescriptor::alloc()->init();

        MTL::VertexBufferLayoutDescriptor* bufferLayout = descriptor->layouts()->object(0);
        bufferLayout->setStepFunction(MTL::VertexStepFunctionPerVertex);
        bufferLayout->setStride(layout.GetStride());
        bufferLayout->setStepRate(1);

        uint32_t attributeIndex = 0;
        for (const BufferElement& element : layout) {
            // Matrices take one attribute per column
            bool isMatrix = element.Type == ShaderDataType::Mat3 || element.Type == ShaderDataType::Mat4;
            uint32_t columns = isMatrix ? element.GetComponentCount() : 1;
            uint32_t columnSize = element.Size / columns;

            for (uint32_t i = 0; i < columns; i++) {
                MTL::VertexAttributeDescriptor* attribute = descriptor->attributes()->object(attributeIndex++);
                attribute->setFormat(ToMetalVertexFormat(element.Type));
                attribute->setOffset(element.Offset + i * columnSize);
                attribute->setBufferIndex(0);
            }
        }

        return descriptor;
    }

    MetalPipeline::MetalPipeline(const PipelineSpecification& spec)
        : m_Specification(spec) {
        MTL::DepthStencilDescriptor* depthDesc = MTL::DepthStencilDescriptor::alloc()->init();
        depthDesc->setDepthCompareFunction(spec.DepthTest ? MTL::CompareFunctionLessEqual : MTL::CompareFunctionAlways);
        depthDesc->setDepthWriteEnabled(spec.DepthWrite);
        m_DepthState = MetalRendererAPI::GetDevice()->newDepthStencilState(depthDesc);
        depthDesc->release();

        Invalidate();
    }

    MetalPipeline::~MetalPipeline() {
        ReleaseStates();

        if (m_DepthState)
            m_DepthState->release();
    }

    void MetalPipeline::ReleaseStates() {
        for (auto& [key, state] : m_States)
            state->release();
        m_States.clear();

        if (m_Descriptor)
            m_Descriptor->release();
        m_Descriptor = nullptr;
    }

    void MetalPipeline::Invalidate() {
        ReleaseStates();

        Ref<MetalShader> shader = CastRef<MetalShader>(m_Specification.Shader);
        m_ShaderVersion = shader->GetVersion();

        m_Descriptor = MTL::RenderPipelineDescriptor::alloc()->init();
        m_Descriptor->setVertexFunction(shader->GetVertexFunction());
        m_Descriptor->setFragmentFunction(shader->GetFragmentFunction());

        MTL::VertexDescriptor* vertexDescriptor = CreateVertexDescriptor(m_Specification.Layout);
        m_Descriptor->setVertexDescriptor(vertexDescriptor);
        vertexDescriptor->release();
    }

    MTL::RenderPipelineState* MetalPipeline::GetState() {
        MTL::RenderPassDescriptor* pass = MetalRendererAPI::GetCurrentRenderPass();

        MTL::Texture* depthTexture = pass->depthAttachment()->texture();
        MTL::PixelFormat depthFormat = depthTexture ? depthTexture->pixelFormat() : MTL::PixelFormatInvalid;

        std::vector<uint64_t> key = { MetalRendererAPI::GetRenderPassSampleCount(), (uint64_t)depthFormat };
        MTL::PixelFormat colorFormats[MaxColorAttachments];
        for (uint32_t i = 0; i < MaxColorAttachments; i++) {
            MTL::Texture* texture = pass->colorAttachments()->object(i)->texture();
            colorFormats[i] = texture ? texture->pixelFormat() : MTL::PixelFormatInvalid;
            key.push_back((uint64_t)colorFormats[i]);
        }

        auto it = m_States.find(key);
        if (it != m_States.end())
            return it->second;

        bool blend = m_Specification.Blend == BlendMode::Alpha;
        for (uint32_t i = 0; i < MaxColorAttachments; i++) {
            bool isInt = colorFormats[i] == MTL::PixelFormatR32Sint;

            MTL::RenderPipelineColorAttachmentDescriptor* color = m_Descriptor->colorAttachments()->object(i);
            color->setPixelFormat(colorFormats[i]);
            color->setBlendingEnabled(blend && !isInt && colorFormats[i] != MTL::PixelFormatInvalid);
            color->setSourceRGBBlendFactor(MTL::BlendFactorSourceAlpha);
            color->setDestinationRGBBlendFactor(MTL::BlendFactorOneMinusSourceAlpha);
            color->setSourceAlphaBlendFactor(MTL::BlendFactorOne);
            color->setDestinationAlphaBlendFactor(MTL::BlendFactorOneMinusSourceAlpha);
        }

        m_Descriptor->setDepthAttachmentPixelFormat(depthFormat);
        m_Descriptor->setRasterSampleCount(key[0]);

        NS::Error* error = nullptr;
        MTL::RenderPipelineState* state = MetalRendererAPI::GetDevice()->newRenderPipelineState(m_Descriptor, &error);
        if (!state) {
            LOG_ERR("[Metal][Pipeline] Failed to create pipeline state for %s (%llu samples): %s\n",
                m_Specification.Shader->GetName().c_str(), key[0],
                error ? error->localizedDescription()->utf8String() : "unknown error");
            abort();
        }

        m_States[key] = state;
        return state;
    }

    void MetalPipeline::Bind() {
        if (CastRef<MetalShader>(m_Specification.Shader)->GetVersion() != m_ShaderVersion)
            Invalidate();

        if (!MetalRendererAPI::IsEncoding())
            return;

        MetalRendererAPI::BindPipeline(GetState(), m_DepthState);
    }
}
