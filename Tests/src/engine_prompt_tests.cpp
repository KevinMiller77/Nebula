#include <algorithm>
#include <set>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include <Asset/AssetFile.h>
#include <Asset/AssetTypes.h>
#include <Core/EngineAssets.h>
#include <Prompts/PromptSet.h>

#include "error_log.h"

using namespace Thane;

namespace {
    Ref<PromptSet> LoadEngineSet(const std::string& name) {
        AssetTypes::RegisterEngineTypes();

        Ref<PromptSet> set = AssetFile::Load<PromptSet>(EngineAssets::Path("prompts/" + name + ".thebble"));
        REQUIRE(set);
        return set;
    }

    bool IsWithoutPicture(KeyCode key) {
        bool isRareFunctionKey = key >= KeyCode::F13 && key <= KeyCode::F25;
        bool isNumberPad = key >= KeyCode::KP0 && key <= KeyCode::KPSubtract;
        bool isSuper = key == KeyCode::LeftSuper || key == KeyCode::RightSuper;
        return isRareFunctionKey || isNumberPad || isSuper || key == KeyCode::World1 || key == KeyCode::World2;
    }
}

TEST_SUITE("Engine prompts") {
    TEST_CASE("Every key and mouse input has a picture, but for the rare ones") {
        ErrorLog log;
        Ref<PromptSet> set = LoadEngineSet("Keyboard");

        for (const auto& [key, name] : InputCode::GetKeyNames()) {
            CAPTURE(name);
            CHECK(set->GetRegion(key).has_value() != IsWithoutPicture(key));
        }

        for (const auto& [button, name] : InputCode::GetMouseNames()) {
            CAPTURE(name);
            CHECK(set->GetRegion(button));
        }

        CHECK(log.Errors.empty());
    }

    TEST_CASE("Wide keys are twice as wide as the others, and as high") {
        Ref<PromptSet> set = LoadEngineSet("Keyboard");
        Recti letter = *set->GetRegion(KeyCode::E);
        CHECK(letter.Width == letter.Height);

        for (KeyCode key : { KeyCode::Space, KeyCode::Tab, KeyCode::LeftShift, KeyCode::RightShift, KeyCode::LeftControl, KeyCode::RightControl, KeyCode::Alt, KeyCode::CapsLock, KeyCode::Backspace }) {
            CAPTURE(InputCode(key).GetName());
            Recti wide = *set->GetRegion(key);
            CHECK(wide.Width == letter.Width * 2);
            CHECK(wide.Height == letter.Height);
        }
    }

    TEST_CASE("No two pictures of the keyboard overlap, but both Shifts and both Ctrls share one") {
        Ref<PromptSet> set = LoadEngineSet("Keyboard");
        CHECK(set->GetRegion(KeyCode::LeftShift) == set->GetRegion(KeyCode::RightShift));
        CHECK(set->GetRegion(KeyCode::LeftControl) == set->GetRegion(KeyCode::RightControl));

        std::set<std::pair<int, int>> taken;
        for (const auto& [input, cell] : set->GetCells()) {
            if (input == KeyCode::RightShift || input == KeyCode::RightControl)
                continue;

            CAPTURE(input.GetName());
            for (int column = cell.Column; column < cell.Column + cell.ColumnCount; column++)
                CHECK(taken.insert({ column, cell.Row }).second);
        }
    }

    TEST_CASE("Every input a gamepad has gets a picture of its own") {
        ErrorLog log;

        for (const std::string kind : { "Xbox", "PlayStation", "Switch" }) {
            Ref<PromptSet> set = LoadEngineSet(kind);

            std::vector<Recti> seen;
            for (const auto& [input, name] : InputCode::GetGamepadNames()) {
                CAPTURE(kind + name);

                std::optional<Recti> region = set->GetRegion(input);
                bool isMissing = input == GamepadCode::TouchpadPress && kind != "PlayStation";
                REQUIRE(region.has_value() != isMissing);
                if (isMissing)
                    continue;

                CHECK(std::find(seen.begin(), seen.end(), *region) == seen.end());
                seen.push_back(*region);
            }
        }

        CHECK(log.Errors.empty());
    }
}
