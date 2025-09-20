#include <Nebula.h>

using namespace Nebula;

class PlayerController : public ScriptableEntity
{
protected:
    void OnUpdate(float ts) override
    {
        auto& transform = GetComponent<TransformComponent>();

        float move = 0.0f;
        if (Input::IsKeyPressed(KeyCode::A) || Input::IsKeyPressed(KeyCode::Left))  move -= 1.0f;
        if (Input::IsKeyPressed(KeyCode::D) || Input::IsKeyPressed(KeyCode::Right)) move += 1.0f;
        transform.Translation.X += move * m_RunSpeed * ts;

        bool grounded = transform.Translation.Y <= m_GroundY;
        if (grounded && Input::IsKeyPressed(KeyCode::Space))
            m_VelocityY = m_JumpSpeed;

        m_VelocityY -= m_Gravity * ts;
        transform.Translation.Y += m_VelocityY * ts;

        if (transform.Translation.Y < m_GroundY)
        {
            transform.Translation.Y = m_GroundY;
            m_VelocityY = 0.0f;
        }
    }

private:
    float m_RunSpeed = 6.0f;
    float m_JumpSpeed = 9.0f;
    float m_Gravity = 25.0f;
    float m_GroundY = -2.5f;
    float m_VelocityY = 0.0f;
};

class GameLayer : public Layer
{
public:
    GameLayer() : Layer("GameLayer") {}

    void OnAttach() override
    {
        FramebufferSpecification fbSpec;
        fbSpec.Attachments = { FramebufferTextureFormat::RGBA8,
                               FramebufferTextureFormat::RED_INT,
                               FramebufferTextureFormat::Depth };
        fbSpec.Width = 1280;
        fbSpec.Height = 720;
        fbSpec.ClearColor = { 0.53f, 0.75f, 0.92f, 1.0f };

        RenderPassSpecification passSpec;
        passSpec.TargetFramebuffer = Framebuffer::Create(fbSpec);
        m_Scene = CreateRef<Scene>(passSpec);

        Entity camera = m_Scene->CreateEntity("Camera");
        camera.AddComponent<RootEntityComponent>();
        auto& cc = camera.AddComponent<CameraComponent>();
        cc.Camera.SetProjectionType(SceneCamera::ProjectionType::Orthographic);
        cc.Camera.SetOrthographic(10.0f, -1.0f, 1.0f);

        Entity ground = m_Scene->CreateEntity("Ground");
        ground.AddComponent<RootEntityComponent>();
        auto& groundTransform = ground.GetComponent<TransformComponent>();
        groundTransform.Translation = { 0.0f, -4.0f, 0.0f };
        groundTransform.Scale = { 40.0f, 2.0f, 1.0f };
        ground.AddComponent<SpriteRendererComponent>().Color = { 0.22f, 0.45f, 0.2f, 1.0f };

        Entity player = m_Scene->CreateEntity("Player");
        player.AddComponent<RootEntityComponent>();
        player.GetComponent<TransformComponent>().Translation = { 0.0f, -2.5f, 0.0f };
        player.AddComponent<SpriteRendererComponent>().Color = { 0.85f, 0.55f, 0.2f, 1.0f };
        player.AddComponent<NativeScriptComponent>().Bind<PlayerController>();

        m_Scene->OnPlay();
    }

    void OnDetach() override
    {
        m_Scene->OnStop();
    }

    void OnUpdate(float ts) override
    {
        Ref<Framebuffer> framebuffer = m_Scene->GetFrameBuffer();
        float scale = ImGui::GetIO().DisplayFramebufferScale.x;
        uint32_t width = (uint32_t)(m_ViewSize.X * scale);
        uint32_t height = (uint32_t)(m_ViewSize.Y * scale);
        const auto& spec = framebuffer->GetSpecification();
        if (width > 0 && height > 0 && (spec.Width != width || spec.Height != height))
        {
            framebuffer->Resize(width, height);
            m_Scene->OnViewportResize(width, height);
        }

        m_Scene->OnUpdateRuntime(ts);
    }

    void OnImGuiRender() override
    {
        ImGuiViewport* viewport = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(viewport->WorkPos);
        ImGui::SetNextWindowSize(viewport->WorkSize);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
        ImGui::Begin("Game", nullptr,
                     ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoSavedSettings);

        ImVec2 avail = ImGui::GetContentRegionAvail();
        m_ViewSize = { avail.x, avail.y };
        void* texture = m_Scene->GetFrameBuffer()->GetColorAttachmentsRendererID()[0];
        ImGui::Image(texture, avail, ImVec2(0, 0), ImVec2(1, 1));

        ImGui::End();
        ImGui::PopStyleVar(2);
    }

private:
    Ref<Scene> m_Scene;
    Vec2f m_ViewSize = { 0.0f, 0.0f };
};

class CallOfTheForest : public Application
{
public:
    CallOfTheForest() : Application(this, WindowInfo("Call of the Forest", 1280, 720))
    {
        PushLayer(CreateRef<GameLayer>());
    }
};

Nebula::Application* CreateApplication()
{
    return new CallOfTheForest();
}
