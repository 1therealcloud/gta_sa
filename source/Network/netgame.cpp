#include "../Control/shopping.h"
#include "../Scripts/Shops/CarMod.h"
#include "netgame.h"
#include "netrpc.h"
#include "scriptrpc.h"
#include "netutil.h"
#include "netcheckpoints.h"
#include "guiinterface.h"
#include "gui/clientconfig.h"
#include "playerpool.h"
#include "localplayer.h"
#include "remoteplayer.h"
#include "vehiclepool.h"
#include "objectpool.h"
#include "pickuppool.h"
#include "textdrawpool.h"
#include "labelpool.h"
#include "gangzonepool.h"
#include "menupool.h"
#include "actorpool.h"
#include "audiostream.h"
#include "pedattachments.h"
#include "netpedstate.h"
#include "objectmaterial.h"

#include <RakNetStatistics.h>

#include "../Core/World.h"
#include "../Core/Game.h"
#include "../Core/Camera.h"
#include "../Core/Clock.h"
#include "../Core/player.h"
#include "../Core/Wanted.h"
#include "../Core/Stats.h"
#include "../Scripts/ScriptState.h"
#include "../Control/entryexits.h"
#include "../FrontEnd/Frontend.h"
#include "../FrontEnd/Radar.h"
#include "../FrontEnd/hud.h"
#include "../Peds/PlayerPed.h"
#include "../Renderer/weather.h"
#include "../win/osw.h"

#include <RakNetworkFactory.h>
#include <SHA1.h>
#include <PacketEnumerations.h>
#include <GetTime.h>

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

CNetGame *pNetGame = nullptr;

static void NetProcessMapClick();

// in raknet SocketLayer.cpp, SocketLayer.h clashes with the engine's winsock.h
void SocketLayerSetDatagramPort(unsigned short port);

static int iRPC_ClientJoin = 25;
static int iRPC_UpdateScoresPingsIPs = 155;

static DWORD dwVehiclePoolCounter = 0;
static DWORD dwPickupPoolCounter = 0;

// auth key table: first 100 bytes of samp.saa entry 0xbaddea6b
static const BYTE byteAuthTable[100] = {
    0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d, 0x49, 0x48, 0x44, 0x52,
    0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x80, 0x08, 0x06, 0x00, 0x00, 0x00, 0xe4, 0xb5, 0xb7,
    0x0a, 0x00, 0x00, 0x00, 0x09, 0x70, 0x48, 0x59, 0x73, 0x00, 0x00, 0x0b, 0x13, 0x00, 0x00, 0x0b,
    0x13, 0x01, 0x00, 0x9a, 0x9c, 0x18, 0x00, 0x00, 0x00, 0x04, 0x67, 0x41, 0x4d, 0x41, 0x00, 0x00,
    0xb1, 0x8e, 0x7c, 0xfb, 0x51, 0x93, 0x00, 0x00, 0x00, 0x20, 0x63, 0x48, 0x52, 0x4d, 0x00, 0x00,
    0x7a, 0x25, 0x00, 0x00, 0x80, 0x83, 0x00, 0x00, 0xf9, 0xff, 0x00, 0x00, 0x80, 0xe9, 0x00, 0x00,
    0x75, 0x30, 0x00, 0x00,
};

// the 20 code bytes at 0x4d3aa0 of a sa-mp patched gta_sa.exe
static const BYTE byteAuthCode[20] = {
    0xff, 0x25, 0x34, 0x39, 0x4d, 0x00, 0x90, 0x90, 0x90, 0x90,
    0x56, 0x57, 0x50, 0x8b, 0x44, 0x24, 0x14, 0x8d, 0x0c, 0x80,
};

static void DigestToHex(char *szOut, const BYTE *pDigest)
{
    static const char szHex[] = "0123456789ABCDEF";
    for (int i = 0; i < 20; i++)
    {
        szOut[i * 2] = szHex[pDigest[i] >> 4];
        szOut[i * 2 + 1] = szHex[pDigest[i] & 15];
    }
    szOut[40] = 0;
}

static void Sha1WordSwapped(const char *szText, BYTE *pOut)
{
    CSHA1 sha1;
    sha1.Update((unsigned char *)szText, (unsigned int)strlen(szText));
    sha1.Final();
    BYTE hash[20];
    sha1.GetHash(hash);
    for (int i = 0; i < 20; i++)
        pOut[i] = hash[(i & ~3) + 3 - (i & 3)];
}

static void GenerateAuthKey(char *szOut, const char *szChallenge)
{
    static const BYTE byteGroupKeys[4] = {0x2f, 0x45, 0x6f, 0xdb};
    BYTE result[20];
    Sha1WordSwapped(szChallenge, result);
    for (int i = 0; i < 20; i++)
    {
        BYTE value = result[i];
        for (int round = 0; round < 100; round++)
            value = (BYTE)(byteAuthTable[round] ^ value ^ byteGroupKeys[i / 5]);
        result[i] = value ^ byteAuthCode[i];
    }
    DigestToHex(szOut, result);
}

static void GenerateGpci(char (&szOut)[101], const char *szSeed, DWORD dwFactor)
{
    BYTE t[20];
    Sha1WordSwapped(szSeed, t);
    for (int i = 0; i < 20; i++)
    {
        BYTE v = t[i];
        BYTE a = v & 3, b = (v >> 2) & 3, c = (v >> 4) & 3, d = v >> 6;
        BYTE lo = a > b ? (BYTE)((a << 2) | b) : (BYTE)((b << 2) | a);
        BYTE hi = c > d ? (BYTE)((c << 2) | d) : (BYTE)((d << 2) | c);
        t[i] = (BYTE)((hi << 4) | lo);
    }

    BYTE product[24] = {0};
    unsigned __int64 carry = 0;
    for (int i = 19; i >= 0; i--)
    {
        unsigned __int64 cur = (unsigned __int64)t[i] * dwFactor + carry;
        product[i + 4] = (BYTE)cur;
        carry = cur >> 8;
    }
    for (int i = 3; i >= 0; i--)
    {
        product[i] = (BYTE)carry;
        carry >>= 8;
    }

    static const char szHex[] = "0123456789ABCDEF";
    char *p = szOut;
    bool bStarted = false;
    for (int i = 0; i < 24; i++)
    {
        BYTE nib[2] = {(BYTE)(product[i] >> 4), (BYTE)(product[i] & 15)};
        for (int n = 0; n < 2; n++)
        {
            if (bStarted || nib[n])
            {
                *p++ = szHex[nib[n]];
                bStarted = true;
            }
        }
    }
    if (!bStarted)
        *p++ = '0';
    *p = 0;
}

