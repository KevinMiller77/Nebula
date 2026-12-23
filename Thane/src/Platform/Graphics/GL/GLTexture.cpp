#include "GLTexture.h"

#include <glad/glad.h>

#include <Graphics/Image.h>

namespace Thane {

	static GLenum ToSizedFormat(TextureFormat format)
	{
		switch (format)
		{
			case TextureFormat::RGB:     return GL_RGB8;
			case TextureFormat::RGBA:    return GL_RGBA8;
			case TextureFormat::Float16: return GL_RGBA16F;
			default: {}
		}

		LOG_ERR("[GL][Texture] Unknown texture format!\n");
		return GL_RGBA8;
	}

	GLTextureCube::GLTextureCube(TextureFormat format, uint32_t width, uint32_t height)
		: m_Format(format), m_Width(width), m_Height(height)
	{
		CreateStorage();
	}

	GLTextureCube::GLTextureCube(const Image& cross, const std::string& path)
		: m_Format(TextureFormat::RGBA), m_Width(1), m_Height(1), m_FilePath(path)
	{
		bool isCross = IsCross(cross);
		if (isCross)
			m_Width = m_Height = cross.Width / 4;
		else
			LOG_ERR("[TextureCube] %s isn't an image of 4x3 square faces\n", path.c_str());

		CreateStorage();

		if (isCross)
			UploadFaces(cross);
	}

	GLTextureCube::~GLTextureCube()
	{
		glDeleteTextures(1, &m_RendererID);
	}

	void GLTextureCube::CreateStorage()
	{
		uint32_t levels = GetMipLevelCount();

		glCreateTextures(GL_TEXTURE_CUBE_MAP, 1, &m_RendererID);
		glTextureStorage2D(m_RendererID, levels, ToSizedFormat(m_Format), m_Width, m_Height);

		glTextureParameteri(m_RendererID, GL_TEXTURE_MIN_FILTER, levels > 1 ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
		glTextureParameteri(m_RendererID, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTextureParameteri(m_RendererID, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTextureParameteri(m_RendererID, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		glTextureParameteri(m_RendererID, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
	}

	void GLTextureCube::UploadFaces(const Image& cross)
	{
		for (int face = 0; face < 6; face++)
			glTextureSubImage3D(m_RendererID, 0, 0, 0, face, m_Width, m_Height, 1, GL_RGBA, GL_UNSIGNED_BYTE, CutFace(cross, face).data());

		glGenerateTextureMipmap(m_RendererID);
	}

	void GLTextureCube::Bind(uint32_t slot) const
	{
		glBindTextureUnit(slot, m_RendererID);
	}

	uint32_t GLTextureCube::GetMipLevelCount() const
	{
		return Texture::CalculateMipMapCount(m_Width, m_Height);
	}
}
