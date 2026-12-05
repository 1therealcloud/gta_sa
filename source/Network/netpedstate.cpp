#include "netpedstate.h"
#include "netanims.h"
#include "netutil.h"
#include "../Core/World.h"
#include "../Core/Pad.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/PedModelInfo.h"
#include "../Objects/Object.h"
#include "../Peds/Ped.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PedType.h"
#include "../Effects/fx.h"
#include "../Effects/fxManager.h"
#include "../Effects/fxSystem.h"
#include "../Task/TaskAnims.h"
#include "../Task/TaskAttack.h"
#include "../Task/TaskBasic.h"
#include "../Task/TaskJumpFall.h"
#include "../Task/TaskSecondary.h"
#include "../Task/TaskTypes.h"
#include "../Weapons/WeaponInfo.h"
#include "../Ragdoll/IKChain.h"
#include "../Renderer/mblur.h"
#include "../Core/Stats.h"
#include "nethooks.h"
#include "../Vehicles/Vehicle.h"
#include "gui/clientconfig.h"
#include "playerpool.h"
#include "remoteplayer.h"
#include "netgame.h"
#include "../Animation/AnimManager.h"
#include "../Animation/RpAnimBlend.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/ScriptAudioEvents.h"
#include "../ModelInfo/ClumpModelInfo.h"
#include "../RwStuff/VisibilityPlugins.h"
#include "../RwStuff/handy.h"
#include "../Scripts/ScriptState.h"
#include <rphanim.h>
#include <rtquat.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

struct NetPedState
{
    int iStuffType;
    CObject *pStuff;
    FxSystem_c *pPissFx;
    bool bUrinating;
    bool bDancing;
    int iDanceStyle;
    int iLastDanceMove;
    CObject *pChute;
    bool bCuffed;
    bool bCarry;
    CVector vecHeadDir;
    DWORD dwHeadDirTick;
    DWORD dwHeadTaskTick;
    bool bHasSkills;
    float fSkills[NET_NUM_WEAPON_SKILLS];
};

static NetPedState s_States[NET_MAX_GAME_SLOTS];

// sa-mp's own drunk level, local ped only
static DWORD s_dwDrunkLevel;
static DWORD s_dwDrunkVehicleTick;
static int s_iDrunkShake;

static const char *s_szDanceLibs[4] = {"WOP", "GFUNK", "RUNNINGMAN", "STRIP"};
static const char *s_szDanceLoops[4] = {"DANCE_LOOP", "DANCE_LOOP", "DANCE_LOOP", "STR_Loop_B"};
// sa-mp's move tables: girls, boys (styles 0-2) and the strip set (style 3)
static const char *s_szDanceMoves[3][16] = {
    {"DANCE_G1", "DANCE_G2", "DANCE_G3", "DANCE_G4", "DANCE_G5", "DANCE_G6", "DANCE_G7", "DANCE_G8", "DANCE_G9",
     "DANCE_G10", "DANCE_G11", "DANCE_G12", "DANCE_G13", "DANCE_G14", "DANCE_G15", "DANCE_G16"},
    {"DANCE_B1", "DANCE_B2", "DANCE_B3", "DANCE_B4", "DANCE_B5", "DANCE_B6", "DANCE_B7", "DANCE_B8", "DANCE_B9",
     "DANCE_B10", "DANCE_B11", "DANCE_B12", "DANCE_B13", "DANCE_B14", "DANCE_B15", "DANCE_B16"},
    {"strip_A", "strip_B", "strip_C", "strip_D", "strip_E", "strip_F", "strip_G", "STR_A2B", "STR_B2A", "STR_B2C",
     "STR_C1", "STR_C2", "STR_C2B", "STR_A2B", "STR_B2C", "STR_C2"}};

static NetPedState *GetState(CPed *pPed)
{
    if (!pPed)
        return nullptr;
    int iSlot = NetFindGameSlot(pPed);
    if (iSlot < 0 || iSlot >= NET_MAX_GAME_SLOTS)
        return nullptr;
    return &s_States[iSlot];
}

static bool IsFemale(CPed *pPed)
{
    CPedModelInfo *pInfo = (CPedModelInfo *)CModelInfo::GetModelInfo(pPed->m_nModelIndex);
    return pInfo && CPedType::IsFemaleType(pInfo->GetDefaultPedType());
}

// sa-mp stops a scripted state by teleporting the ped in place, which drops its anim
static void ResetInPlace(CPed *pPed)
{
    if (!pPed->m_nPedFlags.bInVehicle)
        NetTeleportPed(pPed, pPed->GetPosition());
}