static void SetDefaultSettings(NETGAME_SETTINGS *s)
{
    memset(s, 0, sizeof(*s));
    s->bNameTagLOS = true;
    s->bHoldTime = true;
    s->fNameTagDrawDistance = 60.0f;
    s->bShowNameTags = true;
    s->byteWorldTime_Hour = 12;
    s->byteWorldTime_Minute = 0;
    s->byteWeather = 1;
    s->fGravity = PHYSICAL_GRAVITY_DEFAULT;
    s->fWorldBoundaries[0] = 20000.0f;
    s->fWorldBoundaries[1] = -20000.0f;
    s->fWorldBoundaries[2] = 20000.0f;
    s->fWorldBoundaries[3] = -20000.0f;
}

CNetGame::CNetGame(const char *szHostOrIp, int iPort, const char *szPlayerName, const char *szPass)
{
    CCarMod::ms_EventHandler = NetCarModEvent;
    SetDefaultSettings(&m_Settings);
    memset(m_szHostName, 0, sizeof(m_szHostName));
    memset(m_szHostOrIp, 0, sizeof(m_szHostOrIp));
    strcpy_s(m_szHostName, "SA-MP");
    strncpy_s(m_szHostOrIp, szHostOrIp, _TRUNCATE);
    m_iPort = iPort;

    m_pRakClient = RakNetworkFactory::GetRakClientInterface();
    m_pPlayerPool = nullptr;
    m_pVehiclePool = nullptr;
    m_pObjectPool = nullptr;
    m_pPickupPool = nullptr;
    m_pTextDrawPool = nullptr;
    m_pLabelPool = nullptr;
    m_pGangZonePool = nullptr;
    m_pMenuPool = nullptr;
    m_pActorPool = nullptr;
    InitPools();
    m_pPlayerPool->SetLocalPlayerName(szPlayerName);

    SocketLayerSetDatagramPort((unsigned short)iPort);
    RegisterRPCs(m_pRakClient);
    RegisterScriptRPCs(m_pRakClient);
    m_pRakClient->SetPassword(szPass);

    memset(m_iMapIcons, 0, sizeof(m_iMapIcons));

    // EnableClock(false): no hud clock, the held world time drives the clock
    CHud::m_ClockState = 0;
    CHud::bScriptDontDisplayAreaName = true;
    NetResetPlayerColors();

    m_bDisableVehicleCollisions = false;
    m_bZoneNames = false;
    m_bInstagib = false;
    m_bNameTagLOS = true;
    m_bShowPlayerTags = true;
    m_iSpawnsAvailable = 0;
    m_bUpdateCameraTarget = false;
    m_bShowNameTagStatus = !(g_pConfig && g_pConfig->GetIntValue("nonametagstatus"));
    m_dwLastConnectAttempt = GetTickCount();
    m_dwLastScoreUpdate = 0;
    m_iGameState = GAMESTATE_WAIT_CONNECT;
    m_bLanMode = false;

    if (pChatWindow)
        pChatWindow->AddDebugMessage("{FFFFFF}SA-MP {B9C9BF}" NETGAME_CLIENT_VERSION_STRING " {FFFFFF}Started");
}

CNetGame::~CNetGame()
{
    CCarMod::ms_EventHandler = nullptr;
    NetAudioStreamStop();
    m_pRakClient->Disconnect(0, 0);
    UnRegisterRPCs(m_pRakClient);
    UnRegisterScriptRPCs(m_pRakClient);
    RakNetworkFactory::DestroyRakClientInterface(m_pRakClient);
    m_pRakClient = nullptr;

    ResetMapIcons();
    delete m_pPlayerPool;
    delete m_pVehiclePool;
    delete m_pActorPool;
    delete m_pTextDrawPool;
    delete m_pGangZonePool;
    delete m_pLabelPool;
    delete m_pPickupPool;
    delete m_pObjectPool;
    delete m_pMenuPool;
}

void CNetGame::InitPools()
{
    m_pObjectPool = new CNetObjectPool();
    m_pMenuPool = new CMenuPool();
    m_pLabelPool = new CLabelPool();
    m_pTextDrawPool = new CTextDrawPool();
    m_pGangZonePool = new CGangZonePool();
    m_pPlayerPool = new CPlayerPool();
    m_pVehiclePool = new CNetVehiclePool();
    m_pPickupPool = new CPickupPool();
    m_pActorPool = new CActorPool();
}

void CNetGame::SetHostName(const char *szName)
{
    strncpy_s(m_szHostName, szName, _TRUNCATE);
}

DWORD CNetGame::GetTime()
{
    return (DWORD)RakNet::GetTime();
}

void CNetGame::Process()
{
    UpdateNetwork();
    if (!m_pRakClient)
        return;

    NetProcessMapClick();

    if (m_Settings.bHoldTime)
        ApplyHeldWorldTime();

    if (m_iGameState == GAMESTATE_CONNECTED)
        ProcessGameStuff();
    else
        SpawnScreen();

    if (m_iGameState == GAMESTATE_WAIT_CONNECT)
        Connect();
}

void CNetGame::ProcessGameStuff()
{
    ClientProcessHeadMove();

    // with enter/exits disabled the shop loaded by the last one is dropped once the ped is out
    if (m_Settings.bDisableEnterExits)
    {
        CPlayerPed *pLocalPed = NetGetLocalPed();
        if (pLocalPed && !pLocalPed->m_pLastEntryExit && strlen(CShopping::GetShopLoaded()))
            CShopping::LoadShop("");
    }

    if (m_pPlayerPool)
        m_pPlayerPool->Process();

    if (m_pVehiclePool && dwVehiclePoolCounter > 2)
    {
        m_pVehiclePool->Process();
        dwVehiclePoolCounter = 0;
    }
    else
        dwVehiclePoolCounter++;

    if (m_pPickupPool && dwPickupPoolCounter > 5)
    {
        m_pPickupPool->Process();
        dwPickupPoolCounter = 0;
    }
    else
        dwPickupPoolCounter++;

    if (m_pMenuPool)
        m_pMenuPool->Process();
    if (m_pObjectPool)
        m_pObjectPool->Process();

    NetCheckpointsProcess();
    NetProcessCamera();
    NetProcessPedPoses();
    NetProcessAttachedObjects();
    NetAudioStreamProcess();
    // scores and pings are only asked for while the scoreboard draws (GuiScoreBoardUpdate)
}

