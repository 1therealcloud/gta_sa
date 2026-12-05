#include "scriptrpc.h"
#include "netgame.h"
#include "playerpool.h"
#include "localplayer.h"
#include "remoteplayer.h"
#include "vehiclepool.h"
#include "objectpool.h"
#include "textdrawpool.h"
#include "gangzonepool.h"
#include "menupool.h"
#include "actorpool.h"
#include "pedattachments.h"
#include "audiostream.h"
#include "netutil.h"
#include "guiinterface.h"
#include "netpedstate.h"

#include <StringCompressor.h>

#include "../Core/World.h"
#include "../Core/player.h"
#include "../Core/Wanted.h"
#include "../Core/Camera.h"
#include "../Core/Game.h"
#include "../Peds/Ped.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/PedIntelligence.h"
#include "../Task/TaskCarAccessories.h"
#include "../Task/TaskCarUtils.h"
#include "../Vehicles/Vehicle.h"
#include "../Objects/Object.h"
#include "../Weapons/explosion.h"
#include "../Weapons/Weapon.h"
#include "../Audio/AudioEngine.h"
#include "../Text/messages.h"
#include "../Renderer/Streaming.h"
#include "../Scripts/ScriptState.h"
#include "../Control/shopping.h"
#include "../Control/entryexits.h"

#include <string.h>

extern CNetGame *pNetGame;

#define SCRIPT_BS RakNet::BitStream bsData(rpcParams->input, (rpcParams->numberOfBitsOfData / 8) + 1, false)

static CPlayerPed *LocalPed()
{
    return NetGetLocalPed();
}

static CLocalPlayer *LocalPlayer()
{
    return pNetGame->GetPlayerPool()->GetLocalPlayer();
}

// reads a byte-length prefixed string into buf (max-1 chars)
static bool ReadString8(RakNet::BitStream &bs, char *buf, int max)
{
    BYTE len = 0;
    bs.Read(len);
    if (len >= max)
        return false;
    bs.Read(buf, len);
    buf[len] = 0;
    return true;
}

// bCreate: CreateObject's material list, which also turns models above 20000 into none
static void ReadObjectMaterial(RakNet::BitStream &bs, WORD wObjectID, bool bCreate)
{
    BYTE byteType = 0;
    bs.Read(byteType);
    if (byteType == 1)
    {
        BYTE byteIndex, len = 0;
        WORD wModel;
        DWORD dwColor = 0;
        char szTxd[257] = {0}, szTex[257] = {0};
        bs.Read(byteIndex);
        bs.Read(wModel);
        bs.Read(len);
        bs.Read(szTxd, len);
        szTxd[len] = 0;
        bs.Read(len);
        bs.Read(szTex, len);
        szTex[len] = 0;
        bs.Read(dwColor);
        int iModel = (wModel == 0xFFFF || (bCreate && wModel > 20000)) ? -1 : wModel;
        if (strlen(szTxd) < 32 && strlen(szTex) < 32)
            pNetGame->GetObjectPool()->SetMaterial(wObjectID, byteIndex, iModel, szTxd, szTex, dwColor);
    }
    else if (byteType == 2)
    {
        BYTE byteIndex, byteSize, len = 0, byteFontSize, byteBold, byteAlign;
        DWORD dwFontColor, dwBgColor;
        char szFont[257] = {0}, szText[2049] = {0};
        bs.Read(byteIndex);
        bs.Read(byteSize);
        bs.Read(len);
        bs.Read(szFont, len);
        szFont[len] = 0;
        bs.Read(byteFontSize);
        bs.Read(byteBold);
        bs.Read(dwFontColor);
        bs.Read(dwBgColor);
        bs.Read(byteAlign);
        StringCompressor::Instance()->DecodeString(szText, 2048, &bs);
        // sa-mp drops an empty text
        if (strlen(szFont) < 32 && strlen(szText))
            pNetGame->GetObjectPool()->SetMaterialText(wObjectID, byteIndex, byteSize, szFont, byteFontSize, byteBold,
                                                       dwFontColor, dwBgColor, byteAlign, szText);
    }
}

// ---- player ----

static void ScrSetPlayerName(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    WORD wPlayerID;
    BYTE byteStatus;
    char szName[MAX_PLAYER_NAME + 1];
    bsData.Read(wPlayerID);
    if (!ReadString8(bsData, szName, MAX_PLAYER_NAME + 1))
        return;
    bsData.Read(byteStatus);
    // sa-mp renames a remote only on status 1 but always takes the local name
    CPlayerPool *pPlayerPool = pNetGame->GetPlayerPool();
    if (byteStatus == 1)
        pPlayerPool->SetPlayerName(wPlayerID, szName);
    if (wPlayerID == pPlayerPool->GetLocalPlayerID())
        pPlayerPool->SetLocalPlayerName(szName);
}

static void ScrSetPlayerPos(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    CVector vecPos;
    bsData.Read(vecPos.x);
    bsData.Read(vecPos.y);
    bsData.Read(vecPos.z);
    CPlayerPed *pPed = LocalPed();
    if (!pPed)
        return;
    LocalPlayer()->ClearSurfing();
    NetTeleportPed(pPed, vecPos);
}

static void ScrSetPlayerPosFindZ(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    CVector vecPos;
    bsData.Read(vecPos.x);
    bsData.Read(vecPos.y);
    bsData.Read(vecPos.z);
    vecPos.z = CWorld::FindGroundZForCoord(vecPos.x, vecPos.y) + 1.5f;
    CPlayerPed *pPed = LocalPed();
    if (!pPed)
        return;
    LocalPlayer()->ClearSurfing();
    NetTeleportPed(pPed, vecPos);
}

static void ScrSetPlayerHealth(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    float fHealth;
    bsData.Read(fHealth);
    CPlayerPed *pPed = LocalPed();
    if (pPed)
        pPed->m_nHealth = fHealth;
}

static void ScrSetPlayerArmour(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    float fArmour;
    bsData.Read(fArmour);
    CPlayerPed *pPed = LocalPed();
    if (pPed)
        pPed->m_nArmour = fArmour;
}

static void ScrTogglePlayerControllable(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    BYTE byteControllable;
    bsData.Read(byteControllable);
    // as COMMAND_SET_PLAYER_CONTROL
    CWorld::Players[0].MakePlayerSafe(byteControllable ? false : true, 10.0f);
}

static void ScrPlaySound(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    int iSound;
    CVector vecPos;
    bsData.Read(iSound);
    bsData.Read(vecPos.x);
    bsData.Read(vecPos.y);
    bsData.Read(vecPos.z);
    AudioEngine.ReportMissionAudioEvent((UInt16)iSound, vecPos);
}

static void ScrSetWorldBounds(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    NETGAME_SETTINGS *pSettings = pNetGame->GetSettings();
    bsData.Read(pSettings->fWorldBoundaries[0]);
    bsData.Read(pSettings->fWorldBoundaries[1]);
    bsData.Read(pSettings->fWorldBoundaries[2]);
    bsData.Read(pSettings->fWorldBoundaries[3]);
}

static void ScrGivePlayerMoney(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    int iAmount;
    bsData.Read(iAmount);
    // as COMMAND_ADD_SCORE
    CWorld::Players[0].Score += iAmount;
}

static void ScrResetPlayerMoney(RPCParameters *rpcParams)
{
    // sa-mp's CGame::ResetMoney is ADD_SCORE(-money): the hud counter rolls down
    CWorld::Players[0].Score = 0;
}

