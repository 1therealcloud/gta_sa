// Camera.h first, for MIN_HORIZONTAL_ACCEL's place among the header constants (c3804c)
#include "../Core/Camera.h"
#include <new>
#include "../Core/ModelIds.h"
// Camera.h ahead of handlingMgr.h (train.h's): the original's .rdata has MAX_HORIZ_MOUSE_ACCEL ahead of 3.6f and 50.0f
// (872358), and its initialisers have MIN_HORIZONTAL_ACCEL's first (854410). The rest is Android's order (Android
// train.cpp:6-52), Android's Planes.h, CustomBuildingDNPipeline.h, Ped.h, PedType.h and TaskTypes.h included, then
// the PC-only headers. AddNearbyPedAsRandomPassenger (6f8170) has a tie in its frame (k and pool, 4 bytes and 3
// references each) that goes the other way at one count in 64 of the symbols ahead of
// CEntitySeekPosCalculatorXYOffset's vtable (docs/symptoms/2026-11-13-0710-a-frame-tie-*): in this order that's 13 more
// (crU's cwprobe on main 85dc4753c after #3777: it keeps from 31 fewer to 12 more; 18 more after #3698's include order,
// 2 more with the order before it); if a header change lands on the bad count, forward declarations here move it off
// (#1204)
#include "train.h"
#include "handlingMgr.h"
#include "Heli.h"
#include "Planes.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Renderer/HierarchyIds.h"
#include "../Collision/ColPoint.h"
#include "../Collision/ColTriangle.h"
#include "../Core/Debug.h"
#include "../Core/General.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Core/FileMgr.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/ClumpModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Core/ModelIndices.h"
#include "../Core/Pools.h"
#include "../Core/Stats.h"
#include "../Core/player.h"
#include "../Core/zones.h"
#include "../Control/gamelogic.h"
#include "../Pipes/MBR/CustomBuildingDNPipeline.h"
#include "../Renderer/Streaming.h"
#include "../Renderer/weather.h"
#include "../Renderer/zonecull.h"
#include "../Core/Pad.h"
#include "../Control/carctrl.h"
#include "Floater.h"
#include "../Event/EventGroup.h"
#include "../Event/Events.h"
#include "../Peds/Ped.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/population.h"
#include "../Task/TaskBasic.h"
#include "../Task/TaskCar.h"
#include "../Task/TaskCarUtils.h"
#include "../Task/TaskSeekEntity.h"
#include "../Peds/PedGroup.h"
#include "../Peds/PedType.h"
#include "../Peds/copped.h"
#include "../Task/TaskTypes.h"
#include <stdio.h>
#include <string.h>
#include "../Core/PtrList.h"
#include "../Collision/ColModel.h"
#include "../Maths/matrix.h"
#include "../Control/replay.h"

// gbModelViewer
#include "../FrontEnd/Frontend.h"


void TrainHitStuff(CPtrList &list, CEntity *pException);


// The DWARF's file-scope constant (train.cpp:2053): peds farther than 25 m don't board
const float fMaxBoardingDistanceSqr = 625.0f;

// Each explicit train configuration is zero-terminated; MODEL_STREAK uses MODEL_STREAKC carriages and MODEL_FREIGHT
// uses MODEL_FREIFLAT carriages.
static Int32 TrainConfigs[NUM_TRAIN_CONFIGS][MAX_TRAIN_CARRIAGES] = {
    {MODEL_FREIGHT, MODEL_FREIFLAT, MODEL_FREIFLAT, MODEL_FREIFLAT, MODEL_FREIFLAT},
    {MODEL_STREAK, MODEL_STREAKC, MODEL_STREAKC},
    {MODEL_STREAK, MODEL_STREAKC, MODEL_STREAKC},
    {MODEL_FREIGHT, MODEL_FREIFLAT, MODEL_FREIFLAT, MODEL_FREIFLAT},
    {MODEL_STREAK, MODEL_STREAKC, MODEL_STREAKC},
    {MODEL_STREAK, MODEL_STREAKC, MODEL_STREAKC, MODEL_STREAKC},
    {MODEL_FREIGHT, MODEL_FREIFLAT, MODEL_FREIFLAT},
    {MODEL_STREAK, MODEL_STREAKC, MODEL_STREAKC},
    {MODEL_TRAM, MODEL_TRAM},
    {MODEL_TRAM},
    {MODEL_FREIGHT, MODEL_FREIFLAT},
    {MODEL_STREAK, MODEL_STREAKC, MODEL_STREAKC},
    {MODEL_FREIGHT, MODEL_FREIFLAT, MODEL_FREIFLAT, MODEL_FREIFLAT, MODEL_FREIGHT},
    {MODEL_FREIGHT, MODEL_FREIFLAT, MODEL_FREIFLAT, MODEL_FREIFLAT, MODEL_FREIFLAT, MODEL_FREIFLAT},
    {MODEL_TRAM},
    {MODEL_STREAK},
};