// as COMMAND_SET_TIME_OF_DAY
void CNetGame::ApplyHeldWorldTime()
{
    CClock::SetGameClock(m_Settings.byteWorldTime_Hour, m_Settings.byteWorldTime_Minute, 0);
}

void CNetGame::UpdateNetwork()
{
    if (!m_pRakClient)
        return;
    Packet *p;
    while ((p = m_pRakClient->Receive()) != nullptr)
    {
        BYTE id = p->data[0];
        if (id == ID_NET_TIMESTAMP && p->length > 5)
            id = p->data[5];
        switch (id)
        {
        case ID_NET_AUTH_KEY:
            Packet_AuthKey(p);
            break;
        case ID_CONNECTION_ATTEMPT_FAILED:
            if (pChatWindow)
                pChatWindow->AddDebugMessage("The server didn't respond. Retrying..");
            m_iGameState = GAMESTATE_WAIT_CONNECT;
            break;
        case ID_NO_FREE_INCOMING_CONNECTIONS:
            if (pChatWindow)
                pChatWindow->AddDebugMessage("The server is full. Retrying...");
            m_iGameState = GAMESTATE_WAIT_CONNECT;
            break;
        case ID_DISCONNECTION_NOTIFICATION:
            Packet_DisconnectionNotification(p);
            break;
        case ID_CONNECTION_LOST:
            Packet_ConnectionLost(p);
            break;
        case ID_CONNECTION_REQUEST_ACCEPTED:
            Packet_ConnectionSucceeded(p);
            break;
        case ID_INITIALIZE_ENCRYPTION:
            if (pChatWindow)
                pChatWindow->AddDebugMessage("Failed to initialize encryption.");
            break;
        case ID_CONNECTION_BANNED:
            if (pChatWindow)
                pChatWindow->AddDebugMessage("You are banned from this server.");
            break;
        case ID_INVALID_PASSWORD:
            if (pChatWindow)
                pChatWindow->AddDebugMessage("Wrong server password.");
            m_pRakClient->Disconnect(0, 0);
            break;
        case ID_NET_VEHICLE_SYNC:
            Packet_VehicleSync(p);
            break;
        case ID_NET_AIM_SYNC:
            Packet_AimSync(p);
            break;
        case ID_NET_BULLET_SYNC:
            Packet_BulletSync(p);
            break;
        case ID_NET_PLAYER_SYNC:
            Packet_PlayerSync(p);
            break;
        case ID_NET_MARKERS_SYNC:
            Packet_MarkersSync(p);
            break;
        case ID_NET_UNOCCUPIED_SYNC:
            Packet_UnoccupiedSync(p);
            break;
        case ID_NET_TRAILER_SYNC:
            Packet_TrailerSync(p);
            break;
        case ID_NET_PASSENGER_SYNC:
            Packet_PassengerSync(p);
            break;
        }
        m_pRakClient->DeallocatePacket(p);
        if (!m_pRakClient)
            break;
    }
}

void CNetGame::Packet_AuthKey(Packet *p)
{
    if (m_iGameState < GAMESTATE_WAIT_CONNECT || m_iGameState > GAMESTATE_AWAIT_JOIN)
        return;
    RakNet::BitStream bsIn(p->data, p->length, false);
    BYTE byteId = 0, byteLen = 0;
    char szChallenge[260], szResponse[64];
    bsIn.Read(byteId);
    bsIn.Read(byteLen);
    bsIn.Read(szChallenge, byteLen);
    szChallenge[byteLen] = 0;

    // sa-mp points the camera at the spawn screen view while it builds the key
    TheCamera.SetCamPositionForFixedMode(CVector(1093.0f, -2036.0f, 90.0f), CVector(0.0f, 0.0f, 0.0f));
    TheCamera.TakeControlNoEntity(CVector(384.0f, -1557.0f, 20.0f), 2, 1);
    GenerateAuthKey(szResponse, szChallenge);

    BYTE byteRespLen = (BYTE)strlen(szResponse);
    RakNet::BitStream bsOut;
    bsOut.Write((BYTE)ID_NET_AUTH_KEY);
    bsOut.Write(byteRespLen);
    bsOut.Write(szResponse, byteRespLen);
    m_pRakClient->Send(&bsOut, SYSTEM_PRIORITY, RELIABLE, 0);
}

void CNetGame::Packet_ConnectionSucceeded(Packet *p)
{
    RakNet::BitStream bsIn(p->data, p->length, true);
    BYTE byteId = 0;
    DWORD dwAddr = 0, dwChallenge = 0;
    WORD wPort = 0, wPlayerID = 0;
    bsIn.Read(byteId);
    bsIn.Read(dwAddr);
    bsIn.Read(wPort);
    bsIn.Read(wPlayerID);
    bsIn.Read(dwChallenge);
    dwChallenge ^= NETGAME_VERSION;

    if (pChatWindow)
        pChatWindow->AddDebugMessage("Connected. Joining the game...");
    m_iGameState = GAMESTATE_AWAIT_JOIN;
    m_pPlayerPool->SetLocalPlayerID(wPlayerID);

    const char *szName = m_pPlayerPool->GetLocalPlayerName();
    char szGpci[101] = {0};
    // sa-mp seeds with the user files path from its 5th char (0xc9236c)
    const char *szUserDir = InitUserDirectories();
    GenerateGpci(szGpci, strlen(szUserDir) > 4 ? szUserDir + 4 : szUserDir, 1001);

    RakNet::BitStream bsOut;
    bsOut.Write((DWORD)NETGAME_VERSION);
    bsOut.Write((BYTE)1);
    BYTE byteNameLen = (BYTE)strlen(szName);
    bsOut.Write(byteNameLen);
    bsOut.Write(szName, byteNameLen);
    bsOut.Write(dwChallenge);
    BYTE byteGpciLen = (BYTE)strlen(szGpci);
    bsOut.Write(byteGpciLen);
    bsOut.Write(szGpci, byteGpciLen);
    const BYTE byteVerLen = (BYTE)strlen(NETGAME_CLIENT_VERSION_STRING);
    bsOut.Write(byteVerLen);
    bsOut.Write(NETGAME_CLIENT_VERSION_STRING, byteVerLen);
    bsOut.Write(dwChallenge);
    m_pRakClient->RPC(&iRPC_ClientJoin, &bsOut, HIGH_PRIORITY, RELIABLE, 0, false);
}