static void ScrSetPlayerFacingAngle(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    float fAngle;
    bsData.Read(fAngle);
    CPlayerPed *pPed = LocalPed();
    if (pPed)
        NetSetPedHeading(pPed, fAngle);
}

static void ScrResetPlayerWeapons(RPCParameters *rpcParams)
{
    CPlayerPed *pPed = LocalPed();
    if (pPed)
        pPed->ClearWeapons();
}

static void ScrGivePlayerWeapon(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    int iWeapon, iAmmo;
    bsData.Read(iWeapon);
    bsData.Read(iAmmo);
    // sa-mp's CPed::GiveWeapon: unknown ids refused, so no weapon info lookup past the table
    NetGivePedWeapon(LocalPed(), iWeapon, iAmmo);
}

static void ScrSetPlayerArmedWeapon(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    int iWeapon;
    bsData.Read(iWeapon);
    if (iWeapon >= 0 && iWeapon < 47)
        NetSetArmedWeapon(LocalPed(), iWeapon);
}

static void ScrSetPlayerAmmo(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    BYTE byteWeapon;
    WORD wAmmo;
    bsData.Read(byteWeapon);
    bsData.Read(wAmmo);
    CPlayerPed *pPed = LocalPed();
    if (!pPed)
        return;
    // sa-mp's CPed::SetWeaponAmmo: only the first slot holding that weapon, total ammo only
    for (int i = 0; i < NUM_WEAPON_SLOTS; i++)
    {
        if (pPed->m_WeaponSlots[i].m_eWeaponType == byteWeapon)
        {
            pPed->m_WeaponSlots[i].m_nAmmoTotal = wAmmo;
            break;
        }
    }
}

static void ScrSetPlayerDrunkLevel(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    DWORD dwLevel;
    bsData.Read(dwLevel);
    // the local player's drunk level drives visuals and steering (NetProcessDrunk)
    NetSetDrunkLevel(dwLevel);
}

static void ScrSetPlayerDrunkVisuals(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    DWORD dwVisuals;
    bsData.Read(dwVisuals);
    // as COMMAND_SET_PLAYER_DRUNKENNESS
    CWorld::Players[0].PlayerPedData.m_nDrunkenness = (UInt8)dwVisuals;
    CWorld::Players[0].PlayerPedData.m_bFadeDrunkenness = false;
}

static void ScrSetPlayerDrunkHandling(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    DWORD dwHandling;
    bsData.Read(dwHandling);
    #pragma todo("drunk vehicle handling (CPlayerPedData drunk steering)")
}

static void ScrSetPlayerFightingStyle(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    WORD wPlayerID;
    BYTE byteStyle;
    bsData.Read(wPlayerID);
    bsData.Read(byteStyle);
    CPlayerPool *pPlayerPool = pNetGame->GetPlayerPool();
    CPed *pPed = nullptr;
    if (wPlayerID == pPlayerPool->GetLocalPlayerID())
        pPed = LocalPed();
    else if (CRemotePlayer *pRemote = pPlayerPool->GetAt(wPlayerID))
        pPed = pRemote->GetPlayerPed();
    // as COMMAND_GIVE_MELEE_ATTACK_TO_CHAR(style, 6); sa-mp styles are the melee combo ids
    // 4 normal .. 7 kneehead, 15 grabkick, 16 elbow; anything else would index past the combo table
    bool bValid = (byteStyle >= 4 && byteStyle <= 7) || byteStyle == 15 || byteStyle == 16;
    if (pPed && bValid)
    {
        pPed->m_nExtraMeleeCombo = byteStyle;
        pPed->m_nExtraMeleeComboFlags = 6;
    }
}

static void ScrSetPlayerTeam(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    WORD wPlayerID;
    BYTE byteTeam;
    bsData.Read(wPlayerID);
    bsData.Read(byteTeam);
    CPlayerPool *pPlayerPool = pNetGame->GetPlayerPool();
    if (wPlayerID == pPlayerPool->GetLocalPlayerID())
        pPlayerPool->GetLocalPlayer()->SetTeam(byteTeam);
    else if (CRemotePlayer *pRemote = pPlayerPool->GetAt(wPlayerID))
        pRemote->SetTeam(byteTeam);
}

static void ScrSetPlayerSkin(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    DWORD dwPlayerID;
    int iModel;
    bsData.Read(dwPlayerID);
    bsData.Read(iModel);
    if (!NetIsValidPedModel(iModel))
    {
        if (pChatWindow)
            pChatWindow->AddInfoMessage("Warning: SetPlayerSkin %d isn't a valid ped model.", iModel);
        return;
    }
    CPlayerPool *pPlayerPool = pNetGame->GetPlayerPool();
    CPed *pPed = nullptr;
    // sa-mp compares the whole dword with the local id
    if (dwPlayerID == pPlayerPool->GetLocalPlayerID())
        pPed = LocalPed();
    else if (CRemotePlayer *pRemote = pPlayerPool->GetAt((WORD)dwPlayerID))
        pPed = pRemote->GetPlayerPed();
    if (pPed)
        NetSetPedModel(pPed, iModel);
}

static void ScrSetSpawnInfo(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    // zeroed like sa-mp's, a short packet leaves no stack garbage
    PLAYER_SPAWN_INFO SpawnInfo;
    memset(&SpawnInfo, 0, sizeof(SpawnInfo));
    bsData.Read((char *)&SpawnInfo, sizeof(PLAYER_SPAWN_INFO));
    LocalPlayer()->SetSpawnInfo(&SpawnInfo);
}

static void ScrSetPlayerColor(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    WORD wPlayerID;
    DWORD dwColor;
    bsData.Read(wPlayerID);
    bsData.Read(dwColor);
    CPlayerPool *pPlayerPool = pNetGame->GetPlayerPool();
    if (wPlayerID == pPlayerPool->GetLocalPlayerID())
        pPlayerPool->GetLocalPlayer()->SetPlayerColor(dwColor);
    else if (CRemotePlayer *pRemote = pPlayerPool->GetAt(wPlayerID))
        pRemote->SetPlayerColor(dwColor);
}

static void ScrShowNameTag(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    WORD wPlayerID;
    BYTE byteShow;
    bsData.Read(wPlayerID);
    bsData.Read(byteShow);
    if (CRemotePlayer *pRemote = pNetGame->GetPlayerPool()->GetAt(wPlayerID))
        pRemote->ShowNameTag(byteShow != 0);
}

static void ScrSetPlayerVelocity(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    CVector vecSpeed;
    bsData.Read(vecSpeed.x);
    bsData.Read(vecSpeed.y);
    bsData.Read(vecSpeed.z);
    CPlayerPed *pPed = LocalPed();
    if (!pPed)
        return;
    // sa-mp sets the ped's speed only (never the vehicle's), flipping the standing bits first so it lifts off
    if (pPed->m_nPedFlags.bIsStanding || pPed->m_nPedFlags.bWasStanding)
    {
        pPed->m_nPedFlags.bIsStanding = !pPed->m_nPedFlags.bIsStanding;
        pPed->m_nPedFlags.bWasStanding = !pPed->m_nPedFlags.bWasStanding;
    }
    pPed->SetMoveSpeed(vecSpeed);
}

