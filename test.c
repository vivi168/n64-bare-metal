#include <stdint.h>
#include <stddef.h>
#include <float.h> // FLT_MIN

#include "linalg.h"

#define SCREEN_W 320
#define SCREEN_H 240

#define KSEG0_BASE 0x80000000
#define KSEG1_BASE 0xA0000000
#define PHYSADDR(a) ((uint32_t)(a) & 0x1FFFFFFF)
#define KSEG0ADDR(a) (PHYSADDR(a) | KSEG0_BASE)
#define KSEG1ADDR(a) (PHYSADDR(a) | KSEG1_BASE)

#define REG32(a) ((volatile uint32_t *)(a))

#define VI_BASE           0xA4400000
#define VI_STATUS         REG32(VI_BASE)
#define VI_ORIGIN         REG32(VI_BASE + 0x04)
#define VI_WIDTH          REG32(VI_BASE + 0x08)
#define VI_V_INTR         REG32(VI_BASE + 0x0C)
#define VI_V_CURRENT_LINE REG32(VI_BASE + 0x10)
#define VI_TIMING         REG32(VI_BASE + 0x14)
#define VI_V_TOTAL        REG32(VI_BASE + 0x18)
#define VI_H_TOTAL        REG32(VI_BASE + 0x1C)
#define VI_H_TOTAL_LEAP   REG32(VI_BASE + 0x20)
#define VI_H_VIDEO        REG32(VI_BASE + 0x24)
#define VI_V_VIDEO        REG32(VI_BASE + 0x28)
#define VI_V_BURST        REG32(VI_BASE + 0x2C)
#define VI_X_SCALE        REG32(VI_BASE + 0x30)
#define VI_Y_SCALE        REG32(VI_BASE + 0x34)

#define VI_CTL_TYPE_32BPP            (3 << 0)
#define VI_CTL_TYPE_16BPP            (2 << 0)
#define VI_CTL_TYPE_NONE             (0 << 0)
#define VI_CTL_GAMMA_DITHER          (1 << 2)
#define VI_CTL_GAMMA                 (1 << 3)
#define VI_CTL_DIVOT                 (1 << 4)
#define VI_CTL_SERRATE               (1 << 6)
#define VI_CTL_AA_MODE_AA_ALWAYS     (0 << 8)
#define VI_CTL_AA_MODE_AA_NEEDED     (1 << 8)
#define VI_CTL_AA_MODE_RESAMPLE      (2 << 8)
#define VI_CTL_AA_MODE_REPLICATE     (3 << 8)
#define VI_CTL_PIXEL_ADVANCE_DEFAULT (3 << 12)
#define VI_CTL_DEDITHER_ENABLE       (1 << 16)

#define DPC_BASE      0xA4100000
#define DPC_START     REG32(DPC_BASE)
#define DPC_END       REG32(DPC_BASE + 0x04)
#define DPC_CURRENT   REG32(DPC_BASE + 0x08)
#define DPC_STATUS    REG32(DPC_BASE + 0x0C)
#define DPC_CLOCK     REG32(DPC_BASE + 0x10)
#define DPC_BUF_BUSY  REG32(DPC_BASE + 0x14)
#define DPC_PIPE_BUSY REG32(DPC_BASE + 0x18)
#define DPC_TMEM_BUSY REG32(DPC_BASE + 0x1C)

#define SI_BASE 0xA4800000
#define SI_DRAM_ADDR      REG32(SI_BASE)
#define SI_PIF_ADDR_RD64B REG32(SI_BASE + 0x04)
#define SI_PIF_ADDR_WR64B REG32(SI_BASE + 0x10)
#define SI_STATUS         REG32(SI_BASE + 0x18)

#define SI_DMA_BUSY  (1 << 0)
#define SI_IO_BUSY   (1 << 1)
#define SI_DMA_ERROR (1 << 3)

#define SI_CLEAR_INTERRUPT 0

#define PIF_BASE 0xBFC00000
#define PIF_RAM_START (PIF_BASE + 0x7C0)

#define MI_BASE 0xA4300000
#define MI_INTR REG32(MI_BASE + 0x08)
#define MI_MASK REG32(MI_BASE + 0x0C)

// Interrupt bits
#define MI_INTR_SP (1 << 0) // RSP Task done
#define MI_INTR_SI (1 << 1) // controller input available
#define MI_INTR_AI (1 << 2) // audio buffer swap
#define MI_INTR_VI (1 << 3) // vertical retrace
#define MI_INTR_PI (1 << 4) // ROM > RAM DMA done
#define MI_INTR_DP (1 << 5) // RDP done (Full_Sync)

// RSP
#define SP_BASE 0xa4040000
#define SP_DMA_SPADDR  REG32(SP_BASE)
#define SP_DMA_RAMADDR REG32(SP_BASE + 0x04)
#define SP_DMA_RDLEN   REG32(SP_BASE + 0x08)
#define SP_DMA_WRLEN   REG32(SP_BASE + 0x0c)
#define SP_STATUS      REG32(SP_BASE + 0x10)
#define SP_DMA_FULL    REG32(SP_BASE + 0x14)
#define SP_DMA_BUSY    REG32(SP_BASE + 0x18)
#define SP_SEMAPHORE   REG32(SP_BASE + 0x1c)

