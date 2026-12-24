#pragma once

#include <Graphics/Texture.h>
#include <Core/ThaneCommon.h>

namespace MTL {
    class Texture;
}

namespace Thane{
    class MetalTexture2D : public Texture2D
	{
	public:
		MetalTexture2D(uint32_t width, uint32_t height);
		MetalTexture2D(const Image& image, const std::string& path, bool hasMipMaps);

		// Part of another texture, which stays alive as long as this does. Coordinates are 0 to 1
		MetalTexture2D(const MetalTexture2D& parent, uint32_t width, uint32_t height, const Mat42f& textureCoords);
		MetalTexture2D(MTL::Texture* texture, const Mat42f& textureCoords);

		virtual ~MetalTexture2D();

		MetalTexture2D(const MetalTexture2D&) = delete;
		MetalTexture2D& operator=(const MetalTexture2D&) = delete;

		virtual uint32_t GetWidth() const override { return m_Width;  }
		virtual uint32_t GetHeight() const override { return m_Height; }
		virtual std::string GetPath() override { return m_Path; };
		virtual void* GetRendererID() const override { return m_Texture; }
		virtual Mat42f GetTexCoords() const override { return m_TextureCoords; };
		virtual Ref<Texture2D> GetSubTexture(int xPosPixels, int yPosPixels, int xSizePixels = 16, int yTileSize = 16) override;
		
		virtual void SetData(const void* data, uint32_t size) override;

		virtual void Bind(uint32_t slot = 0) const override;

		virtual bool operator==(const Texture& other) const override
		{
			return m_Texture == ((MetalTexture2D&)other).m_Texture;
		}
	private:
		void Allocate(bool hasMipMaps);
		void SetMipMaps(const Image& image);

		std::string m_Path;

		uint32_t m_Width, m_Height;
		MTL::Texture* m_Texture = nullptr;
		Mat42f m_TextureCoords = { { 0.0f, 0.0f }, { 1.0f, 0.0f }, { 1.0f, 1.0f }, { 0.0f, 1.0f } };

        friend class MetalRendererAPI;
	};
}