#pragma once
#include <Core/Ref.h>

#include <miniaudio.h>

namespace Thane {
    class SoundOutput {
    public:
        explicit SoundOutput(const ma_context_config& config, const ma_backend* backend = nullptr);

        SoundOutput(const SoundOutput&) = delete;
        SoundOutput& operator=(const SoundOutput&) = delete;

        ma_engine* GetEngine() const { return m_Engine.get(); }
        bool IsSilent() const { return m_IsSilent; }

    private:
        void OpenDefaultDevice();

        ma_result OpenDevice(ma_context& context);
        ma_result CreateEngine(const ma_device& device);

        Ref<ma_context> m_SystemContext;
        Ref<ma_context> m_SilentContext;

        Ref<ma_engine> m_Engine;
        Ref<ma_device> m_Device;

        bool m_IsSilent = false;
    };
}
