#include "SceneSerializer.h"

#include <Thane.h>
#include <Math/MathYAML.h>

namespace Thane{
	namespace SceneKeys {
		constexpr char Scene[]       = "Scene";
		constexpr char Entities[]    = "Entities";
		constexpr char Entity[]      = "Entity";
		constexpr char Materials[]   = "Materials";

		constexpr char DefaultName[] = "Untitled";
	}

	namespace ComponentKeys {
		constexpr char Tag[]            = "TagComponent";
		constexpr char Transform[]      = "TransformComponent";
		constexpr char RootEntity[]     = "RootEntityComponent";
		constexpr char ParentEntity[]   = "ParentEntityComponent";

		constexpr char Camera[]         = "CameraComponent";
		constexpr char SpriteRenderer[] = "SpriteRendererComponent";
		constexpr char Mesh[]           = "MeshComponent";

		constexpr char AudioListener[]  = "AudioListenerComponent";
		constexpr char AudioSource[]    = "AudioSourceComponent";
	}

	namespace EntityKeys {
		constexpr char Tag[]      = "Tag";
		constexpr char Visible[]  = "Visible";
		constexpr char Children[] = "Children";
	}

	namespace TransformKeys {
		constexpr char Translation[]  = "Translation";
		constexpr char Rotation[]     = "Rotation";
		constexpr char Scale[]        = "Scale";
		constexpr char InheritScale[] = "Inherit";

		constexpr char LineStart[]    = "Line v0";
		constexpr char LineEnd[]      = "Line v1";
	}

	namespace CameraKeys {
		constexpr char Camera[]           = "Camera";
		constexpr char ProjectionType[]   = "ProjectionType";
		constexpr char FixedAspectRatio[] = "FixedAspectRatio";

		constexpr char PerspectiveFOV[]   = "PerspectiveFOV";
		constexpr char PerspectiveNear[]  = "PerspectiveNear";
		constexpr char PerspectiveFar[]   = "PerspectiveFar";

		constexpr char OrthographicSize[] = "OrthographicSize";
		constexpr char OrthographicNear[] = "OrthographicNear";
		constexpr char OrthographicFar[]  = "OrthographicFar";
	}

	namespace SpriteKeys {
		constexpr char Hidden[]         = "Hidden";
		constexpr char Color[]          = "Color";
		constexpr char Type[]           = "Type";
		constexpr char Material[]       = "Material";

		constexpr char HasTexture[]     = "Has Tex";
		constexpr char TexturePath[]    = "Tex Path";
		constexpr char TextureWidth[]   = "Tex Width";
		constexpr char TextureHeight[]  = "Tex Height";

		constexpr char IsTileMap[]      = "Is TileMap";
		constexpr char TilePosition[]   = "Tile Pos";
		constexpr char TileSize[]       = "Tile Size";
		constexpr char TileResolution[] = "Tile Resolution";
	}

	namespace SpriteTypes {
		constexpr char Quad[] = "Quad";
		constexpr char Line[] = "Line";
		constexpr char None[] = "None";
	}

	namespace MaterialKeys {
		constexpr char Shader[] = "Shader";
		constexpr char Values[] = "Values";
	}

	namespace AudioKeys {
		constexpr char MainListener[] = "Main Listener";
		constexpr char PlayOnStart[]  = "PlayOnStart";

		constexpr char Loop[]         = "Loop";
		constexpr char Spatial[]      = "Spatial";
		constexpr char Gain[]         = "Gain";
		constexpr char Pitch[]        = "Pitch";
	}

	namespace SourceKeys {
		constexpr char Path[] = "Path";
	}

	YAML::Emitter& operator<<(YAML::Emitter& out, const Vec2i& v)
	{
		out << YAML::Flow;
		out << YAML::BeginSeq << v.X << v.Y << YAML::EndSeq;
		return out;
	}

