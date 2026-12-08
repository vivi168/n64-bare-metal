#include <stdint.h>
#include <stddef.h>
#include <float.h> // FLT_MIN

#include "n64.h"
#include "math.h"
#include "linalg.h"
#include "swapchain.h"

// Cache related
#define I_CACHE          0
#define I_CACHE_SIZE     16384
#define I_CACHE_LINESIZE 32

#define D_CACHE          1
#define D_CACHE_SIZE     8192
#define D_CACHE_LINESIZE 16

#define INDEX_INVALIDATE         0
#define HIT_INVALIDATE           4
#define HIT_WRITEBACK_INVALIDATE 5
#define HIT_WRITEBACK            6

#define D_HIT_INVALIDATE (D_CACHE | (HIT_INVALIDATE << 2)) // invalidate cache lines (so force CPU need to fetch from DRAM)
#define D_HIT_WRITEBACK (D_CACHE | (HIT_WRITEBACK << 2)) // write dirty cache lines to DRAM
#define D_HIT_WRITEBACK_INVALIDATE (D_CACHE | (HIT_WRITEBACK_INVALIDATE << 2)) // write dirty cache lines to DRAM and invalidate cache lines
#define D_INDEX_WRITEBACK_INVALIDATE (D_CACHE | (INDEX_WRITEBACK_INVALIDATE << 2))

#define I_HIT_INVALIDATE (I_CACHE | (HIT_INVALIDATE << 2))
#define I_INDEX_INVALIDATE (I_CACHE | (INDEX_INVALIDATE << 2))

#define CACHE_OP(op, addr) asm volatile("cache %0, 0(%1)" :: "i"(op), "r"(addr) : "memory")

// TODO: void invalidate_d_cache();

void invalidate_i_cache(void *addr, uint32_t nbytes)
{
	if (nbytes == 0) {
		return;
	}

	// trash everything if nbytes is big
	if (nbytes >= I_CACHE_SIZE) {
		for (uint32_t a = KSEG0_BASE; a < KSEG0_BASE + I_CACHE_SIZE; a += I_CACHE_LINESIZE) {
			CACHE_OP(I_INDEX_INVALIDATE, a);
		}

		return;
	}

	uint32_t vaddr = KSEG0ADDR(addr);
	uint32_t start = vaddr & ~(I_CACHE_LINESIZE - 1); // align down to cache line size
	uint32_t end = (vaddr + nbytes + I_CACHE_LINESIZE - 1) & ~(I_CACHE_LINESIZE - 1); // align up to cache line size

	for (uint32_t a = start; a < end; a += I_CACHE_LINESIZE) {
		CACHE_OP(I_HIT_INVALIDATE, a);
	}
}

static _Alignas(16) uint32_t PIF_Init[] = {
	0xFF010401, 0, // controller 1
	0, 0,          // controller 2
	0, 0,          // controller 3
	0, 0,          // controller 4
	0xFE000000, 0, // controller end
	0, 0,
	0, 0,
	0, 1,          // end with 1 = status register
};

static _Alignas(16) uint32_t PIF_JoyState[16];

static _Alignas(16) uint32_t ISSOU[8];

union JoyState
{
	struct {
		uint32_t a : 1;
		uint32_t b : 1;
		uint32_t z : 1;
		uint32_t start : 1;
		uint32_t d_up : 1;
		uint32_t d_down: 1;
		uint32_t d_left : 1;
		uint32_t d_right : 1;

		uint32_t reset : 1;
		uint32_t unused : 1;
		uint32_t l : 1;
		uint32_t r : 1;
		uint32_t c_up : 1;
		uint32_t c_down: 1;
		uint32_t c_left : 1;
		uint32_t c_right : 1;

		int32_t x_axis : 8;
		int32_t y_axis : 8;
	};
	uint32_t raw;
};

