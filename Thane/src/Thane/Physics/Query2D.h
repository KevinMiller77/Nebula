#pragma once

#include <initializer_list>
#include <string>
#include <vector>

#include <Math/Math.h>
#include <Scene/Entity.h>

namespace Thane {
    struct QueryFilter2D {
        // Empty finds every tag
        std::vector<std::string> Tags;
        Entity Ignored;

        QueryFilter2D(std::initializer_list<const char*> tags, Entity ignored = {})
            : Tags(tags.begin(), tags.end()), Ignored(ignored) {}
    };

    struct Hit2D {
        Entity Owner;
        Entity Part;

        std::string Collider;
        std::string Tag;

        Vec2f Point;
        Vec2f Direction;
        float Distance = 0.0f;
    };
}