	YAML::Emitter& operator<<(YAML::Emitter& out, const Vec2f& v)
	{
		out << YAML::Flow;
		out << YAML::BeginSeq << v.X << v.Y << YAML::EndSeq;
		return out;
	}

	YAML::Emitter& operator<<(YAML::Emitter& out, const Vec3f& v)
	{
		out << YAML::Flow;
		out << YAML::BeginSeq << v.X << v.Y << v.Z << YAML::EndSeq;
		return out;
	}

	YAML::Emitter& operator<<(YAML::Emitter& out, const Vec4f& v)
	{
		out << YAML::Flow;
		out << YAML::BeginSeq << v.X << v.Y << v.Z << v.W << YAML::EndSeq;
		return out;
	}

	static std::vector<Ref<Material>> s_SerializedMaterials;
	static std::vector<Ref<Material>> s_DeserializedMaterials;

	static int SerializedMaterialIndex(const Ref<Material>& material)
	{
		auto it = std::find(s_SerializedMaterials.begin(), s_SerializedMaterials.end(), material);
		if (it != s_SerializedMaterials.end())
			return (int)(it - s_SerializedMaterials.begin());

		s_SerializedMaterials.push_back(material);
		return (int)s_SerializedMaterials.size() - 1;
	}

	static void SerializeMaterial(YAML::Emitter& out, const Ref<Material>& material)
	{
		std::string shaderPath = VFS::Path(material->GetShader()->GetPath());
		std::string extension = Shader::FileExtension();
		if (shaderPath.size() > extension.size() && shaderPath.substr(shaderPath.size() - extension.size()) == extension)
			shaderPath = shaderPath.substr(0, shaderPath.size() - extension.size());

		out << YAML::BeginMap;
		out << YAML::Key << MaterialKeys::Shader << YAML::Value << shaderPath;

		const ShaderBuffer* buffer = material->GetBuffer();
		if (buffer)
		{
			out << YAML::Key << MaterialKeys::Values << YAML::Value << YAML::BeginMap;
			for (auto& [name, uniform] : buffer->Uniforms)
			{
				switch (uniform.GetType())
				{
					case ShaderUniformType::Bool:	out << YAML::Key << name << YAML::Value << material->Get<bool>(name); break;
					case ShaderUniformType::Int:	out << YAML::Key << name << YAML::Value << material->Get<int>(name); break;
					case ShaderUniformType::Float:	out << YAML::Key << name << YAML::Value << material->Get<float>(name); break;
					case ShaderUniformType::Vec2:	out << YAML::Key << name << YAML::Value << material->Get<Vec2f>(name); break;
					case ShaderUniformType::Vec3:	out << YAML::Key << name << YAML::Value << material->Get<Vec3f>(name); break;
					case ShaderUniformType::Vec4:	out << YAML::Key << name << YAML::Value << material->Get<Vec4f>(name); break;
					default: break;
				}
			}
			out << YAML::EndMap;
		}

		out << YAML::EndMap;
	}

	static Ref<Material> DeserializeMaterial(const YAML::Node& node, std::unordered_map<std::string, Ref<Shader>>& shaders)
	{
		std::string shaderPath = node[MaterialKeys::Shader].as<std::string>();
		std::string absolutePath = VFS::AbsolutePath(shaderPath + Shader::FileExtension());
		if (!VFS::Exists(absolutePath, true))
		{
			LOG_ERR("While loading a material, the following shader was unable to be loaded ..\n %s\n", absolutePath.c_str());
			return nullptr;
		}

		Ref<Shader>& shader = shaders[shaderPath];
		if (!shader)
			shader = Shader::Create(VFS::AbsolutePath(shaderPath));

		Ref<Material> material = Material::Create(shader);
		const ShaderBuffer* buffer = material->GetBuffer();
		if (!buffer || !node[MaterialKeys::Values])
			return material;

		for (auto value : node[MaterialKeys::Values])
		{
			std::string name = value.first.as<std::string>();
			auto uniform = buffer->Uniforms.find(name);
			if (uniform == buffer->Uniforms.end())
				continue;

			switch (uniform->second.GetType())
			{
				case ShaderUniformType::Bool:	material->Set(name, value.second.as<bool>()); break;
				case ShaderUniformType::Int:	material->Set(name, value.second.as<int>()); break;
				case ShaderUniformType::Float:	material->Set(name, value.second.as<float>()); break;
				case ShaderUniformType::Vec2:	material->Set(name, value.second.as<Vec2f>()); break;
				case ShaderUniformType::Vec3:	material->Set(name, value.second.as<Vec3f>()); break;
				case ShaderUniformType::Vec4:	material->Set(name, value.second.as<Vec4f>()); break;
				default: break;
			}
		}

		return material;
	}

