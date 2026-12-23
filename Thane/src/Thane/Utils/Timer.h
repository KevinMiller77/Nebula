#pragma once
#include <chrono>
#include <Core/ThaneCommon.h>


namespace Thane{
    class Timer
    {
    public:
        void Start()
        {
            Reset();
            m_Frames = 0;
        }

        void Reset()
        {
            m_Start = Clock::now();
        }

        double GetTimePassed() const
        {
            return std::chrono::duration<double>(Clock::now() - m_Start).count();
        }

        // Counts a frame. Returns the frames in the last second once a second, and 0 the rest of the time
        uint32 FrameKeep()
        {
            m_Frames++;
            if (GetTimePassed() < 1.0)
                return 0;

            uint32 frames = m_Frames;
            Start();
            return frames;
        }

        double GetTimePassedReset()
        {
            double time = GetTimePassed();
            Reset();
            return time;
        }

        uint64_t GetTimeMS() const
        {
            return (uint64_t)(GetTimePassed() * 1000.0);
        }

    private:
        using Clock = std::chrono::steady_clock;

        Clock::time_point m_Start = Clock::now();
        uint32 m_Frames = 0;
    };
}
