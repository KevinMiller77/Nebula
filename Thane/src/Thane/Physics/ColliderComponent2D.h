#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <Physics/Collider2D.h>

namespace Thane {
    // In world units from the entity's position
    class ColliderComponent2D {
    public:
        // Gives back the name it got, which has a number if the wanted one was taken
        std::string Add(const Collider2D& collider);

        void SetShape(const std::string& name, const CollisionShape2D& shape);
        void SetTag(const std::string& name, const std::string& tag);
        void SetEnabled(const std::string& name, bool enabled);

        void Remove(const std::string& name);

        const Collider2D* Find(const std::string& name) const;
        const std::vector<Collider2D>& GetColliders() const { return m_Colliders; }

        uint32_t GetVersion() const { return m_Version; }

    private:
        Collider2D* FindOrReport(const std::string& name);
        void MarkChanged();

        std::vector<Collider2D> m_Colliders;
        uint32_t m_Version = 0;
    };
}
