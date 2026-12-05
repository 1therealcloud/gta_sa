#pragma once

#include <windows.h>

#include <RakClientInterface.h>
#include <BitStream.h>
#include <NetworkTypes.h>

#include "../Maths/Vector.h"
#include "synchronization.h"
#include "rpcids.h"

class CPlayerPool;
class CNetVehiclePool;
class CNetObjectPool;
class CPickupPool;
class CTextDrawPool;
class CLabelPool;
class CGangZonePool;
class CMenuPool;
class CActorPool;

#define NETGAME_VERSION 4057  // 0.3.7
#define NETGAME_CLIENT_VERSION_STRING "0.3.7-R5"

#define MAX_PLAYERS 1004
#define MAX_VEHICLES 2000
#define MAX_OBJECTS 1000
#define MAX_PLAYER_OBJECTS 1000
#define MAX_PICKUPS 4096
#define MAX_TEXT_DRAWS 2048
#define MAX_PLAYER_TEXT_DRAWS 256
#define MAX_LABELS 2048
#define MAX_PLAYER_LABELS 1024
#define MAX_GANG_ZONES 1024
#define MAX_MENUS 128
#define MAX_ACTORS 1000
#define MAX_MAP_ICONS 100
#define MAX_PLAYER_NAME 24
#define INVALID_PLAYER_ID 0xFFFF
#define INVALID_VEHICLE_ID 0xFFFF
#define INVALID_OBJECT_ID 0xFFFF
#define INVALID_ACTOR_ID 0xFFFF

enum eNetGameState
{
    GAMESTATE_NONE = 0,
    GAMESTATE_WAIT_CONNECT = 1,
    GAMESTATE_CONNECTING = 2,
    GAMESTATE_AWAIT_JOIN = 6,
    GAMESTATE_CONNECTED = 5,
    GAMESTATE_RESTARTING = 11,
};

// server settings received with InitGame
struct NETGAME_SETTINGS
{
    bool bUseCJWalk;
    int iDeathDropMoney;
    float fWorldBoundaries[4]; // max x, min x, max y, min y
    bool bAllowWeapons;
    float fGravity;
    bool bDisableEnterExits;
    BOOL bVehicleFriendlyFire;
    bool bHoldTime;
    bool bInstagib;
    bool bZoneNames;
    bool bFriendlyFire;
    int iSpawnsAvailable;
    float fNameTagDrawDistance;
    bool bManualVehicleEngineAndLight;
    BYTE byteWorldTime_Hour;
    BYTE byteWorldTime_Minute;
    BYTE byteWeather;
    bool bNameTagLOS;
    int iShowPlayerMarkers;
    float fGlobalChatRadius;
    bool bShowNameTags;
    bool bLimitGlobalChatRadius;
    bool bStuntBonus;
    float fNameTagsDistance;
    int iLagCompensation;
};

class CNetGame
{
public:
    CNetGame(const char *szHostOrIp, int iPort, const char *szPlayerName, const char *szPass);
    ~CNetGame();

    void Process();
    void ProcessGameStuff();

    CPlayerPool *GetPlayerPool() { return m_pPlayerPool; }
    CNetVehiclePool *GetVehiclePool() { return m_pVehiclePool; }
    CNetObjectPool *GetObjectPool() { return m_pObjectPool; }
    CPickupPool *GetPickupPool() { return m_pPickupPool; }
    CTextDrawPool *GetTextDrawPool() { return m_pTextDrawPool; }
    CLabelPool *GetLabelPool() { return m_pLabelPool; }
    CGangZonePool *GetGangZonePool() { return m_pGangZonePool; }
    CMenuPool *GetMenuPool() { return m_pMenuPool; }
    CActorPool *GetActorPool() { return m_pActorPool; }
    RakClientInterface *GetRakClient() { return m_pRakClient; }
    NETGAME_SETTINGS *GetSettings() { return &m_Settings; }

