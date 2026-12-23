#include "PhysicsWorld2D.h"

#include <optional>

#include <Physics/CollisionTags.h>

namespace Thane {
    static bool IsSame(const Vec3f& first, const Vec3f& second) {
        return first.X == second.X && first.Y == second.Y && first.Z == second.Z;
    }

    static bool IsSamePlace(const TransformComponent& first, const TransformComponent& second) {
        return IsSame(first.Translation, second.Translation) && IsSame(first.Rotation, second.Rotation) && IsSame(first.Scale, second.Scale);
    }

    std::vector<const PlacedShape2D*> PhysicsWorld2D::GetShapesNear(const AABB2D& area) {
        Refresh();

        return FindNear(area);
    }

    std::vector<const PlacedShape2D*> PhysicsWorld2D::FindNear(const AABB2D& area) const {
        std::vector<const PlacedShape2D*> found;
        for (uint32_t id : m_Grid.FindNear(area)) {
            const PlacedShape2D& shape = m_Shapes.at(id);
            if (shape.Bounds.Overlaps(area))
                found.push_back(&shape);
        }

        return found;
    }

    void PhysicsWorld2D::Refresh() {
        RemoveGoneColliders();

        auto colliders = m_Scene.GetView<ColliderComponent2D>();
        for (auto entity = colliders.rbegin(); entity != colliders.rend(); ++entity)
            RefreshCollider({ *entity, &m_Scene });
    }

    void PhysicsWorld2D::RemoveGoneColliders() {
        for (auto collider = m_Colliders.begin(); collider != m_Colliders.end();) {
            if (Entity(collider->first, &m_Scene).HasComponent<ColliderComponent2D>()) {
                ++collider;
                continue;
            }

            for (uint32_t id : collider->second.Shapes)
                RemoveShape(id);
            collider = m_Colliders.erase(collider);
        }
    }

    void PhysicsWorld2D::RefreshCollider(Entity entity) {
        PlacedCollider& collider = m_Colliders[entity];

        TransformComponent world = entity.GetWorldTransform();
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
            RemoveShape(id);
            shape.Place(world);
            AddShape(shape);
        }
    }

    void PhysicsWorld2D::ReadShapes(Entity entity, PlacedCollider& collider) {
        std::vector<PlacedShape2D> shapes;
        for (const Collider2D& added : entity.GetComponent<ColliderComponent2D>().GetColliders()) {
            if (!added.Enabled)
                continue;

            std::optional<uint32_t> tag = CollisionTags::GetCurrent().FindOrReport(added.Tag, entity.GetComponent<TagComponent>().Tag);
            if (!tag)
                continue;

            PlacedShape2D shape = FindOrCreate(collider.Shapes, added.Name);
            shape.Part = entity;
            shape.Tag = *tag;
            shape.LocalPieces = ConvexShape2D::Split(added.Shape);
            shape.Place(collider.World);
            shapes.push_back(shape);
        }

        for (uint32_t id : collider.Shapes)
            RemoveShape(id);

        collider.Shapes.clear();
        for (const PlacedShape2D& shape : shapes) {
            AddShape(shape);
            collider.Shapes.push_back(shape.ID);
        }
    }

    PlacedShape2D PhysicsWorld2D::FindOrCreate(const std::vector<uint32_t>& shapes, const std::string& name) {
        for (uint32_t id : shapes) {
            if (m_Shapes.at(id).Name == name)
                return m_Shapes.at(id);
        }

        PlacedShape2D shape;
        shape.ID = ++m_LastID;
        shape.Name = name;

        return shape;
    }

    void PhysicsWorld2D::AddShape(const PlacedShape2D& shape) {
        m_Grid.Insert(shape.ID, shape.Bounds);
        m_Shapes[shape.ID] = shape;
    }

    void PhysicsWorld2D::RemoveShape(uint32_t id) {
        m_Grid.Remove(id, m_Shapes.at(id).Bounds);
        m_Shapes.erase(id);
    }
}
