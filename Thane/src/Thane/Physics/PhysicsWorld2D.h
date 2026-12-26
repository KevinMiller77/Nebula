#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

#include <Math/Math.h>
#include <Physics/CollisionTags.h>
#include <Physics/Contact2D.h>
#include <Physics/PlacedShapes2D.h>
#include <Physics/Query2D.h>
#include <Physics/Slide2D.h>
#include <Scene/Components.h>

namespace Thane {
    class PhysicsWorld2D {
    public:
        explicit PhysicsWorld2D(Scene& scene)
            : m_Scene(scene), m_Shapes(scene) {}

        void Step(float dt);
        void Reset();

        // Alpha is how far the time is between the last two steps
        void BeginFrame(float ts, float alpha);
        TransformComponent GetDrawnLocal(Entity entity) const;

        std::optional<Hit2D> Raycast(const Vec2f& from, const Vec2f& to, const QueryFilter2D& filter);
        std::vector<Hit2D> RaycastAll(const Vec2f& from, const Vec2f& to, const QueryFilter2D& filter);
        std::optional<Hit2D> CastShape(const CollisionShape2D& shape, const Vec2f& from, const Vec2f& to, const QueryFilter2D& filter);

        std::vector<Hit2D> Overlap(const CollisionShape2D& shape, const Vec2f& position, const QueryFilter2D& filter);
        bool Fits(Entity entity, const CollisionShape2D& shape, const std::string& tag);

        template<typename T>
        Entity FindNearest(const CollisionShape2D& reach, const Vec2f& position, const QueryFilter2D& filter) {
            std::vector<Entity> found = FindAll<T>(reach, position, filter);

            return found.empty() ? Entity() : found.front();
        }

        template<typename T>
        std::vector<Entity> FindAll(const CollisionShape2D& reach, const Vec2f& position, const QueryFilter2D& filter) {
            return FindClosestFirst(reach, position, filter, &HasScriptOrComponent<T>);
        }

        // As of the last step
        std::vector<Contact2D> GetTouching(Entity entity) const;

        // Good until something in the scene changes
        std::vector<const PlacedShape2D*> GetShapesNear(const AABB2D& area);

    private:
        struct Touch {
            CollisionAnswer Answer;

            Contact2D ForFirst;
            Contact2D ForSecond;

            float WalkedBefore = 0.0f;

            bool FirstHeard = false;
            bool SecondHeard = false;
        };

        struct Move {
            Vec3f From;
            Vec3f To;
        };

        using ShapePair = std::pair<uint32_t, uint32_t>;
        using ContactEvent = void (NativeScript::*)(const Contact2D&);
        using TouchMap = std::map<ShapePair, Touch>;

        void MoveMovers(float dt);
        void MoveMover(Entity mover, const std::vector<uint32_t>& shapes, const Vec2f& move);
        std::vector<BlockingPair2D> FindBlockingPairs(const std::vector<uint32_t>& shapes, float reach) const;

        void NoteMeetings(const std::vector<uint32_t>& shapes, const std::vector<Vec2f>& path);

        TouchMap FindTouches(const std::vector<uint32_t>& shapes) const;
        std::optional<Touch> FindTouch(const PlacedShape2D& first, const PlacedShape2D& second) const;
        static Touch CreateTouch(const PlacedShape2D& first, const PlacedShape2D& second, CollisionAnswer answer, const Separation2D& separation);

        void SendEnds(const TouchMap& previous);
        void SendBegins(const std::vector<ShapePair>& begun);
        void SendBegin(Entity owner, Entity part, ContactEvent event, const Contact2D& contact);
        void SendEnd(Entity owner, Entity part, ContactEvent event, const Contact2D& contact);
        void RunScripts(Entity owner, Entity part, const std::function<void(NativeScript&)>& run);

        template<typename T>
        static bool HasScriptOrComponent(Entity entity) {
            if constexpr (std::is_polymorphic_v<T>)
                return entity.HasComponent<NativeScriptComponent>() && entity.GetComponent<NativeScriptComponent>().Get<T>();
            else
                return entity.HasComponent<T>();
        }

        std::vector<Entity> FindClosestFirst(const CollisionShape2D& reach, const Vec2f& position, const QueryFilter2D& filter, bool (*isWanted)(Entity));

        std::vector<ConvexShape2D> GetPiecesOrReport(const CollisionShape2D& shape, const Vec2f& position, const std::string& user);
        std::vector<Hit2D> CastPieces(const std::vector<ConvexShape2D>& pieces, const Vec2f& motion, const QueryFilter2D& filter);
        std::vector<const PlacedShape2D*> FindMatching(const AABB2D& area, const QueryFilter2D& filter);

        Scene& m_Scene;

        PlacedShapes2D m_Shapes;
        TouchMap m_Touches;
        TouchMap m_MetOnTheWay;
        float m_WalkedInStep = 0.0f;

        std::unordered_map<entt::entity, Move> m_LastMoves;
        float m_StepLength = 0.0f;
        float m_TimeSinceStep = 0.0f;
        bool m_HasStepped = false;
        float m_DrawAlpha = 1.0f;

        std::set<entt::entity> m_ReportedMovers;
        std::set<std::string> m_ReportedTags;
        std::set<std::string> m_ReportedEmptyShapes;
    };
}
