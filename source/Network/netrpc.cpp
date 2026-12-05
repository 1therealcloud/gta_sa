#include "netrpc.h"

#include "netgame.h"
#include "netutil.h"
#include "netcheckpoints.h"
#include "guiinterface.h"
#include "playerpool.h"
#include "localplayer.h"
#include "remoteplayer.h"
#include "vehiclepool.h"
#include "../Scripts/ScriptState.h"
#include "pickuppool.h"
#include "labelpool.h"
#include "actorpool.h"
#include "netpedstate.h"

#include "../Core/Clock.h"
#include "../Core/Stats.h"
#include "../Control/entryexits.h"
#include "../FrontEnd/Hud.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/BaseModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/PlayerPed.h"
#include "../Renderer/Streaming.h"
#include "../Renderer/weather.h"
#include "../Vehicles/Vehicle.h"

#include <BitStream.h>
#include <GetTime.h>
#include <RakClientInterface.h>
#include <StringCompressor.h>

#include <string.h>

// SrvNetStats history, read by the gui's net stats page
BYTE g_SrvNetStats[0x128];

static void SetWorldWeather(BYTE byteWeather)
{
    CWeather::ForceWeatherNow(byteWeather);
}

static void ScrInitGame(RPCParameters *p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    CPlayerPool *pPlayerPool = pNetGame->GetPlayerPool();
    NETGAME_SETTINGS *s = pNetGame->GetSettings();
    WORD wPlayerID;
    bool bStunt, bLanMode;
    int iLagCompMode = 0;
    BYTE byteLength;
    BYTE byteModels[212];
    char szHostName[257];

    bs.Read(s->bZoneNames);
    bs.Read(s->bUseCJWalk);
    bs.Read(s->bAllowWeapons);
    bs.Read(s->bLimitGlobalChatRadius);
    bs.Read(s->fGlobalChatRadius);
    bs.Read(bStunt);
    bs.Read(s->fNameTagDrawDistance);
    bs.Read(s->bDisableEnterExits);
    bs.Read(s->bNameTagLOS);
    s->bNameTagLOS = true;
    bs.Read(s->bManualVehicleEngineAndLight);
    bs.Read(s->iSpawnsAvailable);
    bs.Read(wPlayerID);
    bs.Read(s->bShowNameTags);
    bs.Read(s->iShowPlayerMarkers);
    bs.Read(s->byteWorldTime_Hour);
    bs.Read(s->byteWeather);
    bs.Read(s->fGravity);
    bs.Read(bLanMode);
    bs.Read(s->iDeathDropMoney);
    bs.Read(s->bInstagib);
    bs.Read(iNetModeNormalOnfootSendRate);
    bs.Read(iNetModeNormalIncarSendRate);
    bs.Read(iNetModeFiringSendRate);
    bs.Read(iNetModeSendMultiplier);
    bs.Read(iLagCompMode);
    s->iLagCompensation = iLagCompMode;
    // sa-mp's DisableAutoAiming has nothing to patch: this build has no lock-on target search
    // lag comp modes 1/2: bullet offsets in localplayer OnBulletFired, remote shots aimed in StoreBulletSyncData

    bs.Read(byteLength);
    memset(szHostName, 0, sizeof(szHostName));
    if (byteLength)
        bs.Read(szHostName, byteLength);
    szHostName[byteLength] = 0;
    pNetGame->SetHostName(szHostName);

    bs.Read((char *)byteModels, 212);
    NetSetRequiredVehicleModels(byteModels);
    // checked by NetHook_BlockVehicleDamage
    bs.Read(s->bVehicleFriendlyFire);

    s->bStuntBonus = bStunt;
    pNetGame->m_bZoneNames = s->bZoneNames;
    pNetGame->m_bInstagib = s->bInstagib;
    pNetGame->m_bNameTagLOS = s->bNameTagLOS;
    pNetGame->m_bShowPlayerTags = s->bShowNameTags;
    pNetGame->m_iSpawnsAvailable = s->iSpawnsAvailable;

    pPlayerPool->SetLocalPlayerID(wPlayerID);
    CScriptState::bStuntBonusEnabled = bStunt ? 1 : 0;
    PHYSICAL_GRAVITY = s->fGravity;
    if (bLanMode)
        pNetGame->SetLanMode(true);
    if (s->bDisableEnterExits)
        CEntryExitManager::DisableAllEntryExits(true);
    SetWorldWeather(s->byteWeather);

    pChatWindow->AddDebugMessage("Connected to {B9C9BF}%.64s", pNetGame->GetHostName());
    pNetGame->SetGameState(GAMESTATE_CONNECTED);
    pPlayerPool->GetLocalPlayer()->HandleClassSelection();
}

static void ScrGamemodeRestart(RPCParameters *p)
{
    pNetGame->ShutdownForGameModeRestart();
}

