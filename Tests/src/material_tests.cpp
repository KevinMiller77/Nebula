#include <doctest/doctest.h>

#include <yaml-cpp/yaml.h>

#include <Graphics/Material.h>

#include "fake_shader.h"

using namespace Thane;

static Ref<FakeShader> WindShader() {
    Ref<FakeShader> shader = CreateRef<FakeShader>();
    shader->AddValue("Speed", ShaderUniformType::Float, 4);
    shader->AddValue("Steps", ShaderUniformType::Int, 4);
    shader->AddValue("Direction", ShaderUniformType::Vec2, 8);
    shader->AddValue("Color", ShaderUniformType::Vec4, 16);

    return shader;
}

TEST_SUITE("Material") {
    TEST_CASE("A value of the wrong type or name is skipped") {
        Ref<Material> material = Material::Create(WindShader());
        material->Set("Speed", 2.0f);
        material->Set("Steps", 3);

        material->Set("Speed", 7);
        material->Set("Steps", Vec4f(1.0f));
        material->Set("Rain", 1.0f);

        CHECK(material->Get<float>("Speed") == 2.0f);
        CHECK(material->Get<int>("Steps") == 3);
        CHECK(material->Get<Vec2f>("Direction").X == 0.0f);
    }

    TEST_CASE("Values are saved and loaded") {
        Ref<Material> material = Material::Create(WindShader());
        material->Set("Speed", 1.8f);
        material->Set("Steps", -4);
        material->Set("Direction", Vec2f(1.0f, 0.5f));
        material->Set("Color", Vec4f(0.1f, 0.2f, 0.3f, 1.0f));

        YAML::Node values(YAML::NodeType::Map);
        material->SerializeValues(values);

        Ref<Material> loaded = Material::Create(WindShader());
        loaded->DeserializeValues(YAML::Load(YAML::Dump(values)));

        CHECK(loaded->Get<float>("Speed") == 1.8f);
        CHECK(loaded->Get<int>("Steps") == -4);
        CHECK(loaded->Get<Vec2f>("Direction").Y == 0.5f);
        CHECK(loaded->Get<Vec4f>("Color").Z == 0.3f);
    }

    TEST_CASE("Saved values that don't fit the shader are skipped, the rest load") {
        Ref<Material> material = Material::Create(WindShader());
        material->DeserializeValues(YAML::Load("{ Rain: 1, Speed: fast, Direction: [1], Steps: 5 }"));

        CHECK(material->Get<float>("Speed") == 0.0f);
        CHECK(material->Get<Vec2f>("Direction").X == 0.0f);
        CHECK(material->Get<int>("Steps") == 5);
    }
    TEST_CASE("A material without its shader isn't loaded, so its file is safe") {
        Material material;
        CHECK_FALSE(material.Deserialize(YAML::Load("{ Shader: 7f3c9a1e-5b2d-4c11-9e0a-3d6f2b8c4a71, Values: { Speed: 2 } }"), 1));

        material.Set("Speed", 1.0f);
        CHECK(material.GetShader() == nullptr);
    }
}
