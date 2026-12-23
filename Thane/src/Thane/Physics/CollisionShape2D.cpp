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
            default:                                 return ShapeTypeNames::Polygon;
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

    YAML::Node CollisionShape2D::Serialize() const {
        YAML::Node node;
        node[ShapeKeys::Type] = GetTypeName(Type);
        node[ShapeKeys::Tag] = Tag;
        node[ShapeKeys::Points] = Points;
        node[ShapeKeys::Points].SetStyle(YAML::EmitterStyle::Flow);
        if (Type != ShapeType::Polygon)
            node[ShapeKeys::Radius] = Radius;

        return node;
    }

    std::optional<CollisionShape2D> CollisionShape2D::Deserialize(const YAML::Node& node) {
        CollisionShape2D shape;
        shape.Tag = node[ShapeKeys::Tag].as<std::string>("");
        shape.Points = node[ShapeKeys::Points].as<std::vector<Vec2f>>();
        shape.Radius = node[ShapeKeys::Radius].as<float>(0.0f);

        std::string type = node[ShapeKeys::Type].as<std::string>();
        bool whole = false;

        if (type == ShapeTypeNames::Polygon) {
            whole = shape.Points.size() >= 3;
        } else if (type == ShapeTypeNames::Circle) {
            shape.Type = ShapeType::Circle;
            whole = shape.Points.size() == 1 && shape.Radius > 0.0f;
        } else if (type == ShapeTypeNames::Capsule) {
            shape.Type = ShapeType::Capsule;
            whole = shape.Points.size() == 2 && shape.Radius > 0.0f;
        }

        return whole ? std::optional<CollisionShape2D>(shape) : std::nullopt;
    }
}
