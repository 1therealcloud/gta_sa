#pragma once

#include "netgame.h"

class CPed;
class CPlayerPed;
class CVehicle;
class CEntity;

#pragma pack(push, 1)
// wire layout of SetSpawnInfo / RequestClass replies (0.3.7, no custom model)
struct PLAYER_SPAWN_INFO
{
    uint8_t byteTeam;
    int32_t iSkin;
    uint8_t unk;
    CVector vecPos;
    float fRotation;
    int32_t iSpawnWeapons[3];
    int32_t iSpawnWeaponsAmmo[3];
};
#pragma pack(pop)
NET_WIRE_SIZE(PLAYER_SPAWN_INFO, 46);
NET_WIRE_OFFSET(PLAYER_SPAWN_INFO, byteTeam, 0);
NET_WIRE_OFFSET(PLAYER_SPAWN_INFO, iSkin, 1);
NET_WIRE_OFFSET(PLAYER_SPAWN_INFO, unk, 5);
NET_WIRE_OFFSET(PLAYER_SPAWN_INFO, vecPos, 6);
NET_WIRE_OFFSET(PLAYER_SPAWN_INFO, fRotation, 18);
NET_WIRE_OFFSET(PLAYER_SPAWN_INFO, iSpawnWeapons, 22);
NET_WIRE_OFFSET(PLAYER_SPAWN_INFO, iSpawnWeaponsAmmo, 34);

class CLocalPlayer
{
public:
    CLocalPlayer();
    ~CLocalPlayer();

    void ResetData();
    bool Process();

    CPlayerPed *GetPed();
    bool IsActive() { return m_bIsActive; }
    void SetActive(bool bActive) { m_bIsActive = bActive; }
    bool IsWasted() { return m_bIsWasted; }
    void SetWasted(bool bWasted) { m_bIsWasted = bWasted; }

    // sync senders
    void SendOnFootFullSyncData();
    void SendInCarFullSyncData();
    void SendPassengerFullSyncData();
    void SendAimSyncData();
    void SendTrailerData(WORD wTrailerID);
    void SendUnoccupiedData(WORD wVehicleID, BYTE byteSeat);
    void SendSpectatorData();
    void SendStatsUpdate();
    void SendWastedNotification();
    void SendBulletSyncData(BULLET_SYNC_DATA *pData);
    void SendTakeDamage(WORD wPlayerID, float fDamage, int iWeapon, int iBodyPart);
    void SendGiveDamage(WORD wPlayerID, float fDamage, int iWeapon, int iBodyPart);
    void SendGiveActorDamage(WORD wActorID, float fDamage, int iWeapon, int iBodyPart);
    void SendEnterVehicleNotification(WORD wVehicleID, bool bPassenger);
    void SendExitVehicleNotification(WORD wVehicleID);
    void SendInteriorChange(BYTE byteInterior);
    void SendVehicleDamage(WORD wVehicleID);
    void UpdateWeapons();
    void UpdateCameraTarget();

    int GetOptimumInCarSendRate();
    int GetOptimumOnFootSendRate();

    // spawn and class selection
    void SetSpawnInfo(PLAYER_SPAWN_INFO *pSpawn);
    bool Spawn();
    void RequestClass(int iClass);
    void RequestSpawn();
    void HandleClassSelection();
    void HandleClassSelectionOutcome(bool bOutcome);
    void ProcessClassSelection();
    // samp's PrevClass and NextClass, the keys and the spawn screen's buttons
    void SelectPrevClass();
    void SelectNextClass();
    void HandleSpawnScreenButton(int iButton);
    void CloseClassSelection();
    void ReturnToClassSelection() { m_bWantsAnotherClass = true; }
    bool IsInRCMode() { return m_bInRCMode; }

    // chat and commands
    void Say(const char *szText);
    void SendCommand(const char *szCmd);

    // spectating
    void ToggleSpectating(bool bToggle);
    void SpectatePlayer(WORD wPlayerID);
    void SpectateVehicle(WORD wVehicleID);
    bool IsSpectating() { return m_bIsSpectating; }
    void ProcessSpectating();

    // misc state used by rpcs and gui
    void SetPlayerColor(DWORD dwColor);
    DWORD GetPlayerColorAsRGBA();
    DWORD GetPlayerColorAsARGB();
    void SetTeam(BYTE byteTeam) { m_byteTeam = byteTeam; }
    BYTE GetTeam() { return m_byteTeam; }
    void ApplySpecialAction(BYTE byteSpecialAction);
    BYTE GetSpecialAction();
    void ProcessSpecialActions();
    bool ProcessUnoccupiedSync(WORD wVehicleID, CVehicle *pVehicle);
    DWORD m_dwAnimation = 0;
    bool m_bAnimationSent = false;
    WORD GetAimedPlayer() { return m_wAimedPlayer; }
    WORD GetAimedActor() { return m_wAimedActor; }
    void ProcessSurfing();
    void ApplySurfingPhysics();
    CEntity *GetSurfingEntity() { return m_pSurfingEntity; }
    // stops surfing; with pEntity only when surfing that one (it is going away)
    void ClearSurfing(CEntity *pEntity = nullptr);
    // sa-mp's !g_localSkipInitialState: scm events are dropped until this
    bool HasSpawnedOnce() { return !m_bFirstSpawn; }

