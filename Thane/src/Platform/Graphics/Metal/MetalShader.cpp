#include "MetalShader.h"

#include <Core/Ref.h>
#include <Foundation/NSEnumerator.hpp>
#include <Graphics/Shader.h>
#include <Graphics/ShaderNames.h>
#include <Graphics/ShaderUniform.h>
#include <Graphics/Renderer.h>
#include <Metal/MTLArgument.hpp>
#include <Platform/Graphics/Metal/MetalVertexArray.h>
#include <Platform/Graphics/Metal/MetalRendererAPI.h>
#include <Platform/Graphics/Metal/MetalContext.h>

#include <Utils/Logging.h>
#include <algorithm>
#include <cstddef>
#include <cstring>
#include <fstream>

#include <Foundation/Foundation.hpp>
#include <Metal/Metal.hpp>

namespace Thane {
    // Metal gives these names to the buffers behind [[stage_in]]
    static constexpr char s_VertexBufferArgument[]   = "vertexBuffer";
    static constexpr char s_FragmentBufferArgument[] = "fragmentBuffer";

	ShaderUniformType MetalToThane(MTL::DataType type) {
		switch (type) {
			case MTL::DataTypeFloat: return ShaderUniformType::Float;
			case MTL::DataTypeFloat2: return ShaderUniformType::Vec2;
			case MTL::DataTypeFloat3: return ShaderUniformType::Vec3;
			case MTL::DataTypeFloat4: return ShaderUniformType::Vec4;
			case MTL::DataTypeFloat2x2: return ShaderUniformType::Float;
			case MTL::DataTypeFloat2x3: return ShaderUniformType::Float;
			case MTL::DataTypeFloat2x4: return ShaderUniformType::Float;
			case MTL::DataTypeFloat3x2: return ShaderUniformType::Float;
			case MTL::DataTypeFloat3x3: return ShaderUniformType::Mat3;
			case MTL::DataTypeFloat3x4: return ShaderUniformType::Float;
			case MTL::DataTypeFloat4x2: return ShaderUniformType::Float;
			case MTL::DataTypeFloat4x3: return ShaderUniformType::Float;
			case MTL::DataTypeFloat4x4: return ShaderUniformType::Mat4;

			// case MTL::DataTypeHalf: 	return ShaderUniformType::Int ;
			// case MTL::DataTypeHalf2: 	return ShaderUniformType::Int ;
			// case MTL::DataTypeHalf3: 	return ShaderUniformType::Int ;
			// case MTL::DataTypeHalf4: 	return ShaderUniformType::Int ;
			// case MTL::DataTypeHalf2x2: 	return ShaderUniformType::Int ;
			// case MTL::DataTypeHalf2x3: 	return ShaderUniformType::Int ;
			// case MTL::DataTypeHalf2x4: 	return ShaderUniformType::Int ;
			// case MTL::DataTypeHalf3x2: 	return ShaderUniformType::Int ;
			// case MTL::DataTypeHalf3x3: 	return ShaderUniformType::Int ;
			// case MTL::DataTypeHalf3x4: 	return ShaderUniformType::Int ;
			// case MTL::DataTypeHalf4x2: 	return ShaderUniformType::Int ;
			// case MTL::DataTypeHalf4x3: 	return ShaderUniformType::Int ;
			// case MTL::DataTypeHalf4x4: 	return ShaderUniformType::Int ;

			case MTL::DataTypeInt: 		return ShaderUniformType::Int;
			case MTL::DataTypeInt2: 	return ShaderUniformType::Int;
			case MTL::DataTypeInt3: 	return ShaderUniformType::Int;
			case MTL::DataTypeInt4: 	return ShaderUniformType::Int;
			// case MTL::DataTypeUInt: 	return ShaderUniformType::Int ;
			// case MTL::DataTypeUInt2: 	return ShaderUniformType::Int ;
			// case MTL::DataTypeUInt3: 	return ShaderUniformType::Int ;
			// case MTL::DataTypeUInt4: 	return ShaderUniformType::Int ;
			// case MTL::DataTypeShort: 	return ShaderUniformType::Int ;
			// case MTL::DataTypeShort2: 	return ShaderUniformType::Int ;
			// case MTL::DataTypeShort3: 	return ShaderUniformType::Int ;
			// case MTL::DataTypeShort4: 	return ShaderUniformType::Int ;
			// case MTL::DataTypeUShort: 	return ShaderUniformType::Int ;
			// case MTL::DataTypeUShort2: 	return ShaderUniformType::Int ;
			// case MTL::DataTypeUShort3: 	return ShaderUniformType::Int ;
			// case MTL::DataTypeUShort4: 	return ShaderUniformType::Int ;
			// case MTL::DataTypeChar: 	return ShaderUniformType::Int ;
			// case MTL::DataTypeChar2: 	return ShaderUniformType::Int ;
			// case MTL::DataTypeChar3: 	return ShaderUniformType::Int ;
			// case MTL::DataTypeChar4: 	return ShaderUniformType::Int ;
			// case MTL::DataTypeUChar: 	return ShaderUniformType::Int ;
			// case MTL::DataTypeUChar2: 	return ShaderUniformType::Int ;
			// case MTL::DataTypeUChar3: 	return ShaderUniformType::Int ;
			// case MTL::DataTypeUChar4: 	return ShaderUniformType::Int ;
			case MTL::DataTypeBool: 	return ShaderUniformType::Bool ;
			case MTL::DataTypeBool2: 	return ShaderUniformType::Bool ;
			case MTL::DataTypeBool3: 	return ShaderUniformType::Bool ;
			case MTL::DataTypeBool4: 	return ShaderUniformType::Bool ;

			// case MTL::DataTypeMat3: return ShaderUniformType::Mat3;
			// case MTL::DataTypeMat4: return ShaderUniformType::Mat4;
			default: break;
		}

		return ShaderUniformType::None;
	}

