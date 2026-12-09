#include <float.h> // FLT_MIN

#include "n64.h"
#include "math.h"
#include "rdp.h"

static inline uint32_t f_to_s11_2(float x)
{
	int32_t v = (int32_t)floorf(x * 4.f);

	if (v < -2048.f * 4.f) { // 11 bits for integer part, shifted by 2
		v = 0x2000;
	} else if (v >= 2048.f * 4.f) {
		v = 0x1fff;
	}

	return v & 0x3fff;
}

static inline uint32_t f_to_s15_16(float x)
{
	if (x < -32768.f) {
		return 0x80000000;
	} else if (x >= 32768.f) {
		return 0x7FFFFFFF;
	}

	return (uint32_t)(int32_t)floorf(x * 65536.0f);
}

void RDP_FillTriangle(uint32_t* cmd_list_dest, struct Vec2f v1, struct Vec2f v2, struct Vec2f v3)
{
	// 1. sort vertices by Y
	if (v2.y < v1.y) {
		struct Vec2f tmp = v1;
		v1 = v2;
		v2 = tmp;
	}

	if (v3.y < v1.y) {
		struct Vec2f tmp = v1;
		v1 = v3;
		v3 = tmp;
	}

	if (v3.y < v2.y) {
		struct Vec2f tmp = v2;
		v2 = v3;
		v3 = tmp;
	}

	// 2. snap Y coordinates to 1/4 subpixel
	v1.y = floorf(v1.y * 4.f) * 0.25f;
	v2.y = floorf(v2.y * 4.f) * 0.25f;
	v3.y = floorf(v3.y * 4.f) * 0.25f;

	// 3. dtermine lmajor (H edge left, M edge right)
	float hx = (v3.x - v1.x);
	float hy = (v3.y - v1.y);
	float mx = (v2.x - v1.x);
	float my = (v2.y - v1.y);
	float lx = (v3.x - v2.x);
	float ly = (v3.y - v2.y);

	float cross = mx * hy - hx * my;
	if (absf(cross) <= FLT_MIN) {
		return; // degenerate
	}
	uint32_t lmajor = cross > 0;

	// 4. slopes
	float dxHdy = (absf(hy) > FLT_MIN) ? hx / hy : 0.f;
	float dxMdy = (absf(my) > FLT_MIN) ? mx / my : 0.f;
	float dxLdy = (absf(ly) > FLT_MIN) ? lx / ly : 0.f;

	// xm and xh are the points at which M edge and H edge intercept the previous scanline
	// going up 1 Y advance X by the inv slope (dx/dy)
	float dy = floorf(v1.y) - v1.y; // fraction of 1 Y (eg if v.y is 3.25, previous scanline is at 3, thus we need to advance by 0.25 * inv slope to find the x intercept)
	float xh = v1.x + dy * dxHdy;
	float xm = v1.x + dy * dxMdy;
	float xl = v2.x; // since we snapped Y to 1/4 subpixel, xl == v2.x

	volatile uint32_t *p = (volatile uint32_t *)KSEG1ADDR(cmd_list_dest);

	p[0] = (0x8 << 24) | (lmajor << 23) | f_to_s11_2(v3.y);
	p[1] = (f_to_s11_2(v2.y) << 16) | f_to_s11_2(v1.y);
	p[2] = f_to_s15_16(xl);
	p[3] = f_to_s15_16(dxLdy);
	p[4] = f_to_s15_16(xh);
	p[5] = f_to_s15_16(dxHdy);
	p[6] = f_to_s15_16(xm);
	p[7] = f_to_s15_16(dxMdy);
}

void RDP_SyncFull(uint32_t* cmd_list_dest)
{
	volatile uint32_t *p = (volatile uint32_t *)KSEG1ADDR(cmd_list_dest);

	p[0] = (0x29 << 24);
	p[1] = 0;
}

void RDP_SetScissor(uint32_t* cmd_list_dest, uint32_t x, uint32_t y, uint32_t width, uint32_t height, uint32_t flags)
{
	// top left corner, u10.2
	uint32_t xh = (x << 2) & 0xfff;
	uint32_t yh = (y << 2) & 0xfff;
	// bottom right corner, u10.2
	uint32_t xl = ((x + width) << 2) & 0xfff;
	uint32_t yl = ((y + height) << 2) & 0xfff;

	volatile uint32_t *p = (volatile uint32_t *)KSEG1ADDR(cmd_list_dest);

	p[0] = (0x2d << 24) | (xh << 12) | yh;
	p[1] = flags | (xl << 12) | yl;
}

void RDP_SetOtherModes(uint32_t* cmd_list_dest, uint64_t flags)
{
	volatile uint64_t *p = (volatile uint64_t *)KSEG1ADDR(cmd_list_dest);

	p[0] = ((uint64_t)0x2f << 56) | flags;
}

void RDP_FillRectangle(uint32_t* cmd_list_dest, uint32_t x, uint32_t y, uint32_t width, uint32_t height)
{
	// top left corner, u10.2
	uint32_t xh = (x << 2) & 0xfff;
	uint32_t yh = (y << 2) & 0xfff;
	// bottom right corner, u10.2
	uint32_t xl = ((x + width) << 2) & 0xfff;
	uint32_t yl = ((y + height) << 2) & 0xfff;

	volatile uint32_t *p = (volatile uint32_t *)KSEG1ADDR(cmd_list_dest);

	p[0] = (0x36 << 24) | (xl << 12) | yl;
	p[1] = (xh << 12) | yh;
}

void RDP_SetFillColor(uint32_t* cmd_list_dest, uint8_t r, uint8_t g, uint8_t b)
{
	uint16_t c = ((b >> 3) << 1) | ((g >> 3) << 6) | ((r >> 3) << 11);

	volatile uint32_t *p = (volatile uint32_t *)KSEG1ADDR(cmd_list_dest);

	p[0] = 0x37 << 24;
	p[1] = (c << 16) | c;
}

void RDP_SetColorImage(uint32_t* cmd_list_dest, uint8_t format, uint8_t size, uint16_t width, uint32_t base_addr)
{
	volatile uint32_t *p = (volatile uint32_t *)KSEG1ADDR(cmd_list_dest);

	p[0] = (0x3f << 24) | ((format) << 21) | ((size) << 19) | (width - 1);
	p[1] = base_addr;
}
