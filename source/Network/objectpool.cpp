#include "objectpool.h"
#include "vehiclepool.h"
#include "netutil.h"
#include "objectmaterial.h"
#include "../Core/World.h"
#include "../Core/Pools.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Objects/Object.h"

#define OBJECT_NO_ROTATION (-1000.0f)

static void PlaceObject(CObject *pObject, const CVector &vecPos, const CVector &vecRot)
{
    // as COMMAND_SET_OBJECT_COORDINATES / COMMAND_SET_OBJECT_ROTATION, rotation in degrees
    CWorld::Remove(pObject);
    pObject->SetPosition(vecPos);
    pObject->SetOrientation(DEGTORAD(vecRot.x), DEGTORAD(vecRot.y), DEGTORAD(vecRot.z));
    pObject->UpdateRwMatrix();
    pObject->UpdateRwFrame();
    CWorld::Add(pObject);
}

CNetObjectPool::CNetObjectPool()
{
    memset(m_Objects, 0, sizeof(m_Objects));
    for (int i = 0; i < MAX_OBJECTS; i++)
    {
        m_bObjectSlotState[i] = false;
        m_Objects[i].wAttachedVehicleID = INVALID_VEHICLE_ID;
        m_Objects[i].wAttachedObjectID = INVALID_OBJECT_ID;
    }
    m_iLastObjectId = 0;
    m_dwLastProcessTick = NetGetTickCount();
}

CNetObjectPool::~CNetObjectPool()
{
    for (int i = 0; i < MAX_OBJECTS; i++)
        Delete((WORD)i);
}

void CNetObjectPool::UpdateLastObjectId()
{
    m_iLastObjectId = 0;
    for (int i = 0; i < MAX_OBJECTS; i++)
        if (m_bObjectSlotState[i])
            m_iLastObjectId = i;
}

bool CNetObjectPool::New(WORD wObjectID, int iModel, CVector vecPos, CVector vecRot, float fDrawDistance)
{
    if (wObjectID >= MAX_OBJECTS)
        return false;
    if (m_bObjectSlotState[wObjectID])
        Delete(wObjectID);
    if (!NetLoadModel(iModel))
        return false;

    // COMMAND_CREATE_OBJECT
    CBaseModelInfo *pModel = CModelInfo::GetModelInfo(iModel);
    pModel->SetAlpha(255);
    // as sa-mp, a non zero draw distance becomes the object model's lod distance
    uint8 modelType = pModel->GetModelType();
    if (fDrawDistance != 0.0f && (modelType == MI_TYPE_ATOMIC || modelType == MI_TYPE_TIME || modelType == MI_TYPE_LOD))
        pModel->SetLodDistance(fDrawDistance);
    CObject *pObject = CObject::Create(iModel, false);
    if (!pObject)
        return false;
    pObject->ObjectCreatedBy = MISSION_OBJECT;
    pObject->SetPosition(vecPos);
    pObject->SetOrientation(DEGTORAD(vecRot.x), DEGTORAD(vecRot.y), DEGTORAD(vecRot.z));
    pObject->UpdateRwMatrix();
    pObject->UpdateRwFrame();
    if (pModel->AsLodAtomicModelInfoPtr())
        pObject->SetupBigBuilding();
    CWorld::Add(pObject);

    NetObject *pNet = &m_Objects[wObjectID];
    memset(pNet, 0, sizeof(NetObject));
    pNet->pObject = pObject;
    pNet->iModel = iModel;
    pNet->fDrawDistance = fDrawDistance;
    pNet->wAttachedVehicleID = INVALID_VEHICLE_ID;
    pNet->wAttachedObjectID = INVALID_OBJECT_ID;
    pNet->vecTargetRot = vecRot;

    m_bObjectSlotState[wObjectID] = true;
    UpdateLastObjectId();
    return true;
}

bool CNetObjectPool::Delete(WORD wObjectID)
{
    if (wObjectID >= MAX_OBJECTS || !m_bObjectSlotState[wObjectID])
        return false;

    NetObject *pNet = &m_Objects[wObjectID];
    for (int i = 0; i < MAX_OBJECT_MATERIALS; i++)
        NetObjectMaterialRelease(pNet, &pNet->Materials[i]);
    CObject *pObject = pNet->pObject;
    if (pObject)
    {
        // COMMAND_DELETE_OBJECT
        if (pObject->m_pAttachToEntity)
            pObject->DettachEntityFromEntity(0.0f, 0.0f, 0.0f, false);
        CWorld::Remove(pObject);
        CWorld::RemoveReferencesToDeletedObject(pObject);
        delete pObject;
    }
    for (int i = 0; i < MAX_OBJECT_MATERIALS; i++)
        delete[] pNet->Materials[i].szText;
    memset(pNet, 0, sizeof(NetObject));
    pNet->wAttachedVehicleID = INVALID_VEHICLE_ID;
    pNet->wAttachedObjectID = INVALID_OBJECT_ID;

    m_bObjectSlotState[wObjectID] = false;
    UpdateLastObjectId();
    return true;
}