static void ScrWorldPlayerAdd(RPCParameters *p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    CPlayerPool *pPlayerPool = pNetGame->GetPlayerPool();
    WORD wPlayerID;
    BYTE byteTeam = 0, byteFightingStyle = 4;
    int iSkin = 0;
    CVector vecPos;
    float fRotation = 0.0f;
    DWORD dwColor = 0;
    WORD wSkills[11];

    bs.Read(wPlayerID);
    bs.Read(byteTeam);
    bs.Read(iSkin);
    bs.Read(vecPos.x);
    bs.Read(vecPos.y);
    bs.Read(vecPos.z);
    bs.Read(fRotation);
    bs.Read(dwColor);
    bs.Read(byteFightingStyle);
    bs.Read((char *)wSkills, 22);

    if (!pPlayerPool || !pPlayerPool->GetSlotState(wPlayerID))
        return;
    CRemotePlayer *pRemote = pPlayerPool->GetAt(wPlayerID);
    if (!pRemote)
        return;
    if (!pRemote->Spawn(byteTeam, iSkin, &vecPos, fRotation, dwColor, byteFightingStyle))
    {
        pChatWindow->AddDebugMessage("Warning: Couldn't spawn player(%u)", (unsigned)wPlayerID);
        return;
    }
    CPlayerPed *pPed = pRemote->GetPlayerPed();
    if (pPed)
        for (int i = 0; i < NET_NUM_WEAPON_SKILLS; i++)
            NetPedSetWeaponSkill(pPed, i, wSkills[i]);
    if (byteTeam != 0xFF)
        pRemote->SetTeam(byteTeam);
    // npcs are fire and explosion proof (COMMAND_SET_CHAR_PROOFS 0 1 1 0 0)
    if (pPed && pRemote->IsNPC())
    {
        pPed->m_nPhysicalFlags.bNotDamagedByFlames = true;
        pPed->m_nPhysicalFlags.bIgnoresExplosions = true;
    }
}

static void ScrWorldVehicleAdd(RPCParameters *p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    CNetVehiclePool *pVehiclePool = pNetGame->GetVehiclePool();
    if (!pVehiclePool)
        return;
    NEW_VEHICLE nv;
    memset(&nv, 0, sizeof(nv));
    bs.Read((char *)&nv, 40);
    bs.Read((char *)&nv.byteModSlots, 23);

    if (nv.iVehicleType < 400 || nv.iVehicleType > 611)
        return;
    pVehiclePool->New(&nv);
    CVehicle *pVehicle = pVehiclePool->GetAt(nv.VehicleId);
    if (!pVehicle)
        return;

    // freight/streak trains: three carriages on the following ids
    if (nv.iVehicleType == 537 || nv.iVehicleType == 538)
    {
        NEW_VEHICLE car = nv;
        car.iVehicleType = nv.iVehicleType == 537 ? 569 : 570;
        for (int i = 0; i < 3; i++)
        {
            car.VehicleId++;
            pVehiclePool->New(&car);
        }
    }
}

static void ScrWorldVehicleRemove(RPCParameters *p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    CNetVehiclePool *pVehiclePool = pNetGame->GetVehiclePool();
    if (!pVehiclePool)
        return;
    WORD wVehicleID;
    bs.Read(wVehicleID);
    CVehicle *pVehicle = pVehiclePool->GetAt(wVehicleID);
    CPlayerPool *pPlayerPool = pNetGame->GetPlayerPool();
    if (!pVehicle || !pPlayerPool)
        return;

    CPlayerPed *pLocalPed = NetGetLocalPed();
    if (pLocalPed && pLocalPed->m_nPedFlags.bInVehicle && pLocalPed->m_pMyVehicle == pVehicle)
        NetRemovePedFromVehicle(pLocalPed);
    pPlayerPool->GetLocalPlayer()->ClearSurfing(pVehicle);

    for (WORD i = 0; i < MAX_PLAYERS; i++)
    {
        if (!pPlayerPool->GetSlotState(i))
            continue;
        CRemotePlayer *pRemote = pPlayerPool->GetAt(i);
        if (pRemote && pRemote->GetPlayerPed() && pRemote->GetState() != PLAYER_STATE_NONE &&
            pRemote->GetVehicle() == pVehicle)
            pRemote->ExitVehicle();
    }

    for (WORD i = 1; i < MAX_VEHICLES; i++)
    {
        if (i == wVehicleID || !pVehiclePool->GetSlotState(i))
            continue;
        CVehicle *pOther = pVehiclePool->GetAt(i);
        if (pOther && pOther->m_pVehicleBeingTowed == pVehicle)
            pVehicle->BreakTowLink();
    }

    int iModel = pVehicle->GetModelIndex();
    pVehiclePool->Delete(wVehicleID);
    if (iModel == 537 || iModel == 538)
    {
        pVehiclePool->Delete(wVehicleID + 1);
        pVehiclePool->Delete(wVehicleID + 2);
        pVehiclePool->Delete(wVehicleID + 3);
    }
}