	static ShaderBuffer ReflectBuffer(MTL::Argument* arg) {
		std::string name = arg->name()->utf8String();
		ShaderBuffer buffer = { name, (uint32_t)arg->bufferDataSize(), {} };

		MTL::StructType* structType = arg->bufferDataType() == MTL::DataTypeStruct ? arg->bufferStructType() : nullptr;
		if (!structType) {
			buffer.Uniforms[name] = ShaderUniform(name, MetalToThane(arg->bufferDataType()), buffer.Size, 0);
			return buffer;
		}

		NS::Array* members = structType->members();
		for (size_t i = 0; i < members->count(); i++) {
			MTL::StructMember* member = (MTL::StructMember*)members->object(i);
			std::string memberName = member->name()->utf8String();

			size_t next = i + 1 < members->count() ? ((MTL::StructMember*)members->object(i + 1))->offset() : buffer.Size;
			uint32_t size = (uint32_t)(next - member->offset());

			buffer.Uniforms[memberName] = ShaderUniform(memberName, MetalToThane(member->dataType()), size, (uint32_t)member->offset());
		}

		return buffer;
	}

	MetalShader::MetalShader(const std::string& shaderSrc)
	{
		m_AssetPath = shaderSrc;

        size_t found = shaderSrc.find_last_of("/\\");
		m_Name = found != std::string::npos ? shaderSrc.substr(found + 1) : shaderSrc;
		found = m_Name.find_last_of(".");
		m_Name = found != std::string::npos ? m_Name.substr(0, found) : m_Name;

		Reload();
	}

    
    MetalShader::MetalShader(const Builtin::BuiltInShader& shaderSrc)
	{
        std::string hiddenSrcDir = Builtin::SourceFolder;
        m_Name = shaderSrc.name;

        if(!std::filesystem::exists(hiddenSrcDir)) {
            std::filesystem::create_directory(hiddenSrcDir);
        }


        std::ofstream outFile(hiddenSrcDir + shaderSrc.name + ShaderExtensions::Metal);
        if (outFile) {
            outFile.write(shaderSrc.src.c_str(), shaderSrc.src.size());
            outFile.close();

            m_AssetPath = std::filesystem::absolute(hiddenSrcDir + shaderSrc.name + ShaderExtensions::Metal).string(); 

            Reload();
        }
    }

    MetalShader::~MetalShader()
	{
		if (m_VertexFunction)
			m_VertexFunction->release();
		if (m_FragmentFunction)
			m_FragmentFunction->release();
		if (m_Library)
			m_Library->release();
	}

    void MetalShader::Reload(bool forceRecompile)
	{
		std::string source = ReadShaderFromFile(m_AssetPath);
		Load(source);
	}

    void MetalShader::Bind()
	{
	}

    void MetalShader::Unbind()
	{ 

	}

