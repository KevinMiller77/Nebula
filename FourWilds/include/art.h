#pragma once

#include <Thane.h>

namespace Art {
    inline const Thane::AssetHandle<Thane::TextureAsset> Tileset   = { "Tileset", "textures/Tileset.png" };

    inline const Thane::AssetHandle<Thane::ShaderAsset>  Sway      = { "Sway", "shaders/Sway" };
    inline const Thane::AssetHandle<Thane::ShaderAsset>  Vignette  = { "Vignette", Thane::EngineAssets::Path(Thane::ShaderPaths::Vignette) };
    inline const Thane::AssetHandle<Thane::ShaderAsset>  Fade      = { "Fade", Thane::EngineAssets::Path(Thane::ShaderPaths::Fade) };

    inline const Thane::AssetHandle<Thane::FontAsset>    TitleFont = { "Title", Thane::EngineAssets::Path("fonts/Roboto-Medium.ttf") };
}
