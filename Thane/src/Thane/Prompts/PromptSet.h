#pragma once

#include <map>
#include <optional>
#include <string>

#include <Asset/Asset.h>
#include <Asset/AssetRef.h>
#include <Asset/TextureAsset.h>
#include <Core/Ref.h>
#include <Events/InputCodes.h>
#include <Graphics/Image.h>
#include <Math/Math.h>
#include <Math/Rect.h>

namespace Thane {
    class PromptSet : public Asset {
    public:
        static constexpr const char* TypeName = "PromptSet";
        const char* GetTypeName() const override { return TypeName; }

        static Ref<PromptSet> Create(const Ref<TextureAsset>& texture, int cellSize);

        void SetCell(const InputCode& input, const Vec2i& columnAndRow);
        const std::map<InputCode, Vec2i>& GetCells() const { return m_Cells; }

        std::optional<Recti> GetRegion(const InputCode& input) const;
        Ref<Texture2D> GetPicture(const InputCode& input) const;

        void Serialize(YAML::Node& data) const override;
        bool Deserialize(const YAML::Node& data, uint32_t version) override;

    private:
        Image LoadSheet() const;
        const Image& GetSheet() const;

        std::string m_EngineSource;
        AssetRef<TextureAsset> m_Texture;

        int m_CellSize = 0;
        std::map<InputCode, Vec2i> m_Cells;

        mutable std::optional<Image> m_Sheet;
        mutable Ref<Texture2D> m_SheetTexture;
        mutable std::map<InputCode, Ref<Texture2D>> m_Pictures;
    };
}
