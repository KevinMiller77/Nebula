#include "Renderer2D.h"
#include "BuiltinShaders.h"
#include <Core/EngineAssets.h>
namespace Nebula{
	static Renderer2DData s_2DData;

	void Renderer2D::ReloadShaders()
	{
		// TexQuad
		s_2DData.TextureShader->Reload(true);
		s_2DData.TextureShader->Bind();

		// Tex samplers
		int32_t samplers[s_2DData.MaxTextureSlots];
		for (uint32_t i = 0; i < s_2DData.MaxTextureSlots; i++) {
			samplers[i] = i;
		}
		
		// Line
		s_2DData.LineShader->Reload(true);
	}

	void Renderer2D::Init()
	{
		/*

			Quad setup

		*/

		// Init a vertex array defining the buffer layour and index buffer
		s_2DData.QuadVertexArray = VertexArray::Create();
		s_2DData.QuadVertexBuffer = VertexBuffer::Create(s_2DData.MaxQuadVertices * sizeof(QuadVertex));
		s_2DData.QuadVertexBuffer->SetLayout({
			{ ShaderDataType::Float3, "Translation" },
            { ShaderDataType::Float3, "Rotation" },
            { ShaderDataType::Float3, "Scale" },
            { ShaderDataType::Float4, "QuadIndexPos" },

			{ ShaderDataType::Float4, "Color" },
			{ ShaderDataType::Float2, "TexCoord" },
			{ ShaderDataType::Float, "TexIndex" },
			{ ShaderDataType::Float, "TilingFactor" },
            { ShaderDataType::Int, "EntityID" }
		});
		s_2DData.QuadVertexArray->AddVertexBuffer(s_2DData.QuadVertexBuffer);
		s_2DData.QuadVertexBufferBase = new QuadVertex[s_2DData.MaxQuadVertices];

		uint32_t* quadIndices = new uint32_t[s_2DData.MaxQuadIndices];
		uint32_t offset = 0;
		for (uint32_t i = 0; i < s_2DData.MaxQuadIndices; i += 6)
		{
			quadIndices[i + 0] = offset + 0;
			quadIndices[i + 1] = offset + 1;
			quadIndices[i + 2] = offset + 2;

			quadIndices[i + 3] = offset + 2;
			quadIndices[i + 4] = offset + 3;
			quadIndices[i + 5] = offset + 0;

			offset += 4;
		}

		s_2DData.QuadIndexBuffer = IndexBuffer::Create(quadIndices, s_2DData.MaxQuadIndices);
		s_2DData.QuadVertexArray->SetIndexBuffer(s_2DData.QuadIndexBuffer);
		delete[] quadIndices;

		// Create or get the TexQuad shader for rendering Quads
		if (s_2DData.TextureShader == nullptr) {
			s_2DData.TextureShader = Shader::Create(EngineAssets::ShaderPath("shaders/TexQuad"));
		} else {
			s_2DData.TextureShader = Renderer::GetShaderLibrary()->Get("TexQuad");
		}
		assert((s_2DData.TextureShader));

		for (int depthTest = 0; depthTest < 2; depthTest++) {
			PipelineSpecification spec;
			spec.Shader = s_2DData.TextureShader;
			spec.Layout = s_2DData.QuadVertexBuffer->GetLayout();
			spec.Blend = BlendMode::Alpha;
			spec.DepthTest = depthTest;
			spec.DepthWrite = depthTest;
			s_2DData.QuadPipelines[depthTest] = Pipeline::Create(spec);
		}

		// Setup a blank white texture to be used with flat color quads
		s_2DData.WhiteTexture = Texture2D::Create(1, 1);
		uint32_t whiteTextureData = 0xffffffff;
		s_2DData.WhiteTexture->SetData(&whiteTextureData, sizeof(uint32_t));

		// Setup sampler space for all textures
		int32_t samplers[s_2DData.MaxTextureSlots];
		for (uint32_t i = 0; i < s_2DData.MaxTextureSlots; i++)
			samplers[i] = i;


		// Bind the texture shader and set the default uniform for it
//		s_2DData.TextureShader->Bind();
//		s_2DData.TextureShader->SetUniform("u_Textures", samplers, s_2DData.MaxTextureSlots);

		// Set first texture slot to 0
		s_2DData.TextureSlots[0] = s_2DData.WhiteTexture;

		// Setup a reusable quad vertex positions map
		s_2DData.QuadVertexPositions[0] = { -0.5f, -0.5f, 0.0f, 1.0f };
		s_2DData.QuadVertexPositions[1] = {  0.5f, -0.5f, 0.0f, 1.0f };
		s_2DData.QuadVertexPositions[2] = {  0.5f,  0.5f, 0.0f, 1.0f };
		s_2DData.QuadVertexPositions[3] = { -0.5f,  0.5f, 0.0f, 1.0f };

		/*

			Setup line

		 */

		// Create a vertex array for the line renderer
		s_2DData.LineVertexArray = VertexArray::Create();
			
		s_2DData.LineVertexBuffer = VertexBuffer::Create(s_2DData.MaxLineVertices * sizeof(LineVertex));
		s_2DData.LineVertexBuffer->SetLayout({
			{ ShaderDataType::Float3, "Position" },
			{ ShaderDataType::Float4, "Color" },
		});
		s_2DData.LineVertexArray->AddVertexBuffer(s_2DData.LineVertexBuffer);

		s_2DData.LineVertexBufferBase = new LineVertex[s_2DData.MaxLineVertices];

		uint32_t* lineIndicies = new uint32_t[s_2DData.MaxLineIndices];
		for (uint32_t i = 0; i < s_2DData.MaxLineIndices; i++)
		{
			lineIndicies[i] = i;
		}
		s_2DData.LineIndexBuffer = IndexBuffer::Create(lineIndicies, s_2DData.MaxLineIndices);
		s_2DData.LineVertexArray->SetIndexBuffer(s_2DData.LineIndexBuffer);
		delete[] lineIndicies;

		if (s_2DData.LineShader == nullptr) {
			s_2DData.LineShader = Shader::Create(EngineAssets::ShaderPath("shaders/Line"));
		} else {
			s_2DData.LineShader = Renderer::GetShaderLibrary()->Get("Line");
		}

		for (int depthTest = 0; depthTest < 2; depthTest++) {
			PipelineSpecification spec;
			spec.Shader = s_2DData.LineShader;
			spec.Layout = s_2DData.LineVertexBuffer->GetLayout();
			spec.Blend = BlendMode::Alpha;
			spec.DepthTest = depthTest;
			spec.DepthWrite = depthTest;
			s_2DData.LinePipelines[depthTest] = Pipeline::Create(spec);
		}
	}

