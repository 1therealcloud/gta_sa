#pragma once

// small engine helpers shared by the net code

#include <windows.h>
#include "synchronization.h"

class CPed;
class CPlayerPed;
class CVehicle;
class CEntity;
class CMatrix;
class CVector;

// CWorld::Players slots used by remote players
#define NET_FIRST_REMOTE_SLOT 2
#define NET_MAX_GAME_SLOTS 210

// streams a model in synchronously, false for invalid ids
bool NetLoadModel(int iModel);
bool NetIsValidPedModel(int iModel);
bool NetIsValidVehicleModel(int iModel);

// the local player's ped (CWorld::Players[0])
CPlayerPed *NetGetLocalPed();

// remote player peds live in CWorld::Players[2..209]
int NetAllocGameSlot();
void NetFreeGameSlot(int iSlot);
CPlayerPed *NetCreatePlayerPed(int iSlot, int iSkin, const CVector &vecPos, float fRotation);
void NetDestroyPlayerPed(int iSlot);
int NetFindGameSlot(CPed *pPed); // -1 when not a player ped

// heading in degrees as sa-mp sends it
float NetGetPedHeading(CPed *pPed);
void NetSetPedHeading(CPed *pPed, float fDegrees);
void NetTeleportPed(CPed *pPed, const CVector &vecPos);
void NetSetPedModel(CPed *pPed, int iSkin);
void NetRemovePedFromVehicle(CPed *pPed);
// sa-mp's CPed::ExitVehicle (animated leave task)
void NetPedExitVehicle(CPed *pPed);

// sa-mp's weapon helpers: model table, SetArmedWeapon(weapon, 0) and GiveWeapon
int NetGetWeaponModel(int iWeapon);
void NetSetArmedWeapon(CPed *pPed, int iWeapon);
bool NetGivePedWeapon(CPed *pPed, int iWeapon, int iAmmo);
bool NetIsValidUpgradeModel(int iModel);

// matrix <-> quaternion with sa-mp's conventions (w, x, y, z)
void NetQuatFromMatrix(const CMatrix &mat, NetQuaternion *q);
void NetMatrixFromQuat(const NetQuaternion *q, CMatrix *mat);
void NetQuatNormalise(NetQuaternion *q);
// t = 0 gives a, t = 1 gives b
void NetQuatSlerp(NetQuaternion *out, const NetQuaternion *a, const NetQuaternion *b, float t);

// sa-mp's model checks
bool NetIsTrainModel(int iModel);
bool NetIsTrailerModel(int iModel);

// colours: sa-mp sends rgba
inline DWORD NetRGBAtoARGB(DWORD rgba)
{
    return (rgba >> 8) | (rgba << 24);
}

DWORD NetGetTickCount();

// sa-mp's CGame::DisplayGameText: clears the big messages then shows text in style row 0-6
void NetShowGameText(const char *szText, int iTime, int iStyle);

// ApplyAnimation for players and actors; false when refused
bool NetApplyPedAnimation(CPed *pPed, const char *szLib, const char *szName, float fDelta, bool bLoop, bool bLockX,
                          bool bLockY, bool bFreeze, int iTime);

// scripted camera: interpolation and AttachCameraToObject
void NetCameraStop();
void NetCameraRestore();
void NetCameraMoveVector(const CVector &vecFrom, const CVector &vecTo, int iTime, int iMode);
void NetCameraTrackVector(const CVector &vecFrom, const CVector &vecTo, int iTime, int iMode);
void NetCameraAttachToObject(WORD wObjectID);
void NetProcessCamera();

// InitGame's per-model vehicle counts (400..611)
void NetSetRequiredVehicleModels(const BYTE byteCounts[212]);

// RemoveBuildingForPlayer: out of the world until the next gmx or disconnect
void NetRemoveBuilding(int iModel, const CVector &vecPos, float fRadius);
void NetRestoreRemovedBuildings();

// sa-mp scales the streaming memory budget by physical memory
unsigned int NetGetStreamingBudget();
