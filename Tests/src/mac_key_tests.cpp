#include <doctest/doctest.h>

#include <Core/PlatformInfo.h>

#ifdef THN_PLATFORM_MACOS
#include <Carbon/Carbon.h>

#include <Platform/OS/MacOS/MacInput.h>

using namespace Thane;

TEST_SUITE("MacKeys") {
    TEST_CASE("The number pad sends its own keys") {
        CHECK(MacInput::KeyCodeMapMacToThane.at(kVK_ANSI_KeypadDecimal) == KeyCode::KPDecimal);
        CHECK(MacInput::KeyCodeMapMacToThane.at(kVK_ANSI_KeypadDivide) == KeyCode::KPDivide);
        CHECK(MacInput::KeyCodeMapMacToThane.at(kVK_ANSI_KeypadMultiply) == KeyCode::KPMultiply);
        CHECK(MacInput::KeyCodeMapMacToThane.at(kVK_ANSI_KeypadClear) == KeyCode::NumLock);
    }

    TEST_CASE("Asking for a key looks at the one that sends it") {
        for (const auto& [key, macKey] : MacInput::KeyCodeMapThaneToMac)
            CHECK(MacInput::KeyCodeMapMacToThane.at(macKey) == key);
    }
}
#endif
