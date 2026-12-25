#pragma once
#include <Core/Ref.h>

#include <condition_variable>
#include <mutex>
#include <optional>
#include <thread>

#include <miniaudio.h>

namespace Thane {
    class SoundOutput {
    public:
        explicit SoundOutput(const ma_context_config& config, const ma_backend* backend = nullptr);
        ~SoundOutput();

        SoundOutput(const SoundOutput&) = delete;
        SoundOutput& operator=(const SoundOutput&) = delete;

        ma_engine* GetEngine() const { return m_Engine.get(); }
        bool IsSilent() const { return !m_DeviceID; }

        void MoveToDefaultDevice();
        void FollowDefaultDevice();

    private:
        bool FindDefaultDevice(std::optional<ma_device_id>& id) const;
        bool IsMovedBySystem() const;

        bool IsPlaying() const;
        bool IsPlayingOn(const std::optional<ma_device_id>& id) const;

        bool SkipsLook(const std::optional<ma_device_id>& id);
        void RememberResult(const std::optional<ma_device_id>& id, ma_result result);

        ma_result OpenDevice(ma_context& context, const ma_device_id* id);
        void GoSilent();
        ma_result CreateEngine(const ma_device& device);

        Ref<ma_context> m_SystemContext;
        Ref<ma_context> m_SilentContext;

        Ref<ma_engine> m_Engine;
        Ref<ma_device> m_Device;
        std::optional<ma_device_id> m_DeviceID;

        std::optional<ma_device_id> m_FailedID;
        ma_result m_LastResult = MA_SUCCESS;
        int m_LooksToSkip = 0;
        int m_LastSkip = 0;

        std::thread m_Thread;
        std::mutex m_Mutex;
        std::condition_variable m_Wake;
        bool m_IsStopping = false;
    };
}
