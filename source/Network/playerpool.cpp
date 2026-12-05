#include "playerpool.h"
#include "localplayer.h"
#include "remoteplayer.h"
#include "netutil.h"
#include "nethooks.h"

#include "../Peds/PlayerPed.h"

// sa-mp's 1000 entry default table is these 100 colours ten times over
static const DWORD s_dwDefaultPlayerColors[100] = {
    0xff8c13ff, 0xc715ffff, 0x20b2aaff, 0xdc143cff, 0x6495edff, 0xf0e68cff, 0x778899ff, 0xff1493ff, 0xf4a460ff, 0xee82eeff,
    0xffd720ff, 0x8b4513ff, 0x4949a0ff, 0x148b8bff, 0x14ff7fff, 0x556b2fff, 0x0fd9faff, 0x10dc29ff, 0x534081ff, 0x0495cdff,
    0xef6ce8ff, 0xbd34daff, 0x247c1bff, 0x0c8e5dff, 0x635b03ff, 0xcb7ed3ff, 0x65adebff, 0x5c1accff, 0xf2f853ff, 0x11f891ff,
    0x7b39aaff, 0x53eb10ff, 0x54137dff, 0x275222ff, 0xf09f5bff, 0x3d0a4fff, 0x22f767ff, 0xd63034ff, 0x9a6980ff, 0xdfb935ff,
    0x3793faff, 0x90239dff, 0xe9ab2fff, 0xaf2ff3ff, 0x057f94ff, 0xb98519ff, 0x388eeaff, 0x028151ff, 0xa55043ff, 0x0de018ff,
    0x93ab1cff, 0x95baf0ff, 0x369976ff, 0x18f71fff, 0x4b8987ff, 0x491b9eff, 0x829dc7ff, 0xbce635ff, 0xcea6dfff, 0x20d4adff,
    0x2d74fdff, 0x3c1c0dff, 0x12d6d4ff, 0x48c000ff, 0x2a51e2ff, 0xe3ac12ff, 0xfc42a8ff, 0x2fc827ff, 0x1a30bfff, 0xb740c2ff,
    0x42acf5ff, 0x2fd9deff, 0xfafb71ff, 0x05d1cdff, 0xc471bdff, 0x94436eff, 0xc1f7ecff, 0xce79eeff, 0xbd1ef2ff, 0x93b7e4ff,
    0x3214aaff, 0x184d3bff, 0xae4b99ff, 0x7e49d7ff, 0x4c436eff, 0xfa24ccff, 0xce76beff, 0xa04e0aff, 0x9f945cff, 0xdcde3dff,
    0x10c9c5ff, 0x70524dff, 0x0be472ff, 0x8a2cd7ff, 0x6152c2ff, 0xcf72a9ff, 0xe59338ff, 0xeedc2dff, 0xd8c762ff, 0x3fe65cff,
};

// sa-mp's table only covers ids below 1000
static DWORD s_dwPlayerColors[1000];

void NetResetPlayerColors()
{
    for (int i = 0; i < 1000; i++)
        s_dwPlayerColors[i] = s_dwDefaultPlayerColors[i % 100];
}

void NetSetPlayerColor(DWORD dwIndex, DWORD dwColor)
{
    if (dwIndex < 1000)
        s_dwPlayerColors[dwIndex] = dwColor;
}

DWORD NetGetPlayerColor(DWORD dwIndex)
{
    if (dwIndex == 1004)
        return 0x89a4c440;
    if (dwIndex == 1005)
        return 0xaa0000ff;
    if (dwIndex == 1006)
        return 0xe2c063ff;
    if (dwIndex < 1000)
        return s_dwPlayerColors[dwIndex];
    return dwIndex;
}

bool NetHook_RadarTraceColour(unsigned int nColourIndex, unsigned int *pColour)
{
    if (!pNetGame)
        return false;
    *pColour = NetGetPlayerColor(nColourIndex);
    return true;
}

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
    // sa-mp doesn't check the spectate type, a spectated vehicle with this id stops it too
    if (m_pLocalPlayer && m_pLocalPlayer->IsSpectating() && m_pLocalPlayer->m_dwSpectateID == wPlayerID)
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
