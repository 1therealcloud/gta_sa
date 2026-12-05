#include "netutil.h"
#include "netpedstate.h"

#include "../Core/World.h"
#include "../Core/player.h"
#include "../Peds/Ped.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/PedIntelligence.h"
#include "../Task/TaskPlayer.h"
#include "../Task/TaskCarUtils.h"
#include "../Task/TaskCarAccessories.h"
#include "../Vehicles/Vehicle.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Renderer/Streaming.h"

#include <math.h>

#define NET_MAX_MODELS 20000

static bool bSlotUsed[NET_MAX_GAME_SLOTS];

bool NetLoadModel(int iModel)
{
    if (iModel < 0 || iModel >= NET_MAX_MODELS || !CModelInfo::GetModelInfo(iModel))
        return false;
    if (!CStreaming::HasModelLoaded(iModel))
    {
        CStreaming::RequestModel(iModel, STRFLAG_FORCE_LOAD | STRFLAG_PRIORITY_LOAD);
        CStreaming::LoadAllRequestedModels(false);
    }
    return CStreaming::HasModelLoaded(iModel);
}

static bool IsModelOfType(int iModel, int iType)
{
    if (iModel < 0 || iModel >= NET_MAX_MODELS)
        return false;
    CBaseModelInfo *pInfo = CModelInfo::GetModelInfo(iModel);
    return pInfo && pInfo->GetModelType() == iType;
}

bool NetIsValidPedModel(int iModel)
{
    return IsModelOfType(iModel, MI_TYPE_PED);
}

bool NetIsValidVehicleModel(int iModel)
{
    return IsModelOfType(iModel, MI_TYPE_VEHICLE);
}

CPlayerPed *NetGetLocalPed()
{
    return CWorld::Players[0].pPed;
}

int NetAllocGameSlot()
{
    for (int i = NET_FIRST_REMOTE_SLOT; i < NET_MAX_GAME_SLOTS; i++)
    {
        if (!bSlotUsed[i] && !CWorld::Players[i].pPed)
        {
            bSlotUsed[i] = true;
            return i;
        }
    }
    return -1;
}

void NetFreeGameSlot(int iSlot)
{
    if (iSlot >= NET_FIRST_REMOTE_SLOT && iSlot < NET_MAX_GAME_SLOTS)
        bSlotUsed[iSlot] = false;
}

// same steps as COMMAND_CREATE_PLAYER followed by COMMAND_SET_PLAYER_MODEL
CPlayerPed *NetCreatePlayerPed(int iSlot, int iSkin, const CVector &vecPos, float fRotation)
{
    if (iSlot < NET_FIRST_REMOTE_SLOT || iSlot >= NET_MAX_GAME_SLOTS)
        return nullptr;
    if (!CStreaming::HasModelLoaded(0))
    {
        CStreaming::RequestSpecialModel(0, "player", STRFLAG_DONTDELETE | STRFLAG_FORCE_LOAD | STRFLAG_PRIORITY_LOAD);
        CStreaming::LoadAllRequestedModels(true);
    }

    CPlayerPed::SetupPlayerPed(iSlot);
    CPlayerPed *pPed = CWorld::Players[iSlot].pPed;
    if (!pPed)
        return nullptr;
    pPed->SetCharCreatedBy(MISSION_CHAR);
    CPlayerPed::DeactivatePlayerPed(iSlot);
    CVector vecPlace = vecPos;
    vecPlace.z += pPed->GetDistanceFromCentreOfMassToBaseOfModel();
    pPed->SetPosition(vecPlace);
    CPlayerPed::ReactivatePlayerPed(iSlot);
    pPed->GetPedIntelligence()->AddTaskDefault(new CTaskSimplePlayerOnFoot(), false);

    NetSetPedModel(pPed, iSkin);
    NetSetPedHeading(pPed, fRotation);
    return pPed;
}