bool NetPedHasNamedAnim(CPed *pPed)
{
    if (!pPed)
        return false;
    return pPed->GetPedIntelligence()->FindTaskPrimaryByType(CTaskTypes::TASK_SIMPLE_NAMED_ANIM) != nullptr;
}

int NetPedGetStuff(CPed *pPed)
{
    NetPedState *s = GetState(pPed);
    return s ? s->iStuffType : NET_STUFF_NONE;
}

void NetPedGiveStuff(CPed *pPed, int iType)
{
    NetPedState *s = GetState(pPed);
    if (!s)
        return;
    if (s->pStuff)
        NetPedDropStuff(pPed);
    int iModel;
    CVector vecOffset;
    switch (iType)
    {
    case NET_STUFF_CIGAR:
        iModel = 1485;
        vecOffset = CVector(0.0f, 0.0f, 0.0f);
        break;
    case NET_STUFF_BEER:
        iModel = 1543;
        vecOffset = CVector(0.05f, 0.03f, -0.3f);
        break;
    case NET_STUFF_WINE:
        iModel = 1486;
        vecOffset = CVector(0.05f, 0.03f, -0.05f);
        break;
    case NET_STUFF_SPRUNK:
        iModel = 1546;
        vecOffset = CVector(0.04f, 0.1f, -0.02f);
        break;
    default:
        return;
    }
    if (!NetLoadModel(iModel))
        return;
    // COMMAND_CREATE_OBJECT at the ped, then COMMAND_TASK_PICK_UP_OBJECT ped obj x y z 6 16 NULL NULL -1
    CObject *pObject = CObject::Create(iModel, false);
    if (!pObject)
        return;
    pObject->ObjectCreatedBy = MISSION_OBJECT;
    pObject->SetPosition(pPed->GetPosition());
    pObject->UpdateRwMatrix();
    pObject->UpdateRwFrame();
    CWorld::Add(pObject);
    CTask *pTask = new CTaskSimpleHoldEntity(pObject, &vecOffset, 6, 16, ANIM_STD_NUM, ANIM_STD_PED, false);
    pPed->GetPedIntelligence()->AddTaskSecondaryPartialAnim(pTask);
    s->pStuff = pObject;
    s->iStuffType = iType;
}

void NetPedDropStuff(CPed *pPed)
{
    NetPedState *s = GetState(pPed);
    if (!s)
        return;
    if (s->pStuff)
    {
        CTaskSimpleHoldEntity *pHold = pPed->GetPedIntelligence()->GetTaskHold(false);
        if (pHold)
            pHold->DropEntity(pPed, false);
        CObject *pObject = s->pStuff;
        s->pStuff = nullptr;
        CWorld::Remove(pObject);
        CWorld::RemoveReferencesToDeletedObject(pObject);
        delete pObject;
    }
    if (s->iStuffType)
        ResetInPlace(pPed);
    s->iStuffType = NET_STUFF_NONE;
}

bool NetPedApplyStuff(CPed *pPed, bool bLocal, bool bFire)
{
    NetPedState *s = GetState(pPed);
    if (!s || !s->iStuffType)
        return false;
    if (pPed->GetWeapon()->m_eWeaponType != WEAPONTYPE_UNARMED)
        pPed->SetCurrentWeapon(WEAPONTYPE_UNARMED);
    if (!bLocal || NetPedHasNamedAnim(pPed) || !bFire)
        return false;
    if (s->iStuffType == NET_STUFF_CIGAR)
    {
        NetApplyAnimation(pPed, "GANGS", "smkcig_prtl", 700.0f, false, false, false, false, 2750);
        return true;
    }
    NetApplyAnimation(pPed, "BAR", IsFemale(pPed) ? "dnk_stndF_loop" : "dnk_stndM_loop", 4.0f, false, false, false,
                      false, -1);
    // sprunk doesn't make you drunk
    if (s->iStuffType != NET_STUFF_SPRUNK)
        NetSetDrunkLevel(s_dwDrunkLevel + 1250 > 50000 ? 50000 : s_dwDrunkLevel + 1250);
    return true;
}

bool NetPedIsUrinating(CPed *pPed)
{
    NetPedState *s = GetState(pPed);
    return s && s->bUrinating;
}

