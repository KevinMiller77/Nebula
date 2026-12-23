
#include "Scene.h"
#include <algorithm>
#include <limits>
#include <numeric>
#include <string_view>
#include <vector>
#include <Nebula.h>

namespace Nebula{
    Scene::Scene(RenderPassSpecification spec)
    {
		m_RenderPass = RenderPass::Create(spec);
    }
    Scene::~Scene()
    {
    }

    Entity Scene::CreateEntity(const std::string& name)
    {
        Entity entity = Entity(Registry.create(), this);
		entity.AddComponent<TransformComponent>();
		entity.AddComponent<RootEntityComponent>();
		auto& tag = entity.AddComponent<TagComponent>();
		tag.Tag = name.empty() ? "Entity" : name;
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
		for (ScriptableEntity* script : created)
			script->OnCreate();

		Registry.view<AudioSourceComponent>().each([](auto entity, auto& asc)
		{
			if (asc.PlayOnStart)
				asc.Source->Play();
		});
	}

	
	void Scene::OnStop()
	{
		Registry.view<NativeScriptComponent>().each([=](auto entity, auto& nsc)
		{
			for (NativeScriptComponent::Slot& slot : nsc.Scripts)
			{
				if (!slot.Instance)
					continue;

				slot.Instance->OnDestroy();
				delete slot.Instance;
				slot.Instance = nullptr;
			}
		});

		Registry.view<AudioSourceComponent>().each([](auto entity, auto& asc)
		{
			asc.Source->Stop();
		});
	}
	
	void Scene::RemoveEntity(Entity entity)
	{
		if (entity.IsValid())
		{
			if (entity.HasComponent<ParentEntityComponent>())
			{
				auto& pec = entity.GetComponent<ParentEntityComponent>();
				for (Entity ent : pec.children)
				{
					if (ent.IsValid())
					{
						RemoveEntity(ent);
					}
				}
				pec.children.clear();
			}
			Registry.destroy(entity);

			EvaluateChildren();
		}
	}

