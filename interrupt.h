#pragma once

#ifndef __ASSEMBLER__

typedef void (*InterruptCallback)(void);

void DPHandler(void);
void VIHandler(void);

void RegisterDPCallback(InterruptCallback cb);
void RegisterVICallback(InterruptCallback cb);

#endif