static void ScrSetPlayerInterior(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    BYTE byteInterior;
    bsData.Read(byteInterior);
    // as COMMAND_SET_AREA_VISIBLE + COMMAND_SET_CHAR_AREA_VISIBLE
    CGame::currArea = byteInterior;
    CStreaming::RemoveBuildingsNotInArea(byteInterior);
    if (CPlayerPed *pPed = LocalPed())
        pPed->SetAreaCode(byteInterior);
}

static void ScrSetPlayerWantedLevel(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    BYTE byteLevel;
    bsData.Read(byteLevel);
    // only the hud stars are left of the wanted system
    if (CWanted *pWanted = FindPlayerWanted())
        pWanted->SetWantedLevel(byteLevel);
}

static void ScrSetPlayerSpecialAction(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    BYTE byteAction;
    bsData.Read(byteAction);
    LocalPlayer()->ApplySpecialAction(byteAction);
}

static void ScrForceClassSelection(RPCParameters *rpcParams)
{
    LocalPlayer()->ReturnToClassSelection();
}

static void ScrEnableStuntBonus(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    bool bEnable;
    bsData.Read(bEnable);
    CScriptState::bStuntBonusEnabled = bEnable ? 1 : 0;
}

static void ScrSetPlayerWidescreen(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    BYTE byteOn;
    bsData.Read(byteOn);
    if (pChatWindow)
        pChatWindow->AddDebugMessage("Widescreen = %i", (int)byteOn);
    // as COMMAND_SWITCH_WIDESCREEN
    if (byteOn)
        TheCamera.SetWideScreenOn();
    else
        TheCamera.SetWideScreenOff();
}

static void ScrSetPlayerShopName(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    char szShop[33];
    bsData.Read(szShop, 32);
    szShop[32] = 0;
    // sa-mp loads the shop section (names over 8 chars are skipped like sa-mp does)
    if (szShop[0] && strlen(szShop) <= 8)
        CShopping::LoadShop(szShop);
    // sa-mp points the ped's last entry exit at the name so the shop code (ammunation etc) reads it as the title;
    // here a zeroed entry exit (area 0, no link) carries the name instead of a raw string
    static CEntryExit s_ShopEntryExit;
    CPlayerPed *pPed = LocalPed();
    if (!pPed)
        return;
    if (szShop[0])
    {
        memset(&s_ShopEntryExit, 0, sizeof(s_ShopEntryExit));
        strncpy(s_ShopEntryExit.cTitle, szShop, ENTRYEXIT_TITLE_LENGTH);
        pPed->m_pLastEntryExit = &s_ShopEntryExit;
    }
    else if (pPed->m_pLastEntryExit == &s_ShopEntryExit)
        pPed->m_pLastEntryExit = nullptr;
}

static void ScrSetPlayerAttachedObject(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    WORD wPlayerID;
    int iIndex;
    bool bCreate;
    NET_ATTACHED_OBJECT info;
    bsData.Read(wPlayerID);
    bsData.Read(iIndex);
    bsData.Read(bCreate);
    if (bCreate)
    {
        if (!bsData.Read((char *)&info, sizeof(info)))
            return;
        NetPlayerAttachObject(wPlayerID, iIndex, &info);
    }
    else
        NetPlayerRemoveAttachedObject(wPlayerID, iIndex);
}

static void ScrRemoveBuilding(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    int iModel;
    CVector vecPos;
    float fRadius;
    bsData.Read(iModel);
    bsData.Read(vecPos.x);
    bsData.Read(vecPos.y);
    bsData.Read(vecPos.z);
    bsData.Read(fRadius);
    NetRemoveBuilding(iModel, vecPos, fRadius);
}

static void ScrPlayCrimeReport(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    WORD wSuspect;
    BOOL bInVehicle;
    int iVehicleModel;
    DWORD dwVehicleColor, dwCrime;
    CVector vecPos;
    bsData.Read(wSuspect);
    bsData.Read(bInVehicle);
    bsData.Read(iVehicleModel);
    bsData.Read(dwVehicleColor);
    bsData.Read(dwCrime);
    bsData.Read(vecPos.x);
    bsData.Read(vecPos.y);
    bsData.Read(vecPos.z);
    #pragma todo("police scanner (CAEPoliceScannerAudioEntity)")
}

static void ScrPlayAudioStream(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    char szURL[256];
    CVector vecPos(0.0f, 0.0f, 0.0f);
    float fRadius = 0.0f;
    BYTE byteUsePos = 0;
    if (!ReadString8(bsData, szURL, sizeof(szURL)))
        return;
    bsData.Read(vecPos.x);
    bsData.Read(vecPos.y);
    bsData.Read(vecPos.z);
    bsData.Read(fRadius);
    // a whole byte on the wire (sa-mp's ReadBits 8), not a bool bit
    bsData.Read(byteUsePos);
    NetAudioStreamPlay(szURL, vecPos, fRadius, byteUsePos != 0);
}

static void ScrStopAudioStream(RPCParameters *rpcParams)
{
    NetAudioStreamStop(false);
}

static void ScrApplyAnimation(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    WORD wPlayerID;
    char szLib[256], szName[256];
    float fDelta;
    bool bLoop, bLockX, bLockY, bFreeze;
    int iTime;
    bsData.Read(wPlayerID);
    if (!ReadString8(bsData, szLib, sizeof(szLib)))
        return;
    if (!ReadString8(bsData, szName, sizeof(szName)))
        return;
    bsData.Read(fDelta);
    bsData.Read(bLoop);
    bsData.Read(bLockX);
    bsData.Read(bLockY);
    bsData.Read(bFreeze);
    bsData.Read(iTime);
    // sa-mp's GameIsAnimationNameValid, before the remote is flagged
    size_t nLib = strlen(szLib), nName = strlen(szName);
    if (nLib < 1 || nLib > 15 || nName < 1 || nName > 23)
        return;
    CPlayerPool *pPlayerPool = pNetGame->GetPlayerPool();
    CPed *pPed = nullptr;
    if (wPlayerID == pPlayerPool->GetLocalPlayerID())
        pPed = LocalPed();
    else if (CRemotePlayer *pRemote = pPlayerPool->GetAt(wPlayerID))
    {
        pPed = pRemote->GetPlayerPed();
        // keeps the sync from replacing the anim until ClearAnimations
        pRemote->SetScriptedAnimation(true);
    }
    if (pPed)
        NetApplyPedAnimation(pPed, szLib, szName, fDelta, bLoop, bLockX, bLockY, bFreeze, iTime);
}

static void ScrClearAnimations(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    WORD wPlayerID;
    bsData.Read(wPlayerID);
    CPlayerPool *pPlayerPool = pNetGame->GetPlayerPool();
    CPed *pPed = nullptr;
    if (wPlayerID == pPlayerPool->GetLocalPlayerID())
        pPed = LocalPed();
    else if (CRemotePlayer *pRemote = pPlayerPool->GetAt(wPlayerID))
    {
        pPed = pRemote->GetPlayerPed();
        pRemote->SetScriptedAnimation(false);
    }
    // teleporting to the own position drops anims and tasks
    if (pPed)
        NetTeleportPed(pPed, pPed->GetPosition());
}

