#include "Mesh.h"

#include <cfloat>
#include <map>

#include <yaml-cpp/yaml.h>

#include <Math/Math.h>
#include <Math/MathYAML.h>

#include <Graphics/Renderer.h>
#include <Graphics/Buffer.h>

#include <Graphics/Shader.h>
#include <Graphics/ShaderNames.h>
#include <Graphics/Pipeline.h>
#include <Graphics/Texture.h>
#include <Graphics/GraphicsContext.h>
#include <Graphics/Image.h>
#include <Utils/FileIO.h>

namespace Thane {

	namespace VertexAttributes {
		constexpr char Position[]    = "a_Position";
		constexpr char Normal[]      = "a_Normal";
		constexpr char Tangent[]     = "a_Tangent";
		constexpr char Binormal[]    = "a_Binormal";
		constexpr char TexCoord[]    = "a_TexCoord";
		constexpr char BoneIDs[]     = "a_BoneIDs";
		constexpr char BoneWeights[] = "a_BoneWeights";
	}

	namespace MeshKeys {
		constexpr char Submeshes[]  = "Submeshes";
		constexpr char Name[]       = "Name";
		constexpr char BaseVertex[] = "BaseVertex";
		constexpr char BaseIndex[]  = "BaseIndex";
		constexpr char IndexCount[] = "IndexCount";
		constexpr char Material[]   = "Material";
		constexpr char Min[]        = "Min";
		constexpr char Max[]        = "Max";

		constexpr char Materials[]  = "Materials";
		constexpr char Color[]      = "Color";
		constexpr char Picture[]    = "Picture";
	}

	namespace MeshChunks {
		constexpr char Vertices[] = "Vertices";
		constexpr char Indices[]  = "Indices";
	}

	template<typename T>
	static std::vector<uint8_t> ToBytes(const std::vector<T>& values)
	{
		const uint8_t* bytes = (const uint8_t*)values.data();
		return std::vector<uint8_t>(bytes, bytes + values.size() * sizeof(T));
	}

	template<typename T>
	static std::vector<T> FromBytes(const std::vector<uint8_t>& bytes)
	{
		std::vector<T> values(bytes.size() / sizeof(T));
		memcpy(values.data(), bytes.data(), values.size() * sizeof(T));
		return values;
	}

	Mesh::Mesh(const std::string& filename)
	{
		Import(std::filesystem::u8path(filename));
	}

	bool Mesh::Import(const std::filesystem::path& source)
	{
		try
		{
			Mesh imported;
			if (imported.Read(source))
			{
				if (!HasSameContent(imported))
				{
					TakeContent(imported);
					MarkDirty();
				}

				return true;
			}
		}
		catch (const std::exception& error)
		{
			LOG_ERR("[Mesh] %s\n", error.what());
		}

		LOG_ERR("[Mesh] %s can't be used as a mesh\n", source.u8string().c_str());
		return false;
	}

