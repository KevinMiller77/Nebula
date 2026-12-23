#pragma once

#include <fourwilds_common.h>

namespace Map {
    struct EMap : Thane::Entity {
        EMap() = default;
        EMap(Thane::Entity entity, const Ref<Thane::TileMap>& map);
    };
}
