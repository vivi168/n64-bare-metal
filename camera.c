#include "camera.h"
#include "math.h"

void Camera_Init(struct Camera* cam)
{
	cam->yaw = LINALG_PI;
	cam->pitch = 0.f;
	Vec4f_Set3(0.f, 0.f, 5.f, cam->position);
}

void Camera_LookAt(struct Camera* cam, Mat4x4f out)
{
	static const Vec4f WORLD_UP = { 0.f, 1.f, 0.f, 0.f };

	Vec4f front;
	// Scalar_SinCos
	float r = cosf(cam->pitch);
	Vec4f_Set3(sinf(cam->yaw) * r, sinf(cam->pitch), cosf(cam->yaw) * r, front);

	Vec4f_Normalize3(front, front);
	Mat4x4f_LookToRH(cam->position, front, WORLD_UP, out);
}