	bool Mesh::Read(const std::filesystem::path& source)
	{
		Ref<MeshFile> file = Importer::s_ImportMesh(source.string());
		if (!file || !file->meshScene || !file->meshScene->HasMeshes())
			return false;

		const iMeshScene& scene = *file->meshScene;
		const iMeshRoot& root = *scene.mRootNode;

		for (const Ref<iMeshNode>& node : scene.mMeshes)
		{
			Submesh& submesh = m_Submeshes.emplace_back();
			submesh.NodeName = submesh.MeshName = node->mName;
			submesh.BaseVertex = (uint32_t)m_StaticVertices.size();
			submesh.BaseIndex = (uint32_t)m_Indices.size() * 3;
			submesh.IndexCount = node->mNumFaces * 3;
			submesh.MaterialIndex = node->mMaterialIndex;
			submesh.Transform = node->mTransform;

			AABB& bounds = submesh.BoundingBox;
			bounds.Min = { FLT_MAX, FLT_MAX, FLT_MAX };
			bounds.Max = { -FLT_MAX, -FLT_MAX, -FLT_MAX };

			for (uint32_t faceIndex = 0; faceIndex < node->mNumFaces; faceIndex++)
			{
				const iMeshFace& face = *node->mFaces[faceIndex];
				for (int corner = 0; corner < 3; corner++)
				{
					Vertex vertex;
					vertex.Position = root.mPositions.at(face.mPositionIndices[corner]);
					if (!face.mVertexNormalIndices.empty())
						vertex.Normal = root.mNormals.at(face.mVertexNormalIndices[corner]);
					if (!face.mTexCoordIndices.empty())
						vertex.TexCoord = root.mTextureCoords[0].at(face.mTexCoordIndices[corner]);

					bounds.Min = { std::min(vertex.Position.X, bounds.Min.X), std::min(vertex.Position.Y, bounds.Min.Y), std::min(vertex.Position.Z, bounds.Min.Z) };
					bounds.Max = { std::max(vertex.Position.X, bounds.Max.X), std::max(vertex.Position.Y, bounds.Max.Y), std::max(vertex.Position.Z, bounds.Max.Z) };

					m_StaticVertices.push_back(vertex);
				}

				uint32_t first = faceIndex * 3;
				m_Indices.push_back({ first, first + 1, first + 2 });
			}
		}

		for (const Ref<iMeshMaterial>& material : scene.mMaterials)
		{
			MeshMaterial& saved = m_MaterialSources.emplace_back();
			saved.Name = material->mName;
			material->Get(iMeshMaterialAttribType::COLOR_DIFFUSE, &saved.Color);

			std::string picturePath;
			if (!material->GetTexture(iMeshTextureType::DIFFUSE, 0, &picturePath))
				continue;

			std::string name = std::filesystem::path(picturePath).lexically_relative(source.parent_path()).generic_u8string();
			std::vector<uint8_t> picture;
			if (!LoadFile(picturePath, picture) || !Image::Decode(picture).Loaded)
				return false;

			saved.Picture = name;
			m_Pictures[name] = std::move(picture);
		}

		return IsValid();
	}

	bool Mesh::HasSameContent(const Mesh& other) const
	{
		YAML::Node data, otherData;
		Serialize(data);
		other.Serialize(otherData);

		return YAML::Dump(data) == YAML::Dump(otherData)
			&& ToBytes(m_StaticVertices) == ToBytes(other.m_StaticVertices)
			&& ToBytes(m_Indices) == ToBytes(other.m_Indices)
			&& m_Pictures == other.m_Pictures;
	}

	void Mesh::TakeContent(Mesh& other)
	{
		m_Submeshes = std::move(other.m_Submeshes);
		m_StaticVertices = std::move(other.m_StaticVertices);
		m_Indices = std::move(other.m_Indices);

		m_MaterialSources = std::move(other.m_MaterialSources);
		m_Pictures = std::move(other.m_Pictures);

		m_VertexArray = nullptr;
	}

	void Mesh::Serialize(YAML::Node& data) const
	{
		for (const Submesh& submesh : m_Submeshes)
		{
			YAML::Node saved;
			saved[MeshKeys::Name] = submesh.MeshName;
			saved[MeshKeys::BaseVertex] = submesh.BaseVertex;
			saved[MeshKeys::BaseIndex] = submesh.BaseIndex;
			saved[MeshKeys::IndexCount] = submesh.IndexCount;
			saved[MeshKeys::Material] = submesh.MaterialIndex;
			saved[MeshKeys::Min] = submesh.BoundingBox.Min;
			saved[MeshKeys::Max] = submesh.BoundingBox.Max;

			data[MeshKeys::Submeshes].push_back(saved);
		}

		for (const MeshMaterial& material : m_MaterialSources)
		{
			YAML::Node saved;
			saved[MeshKeys::Name] = material.Name;
			saved[MeshKeys::Color] = material.Color;
			if (!material.Picture.empty())
				saved[MeshKeys::Picture] = material.Picture;

			data[MeshKeys::Materials].push_back(saved);
		}
	}

