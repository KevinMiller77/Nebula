#pragma once
#include <Math/Math.h>

#include <Graphics/Texture.h>
#include <Graphics/TileSet.h>
#include <Graphics/Font.h>
#include <Graphics/TextLayout.h>
#include <Animation/AnimInstance.h>
#include <Graphics/Mesh.h>
#include <Audio/AudioCore.h>

#include <Utils/GUID.h>
#include "Scriptable.h"
#include "SceneCamera.h"
namespace Nebula{
    struct TagComponent
	{
		std::string Tag;
		uint64_t UUID = xorshf96();

		TagComponent() = default;
		TagComponent(const TagComponent&) = default;
		TagComponent(const std::string& tag)
			: Tag(tag), UUID(xorshf96()) {}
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
            // Mat4f rot = Quat(Rotation * (3.1412f)).AsMat4f().transpose();
			return Mat4f(1.0f) * Mat4f::translation(Translation) * rot * Mat4f::scale(Scale);
		}

		bool SetTransformation(const Mat4f& newMat)
		{
			return DecomposeTransform(newMat, Translation, Rotation, Scale);
		}
	};

	struct SpriteRendererComponent
	{

		// Render type is really only here in order to draw lines internally
		// TODO: Expose this in the ui
		enum class RenderType
		{
			NONE,
			LINE,
			QUAD,
			SOMETHING_MORE_IDK_IS_THIS_ALL_THERE_IS_TO_LIFE
		};
		

		// Remove in favor of make type NONE
		bool Hidden = false;
		RenderType Type = RenderType::QUAD;
		
		Vec4f Color { 1.0f, 1.0f, 1.0f, 1.0f };
        Ref<Texture2D> Texture = nullptr;

        float TilingFactor = 1.0f;

        // Null draws with the default sprite shader
        Ref<Nebula::Material> Material = nullptr;

        bool FlipX = false;
        bool FlipY = false;

        // Lower layers draw first. In a layer, Y-sorted sprites draw back to front by their bottom edge plus SortOffset
        int SortLayer = 0;
        bool YSort = true;
        float SortOffset = 0.0f;

		// Tilemap entrance info
		bool IsTileMap = false;
		Ref<TileMap> ParentTileMap = nullptr;
		Vec2i TilePos = {0, 0};
		Vec2i TileSize = {1, 1};

		SpriteRendererComponent() = default;
		SpriteRendererComponent(const SpriteRendererComponent&) = default;
		SpriteRendererComponent(const Vec4f& color)
			: Color(color) {}
        SpriteRendererComponent(Texture2D* texture, const Vec4f& color, float tilingFactor = 1.0f)
			: Color(color), Texture(texture), TilingFactor(tilingFactor) {}
		SpriteRendererComponent(Ref<TileMap> tileMap, Vec2i tilePos, Vec2i tileSize, const Vec4f& color, float tilingFactor = 1.0f)
			: Color(color), TilingFactor(tilingFactor), TilePos(tilePos), TileSize(tileSize), ParentTileMap(tileMap),  IsTileMap(true)
			{ LoadSelectedTile(); }

		void LoadSelectedTile()
		{
			if (!IsTileMap) return;

			if (!ParentTileMap) LOG_ERR("Tilemap was invalid in Sprite Rendering Tile Load\n");
			Texture = ParentTileMap->GetTileAt(TilePos.X, TilePos.Y, TileSize.X, TileSize.Y);
		}
	};

	struct TextComponent
	{
		std::string Text;
		Ref<Nebula::Font> Font = nullptr;
		float Size = 1.0f;
		Vec4f Color { 1.0f, 1.0f, 1.0f, 1.0f };
		float MaxWidth = 0.0f;
		TextAlign Align = TextAlign::Left;
		bool RichText = false;
		int SortLayer = 0;

		TextComponent() = default;
		TextComponent(const TextComponent&) = default;
		TextComponent(const std::string& text, float size = 1.0f)
			: Text(text), Size(size) {}
	};

	// Drives the entity's SpriteRendererComponent texture and flip every runtime update
	struct SpriteAnimatorComponent
	{
		Ref<AnimInstance> Animator = nullptr;

		SpriteAnimatorComponent() = default;
		SpriteAnimatorComponent(const SpriteAnimatorComponent&) = default;
		SpriteAnimatorComponent(const Ref<AnimStateMachine>& stateMachine)
			: Animator(CreateRef<AnimInstance>(stateMachine)) {}
	};

	struct TileMapLayer
	{
		std::string Name;
		std::vector<int32_t> Tiles;
		Vec4f Tint { 1.0f, 1.0f, 1.0f, 1.0f };
		bool Visible = true;

		// Drawn flat, under the Y-sorted sprites of the same layer
		int SortLayer = 0;
	};

	// A grid of TileSet tiles. Row 0 is the top row; the entity's translation is the map's top-left corner.
	struct TileMapComponent
	{
		static constexpr int32_t Empty = -1;

		Ref<TileSet> Tiles = nullptr;
		uint32_t Width = 0;
		uint32_t Height = 0;
		float TileSize = 1.0f;
		std::vector<TileMapLayer> Layers;

		TileMapComponent() = default;
		TileMapComponent(const TileMapComponent&) = default;
		TileMapComponent(const Ref<TileSet>& tiles, uint32_t width, uint32_t height, float tileSize = 1.0f)
			: Tiles(tiles), Width(width), Height(height), TileSize(tileSize) {}

		TileMapLayer& AddLayer(const std::string& name, int32_t fill = Empty)
		{
			Layers.push_back({ name, std::vector<int32_t>(Width * Height, fill) });
			return Layers.back();
		}

		int32_t GetTile(uint32_t layer, uint32_t x, uint32_t y) const
		{
			if (layer >= Layers.size() || x >= Width || y >= Height) return Empty;
			return Layers[layer].Tiles[y * Width + x];
		}

		void SetTile(uint32_t layer, uint32_t x, uint32_t y, int32_t tile)
		{
			if (layer >= Layers.size() || x >= Width || y >= Height) return;
			Layers[layer].Tiles[y * Width + x] = tile;
		}

		void Fill(uint32_t layer, uint32_t x, uint32_t y, uint32_t width, uint32_t height, int32_t tile)
		{
			for (uint32_t row = y; row < y + height; row++)
				for (uint32_t column = x; column < x + width; column++)
					SetTile(layer, column, row, tile);
		}
	};

	struct MeshComponent {
		Ref<Mesh> m_Mesh = nullptr;

		MeshComponent() = default;
		MeshComponent(const MeshComponent&) = default;
	};

	struct CameraComponent
	{

		SceneCamera Camera;
		bool FixedAspectRatio = false;

		CameraComponent() = default;
		CameraComponent(Vec2f ViewportSize) { Camera.SetViewportSize((uint32_t)ViewportSize.X, (uint32_t)ViewportSize.Y); } 
		CameraComponent(const CameraComponent&) = default;
	};

	struct NativeScriptComponent
	{
		struct Slot
		{
			ScriptableEntity* Instance = nullptr;
			ScriptableEntity*(*InstantiateScript)() = nullptr;
		};

		std::vector<Slot> Scripts;

		NativeScriptComponent() = default;
		NativeScriptComponent(NativeScriptComponent&&) = default;
		NativeScriptComponent& operator=(NativeScriptComponent&&) = default;

		// A copy gets the same scripts, not the running instances
		NativeScriptComponent(const NativeScriptComponent& other)
		{
			for (const Slot& slot : other.Scripts)
				Scripts.push_back({ nullptr, slot.InstantiateScript });
		}

		NativeScriptComponent& operator=(const NativeScriptComponent& other)
		{
			if (this != &other)
				*this = NativeScriptComponent(other);

			return *this;
		}

		template<typename T>
		NativeScriptComponent& Bind()
		{
			Scripts.push_back({ nullptr, []() { return static_cast<ScriptableEntity*>(new T()); } });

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
	};

	template<typename T>
	T* ScriptableEntity::GetScript()
	{
		return GetComponent<NativeScriptComponent>().Get<T>();
	}

	struct ParentEntityComponent
	{
		std::vector<Entity> children;
		bool deleteSelf = false;

		ParentEntityComponent() = default;
		ParentEntityComponent(const ParentEntityComponent&) = default;
	};

	struct RootEntityComponent
	{
		bool VisibleOutsideRenderer = true;
		bool ScreenOverlay = false;
		
		RootEntityComponent() = default;
		RootEntityComponent(const RootEntityComponent&) = default;
	};


	struct AudioSourceComponent
	{
		Ref<AudioSource> Source = CreateRef<AudioSource>();
		bool PlayOnStart = false;

		AudioSourceComponent() = default;
		AudioSourceComponent(const AudioSourceComponent&) = default;
	};

	struct AudioListenerComponent
	{
		bool IsActiveListener = false;

		AudioListenerComponent() = default;
		AudioListenerComponent(const AudioListenerComponent&) = default;
	};


}