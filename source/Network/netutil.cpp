#include "netutil.h"
#include "netpedstate.h"
#include "netanims.h"

#include "../Clothes/clothes.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Peds/Ped.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/PedIntelligence.h"
#include "../Task/TaskPlayer.h"
#include "../Task/TaskCarUtils.h"
#include "../Task/TaskCarAccessories.h"
#include "../Task/TaskCar.h"
#include "../Vehicles/Vehicle.h"
#include "../Weapons/Weapon.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/AEAmbienceTrackManager.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Renderer/Streaming.h"
#include "../Core/Pools.h"
#include "../Core/Camera.h"
#include "../Animation/AnimBlendAssociation.h"
#include "../Animation/AnimManager.h"
#include "../Task/TaskAnims.h"
#include "../Task/TaskManager.h"
#include "netgame.h"
#include "objectpool.h"
#include "../Core/Dummy.h"
#include "../Buildings/Building.h"
#include "../Objects/Object.h"
#include "../Objects/DummyObject.h"
#include "nethooks.h"

#include <math.h>
#include <string.h>
#include "../Text/messages.h"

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
    // sa-mp's CPed::SetModelIndex re-inits the speech entity so the voice follows the skin (0x4e68d0)
    pPed->m_PedSpeechAudioEntity.Initialise(pPed);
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

// as sa-mp's CPed::ExitVehicle: COMMAND_TASK_LEAVE_CAR, but never out of the brown streak (538, 570)
void NetPedExitVehicle(CPed *pPed)
{
    if (!pPed || !pPed->m_nPedFlags.bInVehicle || !pPed->m_pMyVehicle)
        return;
    int iModel = pPed->m_pMyVehicle->GetModelIndex();
    if (iModel == 570 || iModel == 538)
        return;
    pPed->GetPedIntelligence()->AddTaskPrimary(new CTaskComplexLeaveCar(pPed->m_pMyVehicle, 0, 0, true, false), false);
}

// sa-mp's GameGetWeaponModel: -1 for 0, 19-21 and anything past 46
int NetGetWeaponModel(int iWeapon)
{
    static const short s_Models[47] = {
        -1,  331, 333, 334, 335, 336, 337, 338, 339, 341, 321, 322, 323, 324, 325, 326,
        342, 343, 344, -1,  -1,  -1,  346, 347, 348, 349, 350, 351, 352, 353, 355, 356,
        372, 357, 358, 359, 360, 361, 362, 363, 364, 365, 366, 367, 368, 369, 371,
    };
    if (iWeapon < 0 || iWeapon > 46)
        return -1;
    return s_Models[iWeapon];
}

// as sa-mp's CPed::SetArmedWeapon(weapon, 0): COMMAND_SET_CURRENT_CHAR_WEAPON on foot (the last slot holding the
// type wins), CPed::SetCurrentWeapon in a vehicle
void NetSetArmedWeapon(CPed *pPed, int iWeapon)
{
    if (!pPed)
        return;
    if (pPed->m_nPedFlags.bInVehicle)
    {
        pPed->SetCurrentWeapon((eWeaponType)iWeapon);
        return;
    }
    for (int i = 0; i < NUM_WEAPON_SLOTS; i++)
    {
        if (pPed->m_WeaponSlots[i].m_eWeaponType != iWeapon)
            continue;
        if (pPed->IsPlayer() && pPed->GetPlayerData())
            pPed->GetPlayerData()->m_nChosenWeapon = i;
        else
            pPed->SetCurrentWeapon(i);
    }
}

// as sa-mp's CPed::GiveWeapon: unknown weapons refused, the model loaded first, then armed
bool NetGivePedWeapon(CPed *pPed, int iWeapon, int iAmmo)
{
    if (!pPed)
        return false;
    int iModel = NetGetWeaponModel(iWeapon);
    if (iModel == -1 || !NetLoadModel(iModel))
        return false;
    pPed->GiveWeapon((eWeaponType)iWeapon, (UInt32)iAmmo, true);
    NetSetArmedWeapon(pPed, iWeapon);
    return true;
}

