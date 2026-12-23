#pragma once

#include <vector>

#include <Math/Math.h>
#include <Physics/ConvexShape2D.h>

namespace Thane {
    struct BlockingPair2D {
        ConvexShape2D Own;
        ConvexShape2D Wall;
    };

    class Slide2D {
    public:
        // Zero when nothing overlaps
        static Vec2f GetWayOut(const std::vector<BlockingPair2D>& pairs);

        // The straight parts of the way, starting after an offset
        static std::vector<Vec2f> GetPath(const std::vector<BlockingPair2D>& pairs, const Vec2f& start, const Vec2f& move);
    };
}
