#pragma once

namespace Nebula {
    class Event;

    // Plays a text script of input and window commands while NEBULA_DEBUG_SCRIPT=<file> is set;
    // real input is ignored until it ends. NEBULA_DEBUG_RECORD=<file> writes input in the same format.
    // NEBULA_DEBUG_FIXED_DT=<seconds> fixes every frame's time step, NEBULA_DEBUG_SEED seeds Random
    class Autopilot {
    public:
        static void Init();

        // Runs the script lines due this frame and returns the frame's time step
        static float BeginFrame(float ts, bool minimized);
        // False for frames to skip: minimized and no script playing
        static bool ShouldUpdate();
        // Called for every event that reaches the app
        static void Record(Event& event);

        static bool IsPlaying();
        static bool ShouldQuit();
        static int GetExitCode();
    };
}