	void Renderer2D::Shutdown()
	{
		s_2DData.CurrentMaterial = nullptr;
		s_2DData.TextMaterial = nullptr;
		s_2DData.MaterialPipelines.clear();

		delete[] s_2DData.QuadVertexBufferBase;
		delete[] s_2DData.LineVertexBufferBase;
	}

	// Scenes in one frame keep appending, so a later pass can't overwrite vertices the GPU hasn't read
	void Renderer2D::BeginFrame()
	{
		s_2DData.QuadIndexCount = 0;
		s_2DData.QuadBatchStart = 0;
		s_2DData.QuadVertexBufferPtr = s_2DData.QuadVertexBufferBase;
	}

	void Renderer2D::BeginScene(Camera& camera, Mat4f transform, bool depthTest)
	{
		ResetStats();
		s_2DData.CurrentMaterial = nullptr;

        s_2DData.DepthTest = depthTest;
		s_2DData.viewProj = camera.GetProjection() * transform.invertMatrix();

		if (s_2DData.TextureShader)
		{
			s_2DData.TextureShader.get()->Bind();
			s_2DData.TextureShader->SetUniformBuffer("Camera", s_2DData.viewProj.elements, sizeof(Vec4f) * 4);
		}

		s_2DData.LineIndexCount = 0;
		s_2DData.LineVertexBufferPtr = s_2DData.LineVertexBufferBase;

		s_2DData.TextureSlotIndex = 1;
	}

    void Renderer2D::BeginScene(EditorCamera& camera, bool depthTest)
	{
		ResetStats();
		s_2DData.CurrentMaterial = nullptr;

        s_2DData.DepthTest = depthTest;
        
        Renderer2D::DrawLine({-50000, 0, 0}, {50000, 0, 0}, {1.0, 1.0, 1.0, 1.0});

		s_2DData.viewProj = camera.GetViewProjection();

		if (s_2DData.TextureShader)
		{
			s_2DData.TextureShader.get()->Bind();
			s_2DData.TextureShader->SetUniformBuffer("Camera", s_2DData.viewProj.elements, sizeof(Vec4f) * 4);
		}

		s_2DData.LineIndexCount = 0;
		s_2DData.LineVertexBufferPtr = s_2DData.LineVertexBufferBase;

		s_2DData.TextureSlotIndex = 1;
	}

