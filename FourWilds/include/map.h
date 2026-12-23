#pragma once

#include <fourwilds_common.h>

namespace Map {
    struct EMap : Thane::Entity {
        static constexpr uint32_t Width = 32;
        static constexpr uint32_t Height = 20;

        EMap() = default;
        EMap(Thane::Entity entity, const Ref<Thane::TileSet>& tiles);
    };
}
