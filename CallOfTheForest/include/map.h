#pragma once

#include <cotf_common.h>

namespace Map {
    struct EMap : Nebula::Entity {
        static constexpr uint32_t Width = 32;
        static constexpr uint32_t Height = 20;

        EMap() = default;
        EMap(Nebula::Entity entity, const Ref<Nebula::TileSet>& tiles);
    };
}