static void ScrDeathMessage(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    WORD wKiller, wVictim;
    BYTE byteWeapon;
    bsData.Read(wKiller);
    bsData.Read(wVictim);
    bsData.Read(byteWeapon);
    if (!pDeathWindow || wVictim == 0xFFFF)
        return;
    CPlayerPool *pPlayerPool = pNetGame->GetPlayerPool();
    WORD wLocal = pPlayerPool->GetLocalPlayerID();
    const char *szKiller = nullptr, *szVictim = nullptr;
    DWORD dwKillerColor = 0, dwVictimColor = 0;
    if (wKiller == wLocal)
    {
        szKiller = pPlayerPool->GetLocalPlayerName();
        dwKillerColor = pPlayerPool->GetLocalPlayer()->GetPlayerColorAsARGB();
    }
    else if (pPlayerPool->GetSlotState(wKiller))
    {
        szKiller = pPlayerPool->GetPlayerName(wKiller);
        if (CRemotePlayer *p = pPlayerPool->GetAt(wKiller))
            dwKillerColor = p->GetPlayerColorAsARGB();
    }
    if (wVictim == wLocal)
    {
        szVictim = pPlayerPool->GetLocalPlayerName();
        dwVictimColor = pPlayerPool->GetLocalPlayer()->GetPlayerColorAsARGB();
    }
    else if (pPlayerPool->GetSlotState(wVictim))
    {
        szVictim = pPlayerPool->GetPlayerName(wVictim);
        if (CRemotePlayer *p = pPlayerPool->GetAt(wVictim))
            dwVictimColor = p->GetPlayerColorAsARGB();
    }
    pDeathWindow->AddMessage(szKiller, szVictim, dwKillerColor, dwVictimColor, byteWeapon);
}

// ---- camera ----

static void ScrSetCameraPos(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    CVector vecPos;
    bsData.Read(vecPos.x);
    bsData.Read(vecPos.y);
    bsData.Read(vecPos.z);
    // as sa-mp's CCamera::Set: stop, detach, then COMMAND_SET_FIXED_CAMERA_POSITION
    NetCameraStop();
    TheCamera.SetCamPositionForFixedMode(vecPos, CVector(0.0f, 0.0f, 0.0f));
}

static void ScrSetCameraLookAt(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    CVector vecPos;
    BYTE byteStyle;
    bsData.Read(vecPos.x);
    bsData.Read(vecPos.y);
    bsData.Read(vecPos.z);
    bsData.Read(byteStyle);
    if (byteStyle < 1 || byteStyle > 2)
        byteStyle = 2;
    // as sa-mp's CCamera::PointAt: stop, detach, then COMMAND_POINT_CAMERA_AT_POINT
    NetCameraStop();
    TheCamera.TakeControlNoEntity(vecPos, byteStyle, 1);
}

static void ScrSetCameraBehind(RPCParameters *rpcParams)
{
    // as COMMAND_RESTORE_CAMERA_JUMPCUT + COMMAND_SET_CAMERA_BEHIND_PLAYER
    NetCameraRestore();
    TheCamera.RestoreWithJumpCut();
    TheCamera.SetCameraDirectlyBehindForFollowPed_CamOnAString();
}

static void ScrAttachCameraToObject(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    WORD wObjectID;
    bsData.Read(wObjectID);
    CNetObjectPool *pObjectPool = pNetGame->GetObjectPool();
    if (pObjectPool && pObjectPool->GetAt(wObjectID))
    {
        // keeps ProcessSpectating from taking the camera back
        LocalPlayer()->m_bSpectateProcessed = true;
        NetCameraAttachToObject(wObjectID);
    }
}

static void ScrInterpolateCamera(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    bool bMove;
    CVector vecFrom, vecTo;
    int iTime;
    BYTE byteMode;
    bsData.Read(bMove);
    bsData.Read(vecFrom.x);
    bsData.Read(vecFrom.y);
    bsData.Read(vecFrom.z);
    bsData.Read(vecTo.x);
    bsData.Read(vecTo.y);
    bsData.Read(vecTo.z);
    bsData.Read(iTime);
    bsData.Read(byteMode);
    if (byteMode < 1 || byteMode > 2)
        byteMode = 2;
    if (iTime <= 0)
        return;
    LocalPlayer()->m_bSpectateProcessed = true;
    if (bMove)
        NetCameraMoveVector(vecFrom, vecTo, iTime, byteMode);
    else
        NetCameraTrackVector(vecFrom, vecTo, iTime, byteMode);
}

// ---- objects ----

static void ScrCreateObject(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    WORD wObjectID, wVehicle, wAttachedObject;
    int iModel;
    CVector vecPos, vecRot, vecOffset, vecAttachRot;
    float fDrawDistance;
    BYTE byteNoCamCol, byteSyncRot = 0, byteMaterials = 0;
    bsData.Read(wObjectID);
    bsData.Read(iModel);
    bsData.Read(vecPos.x);
    bsData.Read(vecPos.y);
    bsData.Read(vecPos.z);
    bsData.Read(vecRot.x);
    bsData.Read(vecRot.y);
    bsData.Read(vecRot.z);
    bsData.Read(fDrawDistance);
    bsData.Read(byteNoCamCol);
    bsData.Read(wVehicle);
    bsData.Read(wAttachedObject);
    if (wVehicle != INVALID_VEHICLE_ID || wAttachedObject != INVALID_OBJECT_ID)
    {
        bsData.Read(vecOffset.x);
        bsData.Read(vecOffset.y);
        bsData.Read(vecOffset.z);
        bsData.Read(vecAttachRot.x);
        bsData.Read(vecAttachRot.y);
        bsData.Read(vecAttachRot.z);
        bsData.Read(byteSyncRot);
    }
    bsData.Read(byteMaterials);

    auto *pObjectPool = pNetGame->GetObjectPool();
    pObjectPool->New(wObjectID, iModel, vecPos, vecRot, fDrawDistance);
    if (byteNoCamCol)
        pObjectPool->SetNoCameraCol(wObjectID);
    if (wVehicle != INVALID_VEHICLE_ID)
        pObjectPool->AttachToVehicle(wObjectID, wVehicle, vecOffset, vecAttachRot);
    else if (wAttachedObject != INVALID_OBJECT_ID)
        pObjectPool->AttachToObject(wObjectID, wAttachedObject, vecOffset, vecAttachRot, byteSyncRot != 0);
    for (int i = 0; i < byteMaterials; i++)
        ReadObjectMaterial(bsData, wObjectID, true);
}

static void ScrSetObjectMaterial(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    WORD wObjectID;
    bsData.Read(wObjectID);
    ReadObjectMaterial(bsData, wObjectID, false);
}

static void ScrSetObjectPos(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    WORD wObjectID;
    CVector vecPos;
    float fUnused;
    bsData.Read(wObjectID);
    bsData.Read(vecPos.x);
    bsData.Read(vecPos.y);
    bsData.Read(vecPos.z);
    bsData.Read(fUnused);
    pNetGame->GetObjectPool()->SetPosition(wObjectID, vecPos);
}

static void ScrSetObjectRotation(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    WORD wObjectID;
    CVector vecRot;
    bsData.Read(wObjectID);
    bsData.Read(vecRot.x);
    bsData.Read(vecRot.y);
    bsData.Read(vecRot.z);
    pNetGame->GetObjectPool()->SetRotation(wObjectID, vecRot);
}

static void ScrDestroyObject(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    WORD wObjectID;
    bsData.Read(wObjectID);
    auto *pObjectPool = pNetGame->GetObjectPool();
    if (CEntity *pObject = pObjectPool->GetAt(wObjectID))
        LocalPlayer()->ClearSurfing(pObject);
    pObjectPool->Delete(wObjectID);
}

