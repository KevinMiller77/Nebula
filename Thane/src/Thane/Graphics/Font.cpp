#include "Font.h"

#include <Core/EngineAssets.h>
#include <Utils/FileIO.h>
#include <Utils/Logging.h>

#define STB_RECT_PACK_IMPLEMENTATION
#include <stb_rect_pack.h>
#define STB_TRUETYPE_IMPLEMENTATION
#include <stb_truetype.h>

#include <algorithm>
#include <vector>

namespace Thane {
    static constexpr char s_DefaultFontPath[] = "fonts/Roboto-Medium.ttf";

    static constexpr float BakeHeight = 64.0f;
    static constexpr int Padding = 8;
    static constexpr unsigned char OnEdge = 128;

    static constexpr uint32_t AtlasSize = 1024;

    static uint16_t KerningKey(char left, char right)
    {
        return (uint16_t)(((uint8_t)left << 8) | (uint8_t)right);
    }

    static bool ReadInfo(const std::vector<uint8_t>& file, stbtt_fontinfo& info)
    {
        constexpr size_t HeaderSize = 12;
        if (file.size() < HeaderSize)
            return false;

        int offset = stbtt_GetFontOffsetForIndex(file.data(), 0);
        return offset >= 0 && stbtt_InitFont(&info, file.data(), offset);
    }

    bool Font::IsFont(const std::vector<uint8_t>& file)
    {
        stbtt_fontinfo info;
        return ReadInfo(file, info);
    }

    Ref<Font> Font::Create(const std::string& path)
    {
        std::vector<uint8_t> file;
        if (!LoadFile(std::filesystem::u8path(path), file))
            return nullptr;

        Ref<Font> font = Create(file);
        if (!font)
            LOG_ERR("[Font] Couldn't load %s\n", path.c_str());

        return font;
    }

    Ref<Font> Font::Create(const std::vector<uint8_t>& file)
    {
        stbtt_fontinfo info;
        if (!ReadInfo(file, info)) {
            LOG_ERR("[Font] Not a ttf or otf font\n");
            return nullptr;
        }

        Ref<Font> font = CreateRef<Font>();
        float scale = stbtt_ScaleForPixelHeight(&info, BakeHeight);

        int ascent, descent, lineGap;
        stbtt_GetFontVMetrics(&info, &ascent, &descent, &lineGap);
        font->m_Ascent = ascent * scale / BakeHeight;
        font->m_LineHeight = (ascent - descent + lineGap) * scale / BakeHeight;

        struct Bitmap { unsigned char* Pixels; int Width; int Height; };
        std::vector<Bitmap> bitmaps;
        std::vector<stbrp_rect> rects;

        for (char c = FirstChar; c <= LastChar; c++) {
            Glyph& glyph = font->m_Glyphs[c - FirstChar];

            int advance, leftBearing;
            stbtt_GetCodepointHMetrics(&info, c, &advance, &leftBearing);
            glyph.Advance = advance * scale / BakeHeight;

            int width = 0, height = 0, xOffset = 0, yOffset = 0;
            unsigned char* pixels = stbtt_GetCodepointSDF(&info, scale, c, Padding, OnEdge, (float)OnEdge / Padding, &width, &height, &xOffset, &yOffset);
            glyph.Size = { width / BakeHeight, height / BakeHeight };
            glyph.Offset = { xOffset / BakeHeight, -(yOffset + height) / BakeHeight };

            bitmaps.push_back({ pixels, width, height });

            stbrp_rect rect = {};
            rect.id = c - FirstChar;
            rect.w = pixels ? width + 1 : 0;
            rect.h = pixels ? height + 1 : 0;
            rects.push_back(rect);

            for (char next = FirstChar; next <= LastChar; next++) {
                int kern = stbtt_GetCodepointKernAdvance(&info, c, next);
                if (kern != 0)
                    font->m_Kerning[KerningKey(c, next)] = kern * scale / BakeHeight;
            }
        }

        std::vector<stbrp_node> nodes(AtlasSize);
        stbrp_context packer;
        stbrp_init_target(&packer, AtlasSize, AtlasSize, nodes.data(), (int)nodes.size());
        if (!stbrp_pack_rects(&packer, rects.data(), (int)rects.size())) {
            LOG_ERR("[Font] The letters don't fit a %u px atlas\n", AtlasSize);
        }

        // Rows run bottom-up like loaded images
        std::vector<uint8_t> atlas(AtlasSize * AtlasSize * 4, 0);
        for (size_t i = 0; i < atlas.size(); i += 4)
            atlas[i] = atlas[i + 1] = atlas[i + 2] = 255;

        font->m_Atlas = Texture2D::Create(AtlasSize, AtlasSize);

        for (const stbrp_rect& rect : rects) {
            const Bitmap& bitmap = bitmaps[rect.id];
            if (!bitmap.Pixels || !rect.was_packed)
                continue;

            for (int y = 0; y < bitmap.Height; y++) {
                uint32_t row = AtlasSize - 1 - (rect.y + y);
                for (int x = 0; x < bitmap.Width; x++)
                    atlas[(row * AtlasSize + rect.x + x) * 4 + 3] = bitmap.Pixels[y * bitmap.Width + x];
            }

            int bottom = AtlasSize - rect.y - bitmap.Height;
            font->m_Glyphs[rect.id].Texture = font->m_Atlas->GetSubTexture(rect.x, bottom, bitmap.Width, bitmap.Height);
        }

        font->m_Atlas->SetData(atlas.data(), (uint32_t)atlas.size());

        for (const Bitmap& bitmap : bitmaps)
            stbtt_FreeSDF(bitmap.Pixels, nullptr);

        return font;
    }

    Ref<Font> Font::GetDefault()
    {
        static Ref<Font> s_Default = Create(EngineAssets::Path(s_DefaultFontPath));
        return s_Default;
    }

    const Glyph* Font::GetGlyph(char c) const
    {
        if (c < FirstChar || c > LastChar)
            return nullptr;

        return &m_Glyphs[c - FirstChar];
    }

    float Font::GetKerning(char left, char right) const
    {
        auto it = m_Kerning.find(KerningKey(left, right));
        return it != m_Kerning.end() ? it->second : 0.0f;
    }

}
