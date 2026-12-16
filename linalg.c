// Mostly a copy of (a few) DirectXMath routines
#include "linalg.h"
#include "math.h"

void Vec4f_Copy(const Vec4f a, Vec4f out)
{
	out[0] = a[0];
	out[1] = a[1];
	out[2] = a[2];
	out[3] = a[3];
}

void Vec4f_Set(float x, float y, float z, float w, Vec4f out)
{
	out[0] = x;
	out[1] = y;
	out[2] = z;
	out[3] = w;
}

void Vec4f_Set3(float x, float y, float z, Vec4f out)
{
	out[0] = x;
	out[1] = y;
	out[2] = z;
	out[3] = 0.0f;
}

void Vec4f_Cross3(const Vec4f v1, const Vec4f v2, Vec4f out)
{
	out[0] = (v1[1] * v2[2]) - (v1[2] * v2[1]);
	out[1] = (v1[2] * v2[0]) - (v1[0] * v2[2]);
	out[2] = (v1[0] * v2[1]) - (v1[1] * v2[0]);
	out[3] = 0.0f;
}

float Vec4f_Dot3(const Vec4f v1, const Vec4f v2)
{
	return v1[0] * v2[0] + v1[1] * v2[1] + v1[2] * v2[2];
}

float Vec4f_Length3(const Vec4f v)
{
	float result = Vec4f_Dot3(v, v);

	return sqrtf(result);
}

// Ok in place
void Vec4f_Normalize3(const Vec4f v, Vec4f out)
{
	float length = Vec4f_Length3(v);

	// Prevent divide by zero
	if (length > 0) {
		length = 1.0f / length;
	}

	out[0] = v[0] * length;
	out[1] = v[1] * length;
	out[2] = v[2] * length;
	out[3] = 0.0f;
}

void Vec4f_MergeXY(const Vec4f v1, const Vec4f v2, Vec4f out)
{
	out[0] = v1[0];
	out[1] = v2[0];
	out[2] = v1[1];
	out[3] = v2[1];
}

void Vec4f_MergeZW(const Vec4f v1, const Vec4f v2, Vec4f out)
{
	out[0] = v1[2];
	out[1] = v2[2];
	out[2] = v1[3];
	out[3] = v2[3];
}

void Vec4f_Add(const Vec4f v1, const Vec4f v2, Vec4f out)
{
	out[0] = v1[0] + v2[0];
	out[1] = v1[1] + v2[1];
	out[2] = v1[2] + v2[2];
	out[3] = v1[3] + v2[3];
}

void Vec4f_Subtract(const Vec4f v1, const Vec4f v2, Vec4f out)
{
	out[0] = v1[0] - v2[0];
	out[1] = v1[1] - v2[1];
	out[2] = v1[2] - v2[2];
	out[3] = v1[3] - v2[3];
}

void Vec4f_Multiply(const Vec4f v1, const Vec4f v2, Vec4f out)
{
	out[0] = v1[0] * v2[0];
	out[1] = v1[1] * v2[1];
	out[2] = v1[2] * v2[2];
	out[3] = v1[3] * v2[3];
}

// Ok in place
void Vec4f_Lerp(const Vec4f a, const Vec4f b, float t, Vec4f out)
{
	out[0] = a[0] + t * (b[0] - a[0]);
	out[1] = a[1] + t * (b[1] - a[1]);
	out[2] = a[2] + t * (b[2] - a[2]);
	out[3] = a[3] + t * (b[3] - a[3]);
}

// Ok in place
void Vec4f_Negate(const Vec4f v, Vec4f out)
{
	out[0] = -v[0];
	out[1] = -v[1];
	out[2] = -v[2];
	out[3] = -v[3];
}

// Ok in place
void Vec4f_Transform(const Vec4f v, const Mat4x4f m, Vec4f out)
{
	float x = v[0];
	float y = v[1];
	float z = v[2];
	float w = v[3];
	out[0] = (m[0][0] * x) + (m[1][0] * y) + (m[2][0] * z) + (m[3][0] * w);
	out[1] = (m[0][1] * x) + (m[1][1] * y) + (m[2][1] * z) + (m[3][1] * w);
	out[2] = (m[0][2] * x) + (m[1][2] * y) + (m[2][2] * z) + (m[3][2] * w);
	out[3] = (m[0][3] * x) + (m[1][3] * y) + (m[2][3] * z) + (m[3][3] * w);
}

