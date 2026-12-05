#include "../Collision/Collision.h"
#include "localplayer.h"
#include "netutil.h"
#include "nethooks.h"
#include "playerpool.h"
#include "remoteplayer.h"
#include "vehiclepool.h"
#include "objectpool.h"
#include "pedattachments.h"
#include "actorpool.h"
#include "guiinterface.h"
#include "gui/guibase.h"
#include "netanims.h"
#include "netpedstate.h"

#include "../Core/World.h"
#include "../Core/Pad.h"
#include "../Core/Camera.h"
#include "../Core/player.h"
#include "../Core/Game.h"
#include "../Core/Pools.h"
#include "../Control/restart.h"
#include "../FrontEnd/Hud.h"
#include "../Renderer/Draw.h"
#include "../Scripts/ScriptState.h"
#include "../Audio/AudioEngine.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PedType.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Vehicles/Vehicle.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/Bike.h"
#include "../Vehicles/Planes.h"
#include "../Vehicles/train.h"
#include "../Objects/Object.h"
#include "../Weapons/Weapon.h"
#include "../Weapons/WeaponInfo.h"
#include "../Task/TaskTypes.h"
#include "../Task/TaskCar.h"
#include "../Task/TaskAnims.h"
#include "../Task/TaskBasic.h"
#include "../Task/TaskJumpFall.h"

#include <math.h>
#include <string.h>

int iNetModeNormalOnfootSendRate = 30;
int iNetModeNormalIncarSendRate = 30;
int iNetModeFiringSendRate = 30;
int iNetModeSendMultiplier = 2;

#define NETMODE_LAN_SEND_RATE 15
#define NETMODE_NOPED_SEND_RATE 1000
#define UNOCCUPIED_SYNC_RANGE 90.0f
#define DAMAGE_SCALE 0.33f
#define PASSENGER_ENTRY_RANGE 8.0f
#define CAMERA_TARGET_RANGE 70.0f
#define SURFING_TIMEOUT 2000
#define SURFING_MAX_DISTANCE 30.0f
#define TRAIN_EXIT_OFFSET 2.5f

// sa-mp key bits
#define KEY_ACTION 1
#define KEY_CROUCH 2
#define KEY_FIRE 4
#define KEY_SPRINT 8
#define KEY_SECONDARY_ATTACK 16
#define KEY_JUMP 32
#define KEY_LOOK_RIGHT 64
#define KEY_HANDBRAKE 128
#define KEY_LOOK_LEFT 256
#define KEY_SUBMISSION 512
#define KEY_WALK 1024
#define KEY_ANALOG_UP 2048
#define KEY_ANALOG_DOWN 4096
#define KEY_ANALOG_LEFT 8192
#define KEY_ANALOG_RIGHT 16384

#define MODEL_HYDRA 520
#define MODEL_RCCAM 594
#define MODEL_VORTEX_NET 539
#define MODEL_TRAIN_FREIGHT 537
#define MODEL_TRAIN_PASSENGER 538
#define MODEL_TRAIN_TRAM 449
#define MODEL_NO_ENTRY 570

static RakClientInterface *Rak()
{
    return pNetGame->GetRakClient();
}

static bool IsTrainModel(int iModel)
{
    return iModel == MODEL_TRAIN_FREIGHT || iModel == MODEL_TRAIN_PASSENGER || iModel == MODEL_TRAIN_TRAM;
}

// sa-mp's CVehicle::IsTrainPart, engines and carriages
static bool IsTrainPart(int iModel)
{
    return IsTrainModel(iModel) || iModel == 569 || iModel == MODEL_NO_ENTRY;
}

static bool IsRCModel(int iModel)
{
    return iModel == 441 || iModel == 464 || iModel == 465 || iModel == 501 || iModel == 564 || iModel == 594;
}

// sa-mp's CVehicle::HasTurret
static bool HasTurret(int iModel)
{
    return iModel == 432 || iModel == 564 || iModel == 407 || iModel == 601;
}

// health and armour bytes: truncated through __int64, low byte kept (no clamp)
static BYTE PackFloat(float f)
{
    return (BYTE)(DWORD)(__int64)f;
}

// sa-mp's CPed::GetAim: conversation yes, no and group back keys
static BYTE GetAim()
{
    const CControllerState &s = CPad::GetPad(0)->NewState;
    if (s.DPadRight)
        return 1;
    if (s.DPadLeft)
        return 2;
    return s.DPadDown ? 3 : 0;
}

// sa-mp's CPed::IsPassenger: not the driver, or in a train carriage
static bool IsPassenger(CPed *pPed)
{
    CVehicle *pVehicle = pPed->m_pMyVehicle;
    return pVehicle && pPed->m_nPedFlags.bInVehicle &&
           (pVehicle->pDriver != pPed || pVehicle->GetModelIndex() == MODEL_NO_ENTRY ||
            pVehicle->GetModelIndex() == 569);
}

// sa-mp's CPlayerPool::Find, remote players only
static WORD FindRemotePlayer(CEntity *pEntity)
{
    if (!pEntity || !pEntity->GetIsTypePed() || pEntity == (CEntity *)NetGetLocalPed())
        return INVALID_PLAYER_ID;
    return pNetGame->GetPlayerPool()->FindRemotePlayerIDFromPed((CPed *)pEntity);
}

// sa-mp's GameResolveDamagePlayer: a vehicle resolves to the first player in it
static WORD ResolveDamagePlayer(CEntity *pEntity)
{
    if (!pEntity)
        return INVALID_PLAYER_ID;
    WORD wPlayer = FindRemotePlayer(pEntity);
    if (wPlayer != INVALID_PLAYER_ID || !pEntity->GetIsTypeVehicle())
        return wPlayer;
    WORD wVehicle = pNetGame->GetVehiclePool()->FindIDFromGtaPtr(pEntity);
    if (wVehicle == INVALID_VEHICLE_ID)
        return INVALID_PLAYER_ID;
    CPlayerPool *pPool = pNetGame->GetPlayerPool();
    for (int i = 0; i <= pPool->GetLastPlayerId(); i++)
    {
        CRemotePlayer *pRemote = pPool->GetSlotState((WORD)i) ? pPool->GetAt((WORD)i) : nullptr;
        if (pRemote && pRemote->GetVehicleID() == wVehicle)
            return (WORD)i;
    }
    return INVALID_PLAYER_ID;
}

static void PlaySound(int iSound)
{
    // opcode 018c
    CVector vecZero(0.0f, 0.0f, 0.0f);
    AudioEngine.ReportMissionAudioEvent((UInt16)iSound, vecZero);
}

static void SetPlayerControllable(bool bControllable)
{
    // opcode 01b4
    CWorld::Players[0].MakePlayerSafe(!bControllable, 10.0f);
}

// sa-mp's CGame::CountUsedPlayerSlots: remote player peds in game slots 2..209
static int CountUsedPlayerSlots()
{
    int iCount = 0;
    for (int i = NET_FIRST_REMOTE_SLOT; i < NET_MAX_GAME_SLOTS; i++)
        if (CWorld::Players[i].pPed)
            iCount++;
    return iCount;
}

CLocalPlayer::CLocalPlayer()
{
    m_dwPlayerColor = 0;
    m_bFirstSpawn = true;
    m_bClassSelectionActive = false;
    m_bHasSpawnInfo = false;
    m_iSelectedClass = 0;
    m_bWaitingForSpawnRequestReply = false;
    m_bClearedToSpawn = false;
    m_bClassSelectionActive = false;
    m_dwInitialSelectionTick = NetGetTickCount();
    m_dwLastSpawnSelectionTick = NetGetTickCount();
    memset(&m_SpawnInfo, 0, sizeof(m_SpawnInfo));
    ResetData();
}

CLocalPlayer::~CLocalPlayer()
{
}

void CLocalPlayer::ResetData()
{
    m_bIsActive = false;
    m_bIsWasted = false;
    m_bHasSpawnInfo = false;
    m_bWantsAnotherClass = false;
    m_bWaitingForSpawnRequestReply = false;
    m_iSelectedClass = 0;
    m_bIsSpectating = false;
    m_byteSpectateMode = 1;
    m_byteSpectateType = 0;
    m_dwSpectateID = 0xFFFFFFFF;
    m_bSpectateProcessed = false;
    m_byteTeam = 0xFF;
    m_wAimedPlayer = INVALID_PLAYER_ID;
    m_wAimedActor = INVALID_ACTOR_ID;
    m_wLastVehicleID = INVALID_VEHICLE_ID;
    m_wCurrentVehicleID = INVALID_VEHICLE_ID;
    m_bInRCMode = false;
    m_byteLastInterior = 0;

    memset(&m_OnFootData, 0, sizeof(m_OnFootData));
    memset(&m_InCarData, 0, sizeof(m_InCarData));
    memset(&m_PassengerData, 0, sizeof(m_PassengerData));
    memset(&m_TrailerData, 0, sizeof(m_TrailerData));
    memset(&m_AimData, 0, sizeof(m_AimData));

    DWORD dwNow = NetGetTickCount();
    m_dwLastSendTick = dwNow;
    m_dwLastSendSpecTick = dwNow;
    m_dwLastAimSendTick = dwNow;
    m_dwLastStatsUpdateTick = dwNow;
    m_dwLastWeaponsUpdateTick = dwNow;
    m_dwLastHeadUpdate = dwNow;
    m_dwLastChangedDataTick = dwNow;
    m_dwLastUnoccupiedSyncTick = dwNow;
    m_iLastStatsMoney = 0;
    m_iLastStatsAmmo = 0;
    memset(m_byteLastWeapon, 0, sizeof(m_byteLastWeapon));
    memset(m_dwLastAmmo, 0, sizeof(m_dwLastAmmo));
    m_byteCurrentWeapon = 0;
    m_bPassengerDriveByMode = false;

    m_pSurfingEntity = nullptr;
    m_bSurfLocked = false;
    m_dwSurfContactState = 0;
    m_wSurfingID = INVALID_VEHICLE_ID;
    m_vecSurfOffset = CVector(0.0f, 0.0f, 0.0f);
    m_dwLastSurfTick = 0;
    m_byteSurfMode = 0;

    m_wDamageVehicle = INVALID_VEHICLE_ID;
    m_dwLastPanelDamage = 0;
    m_dwLastDoorDamage = 0;
    m_byteLastLightDamage = 0;
    m_byteLastTireDamage = 0;

    m_byteSpecialAction = SPECIAL_ACTION_NONE;
    m_dwTrainCamTick = 0;
    m_dwLastCameraTargetTick = dwNow;
    for (int i = 0; i < 4; i++)
        m_wCameraTarget[i] = 0xFFFF;
    m_dwZoneDisplayTick = 0;
    m_dwLastPassengerEntryTick = 0;
    m_byteLastSpecWeapon = 0;
}

CPlayerPed *CLocalPlayer::GetPed()
{
    return NetGetLocalPed();
}

WORD CLocalPlayer::GetKeys(WORD *pLR, WORD *pUD)
{
    CPad *pPad = CPad::GetPad(0);
    CControllerState &s = pPad->NewState;
    WORD wKeys = 0;

    if (pLR)
        *pLR = (WORD)s.LeftStickX;
    if (pUD)
        *pUD = (WORD)s.LeftStickY;

    // sa-mp reads the local ped: look keys only in a vehicle, no secondary attack on a jetpack, no fire on an
    // empty ammo weapon
    CPlayerPed *pPed = NetGetLocalPed();
    bool bInVehicle = pPed && pPed->m_nPedFlags.bInVehicle;
    bool bJetpack = false;
    bool bCanFire = true;
    if (pPed)
    {
        CTask *pPrimary = bInVehicle ? nullptr : pPed->GetPedIntelligence()->GetTaskPrimary();
        bJetpack = pPrimary && pPrimary->GetTaskType() == CTaskTypes::TASK_SIMPLE_JETPACK;
        CWeapon *pWeapon = pPed->GetWeapon();
        DWORD dwWeapon = (DWORD)pWeapon->m_eWeaponType;
        bCanFire = !(dwWeapon > 15 && dwWeapon != WEAPONTYPE_PARACHUTE && !pWeapon->m_nAmmoTotal);
    }

    if (s.LeftShoulder1)
        wKeys |= KEY_ACTION;
    if (s.ShockButtonL)
        wKeys |= KEY_CROUCH;
    if (bCanFire && s.ButtonCircle)
        wKeys |= KEY_FIRE;
    if (s.ButtonCross)
        wKeys |= KEY_SPRINT;
    if (!bJetpack && s.ButtonTriangle)
        wKeys |= KEY_SECONDARY_ATTACK;
    if (s.ButtonSquare)
        wKeys |= KEY_JUMP;
    if (bInVehicle && s.RightShoulder2)
        wKeys |= KEY_LOOK_RIGHT;
    if (s.RightShoulder1)
        wKeys |= KEY_HANDBRAKE;
    if (bInVehicle && s.LeftShoulder2)
        wKeys |= KEY_LOOK_LEFT;
    if (s.ShockButtonR)
        wKeys |= KEY_SUBMISSION;
    if (s.m_bPedWalk)
        wKeys |= KEY_WALK;
    if (s.RightStickY < 0)
        wKeys |= KEY_ANALOG_UP;
    if (s.RightStickY > 0)
        wKeys |= KEY_ANALOG_DOWN;
    if (s.RightStickX < 0)
        wKeys |= KEY_ANALOG_LEFT;
    if (s.RightStickX > 0)
        wKeys |= KEY_ANALOG_RIGHT;
    return wKeys;
}

