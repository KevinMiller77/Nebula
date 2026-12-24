#include <doctest/doctest.h>

#include <Actions/Actions.h>
#include <Asset/AssetTypes.h>
#include <Graphics/TextLayout.h>

#include "error_log.h"
#include "test_keys.h"

using namespace Thane;

namespace {
    struct Sign {
        Font Letters;
        TextParams Params;

        Sign() {
            AssetTypes::RegisterEngineTypes();
            Params.RichText = true;

            Ref<ActionSet> world = CreateRef<ActionSet>();
            world->Add({ "Interact", { KeyCode::E, GamepadCode::South } });
            world->Add({ "Move", ActionKind::Axis2D, { TestKeys::WASD } });
            world->Add({ "Dance" });

            Actions::Reset();
            Actions::Push(world);
            Actions::Update(0.0f);
        }

        ~Sign() { Actions::Reset(); }

        std::vector<PlacedPrompt> Place(const std::string& text) const { return LayoutText(text, Letters, Params).Prompts; }

        std::string GetWords(const std::string& text) const {
            std::string words;
            for (const PlacedGlyph& glyph : LayoutText(text, Letters, Params).Glyphs)
                words += (char)(' ' + (glyph.Glyph - Letters.GetGlyph(' ')));

            return words;
        }
    };
}

TEST_SUITE("Prompts in text") {
    TEST_CASE("An action or an input in braces becomes its picture") {
        Sign sign;
        std::vector<PlacedPrompt> prompts = sign.Place("Press {Interact} or {Pad.South} to read");
        REQUIRE(prompts.size() == 2);
        CHECK(prompts[0].Input == KeyCode::E);
        CHECK(prompts[1].Input == GamepadCode::South);
    }

    TEST_CASE("An action with four keys shows all of them, side by side") {
        Sign sign;
        std::vector<PlacedPrompt> prompts = sign.Place("{Move}");
        REQUIRE(prompts.size() == 4);
        CHECK(prompts[1].Input == KeyCode::A);
        CHECK(prompts[3].Center.X - prompts[0].Center.X == doctest::Approx(3.0f));
    }

    TEST_CASE("A picture is as high as the line, and stands in its middle") {
        Sign sign;
        sign.Params.Size = 20.0f;
        PlacedPrompt prompt = sign.Place("{Key.E}").at(0);
        CHECK(prompt.Size == Vec2f(20.0f, 20.0f));
        CHECK(prompt.Center == Vec2f(10.0f, 10.0f));

        sign.Params.PromptSize = 1.5f;
        prompt = sign.Place("{Key.E}").at(0);
        CHECK(prompt.Size == Vec2f(30.0f, 30.0f));
        CHECK(prompt.Center == Vec2f(15.0f, 10.0f));
    }

    TEST_CASE("A wide key takes more room, and is as high as the others") {
        Sign sign;
        std::vector<PlacedPrompt> prompts = sign.Place("{Key.Space}{Key.E}");
        REQUIRE(prompts.size() == 2);
        CHECK(prompts[0].Size == Vec2f(2.0f, 1.0f));
        CHECK(prompts[0].Center.X == 1.0f);
        CHECK(prompts[1].Center.X == 2.5f);
    }

    TEST_CASE("A picture wraps like a word, and counts when a line is centered") {
        Sign sign;
        sign.Params.MaxWidth = 2.5f;
        sign.Params.Align = TextAlign::Center;

        std::vector<PlacedPrompt> prompts = sign.Place("{Key.E} {Key.Q} {Key.F}");
        REQUIRE(prompts.size() == 3);
        CHECK(prompts[0].Center.X == doctest::Approx(0.75f));
        CHECK(prompts[1].Center.Y == prompts[0].Center.Y);
        CHECK(prompts[2].Center.X == doctest::Approx(1.25f));
        CHECK(prompts[2].Center.Y < prompts[0].Center.Y);
    }

    TEST_CASE("A picture has the color of the text around it") {
        Sign sign;
        sign.Params.Color = { 1.0f, 1.0f, 1.0f, 0.5f };
        std::vector<PlacedPrompt> prompts = sign.Place("{Key.E}[color=#ff0000]{Key.E}[/color]");
        REQUIRE(prompts.size() == 2);
        CHECK(prompts[0].Color.W == 0.5f);
        CHECK(prompts[1].Color.X == 1.0f);
        CHECK(prompts[1].Color.Y == 0.0f);
    }

    TEST_CASE("Braces stay braces when they are doubled, never closed, or not in rich text") {
        Sign sign;
        ErrorLog log;
        CHECK(sign.GetWords("{{Interact}") == "{Interact}");
        CHECK(sign.GetWords("{Interact") == "{Interact");

        sign.Params.RichText = false;
        CHECK(sign.GetWords("{Interact}") == "{Interact}");

        Actions::Update(0.0f);
        CHECK(log.Errors.empty());
    }

    TEST_CASE("Without a picture there is text, and a wrong name is reported once") {
        Sign sign;
        ErrorLog log;
        CHECK(sign.GetWords("{Key.F13}, {Dance}") == "F13, Dance");
        CHECK(log.Errors.empty());

        for (int frame = 0; frame < 2; frame++) {
            CHECK(sign.GetWords("{Intract} {Kye.E}") == "{Intract} {Kye.E}");
            Actions::Update(0.0f);
        }

        REQUIRE(log.Errors.size() == 2);
        CHECK(log.Errors[0].find("{Interact}") != std::string::npos);
        CHECK(log.Errors[1].find("{Key.E}") != std::string::npos);
    }

    TEST_CASE("The keys of one action stay on one line") {
        Sign sign;
        sign.Params.MaxWidth = 4.5f;
        std::vector<PlacedPrompt> prompts = sign.Place("{Key.E} {Move}");
        REQUIRE(prompts.size() == 5);
        CHECK(prompts[1].Center.Y < prompts[0].Center.Y);
        CHECK(prompts[4].Center.Y == prompts[1].Center.Y);
        CHECK(sign.GetWords("{Move}") == "   ");
    }
}