// sa-mp's ProcessIncomingEvent
static void ScmEvent(RPCParameters *p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    WORD wPlayerID;
    DWORD dwEvent, dwVehicle, dwParam1, dwParam2;
    bs.Read(wPlayerID);
    bs.Read(dwEvent);
    bs.Read(dwVehicle);
    bs.Read(dwParam1);
    bs.Read(dwParam2);

    CNetVehiclePool *pVehiclePool = pNetGame->GetVehiclePool();
    if (!pVehiclePool)
        return;
    CVehicle *pVehicle = pVehiclePool->GetAt((WORD)dwVehicle);
    if (!pVehicle)
        return;
    switch (dwEvent)
    {
    case 1: // paintjob
        pVehicle->SetRemap((int)dwParam1);
        break;
    case 2: // component
        if (pVehicle->GetVehicleType() == VEHICLE_TYPE_CAR && NetLoadModel((int)dwParam1))
            pVehicle->AddVehicleUpgrade((int)dwParam1);
        break;
    case 3: // colours
        pVehicle->m_colour1 = (BYTE)dwParam1;
        pVehicle->m_colour2 = (BYTE)dwParam2;
        break;
    case 4: // interior link for a local passenger riding with a remote driver
    {
        CNetVehiclePool *pPool = pVehiclePool;
        CPlayerPool *pPlayerPool = pNetGame->GetPlayerPool();
        CRemotePlayer *pRemote = (wPlayerID <= MAX_PLAYERS && pPlayerPool) ? pPlayerPool->GetAt(wPlayerID) : nullptr;
        CPlayerPed *pLocalPed = NetGetLocalPed();
        CPlayerPed *pRemotePed = pRemote ? pRemote->GetPlayerPed() : nullptr;
        if (!pRemote || !pLocalPed || !pRemotePed || !pPool)
            break;
        if (!pRemotePed->m_nPedFlags.bInVehicle || !pLocalPed->m_nPedFlags.bInVehicle)
            break;
        CVehicle *pRemoteCar = pRemotePed->m_pMyVehicle;
        if (!pRemoteCar || pRemoteCar->pDriver != pRemotePed || pRemoteCar->pDriver == pLocalPed ||
            pLocalPed->m_pMyVehicle != pRemoteCar)
            break;
        if (dwParam1)
        {
            pRemoteCar->SetAreaCode((uint8)dwParam2);
            pLocalPed->SetAreaCode((uint8)dwParam2);
            CWorld::Players[0].MakePlayerSafe(true, 10.0f);
        }
        else
        {
            pRemoteCar->SetAreaCode(0);
            pLocalPed->SetAreaCode(0);
            CWorld::Players[0].MakePlayerSafe(false, 10.0f);
        }
        break;
    }
    }
}

static BYTE ClientCheckChecksum(const void *pData, WORD wLength)
{
    BYTE result = 0;
    const BYTE *pBytes = (const BYTE *)pData;
    for (unsigned i = 0; i < wLength; i++)
        result ^= pBytes[i] & 0xCC;
    return result;
}

static void SendClientCheckResponse(BYTE byteType, DWORD dwArg, BYTE byteResult)
{
    RakNet::BitStream bs;
    bs.Write(byteType);
    bs.Write(dwArg);
    bs.Write(byteResult);
    pNetGame->GetRakClient()->RPC(&RPC_ClientCheck, &bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0, false);
}

static BYTE ChecksumMemory(const void *pBase, WORD wOffset, WORD wLength)
{
    const BYTE *pData = (const BYTE *)pBase + wOffset;
    if (IsBadReadPtr(pData, wLength))
        return 0;
    return ClientCheckChecksum(pData, wLength);
}

