#include <stdint.h>
#include <stddef.h>

#include "n64.h"
#include "math.h"
#include "linalg.h"
#include "swapchain.h"
#include "rdp.h"
#include "camera.h"

// Cache related
#define I_CACHE          0
#define I_CACHE_SIZE     16384
#define I_CACHE_LINESIZE 32

#define D_CACHE          1
#define D_CACHE_SIZE     8192
#define D_CACHE_LINESIZE 16

#define INDEX_INVALIDATE           0
#define INDEX_WRITEBACK_INVALIDATE 0
#define HIT_INVALIDATE             4
#define HIT_WRITEBACK_INVALIDATE   5
#define HIT_WRITEBACK              6

#define D_HIT_INVALIDATE (D_CACHE | (HIT_INVALIDATE << 2)) // invalidate cache lines (so force CPU need to fetch from DRAM)
#define D_HIT_WRITEBACK (D_CACHE | (HIT_WRITEBACK << 2)) // write dirty cache lines to DRAM
#define D_HIT_WRITEBACK_INVALIDATE (D_CACHE | (HIT_WRITEBACK_INVALIDATE << 2)) // write dirty cache lines to DRAM and invalidate cache lines
#define D_INDEX_WRITEBACK_INVALIDATE (D_CACHE | (INDEX_WRITEBACK_INVALIDATE << 2))

#define I_HIT_INVALIDATE (I_CACHE | (HIT_INVALIDATE << 2))
#define I_INDEX_INVALIDATE (I_CACHE | (INDEX_INVALIDATE << 2))

#define CACHE_OP(op, addr) asm volatile("cache %0, 0(%1)" :: "i"(op), "r"(addr) : "memory")

// does invalidate + writeback
void InvalidateDCache(void *addr, uint32_t nbytes)
{
	if (nbytes == 0) {
		return;
	}

	// trash everything if nbytes is big
	if (nbytes >= D_CACHE_SIZE) {
		for (uint32_t a = KSEG0_BASE; a < KSEG0_BASE + D_CACHE_SIZE; a += D_CACHE_LINESIZE) {
			CACHE_OP(D_INDEX_WRITEBACK_INVALIDATE, a);
		}

		return;
	}

	uint32_t vaddr = KSEG0ADDR(addr);
	uint32_t start = vaddr & ~(D_CACHE_LINESIZE - 1); // align down to cache line size
	uint32_t end = (vaddr + nbytes + D_CACHE_LINESIZE - 1) & ~(D_CACHE_LINESIZE - 1); // align up to cache line size

	// FIXME: invalidate + writeback always, may not be optimal...
	for (uint32_t a = start; a < end; a += D_CACHE_LINESIZE) {
		CACHE_OP(D_HIT_WRITEBACK_INVALIDATE, a);
	}
}

void InvalidateICache(void *addr, uint32_t nbytes)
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

static alignas(16) uint32_t PIF_Init[] = {
	0xFF010401, 0, // controller 1
	0, 0,          // controller 2
	0, 0,          // controller 3
	0, 0,          // controller 4
	0xFE000000, 0, // controller end
	0, 0,
	0, 0,
	0, 1,          // end with 1 = status register
};

static alignas(16) uint32_t PIF_JoyState[16];

static alignas(16) uint32_t ISSOU[8];

#define CB_COUNT 2
#define CB_MAX_CMD_COUNT 8192
static alignas(16) union RSPCommand g_CommandBuffers[CB_COUNT][CB_MAX_CMD_COUNT];
static struct CommandAllocator g_CommandAllocators[CB_COUNT];

// TODO: tmp code
static alignas(16) union RSPCommand g_RspTestCb[512];
static struct CommandAllocator g_RspTestAlloc;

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

	InvalidateICache(start, ivt_size);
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

// DRAM->MEM
void RSP_DMARead(void* start, void* end, uint32_t dst)
{
	uint32_t len = ((uintptr_t)end - (uintptr_t)start - 1);
	// all these: lowest 3 bits always 0
	*SP_DMA_SPADDR = dst & 0x1ff8;
	*SP_DMA_RAMADDR = PHYSADDR(start) & ~7;
	*SP_DMA_RDLEN = len & 0x1ff8;
}

// MEM->DRAM
void DMASPWrite(void* start, void* end, uint32_t src)
{
    uint32_t len = ((uintptr_t)end - (uintptr_t)start - 1);
    // all these: lowest 3 bits always 0
    *SP_DMA_SPADDR = src & 0x1ff8;
    *SP_DMA_RAMADDR = PHYSADDR(start) & ~7;
    *SP_DMA_WRLEN = len & 0x1ff8;
}