    void MetalShader::Load(const std::string& source)
	{
		if (m_Library) {
			LOG_INF("[Metal][Shader] Reloading shader: %s\n", m_Name.c_str());
			m_Library->release();
			m_Library = nullptr;
		}

		NS::String* src = NS::String::string(source.c_str(), NS::UTF8StringEncoding);
		
		MTL::CompileOptions* options = MTL::CompileOptions::alloc()->init();
		
		NS::Error* error = nullptr;
		m_Library = MetalRendererAPI::GetDevice()->newLibrary(src, options, &error);
		options->release();

		if (!m_Library) {
			LOG_ERR("[Metal][Shader] Failed to compile shader %s\n", m_Name.c_str());
			if (error)
				LOG_ERR("%s\n", error->localizedDescription()->utf8String());
			abort();
		}

		if (error)
			LOG_WRN("[Metal][Shader] %s: %s\n", m_Name.c_str(), error->localizedDescription()->utf8String());

		Reflect();
	}

	void MetalShader::AddShaderReloadedCallback(const ShaderReloadedCallback& callback)
	{
		m_ShaderReloadedCallbacks.push_back(callback);
	}

    std::string MetalShader::ReadShaderFromFile(const std::string& filepath) const
	{
		std::string result;
		std::ifstream in(filepath, std::ios::in | std::ios::binary);
		if (in)
		{
			in.seekg(0, std::ios::end);
			result.resize(in.tellg());
			in.seekg(0, std::ios::beg);
			in.read(&result[0], result.size());
		}
		else
		{
			LOG_ERR("[Metal][Shader] Could not open shader file '%s'", filepath.c_str());
			abort();
		}
		in.close();
		return result;
	}

	// Reflection only: real pipelines take their layout from PipelineSpecification
	static MTL::VertexDescriptor* ReflectionVertexDescriptor(MTL::Function* vertexFunction) {
		MTL::VertexDescriptor* descriptor = MTL::VertexDescriptor::alloc()->init();

		NS::Array* attributes = vertexFunction->vertexAttributes();
		std::vector<MTL::VertexAttribute*> sorted;
		for (NS::UInteger i = 0; attributes && i < attributes->count(); i++)
			sorted.push_back((MTL::VertexAttribute*)attributes->object(i));

		std::sort(sorted.begin(), sorted.end(), [](MTL::VertexAttribute* a, MTL::VertexAttribute* b) {
			return a->attributeIndex() < b->attributeIndex();
		});

		NS::UInteger offset = 0;
		for (MTL::VertexAttribute* attribute : sorted) {
			MTL::VertexFormat format = MTL::VertexFormatInvalid;
			NS::UInteger size = 0;
			switch (attribute->attributeType()) {
				case MTL::DataTypeFloat:  format = MTL::VertexFormatFloat;  size = 4;  break;
				case MTL::DataTypeFloat2: format = MTL::VertexFormatFloat2; size = 8;  break;
				case MTL::DataTypeFloat3: format = MTL::VertexFormatFloat3; size = 12; break;
				case MTL::DataTypeFloat4: format = MTL::VertexFormatFloat4; size = 16; break;
				case MTL::DataTypeInt:    format = MTL::VertexFormatInt;    size = 4;  break;
				case MTL::DataTypeInt2:   format = MTL::VertexFormatInt2;   size = 8;  break;
				case MTL::DataTypeInt3:   format = MTL::VertexFormatInt3;   size = 12; break;
				case MTL::DataTypeInt4:   format = MTL::VertexFormatInt4;   size = 16; break;
				default:
					LOG_ERR("[Metal][Shader] Unsupported vertex attribute type %lu\n", attribute->attributeType());
					abort();
			}

			MTL::VertexAttributeDescriptor* attributeDesc = descriptor->attributes()->object(attribute->attributeIndex());
			attributeDesc->setFormat(format);
			attributeDesc->setOffset(offset);
			attributeDesc->setBufferIndex(0);
			offset += size;
		}

		descriptor->layouts()->object(0)->setStride(offset ? offset : 4);
		return descriptor;
	}