static void ClientCheck(RPCParameters *p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    BYTE byteType = 0, byteResult = 0;
    DWORD dwArg = 0;
    WORD wOffset = 0, wLength = 0;
    bs.Read(byteType);
    bs.Read(dwArg);
    bs.Read(wOffset);
    bs.Read(wLength);
    if (wOffset > 256 || wLength > 256 || wLength < 2)
        return;

    switch (byteType)
    {
    case 0x46: // model info
        if (dwArg < NUM_MODEL_INFOS)
        {
            CBaseModelInfo *pInfo = CModelInfo::GetModelInfo((int)dwArg);
            if (pInfo)
                byteResult = ChecksumMemory(pInfo, wOffset, wLength);
        }
        SendClientCheckResponse(0x46, dwArg, byteResult);
        break;
    case 2: // physical flags of the ped or the driven vehicle
    {
        CPlayerPed *pPed = NetGetLocalPed();
        if (pPed)
        {
            if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle && pPed->m_pMyVehicle->pDriver == pPed)
            {
                dwArg = *(DWORD *)((BYTE *)pPed->m_pMyVehicle + 0x40);
                byteResult = 2;
            }
            else
            {
                dwArg = *(DWORD *)((BYTE *)pPed + 0x40);
                byteResult = 1;
            }
        }
        SendClientCheckResponse(2, dwArg, byteResult);
        break;
    }
    case 0x47: // collision model
        if (dwArg < NUM_MODEL_INFOS && CModelInfo::GetModelInfo((int)dwArg))
        {
            if (NetLoadModel((int)dwArg))
            {
                CBaseModelInfo *pInfo = CModelInfo::GetModelInfo((int)dwArg);
                CColModel *pCol = &pInfo->GetColModel();
                if (pCol)
                    byteResult = ChecksumMemory(pCol, wOffset, wLength);
                if (!pInfo->GetNumRefs())
                    CStreaming::RemoveModel((int)dwArg);
            }
        }
        SendClientCheckResponse(0x47, dwArg, byteResult);
        break;
    case 5: // gta_sa.exe memory: our image is not the original's, so this only hashes what is mapped there
        if (dwArg < 0x400000 || dwArg > 0x856E00)
            return;
        byteResult = ChecksumMemory((void *)dwArg, wOffset, wLength);
        SendClientCheckResponse(5, dwArg, byteResult);
        break;
    case 0x45: // samp.dll memory
        if (dwArg > 800000)
            return;
        #pragma todo("no samp.dll image; hashes our own module instead")
        byteResult = ChecksumMemory((BYTE *)GetModuleHandle(NULL) + dwArg, wOffset, wLength);
        SendClientCheckResponse(0x45, dwArg, byteResult);
        break;
    case 0x48:
        SendClientCheckResponse(0x48, RakNet::GetTime(), 0);
        break;
    }
}

static void RequestClass(RPCParameters *p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    CLocalPlayer *pLocal = pNetGame->GetPlayerPool()->GetLocalPlayer();
    BYTE byteOutcome = 0;
    PLAYER_SPAWN_INFO spawn;
    memset(&spawn, 0, sizeof(spawn));
    bs.Read(byteOutcome);
    bs.Read((char *)&spawn, sizeof(PLAYER_SPAWN_INFO));
    if (byteOutcome)
        pLocal->SetSpawnInfo(&spawn);
    pLocal->HandleClassSelectionOutcome(byteOutcome != 0);
}

static void RequestSpawn(RPCParameters *p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    BYTE byteOutcome = 0;
    bs.Read(byteOutcome);
    CLocalPlayer *pLocal = pNetGame->GetPlayerPool()->GetLocalPlayer();
    if (byteOutcome == 2 || (byteOutcome && pLocal->m_bWaitingForSpawnRequestReply))
        pLocal->Spawn();
    else
        pLocal->m_bWaitingForSpawnRequestReply = false;
}

static void ConnectionRejected(RPCParameters *p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    BYTE byteReason;
    bs.Read(byteReason);
    switch (byteReason)
    {
    case 1:
        pChatWindow->AddInfoMessage("CONNECTION REJECTED: Incorrect Version.");
        break;
    case 2:
        pChatWindow->AddInfoMessage("CONNECTION REJECTED: Unacceptable NickName");
        pChatWindow->AddInfoMessage("Please choose another nick between and 3-20 characters");
        pChatWindow->AddInfoMessage("Please use only a-z, A-Z, 0-9");
        pChatWindow->AddInfoMessage("Use /quit to exit or press ESC and select Quit Game");
        break;
    case 3:
        pChatWindow->AddInfoMessage("CONNECTION REJECTED: Bad mod version.");
        break;
    case 4:
        pChatWindow->AddInfoMessage("CONNECTION REJECTED: Unable to allocate a player slot.");
        break;
    }
    pNetGame->GetRakClient()->Disconnect(500, 0);
}

static void EnterVehicle(RPCParameters *p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    WORD wPlayerID, wVehicleID = 0;
    BYTE bytePassenger = 0;
    bs.Read(wPlayerID);
    bs.Read(wVehicleID);
    bs.Read(bytePassenger);
    CRemotePlayer *pRemote = pNetGame->GetPlayerPool()->GetAt(wPlayerID);
    if (pRemote && pRemote->GetDistanceFromLocalPlayer() < 200.0f)
        pRemote->EnterVehicle(wVehicleID, bytePassenger != 0);
}

static void ExitVehicle(RPCParameters *p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    WORD wPlayerID, wVehicleID = 0;
    bs.Read(wPlayerID);
    bs.Read(wVehicleID);
    CRemotePlayer *pRemote = pNetGame->GetPlayerPool()->GetAt(wPlayerID);
    if (pRemote && pRemote->GetDistanceFromLocalPlayer() < 200.0f)
        pRemote->ExitVehicle();
}

