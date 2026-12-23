#pragma once

#include "Shader.h"
#include "Texture.h"
#include "Buffer.h"

#include <algorithm>
#include <unordered_set>

namespace YAML {
	class Node;
}

namespace Thane {

	enum class MaterialFlag
	{
		None       =  1 << 0,
		DepthTest  =  1 << 1,
		Blend      =  1 << 2
	};

	class Material;

    class MaterialInstance
	{
		friend class Material;
	public:
		MaterialInstance(const Ref<Material>& material, const std::string& name = "");
		virtual ~MaterialInstance();

		template <typename T>
		void Set(const std::string& name, const T& value);
		void Set(const std::string& name, const Ref<Texture>& texture);
		void Set(const std::string& name, const Ref<Texture2D>& texture) { Set(name, (const Ref<Texture>&)texture); }
		void Set(const std::string& name, const Ref<TextureCube>& texture) { Set(name, (const Ref<Texture>&)texture); }

		template<typename T>
		T& Get(const std::string& name);

		// Null when the shader has no such texture, or none is set
		template<typename T>
		Ref<T> GetResource(const std::string& name);

		void Bind();

		uint32_t GetFlags() const;
		bool GetFlag(MaterialFlag flag) const;
		void SetFlag(MaterialFlag flag, bool value = true);

		Ref<Shader> GetShader();

		const std::string& GetName() const; 
	public:
		static Ref<MaterialInstance> Create(const Ref<Material>& material);
	private:
		void AllocateStorage();
		void OnShaderReloaded();
		void OnMaterialValueUpdated(const ShaderUniform& decl);
	private:
		Ref<Material> m_Material;
		std::string m_Name;

		Buffer m_UniformStorageBuffer;
		std::vector<Ref<Texture>> m_Textures;

		// TODO: This is temporary; come up with a proper system to track overrides
		std::unordered_set<std::string> m_OverriddenValues;
	};

	class Material
	{
		friend class MaterialInstance;
	public:
		Material(const Ref<Shader>& shader);
		virtual ~Material();

		void Bind();

		uint32_t GetFlags() const { return m_MaterialFlags; }
		void SetFlag(MaterialFlag flag) { m_MaterialFlags |= (uint32_t)flag; }

		template <typename T>
		void Set(const std::string& name, const T& value)
		{
			static_assert(ShaderUniformTypeOf<T> != ShaderUniformType::None);

			auto decl = FindUniformDeclaration(name, ShaderUniformTypeOf<T>);
			if (!decl)
				return;

			m_UniformStorageBuffer.Write((uint8_t*)&value, std::min((uint32_t)sizeof(T), decl->GetSize()), decl->GetOffset());

			for (auto mi : m_MaterialInstances)
				mi->OnMaterialValueUpdated(*decl);
		}

		void Set(const std::string& name, const Ref<Texture>& texture);
		void Set(const std::string& name, const Ref<Texture2D>& texture) { Set(name, (const Ref<Texture>&)texture); }
		void Set(const std::string& name, const Ref<TextureCube>& texture) { Set(name, (const Ref<Texture>&)texture); }

		template<typename T>
		T& Get(const std::string& name)
		{
			auto decl = FindUniformDeclaration(name);
			if (!decl)
				abort();

			return m_UniformStorageBuffer.Read<T>(decl->GetOffset());
		}

		// Null when the shader has no such texture, or none is set
		template<typename T>
		Ref<T> GetResource(const std::string& name)
		{
			return CastRef<T>(FindTexture(m_Textures, name));
		}

		Ref<Shader> GetShader() { return m_Shader; }

		void SerializeValues(YAML::Node& values) const;
		void DeserializeValues(const YAML::Node& values);
	public:
		static Ref<Material> Create(const Ref<Shader>& shader);

		static constexpr const char* BufferName = "Material";
		static const ShaderBuffer* FindBuffer(const Ref<Shader>& shader);
	private:
		void AllocateStorage();
		void OnShaderReloaded();
		void BindTextures();

		// These log the names the shader doesn't have
		const ShaderUniform* FindUniformDeclaration(const std::string& name);
		const ShaderUniform* FindUniformDeclaration(const std::string& name, ShaderUniformType type);
		const ShaderResourceDeclaration* FindResourceDeclaration(const std::string& name);

		void SetTexture(std::vector<Ref<Texture>>& textures, const std::string& name, const Ref<Texture>& texture);
		Ref<Texture> FindTexture(const std::vector<Ref<Texture>>& textures, const std::string& name);
	private:
		Ref<Shader> m_Shader;
		std::unordered_set<MaterialInstance*> m_MaterialInstances;

		Buffer m_UniformStorageBuffer;
		std::vector<Ref<Texture>> m_Textures;

		uint32_t m_MaterialFlags = 0;
	};

	template <typename T>
	void MaterialInstance::Set(const std::string& name, const T& value)
	{
		static_assert(ShaderUniformTypeOf<T> != ShaderUniformType::None);

		auto decl = m_Material->FindUniformDeclaration(name, ShaderUniformTypeOf<T>);
		if (!decl)
			return;

		m_UniformStorageBuffer.Write((uint8_t*)&value, std::min((uint32_t)sizeof(T), decl->GetSize()), decl->GetOffset());
		m_OverriddenValues.insert(name);
	}

	template<typename T>
	T& MaterialInstance::Get(const std::string& name)
	{
		auto decl = m_Material->FindUniformDeclaration(name);
		if (!decl)
			abort();

		return m_UniformStorageBuffer.Read<T>(decl->GetOffset());
	}

	template<typename T>
	Ref<T> MaterialInstance::GetResource(const std::string& name)
	{
		return CastRef<T>(m_Material->FindTexture(m_Textures, name));
	}
}