CTrain::CTrain(int nModelIndex, UInt8 CreatedBy)
    : CVehicle(CreatedBy)
{
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(nModelIndex);

    m_vehicleType = VEHICLE_TYPE_TRAIN;
    m_baseVehicleType = VEHICLE_TYPE_TRAIN;

    int32 nHandlingIndex = pModelInfo->GetHandlingId();

    pHandling = mod_HandlingManager.GetPointer(nHandlingIndex);

    hFlagsLocal = pHandling->hFlags;

    SetModelIndex(nModelIndex);

    if (GetModelIndex() == MODEL_STREAKC)
    {
        Door[FRONT_LEFT_DOOR].Init(1.25f, 0.25f, DOOR_DIRN_NEG_Y, DOOR_AXIS_Z, DOOR_FLAG_LATCHES);
        Door[FRONT_RIGHT_DOOR].Init(1.25f, 0.25f, DOOR_DIRN_NEG_Y, DOOR_AXIS_Z, DOOR_FLAG_LATCHES);
    }
    else
    {
        Door[FRONT_LEFT_DOOR].Init(-PI * 0.4f, 0.0f, DOOR_DIRN_NEG_Y, DOOR_AXIS_Z, DOOR_FLAG_LATCHES);
        Door[FRONT_RIGHT_DOOR].Init(PI * 0.4f, 0.0f, DOOR_DIRN_NEG_Y, DOOR_AXIS_Z, DOOR_FLAG_LATCHES);
    }

    m_nTrainFlags.bDoorsReady = true;
    m_nTrainFlags.bAtStation = false;
    m_nTrainFlags.bPassengersCanBoard = false;
    m_nTrainFlags.bMissionTrain = false;
    m_nTrainFlags.bStopForStations = true;
    m_nTrainFlags.bDerailed = false;
    m_nTrainFlags.bIsForcedToSlowDown = true;
    m_nTrainFlags.bHasPassengerCarriages = false;

    m_PassengersMode = EReadyToDisembark;
    m_NumPassengersOnTrain = CGeneral::GetRandomNumber() & 3;
    m_NumPassengersToBoard = (CGeneral::GetRandomNumber() & 3) + 1;
    m_pRandomPedForTrain = NULL;

    m_nMaxPassengers = 5;
    m_nDoorTimer = CTimer::GetTimeInMilliseconds();
    DoorState = DOORS_CLOSED;
    LinearSpeed = 0.0f;
    SetUsesCollision(true);
    m_nPhysicalFlags.bDontProcessCollisionOurSelves = true;

    pModelInfo->ChooseVehicleColour(m_colour1, m_colour2, m_colour3, m_colour4, 1);

    m_fMass = pHandling->fMass;
    m_fTurnMass = pHandling->fTurnMass;
    m_vecCOM = pHandling->CentreOfMass;
    m_fElasticity = 0.05f;
    m_fBuoyancyConstant = pHandling->fBuoyancyConstant;

    if (pHandling->fDragCoeff > 0.01f)
        m_fAirResistance = pHandling->fDragCoeff / GAME_AIR_RESISTANCE_MASS * 0.5f;
    else
        m_fAirResistance = pHandling->fDragCoeff;

    m_nPhysicalFlags.bInfiniteMass = true;
    m_nPhysicalFlags.bInfiniteMassFixed = false;

    m_nFlags.bTunnelTransition = true;

    pLinkedToForward = NULL;
    pLinkedToBackward = NULL;

    SetStatus(STATUS_TRAIN_MOVING);
    AutoPilot.CruiseSpeed = AutoPilot.ActualSpeed = 0;

    m_VehicleAudioEntity.Initialise(this);
}

CTrain::~CTrain()
{
    m_VehicleAudioEntity.Terminate();
}

void CTrain::SetModelIndex(uint32 index)
{
    CVehicle::SetModelIndex(index);

    CVehicleModelInfo *pModelInfo;

    for (int32 i = 0; i < MAX_TRAIN_NODES; i++)
        m_aTrainNodes[i] = NULL;
    CClumpModelInfo::FillFrameArray((RpClump *)m_pRwObject, m_aTrainNodes);
}

