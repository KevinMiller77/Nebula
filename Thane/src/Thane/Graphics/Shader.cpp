#include "Shader.h"
#include <Graphics/RendererConfig.h>
#include <Graphics/ShaderNames.h>

#include <Core/PlatformInfo.h>
#ifdef THN_GAPI_OPENGL
#include <Platform/Graphics/GL/GLShader.h>
#endif
#ifdef THN_GAPI_METAL
#include <Platform/Graphics/Metal/MetalShader.h>
#endif

namespace Thane{

    Ref<Shader> Shader::Create(const std::string& pathWithoutExtension)
    {
        std::string path = pathWithoutExtension + FileExtension();
        switch (RendererAPI::GetAPI())
		{
			case RendererAPI::API::None:    LOG_ERR("RendererAPI::None is currently not supported!\n"); return nullptr;
#ifdef THN_GAPI_OPENGL
			case RendererAPI::API::OpenGL:  return CreateRef<GLShader>(path);
#endif
#ifdef THN_GAPI_METAL
			case RendererAPI::API::Metal:   return CreateRef<MetalShader>(path);
#endif
            default:                        return nullptr;
		}

		LOG_ERR("[Shader] Unknown RendererAPI]!\n");
		return nullptr;
    }   

    std::string Shader::FileExtension()
    {
        switch (RendererAPI::GetAPI())
		{
			case RendererAPI::API::Metal:   return ShaderExtensions::Metal;
			case RendererAPI::API::OpenGL:  return ShaderExtensions::OpenGL;
            default:                        return "";
		}
    }

    Ref<Shader> Shader::Create(const Builtin::BuiltInShader& shaderSrc)
    {
        switch (RendererAPI::GetAPI())
		{
			case RendererAPI::API::None:    LOG_ERR("RendererAPI::None is currently not supported!\n"); return nullptr;
#ifdef THN_GAPI_OPENGL
			case RendererAPI::API::OpenGL:  return CreateRef<GLShader>(shaderSrc);
#endif
#ifdef THN_GAPI_METAL
			case RendererAPI::API::Metal:   return CreateRef<MetalShader>(shaderSrc);
#endif
            default:                        return nullptr;
		}

		LOG_ERR("[Shader] Unknown RendererAPI!\n");
		return nullptr;
    }   

    ShaderUniform::ShaderUniform(const std::string& name, ShaderUniformType type, uint32_t size, uint32_t offset)
		: m_Name(name), m_Type(type), m_Size(size), m_Offset(offset)
	{
	}
    
    void ShaderLibrary::Add(Ref<Shader> shader)
    {
        const std::string name = shader->GetName();
        if (Exists(name)) LOG_WRN("Shader already exists!\n");
        shaders[name] = shader;
    }

    Ref<Shader> ShaderLibrary::Load(const std::string& pathWithoutExtension)
    {
        auto shader = Shader::Create(pathWithoutExtension);
        
        Add(shader);
        
        return shader;
    }
    
    // Ref<Shader> ShaderLibrary::Load(const std::string name, const std::string& filepath)
    // {
    //     auto shader = Shader::Create(filepath);
    //     Add(shader);
    //     return shader;
    // }

    Ref<Shader> ShaderLibrary::Get(const std::string& name)
    {
        if (!Exists(name)) 
        {
            LOG_ERR("Shader does not exist: %s!\n", name.c_str());
            return nullptr;
        }
        return shaders[name];
    }
    bool ShaderLibrary::Exists(const std::string& name)
    {
        return shaders.find(name) != shaders.end();
    }
}