	static void SerializeEntity(YAML::Emitter& out, Entity entity)
	{
		out << YAML::BeginMap; // Entity

		auto& tagComp = entity.GetComponent<TagComponent>();
		out << YAML::Key << SceneKeys::Entity << YAML::Value << tagComp.ID.ToString();

		out << YAML::Key << ComponentKeys::Tag;
			out << YAML::BeginMap; // TagComponent
			out << YAML::Key << EntityKeys::Tag << YAML::Value << tagComp.Tag;
			out << YAML::EndMap; // TagComponent

		if (entity.HasComponent<TransformComponent>())
		{
			out << YAML::Key << ComponentKeys::Transform;
			out << YAML::BeginMap; // TransformComponent

			auto& tc = entity.GetComponent<TransformComponent>();
			out << YAML::Key << TransformKeys::Translation << YAML::Value << tc.Translation;
			out << YAML::Key << TransformKeys::Rotation << YAML::Value << tc.Rotation;
			out << YAML::Key << TransformKeys::Scale << YAML::Value << tc.Scale;
			out << YAML::Key << TransformKeys::LineStart << YAML::Value << tc.LineCoords[0];
			out << YAML::Key << TransformKeys::LineEnd << YAML::Value << tc.LineCoords[1];
			out << YAML::Key  << TransformKeys::InheritScale << YAML::Value << tc.InheritScale;

			out << YAML::EndMap; // TransformComponent
		}

		if (entity.HasComponent<CameraComponent>())
		{
			out << YAML::Key << ComponentKeys::Camera;
			out << YAML::BeginMap; // CameraComponent

			auto& cameraComponent = entity.GetComponent<CameraComponent>();
			auto& camera = cameraComponent.Camera;

			out << YAML::Key << CameraKeys::Camera << YAML::Value;
			out << YAML::BeginMap; // Camera
			out << YAML::Key << CameraKeys::ProjectionType << YAML::Value << (int)camera.GetProjectionType();
			out << YAML::Key << CameraKeys::PerspectiveFOV << YAML::Value << camera.GetPerspectiveVerticalFOV();
			out << YAML::Key << CameraKeys::PerspectiveNear << YAML::Value << camera.GetPerspectiveNearClip();
			out << YAML::Key << CameraKeys::PerspectiveFar << YAML::Value << camera.GetPerspectiveFarClip();
			out << YAML::Key << CameraKeys::OrthographicSize << YAML::Value << camera.GetOrthographicSize();
			out << YAML::Key << CameraKeys::OrthographicNear << YAML::Value << camera.GetOrthographicNearClip();
			out << YAML::Key << CameraKeys::OrthographicFar << YAML::Value << camera.GetOrthographicFarClip();
			out << YAML::EndMap; // Camera

			out << YAML::Key << CameraKeys::FixedAspectRatio << YAML::Value << cameraComponent.FixedAspectRatio;

			out << YAML::EndMap; // CameraComponent
		}

		if (entity.HasComponent<SpriteRendererComponent>())
		{
			out << YAML::Key << ComponentKeys::SpriteRenderer;
			out << YAML::BeginMap; // SpriteRendererComponent

			auto& spriteRendererComponent = entity.GetComponent<SpriteRendererComponent>();
			out << YAML::Key << SpriteKeys::Hidden << YAML::Value << spriteRendererComponent.Hidden;
			out << YAML::Key << SpriteKeys::Color << YAML::Value << spriteRendererComponent.Color;
			
			out << YAML::Key << SpriteKeys::Type;
			switch(spriteRendererComponent.Type)
			{
				case(SpriteRendererComponent::RenderType::QUAD):
				{
					out << YAML::Value << SpriteTypes::Quad;
					break;
				}
				case(SpriteRendererComponent::RenderType::LINE):
				{
					out << YAML::Value << SpriteTypes::Line;
					break;
				}
				default:
				{
					out << YAML::Value << SpriteTypes::None;
				}
			}

			if (spriteRendererComponent.Material)
				out << YAML::Key << SpriteKeys::Material << YAML::Value << SerializedMaterialIndex(spriteRendererComponent.Material);

			Ref<Texture2D> tex = spriteRendererComponent.Texture;

			out << YAML::Key << SpriteKeys::HasTexture << YAML::Value << (bool)tex;
			if (tex)
			{
				out << YAML::Key << SpriteKeys::TexturePath << YAML::Value << VFS::Path(tex->GetPath());
				out << YAML::Key << SpriteKeys::TextureWidth << YAML::Value << tex->GetWidth();
				out << YAML::Key << SpriteKeys::TextureHeight << YAML::Value << tex->GetHeight();

				out << YAML::Key << SpriteKeys::IsTileMap << YAML::Value << spriteRendererComponent.IsTileMap;
				if (spriteRendererComponent.IsTileMap)
				{
					out << YAML::Key << SpriteKeys::TilePosition << YAML::Value << spriteRendererComponent.TilePos;
					out << YAML::Key << SpriteKeys::TileSize << YAML::Value << spriteRendererComponent.TileSize;
					out << YAML::Key << SpriteKeys::TileResolution << YAML::Value << spriteRendererComponent.ParentTileMap->GetResolution();
				}
				
			}
			
			out << YAML::EndMap; // SpriteRendererComponent
		}

        if (entity.HasComponent<AudioListenerComponent>())
		{
			out << YAML::Key << ComponentKeys::AudioListener;
			out << YAML::Value;
			out << YAML::BeginMap;
			out << YAML::Key << AudioKeys::MainListener << YAML::Value << entity.GetComponent<AudioListenerComponent>().IsActiveListener;
			out << YAML::EndMap;
		}

        if (entity.HasComponent<AudioSourceComponent>())
		{
			auto& asc = entity.GetComponent<AudioSourceComponent>();

			out << YAML::Key << ComponentKeys::AudioSource;
			out << YAML::Value;
			out << YAML::BeginMap;
			out << YAML::Key << SourceKeys::Path << YAML::Value << VFS::Path(asc.Source->GetFilePath());
			out << YAML::Key << AudioKeys::Loop << YAML::Value << asc.Source->GetLoop();
			out << YAML::Key << AudioKeys::Spatial << YAML::Value << asc.Source->GetSpatial();
			out << YAML::Key << AudioKeys::Gain << YAML::Value << asc.Source->GetGain();
			out << YAML::Key << AudioKeys::Pitch << YAML::Value << asc.Source->GetPitch();
			out << YAML::Key << AudioKeys::PlayOnStart << YAML::Value << asc.PlayOnStart;
			out << YAML::EndMap;
		}

		if (entity.HasComponent<RootEntityComponent>())
		{
			out << YAML::Key << ComponentKeys::RootEntity;
			out << YAML::Value;
			out << YAML::BeginMap;
			out << YAML::Key << EntityKeys::Visible << YAML::Value << entity.GetComponent<RootEntityComponent>().VisibleOutsideRenderer;
			out << YAML::EndMap;
		}

		if (entity.HasComponent<MeshComponent>())
		{
			Ref<Mesh> mesh = entity.GetComponent<MeshComponent>().m_Mesh;
			out << YAML::Key << ComponentKeys::Mesh;
			out << YAML::BeginMap; // MeshComponent
			out << YAML::Key << SourceKeys::Path << YAML::Value << (mesh ? VFS::Path(mesh->GetFilePath()) : std::string());
			out << YAML::EndMap; // MeshComponent
		}

		if (entity.HasComponent<ParentEntityComponent>())
		{
			if (entity.GetComponent<ParentEntityComponent>().children.size() > 0)
			{
				out << YAML::Key << ComponentKeys::ParentEntity;

				out << YAML::BeginMap << YAML::Key << EntityKeys::Children << YAML::Value << YAML::BeginSeq;
				for (auto entity : entity.GetComponent<ParentEntityComponent>().children)
				{
					if (entity.IsValid())
					{
						SerializeEntity(out, entity);
					}
				}
				out << YAML::EndSeq << YAML::EndMap;
			}
		}


		out << YAML::EndMap; // Entity
	}