WORD CNetObjectPool::FindIDFromGtaPtr(CEntity *pGtaObject)
{
    for (int i = 0; i <= m_iLastObjectId; i++)
        if (m_bObjectSlotState[i] && (CEntity *)m_Objects[i].pObject == pGtaObject)
            return (WORD)i;
    return INVALID_OBJECT_ID;
}

void CNetObjectPool::SetPosition(WORD wObjectID, CVector vecPos)
{
    NetObject *pNet = GetNetObject(wObjectID);
    if (!pNet || !pNet->pObject)
        return;
    // COMMAND_SET_OBJECT_COORDINATES
    pNet->pObject->Teleport(vecPos, false);
}

void CNetObjectPool::SetRotation(WORD wObjectID, CVector vecRot)
{
    NetObject *pNet = GetNetObject(wObjectID);
    if (!pNet || !pNet->pObject)
        return;
    pNet->vecTargetRot = vecRot;
    PlaceObject(pNet->pObject, pNet->pObject->GetPosition(), vecRot);
}

void CNetObjectPool::MoveObject(WORD wObjectID, CVector vecTarget, float fSpeed, CVector vecTargetRot)
{
    NetObject *pNet = GetNetObject(wObjectID);
    if (!pNet || !pNet->pObject || fSpeed <= 0.0f)
        return;

    CVector vecStart = pNet->pObject->GetPosition();
    pNet->fMoveDistance = (vecTarget - vecStart).Magnitude();
    pNet->vecTarget = vecTarget;
    pNet->vecStartRot = pNet->vecTargetRot;
    // -1000 keeps the current rotation
    if (vecTargetRot.x != OBJECT_NO_ROTATION)
        pNet->vecTargetRot.x = vecTargetRot.x;
    if (vecTargetRot.y != OBJECT_NO_ROTATION)
        pNet->vecTargetRot.y = vecTargetRot.y;
    if (vecTargetRot.z != OBJECT_NO_ROTATION)
        pNet->vecTargetRot.z = vecTargetRot.z;
    pNet->fMoveSpeed = fSpeed;
    pNet->dwMoveStartTick = NetGetTickCount();
    pNet->bIsMoving = true;
    m_vecMoveStart[wObjectID] = vecStart;
}

void CNetObjectPool::StopObject(WORD wObjectID)
{
    NetObject *pNet = GetNetObject(wObjectID);
    if (pNet)
        pNet->bIsMoving = false;
}

void CNetObjectPool::AttachToVehicle(WORD wObjectID, WORD wVehicleID, CVector vecOffset, CVector vecRot)
{
    NetObject *pNet = GetNetObject(wObjectID);
    if (!pNet)
        return;
    pNet->wAttachedVehicleID = wVehicleID;
    pNet->wAttachedObjectID = INVALID_OBJECT_ID;
    pNet->vecAttachOffset = vecOffset;
    pNet->vecAttachRot = vecRot;
    ProcessAttachment(pNet);
}

void CNetObjectPool::AttachToObject(WORD wObjectID, WORD wParentID, CVector vecOffset, CVector vecRot, bool bSyncRotation)
{
    NetObject *pNet = GetNetObject(wObjectID);
    if (!pNet)
        return;
    pNet->wAttachedObjectID = wParentID;
    pNet->wAttachedVehicleID = INVALID_VEHICLE_ID;
    pNet->vecAttachOffset = vecOffset;
    pNet->vecAttachRot = vecRot;
    pNet->bSyncRotation = bSyncRotation;
    ProcessAttachment(pNet);
}

void CNetObjectPool::SetMaterial(WORD wObjectID, BYTE byteIndex, int iModel, const char *szTxd, const char *szTexture, DWORD dwColor)
{
    NetObject *pNet = GetNetObject(wObjectID);
    if (!pNet || byteIndex >= MAX_OBJECT_MATERIALS)
        return;
    NetObjectMaterial *pMat = &pNet->Materials[byteIndex];
    NetObjectMaterialRelease(pNet, pMat);
    delete[] pMat->szText;
    pMat->szText = nullptr;
    pMat->byteType = 1;
    pMat->iModel = iModel;
    strncpy(pMat->szTxd, szTxd ? szTxd : "", sizeof(pMat->szTxd) - 1);
    strncpy(pMat->szTexture, szTexture ? szTexture : "", sizeof(pMat->szTexture) - 1);
    pMat->dwColor = dwColor;
    NetObjectMaterialApply(pNet, pMat);
}

void CNetObjectPool::SetMaterialText(WORD wObjectID, BYTE byteIndex, BYTE byteMaterialSize, const char *szFont, BYTE byteFontSize, BYTE byteBold, DWORD dwFontColor, DWORD dwBackgroundColor, BYTE byteAlignment, const char *szText)
{
    NetObject *pNet = GetNetObject(wObjectID);
    if (!pNet || byteIndex >= MAX_OBJECT_MATERIALS)
        return;
    NetObjectMaterial *pMat = &pNet->Materials[byteIndex];
    NetObjectMaterialRelease(pNet, pMat);
    delete[] pMat->szText;
    size_t len = szText ? strlen(szText) : 0;
    pMat->szText = new char[len + 1];
    memcpy(pMat->szText, szText ? szText : "", len + 1);
    pMat->byteType = 2;
    pMat->byteMaterialSize = byteMaterialSize;
    strncpy(pMat->szFont, szFont ? szFont : "", sizeof(pMat->szFont) - 1);
    pMat->byteFontSize = byteFontSize;
    pMat->byteBold = byteBold;
    pMat->dwFontColor = dwFontColor;
    pMat->dwBackgroundColor = dwBackgroundColor;
    pMat->byteAlignment = byteAlignment;
    NetObjectMaterialApply(pNet, pMat);
}

