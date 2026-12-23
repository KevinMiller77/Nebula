#pragma once

#include <Thane.h>

// Every asset the game imports. New and changed files are imported when the game starts
namespace Art {
    inline const Thane::AssetHandle<Thane::TextureAsset> Tileset   = { "Tileset", "textures/Tileset.png" };
    inline const Thane::AssetHandle<Thane::FontAsset>    TitleFont = { "Title", Thane::EngineAssets::Path("fonts/Roboto-Medium.ttf") };
}