void NetPedStartUrinating(CPed *pPed, bool bLocal)
{
    NetPedState *s = GetState(pPed);
    if (!s || s->bUrinating)
        return;
    if (bLocal)
        NetApplyAnimation(pPed, "PAULNMAC", "PISS_LOOP", 4.0f, true, false, false, false, -1);
    // COMMAND_CREATE_FX_SYSTEM_ON_CHAR "PETROLCAN" ped 0 0.58 -0.08 0 0.01 0, then COMMAND_PLAY_FX_SYSTEM
    CVector vecPos(0.0f, 0.58f, -0.08f);
    CVector vecDir(0.0f, 0.01f, 0.0f);
    RwMatrix mat;
    memset(&mat, 0, sizeof(mat));
    g_fx.CreateMatFromVec(&mat, &vecPos, &vecDir);
    char szName[] = "PETROLCAN";
    s->pPissFx = g_fxMan.CreateFxSystem(szName, &mat, pPed->GetRwMatrix(), true);
    if (s->pPissFx)
        s->pPissFx->Play();
    s->bUrinating = true;
}

void NetPedStopUrinating(CPed *pPed)
{
    NetPedState *s = GetState(pPed);
    if (!s || !s->bUrinating)
        return;
    if (s->pPissFx)
    {
        s->pPissFx->Kill();
        s->pPissFx = nullptr;
    }
    ResetInPlace(pPed);
    s->bUrinating = false;
}

bool NetPedIsDancing(CPed *pPed)
{
    NetPedState *s = GetState(pPed);
    return s && s->bDancing;
}

int NetPedGetDanceStyle(CPed *pPed)
{
    NetPedState *s = GetState(pPed);
    return s ? s->iDanceStyle : 0;
}

void NetPedStartDancing(CPed *pPed, int iStyle, bool bLocal)
{
    NetPedState *s = GetState(pPed);
    if (!s || iStyle < 0 || iStyle > 3)
        return;
    s->bDancing = true;
    s->iDanceStyle = iStyle;
    s->iLastDanceMove = -1;
    if (bLocal)
        NetApplyAnimation(pPed, s_szDanceLibs[iStyle], s_szDanceLoops[iStyle], 16.0f, true, false, false, false, -1);
}

void NetPedStopDancing(CPed *pPed)
{
    NetPedState *s = GetState(pPed);
    if (!s)
        return;
    s->bDancing = false;
    ResetInPlace(pPed);
}

void NetPedProcessDancing(CPed *pPed, const CControllerState &pad)
{
    NetPedState *s = GetState(pPed);
    if (!s || !s->bDancing)
        return;
    int iStyle = s->iDanceStyle;
    if (!NetPedHasNamedAnim(pPed))
        NetApplyAnimation(pPed, s_szDanceLibs[iStyle], s_szDanceLoops[iStyle], 4.0f, true, false, false, false, 0);
    short sV = pad.LeftStickY, sH = pad.LeftStickX;
    int iMove;
    if (sV > 0)
        iMove = sH < 0 ? 4 : (sH > 0 ? 5 : 0);
    else if (sV < 0)
        iMove = sH < 0 ? 6 : (sH > 0 ? 7 : 1);
    else if (sH < 0)
        iMove = 2;
    else if (sH > 0)
        iMove = 3;
    else
        return;
    if (pad.ButtonCross)
        iMove += 8;
    if (s->iLastDanceMove == iMove)
        return;
    s->iLastDanceMove = iMove;
    int iTable = iStyle == 3 ? 2 : (IsFemale(pPed) ? 0 : 1);
    NetApplyAnimation(pPed, s_szDanceLibs[iStyle], s_szDanceMoves[iTable][iMove], 4.0f, false, false, false, false, 0);
}

// ---- bone pose overrides (cuffed / carry) ----

// sa-mp's tables of bone quaternions (bone id, x, y, z, w), raw bits kept as sa-mp has them
static const DWORD s_dwCuffedPose[9][5] = {
    {0x00000009, 0xbf2b14fd, 0x3e38cda7, 0xbf38b8e1, 0xbc4c0bdd}, {0x0000000a, 0x3d2bd2b7, 0x3f07455a, 0x3d9ce0fc, 0x3f583090},
    {0x0000000b, 0xbdcc5543, 0x3f0e6245, 0x3e959429, 0x3f4586fd}, {0x0000000c, 0xbf05aa93, 0xbec5dfa8, 0xbee184a1, 0x3f1ea37b},
    {0x0000000d, 0xb97fda40, 0x00000000, 0x3e9b074a, 0x3f73fb8b}, {0x0000000f, 0x3f23e3c1, 0xbe08e326, 0xbf41388b, 0xbd510d39},
    {0x00000010, 0x3c69ff0d, 0xbf01e00d, 0x3de86163, 0x3f5aa876}, {0x00000011, 0x3e027aea, 0xbf0cee39, 0x3ea91eeb, 0x3f418bc6},
    {0x00000012, 0x3f1470da, 0x3eede311, 0xbe784a0e, 0x3f1fb0a3},
};