// one tick shared by on foot, in car, passenger, aim and trailer data, as sa-mp
bool CLocalPlayer::HasDataChanged(const void *pNew, void *pOld, int iSize)
{
    DWORD dwNow = NetGetTickCount();
    if (dwNow - m_dwLastChangedDataTick > 500 || memcmp(pNew, pOld, iSize))
    {
        memcpy(pOld, pNew, iSize);
        m_dwLastChangedDataTick = dwNow;
        return true;
    }
    return false;
}

// keep the old quaternion when it barely moved, as sa-mp does
static void StabiliseQuat(NetQuaternion *pNew, const NetQuaternion *pOld)
{
    if (fabsf(pNew->w - pOld->w) < 0.00001f && fabsf(pNew->x - pOld->x) < 0.00001f &&
        fabsf(pNew->y - pOld->y) < 0.00001f && fabsf(pNew->z - pOld->z) < 0.00001f)
        *pNew = *pOld;
}

int CLocalPlayer::GetOptimumOnFootSendRate()
{
    if (!GetPed())
        return NETMODE_NOPED_SEND_RATE;
    if (pNetGame->GetLanMode())
        return NETMODE_LAN_SEND_RATE;
    return iNetModeNormalOnfootSendRate + CountUsedPlayerSlots();
}

int CLocalPlayer::GetOptimumInCarSendRate()
{
    if (!GetPed())
        return NETMODE_NOPED_SEND_RATE;
    if (pNetGame->GetLanMode())
        return NETMODE_LAN_SEND_RATE;
    return iNetModeNormalIncarSendRate + CountUsedPlayerSlots();
}

BYTE CLocalPlayer::GetSpecialAction()
{
    CPlayerPed *pPed = GetPed();
    if (!pPed)
        return SPECIAL_ACTION_NONE;
    CPedIntelligence *pIntel = pPed->GetPedIntelligence();

    if (NetPedHasJetpack(pPed))
        return SPECIAL_ACTION_USEJETPACK;
    if (NetPedIsDancing(pPed))
        return (BYTE)(SPECIAL_ACTION_DANCE1 + NetPedGetDanceStyle(pPed));
    if (NetPedHandsUp(pPed))
        return SPECIAL_ACTION_HANDSUP;
    if (NetPedUsingCellphone(pPed) || pPed->m_nPedFlags.bUsingMobilePhone)
        return SPECIAL_ACTION_USECELLPHONE;
    if (NetPedIsUrinating(pPed))
        return SPECIAL_ACTION_URINATE;
    if (pPed->m_nPedFlags.bIsDucking)
        return SPECIAL_ACTION_DUCK;

    CTask *pPrimary = pIntel->GetTaskPrimary();
    if (pPrimary)
    {
        int iType = pPrimary->GetTaskType();
        if (iType == CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER ||
            iType == CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER)
            return SPECIAL_ACTION_ENTER_VEHICLE;
        if (iType == CTaskTypes::TASK_COMPLEX_LEAVE_CAR)
            return SPECIAL_ACTION_EXIT_VEHICLE;
    }

    switch (NetPedGetStuff(pPed))
    {
    case NET_STUFF_BEER:
        return SPECIAL_ACTION_DRINK_BEER;
    case NET_STUFF_WINE:
        return SPECIAL_ACTION_DRINK_WINE;
    case NET_STUFF_SPRUNK:
        return SPECIAL_ACTION_DRINK_SPRUNK;
    case NET_STUFF_CIGAR:
        return SPECIAL_ACTION_SMOKE_CIGGY;
    }
    if (NetPedIsCuffed(pPed))
        return SPECIAL_ACTION_CUFFED;
    if (NetPedIsCarrying(pPed))
        return SPECIAL_ACTION_CARRY;
    return SPECIAL_ACTION_NONE;
}

void CLocalPlayer::ApplySpecialAction(BYTE byteSpecialAction)
{
    CPlayerPed *pPed = GetPed();
    if (!pPed)
        return;
    bool bInVehicle = pPed->m_nPedFlags.bInVehicle;

    switch (byteSpecialAction)
    {
    case SPECIAL_ACTION_NONE:
        if (NetPedIsDancing(pPed))
            NetPedStopDancing(pPed);
        if (NetPedUsingCellphone(pPed))
            NetPedSetCellphone(pPed, false);
        if (NetPedIsUrinating(pPed))
            NetPedStopUrinating(pPed);
        if (NetPedGetStuff(pPed))
            NetPedDropStuff(pPed);
        if (NetPedHasJetpack(pPed))
            NetPedSetJetpack(pPed, false);
        NetPedSetCuffed(pPed, false);
        NetPedSetCarrying(pPed, false);
        break;
    case SPECIAL_ACTION_USEJETPACK:
        NetPedSetJetpack(pPed, true);
        break;
    case SPECIAL_ACTION_DANCE1:
    case SPECIAL_ACTION_DANCE2:
    case SPECIAL_ACTION_DANCE3:
    case SPECIAL_ACTION_DANCE4:
        NetPedStartDancing(pPed, byteSpecialAction - SPECIAL_ACTION_DANCE1, true);
        break;
    case SPECIAL_ACTION_HANDSUP:
        NetPedSetHandsUp(pPed, true);
        break;
    case SPECIAL_ACTION_USECELLPHONE:
        if (!bInVehicle)
            NetPedSetCellphone(pPed, true);
        break;
    case SPECIAL_ACTION_STOPUSECELLPHONE:
        NetPedSetCellphone(pPed, false);
        break;
    case SPECIAL_ACTION_DRINK_BEER:
        if (!bInVehicle)
            NetPedGiveStuff(pPed, NET_STUFF_BEER);
        break;
    case SPECIAL_ACTION_SMOKE_CIGGY:
        if (!bInVehicle)
            NetPedGiveStuff(pPed, NET_STUFF_CIGAR);
        break;
    case SPECIAL_ACTION_DRINK_WINE:
        if (!bInVehicle)
            NetPedGiveStuff(pPed, NET_STUFF_WINE);
        break;
    case SPECIAL_ACTION_DRINK_SPRUNK:
        if (!bInVehicle)
            NetPedGiveStuff(pPed, NET_STUFF_SPRUNK);
        break;
    case SPECIAL_ACTION_CUFFED:
        NetPedSetCuffed(pPed, true);
        break;
    case SPECIAL_ACTION_CARRY:
        NetPedSetCarrying(pPed, true);
        break;
    case SPECIAL_ACTION_URINATE:
        if (!bInVehicle)
            NetPedStartUrinating(pPed, true);
        break;
    }
    m_byteSpecialAction = byteSpecialAction;
}

// per frame upkeep of the special actions (sa-mp's CLocalPlayer::Process)
void CLocalPlayer::ProcessSpecialActions()
{
    CPlayerPed *pPed = GetPed();
    if (!pPed)
        return;
    const CControllerState &pad = CPad::GetPad(0)->NewState;
    bool bTriangle = pad.ButtonTriangle != 0;
    bool bInVehicle = pPed->m_nPedFlags.bInVehicle;
    if (NetPedIsDancing(pPed))
    {
        NetPedProcessDancing(pPed, pad);
        if (bTriangle || bInVehicle)
            NetPedStopDancing(pPed);
    }
    if (NetPedHandsUp(pPed) && bTriangle)
        NetPedSetHandsUp(pPed, false);
    if (NetPedIsUrinating(pPed) && (bTriangle || bInVehicle))
        NetPedStopUrinating(pPed);
    if (NetPedGetStuff(pPed))
    {
        if (!bTriangle && !bInVehicle)
            NetPedApplyStuff(pPed, true, pad.ButtonCircle != 0);
        else
            NetPedDropStuff(pPed);
    }
}

void CLocalPlayer::SendOnFootFullSyncData()
{
    CPlayerPed *pPed = GetPed();
    if (!pPed)
        return;

    ONFOOT_SYNC_DATA ofSync;
    memset(&ofSync, 0, sizeof(ofSync));

    ofSync.wKeys = GetKeys(&ofSync.lrAnalog, &ofSync.udAnalog);
    ofSync.vecPos = pPed->GetPosition();
    NetQuatFromMatrix(pPed->GetMatrix(), &ofSync.quat);
    StabiliseQuat(&ofSync.quat, &m_OnFootData.quat);
    ofSync.byteHealth = PackFloat(pPed->m_nHealth);
    ofSync.byteArmour = PackFloat(pPed->m_nArmour);
    ofSync.byteCurrentWeapon = (BYTE)(GetAim() << 6) | ((BYTE)pPed->GetWeapon()->m_eWeaponType & 0x3F);
    ofSync.byteSpecialAction = GetSpecialAction();
    ofSync.vecMoveSpeed = pPed->GetMoveSpeed();

    if (m_byteSurfMode)
    {
        ofSync.vecSurfOffsets = m_vecSurfOffset;
        ofSync.wSurfInfo = m_wSurfingID;
    }

    // latched every frame in Process
    ofSync.iCurrentAnimationID = m_dwAnimation;
    m_bAnimationSent = true;

    if (HasDataChanged(&ofSync, &m_OnFootData, sizeof(ofSync)))
    {
        RakNet::BitStream bs;
        bs.Write((BYTE)ID_NET_PLAYER_SYNC);
        bs.Write((char *)&ofSync, sizeof(ofSync));
        Rak()->Send(&bs, HIGH_PRIORITY, UNRELIABLE_SEQUENCED, 1);
    }
}

