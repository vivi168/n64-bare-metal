#include <stdint.h>

#include "interrupt.h"

extern uint32_t vi_count;
extern uint32_t dp_count;

void vi_callback(void)
{
	vi_count++;
}

void dp_callback(void)
{
	dp_count++;
}