static const DWORD s_dwCarryPose[12][5] = {
    {0x00000007, 0x3d440e17, 0xbd80895d, 0x3f147b03, 0x3f4f8f69}, {0x00000009, 0xbf24ab2e, 0xbd978a2b, 0xbf3f8cfc, 0xbe140a28},
    {0x0000000e, 0x00000000, 0x00000000, 0x3dee03b4, 0x3f7e43ee}, {0x00000013, 0x397fda40, 0x00000000, 0x3e2d883c, 0x3f7c4c16},
    {0x0000000a, 0xbe05c422, 0x3f0c8440, 0xbde2070c, 0x3f517657}, {0x0000000b, 0x00000000, 0x00000000, 0xbf1f0175, 0x3f48a1cf},
    {0x0000000c, 0xbf7ca3d7, 0xbd98023a, 0x3cdc0336, 0xbe104253}, {0x0000000d, 0xb97fda40, 0x00000000, 0x3e2d883c, 0x3f7c4c16},
    {0x0000000f, 0x3f25b888, 0x3db5097d, 0xbf3d89be, 0xbe21c865}, {0x00000010, 0x3e368944, 0xbf13e76d, 0xbd8b06c4, 0x3f4b2a39},
    {0x00000011, 0x00000000, 0x00000000, 0xbf1228dd, 0x3f522cba}, {0x00000012, 0xbf768134, 0xbd170a3d, 0xbc68101f, 0x3e88a99b},
};

// the interpolated key frame of a bone node, as sa-mp's CPed::GetBoneQuaternion
static RtQuat *GetBoneQuaternion(CPed *pPed, int iBone)
{
    if (!pPed->m_pRwObject)
        return nullptr;
    RpHAnimHierarchy *pHierarchy = GetAnimHierarchyFromSkinClump((RpClump *)pPed->m_pRwObject);
    if (!pHierarchy)
        return nullptr;
    return (RtQuat *)rtANIMGETINTERPFRAME(pHierarchy->currentAnim, iBone);
}

static void ApplyPoseTable(CPed *pPed, const DWORD (*pTable)[5], int iCount)
{
    for (int i = 0; i < iCount; i++)
    {
        RtQuat *pQuat = GetBoneQuaternion(pPed, (int)pTable[i][0]);
        if (pQuat)
            memcpy(pQuat, &pTable[i][1], 16);
    }
}

// sa-mp's CPed::ApplySecondaryPose (carry)
static void ApplyCarryPose(CPed *pPed)
{
    ApplyPoseTable(pPed, s_dwCarryPose, 12);
    pPed->UpdateRpHAnim();
}

static void RotateBone(CPed *pPed, int iBone, int iAxis, float fAngle)
{
    static const RwV3d axes[3] = {{1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}};
    RtQuat *pQuat = GetBoneQuaternion(pPed, iBone);
    if (pQuat)
        RtQuatRotate(pQuat, &axes[iAxis], fAngle, rwCOMBINEPOSTCONCAT);
}

// sa-mp's CPed::ApplyDancePose (cuffed)
static void ApplyCuffedPose(CPed *pPed)
{
    ApplyPoseTable(pPed, s_dwCuffedPose, 9);
    float fFactor = 0.0f;
    if (RtQuat *pRoot = GetBoneQuaternion(pPed, 0))
    {
        RwV3d vecAxis = {0.0f, 0.0f, 0.0f};
        RwReal fAngle = 0.0f;
        RtQuatQueryRotate(pRoot, &vecAxis, &fAngle);
        fFactor = 1.0f - vecAxis.z;
    }
    CPedModelInfo *pInfo = (CPedModelInfo *)CModelInfo::GetModelInfo(pPed->m_nModelIndex);
    if (pInfo && pInfo->GetModelType() == MI_TYPE_PED &&
        (pInfo->GetDefaultPedType() == PEDTYPE_CIVFEMALE || pInfo->GetDefaultPedType() == PEDTYPE_PROSTITUTE))
    {
        RotateBone(pPed, 9, 1, -6.25f);
        RotateBone(pPed, 9, 0, 12.5f);
        RotateBone(pPed, 15, 1, 6.25f);
        RotateBone(pPed, 15, 0, -12.5f);
    }
    else if (pInfo && pInfo->GetModelType() == MI_TYPE_PED && pInfo->GetMotionAnimGroup() == 124)
    {
        RotateBone(pPed, 9, 1, 10.0f);
        RotateBone(pPed, 9, 0, 25.0f);
        RotateBone(pPed, 15, 1, -10.0f);
        RotateBone(pPed, 15, 0, -25.0f);
    }
    else
    {
        fFactor = fFactor + 0.25f;
        RotateBone(pPed, 9, 1, fFactor * -5.0f);
        RotateBone(pPed, 9, 0, fFactor * 25.0f);
        RotateBone(pPed, 15, 1, fFactor * 5.0f);
        RotateBone(pPed, 15, 0, fFactor * -25.0f);
    }
    pPed->UpdateRpHAnim();
}

