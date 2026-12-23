#include "ColliderComponent2D.h"

#include <algorithm>

#include <Utils/Logging.h>

namespace Thane {
    static bool ReportUnusable(const std::string& name, const CollisionShape2D& shape) {
        if (!shape.IsValid())
            LOG_ERR("[Physics] The shape of %s has too few points or no size, so it isn't used\n", name.c_str());

        return !shape.IsValid();
    }

    std::string ColliderComponent2D::Add(const Collider2D& collider) {
        if (ReportUnusable(collider.Name, collider.Shape))
            return {};

        MarkChanged();
        return Collider2D::AddTo(m_Colliders, collider);
    }

    void ColliderComponent2D::SetShape(const std::string& name, const CollisionShape2D& shape) {
        Collider2D* found = FindOrReport(name);
        if (!found || ReportUnusable(name, shape))
            return;

        found->Shape = shape;
        MarkChanged();
    }

    void ColliderComponent2D::SetTag(const std::string& name, const std::string& tag) {
        Collider2D* found = FindOrReport(name);
        if (!found || found->Tag == tag)
            return;

        found->Tag = tag;
        MarkChanged();
    }

    void ColliderComponent2D::SetEnabled(const std::string& name, bool enabled) {
        Collider2D* found = FindOrReport(name);
        if (!found || found->Enabled == enabled)
            return;

        found->Enabled = enabled;
        MarkChanged();
    }

    void ColliderComponent2D::Remove(const std::string& name) {
        Collider2D* found = FindOrReport(name);
        if (!found)
            return;

        m_Colliders.erase(m_Colliders.begin() + (found - m_Colliders.data()));
        MarkChanged();
    }

    const Collider2D* ColliderComponent2D::Find(const std::string& name) const {
        auto found = std::find_if(m_Colliders.begin(), m_Colliders.end(), [&](const Collider2D& collider) { return collider.Name == name; });

        return found == m_Colliders.end() ? nullptr : &*found;
    }

    Collider2D* ColliderComponent2D::FindOrReport(const std::string& name) {
        const Collider2D* found = Find(name);
        if (!found)
            LOG_ERR("[Physics] There is no collider named %s\n", name.c_str());

        return const_cast<Collider2D*>(found);
    }

    void ColliderComponent2D::MarkChanged() {
        static uint32_t s_LastVersion = 0;
        m_Version = ++s_LastVersion;
    }
}
