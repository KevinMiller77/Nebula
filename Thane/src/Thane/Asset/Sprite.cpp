#include "Sprite.h"

#include <yaml-cpp/yaml.h>

#include <Asset/AssetRefYAML.h>
#include <Math/MathYAML.h>
#include <Utils/Logging.h>

namespace Thane {
    namespace SpriteKeys {
        constexpr char Texture[]       = "Texture";
        constexpr char Region[]        = "Region";
        constexpr char Pivot[]         = "Pivot";
        constexpr char PixelsPerUnit[] = "PixelsPerUnit";
        constexpr char Colliders[]     = "Colliders";
    }

    static bool IsInside(const Recti& region, const Ref<Texture2D>& texture) {
        return region.Left >= 0 && region.Bottom >= 0 && region.Left + region.Width <= (int)texture->GetWidth() && region.Bottom + region.Height <= (int)texture->GetHeight();
    }

    Ref<Sprite> Sprite::Create(const Ref<TextureAsset>& texture, const std::optional<Recti>& region) {
        Ref<Sprite> sprite = CreateRef<Sprite>();
        sprite->m_Texture = texture;
        sprite->m_Region = region;

        return sprite;
    }

    void Sprite::SetRegion(const std::optional<Recti>& region) {
        m_Region = region;
        m_RegionTexture = nullptr;
        MarkDirty();
    }

    void Sprite::SetPivot(const Vec2f& pivot) {
        m_Pivot = pivot;
        MarkDirty();
    }

    Vec2f Sprite::GetPivot() const {
        return m_Pivot ? *m_Pivot : GetPixelSize() * 0.5f;
    }

    void Sprite::SetPixelsPerUnit(float pixels) {
        m_PixelsPerUnit = pixels;
        MarkDirty();
    }

    void Sprite::AddCollider(const Collider2D& collider) {
        Collider2D::AddTo(m_Colliders, collider);
        MarkDirty();
    }

    void Sprite::ClearColliders() {
        m_Colliders.clear();
        MarkDirty();
    }

    const Ref<Texture2D>& Sprite::GetTexture() const {
        if (m_RegionTexture)
            return m_RegionTexture;

        Ref<TextureAsset> asset = m_Texture.Get() ? m_Texture.Get() : CreateRef<TextureAsset>();
        m_RegionTexture = asset->GetTexture();

        if (m_Region && IsInside(*m_Region, m_RegionTexture))
            m_RegionTexture = m_RegionTexture->GetSubTexture(m_Region->Left, m_Region->Bottom, m_Region->Width, m_Region->Height);
        else if (m_Region)
            LOG_ERR("[Sprite] %s shows a region outside its texture\n", GetCodeName().empty() ? GetID().ToString().c_str() : GetCodeName().c_str());

        return m_RegionTexture;
    }

    Vec2f Sprite::GetPixelSize() const {
        if (m_Region)
            return { (float)m_Region->Width, (float)m_Region->Height };

        return { (float)GetTexture()->GetWidth(), (float)GetTexture()->GetHeight() };
    }

    Vec2f Sprite::GetWorldSize() const {
        return GetPixelSize() * (1.0f / m_PixelsPerUnit);
    }

    Vec2f Sprite::GetCenterFromPivot(bool flipX, bool flipY) const {
        return GetPixelFromPivot(GetPixelSize() * 0.5f, flipX, flipY);
    }

    Vec2f Sprite::GetPixelFromPivot(const Vec2f& pixel, bool flipX, bool flipY) const {
        Vec2f offset = (pixel - GetPivot()) * (1.0f / m_PixelsPerUnit);

        return { flipX ? -offset.X : offset.X, flipY ? -offset.Y : offset.Y };
    }

    void Sprite::Serialize(YAML::Node& data) const {
        data[SpriteKeys::Texture] = m_Texture;
        if (m_Region)
            data[SpriteKeys::Region] = *m_Region;
        if (m_Pivot)
            data[SpriteKeys::Pivot] = *m_Pivot;
        data[SpriteKeys::PixelsPerUnit] = m_PixelsPerUnit;

        if (!m_Colliders.empty())
            data[SpriteKeys::Colliders] = m_Colliders;
    }

    bool Sprite::Deserialize(const YAML::Node& data, uint32_t version) {
        m_PixelsPerUnit = data[SpriteKeys::PixelsPerUnit].as<float>();
        if (!(m_PixelsPerUnit > 0.0f))
            return false;

        if (data[SpriteKeys::Region]) {
            m_Region = data[SpriteKeys::Region].as<Recti>();
            if (m_Region->Width <= 0 || m_Region->Height <= 0)
                return false;
        }

        if (data[SpriteKeys::Pivot])
            m_Pivot = data[SpriteKeys::Pivot].as<Vec2f>();

        if (data[SpriteKeys::Colliders])
            m_Colliders = data[SpriteKeys::Colliders].as<std::vector<Collider2D>>();

        m_Texture = data[SpriteKeys::Texture].as<AssetRef<TextureAsset>>();

        return true;
    }
}
