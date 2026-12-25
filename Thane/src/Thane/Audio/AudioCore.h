#pragma once
#include <Asset/AssetRef.h>
#include <Audio/Sound.h>
#include <Core/Ref.h>
#include <Math/Math.h>

struct ma_decoder;
struct ma_sound;

namespace Thane {
    class SoundPlayer {
    public:
        SoundPlayer() = default;
        ~SoundPlayer();

        SoundPlayer(const SoundPlayer&) = delete;
        SoundPlayer& operator=(const SoundPlayer&) = delete;

        static Ref<SoundPlayer> Create(const AssetRef<Sound>& sound, bool spatial = false, bool loop = false, float gain = 1.0f, float pitch = 1.0f);

        bool IsLoaded() const { return m_Voice != nullptr; }
        const AssetRef<Sound>& GetSound() const { return m_Sound; }

        bool GetSpatial() const { return m_Spatial; }
        bool GetLoop() const { return m_Loop; }
        float GetGain() const { return m_Gain; }
        float GetPitch() const { return m_Pitch; }
        float GetLengthSeconds() const;
        float GetPlayedSeconds() const;

        void SetPosition(const Vec3f& position);
        void SetSpatial(bool spatial);
        void SetLoop(bool loop);
        void SetGain(float gain);
        void SetPitch(float pitch);

        void Play();
        void Stop();
        bool IsPlaying() const;

        void Pause();
        void Resume();

    private:
        AssetRef<Sound> m_Sound;

        ma_decoder* m_Decoder = nullptr;
        ma_sound* m_Voice = nullptr;

        bool m_Spatial = false;
        bool m_Loop = false;
        bool m_IsPaused = false;
        float m_Gain = 1.0f;
        float m_Pitch = 1.0f;
    };

    class Audio {
    public:
        static void Init();
        static void Shutdown();
        static bool IsInitialized();

        static void SetListener(const Vec3f& position, const Vec3f& forward, const Vec3f& up);
    };
}
