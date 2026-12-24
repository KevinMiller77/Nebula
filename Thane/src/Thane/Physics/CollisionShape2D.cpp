#include "CollisionShape2D.h"

#include <cmath>

#include <yaml-cpp/yaml.h>

#include <Core/ThaneCommon.h>
#include <Math/MathYAML.h>
#include <Utils/EnumNames.h>

namespace Thane {
    StrKey( Type    );
    StrKey( Points  );
    StrKey( Radius  );

    StrKey( Polygon );
    StrKey( Circle  );
    StrKey( Capsule );

    static const EnumNames<CollisionShape2D::ShapeType> s_TypeNames = {
        { CollisionShape2D::ShapeType::Polygon, StrKey::Polygon },
        { CollisionShape2D::ShapeType::Circle,  StrKey::Circle },
        { CollisionShape2D::ShapeType::Capsule, StrKey::Capsule }
    };

    bool CollisionShape2D::IsValid() const {
        switch (Type) {
            case ShapeType::Polygon: return Points.size() >= 3;
            case ShapeType::Circle:  return Points.size() == 1 && Radius > 0.0f;
            case ShapeType::Capsule: return Points.size() == 2 && Radius > 0.0f;
        }

        return false;
    }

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

    CollisionShape2D CollisionShape2D::Polygon(const std::vector<Vec2f>& corners) {
        return { ShapeType::Polygon, corners };
    }

    CollisionShape2D CollisionShape2D::Box(const Vec2f& corner, const Vec2f& size) {
        float right = corner.X + size.X, top = corner.Y + size.Y;
        return Polygon({ corner, { right, corner.Y }, { right, top }, { corner.X, top } });
    }

    CollisionShape2D CollisionShape2D::Circle(const Vec2f& center, float radius) {
        return { ShapeType::Circle, { center }, radius };
    }

    CollisionShape2D CollisionShape2D::Capsule(const Vec2f& start, const Vec2f& end, float radius) {
        return { ShapeType::Capsule, { start, end }, radius };
    }
}

namespace YAML {
    using namespace Thane;
    using ShapeType = CollisionShape2D::ShapeType;

    Node convert<CollisionShape2D>::encode(const CollisionShape2D& shape) {
        Node node;
        node[StrKey::Type] = s_TypeNames.at(shape.Type);
        node[StrKey::Points] = shape.Points;
        node[StrKey::Points].SetStyle(EmitterStyle::Flow);
        if (shape.Type != ShapeType::Polygon)
            node[StrKey::Radius] = shape.Radius;

        return node;
    }

    bool convert<CollisionShape2D>::decode(const Node& node, CollisionShape2D& shape) {
        shape.Points = node[StrKey::Points].as<std::vector<Vec2f>>();
        shape.Radius = node[StrKey::Radius].as<float>(0.0f);

        return FindByName(s_TypeNames, node[StrKey::Type].as<std::string>(), shape.Type) && shape.IsValid();
    }
}