void CNetGame::Packet_ConnectionLost(Packet *p)
{
    (void)p;
    m_pRakClient->Disconnect(0, 0);
    if (pChatWindow)
        pChatWindow->AddDebugMessage("Lost connection to the server. Reconnecting..");
    ShutdownForGameModeRestart();
    for (int i = 0; i < MAX_PLAYERS; i++)
        if (m_pPlayerPool->GetSlotState((WORD)i))
            m_pPlayerPool->Delete((WORD)i, 0);
    NetAudioStreamStop();
    m_iGameState = GAMESTATE_WAIT_CONNECT;
}

void CNetGame::Packet_DisconnectionNotification(Packet *p)
{
    (void)p;
    if (pChatWindow)
        pChatWindow->AddDebugMessage("Server closed the connection.");
    NetAudioStreamStop();
    m_pRakClient->Disconnect(2000, 0);
}

// compressed sync reads shared by onfoot and incar
static void ReadQuat(RakNet::BitStream *bs, NetQuaternion *q)
{
    NetReadNormQuat(bs, q);
}

static void ReadHealthArmour(RakNet::BitStream *bs, BYTE *pHealth, BYTE *pArmour)
{
    BYTE byteHA = 0;
    bs->Read(byteHA);
    BYTE a = byteHA & 15, h = byteHA >> 4;
    *pArmour = a == 15 ? 100 : a * 7;
    *pHealth = h == 15 ? 100 : h * 7;
}

void CNetGame::Packet_PlayerSync(Packet *p)
{
    if (m_iGameState != GAMESTATE_CONNECTED)
        return;
    RakNet::BitStream bs(p->data, p->length, false);
    ONFOOT_SYNC_DATA ofSync;
    memset(&ofSync, 0, sizeof(ofSync));
    BYTE byteId = 0;
    DWORD dwTime = 0;
    WORD wPlayerID = 0;
    bool bPresent = false;

    if (p->data[0] == ID_NET_TIMESTAMP)
    {
        bs.Read(byteId);
        bs.Read(dwTime);
    }
    bs.Read(byteId);
    bs.Read(wPlayerID);
    bs.Read(bPresent);
    if (bPresent)
        bs.Read(ofSync.lrAnalog);
    bs.Read(bPresent);
    if (bPresent)
        bs.Read(ofSync.udAnalog);
    bs.Read(ofSync.wKeys);
    bs.Read((char *)&ofSync.vecPos, sizeof(CVector));
    ReadQuat(&bs, &ofSync.quat);
    ReadHealthArmour(&bs, &ofSync.byteHealth, &ofSync.byteArmour);
    BYTE byteWeapon = 0;
    bs.Read(byteWeapon);
    ofSync.byteCurrentWeapon = (ofSync.byteCurrentWeapon & 0xc0) | (byteWeapon & 0x3f);
    bs.Read(ofSync.byteSpecialAction);
    NetReadVector(&bs, &ofSync.vecMoveSpeed);
    bs.Read(bPresent);
    if (bPresent)
    {
        bs.Read(ofSync.wSurfInfo);
        bs.Read((char *)&ofSync.vecSurfOffsets, sizeof(CVector));
    }
    else
        ofSync.wSurfInfo = INVALID_VEHICLE_ID;
    bs.Read(bPresent);
    if (bPresent)
        bs.Read(ofSync.iCurrentAnimationID);

    CRemotePlayer *pRemote = m_pPlayerPool->GetAt(wPlayerID);
    if (pRemote)
        pRemote->StoreSyncData(&ofSync, dwTime);
}

void CNetGame::Packet_VehicleSync(Packet *p)
{
    if (m_iGameState != GAMESTATE_CONNECTED)
        return;
    RakNet::BitStream bs(p->data, p->length, false);
    INCAR_SYNC_DATA icSync;
    memset(&icSync, 0, sizeof(icSync));
    BYTE byteId = 0;
    DWORD dwTime = 0;
    WORD wPlayerID = 0, wVehicleHealth = 0;
    bool bPresent = false;

    if (p->data[0] == ID_NET_TIMESTAMP)
    {
        bs.Read(byteId);
        bs.Read(dwTime);
    }
    bs.Read(byteId);
    bs.Read(wPlayerID);
    bs.Read(icSync.VehicleID);
    bs.Read(icSync.lrAnalog);
    bs.Read(icSync.udAnalog);
    bs.Read(icSync.wKeys);
    ReadQuat(&bs, &icSync.quat);
    bs.Read((char *)&icSync.vecPos, sizeof(CVector));
    NetReadVector(&bs, &icSync.vecMoveSpeed);
    bs.Read(wVehicleHealth);
    icSync.fCarHealth = (float)wVehicleHealth;
    ReadHealthArmour(&bs, &icSync.bytePlayerHealth, &icSync.bytePlayerArmour);
    BYTE byteWeapon = 0;
    bs.Read(byteWeapon);
    icSync.byteCurrentWeapon = (icSync.byteCurrentWeapon & 0xc0) | (byteWeapon & 0x3f);
    bs.Read(bPresent);
    if (bPresent)
        icSync.byteSirenOn = 1;
    bs.Read(bPresent);
    if (bPresent)
        icSync.byteLandingGearState = 1;
    bs.Read(bPresent);
    if (bPresent)
        bs.Read(icSync.fTrainSpeed);
    bs.Read(bPresent);
    if (bPresent)
        bs.Read(icSync.TrailerID);

    CRemotePlayer *pRemote = m_pPlayerPool->GetAt(wPlayerID);
    if (pRemote)
        pRemote->StoreInCarSyncData(&icSync, dwTime);
}

