#include "AudioCore.h"

#include <miniaudio.h>

#include <Utils/Logging.h>

namespace Thane {
    static ma_engine* s_Engine = nullptr;

    void Audio::Init() {
        if (s_Engine)
            return;

        s_Engine = new ma_engine();
        ma_result result = ma_engine_init(nullptr, s_Engine);

        if (result != MA_SUCCESS) {
            LOG_ERR("Failed to start audio: %s\n", ma_result_description(result));
            delete s_Engine;
            s_Engine = nullptr;
        }
    }

    void Audio::Shutdown() {
        if (!s_Engine)
            return;

        ma_engine_uninit(s_Engine);
        delete s_Engine;
        s_Engine = nullptr;
    }

    bool Audio::IsInitialized() {
        return s_Engine != nullptr;
    }

    void Audio::SetListener(const Vec3f& position, const Vec3f& forward, const Vec3f& up) {
        if (!s_Engine)
            return;

        ma_engine_listener_set_position(s_Engine, 0, position.X, position.Y, position.Z);
        ma_engine_listener_set_direction(s_Engine, 0, forward.X, forward.Y, forward.Z);
        ma_engine_listener_set_world_up(s_Engine, 0, up.X, up.Y, up.Z);
    }

    Ref<AudioSource> AudioSource::LoadFromFile(const std::string& path, bool spatial, bool loop, float gain, float pitch) {
        Ref<AudioSource> source = CreateRef<AudioSource>();
        source->m_FilePath = path;
        source->m_Spatial = spatial;
        source->m_Loop = loop;
        source->m_Gain = gain;
        source->m_Pitch = pitch;

        if (!s_Engine)
            return source;

        source->m_Sound = new ma_sound();
        ma_result result = ma_sound_init_from_file(s_Engine, path.c_str(), 0, nullptr, nullptr, source->m_Sound);

        if (result != MA_SUCCESS) {
            LOG_ERR("Failed to load audio %s: %s\n", path.c_str(), ma_result_description(result));
            delete source->m_Sound;
            source->m_Sound = nullptr;
            return source;
        }

        ma_sound_set_spatialization_enabled(source->m_Sound, spatial);
        ma_sound_set_looping(source->m_Sound, loop);
        ma_sound_set_volume(source->m_Sound, gain);
        ma_sound_set_pitch(source->m_Sound, pitch);

        return source;
    }

    AudioSource::~AudioSource() {
        if (!m_Sound)
            return;

        // After Audio::Shutdown the sound's node graph is gone, so only the memory is freed
        if (s_Engine)
            ma_sound_uninit(m_Sound);

        delete m_Sound;
    }

    float AudioSource::GetLengthSeconds() const {
        float length = 0.0f;

        if (m_Sound)
            ma_sound_get_length_in_seconds(m_Sound, &length);

        return length;
    }

    void AudioSource::SetPosition(const Vec3f& position) {
        if (m_Sound)
            ma_sound_set_position(m_Sound, position.X, position.Y, position.Z);
    }

    void AudioSource::SetSpatial(bool spatial) {
        m_Spatial = spatial;

        if (m_Sound)
            ma_sound_set_spatialization_enabled(m_Sound, spatial);
    }

    void AudioSource::SetLoop(bool loop) {
        m_Loop = loop;

        if (m_Sound)
            ma_sound_set_looping(m_Sound, loop);
    }

    void AudioSource::SetGain(float gain) {
        m_Gain = gain;

        if (m_Sound)
            ma_sound_set_volume(m_Sound, gain);
    }

    void AudioSource::SetPitch(float pitch) {
        m_Pitch = pitch;

        if (m_Sound)
            ma_sound_set_pitch(m_Sound, pitch);
    }

    void AudioSource::Play() {
        if (m_Sound)
            ma_sound_start(m_Sound);
    }

    void AudioSource::Stop() {
        if (!m_Sound || !s_Engine)
            return;

        ma_sound_stop(m_Sound);
        ma_sound_seek_to_pcm_frame(m_Sound, 0);
    }

    bool AudioSource::IsPlaying() const {
        return m_Sound && ma_sound_is_playing(m_Sound);
    }
}
