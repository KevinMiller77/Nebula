#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <unordered_map>
#include <utility>
#include <vector>

#include <Math/Math.h>
#include <Physics/CollisionTags.h>
#include <Physics/Contact2D.h>
#include <Physics/PlacedShape2D.h>
#include <Physics/ShapeGrid2D.h>
#include <Scene/Components.h>

namespace Thane {
    class PhysicsWorld2D {
    public:
        explicit PhysicsWorld2D(Scene& scene)
            : m_Scene(scene) {}

        void Step(float dt);
        void Reset();

        // As of the last step
        std::vector<Contact2D> GetTouching(Entity entity) const;

        // Good until something in the scene changes
        std::vector<const PlacedShape2D*> GetShapesNear(const AABB2D& area);

    private:
        struct PlacedCollider {
            Entity Owner;
            Vec2f OwnerPosition;
            bool HasTeleported = false;

            uint32_t Version = 0;
            TransformComponent World;

            std::vector<uint32_t> Shapes;
        };

        struct Touch {
            CollisionAnswer Answer;

            Contact2D ForFirst;
            Contact2D ForSecond;

            bool FirstHeard = false;
            bool SecondHeard = false;
        };

        using ShapePair = std::pair<uint32_t, uint32_t>;
        using ContactEvent = void (ScriptableEntity::*)(const Contact2D&);
        using TouchMap = std::map<ShapePair, Touch>;

        void Refresh();
        void RemoveGoneColliders();
        void RefreshCollider(Entity entity);
        void RemoveShapes(PlacedCollider& collider);

        void ReadShapes(Entity entity, PlacedCollider& collider);
        PlacedShape2D FindOrCreate(const std::vector<uint32_t>& shapes, const std::string& name, uint32_t tag);

        void MoveMovers(float dt);

        std::vector<uint32_t> GetMovingShapes() const;
        std::vector<uint32_t> GetArrivedShapes() const;

        TouchMap FindTouches(const std::vector<uint32_t>& shapes) const;
        std::optional<Touch> FindTouch(const PlacedShape2D& first, const PlacedShape2D& second) const;

        void SendEnds(const TouchMap& previous);
        void SendBegins(const std::vector<ShapePair>& begun);
        void SendBegin(Entity owner, Entity part, ContactEvent event, const Contact2D& contact);
        void SendEnd(Entity owner, Entity part, ContactEvent event, const Contact2D& contact);
        void RunScripts(Entity owner, Entity part, const std::function<void(ScriptableEntity&)>& run);

        void AddShape(const PlacedShape2D& shape);
        void RemoveShape(uint32_t id);

        std::vector<const PlacedShape2D*> FindNear(const AABB2D& area) const;

        Scene& m_Scene;

        std::unordered_map<entt::entity, PlacedCollider> m_Colliders;
        std::unordered_map<uint32_t, PlacedShape2D> m_Shapes;
        uint32_t m_LastID = 0;
        uint32_t m_LastSteppedID = 0;

        ShapeGrid2D m_Grid;

        TouchMap m_Touches;
        std::set<entt::entity> m_ReportedMovers;
    };
}
