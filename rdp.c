#include <float.h> // FLT_MIN

#include "n64.h"
#include "math.h"
#include "rdp.h"

void CommandAllocator_Init(struct CommandAllocator* allocator, union RSPCommand* arena, uint32_t capacity)
{
	allocator->arena = arena;
	allocator->next = arena;
	allocator->tailNext = (uint8_t*)(arena + capacity);
	allocator->capacity = capacity;
}

void CommandAllocator_Reset(struct CommandAllocator* allocator)
{
	allocator->next = allocator->arena;
	allocator->tailNext = (uint8_t*)(allocator->arena + allocator->capacity);
}

union RSPCommand* CommandAllocator_Allocate(struct CommandAllocator* allocator, uint32_t nc)
{
	// TODO: in debug assert somehow we are not over capacity / not crossing head/tail boundary

	union RSPCommand* next = allocator->next;
	allocator->next += nc;

	return next;
}

void* CommandAllocator_AllocTail(struct CommandAllocator* allocator, uint32_t nb, uint32_t align)
{
	// TODO: in debug assert somehow we are not over capacity / not crossing head/tail boundary

	uint8_t* next = (uint8_t*)((uintptr_t)(allocator->tailNext - nb) & ~(uintptr_t)(align - 1));
	allocator->tailNext = next;

	return (void*)next;
}

// --------

void RSP_Noop(union RSPCommand* cmdListDest)
{
	volatile union RSPCommand *p = (volatile union RSPCommand *)KSEG1ADDR(cmdListDest);

	*p = (union RSPCommand)RSP_NOOP();
}

void RSP_SetMatrix(union RSPCommand* cmdListDest, uint32_t dramAddr)
{
	volatile union RSPCommand *p = (volatile union RSPCommand *)KSEG1ADDR(cmdListDest);

	*p = (union RSPCommand)RSP_SET_MATRIX(dramAddr);
}

void RSP_SetVertexBuffer(union RSPCommand* cmdListDest, uint32_t dramAddr, uint8_t numVerts)
{
	volatile union RSPCommand *p = (volatile union RSPCommand *)KSEG1ADDR(cmdListDest);

	*p = (union RSPCommand)RSP_SET_VERTEX_BUFFER(dramAddr, numVerts);
}

// --------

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

void RDP_FillTriangle(union RSPCommand* cmdListDest, struct Vec2f v1, struct Vec2f v2, struct Vec2f v3)
{
	volatile union RSPCommand *p = (volatile union RSPCommand *)KSEG1ADDR(cmdListDest);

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
		// TODO: still emit the triangle?
		p[0].w0 = 0;
		p[0].w1 = 0;
		p[1].w0 = 0;
		p[1].w1 = 0;
		p[2].w0 = 0;
		p[2].w1 = 0;
		p[3].w0 = 0;
		p[3].w1 = 0;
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
		RDP_FILL_TRIANGLE(0, lmajor, 0, 0, F_TO_Qx_2(v3.y), F_TO_Qx_2(v2.y), F_TO_Qx_2(v1.y), F_TO_Qx_16(xl), F_TO_Qx_16(dxLdy), F_TO_Qx_16(xh), F_TO_Qx_16(dxHdy), F_TO_Qx_16(xm), F_TO_Qx_16(dxMdy))
	};

	p[0].w0 = cmd[0].w0;
	p[0].w1 = cmd[0].w1;
	p[1].w0 = cmd[1].w0;
	p[1].w1 = cmd[1].w1;
	p[2].w0 = cmd[2].w0;
	p[2].w1 = cmd[2].w1;
	p[3].w0 = cmd[3].w0;
	p[3].w1 = cmd[3].w1;
}

void RDP_SyncPipe(union RSPCommand* cmdListDest)
{
	volatile union RSPCommand *p = (volatile union RSPCommand *)KSEG1ADDR(cmdListDest);

	*p = (union RSPCommand)RDP_SYNC_PIPE();
}

void RDP_SyncFull(union RSPCommand* cmdListDest)
{
	volatile union RSPCommand *p = (volatile union RSPCommand *)KSEG1ADDR(cmdListDest);

	*p = (union RSPCommand)RDP_SYNC_FULL();
}