bool CTrain::IsInTunnel()
{
    // declared in this order, not the DWARF's listing order (docs/decompiling.md §4.11)
    CColPoint TestColPoint;
    CEntity *TestEntity;

    if (CWorld::ProcessVerticalLine(GetPosition(), GetPosition().z + 100.0f, TestColPoint, TestEntity, true, false, false,
                                    false, false, false, NULL))
        return true;
    return false;
}

void CTrain::PreRender()
{
    CVehicle::PreRender();

    if (m_nTrainFlags.bEngine)
    {
        if (GetModelIndex() == MODEL_TRAM)
            DoVehicleLights(GetMatrix(), 5);
        else
            DoVehicleLights(GetMatrix(), 37);
    }
    else if (m_nTrainFlags.bCaboose)
        DoVehicleLights(GetMatrix(), 21);
}

void CTrain::Render()
{
    CVehicle::Render();
}

float CTrain::GetDooorAngleOpenRatio(uint32 iDoorIndex) const
{
    float f = 0.0f;

    switch (iDoorIndex)
    {
    case CAR_DOOR_LF:
        f = GetDooorAngleOpenRatio(FRONT_LEFT_DOOR);
        break;
    case CAR_DOOR_RF:
        f = GetDooorAngleOpenRatio(FRONT_RIGHT_DOOR);
        break;
    case CAR_DOOR_LR:
        f = GetDooorAngleOpenRatio(REAR_LEFT_DOOR);
        break;
    case CAR_DOOR_RR:
        f = GetDooorAngleOpenRatio(REAR_RIGHT_DOOR);
        break;
    case 18:
        f = 0.0f;
        break;
    }
    return f;
}

float CTrain::GetDooorAngleOpenRatio(const eDoors DoorId) const
{
    return Door[DoorId].GetAngleOpenRatio();
}

void CTrain::OpenDoor(CPed *pPed, int32 index, eDoors DoorID, float timeRatio, bool bPlaySoundSample)
{
    if (DoorID != FRONT_LEFT_DOOR && DoorID != FRONT_RIGHT_DOOR)
        return;

    if (DoorID == FRONT_LEFT_DOOR)
        index = TRAIN_DOORLHS;
    else
        index = TRAIN_DOORRHS;

    if (m_aTrainNodes[index] == NULL)
        return;

    CMatrix matrix(RwFrameGetMatrix(m_aTrainNodes[index]), false);
    CVector posn = matrix.GetTranslate();
    float orien[3] = {0.0f, 0.0f, 0.0f};
    bool bClosedAtStart = false;

    if (Door[DoorID].IsClosed())
    {
        RwFrameForAllObjects(m_aTrainNodes[index], CVehicleModelInfo::ClearAtomicFlagCB,
                             (void *)VEHICLE_ATOMIC_DONTCULL);
        bClosedAtStart = true;
    }

    Door[DoorID].Open(timeRatio);

    if (bClosedAtStart)
    {
        if (Door[DoorID].RetDoorAngle() != Door[DoorID].RetAngleWhenClosed())
        {
            RwFrameForAllObjects(m_aTrainNodes[index], CVehicleModelInfo::SetAtomicFlagCB,
                                 (void *)VEHICLE_ATOMIC_DONTCULL);
            if (pPed)
            {
                CEventSoundQuiet eventFootstepNoise(pPed, 60.0f, -1, CVector(0.0f, 0.0f, 0.0f));
                GetEventGlobalGroup()->Add(eventFootstepNoise, false);
            }
        }
    }
    else if (timeRatio == 0.0f && pPed)
    {
        CEventSoundQuiet eventFootstepNoise(pPed, 120.0f, -1, CVector(0.0f, 0.0f, 0.0f));
        GetEventGlobalGroup()->Add(eventFootstepNoise, false);
    }

    if (GetModelIndex() != MODEL_STREAKC)
    {
        orien[Door[DoorID].m_nAxis] = Door[DoorID].RetDoorAngle();
        matrix.SetRotate(orien[0], orien[1], orien[2]);
        matrix.Translate(posn);
        matrix.UpdateRW();
    }
    else
    {
        posn.y = Door[DoorID].RetAngleWhenClosed() +
                 timeRatio * (Door[DoorID].RetAngleWhenOpen() - Door[DoorID].RetAngleWhenClosed());
        matrix.SetTranslate(posn);
        matrix.UpdateRW();
    }
}

