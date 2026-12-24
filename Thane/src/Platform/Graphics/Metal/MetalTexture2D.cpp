#include "MetalTexture2D.h"
#include <Thane_pch.h>

#include <Metal/Metal.hpp>

#include <Graphics/Image.h>
#include <Utils/Logging.h>
#include <Graphics/RendererAPI.h>
#include <Platform/Graphics/Metal/MetalRendererAPI.h>
#include <Platform/Graphics/Metal/MetalContext.h>


namespace Thane{
    MetalTexture2D::MetalTexture2D(uint32_t width, uint32_t height)
		: m_Width(width), m_Height(height)
	{
		THN_PROFILE_FUNCTION();
		Allocate(false);
	}

	MetalTexture2D::MetalTexture2D(const Image& image, const std::string& path, bool hasMipMaps)
		: m_Path(path), m_Width(image.Width), m_Height(image.Height)
	{
		THN_PROFILE_FUNCTION();
		m_Valid = image.Loaded;

		Allocate(hasMipMaps);
		SetData(image.Pixels.data(), (uint32_t)image.Pixels.size());

		if (hasMipMaps && m_Texture)
			SetMipMaps(image);
	}

	MetalTexture2D::MetalTexture2D(const MetalTexture2D& parent, uint32_t width, uint32_t height, const Mat42f& textureCoords)
		: m_Path(parent.m_Path), m_Width(width), m_Height(height), m_Texture(parent.m_Texture), m_TextureCoords(textureCoords)
	{
		m_Valid = parent.m_Valid;
		if (m_Texture)
			m_Texture->retain();
	}

	MetalTexture2D::MetalTexture2D(MTL::Texture* texture, const Mat42f& textureCoords)
		: m_Width((uint32_t)texture->width()), m_Height((uint32_t)texture->height()), m_Texture(texture), m_TextureCoords(textureCoords)
	{
		m_Texture->retain();
	}

	MetalTexture2D::~MetalTexture2D()
	{
		if (m_Texture)
			m_Texture->release();
	}

	void MetalTexture2D::Allocate(bool hasMipMaps)
	{
		if (MetalRendererAPI::s_Context == nullptr) {
			LOG_ERR("[Metal][Texture2D] MetalRendererAPI not initialized!\n");
			return;
		}

		MTL::TextureDescriptor* desc = MTL::TextureDescriptor::texture2DDescriptor(MTL::PixelFormatRGBA8Unorm, m_Width, m_Height, hasMipMaps);
		desc->setStorageMode(MTL::StorageModeShared);
		desc->setUsage(MTL::TextureUsageShaderRead | MTL::TextureUsageShaderWrite);

		m_Texture = MetalRendererAPI::GetDevice()->newTexture(desc);
		if (!m_Texture)
			LOG_ERR("[Metal][Texture2D] Failed to allocate texture!\n");
	}

	void MetalTexture2D::SetData(const void* data, uint32_t size)
	{
		THN_PROFILE_FUNCTION();
		
		if (!m_Texture) {
			LOG_ERR("[Metal][Texture2D] Attempted to set a Metal texture data but texture is not initialzed!\n");
			return;
		}

		size_t bytesPerPixel = 4;
		if (size != m_Width * m_Height * bytesPerPixel) {
			LOG_ERR("[Metal][Texture2D] Data must be entire texture!\n");
			return;
		}

		size_t bytesPerRow = m_Width * bytesPerPixel;
		m_Texture->replaceRegion(
			MTL::Region::Make2D(0, 0, m_Width, m_Height), 
			0,
			data,
			bytesPerRow
		);
	}

	void MetalTexture2D::SetMipMaps(const Image& image)
	{
		Image smaller = image;
		for (uint32_t level = 1; level < m_Texture->mipmapLevelCount(); level++) {
			smaller = smaller.ShrinkToHalf();

			size_t bytesPerRow = smaller.Pixels.size() / smaller.Height;
			m_Texture->replaceRegion(MTL::Region::Make2D(0, 0, smaller.Width, smaller.Height), level, smaller.Pixels.data(), bytesPerRow);
		}
	}

	void MetalTexture2D::Bind(uint32_t slot) const { 
		if (!m_Texture) {
			LOG_ERR("[Metal][Texture2D] Attempted to bind a Metal texture but texture is not initialzed!\n");
			return;
		}

		MetalRendererAPI::BindShaderFragmentTexture(m_Texture, slot);
	}

	//	Pixel counts in
	Ref<Texture2D> MetalTexture2D::GetSubTexture(int xPosPixels, int yPosPixels, int xSizePixels, int ySizePixels)
	{
		float w = (float)m_Width;
		float h = (float)m_Height;

		Vec2f botL = { (float)(xPosPixels) 				 / w ,  (yPosPixels) / h };  // 0, 1
		Vec2f botR = { (float)(xPosPixels + xSizePixels) / w , (yPosPixels)	/ h	};  //  1, 1
		Vec2f topL = { (float)(xPosPixels) 				 / w , (yPosPixels + ySizePixels) / h	}; // 0, 0
		Vec2f topR = { (float)(xPosPixels + xSizePixels) / w , (yPosPixels + ySizePixels) / h 	};  // 1 0

		Mat42f out = { botL, botR, topR, topL};

		return CreateRef<MetalTexture2D>(*this, xSizePixels, ySizePixels, out);
	}
}