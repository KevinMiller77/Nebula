#pragma once

#include <Thane.h>

namespace Art {
    inline const Thane::AssetHandle<Thane::TextureAsset> Icon      = { "Icon", "textures/Icon.png" };
    inline const Thane::AssetHandle<Thane::TextureAsset> Tileset   = { "Tileset", "textures/Tileset.png" };

    inline const Thane::AssetHandle<Thane::Flipbook>     IdleSouth = { "Idle South", "textures/MC/Idle/south" };
    inline const Thane::AssetHandle<Thane::Flipbook>     IdleNorth = { "Idle North", "textures/MC/Idle/north" };
    inline const Thane::AssetHandle<Thane::Flipbook>     IdleWest  = { "Idle West", "textures/MC/Idle/west" };

    inline const Thane::AssetHandle<Thane::Flipbook>     WalkSouth = { "Walk South", "textures/MC/Walk/south" };
    inline const Thane::AssetHandle<Thane::Flipbook>     WalkNorth = { "Walk North", "textures/MC/Walk/north" };
    inline const Thane::AssetHandle<Thane::Flipbook>     WalkWest  = { "Walk West", "textures/MC/Walk/west" };

    inline const Thane::AssetHandle<Thane::ShaderAsset>  Sway      = { "Sway", "shaders/Sway" };
    inline const Thane::AssetHandle<Thane::ShaderAsset>  Vignette  = { "Vignette", Thane::EngineAssets::Path(Thane::ShaderPaths::Vignette) };
    inline const Thane::AssetHandle<Thane::ShaderAsset>  Fade      = { "Fade", Thane::EngineAssets::Path(Thane::ShaderPaths::Fade) };

    inline const Thane::AssetHandle<Thane::FontAsset>    TitleFont = { "Title", Thane::EngineAssets::Path("fonts/Roboto-Medium.ttf") };
}
