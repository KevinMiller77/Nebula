#include "TextLayout.h"

#include <cstdint>

namespace Nebula {

    struct TextChar
    {
        char C;
        Vec4f Color;
    };

    struct TextLine
    {
        size_t Begin;
        size_t End;
        float Width;
    };

    static float Advance(const Font& font, char previous, char c, float size)
    {
        const Glyph* glyph = font.GetGlyph(c);
        if (!glyph)
            return 0.0f;

        float kerning = previous ? font.GetKerning(previous, c) : 0.0f;
        return (kerning + glyph->Advance) * size;
    }

    static std::vector<TextLine> BreakLines(const std::vector<TextChar>& chars, const Font& font, const TextParams& params)
    {
        std::vector<TextLine> lines;

        size_t begin = 0;
        size_t lastSpace = SIZE_MAX;
        float widthAtSpace = 0.0f;
        float x = 0.0f;
        char previous = 0;

        for (size_t i = 0; i < chars.size(); i++) {
            char c = chars[i].C;
            if (c == '\n') {
                lines.push_back({ begin, i, x });
                begin = i + 1;
                lastSpace = SIZE_MAX;
                x = 0.0f;
                previous = 0;
                continue;
            }

            float advance = Advance(font, previous, c, params.Size);

            if (params.MaxWidth > 0.0f && x + advance > params.MaxWidth && lastSpace != SIZE_MAX && c != ' ') {
                lines.push_back({ begin, lastSpace, widthAtSpace });
                begin = lastSpace + 1;
                i = lastSpace;
                lastSpace = SIZE_MAX;
                x = 0.0f;
                previous = 0;
                continue;
            }

            if (c == ' ') {
                lastSpace = i;
                widthAtSpace = x;
            }

            x += advance;
            previous = c;
        }

        lines.push_back({ begin, chars.size(), x });
        return lines;
    }

    std::vector<PlacedGlyph> LayoutText(const std::string& text, const Font& font, const TextParams& params)
    {
        std::vector<TextChar> chars;
        chars.reserve(text.size());
        for (char c : text)
            chars.push_back({ c, params.Color });

        std::vector<PlacedGlyph> placed;
        std::vector<TextLine> lines = BreakLines(chars, font, params);

        for (size_t line = 0; line < lines.size(); line++) {
            const TextLine& current = lines[line];

            float x = 0.0f;
            switch (params.Align) {
                case TextAlign::Left:   x = 0.0f; break;
                case TextAlign::Center: x = (params.MaxWidth > 0.0f ? params.MaxWidth * 0.5f : 0.0f) - current.Width * 0.5f; break;
                case TextAlign::Right:  x = (params.MaxWidth > 0.0f ? params.MaxWidth : 0.0f) - current.Width; break;
            }

            float y = -(float)line * font.GetLineHeight() * params.Size;
            char previous = 0;

            for (size_t i = current.Begin; i < current.End; i++) {
                const Glyph* glyph = font.GetGlyph(chars[i].C);
                if (!glyph)
                    continue;

                if (previous)
                    x += font.GetKerning(previous, chars[i].C) * params.Size;

                if (glyph->Texture)
                    placed.push_back({ glyph, { x, y }, chars[i].Color });

                x += glyph->Advance * params.Size;
                previous = chars[i].C;
            }
        }

        return placed;
    }

}
