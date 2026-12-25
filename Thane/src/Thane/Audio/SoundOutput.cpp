#include "SoundOutput.h"

#include <algorithm>
#include <chrono>

#include <Utils/Logging.h>

namespace Thane {
    namespace {
        constexpr std::chrono::milliseconds s_TimeBetweenLooks(500);
        constexpr int s_MostLooksToSkip = 15;

        bool MovesSoundItself(const ma_context& context) {
            return context.backend == ma_backend_coreaudio;
        }

        bool IsSameDevice(const std::optional<ma_device_id>& first, const std::optional<ma_device_id>& second) {
            if (!first || !second)
                return !first && !second;

            return ma_device_id_equal(&*first, &*second);
        }

        Ref<ma_context> CreateContext(const ma_context_config& config, const ma_backend* backend) {
            ma_context* context = new ma_context();
            ma_result result = ma_context_init(backend, backend ? 1 : 0, &config, context);

            if (result != MA_SUCCESS) {
                LOG_ERR("[Audio] Couldn't start: %s\n", ma_result_description(result));
                delete context;
                return nullptr;
            }

            return Ref<ma_context>(context, [](ma_context* context) {
                ma_context_uninit(context);
                delete context;
            });
        }

        Ref<ma_context> CreateSilentContext() {
            const ma_backend silence = ma_backend_null;
            return CreateContext(ma_context_config_init(), &silence);
        }

        // Also wakes a device that was unplugged, which miniaudio would otherwise wait for
        void CloseDevice(ma_device* device) {
            if (!MovesSoundItself(*device->pContext))
                ma_device_stop(device);

            ma_device_uninit(device);
            delete device;
        }

        void ReadFromEngine(ma_device* device, void* output, const void*, ma_uint32 frameCount) {
            ma_engine* engine = static_cast<SoundOutput*>(device->pUserData)->GetEngine();
            ma_engine_read_pcm_frames(engine, output, frameCount, nullptr);
        }
    }

    SoundOutput::SoundOutput(const ma_context_config& config, const ma_backend* backend) {
        m_SystemContext = CreateContext(config, backend);
        m_SilentContext = CreateSilentContext();

        if (m_SystemContext && m_SilentContext)
            MoveToDefaultDevice();
    }

    SoundOutput::~SoundOutput() {
        {
            std::lock_guard<std::mutex> lock(m_Mutex);
            m_IsStopping = true;
        }
        m_Wake.notify_all();

        if (m_Thread.joinable())
            m_Thread.join();
    }

    // The thread's own context starts COM on it, which opening a device on Windows needs
    void SoundOutput::FollowDefaultDevice() {
        if (!m_Engine || IsMovedBySystem())
            return;

        m_Thread = std::thread([this] {
            Ref<ma_context> threadContext = CreateSilentContext();
            std::unique_lock<std::mutex> lock(m_Mutex);

            while (!IsMovedBySystem() && !m_Wake.wait_for(lock, s_TimeBetweenLooks, [this] { return m_IsStopping; }))
                MoveToDefaultDevice();
        });
    }

    // Without a device the sound goes on in silence, so that a game waiting for a sound to end doesn't wait forever
    void SoundOutput::MoveToDefaultDevice() {
        std::optional<ma_device_id> id;
        bool isListed = FindDefaultDevice(id);

        if (m_Device && (!isListed || IsPlayingOn(id) || SkipsLook(id)))
            return;

        ma_result result = id ? OpenDevice(*m_SystemContext, &*id) : MA_NO_DEVICE;

        if (result == MA_SUCCESS)
            m_DeviceID = id;
        else if (!id || !IsPlaying())
            GoSilent();

        if (result != MA_SUCCESS && result != m_LastResult)
            LOG_ERR("[Audio] Couldn't play on the sound device: %s\n", ma_result_description(result));

        RememberResult(id, result);
    }

