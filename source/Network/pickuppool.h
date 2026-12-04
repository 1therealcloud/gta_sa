#pragma once

#include "netgame.h"

#pragma pack(push, 1)
// wire layout of CreatePickup (0.3.7)
struct PICKUP
{
    int iModel;
    int iType;
    float fX;
    float fY;
    float fZ;
};
static_assert(sizeof(PICKUP) == 20, "PICKUP");
#pragma pack(pop)

struct DROPPED_WEAPON
{
    bool bDroppedWeapon;
    WORD fromPlayer;
};

class CPickupPool
{
public:
    CPickupPool();
    ~CPickupPool();

    void Process();

    void New(PICKUP *pPickup, int iPickup);
    void Destroy(int iPickup);
    void NewWeaponPickup(int iModel, float fX, float fY, float fZ, int iAmmo, WORD wFromPlayer);
    void DestroyDropped(WORD wFromPlayer);

    // engine notification, CPickups slot index that the local player collected
    void PickedUp(int iEnginePickupIndex);

private:
    int GetNumberFromEnginePickupIndex(int iEnginePickupIndex);
    void SendNotification(int iPickup);

    int m_iPickupCount;
    int m_dwHnd[MAX_PICKUPS];     // engine pickup handles, 0 when unused
    int m_iTimer[MAX_PICKUPS];    // pickup tick of the last collection, throttles notifications
    DROPPED_WEAPON m_droppedWeapon[MAX_PICKUPS];
    PICKUP m_Pickups[MAX_PICKUPS];
};