	void Renderer2D::BeginScene(Mat4f viewProj, bool depthTest)
	{
		ResetStats();
		s_2DData.CurrentMaterial = nullptr;

        s_2DData.DepthTest = depthTest;
        
		s_2DData.viewProj = viewProj;
        
        s_2DData.TextureShader->SetUniformBuffer("Camera", s_2DData.viewProj.elements, sizeof(Vec4f) * 4);
        s_2DData.LineShader->SetUniformBuffer("Camera", s_2DData.viewProj.elements, sizeof(Vec4f) * 4);

		s_2DData.LineIndexCount = 0;
		s_2DData.LineVertexBufferPtr = s_2DData.LineVertexBufferBase;

		s_2DData.TextureSlotIndex = 1;
	}

	void Renderer2D::EndScene()
	{
		FlushQuads();

		//Lines
		uint32_t data = (uint8_t*)s_2DData.LineVertexBufferPtr - (uint8_t*)s_2DData.LineVertexBufferBase;
		if (data)
		{
			s_2DData.LineVertexBuffer->SetData(s_2DData.LineVertexBufferBase, data);

			s_2DData.LinePipelines[s_2DData.DepthTest]->Bind();

			s_2DData.LineVertexArray->Bind();

			RendererConfig::DrawIndexed(s_2DData.LineIndexCount, PrimativeType::LINES);
			s_2DData.Stats.DrawCalls++;
		}
	}

	void Renderer2D::Flush()
	{}

	// Batches within a frame append to the vertex buffer, so draws the GPU hasn't run yet keep their vertices
	void Renderer2D::FlushQuads()
	{
		uint32_t vertexCount = (uint32_t)(s_2DData.QuadVertexBufferPtr - s_2DData.QuadVertexBufferBase);
		uint32_t batchVertexCount = vertexCount - s_2DData.QuadBatchStart;
		if (batchVertexCount == 0)
			return;

		s_2DData.QuadVertexBuffer->SetData(s_2DData.QuadVertexBufferBase, vertexCount * sizeof(QuadVertex));

		Ref<Shader> shader = s_2DData.TextureShader;
		if (s_2DData.CurrentMaterial) {
			shader = s_2DData.CurrentMaterial->GetShader();
			GetMaterialPipeline(shader)->Bind();
		} else {
			s_2DData.QuadPipelines[s_2DData.DepthTest]->Bind();
		}

		// A material shader may have reused the camera's slot
		if (shader->GetShaderBuffers().count("Camera"))
			shader->SetUniformBuffer("Camera", s_2DData.viewProj.elements, sizeof(Vec4f) * 4);

		if (s_2DData.CurrentMaterial)
			s_2DData.CurrentMaterial->Bind();

		for (uint32_t i = 0; i < s_2DData.TextureSlotIndex; i++)
			s_2DData.TextureSlots[i]->Bind(i);

		for (uint32_t i = s_2DData.TextureSlotIndex; i < s_2DData.MaxTextureSlots; i++)
			s_2DData.WhiteTexture->Bind(i);

		s_2DData.QuadVertexArray->Bind();

		RendererConfig::DrawElementsBaseVertex(PrimativeType::TRIANGLES, batchVertexCount / 4 * 6, PrimativeDataType::UNSIGNED_INT, 0, s_2DData.QuadBatchStart);
		s_2DData.Stats.DrawCalls++;

		s_2DData.QuadBatchStart = vertexCount;
		s_2DData.TextureSlotIndex = 1;
	}

	void Renderer2D::SetMaterial(const Ref<Material>& material)
	{
		if (material == s_2DData.CurrentMaterial)
			return;

		FlushQuads();
		s_2DData.CurrentMaterial = material;
	}

	void Renderer2D::DrawString(const std::string& text, const Ref<Font>& font, const Vec3f& position, float size, const Vec4f& color, int entityID)
	{
		TextParams params;
		params.Size = size;
		params.Color = color;
		DrawString(text, font, position, params, entityID);
	}