// upgrade models REMOVE_VEHICLE_MOD can take
bool NetIsValidUpgradeModel(int iModel)
{
    return iModel >= 1000 && iModel <= 1193 && IsModelOfType(iModel, MI_TYPE_ATOMIC);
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

void NetQuatNormalise(NetQuaternion *q)
{
    float fLen = sqrtf(q->w * q->w + q->x * q->x + q->y * q->y + q->z * q->z);
    if (fLen < 0.000001f)
    {
        q->w = 1.0f;
        q->x = q->y = q->z = 0.0f;
        return;
    }
    q->w /= fLen;
    q->x /= fLen;
    q->y /= fLen;
    q->z /= fLen;
}

void NetQuatSlerp(NetQuaternion *out, const NetQuaternion *a, const NetQuaternion *b, float t)
{
    NetQuaternion bb = *b;
    float fCos = a->w * bb.w + a->x * bb.x + a->y * bb.y + a->z * bb.z;
    // shortest path
    if (fCos < 0.0f)
    {
        fCos = -fCos;
        bb.w = -bb.w;
        bb.x = -bb.x;
        bb.y = -bb.y;
        bb.z = -bb.z;
    }
    float fA, fB;
    if (fCos > 0.9999f)
    {
        fA = 1.0f - t;
        fB = t;
    }
    else
    {
        float fTheta = acosf(fCos);
        float fInvSin = 1.0f / sinf(fTheta);
        fA = sinf((1.0f - t) * fTheta) * fInvSin;
        fB = sinf(t * fTheta) * fInvSin;
    }
    out->w = a->w * fA + bb.w * fB;
    out->x = a->x * fA + bb.x * fB;
    out->y = a->y * fA + bb.y * fB;
    out->z = a->z * fA + bb.z * fB;
}

bool NetIsTrainModel(int iModel)
{
    return iModel == 537 || iModel == 538 || iModel == 449;
}

bool NetIsTrailerModel(int iModel)
{
    return iModel == 435 || iModel == 450 || iModel == 584 || iModel == 591 || iModel == 606 || iModel == 607 ||
           iModel == 608 || iModel == 610 || iModel == 611;
}

void NetShowGameText(const char *szText, int iTime, int iStyle)
{
    if (iStyle < 0 || iStyle > 6 || !szText)
        return;
    // AddBigMessage keeps the pointer
    static char s_szText[7][513];
    CMessages::ClearMessages(false);
    strncpy_s(s_szText[iStyle], szText, _TRUNCATE);
    CMessages::AddBigMessage(s_szText[iStyle], iTime, (UInt16)iStyle);
}

// as sa-mp's CPed::ApplyAnimation: name checks, the SEX library refused, the block loaded synchronously, then
// COMMAND_TASK_PLAY_ANIM_NON_INTERRUPTABLE (opcode 0x812)
bool NetApplyPedAnimation(CPed *pPed, const char *szLib, const char *szName, float fDelta, bool bLoop, bool bLockX,
                          bool bLockY, bool bFreeze, int iTime)
{
    if (!pPed || !szLib || !szName)
        return false;
    // only anims in sa-mp's table, never the SEX library
    if (NetFindAnimation(szLib, szName) == 0xffff || !_stricmp(szLib, "SEX"))
        return false;

    int iBlock = CAnimManager::GetAnimationBlockIndex(szLib);
    if (iBlock < 0)
        return false;
    if (!CAnimManager::GetAnimationBlock(iBlock)->m_loaded)
    {
        CStreaming::RequestAnimations(iBlock, STRFLAG_MISSION_REQUIRED);
        CStreaming::LoadAllRequestedModels(false);
        if (!CAnimManager::GetAnimationBlock(iBlock)->m_loaded)
            return false;
    }
    // an unknown name would leave the task without an animation
    if (!CAnimManager::GetAnimation(szName, CAnimManager::GetAnimationBlock(iBlock)))
        return false;

    Int32 flags = ABA_FLAG_ISPARTIAL;
    if (bLoop || (iTime > 0 && !bFreeze))
        flags |= ABA_FLAG_ISLOOPED;
    if (bLockX)
        flags |= ABA_FLAG_CANEXTRACTVELOCITY;
    if (bLockY)
        flags |= ABA_FLAG_CANEXTRACTXVELOCITY;
    if (!bFreeze)
        flags |= ABA_FLAG_ISFINISHAUTOREMOVE;
    CTask *pTask = new CTaskSimpleRunNamedAnim(szName, szLib, flags, fDelta, iTime > 0 ? iTime : -1, true, false,
                                               false, false);
    pPed->GetPedIntelligence()->GetTaskManager().SetTask(pTask, TASK_PRIORITY_PRIMARY, false);
    return true;
}

// ---- scripted camera (sa-mp's CCamera wrapper) ----
static WORD s_wCameraObject = 0xFFFF;  // AttachCameraToObject target

// sa-mp's g_cameraStop (opcode 0x925): drop any running vector move/track
void NetCameraStop()
{
    TheCamera.InitialiseScriptableComponents();
    s_wCameraObject = 0xFFFF;
}

// as sa-mp's CCamera::Restore before a jump cut restore
void NetCameraRestore()
{
    TheCamera.PersistPosition(false);
    NetCameraStop();
}

// InterpolateCameraPos: opcodes 0x925, 0x930 and 0x936; the mode goes in as the smooth-ends flag
void NetCameraMoveVector(const CVector &vecFrom, const CVector &vecTo, int iTime, int iMode)
{
    TheCamera.InitialiseScriptableComponents();
    TheCamera.PersistPosition(true);
    CVector from = vecFrom, to = vecTo;
    TheCamera.VectorMoveLinear(&to, &from, (float)iTime, iMode != 0);
}

// InterpolateCameraLookAt: opcodes 0x92f and 0x920
void NetCameraTrackVector(const CVector &vecFrom, const CVector &vecTo, int iTime, int iMode)
{
    TheCamera.PersistLookAt(true);
    CVector from = vecFrom, to = vecTo;
    TheCamera.VectorTrackLinear(&to, &from, (float)iTime, iMode != 0);
}

static bool IsCameraPointValid(const CVector &v)
{
    return v.x < 20000.0f && v.x > -20000.0f && v.y < 20000.0f && v.y > -20000.0f && v.z < 100000.0f && v.z > -10000.0f;
}

void NetCameraAttachToObject(WORD wObjectID)
{
    s_wCameraObject = wObjectID;
    NetProcessCamera();
}

// as sa-mp's CCamera::SetToOwner, every frame: the camera sits on the attached object
void NetProcessCamera()
{
    if (s_wCameraObject == 0xFFFF)
        return;
    CNetObjectPool *pObjectPool = pNetGame ? pNetGame->GetObjectPool() : nullptr;
    CObject *pObject = pObjectPool ? pObjectPool->GetAt(s_wCameraObject) : nullptr;
    if (!pObject)
    {
        s_wCameraObject = 0xFFFF;
        return;
    }
    CVector vecPos = pObject->GetPosition();
    if (IsCameraPointValid(vecPos))
    {
        WORD wObject = s_wCameraObject;
        NetCameraMoveVector(vecPos, vecPos, 100, 1);
        s_wCameraObject = wObject;
    }
}

// as sa-mp's CGame::SetRequiredVehicleModels: the 80 most used vehicle models (count per model from InitGame)
// are loaded and kept; the previous set becomes deletable again
void NetSetRequiredVehicleModels(const BYTE byteCounts[212])
{
    static bool s_bKept[212];
    // sa-mp releases every loaded vehicle model first, not only its own kept set
    for (int i = 0; i < 212; i++)
        if (CStreaming::HasModelLoaded(400 + i))
            CStreaming::SetMissionDoesntRequireModel(400 + i);
    for (int i = 0; i < 212; i++)
    {
        if (s_bKept[i])
            CStreaming::SetMissionDoesntRequireModel(400 + i);
        s_bKept[i] = false;
    }
    int order[212];
    for (int i = 0; i < 212; i++)
        order[i] = i;
    // stable by count, highest first
    for (int i = 1; i < 212; i++)
    {
        int v = order[i], j = i;
        for (; j > 0 && byteCounts[order[j - 1]] < byteCounts[v]; j--)
            order[j] = order[j - 1];
        order[j] = v;
    }
    for (int i = 0; i < 80 && byteCounts[order[i]]; i++)
    {
        int iModel = 400 + order[i];
        if (!CModelInfo::GetModelInfo(iModel))
            continue;
        CStreaming::RequestModel(iModel, STRFLAG_MISSION_REQUIRED);
        s_bKept[order[i]] = true;
    }
    CStreaming::LoadAllRequestedModels(false);
}

// ---- RemoveBuildingForPlayer ----
// matching buildings and dummies (and a lod standing only for them) are taken out of the world and kept in a list
// until the next gmx or disconnect; ipl entities streamed in later are checked before they are added
// sa-mp 0.3.7 allows 1000 removals per player
#define MAX_REMOVED_BUILDINGS 1000
#define MAX_REMOVED_ENTITIES 8192

struct NetRemovedBuilding
{
    int iModel;  // -1 is every model
    CVector vecPos;
    float fRadius;
};

static NetRemovedBuilding s_RemovedBuildings[MAX_REMOVED_BUILDINGS];
static int s_iNumRemovedBuildings = 0;
static CEntity *s_pRemovedEntities[MAX_REMOVED_ENTITIES];
static int s_iNumRemovedEntities = 0;

static bool RemovalMatches(const NetRemovedBuilding &r, CEntity *pEntity)
{
    if (r.iModel != -1 && pEntity->m_nModelIndex != r.iModel)
        return false;
    // sa-mp's GameDistanceBetweenPoints (z, y, x order), so a negative radius matches nothing
    CVector d = pEntity->GetPosition() - r.vecPos;
    return sqrtf(d.z * d.z + d.y * d.y + d.x * d.x) <= r.fRadius;
}

static bool AnyRemovalMatches(CEntity *pEntity)
{
    for (int i = 0; i < s_iNumRemovedBuildings; i++)
        if (RemovalMatches(s_RemovedBuildings[i], pEntity))
            return true;
    return false;
}

static bool IsEntityRemoved(CEntity *pEntity)
{
    for (int i = 0; i < s_iNumRemovedEntities; i++)
        if (s_pRemovedEntities[i] == pEntity)
            return true;
    return false;
}

// bInWorld is false when the entity is already out of the world (an ipl entity not added yet, a dummy whose object
// was just deleted)
static void TakeOutOfWorld(CEntity *pEntity, bool bInWorld)
{
    if (IsEntityRemoved(pEntity) || s_iNumRemovedEntities >= MAX_REMOVED_ENTITIES)
        return;
    if (bInWorld)
        CWorld::Remove(pEntity);
    s_pRemovedEntities[s_iNumRemovedEntities++] = pEntity;

    // a lod standing for this entity alone goes with it
    CEntity *pLod = pEntity->GetLod();
    if (pLod && pLod->GetNumLodChildren() == 1 && !IsEntityRemoved(pLod) && s_iNumRemovedEntities < MAX_REMOVED_ENTITIES)
    {
        CWorld::Remove(pLod);
        s_pRemovedEntities[s_iNumRemovedEntities++] = pLod;
    }
}

static void ApplyRemoval(const NetRemovedBuilding &r)
{
    CBuildingPool &buildings = CPools::GetBuildingPool();
    for (int32 i = 0; i < buildings.GetSize(); i++)
    {
        CBuilding *pBuilding = buildings.GetSlot(i);
        if (pBuilding && RemovalMatches(r, pBuilding))
            TakeOutOfWorld(pBuilding, true);
    }
    // a dummy that became a real object is out of the world: the object is deleted and its dummy kept out
    CObjectPool &objects = CPools::GetObjectPool();
    for (int32 i = 0; i < objects.GetSize(); i++)
    {
        CObject *pObject = objects.GetSlot(i);
        if (!pObject || pObject->ObjectCreatedBy != RANDOM_OBJECT || !RemovalMatches(r, pObject))
            continue;
        CDummyObject *pDummy = pObject->GetRelatedDummy();
        if (!pDummy)
            continue;
        pDummy->m_nFlags.bIsVisible = true;
        pDummy->UpdateFromObject(pObject);
        CWorld::Remove(pObject);
        delete pObject;
        TakeOutOfWorld(pDummy, false);
    }
    CDummyPool &dummies = CPools::GetDummyPool();
    for (int32 i = 0; i < dummies.GetSize(); i++)
    {
        CDummy *pDummy = dummies.GetSlot(i);
        if (pDummy && RemovalMatches(r, pDummy))
            TakeOutOfWorld(pDummy, true);
    }
}

void NetRemoveBuilding(int iModel, const CVector &vecPos, float fRadius)
{
    if (s_iNumRemovedBuildings >= MAX_REMOVED_BUILDINGS)
        return;
    NetRemovedBuilding &r = s_RemovedBuildings[s_iNumRemovedBuildings++];
    r.iModel = iModel;
    r.vecPos = vecPos;
    r.fRadius = fRadius;
    ApplyRemoval(r);
}

bool NetHook_IplEntityAdding(CEntity *pEntity)
{
    if (!s_iNumRemovedBuildings || !AnyRemovalMatches(pEntity))
        return true;
    TakeOutOfWorld(pEntity, false);
    return false;
}

bool NetHook_IsEntityRemoved(CEntity *pEntity)
{
    return s_iNumRemovedEntities && IsEntityRemoved(pEntity);
}

void NetHook_EntityDeleting(CEntity *pEntity)
{
    for (int i = 0; i < s_iNumRemovedEntities; i++)
    {
        if (s_pRemovedEntities[i] == pEntity)
        {
            s_pRemovedEntities[i] = s_pRemovedEntities[--s_iNumRemovedEntities];
            return;
        }
    }
}

static bool IsLiveWorldEntity(CEntity *pEntity)
{
    if (pEntity->GetIsTypeBuilding())
        return CPools::GetBuildingPool().IsValidPtr((CBuilding *)pEntity);
    if (pEntity->GetIsTypeDummy())
        return CPools::GetDummyPool().IsValidPtr((CDummy *)pEntity);
    return false;
}

void NetRestoreRemovedBuildings()
{
    int iCount = s_iNumRemovedEntities;
    s_iNumRemovedEntities = 0;
    s_iNumRemovedBuildings = 0;
    for (int i = 0; i < iCount; i++)
    {
        CEntity *pEntity = s_pRemovedEntities[i];
        if (IsLiveWorldEntity(pEntity))
            CWorld::Add(pEntity);
    }
}

unsigned int NetGetStreamingBudget()
{
    MEMORYSTATUSEX memStatus;
    memStatus.dwLength = sizeof(memStatus);
    GlobalMemoryStatusEx(&memStatus);
    unsigned int physMB = (unsigned int)(memStatus.ullTotalPhys >> 20);
    if (physMB > 4000)
        return 0x40000000;
    if (physMB > 2000)
        return 0x20000000;
    if (physMB > 1000)
        return 0x10000000;
    if (physMB > 500)
        return 0x8000000;
    return 0x6000000;
}
