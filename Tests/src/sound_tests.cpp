#include <doctest/doctest.h>

#include <Asset/AssetFile.h>
#include <Asset/AssetTypes.h>
#include <Audio/AudioCore.h>
#include <Audio/Sound.h>
#include <Utils/FileIO.h>

#include "temp_folder.h"

using namespace Thane;

namespace {
    // 8-bit mono at 8000 Hz, with four samples
    const std::string s_Click = std::string("RIFF\x28\0\0\0WAVEfmt \x10\0\0\0\x01\0\x01\0\x40\x1f\0\0\x40\x1f\0\0\x01\0\x08\0data\x04\0\0\0", 44) + "\x80\xff\x80\x01";
}

TEST_SUITE("Sound") {
    TEST_CASE("An imported sound keeps its file") {
        TempFolder folder;
        AssetTypes::Register<Sound>();
        REQUIRE(SaveFile(folder / "click.wav", s_Click));

        Sound sound;
        REQUIRE(sound.Import(folder / "click.wav"));
        REQUIRE(AssetFile::Save(sound, folder / "Click.thebble"));

        Ref<Sound> loaded = AssetFile::Load<Sound>(folder / "Click.thebble");
        REQUIRE(loaded);
        CHECK(loaded->GetEncoded() == std::vector<uint8_t>(s_Click.begin(), s_Click.end()));
    }

    TEST_CASE("A file that isn't a sound is refused") {
        TempFolder folder;
        REQUIRE(SaveFile(folder / "notes.txt", "not a sound"));
        CHECK_FALSE(Sound().Import(folder / "notes.txt"));
    }

    TEST_CASE("A sound that outlives the engine's sound is silent, and can still be asked to play") {
        TempFolder folder;
        REQUIRE(SaveFile(folder / "click.wav", s_Click));
        Ref<Sound> sound = CreateRef<Sound>();
        REQUIRE(sound->Import(folder / "click.wav"));

        Audio::Init();
        Ref<AudioSource> source = AudioSource::Create(sound, false, true, 0.0f);
        source->Play();
        CHECK(source->IsPlaying());

        Audio::Shutdown();
        CHECK_FALSE(source->IsPlaying());
        source->Play();
        CHECK_FALSE(source->IsPlaying());
    }
}
