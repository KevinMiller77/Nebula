#pragma once
#include <string>

#include <Math/Math.h>
#include <Core/Ref.h>

struct ma_sound;

namespace Nebula {
    class AudioSource {
    public:
        AudioSource() = default;
        ~AudioSource();

        AudioSource(const AudioSource&) = delete;
        AudioSource& operator=(const AudioSource&) = delete;

        static Ref<AudioSource> LoadFromFile(const std::string& path, bool spatial = false, bool loop = false, float gain = 1.0f, float pitch = 1.0f);

        bool IsLoaded() const { return m_Sound != nullptr; }
        const std::string& GetFilePath() const { return m_FilePath; }

        bool GetSpatial() const { return m_Spatial; }
        bool GetLoop() const { return m_Loop; }
        float GetGain() const { return m_Gain; }
        float GetPitch() const { return m_Pitch; }
        float GetLengthSeconds() const;

        void SetPosition(const Vec3f& position);
        void SetSpatial(bool spatial);
        void SetLoop(bool loop);
        void SetGain(float gain);
        void SetPitch(float pitch);

        void Play();
        void Stop();
        bool IsPlaying() const;

    private:
        ma_sound* m_Sound = nullptr;
        std::string m_FilePath;

        bool m_Spatial = false;
        bool m_Loop = false;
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
