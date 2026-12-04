#include "playerpool.h"
#include "localplayer.h"
#include "remoteplayer.h"
#include "netutil.h"

#include "../Peds/PlayerPed.h"

CNetPlayerInfo::CNetPlayerInfo(const char *szName, bool bIsNPC)
{
    m_strName = szName;
    m_iScore = 0;
    m_dwPing = 0;
    m_bIsNPC = bIsNPC;
    m_pRemotePlayer = new CRemotePlayer();
}

CNetPlayerInfo::~CNetPlayerInfo()
{
    delete m_pRemotePlayer;
    m_pRemotePlayer = nullptr;
}

CPlayerPool::CPlayerPool()
{
    for (int i = 0; i < MAX_PLAYERS; i++)
    {
        m_pPlayers[i] = nullptr;
        m_bPlayerSlotState[i] = false;
    }
    m_pLocalPlayer = new CLocalPlayer();
    m_iLocalPlayerScore = 0;
    m_dwLocalPlayerPing = 0;
    m_wLocalPlayerID = 0;
    m_iLastPlayerId = 0;
}

CPlayerPool::~CPlayerPool()
{
    delete m_pLocalPlayer;
    m_pLocalPlayer = nullptr;
    for (int i = 0; i < MAX_PLAYERS; i++)
        Delete((WORD)i, 0);
}

bool CPlayerPool::Process()
{
    for (int i = 0; i <= m_iLastPlayerId; i++)
    {
        if (m_bPlayerSlotState[i] && m_pPlayers[i])
            m_pPlayers[i]->GetRemotePlayer()->Process();
    }
    if (m_pLocalPlayer)
        m_pLocalPlayer->Process();
    return true;
}

bool CPlayerPool::New(WORD wPlayerID, const char *szPlayerName, bool bIsNPC)
{
    if (wPlayerID >= MAX_PLAYERS)
        return false;
    if (m_pPlayers[wPlayerID])
        Delete(wPlayerID, 0);
    m_pPlayers[wPlayerID] = new CNetPlayerInfo(szPlayerName, bIsNPC);
    CRemotePlayer *pRemote = m_pPlayers[wPlayerID]->GetRemotePlayer();
    pRemote->SetID(wPlayerID);
    if (bIsNPC)
        pRemote->SetNPC(true);
    m_bPlayerSlotState[wPlayerID] = true;
    UpdateLastPlayerId();
    return true;
}

bool CPlayerPool::Delete(WORD wPlayerID, BYTE byteReason)
{
    (void)byteReason;
    if (wPlayerID >= MAX_PLAYERS || !m_bPlayerSlotState[wPlayerID] || !m_pPlayers[wPlayerID])
        return false;
    if (m_pLocalPlayer && m_pLocalPlayer->IsSpectating() && m_pLocalPlayer->m_byteSpectateType == 1 &&
        m_pLocalPlayer->m_dwSpectateID == wPlayerID)
        m_pLocalPlayer->ToggleSpectating(false);
    m_bPlayerSlotState[wPlayerID] = false;
    delete m_pPlayers[wPlayerID];
    m_pPlayers[wPlayerID] = nullptr;
    UpdateLastPlayerId();
    return true;
}

CRemotePlayer *CPlayerPool::GetAt(WORD wPlayerID)
{
    if (wPlayerID >= MAX_PLAYERS || !m_pPlayers[wPlayerID])
        return nullptr;
    return m_pPlayers[wPlayerID]->GetRemotePlayer();
}

const char *CPlayerPool::GetPlayerName(WORD wPlayerID)
{
    if (wPlayerID == m_wLocalPlayerID)
        return m_strLocalPlayerName.c_str();
    if (wPlayerID >= MAX_PLAYERS || !m_pPlayers[wPlayerID])
        return nullptr;
    return m_pPlayers[wPlayerID]->GetName();
}

