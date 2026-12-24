#pragma once

#include <string>
#include <vector>

#include <Core/Ref.h>
#include <Math/Math.h>

namespace Thane{

    enum class TextureFormat
	{
		None = 0,
		RGB = 1,
		RGBA = 2,
		Float16 = 3
	};

	enum class TextureWrap
	{
		None = 0,
		Clamp = 1,
		Repeat = 2
	};

    class Texture
	{
	public:
		virtual ~Texture() = default;

		virtual uint32_t GetWidth() const = 0;
		virtual uint32_t GetHeight() const = 0;
		virtual std::string GetPath() = 0;
		virtual void* GetRendererID() const = 0;
		virtual Mat42f GetTexCoords() const = 0;


		static uint32_t GetBPP(TextureFormat format);
		static uint32_t CalculateMipMapCount(uint32_t width, uint32_t height);

		virtual void SetData(const void* data, uint32_t size) = 0;

		virtual void Bind(uint32_t slot = 0) const = 0;

		virtual bool operator==(const Texture& other) const = 0;
	};

	struct Image;

	class Texture2D : public Texture
	{
	public:
		static Ref<Texture2D> Create(uint32_t width, uint32_t height);
		static Ref<Texture2D> Create(const std::string& path);
		static Ref<Texture2D> Create(const Image& image, const std::string& path = std::string());
		static Ref<Texture2D> CreateWithMipMaps(const Image& image);

		virtual Ref<Texture2D> GetSubTexture(int xPosPixels, int yPosPixels, int xSizePixels, int yTileSize) = 0;

		inline bool IsValid() { return m_Valid; } 

	protected:
		bool m_Valid = true;
	};

    class TextureCube : public Texture
	{
	public:
		static Ref<TextureCube> Create(TextureFormat format, uint32_t width, uint32_t height);
		static Ref<TextureCube> Create(const std::string& path);
		static Ref<TextureCube> Create(const Image& cross, const std::string& path = std::string());

		// The faces of a cube folded open: 4 wide and 3 high
		static bool IsCross(const Image& image);

		// In OpenGL's order: +X, -X, +Y, -Y, +Z, -Z. The top row is first
		static std::vector<uint8_t> CutFace(const Image& cross, uint32_t face);

		virtual uint32_t GetMipLevelCount() const = 0;

		virtual std::string GetPath() override = 0;
	};

}