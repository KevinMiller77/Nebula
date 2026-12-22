#pragma once

#include <cstdint>
#include <functional>
#include <vector>

namespace Nebula {
    // Writes the window's final image to PNGs while NEBULA_DEBUG_CAP_ENABLED=1.
    // NEBULA_DEBUG_CAP_FPS sets the rate (default 10; 0 captures only on RequestCapture),
    // NEBULA_DEBUG_CAP_DIR sets the folder (default NebulaCaptures/<start time> in the working directory)
    class FrameCapture {
    public:
        enum class Layout { RGBA, BGRA };

        static void Init();
        static bool IsEnabled();

        // True once per capture interval; the backend then reads the frame and calls Submit
        static bool ShouldCapture();
        // Captures the next frame regardless of the rate
        static void RequestCapture();

        // A writer thread reads the pixels (and may change them in place), then calls release.
        // Rows run top to bottom unless flipY. Safe to call from any thread
        static void Submit(uint8_t* pixels, uint32_t width, uint32_t height, Layout layout, bool flipY, std::function<void()> release);
        static void Submit(std::vector<uint8_t> pixels, uint32_t width, uint32_t height, Layout layout, bool flipY);
    };
}
