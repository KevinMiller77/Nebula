#include "SoundOutput.h"

#include <Utils/Logging.h>

namespace Thane {
    namespace {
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

        void CloseDevice(ma_device* device) {
            ma_device_uninit(device);
            delete device;
        }

        void ReadFromEngine(ma_device* device, void* output, const void*, ma_uint32 frameCount) {
            ma_engine* engine = static_cast<SoundOutput*>(device->pUserData)->GetEngine();
            ma_engine_read_pcm_frames(engine, output, frameCount, nullptr);
        }
    }

    SoundOutput::SoundOutput(const ma_context_config& config, const ma_backend* backend) {
        const ma_backend silence = ma_backend_null;

        m_SystemContext = CreateContext(config, backend);
        m_SilentContext = CreateContext(ma_context_config_init(), &silence);

        if (m_SystemContext && m_SilentContext)
            OpenDefaultDevice();
    }

    // Without a device the sound goes on in silence, so that a game waiting for a sound to end doesn't wait forever
    void SoundOutput::OpenDefaultDevice() {
        ma_result result = OpenDevice(*m_SystemContext);
        m_IsSilent = result != MA_SUCCESS;

        if (m_IsSilent) {
            LOG_ERR("[Audio] Couldn't play on the sound device: %s\n", ma_result_description(result));
            result = OpenDevice(*m_SilentContext);

            if (result != MA_SUCCESS)
                LOG_ERR("[Audio] Couldn't go on in silence: %s\n", ma_result_description(result));
        }
    }

    ma_result SoundOutput::OpenDevice(ma_context& context) {
        ma_device_config config = ma_device_config_init(ma_device_type_playback);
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
        if (result == MA_SUCCESS)
            result = ma_device_start(device.get());
        if (result == MA_SUCCESS)
            m_Device = device;

        return result;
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
