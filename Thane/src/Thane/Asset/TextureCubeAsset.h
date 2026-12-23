#pragma once

#include <Asset/CopiedFileAsset.h>
#include <Core/Ref.h>
#include <Graphics/Texture.h>

namespace Thane {
    class TextureCubeAsset : public CopiedFileAsset {
    public:
        static constexpr const char* TypeName = "TextureCube";
        const char* GetTypeName() const override { return TypeName; }

        const Ref<TextureCube>& GetTexture();

    protected:
        bool CanUse(const std::vector<uint8_t>& file) const override;
        void OnFileChanged() override { m_Texture = nullptr; }

    private:
        Ref<TextureCube> m_Texture;
    };
}
