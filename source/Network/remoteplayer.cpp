#include "remoteplayer.h"
#include "netutil.h"
#include "nethooks.h"
#include "playerpool.h"
#include "vehiclepool.h"
#include "guiinterface.h"
#include "netanims.h"
#include "netpedstate.h"
#include "objectpool.h"

#include "../Core/World.h"
#include "../Core/Pad.h"
#include "../Core/Camera.h"
#include "../Core/Stats.h"
#include "../Core/Timer.h"
#include "../Renderer/Draw.h"
#include "../FrontEnd/Radar.h"
#include "../Core/Pools.h"
#include "../Peds/copped.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/PedIntelligence.h"
#include "../Vehicles/Vehicle.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/Bike.h"
#include "../Vehicles/Planes.h"
#include "../Vehicles/train.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Task/TaskCar.h"
#include "../Task/TaskCarAccessories.h"
#include "../Task/TaskCarUtils.h"
#include "../Weapons/Weapon.h"
#include "../Weapons/WeaponInfo.h"
#include "../Core/player.h"

#include <math.h>
#include <string.h>

#define FIRST_WEAPON_SKILL_STAT 69
#define NUM_WEAPON_SKILL_STATS 11

// saved local state while a remote ped's control state is swapped in
struct NetSavedControl
{
    CControllerState pad0New, pad0Old, pad1New, pad1Old;
    CVector front, source, sourceBeforeLookBehind, up;
    Int16 mode;
    float fov;
    float aspect;
    float skills[NUM_WEAPON_SKILL_STATS];
};
static_assert(sizeof(NetSavedControl) <= 0x130, "NetSavedControl");

// previous pressed state per game slot, sa-mp keeps it in its CPlayerPed wrapper
static CControllerState s_LastKeys[NET_MAX_GAME_SLOTS];
// keys are applied for the ped and its vehicle in one frame, only advance once a frame
static CControllerState s_PrevKeys[NET_MAX_GAME_SLOTS];
static UInt32 s_KeysFrame[NET_MAX_GAME_SLOTS];

CRemotePlayer::CRemotePlayer()
{
    m_wPlayerID = INVALID_PLAYER_ID;
    m_pPlayerPed = nullptr;
    m_iGameSlot = -1;
    m_pCurrentVehicle = nullptr;
    m_VehicleID = INVALID_VEHICLE_ID;
    m_byteState = PLAYER_STATE_NONE;
    m_byteUpdateFromNetwork = 0;
    m_byteSeatID = 0;
    m_byteTeam = 255; // no team
    m_byteSpecialAction = SPECIAL_ACTION_NONE;
    m_bIsNPC = false;
    m_bShowNameTag = true;
    m_bPassengerDriveByMode = false;
    m_bJetpack = false;
    m_dwAppliedAnimation = 0;
    m_bScriptedAnimation = false;
    m_fReportedHealth = 0.0f;
    m_fReportedArmour = 0.0f;
    m_dwLastRecvTick = 0;
    m_dwLastHeadUpdate = 0;
    m_dwWaitForEntryExitAnims = 0;
    m_dwPlayerColor = 0;
    m_bShowGlobalMarker = false;
    m_sGlobalMarkerPos[0] = m_sGlobalMarkerPos[1] = m_sGlobalMarkerPos[2] = 0;
    m_iGlobalMarker = -1;
    m_bControlStateApplied = false;
    m_SavedPlayerInFocus = 0;
    memset(m_SavedPad, 0, sizeof(m_SavedPad));
    ResetAllSyncAttributes();
}

CRemotePlayer::~CRemotePlayer()
{
    HideGlobalMarker();
    Remove();
}

void CRemotePlayer::ResetAllSyncAttributes()
{
    memset(&m_ofSync, 0, sizeof(m_ofSync));
    memset(&m_icSync, 0, sizeof(m_icSync));
    memset(&m_psSync, 0, sizeof(m_psSync));
    memset(&m_aimSync, 0, sizeof(m_aimSync));
    memset(&m_trSync, 0, sizeof(m_trSync));
    m_icSync.fCarHealth = 1000.0f;
    m_vecOnFootTargetPos = CVector(0.0f, 0.0f, 0.0f);
    m_vecOnFootTargetSpeed = CVector(0.0f, 0.0f, 0.0f);
    m_vecInCarTargetPos = CVector(0.0f, 0.0f, 0.0f);
    m_vecInCarTargetSpeed = CVector(0.0f, 0.0f, 0.0f);
    m_vecPositionInaccuracy = CVector(0.0f, 0.0f, 0.0f);
    m_InCarQuaternion.w = 1.0f;
    m_InCarQuaternion.x = m_InCarQuaternion.y = m_InCarQuaternion.z = 0.0f;
    m_pCurrentVehicle = nullptr;
    m_VehicleID = INVALID_VEHICLE_ID;
    m_byteSeatID = 0;
    m_bPassengerDriveByMode = false;
    m_byteUpdateFromNetwork = 0;
    m_dwLastNetworkTimestamp = pNetGame ? pNetGame->GetTime() : 0;
}

CVehicle *CRemotePlayer::GetVehicle()
{
    if (!pNetGame || m_VehicleID == INVALID_VEHICLE_ID)
        return nullptr;
    return pNetGame->GetVehiclePool()->GetAt(m_VehicleID);
}

void CRemotePlayer::SetState(BYTE byteState)
{
    if (byteState == m_byteState)
        return;
    if (byteState == PLAYER_STATE_DRIVER || byteState == PLAYER_STATE_PASSENGER)
        m_dwWaitForEntryExitAnims = NetGetTickCount();
    m_byteState = byteState;
}

static bool PedIsInVehicle(CPed *pPed)
{
    return pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle;
}

bool CRemotePlayer::IsPaused()
{
    return m_byteState != PLAYER_STATE_NONE && NetGetTickCount() - m_dwLastRecvTick > 2000;
}

