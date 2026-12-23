#include "ShaderParameters.h"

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

    namespace DifferenceText {
        constexpr char Texture[]   = "texture ";
        constexpr char Missing[]   = " is missing";
        constexpr char Extra[]     = " is extra";
        constexpr char Is[]        = " is a ";
        constexpr char InsteadOf[] = " instead of a ";
    }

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
                differences.push_back(name + DifferenceText::Missing);
            else if (found->second != type)
                differences.push_back(name + DifferenceText::Is + GetTypeName(found->second) + DifferenceText::InsteadOf + GetTypeName(type));
        }

        for (const auto& [name, type] : actual.Values) {
            if (Values.count(name) == 0)
                differences.push_back(name + DifferenceText::Extra);
        }

        for (const std::string& name : Textures) {
            if (actual.Textures.count(name) == 0)
                differences.push_back(DifferenceText::Texture + name + DifferenceText::Missing);
        }

        for (const std::string& name : actual.Textures) {
            if (Textures.count(name) == 0)
                differences.push_back(DifferenceText::Texture + name + DifferenceText::Extra);
        }

        return differences;
    }
}
