
#include "SceneCamera.h"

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

		AspectRatio = (float)width / (float)height;
		RecalculateProjection();
	}

	// In world units. The view of a perspective camera has no fixed size, so it gives zero.
	Vec2f SceneCamera::GetViewSize() const
	{
		if (CamProjectionType == ProjectionType::Perspective)
			return {};

		return { OrthographicSize * (HasFixedAspectRatio ? FixedAspectRatio : AspectRatio), OrthographicSize };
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