void CPlayerPool::SetPlayerName(WORD wPlayerID, const char *szName)
{
    if (wPlayerID < MAX_PLAYERS && m_pPlayers[wPlayerID])
        m_pPlayers[wPlayerID]->SetName(szName);
}

int CPlayerPool::GetPlayerScore(WORD wPlayerID)
{
    if (wPlayerID >= MAX_PLAYERS || !m_pPlayers[wPlayerID])
        return 0;
    return m_pPlayers[wPlayerID]->GetScore();
}

void CPlayerPool::SetPlayerScore(WORD wPlayerID, int iScore)
{
    if (wPlayerID == m_wLocalPlayerID)
    {
        m_iLocalPlayerScore = iScore;
        return;
    }
    if (wPlayerID < MAX_PLAYERS && m_pPlayers[wPlayerID])
        m_pPlayers[wPlayerID]->SetScore(iScore);
}

DWORD CPlayerPool::GetPlayerPing(WORD wPlayerID)
{
    if (wPlayerID >= MAX_PLAYERS || !m_pPlayers[wPlayerID])
        return 0;
    return m_pPlayers[wPlayerID]->GetPing();
}

void CPlayerPool::SetPlayerPing(WORD wPlayerID, DWORD dwPing)
{
    if (wPlayerID == m_wLocalPlayerID)
    {
        m_dwLocalPlayerPing = dwPing;
        return;
    }
    if (wPlayerID < MAX_PLAYERS && m_pPlayers[wPlayerID])
        m_pPlayers[wPlayerID]->SetPing(dwPing);
}

bool CPlayerPool::IsNPC(WORD wPlayerID)
{
    return wPlayerID < MAX_PLAYERS && m_pPlayers[wPlayerID] && m_pPlayers[wPlayerID]->IsNPC();
}

WORD CPlayerPool::FindRemotePlayerIDFromPed(CPed *pPed)
{
    if (!pPed)
        return INVALID_PLAYER_ID;
    if (pPed == (CPed *)NetGetLocalPed())
        return m_wLocalPlayerID;
    for (int i = 0; i <= m_iLastPlayerId; i++)
    {
        if (m_bPlayerSlotState[i] && m_pPlayers[i] && (CPed *)m_pPlayers[i]->GetRemotePlayer()->GetPlayerPed() == pPed)
            return (WORD)i;
    }
    return INVALID_PLAYER_ID;
}

CRemotePlayer *CPlayerPool::FindRemotePlayerFromGameSlot(int iSlot)
{
    if (iSlot < NET_FIRST_REMOTE_SLOT)
        return nullptr;
    for (int i = 0; i <= m_iLastPlayerId; i++)
    {
        if (m_bPlayerSlotState[i] && m_pPlayers[i] && m_pPlayers[i]->GetRemotePlayer()->GetGameSlot() == iSlot)
            return m_pPlayers[i]->GetRemotePlayer();
    }
    return nullptr;
}

int CPlayerPool::GetCount(bool bIncludeNPC)
{
    int iCount = 0;
    for (int i = 0; i < MAX_PLAYERS; i++)
    {
        if (m_bPlayerSlotState[i] && (bIncludeNPC || !m_pPlayers[i]->IsNPC()))
            iCount++;
    }
    return iCount;
}

void CPlayerPool::UpdateLastPlayerId()
{
    int iLast = 0;
    for (int i = 0; i < MAX_PLAYERS; i++)
        if (m_bPlayerSlotState[i])
            iLast = i;
    m_iLastPlayerId = iLast;
}

void CPlayerPool::DeactivateAll()
{
    m_pLocalPlayer->SetActive(false);
    m_pLocalPlayer->m_iSelectedClass = 0;
    for (int i = 0; i < MAX_PLAYERS; i++)
    {
        if (m_bPlayerSlotState[i] && m_pPlayers[i])
        {
            CRemotePlayer *pRemote = m_pPlayers[i]->GetRemotePlayer();
            pRemote->SetState(PLAYER_STATE_NONE);
            pRemote->ShowNameTag(true);
        }
    }
}
