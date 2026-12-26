
#include "Scene.h"
#include <algorithm>
#include <limits>
#include <numeric>
#include <string_view>
#include <utility>
#include <vector>

#include <Core/Application.h>
#include <Debugging/Instrumentor.h>
#include <Debugging/ShapeOutlines.h>
#include <Events/EventListener.h>
#include <Graphics/Renderer.h>
#include <Graphics/Renderer2D.h>
#include <Physics/PhysicsWorld2D.h>
#include <Scene/Components.h>
#include <Scene/Entity.h>
#include <Scene/RememberedEntities.h>

namespace Thane {
	static TransformComponent WorldTransform(Entity entity, const Mat4f& modelMat)
	{
		TransformComponent world = entity.GetScene()->GetPhysics().GetDrawnLocal(entity);
		if (entity.HasComponent<RootEntityComponent>())
			return world;

		world.SetTransformation(modelMat * world.GetTransformation());

		return world;
	}

    Scene::Scene(RenderPassSpecification spec)
		: m_Physics(CreateScope<PhysicsWorld2D>(*this))
    {
		m_RenderPass = RenderPass::Create(spec);
		m_Registry.on_construct<NativeScriptComponent>().connect<&Scene::OnScriptsAdded>(*this);
		m_Registry.on_destroy<NativeScriptComponent>().connect<&Scene::OnScriptsRemoved>(*this);
    }

    Scene::~Scene()
    {
		if (m_Playing)
			Scene::OnStop();
    }

    Entity Scene::CreateEntity(const std::string& name)
    {
        return CreateEntityAt(m_Registry.create(), name);
    }

    Entity Scene::CreateEntityAt(entt::entity handle, const std::string& name)
    {
        Entity entity = Entity(handle, this);
		entity.AddComponent<TransformComponent>();
		entity.AddComponent<RootEntityComponent>();
		entity.AddComponent<IdentityComponent>();
		entity.SetName(name);

		return entity;
    }

	Entity Scene::FindEntity(const GUID& id)
	{
		auto identities = m_Registry.view<IdentityComponent>();
		for (auto entity : identities)
		{
			if (identities.get<IdentityComponent>(entity).ID == id)
				return { entity, this };
		}

		return {};
	}

	// Its persistent name counts before the entity's own, and with two of them the one that has been here longer
	Entity Scene::FindPersistent(const std::string& name)
	{
		Entity sameEntityName;
		auto persistent = m_Registry.view<PersistentComponent>();
		for (auto handle = persistent.rbegin(); handle != persistent.rend(); ++handle)
		{
			Entity entity(*handle, this);
			const std::string& persistentName = entity.GetComponent<PersistentComponent>().Name;
			if (!persistentName.empty() && persistentName == name)
				return entity;
			if (persistentName.empty() && !sameEntityName && entity.GetName() == name)
				sameEntityName = entity;
		}

		return sameEntityName;
	}

	Entity Scene::GetPrimaryCamera() 
	{ 
		return { m_MainCamera, this }; 
	}

	void Scene::SetPrimaryCamera(Entity entity) 
	{ 	
		m_MainCamera = entity; 
		if (entity.GetID() != entt::null)
		{
			m_Registry.get<CameraComponent>(entity).Camera.RecalculateProjection();
		}
	}

	void Scene::OnPlay()
	{
		m_Playing = true;
		m_HasNewScripts = true;
		m_Physics->Reset();
		if (m_Remembered)
			m_Remembered->EndBuilding();

		StartNewScripts();
		StartNewSounds();
		ShowAnimatedSprites();

		MatchWindowSize();
		UpdateCameras(0.0f);
	}

	void Scene::SetPaused(bool isPaused)
	{
		if (m_IsPaused == isPaused)
			return;

		m_IsPaused = isPaused;
		m_Registry.view<SoundPlayerComponent>().each([isPaused](auto entity, auto& sound)
		{
			if (!isPaused)
				sound.Player->Resume();
			else if (!sound.PlaysWhilePaused)
				sound.Player->Pause();
		});
	}

