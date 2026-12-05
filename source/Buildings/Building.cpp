#include "Building.h"
#include "../Core/Pools.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/BaseModelInfo.h"
#include "../Renderer/Streaming.h"
#include "../Vehicles/handlingMgr.h"

CBuilding::CBuilding()
{
    SetTypeBuilding();
    SetUsesCollision(true);
}

void *CBuilding::operator new(size_t nSize)
{
    return CPools::GetBuildingPool().New();
}

void CBuilding::operator delete(void *pVoid)
{
    CPools::GetBuildingPool().Delete((CBuilding *)pVoid);
}

void CBuilding::ReplaceWithNewModel(int32 index)
{
    DeleteRwObject();

    if (CModelInfo::GetModelInfo(m_nModelIndex)->GetNumRefs() == 0)
        CStreaming::RemoveModel(m_nModelIndex);

    m_nModelIndex = index;
}

bool IsBuildingPointerValid(CBuilding *pBuilding)
{
    if (pBuilding == NULL)
        return false;
    if (CPools::GetBuildingPool().IsValidPtr(pBuilding))
        return true;
    return false;
}

void CAnimatedBuilding::PreRender()
{
    if (m_pRwObject)
    {
        CEntity::PreRender();

        UpdateRwFrame();
        UpdateRpHAnim();
    }
}
