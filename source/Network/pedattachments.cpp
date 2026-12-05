#include "pedattachments.h"
#include "playerpool.h"
#include "remoteplayer.h"
#include "objectpool.h"
#include "objectmaterial.h"
#include "netutil.h"

#include "../Core/World.h"
#include "../Core/Pools.h"
#include "../Animation/AnimBlendClumpData.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Objects/Object.h"
#include "../Peds/PlayerPed.h"
#include "../RwStuff/handy.h"

#include <rphanim.h>
#include <string.h>

struct NetPedAttachment
{
    NET_ATTACHED_OBJECT info;
    NetObject *pNet;  // the object, with the material colours for objectmaterial.cpp
    int32 iPedRef;  // sa-mp keeps accessories on the ped, they die with it
};

static NetPedAttachment *s_pAttachments[MAX_PLAYERS][MAX_PLAYER_ATTACHED_OBJECTS];
static int s_iHighestPlayer = -1;

static CPed *GetPlayerPed(WORD wPlayerID)
{
    CPlayerPool *pPlayerPool = pNetGame ? pNetGame->GetPlayerPool() : nullptr;
    if (!pPlayerPool)
        return nullptr;
    if (wPlayerID == pPlayerPool->GetLocalPlayerID())
        return NetGetLocalPed();
    CRemotePlayer *pRemote = pPlayerPool->GetAt(wPlayerID);
    return pRemote ? pRemote->GetPlayerPed() : nullptr;
}

static void DestroyAttachment(NetPedAttachment *pAttach)
{
    NetObject *pNet = pAttach->pNet;
    for (int i = 0; i < MAX_OBJECT_MATERIALS; i++)
        NetObjectMaterialRelease(pNet, &pNet->Materials[i]);
    if (CObject *pObject = pNet->pObject)
    {
        CWorld::Remove(pObject);
        CWorld::RemoveReferencesToDeletedObject(pObject);
        delete pObject;
    }
    delete pNet;
    delete pAttach;
}

void NetPlayerRemoveAttachedObject(WORD wPlayerID, int iIndex)
{
    if (wPlayerID >= MAX_PLAYERS || iIndex < 0 || iIndex >= MAX_PLAYER_ATTACHED_OBJECTS)
        return;
    if (NetPedAttachment *pAttach = s_pAttachments[wPlayerID][iIndex])
    {
        DestroyAttachment(pAttach);
        s_pAttachments[wPlayerID][iIndex] = nullptr;
    }
}

void NetPlayerRemoveAllAttachedObjects(WORD wPlayerID)
{
    for (int i = 0; i < MAX_PLAYER_ATTACHED_OBJECTS; i++)
        NetPlayerRemoveAttachedObject(wPlayerID, i);
}

void NetRemoveAllAttachedObjects()
{
    for (int p = 0; p <= s_iHighestPlayer; p++)
        NetPlayerRemoveAllAttachedObjects((WORD)p);
    s_iHighestPlayer = -1;
}

