// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"

// the alignment the effects ask FxMemoryPool_c::GetMem for (their 16-bit arrays ask for 2), and the pool's size
#define FX_MEM_ALIGN 4
#define FX_MEM_POOL_SIZE (1024 * 1024)

class FxMemoryPool_c
{
    uint8 *m_pMem;
    uint32 m_size;
    uint32 m_currByte;
public:
    FxMemoryPool_c();
    ~FxMemoryPool_c();
    bool8 Init();
    void Exit();
    // s_native: the effects' operator news give it a size_t, a 64-bit one in the port
    uint8 *GetMem(s_native numBytes, int32 alignment);
    void Optimise();
    void Reset();
};
