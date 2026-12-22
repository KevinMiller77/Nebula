#pragma once

#include "Framebuffer.h"

namespace Nebula {

	struct RenderPassSpecification
	{
		// Null draws to the window
		Ref<Framebuffer> TargetFramebuffer;
		Vec4f ClearColor = { 0.1f, 0.1f, 0.1f, 1.0f };
	};

	class RenderPass
	{
	public:
		virtual ~RenderPass() = default;

		virtual RenderPassSpecification& GetSpecification() = 0;
		virtual const RenderPassSpecification& GetSpecification() const = 0;

		static Ref<RenderPass> Create(const RenderPassSpecification& spec);
	};

}