#define SP_PC_BASE 0xa4080000
#define SP_PC REG32(SP_PC_BASE)

#define SP_MEM_BASE 0xa4000000
#define DMEM_BASE 0x0000
#define IMEM_BASE 0x1000

#define RSP_HLT (1 << 0)
#define RSP_BRK (1 << 1)
#define RSP_BSY (1 << 2)
#define RSP_FUL (1 << 3)
#define RSP_IOF (1 << 4)
#define RSP_STP (1 << 5)
#define RSP_IOB (1 << 6)

#define CLR_HLT (1 << 0)
#define CLR_BRK (1 << 2)
#define CLR_INT (1 << 3)
#define CLR_STP (1 << 5)
#define CLR_IOB (1 << 7)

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

static _Alignas(16) uint16_t FrameBuffer1[320*240];
static _Alignas(16) uint16_t FrameBuffer2[320*240];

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

// https://docs.kernel.org/process/volatile-considered-harmful.html
// optimization barrier, so we can avoid volatile
#define barrier() asm volatile("" ::: "memory")
#define READ_ONCE(var) (*((volatile typeof(var) *)(&(var))))
#define WRITE_ONCE(var, val) (*((volatile typeof(val) *)(&(var))) = (val))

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

		buttonsPressed.raw = currBtnState.raw ^ prevBtnState.raw;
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

static void vi_init(void)
{
	uint32_t status =
		VI_CTL_PIXEL_ADVANCE_DEFAULT |
		VI_CTL_AA_MODE_REPLICATE |
		VI_CTL_DIVOT |
		VI_CTL_GAMMA |
		VI_CTL_GAMMA_DITHER |
		VI_CTL_TYPE_16BPP;

	*VI_STATUS = status;
	*VI_ORIGIN = KSEG1ADDR(FrameBuffer1);
	*VI_WIDTH = SCREEN_W;
	*VI_V_INTR = 2;
	*VI_V_CURRENT_LINE = 0;
	*VI_TIMING = 0x3E52239;
	*VI_V_TOTAL = 0x20D; // V_TOTAL=525, for non-interlaced NTSC
	*VI_H_TOTAL = 0xC15; // H_TOTAL=3093 for NTSC
	*VI_H_TOTAL_LEAP = 0xC150C15;
	*VI_H_VIDEO = 0x6C02EC; // H_START=108, H_END=748 (typical NTSC values)
	*VI_V_VIDEO = 0x2501FF; // V_START=37, V_END=511 (typical NTSC values)
	*VI_V_BURST = 0xE0204; // V_BURST_START=14, V_BURST_END=516 (typical NTSC values)
	*VI_X_SCALE = 512; // X_SCALE=0.5 (2.10 format)
	*VI_Y_SCALE = 1024; // Y_SCALE=1 (2.10 format)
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

extern float absf(float x);
extern float floorf(float x);
extern float ceilf(float x);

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
	*(volatile float*)(KSEG1ADDR(ISSOU)+4) = absf(i);
	*(volatile float*)(KSEG1ADDR(ISSOU)+8) = floorf(j);
	*(volatile float*)(KSEG1ADDR(ISSOU)+12) = ceilf(k);

	return i * j;
}

static struct Mat4x4s issoufle;

void main(void)
{
	install_interrupts();
	init_interrupts();

	si_wait(); // acknowledge the interrupt emited by PIF initialize in boot.S
	vi_init();
	init_joypad(); // synchronous si_wait, must be called before si interrupt enabled

	*(volatile uint32_t*)KSEG1ADDR(ISSOU) = sizeof(union JoyState);

	int32_t rx = SCREEN_W/2 - 16;
	int32_t ry = SCREEN_H/2 - 16;
	const uint32_t rw = 32 - 1;
	const uint32_t rh = 32 - 1;

	float rire = ronre(-13.37f, -26.52f, -14.1f);
	*(volatile float *)(KSEG1ADDR(ISSOU)+16) = rire;

	Mat4x4f loul = {
		{-104.23835598f,  155.53421204f,  -40.48003656f,  -55.68675094f},
		{-136.0428297f ,  -47.55138103f, -151.85314727f,  -71.60573503f},
		{  62.73219642f,  -30.11358951f,  -62.44864206f, -170.26666431f},
		{ -49.68748469f,  -11.25430852f,   51.35548335f,  130.56244241f},
	};
	mat4x4f_to_s(loul, &issoufle);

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

	for (;;) {
		//wait_vblank();
		wait_scanline(2);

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
			static _Alignas(8) uint32_t command_buffer[] = {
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
			};

			RDP_SetColorImage(&command_buffer[4], 0, 2, 320, PHYSADDR(FrameBuffer1));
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

			*DPC_START = PHYSADDR(command_buffer);
			*DPC_END = PHYSADDR(command_buffer) + sizeof(command_buffer);
		}
	}
}
