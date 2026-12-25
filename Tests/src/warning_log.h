#pragma once

#include <string>
#include <vector>

#include <Utils/Logging.h>

struct WarningLog {
    WarningLog() {
        Sink = Thane::Log::AddSink([this](Thane::LogLevel level, const char* text) {
            if (level == Thane::LogLevel::Warning)
                Warnings.push_back(text);
        }, false);
    }

    ~WarningLog() { Thane::Log::RemoveSink(Sink); }

    std::vector<std::string> Warnings;
    uint32_t Sink = 0;
};