	bool Mesh::Deserialize(const YAML::Node& data, uint32_t version)
	{
		for (const YAML::Node& saved : data[MeshKeys::Submeshes])
		{
			Submesh& submesh = m_Submeshes.emplace_back();
			submesh.NodeName = submesh.MeshName = saved[MeshKeys::Name].as<std::string>();
			submesh.BaseVertex = saved[MeshKeys::BaseVertex].as<uint32_t>();
			submesh.BaseIndex = saved[MeshKeys::BaseIndex].as<uint32_t>();
			submesh.IndexCount = saved[MeshKeys::IndexCount].as<uint32_t>();
			submesh.MaterialIndex = saved[MeshKeys::Material].as<uint32_t>();
			submesh.BoundingBox.Min = saved[MeshKeys::Min].as<Vec3f>();
			submesh.BoundingBox.Max = saved[MeshKeys::Max].as<Vec3f>();
		}

		for (const YAML::Node& saved : data[MeshKeys::Materials])
		{
			MeshMaterial& material = m_MaterialSources.emplace_back();
			material.Name = saved[MeshKeys::Name].as<std::string>();
			material.Color = saved[MeshKeys::Color].as<Vec3f>();
			material.Picture = saved[MeshKeys::Picture].as<std::string>("");
		}

		return true;
	}

	void Mesh::SerializeChunks(std::vector<BinaryAssetChunk>& chunks) const
	{
		chunks.push_back({ MeshChunks::Vertices, ToBytes(m_StaticVertices) });
		chunks.push_back({ MeshChunks::Indices, ToBytes(m_Indices) });

		for (const auto& [name, picture] : m_Pictures)
			chunks.push_back({ name, picture });
	}

	bool Mesh::DeserializeChunks(std::vector<BinaryAssetChunk> chunks, uint32_t version)
	{
		for (BinaryAssetChunk& chunk : chunks)
		{
			if (chunk.Name == MeshChunks::Vertices)
				m_StaticVertices = FromBytes<Vertex>(chunk.Data);
			else if (chunk.Name == MeshChunks::Indices)
				m_Indices = FromBytes<Index>(chunk.Data);
			else
				m_Pictures[chunk.Name] = std::move(chunk.Data);
		}

		return IsValid();
	}

	bool Mesh::IsValid() const
	{
		const uint32_t* indices = (const uint32_t*)m_Indices.data();
		uint64_t indexCount = (uint64_t)m_Indices.size() * 3;

		for (const Submesh& submesh : m_Submeshes)
		{
			if ((uint64_t)submesh.BaseIndex + submesh.IndexCount > indexCount)
				return false;

			for (uint32_t i = 0; i < submesh.IndexCount; i++)
			{
				if ((uint64_t)submesh.BaseVertex + indices[submesh.BaseIndex + i] >= m_StaticVertices.size())
					return false;
			}
		}

		for (const MeshMaterial& material : m_MaterialSources)
		{
			if (!material.Picture.empty() && m_Pictures.count(material.Picture) == 0)
				return false;
		}

		return !m_StaticVertices.empty();
	}

	void Mesh::Upload()
	{
		if (m_VertexArray || !IsLoaded())
			return;

		CreateMaterials();
		CreateBuffers();
	}

	void Mesh::CreateMaterials()
	{
		m_MeshShader = Renderer::GetShaderLibrary()->Get(m_IsAnimated ? ShaderNames::PBRAnim : ShaderNames::PBRStatic);
		m_BaseMaterial = CreateRef<Material>(m_MeshShader);
		m_BaseMaterial->Set(PBRParameters::AlbedoColor, Vec3f(1.0f));

		std::map<std::string, Ref<Texture2D>> textures;
		for (const auto& [name, picture] : m_Pictures)
			textures[name] = Texture2D::Create(Image::Decode(picture));

		m_Materials.clear();
		for (const MeshMaterial& source : m_MaterialSources)
		{
			Ref<MaterialInstance> material = CreateRef<MaterialInstance>(m_BaseMaterial, source.Name);
			material->Set(PBRParameters::AlbedoColor, source.Color);

			if (!source.Picture.empty())
			{
				material->Set(ShaderUniforms::AlbedoTexture, textures[source.Picture]);
				material->Set(PBRParameters::AlbedoTexToggle, 1.0f);
			}

			m_Materials.push_back(material);
		}
	}

