#pragma once

#include <string>
#include <vector>

#include <Utils/Logging.h>

struct ErrorLog {
    ErrorLog() {
        Sink = Thane::Log::AddSink([this](Thane::LogLevel level, const char* text) {
            if (level == Thane::LogLevel::Error)
                Errors.push_back(text);
        }, false);
    }

    ~ErrorLog() { Thane::Log::RemoveSink(Sink); }

    std::vector<std::string> Errors;
    uint32_t Sink = 0;
};