void Quat_RotationRollPitchYaw(float pitch, float yaw, float roll, Vec4f out)
{
	const float halfpitch = pitch * 0.5f;
	float cp = cosf(halfpitch);
	float sp = sinf(halfpitch);

	const float halfyaw = yaw * 0.5f;
	float cy = cosf(halfyaw);
	float sy = sinf(halfyaw);

	const float halfroll = roll * 0.5f;
	float cr = cosf(halfroll);
	float sr = sinf(halfroll);

	out[0] = cr * sp * cy + sr * cp * sy;
	out[1] = cr * cp * sy - sr * sp * cy;
	out[2] = sr * cp * cy - cr * sp * sy;
	out[3] = cr * cp * cy + sr * sp * sy;
}

void Mat4x4f2s(Mat4x4f m, struct Mat4x4s* out)
{
	int32_t* oi = (int32_t *)out->i;
	int32_t* of = (int32_t *)out->f;

	for (int i = 0; i < 4; i++) {
		int32_t a = (int32_t)(m[0][i] * 65536.0f);
		int32_t b = (int32_t)(m[1][i] * 65536.0f);
		int32_t c = (int32_t)(m[2][i] * 65536.0f);
		int32_t d = (int32_t)(m[3][i] * 65536.0f);

		*(oi++) = (a & 0xffff0000) | ((b >> 16) & 0xffff);
		*(oi++) = (c & 0xffff0000) | ((d >> 16) & 0xffff);
		*(of++) = ((a << 16) & 0xffff0000) | (b & 0xffff);
		*(of++) = ((c << 16) & 0xffff0000) | (d & 0xffff);
	}
}

void Mat4x4f_AffineTransformation(const float scale, const Vec4f rotationOrigin, const Vec4f rotationQuat, const Vec4f translation, Mat4x4f out)
{
	// m = scalingMat * Inverse(rotationOriginMat) * rotationMat * rotationOriginMat * translationMat;

	Mat4x4f scalingMat;
	Mat4x4f_Scaling(scale, scalingMat);

	Mat4x4f rotationMat;
	Mat4x4f_RotationQuaternion(rotationQuat, rotationMat);

	Vec4f rotationOriginVec = { rotationOrigin[0], rotationOrigin[1], rotationOrigin[2], 0.0f };
	Vec4f translationVec = { translation[0], translation[1], translation[2], 0.0f };

	Vec4f_Subtract(scalingMat[3], rotationOriginVec, scalingMat[3]);
	Mat4x4f_Multiply(scalingMat, rotationMat, out);
	Vec4f_Add(out[3], rotationOriginVec, out[3]);
	Vec4f_Add(out[3], translationVec, out[3]);
}