	void Mesh::CreateBuffers()
	{
		if (m_IsAnimated)
		{
			m_VertexBuffer = VertexBuffer::Create((float*)m_AnimatedVertices.data(), m_AnimatedVertices.size() * sizeof(AnimatedVertex));
			m_VertexBufferLayout = {
				{ ShaderDataType::Float3, VertexAttributes::Position },
				{ ShaderDataType::Float3, VertexAttributes::Normal },
				{ ShaderDataType::Float3, VertexAttributes::Tangent },
				{ ShaderDataType::Float3, VertexAttributes::Binormal },
				{ ShaderDataType::Float2, VertexAttributes::TexCoord },
				{ ShaderDataType::Int4, VertexAttributes::BoneIDs },
				{ ShaderDataType::Float4, VertexAttributes::BoneWeights },
			};
			m_VertexBuffer->SetLayout(m_VertexBufferLayout);
		}
		else
		{
			m_VertexBuffer = VertexBuffer::Create((float*)m_StaticVertices.data(), m_StaticVertices.size() * sizeof(Vertex));
			m_VertexBufferLayout = {
				{ ShaderDataType::Float3, VertexAttributes::Position },
				{ ShaderDataType::Float3, VertexAttributes::Normal },
				{ ShaderDataType::Float3, VertexAttributes::Tangent },
				{ ShaderDataType::Float3, VertexAttributes::Binormal },
				{ ShaderDataType::Float2, VertexAttributes::TexCoord },
			};
			m_VertexBuffer->SetLayout(m_VertexBufferLayout);
		}
		m_IndexBuffer = IndexBuffer::Create((uint32_t*)m_Indices.data(), m_Indices.size() * 3);

		m_VertexArray = VertexArray::Create();
		m_VertexArray->AddVertexBuffer(m_VertexBuffer);
		m_VertexArray->SetIndexBuffer(m_IndexBuffer);
	}

	void Mesh::OnUpdate(float ts)
	{
		if (!IsLoaded()) {
			return;
		}

		if (m_IsAnimated)
		{
			if (m_AnimationPlaying)
			{
				m_WorldTime += ts;

				float ticksPerSecond = (float)(m_Scene->mAnimations[0].mTicksPerSecond != 0 ? m_Scene->mAnimations[0].mTicksPerSecond : 25.0f) * m_TimeMultiplier;
				m_AnimationTime += ts * ticksPerSecond;
				m_AnimationTime = fmod(m_AnimationTime, (float)m_Scene->mAnimations[0].mDuration);
			}

			// TODO: We only need to recalc bones if rendering has been requested at the current animation frame
			BoneTransform(m_AnimationTime);
		}
	}

	static std::string LevelToSpaces(uint32_t level)
	{
		std::string result = "";
		for (uint32_t i = 0; i < level; i++)
			result += "--";
		return result;
	}

	uint32_t Mesh::FindPosition(float AnimationTime, const iNodeAnimation& pNodeAnim)
	{
		assert((pNodeAnim.mPositionKeys.size() > 0));
		for (uint32_t i = 0; i < pNodeAnim.mPositionKeys.size() - 1; i++)
		{
			if (AnimationTime < (float)pNodeAnim.mPositionKeys[i + 1].mKeyTime)
				return i;
		}

		return 0;
	}


	uint32_t Mesh::FindRotation(float AnimationTime, const iNodeAnimation& pNodeAnim)
	{
		assert((pNodeAnim.mRotationKeys.size() > 0));

		for (uint32_t i = 0; i < pNodeAnim.mRotationKeys.size() - 1; i++)
		{
			if (AnimationTime < (float)pNodeAnim.mRotationKeys[i + 1].mKeyTime)
				return i;
		}

		return 0;
	}


	uint32_t Mesh::FindScaling(float AnimationTime, const iNodeAnimation& pNodeAnim)
	{
		assert((pNodeAnim.mScaleKeys.size() > 0));

		for (uint32_t i = 0; i < pNodeAnim.mScaleKeys.size() - 1; i++)
		{
			if (AnimationTime < (float)pNodeAnim.mScaleKeys[i + 1].mKeyTime)
				return i;
		}

		return 0;
	}


