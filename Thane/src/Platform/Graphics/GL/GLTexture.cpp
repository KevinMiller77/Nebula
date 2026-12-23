#include "GLTexture.h"

#include <glad/glad.h>
#include <stb_image/stb_image.h>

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

		LOG_ERR("Unknown texture format!\n");
		return GL_RGBA8;
	}

	GLTextureCube::GLTextureCube(TextureFormat format, uint32_t width, uint32_t height)
		: m_Format(format), m_Width(width), m_Height(height)
	{
		CreateStorage();
	}

	// The image is a cross, 4 faces wide and 3 faces high
	GLTextureCube::GLTextureCube(const std::string& path)
		: m_Format(TextureFormat::RGB), m_Width(1), m_Height(1), m_FilePath(path)
	{
		int width = 0, height = 0, channels = 0;
		stbi_set_flip_vertically_on_load(false);
		stbi_uc* pixels = stbi_load(path.c_str(), &width, &height, &channels, STBI_rgb);

		bool isCross = pixels && width >= 4 && width / 4 == height / 3;
		if (isCross)
			m_Width = m_Height = width / 4;
		else
			LOG_ERR("[TextureCube] %s isn't an image of 4x3 square faces\n", path.c_str());

		CreateStorage();

		if (isCross)
			UploadFaces(pixels, width);

		stbi_image_free(pixels);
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

	void GLTextureCube::UploadFaces(const uint8_t* pixels, uint32_t imageWidth)
	{
		struct Face { uint32_t Column, Row; };

		// In OpenGL's order: +X, -X, +Y, -Y, +Z, -Z
		const Face faces[] = { { 2, 1 }, { 0, 1 }, { 1, 0 }, { 1, 2 }, { 1, 1 }, { 3, 1 } };

		glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
		glPixelStorei(GL_UNPACK_ROW_LENGTH, imageWidth);

		for (int i = 0; i < 6; i++)
		{
			size_t firstPixel = (size_t)faces[i].Row * m_Height * imageWidth + (size_t)faces[i].Column * m_Width;
			glTextureSubImage3D(m_RendererID, 0, 0, 0, i, m_Width, m_Height, 1, GL_RGB, GL_UNSIGNED_BYTE, pixels + firstPixel * 3);
		}

		glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
		glPixelStorei(GL_UNPACK_ALIGNMENT, 4);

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
