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
    BYTE byteTeam;
    int iSkin;
    BYTE unk;
    CVector vecPos;
    float fRotation;
    int iSpawnWeapons[3];
    int iSpawnWeaponsAmmo[3];
};
static_assert(sizeof(PLAYER_SPAWN_INFO) == 46, "PLAYER_SPAWN_INFO");
#pragma pack(pop)

class CLocalPlayer
{
public:
    CLocalPlayer();
    ~CLocalPlayer();

    void ResetData();
    bool Process();

    CPlayerPed *GetPed();
    bool IsActive() { return m_bIsActive; }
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
    WORD GetAimedPlayer() { return m_wAimedPlayer; }
    WORD GetAimedActor() { return m_wAimedActor; }
    void ProcessSurfing();
    CEntity *GetSurfingEntity() { return m_pSurfingEntity; }

    // engine notifications (see nethooks.h)
    void OnEnterVehicle(CVehicle *pVehicle, bool bPassenger);
    void OnExitVehicle(CVehicle *pVehicle);

    PLAYER_SPAWN_INFO m_SpawnInfo;
    bool m_bHasSpawnInfo;
    bool m_bClearedToSpawn;
    bool m_bWaitingForSpawnRequestReply;
    bool m_bWantsAnotherClass;
    int m_iSelectedClass;
    DWORD m_dwLastSpawnSelectionTick;
    DWORD m_dwInitialSelectionTick;
    bool m_bIsSpectating;
    BYTE m_byteSpectateMode;
    BYTE m_byteSpectateType; // 0 none, 1 vehicle, 2 player
    DWORD m_dwSpectateID;
    bool m_bSpectateProcessed;
    WORD m_wLastVehicleID;
    WORD m_wCurrentVehicleID;
    bool m_bInRCMode;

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
    DWORD m_dwLastUpdateOnFootData;
    DWORD m_dwLastUpdateInCarData;
    DWORD m_dwLastUpdatePassengerData;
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
};

// send rates in ms, changed by InitGame
extern int iNetModeNormalOnfootSendRate;
extern int iNetModeNormalIncarSendRate;
extern int iNetModeFiringSendRate;
extern int iNetModeSendMultiplier;
