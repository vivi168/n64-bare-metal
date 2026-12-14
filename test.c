#include <stdint.h>
#include <stddef.h>

#include "n64.h"
#include "math.h"
#include "linalg.h"
#include "swapchain.h"
#include "rdp.h"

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

	return d;
}

void *memset(void *d, int c, size_t n)
{
       uint8_t *dst = (uint8_t *)d;
       uint8_t val = (uint8_t)c;

       while (n--) {
               *dst++ = val;
       }

       return d;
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

// TODO: this belongs on the RSP
void Transform(const Mat4x4f mat, const Vec4f* vb, Vec4f* vbOut, int numVert)
{
	for (int i = 0; i < numVert; i++) {
		Vec4f_Transform(vb[i], mat, vbOut[i]);
	}
}

// TODO: this belongs on the RSP
void Triangle(union RSPCommand *cmdListDest, Vec4f* cs)
{
	struct Vec2f t[3];

	for (int i = 0; i < 3; i++) {
		float w = cs[i][3];
		if (w <= 0) {
triangle_noop:
			// RDP_FILL_TRIANGLE(0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
			volatile union RSPCommand *p = (volatile union RSPCommand *)KSEG1ADDR(cmdListDest);
			memset(p, 0, sizeof(union RSPCommand) * 4);
			return;
		}

		float invW = 1.0f / w;
		float ndcX = cs[i][0] * invW;
		float ndcY = cs[i][1] * invW;
		float ndcZ = cs[i][2] * invW; // [0, 1]

		t[i].x = (ndcX *  0.5f + 0.5f) * SCREEN_W;
		t[i].y = (ndcY * -0.5f + 0.5f) * SCREEN_H; // flip y
	}

	// CCW backface culling
	float area = (t[1].x - t[0].x) * (t[2].y - t[0].y) - (t[1].y - t[0].y) * (t[2].x - t[0].x);
	if (area >= 0.f) {
		// quick POC, no proper command allocator so no choice but emit NOOP...
		// TODO: quick arena allocator next to get rid of this? or go straight to RSP...
		goto triangle_noop;
	}

	RDP_FillTriangle(cmdListDest, t[0], t[1], t[2]);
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

	uint32_t backBufferIdx;

	Mat4x4f projection, view, model, vp, mvp;
	Mat4x4f_PerspectiveFovRH(LINALG_PIDIV4, 320.0f/240.f, 0.1f, 100.0f, projection);

	static const Vec4f cube[36] = {
		// -Z face
		{-1.f, -1.f, -1.f, 1.f}, { 1.f,  1.f, -1.f, 1.f}, { 1.f, -1.f, -1.f, 1.f}, // 0
		{-1.f, -1.f, -1.f, 1.f}, {-1.f,  1.f, -1.f, 1.f}, { 1.f,  1.f, -1.f, 1.f}, // 3

		// +Z face
		{-1.f, -1.f,  1.f, 1.f}, { 1.f, -1.f,  1.f, 1.f}, { 1.f,  1.f,  1.f, 1.f}, // 6
		{-1.f, -1.f,  1.f, 1.f}, { 1.f,  1.f,  1.f, 1.f}, {-1.f,  1.f,  1.f, 1.f}, // 9

		// -X face
		{-1.f, -1.f, -1.f, 1.f}, {-1.f, -1.f,  1.f, 1.f}, {-1.f,  1.f,  1.f, 1.f}, // 12
		{-1.f, -1.f, -1.f, 1.f}, {-1.f,  1.f,  1.f, 1.f}, {-1.f,  1.f, -1.f, 1.f}, // 15

		// +X face
		{ 1.f, -1.f, -1.f, 1.f}, { 1.f,  1.f, -1.f, 1.f}, { 1.f,  1.f,  1.f, 1.f}, // 18
		{ 1.f, -1.f, -1.f, 1.f}, { 1.f,  1.f,  1.f, 1.f}, { 1.f, -1.f,  1.f, 1.f}, // 21

		// +Y face
		{-1.f,  1.f, -1.f, 1.f}, {-1.f,  1.f,  1.f, 1.f}, { 1.f,  1.f,  1.f, 1.f}, // 24
		{-1.f,  1.f, -1.f, 1.f}, { 1.f,  1.f,  1.f, 1.f}, { 1.f,  1.f, -1.f, 1.f}, // 27

		// -Y face
		{-1.f, -1.f, -1.f, 1.f}, { 1.f, -1.f, -1.f, 1.f}, { 1.f, -1.f,  1.f, 1.f}, // 30
		{-1.f, -1.f, -1.f, 1.f}, { 1.f, -1.f,  1.f, 1.f}, {-1.f, -1.f,  1.f, 1.f}, // 33
	};

	static Vec4f cubeCS[36] = {0};

	// look at
	{
		Vec4f front, position, worldUp;
		float yaw = LINALG_PI;
		float pitch = 0.f;
		float r = cosf(pitch);
		Vec4f_Set3(sinf(yaw) * r, sinf(pitch), cosf(yaw) * r, front);
		Vec4f_Set3(0.f, 0.f, 10.f, position);
		Vec4f_Set3(0.f, 1.f, 0.f, worldUp);

		Vec4f_Normalize3(front, front);

		Mat4x4f_LookToRH(position, front, worldUp, view);
	}

	Mat4x4f_Identity(model);
	Mat4x4f rotX, rotY;
	Mat4x4f_RotationX(0.3f, rotX);
	Mat4x4f_RotationY(0.5f, rotY);
	Mat4x4f_Multiply(rotY, rotX, model);

	Mat4x4f_Multiply(view, projection, vp);
	Mat4x4f_Multiply(model, vp, mvp);
	Transform(mvp, cube, cubeCS, 36);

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
			static _Alignas(16) union RSPCommand command_buffers[2][18] = {
				{
					RDP_SET_SCISSOR(0, 0, F_TO_Qx_2(SCREEN_W), F_TO_Qx_2(SCREEN_H), 0, 0),
					RDP_SET_OTHER_MODES(SET_OTHER_MODE_CYCLE_FILL),
					RDP_SET_COLOR_IMAGE(0, 0, 0, 0), // placeholder
					RDP_SET_FILL_COLOR(RDP_C16(RDP_RGBA5551(0xff, 0x00, 0xff, 0))),
					RDP_FILL_RECTANGLE(0, 0, F_TO_Qx_2(SCREEN_W), F_TO_Qx_2(SCREEN_H)),

					// left major
					RDP_SET_FILL_COLOR(RDP_C16(RDP_RGBA5551(0xff, 0x80, 0x40, 0))),
					RDP_FILL_TRIANGLE(0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),  // placeholder

					// right major
					RDP_SET_FILL_COLOR(RDP_C16(RDP_RGBA5551(0x55, 0xaa, 0xaa, 0))),
					RDP_FILL_TRIANGLE(0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),  // placeholder

					RDP_SET_FILL_COLOR(RDP_C16(RDP_RGBA5551(0x4a, 0x73, 0xd5, 0))),
					RDP_FILL_RECTANGLE(0, 0, 0, 0),  // placeholder

					RDP_SYNC_FULL(),
				},
				{
					RDP_SET_SCISSOR(0, 0, F_TO_Qx_2(SCREEN_W), F_TO_Qx_2(SCREEN_H), 0, 0),
					RDP_SET_OTHER_MODES(SET_OTHER_MODE_CYCLE_FILL),
					RDP_SET_COLOR_IMAGE(0, 0, 0, 0),
					RDP_SET_FILL_COLOR(RDP_C16(RDP_RGBA5551(0xff, 0x00, 0xff, 0))),
					RDP_FILL_RECTANGLE(0, 0, F_TO_Qx_2(SCREEN_W), F_TO_Qx_2(SCREEN_H)),

					// left major
					RDP_SET_FILL_COLOR(RDP_C16(RDP_RGBA5551(0xff, 0x80, 0x40, 0))),
					RDP_FILL_TRIANGLE(0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),

					// right major
					RDP_SET_FILL_COLOR(RDP_C16(RDP_RGBA5551(0x55, 0xaa, 0xaa, 0))),
					RDP_FILL_TRIANGLE(0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0),

					RDP_SET_FILL_COLOR(RDP_C16(RDP_RGBA5551(0x4a, 0x73, 0xd5, 0))),
					RDP_FILL_RECTANGLE(0, 0, 0, 0),

					RDP_SYNC_FULL(),
				}
			};

			void* colorImage = Swapchain_NextImage(&backBufferIdx);
			union RSPCommand* command_buffer = command_buffers[backBufferIdx];

			RDP_SetColorImage(&command_buffer[2], 0, 2, 320, PHYSADDR(colorImage));
			Triangle(&command_buffer[6], &cubeCS[6]);
			// RDP_FillTriangle(&command_buffer[6],
			// 		(struct Vec2f){274.13, 100},
			// 		(struct Vec2f){118, 26.123},
			// 		(struct Vec2f){81.123, 216}
			// 		);
			Triangle(&command_buffer[11], &cubeCS[9]);
			// RDP_FillTriangle(&command_buffer[11],
			// 		(struct Vec2f){274.92, v1y},
			// 		(struct Vec2f){81.123, 216},
			// 		(struct Vec2f){264.6, 204.1337}
			// 		);
			// in cycle_type = FILL and COPY modes, bot right corner coords are inclusive, so -1
			RDP_FillRectangle(&command_buffer[16], rx, ry, rw, rh);

			// now that we wait just before submitting RDP(later RSP) work, we actually make use of the
			// above double command buffer. we wait til next vblank, so RDP work starts at about the same
			// time as the next mainloop iteration => we run game logic and build frame N+1 command buffer
			// while the RDP is busy rendering frame N
			// TODO: have a cmd buffer FIFO (a bit like dx9 maximum frame latency) so in case the CPU
			// run slow, we have frames in reserve to show next? (eg, 3 cmd buffers, 2 frame buffers)
			Swapchain_Present();
			*DPC_START = PHYSADDR(command_buffer);
			*DPC_END = PHYSADDR(command_buffer) + sizeof(command_buffers[backBufferIdx]);
		}
	}
}
