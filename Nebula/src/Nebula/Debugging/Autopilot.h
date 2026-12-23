#pragma once

namespace Nebula {
    // Plays NEBULA_DEBUG_SCRIPT=<file> (real input is ignored until it ends) and records to
    // NEBULA_DEBUG_RECORD=<file> in the same format, as layers; NEBULA_DEBUG_SEED seeds Random.
    // Runs on the real clock: scripts are scheduled in updates and real seconds
    class Autopilot {
    public:
        static void Init();
    };
}