void RSP_DMAFull(void)
{
	while (*SP_DMA_FULL) {}
}

void RSP_DMABusy(void)
{
	while (*SP_DMA_BUSY) {}
}

void RSP_DMAIdle(void)
{
	while (*SP_STATUS & (RSP_BSY | RSP_FUL)) {}
}

void RSP_SetPC(uint32_t start)
{
	*SP_PC = start & 0xffc; // lowest 2 bits always 0
}

void RSP_Start(void)
{
	*SP_STATUS = CLR_HLT | CLR_BRK | CLR_INT | CLR_STP | CLR_IOB;
}

// TODO: this belongs on the RSP
void Transform(const Mat4x4f mat, const Vec4f* vb, Vec4f* vbOut, int numVert)
{
	for (int i = 0; i < numVert; i++) {
		Vec4f_Transform(vb[i], mat, vbOut[i]);
	}
}

// Sutherland-Hodgman clipping
// TODO: this belongs on the RSP

#define NUM_PLANES 6
#define MAX_CLIP_VERTS (3 + NUM_PLANES)

float PlaneDistance(const Vec4f v, int plane)
{
	switch (plane) {
	case 0: return  v[0] + v[3]; // left:   x >= -w
	case 1: return -v[0] + v[3]; // right:  x <=  w
	case 2: return  v[1] + v[3]; // bottom: y >= -w
	case 3: return -v[1] + v[3]; // top:    y <=  w
	case 4: return  v[2];        // near:   z >=  0
	case 5: return -v[2] + v[3]; // far:    z <=  w
	default: return 0.0f;
	}
}

uint8_t OutCode(const Vec4f v)
{
	uint8_t c = 0;

	for (int i = 0; i < NUM_PLANES; i++) {
		c |= (uint8_t)((PlaneDistance(v, i) < 0.0f) << i);
	}

	return c;
}

int ClipPolygonAgainstPlane(Vec4f* in, int inCount, int plane, Vec4f* out)
{
	if (inCount == 0) {
		return 0;
	}

	int outCount = 0;
	const float* prev = in[inCount - 1];
	float prevDist = PlaneDistance(prev, plane);
	int prevInside = (prevDist >= 0.0f);

	for (int i = 0; i < inCount; i++) {
		const float* curr = in[i];
		float currDist = PlaneDistance(curr, plane);
		int currInside = (currDist >= 0.0f);

		if (currInside) {
			if (!prevInside) {
				float t = currDist / (currDist - prevDist);
				// assert outcout < MAX_CLIP_VERTS ?
				Vec4f_Lerp(curr, prev, t, out[outCount++]);
			}

			// assert outcout < MAX_CLIP_VERTS ?
			Vec4f_Copy(curr, out[outCount++]);
		} else if (prevInside) {
			float t = prevDist / (prevDist - currDist);
			// assert outcout < MAX_CLIP_VERTS ?
			Vec4f_Lerp(prev, curr, t, out[outCount++]);
		}

		prev = curr;
		prevDist = currDist;
		prevInside = currInside;
	}

	return outCount;
}

float DetXYW(const Vec4f a, const Vec4f b, const Vec4f c)
{
	return    a[0] * (b[1] * c[3] - c[1] * b[3])
		- a[1] * (b[0] * c[3] - c[0] * b[3])
		+ a[3] * (b[0] * c[1] - c[0] * b[1]);
}

