#include <stdint.h>

#include "interrupt.h"

static InterruptCallback g_DPCallback;
static InterruptCallback g_VICallback;

void DPHandler(void)
{
	g_DPCallback();
}

void VIHandler(void)
{
	g_VICallback();
}

void RegisterDPCallback(InterruptCallback cb)
{
	g_DPCallback = cb;
}

void RegisterVICallback(InterruptCallback cb)
{
	g_VICallback = cb;
}
