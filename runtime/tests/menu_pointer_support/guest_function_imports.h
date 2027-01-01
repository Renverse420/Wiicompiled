#pragma once

#include "abi_bridge.h"

// The game's own function at this address.
void CallTheGame(uint32_t address, CpuContext* ctx);

#define MKW_GUEST_NEXT(pal) [](CpuContext* ctx) { CallTheGame(0x##pal##u, ctx); }
