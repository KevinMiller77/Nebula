#include <map.h>

using namespace Thane;

namespace Map {
    EMap::EMap(Thane::Entity entity, const Ref<TileMap>& map) : Entity(entity) {
        GetComponent<TransformComponent>().Translation = { -(float)map->GetWidth() / 2.0f, (float)map->GetHeight() / 2.0f, 0.0f };

        AddComponent<TileMapComponent>(map);
    }
}
