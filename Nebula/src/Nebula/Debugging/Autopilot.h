#pragma once

namespace Nebula {
    // Plays a text script of input and window commands while NEBULA_DEBUG_SCRIPT=<file> is set.
    // Real input is ignored until the script ends. NEBULA_DEBUG_FIXED_DT=<seconds> fixes every frame's time step
    class Autopilot {
    public:
        static void Init();

        // Runs the script lines due this frame and returns the frame's time step
        static float BeginFrame(float ts);

        static bool IsPlaying();
        static bool ShouldQuit();
        static int GetExitCode();
    };
}