void CNetObjectPool::SetNoCameraCol(WORD wObjectID)
{
    NetObject *pNet = GetNetObject(wObjectID);
    if (!pNet || !pNet->pObject)
        return;
    pNet->bNoCameraCol = true;
    // the camera's collision tests skip objects whose info says CAMERA_DISALLOW_COLLISION
    pNet->ObjectInfo = *pNet->pObject->m_pObjectInfo;
    pNet->ObjectInfo.m_CamAvoidThis = CAMERA_DISALLOW_COLLISION;
    pNet->pObject->m_pObjectInfo = &pNet->ObjectInfo;
}

void CNetObjectPool::ProcessAttachment(NetObject *pNetObject)
{
    CObject *pObject = pNetObject->pObject;
    if (!pObject)
        return;
    if (pObject->m_pAttachToEntity)
    {
        // AttachObjectToObject without SyncRotation: the object keeps its own world rotation while it follows the
        // parent, so the attach rotation is redone against the parent every frame
        if (!pNetObject->bSyncRotation && pNetObject->wAttachedObjectID != INVALID_OBJECT_ID)
        {
            CMatrix world;
            world.ResetOrientation();
            world.Rotate(DEGTORAD(pNetObject->vecAttachRot.x), DEGTORAD(pNetObject->vecAttachRot.y),
                         DEGTORAD(pNetObject->vecAttachRot.z));
            CMatrix parent(pObject->m_pAttachToEntity->GetMatrix());
            parent.SetTranslateOnly(0.0f, 0.0f, 0.0f);
            CMatrix rel = Invert(parent) * world;
            RwMatrix rwRel;
            rel.UpdateRwMatrix(&rwRel);
            RtQuatConvertFromMatrix(&pObject->m_AttachQuat, &rwRel);
            // an identity quat falls back to the tilt, which must then be none
            pObject->m_vecAttachTiltOffset = CVector(0.0f, 0.0f, 0.0f);
        }
        return;
    }

    CEntity *pParent = nullptr;
    if (pNetObject->wAttachedVehicleID != INVALID_VEHICLE_ID)
        pParent = (CEntity *)pNetGame->GetVehiclePool()->GetAt(pNetObject->wAttachedVehicleID);
    else if (pNetObject->wAttachedObjectID != INVALID_OBJECT_ID)
        pParent = (CEntity *)GetAt(pNetObject->wAttachedObjectID);
    if (!pParent)
        return;

    // COMMAND_ATTACH_OBJECT_TO_CAR
    CVector vecRot(DEGTORAD(pNetObject->vecAttachRot.x), DEGTORAD(pNetObject->vecAttachRot.y), DEGTORAD(pNetObject->vecAttachRot.z));
    pObject->AttachEntityToEntity(pParent, pNetObject->vecAttachOffset, vecRot);
}

void CNetObjectPool::ProcessMovement(WORD wObjectID, NetObject *pNetObject)
{
    CObject *pObject = pNetObject->pObject;
    if (!pObject)
    {
        pNetObject->bIsMoving = false;
        return;
    }

    float fTime = (NetGetTickCount() - pNetObject->dwMoveStartTick) / 1000.0f;
    float fDone = pNetObject->fMoveDistance > 0.0f ? fTime * pNetObject->fMoveSpeed / pNetObject->fMoveDistance : 1.0f;
    if (fDone >= 1.0f)
    {
        PlaceObject(pObject, pNetObject->vecTarget, pNetObject->vecTargetRot);
        pNetObject->bIsMoving = false;
        return;
    }

    const CVector &vecStart = m_vecMoveStart[wObjectID];
    CVector vecPos = vecStart + (pNetObject->vecTarget - vecStart) * fDone;
    CVector vecRot = pNetObject->vecStartRot + (pNetObject->vecTargetRot - pNetObject->vecStartRot) * fDone;
    PlaceObject(pObject, vecPos, vecRot);
}

void CNetObjectPool::Process()
{
    m_dwLastProcessTick = NetGetTickCount();
    for (int i = 0; i <= m_iLastObjectId; i++)
    {
        if (!m_bObjectSlotState[i])
            continue;
        NetObject *pNet = &m_Objects[i];
        if (pNet->bIsMoving)
            ProcessMovement((WORD)i, pNet);
        if (pNet->wAttachedVehicleID != INVALID_VEHICLE_ID || pNet->wAttachedObjectID != INVALID_OBJECT_ID)
            ProcessAttachment(pNet);
    }
}