void Mat4x4f_Multiply(const Mat4x4f m1, const Mat4x4f m2, Mat4x4f out)
{
	// row 1
	float x = m1[0][0];
	float y = m1[0][1];
	float z = m1[0][2];
	float w = m1[0][3];
	out[0][0] = (m2[0][0] * x) + (m2[1][0] * y) + (m2[2][0] * z) + (m2[3][0] * w);
	out[0][1] = (m2[0][1] * x) + (m2[1][1] * y) + (m2[2][1] * z) + (m2[3][1] * w);
	out[0][2] = (m2[0][2] * x) + (m2[1][2] * y) + (m2[2][2] * z) + (m2[3][2] * w);
	out[0][3] = (m2[0][3] * x) + (m2[1][3] * y) + (m2[2][3] * z) + (m2[3][3] * w);
	// row 2
	x = m1[1][0];
	y = m1[1][1];
	z = m1[1][2];
	w = m1[1][3];
	out[1][0] = (m2[0][0] * x) + (m2[1][0] * y) + (m2[2][0] * z) + (m2[3][0] * w);
	out[1][1] = (m2[0][1] * x) + (m2[1][1] * y) + (m2[2][1] * z) + (m2[3][1] * w);
	out[1][2] = (m2[0][2] * x) + (m2[1][2] * y) + (m2[2][2] * z) + (m2[3][2] * w);
	out[1][3] = (m2[0][3] * x) + (m2[1][3] * y) + (m2[2][3] * z) + (m2[3][3] * w);
	// row 3
	x = m1[2][0];
	y = m1[2][1];
	z = m1[2][2];
	w = m1[2][3];
	out[2][0] = (m2[0][0] * x) + (m2[1][0] * y) + (m2[2][0] * z) + (m2[3][0] * w);
	out[2][1] = (m2[0][1] * x) + (m2[1][1] * y) + (m2[2][1] * z) + (m2[3][1] * w);
	out[2][2] = (m2[0][2] * x) + (m2[1][2] * y) + (m2[2][2] * z) + (m2[3][2] * w);
	out[2][3] = (m2[0][3] * x) + (m2[1][3] * y) + (m2[2][3] * z) + (m2[3][3] * w);
	// row 4
	x = m1[3][0];
	y = m1[3][1];
	z = m1[3][2];
	w = m1[3][3];
	out[3][0] = (m2[0][0] * x) + (m2[1][0] * y) + (m2[2][0] * z) + (m2[3][0] * w);
	out[3][1] = (m2[0][1] * x) + (m2[1][1] * y) + (m2[2][1] * z) + (m2[3][1] * w);
	out[3][2] = (m2[0][2] * x) + (m2[1][2] * y) + (m2[2][2] * z) + (m2[3][2] * w);
	out[3][3] = (m2[0][3] * x) + (m2[1][3] * y) + (m2[2][3] * z) + (m2[3][3] * w);
}

void Mat4x4f_Identity(Mat4x4f out)
{
	out[0][0] = 1.0f;
	out[0][1] = 0.0f;
	out[0][2] = 0.0f;
	out[0][3] = 0.0f;

	out[1][0] = 0.0f;
	out[1][1] = 1.0f;
	out[1][2] = 0.0f;
	out[1][3] = 0.0f;

	out[2][0] = 0.0f;
	out[2][1] = 0.0f;
	out[2][2] = 1.0f;
	out[2][3] = 0.0f;

	out[3][0] = 0.0f;
	out[3][1] = 0.0f;
	out[3][2] = 0.0f;
	out[3][3] = 1.0f;
}

void Mat4x4f_RotationX(float angle, Mat4x4f out)
{
	float sinAngle;
	float cosAngle;
	Scalar_SinCos(angle, &sinAngle, &cosAngle);

	out[0][0] = 1.0f;
	out[0][1] = 0.0f;
	out[0][2] = 0.0f;
	out[0][3] = 0.0f;

	out[1][0] = 0.0f;
	out[1][1] = cosAngle;
	out[1][2] = sinAngle;
	out[1][3] = 0.0f;

	out[2][0] = 0.0f;
	out[2][1] = -sinAngle;
	out[2][2] = cosAngle;
	out[2][3] = 0.0f;

	out[3][0] = 0.0f;
	out[3][1] = 0.0f;
	out[3][2] = 0.0f;
	out[3][3] = 1.0f;
}

void Mat4x4f_RotationY(float angle, Mat4x4f out)
{
	float sinAngle;
	float cosAngle;
	Scalar_SinCos(angle, &sinAngle, &cosAngle);

	out[0][0] = cosAngle;
	out[0][1] = 0.0f;
	out[0][2] = -sinAngle;
	out[0][3] = 0.0f;

	out[1][0] = 0.0f;
	out[1][1] = 1.0f;
	out[1][2] = 0.0f;
	out[1][3] = 0.0f;

	out[2][0] = sinAngle;
	out[2][1] = 0.0f;
	out[2][2] = cosAngle;
	out[2][3] = 0.0f;

	out[3][0] = 0.0f;
	out[3][1] = 0.0f;
	out[3][2] = 0.0f;
	out[3][3] = 1.0f;
}

