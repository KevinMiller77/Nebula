#pragma once

#include <Thane.h>

namespace Art {
    inline const Thane::AssetHandle<Thane::TextureAsset> Tileset   = { "Tileset", "textures/Tileset.png" };
    inline const Thane::AssetHandle<Thane::FontAsset>    TitleFont = { "Title", Thane::EngineAssets::Path("fonts/Roboto-Medium.ttf") };
}
