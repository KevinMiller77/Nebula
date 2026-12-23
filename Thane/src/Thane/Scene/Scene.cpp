
#include "Scene.h"
#include <algorithm>
#include <limits>
#include <numeric>
#include <string_view>
#include <vector>
#include <Thane.h>

namespace Thane {
    static constexpr char s_DefaultEntityName[] = "Entity";

	static TransformComponent WorldTransform(Entity entity, const Mat4f& modelMat)
	{
		TransformComponent world = entity.GetComponent<TransformComponent>();
		if (entity.HasComponent<RootEntityComponent>())
			return world;

		world.SetTransformation(modelMat * world.GetTransformation());

		return world;
	}

    Scene::Scene(RenderPassSpecification spec)
    {
		m_RenderPass = RenderPass::Create(spec);
		Registry.on_destroy<NativeScriptComponent>().connect<&Scene::OnScriptsRemoved>(*this);
    }

    Scene::~Scene()
    {
		if (m_Playing)
			Scene::OnStop();
    }

    Entity Scene::CreateEntity(const std::string& name)
    {
        Entity entity = Entity(Registry.create(), this);
		entity.AddComponent<TransformComponent>();
		entity.AddComponent<RootEntityComponent>();
		auto& tag = entity.AddComponent<TagComponent>();
		tag.Tag = name.empty() ? s_DefaultEntityName : name;
		return entity;
    }

	Entity Scene::GetPrimaryCamera() 
	{ 
		return { SceneMainCameraEntity, this }; 
	}

	void Scene::SetPrimaryCamera(Entity entity) 
	{ 	
		SceneMainCameraEntity = entity; 
		if (entity.GetID() != entt::null)
		{
			Registry.get<CameraComponent>(entity).Camera.RecalculateProjection();
		}
	}

	void Scene::OnPlay()
	{
		m_Playing = true;

		StartNewScripts();
		StartNewSounds();
	}

	void Scene::OnStop()
	{
		m_Playing = false;

		auto scripted = Registry.view<NativeScriptComponent>();
		for (entt::entity entity : std::vector<entt::entity>(scripted.begin(), scripted.end()))
		{
			if (Registry.valid(entity) && Registry.has<NativeScriptComponent>(entity))
				DestroyScripts(entity);
		}

		Registry.view<AudioSourceComponent>().each([](auto entity, auto& asc)
		{
			asc.Source->Stop();
			asc.HasStarted = false;
		});
	}

	std::vector<ScriptableEntity*> Scene::GetRunningScripts()
	{
		std::vector<ScriptableEntity*> running;
		Registry.view<NativeScriptComponent>().each([&](auto entity, auto& nsc)
		{
			for (NativeScriptComponent::Slot& slot : nsc.Scripts)
			{
				if (slot.Instance)
					running.push_back(slot.Instance);
			}
		});

		return running;
	}

	void Scene::StartNewScripts()
	{
		if (!m_Playing)
			return;

		std::vector<ScriptableEntity*> created;
		Registry.view<NativeScriptComponent>().each([&](auto entity, auto& nsc)
		{
			for (NativeScriptComponent::Slot& slot : nsc.Scripts)
			{
				if (slot.Instance)
					continue;

				slot.Instance = slot.InstantiateScript();
				slot.Instance->AttachedEntity = Entity{ entity, this };
				created.push_back(slot.Instance);
			}
		});

		// Every script exists before any OnCreate, so they can find each other there
		RunScripts(created, [](ScriptableEntity& script) { script.OnCreate(); });
	}

	void Scene::RunScripts(const std::vector<ScriptableEntity*>& scripts, const std::function<void(ScriptableEntity&)>& run)
	{
		auto isDestroyed = [this](const ScriptableEntity* script)
		{
			return std::any_of(m_DestroyedScripts.begin(), m_DestroyedScripts.end(), [script](const auto& destroyed) { return destroyed.get() == script; });
		};

		m_ScriptDepth++;
		for (ScriptableEntity* script : scripts)
		{
			if (!isDestroyed(script))
				run(*script);
		}
		m_ScriptDepth--;

		if (m_ScriptDepth == 0)
			m_DestroyedScripts.clear();
	}