void Mat4x4f_RotationZ(float angle, Mat4x4f out)
{
	float sinAngle;
	float cosAngle;
	Scalar_SinCos(angle, &sinAngle, &cosAngle);

	out[0][0] = cosAngle;
	out[0][1] = sinAngle;
	out[0][2] = 0.0f;
	out[0][3] = 0.0f;

	out[1][0] = -sinAngle;
	out[1][1] = cosAngle;
	out[1][2] = 0.0f;
	out[1][3] = 0.0f;

	out[2][0] = 0.0f;
	out[2][1] = 0.0f;
	out[2][2] = 1.0f;
	out[2][3] = 0.0f;

	out[3][0] = 0.0f;
	out[3][1] = 0.0f;
	out[3][2] = 0.0f;
	out[3][3] = 1.0f;
}

void Mat4x4f_RotationQuaternion(const Vec4f quat, Mat4x4f out)
{
	float qx = quat[0];
	float qxx = qx * qx;

	float qy = quat[1];
	float qyy = qy * qy;

	float qz = quat[2];
	float qzz = qz * qz;

	float qw = quat[3];

	out[0][0] = 1.f - 2.f * qyy - 2.f * qzz;
	out[0][1] = 2.f * qx * qy + 2.f * qz * qw;
	out[0][2] = 2.f * qx * qz - 2.f * qy * qw;
	out[0][3] = 0.f;

	out[1][0] = 2.f * qx * qy - 2.f * qz * qw;
	out[1][1] = 1.f - 2.f * qxx - 2.f * qzz;
	out[1][2] = 2.f * qy * qz + 2.f * qx * qw;
	out[1][3] = 0.f;

	out[2][0] = 2.f * qx * qz + 2.f * qy * qw;
	out[2][1] = 2.f * qy * qz - 2.f * qx * qw;
	out[2][2] = 1.f - 2.f * qxx - 2.f * qyy;
	out[2][3] = 0.f;

	out[3][0] = 0.f;
	out[3][1] = 0.f;
	out[3][2] = 0.f;
	out[3][3] = 1.0f;
}

void Mat4x4f_Scaling(float scale, Mat4x4f out)
{
	out[0][0] = scale;
	out[0][1] = 0.0f;
	out[0][2] = 0.0f;
	out[0][3] = 0.0f;

	out[1][0] = 0.0f;
	out[1][1] = scale;
	out[1][2] = 0.0f;
	out[1][3] = 0.0f;

	out[2][0] = 0.0f;
	out[2][1] = 0.0f;
	out[2][2] = scale;
	out[2][3] = 0.0f;

	out[3][0] = 0.0f;
	out[3][1] = 0.0f;
	out[3][2] = 0.0f;
	out[3][3] = 1.0f;
}

void Mat4x4f_Translation(float x, float y, float z, Mat4x4f out)
{
	out[0][0] = 1.0f;
	out[0][1] = 0.0f;
	out[0][2] = 0.0f;
	out[0][3] = 0.0f;

	out[1][0] = 0.0f;
	out[1][1] = 1.0f;
	out[1][2] = 0.0f;
	out[1][3] = 0.0f;

	out[2][0] = 0.0f;
	out[2][1] = 0.0f;
	out[2][2] = 1.0f;
	out[2][3] = 0.0f;

	out[3][0] = x;
	out[3][1] = y;
	out[3][2] = z;
	out[3][3] = 1.0f;
}

void Mat4x4f_Transpose(const Mat4x4f m, Mat4x4f out)
{
	// Original matrix:
	//
	//     m00m01m02m03
	//     m10m11m12m13
	//     m20m21m22m23
	//     m30m31m32m33

	Mat4x4f p;
	Vec4f_MergeXY(m[0], m[2], p[0]);  // m00m20m01m21
	Vec4f_MergeXY(m[1], m[3], p[1]);  // m10m30m11m31
	Vec4f_MergeZW(m[0], m[2], p[2]);  // m02m22m03m23
	Vec4f_MergeZW(m[1], m[3], p[3]);  // m12m32m13m33

	Vec4f_MergeXY(p[0], p[1], out[0]); // m00m10m20m30
	Vec4f_MergeZW(p[0], p[1], out[1]); // m01m11m21m31
	Vec4f_MergeXY(p[2], p[3], out[2]); // m02m12m22m32
	Vec4f_MergeZW(p[2], p[3], out[3]); // m03m13m23m33
}