void CRemotePlayer::Process()
{
    if (!pNetGame || !m_pPlayerPed || m_byteState == PLAYER_STATE_NONE)
        return;

    CNetVehiclePool *pVehiclePool = pNetGame->GetVehiclePool();
    DWORD dwNow = NetGetTickCount();

    // stale sync: stop pressing keys
    if (dwNow - m_dwLastRecvTick > 3000)
    {
        m_ofSync.lrAnalog = m_ofSync.udAnalog = m_ofSync.wKeys = 0;
        m_icSync.lrAnalog = m_icSync.udAnalog = m_icSync.wKeys = 0;
        m_psSync.lrAnalog = m_psSync.udAnalog = m_psSync.wKeys = 0;
    }

    if (m_byteState == PLAYER_STATE_ONFOOT)
    {
        if (PedIsInVehicle(m_pPlayerPed) && dwNow - m_dwWaitForEntryExitAnims > 1000)
            NetRemovePedFromVehicle(m_pPlayerPed);

        // the position is corrected once per packet, between packets the ped runs on its synced keys
        if (m_byteUpdateFromNetwork && !PedIsInVehicle(m_pPlayerPed))
        {
            m_byteUpdateFromNetwork = 0;
            UpdateOnFootPositionAndSpeed(&m_ofSync.vecPos, &m_ofSync.vecMoveSpeed);
            if (!GetSurfingEntity())
                UpdateOnFootTargetPosition();
            ArmSyncedWeapon(m_ofSync.byteCurrentWeapon & 0x3f);
            HandleAnimations();
            ProcessSpecialActions(m_ofSync.byteSpecialAction);
            // sa-mp drops collision while riding a vehicle and while entering one
            if (GetSurfingEntity())
            {
                if (m_ofSync.wSurfInfo < MAX_VEHICLES)
                    m_pPlayerPed->SetUsesCollision(false);
            }
            else
                m_pPlayerPed->SetUsesCollision(m_ofSync.byteSpecialAction != SPECIAL_ACTION_ENTER_VEHICLE);
        }
        if (!PedIsInVehicle(m_pPlayerPed))
        {
            UpdateOnFootRotation();
            CEntity *pSurf = GetSurfingEntity();
            if (pSurf)
                ApplySurfingMatrix(pSurf);
            const CVector &vecSpeed = m_ofSync.vecMoveSpeed;
            if (vecSpeed.x == 0.0f && vecSpeed.y == 0.0f && vecSpeed.z == 0.0f)
                m_pPlayerPed->SetMoveSpeed(vecSpeed);
            // stale sync: stop in place at the last synced position
            if (dwNow - m_dwLastRecvTick > 3000)
            {
                m_pPlayerPed->SetMoveSpeed(CVector(0.0f, 0.0f, 0.0f));
                m_pPlayerPed->SetPosition(m_ofSync.vecPos);
            }
        }
    }
    else if (m_byteState == PLAYER_STATE_DRIVER || m_byteState == PLAYER_STATE_PASSENGER)
    {
        WORD wVeh = m_byteState == PLAYER_STATE_DRIVER ? m_icSync.VehicleID : m_psSync.VehicleID;
        CVehicle *pVehicle = pVehiclePool->GetAt(wVeh);
        if (!pVehicle)
            return;
        m_VehicleID = wVeh;
        m_pCurrentVehicle = pVehicle;
        NetPedDestroyParachute(m_pPlayerPed);
        m_byteSeatID = m_byteState == PLAYER_STATE_PASSENGER ? m_psSync.GetSeatID() : 0;

        if (!PedIsInVehicle(m_pPlayerPed) || m_pPlayerPed->m_pMyVehicle != pVehicle)
            HandleVehicleEntryExit();

        bool bTrain = NetIsTrainModel(pVehicle->GetModelIndex());
        if (m_byteState == PLAYER_STATE_DRIVER && m_byteUpdateFromNetwork)
        {
            m_byteUpdateFromNetwork = 0;
            float fExtra;
            memcpy(&fExtra, &m_icSync.fTrainSpeed, 4);
            if (bTrain)
                UpdateTrainDriverMatrixAndSpeed(&m_icSync.vecPos, &m_icSync.vecMoveSpeed, fExtra);
            else
                UpdateInCarMatrixAndSpeed(&m_icSync.quat, &m_icSync.vecPos, &m_icSync.vecMoveSpeed);
            ApplyVehicleExtras(pVehicle, fExtra);
            ArmSyncedWeapon(m_icSync.byteCurrentWeapon & 0x3f);
        }
        if (m_byteState == PLAYER_STATE_DRIVER && !bTrain)
            UpdateVehicleRotation();
        // npc drivers stop dead on a zero synced speed
        const CVector &vecIcSpeed = m_icSync.vecMoveSpeed;
        if (m_byteState == PLAYER_STATE_DRIVER && m_bIsNPC && vecIcSpeed.x == 0.0f && vecIcSpeed.y == 0.0f &&
            vecIcSpeed.z == 0.0f)
            pVehicle->SetMoveSpeed(vecIcSpeed);
        if (m_byteState == PLAYER_STATE_PASSENGER && m_byteUpdateFromNetwork && PedIsInVehicle(m_pPlayerPed))
        {
            ArmSyncedWeapon(m_psSync.byteCurrentWeapon & 0x3f);
            if (m_psSync.GetDriveBy() && !NetPedHasDriveBy(m_pPlayerPed))
                NetPedStartDriveBy(m_pPlayerPed);
            else if (!m_psSync.GetDriveBy() && NetPedHasDriveBy(m_pPlayerPed))
                NetPedStopDriveBy(m_pPlayerPed);
            NetPedSetCuffed(m_pPlayerPed, m_psSync.GetCuffed());
        }
        if (m_byteState != PLAYER_STATE_DRIVER)
            m_byteUpdateFromNetwork = 0;
    }

    // remote peds never die locally, the server tells us
    if (m_byteState != PLAYER_STATE_WASTED)
        m_pPlayerPed->m_nHealth = 1000.0f;

    NetPedCheckParachuteWeapon(m_pPlayerPed);
    if (!m_bIsNPC && m_byteState != PLAYER_STATE_WASTED)
        NetPedProcessHead(m_pPlayerPed, m_aimSync.vecAimf1, 1000);
}

void CRemotePlayer::HandleVehicleEntryExit()
{
    if (!m_pCurrentVehicle)
        return;
    if (PedIsInVehicle(m_pPlayerPed))
        NetRemovePedFromVehicle(m_pPlayerPed);
    PutInCurrentVehicle();
}

void CRemotePlayer::PutInCurrentVehicle()
{
    CVehicle *pVehicle = GetVehicle();
    if (!m_pPlayerPed || !pVehicle)
        return;
    if (m_byteState == PLAYER_STATE_DRIVER)
    {
        // car jacked: the local player gets thrown out
        CPed *pLocal = NetGetLocalPed();
        if (pLocal && pVehicle->pDriver == pLocal)
        {
            NetRemovePedFromVehicle(pLocal);
            CVector vecPos = pLocal->GetPosition();
            vecPos.z += 1.0f;
            NetTeleportPed(pLocal, vecPos);
            NetShowGameText("~r~Car Jacked~w~!", 1000, 5);
        }
        CTaskSimpleCarSetPedInAsDriver task(pVehicle, NULL);
        task.SetIsWarpingPedIntoCar();
        task.ProcessPed(m_pPlayerPed);
    }
    else
    {
        int iDoor = CCarEnterExit::ComputeTargetDoorToEnterAsPassenger(*pVehicle, m_byteSeatID ? m_byteSeatID - 1 : 0);
        CTaskSimpleCarSetPedInAsPassenger task(pVehicle, iDoor, NULL);
        task.SetIsWarpingPedIntoCar();
        task.ProcessPed(m_pPlayerPed);
    }
}