	void Scene::OnStop()
	{
		m_Playing = false;

		auto scripted = m_Registry.view<NativeScriptComponent>();
		for (entt::entity entity : std::vector<entt::entity>(scripted.begin(), scripted.end()))
		{
			if (m_Registry.valid(entity) && m_Registry.has<NativeScriptComponent>(entity))
				DestroyScripts(entity);
		}

		m_Registry.view<SoundPlayerComponent>().each([](auto entity, auto& sound)
		{
			sound.Player->Stop();
			sound.HasStarted = false;
		});
	}

	// Gives back those that came along
	std::vector<Entity> Scene::RememberEntities(const std::string& name)
	{
		m_Remembered = CreateScope<RememberedEntities>(*this, name);
		return m_Remembered->RestoreEntities();
	}

	void Scene::StoreEntities()
	{
		if (m_Remembered)
			m_Remembered->Store();
	}

	std::vector<NativeScript*> Scene::GetRunningScripts(Entity entity)
	{
		std::vector<NativeScript*> running;
		if (!entity.HasComponent<NativeScriptComponent>())
			return running;

		for (NativeScriptComponent::Slot& slot : entity.GetComponent<NativeScriptComponent>().Scripts)
		{
			if (slot.Instance)
				running.push_back(slot.Instance);
		}

		return running;
	}

	// Bind only notes which script an entity gets. This makes the ones that don't exist yet and calls their OnCreate.
	void Scene::StartNewScripts()
	{
		if (!m_Playing)
			return;

		if (m_Remembered)
			m_Remembered->GiveBackToNew();

		if (!m_HasNewScripts)
			return;

		m_HasNewScripts = false;

		std::vector<NativeScript*> created;
		m_Registry.view<NativeScriptComponent>().each([&](auto entity, auto& nsc)
		{
			for (NativeScriptComponent::Slot& slot : nsc.Scripts)
			{
				if (slot.Instance || !slot.InstantiateScript)
					continue;

				slot.Instance = slot.InstantiateScript();
				slot.Instance->AttachedEntity = Entity{ entity, this };
				if (auto* listener = dynamic_cast<LifelongListener*>(slot.Instance))
					listener->m_Script = slot.Instance;

				slot.Instance->m_StartOrder = ++m_LastStartOrder;
				ListUpdates(*slot.Instance);

				created.push_back(slot.Instance);
			}
		});

		// Every script exists before any OnCreate, so they can find each other there
		RunScripts(created, [](NativeScript& script)
		{
			script.OnCreate();
			script.m_IsCreated = true;
		});
	}

	void Scene::RunScripts(const std::vector<NativeScript*>& scripts, const std::function<void(NativeScript&)>& run)
	{
		m_ScriptDepth++;
		for (NativeScript* script : scripts)
		{
			if (!script->m_IsRemoved)
				run(*script);
		}
		EndScripts();
	}

	void Scene::UpdateScripts(const ScriptsByStart& scripts, const std::function<void(NativeScript&)>& update)
	{
		m_ScriptDepth++;

		auto next = scripts.begin();
		while (next != scripts.end())
		{
			uint64_t order = next->first;
			uint32_t changes = m_UpdateChanges;
			update(*next->second);

			// Looking it up is slow, and only needed when this one or the next may be gone
			next = m_UpdateChanges == changes ? std::next(next) : scripts.upper_bound(order);
		}
		EndScripts();
	}

	void Scene::ListUpdates(NativeScript& script)
	{
		bool updates = script.m_IsUpdating && !script.m_IsRemoved;

		if (updates && script.m_HasUpdate)
			m_ScriptsWithUpdate[script.m_StartOrder] = &script;
		else
			m_ScriptsWithUpdate.erase(script.m_StartOrder);

		if (updates && script.m_HasFixedUpdate)
			m_ScriptsWithFixedUpdate[script.m_StartOrder] = &script;
		else
			m_ScriptsWithFixedUpdate.erase(script.m_StartOrder);

		m_UpdateChanges++;
	}

	void Scene::EndScripts()
	{
		m_ScriptDepth--;
		if (m_ScriptDepth == 0)
			m_DestroyedScripts.clear();
	}