void Mat4x4f_LookToRH(const Vec4f eyePosition, const Vec4f eyeDirection, const Vec4f upDirection, Mat4x4f out)
{
	Vec4f negEyeDirection;
	Vec4f_Negate(eyeDirection, negEyeDirection);

	Vec4f r2;
	Vec4f_Normalize3(negEyeDirection, r2);

	Vec4f r0;
	Vec4f_Cross3(upDirection, r2, r0);
	Vec4f_Normalize3(r0, r0);

	Vec4f r1;
	Vec4f_Cross3(r2, r0, r1);

	Vec4f negEyePosition;
	Vec4f_Negate(eyePosition, negEyePosition);

	float d0 = Vec4f_Dot3(r0, negEyePosition);
	float d1 = Vec4f_Dot3(r1, negEyePosition);
	float d2 = Vec4f_Dot3(r2, negEyePosition);

	out[0][0] = r0[0];
	out[0][1] = r1[0];
	out[0][2] = r2[0];
	out[0][3] = 0.0f;

	out[1][0] = r0[1];
	out[1][1] = r1[1];
	out[1][2] = r2[1];
	out[1][3] = 0.0f;

	out[2][0] = r0[2];
	out[2][1] = r1[2];
	out[2][2] = r2[2];
	out[2][3] = 0.0f;

	out[3][0] = d0;
	out[3][1] = d1;
	out[3][2] = d2;
	out[3][3] = 1.0f;
}

void Mat4x4f_PerspectiveFovRH(float fovAngleY, float aspectRatio, float nearZ, float farZ, Mat4x4f out)
{
	float sinFov;
	float cosFov;
	Scalar_SinCos(0.5f * fovAngleY, &sinFov, &cosFov);

	float height = cosFov / sinFov;
	float width  = height / aspectRatio;
	float range = farZ / (nearZ - farZ);

	out[0][0] = width;
	out[0][1] = 0.0f;
	out[0][2] = 0.0f;
	out[0][3] = 0.0f;

	out[1][0] = 0.0f;
	out[1][1] = height;
	out[1][2] = 0.0f;
	out[1][3] = 0.0f;

	out[2][0] = 0.0f;
	out[2][1] = 0.0f;
	out[2][2] = range;
	out[2][3] = -1.0f;

	out[3][0] = 0.0f;
	out[3][1] = 0.0f;
	out[3][2] = range * nearZ;
	out[3][3] = 0.0f;
}

void Scalar_SinCos(float x, float* sinOut, float* cosOut)
{
	// Map x to y in [-pi,pi], x = 2*pi*quotient + remainder.
	float quotient = LINALG_1DIV2PI * x;
	if (x >= 0.0f) {
		quotient = (float)((int32_t)(quotient + 0.5f));
	} else {
		quotient = (float)((int32_t)(quotient - 0.5f));
	}
	float y = x - LINALG_2PI * quotient;

	// Map y to [-pi/2,pi/2] with sin(y) = sin(x).
	float sign;
	if (y > LINALG_PIDIV2) {
		y = LINALG_PI - y;
		sign = -1.0f;
	} else if (y < -LINALG_PIDIV2) {
		y = -LINALG_PI - y;
		sign = -1.0f;
	} else {
		sign = +1.0f;
	}

	float yy = y * y;

	// 11-degree minimax approximation
	*sinOut = (((((-2.3889859e-08f * yy + 2.7525562e-06f) * yy - 0.00019840874f) * yy + 0.0083333310f) * yy - 0.16666667f) * yy + 1.0f) * y;

	// 10-degree minimax approximation
	float p = ((((-2.6051615e-07f * yy + 2.4760495e-05f) * yy - 0.0013888378f) * yy + 0.041666638f) * yy - 0.5f) * yy + 1.0f;
	*cosOut = sign * p;
}