static void Chat(RPCParameters *p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    if (pNetGame->GetGameState() != GAMESTATE_CONNECTED)
        return;
    char szText[256];
    memset(szText, 0, sizeof(szText));
    WORD wPlayerID;
    BYTE byteLength;
    bs.Read(wPlayerID);
    bs.Read(byteLength);
    bs.Read(szText, byteLength);
    szText[byteLength] = 0;
    CPlayerPool *pPlayerPool = pNetGame->GetPlayerPool();
    if (wPlayerID == pPlayerPool->GetLocalPlayerID())
        pChatWindow->AddChatMessage(pPlayerPool->GetLocalPlayerName(),
                                    pPlayerPool->GetLocalPlayer()->GetPlayerColorAsARGB(), szText);
    else if (CRemotePlayer *pRemote = pPlayerPool->GetAt(wPlayerID))
        pRemote->Say(szText);
}

static void ScrWorldPlayerDeath(RPCParameters *p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    WORD wPlayerID;
    bs.Read(wPlayerID);
    CPlayerPool *pPlayerPool = pNetGame->GetPlayerPool();
    if (CRemotePlayer *pRemote = pPlayerPool ? pPlayerPool->GetAt(wPlayerID) : nullptr)
        pRemote->HandleDeath();
}

static void ScrWorldPlayerRemove(RPCParameters *p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    WORD wPlayerID = 0;
    bs.Read(wPlayerID);
    CPlayerPool *pPlayerPool = pNetGame->GetPlayerPool();
    if (CRemotePlayer *pRemote = pPlayerPool ? pPlayerPool->GetAt(wPlayerID) : nullptr)
        pRemote->Remove();
}

static void UpdateScoresPingsIPs(RPCParameters *p)
{
    unsigned bytes = p->numberOfBitsOfData / 8;
    RakNet::BitStream bs(p->input, bytes + 1, false);
    if (!bytes)
        return;
    CPlayerPool *pPlayerPool = pNetGame->GetPlayerPool();
    unsigned count = bytes / 10;
    for (unsigned i = 0; i < count; i++)
    {
        WORD wPlayerID;
        int iScore;
        DWORD dwPing;
        bs.Read(wPlayerID);
        bs.Read(iScore);
        bs.Read(dwPing);
        if (wPlayerID >= MAX_PLAYERS)
            continue;
        if (wPlayerID == pPlayerPool->GetLocalPlayerID())
        {
            pPlayerPool->SetLocalPlayerScore(iScore);
            pPlayerPool->SetLocalPlayerPing(dwPing);
        }
        else
        {
            pPlayerPool->SetPlayerScore(wPlayerID, iScore);
            pPlayerPool->SetPlayerPing(wPlayerID, dwPing);
        }
    }
    if (pScoreBoard)
        pScoreBoard->UpdateList();
}

static void EnterEditObject(RPCParameters *p)
{
    if (pTextDrawSelection && pTextDrawSelection->IsActive())
        pTextDrawSelection->Disable();
    if (pObjectEdit && pObjectEdit->IsActive())
        pObjectEdit->Disable(FALSE);
    if (pObjectSelection)
        pObjectSelection->Enable(TRUE);
}

static void ScrCancelEdit(RPCParameters *p)
{
    if (pObjectEdit && pObjectEdit->IsActive())
        pObjectEdit->Disable(FALSE);
    if (pObjectSelection && pObjectSelection->IsActive())
        pObjectSelection->Enable(FALSE);
}

static void ScrUpdateCameraTarget(RPCParameters *p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    bool bEnabled = false;
    bs.Read(bEnabled);
    pNetGame->m_bUpdateCameraTarget = bEnabled;
}

static void EditAttachedObject(RPCParameters *p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    int iIndex = 0;
    bs.Read(iIndex);
    if (pObjectSelection && pObjectSelection->IsActive())
        pObjectSelection->Enable(FALSE);
    if (pObjectEdit)
        pObjectEdit->EnterEditAttachedObject(iIndex);
}

static void EditObject(RPCParameters *p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    bool bPlayerObject = false;
    WORD wObjectID = 0xFFFF;
    bs.Read(bPlayerObject);
    bs.Read(wObjectID);
    if (pObjectSelection && pObjectSelection->IsActive())
        pObjectSelection->Enable(FALSE);
    if (pTextDrawSelection && pTextDrawSelection->IsActive())
        pTextDrawSelection->Disable();
    if (pObjectEdit)
        pObjectEdit->EnterEditObject(wObjectID, bPlayerObject ? TRUE : FALSE);
}

static void ScrCreateActor(RPCParameters *p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    CActorPool *pActorPool = pNetGame->GetActorPool();
    if (!pActorPool)
        return;
    NEW_ACTOR actor;
    memset(&actor, 0, sizeof(actor));
    bs.Read((char *)&actor, sizeof(NEW_ACTOR));
    if (NetIsValidPedModel(actor.iSkinID))
        pActorPool->New(&actor);
}

static void ScrDestroyActor(RPCParameters *p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    CActorPool *pActorPool = pNetGame->GetActorPool();
    if (!pActorPool)
        return;
    WORD wActorID;
    bs.Read(wActorID);
    pActorPool->Delete(wActorID);
}

