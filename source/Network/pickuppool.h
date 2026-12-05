#pragma once

#include "netgame.h"

#pragma pack(push, 1)
// wire layout of CreatePickup (0.3.7)
struct PICKUP
{
    int32_t iModel;
    int32_t iType;
    float fX;
    float fY;
    float fZ;
};
#pragma pack(pop)
NET_WIRE_SIZE(PICKUP, 20);
NET_WIRE_OFFSET(PICKUP, iModel, 0);
NET_WIRE_OFFSET(PICKUP, iType, 4);
NET_WIRE_OFFSET(PICKUP, fX, 8);
NET_WIRE_OFFSET(PICKUP, fY, 12);
NET_WIRE_OFFSET(PICKUP, fZ, 16);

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