void MarkSurroundingEntitiesForCollisionWithTrain(CVector CenterPoint, float Size, CEntity *pException,
                                                  bool bOnlyVehicles)
{
    float MinX, MaxX, MinY, MaxY;
    Int32 nTop, nRight, nBottom, nLeft;
    Int32 LoopY, LoopX;

    MinX = CenterPoint.x - Size;
    MaxX = CenterPoint.x + Size;
    MinY = CenterPoint.y - Size;
    MaxY = CenterPoint.y + Size;

    nLeft = MAX((Int32)CMaths::Floor(MinX / 50.0f + 60.0f), 0);
    nBottom = MAX((Int32)CMaths::Floor(MinY / 50.0f + 60.0f), 0);
    nRight = MIN((Int32)CMaths::Floor(MaxX / 50.0f + 60.0f), NUM_SECTORS_X - 1);
    nTop = MIN((Int32)CMaths::Floor(MaxY / 50.0f + 60.0f), NUM_SECTORS_Y - 1);

    CWorld::AdvanceCurrentScanCode();

    for (LoopY = nBottom; LoopY <= nTop; LoopY++)
    {
        for (LoopX = nLeft; LoopX <= nRight; LoopX++)
        {
            CRepeatSector &sector = CWorld::GetRepeatSector(LoopX, LoopY);
            TrainHitStuff(sector.GetOverlapVehiclePtrList(), pException);
            if (!bOnlyVehicles)
            {
                TrainHitStuff(sector.GetOverlapPedPtrList(), pException);
                TrainHitStuff(sector.GetOverlapObjectPtrList(), pException);
            }
        }
    }
}

void TrainHitStuff(CPtrList &list, CEntity *pException)
{
    CPhysical *pPhysical;
    CPtrNode *pNode = list.GetHeadPtr();

    while (pNode)
    {
        pPhysical = (CPhysical *)pNode->GetPtr();
        pNode = pNode->GetNextPtr();
        if (pPhysical != pException)
        {
            pPhysical->m_nPhysicalFlags.bTrainForceCol = true;
            if (pPhysical->GetIsTypeObject() && pPhysical->GetIsStatic() &&
                (pPhysical->GetModelIndex() == MI_OBJECTFORMAGNOCRANE1 ||
                 pPhysical->GetModelIndex() == MI_OBJECTFORMAGNOCRANE2 ||
                 pPhysical->GetModelIndex() == MI_OBJECTFORMAGNOCRANE3))
            {
                pPhysical->SetIsStatic(false);
                pPhysical->AddToMovingList();
                pPhysical->m_nNoOfStaticFrames = 0;
            }
        }
    }
}

void CTrain::OpenTrainDoor(float timeRatio)
{
}

void CTrain::AddPassenger(CPed *pPed)
{
}

void CTrain::RemovePassenger(CPed *pPed)
{
}

void CTrain::RemoveRandomPassenger()
{
    if (CReplay::Mode == REPLAY_MODE_PLAYBACK)
        return;

    CPlayerPed *pPlayerPed = FindPlayerPed();

    if (pPlayerPed->m_pMyVehicle == this)
        return;

    CTask *pTaskPlayer = pPlayerPed->GetPedIntelligence()->GetTaskPrimary();
    if (pTaskPlayer && (pTaskPlayer->GetTaskType() == CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER ||
                        pTaskPlayer->GetTaskType() == CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER))
    {
        CTaskComplexEnterCar *pTaskEnterCar = (CTaskComplexEnterCar *)pTaskPlayer;
        if (pTaskEnterCar->GetTargetVehicle() == this)
            return;
    }

    int iSide = FindSideStationIsOn();
    CPlayerPed *player = FindPlayerPed();
    if (player->m_nPedFlags.bInVehicle && player->m_pMyVehicle == this)
    {
        if (iSide == 1)
        {
            if (pDriver == player)
                return;
        }
        else if (iSide == 0)
        {
            if (pDriver != player)
                return;
        }
    }

    if (m_NumPassengersOnTrain == 0)
        return;

    if (m_pRandomPedForTrain)
    {
        if (m_pRandomPedForTrain->m_nPedFlags.bInVehicle)
            return;
        CLEAN_UP_REFERENCE(m_pRandomPedForTrain, (CEntity **)&m_pRandomPedForTrain);
        m_pRandomPedForTrain = NULL;
    }

    int iCarRating = CGeneral::GetRandomNumberInRange(0, 12);
    if (iCarRating == 12)
        iCarRating = 11;
    if ((CGeneral::GetRandomNumber() & 0xFFFF) < 100)
        iCarRating = 25;

    CPed *pPed = CPopulation::AddPedInCar(this, iSide == 0, iCarRating, 0, false, false);
    if (pPed == NULL)
        return;

    pPed->m_nPedFlags.bJustGotOffTrain = true;
    m_NumPassengersOnTrain--;
    m_pRandomPedForTrain = pPed;
    REGISTER_REFERENCE(pPed, (CEntity **)&m_pRandomPedForTrain);

    CTaskComplexLeaveCarAndWander *pTaskLeaveCarAndWander = new CTaskComplexLeaveCarAndWander(this, 0, 0, true);
    CPedIntelligence *pPedAI = pPed->GetPedIntelligence();
    pPedAI->AddTaskPrimary(pTaskLeaveCarAndWander, false);
}