void CNetGame::Packet_PassengerSync(Packet *p)
{
    if (m_iGameState != GAMESTATE_CONNECTED)
        return;
    RakNet::BitStream bs(p->data, p->length, false);
    PASSENGER_SYNC_DATA psSync;
    BYTE byteId = 0;
    WORD wPlayerID = 0;
    bs.Read(byteId);
    bs.Read(wPlayerID);
    bs.Read((char *)&psSync, sizeof(psSync));
    CRemotePlayer *pRemote = m_pPlayerPool->GetAt(wPlayerID);
    if (pRemote)
        pRemote->StorePassengerSyncData(&psSync);
}

void CNetGame::Packet_AimSync(Packet *p)
{
    if (m_iGameState != GAMESTATE_CONNECTED)
        return;
    RakNet::BitStream bs(p->data, p->length, false);
    AIM_SYNC_DATA aimSync;
    BYTE byteId = 0;
    WORD wPlayerID = 0;
    bs.Read(byteId);
    bs.Read(wPlayerID);
    bs.Read((char *)&aimSync, sizeof(aimSync));
    CRemotePlayer *pRemote = m_pPlayerPool->GetAt(wPlayerID);
    if (pRemote)
        pRemote->StoreAimSyncData(&aimSync);
}

void CNetGame::Packet_BulletSync(Packet *p)
{
    if (m_iGameState != GAMESTATE_CONNECTED)
        return;
    RakNet::BitStream bs(p->data, p->length, false);
    BULLET_SYNC_DATA btSync;
    BYTE byteId = 0;
    WORD wPlayerID = 0;
    bs.Read(byteId);
    bs.Read(wPlayerID);
    bs.Read((char *)&btSync, sizeof(btSync));
    if (!m_pPlayerPool->GetSlotState(wPlayerID))
        return;
    CRemotePlayer *pRemote = m_pPlayerPool->GetAt(wPlayerID);
    if (pRemote)
        pRemote->StoreBulletSyncData(&btSync);
}

void CNetGame::Packet_UnoccupiedSync(Packet *p)
{
    if (m_iGameState != GAMESTATE_CONNECTED)
        return;
    RakNet::BitStream bs(p->data, p->length, false);
    UNOCCUPIED_SYNC_DATA unocSync;
    memset(&unocSync, 0, sizeof(unocSync));
    BYTE byteId = 0;
    WORD wPlayerID = 0;
    bs.Read(byteId);
    bs.Read(wPlayerID);
    bs.Read((char *)&unocSync, sizeof(unocSync));
    CRemotePlayer *pRemote = m_pPlayerPool->GetAt(wPlayerID);
    if (pRemote)
        pRemote->StoreUnoccupiedSyncData(&unocSync);
}

void CNetGame::Packet_TrailerSync(Packet *p)
{
    if (m_iGameState != GAMESTATE_CONNECTED)
        return;
    RakNet::BitStream bs(p->data, p->length, false);
    TRAILER_SYNC_DATA trSync;
    BYTE byteId = 0;
    WORD wPlayerID = 0;
    bs.Read(byteId);
    bs.Read(wPlayerID);
    bs.Read((char *)&trSync, sizeof(trSync));
    CRemotePlayer *pRemote = m_pPlayerPool->GetAt(wPlayerID);
    if (pRemote)
        pRemote->StoreTrailerSyncData(&trSync);
}

void CNetGame::Packet_MarkersSync(Packet *p)
{
    if (m_iGameState != GAMESTATE_CONNECTED)
        return;
    RakNet::BitStream bs(p->data, p->length, false);
    BYTE byteId = 0;
    DWORD dwCount = 0;
    bs.Read(byteId);
    bs.Read(dwCount);
    for (DWORD i = 0; i < dwCount; i++)
    {
        WORD wPlayerID = 0;
        bool bActive = false;
        short x = 0, y = 0, z = 0;
        bs.Read(wPlayerID);
        bs.Read(bActive);
        if (bActive)
        {
            bs.Read(x);
            bs.Read(y);
            bs.Read(z);
        }
        if (m_pPlayerPool->GetSlotState(wPlayerID))
        {
            CRemotePlayer *pRemote = m_pPlayerPool->GetAt(wPlayerID);
            if (!pRemote)
                continue;
            if (bActive)
                pRemote->ShowGlobalMarker(x, y, z);
            else
                pRemote->HideGlobalMarker();
        }
    }
}

void CNetGame::Connect()
{
    if (GetTickCount() - m_dwLastConnectAttempt > 3000)
    {
        if (pChatWindow)
            pChatWindow->AddDebugMessage("Connecting to %s:%d...", m_szHostOrIp, m_iPort);
        m_pRakClient->Connect(m_szHostOrIp, (unsigned short)m_iPort, 0, 0, 2);
        m_dwLastConnectAttempt = GetTickCount();
        m_iGameState = GAMESTATE_CONNECTING;
    }
}

void CNetGame::SpawnScreen()
{
    CPlayerPed *pPed = NetGetLocalPed();
    if (pPed)
    {
        if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
            NetTeleportPed(pPed, CVector(1093.4f, -2036.5f, 82.7106f));
        else
            NetTeleportPed(pPed, CVector(1133.0504f, -2038.4034f, 69.1f));
    }
    // as COMMAND_SET_FIXED_CAMERA_POSITION and COMMAND_POINT_CAMERA_AT_POINT
    TheCamera.SetCamPositionForFixedMode(CVector(1093.0f, -2036.0f, 90.0f), CVector(0.0f, 0.0f, 0.0f));
    TheCamera.TakeControlNoEntity(CVector(384.0f, -1557.0f, 20.0f), 2, 1);
    CWeather::ForceWeatherNow(1);
}

