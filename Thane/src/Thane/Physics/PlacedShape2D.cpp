#include "PlacedShape2D.h"

#include <algorithm>
#include <cmath>

#include <Scene/Components.h>

namespace Thane {
    static ConvexShape2D GetPlaced(const ConvexShape2D& local, const TransformComponent& world) {
        Quat rotation(world.Rotation);

        ConvexShape2D placed;
        placed.Radius = local.Radius * std::max(std::abs(world.Scale.X), std::abs(world.Scale.Y));
        for (const Vec2f& point : local.Points) {
            Vec3f position = world.Translation + rotation.Rotate({ point.X * world.Scale.X, point.Y * world.Scale.Y, 0.0f });
            placed.Points.push_back({ position.X, position.Y });
        }

        return placed;
    }

    void PlacedShape2D::Place(const TransformComponent& world) {
        Pieces.clear();
        for (const ConvexShape2D& local : LocalPieces)
            Pieces.push_back(GetPlaced(local, world));

        Bounds = Pieces.front().GetBounds();
        for (const ConvexShape2D& piece : Pieces)
            Bounds = Bounds.GetUnion(piece.GetBounds());
    }
}
