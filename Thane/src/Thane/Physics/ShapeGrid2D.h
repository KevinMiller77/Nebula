#pragma once

#include <cstdint>
#include <set>
#include <unordered_map>
#include <vector>

#include <Math/Math.h>

namespace Thane {
    class ShapeGrid2D {
    public:
        void Insert(uint32_t id, const AABB2D& bounds);
        void Remove(uint32_t id, const AABB2D& bounds);
        void Move(uint32_t id, const AABB2D& from, const AABB2D& to);

        std::vector<uint32_t> FindNear(const AABB2D& bounds) const;

    private:
        struct CellRange {
            int32_t Left, Bottom;
            int32_t Right, Top;

            uint64_t GetCount() const { return uint64_t(Right - Left + 1) * uint64_t(Top - Bottom + 1); }
            bool operator==(const CellRange& other) const { return Left == other.Left && Bottom == other.Bottom && Right == other.Right && Top == other.Top; }
            bool Contains(int32_t x, int32_t y) const { return x >= Left && x <= Right && y >= Bottom && y <= Top; }
        };

        static CellRange GetCells(const AABB2D& bounds);
        static uint64_t GetKey(int32_t x, int32_t y) { return uint64_t(uint32_t(x)) << 32 | uint32_t(y); }

        std::unordered_map<uint64_t, std::vector<uint32_t>> m_Cells;
        std::set<uint32_t> m_Large;
    };
}
