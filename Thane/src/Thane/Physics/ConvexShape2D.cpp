#include "ConvexShape2D.h"

#include <algorithm>
#include <cfloat>
#include <cmath>

namespace Thane {
    static constexpr float s_Tiny = 1e-6f;
    static constexpr float s_SameSide = 1e-3f;

    static Vec2f Outward(const Vec2f& start, const Vec2f& end) {
        Vec2f along = end - start;
        return Vec2f(along.Y, -along.X) * (1.0f / along.Magnitude());
    }

    static Vec2f NearestToOrigin(const Vec2f& start, const Vec2f& end) {
        Vec2f along = end - start;
        float t = std::clamp(-Vec2f::Dot(start, along) / Vec2f::Dot(along, along), 0.0f, 1.0f);

        return start + along * t;
    }

    static void AddHalfHull(const std::vector<Vec2f>& sorted, std::vector<Vec2f>& hull) {
        size_t start = hull.size();
        for (const Vec2f& point : sorted) {
            while (hull.size() >= start + 2 && Vec2f::Cross(hull.back() - hull[hull.size() - 2], point - hull.back()) <= s_Tiny)
                hull.pop_back();

            hull.push_back(point);
        }

        hull.pop_back();
    }

    static std::vector<Vec2f> GetCounterclockwiseHull(std::vector<Vec2f> points) {
        std::sort(points.begin(), points.end(), [](const Vec2f& a, const Vec2f& b) { return a.X != b.X ? a.X < b.X : a.Y < b.Y; });

        points.erase(std::unique(points.begin(), points.end(), [](const Vec2f& a, const Vec2f& b) {
            return std::abs(a.X - b.X) < s_Tiny && std::abs(a.Y - b.Y) < s_Tiny;
        }), points.end());

        if (points.size() < 3)
            return points;

        std::vector<Vec2f> hull;
        AddHalfHull(points, hull);
        std::reverse(points.begin(), points.end());
        AddHalfHull(points, hull);

        return hull;
    }

    // Every offset from a point of the first to a point of the second. The shapes meet where it holds zero
    static std::vector<Vec2f> GetOffsets(const std::vector<Vec2f>& first, const std::vector<Vec2f>& second) {
        std::vector<Vec2f> offsets;
        offsets.reserve(first.size() * second.size());
        for (const Vec2f& from : first) {
            for (const Vec2f& to : second)
                offsets.push_back(to - from);
        }

        return GetCounterclockwiseHull(std::move(offsets));
    }

    struct Side {
        float Height;
        float Left, Right;
    };

    static Side FindSide(const ConvexShape2D& shape, const Vec2f& outward) {
        Vec2f along(-outward.Y, outward.X);

        float height = -FLT_MAX;
        for (const Vec2f& point : shape.Points)
            height = std::max(height, Vec2f::Dot(point, outward));

        Side side = { height + shape.Radius, FLT_MAX, -FLT_MAX };
        for (const Vec2f& point : shape.Points) {
            if (Vec2f::Dot(point, outward) < height - s_SameSide)
                continue;

            side.Left = std::min(side.Left, Vec2f::Dot(point, along));
            side.Right = std::max(side.Right, Vec2f::Dot(point, along));
        }

        return side;
    }

    static Vec2f FindMeetingPoint(const ConvexShape2D& first, const ConvexShape2D& second, const Vec2f& direction) {
        Side near = FindSide(first, direction);
        Side far = FindSide(second, direction * -1.0f);

        float height = (near.Height - far.Height) * 0.5f;
        float across = (std::max(near.Left, -far.Right) + std::min(near.Right, -far.Left)) * 0.5f;

        return direction * height + Vec2f(-direction.Y, direction.X) * across;
    }

    AABB2D ConvexShape2D::GetBounds() const {
        AABB2D bounds = { Points.front(), Points.front() };
        for (const Vec2f& point : Points) {
            bounds.Min = { std::min(bounds.Min.X, point.X), std::min(bounds.Min.Y, point.Y) };
            bounds.Max = { std::max(bounds.Max.X, point.X), std::max(bounds.Max.Y, point.Y) };
        }

        return { bounds.Min - Vec2f(Radius), bounds.Max + Vec2f(Radius) };
    }

    Separation2D ConvexShape2D::GetSeparation(const ConvexShape2D& other) const {
        std::vector<Vec2f> offsets = GetOffsets(Points, other.Points);

        bool overlaps = offsets.size() > 2;
        float distance = FLT_MAX, depth = FLT_MAX;
        Vec2f nearest = offsets.front(), shallowest(0.0f, 1.0f);

        for (size_t i = 0; i < offsets.size() && offsets.size() > 1; i++) {
            const Vec2f& start = offsets[i];
            const Vec2f& end = offsets[(i + 1) % offsets.size()];

            Vec2f outward = Outward(start, end);
            float height = Vec2f::Dot(outward, start);
            overlaps = overlaps && height > 0.0f;
            if (height < depth) {
                depth = height;
                shallowest = outward * -1.0f;
            }

            Vec2f point = NearestToOrigin(start, end);
            if (point.Magnitude() < distance) {
                distance = point.Magnitude();
                nearest = point;
            }
        }

        distance = overlaps ? -depth : nearest.Magnitude();

        Separation2D separation;
        separation.Gap = distance - Radius - other.Radius;
        separation.Direction = overlaps || distance < s_Tiny ? shallowest : nearest * (1.0f / distance);
        separation.Point = FindMeetingPoint(*this, other, separation.Direction);

        return separation;
    }
}
