#include "SceneSerializer.h"

#include <Thane.h>

namespace YAML {
	template<>
	struct convert<Thane::Vec2i>
	{
		static Node encode(const Thane::Vec2i& rhs)
		{
			Node node;
			node.push_back(rhs.X);
			node.push_back(rhs.Y);
			return node;
		}

		static bool decode(const Node& node, Thane::Vec2i& rhs)
		{
			if (!node.IsSequence() || node.size() != 2)
				return false;

			rhs.X = node[0].as<int>();
			rhs.Y = node[1].as<int>();
			return true;
		}
	};
	template<>
	struct convert<Thane::Vec2f>
	{
		static Node encode(const Thane::Vec2f& rhs)
		{
			Node node;
			node.push_back(rhs.X);
			node.push_back(rhs.Y);
			return node;
		}

		static bool decode(const Node& node, Thane::Vec2f& rhs)
		{
			if (!node.IsSequence() || node.size() != 2)
				return false;

			rhs.X = node[0].as<float>();
			rhs.Y = node[1].as<float>();
			return true;
		}
	};
	template<>
	struct convert<Thane::Vec3f>
	{
		static Node encode(const Thane::Vec3f& rhs)
		{
			Node node;
			node.push_back(rhs.X);
			node.push_back(rhs.Y);
			node.push_back(rhs.Z);
			return node;
		}

		static bool decode(const Node& node, Thane::Vec3f& rhs)
		{
			if (!node.IsSequence() || node.size() != 3)
				return false;

			rhs.X = node[0].as<float>();
			rhs.Y = node[1].as<float>();
			rhs.Z = node[2].as<float>();
			return true;
		}
	};

	template<>
	struct convert<Thane::Vec4f>
	{
		static Node encode(const Thane::Vec4f& rhs)
		{
			Node node;
			node.push_back(rhs.X);
			node.push_back(rhs.Y);
			node.push_back(rhs.Z);
			node.push_back(rhs.W);
			return node;
		}

		static bool decode(const Node& node, Thane::Vec4f& rhs)
		{
			if (!node.IsSequence() || node.size() != 4)
				return false;

			rhs.X = node[0].as<float>();
			rhs.Y = node[1].as<float>();
			rhs.Z = node[2].as<float>();
			rhs.W = node[3].as<float>();
			return true;
		}
	};
}

namespace Thane{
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
		out << YAML::Key << "Shader" << YAML::Value << shaderPath;

