#pragma once

#include <Asset/Sprite.h>
#include <Asset/TileMap.h>
#include <Scene/Components.h>

namespace Thane {
    class ShapeOutlines {
    public:
        static void SetEnabled(bool enabled);
        static bool IsEnabled();

        static void DrawSprite(const Sprite& sprite, const TransformComponent& world, bool flipX, bool flipY);
        static void DrawCollider(const ColliderComponent2D& component, const TransformComponent& world);
        static void DrawTiles(const TileMap& map, const TileMapLayer& layer, const TransformComponent& world);
    };
}
