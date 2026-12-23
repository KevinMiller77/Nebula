#pragma once

#include <optional>
#include <string>
#include <vector>

#include <Math/Math.h>

namespace YAML {
    class Node;
}

namespace Thane {
    struct CollisionShape2D {
        enum class ShapeType { Polygon, Circle, Capsule };

        ShapeType Type = ShapeType::Polygon;
        std::vector<Vec2f> Points;
        float Radius = 0.0f;

        std::string Tag;

        static CollisionShape2D Polygon(const std::vector<Vec2f>& corners, const std::string& tag);
        static CollisionShape2D Box(const Vec2f& corner, const Vec2f& size, const std::string& tag);
        static CollisionShape2D Circle(const Vec2f& center, float radius, const std::string& tag);
        static CollisionShape2D Capsule(const Vec2f& start, const Vec2f& end, float radius, const std::string& tag);

        YAML::Node Serialize() const;
        static std::optional<CollisionShape2D> Deserialize(const YAML::Node& node);
    };
}
