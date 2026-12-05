#include "localplayer.h"
#include "netutil.h"
#include "nethooks.h"
#include "playerpool.h"
#include "remoteplayer.h"
#include "vehiclepool.h"
#include "objectpool.h"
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

static bool IsRCModel(int iModel)
{
    return iModel == 441 || iModel == 464 || iModel == 465 || iModel == 501 || iModel == 564 || iModel == 594;
}

static BYTE PackFloat(float f)
{
    if (f <= 0.0f)
        return 0;
    if (f >= 255.0f)
        return 255;
    return (BYTE)f;
}

static bool KeyDown(int vk)
{
    // ascii keys as the pad stores them
    return CPad::NewKeyState.kAscii[(BYTE)vk] != 0;
}

static bool KeyJustDown(int vk)
{
    return CPad::NewKeyState.kAscii[(BYTE)vk] && !CPad::OldKeyState.kAscii[(BYTE)vk];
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

static void DisplayHud(bool bShow)
{
    // opcode 0826
    CScriptState::bDisplayHud = bShow;
}

static WORD FindPlayerIDFromEntity(CEntity *pEntity)
{
    if (!pEntity)
        return INVALID_PLAYER_ID;
    CPlayerPool *pPlayerPool = pNetGame->GetPlayerPool();
    if (pEntity->GetIsTypePed())
        return pPlayerPool->FindRemotePlayerIDFromPed((CPed *)pEntity);
    if (pEntity->GetIsTypeVehicle() && ((CVehicle *)pEntity)->pDriver)
        return pPlayerPool->FindRemotePlayerIDFromPed(((CVehicle *)pEntity)->pDriver);
    return INVALID_PLAYER_ID;
}

CLocalPlayer::CLocalPlayer()
{
    m_dwPlayerColor = 0;
    m_bFirstSpawn = true;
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
    m_bWantsAnotherClass = false;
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
    m_dwLastUpdateOnFootData = dwNow;
    m_dwLastUpdateInCarData = dwNow;
    m_dwLastUpdatePassengerData = dwNow;
    m_dwLastUnoccupiedSyncTick = dwNow;
    m_iLastStatsMoney = 0;
    m_iLastStatsAmmo = 0;
    memset(m_byteLastWeapon, 0, sizeof(m_byteLastWeapon));
    memset(m_dwLastAmmo, 0, sizeof(m_dwLastAmmo));
    m_byteCurrentWeapon = 0;
    m_bPassengerDriveByMode = false;

    m_pSurfingEntity = nullptr;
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

    if (s.LeftShoulder1)
        wKeys |= KEY_ACTION;
    if (s.ShockButtonL)
        wKeys |= KEY_CROUCH;
    if (s.ButtonCircle)
        wKeys |= KEY_FIRE;
    if (s.ButtonCross)
        wKeys |= KEY_SPRINT;
    if (s.ButtonTriangle)
        wKeys |= KEY_SECONDARY_ATTACK;
    if (s.ButtonSquare)
        wKeys |= KEY_JUMP;
    if (s.RightShoulder2)
        wKeys |= KEY_LOOK_RIGHT;
    if (s.RightShoulder1)
        wKeys |= KEY_HANDBRAKE;
    if (s.LeftShoulder2)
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

bool CLocalPlayer::HasDataChanged(const void *pNew, void *pOld, int iSize, DWORD *pLastTick)
{
    DWORD dwNow = NetGetTickCount();
    if (dwNow - *pLastTick > 500 || memcmp(pNew, pOld, iSize))
    {
        memcpy(pOld, pNew, iSize);
        *pLastTick = dwNow;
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
    return iNetModeNormalOnfootSendRate + pNetGame->GetPlayerPool()->GetCount();
}

int CLocalPlayer::GetOptimumInCarSendRate()
{
    if (!GetPed())
        return NETMODE_NOPED_SEND_RATE;
    if (pNetGame->GetLanMode())
        return NETMODE_LAN_SEND_RATE;
    return iNetModeNormalIncarSendRate + pNetGame->GetPlayerPool()->GetCount();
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

    // high bits are the yes/no keys
    BYTE byteExtraKeys = 0;
    if (KeyDown('Y'))
        byteExtraKeys |= 1;
    if (KeyDown('N'))
        byteExtraKeys |= 2;
    ofSync.byteCurrentWeapon = (byteExtraKeys << 6) | ((BYTE)pPed->GetWeapon()->m_eWeaponType & 0x3F);
    ofSync.byteSpecialAction = GetSpecialAction();
    ofSync.vecMoveSpeed = pPed->GetMoveSpeed();

    if (m_pSurfingEntity)
    {
        ofSync.vecSurfOffsets = m_vecSurfOffset;
        ofSync.wSurfInfo = m_wSurfingID;
    }

    // sa-mp keeps the last non zero anim until it has been sent once
    DWORD dwAnim = NetGetPackedAnimation(pPed);
    if (dwAnim)
    {
        m_dwAnimation = dwAnim;
        m_bAnimationSent = false;
    }
    else if (m_dwAnimation && m_bAnimationSent)
        m_dwAnimation = 0;
    ofSync.iCurrentAnimationID = m_dwAnimation;
    m_bAnimationSent = true;

    if (HasDataChanged(&ofSync, &m_OnFootData, sizeof(ofSync), &m_dwLastUpdateOnFootData))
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
    BYTE byteExtraKeys = 0;
    if (KeyDown('Y'))
        byteExtraKeys |= 1;
    if (KeyDown('N'))
        byteExtraKeys |= 2;
    icSync.byteCurrentWeapon = (byteExtraKeys << 6) | ((BYTE)pPed->GetWeapon()->m_eWeaponType & 0x3F);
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

    if (HasDataChanged(&icSync, &m_InCarData, sizeof(icSync), &m_dwLastUpdateInCarData))
    {
        RakNet::BitStream bs;
        bs.Write((BYTE)ID_NET_VEHICLE_SYNC);
        bs.Write((char *)&icSync, sizeof(icSync));
        Rak()->Send(&bs, HIGH_PRIORITY, UNRELIABLE_SEQUENCED, 1);
    }

    if (wTrailerID != INVALID_VEHICLE_ID)
        SendTrailerData(wTrailerID);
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

    RakNet::BitStream bs;
    bs.Write((BYTE)ID_NET_TRAILER_SYNC);
    bs.Write((char *)&trSync, sizeof(trSync));
    Rak()->Send(&bs, HIGH_PRIORITY, UNRELIABLE_SEQUENCED, 1);
}

BYTE CLocalPlayer::GetPassengerSeat(CVehicle *pVehicle)
{
    CPlayerPed *pPed = GetPed();
    for (int i = 0; i < 8; i++)
        if (pVehicle->pPassengers[i] == pPed)
            return (BYTE)(i + 1);
    return 0;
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
    psSync.byteSeatID = GetPassengerSeat(pVehicle) & 0x3F;
    psSync.byteDriveBy = m_bPassengerDriveByMode ? 1 : 0;
    psSync.byteCuffed = NetPedIsCuffed(pPed) ? 1 : 0;
    // high bits are the yes/no keys, as on foot
    BYTE byteExtraKeys = 0;
    if (KeyDown('Y'))
        byteExtraKeys |= 1;
    if (KeyDown('N'))
        byteExtraKeys |= 2;
    psSync.byteCurrentWeapon = (byteExtraKeys << 6) | ((BYTE)pPed->GetWeapon()->m_eWeaponType & 0x3F);
    psSync.bytePlayerHealth = PackFloat(pPed->m_nHealth);
    psSync.bytePlayerArmour = PackFloat(pPed->m_nArmour);
    psSync.wKeys = GetKeys(&psSync.lrAnalog, &psSync.udAnalog);
    psSync.vecPos = pPed->GetPosition();

    if (HasDataChanged(&psSync, &m_PassengerData, sizeof(psSync), &m_dwLastUpdatePassengerData))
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

    CCam &cam = TheCamera.Cams[TheCamera.ActiveCam];
    AIM_SYNC_DATA aimSync;
    memset(&aimSync, 0, sizeof(aimSync));
    aimSync.byteCamMode = (BYTE)cam.Mode;
    aimSync.vecAimf1 = cam.Front;
    aimSync.vecAimPos = cam.Source;
    // sa-mp sends the ped's look pitch, which the remote's aiming reads back
    aimSync.fAimZ = pPed->GetPlayerData() ? pPed->GetPlayerData()->m_fLookPitch : 0.0f;
    // sa-mp reads Cams[0].FOV as (fov - 35) / 35, scaled by 63
    aimSync.byteCamExtZoom = (BYTE)((int)((TheCamera.Cams[0].FOV - 35.0f) / 35.0f * 63.0f) & 0x3F);

    CWeapon *pWeapon = pPed->GetWeapon();
    BYTE byteState = (BYTE)pWeapon->m_eState;
    aimSync.byteWeaponState = byteState == WEAPONSTATE_RELOADING ? 3 : (byteState > 2 ? 2 : byteState);
    // sa-mp sends (aspect - 1) * 255, the remote adds 1 back
    float fAspect = CDraw::GetAspectRatio() - 1.0f;
    aimSync.aspect_ratio = (BYTE)(fAspect < 0.0f ? 0 : (fAspect > 1.0f ? 255 : (int)(fAspect * 255.0f)));

    RakNet::BitStream bs;
    bs.Write((BYTE)ID_NET_AIM_SYNC);
    bs.Write((char *)&aimSync, sizeof(aimSync));
    Rak()->Send(&bs, HIGH_PRIORITY, UNRELIABLE_SEQUENCED, 1);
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
}

// sa-mp: a passenger syncs the vehicle it sits in, otherwise the closest player within 90 does
bool CLocalPlayer::ProcessUnoccupiedSync(WORD wVehicleID, CVehicle *pVehicle)
{
    CPlayerPed *pPed = GetPed();
    if (!pVehicle || !pPed || NetIsTrainModel(pVehicle->GetModelIndex()))
        return false;
    float fLocalDist = (pVehicle->GetPosition() - pPed->GetPosition()).Magnitude();
    CVector vecSpeed = pVehicle->GetMoveSpeed();
    bool bStill = vecSpeed.x == 0.0f && vecSpeed.y == 0.0f && vecSpeed.z == 0.0f;
    if ((pVehicle->pDriver && pVehicle->pDriver->m_nPedFlags.bInVehicle) || fLocalDist > UNOCCUPIED_SYNC_RANGE ||
        bStill || pVehicle->m_pTowingVehicle)
        return false;
    // the first local player passenger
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
    CPlayerPool *pPool = pNetGame->GetPlayerPool();
    WORD wLocal = pPool->GetLocalPlayerID();
    WORD wClosest = wLocal;
    float fBest = fLocalDist;
    for (WORD i = 0; i < MAX_PLAYERS; i++)
    {
        if (i == wLocal || !pPool->GetSlotState(i))
            continue;
        CRemotePlayer *pRemote = pPool->GetAt(i);
        CPlayerPed *pRemotePed = pRemote ? pRemote->GetPlayerPed() : nullptr;
        if (!pRemotePed)
            continue;
        float fDist = (pVehicle->GetPosition() - pRemotePed->GetPosition()).Magnitude();
        if (fDist < fBest)
        {
            fBest = fDist;
            wClosest = i;
        }
    }
    if (wClosest != wLocal)
        return false;
    SendUnoccupiedData(wVehicleID, 0);
    return true;
}

void CLocalPlayer::SendSpectatorData()
{
    SPECTATOR_SYNC_DATA spSync;
    memset(&spSync, 0, sizeof(spSync));
    spSync.wKeys = GetKeys(&spSync.lrAnalog, &spSync.udAnalog);
    spSync.vecPos = TheCamera.Cams[TheCamera.ActiveCam].Source;

    RakNet::BitStream bs;
    bs.Write((BYTE)ID_NET_SPECTATOR_SYNC);
    bs.Write((char *)&spSync, sizeof(spSync));
    Rak()->Send(&bs, HIGH_PRIORITY, UNRELIABLE_SEQUENCED, 1);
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

void CLocalPlayer::SendWastedNotification()
{
    CPlayerPed *pPed = GetPed();
    BYTE byteReason = 255;
    WORD wKiller = INVALID_PLAYER_ID;
    if (pPed)
    {
        byteReason = (BYTE)pPed->LastDamagedWeaponType;
        wKiller = FindPlayerIDFromEntity(pPed->pLastDamageEntity);
    }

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
    Rak()->RPC(&RPC_GiveTakeDamage, &bs, HIGH_PRIORITY, RELIABLE_SEQUENCED, 0, false);
}

void CLocalPlayer::SendGiveDamage(WORD wPlayerID, float fDamage, int iWeapon, int iBodyPart)
{
    RakNet::BitStream bs;
    bs.Write(false);
    bs.Write(wPlayerID);
    bs.Write(fDamage);
    bs.Write(iWeapon);
    bs.Write(iBodyPart);
    Rak()->RPC(&RPC_GiveTakeDamage, &bs, HIGH_PRIORITY, RELIABLE_SEQUENCED, 0, false);
}

void CLocalPlayer::SendGiveActorDamage(WORD wActorID, float fDamage, int iWeapon, int iBodyPart)
{
    RakNet::BitStream bs;
    bs.Write(false);
    bs.Write(wActorID);
    bs.Write(fDamage);
    bs.Write(iWeapon);
    bs.Write(iBodyPart);
    Rak()->RPC(&RPC_GiveActorDamage, &bs, HIGH_PRIORITY, RELIABLE_SEQUENCED, 0, false);
}

void CLocalPlayer::SendEnterVehicleNotification(WORD wVehicleID, bool bPassenger)
{
    RakNet::BitStream bs;
    bs.Write(wVehicleID);
    bs.Write((BYTE)(bPassenger ? 1 : 0));
    Rak()->RPC(&RPC_EnterVehicle, &bs, HIGH_PRIORITY, RELIABLE_SEQUENCED, 0, false);

    CVehicle *pVehicle = pNetGame->GetVehiclePool()->GetAt(wVehicleID);
    if (pVehicle && IsTrainModel(pVehicle->GetModelIndex()))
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

    if (pPed && pVehicle->pDriver == pPed)
        m_wLastVehicleID = wVehicleID;
    if (IsTrainModel(pVehicle->GetModelIndex()))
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
    if (!pVehicle || pVehicle->GetBaseVehicleType() != VEHICLE_TYPE_CAR)
        return;
    CDamageManager &dm = ((CAutomobile *)pVehicle)->Damage;

    DWORD dwPanels = dm.m_Panels;
    DWORD dwDoors = dm.m_Door[0] | (dm.m_Door[1] << 8) | (dm.m_Door[2] << 16) | (dm.m_Door[3] << 24);
    BYTE byteLights = (BYTE)dm.m_Lights;
    BYTE byteTires = (BYTE)(((dm.m_Wheel[0] ? 1 : 0) << 3) | ((dm.m_Wheel[1] ? 1 : 0) << 2) |
                            ((dm.m_Wheel[2] ? 1 : 0) << 1) | (dm.m_Wheel[3] ? 1 : 0));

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
    if (!pPed || !m_bIsActive)
        return;
    DWORD dwNow = NetGetTickCount();
    if (dwNow - m_dwLastWeaponsUpdateTick < 100)
        return;
    m_dwLastWeaponsUpdateTick = dwNow;

    // aimed targets come from the lock-on
    CEntity *pTarget = pPed->GetWeaponLockOnTarget();
    m_wAimedPlayer = INVALID_PLAYER_ID;
    m_wAimedActor = INVALID_ACTOR_ID;
    if (pTarget && pTarget->GetIsTypePed())
    {
        m_wAimedPlayer = pNetGame->GetPlayerPool()->FindRemotePlayerIDFromPed((CPed *)pTarget);
        if (m_wAimedPlayer == INVALID_PLAYER_ID && pNetGame->GetActorPool())
            m_wAimedActor = pNetGame->GetActorPool()->FindIDFromGtaPtr((CPed *)pTarget);
    }

    RakNet::BitStream bs;
    bs.Write((BYTE)ID_NET_WEAPONS_UPDATE);
    bs.Write(m_wAimedPlayer);
    bs.Write(m_wAimedActor);

    bool bChanged = false;
    for (int i = 0; i < 13; i++)
    {
        BYTE byteType = (BYTE)pPed->m_WeaponSlots[i].m_eWeaponType;
        DWORD dwAmmo = (DWORD)pPed->m_WeaponSlots[i].m_nAmmoTotal;
        if (byteType != m_byteLastWeapon[i] || dwAmmo != m_dwLastAmmo[i])
        {
            m_byteLastWeapon[i] = byteType;
            m_dwLastAmmo[i] = dwAmmo;
            bs.Write((BYTE)i);
            bs.Write(byteType);
            bs.Write((WORD)dwAmmo);
            bChanged = true;
        }
    }
    if (bChanged)
        Rak()->Send(&bs, HIGH_PRIORITY, UNRELIABLE, 0);
}

void CLocalPlayer::UpdateCameraTarget()
{
    if (!pNetGame->m_bUpdateCameraTarget)
        return;
    DWORD dwNow = NetGetTickCount();
    if (dwNow - m_dwLastCameraTargetTick < 100)
        return;
    m_dwLastCameraTargetTick = dwNow;

    CCam &cam = TheCamera.Cams[TheCamera.ActiveCam];
    CVector vecEnd = cam.Source + cam.Front * CAMERA_TARGET_RANGE;
    CColPoint colPoint;
    CEntity *pHit = nullptr;
    WORD wObject = INVALID_OBJECT_ID, wVehicle = INVALID_VEHICLE_ID, wPlayer = INVALID_PLAYER_ID,
         wActor = INVALID_ACTOR_ID;

    if (CWorld::ProcessLineOfSight(cam.Source, vecEnd, colPoint, pHit, false, true, true, true, false, false, false,
                                   false) &&
        pHit)
    {
        if (pHit->GetIsTypeObject() && pNetGame->GetObjectPool())
            wObject = pNetGame->GetObjectPool()->FindIDFromGtaPtr(pHit);
        else if (pHit->GetIsTypeVehicle())
            wVehicle = pNetGame->GetVehiclePool()->FindIDFromGtaPtr(pHit);
        else if (pHit->GetIsTypePed())
        {
            wPlayer = pNetGame->GetPlayerPool()->FindRemotePlayerIDFromPed((CPed *)pHit);
            if (wPlayer == INVALID_PLAYER_ID && pNetGame->GetActorPool())
                wActor = pNetGame->GetActorPool()->FindIDFromGtaPtr((CPed *)pHit);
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

bool CLocalPlayer::Spawn()
{
    if (!m_bHasSpawnInfo)
        return false;
    CPlayerPed *pPed = GetPed();
    if (!pPed)
        return false;

    CloseClassSelection();
    TheCamera.RestoreWithJumpCut();
    DisplayHud(true);
    SetPlayerControllable(true);
    if (!m_bFirstSpawn)
        pPed->SetInitialState();
    m_bFirstSpawn = false;

    NetSetPedModel(pPed, m_SpawnInfo.iSkin);
    pPed->ClearWeapons();
    m_byteSpecialAction = SPECIAL_ACTION_NONE;
    NetPedResetState(pPed);
    m_pSurfingEntity = nullptr;
    m_byteSurfMode = 0;

    for (int i = 2; i >= 0; i--)
    {
        if (m_SpawnInfo.iSpawnWeapons[i] > 0 && m_SpawnInfo.iSpawnWeapons[i] != -1)
        {
            NetLoadModel(CWeaponInfo::GetWeaponInfo((eWeaponType)m_SpawnInfo.iSpawnWeapons[i], WEAPONSKILL_STD)->GetModelId());
            pPed->GiveWeapon((eWeaponType)m_SpawnInfo.iSpawnWeapons[i], m_SpawnInfo.iSpawnWeaponsAmmo[i], false);
        }
    }
    #pragma todo("disable random train traffic (sa-mp opcode 06d7), no engine switch found")

    CVector vecPos = m_SpawnInfo.vecPos;
    vecPos.z += 0.5f;
    NetTeleportPed(pPed, vecPos);
    NetSetPedHeading(pPed, m_SpawnInfo.fRotation);
    pPed->m_nHealth = 100.0f;

    m_bIsWasted = false;
    m_bIsActive = true;
    m_bWantsAnotherClass = false;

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
        DisplayHud(false);
        SetPlayerControllable(false);
        if (pPed->m_nPedFlags.bInVehicle)
            NetRemovePedFromVehicle(pPed);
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
        DisplayHud(false);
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
    if (m_bIsSpectating && !bToggle)
        Spawn();
    m_bIsSpectating = bToggle;
    m_byteSpectateType = 0;
    m_dwSpectateID = 0xFFFFFFFF;
    m_bSpectateProcessed = false;
}

void CLocalPlayer::SpectatePlayer(WORD wPlayerID)
{
    CRemotePlayer *pRemote = pNetGame->GetPlayerPool()->GetAt(wPlayerID);
    if (!pRemote || !pRemote->GetPlayerPed())
        return;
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
    }
    if (dwNow - m_dwLastAimSendTick > (DWORD)(GetOptimumOnFootSendRate() * 2))
    {
        m_dwLastAimSendTick = dwNow;
        SendAimSyncData();
    }

    DisplayHud(false);
    if (pPed)
    {
        pPed->m_nHealth = 100.0f;
        NetTeleportPed(pPed, TheCamera.Cams[TheCamera.ActiveCam].Source);
    }

    if (m_byteSpectateType == 0)
    {
        if (!m_bSpectateProcessed)
        {
            // opcode 015f, 0160
            TheCamera.SetCamPositionForFixedMode(CVector(50.0f, 50.0f, 50.0f), CVector(0.0f, 0.0f, 0.0f));
            TheCamera.TakeControlNoEntity(CVector(60.0f, 60.0f, 50.0f), 2, 1);
            m_bSpectateProcessed = true;
        }
        return;
    }

    // modes: 1 normal, 2 fixed, 3 side
    Int16 sMode;
    if (m_byteSpectateType == 1)
    {
        CRemotePlayer *pRemote = pNetGame->GetPlayerPool()->GetAt((WORD)m_dwSpectateID);
        if (!pRemote || !pRemote->GetPlayerPed() || pRemote->GetState() == PLAYER_STATE_NONE)
        {
            m_byteSpectateType = 0;
            m_bSpectateProcessed = false;
            return;
        }
        CPlayerPed *pTarget = pRemote->GetPlayerPed();
        if (pTarget->m_nPedFlags.bInVehicle && pTarget->m_pMyVehicle)
        {
            sMode = m_byteSpectateMode == 2 ? 15 : (m_byteSpectateMode == 3 ? 14 : 18);
            if (!m_bSpectateProcessed || TheCamera.Cams[TheCamera.ActiveCam].CamTargetEntity != pTarget->m_pMyVehicle)
            {
                // opcode 0158
                TheCamera.TakeControl(pTarget->m_pMyVehicle, sMode, 2, 1);
                m_bSpectateProcessed = true;
            }
        }
        else
        {
            sMode = m_byteSpectateMode == 2 ? 15 : (m_byteSpectateMode == 3 ? 14 : 4);
            if (!m_bSpectateProcessed || TheCamera.Cams[TheCamera.ActiveCam].CamTargetEntity != pTarget)
            {
                // opcode 0159
                TheCamera.TakeControl(pTarget, sMode, 2, 1);
                m_bSpectateProcessed = true;
            }
        }
    }
    else if (m_byteSpectateType == 2)
    {
        CVehicle *pVehicle = pNetGame->GetVehiclePool()->GetAt((WORD)m_dwSpectateID);
        if (!pVehicle)
        {
            m_byteSpectateType = 0;
            m_bSpectateProcessed = false;
            return;
        }
        if (!m_bSpectateProcessed)
        {
            sMode = m_byteSpectateMode == 2 ? 15 : (m_byteSpectateMode == 3 ? 14 : 18);
            TheCamera.TakeControl(pVehicle, sMode, 2, 1);
            m_bSpectateProcessed = true;
        }
    }
}

void CLocalPlayer::SetPlayerColor(DWORD dwColor)
{
    // sa-mp only stores it in its colour table; our blips take the rgba directly
    m_dwPlayerColor = dwColor;
}

DWORD CLocalPlayer::GetPlayerColorAsRGBA()
{
    return m_dwPlayerColor;
}

DWORD CLocalPlayer::GetPlayerColorAsARGB()
{
    return NetRGBAtoARGB(m_dwPlayerColor);
}

void CLocalPlayer::ClearSurfing(CEntity *pEntity)
{
    if (pEntity && pEntity != m_pSurfingEntity)
        return;
    m_pSurfingEntity = nullptr;
    m_wSurfingID = INVALID_VEHICLE_ID;
    m_byteSurfMode = 0;
}

void CLocalPlayer::ProcessSurfing()
{
    CPlayerPed *pPed = GetPed();
    if (!pPed)
        return;
    DWORD dwNow = NetGetTickCount();

    CEntity *pFloor = pPed->m_pGroundPhysical;
    CEntity *pNew = nullptr;
    WORD wNewID = INVALID_VEHICLE_ID;
    BYTE byteMode = 0;

    if (pFloor && pFloor->GetIsTypeVehicle())
    {
        WORD wID = pNetGame->GetVehiclePool()->FindIDFromGtaPtr(pFloor);
        CVehicle *pVehicle = (CVehicle *)pFloor;
        if (wID != INVALID_VEHICLE_ID && pVehicle->pDriver && pVehicle->GetMoveSpeed().Magnitude() > 0.0001f)
        {
            pNew = pFloor;
            wNewID = wID;
            byteMode = 1;
        }
    }
    else if (pFloor && pFloor->GetIsTypeObject() && pNetGame->GetObjectPool())
    {
        WORD wID = pNetGame->GetObjectPool()->FindIDFromGtaPtr(pFloor);
        if (wID != INVALID_OBJECT_ID && ((CPhysical *)pFloor)->GetMoveSpeed().Magnitude() > 0.0001f)
        {
            pNew = pFloor;
            wNewID = (WORD)(wID + MAX_VEHICLES);
            byteMode = 2;
        }
    }

    if (pNew)
    {
        if (pNew != m_pSurfingEntity)
        {
            m_pSurfingEntity = pNew;
            m_wSurfingID = wNewID;
            m_byteSurfMode = byteMode;
            CMatrix matInv = Invert(pNew->GetMatrix());
            m_vecSurfOffset = matInv * pPed->GetPosition();
        }
        m_dwLastSurfTick = dwNow;
    }
    else if (m_pSurfingEntity && dwNow - m_dwLastSurfTick > SURFING_TIMEOUT)
    {
        m_pSurfingEntity = nullptr;
        m_wSurfingID = INVALID_VEHICLE_ID;
        m_byteSurfMode = 0;
    }

    if (m_pSurfingEntity)
        ApplySurfingPhysics();
}

void CLocalPlayer::ApplySurfingPhysics()
{
    CPlayerPed *pPed = GetPed();
    CEntity *pEnt = m_pSurfingEntity;
    if (!pPed || !pEnt)
        return;

    WORD lr, ud;
    WORD wKeys = GetKeys(&lr, &ud);
    if (!lr && !ud && !(wKeys & (KEY_JUMP | KEY_SPRINT)))
    {
        // standing still, ride along with the entity
        CVector vecWorld = pEnt->GetMatrix() * m_vecSurfOffset;
        pPed->GetPosition() = vecWorld;
        pPed->SetMoveSpeed(((CPhysical *)pEnt)->GetMoveSpeed());
    }
    else
    {
        CMatrix matInv = Invert(pEnt->GetMatrix());
        m_vecSurfOffset = matInv * pPed->GetPosition();
    }
}

void CLocalPlayer::ProcessPassengerEntry()
{
    CPlayerPed *pPed = GetPed();
    if (!pPed || pPed->m_nPedFlags.bInVehicle)
        return;
    if (!KeyJustDown('G'))
        return;
    DWORD dwNow = NetGetTickCount();
    if (dwNow - m_dwLastPassengerEntryTick < 500)
        return;
    m_dwLastPassengerEntryTick = dwNow;

    WORD wID = pNetGame->GetVehiclePool()->FindNearestToLocalPlayerPed();
    CVehicle *pVehicle = pNetGame->GetVehiclePool()->GetAt(wID);
    if (!pVehicle || (pVehicle->GetPosition() - pPed->GetPosition()).Magnitude() > PASSENGER_ENTRY_RANGE)
        return;
    NetVehicle *pNet = pNetGame->GetVehiclePool()->GetNetVehicle(wID);
    if (pNet && pNet->bLocked)
        return;
    if (pVehicle->GetModelIndex() == MODEL_NO_ENTRY)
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

    if (m_bIsActive && pPed && !m_bIsWasted)
    {
        // death
        if (pPed->GetPedState() == PED_DIE || pPed->GetPedState() == PED_DEAD || pPed->m_nHealth <= 0.0f)
        {
            if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
            {
                WORD wID = pNetGame->GetVehiclePool()->FindIDFromGtaPtr(pPed->m_pMyVehicle);
                if (wID != INVALID_VEHICLE_ID)
                    SendInCarFullSyncData();
            }
            SendWastedNotification();
            NetSetDrunkLevel(0);
            NetProcessDrunk(pPed);
            m_bIsActive = false;
            m_bIsWasted = true;
            m_pSurfingEntity = nullptr;
            return true;
        }

        if (m_byteSpecialAction == SPECIAL_ACTION_USEJETPACK && !pPed->GetPedIntelligence()->GetTaskJetPack())
            m_byteSpecialAction = SPECIAL_ACTION_NONE;
        ProcessSpecialActions();
        NetProcessDrunk(pPed);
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
        }
        else if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle && pPed->m_pMyVehicle->pDriver == pPed)
        {
            CVehicle *pVehicle = pPed->m_pMyVehicle;
            WORD wID = pNetGame->GetVehiclePool()->FindIDFromGtaPtr(pVehicle);
            m_wCurrentVehicleID = wID;
            m_pSurfingEntity = nullptr;

            if (m_dwTrainCamTick && dwNow - m_dwTrainCamTick > 1000 && IsTrainModel(pVehicle->GetModelIndex()))
            {
                TheCamera.RestoreWithJumpCut();
                m_dwTrainCamTick = 0;
            }

            ProcessVehicleWorldBounds(pVehicle);

            // turret vehicles send aim every frame
            bool bTurret = pVehicle->GetModelIndex() == 432 || pVehicle->GetModelIndex() == 601 ||
                           pVehicle->GetModelIndex() == 407;
            if (bTurret || dwNow - m_dwLastAimSendTick > 1000)
            {
                m_dwLastAimSendTick = dwNow;
                SendAimSyncData();
            }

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
            m_wCurrentVehicleID = pNetGame->GetVehiclePool()->FindIDFromGtaPtr(pPed->m_pMyVehicle);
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
        else
        {
            // on foot
            if (m_wCurrentVehicleID != INVALID_VEHICLE_ID)
            {
                m_wLastVehicleID = m_wCurrentVehicleID;
                m_wCurrentVehicleID = INVALID_VEHICLE_ID;
                m_bInRCMode = false;
            }
            m_bPassengerDriveByMode = false;
            ProcessSurfing();
            ProcessPassengerEntry();
            ProcessOnFootWorldBounds();

            WORD wKeys = GetKeys(nullptr, nullptr);
            int iRate = GetOptimumOnFootSendRate();
            if (wKeys != m_OnFootData.wKeys || dwNow - m_dwLastSendTick > (DWORD)iRate)
            {
                m_dwLastSendTick = dwNow;
                SendOnFootFullSyncData();
            }

            // without lag compensation sa-mp sends aim data at the firing rate
            DWORD dwAimRate = !(wKeys & (KEY_FIRE | KEY_HANDBRAKE)) ? 1000
                              : !pNetGame->GetSettings()->iLagCompensation
                                  ? (DWORD)iNetModeFiringSendRate
                                  : 100;
            if (dwNow - m_dwLastAimSendTick > dwAimRate)
            {
                m_dwLastAimSendTick = dwNow;
                SendAimSyncData();
            }
        }

        if (CPad::GetPad(0)->GetFunctionKeyJustDown(3) && !m_bWantsAnotherClass)
        {
            m_bWantsAnotherClass = true;
            if (pChatWindow)
                pChatWindow->AddInfoMessage("Returning to class selection after next death");
        }
        return true;
    }

    if (NetGetDrunkLevel())
    {
        NetSetDrunkLevel(0);
        NetProcessDrunk(pPed);
    }

    if (m_bIsWasted)
    {
        // wait for the engine to restart the player
        if (pPed && pPed->GetPedState() != PED_DIE && pPed->GetPedState() != PED_DEAD && pPed->m_nHealth > 0.0f)
        {
            m_bIsWasted = false;
            if (m_bClearedToSpawn && !m_bWantsAnotherClass)
                Spawn();
            else
            {
                m_bWantsAnotherClass = false;
                m_bClearedToSpawn = false;
                m_bWaitingForSpawnRequestReply = false;
                HandleClassSelection();
            }
        }
        return true;
    }

    if (m_bIsSpectating)
    {
        CloseClassSelection();
        ProcessSpectating();
        return true;
    }

    if (pNetGame->GetGameState() == GAMESTATE_CONNECTED && !m_bIsActive)
        ProcessClassSelection();
    return true;
}

void CLocalPlayer::OnEnterVehicle(CVehicle *pVehicle, bool bPassenger)
{
    WORD wID = pNetGame->GetVehiclePool()->FindIDFromGtaPtr(pVehicle);
    if (wID != INVALID_VEHICLE_ID)
        SendEnterVehicleNotification(wID, bPassenger);
}

void CLocalPlayer::OnExitVehicle(CVehicle *pVehicle)
{
    WORD wID = pNetGame->GetVehiclePool()->FindIDFromGtaPtr(pVehicle);
    if (wID != INVALID_VEHICLE_ID)
        SendExitVehicleNotification(wID);
}

bool CLocalPlayer::OnPedDamage(CPed *pVictim, CEntity *pAttacker, int iWeapon, float fDamage, int iBodyPart)
{
    CPlayerPed *pLocal = GetPed();
    CPlayerPool *pPlayerPool = pNetGame->GetPlayerPool();
    bool bAttackerIsLocal =
        pAttacker && (pAttacker == pLocal || (pLocal && pAttacker == pLocal->m_pMyVehicle && pLocal->m_nPedFlags.bInVehicle));

    // remote players' damage is theirs to report
    if (!bAttackerIsLocal && pVictim != pLocal && pVictim->IsPlayer())
        return true;

    if (pVictim == pLocal)
    {
        WORD wAttacker = FindPlayerIDFromEntity(pAttacker);
        if (wAttacker != INVALID_PLAYER_ID && !pNetGame->GetSettings()->bFriendlyFire)
        {
            CRemotePlayer *pRemote = pPlayerPool->GetAt(wAttacker);
            if (pRemote && m_byteTeam != 0xFF && pRemote->GetTeam() == m_byteTeam)
                return true;
        }
        SendTakeDamage(wAttacker, fDamage * DAMAGE_SCALE, iWeapon, iBodyPart);
        return false;
    }

    if (bAttackerIsLocal)
    {
        WORD wVictim = pPlayerPool->FindRemotePlayerIDFromPed(pVictim);
        if (wVictim != INVALID_PLAYER_ID)
        {
            CRemotePlayer *pRemote = pPlayerPool->GetAt(wVictim);
            if (!pNetGame->GetSettings()->bFriendlyFire && pRemote && m_byteTeam != 0xFF &&
                pRemote->GetTeam() == m_byteTeam)
                return true;
            SendGiveDamage(wVictim, fDamage * DAMAGE_SCALE, iWeapon, iBodyPart);
            return true;
        }
        if (pNetGame->GetActorPool())
        {
            WORD wActor = pNetGame->GetActorPool()->FindIDFromGtaPtr(pVictim);
            if (wActor != INVALID_ACTOR_ID)
            {
                SendGiveActorDamage(wActor, fDamage, iWeapon, iBodyPart);
                return true;
            }
        }
    }
    return false;
}

void CLocalPlayer::OnBulletFired(CEntity *pHitEntity, const CVector &vecOrigin, const CVector &vecHit, int iWeapon)
{
    // lagcompmode 0: sa-mp has no shot hooks and sends no bullet sync
    int iLagComp = pNetGame->GetSettings()->iLagCompensation;
    if (!iLagComp)
        return;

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
            WORD wID = pNetGame->GetPlayerPool()->FindRemotePlayerIDFromPed((CPed *)pHitEntity);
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
        if (iWeapon == WEAPONTYPE_SNIPERRIFLE)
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

void NetHook_LocalPlayerExitVehicle(CVehicle *pVehicle)
{
    CLocalPlayer *pLocal = NetLocal();
    if (pLocal && pVehicle)
        pLocal->OnExitVehicle(pVehicle);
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