void Triangle(struct CommandAllocator* allocator, const Vec4f* cs, uint8_t r, uint8_t g, uint8_t b)
{
	// trivial accept/reject via outcodes (Cohen-Sutherland)
	uint8_t c0 = OutCode(cs[0]);
	uint8_t c1 = OutCode(cs[1]);
	uint8_t c2 = OutCode(cs[2]);

	// all vertices are outside at least one shared plane (trivial reject)
	if (c0 & c1 & c2) {
		return;
	}

	// if this is true, all vertices are inside all 6 planes (trivial accept)
	uint8_t orCode = c0 | c1 | c2;

	// CCW backface culling
	if (DetXYW(cs[0], cs[1], cs[2]) <= 0.0f) {
		return;
	}

	// clipping
	Vec4f bufA[MAX_CLIP_VERTS];
	Vec4f bufB[MAX_CLIP_VERTS];

	for (int i = 0; i < 3; i++) {
		Vec4f_Copy(cs[i], bufA[i]);
	}

	int count = 3;
	Vec4f* src = bufA;
	Vec4f* dst = bufB;

	for (int plane = 0; plane < NUM_PLANES && orCode; plane++) {
		if (!(orCode & (1 << plane))) {
			continue;
		}

		count = ClipPolygonAgainstPlane(src, count, plane, dst);

		if (count < 3) {
			return;
		}

		Vec4f* tmp = src;
		src = dst;
		dst = tmp;
	}

	struct Vec2f screen[MAX_CLIP_VERTS];
	for (int i = 0; i < count; i++) {
		if (src[i][3] <= 1e-6f) {
			return;
		}

		// clip -> ndc
		float invW = 1.0f / src[i][3];
		float ndcX = src[i][0] * invW;
		float ndcY = src[i][1] * invW;
		// float ndcZ = src[i][2] * invW; // [0, 1]

		// ndc -> screen space
		screen[i].x = (ndcX *  0.5f + 0.5f) * SCREEN_W;
		screen[i].y = (ndcY * -0.5f + 0.5f) * SCREEN_H; // flip y
	}

	// emit triangle fan
	int triCount = count - 2;
	union RSPCommand* cmd = CommandAllocator_Allocate(allocator, 1 + 4 * triCount);
	RDP_SetPrimColor(&cmd[0], 0, 0, r, g, b, 255);

	for (int i = 0; i < triCount; i++) {
		RDP_FillTriangle(&cmd[1 + 4 * i], screen[0], screen[i + 1], screen[i + 2]);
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

	{
		enable_interrupts();
		*MI_MASK = (1<<11) | (1<<7) | (1<<3) | (1<<1); // enable DP full sync, VI, SP, SI interrupts
							       // FIXME: use some defines...
	}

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

	static const uint8_t cubeColors[6][3] = {
		{ 229, 51, 51},
		{ 51, 204, 76 },
		{ 51, 102, 229},
		{ 229, 178, 51 },
		{ 178, 76, 229},
		{ 51, 204, 204 },
	};

	static Vec4f cubeCS[36] = {0};

	struct Camera camera;
	Camera_Init(&camera);

	Mat4x4f_Identity(model);
	Mat4x4f rotX, rotY;
	float theta = 0.5f;

	CommandAllocator_Init(&g_CommandAllocators[0], g_CommandBuffers[0], CB_MAX_CMD_COUNT);
	CommandAllocator_Init(&g_CommandAllocators[1], g_CommandBuffers[1], CB_MAX_CMD_COUNT);

	// RSP test
	{
		CommandAllocator_Init(&g_RspTestAlloc, g_RspTestCb, 512);
		struct RSPTask* testTask = CommandAllocator_AllocTail(&g_RspTestAlloc, sizeof(struct RSPTask), 16);
		struct Mat4x4s* testMat = CommandAllocator_AllocTail(&g_RspTestAlloc, sizeof(struct Mat4x4s), 16);

		Mat4x4f2s(projection, testMat);

		InvalidateDCache(testMat, sizeof(struct Mat4x4s));

		union RSPCommand* nextCmd = CommandAllocator_Allocate(&g_RspTestAlloc, 28);
		// dummy RDP passthrough cmds, expected rsp debug values: s3=2, s4=1c, s5=7331, s6=1337
		memset(&nextCmd[0], 1, 28 * sizeof(union RSPCommand));
		InvalidateDCache(nextCmd, 28 * sizeof(union RSPCommand));

		// bug: if we invalidate d-cache after writing via KSEG1, it seems to keep memset values...
		RSP_SetMatrix(&nextCmd[0], PHYSADDR(testMat));
		RSP_SetVertexBuffer(&nextCmd[1], 0);
		RSP_Noop(&nextCmd[27]);

		testTask->cmdBufferAddr = g_RspTestAlloc.arena;
		testTask->cmbBufferSize =  (g_RspTestAlloc.next - g_RspTestAlloc.arena) * sizeof(union RSPCommand);
		testTask->pad[0] = 0xdead;
		testTask->pad[1] = 0xbeef;

		InvalidateDCache(testTask, sizeof(struct RSPTask));

		extern uint8_t rsp_test_code_start[], rsp_test_code_end[];
		extern uint8_t rsp_test_data_start[], rsp_test_data_end[];
		RSP_DMARead(rsp_test_code_start, rsp_test_code_end, IMEM_BASE);
		RSP_DMAIdle();
		RSP_DMARead(rsp_test_data_start, rsp_test_data_end, DMEM_BASE);
		RSP_DMAIdle();
		RSP_DMARead(rsp_test_data_start, rsp_test_data_end, DMEM_BASE);
		RSP_DMAIdle();

		RSP_DMARead(testTask, testTask+1, DMEM_BASE);
		RSP_DMAIdle();

		RSP_SetPC(0);
		RSP_Start();
	}

	for (;;) {
		poll_joypad();

		{
			theta += 0.01f;
			Mat4x4f_RotationX(0.3f, rotX);
			Mat4x4f_RotationY(0.5f + theta, rotY);
			Mat4x4f_Multiply(rotY, rotX, model);
		}

		{
			if (buttonsHeld.c_up) {
				camera.pitch += 0.01f;
			}
			if (buttonsHeld.c_down) {
				camera.pitch -= 0.01f;
			}
			if (buttonsHeld.c_left) {
				camera.yaw += 0.01f;
			}
			if (buttonsHeld.c_right) {
				camera.yaw -= 0.01f;
			}

			if (camera.pitch > (LINALG_PIDIV2-1e-6f)) {
				camera.pitch = (LINALG_PIDIV2-1e-6f);
			} else if (camera.pitch < (-LINALG_PIDIV2+1e-6f)) {
				camera.pitch = (-LINALG_PIDIV2+1e-6f);
			}

			float sy, cy;
			Scalar_SinCos(camera.yaw, &sy, &cy);
			float forwardX = sy;
			float forwardZ = cy;
			float rightX = -cy;
			float rightZ = sy;

			if (buttonsHeld.d_up) {
				camera.position[0] += forwardX * 0.1f;
				camera.position[2] += forwardZ * 0.1f;
			}
			else if (buttonsHeld.d_down) {
				camera.position[0] -= forwardX * 0.1f;
				camera.position[2] -= forwardZ * 0.1f;
			}
			if (buttonsHeld.d_right) {
				camera.position[0] += rightX * 0.1f;
				camera.position[2] += rightZ * 0.1f;
			}
			else if (buttonsHeld.d_left) {
				camera.position[0] -= rightX * 0.1f;
				camera.position[2] -= rightZ * 0.1f;
			}
			if (buttonsHeld.a) {
				camera.position[1] += 0.1f;
			}
			else if (buttonsHeld.b) {
				camera.position[1] -= 0.1f;
			}


			Camera_LookAt(&camera, view);

			Mat4x4f_Multiply(view, projection, vp);
			Mat4x4f_Multiply(model, vp, mvp);
			Transform(mvp, cube, cubeCS, 36);
		}

		// allocate some RDP commands
		{
			void* colorImage = Swapchain_NextImage(&backBufferIdx);
			struct CommandAllocator* allocator = &g_CommandAllocators[backBufferIdx];

			CommandAllocator_Reset(allocator);
			union RSPCommand* nextCmd = CommandAllocator_Allocate(allocator, 8);

			RDP_SetScissor(&nextCmd[0], 0, 0, SCREEN_W, SCREEN_H);
			RDP_SetOtherModes(&nextCmd[1], OTHER_MODES_CYCLE_TYPE_FILL);
			RDP_SetColorImage(&nextCmd[2], 0, 2, 320, PHYSADDR(colorImage));
			RDP_SetFillColor(&nextCmd[3], 0xff, 0x00, 0xff, 0);
			RDP_FillRectangle(&nextCmd[4], 0, 0, SCREEN_W - 1, SCREEN_H - 1);
			RDP_SyncPipe(&nextCmd[5]);
			RDP_SetOtherModes(&nextCmd[6], OTHER_MODES_CYCLE_TYPE_1_CYCLE | OTHER_MODES_RGB_DITHER_SEL_NO_DITHER | OTHER_MODES_ALPHA_DITHER_SEL_NO_DITHER);
			RDP_SetCombineMode1Cycle(&nextCmd[7], COMBINER_RGB_A_ZERO,   COMBINER_RGB_B_ZERO,   COMBINER_RGB_C_ZERO,   COMBINER_RGB_D_PRIMITIVE,
												  COMBINER_ALPHA_A_ZERO, COMBINER_ALPHA_B_ZERO, COMBINER_ALPHA_C_ZERO, COMBINER_ALPHA_D_PRIMITIVE);

			for (int i = 0; i < 12; i++) {
				int c = (i>>1);
				Triangle(allocator, &cubeCS[i*3], cubeColors[c][0], cubeColors[c][1], cubeColors[c][2]);
			}

			nextCmd = CommandAllocator_Allocate(allocator, 1);
			RDP_SyncFull(&nextCmd[0]);

			Swapchain_Present();
			*DPC_START = PHYSADDR(allocator->arena);
			*DPC_END = PHYSADDR(allocator->next);
		}
	}
}