void *memcpy(void *d, const void *s, size_t n)
{
	uint8_t *dest = (uint8_t *)d;
	const uint8_t *src = (const uint8_t *)s;

	while (n--) {
		*dest++ = *src++;
	}

	return dest;
}

extern void init_interrupts(void);
extern void enable_interrupts(void);
extern void disable_interrupts(void);

extern uint8_t __ivt_start[], __ivt_end[], __ivt_ram_start[];

static void install_interrupts(void)
{
	void *start = (void *)KSEG1ADDR(__ivt_ram_start);

	uint32_t ivt_size = __ivt_end - __ivt_start;

	memcpy(start, __ivt_start, ivt_size);

	invalidate_i_cache(start, ivt_size);
}

static void si_wait(void)
{
	while (*SI_STATUS & (SI_DMA_BUSY | SI_IO_BUSY)) {}

	*SI_STATUS = SI_CLEAR_INTERRUPT;
}

void init_joypad(void)
{
	*SI_DRAM_ADDR = PHYSADDR(PIF_Init);
	*SI_PIF_ADDR_WR64B = PHYSADDR(PIF_RAM_START);

	si_wait();
}

extern uint32_t si_done;

// TODO: struct to hold all of these:
static union JoyState prevBtnState;
static union JoyState currBtnState;
static union JoyState buttonsHeld;
static union JoyState buttonsPressed;

void poll_joypad(void)
{
	if (READ_ONCE(si_done)) {
		WRITE_ONCE(si_done, (uint32_t)0);

		// PIF_JoyState is written via DMA so we must read the uncached memory address
		// FIXME: invalidate d-cache line instead of this pointer gymnastic?
		volatile union JoyState *js = (volatile union JoyState *)KSEG1ADDR(&PIF_JoyState[1]);
		prevBtnState.raw = currBtnState.raw;
		currBtnState.raw = js->raw;

		buttonsPressed.raw = currBtnState.raw & ~prevBtnState.raw;
		buttonsHeld.raw = currBtnState.raw & prevBtnState.raw;
		// TODO: need to handle joystick correctly (delta = curX - prevX, curY - prevY or something)
	} else if (!(*SI_STATUS & (SI_DMA_BUSY | SI_IO_BUSY))) {
		// According to n64brew.dev, if the PIF RAM command byte has
		// bit 0 or 1 set, upon receiving a RD transfer, the PIF will
		// first execute the command, thus updating PIF RAM with the
		// result, and only then iniate the DMA transfer (thus it can take a while)
		// Since we have PIF_Init packet data (which is joypad read status command)
		// sitting in PIF RAM, before executing PIF RAM -> DRAM  DMA transfer,
		// the PIF will read the joypad status and update PIF RAM.
		*SI_DRAM_ADDR = PHYSADDR(PIF_JoyState);
		*SI_PIF_ADDR_RD64B = PHYSADDR(PIF_RAM_START);
	}
}

void wait_scanline(uint32_t v)
{
	while (*VI_V_CURRENT_LINE != v) {}
}

static void wait_vblank(void)
{
	while (!(*MI_INTR & MI_INTR_VI)) {}

	*VI_V_CURRENT_LINE = 0; // acknowledge by writing to it
}

void dma_cpu_rsp(void* start, void* end, uint32_t dst)
{
	uint32_t len = (end - start - 1);
	 // all these: lowest 3 bits always 0
	*SP_DMA_SPADDR = dst & 0x1ff8;
	*SP_DMA_RAMADDR = PHYSADDR(start) & ~7;
	*SP_DMA_RDLEN = len & 0x1ff8;
}

void rsp_dma_wait(void)
{
	while (*SP_STATUS & (RSP_BSY | RSP_FUL)) {}
}

void rsp_set_pc(uint32_t start)
{
	*SP_PC = start & 0xffc; // lowest 2 bits always 0
}

void rsp_start(void)
{
	*SP_STATUS = CLR_HLT | CLR_BRK | CLR_INT | CLR_STP | CLR_IOB;
}

