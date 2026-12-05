#include "pickuppool.h"
#include "nethooks.h"
#include "netutil.h"
#include "../Control/pickups.h"

#define PICKUP_WEAPON_TYPE 4    // PICKUP_ONCE_TIMEOUT, what sa-mp gives dropped weapons
#define PICKUP_NOTIFY_COOLDOWN 15
#define PICKUP_VEHICLE_TYPE 14  // PICKUP_FLOATINGPACKAGE_FLOATING, sa-mp's vehicle only pickup

CPickupPool::CPickupPool()
{
    m_iPickupCount = 0;
    for (int i = 0; i < MAX_PICKUPS; i++)
    {
        m_dwHnd[i] = 0;
        m_iTimer[i] = 0;
        m_droppedWeapon[i].bDroppedWeapon = false;
        m_droppedWeapon[i].fromPlayer = INVALID_PLAYER_ID;
    }
    memset(m_Pickups, 0, sizeof(m_Pickups));
}

CPickupPool::~CPickupPool()
{
    for (int i = 0; i < MAX_PICKUPS; i++)
        Destroy(i);
}

void CPickupPool::New(PICKUP *pPickup, int iPickup)
{
    if (iPickup < 0 || iPickup >= MAX_PICKUPS || !pPickup)
        return;
    if (m_dwHnd[iPickup])
        Destroy(iPickup);
    if (!NetLoadModel(pPickup->iModel))
        return;

    // COMMAND_CREATE_PICKUP
    memcpy(&m_Pickups[iPickup], pPickup, sizeof(PICKUP));
    m_dwHnd[iPickup] = CPickups::GenerateNewOne(CVector(pPickup->fX, pPickup->fY, pPickup->fZ), pPickup->iModel,
                                                (UInt8)pPickup->iType, 0, 0, false, NULL);
    m_iTimer[iPickup] = 0;
    m_droppedWeapon[iPickup].bDroppedWeapon = false;
    m_droppedWeapon[iPickup].fromPlayer = INVALID_PLAYER_ID;
    m_iPickupCount++;
}

void CPickupPool::Destroy(int iPickup)
{
    if (iPickup < 0 || iPickup >= MAX_PICKUPS || !m_dwHnd[iPickup])
        return;
    // COMMAND_REMOVE_PICKUP
    CPickups::RemovePickUp(m_dwHnd[iPickup]);
    m_dwHnd[iPickup] = 0;
    m_iTimer[iPickup] = 0;
    m_droppedWeapon[iPickup].bDroppedWeapon = false;
    m_droppedWeapon[iPickup].fromPlayer = INVALID_PLAYER_ID;
    m_iPickupCount--;
}

void CPickupPool::NewWeaponPickup(int iModel, float fX, float fY, float fZ, int iAmmo, WORD wFromPlayer)
{
    // dropped weapons use free slots from the top down, server ids grow from 0
    for (int i = MAX_PICKUPS - 1; i >= 0; i--)
    {
        if (m_dwHnd[i])
            continue;
        if (!NetLoadModel(iModel))
            return;
        // COMMAND_CREATE_PICKUP_WITH_AMMO
        m_dwHnd[i] = CPickups::GenerateNewOne(CVector(fX, fY, fZ), iModel, PICKUP_WEAPON_TYPE, iAmmo, 0, false, NULL);
        m_Pickups[i].iModel = iModel;
        m_Pickups[i].iType = PICKUP_WEAPON_TYPE;
        m_Pickups[i].fX = fX;
        m_Pickups[i].fY = fY;
        m_Pickups[i].fZ = fZ;
        m_iTimer[i] = 0;
        m_droppedWeapon[i].bDroppedWeapon = true;
        m_droppedWeapon[i].fromPlayer = wFromPlayer;
        m_iPickupCount++;
        return;
    }
}

void CPickupPool::DestroyDropped(WORD wFromPlayer)
{
    for (int i = 0; i < MAX_PICKUPS; i++)
        if (m_dwHnd[i] && m_droppedWeapon[i].bDroppedWeapon && m_droppedWeapon[i].fromPlayer == wFromPlayer)
            Destroy(i);
}

int CPickupPool::GetNumberFromEnginePickupIndex(int iEnginePickupIndex)
{
    for (int i = 0; i < MAX_PICKUPS; i++)
        if (m_dwHnd[i] && CPickups::GetActualPickupIndex(m_dwHnd[i]) == iEnginePickupIndex)
            return i;
    return -1;
}

void CPickupPool::SendNotification(int iPickup)
{
    if (m_iTimer[iPickup] > 0)
        return;
    m_iTimer[iPickup] = PICKUP_NOTIFY_COOLDOWN;

    RakNet::BitStream bs;
    if (m_droppedWeapon[iPickup].bDroppedWeapon)
    {
        bs.Write(m_droppedWeapon[iPickup].fromPlayer);
        pNetGame->GetRakClient()->RPC(&RPC_PickedUpWeapon, &bs, HIGH_PRIORITY, RELIABLE_SEQUENCED, 0, false);
    }
    else
    {
        bs.Write(iPickup);
        // sa-mp's on foot path is ordered, only Process's vehicle pickup path is sequenced
        pNetGame->GetRakClient()->RPC(&RPC_PickedUpPickup, &bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0, false);
    }
}

void CPickupPool::PickedUp(int iEnginePickupIndex)
{
    int iPickup = GetNumberFromEnginePickupIndex(iEnginePickupIndex);
    if (iPickup < 0)
        return;
    // weapon drops are reported by Process once the engine removes them
    if (m_droppedWeapon[iPickup].bDroppedWeapon)
        return;
    SendNotification(iPickup);
}

void CPickupPool::Process()
{
    for (int i = 0; i < MAX_PICKUPS; i++)
    {
        if (!m_dwHnd[i])
            continue;
        // type 14 is collected from vehicles, which never reaches the on foot hook
        if (!m_droppedWeapon[i].bDroppedWeapon && m_Pickups[i].iType == PICKUP_VEHICLE_TYPE)
        {
            // COMMAND_HAS_PICKUP_BEEN_COLLECTED, no cooldown on this path
            if (CPickups::IsPickUpPickedUp(m_dwHnd[i]))
            {
                RakNet::BitStream bs;
                bs.Write(i);
                pNetGame->GetRakClient()->RPC(&RPC_PickedUpPickup, &bs, HIGH_PRIORITY, RELIABLE_SEQUENCED, 0, false);
            }
            continue;
        }
        if (m_iTimer[i] > 0)
            m_iTimer[i]--;
        // COMMAND_HAS_PICKUP_BEEN_COLLECTED
        if (m_droppedWeapon[i].bDroppedWeapon && CPickups::IsPickUpPickedUp(m_dwHnd[i]))
        {
            SendNotification(i);
            m_dwHnd[i] = 0;
            m_droppedWeapon[i].bDroppedWeapon = false;
            m_iPickupCount--;
        }
    }
}

void NetHook_PickupCollected(int iIndex)
{
    if (pNetGame && pNetGame->GetPickupPool())
        pNetGame->GetPickupPool()->PickedUp(iIndex);
}
