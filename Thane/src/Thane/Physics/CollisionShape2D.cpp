#include "CollisionShape2D.h"

#include <cmath>

#include <yaml-cpp/yaml.h>

#include <Math/MathYAML.h>
#include <Utils/EnumNames.h>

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

    static const EnumNames<CollisionShape2D::ShapeType> s_TypeNames = {
        { CollisionShape2D::ShapeType::Polygon, ShapeTypeNames::Polygon },
        { CollisionShape2D::ShapeType::Circle,  ShapeTypeNames::Circle },
        { CollisionShape2D::ShapeType::Capsule, ShapeTypeNames::Capsule }
    };

    std::vector<Vec2f> CollisionShape2D::GetOutline() const {
        constexpr int StepsPerHalfCircle = 12;

        if (Type == ShapeType::Polygon)
            return Points;

        Vec2f start = Points.front(), end = Points.back();
        float direction = std::atan2(end.Y - start.Y, end.X - start.X);

        std::vector<Vec2f> outline;
        auto addHalfCircle = [&](const Vec2f& center, float middleAngle) {
            for (int step = 0; step <= StepsPerHalfCircle; step++) {
                float angle = middleAngle + MATH_PI * ((float)step / StepsPerHalfCircle - 0.5f);
                outline.push_back({ center.X + Radius * std::cos(angle), center.Y + Radius * std::sin(angle) });
            }
        };

        addHalfCircle(end, direction);
        addHalfCircle(start, direction + MATH_PI);

        return outline;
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
        node[ShapeKeys::Type] = s_TypeNames.at(shape.Type);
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

        if (!FindByName(s_TypeNames, node[ShapeKeys::Type].as<std::string>(), shape.Type))
            return false;

        switch (shape.Type) {
            case ShapeType::Polygon: return shape.Points.size() >= 3;
            case ShapeType::Circle:  return shape.Points.size() == 1 && shape.Radius > 0.0f;
            case ShapeType::Capsule: return shape.Points.size() == 2 && shape.Radius > 0.0f;
        }

        return false;
    }
}
