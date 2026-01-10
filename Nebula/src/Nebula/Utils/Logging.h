#pragma once

#include <cstdint>
#include <functional>

#define DEBUG_LEVEL 5   //(Debugging level; 1) Error  2) Warning 3) Info
//                  4) Debug 5) Verbose 6)Too Much Info

namespace Nebula {
    enum class LogLevel { Naked, Error, Warning, Info, Debug, Verbose, TMI };

    using LogSink = std::function<void(LogLevel, const char*)>;

    namespace Log {
        void Write(LogLevel level, const char* fmt, ...)
#if defined(__GNUC__) || defined(__clang__)
            __attribute__((format(printf, 2, 3)))
#endif
            ;

        // Sinks run on whichever thread logged.
        uint32_t AddSink(const LogSink& sink, bool replayHistory = true);
        void RemoveSink(uint32_t id);
    }
}

#define NEB_LOG_WRITE(level, ...) ::Nebula::Log::Write(::Nebula::LogLevel::level, __VA_ARGS__)

#ifdef DEBUG_LEVEL
#define LOG(type, ...) LOG_##type(__VA_ARGS__)
#define LOG_TAG(type, tag, ...) LOG_##type##_TAG(tag, __VA_ARGS__)
#else
#define LOG(type, ...)
#define LOG_TAG(type, tag, ...)
#endif

#if DEBUG_LEVEL
#define LOG_NAKED(...) NEB_LOG_WRITE(Naked, __VA_ARGS__)
#define LOG_NAKED_TAG(tag, ...) NEB_LOG_WRITE(Naked, tag __VA_ARGS__)
#else
#define LOG_NAKED(...)
#define LOG_NAKED_TAG(tag, ...)
#endif

//Error Log
#if DEBUG_LEVEL > 0
#define LOG_ERR(...) NEB_LOG_WRITE(Error, "[Nebula] E: " __VA_ARGS__)
#define LOG_ERR_TAG(tag,...) NEB_LOG_WRITE(Error, "[Nebula]" tag " E: " __VA_ARGS__)
#else
#define LOG_ERR(...)
#define LOG_ERR_TAG(tag,...)
#endif

//Warning Log
#if DEBUG_LEVEL > 1
#define LOG_WRN(...) NEB_LOG_WRITE(Warning, "[Nebula] W: " __VA_ARGS__)
#define LOG_WRN_TAG(tag,...) NEB_LOG_WRITE(Warning, "[Nebula]" tag " W: " __VA_ARGS__)
#else
#define LOG_WRN(...)
#define LOG_WRN_TAG(tag,...)
#endif

//Info Log
#if DEBUG_LEVEL > 2
#define LOG_INF(...) NEB_LOG_WRITE(Info, "[Nebula] I: " __VA_ARGS__)
#define LOG_INF_TAG(tag,...) NEB_LOG_WRITE(Info, "[Nebula]" tag " I: " __VA_ARGS__)
#else
#define LOG_INF(...)
#define LOG_INF_TAG(tag,...)
#endif

//Debug Log
#if DEBUG_LEVEL > 3
#define LOG_DBG(...) NEB_LOG_WRITE(Debug, "[Nebula] D: " __VA_ARGS__)
#define LOG_DBG_TAG(tag,...) NEB_LOG_WRITE(Debug, "[Nebula]" tag " D: " __VA_ARGS__)
#else
#define LOG_DBG(...)
#define LOG_DBG_TAG(tag,...)
#endif

//Verbose Log
#if DEBUG_LEVEL > 4
#define LOG_VER(...) NEB_LOG_WRITE(Verbose, "[Nebula] V: " __VA_ARGS__)
#define LOG_VER_TAG(tag,...) NEB_LOG_WRITE(Verbose, "[Nebula]" tag " V: " __VA_ARGS__)
#else
#define LOG_VER(...)
#define LOG_VER_TAG(tag,...)
#endif

//TMI Log
#if DEBUG_LEVEL > 5
#define LOG_TMI(...) NEB_LOG_WRITE(TMI, "[Nebula] TMI: " __VA_ARGS__)
#define LOG_TMI_TAG(tag,...) NEB_LOG_WRITE(TMI, "[Nebula]" tag " TMI: " __VA_ARGS__)
#else
#define LOG_TMI(...)
#define LOG_TMI_TAG(tag,...)
#endif
