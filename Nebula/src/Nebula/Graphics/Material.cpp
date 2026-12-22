#include "Material.h"

namespace Nebula {

	//////////////////////////////////////////////////////////////////////////////////
	// Material
	//////////////////////////////////////////////////////////////////////////////////

	Ref<Material> Material::Create(const Ref<Shader>& shader)
	{
		return CreateRef<Material>(shader);
	}

	Material::Material(const Ref<Shader>& shader)
		: m_Shader(shader)
	{
		AllocateStorage();

		m_MaterialFlags |= (uint32_t)MaterialFlag::DepthTest;
		m_MaterialFlags |= (uint32_t)MaterialFlag::Blend;
	}

	Material::~Material()
	{
		delete[] m_UniformStorageBuffer.Data;
	}

	const ShaderBuffer* Material::FindBuffer(const Ref<Shader>& shader)
	{
		const auto& shaderBuffers = shader->GetShaderBuffers();
		auto it = shaderBuffers.find(BufferName);
		return it != shaderBuffers.end() ? &it->second : nullptr;
	}

	void Material::AllocateStorage()
	{
		const ShaderBuffer* buffer = FindBuffer(m_Shader);
		if (!buffer)
			return;

		m_UniformStorageBuffer.Allocate(buffer->Size);
		m_UniformStorageBuffer.ZeroInitialize();
	}

	void Material::OnShaderReloaded()
	{
		AllocateStorage();
		
		for (auto mi : m_MaterialInstances)
			mi->OnShaderReloaded();
	}

	const ShaderUniform* Material::FindUniformDeclaration(const std::string& name)
	{
		const ShaderBuffer* buffer = FindBuffer(m_Shader);
		if (!buffer)
			return nullptr;

		auto it = buffer->Uniforms.find(name);
		return it != buffer->Uniforms.end() ? &it->second : nullptr;
	}

	const ShaderResourceDeclaration* Material::FindResourceDeclaration(const std::string& name)
	{
		auto& resources = m_Shader->GetResources();
		for (const auto& [n, resource] : resources)
		{
			if (resource.GetName() == name)
				return &resource;
		}
		return nullptr;
	}

	void Material::Bind()
	{
		if (m_UniformStorageBuffer)
			m_Shader->SetUniformBuffer(BufferName, m_UniformStorageBuffer.Data, m_UniformStorageBuffer.Size);

		BindTextures();
	}

	void Material::BindTextures()
	{
		for (size_t i = 0; i < m_Textures.size(); i++)
		{
			auto& texture = m_Textures[i];
			if (texture)
				texture->Bind(i);
		}
	}

	//////////////////////////////////////////////////////////////////////////////////
	// MaterialInstance
	//////////////////////////////////////////////////////////////////////////////////

	Ref<MaterialInstance> MaterialInstance::Create(const Ref<Material>& material)
	{
		return CreateRef<MaterialInstance>(material);
	}

	MaterialInstance::MaterialInstance(const Ref<Material>& material, const std::string& name)
		: m_Material(material), m_Name(name)
	{
		m_Material->m_MaterialInstances.insert(this);
		AllocateStorage();
	}

	MaterialInstance::~MaterialInstance()
	{
		m_Material->m_MaterialInstances.erase(this);
		delete[] m_UniformStorageBuffer.Data;
	}

	void MaterialInstance::OnShaderReloaded()
	{
		AllocateStorage();
		m_OverriddenValues.clear();
	}

	void MaterialInstance::AllocateStorage()
	{
		const ShaderBuffer* buffer = Material::FindBuffer(GetShader());
		if (!buffer)
			return;

		m_UniformStorageBuffer.Allocate(buffer->Size);
		memcpy(m_UniformStorageBuffer.Data, m_Material->m_UniformStorageBuffer.Data, buffer->Size);
	}

	void MaterialInstance::SetFlag(MaterialFlag flag, bool value)
	{
		if (value)
		{
			m_Material->m_MaterialFlags |= (uint32_t)flag;
		}
		else
		{
			m_Material->m_MaterialFlags &= ~(uint32_t)flag;
		}
	}

	void MaterialInstance::OnMaterialValueUpdated(const ShaderUniform& decl)
	{
		if (m_OverriddenValues.find(decl.GetName()) == m_OverriddenValues.end())
		{
			auto& buffer = m_UniformStorageBuffer;
			auto& materialBuffer = m_Material->m_UniformStorageBuffer;
			buffer.Write(materialBuffer.Data + decl.GetOffset(), decl.GetSize(), decl.GetOffset());
		}
	}

	void MaterialInstance::Bind()
	{
		if (m_UniformStorageBuffer)
			GetShader()->SetUniformBuffer(Material::BufferName, m_UniformStorageBuffer.Data, m_UniformStorageBuffer.Size);

		m_Material->BindTextures();
		for (size_t i = 0; i < m_Textures.size(); i++)
		{
			auto& texture = m_Textures[i];
			if (texture)
				texture->Bind(i);
		}
	}



		template <typename T>
		void MaterialInstance::Set(const std::string& name, const T& value)
		{
			auto decl = m_Material->FindUniformDeclaration(name);
			assert((decl && "Could not find uniform!"));
			if (!decl)
				return;

			auto& buffer = m_UniformStorageBuffer;
			buffer.Write((uint8_t*)& value, std::min((uint32_t)sizeof(T), decl->GetSize()), decl->GetOffset());

			m_OverriddenValues.insert(name);
		}

		void MaterialInstance::Set(const std::string& name, const Ref<Texture>& texture)
		{
			auto decl = m_Material->FindResourceDeclaration(name);
			assert((decl && "Could not find uniform!"));

			uint32_t slot = decl->GetRegister();
			if (m_Textures.size() <= slot)
				m_Textures.resize((size_t)slot + 1);
			m_Textures[slot] = texture;
		}

		void MaterialInstance::Set(const std::string& name, const Ref<Texture2D>& texture)
		{
			Set(name, (const Ref<Texture>&)texture);
		}

		void MaterialInstance::Set(const std::string& name, const Ref<TextureCube>& texture)
		{
			Set(name, (const Ref<Texture>&)texture);
		}

		template<typename T>
		T& MaterialInstance::Get(const std::string& name)
		{
			auto decl = m_Material->FindUniformDeclaration(name);
			assert((decl && "Could not find uniform with name 'x'"));
			auto& buffer = m_UniformStorageBuffer;
			return buffer.Read<T>(decl->GetOffset());
		}

		template<typename T>
		Ref<T> MaterialInstance::GetResource(const std::string& name)
		{
			auto decl = m_Material->FindResourceDeclaration(name);
			assert((decl && "Could not find uniform with name 'x'"));
			uint32_t slot = decl->GetRegister();
			assert((slot < m_Textures.size() && "Texture slot is invalid!"));
			return Ref<T>(m_Textures[slot]);
		}

		template<typename T>
		Ref<T> MaterialInstance::TryGetResource(const std::string& name)
		{
			auto decl = m_Material->FindResourceDeclaration(name);
			if (!decl)
				return nullptr;

			uint32_t slot = decl->GetRegister();
			if (slot >= m_Textures.size())
				return nullptr;

			return Ref<T>(m_Textures[slot]);
		}

		uint32_t MaterialInstance::GetFlags() const { return m_Material->m_MaterialFlags; }
		bool MaterialInstance::GetFlag(MaterialFlag flag) const { return (uint32_t)flag & m_Material->m_MaterialFlags; }

		Ref<Shader> MaterialInstance::GetShader() { return m_Material->m_Shader; }

		const std::string& MaterialInstance::GetName() const { return m_Name; }
}