void RDP_SetFillColor(uint32_t* cmd_list_dest, uint8_t r, uint8_t g, uint8_t b)
{
	uint16_t c = ((b >> 3) << 1) | ((g >> 3) << 6) | ((r >> 3) << 11);
	volatile uint32_t *p = (volatile uint32_t *)KSEG1ADDR(cmd_list_dest);

	p[0] = 0x37 << 24;
	p[1] = (c << 16) | c;
}

void RDP_FillRectangle(uint32_t* cmd_list_dest, uint32_t x, uint32_t y, uint32_t width, uint32_t height)
{
	// top left corner, u10.2
	uint32_t xh = (x << 2) & 0xfff;
	uint32_t yh = (y << 2) & 0xfff;
	// top right corner, u10.2
	uint32_t xl = ((x + width) << 2) & 0xfff;
	uint32_t yl = ((y + height) << 2) & 0xfff;

	uint32_t hi = (0x36 << 24) | (xl << 12) | yl;
	uint32_t lo = (xh << 12) | yh;

	volatile uint32_t *p = (volatile uint32_t *)KSEG1ADDR(cmd_list_dest);

	p[0] = hi;
	p[1] = lo;
}

struct Vec2i
{
	int32_t x;
	int32_t y;
};

struct Vec2f
{
	float x;
	float y;
};

/*
fill triangle
word0
	hi
		24    cmd (0x8)
		23    lmajor (0) right major (1)
		..19  mip count - 1 (3 bits)
		..16  tile desc index (3 bits)
		..0   YL (s11.2) (14 bits)
	lo
		..16  YM (s11.2) (14 bits)
		..0   YH (s11.2) (14 bits)

word1
	hi
		..16  XL.i (s11.16) (12 bits)
		..0   XL.f (s11.16) (16 bits)
	lo
		..16  dxLdy.i (s13.16) (14 bits)
		..0   dxLdy.f (s13.16) (16 bits)

word2
	hi
		..16  XH.i (s11.16) (12 bits)
		..0   XH.f (s11.16) (16 bits)
	lo
		..16  dxHdy.i (s13.16) (14 bits)
		..0   dxHdy.f (s13.16) (16 bits)

word3
	hi
		..16  XM.i (s11.16) (12 bits)
		..0   XM.f (s11.16) (16 bits)
	lo
		..16  dxMdy.i (s13.16) (14 bits)
		..0   dxMdy.f (s13.16) (16 bits)
*/
// FIXME: for now assume vertex are aligned to pixel top left corner / no subpixel resolution
void RDP_FillTriangle(uint32_t* cmd_list_dest, struct Vec2i v1, struct Vec2i v2, struct Vec2i v3)
{
	uint32_t word0_hi = (0x8 << 24);
	uint32_t word0_lo;

	uint32_t word1_hi;
	uint32_t word1_lo;

	uint32_t word2_hi;
	uint32_t word2_lo;

	uint32_t word3_hi;
	uint32_t word3_lo;

	// 1. sort vertices by Y
	if (v2.y < v1.y) {
		struct Vec2i tmp = v1;
		v1 = v2;
		v2 = tmp;
	}

	if (v3.y < v1.y) {
		struct Vec2i tmp = v1;
		v1 = v3;
		v3 = tmp;
	}

	if (v3.y < v2.y) {
		struct Vec2i tmp = v2;
		v2 = v3;
		v3 = tmp;
	}

	// 2. determine lmajor
	int32_t cross = (v2.x - v1.x) * (v3.y - v1.y) - (v3.x - v1.x) * (v2.y - v1.y);
	if (cross == 0) {
		return; // degenerate
	}
	uint32_t lmajor = cross > 0;

	// 3. coordinates
	// YL
	word0_hi |= (lmajor << 23) | ((v3.y & 0xfff) << 2);

	// YM | YH
	word0_lo = (((v2.y & 0xfff) << 2) << 16) | ((v1.y & 0xfff) << 2);

	// when vertices are rounded (no subpixel coord), XM = XH
	word1_hi = (v2.x & 0xfff) << 16; // XL
	word2_hi = (v1.x & 0xfff) << 16; // XH
	word3_hi = (v1.x & 0xfff) << 16; // XM

	// 4. compute slopes
	const uint32_t SCALE = 0x10000; // 2**16
	// DxLDy (v2,v3)
	{
		if (v2.y == v3.y) {
			word1_lo = 0;
		} else {
			float dxdy = (float)(v3.x - v2.x) / (float)(v3.y - v2.y);
			int32_t dxdy_i = dxdy * SCALE;
			word1_lo = dxdy_i & 0x3fffffff;
		}
	}
	// DxHDy (v1,v3)
	{
		if (v1.y == v3.y) {
			word2_lo = 0;
		} else {
			float dxdy = (float)(v3.x - v1.x) / (float)(v3.y - v1.y);
			int32_t dxdy_i = dxdy * SCALE;

			word2_lo = dxdy_i & 0x3fffffff;
		}
	}
	// DxMDy (v1,v2)
	{
		if (v1.y == v2.y) {
			word3_lo = 0;
		} else {
			float dxdy = (float)(v2.x - v1.x) / (float)(v2.y - v1.y);
			int32_t dxdy_i = dxdy * SCALE;

			word3_lo = dxdy_i & 0x3fffffff;
		}
	}

	//

	volatile uint32_t *p = (volatile uint32_t *)KSEG1ADDR(cmd_list_dest);
	p[0] = word0_hi;
	p[1] = word0_lo;

	p[2] = word1_hi;
	p[3] = word1_lo;

	p[4] = word2_hi;
	p[5] = word2_lo;

	p[6] = word3_hi;
	p[7] = word3_lo;
}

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