static void ScrMoveObject(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    WORD wObjectID;
    CVector vecOrigin, vecTarget, vecRot;
    float fSpeed;
    bsData.Read(wObjectID);
    bsData.Read(vecOrigin.x);
    bsData.Read(vecOrigin.y);
    bsData.Read(vecOrigin.z);
    bsData.Read(vecTarget.x);
    bsData.Read(vecTarget.y);
    bsData.Read(vecTarget.z);
    bsData.Read(fSpeed);
    bsData.Read(vecRot.x);
    bsData.Read(vecRot.y);
    bsData.Read(vecRot.z);
    // sa-mp ignores the origin, and any move of the object being edited
    if (pObjectEdit && pObjectEdit->m_bEditing && pObjectEdit->m_wObjectId == wObjectID)
        return;
    pNetGame->GetObjectPool()->MoveObject(wObjectID, vecTarget, fSpeed, vecRot);
}

static void ScrStopObject(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    WORD wObjectID;
    bsData.Read(wObjectID);
    pNetGame->GetObjectPool()->StopObject(wObjectID);
}

static void ScrStopObjectCameraCollision(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    WORD wObjectID;
    bsData.Read(wObjectID);
    pNetGame->GetObjectPool()->SetNoCameraCol(wObjectID);
}

static void ScrAttachObjectToPlayer(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    WORD wObjectID, wPlayerID;
    CVector vecOffset, vecRot;
    bsData.Read(wObjectID);
    bsData.Read(wPlayerID);
    bsData.Read(vecOffset.x);
    bsData.Read(vecOffset.y);
    bsData.Read(vecOffset.z);
    bsData.Read(vecRot.x);
    bsData.Read(vecRot.y);
    bsData.Read(vecRot.z);
    CObject *pObject = pNetGame->GetObjectPool()->GetAt(wObjectID);
    if (!pObject)
        return;
    CPlayerPool *pPlayerPool = pNetGame->GetPlayerPool();
    CPed *pPed = nullptr;
    if (wPlayerID == pPlayerPool->GetLocalPlayerID())
        pPed = LocalPed();
    else if (CRemotePlayer *pRemote = pPlayerPool->GetAt(wPlayerID))
        pPed = pRemote->GetPlayerPed();
    if (!pPed)
        return;
    // as COMMAND_ATTACH_OBJECT_TO_CHAR (0x69b), rotation in degrees
    if (pObject->m_pAttachToEntity)
        pObject->DettachEntityFromEntity(0.0f, 0.0f, 0.0f, false);
    pObject->AttachEntityToEntity(pPed, vecOffset, CVector(DEGTORAD(vecRot.x), DEGTORAD(vecRot.y), DEGTORAD(vecRot.z)));
}

static void ScrSetCustomModelVirtualWorld(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    DWORD dwWorld;
    bsData.Read(dwWorld);
    #pragma todo("custom model virtual world (CCustomModels)")
}

// ---- actors ----

static void ScrSetActorAnimation(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    WORD wActorID;
    char szLib[256], szName[256];
    float fDelta;
    bool bLoop, bLockX, bLockY, bFreeze;
    int iTime;
    bsData.Read(wActorID);
    if (!ReadString8(bsData, szLib, sizeof(szLib)))
        return;
    if (!ReadString8(bsData, szName, sizeof(szName)))
        return;
    bsData.Read(fDelta);
    bsData.Read(bLoop);
    bsData.Read(bLockX);
    bsData.Read(bLockY);
    bsData.Read(bFreeze);
    bsData.Read(iTime);
    pNetGame->GetActorPool()->ApplyAnimation(wActorID, szLib, szName, fDelta, bLoop, bLockX, bLockY, bFreeze, iTime);
}

static void ScrClearActorAnimations(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    WORD wActorID;
    bsData.Read(wActorID);
    pNetGame->GetActorPool()->ClearAnimations(wActorID);
}

static void ScrSetActorFacingAngle(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    WORD wActorID;
    float fAngle;
    bsData.Read(wActorID);
    bsData.Read(fAngle);
    pNetGame->GetActorPool()->SetFacingAngle(wActorID, fAngle);
}

static void ScrSetActorPos(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    WORD wActorID;
    CVector vecPos;
    bsData.Read(wActorID);
    bsData.Read(vecPos.x);
    bsData.Read(vecPos.y);
    bsData.Read(vecPos.z);
    pNetGame->GetActorPool()->SetPos(wActorID, vecPos);
}

static void ScrSetActorHealth(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    WORD wActorID;
    float fHealth;
    bsData.Read(wActorID);
    bsData.Read(fHealth);
    pNetGame->GetActorPool()->SetHealth(wActorID, fHealth);
}

// ---- world ----

static void ScrSetMapIcon(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    BYTE byteIndex, byteIcon, byteStyle;
    CVector vecPos;
    DWORD dwColor;
    bsData.Read(byteIndex);
    bsData.Read(vecPos.x);
    bsData.Read(vecPos.y);
    bsData.Read(vecPos.z);
    bsData.Read(byteIcon);
    bsData.Read(dwColor);
    bsData.Read(byteStyle);
    pNetGame->SetMapIcon(byteIndex, vecPos.x, vecPos.y, vecPos.z, byteIcon, dwColor, byteStyle);
}

static void ScrDisableMapIcon(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    BYTE byteIndex;
    bsData.Read(byteIndex);
    pNetGame->DisableMapIcon(byteIndex);
}

static void ScrCreateExplosion(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    CVector vecPos;
    int iType;
    float fRadius;
    bsData.Read(vecPos.x);
    bsData.Read(vecPos.y);
    bsData.Read(vecPos.z);
    bsData.Read(iType);
    bsData.Read(fRadius);
    // as COMMAND_ADD_EXPLOSION (radius is unused there too)
    CExplosion::AddExplosion(NULL, NULL, (eExplosionType)iType, vecPos, 0, true, -1.0f, false);
}

static void ScrSetGravity(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    float fGravity;
    bsData.Read(fGravity);
    pNetGame->GetSettings()->fGravity = fGravity;
    PHYSICAL_GRAVITY = fGravity;
}

static void ScrDisableVehicleCollisions(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    bool bDisable;
    bsData.Read(bDisable);
    pNetGame->m_bDisableVehicleCollisions = bDisable;
}

static void ScrUnknown125(RPCParameters *rpcParams)
{
}

static void ScrDestroyWeaponPickupEx(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    WORD wUnused;
    bsData.Read(wUnused);
}

// ---- vehicles ----

static void ScrMoveVehicleComponent(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    WORD wVehicleID, wComponent;
    bsData.Read(wVehicleID);
    bsData.Read(wComponent);
    // as COMMAND_REMOVE_VEHICLE_MOD: the component is an upgrade model id, not an upgrade slot
    CVehicle *pVehicle = pNetGame->GetVehiclePool()->GetAt(wVehicleID);
    if (pVehicle && pVehicle->m_pRwObject && NetIsValidUpgradeModel(wComponent))
        pVehicle->RemoveVehicleUpgrade(wComponent);
}

static void ScrSetVehicleTires(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    WORD wVehicleID;
    BYTE byteTires;
    bsData.Read(wVehicleID);
    bsData.Read(byteTires);
    if (CNetVehiclePool *pVehiclePool = pNetGame->GetVehiclePool())
        pVehiclePool->SetTires(wVehicleID, byteTires);
}

