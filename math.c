#include <stdint.h>

#include "math.h"

// sinf/cosf : Cody-Waite reduction + polynomial eval taken from:
// https://www.jasondavies.com/2026/tenstorrent-sin-cos-tan/

// Cody-Waite split constants for pi/2
#define P0 0x1.92p+0f
#define P1 0x1.fbp-12f
#define P2 0x1.51p-22f
#define P3 0x1.0b4612p-34f

// Polynomial coefficients for sin(r) on [-pi/2, pi/2]
#define C0 -0x1.55554cp-3f
#define C1  0x1.110edap-7f
#define C2 -0x1.9f70fp-13f
#define C3  0x1.5dc908p-19f

#define INV_PI 0x1.45f306p-2f

static inline float FastRoundf(float y)
{
	const float magic = 0x1.8p+23f; // 1.5 * 2^23

	return (y + magic) - magic;
}

static inline float SinPolyEval(float r, uint32_t k)
{
	float s = r * r;
	// Horner form
	float poly = r + (r * s) * (C0 + s * (C1 + s * (C2 + s * C3)));

	return (k & 1u) ? -poly : poly;
}

float sinf(float x)
{
	float k = FastRoundf(x * INV_PI);

	float j = k * 2.0f;
	float r = x;
	r -= j * P0;
	r -= j * P1;
	r -= j * P2;
	r -= j * P3;

	return SinPolyEval(r, (uint32_t)(int32_t)k);
}

float cosf(float x)
{
	float i = FastRoundf(x * INV_PI + 0.5f);

	float j = i * 2.0f - 1.0f;
	float r = x;
	r -= j * P0;
	r -= j * P1;
	r -= j * P2;
	r -= j * P3;

	return SinPolyEval(r, (uint32_t)(int32_t)i);
}
