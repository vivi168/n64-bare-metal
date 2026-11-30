#include "linalg.h"

void mat4x4f_to_s(Mat4x4f m, struct Mat4x4s* out)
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
