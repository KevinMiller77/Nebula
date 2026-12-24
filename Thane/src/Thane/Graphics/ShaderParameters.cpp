#include "ShaderParameters.h"

#include <Core/ThaneCommon.h>
#include <Graphics/Material.h>

namespace Thane {
    struct TypeName {
        ShaderUniformType Type;
        const char* Name;
    };

    static constexpr TypeName s_TypeNames[] = {
        { ShaderUniformType::Bool,  "Bool" },
        { ShaderUniformType::Int,   "Int" },
        { ShaderUniformType::Float, "Float" },
        { ShaderUniformType::Vec2,  "Vec2" },
        { ShaderUniformType::Vec3,  "Vec3" },
        { ShaderUniformType::Vec4,  "Vec4" },
        { ShaderUniformType::Mat3,  "Mat3" },
        { ShaderUniformType::Mat4,  "Mat4" },
    };

    static constexpr char s_UnknownType[] = "None";

    LogStr( Texture,   "texture " );
    LogStr( Missing,   " is missing" );
    LogStr( Extra,     " is extra" );
    LogStr( Is,        " is a " );
    LogStr( InsteadOf, " instead of a " );

    const char* ShaderParameters::GetTypeName(ShaderUniformType type) {
        for (const TypeName& known : s_TypeNames) {
            if (known.Type == type)
                return known.Name;
        }

        return s_UnknownType;
    }

    ShaderUniformType ShaderParameters::GetType(const std::string& typeName) {
        for (const TypeName& known : s_TypeNames) {
            if (known.Name == typeName)
                return known.Type;
        }

        return ShaderUniformType::None;
    }

    ShaderParameters ShaderParameters::Of(const Ref<Shader>& shader) {
        ShaderParameters parameters;

        if (const ShaderBuffer* buffer = Material::FindBuffer(shader)) {
            for (const auto& [name, uniform] : buffer->Uniforms)
                parameters.Values[name] = uniform.GetType();
        }

        for (const auto& [name, texture] : shader->GetResources())
            parameters.Textures.insert(name);

        return parameters;
    }

    std::vector<std::string> ShaderParameters::FindDifferences(const ShaderParameters& actual) const {
        std::vector<std::string> differences;

        for (const auto& [name, type] : Values) {
            auto found = actual.Values.find(name);
            if (found == actual.Values.end())
                differences.push_back(name + LogStr::Missing);
            else if (found->second != type)
                differences.push_back(name + LogStr::Is + GetTypeName(found->second) + LogStr::InsteadOf + GetTypeName(type));
        }

        for (const auto& [name, type] : actual.Values) {
            if (Values.count(name) == 0)
                differences.push_back(name + LogStr::Extra);
        }

        for (const std::string& name : Textures) {
            if (actual.Textures.count(name) == 0)
                differences.push_back(LogStr::Texture + name + LogStr::Missing);
        }

        for (const std::string& name : actual.Textures) {
            if (Textures.count(name) == 0)
                differences.push_back(LogStr::Texture + name + LogStr::Extra);
        }

        return differences;
    }
}
