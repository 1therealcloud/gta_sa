#pragma once

// stand-ins for the netcode the gui reads from (netgame.h, playerpool.h, textdrawpool.h)
// drop net_stubs.h and net_stubs.cpp at merge and point netapi.h at the real headers;
// only the members listed here are used by the gui

#include <windows.h>

class CPed;
class CTextDraw;

#define MAX_PLAYERS 1004
#define MAX_TEXT_DRAWS 2304
#define INVALID_PLAYER_ID 0xffff

class CRemotePlayer
{
public:
    float GetReportedHealth();
    float GetReportedArmour();
    CPed *GetPed();
    DWORD GetColorAsARGB();
    BYTE GetState();
    // 2 while the player is paused
    int GetStatus();
};

class CLocalPlayer
{
public:
    DWORD GetColorAsARGB();
    CPed *GetPed();
};

class CPlayerPool
{
public:
    // samp's CPlayerInfo clashes with the game's class, so the gui goes through the pool accessors
    BOOL IsConnected(WORD player);
    CRemotePlayer *GetPlayer(WORD player);
    const char *GetName(WORD player);
    int GetScore(WORD player);
    DWORD GetPing(WORD player);
    CLocalPlayer *GetLocalPlayer();
    WORD GetLocalId();
    const char *GetLocalPlayerName();
    int GetLocalScore();
    DWORD GetLocalPing();
    int GetLargestId();
};

class CTextDrawPool
{
public:
    CTextDraw *Get(WORD id);
    void Draw();
};

class CLabelPool
{
public:
    void Draw();
};

class CNetGame
{
public:
    CPlayerPool *GetPlayerPool();
    CTextDrawPool *GetTextDrawPool();
    CLabelPool *GetLabelPool();
    const char *GetHostName();
    DWORD GetState();
    // name tag draw distance and toggle from CNetGameSettings
    float GetNameTagDrawDistance();
    BOOL GetShowNameTags();
};

extern CNetGame *pNetGame;

// raknet statistics text for CNetStats, StatisticsToString in samp
void NetGetStatisticsString(char *buffer, int size);