void CLocalPlayer::SendInCarFullSyncData()
{
    CPlayerPed *pPed = GetPed();
    if (!pPed || !pPed->m_nPedFlags.bInVehicle || !pPed->m_pMyVehicle)
        return;
    CVehicle *pVehicle = pPed->m_pMyVehicle;
    WORD wVehicleID = pNetGame->GetVehiclePool()->FindIDFromGtaPtr(pVehicle);
    if (wVehicleID == INVALID_VEHICLE_ID)
        return;

    INCAR_SYNC_DATA icSync;
    memset(&icSync, 0, sizeof(icSync));

    icSync.VehicleID = wVehicleID;
    icSync.wKeys = GetKeys(&icSync.lrAnalog, &icSync.udAnalog);
    NetQuatFromMatrix(pVehicle->GetMatrix(), &icSync.quat);
    StabiliseQuat(&icSync.quat, &m_InCarData.quat);
    icSync.vecPos = pVehicle->GetPosition();
    icSync.vecMoveSpeed = pVehicle->GetMoveSpeed();
    icSync.fCarHealth = pVehicle->m_nHealth;
    icSync.bytePlayerHealth = PackFloat(pPed->m_nHealth);
    icSync.bytePlayerArmour = PackFloat(pPed->m_nArmour);
    icSync.byteCurrentWeapon = (BYTE)(GetAim() << 6) | ((BYTE)pPed->GetWeapon()->m_eWeaponType & 0x3F);
    icSync.byteSirenOn = pVehicle->m_nVehicleFlags.bSirenOrAlarm ? 1 : 0;

    int iModel = pVehicle->GetModelIndex();
    int iType = pVehicle->GetVehicleType();
    if (iType == VEHICLE_TYPE_PLANE)
        icSync.byteLandingGearState = ((CPlane *)pVehicle)->m_fLGearAngle != 0.0f ? 1 : 0;

    WORD wTrailerID = INVALID_VEHICLE_ID;
    CVehicle *pTrailer = pVehicle->m_pVehicleBeingTowed;
    if (pTrailer && pTrailer->m_pTowingVehicle == pVehicle)
        wTrailerID = pNetGame->GetVehiclePool()->FindIDFromGtaPtr(pTrailer);
    icSync.TrailerID = wTrailerID == INVALID_VEHICLE_ID ? 0 : wTrailerID;

    float fExtra = 0.0f;
    if (iModel == MODEL_HYDRA)
    {
        // nozzle angle and its previous value, as one dword
        memcpy(&icSync.fTrainSpeed, &((CAutomobile *)pVehicle)->m_nSuspensionHydraulics, 4);
    }
    else if (IsTrainModel(iModel))
    {
        fExtra = ((CTrain *)pVehicle)->LinearSpeed;
        memcpy(&icSync.fTrainSpeed, &fExtra, 4);
    }
    else if (iType == VEHICLE_TYPE_BIKE || iType == VEHICLE_TYPE_BMX)
    {
        fExtra = ((CBike *)pVehicle)->RideAnimData.m_fLeanAngle;
        memcpy(&icSync.fTrainSpeed, &fExtra, 4);
    }

    if (HasDataChanged(&icSync, &m_InCarData, sizeof(icSync)))
    {
        RakNet::BitStream bs;
        bs.Write((BYTE)ID_NET_VEHICLE_SYNC);
        bs.Write((char *)&icSync, sizeof(icSync));
        Rak()->Send(&bs, HIGH_PRIORITY, UNRELIABLE_SEQUENCED, 1);
    }

    if (wTrailerID != INVALID_VEHICLE_ID)
        SendTrailerData(wTrailerID);

    // turret vehicles send aim with every in car send
    DWORD dwNow = NetGetTickCount();
    if (HasTurret(iModel) || dwNow - m_dwLastAimSendTick > 1000)
    {
        m_dwLastAimSendTick = dwNow;
        SendAimSyncData();
    }
}

void CLocalPlayer::SendTrailerData(WORD wTrailerID)
{
    CVehicle *pTrailer = pNetGame->GetVehiclePool()->GetAt(wTrailerID);
    if (!pTrailer)
        return;

    TRAILER_SYNC_DATA trSync;
    memset(&trSync, 0, sizeof(trSync));
    trSync.trailerID = wTrailerID;
    trSync.vecPos = pTrailer->GetPosition();
    NetQuatFromMatrix(pTrailer->GetMatrix(), &trSync.quat);
    trSync.vecMoveSpeed = pTrailer->GetMoveSpeed();
    trSync.vecTurnSpeed = pTrailer->GetTurnSpeed();

    if (HasDataChanged(&trSync, &m_TrailerData, sizeof(trSync)))
    {
        RakNet::BitStream bs;
        bs.Write((BYTE)ID_NET_TRAILER_SYNC);
        bs.Write((char *)&trSync, sizeof(trSync));
        Rak()->Send(&bs, HIGH_PRIORITY, UNRELIABLE_SEQUENCED, 1);
    }
}

// sa-mp's CPed::GetVehicleSeatIndex: driver 0, passengers 1..7, -1 when not driving
BYTE CLocalPlayer::GetPassengerSeat(CVehicle *pVehicle)
{
    CPlayerPed *pPed = GetPed();
    if (pPed->GetPedState() != PED_DRIVING || !pVehicle)
        return 0xFF;
    if (pVehicle->pDriver == pPed)
        return 0;
    for (int i = 0; i < 7; i++)
        if (pVehicle->pPassengers[i] == pPed)
            return (BYTE)(i + 1);
    return 0xFF;
}

void CLocalPlayer::SendPassengerFullSyncData()
{
    CPlayerPed *pPed = GetPed();
    if (!pPed || !pPed->m_pMyVehicle)
        return;
    CVehicle *pVehicle = pPed->m_pMyVehicle;
    WORD wVehicleID = pNetGame->GetVehiclePool()->FindIDFromGtaPtr(pVehicle);
    if (wVehicleID == INVALID_VEHICLE_ID)
        return;

    PASSENGER_SYNC_DATA psSync;
    memset(&psSync, 0, sizeof(psSync));
    psSync.VehicleID = wVehicleID;
    psSync.SetSeatFlags(GetPassengerSeat(pVehicle), m_bPassengerDriveByMode, NetPedIsCuffed(pPed));
    psSync.byteCurrentWeapon = (BYTE)(GetAim() << 6) | ((BYTE)pPed->GetWeapon()->m_eWeaponType & 0x3F);
    psSync.bytePlayerHealth = PackFloat(pPed->m_nHealth);
    psSync.bytePlayerArmour = PackFloat(pPed->m_nArmour);
    psSync.wKeys = GetKeys(&psSync.lrAnalog, &psSync.udAnalog);
    psSync.vecPos = pPed->GetPosition();

    if (HasDataChanged(&psSync, &m_PassengerData, sizeof(psSync)))
    {
        RakNet::BitStream bs;
        bs.Write((BYTE)ID_NET_PASSENGER_SYNC);
        bs.Write((char *)&psSync, sizeof(psSync));
        Rak()->Send(&bs, HIGH_PRIORITY, UNRELIABLE_SEQUENCED, 1);
    }

    DWORD dwNow = NetGetTickCount();
    if (dwNow - m_dwLastAimSendTick > (DWORD)(m_bPassengerDriveByMode ? 100 : 1000))
    {
        m_dwLastAimSendTick = dwNow;
        SendAimSyncData();
    }
}

void CLocalPlayer::SendAimSyncData()
{
    CPlayerPed *pPed = GetPed();
    if (!pPed)
        return;

    // sa-mp reads Cams[0] (0xb6f1a8 mode, 0xb6f32c front and source), not the active cam
    CCam &cam = TheCamera.Cams[0];
    AIM_SYNC_DATA aimSync;
    memset(&aimSync, 0, sizeof(aimSync));
    aimSync.byteCamMode = (BYTE)cam.Mode;
    aimSync.vecAimf1 = cam.Front;
    aimSync.vecAimPos = cam.Source;
    // sa-mp sends the ped's look pitch, which the remote's aiming reads back
    aimSync.fAimZ = pPed->GetPlayerData() ? pPed->GetPlayerData()->m_fLookPitch : 0.0f;
    // (fov - 35) / 35 and (aspect - 1), scaled and truncated through __int64
    DWORD dwZoom = (DWORD)(__int64)((double)((cam.FOV - 35.0f) / 35.0f) * 63.0);
    aimSync.SetCamExtZoom((BYTE)(dwZoom & 0x3F));
    aimSync.aspect_ratio = (BYTE)(DWORD)(__int64)((double)(CDraw::GetAspectRatio() - 1.0f) * 255.0);

    // reloading 3, otherwise the ammo in the clip capped at 2
    CWeapon *pWeapon = pPed->GetWeapon();
    DWORD dwState;
    if (pWeapon->m_eState == WEAPONSTATE_RELOADING)
        dwState = 3;
    else
    {
        dwState = (DWORD)pWeapon->m_nAmmoInClip;
        if (dwState > 1)
            dwState = 2;
    }
    aimSync.SetWeaponState((BYTE)dwState);

    if (HasDataChanged(&aimSync, &m_AimData, sizeof(aimSync)))
    {
        RakNet::BitStream bs;
        bs.Write((BYTE)ID_NET_AIM_SYNC);
        bs.Write((char *)&aimSync, sizeof(aimSync));
        Rak()->Send(&bs, HIGH_PRIORITY, UNRELIABLE_SEQUENCED, 1);
    }
}

void CLocalPlayer::SendUnoccupiedData(WORD wVehicleID, BYTE byteSeat)
{
    CVehicle *pVehicle = pNetGame->GetVehiclePool()->GetAt(wVehicleID);
    CPlayerPed *pPed = GetPed();
    if (!pVehicle || !pPed)
        return;
    UNOCCUPIED_SYNC_DATA unSync;
    memset(&unSync, 0, sizeof(unSync));
    CMatrix &mat = pVehicle->GetMatrix();
    unSync.VehicleID = wVehicleID;
    unSync.byteSeatID = byteSeat;
    unSync.vecRoll = mat.GetRight();
    unSync.vecDirection = mat.GetForward();
    unSync.vecPos = pVehicle->GetPosition();
    unSync.vecMoveSpeed = pVehicle->GetMoveSpeed();
    unSync.vecTurnSpeed = pVehicle->GetTurnSpeed();
    unSync.fHealth = pVehicle->m_nHealth;

    RakNet::BitStream bs;
    bs.Write((BYTE)ID_NET_UNOCCUPIED_SYNC);
    bs.Write((char *)&unSync, sizeof(unSync));
    Rak()->Send(&bs, HIGH_PRIORITY, UNRELIABLE_SEQUENCED, 1);

    if (NetVehicle *pNet = pNetGame->GetVehiclePool()->GetNetVehicle(wVehicleID))
    {
        pNet->wUnoccupiedSyncer = pNetGame->GetPlayerPool()->GetLocalPlayerID();
        pNet->bLocalUnoccupiedSync = true;
    }
}

// sa-mp: a passenger syncs the vehicle it sits in, otherwise the closest player within 90 does
bool CLocalPlayer::ProcessUnoccupiedSync(WORD wVehicleID, CVehicle *pVehicle)
{
    CPlayerPed *pPed = GetPed();
    if (!pVehicle || !pPed || IsTrainPart(pVehicle->GetModelIndex()))
        return false;
    bool bClear = pVehicle->pDriver && pVehicle->pDriver->m_nPedFlags.bInVehicle;
    if (!bClear)
    {
        // CEntity::GetDistanceToLocalPlayer measures from the camera while spectating or in rc mode
        CVector vecFrom = (m_bIsSpectating || m_bInRCMode) ? TheCamera.GetPosition() : pPed->GetPosition();
        CVector vecSpeed = pVehicle->GetMoveSpeed();
        bool bStill = vecSpeed.x == 0.0f && vecSpeed.y == 0.0f && vecSpeed.z == 0.0f;
        bClear = (pVehicle->GetPosition() - vecFrom).Magnitude() > UNOCCUPIED_SYNC_RANGE || bStill ||
                 pVehicle->m_pTowingVehicle;
    }
    if (bClear)
    {
        if (NetVehicle *pNet = pNetGame->GetVehiclePool()->GetNetVehicle(wVehicleID))
            pNet->bLocalUnoccupiedSync = pNet->bRemoteUnoccupiedSync = false;
        return false;
    }
    // the first player ped passenger syncs it
    for (int i = 0; i < 8; i++)
    {
        CPed *pPassenger = pVehicle->pPassengers[i];
        if (pPassenger && pPassenger->GetPedType() == PEDTYPE_PLAYER1)
        {
            if (pPassenger != pPed)
                return false;
            SendUnoccupiedData(wVehicleID, (BYTE)(i + 1));
            return true;
        }
    }
    // closest player, ties go to the lower id; id 0 always sets the first distance
    CPlayerPool *pPool = pNetGame->GetPlayerPool();
    int iLocal = pPool->GetLocalPlayerID();
    int iLargest = pPool->GetLastPlayerId() < iLocal ? iLocal : pPool->GetLastPlayerId();
    int iClosest = 0;
    float fBest = 100000.0f;
    for (int i = 0; i <= iLargest; i++)
    {
        CPed *pCheck;
        if (i == iLocal)
            pCheck = pPed;
        else
        {
            CRemotePlayer *pRemote = pPool->GetSlotState((WORD)i) ? pPool->GetAt((WORD)i) : nullptr;
            pCheck = pRemote ? pRemote->GetPlayerPed() : nullptr;
        }
        if (!pCheck)
            continue;
        float fDist = (pVehicle->GetPosition() - pCheck->GetPosition()).Magnitude();
        if (!i)
            fBest = fDist;
        else if (fDist < fBest)
        {
            fBest = fDist;
            iClosest = i;
        }
    }
    if (iClosest != iLocal || fBest > UNOCCUPIED_SYNC_RANGE)
        return false;
    SendUnoccupiedData(wVehicleID, 0);
    return true;
}

