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

	union RSPCommand cmd[] = {
		RDP_FILL_TRIANGLE(0, lmajor, 0, 0, F_TO_S11_2(v3.y), F_TO_S11_2(v2.y), F_TO_S11_2(v1.y), F_TO_S15_16(xl), F_TO_S15_16(dxLdy), F_TO_S15_16(xh), F_TO_S15_16(dxHdy), F_TO_S15_16(xm), F_TO_S15_16(dxMdy))
	};

	volatile uint32_t *p = (volatile uint32_t *)KSEG1ADDR(cmd_list_dest);

	p[0] = cmd[0].w0;
	p[1] = cmd[0].w1;
	p[2] = cmd[1].w0;
	p[3] = cmd[1].w1;
	p[4] = cmd[2].w0;
	p[5] = cmd[2].w1;
	p[6] = cmd[3].w0;
	p[7] = cmd[3].w1;
}

void RDP_SyncFull(uint32_t* cmd_list_dest)
{
	union RSPCommand cmd = RDP_SYNC_FULL();

	volatile uint32_t *p = (volatile uint32_t *)KSEG1ADDR(cmd_list_dest);

	p[0] = cmd.w0;
	p[1] = cmd.w1;
}

void RDP_SetScissor(uint32_t* cmd_list_dest, float x, float y, float width, float height)
{
	union RSPCommand cmd = RDP_SET_SCISSOR(F_TO_U10_2(x), F_TO_U10_2(y), F_TO_U10_2(x + width), F_TO_U10_2(y + height), 0, 0);

	volatile uint32_t *p = (volatile uint32_t *)KSEG1ADDR(cmd_list_dest);

	p[0] = cmd.w0;
	p[1] = cmd.w1;
}

void RDP_SetOtherModes(uint32_t* cmd_list_dest, uint64_t flags)
{
	union RSPCommand cmd = RDP_SET_OTHER_MODES(flags);

	volatile uint32_t *p = (volatile uint32_t *)KSEG1ADDR(cmd_list_dest);

	p[0] = cmd.w0;
	p[1] = cmd.w1;
}

void RDP_FillRectangle(uint32_t* cmd_list_dest, float x, float y, float width, float height)
{
	union RSPCommand cmd = RDP_FILL_RECTANGLE(F_TO_U10_2(x), F_TO_U10_2(y), F_TO_U10_2(x + width), F_TO_U10_2(y + height));

	volatile uint32_t *p = (volatile uint32_t *)KSEG1ADDR(cmd_list_dest);

	p[0] = cmd.w0;
	p[1] = cmd.w1;
}

void RDP_SetFillColor(uint32_t* cmd_list_dest, uint8_t r, uint8_t g, uint8_t b)
{
	union RSPCommand cmd = RDP_SET_FILL_COLOR(RDP_C16(RDP_RGBA5551(r, g, b, 0)));

	volatile uint32_t *p = (volatile uint32_t *)KSEG1ADDR(cmd_list_dest);

	p[0] = cmd.w0;
	p[1] = cmd.w1;
}

void RDP_SetColorImage(uint32_t* cmd_list_dest, uint8_t format, uint8_t size, uint16_t width, uint32_t base_addr)
{
	union RSPCommand cmd = RDP_SET_COLOR_IMAGE(format, size, width - 1, base_addr);

	volatile uint32_t *p = (volatile uint32_t *)KSEG1ADDR(cmd_list_dest);

	p[0] = cmd.w0;
	p[1] = cmd.w1;
}