	void Scene::DestroyScripts(entt::entity entity)
	{
		// The slots stay filled until the end, so scripts can still find each other in OnDestroy
		RunScripts(GetRunningScripts({ entity, this }), [this](NativeScript& script)
		{
			m_DestroyedScripts.emplace_back(&script);
			script.m_IsRemoved = true;
			script.m_Listeners.clear();
			ListUpdates(script);

			script.OnDestroy();
		});

		if (!m_Registry.valid(entity) || !m_Registry.has<NativeScriptComponent>(entity))
			return;

		for (NativeScriptComponent::Slot& slot : m_Registry.get<NativeScriptComponent>(entity).Scripts)
			slot.Instance = nullptr;
	}

	void Scene::OnScriptsAdded(entt::registry& registry, entt::entity entity)
	{
		registry.get<NativeScriptComponent>(entity).m_Scene = this;
		m_HasNewScripts = true;
	}

	void Scene::OnScriptsRemoved(entt::registry& registry, entt::entity entity)
	{
		DestroyScripts(entity);
	}

	void Scene::StartNewSounds()
	{
		if (!m_Playing)
			return;

		m_Registry.view<SoundPlayerComponent>().each([this](auto entity, auto& sound)
		{
			if (sound.HasStarted || (m_IsPaused && !sound.PlaysWhilePaused))
				return;

			sound.HasStarted = true;
			if (sound.PlayOnStart)
				sound.Player->Play();
		});
	}

	void Scene::RemoveEntity(Entity entity)
	{
		if (!entity.IsValid())
			return;

		DestroyEntityTree(entity);
	}

	void Scene::DestroyEntityTree(Entity entity)
	{
		DestroyChildren(entity);

		// First, so OnDestroy can still use the entity's other components
		if (entity.HasComponent<NativeScriptComponent>())
			DestroyScripts(entity);

		DestroyChildren(entity);

		if (!entity.IsValid())
			return;

		entity.LeaveSiblings();
		m_Registry.destroy(entity);
	}

	// Each one leaves the list when it is destroyed. A script can add more in OnDestroy
	void Scene::DestroyChildren(Entity parent)
	{
		while (parent.HasComponent<ChildrenComponent>() && !parent.GetComponent<ChildrenComponent>().Children.empty())
			DestroyEntityTree(parent.GetComponent<ChildrenComponent>().Children.front());
	}