void CLocalPlayer::SendSpectatorData()
{
    SPECTATOR_SYNC_DATA spSync;
    memset(&spSync, 0, sizeof(spSync));
    spSync.wKeys = GetKeys(&spSync.lrAnalog, &spSync.udAnalog);
    // the camera matrix position
    spSync.vecPos = TheCamera.GetPosition();

    RakNet::BitStream bs;
    bs.Write((BYTE)ID_NET_SPECTATOR_SYNC);
    bs.Write((char *)&spSync, sizeof(spSync));
    Rak()->Send(&bs, HIGH_PRIORITY, UNRELIABLE, 1);
}

void CLocalPlayer::SendStatsUpdate()
{
    RakNet::BitStream bs;
    int iMoney = CWorld::Players[0].Score;
    DWORD dwDrunk = NetGetDrunkLevel();
    bs.Write((BYTE)ID_NET_STATS_UPDATE);
    bs.Write(iMoney);
    bs.Write(dwDrunk);
    Rak()->Send(&bs, HIGH_PRIORITY, UNRELIABLE, 0);
}

// sa-mp's CPed::GetDeathInfo
BYTE CLocalPlayer::GetDeathInfo(WORD *pKiller)
{
    *pKiller = INVALID_PLAYER_ID;
    CPlayerPed *pPed = GetPed();
    if (!pPed)
        return 0xFF;
    BYTE byteReason = (BYTE)pPed->LastDamagedWeaponType;
    if (byteReason == WEAPONTYPE_DROWNING)
        return byteReason;
    bool bDirect = byteReason < 43 || byteReason == 50 || byteReason == 51;
    CEntity *pDamager = pPed->pLastDamageEntity;
    if (!(bDirect || byteReason == 49 || byteReason == 54) || !pDamager)
        return 0xFF;
    if (bDirect)
    {
        WORD wID = FindRemotePlayer(pDamager);
        if (wID != INVALID_PLAYER_ID)
        {
            *pKiller = wID;
            return byteReason;
        }
    }
    if (pDamager->GetIsTypeVehicle() && pNetGame->GetVehiclePool()->FindIDFromGtaPtr(pDamager) != INVALID_VEHICLE_ID)
    {
        WORD wID = FindRemotePlayer(((CVehicle *)pDamager)->pDriver);
        if (wID != INVALID_PLAYER_ID)
        {
            *pKiller = wID;
            return byteReason;
        }
    }
    else if (byteReason == 54)
        return byteReason;
    return 0xFF;
}

void CLocalPlayer::SendWastedNotification()
{
    WORD wKiller;
    BYTE byteReason = GetDeathInfo(&wKiller);

    RakNet::BitStream bs;
    bs.Write(byteReason);
    bs.Write(wKiller);
    Rak()->RPC(&RPC_Death, &bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0, false);
}

void CLocalPlayer::SendBulletSyncData(BULLET_SYNC_DATA *pData)
{
    RakNet::BitStream bs;
    bs.Write((BYTE)ID_NET_BULLET_SYNC);
    bs.Write((char *)pData, sizeof(BULLET_SYNC_DATA));
    Rak()->Send(&bs, HIGH_PRIORITY, UNRELIABLE_SEQUENCED, 0);
}

void CLocalPlayer::SendTakeDamage(WORD wPlayerID, float fDamage, int iWeapon, int iBodyPart)
{
    RakNet::BitStream bs;
    bs.Write(true);
    bs.Write(wPlayerID);
    bs.Write(fDamage);
    bs.Write(iWeapon);
    bs.Write(iBodyPart);
    Rak()->RPC(&RPC_GiveTakeDamage, &bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0, false);
}

void CLocalPlayer::SendGiveDamage(WORD wPlayerID, float fDamage, int iWeapon, int iBodyPart)
{
    RakNet::BitStream bs;
    bs.Write(false);
    bs.Write(wPlayerID);
    bs.Write(fDamage);
    bs.Write(iWeapon);
    bs.Write(iBodyPart);
    Rak()->RPC(&RPC_GiveTakeDamage, &bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0, false);
}

void CLocalPlayer::SendGiveActorDamage(WORD wActorID, float fDamage, int iWeapon, int iBodyPart)
{
    RakNet::BitStream bs;
    bs.Write(false);
    bs.Write(wActorID);
    bs.Write(fDamage);
    bs.Write(iWeapon);
    bs.Write(iBodyPart);
    Rak()->RPC(&RPC_GiveActorDamage, &bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0, false);
}

void CLocalPlayer::SendEnterVehicleNotification(WORD wVehicleID, bool bPassenger)
{
    RakNet::BitStream bs;
    bs.Write(wVehicleID);
    bs.Write((BYTE)(bPassenger ? 1 : 0));
    Rak()->RPC(&RPC_EnterVehicle, &bs, HIGH_PRIORITY, RELIABLE_SEQUENCED, 0, false);

    CVehicle *pVehicle = pNetGame->GetVehiclePool()->GetAt(wVehicleID);
    if (pVehicle && IsTrainPart(pVehicle->GetModelIndex()))
    {
        // opcode 0158, follow the train while boarding
        TheCamera.TakeControl(pVehicle, 3, 2, 1);
        m_dwTrainCamTick = NetGetTickCount();
    }
}

void CLocalPlayer::SendExitVehicleNotification(WORD wVehicleID)
{
    CPlayerPed *pPed = GetPed();
    CVehicle *pVehicle = pNetGame->GetVehiclePool()->GetAt(wVehicleID);
    if (!pVehicle)
        return;

    if (pPed && !IsPassenger(pPed))
        m_wLastVehicleID = wVehicleID;
    if (IsTrainPart(pVehicle->GetModelIndex()))
        TheCamera.RestoreWithJumpCut();
    if (IsRCModel(pVehicle->GetModelIndex()))
        return;

    RakNet::BitStream bs;
    bs.Write(wVehicleID);
    Rak()->RPC(&RPC_ExitVehicle, &bs, HIGH_PRIORITY, RELIABLE_SEQUENCED, 0, false);
}

void CLocalPlayer::SendInteriorChange(BYTE byteInterior)
{
    RakNet::BitStream bs;
    bs.Write(byteInterior);
    Rak()->RPC(&RPC_SetInteriorId, &bs, HIGH_PRIORITY, RELIABLE, 0, false);
}

void CLocalPlayer::SendVehicleDamage(WORD wVehicleID)
{
    CVehicle *pVehicle = pNetGame->GetVehiclePool()->GetAt(wVehicleID);
    if (!pVehicle)
        return;

    // panels, doors and lights only for an exact CAutomobile; tires for it and CBike (not bmx), else 0
    DWORD dwPanels = 0, dwDoors = 0;
    BYTE byteLights = 0, byteTires = 0;
    if (pVehicle->GetVehicleType() == VEHICLE_TYPE_CAR)
    {
        CDamageManager &dm = ((CAutomobile *)pVehicle)->Damage;
        dwPanels = dm.m_Panels;
        dwDoors = dm.m_Door[0] | (dm.m_Door[1] << 8) | (dm.m_Door[2] << 16) | (dm.m_Door[3] << 24);
        byteLights = (BYTE)dm.m_Lights;
        byteTires = (BYTE)(((dm.m_Wheel[0] ? 1 : 0) << 3) | ((dm.m_Wheel[1] ? 1 : 0) << 2) |
                           ((dm.m_Wheel[2] ? 1 : 0) << 1) | (dm.m_Wheel[3] ? 1 : 0));
    }
    else if (pVehicle->GetVehicleType() == VEHICLE_TYPE_BIKE)
    {
        CBike *pBike = (CBike *)pVehicle;
        byteTires = (BYTE)(((pBike->m_nWheelStatus[0] ? 1 : 0) << 1) | (pBike->m_nWheelStatus[1] ? 1 : 0));
    }

    if (wVehicleID != m_wDamageVehicle)
    {
        // new vehicle, take its state as the baseline
        m_wDamageVehicle = wVehicleID;
        m_dwLastPanelDamage = dwPanels;
        m_dwLastDoorDamage = dwDoors;
        m_byteLastLightDamage = byteLights;
        m_byteLastTireDamage = byteTires;
        return;
    }
    if (dwPanels == m_dwLastPanelDamage && dwDoors == m_dwLastDoorDamage && byteLights == m_byteLastLightDamage &&
        byteTires == m_byteLastTireDamage)
        return;

    m_dwLastPanelDamage = dwPanels;
    m_dwLastDoorDamage = dwDoors;
    m_byteLastLightDamage = byteLights;
    m_byteLastTireDamage = byteTires;

    RakNet::BitStream bs;
    bs.Write(wVehicleID);
    bs.Write(dwPanels);
    bs.Write(dwDoors);
    bs.Write(byteLights);
    bs.Write(byteTires);
    Rak()->RPC(&RPC_DamageVehicle, &bs, HIGH_PRIORITY, RELIABLE, 0, false);
}

void CLocalPlayer::UpdateWeapons()
{
    CPlayerPed *pPed = GetPed();
    if (!pPed)
        return;

    // sa-mp's CPed::GetAimedPed: the free aim target at 0x79c, only with a clump
    CPed *pTarget = pPed->GetRwObject() ? pPed->m_pMouseLockOnRecruitPed : nullptr;
    WORD wPlayer = FindRemotePlayer(pTarget);
    WORD wActor = INVALID_ACTOR_ID;
    if (pTarget && pNetGame->GetActorPool())
        wActor = pNetGame->GetActorPool()->FindIDFromGtaPtr(pTarget);

    // a new target sends at once, otherwise a weapon change or 100ms
    BYTE byteWeapon = (BYTE)pPed->GetWeapon()->m_eWeaponType;
    bool bChanged = false;
    if (wPlayer != m_wAimedPlayer || wActor != m_wAimedActor)
    {
        m_wAimedPlayer = wPlayer;
        m_wAimedActor = wActor;
        bChanged = true;
    }
    else if (byteWeapon == m_byteCurrentWeapon && NetGetTickCount() - m_dwLastWeaponsUpdateTick < 100)
        return;
    m_byteCurrentWeapon = byteWeapon;

    RakNet::BitStream bs;
    bs.Write((BYTE)ID_NET_WEAPONS_UPDATE);
    bs.Write(m_wAimedPlayer);
    bs.Write(m_wAimedActor);

    for (int i = 0; i < 13; i++)
    {
        DWORD dwType = (DWORD)pPed->m_WeaponSlots[i].m_eWeaponType;
        DWORD dwAmmo = (DWORD)pPed->m_WeaponSlots[i].m_nAmmoTotal;
        if ((DWORD)m_byteLastWeapon[i] != dwType || dwAmmo != m_dwLastAmmo[i])
        {
            m_byteLastWeapon[i] = (BYTE)dwType;
            m_dwLastAmmo[i] = dwAmmo;
            bs.Write((BYTE)i);
            bs.Write((BYTE)dwType);
            bs.Write((WORD)dwAmmo);
            bChanged = true;
        }
    }
    if (bChanged)
    {
        m_dwLastWeaponsUpdateTick = NetGetTickCount();
        Rak()->Send(&bs, HIGH_PRIORITY, UNRELIABLE, 0);
    }
}

// sa-mp's CVehiclePool/CPlayerPool/CActorPool/CObjectPool::FindInRay
static float DistanceToCamera(CEntity *pEntity)
{
    return (pEntity->GetPosition() - TheCamera.GetPosition()).Magnitude();
}

// sa-mp's GameTestEntityLineSphere with the camera check on
static bool TestEntityLineSphere(const CVector &vecOrigin, const CVector &vecEnd, CEntity *pEntity,
                                 const CVector &vecCentre, float fScale)
{
    if (!pEntity->m_pMat)
        return false;
    float fColRadius = pEntity->GetColModel().GetBoundRadius();
    if (!TheCamera.IsSphereVisible(vecCentre, fColRadius))
        return false;
    CColLine line(vecOrigin - vecCentre, vecEnd - vecCentre);
    double dRadius = fColRadius;
    if (dRadius < 0.5)
        dRadius = 0.5;
    if (dRadius < 1.0)
        dRadius *= 1.5;
    CColSphere sphere;
    sphere.Set((float)(dRadius * fScale), CVector(0.0f, 0.0f, 0.0f), 0, 0, 0);
    return CCollision::TestLineSphere(line, sphere);
}