// as sa-mp's CPed::AddAccessory
void NetPlayerAttachObject(WORD wPlayerID, int iIndex, const NET_ATTACHED_OBJECT *pInfo)
{
    if (wPlayerID >= MAX_PLAYERS || iIndex < 0 || iIndex >= MAX_PLAYER_ATTACHED_OBJECTS)
        return;
    if (pInfo->iBone <= 0 || pInfo->iBone > 18)
        return;
    CPed *pPed = GetPlayerPed(wPlayerID);
    if (!pPed || !pPed->m_pRwObject)
        return;
    NetPlayerRemoveAttachedObject(wPlayerID, iIndex);

    // sa-mp falls back to 18631 (a question mark) for models it can't create
    int iModel = pInfo->iModel;
    if (iModel < 0 || iModel >= 20000 || !CModelInfo::GetModelInfo(iModel))
        iModel = 18631;
    if (!NetLoadModel(iModel))
        return;

    // as sa-mp's object constructor with draw distance 200, which goes on an object model
    CBaseModelInfo *pModel = CModelInfo::GetModelInfo(iModel);
    uint8 modelType = pModel->GetModelType();
    if (modelType == MI_TYPE_ATOMIC || modelType == MI_TYPE_TIME || modelType == MI_TYPE_LOD)
        pModel->SetLodDistance(200.0f);
    CObject *pObject = CObject::Create(iModel, false);
    if (!pObject)
        return;
    pObject->ObjectCreatedBy = MISSION_OBJECT;
    pObject->SetPosition(pPed->GetPosition());
    pObject->UpdateRwMatrix();
    pObject->UpdateRwFrame();
    pObject->SetUsesCollision(false);
    CWorld::Add(pObject);

    NetPedAttachment *pAttach = new NetPedAttachment;
    pAttach->info = *pInfo;
    pAttach->info.iModel = iModel;
    pAttach->iPedRef = CPools::GetPedRef(pPed);
    pAttach->pNet = new NetObject;
    memset(pAttach->pNet, 0, sizeof(NetObject));
    pAttach->pNet->pObject = pObject;
    pAttach->pNet->iModel = iModel;
    pAttach->pNet->wAttachedVehicleID = INVALID_VEHICLE_ID;
    pAttach->pNet->wAttachedObjectID = INVALID_OBJECT_ID;
    // material colours on material 0 and 1, as SetObjectMaterial(-1, index, 0, 0, colour)
    for (int i = 0; i < 2; i++)
    {
        DWORD dwColor = i ? pInfo->dwMaterialColor2 : pInfo->dwMaterialColor1;
        if (!dwColor)
            continue;
        NetObjectMaterial *pMat = &pAttach->pNet->Materials[i];
        pMat->byteType = 1;
        pMat->iModel = -1;
        pMat->dwColor = dwColor;
        NetObjectMaterialApply(pAttach->pNet, pMat);
    }
    s_pAttachments[wPlayerID][iIndex] = pAttach;
    if (wPlayerID > s_iHighestPlayer)
        s_iHighestPlayer = wPlayerID;
}

static void PlaceOnBone(CPed *pPed, RpHAnimHierarchy *pHierarchy, NetPedAttachment *pAttach)
{
    CObject *pObject = pAttach->pNet->pObject;
    AnimBlendFrameData *pFrame = pPed->m_aPedFrames[pAttach->info.iBone];
    if (!pFrame)
        return;
    int32 index = RpHAnimIDGetIndex(pHierarchy, pFrame->boneTag);
    if (index < 0)
        return;
    RwMatrix mat = RpHAnimHierarchyGetMatrixArray(pHierarchy)[index];

    // offset in bone space, then the rotations (degrees, zero skipped) and the scale before the bone matrix
    RwV3d offset = {pAttach->info.vecOffset.x, pAttach->info.vecOffset.y, pAttach->info.vecOffset.z};
    RwV3d pos;
    RwV3dTransformPoint(&pos, &offset, &mat);
    mat.pos = pos;
    static const RwV3d axes[3] = {{1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}};
    const float rot[3] = {pAttach->info.vecRot.x, pAttach->info.vecRot.y, pAttach->info.vecRot.z};
    for (int axis = 0; axis < 3; axis++)
        if (rot[axis] != 0.0f)
            RwMatrixRotate(&mat, &axes[axis], rot[axis], rwCOMBINEPRECONCAT);
    RwV3d scale = {pAttach->info.vecScale.x, pAttach->info.vecScale.y, pAttach->info.vecScale.z};
    RwMatrixScale(&mat, &scale, rwCOMBINEPRECONCAT);

    CMatrix newMatrix;
    newMatrix.UpdateMatrix(&mat);
    CWorld::Remove(pObject);
    pObject->SetMatrix(newMatrix);
    pObject->UpdateRwFrame();
    CWorld::Add(pObject);
}

