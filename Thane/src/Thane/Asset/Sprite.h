#pragma once

#include <optional>
#include <vector>

#include <Asset/Asset.h>
#include <Asset/AssetRef.h>
#include <Asset/TextureAsset.h>
#include <Core/Ref.h>
#include <Math/Math.h>
#include <Math/Rect.h>
#include <Physics/CollisionShape2D.h>

namespace Thane {
    class Sprite : public Asset {
    public:
        static constexpr const char* TypeName = "Sprite";
        const char* GetTypeName() const override { return TypeName; }

        static constexpr float DefaultPixelsPerUnit = 32.0f;

        static Ref<Sprite> Create(const Ref<TextureAsset>& texture, const std::optional<Recti>& region = std::nullopt);

        void SetRegion(const std::optional<Recti>& region);
        const std::optional<Recti>& GetRegion() const { return m_Region; }

        void SetPivot(const Vec2f& pivot);
        Vec2f GetPivot() const;

        void SetPixelsPerUnit(float pixels);
        float GetPixelsPerUnit() const { return m_PixelsPerUnit; }

        void AddShape(const CollisionShape2D& shape);
        void ClearShapes();
        const std::vector<CollisionShape2D>& GetShapes() const { return m_Shapes; }

        const Ref<Texture2D>& GetTexture() const;

        Vec2f GetWorldSize() const;
        Vec2f GetCenterFromPivot(bool flipX = false, bool flipY = false) const;
        Vec2f GetPixelFromPivot(const Vec2f& pixel, bool flipX = false, bool flipY = false) const;

        void Serialize(YAML::Node& data) const override;
        bool Deserialize(const YAML::Node& data, uint32_t version) override;

    private:
        Vec2f GetPixelSize() const;

        AssetRef<TextureAsset> m_Texture;
        std::optional<Recti> m_Region;

        std::optional<Vec2f> m_Pivot;
        float m_PixelsPerUnit = DefaultPixelsPerUnit;

        std::vector<CollisionShape2D> m_Shapes;

        mutable Ref<Texture2D> m_RegionTexture;
    };
}
