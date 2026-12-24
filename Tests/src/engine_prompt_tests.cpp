#include <algorithm>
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

    TEST_CASE("Every gamepad input has a picture of its own on each gamepad") {
        ErrorLog log;

        for (const std::string kind : { "Xbox", "PlayStation", "Switch" }) {
            Ref<PromptSet> set = LoadEngineSet(kind);

            std::vector<Recti> seen;
            for (const auto& [input, name] : InputCode::GetGamepadNames()) {
                CAPTURE(kind + name);

                std::optional<Recti> region = set->GetRegion(input);
                REQUIRE(region);
                CHECK(std::find(seen.begin(), seen.end(), *region) == seen.end());
                seen.push_back(*region);
            }
        }

        CHECK(log.Errors.empty());
    }
}