static void ScrSetVehiclePos(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    WORD wVehicleID;
    CVector vecPos;
    bsData.Read(wVehicleID);
    bsData.Read(vecPos.x);
    bsData.Read(vecPos.y);
    bsData.Read(vecPos.z);
    if (CVehicle *pVehicle = pNetGame->GetVehiclePool()->GetAt(wVehicleID))
        pVehicle->Teleport(vecPos, false);
}

static void ScrSetVehicleZAngle(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    WORD wVehicleID;
    float fAngle;
    bsData.Read(wVehicleID);
    bsData.Read(fAngle);
    CVehicle *pVehicle = pNetGame->GetVehiclePool()->GetAt(wVehicleID);
    if (!pVehicle)
        return;
    // as COMMAND_SET_CAR_HEADING
    if (fAngle < 0.0f)
        fAngle += 360.0f;
    if (fAngle > 360.0f)
        fAngle -= 360.0f;
    pVehicle->SetHeading(DEGTORAD(fAngle));
    pVehicle->UpdateRwMatrix();
}

static void ScrVehicleParams(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    WORD wVehicleID;
    BYTE byteObjective, byteDoorsLocked;
    bsData.Read(wVehicleID);
    bsData.Read(byteObjective);
    bsData.Read(byteDoorsLocked);
    pNetGame->GetVehiclePool()->AssignSpecialParams(wVehicleID, byteObjective, byteDoorsLocked);
}

static void ScrLinkVehicle(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    WORD wVehicleID;
    BYTE byteInterior;
    bsData.Read(wVehicleID);
    bsData.Read(byteInterior);
    pNetGame->GetVehiclePool()->LinkToInterior(wVehicleID, byteInterior);
}

static void ScrSetVehicleHealth(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    WORD wVehicleID;
    float fHealth;
    bsData.Read(wVehicleID);
    bsData.Read(fHealth);
    if (CVehicle *pVehicle = pNetGame->GetVehiclePool()->GetAt(wVehicleID))
        pVehicle->m_nHealth = fHealth;
}

static void ScrAttachTrailerToVehicle(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    WORD wTrailerID, wVehicleID;
    bsData.Read(wTrailerID);
    bsData.Read(wVehicleID);
    auto *pVehiclePool = pNetGame->GetVehiclePool();
    CVehicle *pTrailer = pVehiclePool->GetAt(wTrailerID);
    CVehicle *pTractor = pVehiclePool->GetAt(wVehicleID);
    if (!pTrailer || !pTractor)
        return;
    pVehiclePool->GetNetVehicle(wVehicleID)->wTrailerID = wTrailerID;
    pTrailer->SetTowLink(pTractor, true);
}

static void ScrDetachTrailerFromVehicle(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    WORD wVehicleID;
    bsData.Read(wVehicleID);
    auto *pVehiclePool = pNetGame->GetVehiclePool();
    CVehicle *pTractor = pVehiclePool->GetAt(wVehicleID);
    if (!pTractor)
        return;
    pVehiclePool->GetNetVehicle(wVehicleID)->wTrailerID = INVALID_VEHICLE_ID;
    if (pTractor->m_pVehicleBeingTowed)
        pTractor->m_pVehicleBeingTowed->BreakTowLink();
}

static void ScrSetVehicleVelocity(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    BYTE byteType;
    CVector vecSpeed;
    bsData.Read(byteType);
    bsData.Read(vecSpeed.x);
    bsData.Read(vecSpeed.y);
    bsData.Read(vecSpeed.z);
    CPlayerPed *pPed = LocalPed();
    if (!pPed || !pPed->m_nPedFlags.bInVehicle || !pPed->m_pMyVehicle)
        return;
    if (byteType == 0)
        pPed->m_pMyVehicle->m_vecMoveSpeed = vecSpeed;
    else if (byteType == 1)
        pPed->m_pMyVehicle->m_vecTurnSpeed = vecSpeed;
}

static void ScrNumberPlate(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    WORD wVehicleID;
    BYTE len;
    char szPlate[33];
    bsData.Read(wVehicleID);
    bsData.Read(len);
    if (len > 32)
        return;
    bsData.Read(szPlate, len);
    szPlate[len] = 0;
    pNetGame->GetVehiclePool()->SetNumberPlate(wVehicleID, szPlate);
}

static void ScrPutPlayerInVehicle(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    WORD wVehicleID;
    BYTE byteSeat;
    bsData.Read(wVehicleID);
    bsData.Read(byteSeat);
    CVehicle *pVehicle = pNetGame->GetVehiclePool()->GetAt(wVehicleID);
    CPlayerPed *pPed = LocalPed();
    if (!pVehicle || !pPed)
        return;
    if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
        NetRemovePedFromVehicle(pPed);
    pPed->GetPedIntelligence()->FlushImmediately(false);
    if (byteSeat == 0)
    {
        // as COMMAND_WARP_CHAR_INTO_CAR
        CTaskSimpleCarSetPedInAsDriver task(pVehicle, NULL);
        task.SetIsWarpingPedIntoCar();
        task.ProcessPed(pPed);
    }
    else
    {
        // as COMMAND_WARP_CHAR_INTO_CAR_AS_PASSENGER
        int iDoor = CCarEnterExit::ComputeTargetDoorToEnterAsPassenger(*pVehicle, byteSeat - 1);
        CTaskSimpleCarSetPedInAsPassenger task(pVehicle, iDoor, NULL);
        task.SetIsWarpingPedIntoCar();
        task.ProcessPed(pPed);
    }
}

static void ScrRemovePlayerFromVehicle(RPCParameters *rpcParams)
{
    // sa-mp's CPed::ExitVehicle: the ped climbs out (TASK_LEAVE_CAR), no warp
    NetPedExitVehicle(LocalPed());
}

// ---- spectating ----

static void ScrTogglePlayerSpectating(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    BOOL bToggle;
    bsData.Read(bToggle);
    LocalPlayer()->ToggleSpectating(bToggle != FALSE);
}

static void ScrPlayerSpectatePlayer(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    WORD wPlayerID;
    BYTE byteMode;
    bsData.Read(wPlayerID);
    bsData.Read(byteMode);
    CLocalPlayer *pLocal = LocalPlayer();
    switch (byteMode)
    {
    case 2: pLocal->m_byteSpectateMode = 15; break;
    case 3: pLocal->m_byteSpectateMode = 14; break;
    default: pLocal->m_byteSpectateMode = 4; break;
    }
    pLocal->SpectatePlayer(wPlayerID);
}

static void ScrPlayerSpectateVehicle(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    WORD wVehicleID;
    BYTE byteMode;
    bsData.Read(wVehicleID);
    bsData.Read(byteMode);
    CLocalPlayer *pLocal = LocalPlayer();
    switch (byteMode)
    {
    case 2: pLocal->m_byteSpectateMode = 15; break;
    case 3: pLocal->m_byteSpectateMode = 14; break;
    default: pLocal->m_byteSpectateMode = 3; break;
    }
    pLocal->SpectateVehicle(wVehicleID);
}

// ---- hud / gui ----

static void ScrDisplayGameText(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    static char szMessages[7][512];
    int iStyle, iTime, iLength;
    bsData.Read(iStyle);
    bsData.Read(iTime);
    bsData.Read(iLength);
    if (iLength <= 0 || iLength > 200 || iStyle < 0 || iStyle > 6)
        return;
    // AddBigMessage keeps the pointer, so one buffer per style row
    char *szMessage = szMessages[iStyle];
    bsData.Read(szMessage, iLength);
    szMessage[iLength] = 0;
    // 0.3.7 only has the game's 7 styles and hands the text over as is; it clears prints first (COMMAND_CLEAR_PRINTS)
    CMessages::ClearMessages(false);
    CMessages::AddBigMessage(szMessage, iTime, (UInt16)iStyle);
}

