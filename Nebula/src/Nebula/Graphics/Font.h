#pragma once

#include <Core/Ref.h>
#include <Graphics/Texture.h>
#include <Math/Math.h>

#include <array>
#include <string>
#include <unordered_map>

namespace Nebula {

    // Sizes are in ems: at size 1, ascent to descent spans one unit
    struct Glyph
    {
        Ref<Texture2D> Texture;
        Vec2f Size = { 0.0f, 0.0f };
        // From the pen on the baseline to the quad's bottom-left corner
        Vec2f Offset = { 0.0f, 0.0f };
        float Advance = 0.0f;
    };

    class Font
    {
    public:
        static Ref<Font> Create(const std::string& path);
        static Ref<Font> GetDefault();

        const Glyph* GetGlyph(char c) const;
        float GetKerning(char left, char right) const;

        float GetLineHeight() const { return m_LineHeight; }
        float GetAscent() const { return m_Ascent; }

    private:
        static constexpr char FirstChar = 32;
        static constexpr char LastChar = 126;

        Ref<Texture2D> m_Atlas;
        std::array<Glyph, LastChar - FirstChar + 1> m_Glyphs;
        std::unordered_map<uint16_t, float> m_Kerning;
        float m_LineHeight = 1.0f;
        float m_Ascent = 1.0f;
    };

}