void NetDestroyPlayerPed(int iSlot)
{
    if (iSlot < NET_FIRST_REMOTE_SLOT || iSlot >= NET_MAX_GAME_SLOTS)
        return;
    CPlayerPed *pPed = CWorld::Players[iSlot].pPed;
    NetPedResetState(pPed);
    if (pPed && pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
        NetRemovePedFromVehicle(pPed);
    CPlayerPed::RemovePlayerPed(iSlot);
    CWorld::Players[iSlot].Clear();
}

int NetFindGameSlot(CPed *pPed)
{
    if (!pPed)
        return -1;
    for (int i = 0; i < NET_MAX_GAME_SLOTS; i++)
        if (CWorld::Players[i].pPed == pPed)
            return i;
    return -1;
}

float NetGetPedHeading(CPed *pPed)
{
    float fDeg = RADTODEG(pPed->m_fCurrentHeading);
    while (fDeg < 0.0f)
        fDeg += 360.0f;
    while (fDeg >= 360.0f)
        fDeg -= 360.0f;
    return fDeg;
}

// as COMMAND_SET_CHAR_HEADING
void NetSetPedHeading(CPed *pPed, float fDegrees)
{
    if (fDegrees < 0.0f)
        fDegrees += 360.0f;
    if (fDegrees > 360.0f)
        fDegrees -= 360.0f;
    pPed->m_fCurrentHeading = DEGTORAD(fDegrees);
    pPed->m_fDesiredHeading = DEGTORAD(fDegrees);
    if (!pPed->m_nPedFlags.bInVehicle)
    {
        pPed->SetHeading(DEGTORAD(fDegrees));
        pPed->UpdateRwMatrix();
    }
}

// as COMMAND_WARP_CHAR_FROM_CAR_TO_COORD (also fine on foot)
void NetTeleportPed(CPed *pPed, const CVector &vecPos)
{
    CVector vecPlace = vecPos;
    if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
        NetRemovePedFromVehicle(pPed);
    pPed->Teleport(vecPlace, false);
}

// as COMMAND_SET_PLAYER_MODEL
void NetSetPedModel(CPed *pPed, int iSkin)
{
    if (!NetLoadModel(iSkin) || !NetIsValidPedModel(iSkin))
        return;
    if (pPed->m_nModelIndex == iSkin)
        return;
    AssocGroupId animGrp = pPed->m_motionAnimGroup;
    pPed->DeleteRwObject();
    pPed->m_nModelIndex = -1;
    pPed->SetModelIndex(iSkin);
    pPed->m_motionAnimGroup = animGrp;
}

// as COMMAND_REMOVE_CHAR_FROM_CAR_MAINTAIN_POSITION
void NetRemovePedFromVehicle(CPed *pPed)
{
    CVehicle *pVehicle = pPed->m_pMyVehicle;
    if (!pVehicle || !pPed->m_nPedFlags.bInVehicle)
        return;
    const CVector vStartPos = pPed->GetPosition();
    const int iTargetDoor = CCarEnterExit::ComputeTargetDoorToExit(*pVehicle, *pPed);
    CTaskSimpleCarSetPedOut task(pVehicle, iTargetDoor, false);
    task.ProcessPed(pPed);
    pPed->SetPosition(vStartPos);
}

void NetQuatFromMatrix(const CMatrix &mat, NetQuaternion *q)
{
    const CVector &r = mat.GetRight();
    const CVector &u = mat.GetForward();
    const CVector &a = mat.GetUp();
    float trace = r.x + u.y + a.z;
    if (trace > 0.0f)
    {
        float s = sqrtf(trace + 1.0f) * 2.0f;
        q->w = 0.25f * s;
        q->x = (u.z - a.y) / s;
        q->y = (a.x - r.z) / s;
        q->z = (r.y - u.x) / s;
    }
    else if (r.x > u.y && r.x > a.z)
    {
        float s = sqrtf(1.0f + r.x - u.y - a.z) * 2.0f;
        q->w = (u.z - a.y) / s;
        q->x = 0.25f * s;
        q->y = (u.x + r.y) / s;
        q->z = (a.x + r.z) / s;
    }
    else if (u.y > a.z)
    {
        float s = sqrtf(1.0f + u.y - r.x - a.z) * 2.0f;
        q->w = (a.x - r.z) / s;
        q->x = (u.x + r.y) / s;
        q->y = 0.25f * s;
        q->z = (a.y + u.z) / s;
    }
    else
    {
        float s = sqrtf(1.0f + a.z - r.x - u.y) * 2.0f;
        q->w = (r.y - u.x) / s;
        q->x = (a.x + r.z) / s;
        q->y = (a.y + u.z) / s;
        q->z = 0.25f * s;
    }
}

void NetMatrixFromQuat(const NetQuaternion *q, CMatrix *mat)
{
    float w = q->w, x = q->x, y = q->y, z = q->z;
    float n = x * x + y * y + z * z + w * w;
    float s = n > 0.0f ? 2.0f / n : 0.0f;
    float xx = x * x * s, yy = y * y * s, zz = z * z * s;
    float xy = x * y * s, xz = x * z * s, yz = y * z * s;
    float wx = w * x * s, wy = w * y * s, wz = w * z * s;
    mat->GetRight() = CVector(1.0f - (yy + zz), xy + wz, xz - wy);
    mat->GetForward() = CVector(xy - wz, 1.0f - (xx + zz), yz + wx);
    mat->GetUp() = CVector(xz + wy, yz - wx, 1.0f - (xx + yy));
}

DWORD NetGetTickCount()
{
    return GetTickCount();
}