void CRemotePlayer::UpdateOnFootPositionAndSpeed(CVector *vecPos, CVector *vecMoveSpeed)
{
    m_vecOnFootTargetPos = *vecPos;
    m_vecOnFootTargetSpeed = *vecMoveSpeed;
    m_pPlayerPed->SetMoveSpeed(*vecMoveSpeed);
}

void CRemotePlayer::UpdateOnFootTargetPosition()
{
    if (!m_pPlayerPed || PedIsInVehicle(m_pPlayerPed))
        return;
    CVector vecPos = m_pPlayerPed->GetPosition();
    CVector vecDelta = m_vecOnFootTargetPos - vecPos;
    m_vecPositionInaccuracy = CVector(fabsf(vecDelta.x), fabsf(vecDelta.y), fabsf(vecDelta.z));
    const CVector &d = m_vecPositionInaccuracy;
    if (d.x <= 0.00001f && d.y <= 0.00001f && d.z <= 0.00001f)
        return;
    // past 2 (z 1) the matrix position is just set, a teleport would flush the ped's tasks
    if (d.x > 2.0f || d.y > 2.0f || d.z > 1.0f)
    {
        m_pPlayerPed->SetPosition(m_vecOnFootTargetPos);
        return;
    }
    CVector vecSpeed = m_pPlayerPed->GetMoveSpeed();
    if (d.x > 0.00001f)
        vecSpeed.x += vecDelta.x * 0.1f;
    if (d.y > 0.00001f)
        vecSpeed.y += vecDelta.y * 0.1f;
    if (d.z > 0.00001f)
        vecSpeed.z += vecDelta.z * 0.1f;
    m_pPlayerPed->SetMoveSpeed(vecSpeed);
}

// every frame: slerp a quarter of the way to the synced rotation, then set the heading from it
void CRemotePlayer::UpdateOnFootRotation()
{
    CMatrix &mat = m_pPlayerPed->GetMatrix();
    NetQuaternion qCur, qOut;
    NetQuatFromMatrix(mat, &qCur);
    NetQuatSlerp(&qOut, &m_ofSync.quat, &qCur, 0.75f);
    CMatrix matRot;
    NetMatrixFromQuat(&qOut, &matRot);
    mat.GetRight() = matRot.GetRight();
    mat.GetForward() = matRot.GetForward();
    mat.GetUp() = matRot.GetUp();
    float fHeading = RADTODEG(atan2f(-mat.GetForward().x, mat.GetForward().y));
    if (fHeading < 0.0f)
        fHeading += 360.0f;
    else if (fHeading >= 360.0f)
        fHeading -= 360.0f;
    NetSetPedHeading(m_pPlayerPed, fHeading);
}

void CRemotePlayer::UpdateInCarMatrixAndSpeed(NetQuaternion *quat, CVector *vecPos, CVector *vecMoveSpeed)
{
    m_InCarQuaternion = *quat;
    NetQuatNormalise(&m_InCarQuaternion);
    m_vecInCarTargetPos = *vecPos;
    m_vecInCarTargetSpeed = *vecMoveSpeed;
    if (m_pCurrentVehicle)
        m_pCurrentVehicle->SetMoveSpeed(*vecMoveSpeed);
    UpdateInCarTargetPosition();
}

// every frame: clamp the turn speed to +-0.02 and slerp a quarter of the way to the synced rotation
void CRemotePlayer::UpdateVehicleRotation()
{
    if (!m_pCurrentVehicle)
        return;
    CVector vecTurn = m_pCurrentVehicle->GetTurnSpeed();
    vecTurn.x = CLAMP(vecTurn.x, -0.02f, 0.02f);
    vecTurn.y = CLAMP(vecTurn.y, -0.02f, 0.02f);
    vecTurn.z = CLAMP(vecTurn.z, -0.02f, 0.02f);
    m_pCurrentVehicle->SetTurnSpeed(vecTurn.x, vecTurn.y, vecTurn.z);

    CMatrix &veh = m_pCurrentVehicle->GetMatrix();
    NetQuaternion qCur, qOut;
    NetQuatFromMatrix(veh, &qCur);
    NetQuatSlerp(&qOut, &m_InCarQuaternion, &qCur, 0.75f);
    NetQuatNormalise(&qOut);
    CMatrix mat;
    NetMatrixFromQuat(&qOut, &mat);
    veh.GetRight() = mat.GetRight();
    veh.GetForward() = mat.GetForward();
    *(CVector *)&veh.xz = *(CVector *)&mat.xz;
}

// on each update: teleport past 8 (z 0.5, 2 for air/boats), else nudge the speed by 6% of the error
void CRemotePlayer::UpdateInCarTargetPosition()
{
    if (!m_pCurrentVehicle)
        return;
    CVector vecPos = m_pCurrentVehicle->GetPosition();
    CVector vecDelta = m_vecInCarTargetPos - vecPos;
    m_vecPositionInaccuracy = CVector(fabsf(vecDelta.x), fabsf(vecDelta.y), fabsf(vecDelta.z));
    const CVector &d = m_vecPositionInaccuracy;
    if (d.x <= 0.05f && d.y <= 0.05f && d.z <= 0.05f)
        return;

    int apr = m_pCurrentVehicle->GetVehicleAppearance();
    float fMaxZ = (apr == APR_PLANE || apr == APR_HELI || apr == APR_BOAT) ? 2.0f : 0.5f;
    if (d.x > 8.0f || d.y > 8.0f || d.z > fMaxZ)
    {
        m_pCurrentVehicle->SetPosition(m_vecInCarTargetPos);
        m_pCurrentVehicle->SetMoveSpeed(m_vecInCarTargetSpeed);
        return;
    }
    CVector vecSpeed = m_pCurrentVehicle->GetMoveSpeed();
    if (d.x > 0.05f)
        vecSpeed.x += vecDelta.x * 0.06f;
    if (d.y > 0.05f)
        vecSpeed.y += vecDelta.y * 0.06f;
    if (d.z > 0.05f)
        vecSpeed.z += vecDelta.z * 0.06f;
    if (fabsf(vecSpeed.x) > 0.01f || fabsf(vecSpeed.y) > 0.01f || fabsf(vecSpeed.z) > 0.01f)
        m_pCurrentVehicle->SetMoveSpeed(vecSpeed);
}

void CRemotePlayer::UpdateTrainDriverMatrixAndSpeed(CVector *vecPos, CVector *vecMoveSpeed, float fSpeed)
{
    if (!m_pCurrentVehicle)
        return;
    CVector vecCur = m_pCurrentVehicle->GetPosition();
    if (fabsf(vecPos->x - vecCur.x) > 10.0f || fabsf(vecPos->y - vecCur.y) > 10.0f)
        m_pCurrentVehicle->Teleport(*vecPos, false);
    m_pCurrentVehicle->SetMoveSpeed(*vecMoveSpeed);
    if (fSpeed >= -100.0f && fSpeed <= 100.0f && m_pCurrentVehicle->GetVehicleType() == VEHICLE_TYPE_TRAIN)
        ((CTrain *)m_pCurrentVehicle)->LinearSpeed = fSpeed;
}