	Vec3f Mesh::InterpolateTranslation(float animationTime, const iNodeAnimation& nodeAnim)
	{
		if (nodeAnim.mPositionKeys.size() == 1)
		{
			// No interpolation necessary for single value
			Vec3f v = nodeAnim.mPositionKeys[0].mPosition;
			return { v.X, v.Y, v.Z };
		}

		uint32_t PositionIndex = FindPosition(animationTime, nodeAnim);
		uint32_t NextPositionIndex = (PositionIndex + 1);
		// if(NextPositionIndex >= nodeAnim.mPositionKeys.size());
		
        float DeltaTime = (float)(nodeAnim.mPositionKeys[NextPositionIndex].mKeyTime - nodeAnim.mPositionKeys[PositionIndex].mKeyTime);
		
        float Factor = (animationTime - (float)nodeAnim.mPositionKeys[PositionIndex].mKeyTime) / DeltaTime;
		assert((Factor <= 1.0f && "Factor must be below 1.0f"));
		Factor = std::clamp(Factor, 0.0f, 1.0f);
		
        const Vec3f& Start = nodeAnim.mPositionKeys[PositionIndex].mPosition;
		const Vec3f& End = nodeAnim.mPositionKeys[NextPositionIndex].mPosition;
		Vec3f Delta = End - Start;
        
        return Start + Factor * Delta;
    }


	Vec3f Mesh::InterpolateRotation(float animationTime, const iNodeAnimation& nodeAnim)
	{
		if (nodeAnim.mRotationKeys.size() == 1)
		{
			// No interpolation necessary for single value
			Vec3f v = nodeAnim.mRotationKeys[0].mRotation;
			return { v.X, v.Y, v.Z };
		}

		uint32_t RotationIndex = FindRotation(animationTime, nodeAnim);
		uint32_t NextRotationIndex = (RotationIndex + 1);
		assert((NextRotationIndex < nodeAnim.mRotationKeys.size()));
		
        float DeltaTime = (float)(nodeAnim.mRotationKeys[NextRotationIndex].mKeyTime - nodeAnim.mRotationKeys[RotationIndex].mKeyTime);
		
        float Factor = (animationTime - (float)nodeAnim.mRotationKeys[RotationIndex].mKeyTime) / DeltaTime;
		assert((Factor <= 1.0f && "Factor must be below 1.0f"));
		Factor = std::clamp(Factor, 0.0f, 1.0f);
		
        const Vec3f& Start = nodeAnim.mRotationKeys[RotationIndex].mRotation;
		const Vec3f& End = nodeAnim.mRotationKeys[NextRotationIndex].mRotation;
		Vec3f Delta = End - Start;

		return Start + Factor * Delta;
	}    

	Vec3f Mesh::InterpolateScale(float animationTime, const iNodeAnimation& nodeAnim)
	{
		if (nodeAnim.mScaleKeys.size() == 1)
		{
			// No interpolation necessary for single value
			Vec3f v = nodeAnim.mScaleKeys[0].mScale;
			return v;
		}

		uint32_t index = FindScaling(animationTime, nodeAnim);
		uint32_t nextIndex = (index + 1);
		
        assert((nextIndex < nodeAnim.mScaleKeys.size()));
		float deltaTime = (float)(nodeAnim.mScaleKeys[nextIndex].mKeyTime - nodeAnim.mScaleKeys[index].mKeyTime);
		float factor = (animationTime - (float)nodeAnim.mScaleKeys[index].mKeyTime) / deltaTime;
		
        assert((factor <= 1.0f && "Factor must be below 1.0f"));
		
        factor = std::clamp(factor, 0.0f, 1.0f);
		const auto& start = nodeAnim.mScaleKeys[index].mScale;
		const auto& end = nodeAnim.mScaleKeys[nextIndex].mScale;
		
        auto delta = end - start;
		auto endVec = start + factor * delta;

		return endVec;
	}