void CNetGame::ShutdownForGameModeRestart()
{
    for (int i = 0; i < MAX_PLAYERS; i++)
    {
        CRemotePlayer *pRemote = m_pPlayerPool->GetAt((WORD)i);
        if (pRemote)
        {
            pRemote->SetTeam(255);
            pRemote->SetState(PLAYER_STATE_NONE);
            pRemote->ResetAllSyncAttributes();
        }
    }
    CLocalPlayer *pLocal = m_pPlayerPool->GetLocalPlayer();
    pLocal->ResetData();
    pLocal->ToggleSpectating(false);
    m_iGameState = GAMESTATE_RESTARTING;
    m_pPlayerPool->DeactivateAll();
    m_pPlayerPool->Process();

    ResetVehiclePool();
    ResetActorPool();
    ResetTextDrawPool();
    ResetGangZonePool();
    ResetLabelPool();
    ResetMapIcons();
    ResetPickupPool();
    ResetObjectPool();
    ResetMenuPool();
    NetCheckpointsReset();

    SetDefaultSettings(&m_Settings);
    m_bZoneNames = false;
    CHud::bScriptDontDisplayAreaName = true;
    FindPlayerWanted()->SetWantedLevel(0);

    CPlayerPed *pPed = NetGetLocalPed();
    if (pPed)
    {
        pPed->SetAreaCode(0);
        CGame::currArea = 0;
        pPed->ClearWeapons();
        pPed->m_nHealth = 0.0f;
        pPed->m_nArmour = 0.0f;
    }
    CWorld::Players[0].Score = 0;
    CWorld::Players[0].DisplayScore = 0;
    NetResetPlayerColors();
    CEntryExitManager::DisableAllEntryExits(false);
    CHud::m_ClockState = 0;
    PHYSICAL_GRAVITY = m_Settings.fGravity;
    CWeather::ForceWeatherNow(m_Settings.byteWeather);
    ApplyHeldWorldTime();
    // sa-mp's ResetLocalSkills: every weapon skill back to hitman
    for (int i = WEAPONTYPE_PISTOL_SKILL; i <= WEAPONTYPE_SNIPERRIFLE_SKILL; i++)
        CStats::StatTypesFloat[i] = 999.0f;
    NetRestoreRemovedBuildings();
    NetCameraRestore();
    NetRemoveAllAttachedObjects();
    TheCamera.PersistLookAt(false);

    if (pChatWindow)
        pChatWindow->AddInfoMessage("The server is restarting..");
}

#define RESET_POOL(member, type) \
    delete member;               \
    member = new type()

void CNetGame::ResetPlayerPool() { RESET_POOL(m_pPlayerPool, CPlayerPool); }
void CNetGame::ResetVehiclePool() { RESET_POOL(m_pVehiclePool, CNetVehiclePool); }
void CNetGame::ResetObjectPool() { RESET_POOL(m_pObjectPool, CNetObjectPool); }
void CNetGame::ResetPickupPool() { RESET_POOL(m_pPickupPool, CPickupPool); }
void CNetGame::ResetMenuPool() { RESET_POOL(m_pMenuPool, CMenuPool); }
void CNetGame::ResetTextDrawPool() { RESET_POOL(m_pTextDrawPool, CTextDrawPool); }
void CNetGame::ResetGangZonePool() { RESET_POOL(m_pGangZonePool, CGangZonePool); }
void CNetGame::ResetLabelPool() { RESET_POOL(m_pLabelPool, CLabelPool); }
void CNetGame::ResetActorPool() { RESET_POOL(m_pActorPool, CActorPool); }

// as COMMAND_REMOVE_BLIP
void CNetGame::ResetMapIcons()
{
    for (int i = 0; i < MAX_MAP_ICONS; i++)
        DisableMapIcon((BYTE)i);
}

void CNetGame::DisableMapIcon(BYTE byteIndex)
{
    if (byteIndex >= MAX_MAP_ICONS || !m_iMapIcons[byteIndex])
        return;
    CRadar::ClearBlip(m_iMapIcons[byteIndex]);
    m_iMapIcons[byteIndex] = 0;
}

// style 0..3 map to opcodes 04ce, 02a8, 0570, 02a7 (the *_SPRITE_BLIP_FOR_* commands)
void CNetGame::SetMapIcon(BYTE byteIndex, float fX, float fY, float fZ, BYTE byteIcon, DWORD dwColor, int iStyle)
{
    if (byteIndex >= MAX_MAP_ICONS)
        return;
    DisableMapIcon(byteIndex);

    CVector vecPos(fX, fY, fZ);
    int iBlip;
    switch (iStyle)
    {
    case 1:
        iBlip = CRadar::SetCoordBlip(BLIPTYPE_COORDS, vecPos, 5, BLIPDISPLAY_BOTH, nullptr);
        break;
    case 2:
        iBlip = CRadar::SetShortRangeCoordBlip(BLIPTYPE_CONTACT, vecPos, 2, BLIPDISPLAY_BOTH, nullptr);
        break;
    case 3:
        iBlip = CRadar::SetCoordBlip(BLIPTYPE_CONTACT, vecPos, 2, BLIPDISPLAY_BOTH, nullptr);
        break;
    default:
        iBlip = CRadar::SetShortRangeCoordBlip(BLIPTYPE_COORDS, vecPos, 5, BLIPDISPLAY_BOTH, nullptr);
        break;
    }
    CRadar::SetBlipSprite(iBlip, byteIcon);
    if (byteIcon == 0)
    {
        // as COMMAND_CHANGE_BLIP_COLOUR and COMMAND_CHANGE_BLIP_SCALE (0165, 0168)
        CRadar::ChangeBlipColour(iBlip, dwColor);
        CRadar::ChangeBlipScale(iBlip, dwColor < 1004 ? 2 : 3);
    }
    m_iMapIcons[byteIndex] = iBlip;
}

void CNetGame::UpdatePlayerScoresAndPings()
{
    if (GetTickCount() - m_dwLastScoreUpdate > 3000)
    {
        m_dwLastScoreUpdate = GetTickCount();
        RakNet::BitStream bs;
        m_pRakClient->RPC(&iRPC_UpdateScoresPingsIPs, &bs, HIGH_PRIORITY, RELIABLE, 0, false);
    }
}

void CNetGame::ToggleNameTagStatus()
{
    m_bShowNameTagStatus = !m_bShowNameTagStatus;
    if (pChatWindow)
        pChatWindow->AddInfoMessage(m_bShowNameTagStatus ? "NameTag Player Status: ON" : "NameTag Player Status: OFF");
    if (g_pConfig)
        g_pConfig->Write("nonametagstatus", m_bShowNameTagStatus ? 0 : 1);
}

// bitstream helpers