	void MetalShader::Reflect() {
		if (!m_Library) {
			LOG_ERR("[Metal][Shader] Attmepted to perform reflection on an unloaded shader\n");
			abort();
		}

		std::vector<MTL::Function*> functions = {};

		size_t functionCount = m_Library->functionNames()->count();
		for (size_t i = 0; i < functionCount; i++) {
			NS::String* functionName = (NS::String*)m_Library->functionNames()->object(i);
			MTL::Function* function = m_Library->newFunction(functionName);
			if (!function) {
				LOG_ERR("[Metal][Shader] Failed to reflect function: %s\n", functionName->utf8String());
				continue;
			}

			functions.push_back(function);
		}

		MTL::Function* vertexFunction = nullptr;
		MTL::Function* fragmentFunction = nullptr;

		for (MTL::Function* function : functions) {
			MTL::FunctionType type = function->functionType();
			switch (type) {
			case MTL::FunctionTypeVertex: {
				if (vertexFunction) {
					LOG_ERR("[Metal][Shader] Multiple vertex functions found in shader during reflection: orig: %s, new: %s\n", vertexFunction->name()->utf8String(), function->name()->utf8String());
				}
				vertexFunction = function;
			} break;
			case MTL::FunctionTypeFragment:
				if (fragmentFunction) {
					LOG_ERR("[Metal][Shader] Multiple fragment functions found in shader during reflection: orig: %s, new: %s\n", fragmentFunction->name()->utf8String(), function->name()->utf8String());
				}
				fragmentFunction = function;
				break;
			case MTL::FunctionTypeKernel:
				break;
			default:
				break;
			}
		}


		MTL::RenderPipelineDescriptor* pipelineDesc = MTL::RenderPipelineDescriptor::alloc()->init();
		if (vertexFunction) {
			pipelineDesc->setVertexFunction(vertexFunction);
		}
		if (fragmentFunction) {
			pipelineDesc->setFragmentFunction(fragmentFunction);
		}
		// Reflect on the fragment outputs and set colorAttatchments accordingly
		pipelineDesc->colorAttachments()->object(0)->setPixelFormat(MTL::PixelFormatBGRA8Unorm);
		pipelineDesc->colorAttachments()->object(1)->setPixelFormat(MTL::PixelFormatR32Sint);
		pipelineDesc->setDepthAttachmentPixelFormat(MetalRendererAPI::DepthFormat);

		MTL::VertexDescriptor* vertexDescriptor = vertexFunction ? ReflectionVertexDescriptor(vertexFunction) : nullptr;
		pipelineDesc->setVertexDescriptor(vertexDescriptor);

		NS::Error* error = nullptr;
		MTL::AutoreleasedRenderPipelineReflection reflection = nullptr;
		MTL::RenderPipelineState* pipelineState = MetalRendererAPI::GetDevice()->newRenderPipelineState(
			pipelineDesc, 
			MTL::PipelineOptionBufferTypeInfo, 
			&reflection, 
			&error
		);

		if (pipelineState == nullptr) {
			LOG_ERR("[Metal][Shader] Failed to create pipeline state for %s: %s\n", m_Name.c_str(),
				error ? error->localizedDescription()->utf8String() : "unknown error");
			abort();
		}

		if (reflection == nullptr) {
			LOG_ERR("[Metal][Shader] Failed to reflect pipeline state\n");
			abort();
		}

		NS::Array* vertexArguments = reflection->vertexArguments();
		NS::Array* fragmentArguments = reflection->fragmentArguments();

		m_Buffers.clear();
		m_Resources.clear();

		if (vertexArguments) {
			for (size_t i = 0; i < vertexArguments->count(); i++) {
				MTL::Argument* arg = (MTL::Argument*)vertexArguments->object(i);
				
				LOG_INF("[Metal][Shader] Vertex Argument: %s\n", arg->name()->utf8String());
				if (std::string(arg->name()->utf8String()).find(s_VertexBufferArgument) != std::string::npos) {
					continue;
				}

				LOG_INF("\t\t Type: %lu\n", arg->type());
				if (arg->type() == MTL::ArgumentTypeBuffer) {
					LOG_INF("\t\t Buffer Type: %lu\n", arg->bufferDataType());
					LOG_INF("\t\t Buffer Data Size: %lu\n", arg->bufferDataSize());
					LOG_INF("\t\t Buffer alignment: %lu\n", arg->bufferAlignment());

					m_VertexUniforms[std::string(arg->name()->utf8String())] = MetalUniformData(
						(uint32_t)arg->index(),
						MetalUniformLocationEnum::VERTEX,
						nullptr
					);

					m_Buffers[std::string(arg->name()->utf8String())] = ReflectBuffer(arg);
				}
			}
		
		}

		if (fragmentArguments) {
			for (size_t i = 0; i < fragmentArguments->count(); i++) {
				MTL::Argument* arg = (MTL::Argument*)fragmentArguments->object(i);
				
				if (std::string(arg->name()->utf8String()).find(s_FragmentBufferArgument) != std::string::npos) {
					continue;
				}

				LOG_INF("[Metal][Shader] Fragment Argument: %s\n", arg->name()->utf8String());
				if (arg->type() == MTL::ArgumentTypeBuffer) {
					m_FragmentUniforms[std::string(arg->name()->utf8String())] = MetalUniformData(
						(uint32_t)arg->index(),
						MetalUniformLocationEnum::FRAGMENT,
						nullptr
					);

					m_Buffers[std::string(arg->name()->utf8String())] = ReflectBuffer(arg);
				}

				if (arg->type() == MTL::ArgumentTypeTexture) {
					LOG_INF("\t\t Texture Data: %lu\n", arg->textureDataType());
					LOG_INF("\t\t Texture Type: %lu\n", arg->textureType());
					LOG_INF("\t\t Texture Index: %lu\n", arg->index());

					// Add this to the resources
					// m_Resources[std::string(arg->name()->utf8String())] = ShaderResourceDeclaration{
					// 	std::string(arg->name()->utf8String()),
					// 	(uint32_t)arg->index(),
					// 	1
					// };

					m_FragmentUniforms[std::string(arg->name()->utf8String())] = MetalUniformData(
						(uint32_t)arg->index(),
						MetalUniformLocationEnum::FRAGMENT,
						nullptr
					);

					m_Resources[std::string(arg->name()->utf8String())] = ShaderResourceDeclaration{
						std::string(arg->name()->utf8String()),
						(uint32_t)arg->index(),
						1
					};
				}
			}
		}

		pipelineState->release();
		pipelineDesc->release();
		if (vertexDescriptor)
			vertexDescriptor->release();

		for (MTL::Function* function : functions) {
			if (function != vertexFunction && function != fragmentFunction)
				function->release();
		}

		if (m_VertexFunction)
			m_VertexFunction->release();
		if (m_FragmentFunction)
			m_FragmentFunction->release();

		m_VertexFunction = vertexFunction;
		m_FragmentFunction = fragmentFunction;
		m_Version++;
	}

