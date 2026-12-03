#pragma once

#include "../Core/dma.h"
#include "Vehicle.h"
#include "door.h"

class CPed;
class CPtrList;
class CTrain;
class CVector;
// The train model configurations and carriage limit are retained for explicit SA-MP train creation.
#define NUM_TRAIN_CONFIGS 16  // real name unknown
#define MAX_TRAIN_CARRIAGES 16  // real name unknown

// 0x6ac bytes
class CTrain : public CVehicle
{
public:
    // DoorState
    enum
    {
        DOORS_CLOSED,
        DOORS_OPENING,
        DOORS_OPEN,
        DOORS_CLOSING,
    };
    // m_PassengersMode, the steps of a stop at a station
    enum
    {
        EReadyToDisembark,
        EDisembarking,
        EReadyToBoard,
        EBoarding,
        EFinishedBoarding,
    };
    // Reserved to preserve the game/SA-MP train ABI; rail-route tracking is removed.
    UInt16 m_nManualControlReserved0;  // 0x5a0
    float LinearSpeed;  // 0x5a4
    float m_fManualControlReserved1;  // 0x5a8
    float OffsetFromLeader;  // 0x5ac
    float Gas;  // 0x5b0
    float Brake;  // 0x5b4
    struct CTrainFlags
    {
        UInt8 bDoorsReady : 1;
        UInt8 bAtStation : 1;
        UInt8 bPassengersCanBoard : 1;
        UInt8 bEngine : 1;
        UInt8 bCaboose : 1;
        UInt8 bMissionTrain : 1;
        UInt8 bDirection : 1;
        UInt8 bStopForStations : 1;
        UInt8 bDerailed : 1;
        UInt8 bIsForcedToSlowDown : 1;
        UInt8 bHasPassengerCarriages : 1;
    };
    CTrainFlags m_nTrainFlags;  // 0x5b8
    UInt32 m_nManualTrainReserved3;  // 0x5bc
    UInt8 m_nManualControlReserved2;  // 0x5c0
    uint32 m_nDoorTimer;  // 0x5c4
    Int16 DoorState;  // 0x5c8
    uint8 m_PassengersMode;  // 0x5ca
    uint8 m_NumPassengersOnTrain : 4;  // 0x5cb
    uint8 m_NumPassengersToBoard : 4;
    CPed *m_pRandomPedForTrain;  // 0x5cc
    CTrain *pLinkedToForward;  // 0x5d0
    CTrain *pLinkedToBackward;  // 0x5d4
    CDoor Door[MAX_DOORS];  // 0x5d8
    RwFrame *m_aTrainNodes[17];  // 0x668


    void AddPassenger(CPed *pPed);
    void RemovePassenger(CPed *pPed);
    void RemoveRandomPassenger();
    void AddNearbyPedAsRandomPassenger();
    CTrain(int, UInt8);
    // the virtuals are in the order of _ZTV6CTrain: cl puts each overload pair the other way round
    virtual ~CTrain();  // vtable 0
    virtual void SetModelIndex(uint32 index);  // vtable 5
    virtual void ProcessControl();  // vtable 10
    virtual void Teleport(CVector NewCoors, Bool8 bClearOrientation);  // vtable 14
    virtual void PreRender();  // vtable 17
    virtual void Render();  // vtable 18
    virtual void OpenDoor(CPed *pPed, int32 index, eDoors DoorID, float timeRatio,
                          bool bPlaySoundSample);  // vtable 27
    virtual float GetDooorAngleOpenRatio(const eDoors DoorId) const;  // vtable 30
    virtual float GetDooorAngleOpenRatio(uint32 iDoorIndex) const;  // vtable 29
    virtual bool IsRoomForPedToLeaveCar(uint32 nDoor, CVector *pvecCarJackOffset);  // vtable 45
    bool IsInTunnel();
    static void CreateMissionTrain(CVector StartCoors, bool bDirection, UInt32 TrainConfig, CTrain **ppEngine,
                                   CTrain **ppLastCarriage, bool bIsMissionTrain);
    static void RemoveMissionTrains();
    static void ReleaseMissionTrains();
    static void ReleaseOneMissionTrain(CTrain *pEngine);
    static void RemoveOneMissionTrain(CTrain *pEngine);
    static void RemoveAllTrains();
    static void SetTrainSpeed(CTrain *pTrain, float NewSpeed);
    static void SetTrainCruiseSpeed(CTrain *pTrain, float NewSpeed);
    static CTrain *FindCaboose(CTrain *pEngine);
    static CTrain *FindEngine(CTrain *pEngine);
    static CTrain *FindCarriage(CTrain *pEngine, UInt8 CarriageNumber);
    static CTrain *FindNearestTrain(CVector Coors, bool bOnlyEngine);
    static void SetNewTrainPosition(CTrain *pEngine, CVector NewCoors);
    void OpenTrainDoor(float timeRatio);
    // not declared: libGTASA's GetNearestDoor (its train.h:171), which PC has nothing of (#2746, mvt)
    bool FindSideStationIsOn();
};

void MarkSurroundingEntitiesForCollisionWithTrain(CVector CenterPoint, float Size, CEntity *pException,
                                                  bool bOnlyVehicles);
