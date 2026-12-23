#pragma once

#include <Graphics/Font.h>
#include <Math/Math.h>

#include <string>
#include <vector>

namespace Nebula {

    enum class TextAlign { Left, Center, Right };

    struct TextParams
    {
        TextAlign Align = TextAlign::Left;

        float Size = 1.0f;
        float MaxWidth = 0.0f;

        Vec4f Color = { 1.0f, 1.0f, 1.0f, 1.0f };
        bool RichText = false;
    };

    struct PlacedGlyph
    {
        const Nebula::Glyph* Glyph;

        Vec2f Pen;

        Vec4f Color;
        bool Bold;
    };

    std::vector<PlacedGlyph> LayoutText(const std::string& text, const Font& font, const TextParams& params);

}
