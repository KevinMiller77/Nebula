#include "AssetTypes.h"

#include <Actions/ActionSet.h>
#include <Animation/AnimStateMachine.h>
#include <Asset/FontAsset.h>
#include <Asset/ShaderAsset.h>
#include <Asset/Sprite.h>
#include <Asset/TextureAsset.h>
#include <Asset/TextureCubeAsset.h>
#include <Asset/TileMap.h>
#include <Asset/TileSet.h>
#include <Audio/Sound.h>
#include <Graphics/Material.h>
#include <Graphics/Mesh.h>
#include <Prompts/PromptSet.h>
#include <Scene/SceneAsset.h>

namespace Thane {
    void AssetTypes::RegisterEngineTypes() {
        Register<TextureAsset>();
        Register<TextureCubeAsset>();
        Register<FontAsset>();
        Register<ShaderAsset>();
        Register<Material>();
        Register<Mesh>();

        Register<Sprite>();
        Register<TileSet>();
        Register<TileMap>();

        Register<Flipbook>();
        Register<AnimSequence>();
        Register<AnimSource>();
        Register<AnimStateMachine>();

        Register<Sound>();
        Register<SceneAsset>();

        Register<ActionSet>();
        Register<PromptSet>();
    }
}