    void SceneSerializer::SerializeTxt(std::string path)
	{
		YAML::Emitter out;
		out << YAML::BeginMap;
		out << YAML::Key << SceneKeys::Scene << YAML::Value << SceneKeys::DefaultName;
		out << YAML::Key << SceneKeys::Entities << YAML::Value << YAML::BeginSeq;
		s_SerializedMaterials.clear();
		SceneAttached->Registry.each([&](auto entityID)
		{
			Entity entity = { entityID, SceneAttached.get() };
			if (!entity)
				return;

			if (entity.HasComponent<RootEntityComponent>())
			{
				if (entity.GetComponent<RootEntityComponent>().VisibleOutsideRenderer)
				{
					SerializeEntity(out, entity);
				}
			}
		});
		out << YAML::EndSeq;

		out << YAML::Key << SceneKeys::Materials << YAML::Value << YAML::BeginSeq;
		for (const Ref<Material>& material : s_SerializedMaterials)
			SerializeMaterial(out, material);
		out << YAML::EndSeq;
		s_SerializedMaterials.clear();

		out << YAML::EndMap;

		std::ofstream fout(path);
		fout << out.c_str();
	}

    void SceneSerializer::SerializeBin(std::string path)
	{
	}


	//	Map to ensure that we dont load the same tilemap a million times
	std::unordered_map<std::string, Ref<TileMap>> deserializeTileMaps;