    int GetGameState() { return m_iGameState; }
    void SetGameState(int iState) { m_iGameState = iState; }
    const char *GetHostName() { return m_szHostName; }
    void SetHostName(const char *szName);
    const char *GetHostAddress() { return m_szHostOrIp; }
    int GetHostPort() { return m_iPort; }
    bool GetLanMode() { return m_bLanMode; }
    void SetLanMode(bool bLanMode) { m_bLanMode = bLanMode; }

    void InitPools();
    void ResetVehiclePool();
    void ResetObjectPool();
    void ResetPickupPool();
    void ResetMenuPool();
    void ResetTextDrawPool();
    void ResetGangZonePool();
    void ResetLabelPool();
    void ResetActorPool();
    void ResetPlayerPool();
    void ShutdownForGameModeRestart();

    void ResetMapIcons();
    void SetMapIcon(BYTE byteIndex, float fX, float fY, float fZ, BYTE byteIcon, DWORD dwColor, int iStyle);
    void DisableMapIcon(BYTE byteIndex);

    void UpdatePlayerScoresAndPings();
    void ToggleNameTagStatus();
    bool ShowNameTagStatus() { return m_bShowNameTagStatus; }

    DWORD GetTime();

    // shared settings toggled by rpcs
    bool m_bDisableVehicleCollisions;
    bool m_bZoneNames;
    bool m_bInstagib;
    bool m_bNameTagLOS;
    bool m_bShowPlayerTags;
    int m_iSpawnsAvailable;
    bool m_bUpdateCameraTarget;

private:
    void UpdateNetwork();
    void Connect();
    void SpawnScreen();
    void ApplyHeldWorldTime();

    void Packet_AuthKey(Packet *p);
    void Packet_ConnectionSucceeded(Packet *p);
    void Packet_ConnectionLost(Packet *p);
    void Packet_DisconnectionNotification(Packet *p);
    void Packet_PlayerSync(Packet *p);
    void Packet_VehicleSync(Packet *p);
    void Packet_PassengerSync(Packet *p);
    void Packet_AimSync(Packet *p);
    void Packet_BulletSync(Packet *p);
    void Packet_UnoccupiedSync(Packet *p);
    void Packet_TrailerSync(Packet *p);
    void Packet_MarkersSync(Packet *p);

    RakClientInterface *m_pRakClient;
    CPlayerPool *m_pPlayerPool;
    CNetVehiclePool *m_pVehiclePool;
    CNetObjectPool *m_pObjectPool;
    CPickupPool *m_pPickupPool;
    CTextDrawPool *m_pTextDrawPool;
    CLabelPool *m_pLabelPool;
    CGangZonePool *m_pGangZonePool;
    CMenuPool *m_pMenuPool;
    CActorPool *m_pActorPool;

    NETGAME_SETTINGS m_Settings;
    int m_iGameState;
    DWORD m_dwLastConnectAttempt;
    DWORD m_dwLastScoreUpdate;
    char m_szHostName[256];
    char m_szHostOrIp[256];
    int m_iPort;
    bool m_bLanMode;
    bool m_bShowNameTagStatus;
    int m_iMapIcons[MAX_MAP_ICONS]; // radar blip handles, 0 when unused
};

extern CNetGame *pNetGame;

// startup and per frame entry points called by the engine
void NetGameStartup();
// -c -h -p -n [-z] on the command line
bool NetIsNetworkLaunch();
// false (after telling the user) when a file the client loads from the game folder is missing
bool NetCheckClientFiles();
void NetGameProcess();
void NetGameShutdown();

// raknet statistics text for the gui's net stats window
void NetGetStatisticsString(char *buffer, int size);

// shared bitstream helpers for compressed sync values (sa-mp 0.3.7 encoding)
void NetReadNormQuat(RakNet::BitStream *bs, NetQuaternion *q);
void NetWriteNormQuat(RakNet::BitStream *bs, const NetQuaternion *q);
void NetReadVector(RakNet::BitStream *bs, CVector *v);
void NetWriteVector(RakNet::BitStream *bs, const CVector *v);
