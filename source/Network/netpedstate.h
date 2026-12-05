#pragma once

// sa-mp's per player ped special action state (held drinks/cigar, urinating, dancing, cuffed, carry)

class CPed;
class CControllerState;
class CVector;
typedef unsigned long DWORD;
typedef unsigned short WORD;

// held object types as sa-mp numbers them
#define NET_STUFF_NONE 0
#define NET_STUFF_BEER 1
#define NET_STUFF_WINE 2
#define NET_STUFF_SPRUNK 3
#define NET_STUFF_CIGAR 4

int NetPedGetStuff(CPed *pPed);
void NetPedGiveStuff(CPed *pPed, int iType);
void NetPedDropStuff(CPed *pPed);
// disarms; for the local ped plays the drink/smoke anim on fire, true when it did
bool NetPedApplyStuff(CPed *pPed, bool bLocal, bool bFire);

bool NetPedIsUrinating(CPed *pPed);
void NetPedStartUrinating(CPed *pPed, bool bLocal);
void NetPedStopUrinating(CPed *pPed);

bool NetPedIsDancing(CPed *pPed);
int NetPedGetDanceStyle(CPed *pPed);
void NetPedStartDancing(CPed *pPed, int iStyle, bool bLocal);
void NetPedStopDancing(CPed *pPed);
// local only: dance moves from the stick, sprint picks the alternate set
void NetPedProcessDancing(CPed *pPed, const CControllerState &pad);

bool NetPedIsCuffed(CPed *pPed);
void NetPedSetCuffed(CPed *pPed, bool bOn);
bool NetPedIsCarrying(CPed *pPed);
void NetPedSetCarrying(CPed *pPed, bool bOn);
// cuffed blocks sprint, carry blocks jump/sprint/crouch (sa-mp clears those pad buttons)
void NetPedBlockInput(CPed *pPed, CControllerState &pad);

// sa-mp's CPlayerPool::ProcessPlayerPosesAndAccessories: bone pose overrides while cuffed or carrying
void NetProcessPedPoses();

// remote parachute canopy object
void NetPedProcessParachuteEvent(CPed *pPed, const char *szName);
void NetPedCheckParachuteWeapon(CPed *pPed);
void NetPedDestroyParachute(CPed *pPed);

// true while a scripted (named) anim runs on the ped
bool NetPedHasNamedAnim(CPed *pPed);

bool NetPedHasJetpack(CPed *pPed);
void NetPedSetJetpack(CPed *pPed, bool bOn);
bool NetPedUsingCellphone(CPed *pPed);
void NetPedSetCellphone(CPed *pPed, bool bOn);
bool NetPedHandsUp(CPed *pPed);
void NetPedSetHandsUp(CPed *pPed, bool bOn);

// passenger drive-by as sa-mp's COMMAND_TASK_DRIVE_BY ped -1 -1 0 0 0 300 8 1 20
bool NetPedHasDriveBy(CPed *pPed);
bool NetPedStartDriveBy(CPed *pPed);
void NetPedStopDriveBy(CPed *pPed);

// sa-mp's ProcessHead: refresh the look direction from the aim front each second, re-issue the
// "FollowPedSA" look-at every 200ms (iTime is how long each look lasts)
void NetPedProcessHead(CPed *pPed, const CVector &vecAimFront, int iTime);

// as COMMAND_GIVE_MELEE_ATTACK_TO_CHAR ped style 6
void NetPedSetFightingStyle(CPed *pPed, int iStyle);

// sa-mp's 0..50000 drunk level of the local player, beer/wine add 1250
DWORD NetGetDrunkLevel();
void NetSetDrunkLevel(DWORD dwLevel);
// per frame while spawned: decays the level, drives the engine's drunkenness and drunk steering
void NetProcessDrunk(CPed *pPed);

// weapon skill stats 0..10 (pistol .. sniper), as SetPlayerSkillLevel; the local ped's go to CStats, remote
// player peds keep their own (sa-mp's per player skill swap), read back by CPed::GetWeaponSkill
#define NET_NUM_WEAPON_SKILLS 11
void NetPedSetWeaponSkill(CPed *pPed, int iSkill, WORD wValue);

// drops everything above, for respawn / ped destruction
void NetPedResetState(CPed *pPed);