void NetReadNormQuat(RakNet::BitStream *bs, NetQuaternion *q)
{
    bool bW, bX, bY, bZ;
    unsigned short cx = 0, cy = 0, cz = 0;
    bs->Read(bW);
    bs->Read(bX);
    bs->Read(bY);
    bs->Read(bZ);
    bs->Read(cx);
    bs->Read(cy);
    bs->Read(cz);
    q->x = (float)(cx * (1.0 / 65535.0));
    q->y = (float)(cy * (1.0 / 65535.0));
    q->z = (float)(cz * (1.0 / 65535.0));
    if (bX)
        q->x = -q->x;
    if (bY)
        q->y = -q->y;
    if (bZ)
        q->z = -q->z;
    double r = 1.0 - (double)q->x * q->x - (double)q->y * q->y - (double)q->z * q->z;
    if (r < 0.0)
        r = 0.0;
    q->w = (float)sqrt(r);
    if (bW)
        q->w = -q->w;
}

void NetWriteNormQuat(RakNet::BitStream *bs, const NetQuaternion *q)
{
    bs->Write(q->w < 0.0f);
    bs->Write(q->x < 0.0f);
    bs->Write(q->y < 0.0f);
    bs->Write(q->z < 0.0f);
    bs->Write((unsigned short)(fabsf(q->x) * 65535.0f));
    bs->Write((unsigned short)(fabsf(q->y) * 65535.0f));
    bs->Write((unsigned short)(fabsf(q->z) * 65535.0f));
}

void NetReadVector(RakNet::BitStream *bs, CVector *v)
{
    float fMagnitude = 0.0f;
    bs->Read(fMagnitude);
    // negated compare so a nan magnitude also reads as zero
    if (!(fMagnitude > 0.00001f))
    {
        v->x = v->y = v->z = 0.0f;
        return;
    }
    unsigned short cx = 0, cy = 0, cz = 0;
    bs->Read(cx);
    bs->Read(cy);
    bs->Read(cz);
    v->x = ((float)cx * (1.0f / 32767.5f) - 1.0f) * fMagnitude;
    v->y = ((float)cy * (1.0f / 32767.5f) - 1.0f) * fMagnitude;
    v->z = ((float)cz * (1.0f / 32767.5f) - 1.0f) * fMagnitude;
}

void NetWriteVector(RakNet::BitStream *bs, const CVector *v)
{
    float fMagnitude = sqrtf(v->x * v->x + v->y * v->y + v->z * v->z);
    bs->Write(fMagnitude);
    if (fMagnitude <= 0.00001f)
        return;
    bs->Write((unsigned short)((v->x / fMagnitude + 1.0f) * 32767.5f));
    bs->Write((unsigned short)((v->y / fMagnitude + 1.0f) * 32767.5f));
    bs->Write((unsigned short)((v->z / fMagnitude + 1.0f) * 32767.5f));
}

// gui input box entry points

void NetSendChat(const char *szText)
{
    if (pNetGame && pNetGame->GetPlayerPool() && pNetGame->GetPlayerPool()->GetLocalPlayer())
        pNetGame->GetPlayerPool()->GetLocalPlayer()->Say(szText);
}

void NetSendCommand(const char *szCommand)
{
    if (pNetGame && pNetGame->GetPlayerPool() && pNetGame->GetPlayerPool()->GetLocalPlayer())
        pNetGame->GetPlayerPool()->GetLocalPlayer()->SendCommand(szCommand);
}

void NetSendRcon(const char *szCommand)
{
    if (!pNetGame || !pNetGame->GetRakClient())
        return;
    RakNet::BitStream bs;
    bs.Write((BYTE)ID_NET_RCON_COMMAND);
    DWORD dwLen = (DWORD)strlen(szCommand);
    bs.Write(dwLen);
    bs.Write(szCommand, dwLen);
    pNetGame->GetRakClient()->Send(&bs, HIGH_PRIORITY, RELIABLE, 0);
}

// startup like sa-mp's launcher: -c -h host -p port -n name [-z password]; without them there's no network

static bool bNetStartupDone = false;
static void NetGuiSetup();

struct NetLaunchArgs
{
    bool bConnect = false;
    char szHost[256] = "";
    char szName[MAX_PLAYER_NAME + 1] = "Player";
    char szPass[256] = "";
    int iPort = 7777;
};

static void ReadCommandLine(NetLaunchArgs &args)
{
    int argc = 0;
    LPWSTR *argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv)
        return;
    for (int i = 1; i < argc; i++)
    {
        if (argv[i][0] != L'-' || !argv[i][1] || argv[i][2])
            continue;
        // -c takes no value
        if (argv[i][1] == L'c')
        {
            args.bConnect = true;
            continue;
        }
        if (i + 1 >= argc)
            break;
        char szValue[256];
        WideCharToMultiByte(CP_ACP, 0, argv[i + 1], -1, szValue, sizeof(szValue), nullptr, nullptr);
        switch (argv[i][1])
        {
        case L'h':
            strcpy_s(args.szHost, szValue);
            break;
        case L'p':
            args.iPort = atoi(szValue);
            break;
        case L'n':
            strncpy_s(args.szName, szValue, _TRUNCATE);
            break;
        case L'z':
            strcpy_s(args.szPass, szValue);
            break;
        default:
            continue;
        }
        i++;
    }
    LocalFree(argv);
}

bool NetIsNetworkLaunch()
{
    static int s_iNetwork = -1;
    if (s_iNetwork < 0)
    {
        NetLaunchArgs args;
        ReadCommandLine(args);
        s_iNetwork = args.bConnect && args.szHost[0] && args.szName[0];
    }
    return s_iNetwork != 0;
}

bool NetHook_UsePlayerPedAnims()
{
    return !pNetGame || pNetGame->GetSettings()->bUseCJWalk;
}

bool NetCheckClientFiles()
{
    static const char *s_aszFiles[] = {
        "sampgui.png", "mouse.png", "gtaweap3.ttf", "sampaux3.ttf", "samp.saa",
        "SAMP/SAMP.img", "SAMP/SAMPCOL.img", "SAMP/SAMP.ide", "SAMP/SAMP.ipl",
        "SAMP/CUSTOM.ide", "SAMP/custom.img", "SAMP/blanktex.txd", "SAMP/samaps.txd",
    };
    char szMissing[512] = "";
    for (const char *szFile : s_aszFiles)
    {
        if (GetFileAttributesA(szFile) != INVALID_FILE_ATTRIBUTES)
            continue;
        strcat_s(szMissing, szFile);
        strcat_s(szMissing, "\n");
    }
    if (!szMissing[0])
        return true;
    char szText[640];
    sprintf_s(szText, "These files are missing from the game folder:\n\n%s", szMissing);
    MessageBoxA(nullptr, szText, "SA-MP", MB_OK | MB_ICONERROR);
    return false;
}

