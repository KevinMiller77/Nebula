#pragma once
#include <Math/Math.h>

#include <Asset/AssetRef.h>
#include <Asset/FontAsset.h>
#include <Asset/Sprite.h>
#include <Asset/TileMap.h>
#include <Graphics/Texture.h>
#include <Graphics/TextLayout.h>
#include <Animation/AnimInstance.h>
#include <Graphics/Mesh.h>
#include <Physics/ColliderComponent2D.h>
#include <Physics/MoverComponent2D.h>
#include <Physics/SpriteColliderComponent.h>
#include <Physics/TileMapColliderComponent.h>
#include <Audio/AudioCore.h>

#include <Utils/Fields.h>
#include <Utils/GUID.h>
#include <Utils/UsedNames.h>
#include "CameraFollowComponent2D.h"
#include "CameraShake.h"
#include "NativeScript.h"
#include "PersistentComponent.h"
#include "ScriptTypes.h"
#include "SceneCamera.h"
namespace Thane{
    struct IdentityComponent
	{
		std::string Name;
		std::string WantedName;
		GUID ID = GUID::Generate();
		bool HasSavedID = false;

		IdentityComponent() = default;
		IdentityComponent(const IdentityComponent&) = default;
		IdentityComponent(const std::string& name)
			: Name(name), WantedName(name) {}
	};

	struct TransformComponent
	{
		// Anything can be either a quad or line
		// Quad info
		Vec3f Translation 	= {	0.0f, 0.0f, 0.0f };
		Vec3f Rotation		= { 0.0f, 0.0f, 0.0f };
		Vec3f Scale			= { 1.0f, 1.0f, 1.0f };

		// Line info
		Vec2<Vec3f> LineCoords = { {0.0f, 0.0f, 0.0f }, {0.0f, 0.0f, 0.0f }};


		bool InheritScale = false;

		TransformComponent() = default;
		TransformComponent(const TransformComponent&) = default;
		TransformComponent(const Vec3f & translation)
			: Translation(translation) {}

		const Mat4f GetTransformation() const
		{
			Mat4f rot = Quat(Rotation).AsMat4f();
			return Mat4f::translation(Translation) * rot * Mat4f::scale(Scale);
		}

		bool SetTransformation(const Mat4f& newMat)
		{
			return DecomposeTransform(newMat, Translation, Rotation, Scale);
		}

		// The matrix to draw a child with, given the one this was drawn with
		Mat4f GetChildSpace(const Mat4f& space, const TransformComponent& child) const;
	};

	struct SpriteRendererComponent
	{

		enum class RenderType
		{
			NONE,
			LINE,
			QUAD
		};
		

		// Remove in favor of make type NONE
		bool Hidden = false;
		RenderType Type = RenderType::QUAD;
		
		Vec4f Color { 1.0f, 1.0f, 1.0f, 1.0f };
        Ref<Texture2D> Texture = nullptr;
        AssetRef<Thane::Sprite> Sprite;

        float TilingFactor = 1.0f;

        AssetRef<Thane::Material> Material;

        bool FlipX = false;
        bool FlipY = false;

        int SortLayer = 0;
        bool YSort = true;
        float SortOffset = 0.0f;

		SpriteRendererComponent() = default;
		SpriteRendererComponent(const SpriteRendererComponent&) = default;
		SpriteRendererComponent(const Vec4f& color)
			: Color(color) {}
        SpriteRendererComponent(const Ref<Texture2D>& texture, const Vec4f& color, float tilingFactor = 1.0f)
			: Color(color), Texture(texture), TilingFactor(tilingFactor) {}
	};

	struct TextComponent
	{
		std::string Text;
		AssetRef<FontAsset> Font;
		TextAlign Align = TextAlign::Left;

		float Size = 1.0f;
		float MaxWidth = 0.0f;

		Vec4f Color { 1.0f, 1.0f, 1.0f, 1.0f };
		bool RichText = false;
		float PromptSize = 1.0f;

		int SortLayer = 0;
		bool Hidden = false;

		TextComponent() = default;
		TextComponent(const TextComponent&) = default;
		TextComponent(const std::string& text, float size = 1.0f)
			: Text(text), Size(size) {}
	};

	struct SpriteAnimatorComponent
	{
		Ref<AnimInstance> Animator = nullptr;

