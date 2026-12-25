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
    constexpr int NoSpeakers = 0;
    constexpr int Screen = 1;
    constexpr int Gamepad = 2;

    struct FakeSpeakers {
        std::atomic<int> Default = Screen;
        bool CanOpen = true;
        bool CanList = true;
        bool CanStart = true;

        std::vector<int> Opened;
        std::atomic<ma_device*> Playing = nullptr;
        std::atomic<int> PlayingOn = NoSpeakers;

        float PlayUntilLoudest(ma_uint32 frameCount) {
            std::vector<float> samples(frameCount * Playing.load()->playback.internalChannels);
            ma_device_handle_backend_data_callback(Playing, samples.data(), nullptr, frameCount);
            return *std::max_element(samples.begin(), samples.end());
        }
    };

    FakeSpeakers& SpeakersOf(ma_context* context) {
        return *static_cast<FakeSpeakers*>(context->pUserData);
    }

    ma_result ListSpeakers(ma_context* context, ma_enum_devices_callback_proc found, void* userData) {
        if (!SpeakersOf(context).CanList)
            return MA_ERROR;

        for (int speaker : { Screen, Gamepad }) {
            ma_device_info info = {};
            info.id.custom.i = speaker;
            info.isDefault = speaker == SpeakersOf(context).Default;
            found(context, ma_device_type_playback, &info, userData);
        }
        return MA_SUCCESS;
    }

    ma_result OpenSpeaker(ma_device* device, const ma_device_config*, ma_device_descriptor* playback, ma_device_descriptor*) {
        FakeSpeakers& speakers = SpeakersOf(device->pContext);
        const int speaker = playback->pDeviceID->custom.i;
        speakers.Opened.push_back(speaker);

        if (!speakers.CanOpen)
            return MA_FAILED_TO_OPEN_BACKEND_DEVICE;

        playback->format = ma_format_f32;
        playback->channels = speaker == Screen ? 2 : 4;
        playback->sampleRate = speaker == Screen ? 48000 : 44100;
        playback->periodSizeInFrames = 480;
        playback->periodCount = 2;
        ma_channel_map_init_standard(ma_standard_channel_map_default, playback->channelMap, MA_MAX_CHANNELS, playback->channels);

        speakers.Playing = device;
        speakers.PlayingOn = speaker;
        return MA_SUCCESS;
    }

    ma_result CloseSpeaker(ma_device* device) {
        ma_device* closed = device;
        SpeakersOf(device->pContext).Playing.compare_exchange_strong(closed, nullptr);
        return MA_SUCCESS;
    }

    ma_result StartSpeaker(ma_device* device) {
        return SpeakersOf(device->pContext).CanStart ? MA_SUCCESS : MA_FAILED_TO_START_BACKEND_DEVICE;
    }

    ma_result StopSpeaker(ma_device*) {
        return MA_SUCCESS;
    }

    ma_result StartSystem(ma_context*, const ma_context_config*, ma_backend_callbacks* callbacks) {
        callbacks->onContextEnumerateDevices = ListSpeakers;
        callbacks->onDeviceInit = OpenSpeaker;
        callbacks->onDeviceUninit = CloseSpeaker;
        callbacks->onDeviceStart = StartSpeaker;
        callbacks->onDeviceStop = StopSpeaker;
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

    TEST_CASE("Sound stays on a device that is still the default") {
        FakeSpeakers speakers;
        Scope<SoundOutput> output = PlayOn(speakers);
        output->MoveToDefaultDevice();

        CHECK(speakers.Opened == std::vector<int>{ Screen });
    }

    TEST_CASE("Sound goes on where it was on the new default device") {
        FakeSpeakers speakers;
        Scope<SoundOutput> output = PlayOn(speakers);
        Tone tone(output->GetEngine());
        speakers.PlayUntilLoudest(480);

        speakers.Default = Gamepad;
        output->MoveToDefaultDevice();
        REQUIRE(speakers.Playing);
        CHECK(speakers.Playing.load()->playback.channels == 2);
        CHECK(speakers.Playing.load()->sampleRate == 48000);

        CHECK(speakers.PlayUntilLoudest(441) > 0.1f);
        CHECK(speakers.Opened == std::vector<int>{ Screen, Gamepad });
        CHECK(tone.GetEngineFrames() == doctest::Approx(960).epsilon(0.01));
    }

    TEST_CASE("Sound stays where it is until the new device opens") {
        FakeSpeakers speakers;
        Scope<SoundOutput> output = PlayOn(speakers);
        ma_device* screen = speakers.Playing;
        ErrorLog log;

        speakers.Default = Gamepad;
        speakers.CanOpen = false;
        output->MoveToDefaultDevice();
        output->MoveToDefaultDevice();

        CHECK_FALSE(output->IsSilent());
        CHECK(speakers.Playing == screen);
        CHECK(ma_device_is_started(screen));
        CHECK(log.Errors.size() == 1);

        speakers.CanOpen = true;
        output->MoveToDefaultDevice();
        output->MoveToDefaultDevice();
        CHECK(speakers.Opened == std::vector<int>{ Screen, Gamepad, Gamepad, Gamepad });

        speakers.Default = Screen;
        speakers.CanOpen = false;
        output->MoveToDefaultDevice();
        CHECK(log.Errors.size() == 2);
    }

    TEST_CASE("A device that keeps failing is tried less often") {
        FakeSpeakers speakers;
        Scope<SoundOutput> output = PlayOn(speakers);

        speakers.Default = Gamepad;
        speakers.CanOpen = false;
        for (int i = 0; i < 100; i++)
            output->MoveToDefaultDevice();

        CHECK(speakers.Opened.size() == 11);
    }

    TEST_CASE("Sound stays on its device when the devices can't be listed") {
        FakeSpeakers speakers;
        Scope<SoundOutput> output = PlayOn(speakers);

        speakers.CanList = false;
        output->MoveToDefaultDevice();

        CHECK_FALSE(output->IsSilent());
        CHECK(speakers.Opened == std::vector<int>{ Screen });
    }

    TEST_CASE("A sound goes on in silence when its device is gone") {
        FakeSpeakers speakers;
        Scope<SoundOutput> output = PlayOn(speakers);
        Tone tone(output->GetEngine());

        SUBCASE("and there is no other") {
            speakers.Default = NoSpeakers;
        }
        SUBCASE("and the other can't be opened") {
            ma_device_stop(speakers.Playing);
            speakers.Default = Gamepad;
            speakers.CanOpen = false;
        }
        SUBCASE("and the other can't be started") {
            speakers.Default = Gamepad;
            speakers.CanStart = false;
        }
        output->MoveToDefaultDevice();

        CHECK(output->IsSilent());
        CHECK(speakers.Playing == nullptr);
        CHECK(WaitUntil([&] { return tone.GetEngineFrames() > 0; }));
    }

    TEST_CASE("A device that stopped by itself is opened again") {
        FakeSpeakers speakers;
        Scope<SoundOutput> output = PlayOn(speakers);

        ma_device_stop(speakers.Playing);
        output->MoveToDefaultDevice();

        CHECK(speakers.Opened == std::vector<int>{ Screen, Screen });
        CHECK(ma_device_is_started(speakers.Playing));
    }

    TEST_CASE("A sound goes on in silence until there is a device") {
        FakeSpeakers speakers;
        speakers.Default = NoSpeakers;
        Scope<SoundOutput> output = PlayOn(speakers);

        REQUIRE(output->GetEngine());
        CHECK(output->IsSilent());

        Tone tone(output->GetEngine());
        CHECK(WaitUntil([&] { return tone.GetEngineFrames() > 0; }));

        speakers.Default = Screen;
        output->MoveToDefaultDevice();
        CHECK_FALSE(output->IsSilent());
    }

    TEST_CASE("Following moves the sound by itself") {
        FakeSpeakers speakers;
        speakers.Default = NoSpeakers;
        Scope<SoundOutput> output = PlayOn(speakers);

        output->FollowDefaultDevice();
        for (int speaker : { Screen, Gamepad }) {
            speakers.Default = speaker;
            CHECK(WaitUntil([&] { return speakers.PlayingOn == speaker; }));
        }
    }
}
