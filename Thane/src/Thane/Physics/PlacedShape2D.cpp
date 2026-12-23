#include "PlacedShape2D.h"

#include <algorithm>
#include <cmath>
#include <optional>

namespace Thane {
    static constexpr float s_Tiny = 1e-6f;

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

    static AABB2D GetPlaced(const AABB2D& local, const TransformComponent& world) {
        return GetPlaced(ConvexShape2D { { local.Min, { local.Max.X, local.Min.Y }, local.Max, { local.Min.X, local.Max.Y } } }, world).GetBounds();
    }

    static std::optional<AABB2D> GetLocal(const AABB2D& area, const TransformComponent& world) {
        Quat rotation(world.Rotation);
        Vec3f right = rotation.Rotate({ world.Scale.X, 0.0f, 0.0f });
        Vec3f up = rotation.Rotate({ 0.0f, world.Scale.Y, 0.0f });

        Vec2f along(right.X, right.Y), across(up.X, up.Y);
        float size = Vec2f::Cross(along, across);
        if (std::abs(size) < s_Tiny)
            return std::nullopt;

        ConvexShape2D corners;
        for (const Vec2f& corner : { area.Min, Vec2f(area.Max.X, area.Min.Y), area.Max, Vec2f(area.Min.X, area.Max.Y) }) {
            Vec2f offset = corner - Vec2f(world.Translation.X, world.Translation.Y);
            corners.Points.push_back({ Vec2f::Cross(offset, across) / size, Vec2f::Cross(along, offset) / size });
        }

        return corners.GetBounds();
    }

    void PlacedShape2D::Place(const TransformComponent& world) {
        World = world;
        if (Tiles) {
            Bounds = GetPlaced(Tiles->GetBounds(), world);
            return;
        }

        Pieces.clear();
        for (const ConvexShape2D& local : LocalPieces)
            Pieces.push_back(GetPlaced(local, world));

        Bounds = Pieces.front().GetBounds();
        for (const ConvexShape2D& piece : Pieces)
            Bounds = Bounds.GetUnion(piece.GetBounds());
    }

    std::vector<ConvexShape2D> PlacedShape2D::FindPiecesNear(const AABB2D& area) const {
        if (!Tiles)
            return Pieces;

        std::vector<ConvexShape2D> found;
        if (std::optional<AABB2D> local = GetLocal(area, World)) {
            for (const ConvexShape2D& piece : Tiles->FindNear(*local))
                found.push_back(GetPlaced(piece, World));
        }

        return found;
    }
}
