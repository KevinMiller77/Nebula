#include "Slide2D.h"

#include <algorithm>
#include <cmath>
#include <optional>

namespace Thane {
    static constexpr float s_Skin = 0.005f;
    static constexpr float s_Tiny = 1e-6f;
    static constexpr float s_SameDirection = 1e-3f;
    static constexpr float s_ShallowestAngle = 0.05f;

    static constexpr int s_MostPushes = 8;
    static constexpr int s_MostTurns = 4;

    Vec2f Slide2D::GetWayOut(const std::vector<BlockingPair2D>& pairs) {
        Vec2f way;
        for (int i = 0; i < s_MostPushes; i++) {
            Separation2D worst;
            worst.Gap = s_Skin * 0.5f;
            for (const BlockingPair2D& pair : pairs) {
                Separation2D separation = pair.Own.GetMoved(way).GetSeparation(pair.Wall);
                if (separation.Gap < worst.Gap)
                    worst = separation;
            }

            if (worst.Direction == Vec2f())
                break;

            way -= worst.Direction * (s_Skin - worst.Gap);
        }

        return way;
    }

    static std::optional<CastHit2D> FindFirstHit(const std::vector<BlockingPair2D>& pairs, const Vec2f& offset, const Vec2f& move) {
        std::optional<CastHit2D> first;
        for (const BlockingPair2D& pair : pairs) {
            std::optional<CastHit2D> hit = pair.Own.GetMoved(offset).Cast(move, pair.Wall);
            if (hit && (!first || hit->Fraction < first->Fraction))
                first = hit;
        }

        return first;
    }

    std::vector<Vec2f> Slide2D::GetPath(const std::vector<BlockingPair2D>& pairs, const Vec2f& start, const Vec2f& move) {
        std::vector<Vec2f> path;
        std::vector<Vec2f> walls;

        Vec2f offset = start, left = move;
        for (int i = 0; i < s_MostTurns && left.Magnitude() > s_Tiny; i++) {
            std::optional<CastHit2D> hit = FindFirstHit(pairs, offset, left);
            if (!hit) {
                path.push_back(left);
                break;
            }

            float length = left.Magnitude();
            float steepness = std::max(Vec2f::Dot(left, hit->Direction) / length, s_ShallowestAngle);
            float reached = std::max(hit->Fraction - s_Skin / (steepness * length), 0.0f);

            path.push_back(left * reached);
            offset += left * reached;
            left = left * (1.0f - reached);

            left -= hit->Direction * Vec2f::Dot(left, hit->Direction);
            walls.push_back(hit->Direction);

            auto other = std::find_if(walls.begin(), walls.end(), [&](const Vec2f& wall) { return Vec2f::Dot(left, wall) > s_Tiny; });
            if (other == walls.end())
                continue;

            bool isCorner = std::abs(Vec2f::Cross(*other, hit->Direction)) > s_SameDirection;
            if (isCorner)
                break;

            left -= *other * Vec2f::Dot(left, *other);
        }

        return path;
    }
}
