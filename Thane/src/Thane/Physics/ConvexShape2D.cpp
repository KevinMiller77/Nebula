#include "ConvexShape2D.h"

#include <algorithm>
#include <cfloat>
#include <cmath>

namespace Thane {
    static constexpr float s_Tiny = 1e-6f;
    static constexpr float s_SameSide = 1e-3f;

    static Vec2f GetOutwardNormal(const Vec2f& start, const Vec2f& end) {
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
    // The outline of every offset from a point of the first to a point of the second. The two shapes overlap when it holds the origin.
    static std::vector<Vec2f> GetOffsetOutline(const std::vector<Vec2f>& first, const std::vector<Vec2f>& second) {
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

    static float GetSignedArea(const std::vector<Vec2f>& corners) {
        float area = 0.0f;
        for (size_t i = 0; i < corners.size(); i++)
            area += Vec2f::Cross(corners[i] - corners.front(), corners[(i + 1) % corners.size()] - corners.front()) * 0.5f;

        return area;
    }

    static bool IsConvex(const std::vector<Vec2f>& corners) {
        return GetSignedArea(GetCounterclockwiseHull(corners)) - GetSignedArea(corners) < s_Tiny;
    }

    static bool IsEar(const std::vector<Vec2f>& corners, size_t index) {
        const Vec2f& before = corners[(index + corners.size() - 1) % corners.size()];
        const Vec2f& tip = corners[index];
        const Vec2f& after = corners[(index + 1) % corners.size()];
        if (Vec2f::Cross(tip - before, after - tip) <= 0.0f)
            return false;

        return std::none_of(corners.begin(), corners.end(), [&](const Vec2f& corner) {
            if (corner == before || corner == tip || corner == after)
                return false;

            return Vec2f::Cross(tip - before, corner - before) >= 0.0f && Vec2f::Cross(after - tip, corner - tip) >= 0.0f && Vec2f::Cross(before - after, corner - after) >= 0.0f;
        });
    }

    static std::vector<ConvexShape2D> CutIntoTriangles(std::vector<Vec2f> corners) {
        std::vector<ConvexShape2D> triangles;
        while (corners.size() > 3) {
            size_t ear = 0;
            while (ear < corners.size() && !IsEar(corners, ear))
                ear++;

            if (ear == corners.size())
                return {};

            triangles.push_back({ { corners[(ear + corners.size() - 1) % corners.size()], corners[ear], corners[(ear + 1) % corners.size()] } });
            corners.erase(corners.begin() + ear);
        }

        if (GetSignedArea(corners) <= 0.0f)
            return {};

        triangles.push_back({ corners });

        return triangles;
    }

    std::vector<ConvexShape2D> ConvexShape2D::Split(const CollisionShape2D& shape) {
        if (shape.Type != CollisionShape2D::ShapeType::Polygon)
            return { { shape.Points, shape.Radius } };

        std::vector<Vec2f> corners = shape.Points;
        if (GetSignedArea(corners) < 0.0f)
            std::reverse(corners.begin(), corners.end());

        std::vector<ConvexShape2D> pieces;
        if (!IsConvex(corners))
            pieces = CutIntoTriangles(corners);

        if (pieces.empty())
            pieces.push_back({ GetCounterclockwiseHull(corners) });

        return pieces;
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
        std::vector<Vec2f> offsets = GetOffsetOutline(Points, other.Points);

        bool overlaps = offsets.size() > 2;
        float distance = FLT_MAX, depth = FLT_MAX;
        Vec2f nearest = offsets.front(), shallowest(0.0f, 1.0f);

        for (size_t i = 0; i < offsets.size() && offsets.size() > 1; i++) {
            const Vec2f& start = offsets[i];
            const Vec2f& end = offsets[(i + 1) % offsets.size()];

            Vec2f outward = GetOutwardNormal(start, end);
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
        separation.Point = GetMeetingPoint(other, separation.Direction);

        return separation;
    }

    Vec2f ConvexShape2D::GetMeetingPoint(const ConvexShape2D& other, const Vec2f& direction) const {
        Side ownSide = FindSide(*this, direction);
        Side otherSide = FindSide(other, direction * -1.0f);

        float height = (ownSide.Height - otherSide.Height) * 0.5f;
        float across = (std::max(ownSide.Left, -otherSide.Right) + std::min(ownSide.Right, -otherSide.Left)) * 0.5f;

        return direction * height + Vec2f(-direction.Y, direction.X) * across;
    }

    std::optional<Separation2D> ConvexShape2D::FindSeparation(const ConvexShape2D& other, float reach) const {
        if (!GetBounds().GetGrown(std::max(reach, 0.0f)).Overlaps(other.GetBounds()))
            return std::nullopt;

        Separation2D separation = GetSeparation(other);

        return separation.Gap < reach ? std::optional<Separation2D>(separation) : std::nullopt;
    }

    static std::optional<CastHit2D> CastAtCorner(const Vec2f& motion, const Vec2f& corner, float radius) {
        float length = Vec2f::Dot(motion, motion);
        float along = Vec2f::Dot(motion, corner);
        float inside = along * along - length * (Vec2f::Dot(corner, corner) - radius * radius);
        if (length < s_Tiny * s_Tiny || inside < 0.0f)
            return std::nullopt;

        float fraction = (along - std::sqrt(inside)) / length;
        Vec2f direction = corner - motion * fraction;
        float distance = direction.Magnitude();
        if (distance < s_Tiny)
            return std::nullopt;

        return CastHit2D { fraction, direction * (1.0f / distance) };
    }

    static std::optional<CastHit2D> CastAtSide(const Vec2f& motion, const Vec2f& start, const Vec2f& end, float radius) {
        Vec2f outward = GetOutwardNormal(start, end);
        float speed = -Vec2f::Dot(outward, motion);
        if (speed <= 0.0f)
            return std::nullopt;

        float fraction = -(Vec2f::Dot(outward, start) + radius) / speed;

        Vec2f along = end - start;
        float across = Vec2f::Dot(motion * fraction - start, along) / Vec2f::Dot(along, along);
        if (across < 0.0f || across > 1.0f)
            return std::nullopt;

        return CastHit2D { fraction, outward * -1.0f };
    }

    std::optional<CastHit2D> ConvexShape2D::Cast(const Vec2f& motion, const ConvexShape2D& target) const {
        AABB2D bounds = GetBounds();
        if (!bounds.GetUnion({ bounds.Min + motion, bounds.Max + motion }).GetGrown(s_Tiny).Overlaps(target.GetBounds()))
            return std::nullopt;

        std::vector<Vec2f> offsets = GetOffsetOutline(Points, target.Points);
        float radius = Radius + target.Radius;

        std::optional<CastHit2D> first;
        auto keepFirst = [&](const std::optional<CastHit2D>& hit) {
            if (!hit || hit->Fraction < 0.0f || hit->Fraction > 1.0f || Vec2f::Dot(hit->Direction, motion) <= 0.0f)
                return;

            if (!first || hit->Fraction < first->Fraction)
                first = hit;
        };

        for (size_t i = 0; i < offsets.size(); i++) {
            keepFirst(CastAtCorner(motion, offsets[i], radius));
            if (offsets.size() > 1)
                keepFirst(CastAtSide(motion, offsets[i], offsets[(i + 1) % offsets.size()], radius));
        }

        return first;
    }

    ConvexShape2D ConvexShape2D::GetMoved(const Vec2f& offset) const {
        ConvexShape2D moved = *this;
        for (Vec2f& point : moved.Points)
            point += offset;

        return moved;
    }
}
