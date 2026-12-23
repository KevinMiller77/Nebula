#pragma once

#include <Asset/ImportedAsset.h>
#include <Core/Ref.h>
#include <Graphics/Font.h>

namespace Thane {
    // Made from a ttf or otf
    class FontAsset : public ImportedAsset {
    public:
        static constexpr const char* TypeName = "Font";
        const char* GetTypeName() const override { return TypeName; }

        // Draws its letters on the first call. The default font if this one is empty
        const Ref<Font>& GetFont();

    protected:
        bool CanUse(const std::vector<uint8_t>& file) const override { return Font::IsFont(file); }
        void OnFileChanged() override { m_Font = nullptr; }

    private:
        Ref<Font> m_Font;
    };
}
