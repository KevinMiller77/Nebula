#pragma once

#include <string>
#include <vector>

#include <Physics/CollisionShape2D.h>

namespace Thane {
    struct Collider2D {
        static constexpr char DefaultName[] = "Collider";

        CollisionShape2D Shape;
        std::string Tag;

        std::string Name = DefaultName;
        bool Enabled = true;

        // Changes the name if another one has it, and gives back the name it got
        static std::string AddTo(std::vector<Collider2D>& colliders, Collider2D collider, const std::string& owner = {});

        static bool IsShapeValidOrReport(const CollisionShape2D& shape, const std::string& name);
    };
}

namespace YAML {
    template<>
    struct convert<Thane::Collider2D> {
        static Node encode(const Thane::Collider2D& collider);
        static bool decode(const Node& node, Thane::Collider2D& collider);
    };

    template<>
    struct convert<std::vector<Thane::Collider2D>> {
        static Node encode(const std::vector<Thane::Collider2D>& colliders);
        static bool decode(const Node& node, std::vector<Thane::Collider2D>& colliders);
    };
}
