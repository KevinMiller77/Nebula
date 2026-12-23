#include "Material.h"

namespace Thane {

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
		if (!shader)
			return nullptr;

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
		if (!m_Shader)
			return nullptr;

		if (const ShaderBuffer* buffer = FindBuffer(m_Shader))
		{
			auto it = buffer->Uniforms.find(name);
			if (it != buffer->Uniforms.end())
				return &it->second;
		}

		LOG_ERR("[Material] %s has no Material.%s\n", m_Shader->GetName().c_str(), name.c_str());

		return nullptr;
	}

	const ShaderResourceDeclaration* Material::FindResourceDeclaration(const std::string& name)
	{
		if (!m_Shader)
			return nullptr;

		auto& resources = m_Shader->GetResources();
		for (const auto& [n, resource] : resources)
		{
			if (resource.GetName() == name)
				return &resource;
		}

		LOG_ERR("[Material] %s has no texture %s\n", m_Shader->GetName().c_str(), name.c_str());

		return nullptr;
	}

	void Material::Set(const std::string& name, const Ref<Texture>& texture)
	{
		SetTexture(m_Textures, name, texture);
	}

	void Material::SetTexture(std::vector<Ref<Texture>>& textures, const std::string& name, const Ref<Texture>& texture)
	{
		auto decl = FindResourceDeclaration(name);
		if (!decl)
			return;

		size_t slot = decl->GetRegister();
		if (textures.size() <= slot)
			textures.resize(slot + 1);
		textures[slot] = texture;
	}

	Ref<Texture> Material::FindTexture(const std::vector<Ref<Texture>>& textures, const std::string& name)
	{
		auto decl = FindResourceDeclaration(name);
		if (!decl || decl->GetRegister() >= textures.size())
			return nullptr;

		return textures[decl->GetRegister()];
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


	void MaterialInstance::Set(const std::string& name, const Ref<Texture>& texture)
	{
		m_Material->SetTexture(m_Textures, name, texture);
	}

	uint32_t MaterialInstance::GetFlags() const { return m_Material->m_MaterialFlags; }
	bool MaterialInstance::GetFlag(MaterialFlag flag) const { return (uint32_t)flag & m_Material->m_MaterialFlags; }

	Ref<Shader> MaterialInstance::GetShader() { return m_Material->m_Shader; }

	const std::string& MaterialInstance::GetName() const { return m_Name; }
}