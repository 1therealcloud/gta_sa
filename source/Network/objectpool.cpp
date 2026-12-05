#include "objectpool.h"
#include "vehiclepool.h"
#include "playerpool.h"
#include "localplayer.h"
#include "netutil.h"
#include "objectmaterial.h"
#include "../Core/World.h"
#include "../Core/Pools.h"
#include "../Core/Timer.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Objects/Object.h"

// MoveObject rotation is only used when all three components are above this
#define OBJECT_MOTION_ROTATION_SENTINEL (-999.0f)

// as sa-mp's CEntity::ApplyMatrix
static void ApplyMatrix(CObject *pObject, const CMatrix &mat)
{
    CWorld::Remove(pObject);
    pObject->SetMatrix(mat);
    pObject->UpdateRwMatrix();
    pObject->UpdateRwFrame();
    CWorld::Add(pObject);
}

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
    // sa-mp creates a question mark (18631) for models without model info
    if (iModel < 0 || iModel >= 20000 || !CModelInfo::GetModelInfo(iModel))
        iModel = 18631;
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
    // sa-mp's SetBackendHighFlag, bit 31 of the entity flags
    pObject->m_nFlags.bTunnelTransition = true;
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

// as sa-mp's CObject::Stop
static void StopMotion(NetObject *pNet)
{
    if (CObject *pObject = pNet->pObject)
    {
        pObject->m_vecMoveSpeed = CVector(0.0f, 0.0f, 0.0f);
        pObject->m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);
    }
    pNet->bIsMoving = false;
}

// sa-mp's CEntity::GetEulerInverted, degrees
static void GetEulerInverted(const CMatrix &matrix, float *x, float *y, float *z)
{
    CMatrix mat(matrix);
    mat.ConvertToEulerAngles(*x, *y, *z, 0x15);
    *x = (float)((double)*x * 57.2957763671875 * -1.0);
    *y = (float)((double)*y * 57.2957763671875 * -1.0);
    *z = (float)((double)*z * 57.2957763671875 * -1.0);
}

static float NormalizeAngle(float fAngle)
{
    double dAngle = fAngle;
    if (dAngle > 180.0)
        dAngle -= 360.0;
    if (dAngle < -180.0)
        dAngle += 360.0;
    return (float)dAngle;
}

// sa-mp's CObject::GetAngleDifference
static float GetAngleDifference(float fFrom, float fTo)
{
    fTo = NormalizeAngle(fTo);
    fTo -= fFrom;
    return NormalizeAngle(fTo);
}

// as sa-mp's CObject::Move
void CNetObjectPool::MoveObject(WORD wObjectID, CVector vecTarget, float fSpeed, CVector vecTargetRot)
{
    NetObject *pNet = GetNetObject(wObjectID);
    if (!pNet || !pNet->pObject)
        return;
    CObject *pObject = pNet->pObject;

    // a move still running snaps to its end first
    if (pNet->bIsMoving)
    {
        StopMotion(pNet);
        CMatrix mat(pObject->GetMatrix());
        mat.GetTranslate() = pNet->vecTarget;
        if (pNet->bRotationEnabled)
            NetMatrixFromQuat(&pNet->quatTarget, &mat);
        ApplyMatrix(pObject, mat);
    }

    pNet->dwMoveStartTick = NetGetTickCount();
    pNet->vecTarget = vecTarget;
    pNet->fMoveSpeed = fSpeed;
    pNet->bIsMoving = true;
    if (vecTargetRot.x > OBJECT_MOTION_ROTATION_SENTINEL && vecTargetRot.y > OBJECT_MOTION_ROTATION_SENTINEL &&
        vecTargetRot.z > OBJECT_MOTION_ROTATION_SENTINEL)
    {
        pNet->bRotationEnabled = true;
        pNet->vecTargetRot = vecTargetRot;
        float fX, fY, fZ;
        GetEulerInverted(pObject->GetMatrix(), &fX, &fY, &fZ);
        pNet->vecTargetEuler.x = NormalizeAngle(vecTargetRot.y);
        pNet->vecTargetEuler.y = NormalizeAngle(vecTargetRot.x);
        pNet->vecTargetEuler.z = NormalizeAngle(vecTargetRot.z);
        pNet->vecEulerDelta.x = GetAngleDifference(fX, pNet->vecTargetEuler.x);
        pNet->vecEulerDelta.y = GetAngleDifference(fY, pNet->vecTargetEuler.y);
        pNet->vecEulerDelta.z = GetAngleDifference(fZ, pNet->vecTargetEuler.z);
        CMatrix rot;
        rot.SetRotate(DEGTORAD(vecTargetRot.x), DEGTORAD(vecTargetRot.y), DEGTORAD(vecTargetRot.z));
        NetQuatFromMatrix(pObject->GetMatrix(), &pNet->quatStart);
        NetQuatFromMatrix(rot, &pNet->quatTarget);
        NetQuatNormalise(&pNet->quatStart);
        NetQuatNormalise(&pNet->quatTarget);
    }
    else
        pNet->bRotationEnabled = false;
    pNet->fMoveDistance = (vecTarget - pObject->GetPosition()).Magnitude();
    if (CPlayerPool *pPlayers = pNetGame->GetPlayerPool())
        if (CLocalPlayer *pLocal = pPlayers->GetLocalPlayer())
            pLocal->ProcessSurfing();
    // sa-mp's ClearBackendFlag8, bit 3 of the physical flags
    pObject->m_nPhysicalFlags.bInfiniteMassFixed = false;
}