	void MetalShader::SetUniformBuffer(const std::string& name, const void* data, uint32_t size)
	{
		// Copied per draw; a shared MTLBuffer would only hold the last draw's value
		constexpr uint32_t kMaxInlineBytes = 4096;

		auto vertexIt = m_VertexUniforms.find(name);
		auto fragmentIt = m_FragmentUniforms.find(name);

		if (vertexIt == m_VertexUniforms.end() && fragmentIt == m_FragmentUniforms.end()) {
			LOG_ERR("[Metal][Shader] Uniform buffer %s not found in shader\n", name.c_str());
			abort();
		}

		for (MetalUniformData* uniform : { vertexIt != m_VertexUniforms.end() ? &vertexIt->second : nullptr,
										   fragmentIt != m_FragmentUniforms.end() ? &fragmentIt->second : nullptr }) {
			if (!uniform)
				continue;

			bool vertex = uniform->Type == MetalUniformLocationEnum::VERTEX;

			if (size <= kMaxInlineBytes) {
				if (vertex)
					MetalRendererAPI::BindShaderVertexBytes(data, size, uniform->Index);
				else
					MetalRendererAPI::BindShaderFragmentBytes(data, size, uniform->Index);
				continue;
			}

			if (uniform->Buffer != nullptr && uniform->Buffer->length() < size) {
				uniform->Buffer->release();
				uniform->Buffer = nullptr;
			}

			if (uniform->Buffer == nullptr)
				uniform->Buffer = MetalRendererAPI::GetDevice()->newBuffer(data, size, MTL::ResourceOptionCPUCacheModeDefault);
			else
				memcpy(uniform->Buffer->contents(), data, size);

			if (vertex)
				MetalRendererAPI::BindShaderVertexBuffer(uniform->Buffer, 0, uniform->Index);
			else
				MetalRendererAPI::BindShaderFragmentBuffer(uniform->Buffer, 0, uniform->Index);
		}
	}

