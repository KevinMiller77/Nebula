#pragma once

#include <string>

#include <Math/Math.h>
#include <Scene/Entity.h>

namespace Thane {
    struct Contact2D {
        Entity Other;
        // The entity with the shape, when that is a child of the other
        Entity OtherPart;

        std::string OwnCollider, OtherCollider;
        std::string OwnTag, OtherTag;

        Vec2f Point;
        // The way the other surface faces
        Vec2f Direction;
        float Speed = 0.0f;

        // They didn't walk into each other: one appeared there, or a script set its position
        bool AlreadyInside = false;
    };
}
