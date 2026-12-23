#include "PlacedShapes2D.h"

#include <optional>

#include <Physics/CollisionTags.h>

namespace Thane {
    static bool IsSame(const Vec3f& first, const Vec3f& second) {
        return first.X == second.X && first.Y == second.Y && first.Z == second.Z;
    }

    static bool IsSamePlace(const TransformComponent& first, const TransformComponent& second) {
        return IsSame(first.Translation, second.Translation) && IsSame(first.Rotation, second.Rotation) && IsSame(first.Scale, second.Scale);
    }

    bool PlacedShapes2D::IsMoving(Entity owner) {
        return owner.HasComponent<MoverComponent2D>() && owner.HasComponent<RootEntityComponent>();
    }

    Entity PlacedShapes2D::FindOwner(Entity part) {
        for (Entity entity = part; entity; entity = entity.GetParent()) {
            if (IsMoving(entity))
                return entity;
        }

        return part;
    }

    void PlacedShapes2D::Refresh() {
        RemoveGoneColliders();

        auto colliders = m_Scene.GetView<ColliderComponent2D>();
        for (auto entity = colliders.rbegin(); entity != colliders.rend(); ++entity)
            RefreshCollider({ *entity, &m_Scene });
    }

    void PlacedShapes2D::FinishStep() {
        for (auto& [entity, collider] : m_Colliders)
            collider.HasTeleported = false;
        m_LastSteppedID = m_LastID;
    }

    void PlacedShapes2D::Clear() {
        m_Colliders.clear();
        m_Shapes.clear();
        m_Grid = {};
    }

    std::vector<const PlacedShape2D*> PlacedShapes2D::FindNear(const AABB2D& area) const {
        std::vector<const PlacedShape2D*> found;
        for (uint32_t id : m_Grid.FindNear(area)) {
            const PlacedShape2D& shape = m_Shapes.at(id);
            if (shape.Bounds.Overlaps(area))
                found.push_back(&shape);
        }

        return found;
    }

    std::vector<uint32_t> PlacedShapes2D::GetMoving() const {
        std::vector<uint32_t> moving;
        for (const auto& [entity, collider] : m_Colliders) {
            if (IsMoving(collider.Owner))
                moving.insert(moving.end(), collider.Shapes.begin(), collider.Shapes.end());
        }

        return moving;
    }

    std::vector<uint32_t> PlacedShapes2D::GetArrived() const {
        std::vector<uint32_t> arrived;
        for (const auto& [entity, collider] : m_Colliders) {
            for (uint32_t id : collider.Shapes) {
                if (collider.HasTeleported || id > m_LastSteppedID)
                    arrived.push_back(id);
            }
        }

        return arrived;
    }

    void PlacedShapes2D::RemoveGoneColliders() {
        for (auto collider = m_Colliders.begin(); collider != m_Colliders.end();) {
            if (Entity(collider->first, &m_Scene).HasComponent<ColliderComponent2D>()) {
                ++collider;
                continue;
            }

            RemoveShapes(collider->second);
            collider = m_Colliders.erase(collider);
        }
    }

    void PlacedShapes2D::RefreshCollider(Entity entity) {
        PlacedCollider& collider = m_Colliders[entity];
        TransformComponent world = entity.GetWorldTransform();

        Entity owner = FindOwner(entity);
        if (collider.Owner != owner) {
            RemoveShapes(collider);
            collider = { owner };
        }

        Vec3f position = owner == entity ? world.Translation : owner.GetComponent<TransformComponent>().Translation;
        collider.HasTeleported = collider.HasTeleported || collider.OwnerPosition != Vec2f(position.X, position.Y);
        collider.OwnerPosition = { position.X, position.Y };

        uint32_t version = entity.GetComponent<ColliderComponent2D>().GetVersion();
        if (collider.Version == version && IsSamePlace(collider.World, world))
            return;

        collider.World = world;
        if (collider.Version != version) {
            collider.Version = version;
            ReadShapes(entity, collider);
            return;
        }

        for (uint32_t id : collider.Shapes) {
            PlacedShape2D shape = m_Shapes.at(id);
            Remove(id);
            shape.Place(world);
            Add(shape);
        }
    }

    void PlacedShapes2D::ReadShapes(Entity entity, PlacedCollider& collider) {
        std::vector<PlacedShape2D> shapes;
        for (const Collider2D& added : entity.GetComponent<ColliderComponent2D>().GetColliders()) {
            if (!added.Enabled)
                continue;

            std::optional<uint32_t> tag = CollisionTags::GetCurrent().FindOrReport(added.Tag, entity.GetComponent<TagComponent>().Tag);
            if (!tag)
                continue;

            PlacedShape2D shape = FindOrCreate(collider.Shapes, added.Name, *tag);
            shape.Owner = collider.Owner;
            shape.Part = entity;
            shape.LocalPieces = ConvexShape2D::Split(added.Shape);
            shape.Place(collider.World);
            shapes.push_back(shape);
        }

        RemoveShapes(collider);
        for (const PlacedShape2D& shape : shapes) {
            Add(shape);
            collider.Shapes.push_back(shape.ID);
        }
    }

    PlacedShape2D PlacedShapes2D::FindOrCreate(const std::vector<uint32_t>& shapes, const std::string& name, uint32_t tag) {
        for (uint32_t id : shapes) {
            if (m_Shapes.at(id).Name == name && m_Shapes.at(id).Tag == tag)
                return m_Shapes.at(id);
        }

        PlacedShape2D shape;
        shape.ID = ++m_LastID;
        shape.Name = name;
        shape.Tag = tag;

        return shape;
    }

    void PlacedShapes2D::RemoveShapes(PlacedCollider& collider) {
        for (uint32_t id : collider.Shapes)
            Remove(id);

        collider.Shapes.clear();
    }

    void PlacedShapes2D::Add(const PlacedShape2D& shape) {
        m_Grid.Insert(shape.ID, shape.Bounds);
        m_Shapes[shape.ID] = shape;
    }

    void PlacedShapes2D::Remove(uint32_t id) {
        m_Grid.Remove(id, m_Shapes.at(id).Bounds);
        m_Shapes.erase(id);
    }
}
