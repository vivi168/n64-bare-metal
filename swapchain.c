#include "n64.h"
#include "interrupt.h"
#include "swapchain.h"

enum FrameBufferStates
{
    FB_RETIRED,
    FB_PENDING, // present issued, awaiting render
    FB_QUEUED, // work done, queued for display
    FB_DISPLAYED,
};

static _Alignas(64) uint16_t g_FrameBufferPixels[FB_COUNT][SCREEN_W*SCREEN_H];

struct FrameBuffer
{
	uint16_t* pixels;
	enum FrameBufferStates state;
};

static struct
{
	struct FrameBuffer frameBuffers[FB_COUNT];
	uint32_t backBufferIdx;
	uint32_t frontBufferIdx;
	uint32_t nextBufferIdx;
} g_Swapchain;

static void InitVI(void)
{
	uint32_t status =
		VI_CTL_PIXEL_ADVANCE_DEFAULT |
		VI_CTL_AA_MODE_REPLICATE |
		VI_CTL_DIVOT |
		VI_CTL_GAMMA |
		VI_CTL_GAMMA_DITHER |
		VI_CTL_TYPE_16BPP;

	*VI_STATUS = status;
	*VI_ORIGIN = PHYSADDR(g_Swapchain.frameBuffers[g_Swapchain.frontBufferIdx].pixels);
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
	*VI_X_SCALE = 513; // X_SCALE=0.5 (2.10 format) // 512+1 VI NTSC bug workaround when AA_MODE == REPLICATE, X_SCALE <= 512, H_START < 128
	*VI_Y_SCALE = 1024; // Y_SCALE=1 (2.10 format)
}

extern uint32_t vi_count;
extern uint32_t dp_count;

static void DPCallback(void)
{
	dp_count++;

	if (g_Swapchain.frameBuffers[g_Swapchain.backBufferIdx].state == FB_PENDING) {
		g_Swapchain.frameBuffers[g_Swapchain.backBufferIdx].state = FB_QUEUED;
	}
}

static void VICallback(void)
{
	vi_count++;

	if (g_Swapchain.frameBuffers[g_Swapchain.backBufferIdx].state == FB_QUEUED) {
		g_Swapchain.frameBuffers[g_Swapchain.frontBufferIdx].state = FB_RETIRED;
		g_Swapchain.backBufferIdx ^= 1;
		g_Swapchain.frontBufferIdx ^= 1;
		g_Swapchain.frameBuffers[g_Swapchain.frontBufferIdx].state = FB_DISPLAYED;

		*VI_ORIGIN = PHYSADDR(g_Swapchain.frameBuffers[g_Swapchain.frontBufferIdx].pixels);
	}
}

void Swapchain_Init(void)
{
	g_Swapchain.frameBuffers[0].pixels = g_FrameBufferPixels[0];
	g_Swapchain.frameBuffers[1].pixels = g_FrameBufferPixels[1];

	g_Swapchain.backBufferIdx = 1;
	g_Swapchain.frontBufferIdx = 0;
	g_Swapchain.nextBufferIdx = g_Swapchain.backBufferIdx;

	g_Swapchain.frameBuffers[g_Swapchain.backBufferIdx].state = FB_RETIRED;
	g_Swapchain.frameBuffers[g_Swapchain.frontBufferIdx].state = FB_DISPLAYED;

	InitVI();

	RegisterDPCallback(DPCallback);
	RegisterVICallback(VICallback);
}

void* Swapchain_NextImage(uint32_t* bufferIdx)
{
	*bufferIdx = g_Swapchain.nextBufferIdx;
	return (void*)g_Swapchain.frameBuffers[g_Swapchain.nextBufferIdx].pixels;
}

// Doesn't present by itself. schedule a buffer to be presented once the RDP work on it is done.
void Swapchain_Present(void)
{
	// wait until swap buffer has actually occured so it's safe to render to target
	while (g_Swapchain.frameBuffers[g_Swapchain.nextBufferIdx].state != FB_RETIRED) {
		barrier();
	}

	g_Swapchain.frameBuffers[g_Swapchain.nextBufferIdx].state = FB_PENDING;
	g_Swapchain.nextBufferIdx ^= 1;

	// later submit queue from here?
}