// siren, landing gear, hydra nozzles, bike lean, health and trailer detach from the driver sync
void CRemotePlayer::ApplyVehicleExtras(CVehicle *pVehicle, float fExtra)
{
    int iModel = pVehicle->GetModelIndex();
    int iType = pVehicle->GetVehicleType();
    if (iModel == 520)
        memcpy(&((CAutomobile *)pVehicle)->m_nSuspensionHydraulics, &m_icSync.fTrainSpeed, 4);
    if ((iType == VEHICLE_TYPE_BIKE || iType == VEHICLE_TYPE_BMX) && fExtra >= -1.0f && fExtra <= 1.0f)
        ((CBike *)pVehicle)->RideAnimData.m_fDesiredLeanAngle = fExtra;
    pVehicle->m_nVehicleFlags.bSirenOrAlarm = m_icSync.byteSirenOn != 0;
    if (iType == VEHICLE_TYPE_PLANE)
    {
        CPlane *pPlane = (CPlane *)pVehicle;
        if (m_icSync.byteLandingGearState == 1 && pPlane->m_fLGearAngle == 0.0f)
            pPlane->SetGearUp();
        else if (m_icSync.byteLandingGearState == 0 && pPlane->m_fLGearAngle == 1.0f)
            pPlane->SetGearDown();
    }
    pVehicle->m_nHealth = m_icSync.fCarHealth;
    WORD wTrailer = m_icSync.TrailerID;
    if (!wTrailer || wTrailer >= MAX_VEHICLES)
    {
        CVehicle *pTowed = pVehicle->m_pVehicleBeingTowed;
        if (pTowed && pTowed->m_pTowingVehicle == pVehicle)
            pTowed->BreakTowLink();
    }
}

void CRemotePlayer::ProcessSpecialActions(BYTE byteSpecialAction)
{
    m_byteSpecialAction = byteSpecialAction;
    CPlayerPed *pPed = m_pPlayerPed;
    m_bJetpack = byteSpecialAction == SPECIAL_ACTION_USEJETPACK;
    // sa-mp's CRemotePlayer::ProcessSpecialAction; the duck itself comes from the crouch key
    if (byteSpecialAction != SPECIAL_ACTION_DUCK && pPed->m_nPedFlags.bIsDucking)
        pPed->m_nPedFlags.bIsDucking = false;
    bool bPhone = byteSpecialAction == SPECIAL_ACTION_USECELLPHONE;
    if (bPhone != NetPedUsingCellphone(pPed))
    {
        NetPedSetCellphone(pPed, bPhone);
        return;
    }
    if (m_bJetpack != NetPedHasJetpack(pPed))
    {
        NetPedSetJetpack(pPed, m_bJetpack);
        return;
    }
    bool bHandsUp = byteSpecialAction == SPECIAL_ACTION_HANDSUP;
    if (bHandsUp != NetPedHandsUp(pPed))
        NetPedSetHandsUp(pPed, bHandsUp);
    bool bUrinate = byteSpecialAction == SPECIAL_ACTION_URINATE;
    if (bUrinate && !NetPedIsUrinating(pPed))
        NetPedStartUrinating(pPed, false);
    else if (!bUrinate && NetPedIsUrinating(pPed))
        NetPedStopUrinating(pPed);
    int iStuff = NET_STUFF_NONE;
    switch (byteSpecialAction)
    {
    case SPECIAL_ACTION_DRINK_BEER:
        iStuff = NET_STUFF_BEER;
        break;
    case SPECIAL_ACTION_DRINK_WINE:
        iStuff = NET_STUFF_WINE;
        break;
    case SPECIAL_ACTION_DRINK_SPRUNK:
        iStuff = NET_STUFF_SPRUNK;
        break;
    case SPECIAL_ACTION_SMOKE_CIGGY:
        iStuff = NET_STUFF_CIGAR;
        break;
    }
    if (iStuff && NetPedGetStuff(pPed) != iStuff)
        NetPedGiveStuff(pPed, iStuff);
    if (NetPedGetStuff(pPed))
    {
        if (iStuff)
            NetPedApplyStuff(pPed, false, false);
        else
            NetPedDropStuff(pPed);
    }
    // entering/exiting keep cuffed and carry
    bool bKeep = byteSpecialAction == SPECIAL_ACTION_ENTER_VEHICLE || byteSpecialAction == SPECIAL_ACTION_EXIT_VEHICLE;
    if (byteSpecialAction == SPECIAL_ACTION_CUFFED)
        NetPedSetCuffed(pPed, true);
    else if (!bKeep)
        NetPedSetCuffed(pPed, false);
    if (byteSpecialAction == SPECIAL_ACTION_CARRY)
        NetPedSetCarrying(pPed, true);
    else if (!bKeep)
        NetPedSetCarrying(pPed, false);
}

void CRemotePlayer::HandleAnimations()
{
    DWORD dwAnim = m_ofSync.iCurrentAnimationID;
    if (m_dwAppliedAnimation != dwAnim)
    {
        if (dwAnim)
            NetApplyPackedAnimation(m_pPlayerPed, dwAnim);
        // sa-mp finishes the vending anim when the eat anim stops
        if (!dwAnim && m_dwAppliedAnimation == 0x1804067c)
        {
            NetApplyAnimation(m_pPlayerPed, "VENDING", "VEND_EAT_P", 4.0f, false, false, false, false, -1);
            m_ofSync.iCurrentAnimationID = 0xffffffff;
        }
        dwAnim = m_ofSync.iCurrentAnimationID;
        m_dwAppliedAnimation = dwAnim;
        m_bScriptedAnimation = false;
    }
    // the remote's anim ended: a zero length partial anim stops ours
    if (!m_bScriptedAnimation && !dwAnim && NetPedHasNamedAnim(m_pPlayerPed))
        NetApplyAnimation(m_pPlayerPed, "CARRY", "crry_prtial", 4.0f, false, false, false, false, 0);
}

// wSurfInfo: vehicle id below MAX_VEHICLES, object id + MAX_VEHICLES above
CEntity *CRemotePlayer::GetSurfingEntity()
{
    WORD wID = m_ofSync.wSurfInfo;
    if (m_byteState != PLAYER_STATE_ONFOOT || !wID || wID == 0xffff || wID >= MAX_VEHICLES + MAX_OBJECTS + 1100)
        return nullptr;
    if (wID < MAX_VEHICLES)
        return (CEntity *)pNetGame->GetVehiclePool()->GetAt(wID);
    if (!pNetGame->GetObjectPool())
        return nullptr;
    return (CEntity *)pNetGame->GetObjectPool()->GetAt((WORD)(wID - MAX_VEHICLES));
}

void CRemotePlayer::ApplySurfingMatrix(CEntity *pEntity)
{
    // sa-mp ignores offsets past +-100
    const CVector &vecOff = m_ofSync.vecSurfOffsets;
    if (fabsf(vecOff.x) > 100.0f || fabsf(vecOff.y) > 100.0f || fabsf(vecOff.z) > 100.0f)
        return;
    CVector vecPos = pEntity->GetMatrix() * vecOff;
    m_pPlayerPed->SetPosition(vecPos);
}