static void ScrInitMenu(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    BYTE byteMenuID = 0;
    BOOL bColumns = FALSE;
    char szTitle[33] = {0};
    char szHeaders[MAX_COLUMNS][33] = {{0}};
    char szItems[MAX_COLUMNS][MAX_MENU_ITEMS][33] = {{{0}}};
    float fX = 0.0f, fY = 0.0f, fCol1Width = 0.0f, fCol2Width = 0.0f;
    MENU_INT Interaction;
    memset(&Interaction, 0, sizeof(Interaction));

    bsData.Read(byteMenuID);
    bsData.Read(bColumns);
    bsData.Read(szTitle, 32);
    bsData.Read(fX);
    bsData.Read(fY);
    bsData.Read(fCol1Width);
    if (bColumns)
        bsData.Read(fCol2Width);
    bsData.Read(Interaction.bMenu);
    for (int i = 0; i < MAX_MENU_ITEMS; i++)
        bsData.Read(Interaction.bRow[i]);
    if (byteMenuID >= MAX_MENUS)
        return;

    // as sa-mp, everything is read before the pool is touched and a column over 12 rows drops the packet
    BYTE byteColumns = bColumns ? 2 : 1;
    BYTE byteCounts[MAX_COLUMNS] = {0, 0};
    for (BYTE col = 0; col < byteColumns; col++)
    {
        bsData.Read(szHeaders[col], 32);
        bsData.Read(byteCounts[col]);
        if (byteCounts[col] > MAX_MENU_ITEMS)
            return;
        for (BYTE i = 0; i < byteCounts[col]; i++)
            bsData.Read(szItems[col][i], 32);
    }

    CMenuPool *pMenuPool = pNetGame->GetMenuPool();
    if (pMenuPool->GetSlotState(byteMenuID))
        pMenuPool->Delete(byteMenuID);
    if (!pMenuPool->New(byteMenuID, szTitle, fX, fY, byteColumns, fCol1Width, fCol2Width, &Interaction))
        return;
    for (BYTE col = 0; col < byteColumns; col++)
    {
        pMenuPool->SetColumnTitle(byteMenuID, col, szHeaders[col]);
        for (BYTE i = 0; i < byteCounts[col]; i++)
            pMenuPool->AddMenuItem(byteMenuID, col, szItems[col][i]);
    }
}

static void ScrShowMenu(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    BYTE byteMenuID;
    bsData.Read(byteMenuID);
    pNetGame->GetMenuPool()->ShowMenu(byteMenuID);
}

static void ScrHideMenu(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    BYTE byteMenuID;
    bsData.Read(byteMenuID);
    pNetGame->GetMenuPool()->HideMenu(byteMenuID);
}

static void ScrShowTextDraw(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    WORD wTextID, wLength;
    TEXT_DRAW_TRANSMIT Transmit;
    char szText[MAX_TEXT_DRAW_LINE + 1];
    bsData.Read(wTextID);
    bsData.Read((char *)&Transmit, sizeof(TEXT_DRAW_TRANSMIT));
    bsData.Read(wLength);
    if (wLength >= MAX_TEXT_DRAW_LINE)
    {
        if (pChatWindow)
            pChatWindow->AddInfoMessage("Warning: ignoring large TextDraw size=%u", wLength);
        return;
    }
    bsData.Read(szText, wLength);
    szText[wLength] = 0;
    pNetGame->GetTextDrawPool()->New(wTextID, &Transmit, szText);
}

static void ScrHideTextDraw(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    WORD wTextID;
    bsData.Read(wTextID);
    pNetGame->GetTextDrawPool()->Delete(wTextID);
}

static void ScrTextDrawSetString(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    WORD wTextID, wLength;
    char szText[MAX_TEXT_DRAW_LINE + 1];
    bsData.Read(wTextID);
    bsData.Read(wLength);
    if (wLength > MAX_TEXT_DRAW_LINE)
        return;
    bsData.Read(szText, wLength);
    szText[wLength] = 0;
    pNetGame->GetTextDrawPool()->SetText(wTextID, szText);
}

static void ScrClickTextDraw(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    bool bEnable = false;
    DWORD dwColor = 0;
    bsData.Read(bEnable);
    bsData.Read(dwColor);
    // as sa-mp, object selection and editing end first
    if (pObjectSelection && pObjectSelection->m_bEnabled)
        pObjectSelection->Enable(FALSE);
    if (pObjectEdit && pObjectEdit->m_bEditing)
        pObjectEdit->Disable(FALSE);
    if (!pTextDrawSelection)
        return;
    if (bEnable)
        pTextDrawSelection->Enable(dwColor);
    else
        pTextDrawSelection->Disable();
}

// ---- gang zones ----

static void ScrGangZoneCreate(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    WORD wZone;
    float fMinX, fMinY, fMaxX, fMaxY;
    DWORD dwColor;
    bsData.Read(wZone);
    bsData.Read(fMinX);
    bsData.Read(fMinY);
    bsData.Read(fMaxX);
    bsData.Read(fMaxY);
    bsData.Read(dwColor);
    pNetGame->GetGangZonePool()->New(wZone, fMinX, fMinY, fMaxX, fMaxY, dwColor);
}

static void ScrGangZoneDestroy(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    WORD wZone;
    bsData.Read(wZone);
    pNetGame->GetGangZonePool()->Delete(wZone);
}

static void ScrGangZoneFlash(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    WORD wZone;
    DWORD dwColor;
    bsData.Read(wZone);
    bsData.Read(dwColor);
    pNetGame->GetGangZonePool()->Flash(wZone, dwColor);
}

static void ScrGangZoneStopFlash(RPCParameters *rpcParams)
{
    SCRIPT_BS;
    WORD wZone;
    bsData.Read(wZone);
    pNetGame->GetGangZonePool()->StopFlash(wZone);
}

// ---- registration ----

struct ScriptRPCEntry
{
    int *pID;
    void (*pfnHandler)(RPCParameters *);
};