void RDP_FillTriangleF(uint32_t* cmd_list_dest, struct Vec2f v1, struct Vec2f v2, struct Vec2f v3)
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

void RDP_SetColorImage(uint32_t* cmd_list_dest, uint8_t format, uint8_t size, uint16_t width, uint32_t base_addr)
{
	volatile uint32_t *p = (volatile uint32_t *)KSEG1ADDR(cmd_list_dest);

	p[0] = (0x3f << 24) | ((format) << 21) | ((size) << 19) | (width - 1);
	p[1] = base_addr;

}

// FPU test
float ronre(float i, float j, float k) {
	*(volatile float*)(KSEG1ADDR(ISSOU)+4) = sinf(k);
	*(volatile float*)(KSEG1ADDR(ISSOU)+8) = cosf(k);
	*(volatile float*)(KSEG1ADDR(ISSOU)+12) = sinf(i);
	*(volatile float*)(KSEG1ADDR(ISSOU)+16) = cosf(j);

	return i * j;
}

void LinalgTest()
{
	static _Alignas(16) Mat4x4f projection;
	Mat4x4f_PerspectiveFovRH(45.f * (LINALG_PI / 180.f), 1920.f/1080.f, 0.1f, 1000.f, projection);

	static _Alignas(16) Mat4x4f tp;
	Mat4x4f_Transpose(projection, tp);

	{
		const Vec4f worldUp = { 0.f, 1.f, 0.f, 0.f };

		float m_Yaw = -4.931874;
		float m_Pitch = -0.154;

		const float r = cosf(m_Pitch);
		Vec4f front = { sinf(m_Yaw) * r, sinf(m_Pitch), cosf(m_Yaw) * r, 0.f };
		Vec4f_Normalize3(front, front);
		Vec4f position =  { -76.466148f, 23.227554f, 10.f, -24.173761f };

		static _Alignas(16) Mat4x4f lookToRH;
		Mat4x4f_LookToRH(position, front, worldUp, lookToRH);
	}

	{
		float scale = 5.f;
		Vec4f transVector = { 13.f, 37.f, -150.f, 0.f };
		static _Alignas(16) Vec4f q;
		Quat_RotationRollPitchYaw(0.1337f, LINALG_PIDIV2, -19.92f, q);
		Vec4f zero = { 15.f, 10.f, 0.f, 0.f };

		static _Alignas(16) Mat4x4f res;
		Mat4x4f_AffineTransformation(scale, zero, q, transVector, res);

		static _Alignas(16) struct Mat4x4s issoufle;
		Mat4x4f2s(res, &issoufle);
	}
}