	void Scene::DestroyScripts(entt::entity entity)
	{
		std::vector<ScriptableEntity*> scripts;
		for (NativeScriptComponent::Slot& slot : Registry.get<NativeScriptComponent>(entity).Scripts)
		{
			if (slot.Instance)
				scripts.push_back(slot.Instance);
		}

		// The slots stay filled until the end, so scripts can still find each other in OnDestroy
		RunScripts(scripts, [this](ScriptableEntity& script)
		{
			m_DestroyedScripts.emplace_back(&script);
			script.OnDestroy();
		});

		if (!Registry.valid(entity) || !Registry.has<NativeScriptComponent>(entity))
			return;

		for (NativeScriptComponent::Slot& slot : Registry.get<NativeScriptComponent>(entity).Scripts)
			slot.Instance = nullptr;
	}

	void Scene::OnScriptsRemoved(entt::registry& registry, entt::entity entity)
	{
		DestroyScripts(entity);
	}

	void Scene::StartNewSounds()
	{
		if (!m_Playing)
			return;

		Registry.view<AudioSourceComponent>().each([](auto entity, auto& asc)
		{
			if (asc.HasStarted)
				return;

			asc.HasStarted = true;
			if (asc.PlayOnStart)
				asc.Source->Play();
		});
	}

	void Scene::RemoveEntity(Entity entity)
	{
		if (!entity.IsValid())
			return;

		DestroyEntityTree(entity);
		EvaluateChildren();
	}

	void Scene::DestroyEntityTree(Entity entity)
	{
		if (entity.HasComponent<ParentEntityComponent>())
		{
			std::vector<Entity> children = entity.GetComponent<ParentEntityComponent>().children;
			for (Entity child : children)
			{
				if (child.IsValid())
					DestroyEntityTree(child);
			}
		}

		// First, so OnDestroy can still use the entity's other components
		if (entity.HasComponent<NativeScriptComponent>())
			DestroyScripts(entity);

		if (entity.IsValid())
			Registry.destroy(entity);
	}

	void Scene::BeginScene(const Ref<RenderPass>& target, entt::entity mainCamera)
	{
		Entity camToUse;
		Mat4f transform;

		if (mainCamera == entt::null)
		{

			camToUse = { SceneMainCameraEntity, this };
			transform = SceneCameraTransform;

			if (!camToUse.IsValid())
			{
                LOG_ERR("No main cam\n");
				return;
			}

			auto& camComp = Registry.get<CameraComponent>(camToUse);
			camComp.Camera.RecalculateProjection();
		}
		else
		{
			camToUse = { mainCamera, this };

			auto transfComp = Registry.get<TransformComponent>(camToUse);
			transform = transfComp.GetTransformation();
		}
		
		// Render 2D
		if (Registry.valid(camToUse))
		{
			auto& cam = Registry.get<CameraComponent>(camToUse);
			BeginScene(target, cam.Camera, transform);
		}
	}

	void Scene::BeginScene(const Ref<RenderPass>& target, Camera& camera, Mat4f transform)
	{
		BeginScene(target, camera.GetProjection() * transform.invertMatrix());
	}

	void Scene::BeginScene(const Ref<RenderPass>& target, Mat4f viewProj)
	{
		Renderer::BeginRenderPass(target, true);
		Renderer2D::BeginScene(viewProj, false);
	}
	
	void Scene::Render(bool screenOverlay) {
		auto view = Registry.view<RootEntityComponent>();
		if (!view.empty())
		{
			// The view lists newest first; draw in creation order
			for (auto it = view.rbegin(); it != view.rend(); ++it)
			{
				if (view.get<RootEntityComponent>(*it).ScreenOverlay != screenOverlay)
					continue;

				Entity toSubmit { *it, this };
				SubmitEntity(toSubmit);
			}
		}

		FlushDrawQueue();
	}

	void Scene::EndScene() {
		Renderer2D::EndScene();
		Renderer::EndRenderPass();
	}

