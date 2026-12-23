#include <doctest/doctest.h>

#include <Asset/AssetFile.h>
#include <Asset/AssetTypes.h>
#include <Asset/ShaderAsset.h>
#include <Core/EngineAssets.h>
#include <Graphics/ShaderNames.h>
#include <Utils/FileIO.h>
#include <Utils/SHA256.h>

#include "temp_folder.h"

using namespace Thane;

namespace fs = std::filesystem;

namespace {
    const std::string s_Header = "Thebble: 1\nType: Shader\nId: 7f3c9a1e-5b2d-4c11-9e0a-3d6f2b8c4a71\nTypeVersion: 1\nData:\n";

    struct SavedShader {
        TempFolder Folder;

        SavedShader() { AssetTypes::Register<ShaderAsset>(); }

        fs::path File() const { return Folder / "shaders/Sway.thebble"; }

        Ref<ShaderAsset> Load(const std::string& data) const {
            REQUIRE(SaveFile(File(), s_Header + data));
            return AssetFile::Load<ShaderAsset>(File());
        }
    };
}

TEST_SUITE("ShaderAsset") {
    TEST_CASE("Each system's parameters are saved") {
        SavedShader saved;
        Ref<ShaderAsset> shader = saved.Load("  Source: Sway\n"
            "  .metal:\n    CodeHash: a1\n    Parameters:\n      Speed: Float\n      Bones: Mat4\n    Textures: [u_Noise]\n"
            "  .glsl:\n    CodeHash: b2\n    Parameters:\n      Speed: Vec2\n");
        REQUIRE(shader);
        REQUIRE(AssetFile::Save(*shader, saved.File()));

        Ref<ShaderAsset> loaded = AssetFile::Load<ShaderAsset>(saved.File());
        const ShaderVersion* metal = loaded->FindVersion(ShaderExtensions::Metal);
        REQUIRE(metal);
        CHECK(metal->CodeHash == "a1");
        CHECK(metal->Parameters.Values.at("Speed") == ShaderUniformType::Float);
        CHECK(metal->Parameters.Values.at("Bones") == ShaderUniformType::Mat4);
        CHECK(metal->Parameters.Textures == std::set<std::string> { "u_Noise" });

        const ShaderVersion* openGL = loaded->FindVersion(ShaderExtensions::OpenGL);
        REQUIRE(openGL);
        CHECK(openGL->CodeHash == "b2");
        CHECK(openGL->Parameters.Values.at("Speed") == ShaderUniformType::Vec2);
        CHECK(openGL->Parameters.Textures.empty());
    }

    TEST_CASE("Edited code is noticed, but other line endings aren't an edit") {
        SavedShader saved;
        std::string hash = SHA256::ToHex(SHA256::Of("uniform\nSpeed\n"));
        Ref<ShaderAsset> shader = saved.Load("  Source: Sway\n  .glsl:\n    CodeHash: " + hash + "\n");

        REQUIRE(SaveFile(saved.Folder / "shaders/Sway.glsl", "uniform\nSpeed\n"));
        CHECK(shader->IsUpToDate(ShaderExtensions::OpenGL));

        REQUIRE(SaveFile(saved.Folder / "shaders/Sway.glsl", "uniform\r\nSpeed\r\n"));
        CHECK(shader->IsUpToDate(ShaderExtensions::OpenGL));

        REQUIRE(SaveFile(saved.Folder / "shaders/Sway.glsl", "uniform\nWind\n"));
        CHECK_FALSE(shader->IsUpToDate(ShaderExtensions::OpenGL));

        CHECK_FALSE(shader->IsUpToDate(ShaderExtensions::Metal));
    }

    TEST_CASE("The code is found beside the asset, wherever the folder is") {
        SavedShader saved;
        CHECK(saved.Load("  Source: Sway\n")->GetPathWithoutExtension() == saved.Folder / "shaders/Sway");

        fs::rename(saved.Folder / "shaders", saved.Folder / "moved");
        Ref<ShaderAsset> moved = AssetFile::Load<ShaderAsset>(saved.Folder / "moved/Sway.thebble");
        CHECK(moved->GetPathWithoutExtension() == saved.Folder / "moved/Sway");

        REQUIRE(AssetFile::Save(*moved, saved.Folder / "assets/Sway.thebble"));
        Ref<ShaderAsset> apart = AssetFile::Load<ShaderAsset>(saved.Folder / "assets/Sway.thebble");
        CHECK(apart->GetPathWithoutExtension() == saved.Folder / "moved/Sway");
    }

    TEST_CASE("The engine's own shaders are found on every computer") {
        SavedShader saved;
        Ref<ShaderAsset> shader = saved.Load("  EngineSource: shaders/post/Fade\n");
        CHECK(shader->GetPathWithoutExtension() == fs::path(EngineAssets::Path("shaders/post/Fade")));

        REQUIRE(AssetFile::Save(*shader, saved.File()));
        std::string text;
        REQUIRE(LoadFile(saved.File(), text));
        CHECK(text.find("EngineSource: shaders/post/Fade") != std::string::npos);
    }

    TEST_CASE("Broken shader assets aren't loaded, and missing code gives no shader") {
        SavedShader saved;
        CHECK_FALSE(saved.Load("  .metal:\n    CodeHash: a1\n"));
        CHECK_FALSE(saved.Load("  Source: Sway\n  .metal:\n    CodeHash: a1\n    Parameters:\n      Speed: Fast\n"));
        CHECK(saved.Load("  Source: Sway\n")->GetShader() == nullptr);
    }
}
