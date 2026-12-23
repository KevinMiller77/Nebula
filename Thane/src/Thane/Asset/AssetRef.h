#pragma once

#include <Asset/AssetManager.h>
#include <Core/Ref.h>
#include <Utils/GUID.h>

namespace Thane {
    template<typename T>
    class AssetRef {
    public:
        AssetRef() = default;
        AssetRef(const Ref<T>& asset) : m_ID(asset ? asset->GetID() : GUID()), m_Asset(asset) {}
        explicit AssetRef(const GUID& id) : m_ID(id), m_Asset(AssetManager::Load<T>(id)) {}

        const GUID& GetID() const { return m_ID; }
        const Ref<T>& Get() const { return m_Asset; }

    private:
        GUID m_ID;
        Ref<T> m_Asset;
    };
}