	void Scene::SubmitEntity(Entity entity, const Mat4f& modelMat)
	{
		THN_PROFILE_FUNCTION();
		auto tag = entity.GetComponent<TagComponent>();
		auto transform = entity.GetComponent<TransformComponent>();

		bool hasSRC = entity.HasComponent<SpriteRendererComponent>(); 

		// If there is no src, it can't be hidden. If there is, isHidden - entity.src.hidden 
		bool isHidden = hasSRC ? entity.GetComponent<SpriteRendererComponent>().Hidden : false;
		if (hasSRC)
		{
            if (!isHidden)
            {
                auto sprite = entity.GetComponent<SpriteRendererComponent>();
                
                // LOG_DBG("Comp %s, %d\n", entity.GetComponent<TagComponent>().Tag.c_str(), entity.GetID());
                // Mat4f transformMat = transform.GetTransformation() * modelMat;
                switch(sprite.Type)
                {
                    case(SpriteRendererComponent::RenderType::QUAD):
                    {
                        float sortY = sprite.YSort ? SpriteSortY(entity, modelMat) + sprite.SortOffset : std::numeric_limits<float>::max();
                        m_DrawQueue.push_back({ sprite.SortLayer, sortY, entity, modelMat, QueuedKind::Sprite, -1 });
                        break;
                    }
                    case(SpriteRendererComponent::RenderType::LINE):
                    {
                        Renderer2D::DrawLine(transform.LineCoords[0], transform.LineCoords[1], sprite.Color);
                        break;
                    }
                    default:
                    {
                        break;
                    }
                }
            }
		}

		if (entity.HasComponent<TileMapComponent>())
		{
			const auto& layers = entity.GetComponent<TileMapComponent>().Layers;
			for (size_t i = 0; i < layers.size(); i++)
			{
				if (layers[i].Visible)
					m_DrawQueue.push_back({ layers[i].SortLayer, std::numeric_limits<float>::max(), entity, modelMat, QueuedKind::TileLayer, (int)i });
			}
		}

		if (entity.HasComponent<TextComponent>())
		{
			const auto& text = entity.GetComponent<TextComponent>();
			if (!text.Hidden)
				m_DrawQueue.push_back({ text.SortLayer, WorldTransform(entity, modelMat).Translation.Y, entity, modelMat, QueuedKind::Text, -1 });
		}

		if(entity.HasComponent<MeshComponent>()) {
			Ref<Mesh> mesh = entity.GetComponent<MeshComponent>().m_Mesh;
			if (mesh) {
				Renderer::SubmitMesh(mesh, modelMat * transform.GetTransformation());
			}
		}

		if (entity.HasComponent<ParentEntityComponent>() && !isHidden)
		{
			Mat4f newModel = modelMat * transform.GetTransformation();

			auto& children = entity.GetComponent<ParentEntityComponent>().children;
			for (auto child : children)
			{
				Entity toSubmit{ child, this };
				if (!toSubmit.GetComponent<TransformComponent>().InheritScale)
				{
					Mat4f modelDescaled = modelMat * Mat4f::translation(transform.Translation) * Quat(transform.Rotation).AsMat4f();
					SubmitEntity(toSubmit, modelDescaled);
				}
				else
					SubmitEntity(toSubmit, newModel);
			}
		}
	}

	float Scene::SpriteSortY(Entity entity, const Mat4f& modelMat)
	{
		TransformComponent world = WorldTransform(entity, modelMat);

		return world.Translation.Y - world.Scale.Y * 0.5f;
	}

	void Scene::FlushDrawQueue()
	{
		THN_PROFILE_FUNCTION();
		std::stable_sort(m_DrawQueue.begin(), m_DrawQueue.end(), [](const QueuedDraw& a, const QueuedDraw& b) {
			if (a.Layer != b.Layer)
				return a.Layer < b.Layer;

			return a.SortY > b.SortY;
		});

		for (const QueuedDraw& queued : m_DrawQueue)
		{
			Entity entity { queued.Source, this };
			switch (queued.Kind)
			{
				case QueuedKind::Sprite:    DrawSprite(entity, queued.Model); break;
				case QueuedKind::TileLayer: SubmitTileMapLayer(entity, (size_t)queued.TileLayer); break;
				case QueuedKind::Text:      DrawText(entity, queued.Model); break;
			}
		}

		m_DrawQueue.clear();
	}

	void Scene::DrawSprite(Entity entity, const Mat4f& modelMat)
	{
		auto& sprite = entity.GetComponent<SpriteRendererComponent>();
		TransformComponent world = WorldTransform(entity, modelMat);

		Renderer2D::SetMaterial(sprite.Material);
		if (sprite.Texture)
			Renderer2D::DrawQuad(modelMat, (int)entity.GetID(), world.Translation, world.Scale, world.Rotation, sprite.Texture, sprite.TilingFactor, sprite.Color, sprite.FlipX, sprite.FlipY);
		else
			Renderer2D::DrawQuad(modelMat, (int)entity.GetID(), world.Translation, world.Scale, world.Rotation, sprite.Color);
	}