void CTrain::RemoveMissionTrains()
{
    CVehiclePool &VehiclePool = CPools::GetVehiclePool();
    CVehicle *pVeh;
    Int32 i = VehiclePool.GetSize();

    while (i--)
    {
        pVeh = VehiclePool.GetSlot(i);
        if (pVeh && pVeh->GetBaseVehicleType() == VEHICLE_TYPE_TRAIN && pVeh != FindPlayerVehicle())
        {
            if (((CTrain *)pVeh)->m_nTrainFlags.bMissionTrain)
            {
                CWorld::Remove(pVeh);
                delete pVeh;
            }
        }
    }
}

void CTrain::RemoveOneMissionTrain(CTrain *pEngine)
{
    CTrain *pThisCar, *pNextCar;

    if (pEngine == NULL)
        return;

    pThisCar = pEngine;
    while (pThisCar)
    {
        pNextCar = pThisCar->pLinkedToBackward;
        CWorld::Remove(pThisCar);
        delete pThisCar;
        pThisCar = pNextCar;
    }
}

void CTrain::RemoveAllTrains()
{
    CVehiclePool &VehiclePool = CPools::GetVehiclePool();
    CVehicle *pVeh;

    Int32 i = VehiclePool.GetSize();
    while (i--)
    {
        pVeh = VehiclePool.GetSlot(i);

        if (pVeh && pVeh->GetBaseVehicleType() == VEHICLE_TYPE_TRAIN)
        {
            bool bPartOfPlayerTrain = false;

            CTrain *pTrain = (CTrain *)pVeh;
            while (pTrain)
            {
                if (pTrain == FindPlayerVehicle()) bPartOfPlayerTrain = true;
                pTrain = pTrain->pLinkedToForward;
            }
            pTrain = (CTrain *)pVeh;
            while (pTrain)
            {
                if (pTrain == FindPlayerVehicle()) bPartOfPlayerTrain = true;
                pTrain = pTrain->pLinkedToBackward;
            }


            if (!bPartOfPlayerTrain)
            {
                CWorld::Remove(pVeh);
                delete pVeh;
            }
        }
    }
}

void CTrain::ReleaseMissionTrains()
{
    CVehiclePool &VehiclePool = CPools::GetVehiclePool();
    CVehicle *pVeh;
    CTrain *pTrain;
    Int32 i = VehiclePool.GetSize();

    while (i--)
    {
        pVeh = VehiclePool.GetSlot(i);
        if (pVeh && pVeh->GetBaseVehicleType() == VEHICLE_TYPE_TRAIN)
        {
            pTrain = (CTrain *)pVeh;
            if (pTrain != FindPlayerVehicle())
                pTrain->m_nTrainFlags.bMissionTrain = false;
        }
    }
}

void CTrain::ReleaseOneMissionTrain(CTrain *pEngine)
{
    if (pEngine == NULL)
        return;

    while (pEngine)
    {
        pEngine->m_nTrainFlags.bMissionTrain = false;
        pEngine = pEngine->pLinkedToBackward;
    }
}

void CTrain::SetTrainSpeed(CTrain *pTrain, float NewSpeed)
{
    pTrain->LinearSpeed = NewSpeed / 50.0f;
    if (!pTrain->m_nTrainFlags.bDirection)
        pTrain->LinearSpeed = -pTrain->LinearSpeed;
}

void CTrain::SetTrainCruiseSpeed(CTrain *pTrain, float NewSpeed)
{
    pTrain->AutoPilot.CruiseSpeed = NewSpeed;
}

CTrain *CTrain::FindCaboose(CTrain *pEngine)
{
    CTrain *pTrain = pEngine;

    while (pTrain->pLinkedToBackward)
        pTrain = pTrain->pLinkedToBackward;
    return pTrain;
}

CTrain *CTrain::FindEngine(CTrain *pEngine)
{
    CTrain *pTrain = pEngine;

    while (pTrain->pLinkedToForward)
        pTrain = pTrain->pLinkedToForward;
    return pTrain;
}