    // engine notifications (see nethooks.h)
    void OnEnterVehicle(CVehicle *pVehicle, bool bPassenger);
    bool OnExitVehicle(CVehicle *pVehicle);
    bool OnPedDamage(CPed *pVictim, CEntity *pAttacker, int iWeapon, float fDamage, int iBodyPart);
    void OnBulletFired(CEntity *pHitEntity, const CVector &vecOrigin, const CVector &vecHit, int iWeapon);

    // sa-mp's own key bitmask from the pad (KEY_* in the server includes)
    static WORD GetKeys(WORD *pLR, WORD *pUD);

    PLAYER_SPAWN_INFO m_SpawnInfo;
    bool m_bHasSpawnInfo;
    bool m_bClearedToSpawn;
    bool m_bWaitingForSpawnRequestReply;
    // samp: the spawn screen is up, set by the first ProcessClassSelection
    bool m_bClassSelectionActive;
    bool m_bWantsAnotherClass;
    int m_iSelectedClass;
    DWORD m_dwLastSpawnSelectionTick;
    DWORD m_dwInitialSelectionTick;
    bool m_bIsSpectating;
    BYTE m_byteSpectateMode;
    BYTE m_byteSpectateType; // 0 none, 1 player, 2 vehicle
    DWORD m_dwSpectateID;
    bool m_bSpectateProcessed;
    WORD m_wLastVehicleID;
    WORD m_wCurrentVehicleID;
    bool m_bInRCMode;

    // object, vehicle, player, actor id under the camera (0xffff none)
    WORD GetCameraTarget(int iKind) { return m_wCameraTarget[iKind]; }

private:
    bool m_bIsActive;
    bool m_bIsWasted;
    BYTE m_byteTeam;
    WORD m_wAimedPlayer;
    WORD m_wAimedActor;
    BYTE m_byteLastInterior;

    ONFOOT_SYNC_DATA m_OnFootData;
    INCAR_SYNC_DATA m_InCarData;
    PASSENGER_SYNC_DATA m_PassengerData;
    TRAILER_SYNC_DATA m_TrailerData;
    AIM_SYNC_DATA m_AimData;

    DWORD m_dwLastSendTick;
    DWORD m_dwLastSendSpecTick;
    DWORD m_dwLastAimSendTick;
    DWORD m_dwLastStatsUpdateTick;
    DWORD m_dwLastWeaponsUpdateTick;
    DWORD m_dwLastHeadUpdate;
    // one tick for every HasDataChanged, as sa-mp
    DWORD m_dwLastChangedDataTick;
    DWORD m_dwLastUnoccupiedSyncTick;
    int m_iLastStatsMoney;
    int m_iLastStatsAmmo;
    BYTE m_byteLastWeapon[13];
    DWORD m_dwLastAmmo[13];
    BYTE m_byteCurrentWeapon;
    bool m_bPassengerDriveByMode;

    CEntity *m_pSurfingEntity;
    WORD m_wSurfingID;
    CVector m_vecSurfOffset;

    // last damage state of the vehicle we drive, compared to send DamageVehicle
    WORD m_wDamageVehicle;
    DWORD m_dwLastPanelDamage;
    DWORD m_dwLastDoorDamage;
    BYTE m_byteLastLightDamage;
    BYTE m_byteLastTireDamage;

    // added by the port
    bool HasDataChanged(const void *pNew, void *pOld, int iSize);
    BYTE GetDeathInfo(WORD *pKiller);
    void ProcessPassengerEntry();
    void ProcessVehicleWorldBounds(CVehicle *pVehicle);
    void ProcessOnFootWorldBounds();
    BYTE GetPassengerSeat(CVehicle *pVehicle);

    BYTE m_byteSpecialAction;
    DWORD m_dwPlayerColor;
    bool m_bFirstSpawn;
    DWORD m_dwLastSurfTick;
    BYTE m_byteSurfMode; // 1 vehicle, 2 object
    bool m_bSurfLocked;
    DWORD m_dwSurfContactState;
    DWORD m_dwTrainCamTick;
    DWORD m_dwLastCameraTargetTick;
    WORD m_wCameraTarget[4];
    DWORD m_dwZoneDisplayTick;
    DWORD m_dwLastPassengerEntryTick;
    BYTE m_byteLastSpecWeapon;
};

// send rates in ms, changed by InitGame
extern int iNetModeNormalOnfootSendRate;
extern int iNetModeNormalIncarSendRate;
extern int iNetModeFiringSendRate;
extern int iNetModeSendMultiplier;