	void Scene::DrawText(Entity entity, const Mat4f& modelMat)
	{
		const auto& text = entity.GetComponent<TextComponent>();
		TransformComponent world = WorldTransform(entity, modelMat);

		TextParams params;
		params.Size = text.Size * world.Scale.Y;
		params.Color = text.Color;
		params.MaxWidth = text.MaxWidth * world.Scale.Y;
		params.Align = text.Align;
		params.RichText = text.RichText;

		Ref<Font> font = text.Font ? text.Font : Font::GetDefault();
		Renderer2D::DrawString(text.Text, font, world.Translation, params, (int)entity.GetID());
	}

	void Scene::RenderScreenOverlay()
	{
		Mat4f windowPointsProj = Mat4f::orthographic(0.0f, (float)ViewportWidth, (float)ViewportHeight, 0.0f, -1.0f, 1.0f);

		Renderer2D::EndScene();
		Renderer2D::BeginScene(windowPointsProj, false);
		Render(true);
	}

	void Scene::SubmitTileMapLayer(Entity entity, size_t layerIndex)
	{
		THN_PROFILE_FUNCTION();
		const auto& map = entity.GetComponent<TileMapComponent>();
		const auto& transform = entity.GetComponent<TransformComponent>();
		if (!map.Tiles)
			return;

		Renderer2D::SetMaterial(nullptr);

		float tileWidth = map.TileSize * transform.Scale.X;
		float tileHeight = map.TileSize * transform.Scale.Y;
		Vec3f tileScale = { tileWidth, tileHeight, 1.0f };
		Vec3f noRotation = { 0.0f, 0.0f, 0.0f };

		const TileMapLayer& layer = map.Layers[layerIndex];

		for (uint32_t y = 0; y < map.Height; y++)
		{
			for (uint32_t x = 0; x < map.Width; x++)
			{
				int32_t tile = layer.Tiles[y * map.Width + x];
				if (tile < 0)
					continue;

				const Ref<Texture2D>& texture = map.Tiles->GetTile((uint32_t)tile);
				if (!texture)
					continue;

				Vec3f position = {
					transform.Translation.X + (x + 0.5f) * tileWidth,
					transform.Translation.Y - (y + 0.5f) * tileHeight,
					transform.Translation.Z
				};
				Renderer2D::DrawQuad(Mat4f(1.0f), (int)entity.GetID(), position, tileScale, noRotation, texture, 1.0f, layer.Tint);
			}
		}
	}

	void Scene::UpdateAnimators(float ts)
	{
		THN_PROFILE_FUNCTION();
		auto view = Registry.view<SpriteAnimatorComponent, SpriteRendererComponent>();
		for (auto entity : view)
		{
			auto [animator, sprite] = view.get<SpriteAnimatorComponent, SpriteRendererComponent>(entity);
			if (!animator.Animator)
				continue;

			animator.Animator->Update(ts);

			Ref<Texture2D> frame = animator.Animator->GetSprite();
			if (frame)
				sprite.Texture = frame;
			sprite.FlipX = animator.Animator->IsFlippedX();
		}
	}

	void Scene::RenderWide(Mat4f transform)
	{
		WideRenderLayer nextLayer = WideRenderLayer();

		auto view = Registry.view<RootEntityComponent>();
		if (!view.empty())
		{
			for (auto entity : view)
			{
				Entity toSubmit { entity, this };

				WideRenderLayer tempWRL = SubmitEntityWide(toSubmit);
				for (auto k : tempWRL.e)
					nextLayer.e.push_back(k);
				for (auto k : tempWRL.t)
					nextLayer.t.push_back(k);
			}
		}

		while (nextLayer.e.size() != 0)
		{
			Entity entity = { nextLayer.e.front(), this } ; nextLayer.e.pop_front();
			Mat4f transf = nextLayer.t.front(); nextLayer.t.pop_front();

			WideRenderLayer tempWRL = SubmitEntityWide(entity, transf);
			for (auto k : tempWRL.e)
				nextLayer.e.push_back(k);
			for (auto k : tempWRL.t)
				nextLayer.t.push_back(k);
		}

	}