static WORD FindVehicleInRay(float fMaxCameraDistance, const CVector &vecOrigin, const CVector &vecEnd)
{
    CNetVehiclePool *pPool = pNetGame->GetVehiclePool();
    WORD wSelected = INVALID_VEHICLE_ID;
    float fClosest = 100000.0f;
    for (int i = 0; i <= pPool->GetLastVehicleId(); i++)
    {
        CVehicle *pVehicle = pPool->GetAt((WORD)i);
        if (!pVehicle || !(DistanceToCamera(pVehicle) < fMaxCameraDistance) || pVehicle->pDriver)
            continue;
        CVector vecCentre;
        pVehicle->GetBoundCentre(vecCentre);
        if (!TestEntityLineSphere(vecOrigin, vecEnd, pVehicle, vecCentre, 1.0f))
            continue;
        float fDist = (pVehicle->GetPosition() - vecOrigin).Magnitude();
        if (fDist < fClosest)
        {
            fClosest = fDist;
            wSelected = (WORD)i;
        }
    }
    return wSelected;
}

static WORD FindPlayerInRay(float fMaxCameraDistance, const CVector &vecOrigin, const CVector &vecEnd)
{
    CPlayerPool *pPool = pNetGame->GetPlayerPool();
    WORD wSelected = INVALID_PLAYER_ID;
    float fClosest = 100000.0f;
    for (int i = 0; i <= pPool->GetLastPlayerId(); i++)
    {
        CRemotePlayer *pRemote = pPool->GetSlotState((WORD)i) ? pPool->GetAt((WORD)i) : nullptr;
        CPed *pPed = pRemote ? pRemote->GetPlayerPed() : nullptr;
        if (!pPed || !(DistanceToCamera(pPed) < fMaxCameraDistance))
            continue;
        CVector vecCentre;
        pPed->GetBoundCentre(vecCentre);
        if (!TestEntityLineSphere(vecOrigin, vecEnd, pPed, vecCentre, 1.5f))
            continue;
        float fDist = (pPed->GetPosition() - vecOrigin).Magnitude();
        if (fDist < fClosest)
        {
            fClosest = fDist;
            wSelected = (WORD)i;
        }
    }
    return wSelected;
}

static WORD FindActorInRay(float fMaxCameraDistance, const CVector &vecOrigin, const CVector &vecEnd)
{
    CActorPool *pPool = pNetGame->GetActorPool();
    WORD wSelected = INVALID_ACTOR_ID;
    float fClosest = 100000.0f;
    for (int i = 0; i <= pPool->GetLastActorId(); i++)
    {
        CPed *pPed = pPool->GetAt((WORD)i);
        if (!pPed || !(DistanceToCamera(pPed) < fMaxCameraDistance))
            continue;
        CVector vecCentre;
        pPed->GetBoundCentre(vecCentre);
        if (!TestEntityLineSphere(vecOrigin, vecEnd, pPed, vecCentre, 1.5f))
            continue;
        float fDist = (pPed->GetPosition() - vecOrigin).Magnitude();
        if (fDist < fClosest)
        {
            fClosest = fDist;
            wSelected = (WORD)i;
        }
    }
    return wSelected;
}

static WORD FindObjectInRay(float fMaxDistance, const CVector &vecOrigin, const CVector &vecEnd)
{
    CNetObjectPool *pPool = pNetGame->GetObjectPool();
    WORD wSelected = INVALID_OBJECT_ID;
    float fClosest = fMaxDistance;
    for (int i = 0; i <= pPool->GetLastObjectId(); i++)
    {
        CObject *pObject = pPool->GetAt((WORD)i);
        if (!pObject)
            continue;
        float fDist = (pObject->GetPosition() - vecOrigin).Magnitude();
        // 19300 is sa-mp's blank placeholder model
        if (!pObject->m_pRwObject || pObject->m_nModelIndex == 19300 || !(fDist < fClosest))
            continue;
        bool bHit;
        if (pObject->GetUsesCollision() && pObject->GetColModel().m_pColData)
            bHit = CCollision::TestLineOfSight(CColLine(vecOrigin, vecEnd), *pObject->m_pMat, pObject->GetColModel(),
                                               false, false);
        else
            bHit = TestEntityLineSphere(vecOrigin, vecEnd, pObject, pObject->GetBoundCentre(), 1.0f);
        if (bHit)
        {
            fClosest = fDist;
            wSelected = (WORD)i;
        }
    }
    return wSelected;
}

void CLocalPlayer::UpdateCameraTarget()
{
    if (!pNetGame->m_bUpdateCameraTarget)
    {
        for (int i = 0; i < 4; i++)
            m_wCameraTarget[i] = 0xFFFF;
        return;
    }
    DWORD dwNow = NetGetTickCount();
    if (dwNow - m_dwLastCameraTargetTick <= 100)
        return;
    m_dwLastCameraTargetTick = dwNow;

    // sa-mp's internal aim is Cams[0]; the ray starts one unit along front
    CCam &cam = TheCamera.Cams[0];
    CVector vecOrigin = cam.Source + cam.Front;
    CColPoint colPoint;
    CEntity *pHit = nullptr;
    WORD wObject = INVALID_OBJECT_ID, wVehicle = INVALID_VEHICLE_ID, wPlayer = INVALID_PLAYER_ID,
         wActor = INVALID_ACTOR_ID;

    // 3 rays (buildings, +objects, +vehicles); the hit entity is left from the previous ray when one misses
    for (int iStage = 0; iStage < 3; iStage++)
    {
        CVector vecEnd = cam.Source + cam.Front * CAMERA_TARGET_RANGE;
        if (CWorld::ProcessLineOfSight(vecOrigin, vecEnd, colPoint, pHit, true, iStage == 2, false, iStage != 0, false,
                                       false, false, false) &&
            pHit)
            vecEnd = colPoint.m_vecPosition;
        if (iStage == 0)
        {
            if (pNetGame->GetObjectPool())
                wObject = FindObjectInRay(40.0f, vecOrigin, vecEnd);
        }
        else if (iStage == 1)
            wVehicle = FindVehicleInRay(40.0f, vecOrigin, vecEnd);
        else
        {
            wPlayer = FindPlayerInRay(20.0f, vecOrigin, vecEnd);
            if (pNetGame->GetActorPool())
                wActor = FindActorInRay(20.0f, vecOrigin, vecEnd);
        }
    }

    if (wObject == m_wCameraTarget[0] && wVehicle == m_wCameraTarget[1] && wPlayer == m_wCameraTarget[2] &&
        wActor == m_wCameraTarget[3])
        return;
    m_wCameraTarget[0] = wObject;
    m_wCameraTarget[1] = wVehicle;
    m_wCameraTarget[2] = wPlayer;
    m_wCameraTarget[3] = wActor;

    RakNet::BitStream bs;
    bs.Write(wObject);
    bs.Write(wVehicle);
    bs.Write(wPlayer);
    bs.Write(wActor);
    Rak()->RPC(&RPC_CameraTarget, &bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0, false);
}

void CLocalPlayer::SetSpawnInfo(PLAYER_SPAWN_INFO *pSpawn)
{
    memcpy(&m_SpawnInfo, pSpawn, sizeof(PLAYER_SPAWN_INFO));
    m_bHasSpawnInfo = true;
}

static bool s_bCameraFadeDisabled;

bool NetHook_CameraFadeDisabled()
{
    return s_bCameraFadeDisabled;
}

bool CLocalPlayer::Spawn()
{
    if (!m_bHasSpawnInfo)
        return false;
    CPlayerPed *pPed = GetPed();
    if (!pPed)
        return false;

    CloseClassSelection();
    TheCamera.RestoreWithJumpCut();
    SetPlayerControllable(true);
    if (!m_bFirstSpawn)
        pPed->SetInitialState();
    m_bFirstSpawn = false;
    pPed->m_nPedFlags.bNoCriticalHits = true;
    #pragma todo("sa-mp loads the world around the spawn first (CGame::RefreshRenderer)")
    // sa-mp's CPed::SetSpawnInfo (opcode 016c): the engine's death restart puts the ped back here
    CRestart::AddHospitalRestartPoint(m_SpawnInfo.vecPos, m_SpawnInfo.fRotation, 0);
    if (NetPedIsCuffed(pPed))
        NetPedSetCuffed(pPed, false);

    NetSetPedModel(pPed, m_SpawnInfo.iSkin);
    pPed->ClearWeapons();
    // sa-mp's CPed::ResetDamageEntity
    pPed->LastDamagedWeaponType = (int8)255;
    pPed->pLastDamageEntity = nullptr;
    ApplySpecialAction(SPECIAL_ACTION_NONE);
    NetPedResetState(pPed);
    m_pSurfingEntity = nullptr;
    m_byteSurfMode = 0;
    m_wSurfingID = INVALID_VEHICLE_ID;
    m_vecSurfOffset = CVector(0.0f, 0.0f, 0.0f);

    for (int i = 2; i >= 0; i--)
    {
        // sa-mp's CPed::GiveWeapon also arms the weapon
        if (m_SpawnInfo.iSpawnWeapons[i] > 0 && m_SpawnInfo.iSpawnWeapons[i] != -1)
            NetGivePedWeapon(pPed, m_SpawnInfo.iSpawnWeapons[i], m_SpawnInfo.iSpawnWeaponsAmmo[i]);
    }
    // sa-mp disables random trains here (opcode 06d7), this build has no random train generation
    s_bCameraFadeDisabled = true;

    CVector vecPos = m_SpawnInfo.vecPos;
    vecPos.z += 0.5f;
    NetTeleportPed(pPed, vecPos);
    NetSetPedHeading(pPed, m_SpawnInfo.fRotation);
    pPed->m_nHealth = 100.0f;

    // wants another class stays set, the death branch clears it
    m_bIsWasted = false;
    m_bIsActive = true;
    m_bWaitingForSpawnRequestReply = false;

    RakNet::BitStream bs;
    Rak()->RPC(&RPC_Spawn, &bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0, false);

    m_dwZoneDisplayTick = NetGetTickCount() + 1000;
    return true;
}

void CLocalPlayer::RequestClass(int iClass)
{
    RakNet::BitStream bs;
    bs.Write(iClass);
    Rak()->RPC(&RPC_RequestClass, &bs, HIGH_PRIORITY, RELIABLE, 0, false);
}

// samp: only from the class selection, the reply decides
void CLocalPlayer::RequestSpawn()
{
    if (!m_bClassSelectionActive)
        return;
    RakNet::BitStream bs;
    Rak()->RPC(&RPC_RequestSpawn, &bs, HIGH_PRIORITY, RELIABLE, 0, false);
    m_bWaitingForSpawnRequestReply = true;
}

static void OnSpawnScreenButton(int iButton)
{
    CLocalPlayer *pLocal = pNetGame ? pNetGame->GetPlayerPool()->GetLocalPlayer() : nullptr;
    if (pLocal)
        pLocal->HandleSpawnScreenButton(iButton);
}

// samp's PrepareForClassSelection, the spawn screen comes up in ProcessClassSelection
void CLocalPlayer::HandleClassSelection()
{
    m_bClearedToSpawn = false;
    CPlayerPed *pPed = GetPed();
    if (pPed)
    {
        // not sa-mp, its vehicle pool already took the ped out
        if (pPed->m_nPedFlags.bInVehicle)
            NetRemovePedFromVehicle(pPed);
        pPed->SetInitialState();
        pPed->m_nHealth = 100.0f;
        SetPlayerControllable(false);
    }
    m_dwInitialSelectionTick = NetGetTickCount();
    m_dwLastSpawnSelectionTick = NetGetTickCount();
}

// samp's PrepareForClassSelection_Outcome: a refused class leaves the permission as it is
void CLocalPlayer::HandleClassSelectionOutcome(bool bOutcome)
{
    if (!bOutcome)
        return;
    CPlayerPed *pPed = GetPed();
    if (pPed)
    {
        pPed->ClearWeapons();
        NetSetPedModel(pPed, m_SpawnInfo.iSkin);
    }
    m_bClearedToSpawn = true;
}

void CLocalPlayer::CloseClassSelection()
{
    if (!m_bClassSelectionActive)
        return;
    m_bClassSelectionActive = false;
    if (pSpawnScreen)
        pSpawnScreen->Show(FALSE);
    GuiSetCursorMode(0, FALSE);
}

