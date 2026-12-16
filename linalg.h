#pragma once

#include <stdint.h>

#define LINALG_PI      3.141592654f
#define LINALG_2PI     6.283185307f
#define LINALG_1DIVPI  0.318309886f
#define LINALG_1DIV2PI 0.159154943f
#define LINALG_PIDIV2  1.570796327f
#define LINALG_PIDIV4  0.785398163f

typedef float Vec3f[3];
typedef float Vec4f[4];
// for use on the cpu
// row major
typedef float Mat4x4f[4][4];

// for use on the rsp
// column major
struct Mat4x4s {
	int16_t i[4][4];
	uint16_t f[4][4];
};

// Vector
void Vec4f_Copy(const Vec4f a, Vec4f out);
void Vec4f_Set(float x, float y, float z, float w, Vec4f out);
void Vec4f_Set3(float x, float y, float z, Vec4f out);

void Vec4f_Cross3(const Vec4f v1, const Vec4f v2, Vec4f out);
float Vec4f_Dot3(const Vec4f v1, const Vec4f v2);
float Vec4f_Length3(const Vec4f v);
void Vec4f_Normalize3(const Vec4f v, Vec4f out);

void Vec4f_MergeXY(const Vec4f v1, const Vec4f v2, Vec4f out);
void Vec4f_MergeZW(const Vec4f v1, const Vec4f v2, Vec4f out);

void Vec4f_Add(const Vec4f v1, const Vec4f v2, Vec4f out);
void Vec4f_Subtract(const Vec4f v1, const Vec4f v2, Vec4f out);
void Vec4f_Multiply(const Vec4f v1, const Vec4f v2, Vec4f out);
void Vec4f_Lerp(const Vec4f a, const Vec4f b, float t, Vec4f out);
void Vec4f_Negate(const Vec4f v, Vec4f out);
void Vec4f_Transform(const Vec4f v, const Mat4x4f m, Vec4f out);

// Quaternion
void Quat_RotationRollPitchYaw(float pitch, float yaw, float roll, Vec4f out);

// Matrix
// RSP: convert float to s15_16 and transpose
void Mat4x4f2s(Mat4x4f m, struct Mat4x4s* out);

void Mat4x4f_AffineTransformation(const float scale, const Vec4f rotationOrigin, const Vec4f rotationQuat, const Vec4f translation, Mat4x4f out);
void Mat4x4f_Multiply(const Mat4x4f m1, const Mat4x4f m2, Mat4x4f out);

void Mat4x4f_Identity(Mat4x4f out);
void Mat4x4f_RotationX(float angle, Mat4x4f out);
void Mat4x4f_RotationY(float angle, Mat4x4f out);
void Mat4x4f_RotationZ(float angle, Mat4x4f out);
void Mat4x4f_RotationQuaternion(const Vec4f quat, Mat4x4f out);
void Mat4x4f_Scaling(float scale, Mat4x4f out);
void Mat4x4f_Translation(float x, float y, float z, Mat4x4f out);
void Mat4x4f_Transpose(const Mat4x4f m, Mat4x4f out);

void Mat4x4f_LookToRH(const Vec4f eyePosition, const Vec4f eyeDirection, const Vec4f upDirection, Mat4x4f out);
void Mat4x4f_PerspectiveFovRH(float fovAngleY, float aspectRatio, float nearZ, float farZ, Mat4x4f out);

// Scalar
void Scalar_SinCos(float x, float* sinOut, float* cosOut);