	void Renderer2D::DrawString(const std::string& text, const Ref<Font>& font, const Vec3f& position, const TextParams& params, int entityID)
	{
		if (!font)
			return;

		if (!s_2DData.TextMaterial)
			s_2DData.TextMaterial = Material::Create(Shader::Create(EngineAssets::ShaderPath("shaders/Text")));

		SetMaterial(s_2DData.TextMaterial);

		Vec3f noRotation = { 0.0f, 0.0f, 0.0f };
		float size = params.Size;

		for (const PlacedGlyph& placed : LayoutText(text, *font, params))
		{
			const Glyph& glyph = *placed.Glyph;
			Vec3f center = {
				position.X + placed.Pen.X + (glyph.Offset.X + glyph.Size.X * 0.5f) * size,
				position.Y + placed.Pen.Y + (glyph.Offset.Y + glyph.Size.Y * 0.5f) * size,
				position.Z
			};
			Vec3f scale = { glyph.Size.X * size, glyph.Size.Y * size, 1.0f };
			float weightInTilingFactor = placed.Bold ? 2.0f : 1.0f;
			DrawQuad(Mat4f(1.0f), entityID, center, scale, noRotation, glyph.Texture, weightInTilingFactor, placed.Color);
		}

		SetMaterial(nullptr);
	}

	Ref<Pipeline> Renderer2D::GetMaterialPipeline(const Ref<Shader>& shader)
	{
		auto key = std::make_pair(shader.get(), s_2DData.DepthTest);
		auto it = s_2DData.MaterialPipelines.find(key);
		if (it != s_2DData.MaterialPipelines.end())
			return it->second;

		PipelineSpecification spec;
		spec.Shader = shader;
		spec.Layout = s_2DData.QuadVertexBuffer->GetLayout();
		spec.Blend = BlendMode::Alpha;
		spec.DepthTest = s_2DData.DepthTest;
		spec.DepthWrite = s_2DData.DepthTest;

		Ref<Pipeline> pipeline = Pipeline::Create(spec);
		s_2DData.MaterialPipelines[key] = pipeline;
		return pipeline;
	}

	void Renderer2D::FlushAndReset()
	{
		EndScene();

		s_2DData.QuadIndexCount = 0;
		s_2DData.QuadBatchStart = 0;
		s_2DData.QuadVertexBufferPtr = s_2DData.QuadVertexBufferBase;

		s_2DData.LineIndexCount = 0;
		s_2DData.LineVertexBufferPtr = s_2DData.LineVertexBufferBase;

		s_2DData.TextureSlotIndex = 1;
	}

	
	void Renderer2D::FlushAndResetLines()
	{

	}


	void Renderer2D::DrawQuad(const Mat4f& modelMat, const int entityID,  const Vec2f& position, const Vec3f& scale, Vec3f& rotation, const Vec4f& color)
	{
		DrawQuad(modelMat, entityID, { position.X, position.Y, 0.0f }, scale, rotation, color);
	}

	void Renderer2D::DrawQuad(const Mat4f& modelMat, const int entityID,  const Vec3f& position, const Vec3f& scale, Vec3f& rotation, const Vec4f& color)
	{
		constexpr size_t quadVertexCount = 4;
		const float textureIndex = 0.0f; // White Texture
		Vec2f textureCoords[4] = { Vec2f( 0.0f, 0.0f ), Vec2f( 1.0f, 0.0f ), Vec2f( 1.0f, 1.0f ), Vec2f( 0.0f, 1.0f ) };
		const float tilingFactor = 1.0f;

		if (s_2DData.QuadIndexCount >= Renderer2DData::MaxQuadIndices)
			FlushAndReset();

		for (size_t i = 0; i < quadVertexCount; i++)
		{
            s_2DData.QuadVertexBufferPtr->EntityID = entityID;
            s_2DData.QuadVertexBufferPtr->Translation = position;
            s_2DData.QuadVertexBufferPtr->Scale = scale;
            s_2DData.QuadVertexBufferPtr->Rotation = rotation;
            s_2DData.QuadVertexBufferPtr->Color = color;
			s_2DData.QuadVertexBufferPtr->TexCoord = textureCoords[i];
			s_2DData.QuadVertexBufferPtr->TexIndex = textureIndex;
			s_2DData.QuadVertexBufferPtr->TilingFactor = tilingFactor;
            // s_2DData.QuadVertexBufferPtr->ModelMat = modelMat;
            s_2DData.QuadVertexBufferPtr->QuadIndexPos = s_2DData.QuadVertexPositions[i];
			s_2DData.QuadVertexBufferPtr++;
		}

		s_2DData.QuadIndexCount += 6;

		s_2DData.Stats.QuadCount++;
	}

