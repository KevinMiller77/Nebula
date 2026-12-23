#pragma once

#include <map>
#include <set>
#include <string>
#include <vector>

#include <Core/Ref.h>
#include <Graphics/Shader.h>

namespace Thane {
    struct ShaderParameters {
        std::map<std::string, ShaderUniformType> Values;
        std::set<std::string> Textures;

        static ShaderParameters Of(const Ref<Shader>& shader);

        static const char* GetTypeName(ShaderUniformType type);
        static ShaderUniformType GetType(const std::string& typeName);

        std::vector<std::string> FindDifferences(const ShaderParameters& actual) const;

        bool operator==(const ShaderParameters& other) const { return Values == other.Values && Textures == other.Textures; }
        bool operator!=(const ShaderParameters& other) const { return !(*this == other); }
    };
}