	void Scene::BeginScene(entt::entity mainCamera)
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
			BeginScene(cam.Camera, transform);
		}
	}

	void Scene::BeginScene(Camera& camera, Mat4f transform)
	{
		BeginScene(camera.GetProjection() * transform.invertMatrix());
	}

	void Scene::BeginScene(Mat4f viewProj)
	{
		Renderer::BeginRenderPass(m_WorldPass ? m_WorldPass : m_RenderPass, true);
		Renderer2D::BeginScene(viewProj, false);
	}
	
	void Scene::Render() {
		auto view = Registry.view<RootEntityComponent>();
		if (!view.empty())
		{
			// The view lists newest first; draw in creation order
			for (auto it = view.rbegin(); it != view.rend(); ++it)
			{
				Entity toSubmit { *it, this };
				SubmitEntity(toSubmit);
			}
		}

		FlushSprites();
	}

	void Scene::EndScene() {
		Renderer2D::EndScene();
		Renderer::EndRenderPass();
	}

	void Scene::SubmitEntity(Entity entity, const Mat4f& modelMat)
	{
		NEB_PROFILE_FUNCTION();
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
                        m_SpriteQueue.push_back({ sprite.SortLayer, sortY, entity, modelMat, -1 });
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
					m_SpriteQueue.push_back({ layers[i].SortLayer, std::numeric_limits<float>::max(), entity, modelMat, (int)i });
			}
		}

		if(entity.HasComponent<MeshComponent>()) {
			Ref<Mesh> mesh = entity.GetComponent<MeshComponent>().m_Mesh;
			if (mesh) {
				Renderer::SubmitMesh(mesh, transform.GetTransformation());
			}
		}

		if (entity.HasComponent<ParentEntityComponent>() && !isHidden)
		{
			Mat4f newModel = transform.GetTransformation() * modelMat;

			auto& children = entity.GetComponent<ParentEntityComponent>().children;
			for (auto child : children)
			{
				Entity toSubmit{ child, this };
				if (!toSubmit.GetComponent<TransformComponent>().InheritScale)
				{
					Vec3f pos, rot, scale;
					DecomposeTransform(transform.GetTransformation(), pos, rot, scale);
					if (scale.IsNonzero()) scale = 1.0f / scale;

					Mat4f invScale = modelMat * Mat4f::scale(scale);
					Mat4f modelDescaled = transform.GetTransformation() * invScale;
					SubmitEntity(toSubmit, modelDescaled);
				}
				else
					SubmitEntity(toSubmit, newModel);
			}
		}
	}

	// The sprite's bottom edge in world space: where it touches the ground in a top-down view
	float Scene::SpriteSortY(Entity entity, const Mat4f& modelMat)
	{
		const auto& transform = entity.GetComponent<TransformComponent>();
		if (entity.HasComponent<RootEntityComponent>())
			return transform.Translation.Y - transform.Scale.Y * 0.5f;

		Vec3f position, rotation, scale;
		DecomposeTransform(transform.GetTransformation() * modelMat, position, rotation, scale);

		return position.Y - scale.Y * 0.5f;
	}

	void Scene::FlushSprites()
	{
		NEB_PROFILE_FUNCTION();
		std::stable_sort(m_SpriteQueue.begin(), m_SpriteQueue.end(), [](const QueuedSprite& a, const QueuedSprite& b) {
			if (a.Layer != b.Layer)
				return a.Layer < b.Layer;

			return a.SortY > b.SortY;
		});

		for (const QueuedSprite& queued : m_SpriteQueue)
		{
			Entity entity { queued.Source, this };
			if (queued.TileLayer >= 0)
				SubmitTileMapLayer(entity, (size_t)queued.TileLayer);
			else
				DrawSprite(entity, queued.Model);
		}

		m_SpriteQueue.clear();
	}

	void Scene::DrawSprite(Entity entity, const Mat4f& modelMat)
	{
		auto& transform = entity.GetComponent<TransformComponent>();
		auto& sprite = entity.GetComponent<SpriteRendererComponent>();

		Renderer2D::SetMaterial(sprite.Material);
		if (sprite.Texture)
			Renderer2D::DrawQuad(modelMat, (int)entity.GetID(), transform.Translation, transform.Scale, transform.Rotation, sprite.Texture, sprite.TilingFactor, sprite.Color, sprite.FlipX, sprite.FlipY);
		else
			Renderer2D::DrawQuad(modelMat, (int)entity.GetID(), transform.Translation, transform.Scale, transform.Rotation, sprite.Color);
	}

	void Scene::SubmitTileMapLayer(Entity entity, size_t layerIndex)
	{
		NEB_PROFILE_FUNCTION();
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
		NEB_PROFILE_FUNCTION();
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
		NEB_PROFILE_FUNCTION();
		
		WideRenderLayer out = WideRenderLayer();

		auto transform = entity.GetComponent<TransformComponent>();

		if (entity.HasComponent<SpriteRendererComponent>())
		{
			auto sprite = entity.GetComponent<SpriteRendererComponent>();
			Renderer2D::SetMaterial(sprite.Material);
			if (sprite.Texture)
			{
				Renderer2D::DrawQuad(modelMat, (int)entity.GetID(), transform.Translation, transform.Scale, transform.Rotation, sprite.Texture, sprite.TilingFactor, sprite.Color);
			}
			else
			{
				Renderer2D::DrawQuad(modelMat, (int)entity.GetID(), transform.Translation, transform.Scale, transform.Rotation, sprite.Color);
			}
		}

		if (entity.HasComponent<ParentEntityComponent>())
		{
			Mat4f newModel = transform.GetTransformation() * modelMat;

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
		NEB_PROFILE_FUNCTION();

		Registry.view<NativeScriptComponent>().each([=](auto entity, auto& nsc)
		{
			for (NativeScriptComponent::Slot& slot : nsc.Scripts)
			{
				if (slot.Instance)
					slot.Instance->OnFixedUpdate(dt);
			}
		});
	}

	void Scene::OnUpdateRuntime(float ts)
    {
		NEB_PROFILE_FUNCTION();

		// Update scripts
		{
			NEB_PROFILE_SCOPE("Update scripts");
			Registry.view<NativeScriptComponent>().each([=](auto entity, auto& nsc)
			{
				for (NativeScriptComponent::Slot& slot : nsc.Scripts)
				{
					if (slot.Instance)
						slot.Instance->OnUpdate(ts);
				}
			});
		}

		UpdateAnimators(ts);

		// Update audio
		{
			NEB_PROFILE_SCOPE("Update audio");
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
		m_WorldPass = m_PostEffects.empty() ? nullptr : m_PostPasses[0];

		BeginScene();
		Render();
		EndScene();

		m_WorldPass = nullptr;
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

	// Ping-pongs between the two offscreen passes; the last effect draws into the scene's own pass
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
			Renderer2D::EndScene();
			Renderer::EndRenderPass();
		}
	}

	void Scene::EvaluateChildren()
	{

		auto parentsView = Registry.view<ParentEntityComponent>();

		for (auto& parentComp : parentsView)
		{
			auto& parent = parentsView.get<ParentEntityComponent>(parentComp);
			std::vector<int> stale;

			auto& children = parent.children;
			for (int i = 0; i < children.size(); i++)
			{
				auto child = children[i];
				if (!child.IsValid())
				{
					stale.push_back(i);
				}
			}

			for (int idx : stale)
			{
				children.erase(children.begin() + idx);
			}
		}

	}
	void Scene::OnUpdateEditor(float ts, EditorCamera& camera)
    {
		NEB_PROFILE_FUNCTION();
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

		FlushSprites();

		Renderer2D::EndScene();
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