#include "GLTexture2D.h"

#include <Thane_pch.h>
#include <glad/glad.h>
#include <Graphics/Image.h>
#include <Utils/Logging.h>

namespace Thane{
    GLTexture2D::GLTexture2D(uint32_t width, uint32_t height)
		: Width(width), Height(height)
	{
		THN_PROFILE_FUNCTION();
		Allocate(GL_LINEAR);
	}

	GLTexture2D::GLTexture2D(const std::string& path)
		: Path(path)
	{
		THN_PROFILE_FUNCTION();
		Image image = Image::Load(path);
		m_Valid = image.Loaded;
		Width = image.Width;
		Height = image.Height;

		Allocate(GL_NEAREST);
		SetData(image.Pixels.data(), (uint32_t)image.Pixels.size());
	}

	GLTexture2D::GLTexture2D(const GLTexture2D& parent, uint32_t width, uint32_t height, const Mat42f& textureCoords)
		: Path(parent.Path), Width(width), Height(height), ID(parent.ID), TextureCoords(textureCoords)
	{
		m_Valid = parent.m_Valid;
	}

	GLTexture2D::GLTexture2D(uint32_t id, uint32_t width, uint32_t height)
		: Width(width), Height(height), ID(CreateRef<uint32_t>(id))
	{
	}

	void GLTexture2D::Allocate(GLenum magnifyFilter)
	{
		ID = Ref<uint32_t>(new uint32_t(0), [](uint32_t* id) {
			glDeleteTextures(1, id);
			delete id;
		});

		glCreateTextures(GL_TEXTURE_2D, 1, ID.get());
		glTextureStorage2D(*ID, 1, GL_RGBA8, Width, Height);

		glTextureParameteri(*ID, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
		glTextureParameteri(*ID, GL_TEXTURE_MAG_FILTER, magnifyFilter);

		glTextureParameteri(*ID, GL_TEXTURE_WRAP_S, GL_REPEAT);
		glTextureParameteri(*ID, GL_TEXTURE_WRAP_T, GL_REPEAT);
	}

	void GLTexture2D::SetData(void* data, uint32_t size)
	{
		THN_PROFILE_FUNCTION();
		constexpr uint32_t bytesPerPixel = 4;
		if (size != Width * Height * bytesPerPixel)
		{
			LOG_ERR("[GL][Texture2D] Data must be entire texture!\n");
			return;
		}

		glTextureSubImage2D(*ID, 0, 0, 0, Width, Height, GL_RGBA, GL_UNSIGNED_BYTE, data);
	}

	void GLTexture2D::Bind(uint32_t slot) const
	{
		glBindTextureUnit(slot, *ID);
	}

	//	Pixel counts in
	Ref<Texture2D> GLTexture2D::GetSubTexture(int xPosPixels, int yPosPixels, int xSizePixels, int ySizePixels)
	{
		float w = (float)Width;
		float h = (float)Height;

		Vec2f botL = { (float)(xPosPixels) 				 / w ,  (yPosPixels) / h };  // 0, 1
		Vec2f botR = { (float)(xPosPixels + xSizePixels) / w , (yPosPixels)	/ h	};  //  1, 1
		Vec2f topL = { (float)(xPosPixels) 				 / w , (yPosPixels + ySizePixels) / h	}; // 0, 0
		Vec2f topR = { (float)(xPosPixels + xSizePixels) / w , (yPosPixels + ySizePixels) / h 	};  // 1 0

		Mat42f out = { botL, botR, topR, topL};

		return CreateRef<GLTexture2D>(*this, xSizePixels, ySizePixels, out);
	}
}