    bool SoundOutput::FindDefaultDevice(std::optional<ma_device_id>& id) const {
        ma_device_info* devices = nullptr;
        ma_uint32 count = 0;

        if (ma_context_get_devices(m_SystemContext.get(), &devices, &count, nullptr, nullptr) != MA_SUCCESS)
            return false;

        for (ma_uint32 i = 0; i < count; i++) {
            if (devices[i].isDefault)
                id = devices[i].id;
        }

        return true;
    }

    bool SoundOutput::IsMovedBySystem() const {
        return MovesSoundItself(*m_SystemContext) && !IsSilent();
    }

    bool SoundOutput::IsPlaying() const {
        return m_Device && ma_device_is_started(m_Device.get());
    }

    bool SoundOutput::IsPlayingOn(const std::optional<ma_device_id>& id) const {
        return IsPlaying() && IsSameDevice(id, m_DeviceID);
    }

    bool SoundOutput::SkipsLook(const std::optional<ma_device_id>& id) {
        return IsPlaying() && IsSameDevice(id, m_FailedID) && m_LooksToSkip-- > 0;
    }

    // Every failed try leaks a little inside miniaudio, so the same device is tried less and less often
    void SoundOutput::RememberResult(const std::optional<ma_device_id>& id, ma_result result) {
        bool hasFailed = result != MA_SUCCESS;
        bool hasFailedBefore = m_LastResult != MA_SUCCESS && IsSameDevice(id, m_FailedID);

        m_LastSkip = hasFailed && hasFailedBefore ? std::min(m_LastSkip * 2 + 1, s_MostLooksToSkip) : 0;
        m_LooksToSkip = m_LastSkip;

        m_FailedID = hasFailed ? id : std::nullopt;
        m_LastResult = result;
    }

    ma_result SoundOutput::OpenDevice(ma_context& context, const ma_device_id* id) {
        ma_device_config config = ma_device_config_init(ma_device_type_playback);
        config.playback.pDeviceID = MovesSoundItself(context) ? nullptr : id;
        config.playback.format = ma_format_f32;
        config.playback.channels = m_Engine ? ma_engine_get_channels(m_Engine.get()) : 0;
        config.sampleRate = m_Engine ? ma_engine_get_sample_rate(m_Engine.get()) : 0;

        config.dataCallback = ReadFromEngine;
        config.pUserData = this;
        config.noPreSilencedOutputBuffer = MA_TRUE;
        config.noFixedSizedCallback = MA_TRUE;
        config.noClip = MA_TRUE;

        ma_device* opened = new ma_device();
        ma_result result = ma_device_init(&context, &config, opened);

        if (result != MA_SUCCESS) {
            delete opened;
            return result;
        }

        Ref<ma_device> device(opened, CloseDevice);

        if (!m_Engine)
            result = CreateEngine(*device);
        if (result != MA_SUCCESS)
            return result;

        m_Device = nullptr;
        result = ma_device_start(device.get());

        if (result == MA_SUCCESS)
            m_Device = device;

        return result;
    }

    void SoundOutput::GoSilent() {
        m_DeviceID = std::nullopt;
        ma_result result = OpenDevice(*m_SilentContext, nullptr);

        if (result != MA_SUCCESS)
            LOG_ERR("[Audio] Couldn't go on in silence: %s\n", ma_result_description(result));
    }

    ma_result SoundOutput::CreateEngine(const ma_device& device) {
        ma_engine_config config = ma_engine_config_init();
        config.noDevice = MA_TRUE;
        config.channels = device.playback.channels;
        config.sampleRate = device.sampleRate;

        ma_engine* engine = new ma_engine();
        ma_result result = ma_engine_init(&config, engine);

        if (result != MA_SUCCESS) {
            delete engine;
            return result;
        }

        m_Engine = Ref<ma_engine>(engine, [](ma_engine* engine) {
            ma_engine_uninit(engine);
            delete engine;
        });
        return MA_SUCCESS;
    }
}
