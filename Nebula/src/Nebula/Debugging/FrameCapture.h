#pragma once

#include <cstdint>
#include <functional>
#include <vector>

namespace Nebula {
    class FrameCapture {
    public:
        enum class Layout { RGBA, BGRA };

        static void Init();
        static bool IsEnabled();

        static bool ShouldCapture();
        static void RequestCapture();

        // Pixels may be changed in place; release runs on the writer thread. Rows run top-down unless flipY
        static void Submit(uint8_t* pixels, uint32_t width, uint32_t height, Layout layout, bool flipY, std::function<void()> release);
        static void Submit(std::vector<uint8_t> pixels, uint32_t width, uint32_t height, Layout layout, bool flipY);
    };
}
