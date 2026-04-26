#include "Logging.h"

#include <cstdarg>
#include <cstdio>
#include <deque>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

namespace Nebula {
    namespace {
        constexpr size_t MaxHistory = 2000;

        struct LogState {
            std::mutex Mutex;
            std::vector<std::pair<uint32_t, LogSink>> Sinks;
            std::deque<std::pair<LogLevel, std::string>> History;
            uint32_t NextSinkID = 1;
        };

        // Never freed: static destructors log during exit, after normal statics are gone
        LogState& State() {
            static LogState* state = new LogState();
            return *state;
        }
    }

    namespace Log {
        void Write(LogLevel level, const char* fmt, ...) {
            char stackBuf[1024];
            std::string heapBuf;
            const char* msg = stackBuf;

            va_list args;
            va_start(args, fmt);
            int len = vsnprintf(stackBuf, sizeof(stackBuf), fmt, args);
            va_end(args);

            if (len < 0)
                return;

            if ((size_t)len >= sizeof(stackBuf)) {
                heapBuf.resize(len + 1);

                va_start(args, fmt);
                vsnprintf(heapBuf.data(), heapBuf.size(), fmt, args);
                va_end(args);

                heapBuf.resize(len);
                msg = heapBuf.c_str();
            }

            fputs(msg, stdout);
            if (level == LogLevel::Error)
                fflush(stdout);

            LogState& state = State();

            std::vector<std::pair<uint32_t, LogSink>> sinks;
            {
                std::lock_guard<std::mutex> lock(state.Mutex);

                state.History.emplace_back(level, msg);
                if (state.History.size() > MaxHistory)
                    state.History.pop_front();

                sinks = state.Sinks;
            }

            for (auto& [id, sink] : sinks)
                sink(level, msg);
        }

        uint32_t AddSink(const LogSink& sink, bool replayHistory) {
            LogState& state = State();

            std::deque<std::pair<LogLevel, std::string>> history;
            uint32_t id;
            {
                std::lock_guard<std::mutex> lock(state.Mutex);

                id = state.NextSinkID++;
                state.Sinks.emplace_back(id, sink);

                if (replayHistory)
                    history = state.History;
            }

            for (auto& [level, msg] : history)
                sink(level, msg.c_str());

            return id;
        }

        void RemoveSink(uint32_t id) {
            LogState& state = State();
            std::lock_guard<std::mutex> lock(state.Mutex);

            for (auto it = state.Sinks.begin(); it != state.Sinks.end(); ++it) {
                if (it->first == id) {
                    state.Sinks.erase(it);
                    return;
                }
            }
        }
    }
}