// samp's ProcessClassSelection: the cursor (mode 2) keeps the keyboard and mouse from the game,
// the keys are read straight from the system
void CLocalPlayer::ProcessClassSelection()
{
    if (!GuiIsMenuVisible())
    {
        GuiSetCursorMode(2, FALSE);
    }
    if (pDialog && pDialog->IsActive())
        return;
    if (!m_bClassSelectionActive)
    {
        if (pSpawnScreen)
        {
            pSpawnScreen->SetButtonHandler(OnSpawnScreenButton);
            pSpawnScreen->Show(TRUE);
        }
        m_bClassSelectionActive = true;
        RequestClass(m_iSelectedClass);
        return;
    }
    DWORD dwNow = NetGetTickCount();
    if (dwNow - m_dwInitialSelectionTick < 2000)
        return;
    if (!m_bWaitingForSpawnRequestReply)
    {
        if (!m_bClearedToSpawn)
            return;
        if (GetAsyncKeyState(VK_SHIFT) < 0 && !(pCmdWindow && pCmdWindow->IsActive()))
        {
            RequestSpawn();
            return;
        }
    }
    if (!m_bClearedToSpawn)
        return;
    DWORD dwElapsed = NetGetTickCount() - m_dwLastSpawnSelectionTick;
    if (GetAsyncKeyState(VK_LEFT) < 0 && dwElapsed > 250)
    {
        m_dwLastSpawnSelectionTick = NetGetTickCount();
        SelectPrevClass();
        return;
    }
    if (GetAsyncKeyState(VK_RIGHT) < 0 && dwElapsed > 250)
    {
        m_dwLastSpawnSelectionTick = NetGetTickCount();
        SelectNextClass();
    }
}

// samp's NextClass, no spawn permission until the server answers the request
void CLocalPlayer::SelectNextClass()
{
    int iSpawns = pNetGame->m_iSpawnsAvailable;
    if (!m_bClassSelectionActive || iSpawns <= 0)
        return;
    m_bClearedToSpawn = false;
    m_iSelectedClass = m_iSelectedClass >= iSpawns - 1 ? 0 : m_iSelectedClass + 1;
    PlaySound(1052);
    RequestClass(m_iSelectedClass);
}

// samp's PrevClass
void CLocalPlayer::SelectPrevClass()
{
    int iSpawns = pNetGame->m_iSpawnsAvailable;
    if (!m_bClassSelectionActive || iSpawns <= 0)
        return;
    m_bClearedToSpawn = false;
    m_iSelectedClass = (m_iSelectedClass <= 0 ? iSpawns : m_iSelectedClass) - 1;
    PlaySound(1053);
    RequestClass(m_iSelectedClass);
}

// samp's ClientGuiSpawnEvent: the buttons act at once, without the keys' waits
void CLocalPlayer::HandleSpawnScreenButton(int iButton)
{
    switch (iButton)
    {
    case SPAWN_BUTTON_PREV:
        SelectPrevClass();
        break;
    case SPAWN_BUTTON_NEXT:
        SelectNextClass();
        break;
    case SPAWN_BUTTON_SPAWN:
        RequestSpawn();
        break;
    }
}

void CLocalPlayer::Say(const char *szText)
{
    if (!szText)
        return;
    BYTE byteLen = (BYTE)strlen(szText);
    RakNet::BitStream bs;
    bs.Write(byteLen);
    bs.Write(szText, byteLen);
    Rak()->RPC(&RPC_Chat, &bs, HIGH_PRIORITY, RELIABLE, 0, false);
}

void CLocalPlayer::SendCommand(const char *szCmd)
{
    if (!szCmd)
        return;
    int iLen = (int)strlen(szCmd);
    RakNet::BitStream bs;
    bs.Write(iLen);
    bs.Write(szCmd, iLen);
    Rak()->RPC(&RPC_ServerCommand, &bs, HIGH_PRIORITY, RELIABLE, 0, false);
}

void CLocalPlayer::ToggleSpectating(bool bToggle)
{
    if (m_bIsSpectating && !m_bWantsAnotherClass)
    {
        if (!bToggle)
            Spawn();
    }
    else if (m_bWantsAnotherClass && !bToggle)
    {
        m_bIsActive = false;
        m_bHasSpawnInfo = false;
    }
    m_bIsSpectating = bToggle;
    m_byteSpectateType = 0;
    m_dwSpectateID = 0xFFFFFFFF;
    m_bSpectateProcessed = false;
}

void CLocalPlayer::SpectatePlayer(WORD wPlayerID)
{
    CRemotePlayer *pRemote = pNetGame->GetPlayerPool()->GetAt(wPlayerID);
    if (!pRemote)
        return;
    // no ped is fine here, ProcessSpectating drops back to the fixed camera
    BYTE byteState = pRemote->GetState();
    if (byteState == PLAYER_STATE_NONE || byteState == PLAYER_STATE_WASTED)
        return;
    m_byteSpectateType = 1;
    m_dwSpectateID = wPlayerID;
    m_bSpectateProcessed = false;
}

void CLocalPlayer::SpectateVehicle(WORD wVehicleID)
{
    if (!pNetGame->GetVehiclePool()->GetAt(wVehicleID))
        return;
    m_byteSpectateType = 2;
    m_dwSpectateID = wVehicleID;
    m_bSpectateProcessed = false;
}

void CLocalPlayer::ProcessSpectating()
{
    CPlayerPed *pPed = GetPed();
    DWORD dwNow = NetGetTickCount();

    if (dwNow - m_dwLastSendSpecTick > (DWORD)GetOptimumOnFootSendRate())
    {
        m_dwLastSendSpecTick = dwNow;
        SendSpectatorData();
        if (dwNow - m_dwLastAimSendTick > (DWORD)(GetOptimumOnFootSendRate() * 2))
        {
            m_dwLastAimSendTick = dwNow;
            SendAimSyncData();
        }
    }

    if (!pPed)
        return;
    pPed->m_nHealth = 100.0f;
    // parked above the camera (g_remoteHeadDistance)
    CVector vecPos = TheCamera.GetPosition();
    vecPos.z += 20.0f;
    NetTeleportPed(pPed, vecPos);

    if (m_byteSpectateType == 1)
    {
        CRemotePlayer *pRemote = pNetGame->GetPlayerPool()->GetAt((WORD)m_dwSpectateID);
        if (!pRemote || !pRemote->GetPlayerPed() || pRemote->GetState() == PLAYER_STATE_NONE || pRemote->GetState() == PLAYER_STATE_WASTED)
        {
            m_byteSpectateType = 0;
            m_bSpectateProcessed = false;
        }
    }
    if (m_bSpectateProcessed)
        return;

    // m_byteSpectateMode already holds the camera mode (scriptrpc maps it)
    if (m_byteSpectateType == 0)
    {
        // the teleport above already took the ped out of any vehicle
        // opcode 015f, 0160
        TheCamera.SetCamPositionForFixedMode(CVector(50.0f, 50.0f, 50.0f), CVector(0.0f, 0.0f, 0.0f));
        TheCamera.TakeControlNoEntity(CVector(60.0f, 60.0f, 50.0f), 2, 1);
        m_bSpectateProcessed = true;
    }
    else if (m_byteSpectateType == 1)
    {
        CRemotePlayer *pRemote = pNetGame->GetPlayerPool()->GetAt((WORD)m_dwSpectateID);
        if (!pRemote || !pRemote->GetPlayerPed())
            return;
        // opcode 0159
        TheCamera.TakeControl(pRemote->GetPlayerPed(), m_byteSpectateMode, 2, 1);
        m_bSpectateProcessed = true;
    }
    else if (m_byteSpectateType == 2)
    {
        CVehicle *pVehicle = pNetGame->GetVehiclePool()->GetAt((WORD)m_dwSpectateID);
        if (!pVehicle)
            return;
        // opcode 0158
        TheCamera.TakeControl(pVehicle, m_byteSpectateMode, 2, 1);
        m_bSpectateProcessed = true;
    }
}

void CLocalPlayer::SetPlayerColor(DWORD dwColor)
{
    // sa-mp only stores it in its colour table under the local id
    m_dwPlayerColor = dwColor;
    NetSetPlayerColor(pNetGame->GetPlayerPool()->GetLocalPlayerID(), dwColor);
}

DWORD CLocalPlayer::GetPlayerColorAsRGBA()
{
    return NetGetPlayerColor(pNetGame->GetPlayerPool()->GetLocalPlayerID());
}

DWORD CLocalPlayer::GetPlayerColorAsARGB()
{
    return (GetPlayerColorAsRGBA() >> 8) | 0xff000000;
}

void CLocalPlayer::ClearSurfing(CEntity *pEntity)
{
    if (pEntity && pEntity != m_pSurfingEntity)
        return;
    m_pSurfingEntity = nullptr;
    m_wSurfingID = INVALID_VEHICLE_ID;
    m_byteSurfMode = 0;
    m_bSurfLocked = false;
}

// sa-mp CPed::GetFloor: a ray 1.75 down from 0.25 under the ped, vehicles and objects only
static CEntity *GetPedFloor(CPlayerPed *pPed)
{
    CVector vecStart = pPed->GetPosition();
    vecStart.z -= 0.25f;
    CVector vecEnd = vecStart;
    vecEnd.z -= 1.75f;
    CColPoint colPoint;
    CEntity *pEntity = nullptr;
    CWorld::ProcessLineOfSight(vecStart, vecEnd, colPoint, pEntity, false, true, false, true, false, false, false,
                               false);
    return pEntity;
}

static CTask *GetPedTask(CPed *pPed, int iPriority)
{
    return pPed->GetPedIntelligence()->GetTaskManager().GetTask(iPriority);
}

void CLocalPlayer::ProcessSurfing()
{
    CPlayerPed *pPed = GetPed();
    if (!pPed)
        return;
    CEntity *pFloor = GetPedFloor(pPed);
    CNetVehiclePool *pVehicles = pNetGame->GetVehiclePool();
    CNetObjectPool *pObjects = pNetGame->GetObjectPool();
    WORD wVehicleID = INVALID_VEHICLE_ID, wObjectID = INVALID_OBJECT_ID;
    int iMode = 0;

    if (pFloor)
    {
        wVehicleID = pVehicles->FindIDFromGtaPtr(pFloor);
        if (wVehicleID && wVehicleID != INVALID_VEHICLE_ID)
        {
            CVehicle *pVehicle = pVehicles->GetAt(wVehicleID);
            if (pVehicle && (pVehicle->pDriver || pVehicle->m_nModelIndex == 569 || pVehicle->m_nModelIndex == 570))
            {
                if ((pVehicle->GetPosition() - pPed->GetPosition()).Magnitude() < SURFING_MAX_DISTANCE)
                    iMode = 1;
            }
        }
        else if (pObjects)
        {
            wObjectID = pObjects->FindIDFromGtaPtr(pFloor);
            if (wObjectID && wObjectID != INVALID_OBJECT_ID)
            {
                NetObject *pNet = pObjects->GetNetObject(wObjectID);
                if (pNet && pNet->pObject)
                {
                    bool bMoving = pNet->bIsMoving || pNet->wAttachedVehicleID != INVALID_VEHICLE_ID;
                    if (pNet->wAttachedObjectID != INVALID_OBJECT_ID)
                    {
                        NetObject *pAttached = pObjects->GetNetObject(pNet->wAttachedObjectID);
                        bMoving = pAttached && pAttached->bIsMoving;
                    }
                    if (bMoving)
                        iMode = 2;
                }
            }
        }
    }

    // falling and getting up, leaving a car or a car transition in progress
    CTask *pTemp = GetPedTask(pPed, TASK_PRIORITY_EVENT_RESPONSE_TEMP);
    CTask *pDefault = GetPedTask(pPed, TASK_PRIORITY_DEFAULT);
    int iDefault = pDefault ? pDefault->GetTaskType() : -1;
    if ((pTemp && pTemp->GetTaskType() == CTaskTypes::TASK_COMPLEX_FALL_AND_GET_UP) ||
        iDefault == CTaskTypes::TASK_COMPLEX_LEAVE_CAR || iDefault == CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER ||
        iDefault == CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER_TIMED ||
        iDefault == CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER ||
        iDefault == CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER_TIMED)
    {
        m_dwSurfContactState = 0;
        m_pSurfingEntity = nullptr;
        m_bSurfLocked = false;
        return;
    }

    DWORD dwNow = NetGetTickCount();
    if (!iMode)
    {
        if (!m_byteSurfMode)
        {
            m_dwSurfContactState = 0;
            m_pSurfingEntity = nullptr;
            m_bSurfLocked = false;
            return;
        }
        if (m_byteSurfMode == 1 && dwNow - m_dwLastSurfTick >= SURFING_TIMEOUT)
        {
            m_byteSurfMode = 0;
            m_vecSurfOffset = CVector(0.0f, 0.0f, 0.0f);
            m_wSurfingID = INVALID_VEHICLE_ID;
            m_pSurfingEntity = nullptr;
            m_bSurfLocked = false;
            m_dwSurfContactState = 0;
        }
        if (m_byteSurfMode == 1 && dwNow - m_dwLastSurfTick < SURFING_TIMEOUT)
        {
            WORD wID = m_wSurfingID;
            CEntity *pEntity = wID < MAX_VEHICLES ? (CEntity *)pVehicles->GetAt(wID)
                                                  : (pObjects ? (CEntity *)pObjects->GetAt((WORD)(wID - MAX_VEHICLES)) : nullptr);
            if (pEntity)
            {
                m_pSurfingEntity = pEntity;
                m_bSurfLocked = true;
            }
            m_dwSurfContactState = 1;
        }
        else
            m_dwSurfContactState = 0xffffffff;
        return;
    }

    if (iMode == 1)
    {
        m_wSurfingID = wVehicleID;
        m_dwLastSurfTick = dwNow;
        CEntity *pEntity = (CEntity *)pVehicles->GetAt(m_wSurfingID);
        if (!m_byteSurfMode)
        {
            m_pSurfingEntity = pEntity;
            m_bSurfLocked = false;
            ApplySurfingPhysics();
        }
        m_pSurfingEntity = pEntity;
        m_byteSurfMode = 1;
        m_bSurfLocked = true;
    }
    else
    {
        m_wSurfingID = (WORD)(wObjectID + MAX_VEHICLES);
        m_dwLastSurfTick = dwNow;
        CEntity *pEntity = (CEntity *)pObjects->GetAt(wObjectID);
        if (pEntity)
        {
            if (!m_byteSurfMode)
            {
                m_pSurfingEntity = pEntity;
                m_bSurfLocked = false;
                ApplySurfingPhysics();
            }
            m_pSurfingEntity = pEntity;
            m_byteSurfMode = 1;
            m_bSurfLocked = true;
        }
    }
    m_dwSurfContactState = 2;
}