void CRemotePlayer::ArmSyncedWeapon(BYTE byteWeapon)
{
    if (byteWeapon >= WEAPONTYPE_LAST_WEAPONTYPE)
        return;
    eWeaponType eType = (eWeaponType)byteWeapon;
    if ((BYTE)m_pPlayerPed->GetWeapon()->m_eWeaponType == byteWeapon)
        return;
    m_pPlayerPed->SetCurrentWeapon(eType);
    if ((BYTE)m_pPlayerPed->GetWeapon()->m_eWeaponType == byteWeapon)
        return;
    // sa-mp gives the weapon with 9999 ammo then arms it
    if (eType != WEAPONTYPE_UNARMED)
    {
        CWeaponInfo *pInfo = CWeaponInfo::GetWeaponInfo(eType, 1);
        if (pInfo && pInfo->GetModelId() > 0)
            NetLoadModel(pInfo->GetModelId());
        m_pPlayerPed->GiveWeapon(eType, 9999, false);
    }
    m_pPlayerPed->SetCurrentWeapon(eType);
}

void CRemotePlayer::StoreSyncData(ONFOOT_SYNC_DATA *pData, DWORD dwTime)
{
    // drop packets older than the last one applied
    if (dwTime && (int)(dwTime - m_dwLastNetworkTimestamp) < 0)
        return;
    m_dwLastNetworkTimestamp = dwTime;
    memcpy(&m_ofSync, pData, sizeof(ONFOOT_SYNC_DATA));
    if ((int)m_ofSync.iCurrentAnimationID < 0)
        m_ofSync.iCurrentAnimationID = 0;
    m_byteSpecialAction = pData->byteSpecialAction;
    m_fReportedHealth = pData->byteHealth;
    m_fReportedArmour = pData->byteArmour;
    m_byteUpdateFromNetwork = 1;
    m_dwLastRecvTick = NetGetTickCount();
    SetState(PLAYER_STATE_ONFOOT);
}

void CRemotePlayer::StoreInCarSyncData(INCAR_SYNC_DATA *pData, DWORD dwTime)
{
    if (dwTime && (int)(dwTime - m_dwLastNetworkTimestamp) < 0)
        return;
    m_dwLastNetworkTimestamp = dwTime;
    memcpy(&m_icSync, pData, sizeof(INCAR_SYNC_DATA));
    m_VehicleID = pData->VehicleID;
    m_fReportedHealth = pData->bytePlayerHealth;
    m_fReportedArmour = pData->bytePlayerArmour;
    m_byteSpecialAction = SPECIAL_ACTION_NONE;
    m_byteUpdateFromNetwork = 1;
    m_dwLastRecvTick = NetGetTickCount();
    SetState(PLAYER_STATE_DRIVER);
}

void CRemotePlayer::StorePassengerSyncData(PASSENGER_SYNC_DATA *pData)
{
    memcpy(&m_psSync, pData, sizeof(PASSENGER_SYNC_DATA));
    m_VehicleID = pData->VehicleID;
    m_bPassengerDriveByMode = pData->GetDriveBy();
    m_fReportedHealth = pData->bytePlayerHealth;
    m_fReportedArmour = pData->bytePlayerArmour;
    m_byteSpecialAction = SPECIAL_ACTION_NONE;
    m_byteUpdateFromNetwork = 1;
    m_dwLastRecvTick = NetGetTickCount();
    SetState(PLAYER_STATE_PASSENGER);
}

void CRemotePlayer::StoreAimSyncData(AIM_SYNC_DATA *pData)
{
    memcpy(&m_aimSync, pData, sizeof(AIM_SYNC_DATA));
    if (!m_pPlayerPed)
        return;
    // sa-mp ignores aim pitches outside +-100
    if (pData->fAimZ >= -100.0f && pData->fAimZ <= 100.0f && m_pPlayerPed->GetPlayerData())
        m_pPlayerPed->GetPlayerData()->m_fLookPitch = pData->fAimZ;
    // 3 reloading, 2 more than one bullet, 0/1 last bullet or none
    CWeapon *pWeapon = m_pPlayerPed->GetWeapon();
    BYTE byteState = pData->GetWeaponState();
    if (byteState == 3)
        pWeapon->m_eState = WEAPONSTATE_RELOADING;
    else if (byteState != 2)
        pWeapon->m_nAmmoInClip = byteState;
    else if (pWeapon->m_nAmmoInClip < 2)
        pWeapon->m_nAmmoInClip = 2;
}

void CRemotePlayer::StoreTrailerSyncData(TRAILER_SYNC_DATA *pData)
{
    memcpy(&m_trSync, pData, sizeof(TRAILER_SYNC_DATA));
    WORD wID = pData->trailerID;
    if (!wID || wID == 0xffff || !pNetGame)
        return;
    CVehicle *pTrailer = pNetGame->GetVehiclePool()->GetAt(wID);
    CVehicle *pTractor = m_pCurrentVehicle;
    if (!pTractor || !pTrailer)
        return;
    if (!NetIsTrailerModel(pTrailer->GetModelIndex()) && pTractor->GetModelIndex() != 525)
        return;
    // COMMAND_ATTACH_TRAILER_TO_CAB
    if (pTractor->m_pVehicleBeingTowed != pTrailer)
        pTrailer->SetTowLink(pTractor, true);

    NetQuaternion q = pData->quat;
    CMatrix mat;
    NetMatrixFromQuat(&q, &mat);
    CMatrix &tm = pTrailer->GetMatrix();
    tm.GetRight() = mat.GetRight();
    tm.GetForward() = mat.GetForward();
    *(CVector *)&tm.xz = *(CVector *)&mat.xz;

    CVector vecCur = pTrailer->GetPosition();
    CVector vecDelta = pData->vecPos - vecCur;
    if (fabsf(vecDelta.x) <= 0.5f && fabsf(vecDelta.y) <= 0.5f && fabsf(vecDelta.z) <= 0.5f)
        return;
    if (fabsf(vecDelta.x) > 6.0f || fabsf(vecDelta.y) > 6.0f || fabsf(vecDelta.z) > 3.0f)
    {
        pTrailer->SetPosition(pData->vecPos);
        pTrailer->SetMoveSpeed(pData->vecMoveSpeed);
        pTrailer->SetTurnSpeed(pData->vecTurnSpeed.x, pData->vecTurnSpeed.y, pData->vecTurnSpeed.z);
        return;
    }
    pTrailer->SetTurnSpeed(pData->vecTurnSpeed.x, pData->vecTurnSpeed.y, pData->vecTurnSpeed.z);
    CVector vecSpeed = pTrailer->GetMoveSpeed();
    if (fabsf(vecDelta.x) > 0.05f)
        vecSpeed.x += vecDelta.x * 0.025f;
    if (fabsf(vecDelta.y) > 0.05f)
        vecSpeed.y += vecDelta.y * 0.025f;
    if (fabsf(vecDelta.z) > 0.05f)
        vecSpeed.z += vecDelta.z * 0.025f;
    pTrailer->SetMoveSpeed(vecSpeed);
}

