#include "PhysicsWorld2D.h"

#include <algorithm>
#include <optional>

#include <Utils/Logging.h>

namespace Thane {
    static constexpr float s_TouchGap = 0.01f;
    static constexpr float s_LetGoGap = 0.02f;

    static constexpr char s_Query[] = "A physics query";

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

    static bool IsPartOf(Entity part, Entity whole) {
        for (Entity entity = part; entity; entity = entity.GetParent()) {
            if (entity == whole)
                return true;
        }

        return false;
    }

    static std::vector<ConvexShape2D> GetPieces(const CollisionShape2D& shape, const Vec2f& position) {
        std::vector<ConvexShape2D> pieces;
        for (const ConvexShape2D& piece : ConvexShape2D::Split(shape))
            pieces.push_back(piece.GetMoved(position));

        return pieces;
    }

    static void KeepNearest(const ConvexShape2D& piece, const Vec2f& motion, const ConvexShape2D& target, std::optional<Hit2D>& nearest) {
        Hit2D hit;
        Separation2D separation = piece.GetSeparation(target);
        if (separation.Gap < 0.0f) {
            hit.Point = separation.Point;
            hit.Direction = separation.Direction * -1.0f;
        } else {
            std::optional<CastHit2D> cast = piece.Cast(motion, target);
            if (!cast)
                return;

            hit.Point = piece.GetMoved(motion * cast->Fraction).GetMeetingPoint(target, cast->Direction);
            hit.Direction = cast->Direction * -1.0f;
            hit.Distance = Vec2f::Magnitude(motion) * cast->Fraction;
        }

        if (!nearest || hit.Distance < nearest->Distance)
            nearest = hit;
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

    static Contact2D GetEndContact(const Contact2D& contact) {
        Contact2D end = contact;
        end.Point = {};
        end.Direction = {};
        end.Speed = 0.0f;
        end.AlreadyInside = false;

        return end;
    }

    static bool IsSame(const Vec3f& first, const Vec3f& second) {
        return first.X == second.X && first.Y == second.Y && first.Z == second.Z;
    }

    static bool IsSamePlace(const TransformComponent& first, const TransformComponent& second) {
        return IsSame(first.Translation, second.Translation) && IsSame(first.Rotation, second.Rotation) && IsSame(first.Scale, second.Scale);
    }

    void PhysicsWorld2D::Step(float dt) {
        Refresh();
        TouchMap alreadyInside = FindTouches(GetArrivedShapes());

        MoveMovers(dt);
        Refresh();

        TouchMap previous = FindTouches(GetMovingShapes());
        std::swap(previous, m_Touches);

        std::vector<ShapePair> begun;
        for (auto& [pair, touch] : m_Touches) {
            auto before = previous.find(pair);
            if (before == previous.end()) {
                touch.ForFirst.AlreadyInside = touch.ForSecond.AlreadyInside = alreadyInside.count(pair) > 0;
                begun.push_back(pair);
                continue;
            }

            touch.ForFirst.AlreadyInside = touch.ForSecond.AlreadyInside = before->second.ForFirst.AlreadyInside;
            touch.FirstHeard = before->second.FirstHeard;
            touch.SecondHeard = before->second.SecondHeard;
        }

        for (auto& [entity, collider] : m_Colliders)
            collider.HasTeleported = false;
        m_LastSteppedID = m_LastID;

        SendEnds(previous);
        SendBegins(begun);
    }

    void PhysicsWorld2D::Reset() {
        m_Colliders.clear();
        m_Shapes.clear();
        m_Grid = {};
        m_Touches.clear();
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

    std::vector<uint32_t> PhysicsWorld2D::GetMovingShapes() const {
        std::vector<uint32_t> moving;
        for (const auto& [entity, collider] : m_Colliders) {
            if (IsMoving(collider.Owner))
                moving.insert(moving.end(), collider.Shapes.begin(), collider.Shapes.end());
        }

        return moving;
    }

    std::vector<uint32_t> PhysicsWorld2D::GetArrivedShapes() const {
        std::vector<uint32_t> arrived;
        for (const auto& [entity, collider] : m_Colliders) {
            for (uint32_t id : collider.Shapes) {
                if (collider.HasTeleported || id > m_LastSteppedID)
                    arrived.push_back(id);
            }
        }

        return arrived;
    }

    PhysicsWorld2D::TouchMap PhysicsWorld2D::FindTouches(const std::vector<uint32_t>& shapes) const {
        TouchMap touches;
        for (uint32_t id : shapes) {
            const PlacedShape2D& shape = m_Shapes.at(id);
            for (const PlacedShape2D* nearby : FindNear(shape.Bounds.GetGrown(s_LetGoGap))) {
                ShapePair pair = std::minmax(id, nearby->ID);
                if (nearby->Owner == shape.Owner || touches.count(pair) > 0 || (!IsMoving(shape.Owner) && !IsMoving(nearby->Owner)))
                    continue;

                if (std::optional<Touch> touch = FindTouch(m_Shapes.at(pair.first), m_Shapes.at(pair.second)))
                    touches[pair] = *touch;
            }
        }

        return touches;
    }

    std::optional<PhysicsWorld2D::Touch> PhysicsWorld2D::FindTouch(const PlacedShape2D& first, const PlacedShape2D& second) const {
        CollisionAnswer answer = CollisionTags::GetCurrent().GetAnswer(first.Tag, second.Tag);
        if (answer == CollisionAnswer::Ignore)
            return std::nullopt;

        float reach = 0.0f;
        if (answer == CollisionAnswer::Block)
            reach = m_Touches.count({ first.ID, second.ID }) > 0 ? s_LetGoGap : s_TouchGap;

        Separation2D separation = GetSeparation(first, second);
        if (separation.Gap >= reach)
            return std::nullopt;

        Touch touch = { answer, GetContact(first, second), GetContact(second, first) };
        touch.ForFirst.Point = touch.ForSecond.Point = separation.Point;
        touch.ForFirst.Direction = separation.Direction * -1.0f;
        touch.ForSecond.Direction = separation.Direction;

        float speed = Vec2f::Dot(GetVelocity(first.Owner) - GetVelocity(second.Owner), separation.Direction);
        touch.ForFirst.Speed = touch.ForSecond.Speed = std::max(speed, 0.0f);

        return touch;
    }

    void PhysicsWorld2D::SendEnds(const TouchMap& previous) {
        for (const auto& [pair, touch] : previous) {
            if (m_Touches.count(pair) > 0)
                continue;

            auto event = touch.Answer == CollisionAnswer::Block ? &ScriptableEntity::OnContactEnd : &ScriptableEntity::OnOverlapEnd;
            if (touch.FirstHeard)
                SendEnd(touch.ForSecond.Other, touch.ForSecond.OtherPart, event, touch.ForFirst);
            if (touch.SecondHeard)
                SendEnd(touch.ForFirst.Other, touch.ForFirst.OtherPart, event, touch.ForSecond);
        }
    }

    void PhysicsWorld2D::SendBegins(const std::vector<ShapePair>& begun) {
        for (const ShapePair& pair : begun) {
            auto found = m_Touches.find(pair);
            if (found == m_Touches.end())
                continue;

            Touch touch = found->second;
            auto event = touch.Answer == CollisionAnswer::Block ? &ScriptableEntity::OnContactBegin : &ScriptableEntity::OnOverlapBegin;

            touch.FirstHeard = touch.ForFirst.OtherPart.IsValid();
            SendBegin(touch.ForSecond.Other, touch.ForSecond.OtherPart, event, touch.ForFirst);

            touch.SecondHeard = touch.ForSecond.OtherPart.IsValid();
            SendBegin(touch.ForFirst.Other, touch.ForFirst.OtherPart, event, touch.ForSecond);

            found = m_Touches.find(pair);
            if (found != m_Touches.end())
                found->second = touch;
        }
    }

    void PhysicsWorld2D::SendBegin(Entity owner, Entity part, ContactEvent event, const Contact2D& contact) {
        RunScripts(owner, part, [&](ScriptableEntity& script) {
            if (contact.OtherPart.IsValid())
                (script.*event)(contact);
        });
    }

    void PhysicsWorld2D::SendEnd(Entity owner, Entity part, ContactEvent event, const Contact2D& contact) {
        RunScripts(owner, part, [&](ScriptableEntity& script) { (script.*event)(GetEndContact(contact)); });
    }

    void PhysicsWorld2D::RunScripts(Entity owner, Entity part, const std::function<void(ScriptableEntity&)>& run) {
        m_Scene.RunScripts(m_Scene.GetRunningScripts(part), run);
        if (owner != part)
            m_Scene.RunScripts(m_Scene.GetRunningScripts(owner), run);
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

    std::optional<Hit2D> PhysicsWorld2D::Raycast(const Vec2f& from, const Vec2f& to, const QueryFilter2D& filter) {
        std::vector<Hit2D> hits = RaycastAll(from, to, filter);

        return hits.empty() ? std::nullopt : std::optional<Hit2D>(hits.front());
    }

    std::vector<Hit2D> PhysicsWorld2D::RaycastAll(const Vec2f& from, const Vec2f& to, const QueryFilter2D& filter) {
        return CastPieces({ { { from } } }, to - from, filter);
    }

    std::optional<Hit2D> PhysicsWorld2D::CastShape(const CollisionShape2D& shape, const Vec2f& from, const Vec2f& to, const QueryFilter2D& filter) {
        std::vector<Hit2D> hits = CastPieces(GetPieces(shape, from), to - from, filter);

        return hits.empty() ? std::nullopt : std::optional<Hit2D>(hits.front());
    }

    std::vector<Hit2D> PhysicsWorld2D::Overlap(const CollisionShape2D& shape, const Vec2f& position, const QueryFilter2D& filter) {
        return CastPieces(GetPieces(shape, position), {}, filter);
    }

    std::vector<Hit2D> PhysicsWorld2D::CastPieces(const std::vector<ConvexShape2D>& pieces, const Vec2f& motion, const QueryFilter2D& filter) {
        AABB2D area = pieces.front().GetBounds();
        for (const ConvexShape2D& piece : pieces)
            area = area.GetUnion(piece.GetBounds());
        area = area.GetUnion({ area.Min + motion, area.Max + motion });

        std::vector<Hit2D> hits;
        for (const PlacedShape2D* shape : FindMatching(area, filter)) {
            std::optional<Hit2D> nearest;
            for (const ConvexShape2D& piece : pieces) {
                for (const ConvexShape2D& target : shape->Pieces)
                    KeepNearest(piece, motion, target, nearest);
            }

            if (!nearest)
                continue;

            nearest->Owner = shape->Owner;
            nearest->Part = shape->Part;
            nearest->Collider = shape->Name;
            nearest->Tag = CollisionTags::GetCurrent().GetNames()[shape->Tag];
            hits.push_back(*nearest);
        }

        std::stable_sort(hits.begin(), hits.end(), [](const Hit2D& a, const Hit2D& b) { return a.Distance < b.Distance; });

        return hits;
    }

    std::vector<const PlacedShape2D*> PhysicsWorld2D::FindMatching(const AABB2D& area, const QueryFilter2D& filter) {
        const CollisionTags& tags = CollisionTags::GetCurrent();

        std::set<uint32_t> wanted;
        for (const std::string& name : filter.Tags) {
            if (std::optional<uint32_t> tag = tags.Find(name))
                wanted.insert(*tag);
            else if (m_ReportedTags.insert(name).second)
                tags.FindOrReport(name, s_Query);
        }

        std::vector<const PlacedShape2D*> matching;
        for (const PlacedShape2D* shape : GetShapesNear(area)) {
            bool hasTag = filter.Tags.empty() || wanted.count(shape->Tag) > 0;
            if (hasTag && !(filter.Ignored && IsPartOf(shape->Part, filter.Ignored)))
                matching.push_back(shape);
        }

        return matching;
    }

    bool PhysicsWorld2D::Fits(Entity entity, const CollisionShape2D& shape, const std::string& tag) {
        std::optional<uint32_t> index = CollisionTags::GetCurrent().FindOrReport(tag, entity.GetComponent<TagComponent>().Tag);
        if (!index)
            return true;

        PlacedShape2D placed;
        placed.LocalPieces = ConvexShape2D::Split(shape);
        placed.Place(entity.GetWorldTransform());

        Entity owner = FindOwner(entity);
        for (const PlacedShape2D* nearby : GetShapesNear(placed.Bounds)) {
            bool blocks = CollisionTags::GetCurrent().GetAnswer(*index, nearby->Tag) == CollisionAnswer::Block;
            if (blocks && nearby->Owner != owner && GetSeparation(placed, *nearby).Gap < 0.0f)
                return false;
        }

        return true;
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

            RemoveShapes(collider->second);
            collider = m_Colliders.erase(collider);
        }
    }

    void PhysicsWorld2D::RefreshCollider(Entity entity) {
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

            PlacedShape2D shape = FindOrCreate(collider.Shapes, added.Name, *tag);
            shape.Owner = collider.Owner;
            shape.Part = entity;
            shape.LocalPieces = ConvexShape2D::Split(added.Shape);
            shape.Place(collider.World);
            shapes.push_back(shape);
        }

        RemoveShapes(collider);
        for (const PlacedShape2D& shape : shapes) {
            AddShape(shape);
            collider.Shapes.push_back(shape.ID);
        }
    }

    PlacedShape2D PhysicsWorld2D::FindOrCreate(const std::vector<uint32_t>& shapes, const std::string& name, uint32_t tag) {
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

    void PhysicsWorld2D::RemoveShapes(PlacedCollider& collider) {
        for (uint32_t id : collider.Shapes)
            RemoveShape(id);

        collider.Shapes.clear();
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
