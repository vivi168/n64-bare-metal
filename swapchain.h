#pragma once

#include <stdint.h>

// for simplicity's sake, hardcoded double buffering
#define FB_COUNT 2
#define SCREEN_W 320
#define SCREEN_H 240

// TODO: move these to a more generic header
// https://docs.kernel.org/process/volatile-considered-harmful.html
// optimization barrier, so we can avoid volatile
#define barrier() asm volatile("" ::: "memory")
#define READ_ONCE(var) (*((volatile typeof(var) *)(&(var))))
#define WRITE_ONCE(var, val) (*((volatile typeof(val) *)(&(var))) = (val))

void Swapchain_Init(void);
void* Swapchain_AcquireNextImage(uint32_t* backBufferIdx);
void Swapchain_Present(void);

