#pragma once

#include <Events/InputCodes.h>
#include <Graphics/Font.h>
#include <Math/Math.h>

#include <string>
#include <vector>

namespace Thane {

    enum class TextAlign { Left, Center, Right };

    struct TextParams
    {
        TextAlign Align = TextAlign::Left;

        float Size = 1.0f;
        float MaxWidth = 0.0f;

        Vec4f Color = { 1.0f, 1.0f, 1.0f, 1.0f };
        bool RichText = false;
        float PromptSize = 1.0f;
    };

    struct PlacedGlyph
    {
        const Thane::Glyph* Glyph;

        Vec2f Pen;

        Vec4f Color;
        bool Bold;
    };

    struct PlacedPrompt
    {
        InputCode Input;

        Vec2f Center;
        float Size;

        Vec4f Color;
    };

    struct TextLayout
    {
        std::vector<PlacedGlyph> Glyphs;
        std::vector<PlacedPrompt> Prompts;
    };

    TextLayout LayoutText(const std::string& text, const Font& font, const TextParams& params);

    std::vector<std::string> FindPromptNames(const std::string& richText);

}