    void MetalShader::SetUniform(const std::string name, const int& value)
	{
        UploadUniformInt(name, value);
	}
    void MetalShader::SetUniform(const std::string name, int* values, int count)
	{
        UploadUniformIntArray(name, values, count);
	}
    void MetalShader::SetUniform(const std::string name, const float& value)
	{
        UploadUniformFloat(name, value);
	}
    void MetalShader::SetUniform(const std::string name, const Vec2f& value)
	{
        UploadUniformFloat2(name, value);
	}
    void MetalShader::SetUniform(const std::string name, const Vec3f& value)
	{
        UploadUniformFloat3(name, value);
	}
    void MetalShader::SetUniform(const std::string name, const Vec4f& value)
	{
        UploadUniformFloat4(name, value);
	}
    void MetalShader::SetUniform(const std::string name, const Mat3f& value)
	{
        UploadUniformMat3(name, value);
	}
    void MetalShader::SetUniform(const std::string name, const Mat4f& value)
	{
        UploadUniformMat4(name, value);
	}
	
    void MetalShader::UploadUniformInt(const std::string& name, int value)
	{
		SetUniformBuffer(name, &value, sizeof(int));
	}
    void MetalShader::UploadUniformIntArray(const std::string& name, int* values, unsigned int count)
	{
		SetUniformBuffer(name, values, count * sizeof(int));
	}
    void MetalShader::UploadUniformFloat(const std::string& name, float value)
	{
		SetUniformBuffer(name, &value, sizeof(float));
	}
    void MetalShader::UploadUniformFloat2(const std::string& name, const Vec2f& value)
	{
		SetUniformBuffer(name, value.elements, sizeof(value.elements));
	}
    void MetalShader::UploadUniformFloat3(const std::string& name, const Vec3f& value)
	{
		SetUniformBuffer(name, value.elements, sizeof(value.elements));
	}
	void MetalShader::UploadUniformFloat4(const std::string& name, const Vec4f& value)
	{
		SetUniformBuffer(name, value.elements, sizeof(value.elements));
	}

	void MetalShader::UploadUniformMat3(const std::string& name, const Mat3f& matrix)
	{
		SetUniformBuffer(name, matrix.elements, sizeof(matrix.elements));
	}

	void MetalShader::UploadUniformMat4(const std::string& name, const Mat4f& matrix)
	{
		SetUniformBuffer(name, matrix.elements, sizeof(matrix.elements));
	}

    const std::string& MetalShader::GetName() const
	{
        return m_Name;
	}

	/*
	====================================================================================================
										End MetalShader
	====================================================================================================
	*/
	namespace MetalShaderStringUtils {

		// Parsing helper functions
		const char* FindToken(const char* str, const std::string& token)
		{
			const char* t = str;
			while ((t = strstr(t, token.c_str())))
			{
				bool left = str == t || isspace(t[-1]);
				bool right = !t[token.size()] || isspace(t[token.size()]);
				if (left && right)
					return t;

				t += token.size();
			}
			return nullptr;
		}

		const char* FindToken(const std::string& string, const std::string& token)
		{
			return FindToken(string.c_str(), token);
		}

		std::vector<std::string> SplitString(const std::string& string, const std::string& delimiters)
		{
			size_t start = 0;
			size_t end = string.find_first_of(delimiters);

			std::vector<std::string> result;

			while (end <= std::string::npos)
			{
				std::string token = string.substr(start, end - start);
				if (!token.empty())
					result.push_back(token);

				if (end == std::string::npos)
					break;

				start = end + 1;
				end = string.find_first_of(delimiters, start);
			}

			return result;
		}

		std::vector<std::string> SplitString(const std::string& string, const char delimiter)
		{
			return SplitString(string, std::string(1, delimiter));
		}

		std::vector<std::string> Tokenize(const std::string& string)
		{
			return SplitString(string, " \t\n");
		}

		std::vector<std::string> GetLines(const std::string& string)
		{
			return SplitString(string, "\n");
		}

		std::string GetBlock(const char* str, const char** outPosition)
		{
			const char* end = strstr(str, "}");
			if (!end)
				return str;

			if (outPosition)
				*outPosition = end;
			uint32_t length = end - str + 1;
			return std::string(str, length);
		}

		std::string GetStatement(const char* str, const char** outPosition)
		{
			const char* end = strstr(str, ";");
			if (!end)
				return str;

			if (outPosition)
				*outPosition = end;
			uint32_t length = end - str + 1;
			return std::string(str, length);
		}

		bool StartsWith(const std::string& string, const std::string& start)
		{
			return string.find(start) == 0;
		}
	}
}