CTrain *CTrain::FindCarriage(CTrain *pEngine, UInt8 CarriageNumber)
{
    UInt8 CurrentCarriageNumber = 0;
    CTrain *pTrain = pEngine;

    while (CurrentCarriageNumber < CarriageNumber)
    {
        pTrain = pTrain->pLinkedToBackward;
        if (pTrain == NULL)
            return NULL;
        CurrentCarriageNumber++;
    }
    return pTrain;
}

bool CTrain::IsRoomForPedToLeaveCar(uint32 nDoor, CVector *pvecCarJackOffset)
{
    return true;
}


CTrain *CTrain::FindNearestTrain(CVector Coors, bool bOnlyEngine)
{
    CVehiclePool &VehiclePool = CPools::GetVehiclePool();
    CVehicle *pResult = NULL, *pVeh;
    float NearestDist = 10000000.0f;
    Int32 i = VehiclePool.GetSize();

    while (i--)
    {
        pVeh = VehiclePool.GetSlot(i);
        if (pVeh && pVeh->GetBaseVehicleType() == VEHICLE_TYPE_TRAIN)
        {
            float Dist = (pVeh->GetPosition() - Coors).Magnitude2D();
            if (Dist < NearestDist && (!bOnlyEngine || ((CTrain *)pVeh)->m_nTrainFlags.bEngine))
            {
                NearestDist = Dist;
                pResult = pVeh;
            }
        }
    }
    return (CTrain *)pResult;
}

void CTrain::SetNewTrainPosition(CTrain *pEngine, CVector NewCoors)
{
    pEngine->SetPosition(NewCoors);
}

void CTrain::Teleport(CVector NewCoors, Bool8 bClearOrientation)
{
    CWorld::Remove(this);

    SetPosition(NewCoors);
    if (bClearOrientation)
        SetOrientation(0.0f, 0.0f, 0.0f);

    SetMoveSpeed(0.0f, 0.0f, 0.0f);
    m_vecTurnSpeed = CVector(0.0f, 0.0f, 0.0f);

    CWorld::Add(this);
}

bool CTrain::FindSideStationIsOn()
{
    return m_nTrainFlags.bDirection;
}

void CTrain::CreateMissionTrain(CVector StartCoors, bool bDirection, UInt32 TrainConfig, CTrain **ppEngine,
                                CTrain **ppLastCarriage, bool bIsMissionTrain)
{
    Int32 CarriageIndex = 0, *pTrainConfig;
    CTrain *pTrainsToBeAdded[MAX_TRAIN_CARRIAGES];
    UInt32 NumTrainsToBeAdded = 0;
    CTrain *pNewTrain, *pPreviousTrain = NULL;
    pTrainConfig = TrainConfigs[TrainConfig];
    while (pTrainConfig[CarriageIndex])
    {
        pNewTrain = new CTrain(pTrainConfig[CarriageIndex], PERMANENT_VEHICLE);
        pNewTrain->GetMatrix().SetTranslate(0.0f, 0.0f, 0.0f);

        pNewTrain->SetStatus(STATUS_ABANDONED);
        pNewTrain->m_nVehicleFlags.bIsLocked = true;
        pNewTrain->m_nTrainFlags.bMissionTrain = bIsMissionTrain;
        pNewTrain->m_nTrainFlags.bDirection = bDirection;
        if (bIsMissionTrain)
            pNewTrain->m_nTrainFlags.bStopForStations = false;

        if (bIsMissionTrain && !pPreviousTrain)
            pNewTrain->SetPosition(StartCoors);

        if (!pPreviousTrain)
            pNewTrain->OffsetFromLeader = 0.0f;
        else
        {
            if (bDirection)
            {
                float Offset = CModelInfo::GetColModel(pNewTrain->GetModelIndex()).GetBoundBoxMax().y -
                               CModelInfo::GetColModel(pNewTrain->GetModelIndex()).GetBoundBoxMin().y;
                pNewTrain->OffsetFromLeader = -Offset;
            }
            else
            {
                float Offset = CModelInfo::GetColModel(pPreviousTrain->GetModelIndex()).GetBoundBoxMax().y -
                               CModelInfo::GetColModel(pPreviousTrain->GetModelIndex()).GetBoundBoxMin().y;
                pNewTrain->OffsetFromLeader = Offset;
            }

            CMatrix matrix(pPreviousTrain->GetMatrix());
            matrix.SetTranslate(pPreviousTrain->GetPosition() +
                                pPreviousTrain->GetForward() * pNewTrain->OffsetFromLeader);
            pNewTrain->SetMatrix(matrix);
        }

        pTrainsToBeAdded[NumTrainsToBeAdded++] = pNewTrain;

        if (pPreviousTrain == NULL)
        {
            pNewTrain->m_nTrainFlags.bEngine = true;
            if (ppEngine)
                *ppEngine = pNewTrain;
        }
        else
        {
            pNewTrain->m_nTrainFlags.bEngine = false;
            pNewTrain->m_nVehicleFlags.bHasBeenOwnedByPlayer = true;
            pPreviousTrain->m_nTrainFlags.bCaboose = false;
        }
        pNewTrain->m_nTrainFlags.bCaboose = true;
        if (ppLastCarriage)
            *ppLastCarriage = pNewTrain;

        pNewTrain->pLinkedToForward = pPreviousTrain;
        if (pPreviousTrain)
            pPreviousTrain->RegisterReference((CEntity **)&pNewTrain->pLinkedToForward);
        pNewTrain->pLinkedToBackward = NULL;

        if (pPreviousTrain)
        {
            pPreviousTrain->pLinkedToBackward = pNewTrain;
            REGISTER_REFERENCE(pNewTrain, (CEntity **)&pPreviousTrain->pLinkedToBackward);
        }

        pNewTrain->ProcessControl();
        pPreviousTrain = pNewTrain;
        CarriageIndex++;
    }

    for (Int32 C = NumTrainsToBeAdded - 1; C >= 0; C--)
    {
        CWorld::Remove(pTrainsToBeAdded[C]);
        CWorld::Add(pTrainsToBeAdded[C]);
    }

    if ((*ppEngine)->GetModelIndex() != MODEL_TRAM)
    {
        CPopulation::AddPedInCar(*ppEngine, true, -1, 0, false, false);
        if (*ppEngine && (*ppEngine)->pDriver)
            (*ppEngine)->pDriver->GetPedIntelligence()->SetPedDecisionMakerType(
                CDecisionMakerTypes::DECISION_MAKER_PED_EMPTY);
    }

    bool bPassenger = false;
    CTrain *pHead = *ppEngine;
    while (pHead)
    {
        if (pHead->GetModelIndex() == MODEL_STREAK)
        {
            bPassenger = true;
            break;
        }
        pHead = pHead->pLinkedToBackward;
    }
    for (pHead = *ppEngine; pHead; pHead = pHead->pLinkedToBackward)
        pHead->m_nTrainFlags.bHasPassengerCarriages = bPassenger;
}

