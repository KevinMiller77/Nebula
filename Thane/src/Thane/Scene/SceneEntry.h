#pragma once

#include <string>

#include <Storage/Variables.h>

namespace Thane {
    enum class EntryReason { Start, Switch, Reload, Load };

    struct SceneEntry {
        EntryReason Reason = EntryReason::Start;
        std::string From;

        std::string EntryPoint;
        Variables Values;
    };
}
