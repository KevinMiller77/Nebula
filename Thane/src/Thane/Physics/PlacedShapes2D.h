#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include <Math/Math.h>
#include <Physics/PlacedShape2D.h>
#include <Physics/ShapeGrid2D.h>
#include <Scene/Components.h>

namespace Thane {
    class PlacedShapes2D {
    public:
        explicit PlacedShapes2D(Scene& scene)
            : m_Scene(scene) {}

        void Refresh();
        void RefreshCollider(Entity entity);
        void FinishStep();
        void Clear();

        const PlacedShape2D& Get(uint32_t id) const { return m_Shapes.at(id); }
        std::vector<const PlacedShape2D*> FindNear(const AABB2D& area) const;

        std::vector<uint32_t> GetMoving() const;
        std::vector<uint32_t> GetArrived() const;

        static bool IsMoving(Entity owner);
        static Entity FindOwner(Entity part);

    private:
        struct ShapeSource {
            uint32_t ColliderVersion = 0;

            Ref<Sprite> Picture;
            bool FlipX = false;
            bool FlipY = false;

            Ref<TileMap> Map;

            bool operator==(const ShapeSource& other) const {
                return ColliderVersion == other.ColliderVersion && Picture == other.Picture && FlipX == other.FlipX && FlipY == other.FlipY && Map == other.Map;
            }
        };

        struct PlacedCollider {
            Entity Owner;
            Entity Part;
            Vec2f OwnerPosition;
            bool HasTeleported = false;
            uint32_t TeleportsInARow = 0;

            ShapeSource Source;
            TransformComponent World;

            std::vector<uint32_t> Shapes;
        };

        template<typename T>
        void RefreshAll();

        void RemoveGoneColliders();
        void RemoveShapes(PlacedCollider& collider);

        void ReadShapes(Entity entity, PlacedCollider& collider);
        void AddShape(const PlacedCollider& collider, const Collider2D& added, std::vector<PlacedShape2D>& shapes);
        void AddTiles(const PlacedCollider& collider, std::vector<PlacedShape2D>& shapes);
        std::optional<PlacedShape2D> FindOrCreate(const PlacedCollider& collider, const std::string& name, const std::string& tag, const std::vector<PlacedShape2D>& taken);

        static ShapeSource GetSource(Entity entity);

        void Add(const PlacedShape2D& shape);
        void Remove(uint32_t id);

        Scene& m_Scene;

        std::unordered_map<entt::entity, PlacedCollider> m_Colliders;
        std::unordered_map<uint32_t, PlacedShape2D> m_Shapes;

        uint32_t m_LastID = 0;
        uint32_t m_LastSteppedID = 0;

        ShapeGrid2D m_Grid;
    };
}