void CRemotePlayer::StoreUnoccupiedSyncData(UNOCCUPIED_SYNC_DATA *pData)
{
    WORD wID = pData->VehicleID;
    if (!wID || wID == 0xffff || !pNetGame)
        return;
    CVehicle *pVehicle = pNetGame->GetVehiclePool()->GetAt(wID);
    NetVehicle *pNet = pNetGame->GetVehiclePool()->GetNetVehicle(wID);
    if (pNet)
        pNet->wUnoccupiedSyncer = m_wPlayerID;
    if (!pVehicle || pVehicle->pDriver || pVehicle->m_pTowingVehicle)
        return;
    CVector vecCur = pVehicle->GetPosition();
    CVector vecDelta = pData->vecPos - vecCur;
    if (fabsf(vecDelta.x) <= 0.1f && fabsf(vecDelta.y) <= 0.1f && fabsf(vecDelta.z) <= 0.1f)
        return;
    CMatrix &mat = pVehicle->GetMatrix();
    mat.GetRight() = pData->vecRoll;
    mat.GetForward() = pData->vecDirection;
    *(CVector *)&mat.xz = CrossProduct(pData->vecRoll, pData->vecDirection);
    pVehicle->SetTurnSpeed(pData->vecTurnSpeed.x, pData->vecTurnSpeed.y, pData->vecTurnSpeed.z);
    // teleport past 6 (z 3), else 6% speed correction
    if (fabsf(vecDelta.x) > 6.0f || fabsf(vecDelta.y) > 6.0f || fabsf(vecDelta.z) > 3.0f)
    {
        pVehicle->SetPosition(pData->vecPos);
        pVehicle->SetMoveSpeed(pData->vecMoveSpeed);
        return;
    }
    CVector vecSpeed = pData->vecMoveSpeed;
    if (fabsf(vecDelta.x) > 0.05f)
        vecSpeed.x += vecDelta.x * 0.06f;
    if (fabsf(vecDelta.y) > 0.05f)
        vecSpeed.y += vecDelta.y * 0.06f;
    if (fabsf(vecDelta.z) > 0.05f)
        vecSpeed.z += vecDelta.z * 0.06f;
    pVehicle->SetMoveSpeed(vecSpeed);
    if (pNet)
        pNet->bRemoteUnoccupiedSync = true;
}

// sa-mp's UpdateBullet: arm the weapon and fire it from the synced origin at the synced hit for the effects
void CRemotePlayer::StoreBulletSyncData(BULLET_SYNC_DATA *pData)
{
    if (!m_pPlayerPed || !pNetGame)
        return;
    CEntity *pTarget = nullptr;
    if (pData->byteHitType != BULLET_HIT_TYPE_NONE)
    {
        const CVector &o = pData->vecOffsets;
        if (fabsf(o.x) > 300.0f || fabsf(o.y) > 300.0f || fabsf(o.z) > 300.0f)
            return;
        if (pData->byteHitType == BULLET_HIT_TYPE_PLAYER)
        {
            CPlayerPool *pPool = pNetGame->GetPlayerPool();
            if (pData->wHitID == pPool->GetLocalPlayerID())
                pTarget = NetGetLocalPed();
            else
            {
                if (pData->wHitID == m_wPlayerID)
                    return;
                CRemotePlayer *pRemote = pPool->GetAt(pData->wHitID);
                if (pRemote)
                    pTarget = pRemote->GetPlayerPed();
            }
        }
        else if (pData->byteHitType == BULLET_HIT_TYPE_VEHICLE)
            pTarget = pNetGame->GetVehiclePool()->GetAt(pData->wHitID);
    }
    BYTE byteWeapon = pData->byteWeaponID;
    if (byteWeapon >= WEAPONTYPE_LAST_WEAPONTYPE)
        return;
    ArmSyncedWeapon(byteWeapon);
    CWeapon *pWeapon = m_pPlayerPed->GetWeapon();
    if ((BYTE)pWeapon->m_eWeaponType != byteWeapon)
        return;
    // fire whatever the synced reload state says, then put it back
    eWeaponState eState = pWeapon->m_eState;
    int32 nClip = pWeapon->m_nAmmoInClip;
    uint32 nTimer = pWeapon->m_nTimer;
    pWeapon->m_eState = WEAPONSTATE_READY;
    if (pWeapon->m_nAmmoInClip < 1)
        pWeapon->m_nAmmoInClip = 1;
    CVector vecOrigin = pData->vecOrigin;
    CVector vecHit = pData->vecHitPos;
    // lag compensation: aim at where the hit entity is here, through the synced offset, and carry the line on past it
    // as far again so it reaches the entity (sa-mp's shot line of sight hook)
    int iLagComp = pNetGame->GetSettings()->iLagCompensation;
    if (pTarget && (iLagComp == 1 || iLagComp == 2))
    {
        CVector vecPoint = iLagComp == 2 ? pTarget->GetPosition() + pData->vecOffsets
                                         : pTarget->GetMatrix() * pData->vecOffsets;
        vecHit = vecPoint + (vecPoint - vecOrigin);
    }
    pWeapon->Fire(m_pPlayerPed, &vecOrigin, &vecOrigin, pTarget, &vecHit, nullptr);
    pWeapon->m_eState = eState;
    pWeapon->m_nAmmoInClip = nClip;
    pWeapon->m_nTimer = nTimer;
}

void CRemotePlayer::ShowGlobalMarker(short sX, short sY, short sZ)
{
    if (!pNetGame || m_pPlayerPed)
    {
        HideGlobalMarker();
        return;
    }
    m_sGlobalMarkerPos[0] = sX;
    m_sGlobalMarkerPos[1] = sY;
    m_sGlobalMarkerPos[2] = sZ;
    HideGlobalMarker();
    m_iGlobalMarker = CRadar::SetCoordBlip(BLIPTYPE_COORDS, CVector(sX, sY, sZ), 0, BLIPDISPLAY_BLIPONLY, NULL);
    CRadar::ChangeBlipColour(m_iGlobalMarker, GetPlayerColorAsRGBA());
    m_bShowGlobalMarker = true;
}

void CRemotePlayer::HideGlobalMarker()
{
    if (m_iGlobalMarker != -1)
        CRadar::ClearBlip(m_iGlobalMarker);
    m_iGlobalMarker = -1;
    m_bShowGlobalMarker = false;
}

