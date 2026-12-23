#include <doctest/doctest.h>

#include <Graphics/ShaderParameters.h>

using namespace Thane;

TEST_SUITE("ShaderParameters") {
    TEST_CASE("Every difference between two versions of a shader is found") {
        ShaderParameters saved;
        saved.Values = { { "Speed", ShaderUniformType::Float }, { "Color", ShaderUniformType::Vec4 }, { "Time", ShaderUniformType::Float } };
        saved.Textures = { "u_Noise" };
        CHECK(saved.FindDifferences(saved).empty());

        ShaderParameters actual;
        actual.Values = { { "Speed", ShaderUniformType::Float }, { "Color", ShaderUniformType::Vec3 }, { "Wind", ShaderUniformType::Float } };
        actual.Textures = { "u_Leaves" };

        std::vector<std::string> differences = saved.FindDifferences(actual);
        CHECK(differences == std::vector<std::string> {
            "Color is a Vec3 instead of a Vec4",
            "Time is missing",
            "Wind is extra",
            "texture u_Noise is missing",
            "texture u_Leaves is extra",
        });
    }
}
