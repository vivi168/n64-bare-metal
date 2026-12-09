#pragma once

#include <stdint.h>

struct Vec2u {
	float x;
	float y;
};

struct Vec2f {
	float x;
	float y;
};

// TODO
struct CommandAllocator {
	uint32_t* arena;
	uint32_t* next;
	uint32_t capacity;
};

#define SET_SCISSOR_INTERLACED (1 << 25)
#define SET_SCISSOR_KEEP_ODD   (1 << 24)

#define SET_OTHER_MODE_CYCLE_2    ((uint64_t)1 << 52)
#define SET_OTHER_MODE_CYCLE_COPY ((uint64_t)2 << 52)
#define SET_OTHER_MODE_CYCLE_FILL ((uint64_t)3 << 52)

void RDP_FillTriangle(uint32_t* cmd_list_dest, struct Vec2f v1, struct Vec2f v2, struct Vec2f v3);
void RDP_SyncFull(uint32_t* cmd_list_dest);
void RDP_SetScissor(uint32_t* cmd_list_dest, uint32_t x, uint32_t y, uint32_t width, uint32_t height, uint32_t flags);
void RDP_SetOtherModes(uint32_t* cmd_list_dest, uint64_t flags);
void RDP_FillRectangle(uint32_t* cmd_list_dest, uint32_t x, uint32_t y, uint32_t width, uint32_t height);
void RDP_SetFillColor(uint32_t* cmd_list_dest, uint8_t r, uint8_t g, uint8_t b);
void RDP_SetColorImage(uint32_t* cmd_list_dest, uint8_t format, uint8_t size, uint16_t width, uint32_t base_addr);
