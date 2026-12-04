#include "net_stubs.h"

// placeholder bodies so the gui links without the netcode, delete at merge

CNetGame *pNetGame;

float CRemotePlayer::GetReportedHealth() { return 0.0f; }
float CRemotePlayer::GetReportedArmour() { return 0.0f; }
CPed *CRemotePlayer::GetPed() { return nullptr; }
DWORD CRemotePlayer::GetColorAsARGB() { return 0xffffffff; }
BYTE CRemotePlayer::GetState() { return 0; }
int CRemotePlayer::GetStatus() { return 0; }

DWORD CLocalPlayer::GetColorAsARGB() { return 0xffffffff; }
CPed *CLocalPlayer::GetPed() { return nullptr; }


BOOL CPlayerPool::IsConnected(WORD) { return FALSE; }
CRemotePlayer *CPlayerPool::GetPlayer(WORD) { return nullptr; }
const char *CPlayerPool::GetName(WORD) { return ""; }
int CPlayerPool::GetScore(WORD) { return 0; }
DWORD CPlayerPool::GetPing(WORD) { return 0; }
CLocalPlayer *CPlayerPool::GetLocalPlayer() { return nullptr; }
WORD CPlayerPool::GetLocalId() { return 0; }
const char *CPlayerPool::GetLocalPlayerName() { return "Player"; }
int CPlayerPool::GetLocalScore() { return 0; }
DWORD CPlayerPool::GetLocalPing() { return 0; }
int CPlayerPool::GetLargestId() { return 0; }

CTextDraw *CTextDrawPool::Get(WORD) { return nullptr; }
void CTextDrawPool::Draw() {}

void CLabelPool::Draw() {}

CPlayerPool *CNetGame::GetPlayerPool() { return nullptr; }
CTextDrawPool *CNetGame::GetTextDrawPool() { return nullptr; }
CLabelPool *CNetGame::GetLabelPool() { return nullptr; }
const char *CNetGame::GetHostName() { return "SA-MP"; }
DWORD CNetGame::GetState() { return 0; }
float CNetGame::GetNameTagDrawDistance() { return 70.0f; }
BOOL CNetGame::GetShowNameTags() { return TRUE; }

void NetGetStatisticsString(char *buffer, int size)
{
    if (size > 0)
        buffer[0] = 0;
}
