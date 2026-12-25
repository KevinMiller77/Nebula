#include "AudioCore.h"

#include "SoundOutput.h"

#include <Utils/Logging.h>

namespace Thane {
    static SoundOutput* s_Output = nullptr;
    static ma_engine* s_Engine = nullptr;

    void Audio::Init() {
        if (s_Output)
            return;

        s_Output = new SoundOutput(ma_context_config_init());
        s_Output->FollowDefaultDevice();
        s_Engine = s_Output->GetEngine();
    }

    void Audio::Shutdown() {
        s_Engine = nullptr;
        delete s_Output;
        s_Output = nullptr;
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

    Ref<SoundPlayer> SoundPlayer::Create(const AssetRef<Sound>& sound, bool spatial, bool loop, float gain, float pitch) {
        Ref<SoundPlayer> player = CreateRef<SoundPlayer>();
        player->m_Sound = sound;
        player->m_Spatial = spatial;
        player->m_Loop = loop;
        player->m_Gain = gain;
        player->m_Pitch = pitch;

        if (!s_Engine || !sound.Get() || sound.Get()->GetEncoded().empty())
            return player;

        const std::vector<uint8_t>& encoded = sound.Get()->GetEncoded();
        ma_decoder* decoder = new ma_decoder();
        ma_result result = ma_decoder_init_memory(encoded.data(), encoded.size(), nullptr, decoder);

        if (result != MA_SUCCESS) {
            LOG_ERR("[Audio] Couldn't decode %s: %s\n", sound.Get()->GetCodeName().c_str(), ma_result_description(result));
            delete decoder;
            return player;
        }

        ma_sound* voice = new ma_sound();
        result = ma_sound_init_from_data_source(s_Engine, decoder, 0, nullptr, voice);

        if (result != MA_SUCCESS) {
            LOG_ERR("[Audio] Couldn't play %s: %s\n", sound.Get()->GetCodeName().c_str(), ma_result_description(result));
            ma_decoder_uninit(decoder);
            delete decoder;
            delete voice;
            return player;
        }

        player->m_Decoder = decoder;
        player->m_Voice = voice;

        ma_sound_set_spatialization_enabled(voice, spatial);
        ma_sound_set_looping(voice, loop);
        ma_sound_set_volume(voice, gain);
        ma_sound_set_pitch(voice, pitch);

        return player;
    }

    SoundPlayer::~SoundPlayer() {
        if (!m_Voice)
            return;

        // After Audio::Shutdown the voice's node graph is gone, so only the memory is freed
        if (s_Engine)
            ma_sound_uninit(m_Voice);
        delete m_Voice;

        ma_decoder_uninit(m_Decoder);
        delete m_Decoder;
    }

    float SoundPlayer::GetLengthSeconds() const {
        float length = 0.0f;

        if (m_Voice)
            ma_sound_get_length_in_seconds(m_Voice, &length);

        return length;
    }

    float SoundPlayer::GetPlayedSeconds() const {
        float played = 0.0f;

        if (m_Voice)
            ma_sound_get_cursor_in_seconds(m_Voice, &played);

        return played;
    }

    void SoundPlayer::SetPosition(const Vec3f& position) {
        if (m_Voice)
            ma_sound_set_position(m_Voice, position.X, position.Y, position.Z);
    }

    void SoundPlayer::SetSpatial(bool spatial) {
        m_Spatial = spatial;

        if (m_Voice)
            ma_sound_set_spatialization_enabled(m_Voice, spatial);
    }

    void SoundPlayer::SetLoop(bool loop) {
        m_Loop = loop;

        if (m_Voice)
            ma_sound_set_looping(m_Voice, loop);
    }

    void SoundPlayer::SetGain(float gain) {
        m_Gain = gain;

        if (m_Voice)
            ma_sound_set_volume(m_Voice, gain);
    }

    void SoundPlayer::SetPitch(float pitch) {
        m_Pitch = pitch;

        if (m_Voice)
            ma_sound_set_pitch(m_Voice, pitch);
    }

    void SoundPlayer::Play() {
        m_IsPaused = false;

        if (m_Voice && s_Engine)
            ma_sound_start(m_Voice);
    }

    void SoundPlayer::Stop() {
        m_IsPaused = false;

        if (!m_Voice || !s_Engine)
            return;

        ma_sound_stop(m_Voice);
        ma_sound_seek_to_pcm_frame(m_Voice, 0);
    }

    bool SoundPlayer::IsPlaying() const {
        return m_Voice && s_Engine && ma_sound_is_playing(m_Voice);
    }

    void SoundPlayer::Pause() {
        if (!IsPlaying())
            return;

        m_IsPaused = true;
        ma_sound_stop(m_Voice);
    }

    // Only a sound that was playing when it was paused goes on
    void SoundPlayer::Resume() {
        if (m_IsPaused)
            Play();
    }
}
