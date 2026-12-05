#pragma once

#include "netgame.h"

class CVehicle;
class CEntity;

#pragma pack(push, 1)
// wire layout of WorldVehicleAdd (0.3.7): 40 byte record and 23 bytes of tuning
struct NEW_VEHICLE
{
    WORD VehicleId;
    int iVehicleType;
    CVector vecPos;
    float fRotation;
    char aColor1;
    char aColor2;
    float fHealth;
    BYTE byteInterior;
    DWORD dwDoorDamageStatus;
    DWORD dwPanelDamageStatus;
    BYTE byteLightDamageStatus;
    BYTE byteTireDamageStatus;
    BYTE byteAddSiren;
    BYTE byteModSlots[14];
    BYTE bytePaintjob;
    int cColor1;
    int cColor2;
};
static_assert(sizeof(NEW_VEHICLE) == 63, "NEW_VEHICLE");
#pragma pack(pop)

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
    bool bSiren;
    char szNumberPlate[33];
    int iInterior;
    DWORD dwLastUnoccupiedSync;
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
