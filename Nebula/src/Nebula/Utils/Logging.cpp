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

        std::mutex s_Mutex;
        std::vector<std::pair<uint32_t, LogSink>> s_Sinks;
        std::deque<std::pair<LogLevel, std::string>> s_History;
        uint32_t s_NextSinkID = 1;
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

            std::vector<std::pair<uint32_t, LogSink>> sinks;
            {
                std::lock_guard<std::mutex> lock(s_Mutex);

                s_History.emplace_back(level, msg);
                if (s_History.size() > MaxHistory)
                    s_History.pop_front();

                sinks = s_Sinks;
            }

            for (auto& [id, sink] : sinks)
                sink(level, msg);
        }

        uint32_t AddSink(const LogSink& sink, bool replayHistory) {
            std::deque<std::pair<LogLevel, std::string>> history;
            uint32_t id;
            {
                std::lock_guard<std::mutex> lock(s_Mutex);

                id = s_NextSinkID++;
                s_Sinks.emplace_back(id, sink);

                if (replayHistory)
                    history = s_History;
            }

            for (auto& [level, msg] : history)
                sink(level, msg.c_str());

            return id;
        }

        void RemoveSink(uint32_t id) {
            std::lock_guard<std::mutex> lock(s_Mutex);

            for (auto it = s_Sinks.begin(); it != s_Sinks.end(); ++it) {
                if (it->first == id) {
                    s_Sinks.erase(it);
                    return;
                }
            }
        }
    }
}