    bool SceneSerializer::DeserializeTxt(std::string path)
	{
		std::ifstream stream(path);
		std::stringstream strStream;
		strStream << stream.rdbuf();

		YAML::Node data = YAML::Load(strStream.str());
		if (!data[SceneKeys::Scene])
			return false;

		std::string sceneName = data[SceneKeys::Scene].as<std::string>();

		std::unordered_map<std::string, Ref<Shader>> shaders;
		s_DeserializedMaterials.clear();
		if (auto materials = data[SceneKeys::Materials])
		{
			for (auto material : materials)
				s_DeserializedMaterials.push_back(DeserializeMaterial(material, shaders));
		}

		deserializeTileMaps.clear();
		auto entities = data[SceneKeys::Entities];
		if (entities)
		{
			for (auto entity : entities)
			{
				DeserializeEntity(entity);
			}
		}
		deserializeTileMaps.clear();
		s_DeserializedMaterials.clear();

		return true;
	}	

	
	Entity SceneSerializer::DeserializeEntity(YAML::detail::iterator_value& entity)
	{
		std::string name;
		auto tagComponent = entity[ComponentKeys::Tag];
		if (tagComponent)
		{
			name = tagComponent[EntityKeys::Tag].as<std::string>();
		}

		Entity deserializedEntity = SceneAttached->CreateEntity(name);

		GUID id = GUID::FromString(entity[SceneKeys::Entity].as<std::string>());
		if (id.IsValid())
			deserializedEntity.GetComponent<TagComponent>().ID = id;

		auto transformComponent = entity[ComponentKeys::Transform];
		if (transformComponent)
		{
			// Entities always have transforms
			auto& tc = deserializedEntity.GetComponent<TransformComponent>();
			tc.Translation = transformComponent[TransformKeys::Translation].as<Vec3f>();
			tc.Rotation = transformComponent[TransformKeys::Rotation].as<Vec3f>();
			tc.Scale = transformComponent[TransformKeys::Scale].as<Vec3f>();
			tc.LineCoords[0] = transformComponent[TransformKeys::LineStart].as<Vec3f>();
			tc.LineCoords[1] = transformComponent[TransformKeys::LineEnd].as<Vec3f>();
			tc.InheritScale = transformComponent[TransformKeys::InheritScale].as<bool>();
		}

		auto cameraComponent = entity[ComponentKeys::Camera];
		if (cameraComponent)
		{
			auto& cc = deserializedEntity.AddComponent<CameraComponent>();

			auto cameraProps = cameraComponent[CameraKeys::Camera];
			cc.Camera.SetProjectionType((SceneCamera::ProjectionType)cameraProps[CameraKeys::ProjectionType].as<int>());

			cc.Camera.SetPerspectiveVerticalFOV(cameraProps[CameraKeys::PerspectiveFOV].as<float>());
			cc.Camera.SetPerspectiveNearClip(cameraProps[CameraKeys::PerspectiveNear].as<float>());
			cc.Camera.SetPerspectiveFarClip(cameraProps[CameraKeys::PerspectiveFar].as<float>());

			cc.Camera.SetOrthographicSize(cameraProps[CameraKeys::OrthographicSize].as<float>());
			cc.Camera.SetOrthographicNearClip(cameraProps[CameraKeys::OrthographicNear].as<float>());
			cc.Camera.SetOrthographicFarClip(cameraProps[CameraKeys::OrthographicFar].as<float>());

			cc.FixedAspectRatio = cameraComponent[CameraKeys::FixedAspectRatio].as<bool>();
			cc.Camera.SetFixedAspectRatio(cc.FixedAspectRatio);
		}

		auto spriteRendererComponent = entity[ComponentKeys::SpriteRenderer];
		if (spriteRendererComponent)
		{
			auto& src = deserializedEntity.AddComponent<SpriteRendererComponent>();
			src.Color = spriteRendererComponent[SpriteKeys::Color].as<Vec4f>();
			src.Hidden = spriteRendererComponent[SpriteKeys::Hidden].as<bool>();
			std::string t = spriteRendererComponent[SpriteKeys::Type].as<std::string>();
			
			
			if(t == SpriteTypes::Quad)			{ src.Type = SpriteRendererComponent::RenderType::QUAD; }
			else if(t == SpriteTypes::Line) 	{ src.Type = SpriteRendererComponent::RenderType::LINE; }
			else 					{ src.Type = SpriteRendererComponent::RenderType::NONE; }
			//

			if (spriteRendererComponent[SpriteKeys::Material])
			{
				int index = spriteRendererComponent[SpriteKeys::Material].as<int>();
				if (index >= 0 && index < (int)s_DeserializedMaterials.size())
					src.Material = s_DeserializedMaterials[index];
			}

			if (spriteRendererComponent[SpriteKeys::HasTexture].as<bool>())
			{
				std::string path = spriteRendererComponent[SpriteKeys::TexturePath].as<std::string>();
				if (path.empty() || !VFS::Exists(path)) 
				{
					LOG_ERR("While loading entity, the following texture was unable to be loaded ..\n %s\n", path.c_str());
				}
				else
				{
					src.IsTileMap = spriteRendererComponent[SpriteKeys::IsTileMap].as<bool>();
					if (spriteRendererComponent[SpriteKeys::IsTileMap].as<bool>())
					{
						Ref<TileMap> tm;
						if (deserializeTileMaps.find(path) != deserializeTileMaps.end())
						{
							tm = deserializeTileMaps[path];
						}	
						else
						{
							Vec2i res = spriteRendererComponent[SpriteKeys::TileResolution].as<Vec2i>();
							tm = CreateRef<TileMap>(VFS::AbsolutePath(path), res.X, res.Y);
							deserializeTileMaps[path] = tm;
						}
						src.TilePos = spriteRendererComponent[SpriteKeys::TilePosition].as<Vec2i>();
						src.TileSize = spriteRendererComponent[SpriteKeys::TileSize].as<Vec2i>();
						src.ParentTileMap = tm;

						src.Texture = tm->GetTileAt(src.TilePos.X, src.TilePos.Y, src.TileSize.X, src.TileSize.Y);
					}
					else
					{
						src.Texture = Texture2D::Create(VFS::AbsolutePath(path));
					}
					
				}
			}
		}

        auto audioListenerComponent = entity[ComponentKeys::AudioListener];
        if (audioListenerComponent)
        {
            auto& listenerComp = deserializedEntity.AddComponent<AudioListenerComponent>();
            listenerComp.IsActiveListener = audioListenerComponent[AudioKeys::MainListener].as<bool>();
        }

        auto audioSourceComponent = entity[ComponentKeys::AudioSource];
        if (audioSourceComponent)
        {
            std::string path = audioSourceComponent[SourceKeys::Path].as<std::string>();
            bool loop = audioSourceComponent[AudioKeys::Loop].as<bool>();
            bool spatial = audioSourceComponent[AudioKeys::Spatial].as<bool>();
            float gain = audioSourceComponent[AudioKeys::Gain].as<float>();
            float pitch = audioSourceComponent[AudioKeys::Pitch].as<float>();

            auto& sourceComp = deserializedEntity.AddComponent<AudioSourceComponent>();
            sourceComp.PlayOnStart = audioSourceComponent[AudioKeys::PlayOnStart].as<bool>(false);

            if (!path.empty())
                sourceComp.Source = AudioSource::LoadFromFile(VFS::AbsolutePath(path), spatial, loop, gain, pitch);
        }

		auto rootEntityComponent = entity[ComponentKeys::RootEntity];
		if (rootEntityComponent)
			deserializedEntity.GetComponent<RootEntityComponent>().VisibleOutsideRenderer = rootEntityComponent[EntityKeys::Visible].as<bool>();
		else
			deserializedEntity.RemoveComponent<RootEntityComponent>();

		auto meshComponent = entity[ComponentKeys::Mesh];
		if (meshComponent)
		{
			auto& mc = deserializedEntity.AddComponent<MeshComponent>();
			std::string path = meshComponent[SourceKeys::Path].as<std::string>();
			std::string absolutePath = VFS::AbsolutePath(path);
			if (path.empty() || !VFS::Exists(absolutePath, true))
			{
				LOG_ERR("While loading entity, the following mesh was unable to be loaded ..\n %s\n", path.c_str());
			}
			else
			{
				mc.m_Mesh = CreateRef<Mesh>(absolutePath);
				mc.m_Mesh->SetEntityID((int)deserializedEntity.GetID());
			}
		}

		auto parentEntityComponent = entity[ComponentKeys::ParentEntity];
		if (parentEntityComponent)
		{
			deserializedEntity.AddComponent<ParentEntityComponent>();

			auto children = parentEntityComponent[EntityKeys::Children];
			for (auto child : children)
			{
				Entity newChild = DeserializeEntity(child);
				deserializedEntity.GetComponent<ParentEntityComponent>().children.push_back(newChild);
			}
		}

		return deserializedEntity;
	}

    
	bool SceneSerializer::DeserializeBin(std::string path)
	{
		return false;
	}
}