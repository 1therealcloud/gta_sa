#pragma once

#include "netgame.h"

class CPed;
class CPlayerPed;
class CVehicle;
class CEntity;
class CPad;

class CRemotePlayer
{
public:
    CRemotePlayer();
    ~CRemotePlayer();

    void Process();
    void ResetAllSyncAttributes();

    // incoming sync
    void StoreSyncData(ONFOOT_SYNC_DATA *pData, DWORD dwTime);
    void StoreInCarSyncData(INCAR_SYNC_DATA *pData, DWORD dwTime);
    void StorePassengerSyncData(PASSENGER_SYNC_DATA *pData);
    void StoreAimSyncData(AIM_SYNC_DATA *pData);
    void StoreTrailerSyncData(TRAILER_SYNC_DATA *pData);
    void StoreUnoccupiedSyncData(UNOCCUPIED_SYNC_DATA *pData);
    void StoreBulletSyncData(BULLET_SYNC_DATA *pData);

    // markers (packet 208)
    void ShowGlobalMarker(short sX, short sY, short sZ);
    void HideGlobalMarker();

    // lifetime
    bool Spawn(BYTE byteTeam, int iSkin, CVector *vecPos, float fRotation, DWORD dwColor, BYTE byteFightingStyle);
    void Remove();
    void HandleDeath();
    void PutInCurrentVehicle();
    void EnterVehicle(WORD wVehicleID, bool bPassenger);
    void ExitVehicle();
    void Say(const char *szText);

    void SetID(WORD wPlayerID) { m_wPlayerID = wPlayerID; }
    WORD GetID() { return m_wPlayerID; }
    CPlayerPed *GetPlayerPed() { return m_pPlayerPed; }
    int GetGameSlot() { return m_iGameSlot; }
    CVehicle *GetVehicle();
    WORD GetVehicleID() { return m_VehicleID; }

    BYTE GetState() { return m_byteState; }
    void SetState(BYTE byteState);
    bool IsActive() { return m_pPlayerPed != nullptr && m_byteState != PLAYER_STATE_NONE; }
    void SetNPC(bool bNPC) { m_bIsNPC = bNPC; }
    bool IsNPC() { return m_bIsNPC; }
    void SetTeam(BYTE byteTeam) { m_byteTeam = byteTeam; }
    BYTE GetTeam() { return m_byteTeam; }
    void ShowNameTag(bool bShow) { m_bShowNameTag = bShow; }
    bool IsNameTagShown() { return m_bShowNameTag; }
    BYTE GetSpecialAction() { return m_byteSpecialAction; }
    // set by the ApplyAnimation rpc so the synced anim does not stop it
    void SetScriptedAnimation(bool bOn) { m_bScriptedAnimation = bOn; }
    // no sync for 2s, shown as paused on the name tag
    bool IsPaused();
    float GetReportedHealth() { return m_fReportedHealth; }
    float GetReportedArmour() { return m_fReportedArmour; }
    void SetReportedHealth(float f) { m_fReportedHealth = f; }
    void SetReportedArmour(float f) { m_fReportedArmour = f; }

    void SetPlayerColor(DWORD dwColor);
    DWORD GetPlayerColorAsRGBA();
    DWORD GetPlayerColorAsARGB();

    float GetDistanceFromLocalPlayer();
    float GetDistanceFromRemotePlayer(CRemotePlayer *pFromPlayer);

    // called around CPlayerPed::ProcessControl of this ped to swap in our synced pad/aim state
    void ApplyControlState(bool bSwapFocus = true);
    bool IsControlStateApplied() const { return m_bControlStateApplied; }
    void RestoreControlState();

    ONFOOT_SYNC_DATA m_ofSync;
    INCAR_SYNC_DATA m_icSync;
    PASSENGER_SYNC_DATA m_psSync;
    AIM_SYNC_DATA m_aimSync;
    TRAILER_SYNC_DATA m_trSync;

private:
    void UpdateOnFootPositionAndSpeed(CVector *vecPos, CVector *vecMoveSpeed);
    void UpdateOnFootTargetPosition();
    void UpdateOnFootRotation();
    void UpdateInCarMatrixAndSpeed(NetQuaternion *quat, CVector *vecPos, CVector *vecMoveSpeed);
    void UpdateInCarTargetPosition();
    void UpdateVehicleRotation();
    void ApplyVehicleExtras(CVehicle *pVehicle, float fExtra);
    void UpdateTrainDriverMatrixAndSpeed(CVector *vecPos, CVector *vecMoveSpeed, float fSpeed);
    void ProcessSpecialActions(BYTE byteSpecialAction);
    void HandleVehicleEntryExit();
    void HandleAnimations();
    void ArmSyncedWeapon(BYTE byteWeapon);
    CEntity *GetSurfingEntity();
    void ApplySurfingMatrix(CEntity *pEntity);

    WORD m_wPlayerID;
    CPlayerPed *m_pPlayerPed;
    int m_iGameSlot; // CWorld::Players slot, 2..209
    CVehicle *m_pCurrentVehicle;
    WORD m_VehicleID;
    BYTE m_byteState;
    BYTE m_byteUpdateFromNetwork;
    BYTE m_byteSeatID;
    BYTE m_byteTeam;
    BYTE m_byteSpecialAction;
    bool m_bIsNPC;
    bool m_bShowNameTag;
    bool m_bPassengerDriveByMode;
    bool m_bJetpack;
    DWORD m_dwAppliedAnimation;
    bool m_bScriptedAnimation;
    float m_fReportedHealth;
    float m_fReportedArmour;
    DWORD m_dwLastRecvTick;
    DWORD m_dwLastNetworkTimestamp;
    DWORD m_dwLastHeadUpdate;
    DWORD m_dwWaitForEntryExitAnims;
    DWORD m_dwPlayerColor;

    CVector m_vecOnFootTargetPos;
    CVector m_vecOnFootTargetSpeed;
    CVector m_vecInCarTargetPos;
    CVector m_vecInCarTargetSpeed;
    NetQuaternion m_InCarQuaternion;
    CVector m_vecPositionInaccuracy;

    // radar marker for streamed out players
    bool m_bShowGlobalMarker;
    short m_sGlobalMarkerPos[3];
    int m_iGlobalMarker;
    int m_iArrowMarker = -1;

    // saved local state while ApplyControlState is in effect
    BYTE m_SavedPad[0x130];
    bool m_bControlStateApplied;
    unsigned char m_SavedPlayerInFocus;
};
