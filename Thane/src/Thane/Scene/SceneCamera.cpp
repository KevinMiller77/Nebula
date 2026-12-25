
#include "SceneCamera.h"

#include <cmath>

namespace Thane {

	SceneCamera::SceneCamera()
	{
		RecalculateProjection();
	}

	void SceneCamera::SetOrthographic(float size, float nearClip, float farClip)
	{
		CamProjectionType = ProjectionType::Orthographic;
		OrthographicSize = size;
		OrthographicNear = nearClip;
		OrthographicFar = farClip;
		RecalculateProjection();
	}

	void SceneCamera::SetPerspective(float verticalFOV, float nearClip, float farClip)
	{
		CamProjectionType = ProjectionType::Perspective;
		PerspectiveFOV = verticalFOV;
		PerspectiveNear = nearClip;
		PerspectiveFar = farClip;
		RecalculateProjection();
	}

	void SceneCamera::SetViewportSize(unsigned int width, unsigned int height)
	{
		if (width == 0 || height == 0)
			return;

		m_ViewportSize = { (float)width, (float)height };
		AspectRatio = m_ViewportSize.X / m_ViewportSize.Y;
		RecalculateProjection();
	}

	// In world units. The view of a perspective camera has no fixed size, so it gives zero.
	Vec2f SceneCamera::GetViewSize() const
	{
		if (CamProjectionType == ProjectionType::Perspective)
			return {};

		return { OrthographicSize * (HasFixedAspectRatio ? FixedAspectRatio : AspectRatio), OrthographicSize };
	}

	// Puts the corner of the view on a whole pixel, so pictures don't shimmer while the camera moves.
	Vec2f SceneCamera::RoundToPixels(const Vec2f& position) const
	{
		Vec2f view = GetViewSize();
		if (view == Vec2f() || m_ViewportSize == Vec2f())
			return position;

		Vec2f corner = position - view * 0.5f;
		Vec2f pixel(view.X / m_ViewportSize.X, view.Y / m_ViewportSize.Y);

		return Vec2f(std::round(corner.X / pixel.X) * pixel.X, std::round(corner.Y / pixel.Y) * pixel.Y) + view * 0.5f;
	}

	void SceneCamera::RecalculateProjection()
	{
		if (CamProjectionType == ProjectionType::Perspective)
		{
			m_Projection = Mat4f::perspective(PerspectiveFOV, HasFixedAspectRatio ? FixedAspectRatio : AspectRatio, PerspectiveNear, PerspectiveFar);
		}
		else
		{
			Vec2f half = GetViewSize() * 0.5f;

			m_Projection = Mat4f::orthographic(-half.X, half.X, half.Y, -half.Y, OrthographicNear, OrthographicFar);
		}
		
	}

}