	void Scene::BeginScene(const Ref<RenderPass>& target, entt::entity mainCamera)
	{
		Entity camToUse;
		Mat4f transform;

		if (mainCamera == entt::null)
		{

			camToUse = { m_MainCamera, this };
			transform = m_MainCameraTransform;

			if (!camToUse.IsValid())
			{
                LOG_ERR("[Scene] There is no main camera\n");
				return;
			}

			auto& camComp = m_Registry.get<CameraComponent>(camToUse);
			camComp.Camera.RecalculateProjection();
		}
		else
		{
			camToUse = { mainCamera, this };

			auto transfComp = m_Registry.get<TransformComponent>(camToUse);
			transform = transfComp.GetTransformation();
		}
		
		// Render 2D
		if (m_Registry.valid(camToUse))
		{
			auto& cam = m_Registry.get<CameraComponent>(camToUse);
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
		Renderer2D::BeginScene(viewProj, true);
	}
	
	void Scene::Render(bool screenOverlay) {
		auto view = m_Registry.view<RootEntityComponent>();
		if (!view.empty())
		{
			// The view lists newest first; draw in creation order
			for (auto it = view.rbegin(); it != view.rend(); ++it)
			{
				if (m_Registry.has<ScreenOverlayComponent>(*it) != screenOverlay)
					continue;

				Entity toSubmit { *it, this };
				SubmitEntity(toSubmit);
			}
		}

		FlushDrawQueue();

		if (ShapeOutlines::IsEnabled() && !screenOverlay)
			DrawColliderOutlines();
	}

	void Scene::DrawColliderOutlines()
	{
		auto colliders = m_Registry.view<ColliderComponent2D>();
		for (auto entity : colliders)
			ShapeOutlines::DrawCollider(colliders.get<ColliderComponent2D>(entity), Entity{ entity, this }.GetDrawnTransform());
	}

	void Scene::EndScene() {
		Renderer2D::EndScene();
		Renderer::EndRenderPass();
	}

	void Scene::SubmitEntity(Entity entity, const Mat4f& modelMat)
	{
		THN_PROFILE_FUNCTION();
		TransformComponent transform = m_Physics->GetDrawnLocal(entity);

		bool hasSRC = entity.HasComponent<SpriteRendererComponent>(); 

		// If there is no src, it can't be hidden. If there is, isHidden - entity.src.hidden 
		bool isHidden = hasSRC ? entity.GetComponent<SpriteRendererComponent>().Hidden : false;
		if (hasSRC)
		{
            if (!isHidden)
            {
                auto sprite = entity.GetComponent<SpriteRendererComponent>();
                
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

		if (entity.HasComponent<TileMapComponent>() && entity.GetComponent<TileMapComponent>().Map.Get())
		{
			const auto& layers = entity.GetComponent<TileMapComponent>().Map.Get()->GetLayers();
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
			Ref<Mesh> mesh = entity.GetComponent<MeshComponent>().Mesh.Get();
			if (mesh) {
				Renderer::SubmitMesh(mesh, modelMat * transform.GetTransformation(), nullptr, (int)entity.GetID());
			}
		}

		if (entity.HasComponent<ChildrenComponent>() && !isHidden)
		{
			auto& children = entity.GetComponent<ChildrenComponent>().Children;
			for (auto child : children)
			{
				Entity toSubmit{ child, this };
				SubmitEntity(toSubmit, transform.GetChildSpace(modelMat, toSubmit.GetComponent<TransformComponent>()));
			}
		}
	}

	float Scene::SpriteSortY(Entity entity, const Mat4f& modelMat)
	{
		TransformComponent world = WorldTransform(entity, modelMat);
		if (entity.GetComponent<SpriteRendererComponent>().Sprite.Get())
			return world.Translation.Y;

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
				case QueuedKind::TileLayer: DrawTileMapLayer(entity, queued.Model, (size_t)queued.TileLayer); break;
				case QueuedKind::Text:      DrawText(entity, queued.Model); break;
			}
		}

		m_DrawQueue.clear();
	}

	void Scene::DrawSprite(Entity entity, const Mat4f& modelMat)
	{
		auto& sprite = entity.GetComponent<SpriteRendererComponent>();
		TransformComponent world = WorldTransform(entity, modelMat);

		Renderer2D::SetMaterial(sprite.Material.Get());
		if (const Ref<Sprite>& asset = sprite.Sprite.Get())
		{
			Vec2f size = asset->GetWorldSize();
			Vec2f center = asset->GetCenterFromPivot(sprite.FlipX, sprite.FlipY);

			Vec3f position = world.Translation + Quat(world.Rotation).Rotate({ center.X * world.Scale.X, center.Y * world.Scale.Y, 0.0f });
			Vec3f scale = { size.X * world.Scale.X, size.Y * world.Scale.Y, world.Scale.Z };
			Renderer2D::DrawQuad(position, scale, world.Rotation, asset->GetTexture(), sprite.TilingFactor, sprite.Color, sprite.FlipX, sprite.FlipY, (int)entity.GetID());

			if (ShapeOutlines::IsEnabled())
				ShapeOutlines::DrawSprite(*asset, world, sprite.FlipX, sprite.FlipY);
		}
		else if (sprite.Texture)
			Renderer2D::DrawQuad(world.Translation, world.Scale, world.Rotation, sprite.Texture, sprite.TilingFactor, sprite.Color, sprite.FlipX, sprite.FlipY, (int)entity.GetID());
		else
			Renderer2D::DrawQuad(world.Translation, world.Scale, world.Rotation, sprite.Color, (int)entity.GetID());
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
		params.PromptSize = text.PromptSize;

		Ref<Font> font = text.Font.Get() ? text.Font.Get()->GetFont() : Font::GetDefault();
		Renderer2D::DrawString(text.Text, font, world.Translation, params, (int)entity.GetID(), world.Rotation);
	}

	void Scene::RenderScreenOverlay()
	{
		Mat4f windowPointsProj = Mat4f::orthographic(0.0f, (float)m_ViewportWidth, (float)m_ViewportHeight, 0.0f, -1.0f, 1.0f);

		Renderer2D::EndScene();
		Renderer2D::BeginScene(windowPointsProj, false);
		Render(true);
	}

	void Scene::DrawTileMapLayer(Entity entity, const Mat4f& modelMat, size_t layerIndex)
	{
		THN_PROFILE_FUNCTION();
		const TileMap& map = *entity.GetComponent<TileMapComponent>().Map.Get();
		const Ref<TileSet>& tiles = map.GetTileSet();
		if (!tiles || tiles->GetTileCount() == 0)
			return;

		TransformComponent world = WorldTransform(entity, modelMat);
		Quat rotation(world.Rotation);

		Renderer2D::SetMaterial(nullptr);

		float tileWidth = map.GetTileSize() * world.Scale.X;
		float tileHeight = map.GetTileSize() * world.Scale.Y;
		Vec3f tileScale = { tileWidth, tileHeight, 1.0f };

		const TileMapLayer& layer = map.GetLayers()[layerIndex];

		for (uint32_t y = 0; y < map.GetHeight(); y++)
		{
			for (uint32_t x = 0; x < map.GetWidth(); x++)
			{
				int32_t tile = layer.Tiles[y * map.GetWidth() + x];
				if (tile < 0)
					continue;

				const Ref<Texture2D>& texture = tiles->GetTile((uint32_t)tile);
				if (!texture)
					continue;

				Vec3f position = world.Translation + rotation.Rotate({ (x + 0.5f) * tileWidth, (y + 0.5f) * -tileHeight, 0.0f });
				Renderer2D::DrawQuad(position, tileScale, world.Rotation, texture, 1.0f, layer.Tint, false, false, (int)entity.GetID());
			}
		}

		if (ShapeOutlines::IsEnabled())
			ShapeOutlines::DrawTiles(map, layer, world);
	}

	void Scene::UpdateAnimators(float ts)
	{
		THN_PROFILE_FUNCTION();
		std::vector<std::pair<Entity, std::vector<std::string>>> reached;

		auto view = m_Registry.view<SpriteAnimatorComponent, SpriteRendererComponent>();
		for (auto entity : view)
		{
			const Ref<AnimInstance>& animator = view.get<SpriteAnimatorComponent>(entity).Animator;
			if (!animator)
				continue;

			animator->Update(ts);

			std::vector<std::string> names = animator->TakeReachedNotifies();
			if (!names.empty())
				reached.push_back({ Entity{ entity, this }, std::move(names) });
		}

		for (const auto& [entity, names] : reached)
		{
			for (const std::string& name : names)
				RunScripts(GetRunningScripts(entity), [&name](NativeScript& script) { script.OnNotify(name); });
		}
	}

	void Scene::ShowAnimatedSprites()
	{
		auto view = m_Registry.view<SpriteAnimatorComponent, SpriteRendererComponent>();
		for (auto entity : view)
		{
			auto [animator, sprite] = view.get<SpriteAnimatorComponent, SpriteRendererComponent>(entity);
			if (!animator.Animator)
				continue;

			if (Ref<Texture2D> texture = animator.Animator->GetTexture())
			{
				sprite.Texture = texture;
				sprite.Sprite = animator.Animator->GetSprite();
			}
			sprite.FlipX = animator.Animator->IsFlippedX();
		}
	}

	void Scene::OnFixedUpdateRuntime(float dt)
	{
		THN_PROFILE_FUNCTION();
		if (m_IsPaused)
			return;

		StartNewScripts();
		UpdateScripts(m_ScriptsWithFixedUpdate, [dt](NativeScript& script) { script.OnFixedUpdate(dt); });

		// Entities made in this step hear their first events
		StartNewScripts();
		if (m_Playing)
			m_Physics->Step(dt);
	}

	// Scripts can add entities at any point here, so new scripts are started before each part that needs them
	void Scene::UpdateScriptsAndAnimators(float ts)
	{
		{
			THN_PROFILE_SCOPE("Update scripts");

			// Added since the last frame, such as in a physics step: they get this OnUpdate
			StartNewScripts();
			UpdateScripts(m_ScriptsWithUpdate, [ts](NativeScript& script) { script.OnUpdate(ts); });

			// Added in OnUpdate: they hear the notifies of their first animation frame
			StartNewScripts();
		}

		UpdateAnimators(ts);

		// Added in OnNotify: their OnCreate runs before they are first drawn
		StartNewScripts();
		StartNewSounds();
		ShowAnimatedSprites();
	}

	void Scene::OnUpdateRuntime(float ts)
    {
		THN_PROFILE_FUNCTION();
		if (m_IsPaused)
			return;

		MatchWindowSize();

		const Application* app = Application::Get();
		m_Physics->BeginFrame(ts, app ? app->GetFixedAlpha() : 1.0f);

		UpdateScriptsAndAnimators(ts);

		UpdateCameras(ts);

		// Update audio
		{
			THN_PROFILE_SCOPE("Update audio");
			auto listeners = m_Registry.view<AudioListenerComponent>();
			for (auto entity : listeners)
			{
				if (!listeners.get<AudioListenerComponent>(entity).IsActiveListener)
					continue;

				TransformComponent transform = Entity{ entity, this }.GetWorldTransform();
				Quat rotation = Quat(transform.Rotation);
				Audio::SetListener(transform.Translation, rotation.GetForwardVec(), rotation.GetUpVec());
				break;
			}

			auto sounds = m_Registry.view<SoundPlayerComponent>();
			for (auto entity : sounds)
				sounds.get<SoundPlayerComponent>(entity).Player->SetPosition(Entity{ entity, this }.GetWorldTransform().Translation);
		}

		UpdateMainCamera();
	}

	// The window and cameras can change while no update runs, such as in a pause
	void Scene::OnDrawRuntime()
	{
		THN_PROFILE_FUNCTION();

		MatchWindowSize();
		m_Registry.view<CameraComponent>().each([this](auto entity, auto& camera) { FitToViewport(camera); });
		UpdateMainCamera();

		if (!m_Registry.valid(m_MainCamera) || !m_Registry.has<CameraComponent>(m_MainCamera))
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

	void Scene::FitToViewport(CameraComponent& camera)
	{
		if (!camera.FixedAspectRatio)
			camera.Camera.SetViewportSize(m_ViewportWidth, m_ViewportHeight);
	}

	// After the scripts, or a camera would show where its target was in the last frame
	void Scene::UpdateCameras(float ts)
	{
		auto cameras = m_Registry.view<CameraComponent>();
		for (auto entity : cameras)
		{
			CameraComponent& camera = cameras.get<CameraComponent>(entity);
			FitToViewport(camera);

			if (auto* follow = m_Registry.try_get<CameraFollowComponent2D>(entity))
				follow->MoveCamera({ entity, this }, camera.Camera.GetViewSize(), ts);

			camera.Shake.Update(ts);
		}
	}

	void Scene::UpdateMainCamera()
	{
		auto cameras = m_Registry.view<CameraComponent>();
		for (auto entity : cameras)
		{
			SceneCamera& camera = cameras.get<CameraComponent>(entity).Camera;
			if (m_MainCamera != entt::null && !camera.WantsMainCamera())
				continue;

			camera.WantsMainCamera(false);
			m_MainCamera = entity;
		}

		if (!m_Registry.valid(m_MainCamera) || !m_Registry.has<CameraComponent>(m_MainCamera))
			return;

		const CameraComponent& camera = m_Registry.get<CameraComponent>(m_MainCamera);
		TransformComponent drawn = Entity{ m_MainCamera, this }.GetDrawnTransform();

		Vec2f shake = camera.Shake.GetOffset();
		drawn.Translation += Quat(drawn.Rotation).Rotate({ shake.X, shake.Y, 0.0f });

		if (camera.RoundsToPixels && drawn.Rotation == Vec3f())
		{
			Vec2f rounded = camera.Camera.RoundToPixels({ drawn.Translation.X, drawn.Translation.Y });
			drawn.Translation = { rounded.X, rounded.Y, drawn.Translation.Z };
		}

		m_MainCameraTransform = drawn.GetTransformation();
	}

	// A framebuffer keeps the color it was made with, so the post passes are made again
	void Scene::SetClearColor(const Vec4f& color)
	{
		if (m_RenderPass->GetSpecification().ClearColor == color)
			return;

		m_RenderPass->GetSpecification().ClearColor = color;

		m_PostPasses[0] = nullptr;
		m_PostPasses[1] = nullptr;
	}

	void Scene::AddPostEffect(const AssetRef<Material>& effect)
	{
		m_PostEffects.push_back(effect);
	}

	void Scene::RemovePostEffect(const Ref<Material>& effect)
	{
		m_PostEffects.erase(std::remove_if(m_PostEffects.begin(), m_PostEffects.end(), [&](const AssetRef<Material>& added) { return added.Get() == effect; }), m_PostEffects.end());
	}

	void Scene::PreparePostPasses()
	{
		if (m_PostEffects.empty() || m_ViewportWidth == 0 || m_ViewportHeight == 0)
			return;

		uint32_t needed = m_PostEffects.size() > 1 ? 2 : 1;
		for (uint32_t i = 0; i < needed; i++)
		{
			if (!m_PostPasses[i])
			{
				FramebufferSpecification fbSpec;
				fbSpec.Width = m_ViewportWidth;
				fbSpec.Height = m_ViewportHeight;
				fbSpec.Attachments = { FramebufferTextureFormat::RGBA8, FramebufferTextureFormat::Depth };
				fbSpec.ClearColor = m_RenderPass->GetSpecification().ClearColor;

				RenderPassSpecification passSpec;
				passSpec.TargetFramebuffer = Framebuffer::Create(fbSpec);
				m_PostPasses[i] = RenderPass::Create(passSpec);
				continue;
			}

			Ref<Framebuffer> fb = m_PostPasses[i]->GetSpecification().TargetFramebuffer;
			if (fb->GetSpecification().Width != m_ViewportWidth || fb->GetSpecification().Height != m_ViewportHeight)
				fb->Resize(m_ViewportWidth, m_ViewportHeight);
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
			Renderer2D::SetMaterial(m_PostEffects[i].Get());
			Renderer2D::DrawQuad(position, fullScreen, rotation, source);
			if (last)
				RenderScreenOverlay();
			Renderer2D::EndScene();
			Renderer::EndRenderPass();
		}
	}

	void Scene::OnUpdateEditor(float ts, EditorCamera& camera)
    {
		THN_PROFILE_FUNCTION();
		Mat4f vp = camera.GetViewProjection();
		Renderer2D::BeginScene(vp, true);

        
		auto view = m_Registry.view<RootEntityComponent>();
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
		if (!Application::Get() || m_RenderPass->GetSpecification().TargetFramebuffer)
			return;

		Ref<Window> window = Application::Get()->GetWindow();
		uint32_t width = window->GetWidth();
		uint32_t height = window->GetHeight();
		if (width == 0 || height == 0)
			return;

		if (width != m_ViewportWidth || height != m_ViewportHeight)
			OnViewportResize(width, height);
	}

    void Scene::OnViewportResize(uint32_t width, uint32_t height)
    {
        m_ViewportWidth = width;
		m_ViewportHeight = height;

		// Resize our non-FixedAspectRatio cameras
		auto view = m_Registry.view<CameraComponent>();
		for (auto entity : view)
			FitToViewport(view.get<CameraComponent>(entity));
    }

	bool Scene::IsPrimaryCamera(Entity cameraEntity)
	{
		return cameraEntity.HasComponent<CameraComponent>() && m_MainCamera == cameraEntity;
	}

}