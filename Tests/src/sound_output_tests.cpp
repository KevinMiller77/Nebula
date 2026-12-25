#include <doctest/doctest.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <thread>
#include <vector>

#include <Audio/SoundOutput.h>

#include "error_log.h"

using namespace Thane;

namespace {
    constexpr int Screen = 1;
    constexpr int Gamepad = 2;

    struct FakeSpeakers {
        int Default = Screen;
        bool CanOpen = true;

        std::atomic<ma_device*> Playing = nullptr;

        float PlayUntilLoudest(ma_uint32 frameCount) {
            std::vector<float> samples(frameCount * Playing.load()->playback.internalChannels);
            ma_device_handle_backend_data_callback(Playing, samples.data(), nullptr, frameCount);
            return *std::max_element(samples.begin(), samples.end());
        }
    };

    FakeSpeakers& SpeakersOf(ma_context* context) {
        return *static_cast<FakeSpeakers*>(context->pUserData);
    }

    ma_result OpenSpeaker(ma_device* device, const ma_device_config*, ma_device_descriptor* playback, ma_device_descriptor*) {
        FakeSpeakers& speakers = SpeakersOf(device->pContext);
        if (!speakers.CanOpen)
            return MA_FAILED_TO_OPEN_BACKEND_DEVICE;

        playback->format = ma_format_f32;
        playback->channels = speakers.Default == Screen ? 2 : 4;
        playback->sampleRate = speakers.Default == Screen ? 48000 : 44100;
        playback->periodSizeInFrames = 480;
        playback->periodCount = 2;
        ma_channel_map_init_standard(ma_standard_channel_map_default, playback->channelMap, MA_MAX_CHANNELS, playback->channels);

        speakers.Playing = device;
        return MA_SUCCESS;
    }

    ma_result CloseSpeaker(ma_device* device) {
        SpeakersOf(device->pContext).Playing = nullptr;
        return MA_SUCCESS;
    }

    ma_result DoNothing(ma_device*) {
        return MA_SUCCESS;
    }

    ma_result StartSystem(ma_context*, const ma_context_config*, ma_backend_callbacks* callbacks) {
        callbacks->onDeviceInit = OpenSpeaker;
        callbacks->onDeviceUninit = CloseSpeaker;
        callbacks->onDeviceStart = DoNothing;
        callbacks->onDeviceStop = DoNothing;
        return MA_SUCCESS;
    }

    struct Tone {
        explicit Tone(ma_engine* engine) : Engine(engine) {
            ma_waveform_config config = ma_waveform_config_init(ma_format_f32, 1, 48000, ma_waveform_type_sine, 0.5, 440.0);
            ma_waveform_init(&config, &Wave);
            ma_sound_init_from_data_source(Engine, &Wave, 0, nullptr, &Voice);
            ma_sound_start(&Voice);
        }

        ~Tone() {
            ma_sound_uninit(&Voice);
            ma_waveform_uninit(&Wave);
        }

        ma_uint64 GetEngineFrames() const { return ma_engine_get_time_in_pcm_frames(Engine); }

        ma_engine* Engine;
        ma_waveform Wave;
        ma_sound Voice;
    };

    template<typename Condition>
    bool WaitUntil(const Condition& isMet) {
        for (int i = 0; i < 500 && !isMet(); i++)
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        return isMet();
    }

    Scope<SoundOutput> PlayOn(FakeSpeakers& speakers) {
        const ma_backend backend = ma_backend_custom;
        ma_context_config config = ma_context_config_init();
        config.custom.onContextInit = StartSystem;
        config.pUserData = &speakers;
        return CreateScope<SoundOutput>(config, &backend);
    }
}

TEST_SUITE("SoundOutput") {
    TEST_CASE("The engine plays the way the device does") {
        for (int speaker : { Screen, Gamepad }) {
            FakeSpeakers speakers;
            speakers.Default = speaker;
            Scope<SoundOutput> output = PlayOn(speakers);
            REQUIRE(output->GetEngine());

            Tone tone(output->GetEngine());

            CHECK(ma_device_is_started(speakers.Playing));
            CHECK(speakers.PlayUntilLoudest(480) > 0.1f);
            CHECK_FALSE(output->IsSilent());
            CHECK(tone.GetEngineFrames() == 480);
            CHECK(ma_engine_get_channels(output->GetEngine()) == (speaker == Screen ? 2 : 4));
            CHECK(ma_engine_get_sample_rate(output->GetEngine()) == (speaker == Screen ? 48000 : 44100));
        }
    }

    TEST_CASE("A sound goes on in silence without a device") {
        FakeSpeakers speakers;
        speakers.CanOpen = false;
        ErrorLog log;
        Scope<SoundOutput> output = PlayOn(speakers);

        REQUIRE(output->GetEngine());
        CHECK(output->IsSilent());
        CHECK(log.Errors.size() == 1);

        Tone tone(output->GetEngine());
        CHECK(WaitUntil([&] { return tone.GetEngineFrames() > 0; }));
    }
}