void CLocalPlayer::ApplySurfingPhysics()
{
    CPlayerPed *pPed = GetPed();
    CPhysical *pEnt = (CPhysical *)m_pSurfingEntity;
    if (!pPed || !pEnt)
        return;

    WORD lr, ud;
    GetKeys(&lr, &ud);
    CTask *pDefault = GetPedTask(pPed, TASK_PRIORITY_DEFAULT);
    bool bJumping = pDefault && pDefault->GetTaskType() == CTaskTypes::TASK_COMPLEX_JUMP;
    if (m_bSurfLocked && !lr && !ud && !bJumping)
    {
        // standing still, ride along with the entity; z speed stays the ped's own
        pPed->SetPosition(pEnt->GetMatrix() * m_vecSurfOffset);
        pPed->m_vecMoveSpeed.x = pEnt->m_vecMoveSpeed.x;
        pPed->m_vecMoveSpeed.y = pEnt->m_vecMoveSpeed.y;
        pPed->m_vecTurnSpeed.z = pEnt->m_vecTurnSpeed.z;
    }
    else
    {
        CMatrix matInv = Invert(pEnt->GetMatrix());
        m_vecSurfOffset = matInv * pPed->GetPosition();
    }
}

// called after CWorld::ProcessAttachedEntities, sa-mp's hook at the same place
void NetHook_WorldAttachedEntitiesProcessed()
{
    if (pNetGame && pNetGame->GetPlayerPool())
        pNetGame->GetPlayerPool()->GetLocalPlayer()->ApplySurfingPhysics();
}

void CLocalPlayer::ProcessPassengerEntry()
{
    CPlayerPed *pPed = GetPed();
    if (!pPed || pPed->m_nPedFlags.bInVehicle)
        return;
    // sa-mp: group control forward (dpad up) just pressed, no lock or model checks
    CPad *pPad = CPad::GetPad(0);
    if (!pPad->NewState.DPadUp || pPad->OldState.DPadUp)
        return;

    WORD wID = pNetGame->GetVehiclePool()->FindNearestToLocalPlayerPed();
    CVehicle *pVehicle = pNetGame->GetVehiclePool()->GetAt(wID);
    if (!pVehicle || !((pVehicle->GetPosition() - pPed->GetPosition()).Magnitude() < PASSENGER_ENTRY_RANGE))
        return;

    // weapon parachute gets in the way
    if (pPed->GetWeapon()->m_eWeaponType == WEAPONTYPE_PARACHUTE)
        pPed->SetCurrentWeapon(WEAPONTYPE_UNARMED);

    pPed->GetPedIntelligence()->AddTaskPrimary(new CTaskComplexEnterCarAsPassenger(pVehicle, 0, false), false);
    SendEnterVehicleNotification(wID, true);
}

void CLocalPlayer::ProcessOnFootWorldBounds()
{
    CPlayerPed *pPed = GetPed();
    float *fB = pNetGame->GetSettings()->fWorldBoundaries;
    if (CGame::currArea)
        return;
    if (!pPed || (fB[0] == 0.0f && fB[1] == 0.0f && fB[2] == 0.0f && fB[3] == 0.0f))
        return;
    CVector vecPos = pPed->GetPosition();
    bool bOut = false;
    if (vecPos.x > fB[0])
    {
        vecPos.x = fB[0] - 0.5f;
        bOut = true;
    }
    else if (vecPos.x < fB[1])
    {
        vecPos.x = fB[1] + 0.5f;
        bOut = true;
    }
    if (vecPos.y > fB[2])
    {
        vecPos.y = fB[2] - 0.5f;
        bOut = true;
    }
    else if (vecPos.y < fB[3])
    {
        vecPos.y = fB[3] + 0.5f;
        bOut = true;
    }
    if (bOut)
    {
        pPed->SetMoveSpeed(0.0f, 0.0f, 0.0f);
        NetTeleportPed(pPed, vecPos);
        pPed->SetCurrentWeapon(WEAPONTYPE_UNARMED);
        NetShowGameText("Stay within the ~r~world boundries", 1000, 5);
    }
}

void CLocalPlayer::ProcessVehicleWorldBounds(CVehicle *pVehicle)
{
    float *fB = pNetGame->GetSettings()->fWorldBoundaries;
    if (CGame::currArea)
        return;
    if (fB[0] == 0.0f && fB[1] == 0.0f && fB[2] == 0.0f && fB[3] == 0.0f)
        return;
    CVector vecPos = pVehicle->GetPosition();
    CVector vecSpeed = pVehicle->GetMoveSpeed();
    bool bOut = false;
    if (vecPos.x > fB[0] || vecPos.x < fB[1])
    {
        vecSpeed.x = vecPos.x > fB[0] ? -0.2f : 0.2f;
        bOut = true;
    }
    if (vecPos.y > fB[2] || vecPos.y < fB[3])
    {
        vecSpeed.y = vecPos.y > fB[2] ? -0.2f : 0.2f;
        bOut = true;
    }
    if (bOut)
    {
        vecSpeed.z = 0.1f;
        pVehicle->SetMoveSpeed(vecSpeed);
        NetShowGameText("Stay within the ~r~world boundries", 1000, 5);
    }
}

bool CLocalPlayer::Process()
{
    CPlayerPed *pPed = GetPed();
    DWORD dwNow = NetGetTickCount();

    if (m_bIsActive && pPed)
    {
        // death
        if ((!m_bIsWasted && pPed->GetPedState() == PED_DIE) || !(pPed->m_nHealth > 0.0f))
        {
            if (m_bIsSpectating && !m_bWantsAnotherClass)
                Spawn();
            else if (m_bWantsAnotherClass)
            {
                m_bIsActive = false;
                m_bHasSpawnInfo = false;
            }
            m_bIsSpectating = false;
            m_byteSpectateType = 0;
            m_dwSpectateID = 0xFFFFFFFF;
            m_bSpectateProcessed = false;
            #pragma todo("sa-mp stops dancing, cellphone and urinating and drops held stuff here")
            NetSetDrunkLevel(0);
            NetProcessDrunk(pPed);
            SetPlayerControllable(true);
            m_bInRCMode = false;
            if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle && !IsPassenger(pPed))
            {
                SendInCarFullSyncData();
                m_wLastVehicleID = pNetGame->GetVehiclePool()->FindIDFromGtaPtr(pPed->m_pMyVehicle);
            }
            #pragma todo("sa-mp extinguishes the ped and vehicle fire here")
            SendWastedNotification();
            m_bIsActive = false;
            m_bIsWasted = true;
            CHud::bScriptDontDisplayAreaName = true;
            return true;
        }

        if (m_byteSpecialAction == SPECIAL_ACTION_USEJETPACK && !pPed->GetPedIntelligence()->GetTaskJetPack())
            m_byteSpecialAction = SPECIAL_ACTION_NONE;
        ProcessSpecialActions();
        NetProcessDrunk(pPed);

        // latch the packed animation until one onfoot packet carried it
        DWORD dwAnim = NetGetPackedAnimation(pPed);
        if (dwAnim)
        {
            m_dwAnimation = dwAnim;
            m_bAnimationSent = false;
        }
        else if (m_dwAnimation && m_bAnimationSent)
            m_dwAnimation = 0;

        if (m_dwTrainCamTick && dwNow - m_dwTrainCamTick > 5000 && !pPed->m_nPedFlags.bInVehicle)
        {
            TheCamera.RestoreWithJumpCut();
            m_dwTrainCamTick = 0;
        }
        if (!m_bIsSpectating)
            NetPedProcessHead(pPed, TheCamera.Cams[0].Front, 2000);

        // server's zone names flag, once the spawn delay is over
        if ((int)dwNow >= (int)m_dwZoneDisplayTick)
            CHud::bScriptDontDisplayAreaName = !pNetGame->m_bZoneNames;

        if (dwNow - m_dwLastStatsUpdateTick > 1000)
        {
            m_dwLastStatsUpdateTick = dwNow;
            SendStatsUpdate();
        }

        UpdateWeapons();

        BYTE byteInterior = (BYTE)CGame::currArea;
        if (byteInterior != m_byteLastInterior)
        {
            m_byteLastInterior = byteInterior;
            SendInteriorChange(byteInterior);
        }

        UpdateCameraTarget();

        if (m_bIsSpectating)
        {
            ProcessSpectating();
            m_bPassengerDriveByMode = false;
        }
        else if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle && !IsPassenger(pPed))
        {
            CVehicle *pVehicle = pPed->m_pMyVehicle;
            m_pSurfingEntity = nullptr;
            m_bPassengerDriveByMode = false;
            #pragma todo("sa-mp calls CPed::RemoveWeaponWhenEnteringVehicle (0x5e6370) every frame here")

            ProcessVehicleWorldBounds(pVehicle);

            // turret aim goes out with each incar packet
            if (dwNow - m_dwLastAimSendTick > 1000)
            {
                m_dwLastAimSendTick = dwNow;
                SendAimSyncData();
            }

            WORD wID = pNetGame->GetVehiclePool()->FindIDFromGtaPtr(pVehicle);
            m_wCurrentVehicleID = wID;
            if (wID != INVALID_VEHICLE_ID)
                SendVehicleDamage(wID);

            m_bInRCMode = IsRCModel(pVehicle->GetModelIndex());

            if (dwNow - m_dwLastSendTick > (DWORD)GetOptimumInCarSendRate())
            {
                m_dwLastSendTick = dwNow;
                SendInCarFullSyncData();
            }
        }
        else if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
        {
            // passenger
            m_pSurfingEntity = nullptr;
            // sa-mp starts the drive-by on the look-behind/aim key, stops it when unarmed or out of ammo
            CWeapon *pWeapon = pPed->GetWeapon();
            if (!m_bPassengerDriveByMode)
            {
                if (CPad::GetPad(0)->NewState.ShockButtonL && NetPedStartDriveBy(pPed))
                    m_bPassengerDriveByMode = true;
            }
            else if (pWeapon->m_eWeaponType == WEAPONTYPE_UNARMED ||
                     ((int)pWeapon->m_eWeaponType > 15 && pWeapon->m_eWeaponType != WEAPONTYPE_PARACHUTE &&
                      pWeapon->m_nAmmoTotal == 0))
            {
                NetPedStopDriveBy(pPed);
                m_bPassengerDriveByMode = false;
            }
            if (dwNow - m_dwLastSendTick > (DWORD)GetOptimumInCarSendRate())
            {
                m_dwLastSendTick = dwNow;
                SendPassengerFullSyncData();
            }
        }
        else if (pPed->GetPedState() == PED_IDLE || pPed->GetPedState() == PED_SNIPER_MODE)
        {
            // on foot
            m_bInRCMode = false;
            ProcessSurfing();
            ProcessPassengerEntry();
            ProcessOnFootWorldBounds();
            if (m_wCurrentVehicleID != INVALID_VEHICLE_ID)
            {
                m_wLastVehicleID = m_wCurrentVehicleID;
                m_wCurrentVehicleID = INVALID_VEHICLE_ID;
            }
            m_bPassengerDriveByMode = false;

            WORD wLR, wUD;
            WORD wKeys = GetKeys(&wLR, &wUD);
            if (wKeys != m_OnFootData.wKeys || wUD != m_OnFootData.udAnalog || wLR != m_OnFootData.lrAnalog ||
                dwNow - m_dwLastSendTick > (DWORD)GetOptimumOnFootSendRate())
            {
                m_dwLastSendTick = dwNow;
                SendOnFootFullSyncData();
            }

            // fire or aim held: 100ms with lag compensation (sa-mp's shot comp mode 0/1), the firing rate without (mode 2)
            int iLagComp = pNetGame->GetSettings()->iLagCompensation;
            DWORD dwAimRate = !(wKeys & (KEY_FIRE | KEY_HANDBRAKE)) ? 1000
                              : (iLagComp == 1 || iLagComp == 2) ? 100
                                                                  : (DWORD)iNetModeFiringSendRate;
            if (dwNow - m_dwLastAimSendTick > dwAimRate)
            {
                m_dwLastAimSendTick = dwNow;
                SendAimSyncData();
            }
        }
    }

    if (!m_bIsActive && NetGetDrunkLevel() > 0)
    {
        NetSetDrunkLevel(0);
        NetProcessDrunk(pPed);
    }

    if (m_bIsSpectating && !m_bIsActive)
    {
        CloseClassSelection();
        ProcessSpectating();
        return true;
    }

    if (!m_bWantsAnotherClass && CPad::GetPad(0)->GetFunctionKeyJustDown(3))
    {
        m_bWantsAnotherClass = true;
        if (pChatWindow)
            pChatWindow->AddInfoMessage("Returning to class selection after next death");
    }

    if (!pPed)
        return true;

    if (m_bIsWasted && pPed->GetPedState() != PED_DIE && pPed->GetPedState() != PED_DEAD)
    {
        // as sa-mp, attached objects go once the engine has restarted the dead player
        NetPlayerRemoveAllAttachedObjects(pNetGame->GetPlayerPool()->GetLocalPlayerID());
        if (NetPedIsCuffed(pPed))
            NetPedSetCuffed(pPed, false);
        if (m_bClearedToSpawn && !m_bWantsAnotherClass && pNetGame->GetGameState() == GAMESTATE_CONNECTED)
        {
            // still wasted until the engine has restored the health
            if (pPed->m_nHealth > 0.0f)
                Spawn();
            return true;
        }
        m_bIsWasted = false;
        HandleClassSelection();
        m_bWantsAnotherClass = false;
        return true;
    }

    if (pPed->GetPedState() != PED_DIE && pPed->GetPedState() != PED_DEAD &&
        pNetGame->GetGameState() == GAMESTATE_CONNECTED && !m_bIsActive && !m_bIsSpectating)
        ProcessClassSelection();
    return true;
}