// sa-mp's CPed::ProcessAnimationPose
static void ProcessPedPose(CPed *pPed)
{
    NetPedState *s = GetState(pPed);
    if (!s)
        return;
    if (s->bCuffed)
        ApplyCuffedPose(pPed);
    if (s->bCarry)
        ApplyCarryPose(pPed);
}

// sa-mp's CPlayerPool::ProcessPlayerPosesAndAccessories, the poses of every player ped
void NetProcessPedPoses()
{
    CPlayerPool *pPlayerPool = pNetGame ? pNetGame->GetPlayerPool() : nullptr;
    if (!pPlayerPool)
        return;
    if (CPed *pLocal = NetGetLocalPed())
        ProcessPedPose(pLocal);
    for (WORD w = 0; w < MAX_PLAYERS; w++)
    {
        if (!pPlayerPool->GetSlotState(w) || w == pPlayerPool->GetLocalPlayerID())
            continue;
        CRemotePlayer *pRemote = pPlayerPool->GetAt(w);
        if (pRemote && pRemote->GetPlayerPed())
            ProcessPedPose(pRemote->GetPlayerPed());
    }
}

// ---- parachute canopy ----

static void PlayChuteAnim(CObject *pObj, const char *szAnim, float fBlend, bool bLoop)
{
    // COMMAND_PLAY_OBJECT_ANIM with the hold last frame flag
    if (!pObj->m_pRwObject)
        return;
    CAnimBlock *pAnimBlock = CAnimManager::GetAnimationBlock("PARACHUTE");
    CAnimBlendHierarchy *pHier = CAnimManager::GetAnimation(szAnim, pAnimBlock);
    if (!pHier)
        return;
    int32 flags = bLoop ? ABA_FLAG_ISLOOPED : 0;
    if (!RpAnimBlendClumpIsInitialized((RpClump *)pObj->m_pRwObject))
        RpAnimBlendClumpInit((RpClump *)pObj->m_pRwObject);
    CAnimManager::BlendAnimation((RpClump *)pObj->m_pRwObject, pHier, flags, fBlend);
}

// sa-mp's CPed::DestroyParachute: detach and delete the canopy
void NetPedDestroyParachute(CPed *pPed)
{
    NetPedState *s = GetState(pPed);
    if (!s || !s->pChute)
        return;
    CObject *pObject = s->pChute;
    if (pObject->m_pAttachToEntity)
        pObject->DettachEntityFromEntity(0.0f, 0.0f, 0.0f, false);
    pObject->CleanUpOldReference((CEntity **)&s->pChute);
    s->pChute = nullptr;
    CWorld::Remove(pObject);
    CWorld::RemoveReferencesToDeletedObject(pObject);
    delete pObject;
}

// sa-mp's CPed::OpenParachute: false when the canopy can't be created
static bool OpenParachute(CPed *pPed)
{
    NetPedState *s = GetState(pPed);
    if (!s)
        return false;
    if (s->pChute)
        return true;
    if (!NetLoadModel(3131))
        return false;
    // COMMAND_CREATE_OBJECT
    CBaseModelInfo *pModel = CModelInfo::GetModelInfo(3131);
    pModel->SetAlpha(255);
    CObject *pObject = CObject::Create(3131, false);
    if (!pObject)
        return false;
    pObject->ObjectCreatedBy = MISSION_BRAIN_OBJECT;
    CVector vecPos = pPed->GetPosition();
    vecPos.z += pObject->GetDistanceFromCentreOfMassToBaseOfModel();
    pObject->SetPosition(vecPos);
    pObject->SetOrientation(0.0f, 0.0f, 0.0f);
    pObject->UpdateRwMatrix();
    pObject->UpdateRwFrame();
    if (pModel->AsLodAtomicModelInfoPtr())
        pObject->SetupBigBuilding();
    CScriptState::ClearSpaceForMissionEntity(vecPos, pObject);
    CWorld::Add(pObject);
    s->pChute = pObject;
    pObject->RegisterReference((CEntity **)&s->pChute);
    pObject->AttachEntityToEntity(pPed, CVector(0.0f, 0.0f, 0.0f), CVector(0.0f, 0.0f, 0.0f));
    pObject->m_nFlags.bIsVisible = false;
    pObject->SetObjectScale(0.0f);
    PlayChuteAnim(pObject, "PARA_OPEN_O", 1000.0f, false);
    pObject->m_nFlags.bIsVisible = true;
    pObject->SetObjectScale(1.0f);
    return true;
}