void CTrain::AddNearbyPedAsRandomPassenger()
{
    CPlayerPed *pPlayerPed = FindPlayerPed();

    if (pPlayerPed->m_pMyVehicle == this)
        return;

    CTask *pTaskPlayer = pPlayerPed->GetPedIntelligence()->GetTaskPrimary();
    if (pTaskPlayer && (pTaskPlayer->GetTaskType() == CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER ||
                        pTaskPlayer->GetTaskType() == CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER))
    {
        CTaskComplexEnterCar *pTaskEnterCar = (CTaskComplexEnterCar *)pTaskPlayer;
        if (pTaskEnterCar->GetTargetVehicle() == this)
            return;
    }

    int iSide = FindSideStationIsOn();

    if (m_NumPassengersOnTrain == m_NumPassengersToBoard)
        return;

    if (m_pRandomPedForTrain)
    {
        if ((!m_pRandomPedForTrain->m_nPedFlags.bJustGotOffTrain && !m_pRandomPedForTrain->m_nPedFlags.bInVehicle) ||
            (m_pRandomPedForTrain->m_nPedFlags.bJustGotOffTrain && m_pRandomPedForTrain->m_nPedFlags.bInVehicle))
            return;
        if (m_pRandomPedForTrain->GetPedIntelligence()->FindTaskByType(CTaskTypes::TASK_COMPLEX_LEAVE_CAR_AND_WANDER))
            return;

        CLEAR_REFERENCE(m_pRandomPedForTrain);
        if (!m_pRandomPedForTrain->m_nPedFlags.bJustGotOffTrain && m_pRandomPedForTrain->m_nPedFlags.bInVehicle &&
            m_pRandomPedForTrain->m_pMyVehicle == this)
            CPopulation::RemovePed(m_pRandomPedForTrain);
        m_pRandomPedForTrain = NULL;
    }

    float fRightPlaneDist = -DotProduct(GetPosition(), GetMatrix().GetRight());

    CPed *pClosestFreePed = NULL;
    float fClosestDistSqr = 999999.0f;
    CVector vDiff;
    CPedPool &pool = CPools::GetPedPool();
    int32 k = pool.GetSize();

    while (k--)
    {
        CPed *pPed = pool.GetSlot(k);
        if (pPed == NULL || pPed->GetCharCreatedBy() != RANDOM_CHAR || CPedGroups::GetPedsGroup(pPed) ||
            pPed->GetPlayerData())
            continue;
        if (pPed->GetPedType() == PEDTYPE_COP)
            continue;
        if (pPed->m_nPedFlags.bInVehicle || pPed->m_nPedFlags.bJustGotOffTrain)
            continue;
        if (pPed->GetPedState() == PED_DIE || pPed->GetPedState() == PED_DEAD ||
            pPed->GetPedState() == PED_DIE_BY_STEALTH)
            continue;
        CTaskComplexEnterCarAsPassenger *pTask =
            (CTaskComplexEnterCarAsPassenger *)pPed->GetPedIntelligence()->FindTaskByType(
                CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER);
        if (pTask)
            continue;

        vDiff = pPed->GetPosition() - GetPosition();
        vDiff.z = 0.0f;
        float fDistSqr = vDiff.MagnitudeSqr();
        if (fDistSqr > fMaxBoardingDistanceSqr)
            continue;

        float fPedDist = DotProduct(pPed->GetPosition(), GetMatrix().GetRight()) + fRightPlaneDist;
        if ((iSide == 0 && fPedDist > 0) || (iSide == 1 && fPedDist < 0))
            continue;

        if (fDistSqr < fClosestDistSqr)
        {
            fClosestDistSqr = fDistSqr;
            pClosestFreePed = pPed;
        }
    }

    // an if around the rest where Android returns early: the block lets iDoor share fRightPlaneDist's stack slot
    if (pClosestFreePed)
    {
        CVector vWorldDoorPos, vLocalDoorPos;
        int iDoor = 0;
        bool ret = CCarEnterExit::GetNearestCarDoor(*pClosestFreePed, *this, vWorldDoorPos, iDoor);
        CMatrix mInvTrainMat;
        Invert(GetMatrix(), mInvTrainMat);
        vLocalDoorPos = mInvTrainMat * vWorldDoorPos;
        if (iSide == 0)
            vLocalDoorPos -= GetMatrix().GetRight();
        else
            vLocalDoorPos += GetMatrix().GetRight();

        TTaskComplexSeekEntityXYOffset *pTaskSeekEntity = new TTaskComplexSeekEntityXYOffset(
            this, 50000, 1000, TTaskComplexSeekEntityXYOffset::ms_fTargetRadius,
            TTaskComplexSeekEntityXYOffset::ms_fSlowDownDistance,
            TTaskComplexSeekEntityXYOffset::ms_fFollowNodeThresholdHeightChange, true, true);
        CEntitySeekPosCalculatorXYOffset seekPosCalculator(vLocalDoorPos);
        pTaskSeekEntity->SetEntitySeekPosCalculator(seekPosCalculator);
        pTaskSeekEntity->SetMaximumMoveState(PEDMOVE_SPRINT);

        CTaskComplexSequence *pTaskSequence = new CTaskComplexSequence();
        pTaskSequence->AddTask(pTaskSeekEntity);
        if (iSide == 0)
        {
            CTaskComplexEnterCarAsDriver *pTaskEnterCar = new CTaskComplexEnterCarAsDriver(this);
            pTaskSequence->AddTask(pTaskEnterCar);
        }
        else
        {
            CTaskComplexEnterCarAsPassenger *pTaskEnterCar = new CTaskComplexEnterCarAsPassenger(this, 0, false);
            pTaskSequence->AddTask(pTaskEnterCar);
        }

        CPedIntelligence *pPedAI = pClosestFreePed->GetPedIntelligence();
        pPedAI->AddTaskPrimary(pTaskSequence, false);

        m_NumPassengersOnTrain++;
        m_pRandomPedForTrain = pClosestFreePed;
        REGISTER_REFERENCE(pClosestFreePed, (CEntity **)&m_pRandomPedForTrain);
    }
}

void CTrain::ProcessControl()
{
    if (gbModelViewer)
        return;

    // SA-MP supplies train transforms and speed; do not simulate rail-node routing or ambient train AI.
#pragma todo("patched by SA-MP: replace track-based train movement with manual network control")
    m_VehicleAudioEntity.Service();

    if (pLinkedToForward)
    {
        CMatrix matrix(pLinkedToForward->GetMatrix());
        matrix.SetTranslate(pLinkedToForward->GetPosition() +
                            pLinkedToForward->GetForward() * OffsetFromLeader);
        SetMatrix(matrix);
        SetMoveSpeed(CVector(0.0f, 0.0f, 0.0f));
        return;
    }

    CPhysical::ProcessControl();
}

