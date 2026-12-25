#pragma once

namespace Thane {
    // Environment variables that switch on debugging tools
    namespace DebugVariables {
        inline constexpr char Background[]     = "THANE_DEBUG_BACKGROUND";
        inline constexpr char Actions[]        = "THANE_DEBUG_ACTIONS";

        inline constexpr char Saves[]          = "THANE_DEBUG_SAVES";

        inline constexpr char Script[]         = "THANE_DEBUG_SCRIPT";
        inline constexpr char Record[]         = "THANE_DEBUG_RECORD";
        inline constexpr char Seed[]           = "THANE_DEBUG_SEED";

        inline constexpr char CaptureEnabled[] = "THANE_DEBUG_CAP_ENABLED";
        inline constexpr char CaptureFPS[]     = "THANE_DEBUG_CAP_FPS";
        inline constexpr char CaptureDir[]     = "THANE_DEBUG_CAP_DIR";
    }
}