// sa-mp's CPed::CheckParachuteWeapon: the canopy goes when the ped no longer holds the parachute
void NetPedCheckParachuteWeapon(CPed *pPed)
{
    NetPedState *s = GetState(pPed);
    if (!s || !s->pChute)
        return;
    if (pPed->GetWeapon()->m_eWeaponType == WEAPONTYPE_PARACHUTE)
        return;
    // COMMAND_DETACH_OBJECT and COMMAND_REMOVE_OBJECT_ELEGANTLY
    CObject *pObject = s->pChute;
    if (pObject->m_pAttachToEntity)
        pObject->DettachEntityFromEntity(0.0f, 0.0f, 0.0f, false);
    CScriptState::CleanUpThisObject(pObject);
    if (pObject->GetRwObject())
        RpClumpForAllAtomics((RpClump *)pObject->m_pRwObject, CClumpModelInfo::SetAtomicRendererCB,
                             (void *)CVisibilityPlugins::RenderFadingClumpCB);
    pObject->m_nObjectFlags.bFadeOut = TRUE;
    pObject->CleanUpOldReference((CEntity **)&s->pChute);
    s->pChute = nullptr;
}

// sa-mp's CPed::ProcessParachuteEvent: remote peds mirror the parachute anims on their canopy
void NetPedProcessParachuteEvent(CPed *pPed, const char *szName)
{
    if (!pPed || pPed->GetWeapon()->m_eWeaponType != WEAPONTYPE_PARACHUTE)
        return;
    if (!strcmp(szName, "PARA_OPEN"))
    {
        if (!OpenParachute(pPed))
            return;
        CPed *pLocal = NetGetLocalPed();
        if (!pLocal)
            return;
        static_assert(SOUND_PARACHUTE_OPEN == 1039, "parachute open sound id");
        const CVector &vecPos = pPed->GetPosition();
        const CVector &vecLocal = pLocal->GetPosition();
        CVector vecSound = (vecPos - vecLocal) * 0.1f + vecLocal;
        AudioEngine.ReportMissionAudioEvent(SOUND_PARACHUTE_OPEN, vecSound);
        return;
    }
    const char *szAnim = nullptr;
    bool bLoop = true;
    if (!strcmp(szName, "PARA_DECEL"))
        szAnim = "PARA_DECEL_O";
    else if (!strcmp(szName, "PARA_FLOAT"))
        szAnim = "PARA_FLOAT_O";
    else if (!strcmp(szName, "PARA_STEERR"))
        szAnim = "PARA_STEERR_O";
    else if (!strcmp(szName, "PARA_STEERL"))
        szAnim = "PARA_STEERL_O";
    else if (!strcmp(szName, "PARA_LAND_WATER"))
    {
        szAnim = "PARA_LAND_WATER_O";
        bLoop = false;
    }
    if (szAnim && OpenParachute(pPed))
        PlayChuteAnim(GetState(pPed)->pChute, szAnim, 1.0f, bLoop);
}

bool NetPedIsCuffed(CPed *pPed)
{
    NetPedState *s = GetState(pPed);
    return s && s->bCuffed;
}

void NetPedSetCuffed(CPed *pPed, bool bOn)
{
    NetPedState *s = GetState(pPed);
    if (s)
        s->bCuffed = bOn;
}

bool NetPedIsCarrying(CPed *pPed)
{
    NetPedState *s = GetState(pPed);
    return s && s->bCarry;
}

void NetPedSetCarrying(CPed *pPed, bool bOn)
{
    NetPedState *s = GetState(pPed);
    if (s)
        s->bCarry = bOn;
}

void NetPedBlockInput(CPed *pPed, CControllerState &pad)
{
    NetPedState *s = GetState(pPed);
    if (!s || (!s->bCuffed && !s->bCarry))
        return;
    pad.ButtonCross = 0;
    if (s->bCarry)
    {
        pad.ButtonSquare = 0;
        pad.ShockButtonL = 0;
    }
    // both also keep the ped unarmed
    if (pPed->GetWeapon()->m_eWeaponType != WEAPONTYPE_UNARMED)
        pPed->SetCurrentWeapon(WEAPONTYPE_UNARMED);
}