void CLocalPlayer::OnEnterVehicle(CVehicle *pVehicle, bool bPassenger)
{
    WORD wID = pNetGame->GetVehiclePool()->FindIDFromGtaPtr(pVehicle);
    if (wID != INVALID_VEHICLE_ID)
        SendEnterVehicleNotification(wID, bPassenger);
}

bool CLocalPlayer::OnExitVehicle(CVehicle *pVehicle)
{
    WORD wID = pNetGame->GetVehiclePool()->FindIDFromGtaPtr(pVehicle);
    if (wID == INVALID_VEHICLE_ID || !pNetGame->GetVehiclePool()->GetAt(wID))
        return false;
    if (IsTrainPart(pVehicle->GetModelIndex()))
    {
        // trains: no exit rpc, the ped is warped next to the carriage
        CVector vecPos = pVehicle->GetPosition();
        vecPos.x += TRAIN_EXIT_OFFSET;
        vecPos.y += TRAIN_EXIT_OFFSET;
        NetTeleportPed(GetPed(), vecPos);
        return true;
    }
    SendExitVehicleNotification(wID);
    return false;
}

bool CLocalPlayer::OnPedDamage(CPed *pVictim, CEntity *pAttacker, int iWeapon, float fDamage, int iBodyPart)
{
    // sa-mp's GameNotifyPedDamage, true blocks the damage
    CPlayerPed *pLocal = GetPed();
    CPlayerPool *pPlayerPool = pNetGame->GetPlayerPool();
    WORD wActor = pNetGame->GetActorPool() ? pNetGame->GetActorPool()->FindIDFromGtaPtr(pVictim) : INVALID_ACTOR_ID;
    bool bAttackerIsLocal = pAttacker && pAttacker == (CEntity *)pLocal;

    // actors only take damage from us (sa-mp tests the civilian ped vtable)
    if (!bAttackerIsLocal && wActor != INVALID_ACTOR_ID)
        return true;
    if (pVictim != pLocal && !bAttackerIsLocal)
        return false;

    if (pVictim == pLocal)
    {
        if (m_pSurfingEntity && (pAttacker == m_pSurfingEntity || iWeapon == WEAPONTYPE_FALL))
            return true;
        WORD wAttacker = ResolveDamagePlayer(pAttacker);
        SendTakeDamage(wAttacker, fDamage * DAMAGE_SCALE, iWeapon, iBodyPart);
        CRemotePlayer *pRemote = wAttacker != INVALID_PLAYER_ID ? pPlayerPool->GetAt(wAttacker) : nullptr;
        if (m_byteTeam != 0xFF && pRemote && pRemote->GetTeam() == m_byteTeam)
            return true;
        return false;
    }

    // we are the attacker
    WORD wVictim = FindRemotePlayer(pVictim);
    if (wVictim != INVALID_PLAYER_ID)
    {
        SendGiveDamage(wVictim, fDamage * DAMAGE_SCALE, iWeapon, iBodyPart);
        if (pPlayerPool->IsNPC(wVictim))
            return true;
        CRemotePlayer *pRemote = pPlayerPool->GetAt(wVictim);
        if (m_byteTeam != 0xFF && pRemote && pRemote->GetTeam() == m_byteTeam)
            return true;
        return false;
    }
    if (wActor != INVALID_ACTOR_ID)
    {
        SendGiveActorDamage(wActor, fDamage, iWeapon, iBodyPart);
        return true;
    }
    return false;
}

void CLocalPlayer::OnBulletFired(CEntity *pHitEntity, const CVector &vecOrigin, const CVector &vecHit, int iWeapon)
{
    // only lagcompmode 1 and 2 install sa-mp's shot hooks
    int iLagComp = pNetGame->GetSettings()->iLagCompensation;
    if (iLagComp != 1 && iLagComp != 2)
        return;
    #pragma todo("bullet sync: sa-mp records per CWeapon::ProcessLineOfSight with the ped's current weapon, sniper via CBulletInfo; our hook is in DoBulletImpact")

    BULLET_SYNC_DATA bullet;
    memset(&bullet, 0, sizeof(bullet));
    bullet.vecOrigin = vecOrigin;
    bullet.vecHitPos = vecHit;
    bullet.byteWeaponID = (BYTE)iWeapon;
    bullet.wHitID = 0xFFFF;

    if (pHitEntity)
    {
        if (pHitEntity->GetIsTypePed())
        {
            WORD wID = FindRemotePlayer(pHitEntity);
            if (wID != INVALID_PLAYER_ID)
            {
                bullet.byteHitType = BULLET_HIT_TYPE_PLAYER;
                bullet.wHitID = wID;
            }
        }
        else if (pHitEntity->GetIsTypeVehicle())
        {
            WORD wID = pNetGame->GetVehiclePool()->FindIDFromGtaPtr(pHitEntity);
            if (wID != INVALID_VEHICLE_ID)
            {
                bullet.byteHitType = BULLET_HIT_TYPE_VEHICLE;
                bullet.wHitID = wID;
            }
        }
        else if (pHitEntity->GetIsTypeObject() && pNetGame->GetObjectPool())
        {
            WORD wID = pNetGame->GetObjectPool()->FindIDFromGtaPtr(pHitEntity);
            if (wID != INVALID_OBJECT_ID)
            {
                bullet.byteHitType = BULLET_HIT_TYPE_OBJECT;
                bullet.wHitID = wID;
            }
        }
    }

    if (bullet.byteHitType != BULLET_HIT_TYPE_NONE)
    {
        // lagcompmode 1: offset in the hit entity's space, 2: from its position only
        if (iLagComp == 2)
            bullet.vecOffsets = vecHit - pHitEntity->GetPosition();
        else
        {
            CMatrix matInv = Invert(pHitEntity->GetMatrix());
            bullet.vecOffsets = matInv * vecHit;
        }
    }
    else
    {
        if (iWeapon == WEAPONTYPE_SNIPERRIFLE && !pHitEntity)
            return;
        bullet.vecOffsets = vecHit;
    }
    SendBulletSyncData(&bullet);
}

// engine hooks (nethooks.h)

static CLocalPlayer *NetLocal()
{
    if (!pNetGame || !pNetGame->GetPlayerPool())
        return nullptr;
    return pNetGame->GetPlayerPool()->GetLocalPlayer();
}

bool NetHook_LocalPlayerEnterVehicle(CVehicle *pVehicle, bool bPassenger)
{
    CLocalPlayer *pLocal = NetLocal();
    if (!pLocal || !pVehicle)
        return true;

    WORD wID = pNetGame->GetVehiclePool()->FindIDFromGtaPtr(pVehicle);
    if (wID == INVALID_VEHICLE_ID)
        return false;
    NetVehicle *pNet = pNetGame->GetVehiclePool()->GetNetVehicle(wID);
    if (pNet && pNet->bLocked)
        return false;
    if (pVehicle->GetModelIndex() == MODEL_NO_ENTRY)
        return false;
    if (pLocal->GetPed() && NetPedIsCuffed(pLocal->GetPed()))
        return false;
    #pragma todo("sa-mp also refuses while carrying and when the driver's ped type is not PLAYER1")
    if (pVehicle->pDriver && !bPassenger)
    {
        WORD wDriver = pNetGame->GetPlayerPool()->FindRemotePlayerIDFromPed(pVehicle->pDriver);
        if (wDriver != INVALID_PLAYER_ID && pNetGame->GetPlayerPool()->IsNPC(wDriver))
            return false;
    }

    CPlayerPed *pPed = pLocal->GetPed();
    if (pPed && pPed->GetWeapon()->m_eWeaponType == WEAPONTYPE_PARACHUTE)
        pPed->SetCurrentWeapon(WEAPONTYPE_UNARMED);

    pLocal->SendEnterVehicleNotification(wID, bPassenger);
    return true;
}

bool NetHook_LocalPlayerExitVehicle(CVehicle *pVehicle)
{
    CLocalPlayer *pLocal = NetLocal();
    if (pLocal && pVehicle)
        return pLocal->OnExitVehicle(pVehicle);
    return false;
}

bool NetHook_PedDamage(CPed *pVictim, CEntity *pAttacker, int iWeapon, float fDamage, int iBodyPart)
{
    CLocalPlayer *pLocal = NetLocal();
    if (!pLocal || !pVictim)
        return false;
    return pLocal->OnPedDamage(pVictim, pAttacker, iWeapon, fDamage, iBodyPart);
}

void NetHook_BulletFired(CEntity *pShooter, CEntity *pHitEntity, const CVector &vecOrigin, const CVector &vecHit,
                         int iWeapon)
{
    CLocalPlayer *pLocal = NetLocal();
    if (!pLocal || !pShooter || pShooter != (CEntity *)pLocal->GetPed())
        return;
    pLocal->OnBulletFired(pHitEntity, vecOrigin, vecHit, iWeapon);
}
