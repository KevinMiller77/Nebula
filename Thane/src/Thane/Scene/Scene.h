#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include <entt/entt.hpp>
#include <Graphics/EditorCamera.h>

#include <Graphics/Framebuffer.h>
#include <Graphics/RenderPass.h>

#include <Asset/AssetRef.h>
#include <Core/Ref.h>
#include <Utils/UsedNames.h>


namespace Thane{
    class Entity;
    class Material;
    class PhysicsWorld2D;
    class NativeScript;
    class RememberedEntities;
    struct CameraComponent;

    
    class Scene
    {
    public:
        Scene(RenderPassSpecification sceneRenderSpec);
        ~Scene();

        Entity CreateEntity(const std::string& name = std::string());

        // T(Entity, args...) derives from Entity. Defined in Entity.h
        template<typename T, typename... Args>
        T CreateEntity(const std::string& name, Args&&... args);

        // Also removes its children. Safe to call from a script, even on its own entity
        void RemoveEntity(const Entity entity);
        Entity FindEntity(const GUID& id);
        Entity FindPersistent(const std::string& name);

        bool IsPrimaryCamera(Entity cameraEntity);
        Entity GetPrimaryCamera();
        void SetPrimaryCamera(Entity entity);

        // Scripts and sounds added while playing start on the next update
        void OnPlay();

        void SetPaused(bool isPaused);
        bool IsPaused() const { return m_IsPaused; }

        void OnFixedUpdateRuntime(float dt);
        void OnUpdateRuntime(float ts);
        void OnDrawRuntime();
        void UpdateScriptsAndAnimators(float ts);
        void OnUpdateEditor(float ts, EditorCamera& camera);

        void BeginScene(const Ref<RenderPass>& target, entt::entity mainCamera = entt::null);
        void BeginScene(const Ref<RenderPass>& target, Camera& camera, Mat4f transform);
        void BeginScene(const Ref<RenderPass>& target, Mat4f viewProj);

        void Render(bool screenOverlay = false);

        void EndScene();

        void SubmitEntity(Entity entity, const Mat4f& modelMat = Mat4f(1.0f));

        void OnStop();
        void OnViewportResize(uint32_t width, uint32_t height);
        Vec2f GetViewportSize() { return Vec2f((float)m_ViewportWidth, (float)m_ViewportHeight); }

        template <typename T>
        inline entt::basic_view<entt::entity, entt::exclude_t<>, T> GetView() { return m_Registry.view<T>(); }

        PhysicsWorld2D& GetPhysics() { return *m_Physics; }

        Ref<Framebuffer> GetFrameBuffer() { return m_RenderPass->GetSpecification().TargetFramebuffer; }

        void SetClearColor(const Vec4f& color);

        void AddPostEffect(const AssetRef<Material>& effect);
        void RemovePostEffect(const Ref<Material>& effect);

    private:
        using ScriptsByStart = std::map<uint64_t, NativeScript*>;

        enum class QueuedKind { Sprite, TileLayer, Text };

        struct QueuedDraw {
            int Layer;
            float SortY;

            entt::entity Source;
            Mat4f Model;

            QueuedKind Kind;
            int TileLayer;
        };

        std::vector<Entity> RememberEntities(const std::string& name);
        void StoreEntities();

        Entity CreateEntityAt(entt::entity handle, const std::string& name);
        void DestroyEntityTree(Entity entity);
        void DestroyChildren(Entity parent);

        std::vector<NativeScript*> GetRunningScripts(Entity entity);
        void StartNewScripts();
        void RunScripts(const std::vector<NativeScript*>& scripts, const std::function<void(NativeScript&)>& run);
        void UpdateScripts(const ScriptsByStart& scripts, const std::function<void(NativeScript&)>& update);
        void ListUpdates(NativeScript& script);
        void EndScripts();
        void DestroyScripts(entt::entity entity);
        void OnScriptsAdded(entt::registry& registry, entt::entity entity);
        void OnScriptsRemoved(entt::registry& registry, entt::entity entity);

        void StartNewSounds();

        void MatchWindowSize();
        void FitToViewport(CameraComponent& camera);
        void UpdateCameras(float ts);
        void UpdateMainCamera();

        float SpriteSortY(Entity entity, const Mat4f& modelMat);
        void FlushDrawQueue();
        void DrawSprite(Entity entity, const Mat4f& modelMat);
        void DrawText(Entity entity, const Mat4f& modelMat);
        void DrawTileMapLayer(Entity entity, const Mat4f& modelMat, size_t layerIndex);

        void DrawColliderOutlines();

        void RenderScreenOverlay();
        void PreparePostPasses();
        void RenderPostEffects();

        void UpdateAnimators(float ts);
        void ShowAnimatedSprites();

        std::vector<QueuedDraw> m_DrawQueue;

        entt::registry m_Registry;
        UsedNames m_RootNames;
        Scope<PhysicsWorld2D> m_Physics;
        Scope<RememberedEntities> m_Remembered;

        bool m_Playing = false;
        bool m_IsPaused = false;
        bool m_HasNewScripts = false;
        uint64_t m_LastStartOrder = 0;
        ScriptsByStart m_ScriptsWithUpdate;
        ScriptsByStart m_ScriptsWithFixedUpdate;
        uint32_t m_UpdateChanges = 0;

        uint32_t m_ScriptDepth = 0;
        // Kept until no script is running, because one may have removed itself
        std::vector<Scope<NativeScript>> m_DestroyedScripts;

        uint32_t m_ViewportWidth = 0;
        uint32_t m_ViewportHeight = 0;

        entt::entity m_MainCamera = entt::null;
        Mat4f m_MainCameraTransform = Mat4f(1.0f);

        Ref<RenderPass> m_RenderPass = nullptr;

        std::vector<AssetRef<Material>> m_PostEffects;
        Ref<RenderPass> m_PostPasses[2];
    
        friend class Entity;
        friend struct NativeScriptComponent;
        friend class PhysicsWorld2D;
        friend class RememberedEntities;
        friend class Scenes;
        friend class SceneSerializer;
        friend class NativeScript;
    };
}