	Scene::WideRenderLayer Scene::SubmitEntityWide(Entity entity, const Mat4f& modelMat)
	{
		THN_PROFILE_FUNCTION();
		
		WideRenderLayer out = WideRenderLayer();

		auto transform = entity.GetComponent<TransformComponent>();

		if (entity.HasComponent<SpriteRendererComponent>())
		{
			DrawSprite(entity, modelMat);
		}

		if (entity.HasComponent<ParentEntityComponent>())
		{
			Mat4f newModel = modelMat * transform.GetTransformation();

			auto& children = entity.GetComponent<ParentEntityComponent>().children;
			for (auto child : children)
			{
				Entity toSubmit{ child, this };

				out.e.push_back(toSubmit);
				out.t.push_back(newModel);
			}
		}

		return out;
	}
    
	void Scene::OnFixedUpdateRuntime(float dt)
	{
		THN_PROFILE_FUNCTION();

		StartNewScripts();
		RunScripts(GetRunningScripts(), [dt](ScriptableEntity& script) { script.OnFixedUpdate(dt); });
	}

	void Scene::OnUpdateRuntime(float ts)
    {
		THN_PROFILE_FUNCTION();

		if (!m_RenderPass->GetSpecification().TargetFramebuffer)
			MatchWindowSize();

		// Update scripts
		{
			THN_PROFILE_SCOPE("Update scripts");
			StartNewScripts();
			RunScripts(GetRunningScripts(), [ts](ScriptableEntity& script) { script.OnUpdate(ts); });

			// Entities made in this update are set up before they are first drawn
			StartNewScripts();
			StartNewSounds();
		}

		UpdateAnimators(ts);

		// Update audio
		{
			THN_PROFILE_SCOPE("Update audio");
			auto listeners = Registry.view<TransformComponent, AudioListenerComponent>();
			for (auto entity : listeners)
			{
				auto [transform, listener] = listeners.get<TransformComponent, AudioListenerComponent>(entity);
				if (!listener.IsActiveListener)
					continue;

				Quat rotation = Quat(transform.Rotation);
				Audio::SetListener(transform.Translation, rotation.GetForwardVec(), rotation.GetUpVec());
				break;
			}

			auto sources = Registry.view<TransformComponent, AudioSourceComponent>();
			for (auto entity : sources)
			{
				auto [transform, source] = sources.get<TransformComponent, AudioSourceComponent>(entity);
				source.Source->SetPosition(transform.Translation);
			}
		}
	
		// Check for a new main camera in the scene
		auto view = Registry.view<TransformComponent, CameraComponent>();
		
		if (SceneMainCameraEntity == entt::null)
		{
			for (auto entity : view)
			{
				auto& transform = view.get<TransformComponent>(entity);
                auto& camera = view.get<CameraComponent>(entity);

				camera.Camera.WantsMainCamera(false);
				camera.Camera.RecalculateProjection();
				SceneMainCameraEntity = entity;
				SceneCameraTransform = transform.GetTransformation();

				break;
			}
		}

        // Get Main Camera information for renderer
		for (auto entity : view)
		{
			auto& transform = view.get<TransformComponent>(entity);
            auto& camera = view.get<CameraComponent>(entity);
			
			if (camera.Camera.WantsMainCamera())
			{
				LOG_INF("Entity %d wanted camera\n", (uint32_t)entity);
				camera.Camera.WantsMainCamera(false);
				camera.Camera.RecalculateProjection();
				SceneMainCameraEntity = entity;
			}

			if (SceneMainCameraEntity == entity)
			{
				SceneCameraTransform = transform.GetTransformation();
			}	
		}

		EvaluateChildren();

		if (!Registry.valid(SceneMainCameraEntity) || !Registry.has<CameraComponent>(SceneMainCameraEntity))
			return;

		PreparePostPasses();
		bool drawsPostEffects = !m_PostEffects.empty() && m_PostPasses[0];

		BeginScene(drawsPostEffects ? m_PostPasses[0] : m_RenderPass);
		Render();
		if (!drawsPostEffects)
			RenderScreenOverlay();
		EndScene();

		RenderPostEffects();
    }

	void Scene::AddPostEffect(const Ref<Material>& effect)
	{
		m_PostEffects.push_back(effect);
	}

	void Scene::RemovePostEffect(const Ref<Material>& effect)
	{
		m_PostEffects.erase(std::remove(m_PostEffects.begin(), m_PostEffects.end(), effect), m_PostEffects.end());
	}

