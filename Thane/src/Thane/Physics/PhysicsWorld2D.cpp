#include "PhysicsWorld2D.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <optional>
#include <tuple>

#include <Core/ThaneCommon.h>
#include <Utils/Logging.h>

namespace Thane {
    static constexpr float s_TouchGap = 0.01f;
    static constexpr float s_LetGoGap = 0.02f;
    static constexpr float s_PushOutReach = 0.1f;
    static constexpr float s_LongestRayPart = 4.0f;

    LogStr( Query, "A physics query" );

    static Vec2f GetVelocity(Entity owner) {
        return PlacedShapes2D::IsMoving(owner) ? owner.GetComponent<MoverComponent2D>().Velocity : Vec2f();
    }

    static bool IsPartOf(Entity part, Entity whole) {
        for (Entity entity = part; entity; entity = entity.GetParent()) {
            if (entity == whole)
                return true;
        }

        return false;
    }

    static Entity FindInParents(Entity part, bool (*isWanted)(Entity)) {
        for (Entity entity = part; entity; entity = entity.GetParent()) {
            if (isWanted(entity))
                return entity;
        }

        return {};
    }

    static void KeepNearest(const ConvexShape2D& piece, const Vec2f& motion, const ConvexShape2D& target, std::optional<Hit2D>& nearest) {
        Hit2D hit;
        if (std::optional<Separation2D> overlap = piece.FindSeparation(target, 0.0f)) {
            hit.Point = overlap->Point;
            hit.Direction = overlap->Direction * -1.0f;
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

    static std::optional<Hit2D> FindNearestHit(const std::vector<ConvexShape2D>& pieces, const Vec2f& motion, const PlacedShape2D& target) {
        float length = Vec2f::Magnitude(motion);
        int parts = target.Tiles ? std::max((int)std::ceil(length / s_LongestRayPart), 1) : 1;

        std::optional<Hit2D> nearest;
        for (int i = 0; i < parts; i++) {
            if (nearest && nearest->Distance <= length * (float)i / (float)parts)
                break;

            Vec2f reached = motion * ((float)i / (float)parts), part = motion * (1.0f / (float)parts);
            for (const ConvexShape2D& piece : pieces) {
                AABB2D bounds = piece.GetBounds();
                AABB2D area = AABB2D { bounds.Min + reached, bounds.Max + reached }.GetUnion({ bounds.Min + reached + part, bounds.Max + reached + part });

                for (const ConvexShape2D& wall : target.FindPiecesNear(area))
                    KeepNearest(piece, motion, wall, nearest);
            }
        }

        return nearest;
    }

    static std::optional<Separation2D> FindSeparation(const PlacedShape2D& first, const PlacedShape2D& second, float reach) {
        std::optional<Separation2D> closest;
        for (const ConvexShape2D& own : first.FindPiecesNear(second.Bounds.GetGrown(reach))) {
            for (const ConvexShape2D& other : second.FindPiecesNear(own.GetBounds().GetGrown(reach))) {
                if (std::optional<Separation2D> closer = own.FindSeparation(other, closest ? closest->Gap : reach))
                    closest = closer;
            }
        }

        return closest;
    }

    struct Meeting {
        Separation2D Separation;
        float Distance = 0.0f;
    };

    static std::optional<Meeting> FindMeeting(const PlacedShape2D& shape, const PlacedShape2D& target, const std::vector<Vec2f>& path, CollisionAnswer answer) {
        PlacedShape2D moved = shape;
        float distance = 0.0f;
        for (const Vec2f& part : path) {
            if (answer == CollisionAnswer::Overlap) {
                if (std::optional<Hit2D> hit = FindNearestHit(moved.Pieces, part, target))
                    return Meeting { { 0.0f, hit->Direction * -1.0f, hit->Point }, distance + hit->Distance };
            }

            for (ConvexShape2D& own : moved.Pieces)
                own = own.GetMoved(part);
            distance += Vec2f::Magnitude(part);

            if (answer == CollisionAnswer::Block) {
                if (std::optional<Separation2D> separation = FindSeparation(moved, target, s_TouchGap))
                    return Meeting { *separation, distance };
            }
        }

        return std::nullopt;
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

    void PhysicsWorld2D::Step(float dt) {
        m_StepLength = dt;
        m_HasStepped = true;

        m_Shapes.Refresh();
        TouchMap alreadyInside = FindTouches(m_Shapes.GetArrived());

        m_MetOnTheWay.clear();
        m_WalkedInStep = 0.0f;
        MoveMovers(dt);
        m_Shapes.Refresh();

        TouchMap previous = FindTouches(m_Shapes.GetMoving());
        for (const auto& [pair, touch] : m_MetOnTheWay) {
            if (m_Touches.count(pair) > 0)
                continue;

            auto found = previous.insert({ pair, touch }).first;
            found->second.WalkedBefore = touch.WalkedBefore;
        }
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

        std::stable_sort(begun.begin(), begun.end(), [&](const ShapePair& a, const ShapePair& b) {
            return m_Touches.at(a).WalkedBefore < m_Touches.at(b).WalkedBefore;
        });

        m_Shapes.FinishStep();

        SendEnds(previous);
        SendBegins(begun);
    }

    void PhysicsWorld2D::NoteMeetings(const std::vector<uint32_t>& shapes, const std::vector<Vec2f>& path) {
        float length = 0.0f;
        for (const Vec2f& part : path)
            length += Vec2f::Magnitude(part);

        for (uint32_t id : shapes) {
            const PlacedShape2D& shape = m_Shapes.Get(id);
            for (const PlacedShape2D* nearby : m_Shapes.FindNear(shape.Bounds.GetGrown(length + s_TouchGap))) {
                ShapePair pair = std::minmax(id, nearby->ID);
                CollisionAnswer answer = CollisionTags::GetCurrent().GetAnswer(shape.Tag, nearby->Tag);
                if (nearby->Owner == shape.Owner || answer == CollisionAnswer::Ignore || m_MetOnTheWay.count(pair) > 0)
                    continue;

                std::optional<Meeting> met = FindMeeting(shape, *nearby, path, answer);
                if (!met)
                    continue;

                if (id == pair.second)
                    met->Separation.Direction *= -1.0f;

                Touch& touch = m_MetOnTheWay[pair];
                touch = CreateTouch(m_Shapes.Get(pair.first), m_Shapes.Get(pair.second), answer, met->Separation);
                touch.WalkedBefore = m_WalkedInStep + met->Distance;
            }
        }

        m_WalkedInStep += length;
    }

    void PhysicsWorld2D::Reset() {
        m_Shapes.Clear();
        m_Touches.clear();
        m_LastMoves.clear();
        m_ReportedMovers.clear();
    }

    void PhysicsWorld2D::BeginFrame(float ts, float alpha) {
        m_TimeSinceStep = m_HasStepped ? 0.0f : m_TimeSinceStep + ts;
        m_HasStepped = false;

        bool isPaused = m_TimeSinceStep > m_StepLength;
        m_DrawAlpha = isPaused ? 1.0f : alpha;
    }

    TransformComponent PhysicsWorld2D::GetDrawnLocal(Entity entity) const {
        TransformComponent transform = entity.GetComponent<TransformComponent>();

        auto last = m_LastMoves.find(entity);
        if (last == m_LastMoves.end() || transform.Translation != last->second.To)
            return transform;

        transform.Translation = last->second.From + (last->second.To - last->second.From) * Vec3f(m_DrawAlpha);

        return transform;
    }

    void PhysicsWorld2D::MoveMovers(float dt) {
        m_LastMoves.clear();

        std::unordered_map<entt::entity, std::vector<uint32_t>> shapes;
        for (uint32_t id : m_Shapes.GetMoving())
            shapes[m_Shapes.Get(id).Owner].push_back(id);

        auto movers = m_Scene.GetView<MoverComponent2D>();
        for (auto handle = movers.rbegin(); handle != movers.rend(); ++handle) {
            Entity mover(*handle, &m_Scene);
            if (!mover.HasComponent<RootEntityComponent>()) {
                if (m_ReportedMovers.insert(mover).second)
                    LOG_ERR("[Physics] %s has a parent, so its mover doesn't move it\n", mover.GetName().c_str());

                continue;
            }

            if (shapes[mover].empty() && m_ReportedMovers.insert(mover).second)
                LOG_WRN("[Physics] %s has a mover but no shape, so nothing stops it\n", mover.GetName().c_str());

            MoveMover(mover, shapes[mover], GetVelocity(mover) * dt);
        }
    }

    void PhysicsWorld2D::MoveMover(Entity mover, const std::vector<uint32_t>& shapes, const Vec2f& move) {
        std::vector<BlockingPair2D> pairs = FindBlockingPairs(shapes, Vec2f::Magnitude(move) + s_PushOutReach);

        Vec2f moved = Slide2D::GetWayOut(pairs);
        std::vector<Vec2f> path = { moved };
        for (const Vec2f& part : Slide2D::GetPath(pairs, moved, move)) {
            path.push_back(part);
            moved += part;
        }

        if (moved == Vec2f())
            return;

        NoteMeetings(shapes, path);

        Vec3f& position = mover.GetComponent<TransformComponent>().Translation;
        Vec3f from = position;
        position += { moved.X, moved.Y, 0.0f };
        m_LastMoves[mover] = { from, position };

        std::vector<Entity> parts;
        for (uint32_t id : shapes)
            parts.push_back(m_Shapes.Get(id).Part);
        for (Entity part : parts)
            m_Shapes.RefreshCollider(part);
    }

    std::vector<BlockingPair2D> PhysicsWorld2D::FindBlockingPairs(const std::vector<uint32_t>& shapes, float reach) const {
        std::vector<BlockingPair2D> pairs;
        for (uint32_t id : shapes) {
            const PlacedShape2D& shape = m_Shapes.Get(id);
            for (const PlacedShape2D* nearby : m_Shapes.FindNear(shape.Bounds.GetGrown(reach))) {
                if (nearby->Owner == shape.Owner || CollisionTags::GetCurrent().GetAnswer(shape.Tag, nearby->Tag) != CollisionAnswer::Block)
                    continue;

                for (const ConvexShape2D& own : shape.FindPiecesNear(nearby->Bounds.GetGrown(reach))) {
                    for (const ConvexShape2D& wall : nearby->FindPiecesNear(own.GetBounds().GetGrown(reach)))
                        pairs.push_back({ own, wall });
                }
            }
        }

        return pairs;
    }

    PhysicsWorld2D::TouchMap PhysicsWorld2D::FindTouches(const std::vector<uint32_t>& shapes) const {
        TouchMap touches;
        for (uint32_t id : shapes) {
            const PlacedShape2D& shape = m_Shapes.Get(id);
            for (const PlacedShape2D* nearby : m_Shapes.FindNear(shape.Bounds.GetGrown(s_LetGoGap))) {
                ShapePair pair = std::minmax(id, nearby->ID);
                if (nearby->Owner == shape.Owner || touches.count(pair) > 0 || (!PlacedShapes2D::IsMoving(shape.Owner) && !PlacedShapes2D::IsMoving(nearby->Owner)))
                    continue;

                if (std::optional<Touch> touch = FindTouch(m_Shapes.Get(pair.first), m_Shapes.Get(pair.second)))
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

        std::optional<Separation2D> separation = FindSeparation(first, second, reach);
        if (!separation)
            return std::nullopt;

        return CreateTouch(first, second, answer, *separation);
    }

    PhysicsWorld2D::Touch PhysicsWorld2D::CreateTouch(const PlacedShape2D& first, const PlacedShape2D& second, CollisionAnswer answer, const Separation2D& separation) {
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

            auto event = touch.Answer == CollisionAnswer::Block ? &NativeScript::OnContactEnd : &NativeScript::OnOverlapEnd;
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
            auto event = touch.Answer == CollisionAnswer::Block ? &NativeScript::OnContactBegin : &NativeScript::OnOverlapBegin;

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
        RunScripts(owner, part, [&](NativeScript& script) {
            if (contact.OtherPart.IsValid())
                (script.*event)(contact);
        });
    }

    void PhysicsWorld2D::SendEnd(Entity owner, Entity part, ContactEvent event, const Contact2D& contact) {
        RunScripts(owner, part, [&](NativeScript& script) { (script.*event)(GetEndContact(contact)); });
    }

    void PhysicsWorld2D::RunScripts(Entity owner, Entity part, const std::function<void(NativeScript&)>& run) {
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
        std::vector<Hit2D> hits = CastPieces(GetPiecesOrReport(shape, from, LogStr::Query), to - from, filter);

        return hits.empty() ? std::nullopt : std::optional<Hit2D>(hits.front());
    }

    std::vector<Hit2D> PhysicsWorld2D::Overlap(const CollisionShape2D& shape, const Vec2f& position, const QueryFilter2D& filter) {
        return CastPieces(GetPiecesOrReport(shape, position, LogStr::Query), {}, filter);
    }

    static AABB2D GetBoundsOfAll(const std::vector<ConvexShape2D>& pieces) {
        AABB2D bounds = pieces.front().GetBounds();
        for (const ConvexShape2D& piece : pieces)
            bounds = bounds.GetUnion(piece.GetBounds());

        return bounds;
    }

    static float GetDistanceToEdge(const Vec2f& position, const std::vector<ConvexShape2D>& pieces) {
        ConvexShape2D point = { { position } };

        float distance = FLT_MAX;
        for (const ConvexShape2D& piece : pieces)
            distance = std::min(distance, std::max(point.GetSeparation(piece).Gap, 0.0f));

        return distance;
    }

    // A collider on a child counts for the first of its parents that is wanted, if the child itself isn't.
    std::vector<Entity> PhysicsWorld2D::FindClosestFirst(const CollisionShape2D& reach, const Vec2f& position, const QueryFilter2D& filter, bool (*isWanted)(Entity)) {
        struct Candidate {
            Entity Found;
            float ToEdge;
            float ToMiddle;
        };

        std::vector<ConvexShape2D> pieces = GetPiecesOrReport(reach, position, LogStr::Query);
        if (pieces.empty())
            return {};

        AABB2D area = GetBoundsOfAll(pieces);

        std::vector<Candidate> candidates;
        for (const PlacedShape2D* shape : FindMatching(area, filter)) {
            Entity found = FindInParents(shape->Part, isWanted);
            if (!found || !FindNearestHit(pieces, {}, *shape))
                continue;

            Vec3f middle = found.GetWorldTransform().Translation;
            candidates.push_back({ found, GetDistanceToEdge(position, shape->FindPiecesNear(area)), Vec2f::Magnitude(Vec2f(middle.X, middle.Y) - position) });
        }

        std::stable_sort(candidates.begin(), candidates.end(), [](const Candidate& a, const Candidate& b) {
            return std::tie(a.ToEdge, a.ToMiddle) < std::tie(b.ToEdge, b.ToMiddle);
        });

        std::vector<Entity> closestFirst;
        for (const Candidate& candidate : candidates) {
            if (std::find(closestFirst.begin(), closestFirst.end(), candidate.Found) == closestFirst.end())
                closestFirst.push_back(candidate.Found);
        }

        return closestFirst;
    }

    std::vector<ConvexShape2D> PhysicsWorld2D::GetPiecesOrReport(const CollisionShape2D& shape, const Vec2f& position, const std::string& user) {
        if (shape.Points.empty()) {
            if (m_ReportedEmptyShapes.insert(user).second)
                LOG_ERR("[Physics] %s uses a shape without points. Was it ever set?\n", user.c_str());

            return {};
        }

        std::vector<ConvexShape2D> pieces;
        for (const ConvexShape2D& piece : ConvexShape2D::Split(shape))
            pieces.push_back(piece.GetMoved(position));

        return pieces;
    }

    std::vector<Hit2D> PhysicsWorld2D::CastPieces(const std::vector<ConvexShape2D>& pieces, const Vec2f& motion, const QueryFilter2D& filter) {
        if (pieces.empty())
            return {};

        AABB2D area = GetBoundsOfAll(pieces);
        area = area.GetUnion({ area.Min + motion, area.Max + motion });

        std::vector<Hit2D> hits;
        for (const PlacedShape2D* shape : FindMatching(area, filter)) {
            std::optional<Hit2D> nearest = FindNearestHit(pieces, motion, *shape);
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
                tags.FindOrReport(name, LogStr::Query);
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
        std::optional<uint32_t> index = CollisionTags::GetCurrent().FindOrReport(tag, entity.GetName());
        if (!index)
            return true;

        PlacedShape2D placed;
        placed.LocalPieces = GetPiecesOrReport(shape, {}, entity.GetName());
        if (placed.LocalPieces.empty())
            return false;

        placed.Place(entity.GetWorldTransform());

        Entity owner = PlacedShapes2D::FindOwner(entity);
        for (const PlacedShape2D* nearby : GetShapesNear(placed.Bounds)) {
            bool blocks = CollisionTags::GetCurrent().GetAnswer(*index, nearby->Tag) == CollisionAnswer::Block;
            if (blocks && nearby->Owner != owner && FindSeparation(placed, *nearby, 0.0f))
                return false;
        }

        return true;
    }

    std::vector<const PlacedShape2D*> PhysicsWorld2D::GetShapesNear(const AABB2D& area) {
        m_Shapes.Refresh();

        return m_Shapes.FindNear(area);
    }
}