static bool s_bStatsLocked = false;

bool NetHook_StatsLocked()
{
    return s_bStatsLocked;
}

// sa-mp's CGame::SetMaxStats: the vehicle (4399d0) and weapon (439940) skill cheats, then 55a070 returns at once
static void NetSetMaxStats()
{
    static const uint16 aVehicleStats[] = {160, 223, 229, 230};
    for (uint16 stat : aVehicleStats)
        CStats::SetStatValue(stat, 1000.0f);
    for (uint16 stat = WEAPONTYPE_PISTOL_SKILL; stat <= WEAPONTYPE_SNIPERRIFLE_SKILL; stat++)
        CStats::SetStatValue(stat, 1000.0f);
    s_bStatsLocked = true;
}

void NetGameStartup()
{
    bNetStartupDone = true;
    NetLaunchArgs args;
    ReadCommandLine(args);
    if (!NetIsNetworkLaunch())
        return;
    // the gui must exist before the first rpc lands in the chat window
    NetGuiSetup();
    NetSetMaxStats();
    pNetGame = new CNetGame(args.szHost, args.iPort, args.szName, args.szPass);
}

void NetGameProcess()
{
    if (!bNetStartupDone)
        NetGameStartup();
    if (pNetGame)
        pNetGame->Process();
}

void NetGameShutdown()
{
    delete pNetGame;
    pNetGame = nullptr;
    bNetStartupDone = false;
    NetObjectMaterialsShutdown();
    GuiShutdown();
}

void NetGetStatisticsString(char *buffer, int size)
{
    if (size <= 0)
        return;
    buffer[0] = 0;
    RakClientInterface *pRak = pNetGame ? pNetGame->GetRakClient() : nullptr;
    RakNetStatisticsStruct *pStats = pRak ? pRak->GetStatistics() : nullptr;
    if (!pStats)
        return;
    // StatisticsToString has no size parameter, verbosity 1 stays well under 2k
    char szBuf[8192];
    StatisticsToString(pStats, szBuf, 1);
    strncpy_s(buffer, size, szBuf, _TRUNCATE);
}

// gui callbacks, each sends its rpc

static void GuiDialogResponse(WORD wDialogID, BYTE byteButton, WORD wListItem, const char *szInput)
{
    if (!pNetGame || !pNetGame->GetRakClient())
        return;
    BYTE byteLen = (BYTE)min(strlen(szInput ? szInput : ""), 255u);
    RakNet::BitStream bs;
    bs.Write(wDialogID);
    bs.Write(byteButton);
    bs.Write(wListItem);
    bs.Write(byteLen);
    bs.Write(szInput ? szInput : "", byteLen);
    pNetGame->GetRakClient()->RPC(&RPC_DialogResponse, &bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0, false);
}

static void GuiClickPlayer(WORD wPlayerID, BYTE byteSource)
{
    if (!pNetGame || !pNetGame->GetRakClient())
        return;
    RakNet::BitStream bs;
    bs.Write(wPlayerID);
    bs.Write(byteSource);
    pNetGame->GetRakClient()->RPC(&RPC_ClickPlayer, &bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0, false);
}

static void GuiScoreBoardUpdate()
{
    if (pNetGame && pNetGame->GetGameState() == GAMESTATE_CONNECTED)
        pNetGame->UpdatePlayerScoresAndPings();
}

static void GuiClickTextDraw(WORD wTextDrawID)
{
    if (!pNetGame || !pNetGame->GetRakClient())
        return;
    RakNet::BitStream bs;
    bs.Write(wTextDrawID);
    pNetGame->GetRakClient()->RPC(&RPC_ClickTextDraw, &bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0, false);
}

// sa-mp's Present hook: right click in the pause menu while a waypoint exists sends the waypoint, ground z + 2
static void NetProcessMapClick()
{
    if (!FrontEndMenuManager.m_field5c || !pNetGame || !FrontEndMenuManager.m_field2c ||
        !(GetAsyncKeyState(VK_RBUTTON) & 1))
        return;
    // sa-mp tests 0xba8298, DrawStandardMenus's static background kind that is 0 only on the map screen
    // (and pc's screen 0x26, which this menu has not got)
    if (!FrontEndMenuManager.IsOnMapScreen())
        return;
    // the last bright, tracking, blip only coord blip (raw 0x1203 at +0x25), traces 1 to 174 as sa-mp scans them
    int iFound = -1;
    for (int i = 1; i < NUM_RADAR_TRACES; i++)
    {
        const sRadarTrace &t = CRadar::ms_RadarTrace[i];
        if (t.bBright && t.bTrackingBlip && !t.bShortRange && !t.bFriendly && !t.bBlipRemain && !t.bBlipFade &&
            !t.nCoordBlipAppearance && t.nBlipDisplayFlag == BLIPDISPLAY_BLIPONLY && t.BlipType == BLIPTYPE_COORDS)
            iFound = i;
    }
    // sa-mp sends uninitialised coordinates when nothing matches, we send nothing
    if (iFound < 0)
        return;
    float fX = CRadar::ms_RadarTrace[iFound].position.x;
    float fY = CRadar::ms_RadarTrace[iFound].position.y;
    float fZ = CWorld::FindGroundZForCoord(fX, fY) + 2.0f;
    RakNet::BitStream bs;
    bs.Write(fX);
    bs.Write(fY);
    bs.Write(fZ);
    pNetGame->GetRakClient()->RPC(&RPC_MapMarker, &bs, HIGH_PRIORITY, RELIABLE, 0, false);
}

static void NetGuiSetup()
{
    GuiInitialise();
    pDialog->SetResponseHandler(GuiDialogResponse);
    pScoreBoard->m_pClickProc = GuiClickPlayer;
    pScoreBoard->m_pUpdateProc = GuiScoreBoardUpdate;
    pTextDrawSelection->SetClickHandler(GuiClickTextDraw);
}