bool CRemotePlayer::Spawn(BYTE byteTeam, int iSkin, CVector *vecPos, float fRotation, DWORD dwColor, BYTE byteFightingStyle)
{
    if (m_pPlayerPed)
        Remove();
    HideGlobalMarker();

    int iSlot = NetAllocGameSlot();
    if (iSlot < 0)
        return false;
    CPlayerPed *pPed = NetCreatePlayerPed(iSlot, iSkin, *vecPos, fRotation);
    if (!pPed)
    {
        NetFreeGameSlot(iSlot);
        return false;
    }
    m_iGameSlot = iSlot;
    m_pPlayerPed = pPed;
    m_byteTeam = byteTeam;
    if (dwColor)
        SetPlayerColor(dwColor);
    memset(&s_LastKeys[iSlot], 0, sizeof(CControllerState));
    memset(&s_PrevKeys[iSlot], 0, sizeof(CControllerState));
    s_KeysFrame[iSlot] = ~0u;
    if (byteFightingStyle != 4)
        NetPedSetFightingStyle(pPed, byteFightingStyle);
    ResetAllSyncAttributes();
    // ped arrow blip when the server shows player markers
    if (m_iArrowMarker != -1)
        CRadar::ClearBlip(m_iArrowMarker);
    m_iArrowMarker = -1;
    if (pNetGame->GetSettings()->iShowPlayerMarkers)
    {
        m_iArrowMarker = CRadar::SetEntityBlip(BLIPTYPE_CHAR, CPools::GetPedPool().GetIndex(pPed), 0,
                                               BLIPDISPLAY_BLIPONLY, (Char *)"");
        CRadar::ChangeBlipColour(m_iArrowMarker, GetPlayerColorAsRGBA());
    }
    m_vecOnFootTargetPos = *vecPos;
    m_fReportedHealth = 100.0f;
    m_dwLastRecvTick = NetGetTickCount();
    m_byteState = PLAYER_STATE_SPAWNED;
    return true;
}

void CRemotePlayer::Remove()
{
    if (m_iArrowMarker != -1)
        CRadar::ClearBlip(m_iArrowMarker);
    m_iArrowMarker = -1;
    if (m_iGameSlot >= 0)
    {
        NetDestroyPlayerPed(m_iGameSlot);
        NetFreeGameSlot(m_iGameSlot);
    }
    m_iGameSlot = -1;
    m_pPlayerPed = nullptr;
    m_byteState = PLAYER_STATE_NONE;
    m_bShowNameTag = true;
    ResetAllSyncAttributes();
}

void CRemotePlayer::HandleDeath()
{
    if (m_pPlayerPed)
        m_pPlayerPed->m_nHealth = 0.0f;
    SetState(PLAYER_STATE_WASTED);
    ResetAllSyncAttributes();
}

void CRemotePlayer::EnterVehicle(WORD wVehicleID, bool bPassenger)
{
    if (!pNetGame || !m_pPlayerPed)
        return;
    CVehicle *pVehicle = pNetGame->GetVehiclePool()->GetAt(wVehicleID);
    if (!pVehicle || PedIsInVehicle(m_pPlayerPed))
        return;
    CTask *pTask;
    if (bPassenger)
        pTask = new CTaskComplexEnterCarAsPassenger(pVehicle, 0, false);
    else
        pTask = new CTaskComplexEnterCarAsDriver(pVehicle);
    m_pPlayerPed->GetPedIntelligence()->AddTaskPrimary(pTask, false);
    m_dwWaitForEntryExitAnims = NetGetTickCount();
}

void CRemotePlayer::ExitVehicle()
{
    if (!m_pPlayerPed || !PedIsInVehicle(m_pPlayerPed))
        return;
    m_pPlayerPed->GetPedIntelligence()->AddTaskPrimary(
        new CTaskComplexLeaveCar(m_pPlayerPed->m_pMyVehicle, 0, 0, true, false), false);
    m_dwWaitForEntryExitAnims = NetGetTickCount();
}

void CRemotePlayer::Say(const char *szText)
{
    if (!pNetGame || !pChatWindow)
        return;
    const char *szName = pNetGame->GetPlayerPool()->GetPlayerName(m_wPlayerID);
    if (szName)
        pChatWindow->AddChatMessage(szName, GetPlayerColorAsARGB(), szText);
}

void CRemotePlayer::SetPlayerColor(DWORD dwColor)
{
    m_dwPlayerColor = dwColor;
    NetSetPlayerColor(m_wPlayerID, dwColor);
    if (m_iGlobalMarker != -1)
        CRadar::ChangeBlipColour(m_iGlobalMarker, dwColor);
    if (m_iArrowMarker != -1)
        CRadar::ChangeBlipColour(m_iArrowMarker, dwColor);
}

// sa-mp reads the shared colour table, so an unset colour is the id's palette entry
DWORD CRemotePlayer::GetPlayerColorAsRGBA()
{
    return NetGetPlayerColor(m_wPlayerID);
}

// alpha forced opaque as sa-mp, a hidden marker colour still shows the name
DWORD CRemotePlayer::GetPlayerColorAsARGB()
{
    return (NetGetPlayerColor(m_wPlayerID) >> 8) | 0xff000000;
}

float CRemotePlayer::GetDistanceFromLocalPlayer()
{
    CPed *pLocal = NetGetLocalPed();
    if (!m_pPlayerPed || !pLocal)
        return 10000.0f;
    return (m_pPlayerPed->GetPosition() - pLocal->GetPosition()).Magnitude();
}

float CRemotePlayer::GetDistanceFromRemotePlayer(CRemotePlayer *pFromPlayer)
{
    if (!pFromPlayer || !m_pPlayerPed || !pFromPlayer->m_pPlayerPed)
        return 10000.0f;
    return (m_pPlayerPed->GetPosition() - pFromPlayer->m_pPlayerPed->GetPosition()).Magnitude();
}

// sa-mp CPed::SetKeys: synced key word to an engine controller state
static void BuildControllerState(CControllerState &out, const CControllerState &last, WORD lr, WORD ud, WORD keys, bool bInVehicle, bool bJetpack)
{
    memset(&out, 0, sizeof(out));
    out.LeftStickX = (Int16)lr;
    out.LeftStickY = (Int16)ud;
    if (keys & 0x1) out.LeftShoulder1 = 255;
    if ((keys & 0x2) && bInVehicle) out.ShockButtonL = 255;
    if (keys & 0x4) out.ButtonCircle = 255;
    if (keys & 0x8) out.ButtonCross = 255;
    if ((keys & 0x10) && !bJetpack) out.ButtonTriangle = 255;
    if (keys & 0x20) out.ButtonSquare = 255;
    if (keys & 0x40) out.RightShoulder2 = 255;
    if (keys & 0x80) out.RightShoulder1 = 255;
    if (keys & 0x100) out.LeftShoulder2 = 255;
    if (keys & 0x200) out.ShockButtonR = 255;
    if (keys & 0x400) out.m_bPedWalk = 255;
    int ry = (keys >> 11) & 3;
    out.RightStickY = ry == 2 ? 128 : ry == 1 ? -128 : 0;
    int rx = (keys >> 13) & 3;
    out.RightStickX = rx == 2 ? 128 : rx == 1 ? -128 : 0;
    (void)last;
}

