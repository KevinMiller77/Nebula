#include "CollisionShape2D.h"

#include <yaml-cpp/yaml.h>

#include <Math/MathYAML.h>

namespace Thane {
    namespace ShapeKeys {
        constexpr char Type[]   = "Type";
        constexpr char Tag[]    = "Tag";
        constexpr char Points[] = "Points";
        constexpr char Radius[] = "Radius";
    }

    namespace ShapeTypeNames {
        constexpr char Polygon[] = "Polygon";
        constexpr char Circle[]  = "Circle";
        constexpr char Capsule[] = "Capsule";
    }

    static const char* GetTypeName(CollisionShape2D::ShapeType type) {
        switch (type) {
            case CollisionShape2D::ShapeType::Circle:  return ShapeTypeNames::Circle;
            case CollisionShape2D::ShapeType::Capsule: return ShapeTypeNames::Capsule;
            default:                                   return ShapeTypeNames::Polygon;
        }
    }

    CollisionShape2D CollisionShape2D::Polygon(const std::vector<Vec2f>& corners, const std::string& tag) {
        return { ShapeType::Polygon, corners, 0.0f, tag };
    }

    CollisionShape2D CollisionShape2D::Box(const Vec2f& corner, const Vec2f& size, const std::string& tag) {
        float right = corner.X + size.X, top = corner.Y + size.Y;
        return Polygon({ corner, { right, corner.Y }, { right, top }, { corner.X, top } }, tag);
    }

    CollisionShape2D CollisionShape2D::Circle(const Vec2f& center, float radius, const std::string& tag) {
        return { ShapeType::Circle, { center }, radius, tag };
    }

    CollisionShape2D CollisionShape2D::Capsule(const Vec2f& start, const Vec2f& end, float radius, const std::string& tag) {
        return { ShapeType::Capsule, { start, end }, radius, tag };
    }
}

namespace YAML {
    using namespace Thane;
    using ShapeType = CollisionShape2D::ShapeType;

    Node convert<CollisionShape2D>::encode(const CollisionShape2D& shape) {
        Node node;
        node[ShapeKeys::Type] = GetTypeName(shape.Type);
        node[ShapeKeys::Tag] = shape.Tag;
        node[ShapeKeys::Points] = shape.Points;
        node[ShapeKeys::Points].SetStyle(EmitterStyle::Flow);
        if (shape.Type != ShapeType::Polygon)
            node[ShapeKeys::Radius] = shape.Radius;

        return node;
    }

    bool convert<CollisionShape2D>::decode(const Node& node, CollisionShape2D& shape) {
        shape.Tag = node[ShapeKeys::Tag].as<std::string>("");
        shape.Points = node[ShapeKeys::Points].as<std::vector<Vec2f>>();
        shape.Radius = node[ShapeKeys::Radius].as<float>(0.0f);

        std::string type = node[ShapeKeys::Type].as<std::string>();

        if (type == ShapeTypeNames::Polygon) {
            shape.Type = ShapeType::Polygon;
            return shape.Points.size() >= 3;
        }

        if (type == ShapeTypeNames::Circle) {
            shape.Type = ShapeType::Circle;
            return shape.Points.size() == 1 && shape.Radius > 0.0f;
        }

        if (type == ShapeTypeNames::Capsule) {
            shape.Type = ShapeType::Capsule;
            return shape.Points.size() == 2 && shape.Radius > 0.0f;
        }

        return false;
    }
}
