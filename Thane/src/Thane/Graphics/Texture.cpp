#include "Texture.h"

#include <Graphics/Image.h>
#include <Graphics/RendererAPI.h>
#include <Core/PlatformInfo.h>
#ifdef THN_GAPI_OPENGL
#include <Platform/Graphics/GL/GLTexture2D.h>
#include <Platform/Graphics/GL/GLTexture.h>
#endif
#ifdef THN_GAPI_METAL
#include <Platform/Graphics/Metal/MetalTexture2D.h>
#endif

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

namespace Thane{

    uint32_t Texture::GetBPP(TextureFormat format)
	{
		switch (format)
		{
			case TextureFormat::RGB:    return 3;
			case TextureFormat::RGBA:   return 4;
			default: { LOG_ERR("[Texture][GetBPP] Unknown TextureFormat!\n"); abort(); }
		}
		return 0;
	}

	uint32_t Texture::CalculateMipMapCount(uint32_t width, uint32_t height)
	{
		uint32_t levels = 1;
		while ((width | height) >> levels)
			levels++;

		return levels;
	}
    
    Ref<Texture2D> Texture2D::Create(uint32_t width, uint32_t height)
	{
		switch (RendererAPI::GetAPI())
		{
			case RendererAPI::API::None:    LOG_ERR("[Texture2D] RendererAPI::None is currently not supported!\n"); return nullptr;
#ifdef THN_GAPI_OPENGL
			case RendererAPI::API::OpenGL:  return CreateRef<GLTexture2D>(width, height);
#endif
#ifdef THN_GAPI_METAL
			case RendererAPI::API::Metal:   return CreateRef<MetalTexture2D>(width, height);
#endif
			default: { LOG_ERR("[Texture2D][Create] Platform is currently not supported!\n"); return nullptr; }
		}

		LOG_ERR("[Texture2D] Unknown RendererAPI!\n");
		return nullptr;
	}

	Ref<Texture2D> Texture2D::Create(const std::string& path)
	{
		return Create(Image::Load(path), path);
	}

	static Ref<Texture2D> CreateFromImage(const Image& image, const std::string& path, bool hasMipMaps)
	{
		switch (RendererAPI::GetAPI())
		{
			case RendererAPI::API::None:    LOG_ERR("[Texture2D] RendererAPI::None is currently not supported!\n"); return nullptr;
#ifdef THN_GAPI_OPENGL
			case RendererAPI::API::OpenGL:  return CreateRef<GLTexture2D>(image, path, hasMipMaps);
#endif
#ifdef THN_GAPI_METAL
			case RendererAPI::API::Metal:   return CreateRef<MetalTexture2D>(image, path, hasMipMaps);
#endif
			default: { LOG_ERR("[Texture2D][Create] Platform is currently not supported!\n"); return nullptr; }
		}

		LOG_ERR("[Texture2D] Unknown RendererAPI!\n");
		return nullptr;
	}

	Ref<Texture2D> Texture2D::Create(const Image& image, const std::string& path)
	{
		return CreateFromImage(image, path, false);
	}

	Ref<Texture2D> Texture2D::CreateWithMipMaps(const Image& image)
	{
		return CreateFromImage(image, std::string(), true);
	}

    Ref<TextureCube> TextureCube::Create(TextureFormat format, uint32_t width, uint32_t height)
	{
		switch (RendererAPI::GetAPI())

		{
			case RendererAPI::API::None: return nullptr;
#ifdef THN_GAPI_OPENGL
			case RendererAPI::API::OpenGL: return CreateRef<GLTextureCube>(format, width, height);
#endif
			default: { LOG_ERR("[TextureCube][Create] Platform is not supported!\n"); abort(); }
		}
		LOG_ERR("[TextureCube] Unknown RendererAPI\n");
		return nullptr;
	}

	Ref<TextureCube> TextureCube::Create(const std::string& path)
	{
		return Create(Image::Load(path), path);
	}

	Ref<TextureCube> TextureCube::Create(const Image& cross, const std::string& path)
	{
		switch (RendererAPI::GetAPI())
		{
			case RendererAPI::API::None: return nullptr;
#ifdef THN_GAPI_OPENGL
			case RendererAPI::API::OpenGL: return CreateRef<GLTextureCube>(cross, path);
#endif
			default: { LOG_ERR("[TextureCube] Not supported by this graphics API yet\n"); return nullptr; }
		}
	}

	bool TextureCube::IsCross(const Image& image)
	{
		return image.Width > 0 && image.Width % 4 == 0 && image.Width / 4 * 3 == image.Height;
	}

	std::vector<uint8_t> TextureCube::CutFace(const Image& cross, uint32_t face)
	{
		constexpr size_t BytesPerPixel = 4;
		constexpr struct { uint32_t Column, Row; } Places[] = { { 2, 1 }, { 0, 1 }, { 1, 0 }, { 1, 2 }, { 1, 1 }, { 3, 1 } };

		uint32_t side = cross.Width / 4;
		std::vector<uint8_t> pixels;
		pixels.reserve(side * side * BytesPerPixel);

		for (uint32_t row = 0; row < side; row++)
		{
			size_t imageRow = cross.Height - 1 - (Places[face].Row * side + row);
			auto start = cross.Pixels.begin() + (imageRow * cross.Width + Places[face].Column * side) * BytesPerPixel;
			pixels.insert(pixels.end(), start, start + side * BytesPerPixel);
		}

		return pixels;
	}


}