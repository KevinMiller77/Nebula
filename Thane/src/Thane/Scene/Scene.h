#pragma once

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include <entt/entt.hpp>
#include <Graphics/EditorCamera.h>

#include <Graphics/Framebuffer.h>
#include <Graphics/RenderPass.h>

#include <Core/Ref.h>
#include <deque>


namespace Thane{
    class Entity;
    class Material;
    class ScriptableEntity;


    enum class SceneStatus
    {
        NOT_STARTED = 0,
        PLAYING = 1,
        PAUSED = 2,
    };
    
    class Scene
    {
    public:
        Scene(RenderPassSpecification sceneRenderSpec);
        virtual ~Scene();

        virtual Entity CreateEntity( const std::string& name = std::string());

        // T(Entity, args...) derives from Entity. Defined in Entity.h
        template<typename T, typename... Args>
        T CreateEntity(const std::string& name, Args&&... args);

        // Also removes its children. Safe to call from a script, even on its own entity
        virtual void RemoveEntity(const Entity entity);
        virtual bool IsPrimaryCamera(Entity cameraEntity);
        virtual Entity GetPrimaryCamera();
        virtual void SetPrimaryCamera(Entity entity);

        // Scripts and sounds added while playing start on the next update
        virtual void OnPlay();

        // Returns only if there was an error and stop should be issued
        virtual void OnFixedUpdateRuntime(float dt);
        virtual void OnUpdateRuntime(float ts);
        virtual void OnUpdateEditor(float ts, EditorCamera& camera);

        // Currently Unused
        void OnPhysicsUpdate(float ts) {}
        void EvaluateChildren();

        void BeginScene(const Ref<RenderPass>& target, entt::entity mainCamera = entt::null);
        void BeginScene(const Ref<RenderPass>& target, Camera& camera, Mat4f transform);
        void BeginScene(const Ref<RenderPass>& target, Mat4f viewProj);

        virtual void Render(bool screenOverlay = false);

        void EndScene();

        virtual void SubmitEntity(Entity entity, const Mat4f& modelMat = Mat4f(1.0f));

        struct WideRenderLayer
        {
            std::deque<entt::entity> e = std::deque<entt::entity>();
            std::deque<Mat4f> t = std::deque<Mat4f>();
        };

        // TODO: Remove
        virtual void RenderWide(Mat4f transform);
        virtual WideRenderLayer SubmitEntityWide(Entity entity, const Mat4f& modelMat = Mat4f(1.0f));
        //

        virtual void OnStop();
        virtual void OnViewportResize(uint32_t width, uint32_t height);
        virtual Vec2f GetViewportSize() { return Vec2f((float)ViewportWidth, (float)ViewportHeight); }

        virtual std::string GetFilePath() { return AssociatedFilePath; }
        virtual void SetFilePath(std::string path) { AssociatedFilePath = path; }

        template <typename T>
        inline entt::basic_view<entt::entity, entt::exclude_t<>, T> GetView() { return Registry.view<T>(); }

        Ref<Framebuffer> GetFrameBuffer() { return m_RenderPass->GetSpecification().TargetFramebuffer; }

        void AddPostEffect(const Ref<Material>& effect);
        void RemovePostEffect(const Ref<Material>& effect);

    private:
        enum class QueuedKind { Sprite, TileLayer, Text };

        struct QueuedDraw {
            int Layer;
            float SortY;

            entt::entity Source;
            Mat4f Model;

            QueuedKind Kind;
            int TileLayer;
        };

        void DestroyEntityTree(Entity entity);

        std::vector<ScriptableEntity*> GetRunningScripts();
        void StartNewScripts();
        void RunScripts(const std::vector<ScriptableEntity*>& scripts, const std::function<void(ScriptableEntity&)>& run);
        void DestroyScripts(entt::entity entity);
        void OnScriptsRemoved(entt::registry& registry, entt::entity entity);

        void StartNewSounds();

        void MatchWindowSize();
        void UpdateMainCamera();

        float SpriteSortY(Entity entity, const Mat4f& modelMat);
        void FlushDrawQueue();
        void DrawSprite(Entity entity, const Mat4f& modelMat);
        void DrawText(Entity entity, const Mat4f& modelMat);
        void DrawTileMapLayer(Entity entity, const Mat4f& modelMat, size_t layerIndex);

        void RenderScreenOverlay();
        void PreparePostPasses();
        void RenderPostEffects();

        void UpdateAnimators(float ts);

        std::vector<QueuedDraw> m_DrawQueue;

        entt::registry Registry;
        std::string AssociatedFilePath = std::string();

        bool m_Playing = false;
        uint32_t m_ScriptDepth = 0;
        // Kept until no script is running, because one may have removed itself
        std::vector<std::unique_ptr<ScriptableEntity>> m_DestroyedScripts;

        uint32_t ViewportWidth = 0;
        uint32_t ViewportHeight = 0;

        entt::entity SceneMainCameraEntity = entt::null;
        Mat4f SceneCameraTransform = Mat4f(1.0f);

        Ref<RenderPass> m_RenderPass = nullptr;

        std::vector<Ref<Material>> m_PostEffects;
        Ref<RenderPass> m_PostPasses[2];
    
        friend class Entity;
        friend class SceneSerializer;
		friend class SceneHierarchyPanel;
    };
}