		const ShaderBuffer* buffer = material->GetBuffer();
		if (buffer)
		{
			out << YAML::Key << "Values" << YAML::Value << YAML::BeginMap;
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
		std::string shaderPath = node["Shader"].as<std::string>();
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
		if (!buffer || !node["Values"])
			return material;

		for (auto value : node["Values"])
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
		out << YAML::Key << "Entity" << YAML::Value << tagComp.ID.ToString();

		out << YAML::Key << "TagComponent";
			out << YAML::BeginMap; // TagComponent
			out << YAML::Key << "Tag" << YAML::Value << tagComp.Tag;
			out << YAML::EndMap; // TagComponent

		if (entity.HasComponent<TransformComponent>())
		{
			out << YAML::Key << "TransformComponent";
			out << YAML::BeginMap; // TransformComponent

			auto& tc = entity.GetComponent<TransformComponent>();
			out << YAML::Key << "Translation" << YAML::Value << tc.Translation;
			out << YAML::Key << "Rotation" << YAML::Value << tc.Rotation;
			out << YAML::Key << "Scale" << YAML::Value << tc.Scale;
			out << YAML::Key << "Line v0" << YAML::Value << tc.LineCoords[0];
			out << YAML::Key << "Line v1" << YAML::Value << tc.LineCoords[1];
			out << YAML::Key  << "Inherit" << YAML::Value << tc.InheritScale;

			out << YAML::EndMap; // TransformComponent
		}

		if (entity.HasComponent<CameraComponent>())
		{
			out << YAML::Key << "CameraComponent";
			out << YAML::BeginMap; // CameraComponent

			auto& cameraComponent = entity.GetComponent<CameraComponent>();
			auto& camera = cameraComponent.Camera;

			out << YAML::Key << "Camera" << YAML::Value;
			out << YAML::BeginMap; // Camera
			out << YAML::Key << "ProjectionType" << YAML::Value << (int)camera.GetProjectionType();
			out << YAML::Key << "PerspectiveFOV" << YAML::Value << camera.GetPerspectiveVerticalFOV();
			out << YAML::Key << "PerspectiveNear" << YAML::Value << camera.GetPerspectiveNearClip();
			out << YAML::Key << "PerspectiveFar" << YAML::Value << camera.GetPerspectiveFarClip();
			out << YAML::Key << "OrthographicSize" << YAML::Value << camera.GetOrthographicSize();
			out << YAML::Key << "OrthographicNear" << YAML::Value << camera.GetOrthographicNearClip();
			out << YAML::Key << "OrthographicFar" << YAML::Value << camera.GetOrthographicFarClip();
			out << YAML::EndMap; // Camera

			out << YAML::Key << "FixedAspectRatio" << YAML::Value << cameraComponent.FixedAspectRatio;

			out << YAML::EndMap; // CameraComponent
		}

		if (entity.HasComponent<SpriteRendererComponent>())
		{
			out << YAML::Key << "SpriteRendererComponent";
			out << YAML::BeginMap; // SpriteRendererComponent

			auto& spriteRendererComponent = entity.GetComponent<SpriteRendererComponent>();
			out << YAML::Key << "Hidden" << YAML::Value << spriteRendererComponent.Hidden;
			out << YAML::Key << "Color" << YAML::Value << spriteRendererComponent.Color;
			
			out << YAML::Key << "Type";
			switch(spriteRendererComponent.Type)
			{
				case(SpriteRendererComponent::RenderType::QUAD):
				{
					out << YAML::Value << "Quad";
					break;
				}
				case(SpriteRendererComponent::RenderType::LINE):
				{
					out << YAML::Value << "Line";
					break;
				}
				default:
				{
					out << YAML::Value << "None";
				}
			}

			if (spriteRendererComponent.Material)
				out << YAML::Key << "Material" << YAML::Value << SerializedMaterialIndex(spriteRendererComponent.Material);

			Ref<Texture2D> tex = spriteRendererComponent.Texture;

			out << YAML::Key << "Has Tex" << YAML::Value << (bool)tex;
			if (tex)
			{
				out << YAML::Key << "Tex Path" << YAML::Value << VFS::Path(tex->GetPath());
				out << YAML::Key << "Tex Width" << YAML::Value << tex->GetWidth();
				out << YAML::Key << "Tex Height" << YAML::Value << tex->GetHeight();

				out << YAML::Key << "Is TileMap" << YAML::Value << spriteRendererComponent.IsTileMap;
				if (spriteRendererComponent.IsTileMap)
				{
					out << YAML::Key << "Tile Pos" << YAML::Value << spriteRendererComponent.TilePos;
					out << YAML::Key << "Tile Size" << YAML::Value << spriteRendererComponent.TileSize;
					out << YAML::Key << "Tile Resolution" << YAML::Value << spriteRendererComponent.ParentTileMap->GetResolution();
				}
				
			}
			
			out << YAML::EndMap; // SpriteRendererComponent
		}

        if (entity.HasComponent<AudioListenerComponent>())
		{
			out << YAML::Key << "AudioListenerComponent";
			out << YAML::Value;
			out << YAML::BeginMap;
			out << YAML::Key << "Main Listener" << YAML::Value << entity.GetComponent<AudioListenerComponent>().IsActiveListener;
			out << YAML::EndMap;
		}

        if (entity.HasComponent<AudioSourceComponent>())
		{
			auto& asc = entity.GetComponent<AudioSourceComponent>();

			out << YAML::Key << "AudioSourceComponent";
			out << YAML::Value;
			out << YAML::BeginMap;
			out << YAML::Key << "Path" << YAML::Value << VFS::Path(asc.Source->GetFilePath());
			out << YAML::Key << "Loop" << YAML::Value << asc.Source->GetLoop();
			out << YAML::Key << "Spatial" << YAML::Value << asc.Source->GetSpatial();
			out << YAML::Key << "Gain" << YAML::Value << asc.Source->GetGain();
			out << YAML::Key << "Pitch" << YAML::Value << asc.Source->GetPitch();
			out << YAML::Key << "PlayOnStart" << YAML::Value << asc.PlayOnStart;
			out << YAML::EndMap;
		}

		if (entity.HasComponent<RootEntityComponent>())
		{
			out << YAML::Key << "RootEntityComponent";
			out << YAML::Value;
			out << YAML::BeginMap;
			out << YAML::Key << "Visible" << YAML::Value << entity.GetComponent<RootEntityComponent>().VisibleOutsideRenderer;
			out << YAML::EndMap;
		}

		if (entity.HasComponent<MeshComponent>())
		{
			Ref<Mesh> mesh = entity.GetComponent<MeshComponent>().m_Mesh;
			out << YAML::Key << "MeshComponent";
			out << YAML::BeginMap; // MeshComponent
			out << YAML::Key << "Path" << YAML::Value << (mesh ? VFS::Path(mesh->GetFilePath()) : std::string());
			out << YAML::EndMap; // MeshComponent
		}

		if (entity.HasComponent<ParentEntityComponent>())
		{
			if (entity.GetComponent<ParentEntityComponent>().children.size() > 0)
			{
				out << YAML::Key << "ParentEntityComponent";

				out << YAML::BeginMap << YAML::Key << "Children" << YAML::Value << YAML::BeginSeq;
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
		out << YAML::Key << "Scene" << YAML::Value << "Untitled";
		out << YAML::Key << "Entities" << YAML::Value << YAML::BeginSeq;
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

		out << YAML::Key << "Materials" << YAML::Value << YAML::BeginSeq;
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
		if (!data["Scene"])
			return false;

		std::string sceneName = data["Scene"].as<std::string>();

		std::unordered_map<std::string, Ref<Shader>> shaders;
		s_DeserializedMaterials.clear();
		if (auto materials = data["Materials"])
		{
			for (auto material : materials)
				s_DeserializedMaterials.push_back(DeserializeMaterial(material, shaders));
		}

		deserializeTileMaps.clear();
		auto entities = data["Entities"];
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
		auto tagComponent = entity["TagComponent"];
		if (tagComponent)
		{
			name = tagComponent["Tag"].as<std::string>();
		}

		Entity deserializedEntity = SceneAttached->CreateEntity(name);

		GUID id = GUID::FromString(entity["Entity"].as<std::string>());
		if (id.IsValid())
			deserializedEntity.GetComponent<TagComponent>().ID = id;

		auto transformComponent = entity["TransformComponent"];
		if (transformComponent)
		{
			// Entities always have transforms
			auto& tc = deserializedEntity.GetComponent<TransformComponent>();
			tc.Translation = transformComponent["Translation"].as<Vec3f>();
			tc.Rotation = transformComponent["Rotation"].as<Vec3f>();
			tc.Scale = transformComponent["Scale"].as<Vec3f>();
			tc.LineCoords[0] = transformComponent["Line v0"].as<Vec3f>();
			tc.LineCoords[1] = transformComponent["Line v0"].as<Vec3f>();
			tc.InheritScale = transformComponent["Inherit"].as<bool>();
		}

		auto cameraComponent = entity["CameraComponent"];
		if (cameraComponent)
		{
			auto& cc = deserializedEntity.AddComponent<CameraComponent>();

			auto cameraProps = cameraComponent["Camera"];
			cc.Camera.SetProjectionType((SceneCamera::ProjectionType)cameraProps["ProjectionType"].as<int>());

			cc.Camera.SetPerspectiveVerticalFOV(cameraProps["PerspectiveFOV"].as<float>());
			cc.Camera.SetPerspectiveNearClip(cameraProps["PerspectiveNear"].as<float>());
			cc.Camera.SetPerspectiveFarClip(cameraProps["PerspectiveFar"].as<float>());

			cc.Camera.SetOrthographicSize(cameraProps["OrthographicSize"].as<float>());
			cc.Camera.SetOrthographicNearClip(cameraProps["OrthographicNear"].as<float>());
			cc.Camera.SetOrthographicFarClip(cameraProps["OrthographicFar"].as<float>());

			cc.FixedAspectRatio = cameraComponent["FixedAspectRatio"].as<bool>();
			cc.Camera.SetFixedAspectRatio(cc.FixedAspectRatio);
		}

		auto spriteRendererComponent = entity["SpriteRendererComponent"];
		if (spriteRendererComponent)
		{
			auto& src = deserializedEntity.AddComponent<SpriteRendererComponent>();
			src.Color = spriteRendererComponent["Color"].as<Vec4f>();
			src.Hidden = spriteRendererComponent["Hidden"].as<bool>();
			std::string t = spriteRendererComponent["Type"].as<std::string>();
			
			
			if(t == "Quad")			{ src.Type = SpriteRendererComponent::RenderType::QUAD; }
			else if(t == "Line") 	{ src.Type = SpriteRendererComponent::RenderType::LINE; }
			else 					{ src.Type = SpriteRendererComponent::RenderType::NONE; }
			//

			if (spriteRendererComponent["Material"])
			{
				int index = spriteRendererComponent["Material"].as<int>();
				if (index >= 0 && index < (int)s_DeserializedMaterials.size())
					src.Material = s_DeserializedMaterials[index];
			}

			if (spriteRendererComponent["Has Tex"].as<bool>())
			{
				std::string path = spriteRendererComponent["Tex Path"].as<std::string>();
				if (path.empty() || !VFS::Exists(path)) 
				{
					LOG_ERR("While loading entity, the following texture was unable to be loaded ..\n %s\n", path.c_str());
				}
				else
				{
					src.IsTileMap = spriteRendererComponent["Is TileMap"].as<bool>();
					if (spriteRendererComponent["Is TileMap"].as<bool>())
					{
						Ref<TileMap> tm;
						if (deserializeTileMaps.find(path) != deserializeTileMaps.end())
						{
							tm = deserializeTileMaps[path];
						}	
						else
						{
							Vec2i res = spriteRendererComponent["Tile Resolution"].as<Vec2i>();
							tm = CreateRef<TileMap>(VFS::AbsolutePath(path), res.X, res.Y);
							deserializeTileMaps[path] = tm;
						}
						src.TilePos = spriteRendererComponent["Tile Pos"].as<Vec2i>();
						src.TileSize = spriteRendererComponent["Tile Size"].as<Vec2i>();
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

        auto audioListenerComponent = entity["AudioListenerComponent"];
        if (audioListenerComponent)
        {
            auto& listenerComp = deserializedEntity.AddComponent<AudioListenerComponent>();
            listenerComp.IsActiveListener = audioListenerComponent["Main Listener"].as<bool>();
        }

        auto audioSourceComponent = entity["AudioSourceComponent"];
        if (audioSourceComponent)
        {
            std::string path = audioSourceComponent["Path"].as<std::string>();
            bool loop = audioSourceComponent["Loop"].as<bool>();
            bool spatial = audioSourceComponent["Spatial"].as<bool>();
            float gain = audioSourceComponent["Gain"].as<float>();
            float pitch = audioSourceComponent["Pitch"].as<float>();

            auto& sourceComp = deserializedEntity.AddComponent<AudioSourceComponent>();
            sourceComp.PlayOnStart = audioSourceComponent["PlayOnStart"].as<bool>(false);

            if (!path.empty())
                sourceComp.Source = AudioSource::LoadFromFile(VFS::AbsolutePath(path), spatial, loop, gain, pitch);
        }

		auto rootEntityComponent = entity["RootEntityComponent"];
		if (rootEntityComponent)
			deserializedEntity.GetComponent<RootEntityComponent>().VisibleOutsideRenderer = rootEntityComponent["Visible"].as<bool>();
		else
			deserializedEntity.RemoveComponent<RootEntityComponent>();

		auto meshComponent = entity["MeshComponent"];
		if (meshComponent)
		{
			auto& mc = deserializedEntity.AddComponent<MeshComponent>();
			std::string path = meshComponent["Path"].as<std::string>();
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

		auto parentEntityComponent = entity["ParentEntityComponent"];
		if (parentEntityComponent)
		{
			deserializedEntity.AddComponent<ParentEntityComponent>();

			auto children = parentEntityComponent["Children"];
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