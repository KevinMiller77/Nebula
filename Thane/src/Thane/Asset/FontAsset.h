#pragma once

#include <Asset/CopiedFileAsset.h>
#include <Core/Ref.h>
#include <Graphics/Font.h>

namespace Thane {
    class FontAsset : public CopiedFileAsset {
    public:
        static constexpr const char* TypeName = "Font";
        const char* GetTypeName() const override { return TypeName; }

        const Ref<Font>& GetFont();

    protected:
        bool CanUse(const std::vector<uint8_t>& file) const override { return Font::IsFont(file); }
        void OnFileChanged() override { m_Font = nullptr; }

    private:
        Ref<Font> m_Font;
    };
}