void CNetObjectPool::StopObject(WORD wObjectID)
{
    NetObject *pNet = GetNetObject(wObjectID);
    if (pNet)
        StopMotion(pNet);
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
    // as sa-mp's CObject::SetMaterial, a model without model info leaves the slot alone
    if (iModel > 0 && (iModel >= 20000 || !CModelInfo::GetModelInfo(iModel)))
        return;
    NetObjectMaterial *pMat = &pNet->Materials[byteIndex];
    NetObjectMaterialRelease(pNet, pMat);
    delete[] pMat->szText;
    pMat->szText = nullptr;
    pMat->byteType = 1;
    pMat->iModel = iModel;
    // only a real model brings a texture, a negative one is colour only, model 0 is the shared blanktex
    if (iModel < 0)
        szTxd = szTexture = "";
    else if (iModel == 0)
        szTxd = szTexture = "blanktex";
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

// the motion half of sa-mp's CObject::Process: steps from the current position, as a move speed the game
// applies, sped up or slowed down when it drifts from where the clock says it should be
void CNetObjectPool::ProcessMovement(NetObject *pNetObject, float fElapsed)
{
    CObject *pObject = pNetObject->pObject;
    if (!pObject)
    {
        pNetObject->bIsMoving = false;
        return;
    }

    CMatrix mat(pObject->GetMatrix());
    float fStep = fElapsed * pNetObject->fMoveSpeed;
    float fRemaining = (mat.GetTranslate() - pNetObject->vecTarget).Magnitude();
    float fClockDistance = (NetGetTickCount() - pNetObject->dwMoveStartTick) * 0.001f * pNetObject->fMoveSpeed;
    CVector vecOld = mat.GetTranslate();
    float fTravelled = pNetObject->fMoveDistance - fRemaining;
    if (fStep >= fRemaining)
    {
        mat.GetTranslate() = pNetObject->vecTarget;
        if (pNetObject->bRotationEnabled)
            NetMatrixFromQuat(&pNetObject->quatTarget, &mat);
        ApplyMatrix(pObject, mat);
        StopMotion(pNetObject);
        return;
    }
    if (!(fElapsed > 0.0f))
        return;

    float fReciprocal = 1.0f / (fRemaining / fStep);
    CVector vecNew = mat.GetTranslate() + (pNetObject->vecTarget - mat.GetTranslate()) * fReciprocal;
    float fProgress = 1.0f - fRemaining / pNetObject->fMoveDistance;
    // game move speed is per 1/50 s
    CVector vecSpeed = (vecNew - vecOld) * (1.0f / fElapsed) * 0.02f;
    if (CMaths::Abs(fClockDistance - fTravelled) > 0.1f)
    {
        if (fClockDistance > fTravelled)
            vecSpeed *= (fClockDistance - fTravelled) * 0.1f + 1.0f;
        else if (fTravelled > fClockDistance)
            vecSpeed *= 1.0f - (fTravelled - fClockDistance) * 0.1f;
    }
    pObject->m_vecMoveSpeed = vecSpeed;
    // as sa-mp's CEntity::ApplyLinearSpeed
    mat.GetTranslate() = vecOld + vecSpeed * CTimer::GetTimeStep();
    if (pNetObject->bRotationEnabled)
    {
        float fX, fY, fZ;
        GetEulerInverted(pObject->GetMatrix(), &fX, &fY, &fZ);
        float fDesired = pNetObject->vecTargetEuler.z - (fRemaining / pNetObject->fMoveDistance) * pNetObject->vecEulerDelta.z;
        float fTurn = GetAngleDifference(fZ, fDesired) * 0.01f;
        if (fTurn > 0.001f)
            fTurn = 0.001f;
        else if (fTurn < -0.001f)
            fTurn = -0.001f;
        pObject->m_vecTurnSpeed = CVector(0.0f, 0.0f, fTurn);
        NetQuaternion quat;
        NetQuatSlerp(&quat, &pNetObject->quatStart, &pNetObject->quatTarget, fProgress);
        NetQuatNormalise(&quat);
        NetMatrixFromQuat(&quat, &mat);
    }
    ApplyMatrix(pObject, mat);
}

// as sa-mp's CObjectPool::Process and CObject::Process
void CNetObjectPool::Process()
{
    DWORD dwNow = NetGetTickCount();
    float fElapsed = (float)(LONG)(dwNow - m_dwLastProcessTick) * 0.001f;
    for (int i = 0; i <= m_iLastObjectId; i++)
    {
        if (!m_bObjectSlotState[i])
            continue;
        NetObject *pNet = &m_Objects[i];
        // an attached object only follows its parent
        if (pNet->wAttachedVehicleID != INVALID_VEHICLE_ID || pNet->wAttachedObjectID != INVALID_OBJECT_ID)
        {
            ProcessAttachment(pNet);
            continue;
        }
        if (pNet->bIsMoving)
            ProcessMovement(pNet, fElapsed);
    }
    m_dwLastProcessTick = dwNow;
}
