#pragma once

#include "netgame.h"

class CVehicle;
class CEntity;

#pragma pack(push, 1)
// wire layout of WorldVehicleAdd (0.3.7): 40 byte record and 23 bytes of tuning
struct NEW_VEHICLE
{
    uint16_t VehicleId;
    int32_t iVehicleType;
    CVector vecPos;
    float fRotation;
    int8_t aColor1;  // signed on every target, -1 is random
    int8_t aColor2;
    float fHealth;
    uint8_t byteInterior;
    uint32_t dwDoorDamageStatus;
    uint32_t dwPanelDamageStatus;
    uint8_t byteLightDamageStatus;
    uint8_t byteTireDamageStatus;
    uint8_t byteAddSiren;
    uint8_t byteModSlots[14];
    uint8_t bytePaintjob;
    int32_t cColor1;
    int32_t cColor2;
};
#pragma pack(pop)
NET_WIRE_SIZE(NEW_VEHICLE, 63);
NET_WIRE_OFFSET(NEW_VEHICLE, VehicleId, 0);
NET_WIRE_OFFSET(NEW_VEHICLE, iVehicleType, 2);
NET_WIRE_OFFSET(NEW_VEHICLE, vecPos, 6);
NET_WIRE_OFFSET(NEW_VEHICLE, fRotation, 18);
NET_WIRE_OFFSET(NEW_VEHICLE, aColor1, 22);
NET_WIRE_OFFSET(NEW_VEHICLE, aColor2, 23);
NET_WIRE_OFFSET(NEW_VEHICLE, fHealth, 24);
NET_WIRE_OFFSET(NEW_VEHICLE, byteInterior, 28);
NET_WIRE_OFFSET(NEW_VEHICLE, dwDoorDamageStatus, 29);
NET_WIRE_OFFSET(NEW_VEHICLE, dwPanelDamageStatus, 33);
NET_WIRE_OFFSET(NEW_VEHICLE, byteLightDamageStatus, 37);
NET_WIRE_OFFSET(NEW_VEHICLE, byteTireDamageStatus, 38);
NET_WIRE_OFFSET(NEW_VEHICLE, byteAddSiren, 39);
NET_WIRE_OFFSET(NEW_VEHICLE, byteModSlots, 40);  // the 40 byte record ends here, the 23 tuning bytes follow
NET_WIRE_OFFSET(NEW_VEHICLE, bytePaintjob, 54);
NET_WIRE_OFFSET(NEW_VEHICLE, cColor1, 55);
NET_WIRE_OFFSET(NEW_VEHICLE, cColor2, 59);

// sa-mp side state for one networked vehicle (what sa-mp's CVehicle wrapper held)
struct NetVehicle
{
    CVehicle *pVehicle;
    WORD wTrailerID;
    bool bLocked;          // doors locked for us (SetVehicleParamsForPlayer)
    BYTE byteObjective;    // objective arrow requested
    int iObjectiveMarker;  // radar blip handle for the objective
    int iMarker;           // vehicle blip handle
    bool bHasBeenDriven;
    DWORD dwLastDrivenTime;
    BYTE byteColor1, byteColor2;
    bool bColorChanged;
    bool bInModShop;  // the colours aren't forced while the driver is in a mod shop
    bool bSiren;
    char szNumberPlate[33];
    int iInterior;
    DWORD dwLastUnoccupiedSync;
    WORD wUnoccupiedSyncer;  // player id that last synced it while empty
    bool bLocalUnoccupiedSync, bRemoteUnoccupiedSync;
    bool bEngineOn;
    bool bLightsOn;
    int iEngineState;  // -1 auto, 0 off, 1 on (SetVehicleParamsEx)
    int iLightsState;  // -1 auto, 0 off, 1 on
    DWORD dwWastedTick;
};

class CNetVehiclePool
{
public:
    CNetVehiclePool();
    ~CNetVehiclePool();

    void Process();

    bool New(NEW_VEHICLE *pNewVehicle);
    bool Delete(WORD VehicleID);

    CVehicle *GetAt(WORD VehicleID) { return VehicleID < MAX_VEHICLES && m_bVehicleSlotState[VehicleID] ? m_Vehicles[VehicleID].pVehicle : nullptr; }
    NetVehicle *GetNetVehicle(WORD VehicleID) { return VehicleID < MAX_VEHICLES && m_bVehicleSlotState[VehicleID] ? &m_Vehicles[VehicleID] : nullptr; }
    bool GetSlotState(WORD VehicleID) { return VehicleID < MAX_VEHICLES && m_bVehicleSlotState[VehicleID]; }
    WORD FindIDFromGtaPtr(CEntity *pGtaVehicle);
    WORD FindNearestToLocalPlayerPed();
    int GetLastVehicleId() { return m_iLastVehicleId; }

    void SetForRespawn(WORD VehicleID);
    void NotifyVehicleDeath(WORD VehicleID);
    void AssignSpecialParams(WORD VehicleID, BYTE byteObjective, BYTE byteDoorsLocked);
    void LinkToInterior(WORD VehicleID, int iInterior);
    void SetNumberPlate(WORD VehicleID, const char *szPlate);
    void SetParamsEx(WORD VehicleID, const BYTE params[16]);
    void SetTires(WORD VehicleID, BYTE byteTires);
    void UpdateDamage(WORD VehicleID, DWORD dwPanels, DWORD dwDoors, BYTE byteLights, BYTE byteTires);

    // vehicles queued while their model streams in
    void ProcessWaitingList();

private:
    void UpdateLastVehicleId();
    bool Create(NEW_VEHICLE *pNew);
    void SendDestroyNotification(WORD VehicleID);
    void ProcessMarkers(WORD VehicleID);
    void ApplyDamage(CVehicle *pVehicle, DWORD dwPanels, DWORD dwDoors, BYTE byteLights, BYTE byteTires);
    void ApplyTires(CVehicle *pVehicle, BYTE byteTires);
    CVehicle *m_pLastTrain;  // cursor for carriages 569/570

    NetVehicle m_Vehicles[MAX_VEHICLES];
    bool m_bVehicleSlotState[MAX_VEHICLES];
    bool m_bIsActive[MAX_VEHICLES];
    bool m_bIsWasted[MAX_VEHICLES];
    int m_iLastVehicleId;

    NEW_VEHICLE m_WaitingList[100];
    bool m_bWaitingSlot[100];
};
