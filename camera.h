#pragma once

#include "linalg.h"

struct Camera {
	float yaw, pitch;
	// speed, sensitivity, worldUp
	Vec4f position; // Vec3f
};

void Camera_Init(struct Camera* cam);
void Camera_Translate(struct Camera* cam);
void Camera_LookAt(struct Camera* cam, Mat4x4f out);