static void DamageVehicle(RPCParameters *p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    WORD wVehicleID;
    DWORD dwPanels, dwDoors;
    BYTE byteLights, byteTires;
    bs.Read(wVehicleID);
    bs.Read(dwPanels);
    bs.Read(dwDoors);
    bs.Read(byteLights);
    bs.Read(byteTires);
    CNetVehiclePool *pVehiclePool = pNetGame->GetVehiclePool();
    if (pVehiclePool && pVehiclePool->GetAt(wVehicleID))
        pVehiclePool->UpdateDamage(wVehicleID, dwPanels, dwDoors, byteLights, byteTires);
}

static void ScrSetVehicleParamsEx(RPCParameters *p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    CNetVehiclePool *pVehiclePool = pNetGame->GetVehiclePool();
    if (!pVehiclePool)
        return;
    WORD wVehicleID;
    BYTE params[16];
    bs.Read(wVehicleID);
    bs.Read((char *)params, 16);
    if (!pVehiclePool->GetAt(wVehicleID))
        return;
    // engine, lights, alarm, doors, bonnet, boot, objective
    pVehiclePool->SetParamsEx(wVehicleID, params);
}

static void ScrSetPlayerSkillLevel(RPCParameters *p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    WORD wPlayerID, wValue;
    int iSkill;
    bs.Read(wPlayerID);
    bs.Read(iSkill);
    bs.Read(wValue);
    CPlayerPool *pPlayerPool = pNetGame->GetPlayerPool();
    if (!pPlayerPool || iSkill < 0 || iSkill > 10)
        return;
    CPed *pPed = nullptr;
    if (wPlayerID == pPlayerPool->GetLocalPlayerID())
        pPed = NetGetLocalPed();
    else if (CRemotePlayer *pRemote = pPlayerPool->GetAt(wPlayerID))
        pPed = pRemote->GetPlayerPed();
    if (pPed)
        NetPedSetWeaponSkill(pPed, iSkill, wValue);
}

static void ScrCreate3DTextLabel(RPCParameters *p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    CLabelPool *pLabelPool = pNetGame->GetLabelPool();
    if (!pLabelPool)
        return;
    char szText[2049];
    memset(szText, 0, sizeof(szText));
    WORD wLabelID, wPlayerID, wVehicleID;
    DWORD dwColor;
    CVector vecPos;
    float fDistance;
    BYTE byteLOS = 0;
    bs.Read(wLabelID);
    bs.Read(dwColor);
    bs.Read(vecPos.x);
    bs.Read(vecPos.y);
    bs.Read(vecPos.z);
    bs.Read(fDistance);
    bs.Read(byteLOS);
    bs.Read(wPlayerID);
    bs.Read(wVehicleID);
    StringCompressor::Instance()->DecodeString(szText, 2048, &bs, 0);
    if (wLabelID < MAX_LABELS)
        pLabelPool->New(wLabelID, szText, dwColor, vecPos, fDistance, byteLOS != 0, wPlayerID, wVehicleID);
}

static void ScrDestroy3DTextLabel(RPCParameters *p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    CLabelPool *pLabelPool = pNetGame->GetLabelPool();
    if (!pLabelPool)
        return;
    WORD wLabelID;
    bs.Read(wLabelID);
    if (wLabelID < MAX_LABELS && pLabelPool->GetSlotState(wLabelID))
        pLabelPool->Delete(wLabelID);
}

static void ScrChatBubble(RPCParameters *p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    CPlayerPool *pPlayerPool = pNetGame->GetPlayerPool();
    if (!pPlayerPool)
        return;
    char szText[257];
    memset(szText, 0, sizeof(szText));
    WORD wPlayerID;
    DWORD dwColor;
    float fDistance;
    int iDuration;
    BYTE byteLength;
    bs.Read(wPlayerID);
    bs.Read(dwColor);
    bs.Read(fDistance);
    bs.Read(iDuration);
    bs.Read(byteLength);
    if (byteLength >= 145)
        return;
    bs.Read(szText, byteLength);
    szText[byteLength] = 0;
    if (pPlayerPool->GetSlotState(wPlayerID))
        pChatBubble->Add(wPlayerID, szText, dwColor, fDistance, iDuration);
}

static void ScrShowDialog(RPCParameters *p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    static char szCaption[257], szButton1[257], szButton2[257], szInfo[4097];
    memset(szCaption, 0, sizeof(szCaption));
    memset(szButton1, 0, sizeof(szButton1));
    memset(szButton2, 0, sizeof(szButton2));
    memset(szInfo, 0, sizeof(szInfo));
    short sDialogID;
    BYTE byteStyle, byteLength;
    bs.Read(sDialogID);
    bs.Read(byteStyle);
    bs.Read(byteLength);
    bs.Read(szCaption, byteLength);
    bs.Read(byteLength);
    bs.Read(szButton1, byteLength);
    bs.Read(byteLength);
    bs.Read(szButton2, byteLength);
    StringCompressor::Instance()->DecodeString(szInfo, 4096, &bs, 0);
    if (sDialogID < 0)
        pDialog->Hide();
    else if (strlen(szCaption) && strlen(szInfo))
        pDialog->Show(sDialogID, byteStyle, szCaption, szInfo, szButton1, szButton2, TRUE);
}

