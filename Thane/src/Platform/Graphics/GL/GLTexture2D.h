#pragma once

#include <Graphics/Texture.h>
#include <Core/ThaneCommon.h>

typedef uint32 GLenum;

namespace Thane{
    class GLTexture2D : public Texture2D
	{
	public:
		GLTexture2D(uint32_t width, uint32_t height);
		GLTexture2D(const Image& image, const std::string& path, bool hasMipMaps);

		// Part of another texture, which stays alive as long as this does. Coordinates are 0 to 1
		GLTexture2D(const GLTexture2D& parent, uint32_t width, uint32_t height, const Mat42f& textureCoords);

		// Doesn't own the texture
		GLTexture2D(uint32_t id, uint32_t width, uint32_t height);

		GLTexture2D(const GLTexture2D&) = delete;
		GLTexture2D& operator=(const GLTexture2D&) = delete;

		virtual uint32_t GetWidth() const override { return Width;  }
		virtual uint32_t GetHeight() const override { return Height; }
		virtual std::string GetPath() override { return Path; };
		virtual void* GetRendererID() const override { return ID.get(); }
		virtual Mat42f GetTexCoords() const override { return TextureCoords; };
		virtual Ref<Texture2D> GetSubTexture(int xPosPixels, int yPosPixels, int xSizePixels = 16, int yTileSize = 16) override;
		
		virtual void SetData(const void* data, uint32_t size) override;

		virtual void Bind(uint32_t slot = 0) const override;

		virtual bool operator==(const Texture& other) const override
		{
			return *ID == *((GLTexture2D&)other).ID;
		}
	private:
		void Allocate(GLenum magnifyFilter, uint32_t levels);

		std::string Path;
		uint32_t Width, Height;
		Ref<uint32_t> ID; // Shared with sub-textures. The last one deletes the texture
		Mat42f TextureCoords = { { 0.0f, 0.0f }, { 1.0f, 0.0f }, { 1.0f, 1.0f }, { 0.0f, 1.0f } };
	};
}