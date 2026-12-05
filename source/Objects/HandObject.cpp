#include "HandObject.h"
#include <rphanim.h>
#include "../Animation/AnimManagerData.h"
#include "../Animation/RpAnimBlend.h"
#include "../ModelInfo/BaseModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Peds/Ped.h"
#include "../RwStuff/TxdStore.h"
#include "../RwStuff/handy.h"
#include "../Vehicles/handlingMgr.h"

CHandObject::CHandObject(int32 modelId, CPed *pPed, bool bLeft)
{
    RpClump *pClump = (RpClump *)pPed->GetRwObject();

    RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump(pClump);

    m_pOwner = pPed;
    pPed->UpdateRpHAnim();

    if (bLeft)
        m_boneIndex = RpHAnimIDGetIndex(pHierarchy, BONETAG_L_FOREARM);
    else
        m_boneIndex = RpHAnimIDGetIndex(pHierarchy, BONETAG_R_FOREARM);

    SetModelIndex(modelId);

    RpAnimBlendClumpInit((RpClump *)m_pRwObject);

    RwTexDictionary *pTxd = CTxdStore::GetTxd(CModelInfo::GetModelInfo(pPed->GetModelIndex())->GetTexDictionary());
    m_pTexture =
        RwTexDictionaryFindHashNamedTexture(pTxd, CModelInfo::GetModelInfo(pPed->GetModelIndex())->GetHashKey());
    if (m_pTexture == NULL)
        m_pTexture = GetFirstTexture(pTxd);

    SetStatus(STATUS_SIMPLE);
    SetUsesCollision(false);
    m_nFlags.bStreamingDontDelete = true;
    m_nFlags.bLightObject = true;
    ObjectCreatedBy = GAME_OBJECT;
    SetIsStatic(false);

    CModelInfo::GetModelInfo(modelId)->SetAlpha(255);

    m_firstFrame = true;
}

void CHandObject::ProcessControl()
{
    RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)m_pOwner->GetRwObject());

    RwMatrix *pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[m_boneIndex];
    GetMatrix() = pMatrix;

    SetIsInSafePosition(true);
    RemoveAndAdd();
}

void CHandObject::PreRender()
{
    RpClump *pClump = (RpClump *)m_pOwner->GetRwObject();
    RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump(pClump);

    m_pOwner->UpdateRpHAnim();
    m_pOwner->m_nFlags.bDontUpdateHierarchy = true;

    RwMatrix *pMatrix = &RpHAnimHierarchyGetMatrixArray(pHierarchy)[m_boneIndex];
    GetMatrix() = pMatrix;

    int32 index = m_boneIndex + 1;
    pMatrix++;

    if (m_firstFrame)
    {
        m_firstFrame = false;
    }
    else
    {
        int32 stackDepth = 0;
        do
        {
            RwV3d zeroScale = {0.0f, 0.0f, 0.0f};
            pMatrix->at = zeroScale;
            pMatrix->up = zeroScale;
            pMatrix->right = zeroScale;

            if (pHierarchy->pNodeInfo[index].flags & rpHANIMPUSHPARENTMATRIX)
                stackDepth++;
            else if (pHierarchy->pNodeInfo[index].flags & rpHANIMPOPPARENTMATRIX)
                stackDepth--;

            index++;
            pMatrix++;
        } while (stackDepth >= 0);
    }

    m_lightingFromCollision = m_pOwner->m_lightingFromCollision;

    UpdateRwMatrix();
    UpdateRwFrame();
    UpdateRpHAnim();
}

void CHandObject::Render()
{
    RpAtomic *pAtomic = GetFirstAtomic((RpClump *)m_pRwObject);
    RpGeometry *pGeometry = RpAtomicGetGeometry(pAtomic);
    RpMaterial *pMaterial = RpGeometryGetMaterial(pGeometry, 0);

    RpMaterialSetTexture(pMaterial, m_pTexture);

    CObject::Render();
}