	void Renderer2D::DrawQuad(const Mat4f& modelMat, const int entityID, const Vec2f& position, const Vec3f& scale, Vec3f& rotation, const Ref<Texture2D>& texture, float tilingFactor, const Vec4f& tintColor, bool flipX, bool flipY)
	{
		DrawQuad(modelMat, entityID, { position.X, position.Y, 0.0f }, scale, rotation, texture, tilingFactor, tintColor, flipX, flipY);
	}

	void Renderer2D::DrawQuad(const Mat4f& modelMat, const int entityID,  const Vec3f& position, const Vec3f& scale, Vec3f& rotation, const Ref<Texture2D>& texture, float tilingFactor, const Vec4f& tintColor, bool flipX, bool flipY)
	{
		constexpr size_t quadVertexCount = 4;

		// Corners run bottom-left, bottom-right, top-right, top-left
		Mat42f texCoords = texture->GetTexCoords();
		if (flipX) {
			std::swap(texCoords[0], texCoords[1]);
			std::swap(texCoords[2], texCoords[3]);
		}
		if (flipY) {
			std::swap(texCoords[0], texCoords[3]);
			std::swap(texCoords[1], texCoords[2]);
		}

		if (s_2DData.QuadIndexCount >= Renderer2DData::MaxQuadIndices)
			FlushAndReset();

		float textureIndex = 0.0f;
		for (uint32_t i = 1; i < s_2DData.TextureSlotIndex; i++)
		{
			if (s_2DData.TextureSlots[i]->GetRendererID() == texture->GetRendererID())
			{
				textureIndex = (float)i;
				break;
			}
		}

		if (textureIndex == 0.0f)
		{
			if (s_2DData.TextureSlotIndex >= Renderer2DData::MaxTextureSlots)
				FlushQuads();

			textureIndex = (float)s_2DData.TextureSlotIndex;
			s_2DData.TextureSlots[s_2DData.TextureSlotIndex] = texture;
			s_2DData.TextureSlotIndex++;
		}

		for (size_t i = 0; i < quadVertexCount; i++)
		{
            s_2DData.QuadVertexBufferPtr->EntityID = entityID;
            s_2DData.QuadVertexBufferPtr->Translation = position;
            s_2DData.QuadVertexBufferPtr->Rotation = rotation;
            s_2DData.QuadVertexBufferPtr->Scale = scale;
			s_2DData.QuadVertexBufferPtr->Color = tintColor;
			s_2DData.QuadVertexBufferPtr->TexCoord = texCoords[i];
			s_2DData.QuadVertexBufferPtr->TexIndex = textureIndex;
			s_2DData.QuadVertexBufferPtr->TilingFactor = tilingFactor;
            s_2DData.QuadVertexBufferPtr->QuadIndexPos = s_2DData.QuadVertexPositions[i];

            // s_2DData.QuadVertexBufferPtr->ModelMat = modelMat;
			s_2DData.QuadVertexBufferPtr++;
		}

		s_2DData.QuadIndexCount += 6;

		s_2DData.Stats.QuadCount++;
	}

	void Renderer2D::DrawLine(const Vec3f& p0, const Vec3f& p1, const Vec4f& color)
	{
		if (s_2DData.LineIndexCount >= Renderer2DData::MaxLineIndices)
			FlushAndResetLines();

		s_2DData.LineVertexBufferPtr->Position = p0;
		s_2DData.LineVertexBufferPtr->Color = color;
		s_2DData.LineVertexBufferPtr++;

		s_2DData.LineVertexBufferPtr->Position = p1;
		s_2DData.LineVertexBufferPtr->Color = color;
		s_2DData.LineVertexBufferPtr++;

		s_2DData.LineIndexCount += 2;

		s_2DData.Stats.LineCount++;
	}

	void Renderer2D::ResetStats()
	{
		s_2DData.Stats = Renderer2DStatistics();
	}

	Renderer2DStatistics Renderer2D::GetStats()
	{
		return s_2DData.Stats;
	}
}
