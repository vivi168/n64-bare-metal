#pragma once

#include <stdint.h>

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

// convert float to s15_16 and transpose
void mat4x4f_to_s(Mat4x4f m, struct Mat4x4s* out);
