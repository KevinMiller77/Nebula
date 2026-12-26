#include "Math.h"

namespace Thane{

#define EPISILON_MAX 1.192092896e-07F

    static bool epsilonEqual
	(
		float const& x,
		float const& y,
		float const& epsilon
	)
	{
		return fabsf(x - y) < epsilon;
	}

    static bool epsilonNotEqual(float const& x, float const& y, float const& epsilon)
	{
		return fabsf(x - y) >= epsilon;
	}

	static Vec3f FindPerpendicular(const Vec3f& axis)
	{
		Vec3f plain = fabsf(axis.Z) < 0.9f ? Vec3f(0.0f, 0.0f, 1.0f) : Vec3f(1.0f, 0.0f, 0.0f);
		return Vec3f::Normalize(plain - axis * Vec3f::Dot(plain, axis));
	}

	// A scale of zero leaves an axis without a direction, so it gets one that fits the others. Z points at the viewer
	static void RestoreLostAxes(Vec3f& x, Vec3f& y, Vec3f& z)
	{
		const Vec3f lost;

		if (z == lost) {
			bool hasBoth = x != lost && y != lost;
			z = hasBoth ? x.Cross(y) : FindPerpendicular(x == lost ? y : x);
			if (z.Z < 0.0f)
				z *= -1.0f;
		}

		if (x == lost)
			x = y == lost ? FindPerpendicular(z) : y.Cross(z);

		if (y == lost)
			y = z.Cross(x);
	}

    bool DecomposeTransform(const Mat4f& transform, Vec3f& translation, Vec3f& rotation, Vec3f& scale)
    {
		// From glm::decompose in matrix_decompose.inl

		// glm keeps the translation in the last row, Mat4f in the last column
		Mat4f LocalMatrix = transform.transpose();

		// Normalize the matrix.
		if (epsilonEqual(LocalMatrix[3][3], 0.0f, EPISILON_MAX))
			return false;

		// First, isolate perspective.  This is the messiest.
		if (
			epsilonNotEqual(LocalMatrix[0][3], 0.0f, EPISILON_MAX) ||
			epsilonNotEqual(LocalMatrix[1][3], 0.0f, EPISILON_MAX) ||
			epsilonNotEqual(LocalMatrix[2][3], 0.0f, EPISILON_MAX))
		{
			// Clear the perspective partition
			LocalMatrix[0][3] = LocalMatrix[1][3] = LocalMatrix[2][3] = 0.0f;
			LocalMatrix[3][3] = 1.0f;
		}

		// Next take care of translation (easy).
		translation = { LocalMatrix[3].X, LocalMatrix[3].Y, LocalMatrix[3].Z };
		LocalMatrix[3] = Vec4f(0, 0, 0, LocalMatrix[3].W);

		Vec3f Row[3], Pdum3;

		// Now get scale and shear.
		for (unsigned int i = 0; i < 3; ++i)
			for (unsigned int j = 0; j < 3; ++j)
				Row[i][j] = LocalMatrix[i][j];

		scale = { Row[0].Magnitude(), Row[1].Magnitude(), Row[2].Magnitude() };
		for (Vec3f& axis : Row)
			axis.Normalize();

		RestoreLostAxes(Row[0], Row[1], Row[2]);

		bool isMirrored = Vec3f::Dot(Row[0].Cross(Row[1]), Row[2]) < 0.0f;
		if (isMirrored) {
			scale.X *= -1.0f;
			Row[0] *= -1.0f;
		}

		// Rounding can leave the sine just past 1
		float sinY = NMax(-1.0f, NMin(1.0f, -Row[0][2]));
		rotation.Y = asin(sinY);
		if (fabsf(sinY) < 0.99999f) {
			rotation.X = atan2(Row[1][2], Row[2][2]);
			rotation.Z = atan2(Row[0][1], Row[0][0]);
		}
		else {
			rotation.X = atan2(-Row[2][1], Row[1][1]);
			rotation.Z = 0;
		}


		return true;
	}
}