static const ScriptRPCEntry s_ScriptRPCs[] = {
    {&RPC_ScrSetPlayerName, ScrSetPlayerName},
    {&RPC_ScrSetPlayerPosition, ScrSetPlayerPos},
    {&RPC_ScrSetPlayerPositionFindZ, ScrSetPlayerPosFindZ},
    {&RPC_ScrSetPlayerHealth, ScrSetPlayerHealth},
    {&RPC_ScrTogglePlayerControllable, ScrTogglePlayerControllable},
    {&RPC_ScrPlaySound, ScrPlaySound},
    {&RPC_ScrSetPlayerWorldBounds, ScrSetWorldBounds},
    {&RPC_ScrGivePlayerMoney, ScrGivePlayerMoney},
    {&RPC_ScrSetPlayerFacingAngle, ScrSetPlayerFacingAngle},
    {&RPC_ScrResetPlayerMoney, ScrResetPlayerMoney},
    {&RPC_ScrResetPlayerWeapons, ScrResetPlayerWeapons},
    {&RPC_ScrGivePlayerWeapon, ScrGivePlayerWeapon},
    {&RPC_ScrSetPlayerShopName, ScrSetPlayerShopName},
    {&RPC_ScrSetPlayerDrunkLevel, ScrSetPlayerDrunkLevel},
    {&RPC_ScrPlayAudioStream, ScrPlayAudioStream},
    {&RPC_ScrStopAudioStream, ScrStopAudioStream},
    {&RPC_ScrRemoveBuildingForPlayer, ScrRemoveBuilding},
    {&RPC_ScrCreateObject, ScrCreateObject},
    {&RPC_ScrSetObjectPosition, ScrSetObjectPos},
    {&RPC_ScrSetObjectRotation, ScrSetObjectRotation},
    {&RPC_ScrDestroyObject, ScrDestroyObject},
    {&RPC_SetCustomModelVirtualWorld, ScrSetCustomModelVirtualWorld},
    {&RPC_ScrDeathMessage, ScrDeathMessage},
    {&RPC_ScrSetPlayerMapIcon, ScrSetMapIcon},
    {&RPC_ScrMoveVehicleComponent, ScrMoveVehicleComponent},
    {&RPC_ScrDestroyWeaponPickupEx, ScrDestroyWeaponPickupEx},
    {&RPC_ScrLinkVehicleToInterior, ScrLinkVehicle},
    {&RPC_ScrSetPlayerArmor, ScrSetPlayerArmour},
    {&RPC_ScrSetPlayerArmedWeapon, ScrSetPlayerArmedWeapon},
    {&RPC_ScrSetSpawnInfo, ScrSetSpawnInfo},
    {&RPC_ScrSetPlayerTeam, ScrSetPlayerTeam},
    {&RPC_ScrPutPlayerInVehicle, ScrPutPlayerInVehicle},
    {&RPC_ScrRemovePlayerFromVehicle, ScrRemovePlayerFromVehicle},
    {&RPC_ScrSetPlayerColor, ScrSetPlayerColor},
    {&RPC_ScrDisplayGametext, ScrDisplayGameText},
    {&RPC_ScrForceClassSelection, ScrForceClassSelection},
    {&RPC_ScrAttachObjectToPlayer, ScrAttachObjectToPlayer},
    {&RPC_ScrInitMenu, ScrInitMenu},
    {&RPC_ScrShowMenu, ScrShowMenu},
    {&RPC_ScrHideMenu, ScrHideMenu},
    {&RPC_ScrCreateExplosion, ScrCreateExplosion},
    {&RPC_ScrShowPlayerNametagForPlayer, ScrShowNameTag},
    {&RPC_ScrAttachCameraToObject, ScrAttachCameraToObject},
    {&RPC_ScrInterpolateCamera, ScrInterpolateCamera},
    {&RPC_ClickTextDraw, ScrClickTextDraw},
    {&RPC_ScrSetObjectMaterial, ScrSetObjectMaterial},
    {&RPC_ScrGangZoneStopFlash, ScrGangZoneStopFlash},
    {&RPC_ScrApplyAnimation, ScrApplyAnimation},
    {&RPC_ScrClearAnimations, ScrClearAnimations},
    {&RPC_ScrSetPlayerSpecialAction, ScrSetPlayerSpecialAction},
    {&RPC_ScrSetPlayerFightingStyle, ScrSetPlayerFightingStyle},
    {&RPC_ScrSetPlayerVelocity, ScrSetPlayerVelocity},
    {&RPC_ScrSetVehicleVelocity, ScrSetVehicleVelocity},
    {&RPC_ScrSetPlayerDrunkVisuals, ScrSetPlayerDrunkVisuals},
    {&RPC_ScrSetVehicleTires, ScrSetVehicleTires},
    {&RPC_ScrMoveObject, ScrMoveObject},
    {&RPC_ScrEnableStuntBonusForPlayer, ScrEnableStuntBonus},
    {&RPC_ScrTextDrawSetString, ScrTextDrawSetString},
    {&RPC_ScrGangZoneCreate, ScrGangZoneCreate},
    {&RPC_ScrSetPlayerWidescreen, ScrSetPlayerWidescreen},
    {&RPC_ScrPlayCrimeReport, ScrPlayCrimeReport},
    {&RPC_ScrSetPlayerAttachedObject, ScrSetPlayerAttachedObject},
    {&RPC_ScrGangZoneDestroy, ScrGangZoneDestroy},
    {&RPC_ScrGangZoneFlash, ScrGangZoneFlash},
    {&RPC_ScrStopObject, ScrStopObject},
    {&RPC_ScrSetNumberPlate, ScrNumberPlate},
    {&RPC_ScrTogglePlayerSpectating, ScrTogglePlayerSpectating},
    {&RPC_ScrUnknown125, ScrUnknown125},
    {&RPC_ScrPlayerSpectatePlayer, ScrPlayerSpectatePlayer},
    {&RPC_ScrPlayerSpectateVehicle, ScrPlayerSpectateVehicle},
    {&RPC_ScrSetPlayerWantedLevel, ScrSetPlayerWantedLevel},
    {&RPC_ScrShowTextDraw, ScrShowTextDraw},
    {&RPC_ScrHideTextDrawForPlayer, ScrHideTextDraw},
    {&RPC_ScrRemovePlayerMapIcon, ScrDisableMapIcon},
    {&RPC_ScrSetPlayerAmmo, ScrSetPlayerAmmo},
    {&RPC_ScrSetGravity, ScrSetGravity},
    {&RPC_ScrSetVehicleHealth, ScrSetVehicleHealth},
    {&RPC_ScrAttachTrailerToVehicle, ScrAttachTrailerToVehicle},
    {&RPC_ScrDetachTrailerFromVehicle, ScrDetachTrailerFromVehicle},
    {&RPC_ScrSetPlayerDrunkHandling, ScrSetPlayerDrunkHandling},
    {&RPC_ScrSetPlayerSkin, ScrSetPlayerSkin},
    {&RPC_ScrSetPlayerInterior, ScrSetPlayerInterior},
    {&RPC_ScrSetPlayerCameraPosition, ScrSetCameraPos},
    {&RPC_ScrSetPlayerCameraLookAt, ScrSetCameraLookAt},
    {&RPC_ScrSetVehiclePosition, ScrSetVehiclePos},
    {&RPC_ScrSetVehicleZAngle, ScrSetVehicleZAngle},
    {&RPC_ScrSetVehicleParamsForPlayer, ScrVehicleParams},
    {&RPC_ScrSetCameraBehindPlayer, ScrSetCameraBehind},
    {&RPC_ScrDisableVehicleCollisions, ScrDisableVehicleCollisions},
    {&RPC_ScrStopObjectCameraCollision, ScrStopObjectCameraCollision},
    {&RPC_ScrSetActorAnimation, ScrSetActorAnimation},
    {&RPC_ScrClearActorAnimations, ScrClearActorAnimations},
    {&RPC_ScrSetActorRotation, ScrSetActorFacingAngle},
    {&RPC_ScrSetActorPosition, ScrSetActorPos},
    {&RPC_ScrSetActorHealth, ScrSetActorHealth},
};

void RegisterScriptRPCs(RakClientInterface *pRakClient)
{
    for (const ScriptRPCEntry &e : s_ScriptRPCs)
        pRakClient->RegisterAsRemoteProcedureCall(e.pID, e.pfnHandler);
}

void UnRegisterScriptRPCs(RakClientInterface *pRakClient)
{
    for (const ScriptRPCEntry &e : s_ScriptRPCs)
        pRakClient->UnregisterAsRemoteProcedureCall(e.pID);
}
