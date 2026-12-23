#include <map.h>

using namespace Thane;

namespace Map {
    namespace LayerNames {
        constexpr char Ground[] = "Ground";
        constexpr char Decor[]  = "Decor";
    }

    EMap::EMap(Thane::Entity entity, const Ref<TileSet>& tiles) : Entity(entity) {
        GetComponent<TransformComponent>().Translation = { -(float)Width / 2.0f, (float)Height / 2.0f, 0.0f };

        auto& map = AddComponent<TileMapComponent>(tiles, Width, Height);
        auto tile = [&tiles](uint32_t column, uint32_t row) { return tiles->Index(column, row); };
        map.AddLayer(LayerNames::Ground, tile(0, 0));
        map.AddLayer(LayerNames::Decor);

        RandomGenerator random(1337);
        for (uint32_t y = 0; y < Height; y++) {
            for (uint32_t x = 0; x < Width; x++) {
                int roll = random.Int(0, 99);
                if (roll < 8)       map.SetTile(0, x, y, tile(1, 0));
                else if (roll < 16) map.SetTile(0, x, y, tile(2, 0));
                else if (roll < 20) map.SetTile(0, x, y, tile(3, 0));
            }
        }

        map.Fill(0, 0, 10, Width, 2, tile(6, 0));
        map.Fill(0, 15, 0, 2, Height, tile(6, 0));
        map.Fill(0, 20, 2, 6, 4, tile(1, 2));
        map.Fill(0, 5, 14, 5, 3, tile(4, 0));

        for (uint32_t x = 4; x < 12; x++)
            map.SetTile(1, x, 8, tile(x % 2, 5));
        map.SetTile(1, 13, 8, tile(3, 5));
        map.SetTile(1, 18, 7, tile(4, 5));
        map.SetTile(1, 6, 15, tile(2, 6));
        map.SetTile(1, 9, 14, tile(5, 5));
        map.SetTile(1, 9, 15, tile(6, 5));
        map.SetTile(1, 5, 14, tile(7, 5));
        map.SetTile(1, 19, 13, tile(3, 4));
        map.SetTile(1, 22, 13, tile(4, 4));
        map.SetTile(1, 26, 7, tile(5, 4));
        map.SetTile(1, 27, 15, tile(7, 4));
        map.SetTile(1, 2, 3, tile(6, 4));
        map.SetTile(1, 18, 16, tile(0, 6));
        map.SetTile(1, 13, 12, tile(3, 6));
        map.SetTile(1, 18, 12, tile(3, 6));
    }
}
