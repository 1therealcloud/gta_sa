#pragma once

#include "netgame.h"

#include <string>

class CLocalPlayer;
class CRemotePlayer;
class CPed;

// sa-mp's PlayerColors: rgba by player id, the default palette until the server sets one
void NetResetPlayerColors();
void NetSetPlayerColor(DWORD dwIndex, DWORD dwColor);
// also the radar colour lookup: 1004..1006 are sa-mp's fixed blip colours, anything else is returned as is
DWORD NetGetPlayerColor(DWORD dwIndex);

// per-player scoreboard info (sa-mp's CPlayerInfo, renamed to avoid the engine's CPlayerInfo)
class CNetPlayerInfo
{
public:
    CNetPlayerInfo(const char *szName, bool bIsNPC);
    ~CNetPlayerInfo();

    CRemotePlayer *GetRemotePlayer() { return m_pRemotePlayer; }
    const char *GetName() { return m_strName.c_str(); }
    void SetName(const char *szName) { m_strName = szName; }
    int GetScore() { return m_iScore; }
    void SetScore(int iScore) { m_iScore = iScore; }
    DWORD GetPing() { return m_dwPing; }
    void SetPing(DWORD dwPing) { m_dwPing = dwPing; }
    bool IsNPC() { return m_bIsNPC; }

private:
    CRemotePlayer *m_pRemotePlayer;
    std::string m_strName;
    int m_iScore;
    DWORD m_dwPing;
    bool m_bIsNPC;
};

class CPlayerPool
{
public:
    CPlayerPool();
    ~CPlayerPool();

    bool Process();

    bool New(WORD wPlayerID, const char *szPlayerName, bool bIsNPC);
    bool Delete(WORD wPlayerID, BYTE byteReason);

    CLocalPlayer *GetLocalPlayer() { return m_pLocalPlayer; }
    WORD GetLocalPlayerID() { return m_wLocalPlayerID; }
    void SetLocalPlayerID(WORD wID) { m_wLocalPlayerID = wID; }
    const char *GetLocalPlayerName() { return m_strLocalPlayerName.c_str(); }
    void SetLocalPlayerName(const char *szName) { m_strLocalPlayerName = szName; }
    int GetLocalPlayerScore() { return m_iLocalPlayerScore; }
    void SetLocalPlayerScore(int iScore) { m_iLocalPlayerScore = iScore; }
    DWORD GetLocalPlayerPing() { return m_dwLocalPlayerPing; }
    void SetLocalPlayerPing(DWORD dwPing) { m_dwLocalPlayerPing = dwPing; }

    bool GetSlotState(WORD wPlayerID) { return wPlayerID < MAX_PLAYERS && m_bPlayerSlotState[wPlayerID]; }
    CRemotePlayer *GetAt(WORD wPlayerID);
    CNetPlayerInfo *GetPlayerInfo(WORD wPlayerID) { return wPlayerID < MAX_PLAYERS ? m_pPlayers[wPlayerID] : nullptr; }

    const char *GetPlayerName(WORD wPlayerID);
    void SetPlayerName(WORD wPlayerID, const char *szName);
    int GetPlayerScore(WORD wPlayerID);
    void SetPlayerScore(WORD wPlayerID, int iScore);
    DWORD GetPlayerPing(WORD wPlayerID);
    void SetPlayerPing(WORD wPlayerID, DWORD dwPing);
    bool IsNPC(WORD wPlayerID);

    // player id for an engine ped (local player included), INVALID_PLAYER_ID when none
    WORD FindRemotePlayerIDFromPed(CPed *pPed);
    CRemotePlayer *FindRemotePlayerFromGameSlot(int iSlot);

    int GetLastPlayerId() { return m_iLastPlayerId; }
    int GetCount(bool bIncludeNPC = true);
    void UpdateLastPlayerId();
    void DeactivateAll();

private:
    WORD m_wLocalPlayerID;
    std::string m_strLocalPlayerName;
    CLocalPlayer *m_pLocalPlayer;
    int m_iLocalPlayerScore;
    DWORD m_dwLocalPlayerPing;
    int m_iLastPlayerId;
    CNetPlayerInfo *m_pPlayers[MAX_PLAYERS];
    bool m_bPlayerSlotState[MAX_PLAYERS];
};
