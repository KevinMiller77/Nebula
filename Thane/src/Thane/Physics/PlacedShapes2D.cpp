#include "PlacedShapes2D.h"

#include <algorithm>
#include <optional>
#include <set>

#include <Physics/CollisionTags.h>
#include <Utils/Logging.h>

namespace Thane {
    static constexpr uint32_t s_SuspiciousTeleports = 60;

    static bool IsSamePlace(const TransformComponent& first, const TransformComponent& second) {
        return first.Translation == second.Translation && first.Rotation == second.Rotation && first.Scale == second.Scale;
    }

    static const char* GetName(Entity entity) {
        return entity.GetComponent<TagComponent>().Tag.c_str();
    }

    static void ReportMissingPicture(Entity entity) {
        if (entity.HasComponent<SpriteColliderComponent>() && !(entity.HasComponent<SpriteRendererComponent>() && entity.GetComponent<SpriteRendererComponent>().Sprite.Get()))
            LOG_WRN("[Physics] %s has a sprite collider but shows no sprite\n", GetName(entity));

        if (entity.HasComponent<TileMapColliderComponent>() && !(entity.HasComponent<TileMapComponent>() && entity.GetComponent<TileMapComponent>().Map.Get()))
            LOG_WRN("[Physics] %s has a tile map collider but no map\n", GetName(entity));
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

    static bool HasCollider(Entity entity) {
        return entity.HasComponent<ColliderComponent2D>() || entity.HasComponent<SpriteColliderComponent>() || entity.HasComponent<TileMapColliderComponent>();
    }

    void PlacedShapes2D::Refresh() {
        RemoveGoneColliders();

        RefreshAll<ColliderComponent2D>();
        RefreshAll<SpriteColliderComponent>();
        RefreshAll<TileMapColliderComponent>();
    }

    template<typename T>
    void PlacedShapes2D::RefreshAll() {
        auto colliders = m_Scene.GetView<T>();
        for (auto entity = colliders.rbegin(); entity != colliders.rend(); ++entity)
            RefreshCollider({ *entity, &m_Scene });
    }

    void PlacedShapes2D::FinishStep() {
        for (auto& [entity, collider] : m_Colliders) {
            collider.TeleportsInARow = collider.HasTeleported && !IsMoving(collider.Owner) ? collider.TeleportsInARow + 1 : 0;
            collider.HasTeleported = false;

            if (collider.TeleportsInARow == s_SuspiciousTeleports)
                LOG_WRN("[Physics] %s is moved by a script every step. Give it a mover, or it only teleports and stops for nothing\n", GetName(collider.Owner));
        }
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
        std::sort(moving.begin(), moving.end());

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
            Entity entity(collider->first, &m_Scene);
            if (HasCollider(entity)) {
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
            collider = { owner, entity };
            ReportMissingPicture(entity);
        }

        Vec3f position = owner == entity ? world.Translation : owner.GetComponent<TransformComponent>().Translation;
        collider.HasTeleported = collider.HasTeleported || collider.OwnerPosition != Vec2f(position.X, position.Y);
        collider.OwnerPosition = { position.X, position.Y };

        ShapeSource source = GetSource(entity);
        bool hasSameShapes = collider.Source == source;
        if (hasSameShapes && IsSamePlace(collider.World, world))
            return;

        collider.World = world;
        if (!hasSameShapes) {
            collider.Source = source;
            ReadShapes(entity, collider);
            return;
        }

        for (uint32_t id : collider.Shapes) {
            PlacedShape2D& shape = m_Shapes.at(id);
            AABB2D before = shape.Bounds;
            shape.Place(world);
            m_Grid.Move(id, before, shape.Bounds);
        }
    }

    PlacedShapes2D::ShapeSource PlacedShapes2D::GetSource(Entity entity) {
        ShapeSource source;
        if (entity.HasComponent<ColliderComponent2D>())
            source.ColliderVersion = entity.GetComponent<ColliderComponent2D>().GetVersion();

        if (entity.HasComponent<SpriteColliderComponent>() && entity.GetComponent<SpriteColliderComponent>().Enabled && entity.HasComponent<SpriteRendererComponent>()) {
            const auto& shown = entity.GetComponent<SpriteRendererComponent>();
            source.Picture = shown.Sprite.Get();
            source.FlipX = shown.FlipX;
            source.FlipY = shown.FlipY;
        }

        if (entity.HasComponent<TileMapColliderComponent>() && entity.GetComponent<TileMapColliderComponent>().Enabled && entity.HasComponent<TileMapComponent>())
            source.Map = entity.GetComponent<TileMapComponent>().Map.Get();

        return source;
    }

    static Collider2D GetInWorldUnits(const Collider2D& drawn, const Sprite& sprite, bool flipX, bool flipY) {
        Collider2D collider = drawn;
        collider.Shape.Radius /= sprite.GetPixelsPerUnit();
        for (Vec2f& point : collider.Shape.Points)
            point = sprite.GetPixelFromPivot(point, flipX, flipY);

        return collider;
    }

    void PlacedShapes2D::ReadShapes(Entity entity, PlacedCollider& collider) {
        std::vector<PlacedShape2D> shapes;
        if (entity.HasComponent<ColliderComponent2D>()) {
            for (const Collider2D& own : entity.GetComponent<ColliderComponent2D>().GetColliders())
                AddShape(collider, own, shapes);
        }

        const ShapeSource& source = collider.Source;
        if (source.Picture) {
            for (const Collider2D& drawn : source.Picture->GetColliders())
                AddShape(collider, GetInWorldUnits(drawn, *source.Picture, source.FlipX, source.FlipY), shapes);
        }

        if (source.Map && source.Map->GetTileSet())
            AddTiles(collider, shapes);

        RemoveShapes(collider);
        for (const PlacedShape2D& shape : shapes) {
            Add(shape);
            collider.Shapes.push_back(shape.ID);
        }
    }

    void PlacedShapes2D::AddShape(const PlacedCollider& collider, const Collider2D& added, std::vector<PlacedShape2D>& shapes) {
        if (!added.Enabled)
            return;

        std::optional<PlacedShape2D> shape = FindOrCreate(collider, added.Name, added.Tag, shapes);
        if (!shape)
            return;

        shape->Tiles = nullptr;
        shape->LocalPieces = ConvexShape2D::Split(added.Shape);
        shape->Place(collider.World);
        shapes.push_back(*shape);
    }

    void PlacedShapes2D::AddTiles(const PlacedCollider& collider, std::vector<PlacedShape2D>& shapes) {
        const Ref<TileMap>& map = collider.Source.Map;

        std::set<std::string> tags;
        for (uint32_t tile : map->GetTileSet()->GetTilesWithColliders()) {
            for (const Collider2D& drawn : map->GetTileSet()->GetColliders(tile)) {
                if (drawn.Enabled)
                    tags.insert(drawn.Tag);
            }
        }

        for (const std::string& tag : tags) {
            std::optional<PlacedShape2D> shape = FindOrCreate(collider, tag, tag, shapes);
            if (!shape)
                continue;

            shape->Tiles = CreateRef<TileShapes2D>(map, tag);
            shape->Place(collider.World);
            shapes.push_back(*shape);
        }
    }

    std::optional<PlacedShape2D> PlacedShapes2D::FindOrCreate(const PlacedCollider& collider, const std::string& name, const std::string& tag, const std::vector<PlacedShape2D>& taken) {
        std::optional<uint32_t> index = CollisionTags::GetCurrent().FindOrReport(tag, collider.Part.GetComponent<TagComponent>().Tag);
        if (!index)
            return std::nullopt;

        for (uint32_t id : collider.Shapes) {
            const PlacedShape2D& existing = m_Shapes.at(id);
            bool isTaken = std::any_of(taken.begin(), taken.end(), [&](const PlacedShape2D& shape) { return shape.ID == id; });
            if (existing.Name == name && existing.Tag == *index && !isTaken)
                return existing;
        }

        PlacedShape2D shape;
        shape.ID = ++m_LastID;
        shape.Owner = collider.Owner;
        shape.Part = collider.Part;
        shape.Name = name;
        shape.Tag = *index;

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
