#include "PhysicsWorld2D.h"

#include <algorithm>
#include <optional>

#include <Utils/Logging.h>

namespace Thane {
    static constexpr float s_TouchGap = 0.01f;
    static constexpr float s_LetGoGap = 0.02f;

    static bool IsMoving(Entity owner) {
        return owner.HasComponent<MoverComponent2D>() && owner.HasComponent<RootEntityComponent>();
    }

    static Vec2f GetVelocity(Entity owner) {
        return IsMoving(owner) ? owner.GetComponent<MoverComponent2D>().Velocity : Vec2f();
    }

    static Entity FindOwner(Entity part) {
        for (Entity entity = part; entity; entity = entity.GetParent()) {
            if (IsMoving(entity))
                return entity;
        }

        return part;
    }

    static Separation2D GetSeparation(const PlacedShape2D& first, const PlacedShape2D& second) {
        Separation2D closest = first.Pieces.front().GetSeparation(second.Pieces.front());
        for (const ConvexShape2D& own : first.Pieces) {
            for (const ConvexShape2D& other : second.Pieces) {
                Separation2D separation = own.GetSeparation(other);
                if (separation.Gap < closest.Gap)
                    closest = separation;
            }
        }

        return closest;
    }

    static Contact2D GetContact(const PlacedShape2D& own, const PlacedShape2D& other) {
        const std::vector<std::string>& tags = CollisionTags::GetCurrent().GetNames();

        Contact2D contact;
        contact.Other = other.Owner;
        contact.OtherPart = other.Part;
        contact.OwnCollider = own.Name;
        contact.OtherCollider = other.Name;
        contact.OwnTag = tags[own.Tag];
        contact.OtherTag = tags[other.Tag];

        return contact;
    }

    static bool IsSame(const Vec3f& first, const Vec3f& second) {
        return first.X == second.X && first.Y == second.Y && first.Z == second.Z;
    }

    static bool IsSamePlace(const TransformComponent& first, const TransformComponent& second) {
        return IsSame(first.Translation, second.Translation) && IsSame(first.Rotation, second.Rotation) && IsSame(first.Scale, second.Scale);
    }

    void PhysicsWorld2D::Step(float dt) {
        MoveMovers(dt);
        Refresh();
        FindTouches();
    }

    void PhysicsWorld2D::MoveMovers(float dt) {
        auto movers = m_Scene.GetView<MoverComponent2D>();
        for (auto handle = movers.rbegin(); handle != movers.rend(); ++handle) {
            Entity mover(*handle, &m_Scene);
            if (!mover.HasComponent<RootEntityComponent>()) {
                if (m_ReportedMovers.insert(mover).second)
                    LOG_ERR("[Physics] %s has a parent, so its mover doesn't move it\n", mover.GetComponent<TagComponent>().Tag.c_str());

                continue;
            }

            Vec2f move = GetVelocity(mover) * dt;
            mover.GetComponent<TransformComponent>().Translation += { move.X, move.Y, 0.0f };
        }
    }

    void PhysicsWorld2D::FindTouches() {
        std::vector<uint32_t> moving;
        for (const auto& [entity, collider] : m_Colliders) {
            if (IsMoving(collider.Owner))
                moving.insert(moving.end(), collider.Shapes.begin(), collider.Shapes.end());
        }
        std::sort(moving.begin(), moving.end());

        std::map<ShapePair, Touch> touches;
        for (uint32_t id : moving) {
            const PlacedShape2D& shape = m_Shapes.at(id);
            for (const PlacedShape2D* nearby : FindNear(shape.Bounds.GetGrown(s_LetGoGap))) {
                if (nearby->Owner == shape.Owner || (nearby->ID < id && IsMoving(nearby->Owner)))
                    continue;

                if (id < nearby->ID)
                    AddTouch(shape, *nearby, touches);
                else
                    AddTouch(*nearby, shape, touches);
            }
        }

        m_Touches = std::move(touches);
    }

    void PhysicsWorld2D::AddTouch(const PlacedShape2D& first, const PlacedShape2D& second, std::map<ShapePair, Touch>& touches) const {
        CollisionAnswer answer = CollisionTags::GetCurrent().GetAnswer(first.Tag, second.Tag);
        if (answer == CollisionAnswer::Ignore)
            return;

        ShapePair pair(first.ID, second.ID);
        float reach = 0.0f;
        if (answer == CollisionAnswer::Block)
            reach = m_Touches.count(pair) > 0 ? s_LetGoGap : s_TouchGap;

        Separation2D separation = GetSeparation(first, second);
        if (separation.Gap >= reach)
            return;

        Touch touch = { answer, GetContact(first, second), GetContact(second, first) };
        touch.ForFirst.Point = touch.ForSecond.Point = separation.Point;
        touch.ForFirst.Direction = separation.Direction * -1.0f;
        touch.ForSecond.Direction = separation.Direction;

        float speed = Vec2f::Dot(GetVelocity(first.Owner) - GetVelocity(second.Owner), separation.Direction);
        touch.ForFirst.Speed = touch.ForSecond.Speed = std::max(speed, 0.0f);

        touches[pair] = touch;
    }

    std::vector<Contact2D> PhysicsWorld2D::GetTouching(Entity entity) const {
        std::vector<Contact2D> found;
        for (const auto& [pair, touch] : m_Touches) {
            Contact2D first = touch.ForSecond, second = touch.ForFirst;
            if ((first.Other == entity || first.OtherPart == entity) && second.OtherPart.IsValid())
                found.push_back(touch.ForFirst);
            else if ((second.Other == entity || second.OtherPart == entity) && first.OtherPart.IsValid())
                found.push_back(touch.ForSecond);
        }

        return found;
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

        collider.Owner = FindOwner(entity);
        for (uint32_t id : collider.Shapes)
            m_Shapes.at(id).Owner = collider.Owner;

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
            shape.Owner = collider.Owner;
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