	void Scene::PreparePostPasses()
	{
		if (m_PostEffects.empty() || ViewportWidth == 0 || ViewportHeight == 0)
			return;

		uint32_t needed = m_PostEffects.size() > 1 ? 2 : 1;
		for (uint32_t i = 0; i < needed; i++)
		{
			if (!m_PostPasses[i])
			{
				FramebufferSpecification fbSpec;
				fbSpec.Width = ViewportWidth;
				fbSpec.Height = ViewportHeight;
				fbSpec.Attachments = { FramebufferTextureFormat::RGBA8 };
				fbSpec.ClearColor = m_RenderPass->GetSpecification().ClearColor;

				RenderPassSpecification passSpec;
				passSpec.TargetFramebuffer = Framebuffer::Create(fbSpec);
				m_PostPasses[i] = RenderPass::Create(passSpec);
				continue;
			}

			Ref<Framebuffer> fb = m_PostPasses[i]->GetSpecification().TargetFramebuffer;
			if (fb->GetSpecification().Width != ViewportWidth || fb->GetSpecification().Height != ViewportHeight)
				fb->Resize(ViewportWidth, ViewportHeight);
		}
	}

	void Scene::RenderPostEffects()
	{
		if (m_PostEffects.empty() || !m_PostPasses[0])
			return;

		Vec3f position = { 0.0f, 0.0f, 0.0f };
		Vec3f fullScreen = { 2.0f, 2.0f, 1.0f };
		Vec3f rotation = { 0.0f, 0.0f, 0.0f };

		for (size_t i = 0; i < m_PostEffects.size(); i++)
		{
			bool last = i + 1 == m_PostEffects.size();
			Ref<Texture2D> source = m_PostPasses[i % 2]->GetSpecification().TargetFramebuffer->GetColorTexture();

			Renderer::BeginRenderPass(last ? m_RenderPass : m_PostPasses[(i + 1) % 2], true);
			Renderer2D::BeginScene(Mat4f(1.0f), false);
			Renderer2D::SetMaterial(m_PostEffects[i]);
			Renderer2D::DrawQuad(Mat4f(1.0f), -1, position, fullScreen, rotation, source);
			if (last)
				RenderScreenOverlay();
			Renderer2D::EndScene();
			Renderer::EndRenderPass();
		}
	}

	void Scene::EvaluateChildren()
	{
		auto parentsView = Registry.view<ParentEntityComponent>();
		for (auto parentEntity : parentsView)
		{
			auto& children = parentsView.get<ParentEntityComponent>(parentEntity).children;
			children.erase(std::remove_if(children.begin(), children.end(), [](Entity child) { return !child.IsValid(); }), children.end());
		}
	}

	void Scene::OnUpdateEditor(float ts, EditorCamera& camera)
    {
		THN_PROFILE_FUNCTION();
		Mat4f vp = camera.GetViewProjection();
		Renderer2D::BeginScene(vp, false);

        
		auto view = Registry.view<RootEntityComponent>();
		if (!view.empty())
		{
			for (auto entity : view)
			{
				Entity toSubmit { entity, this };
				SubmitEntity(toSubmit);
			}
		}

		FlushDrawQueue();

		Renderer2D::EndScene();
    }

	void Scene::MatchWindowSize()
	{
		Ref<Window> window = Application::Get()->GetWindow();
		uint32_t width = window->GetWidth();
		uint32_t height = window->GetHeight();
		if (width == 0 || height == 0)
			return;

		if (width != ViewportWidth || height != ViewportHeight)
			OnViewportResize(width, height);
	}

    void Scene::OnViewportResize(uint32_t width, uint32_t height)
    {
        ViewportWidth = width;
		ViewportHeight = height;

		// Resize our non-FixedAspectRatio cameras
		auto view = Registry.view<CameraComponent>();
		for (auto entity : view)
		{
			auto& cameraComponent = view.get<CameraComponent>(entity);
			if (!cameraComponent.FixedAspectRatio)
			{
				cameraComponent.Camera.SetViewportSize(width, height);
			}
		}
    }

	bool Scene::IsPrimaryCamera(Entity cameraEntity)
	{
		if (!cameraEntity.HasComponent<CameraComponent>()) 
		{
			return false;
		}
		
		auto camera = cameraEntity.GetComponent<CameraComponent>();

		return SceneMainCameraEntity == cameraEntity;
	}

}