void main(void)
{
	install_interrupts();
	init_interrupts();

	si_wait(); // acknowledge the interrupt emited by PIF initialize in boot.S
	init_joypad(); // synchronous si_wait, must be called before si interrupt enabled

	Swapchain_Init();

	*(volatile uint32_t*)KSEG1ADDR(ISSOU) = sizeof(union JoyState);

	int32_t rx = SCREEN_W/2 - 16;
	int32_t ry = SCREEN_H/2 - 16;
	const uint32_t rw = 32 - 1;
	const uint32_t rh = 32 - 1;

	float rire = ronre(1.0, 1.57079637f, 100.0f);
	//*(volatile float *)(KSEG1ADDR(ISSOU)+16) = rire;

	LinalgTest();

	{
		enable_interrupts();
		*MI_MASK = (1<<11) | (1<<7) | (1<<3) | (1<<1); // enable DP full sync, VI, SP, SI interrupts
							  						   // FIXME: use some defines...
	}

	// RSP test
	{
		extern uint8_t rsp_test_code_start[], rsp_test_code_end[];
		extern uint8_t rsp_test_data_start[], rsp_test_data_end[];
		// later when writing command buffers, we must not forget to writeback cache lines
		// so the data actually sits in DRAM and not in CPU cache in order for the DMA to pick it
		dma_cpu_rsp(rsp_test_code_start, rsp_test_code_end, IMEM_BASE);
		rsp_dma_wait();
		dma_cpu_rsp(rsp_test_data_start, rsp_test_data_end, DMEM_BASE);
		rsp_dma_wait();

		rsp_set_pc(0);
		rsp_start();
	}

	float v1y = 100.26f;
	wait_scanline(2);
	wait_scanline(2);

	uint32_t backBufferIdx;

	for (;;) {
		poll_joypad();

		if (buttonsHeld.d_up) {
			ry--;
		}
		if (buttonsHeld.d_down) {
			ry++;
		}
		if (buttonsHeld.d_right) {
			rx++;
		}
		if (buttonsHeld.d_left) {
			rx--;
		}

		if (rx < 0) {
			rx = 0;
		}
		if (rx > (int32_t)(SCREEN_W - rw)) {
			rx = SCREEN_W - rw;
		}
		if (ry < 0) {
			ry = 0;
		}
		if (ry > (int32_t)(SCREEN_H - rh)) {
			ry = SCREEN_H - rh;
		}

		if (buttonsPressed.c_up) {
			v1y -= 1.5f;
		}
		if (buttonsPressed.c_down) {
			v1y += 1.5f;
		}

		// hardcode some RDP commands
		{
			// FIXME: we don't actually need 2 command buffers as of now,
			// because we stall until the previous frame work is done...
			static _Alignas(16) uint32_t command_buffers[2][36] = {
				{
					0x2D000000, 0x005003c0, // Set_Scissor
					0x2f300000, 0x00000000, // Set_Other_Modes. bit 52-53 = cycle type
					0x00000000, 0x00000000, // Set_Color_Image (placeholder)
					0x37000000, 0xf83ff83f, // Set_Fill_Color
					0x364fc3bc, 0x00000000, // Fill_Rectangle

					// left major
					0x00000000, 0x00000000, // Set_Fill_Color placeholder (NOOP)
					0x00000000, 0x00000000, // Fill_Triangle placeholder (NOOP)
					0x00000000, 0x00000000, // Fill_Triangle placeholder (NOOP)
					0x00000000, 0x00000000, // Fill_Triangle placeholder (NOOP)
					0x00000000, 0x00000000, // Fill_Triangle placeholder (NOOP)

					// right major
					0x00000000, 0x00000000, // Set_Fill_Color placeholder (NOOP)
					0x00000000, 0x00000000, // Fill_Triangle placeholder (NOOP)
					0x00000000, 0x00000000, // Fill_Triangle placeholder (NOOP)
					0x00000000, 0x00000000, // Fill_Triangle placeholder (NOOP)
					0x00000000, 0x00000000, // Fill_Triangle placeholder (NOOP)

					0x00000000, 0x00000000, // Set_Fill_Color placeholder (NOOP)
					0x00000000, 0x00000000, // Fill_Rectangle placeholder (NOOP)

					0x29000000, 0x00000000, // Sync_Full
				},
				{
					0x2D000000, 0x005003c0, // Set_Scissor
					0x2f300000, 0x00000000, // Set_Other_Modes. bit 52-53 = cycle type
					0x00000000, 0x00000000, // Set_Color_Image (placeholder)
					0x37000000, 0xf83ff83f, // Set_Fill_Color
					0x364fc3bc, 0x00000000, // Fill_Rectangle

					// left major
					0x00000000, 0x00000000, // Set_Fill_Color placeholder (NOOP)
					0x00000000, 0x00000000, // Fill_Triangle placeholder (NOOP)
					0x00000000, 0x00000000, // Fill_Triangle placeholder (NOOP)
					0x00000000, 0x00000000, // Fill_Triangle placeholder (NOOP)
					0x00000000, 0x00000000, // Fill_Triangle placeholder (NOOP)

					// right major
					0x00000000, 0x00000000, // Set_Fill_Color placeholder (NOOP)
					0x00000000, 0x00000000, // Fill_Triangle placeholder (NOOP)
					0x00000000, 0x00000000, // Fill_Triangle placeholder (NOOP)
					0x00000000, 0x00000000, // Fill_Triangle placeholder (NOOP)
					0x00000000, 0x00000000, // Fill_Triangle placeholder (NOOP)

					0x00000000, 0x00000000, // Set_Fill_Color placeholder (NOOP)
					0x00000000, 0x00000000, // Fill_Rectangle placeholder (NOOP)

					0x29000000, 0x00000000, // Sync_Full
				}
			};

			void* colorImage = Swapchain_AcquireNextImage(&backBufferIdx);
			uint32_t* command_buffer = command_buffers[backBufferIdx];

			RDP_SetColorImage(&command_buffer[4], 0, 2, 320, PHYSADDR(colorImage));
			RDP_SetFillColor(&command_buffer[10], 0xff, 0x80, 0x40);
			RDP_FillTriangleF(&command_buffer[12],
					(struct Vec2f){274.13, 100},
					(struct Vec2f){118, 26.123},
					(struct Vec2f){81.123, 216}
					);
			RDP_SetFillColor(&command_buffer[20], 0x55, 0xaa, 0xaa);
			RDP_FillTriangleF(&command_buffer[22],
					(struct Vec2f){274.92, v1y},
					(struct Vec2f){81.123, 216},
					(struct Vec2f){264.6, 204.1337}
					);
			// in cycle_type = FILL and COPY modes, bot right corner coords are inclusive, so -1
			RDP_SetFillColor(&command_buffer[30], 0x4a, 0x73, 0xd5);
			RDP_FillRectangle(&command_buffer[32], rx, ry, rw, rh);

			Swapchain_Present();
			*DPC_START = PHYSADDR(command_buffer);
			*DPC_END = PHYSADDR(command_buffer) + sizeof(command_buffers[backBufferIdx]);
		}
	}
}
