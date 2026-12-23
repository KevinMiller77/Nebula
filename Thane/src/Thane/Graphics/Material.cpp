#include "Material.h"

#include <yaml-cpp/yaml.h>

#include <Graphics/ShaderParameters.h>
#include <Math/MathYAML.h>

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

	const ShaderUniform* Material::FindUniformDeclaration(const std::string& name, ShaderUniformType type)
	{
		const ShaderUniform* uniform = FindUniformDeclaration(name);
		if (!uniform || uniform->GetType() == type)
			return uniform;

		LOG_ERR("[Material] %s needs a %s for Material.%s, not a %s\n", m_Shader->GetName().c_str(), ShaderParameters::GetTypeName(uniform->GetType()), name.c_str(), ShaderParameters::GetTypeName(type));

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

	template<typename T>
	static T ReadValue(const Buffer& values, const ShaderUniform& uniform)
	{
		T value;
		memcpy(&value, values.Data + uniform.GetOffset(), sizeof(T));
		return value;
	}

	void Material::SerializeValues(YAML::Node& values) const
	{
		const ShaderBuffer* buffer = FindBuffer(m_Shader);
		if (!buffer)
			return;

		std::map<std::string, ShaderUniform> sorted(buffer->Uniforms.begin(), buffer->Uniforms.end());
		for (const auto& [name, uniform] : sorted)
		{
			switch (uniform.GetType())
			{
				case ShaderUniformType::Bool:	values[name] = ReadValue<bool>(m_UniformStorageBuffer, uniform); break;
				case ShaderUniformType::Int:	values[name] = ReadValue<int>(m_UniformStorageBuffer, uniform); break;
				case ShaderUniformType::Float:	values[name] = ReadValue<float>(m_UniformStorageBuffer, uniform); break;
				case ShaderUniformType::Vec2:	values[name] = ReadValue<Vec2f>(m_UniformStorageBuffer, uniform); break;
				case ShaderUniformType::Vec3:	values[name] = ReadValue<Vec3f>(m_UniformStorageBuffer, uniform); break;
				case ShaderUniformType::Vec4:	values[name] = ReadValue<Vec4f>(m_UniformStorageBuffer, uniform); break;
				default: break;
			}
		}
	}

	void Material::DeserializeValues(const YAML::Node& values)
	{
		for (const auto& value : values)
		{
			std::string name = value.first.as<std::string>();
			const ShaderUniform* uniform = FindUniformDeclaration(name);
			if (!uniform)
				continue;

			try
			{
				switch (uniform->GetType())
				{
					case ShaderUniformType::Bool:	Set(name, value.second.as<bool>()); break;
					case ShaderUniformType::Int:	Set(name, value.second.as<int>()); break;
					case ShaderUniformType::Float:	Set(name, value.second.as<float>()); break;
					case ShaderUniformType::Vec2:	Set(name, value.second.as<Vec2f>()); break;
					case ShaderUniformType::Vec3:	Set(name, value.second.as<Vec3f>()); break;
					case ShaderUniformType::Vec4:	Set(name, value.second.as<Vec4f>()); break;
					default: break;
				}
			}
			catch (const YAML::Exception&)
			{
				LOG_ERR("[Material] The saved value of Material.%s isn't a %s\n", name.c_str(), ShaderParameters::GetTypeName(uniform->GetType()));
			}
		}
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