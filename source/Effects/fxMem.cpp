#include "fxMem.h"
#include "../RwStuff/MemoryMgr.h"

#include <string.h>

FxMemoryPool_c::FxMemoryPool_c()
{
}

FxMemoryPool_c::~FxMemoryPool_c()
{
}

bool8 FxMemoryPool_c::Init()
{
    // This build's pool is 1 MB, where Android's is 512 KB.
    m_size = FX_MEM_POOL_SIZE;
    m_currByte = 0;

    m_pMem = (uint8 *)CMemoryMgr::Malloc(m_size, 0);

    if (m_pMem == NULL)
        return false;

    memset(m_pMem, 0, m_size);

    return true;
}

void FxMemoryPool_c::Exit()
{
    if (m_pMem)
        CMemoryMgr::Free(m_pMem);
}

void FxMemoryPool_c::Reset()
{
    m_currByte = 0;
}

uint8 *FxMemoryPool_c::GetMem(s_native numBytes, int32 alignment)
{
    int32 rem = m_currByte % alignment;
    if (rem > 0)
        m_currByte += alignment - rem;

    uint8 *pMem = &m_pMem[m_currByte];
    m_currByte += (uint32)numBytes;

    return pMem;
}

// Android's is empty. This build shrinks the pool to what's been used.
void FxMemoryPool_c::Optimise()
{
#if defined(GTA_PORT)
    // The ports leave the pool as it is, as Android's empty Optimise does (#4660): the blueprints loaded into it point
    // into it, and PC's heap shrinks a block in place where a C library's realloc may move it (glibc under qemu-user
    // does, as macOS's malloc can when the size drops to a smaller size class), which left every pointer dangling
#else
    m_pMem = (uint8 *)CMemoryMgr::Realloc(m_pMem, m_currByte, 0);
    m_size = m_currByte;
#endif
}
