#pragma once

#include <Asset/ImportedAsset.h>
#include <Core/Ref.h>
#include <Graphics/Texture.h>

namespace Thane {
    // Made from a png, jpg or tga
    class TextureAsset : public ImportedAsset {
    public:
        static constexpr const char* TypeName = "Texture";
        const char* GetTypeName() const override { return TypeName; }

        // Goes to the graphics card on the first call
        const Ref<Texture2D>& GetTexture();

    protected:
        bool CanUse(const std::vector<uint8_t>& file) const override;
        void OnFileChanged() override { m_Texture = nullptr; }

    private:
        Ref<Texture2D> m_Texture;
    };
}