bool NetPedHasJetpack(CPed *pPed)
{
    return pPed && pPed->GetPedIntelligence()->GetTaskJetPack() != nullptr;
}

void NetPedSetJetpack(CPed *pPed, bool bOn)
{
    if (!pPed || pPed->m_nPedFlags.bInVehicle)
        return;
    CPedIntelligence *pIntel = pPed->GetPedIntelligence();
    if (bOn && !pIntel->GetTaskJetPack())
        pIntel->AddTaskPrimary(new CTaskSimpleJetPack(nullptr, 10.0f, 0, nullptr), false);
    else if (!bOn && pIntel->GetTaskJetPack())
        pIntel->GetTaskJetPack()->DropJetPack(pPed);
}

bool NetPedUsingCellphone(CPed *pPed)
{
    return pPed && pPed->GetPedIntelligence()->FindTaskPrimaryByType(CTaskTypes::TASK_COMPLEX_USE_MOBILE_PHONE);
}

void NetPedSetCellphone(CPed *pPed, bool bOn)
{
    if (!pPed)
        return;
    CPedIntelligence *pIntel = pPed->GetPedIntelligence();
    if (bOn && !NetPedUsingCellphone(pPed))
        pIntel->AddTaskPrimary(new CTaskComplexUseMobilePhone(-1), false);
    else if (!bOn && NetPedUsingCellphone(pPed))
        pIntel->AddTaskPrimary(nullptr, true);
}

bool NetPedHandsUp(CPed *pPed)
{
    return pPed && pPed->GetPedIntelligence()->FindTaskPrimaryByType(CTaskTypes::TASK_SIMPLE_HANDS_UP);
}

void NetPedSetHandsUp(CPed *pPed, bool bOn)
{
    if (!pPed || pPed->m_nPedFlags.bInVehicle)
        return;
    CPedIntelligence *pIntel = pPed->GetPedIntelligence();
    if (bOn && !NetPedHandsUp(pPed))
        pIntel->AddTaskPrimary(new CTaskSimpleHandsUp(-1), false);
    else if (!bOn && NetPedHandsUp(pPed))
        ResetInPlace(pPed);
}

bool NetPedHasDriveBy(CPed *pPed)
{
    if (!pPed)
        return false;
    CTask *pTask = pPed->GetPedIntelligence()->GetTaskManager().GetTask(TASK_PRIORITY_PRIMARY);
    return pTask && pTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_GANG_DRIVEBY;
}

bool NetPedStartDriveBy(CPed *pPed)
{
    if (!pPed || !pPed->m_nPedFlags.bInVehicle || !pPed->m_pMyVehicle)
        return false;
    eWeaponType eType = pPed->GetWeapon()->m_eWeaponType;
    if (eType == WEAPONTYPE_PARACHUTE)
    {
        pPed->SetCurrentWeapon(WEAPONTYPE_UNARMED);
        return false;
    }
    pPed->SetCurrentWeapon(eType);
    CVector vecTarget(0.0f, 0.0f, 0.0f);
    CTaskSimpleGangDriveBy *pTask =
        new CTaskSimpleGangDriveBy(nullptr, &vecTarget, 300.0f, 20, DRIVEBY_AI_ALL_DIRN, true);
    pTask->SetFromScriptCommand(true);
    pPed->GetPedIntelligence()->GetTaskManager().SetTask(pTask, TASK_PRIORITY_PRIMARY, false);
    return true;
}

void NetPedStopDriveBy(CPed *pPed)
{
    if (NetPedHasDriveBy(pPed))
        pPed->GetPedIntelligence()->GetTaskManager().SetTask(nullptr, TASK_PRIORITY_PRIMARY, false);
}

void NetPedProcessHead(CPed *pPed, const CVector &vecAimFront, int iTime)
{
    NetPedState *s = GetState(pPed);
    if (!s || s->iStuffType || !g_bHeadMove)
        return;
    DWORD dwNow = NetGetTickCount();
    if (dwNow - s->dwHeadDirTick > 1000)
    {
        s->dwHeadDirTick = dwNow;
        s->vecHeadDir = vecAimFront * 20.0f;
    }
    if (dwNow - s->dwHeadTaskTick > 200)
    {
        s->dwHeadTaskTick = dwNow;
        CVector vecTarget = pPed->GetPosition() + s->vecHeadDir;
        RwV3d target = {vecTarget.x, vecTarget.y, vecTarget.z};
        char szID[] = "FollowPedSA";
        g_ikChainMan.LookAt(szID, pPed, nullptr, iTime, -1, &target, false, 0.1f, 500, 3, false);
    }
}