		SpriteAnimatorComponent() = default;
		SpriteAnimatorComponent(const SpriteAnimatorComponent&) = default;
		SpriteAnimatorComponent(const AssetRef<AnimStateMachine>& stateMachine)
			: Animator(CreateRef<AnimInstance>(stateMachine)) {}
	};

	// The translation is the map's top-left corner
	struct TileMapComponent
	{
		AssetRef<TileMap> Map;

		TileMapComponent() = default;
		TileMapComponent(const TileMapComponent&) = default;
		TileMapComponent(const AssetRef<TileMap>& map)
			: Map(map) {}
	};

	struct MeshComponent {
		AssetRef<Thane::Mesh> Mesh;

		MeshComponent() = default;
		MeshComponent(const MeshComponent&) = default;

		Fields( Mesh );
	};

	struct CameraComponent
	{

		SceneCamera Camera;
		bool FixedAspectRatio = false;
		bool RoundsToPixels = true;

		CameraShake Shake;

		CameraComponent() = default;
		CameraComponent(Vec2f ViewportSize) { Camera.SetViewportSize((uint32_t)ViewportSize.X, (uint32_t)ViewportSize.Y); } 
		CameraComponent(const CameraComponent&) = default;
	};

	struct NativeScriptComponent
	{
		struct Slot
		{
			NativeScript* Instance = nullptr;
			ScriptTypes::CreateScript InstantiateScript = nullptr;
			std::string Name;
		};

		std::vector<Slot> Scripts;

		NativeScriptComponent() = default;
		NativeScriptComponent(NativeScriptComponent&&) = default;
		NativeScriptComponent& operator=(NativeScriptComponent&&) = default;

		// A copy gets the same scripts, not the running instances
		NativeScriptComponent(const NativeScriptComponent& other)
		{
			for (const Slot& slot : other.Scripts)
				Scripts.push_back({ nullptr, slot.InstantiateScript, slot.Name });
		}

		NativeScriptComponent& operator=(const NativeScriptComponent& other)
		{
			if (this == &other)
				return *this;

			Scripts = NativeScriptComponent(other).Scripts;
			TellScene();

			return *this;
		}

		template<typename T>
		NativeScriptComponent& Bind()
		{
			Scripts.push_back({ nullptr, &ScriptTypes::Create<T>, ScriptTypes::GetName<T>() });
			TellScene();

			return *this;
		}

		// An unknown script never runs, but it keeps its place
		NativeScriptComponent& Bind(const std::string& name)
		{
			Scripts.push_back({ nullptr, ScriptTypes::Find(name), name });
			TellScene();

			return *this;
		}

		template<typename T>
		T* Get()
		{
			for (Slot& slot : Scripts)
			{
				if (T* script = dynamic_cast<T*>(slot.Instance))
					return script;
			}

			return nullptr;
		}

	private:
		void TellScene()
		{
			if (m_Scene)
				m_Scene->m_HasNewScripts = true;
		}

		Scene* m_Scene = nullptr;

		friend class Scene;
	};

	template<typename T>
	T* Entity::GetScript() const
	{
		return HasComponent<NativeScriptComponent>() ? GetComponent<NativeScriptComponent>().Get<T>() : nullptr;
	}

	template<typename T>
	T* NativeScript::GetScript()
	{
		return AttachedEntity.GetScript<T>();
	}

	struct ChildrenComponent
	{
		std::vector<Entity> Children;
		UsedNames Names;

		ChildrenComponent() = default;
		ChildrenComponent(const ChildrenComponent&) = default;
	};

	struct ParentComponent
	{
		Entity Parent;
	};

	struct RootEntityComponent {};
	struct ScreenOverlayComponent {};


	struct EntryPointComponent
	{
		bool IsDefault = false;

		EntryPointComponent() = default;
		EntryPointComponent(const EntryPointComponent&) = default;
		EntryPointComponent(bool isDefault)
			: IsDefault(isDefault) {}

		Fields( IsDefault );
	};

	struct SoundPlayerComponent
	{
		Ref<SoundPlayer> Player = CreateRef<SoundPlayer>();

		bool PlayOnStart = false;
		bool PlaysWhilePaused = false;
		bool HasStarted = false;

		SoundPlayerComponent() = default;
		SoundPlayerComponent(const SoundPlayerComponent&) = default;
	};

	struct AudioListenerComponent
	{
		bool IsActiveListener = false;

		AudioListenerComponent() = default;
		AudioListenerComponent(const AudioListenerComponent&) = default;
	};


}