void RDP_SetScissor(union RSPCommand* cmdListDest, float x, float y, float width, float height)
{
	volatile union RSPCommand *p = (volatile union RSPCommand *)KSEG1ADDR(cmdListDest);

	*p = (union RSPCommand)RDP_SET_SCISSOR(F_TO_Qx_2(x), F_TO_Qx_2(y), F_TO_Qx_2(x + width), F_TO_Qx_2(y + height), 0, 0);
}

void RDP_SetOtherModes(union RSPCommand* cmdListDest, uint64_t flags)
{
	volatile union RSPCommand *p = (volatile union RSPCommand *)KSEG1ADDR(cmdListDest);

	*p = (union RSPCommand)RDP_SET_OTHER_MODES(flags);
}

void RDP_FillRectangle(union RSPCommand* cmdListDest, float x, float y, float width, float height)
{
	volatile union RSPCommand *p = (volatile union RSPCommand *)KSEG1ADDR(cmdListDest);

	*p = (union RSPCommand)RDP_FILL_RECTANGLE(F_TO_Qx_2(x), F_TO_Qx_2(y), F_TO_Qx_2(x + width), F_TO_Qx_2(y + height));
}

void RDP_SetFillColor(union RSPCommand* cmdListDest, uint8_t r, uint8_t g, uint8_t b, uint8_t a)
{
	volatile union RSPCommand *p = (volatile union RSPCommand *)KSEG1ADDR(cmdListDest);

	*p = (union RSPCommand)RDP_SET_FILL_COLOR(RDP_C16(RDP_RGBA5551(r, g, b, a)));
}

void RDP_SetPrimColor(union RSPCommand* cmdListDest, uint8_t minLevel, uint8_t primLODFrac, uint8_t r, uint8_t g, uint8_t b, uint8_t a)
{
	volatile union RSPCommand *p = (volatile union RSPCommand *)KSEG1ADDR(cmdListDest);

	*p = (union RSPCommand)RDP_SET_PRIM_COLOR(minLevel, primLODFrac, RDP_RGBA8888(r, g, b, a));
}

void RDP_SetCombineMode(union RSPCommand* cmdListDest, uint8_t rgb_a1, uint8_t rgb_b1, uint8_t rgb_c1, uint8_t rgb_d1, uint8_t a_a1, uint8_t a_b1, uint8_t a_c1, uint8_t a_d1, uint8_t rgb_a2, uint8_t rgb_b2, uint8_t rgb_c2, uint8_t rgb_d2, uint8_t a_a2, uint8_t a_b2, uint8_t a_c2, uint8_t a_d2)
{
	volatile union RSPCommand *p = (volatile union RSPCommand *)KSEG1ADDR(cmdListDest);

	*p = (union RSPCommand)RDP_SET_COMBINE_MODE(rgb_a1, rgb_b1, rgb_c1, rgb_d1, a_a1, a_b1, a_c1, a_d1, rgb_a2, rgb_b2, rgb_c2, rgb_d2, a_a2, a_b2, a_c2, a_d2);
}

void RDP_SetCombineMode1Cycle(union RSPCommand* cmdListDest, uint8_t rgb_a, uint8_t rgb_b, uint8_t rgb_c, uint8_t rgb_d, uint8_t a_a, uint8_t a_b, uint8_t a_c, uint8_t a_d)
{
	volatile union RSPCommand *p = (volatile union RSPCommand *)KSEG1ADDR(cmdListDest);

	*p = (union RSPCommand)RDP_SET_COMBINE_MODE_1CYCLE(rgb_a, rgb_b, rgb_c, rgb_d, a_a, a_b, a_c, a_d);
}

void RDP_SetColorImage(union RSPCommand* cmdListDest, uint8_t format, uint8_t size, uint16_t width, uint32_t dramAddr)
{
	volatile union RSPCommand *p = (volatile union RSPCommand *)KSEG1ADDR(cmdListDest);

	*p = (union RSPCommand)RDP_SET_COLOR_IMAGE(format, size, width - 1, dramAddr);
}