static void ScrClientMessage(RPCParameters *p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    char szText[256];
    memset(szText, 0, sizeof(szText));
    DWORD dwColor, dwLength;
    bs.Read(dwColor);
    bs.Read(dwLength);
    if (dwLength >= 256)
        return;
    bs.Read(szText, dwLength);
    szText[dwLength] = 0;
    pChatWindow->AddClientMessage(dwColor, szText);
}

static void ScrServerJoin(RPCParameters *p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    CPlayerPool *pPlayerPool = pNetGame->GetPlayerPool();
    char szName[256];
    memset(szName, 0, sizeof(szName));
    WORD wPlayerID;
    DWORD dwColor;
    BYTE byteNPC = 0, byteLength = 0;
    bs.Read(wPlayerID);
    bs.Read(dwColor);
    bs.Read(byteNPC);
    bs.Read(byteLength);
    bs.Read(szName, byteLength);
    szName[byteLength] = 0;
    if (strlen(szName) >= 25)
        return;
    pPlayerPool->New(wPlayerID, szName, byteNPC != 0);
    if (dwColor && pPlayerPool->GetSlotState(wPlayerID))
        if (CRemotePlayer *pRemote = pPlayerPool->GetAt(wPlayerID))
            pRemote->SetPlayerColor(dwColor);
}

static void ScrServerQuit(RPCParameters *p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    WORD wPlayerID;
    BYTE byteReason;
    bs.Read(wPlayerID);
    bs.Read(byteReason);
    pNetGame->GetPlayerPool()->Delete(wPlayerID, byteReason);
}

static void SrvNetStats(RPCParameters *p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    bs.Read((char *)g_SrvNetStats, sizeof(g_SrvNetStats));
}

static void ScrSetCheckpoint(RPCParameters *p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    CVector vecPos;
    float fSize;
    bs.Read(vecPos.x);
    bs.Read(vecPos.y);
    bs.Read(vecPos.z);
    bs.Read(fSize);
    NetCheckpointsSetNormal(vecPos, fSize);
}

static void ScrDisableCheckpoint(RPCParameters *p)
{
    NetCheckpointsDisableNormal();
}

static void ScrSetRaceCheckpoint(RPCParameters *p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    BYTE byteType;
    CVector vecPos, vecNext;
    float fSize;
    bs.Read(byteType);
    bs.Read(vecPos.x);
    bs.Read(vecPos.y);
    bs.Read(vecPos.z);
    bs.Read(vecNext.x);
    bs.Read(vecNext.y);
    bs.Read(vecNext.z);
    bs.Read(fSize);
    NetCheckpointsSetRace(byteType, vecPos, vecNext, fSize);
}

static void ScrDisableRaceCheckpoint(RPCParameters *p)
{
    NetCheckpointsDisableRace();
}

static void ScrCreatePickup(RPCParameters *p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    int iPickup;
    PICKUP pickup;
    bs.Read(iPickup);
    bs.Read((char *)&pickup, sizeof(PICKUP));
    if (CPickupPool *pPickupPool = pNetGame->GetPickupPool())
        pPickupPool->New(&pickup, iPickup);
}

static void ScrDestroyPickup(RPCParameters *p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    int iPickup;
    bs.Read(iPickup);
    if (CPickupPool *pPickupPool = pNetGame->GetPickupPool())
        pPickupPool->Destroy(iPickup);
}

static void ScrDestroyWeaponPickup(RPCParameters *p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    BYTE byteOwner;
    bs.Read(byteOwner);
    if (CPickupPool *pPickupPool = pNetGame->GetPickupPool())
        pPickupPool->DestroyDropped(byteOwner);
}

static void ScrSetWorldTime(RPCParameters *p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    BYTE byteHour;
    bs.Read(byteHour);
    pNetGame->GetSettings()->byteWorldTime_Hour = byteHour;
}

static void ScrSetWeather(RPCParameters *p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    BYTE byteWeather;
    bs.Read(byteWeather);
    pNetGame->GetSettings()->byteWeather = byteWeather;
    SetWorldWeather(byteWeather);
}

static void ScrSetPlayerTime(RPCParameters *p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    BYTE byteHour, byteMinute;
    bs.Read(byteHour);
    bs.Read(byteMinute);
    CClock::SetGameClock(byteHour, byteMinute, 0);
    pNetGame->GetSettings()->byteWorldTime_Hour = byteHour;
    pNetGame->GetSettings()->byteWorldTime_Minute = byteMinute;
}

