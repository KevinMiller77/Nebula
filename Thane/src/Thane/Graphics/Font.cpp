#include "Font.h"

#include <Core/EngineAssets.h>
#include <Utils/FileIO.h>
#include <Utils/Logging.h>

#define STB_RECT_PACK_IMPLEMENTATION
#include <stb_rect_pack.h>
#define STB_TRUETYPE_IMPLEMENTATION
#include <stb_truetype.h>

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <vector>

namespace Thane {
    static constexpr char s_DefaultFontPath[] = "fonts/Roboto-Medium.ttf";

    static constexpr float BakeHeight = 64.0f;
    static constexpr int Padding = 8;
    static constexpr float OnEdge = 128.0f;

    static constexpr uint32_t AtlasSize = 1024;

    static uint16_t KerningKey(char left, char right)
    {
        return (uint16_t)(((uint8_t)left << 8) | (uint8_t)right);
    }

    struct Line { Vec2f Start; Vec2f End; };

    // In pixels, with y going down
    struct GlyphBitmap
    {
        int X = 0, Y = 0;
        int Width = 0, Height = 0;
        std::vector<uint8_t> Pixels;
    };

    static std::vector<Line> GetOutline(const stbtt_fontinfo& info, char c, float scale)
    {
        constexpr int CurveSteps = 8;

        stbtt_vertex* vertices = nullptr;
        int count = stbtt_GetCodepointShape(&info, c, &vertices);

        std::vector<Line> lines;
        Vec2f pen;

        for (int i = 0; i < count; i++) {
            const stbtt_vertex& vertex = vertices[i];
            Vec2f start = pen;
            Vec2f end(vertex.x * scale, -vertex.y * scale);
            Vec2f control1(vertex.cx * scale, -vertex.cy * scale);
            Vec2f control2(vertex.cx1 * scale, -vertex.cy1 * scale);
            pen = end;

            if (vertex.type == STBTT_vmove)
                continue;

            if (vertex.type == STBTT_vline) {
                lines.push_back({ start, end });
                continue;
            }

            // The same curve with two control points
            if (vertex.type == STBTT_vcurve) {
                control2 = end + (control1 - end) * (2.0f / 3.0f);
                control1 = start + (control1 - start) * (2.0f / 3.0f);
            }

            Vec2f from = start;
            for (int step = 1; step <= CurveSteps; step++) {
                float t = (float)step / CurveSteps;
                float s = 1.0f - t;
                Vec2f to = start * (s * s * s) + control1 * (3.0f * s * s * t) + control2 * (3.0f * s * t * t) + end * (t * t * t);
                lines.push_back({ from, to });
                from = to;
            }
        }

        stbtt_FreeShape(&info, vertices);

        return lines;
    }

    // Positive inside the outline
    static float SignedDistance(const std::vector<Line>& outline, const Vec2f& point)
    {
        float nearest = FLT_MAX;
        int winding = 0;

        for (const Line& line : outline) {
            float dx = line.End.X - line.Start.X, dy = line.End.Y - line.Start.Y;
            float px = point.X - line.Start.X, py = point.Y - line.Start.Y;

            float length = dx * dx + dy * dy;
            float t = length > 0.0f ? std::clamp((px * dx + py * dy) / length, 0.0f, 1.0f) : 0.0f;
            float x = px - dx * t, y = py - dy * t;
            nearest = std::min(nearest, x * x + y * y);

            bool crosses = (line.Start.Y <= point.Y) != (line.End.Y <= point.Y);
            if (crosses && py / dy * dx < px)
                winding += dy > 0.0f ? 1 : -1;
        }

        return winding != 0 ? std::sqrt(nearest) : -std::sqrt(nearest);
    }

    // stb_truetype has this too, but it leaves out the curves of otf fonts
    static GlyphBitmap DrawDistanceField(const stbtt_fontinfo& info, char c, float scale)
    {
        std::vector<Line> outline = GetOutline(info, c, scale);
        if (outline.empty())
            return {};

        int left, top, right, bottom;
        stbtt_GetCodepointBitmapBox(&info, c, scale, scale, &left, &top, &right, &bottom);

        GlyphBitmap bitmap;
        bitmap.X = left - Padding;
        bitmap.Y = top - Padding;
        bitmap.Width = right - left + Padding * 2;
        bitmap.Height = bottom - top + Padding * 2;
        bitmap.Pixels.reserve(bitmap.Width * bitmap.Height);

        for (int y = 0; y < bitmap.Height; y++) {
            for (int x = 0; x < bitmap.Width; x++) {
                float distance = SignedDistance(outline, { bitmap.X + x + 0.5f, bitmap.Y + y + 0.5f });
                bitmap.Pixels.push_back((uint8_t)std::clamp(OnEdge + distance * OnEdge / Padding, 0.0f, 255.0f));
            }
        }

        return bitmap;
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

        std::vector<GlyphBitmap> bitmaps;
        std::vector<stbrp_rect> rects;

        for (char c = FirstChar; c <= LastChar; c++) {
            Glyph& glyph = font->m_Glyphs[c - FirstChar];

            int advance, leftBearing;
            stbtt_GetCodepointHMetrics(&info, c, &advance, &leftBearing);
            glyph.Advance = advance * scale / BakeHeight;

            GlyphBitmap bitmap = DrawDistanceField(info, c, scale);
            glyph.Size = { bitmap.Width / BakeHeight, bitmap.Height / BakeHeight };
            glyph.Offset = { bitmap.X / BakeHeight, -(bitmap.Y + bitmap.Height) / BakeHeight };

            stbrp_rect rect = {};
            rect.id = c - FirstChar;
            rect.w = bitmap.Pixels.empty() ? 0 : bitmap.Width + 1;
            rect.h = bitmap.Pixels.empty() ? 0 : bitmap.Height + 1;
            rects.push_back(rect);

            bitmaps.push_back(std::move(bitmap));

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
            const GlyphBitmap& bitmap = bitmaps[rect.id];
            if (bitmap.Pixels.empty() || !rect.was_packed)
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