void NetPedSetFightingStyle(CPed *pPed, int iStyle)
{
    if (!pPed)
        return;
    pPed->m_nExtraMeleeCombo = (uint8)iStyle;
    pPed->m_nExtraMeleeComboFlags = 6;
}

DWORD NetGetDrunkLevel()
{
    return s_dwDrunkLevel;
}

void NetSetDrunkLevel(DWORD dwLevel)
{
    s_dwDrunkLevel = dwLevel;
}

// as COMMAND_SET_PLAYER_DRUNKENNESS, only touched on change so scripted drunk visuals survive at 0
static void SetDrunkShake(int iShake)
{
    if (iShake == s_iDrunkShake)
        return;
    s_iDrunkShake = iShake;
    CWorld::Players[0].PlayerPedData.m_nDrunkenness = (UInt8)iShake;
    CWorld::Players[0].PlayerPedData.m_bFadeDrunkenness = false;
    if (!iShake)
        CMBlur::ClearDrunkBlur();
}

void NetProcessDrunk(CPed *pPed)
{
    int iLevel = (int)s_dwDrunkLevel;
    if (iLevel <= 2000)
    {
        if (iLevel > 0)
            s_dwDrunkLevel--;
        SetDrunkShake(0);
        return;
    }
    int iShake = (int)(iLevel * 0.02f);
    if (iShake > 250)
        iShake = 250;
    else if (iShake < 5)
        iShake = 0;
    SetDrunkShake(iShake);

    // drunk steering: random yaw kicks on the driven vehicle every 200ms
    if (pPed && pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle && pPed->m_pMyVehicle->pDriver == pPed)
    {
        CVehicle *pVehicle = pPed->m_pMyVehicle;
        DWORD dwNow = NetGetTickCount();
        if (!s_dwDrunkVehicleTick || dwNow - s_dwDrunkVehicleTick > 200)
        {
            float fDelta = 0.0f;
            int iOutcome = rand() % 40;
            if (iOutcome >= 20)
            {
                fDelta = iLevel < 5000 ? 0.012f : 0.015f;
                if (iOutcome <= 30)
                    fDelta = -fDelta;
            }
            const CVector &vecMove = pVehicle->GetMoveSpeed();
            if (fabsf(vecMove.x) > 0.05f || fabsf(vecMove.y) > 0.05f)
            {
                CVector vecTurn = pVehicle->GetTurnSpeed();
                vecTurn.z += fDelta;
                pVehicle->SetTurnSpeed(vecTurn);
            }
            s_dwDrunkVehicleTick = NetGetTickCount();
        }
    }
    s_dwDrunkLevel--;
}

void NetPedSetWeaponSkill(CPed *pPed, int iSkill, WORD wValue)
{
    if (iSkill < 0 || iSkill >= NET_NUM_WEAPON_SKILLS)
        return;
    if (pPed == NetGetLocalPed())
    {
        CStats::StatTypesFloat[WEAPONTYPE_PISTOL_SKILL + iSkill] = (float)wValue;  // sa-mp writes the stat directly
        return;
    }
    NetPedState *s = GetState(pPed);
    if (!s)
        return;
    if (!s->bHasSkills)
    {
        // skills never sent keep the local ones, as sa-mp's per player copy starts from them
        for (int i = 0; i < NET_NUM_WEAPON_SKILLS; i++)
            s->fSkills[i] = CStats::GetStatValue(WEAPONTYPE_PISTOL_SKILL + i);
        s->bHasSkills = true;
    }
    s->fSkills[iSkill] = (float)wValue;
}

bool NetHook_PedWeaponSkillStat(CPed *pPed, int iStatIndex, float *pfValue)
{
    int iSkill = iStatIndex - WEAPONTYPE_PISTOL_SKILL;
    if (iSkill < 0 || iSkill >= NET_NUM_WEAPON_SKILLS || pPed == NetGetLocalPed())
        return false;
    NetPedState *s = GetState(pPed);
    if (!s || !s->bHasSkills)
        return false;
    *pfValue = s->fSkills[iSkill];
    return true;
}

void NetPedResetState(CPed *pPed)
{
    NetPedState *s = GetState(pPed);
    if (!s)
        return;
    NetPedDropStuff(pPed);
    NetPedDestroyParachute(pPed);
    if (s->pPissFx)
    {
        s->pPissFx->Kill();
        s->pPissFx = nullptr;
    }
    memset(s, 0, sizeof(*s));
}