static void ScrToggleClock(RPCParameters *p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    BYTE byteEnabled;
    bs.Read(byteEnabled);
    NETGAME_SETTINGS *s = pNetGame->GetSettings();
    CHud::m_ClockState = byteEnabled ? 1 : 0;
    if (byteEnabled)
        s->bHoldTime = false;
    else
    {
        s->bHoldTime = true;
        s->byteWorldTime_Hour = CClock::GetGameClockHours();
        s->byteWorldTime_Minute = CClock::GetGameClockMinutes();
    }
}

static void ScrSetIngameTimer(RPCParameters *p)
{
    RakNet::BitStream bs(p->input, (p->numberOfBitsOfData / 8) + 1, false);
    DWORD dwTime = 0;
    bs.Read(dwTime);
    // as sa-mp's CGame::SetTimer: only while the clock is off, top two bits dropped
    if (!CHud::m_ClockState)
        CTimer::m_snTimeInMilliseconds = dwTime & 0x3FFFFFFF;
}

struct NetRpcEntry
{
    int *pID;
    void (*pfn)(RPCParameters *);
};

static const NetRpcEntry s_RPCs[] = {
    {&RPC_ScrSetPlayerSkillLevel, ScrSetPlayerSkillLevel},
    {&RPC_ScrCreate3DTextLabel, ScrCreate3DTextLabel},
    {&RPC_ScrDestroy3DTextLabel, ScrDestroy3DTextLabel},
    {&RPC_ScrChatBubble, ScrChatBubble},
    {&RPC_ScrShowDialog, ScrShowDialog},
    {&RPC_ScrSetCheckpoint, ScrSetCheckpoint},
    {&RPC_ScrDisableCheckpoint, ScrDisableCheckpoint},
    {&RPC_ScrSetRaceCheckpoint, ScrSetRaceCheckpoint},
    {&RPC_ScrDisableRaceCheckpoint, ScrDisableRaceCheckpoint},
    {&RPC_UpdateScoresPingsIPs, UpdateScoresPingsIPs},
    {&RPC_SrvNetStats, SrvNetStats},
    {&RPC_ScrGamemodeRestart, ScrGamemodeRestart},
    {&RPC_ConnectionRejected, ConnectionRejected},
    {&RPC_ScrClientMessage, ScrClientMessage},
    {&RPC_ScrSetWorldTime, ScrSetWorldTime},
    {&RPC_ScrCreatePickup, ScrCreatePickup},
    {&RPC_ScrDestroyPickup, ScrDestroyPickup},
    {&RPC_ScrDestroyWeaponPickup, ScrDestroyWeaponPickup},
    {&RPC_ScmEvent, ScmEvent},
    {&RPC_ScrSetWeather, ScrSetWeather},
    {&RPC_ScrSetPlayerTime, ScrSetPlayerTime},
    {&RPC_ScrToggleClock, ScrToggleClock},
    {&RPC_ScrSetIngameTimer, ScrSetIngameTimer},
    {&RPC_ScrWorldPlayerAdd, ScrWorldPlayerAdd},
    {&RPC_ScrWorldPlayerDeath, ScrWorldPlayerDeath},
    {&RPC_ScrWorldPlayerRemove, ScrWorldPlayerRemove},
    {&RPC_ScrWorldVehicleAdd, ScrWorldVehicleAdd},
    {&RPC_ScrWorldVehicleRemove, ScrWorldVehicleRemove},
    {&RPC_DamageVehicle, DamageVehicle},
    {&RPC_ScrSetVehicleParamsEx, ScrSetVehicleParamsEx},
    {&RPC_EnterVehicle, EnterVehicle},
    {&RPC_ExitVehicle, ExitVehicle},
    {&RPC_ScrServerJoin, ScrServerJoin},
    {&RPC_ScrServerQuit, ScrServerQuit},
    {&RPC_ScrInitGame, ScrInitGame},
    {&RPC_Chat, Chat},
    {&RPC_RequestClass, RequestClass},
    {&RPC_RequestSpawn, RequestSpawn},
    {&RPC_EditAttachedObject, EditAttachedObject},
    {&RPC_EditObject, EditObject},
    {&RPC_EnterEditObject, EnterEditObject},
    {&RPC_ScrCancelEdit, ScrCancelEdit},
    {&RPC_ScrUpdateCameraTarget, ScrUpdateCameraTarget},
    {&RPC_ClientCheck, ClientCheck},
    {&RPC_ScrCreateActor, ScrCreateActor},
    {&RPC_ScrDestroyActor, ScrDestroyActor},
    #pragma todo("dl custom model rpcs (179 ModelInfo, 180 CustomModelsReset, 183 ModelFile, 185 FinishedDownloading)")
};

void RegisterRPCs(RakClientInterface *pRakClient)
{
    for (const NetRpcEntry &e : s_RPCs)
        pRakClient->RegisterAsRemoteProcedureCall(e.pID, e.pfn);
}

void UnRegisterRPCs(RakClientInterface *pRakClient)
{
    for (const NetRpcEntry &e : s_RPCs)
        pRakClient->UnregisterAsRemoteProcedureCall(e.pID);
}