// as sa-mp's CPed::ProcessAccessories, run for each player from CPlayerPool::ProcessPlayerPosesAndAccessories
void NetProcessAttachedObjects()
{
    CPlayerPool *pPlayerPool = pNetGame ? pNetGame->GetPlayerPool() : nullptr;
    if (!pPlayerPool)
        return;
    for (int p = 0; p <= s_iHighestPlayer; p++)
    {
        WORD wPlayerID = (WORD)p;
        bool bAny = false;
        for (int i = 0; i < MAX_PLAYER_ATTACHED_OBJECTS; i++)
            if (s_pAttachments[p][i])
                bAny = true;
        if (!bAny)
            continue;
        // a player that left takes its objects with it
        if (wPlayerID != pPlayerPool->GetLocalPlayerID() && !pPlayerPool->GetSlotState(wPlayerID))
        {
            NetPlayerRemoveAllAttachedObjects(wPlayerID);
            continue;
        }
        CPed *pPed = GetPlayerPed(wPlayerID);
        // as sa-mp's CPed::Destroy, a removed or respawned ped deletes the objects it carried
        for (int i = 0; i < MAX_PLAYER_ATTACHED_OBJECTS; i++)
        {
            NetPedAttachment *pAttach = s_pAttachments[p][i];
            if (pAttach && (!pPed || CPools::GetPedRef(pPed) != pAttach->iPedRef))
                NetPlayerRemoveAttachedObject(wPlayerID, i);
        }
        RpHAnimHierarchy *pHierarchy = nullptr;
        if (pPed && pPed->m_pRwObject)
        {
            pPed->UpdateRpHAnim();
            pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)pPed->m_pRwObject);
        }
        for (int i = 0; i < MAX_PLAYER_ATTACHED_OBJECTS; i++)
        {
            NetPedAttachment *pAttach = s_pAttachments[p][i];
            if (!pAttach || !pAttach->pNet->pObject)
                continue;
            if (!pHierarchy)
            {
                // sa-mp parks them at the origin while the ped has no model
                CObject *pObject = pAttach->pNet->pObject;
                CWorld::Remove(pObject);
                pObject->SetPosition(CVector(0.0f, 0.0f, 0.0f));
                pObject->UpdateRwMatrix();
                pObject->UpdateRwFrame();
                CWorld::Add(pObject);
                continue;
            }
            PlaceOnBone(pPed, pHierarchy, pAttach);
        }
    }
}

NET_ATTACHED_OBJECT *NetGetLocalAttachedObject(int iIndex, CObject **ppObject, CMatrix *pBoneMatrix)
{
    CPlayerPool *pPlayerPool = pNetGame ? pNetGame->GetPlayerPool() : nullptr;
    if (!pPlayerPool || iIndex < 0 || iIndex >= MAX_PLAYER_ATTACHED_OBJECTS)
        return nullptr;
    WORD wPlayerID = pPlayerPool->GetLocalPlayerID();
    if (wPlayerID >= MAX_PLAYERS)
        return nullptr;
    NetPedAttachment *pAttach = s_pAttachments[wPlayerID][iIndex];
    if (!pAttach)
        return nullptr;
    if (ppObject)
        *ppObject = pAttach->pNet->pObject;
    if (pBoneMatrix)
    {
        pBoneMatrix->SetUnity();
        CPed *pPed = GetPlayerPed(wPlayerID);
        RpHAnimHierarchy *pHierarchy = pPed && pPed->m_pRwObject ? GetAnimHierarchyFromSkinClump((RpClump *)pPed->m_pRwObject) : nullptr;
        AnimBlendFrameData *pFrame = pHierarchy ? pPed->m_aPedFrames[pAttach->info.iBone] : nullptr;
        int32 index = pFrame ? RpHAnimIDGetIndex(pHierarchy, pFrame->boneTag) : -1;
        if (index >= 0)
        {
            RwMatrix mat = RpHAnimHierarchyGetMatrixArray(pHierarchy)[index];
            pBoneMatrix->UpdateMatrix(&mat);
        }
    }
    return &pAttach->info;
}