	void Mesh::ReadNodeHierarchy(float AnimationTime, Ref<iMeshNode> pNode, const Mat4f& parentTransform)
	{
		std::string name = pNode->mName;
		const iSceneAnimation& animation = m_Scene->mAnimations[0];
		Mat4f nodeTransform(pNode->mTransform);
		const iNodeAnimation* nodeAnim = FindNodeAnim(animation, name);

		if (nodeAnim)
		{
			Vec3f translation = InterpolateTranslation(AnimationTime, *nodeAnim);
			Mat4f translationMatrix = Mat4f(1.0f).translation(translation);

			Vec3f rotation = InterpolateRotation(AnimationTime, *nodeAnim);
			Mat4f rotationMatrix = Mat4f::rotation(rotation);

			Vec3f scale = InterpolateScale(AnimationTime, *nodeAnim);
			Mat4f scaleMatrix = Mat4f::scale(scale);

			nodeTransform = translationMatrix * rotationMatrix * scaleMatrix;
		}

		Mat4f transform = parentTransform * nodeTransform;

		if (m_BoneMapping.find(name) != m_BoneMapping.end())
		{
			uint32_t BoneIndex = m_BoneMapping[name];
			m_BoneInfo[BoneIndex].EndTransform = m_InverseTransform * transform * m_BoneInfo[BoneIndex].BoneOffset;
		}

		for (uint32_t i = 0; i < pNode->mChildren.size(); i++)
			ReadNodeHierarchy(AnimationTime, pNode->mChildren[i], transform);
	}

    void Mesh::ReadNodeHierarchy(float AnimationTime, const Mat4f& parentTransform) {
        for (Ref<iMeshNode> node : m_Scene->mMeshes) {
            ReadNodeHierarchy(AnimationTime, node, Mat4f(1.0f));
        }
    }

	const iNodeAnimation* Mesh::FindNodeAnim(const iSceneAnimation& animation, const std::string& nodeName)
	{
		for (const iNodeAnimation& channel : animation.mChannels)
		{
			if (channel.mName == nodeName)
				return &channel;
		}

		return nullptr;
	} 

	void Mesh::BoneTransform(float time)
	{
		ReadNodeHierarchy(time, Mat4f(1.0f));
		m_BoneTransforms.resize(m_BoneCount);
		for (size_t i = 0; i < m_BoneCount; i++)
			m_BoneTransforms[i] = m_BoneInfo[i].EndTransform;
	}

	void Mesh::DumpVertexBuffer()
	{
		if(!IsLoaded()) {
			return;
		}
		// TODO: Convert to ImGui
		LOG_INF("------------------------------------------------------\n");
		LOG_INF("Vertex Buffer Dump\n");
		LOG_INF("Mesh: %s\n", GetCodeName().c_str());
		if (m_IsAnimated)
		{
			for (size_t i = 0; i < m_AnimatedVertices.size(); i++)
			{
				auto& vertex = m_AnimatedVertices[i];
				LOG_INF("Vertex: %zu\n", i);
				LOG_INF("Position: %f, %f, %f\n", vertex.Position.X, vertex.Position.Y, vertex.Position.Z);
				LOG_INF("Normal: %f, %f, %f\n", vertex.Normal.X, vertex.Normal.Y, vertex.Normal.Z);
				LOG_INF("Binormal: %f, %f, %f\n", vertex.Binormal.X, vertex.Binormal.Y, vertex.Binormal.Z);
				LOG_INF("Tangent: %f, %f, %f\n", vertex.Tangent.X, vertex.Tangent.Y, vertex.Tangent.Z);
				LOG_INF("TexCoord: %f, %f\n", vertex.TexCoord.X, vertex.TexCoord.Y);
				LOG_INF("--\n");
			}
		}
		else
		{
			for (size_t i = 0; i < m_StaticVertices.size(); i++)
			{
				auto& vertex = m_StaticVertices[i];
				LOG_INF("Vertex: %zu\n", i);
				LOG_INF("Position: %f, %f, %f\n", vertex.Position.X, vertex.Position.Y, vertex.Position.Z);
				LOG_INF("Normal: %f, %f, %f\n", vertex.Normal.X, vertex.Normal.Y, vertex.Normal.Z);
				LOG_INF("Binormal: %f, %f, %f\n", vertex.Binormal.X, vertex.Binormal.Y, vertex.Binormal.Z);
				LOG_INF("Tangent: %f, %f, %f\n", vertex.Tangent.X, vertex.Tangent.Y, vertex.Tangent.Z);
				LOG_INF("TexCoord: %f, %f\n", vertex.TexCoord.X, vertex.TexCoord.Y);
				LOG_INF("--\n");
			}
		}
		LOG_INF("------------------------------------------------------\n");
	}
}