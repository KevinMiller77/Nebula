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
            LOG_ERR("[Audio] Couldn't start: %s\n", ma_result_description(result));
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

    Ref<AudioSource> AudioSource::Create(const AssetRef<Sound>& sound, bool spatial, bool loop, float gain, float pitch) {
        Ref<AudioSource> source = CreateRef<AudioSource>();
        source->m_Sound = sound;
        source->m_Spatial = spatial;
        source->m_Loop = loop;
        source->m_Gain = gain;
        source->m_Pitch = pitch;

        if (!s_Engine || !sound.Get() || sound.Get()->GetEncoded().empty())
            return source;

        const std::vector<uint8_t>& encoded = sound.Get()->GetEncoded();
        ma_decoder* decoder = new ma_decoder();
        ma_result result = ma_decoder_init_memory(encoded.data(), encoded.size(), nullptr, decoder);

        if (result != MA_SUCCESS) {
            LOG_ERR("[Audio] Couldn't decode %s: %s\n", sound.Get()->GetCodeName().c_str(), ma_result_description(result));
            delete decoder;
            return source;
        }

        ma_sound* voice = new ma_sound();
        result = ma_sound_init_from_data_source(s_Engine, decoder, 0, nullptr, voice);

        if (result != MA_SUCCESS) {
            LOG_ERR("[Audio] Couldn't play %s: %s\n", sound.Get()->GetCodeName().c_str(), ma_result_description(result));
            ma_decoder_uninit(decoder);
            delete decoder;
            delete voice;
            return source;
        }

        source->m_Decoder = decoder;
        source->m_Voice = voice;

        ma_sound_set_spatialization_enabled(voice, spatial);
        ma_sound_set_looping(voice, loop);
        ma_sound_set_volume(voice, gain);
        ma_sound_set_pitch(voice, pitch);

        return source;
    }

    AudioSource::~AudioSource() {
        if (!m_Voice)
            return;

        // After Audio::Shutdown the voice's node graph is gone, so only the memory is freed
        if (s_Engine)
            ma_sound_uninit(m_Voice);
        delete m_Voice;

        ma_decoder_uninit(m_Decoder);
        delete m_Decoder;
    }

    float AudioSource::GetLengthSeconds() const {
        float length = 0.0f;

        if (m_Voice)
            ma_sound_get_length_in_seconds(m_Voice, &length);

        return length;
    }

    void AudioSource::SetPosition(const Vec3f& position) {
        if (m_Voice)
            ma_sound_set_position(m_Voice, position.X, position.Y, position.Z);
    }

    void AudioSource::SetSpatial(bool spatial) {
        m_Spatial = spatial;

        if (m_Voice)
            ma_sound_set_spatialization_enabled(m_Voice, spatial);
    }

    void AudioSource::SetLoop(bool loop) {
        m_Loop = loop;

        if (m_Voice)
            ma_sound_set_looping(m_Voice, loop);
    }

    void AudioSource::SetGain(float gain) {
        m_Gain = gain;

        if (m_Voice)
            ma_sound_set_volume(m_Voice, gain);
    }

    void AudioSource::SetPitch(float pitch) {
        m_Pitch = pitch;

        if (m_Voice)
            ma_sound_set_pitch(m_Voice, pitch);
    }

    void AudioSource::Play() {
        if (m_Voice)
            ma_sound_start(m_Voice);
    }

    void AudioSource::Stop() {
        if (!m_Voice || !s_Engine)
            return;

        ma_sound_stop(m_Voice);
        ma_sound_seek_to_pcm_frame(m_Voice, 0);
    }

    bool AudioSource::IsPlaying() const {
        return m_Voice && ma_sound_is_playing(m_Voice);
    }
}