void CRemotePlayer::ApplyControlState(bool bSwapFocus)
{
    if (m_bControlStateApplied || !m_pPlayerPed || m_iGameSlot < 0)
        return;
    NetSavedControl *s = (NetSavedControl *)m_SavedPad;
    CPad *pad0 = CPad::GetPad(0);
    CPad *pad1 = CPad::GetPad(1);
    s->pad0New = pad0->NewState;
    s->pad0Old = pad0->OldState;
    s->pad1New = pad1->NewState;
    s->pad1Old = pad1->OldState;

    WORD lr, ud, keys;
    if (m_byteState == PLAYER_STATE_DRIVER)
        lr = m_icSync.lrAnalog, ud = m_icSync.udAnalog, keys = m_icSync.wKeys;
    else if (m_byteState == PLAYER_STATE_PASSENGER)
        lr = m_psSync.lrAnalog, ud = m_psSync.udAnalog, keys = m_psSync.wKeys;
    else
        lr = m_ofSync.lrAnalog, ud = m_ofSync.udAnalog, keys = m_ofSync.wKeys;

    CControllerState &last = s_LastKeys[m_iGameSlot];
    CControllerState &prev = s_PrevKeys[m_iGameSlot];
    if (s_KeysFrame[m_iGameSlot] != CTimer::m_FrameCounter)
    {
        CControllerState now;
        BuildControllerState(now, last, lr, ud, keys, PedIsInVehicle(m_pPlayerPed), m_bJetpack);
        prev = last;
        last = now;
        s_KeysFrame[m_iGameSlot] = CTimer::m_FrameCounter;
    }
    // remote peds are PEDTYPE_PLAYER2 and read pad 1, engine code also reads pad 0 for the focused player
    pad0->NewState = pad1->NewState = last;
    pad0->OldState = pad1->OldState = prev;

    m_SavedPlayerInFocus = CWorld::PlayerInFocus;
    if (bSwapFocus)
        CWorld::PlayerInFocus = (uint8)m_iGameSlot;

    // aim: sa-mp swaps TheCamera.Cams[0]
    CCam &cam = TheCamera.Cams[0];
    s->front = cam.Front;
    s->source = cam.Source;
    s->sourceBeforeLookBehind = cam.SourceBeforeLookBehind;
    s->up = cam.Up;
    s->mode = cam.Mode;
    s->fov = cam.FOV;
    s->aspect = CDraw::GetAspectRatio();
    for (int i = 0; i < NUM_WEAPON_SKILL_STATS; i++)
    {
        s->skills[i] = CStats::StatTypesFloat[FIRST_WEAPON_SKILL_STAT + i];
        CStats::StatTypesFloat[FIRST_WEAPON_SKILL_STAT + i] = 999.0f;
    }

    cam.Front = m_aimSync.vecAimf1;
    cam.Source = m_aimSync.vecAimPos;
    cam.SourceBeforeLookBehind = m_aimSync.vecAimPos;
    CVector vecRight = CrossProduct(cam.Front, CVector(0.0f, 0.0f, 1.0f));
    vecRight.Normalise();
    cam.Up = CrossProduct(vecRight, cam.Front);
    cam.Mode = m_aimSync.byteCamMode;
    cam.FOV = m_aimSync.GetCamExtZoom() * (1.0f / 63.0f) * 35.0f + 35.0f;
    CDraw::SetAspectRatio(m_aimSync.aspect_ratio * (1.0f / 255.0f) + 1.0f);

    m_bControlStateApplied = true;
}

void CRemotePlayer::RestoreControlState()
{
    if (!m_bControlStateApplied)
        return;
    NetSavedControl *s = (NetSavedControl *)m_SavedPad;
    CPad *pad0 = CPad::GetPad(0);
    CPad *pad1 = CPad::GetPad(1);
    pad0->NewState = s->pad0New;
    pad0->OldState = s->pad0Old;
    pad1->NewState = s->pad1New;
    pad1->OldState = s->pad1Old;
    CWorld::PlayerInFocus = m_SavedPlayerInFocus;

    CCam &cam = TheCamera.Cams[0];
    cam.Front = s->front;
    cam.Source = s->source;
    cam.SourceBeforeLookBehind = s->sourceBeforeLookBehind;
    cam.Up = s->up;
    cam.Mode = s->mode;
    cam.FOV = s->fov;
    CDraw::SetAspectRatio(s->aspect);
    for (int i = 0; i < NUM_WEAPON_SKILL_STATS; i++)
        CStats::StatTypesFloat[FIRST_WEAPON_SKILL_STAT + i] = s->skills[i];

    m_bControlStateApplied = false;
}

bool NetHook_PlayerPedProcessControlBegin(CPlayerPed *pPed)
{
    if (!pNetGame || !pPed)
        return false;
    int iSlot = NetFindGameSlot(pPed);
    if (iSlot == 0)
    {
        // cuffed / carry block buttons of the local pad (sa-mp's ped process hook)
        NetPedBlockInput(pPed, CPad::GetPad(0)->NewState);
        return false;
    }
    if (iSlot < NET_FIRST_REMOTE_SLOT)
        return false;
    CRemotePlayer *pRemote = pNetGame->GetPlayerPool()->FindRemotePlayerFromGameSlot(iSlot);
    if (!pRemote)
        return false;
    pRemote->ApplyControlState();
    return true;
}

void NetHook_PlayerPedProcessControlEnd(CPlayerPed *pPed)
{
    if (!pNetGame || !pPed)
        return;
    CRemotePlayer *pRemote = pNetGame->GetPlayerPool()->FindRemotePlayerFromGameSlot(NetFindGameSlot(pPed));
    if (pRemote)
        pRemote->RestoreControlState();
}

// sa-mp hooks.cpp remote vehicle hook: the vehicle reads its remote driver's synced pad (bike ai, drive-by,
// player engine audio); focus stays local so the remote car isn't treated as the local player's
bool NetHook_VehicleProcessControlBegin(CVehicle *pVehicle)
{
    if (!pNetGame || !pVehicle || !pVehicle->pDriver)
        return false;
    int iSlot = NetFindGameSlot(pVehicle->pDriver);
    if (iSlot < NET_FIRST_REMOTE_SLOT)
        return false;
    CRemotePlayer *pRemote = pNetGame->GetPlayerPool()->FindRemotePlayerFromGameSlot(iSlot);
    if (!pRemote || pRemote->IsControlStateApplied())
        return false;
    pRemote->ApplyControlState(false);
    return true;
}

void NetHook_VehicleProcessControlEnd(CVehicle *pVehicle)
{
    if (!pNetGame || !pVehicle || !pVehicle->pDriver)
        return;
    CRemotePlayer *pRemote = pNetGame->GetPlayerPool()->FindRemotePlayerFromGameSlot(NetFindGameSlot(pVehicle->pDriver));
    if (pRemote)
        pRemote->RestoreControlState();
}
