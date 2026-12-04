#include "population.h"
#include "copped.h"
#include "Gangs.h"
#include "Ped.h"
// TaskAttack.h after Ped.h, ahead of PedGroup.h: the original's copies of CTaskComplexKillPedOnFoot's setters
// (610d50, 610d70) come after PedModelInfo.h's CanPedDriveCars (610d30)
#include "../Task/TaskAttack.h"
#include "PedGroup.h"
#include "PopCycle.h"
#include "../Collision/ColPoint.h"
#include "../Collision/Collision.h"
#include "../Animation/AnimManager.h"
#include "../Animation/CutsceneMgr.h"
#include "../Collision/ColStore.h"
#include "../Control/cheat.h"
#include "../Control/darkel.h"
#include "../Control/script.h"
#include "../Control/pathfind.h"
#include "../Core/Camera.h"
#include "../Core/Clock.h"
#include "../Core/Dummy.h"
#include "../Core/Game.h"
#include "../Core/General.h"
#include "../Core/Pools.h"
#include "../Core/Sector.h"
#include "../Core/SurfaceTable.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Core/ModelIndices.h"
#include "../ModelInfo/PedModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Objects/CutsceneObject.h"
#include "../Objects/DummyObject.h"
#include "../Objects/Object.h"
#include "../Renderer/2DEffect.h"
#include "../RwStuff/VisibilityPlugins.h"
#include "../Renderer/Streaming.h"
#include "../Renderer/glass.h"
#include "../Renderer/weather.h"
#include "../Renderer/zonecull.h"
#include "../Task/TaskSecondary.h"
#include "../Task/TaskTypes.h"
#include "../Vehicles/Vehicle.h"
#include "CivilianPed.h"
#include "EmergencyPed.h"
#include "PedAttractor.h"
#include "pedplacement.h"
#include "../Task/TaskBasic.h"
#include "../Task/TaskCarUtils.h"
#include "../Vehicles/Automobile.h"
#include "../Control/carctrl.h"
// for AddToPopulation's beach toys; it was included mid-file, ahead of AddToPopulation at the end
#include "../Vehicles/WaterLevel.h"
#include "../Task/TaskPartner.h"
#include "../Task/TaskSeekEntity.h"
#include "../Control/gamelogic.h"
#include "../Weapons/WeaponInfo.h"
#include "PedIntelligence.h"
#include "../Event/Events.h"
#include "../Task/TaskGoTo.h"
#include <float.h>
#include "PlayerPed.h"
#include <string.h>
#include "../Core/ModelIds.h"

// Android's strcasecmp calls, by the CRT's own name: General.h's strcasecmp is the old name, which only the
// original's files before AnimManager.cpp, its first direct reference, call (#3752)

// The file's .bss (c0e998-c0fd00): the plain globals defined last to first, from m_LoadedBoats to m_PedGroups, then
// the flags and counts with an initialiser in the order they're defined (m_bDontCreateRandomGangMembers to
// CurrentWorldZone, c0fcb2-c0fcc0), the way cl lays out globals with an initialiser after the others
// (docs/symptoms/2026-11-20-1342-*), then the header constants and the three CVectors. These are Android's, with the
// groups' arrays first. Android has no initialisers on them; the `= 0`s stand for what the PC binary shows and neither
// binary can spell out. Android's bZoneChangeHasHappened has no place in it.
UInt16 CPopulation::m_PedGroups[NUM_PED_GROUPS][MAX_PEDS_IN_PED_GROUP];
UInt16 CPopulation::m_CarGroups[NUM_CAR_GROUPS][MAX_CARS_IN_CAR_GROUP];
Int16 CPopulation::m_nNumPedsInGroup[NUM_PED_GROUPS];
Int16 CPopulation::m_nNumCarsInGroup[NUM_CAR_GROUPS];
Int32 CPopulation::ms_nNumCivMale;
Int32 CPopulation::ms_nNumCivFemale;
Int32 CPopulation::ms_nNumCop;
Int32 CPopulation::ms_nNumEmergency;
Int32 CPopulation::ms_nNumGang[NUM_GANGS];
Int32 CPopulation::ms_nNumDealers;
Int32 CPopulation::ms_nTotalCarPassengerPeds;
Int32 CPopulation::ms_nTotalCivPeds;
Int32 CPopulation::ms_nTotalGangPeds;
Int32 CPopulation::ms_nTotalPeds;
Int32 CPopulation::ms_nTotalMissionPeds;
bool CPopulation::m_bIsHospital;
CLoadedCarGroup CPopulation::m_LoadedGangCars[NUM_LOADED_GANG_CAR_GROUPS];
CLoadedCarGroup CPopulation::m_AppropriateLoadedCars;
CLoadedCarGroup CPopulation::m_InAppropriateLoadedCars;
CLoadedCarGroup CPopulation::m_LoadedBoats;
bool CPopulation::m_bDontCreateRandomGangMembers = false;
bool CPopulation::m_bOnlyCreateRandomGangMembers = false;
bool CPopulation::m_bDontCreateRandomCops = false;
bool CPopulation::m_bMoreCarsAndFewerPeds = false;
Int32 CPopulation::NumMiamiViceCops = 0;
Int32 CPopulation::CurrentWorldZone = 0;
CVector CPopulation::RegenerationPoint_a;
CVector CPopulation::RegenerationPoint_b;
CVector CPopulation::RegenerationFront;

// the file's .data (8d2530), Android's
float CPopulation::PedDensityMultiplier = 1.0f;
Int32 CPopulation::m_AllRandomPedsThisType = -1;
Int32 CPopulation::MaxNumberOfPedsInUse = POP_DEFAULT_MAX_PEDS;
UInt32 CPopulation::m_TranslationArray[NUM_POP_PED_GROUPS][POP_WORLD_ZONES] = {
    {0, 1, 2},    {3, 4, 5},    {6, 7, 8},    {9, 9, 9},    {10, 10, 10}, {11, 12, 13}, {14, 15, 16},
    {17, 18, 19}, {20, 21, 22}, {23, 24, 25}, {26, 27, 28}, {29, 29, 29}, {30, 31, 32}, {33, 34, 35},
    {36, 37, 38}, {39, 39, 39}, {40, 40, 40}, {41, 41, 41}, {42, 42, 42}, {43, 43, 43}, {44, 44, 44},
    {45, 45, 45}, {46, 46, 46}, {47, 47, 47}, {48, 48, 48}, {49, 49, 49}, {50, 50, 50}, {51, 51, 51},
    {52, 52, 52}, {53, 53, 53}, {54, 54, 54}, {55, 55, 55}, {56, 56, 56},
};

void CPopulation::Initialise()
{
    ms_nNumCivMale = 0;
    ms_nNumCivFemale = 0;
    ms_nNumCop = 0;
    ms_nNumEmergency = 0;
    for (Int32 C = 0; C < NUM_GANGS; C++)
    {
        ms_nNumGang[C] = 0;
    }
    ms_nTotalCarPassengerPeds = 0;
    ms_nTotalCivPeds = 0;
    ms_nTotalGangPeds = 0;
    ms_nTotalPeds = 0;
    ms_nTotalMissionPeds = 0;

    m_bIsHospital = false;

    PedDensityMultiplier = 1.0f;
    m_AllRandomPedsThisType = -1;
    MaxNumberOfPedsInUse = POP_DEFAULT_MAX_PEDS;
    m_bDontCreateRandomGangMembers = false;
    m_bOnlyCreateRandomGangMembers = false;
    m_bDontCreateRandomCops = false;
    m_bMoreCarsAndFewerPeds = false;

    LoadPedGroups();
    LoadCarGroups();
}

void CPopulation::Shutdown()
{
}

void CPopulation::Update()
{
    switch (CWeather::WeatherRegion)
    {
    case WEATHERREGION_DEFAULT:
    case WEATHERREGION_LA:
    case WEATHERREGION_DESERT:
        CurrentWorldZone = POP_WORLD_ZONE_DEFAULT;
        break;
    case WEATHERREGION_SF:
        CurrentWorldZone = POP_WORLD_ZONE_SF;
        break;
    case WEATHERREGION_VEGAS:
        CurrentWorldZone = POP_WORLD_ZONE_VEGAS;
        break;
    }

    ManagePopulation();
    RemovePedsIfThePoolGetsFull();

    MoveCarsAndPedsOutOfAbandonedZones();
}

float CPopulation::FindDummyDistForModel(Int32 ModelIndex)
{
    if (ModelIndex == MI_SAMSITE || ModelIndex == MI_SAMSITE2)
        return 750.0f;
    return 80.0f;
}
void CPopulation::ManageObject(CObject *pObj, const CVector &vecCentre)
{
    if (pObj->CanBeDeleted())
    {
        CVector vecTargetObject = pObj->GetPosition() - vecCentre;
        float fDistance = vecTargetObject.Magnitude();

        if (pObj->ObjectCreatedBy == TEMP_OBJECT)
        {
            if (pObj->GetModelIndex() == MI_ROADWORKBARRIER1 || pObj->GetModelIndex() == MI_ROADBLOCKFUCKEDCAR1 ||
                pObj->GetModelIndex() == MI_ROADBLOCKFUCKEDCAR2 || pObj->GetModelIndex() == MI_BEACHBALL)
            {
                if (fDistance > 120.0f)
                {
                    CWorld::Remove(pObj);
                    delete pObj;
                }
            }
            else if (pObj->GetModelIndex() >= MI_BEACHTOWEL01 && pObj->GetModelIndex() <= MI_BEACHTOWEL04)
            {
                if (fDistance > 64.5f || (fDistance > 35.0f && !pObj->GetIsOnScreen()))
                {
                    CWorld::Remove(pObj);
                    delete pObj;
                }
            }
            else
            {
                if (fDistance > 54.5f || (fDistance > 25.0f && !pObj->GetIsOnScreen()) ||
                    CTimer::GetTimeInMilliseconds() > pObj->m_nEndOfLifeTime)
                {
                    CWorld::Remove(pObj);
                    delete pObj;
                }
                else if (pObj->GetRwObject())
                {
                    if (RwObjectGetType(pObj->GetRwObject()) == rpCLUMP)
                    {
                        if (pObj->m_nObjectFlags.bFadeOut)
                        {
                            if (CVisibilityPlugins::GetClumpAlpha((RpClump *)pObj->GetRwObject()) == 0 ||
                                !pObj->IsVisible())
                            {
                                CWorld::Remove(pObj);
                                delete pObj;
                            }
                        }
                    }
                }
            }
        }
        else
        {
            float fResetDist;
            if (pObj->GetRelatedDummy())
            {
                CVector vecResetDist = pObj->GetRelatedDummy()->GetPosition() - vecCentre;
                fResetDist = vecResetDist.Magnitude();
            }
            else
            {
                fResetDist = 100000.0f;
            }

            if (fDistance > FindDummyDistForModel(pObj->GetModelIndex()) &&
                fResetDist > FindDummyDistForModel(pObj->GetModelIndex()))
            {
                ConvertToDummyObject(pObj);
            }
        }
    }
}

void CPopulation::ManageDummy(CDummy *pDummy, const CVector &vecCentre)
{
    if (pDummy->IsInCurrentArea() &&
        pDummy->m_nFlags.bIsVisible)
    {
        float fDistance = (pDummy->GetPosition() - vecCentre).Magnitude();

        if (fDistance < FindDummyDistForModel(pDummy->GetModelIndex()))
        {
            ConvertToRealObject((CDummyObject *)pDummy);
        }
    }
}
void CPopulation::ManagePed(CPed *pPed, const CVector &vecCentre)
{
    // the columns at line 560 have a `!` before the call: the body is nested, not an early return
    if (!pPed->IsPlayer())
    {
        if (pPed->CanBeDeleted() && !pPed->m_nPedFlags.bInVehicle &&
            !(pPed->m_pAttachToEntity && pPed->m_pAttachToEntity->GetType() == ENTITY_TYPE_VEHICLE))
        {
            int32 timeSinceDead = CTimer::GetTimeInMilliseconds() - pPed->m_nTimeOfDeath;
            if (pPed->GetPedState() == PED_DEAD &&
                (timeSinceDead > POP_DEAD_PED_FADE_TIME ||
                 ((bool8)CDarkel::FrenzyOnGoing() && timeSinceDead > POP_DEAD_PED_FADE_TIME_FRENZY)))
            {
                pPed->m_nPedFlags.bFadeOut = true;
            }

            if (pPed->m_nPedFlags.bFadeOut && CVisibilityPlugins::GetClumpAlpha((RpClump *)pPed->GetRwObject()) == 0)
            {
                RemovePed(pPed);
            }
            else
            {
                float DiffX = pPed->GetPosition().x - vecCentre.x;
                float DiffY = pPed->GetPosition().y - vecCentre.y;
                float Dist = CMaths::Sqrt(DiffX * DiffX + DiffY * DiffY);
                bool bRemovePed = false;

                {
                    float fDist = pPed->fRemoveRangeMultiplier * Dist;
                    if (pPed->GetPedType() >= PEDTYPE_GANG1 && pPed->GetPedType() <= PEDTYPE_GANG10)
                    {
                        fDist -= POP_GANG_EXTRA_DIST;
                    }
                    else if (pPed->m_nPedFlags.bDeadPedInFrontOfCar && pPed->m_pMyAccidentVehicle)
                    {
                        fDist = 0.0f;
                    }

                    if (fDist >
                        POP_PED_REMOVAL_FAR_DIST * TheCamera.GenerationDistMultiplier * PedCreationDistMultiplier())
                    {
                        bRemovePed = true;
                    }
                    else if (!pPed->m_nPedFlags.bCullExtraFarAway &&
                             fDist > PedCreationDistMultiplier() * TheCamera.GenerationDistMultiplier *
                                         POP_PED_REMOVAL_DIST)
                    {
                        bRemovePed = true;
                    }
                    else if (fDist > POP_PED_REMOVAL_OFFSCREEN_DIST * PedCreationDistMultiplier())
                    {
                        bool bPedIsOnScreen = pPed->GetIsOnScreen();

                        // the time test comes first (the member at column 54, the `&&` at 81, which the on-screen test
                        // takes): written the other way round, jump threading merges this test with line 667's
                        if (CTimer::GetTimeInMilliseconds() > pPed->DontUseSmallerRemovalRange && !bPedIsOnScreen)
                        {
                            // the Looking* tests are a continuation of the same condition (line 663 starts at the
                            // condition's column, 12)
                            if (TheCamera.Cams[TheCamera.ActiveCam].Mode != CCam::MODE_SNIPER &&
                                TheCamera.Cams[TheCamera.ActiveCam].Mode != CCam::MODE_SNIPER_RUNABOUT &&
                                TheCamera.Cams[TheCamera.ActiveCam].Mode != CCam::MODE_CAMERA &&
                                (!TheCamera.Cams[TheCamera.ActiveCam].LookingLeft) &&
                                (!TheCamera.Cams[TheCamera.ActiveCam].LookingRight) &&
                                (!TheCamera.Cams[TheCamera.ActiveCam].LookingBehind))
                            {
                                bRemovePed = true;
                            }
                        }

                        if (bPedIsOnScreen)
                        {
                            if (pPed->GetPedType() == PEDTYPE_COP)
                                pPed->DontUseSmallerRemovalRange =
                                    CTimer::GetTimeInMilliseconds() + POP_COP_ONSCREEN_KEEP_TIME;
                            else
                                pPed->DontUseSmallerRemovalRange =
                                    CTimer::GetTimeInMilliseconds() + POP_PED_ONSCREEN_KEEP_TIME;
                        }
                    }
                    else
                    {
                        if (pPed->GetPedType() == PEDTYPE_COP)
                            pPed->DontUseSmallerRemovalRange =
                                CTimer::GetTimeInMilliseconds() + POP_COP_ONSCREEN_KEEP_TIME;
                        else
                            pPed->DontUseSmallerRemovalRange =
                                CTimer::GetTimeInMilliseconds() + POP_PED_ONSCREEN_KEEP_TIME;
                    }
                }

                if (bRemovePed)
                {
                    if (pPed->GetIsOnScreen())
                        pPed->m_nPedFlags.bFadeOut = true;
                    else
                        RemovePed(pPed);
                }
            }
        }
    }
}

void CPopulation::ManageAllPopulation()
{
    CVector vecCentre = FindPlayerCentreOfWorld(CWorld::PlayerInFocus);

    CObject *pObjHeld = NULL;
    CTask *pTask = FindPlayerPed(0)->GetPedIntelligence()->GetTaskHold(false);
    if (pTask && pTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_HOLD_ENTITY)
    {
        if (((CTaskSimpleHoldEntity *)pTask)->GetEntityBeingHeld()->GetIsTypeObject())
            pObjHeld = (CObject *)((CTaskSimpleHoldEntity *)pTask)->GetEntityBeingHeld();
    }

    CObjectPool &objectPool = CPools::GetObjectPool();
    int32 i = objectPool.GetSize();
    while (i--)
    {
        CObject *pObject = objectPool.GetSlot(i);
        if (pObject && pObject != pObjHeld)
            ManageObject(pObject, vecCentre);
    }

    CDummyPool &dummyPool = CPools::GetDummyPool();
    i = dummyPool.GetSize();
    while (i--)
    {
        CDummy *pDummy = dummyPool.GetSlot(i);
        if (pDummy)
            ManageDummy(pDummy, vecCentre);
    }
}

void CPopulation::ManagePopulation()
{
    CVector vecCentre;
    CVector vecTargetObject, vecResetDist;
    CVector vecTargetPed;
    CPedPool &pPedPool = CPools::GetPedPool();
    CDummyPool &pDummyPool = CPools::GetDummyPool();
    CObjectPool &pObjPool = CPools::GetObjectPool();
    CPed *pPed;
    CDummy *pDummy;
    CObject *pObj;
    Int32 CurrSlot;
    Int16 Batch;
    int32 PoolSize;

    Batch = CTimer::m_FrameCounter & (POP_NUM_MANAGE_BATCHES - 1);

    vecCentre = FindPlayerCentreOfWorld(CWorld::PlayerInFocus);

    PoolSize = pObjPool.GetSize();
    for (CurrSlot = PoolSize * Batch / POP_NUM_MANAGE_BATCHES;
         CurrSlot < PoolSize * (Batch + 1) / POP_NUM_MANAGE_BATCHES; CurrSlot++)
    {
        pObj = pObjPool.GetSlot(CurrSlot);
        if (pObj)
            ManageObject(pObj, vecCentre);
    }

    PoolSize = pDummyPool.GetSize();
    for (CurrSlot = PoolSize * Batch / POP_NUM_MANAGE_BATCHES;
         CurrSlot < PoolSize * (Batch + 1) / POP_NUM_MANAGE_BATCHES; CurrSlot++)
    {
        pDummy = pDummyPool.GetSlot(CurrSlot);
        if (pDummy)
            ManageDummy(pDummy, vecCentre);
    }

    CurrSlot = pPedPool.GetSize();
    while (CurrSlot--)
    {
        pPed = pPedPool.GetSlot(CurrSlot);
        if (pPed)
            ManagePed(pPed, vecCentre);
    }
}

void CPopulation::RemovePedsIfThePoolGetsFull()
{
    if ((CTimer::m_FrameCounter & 7) == 5)
    {
        CPedPool &pool = CPools::GetPedPool();

        if (pool.GetNoOfFreeSpaces() < POP_MIN_FREE_PED_SLOTS)
        {
            int32 i;
            CPed *pPed;
            float NearestDist, Dist;
            CPed *pNearestPed;

            NearestDist = 10000000.0f;
            pNearestPed = NULL;
            i = pool.GetSize();
            while (i--)
            {
                pPed = pool.GetSlot(i);
                if (pPed)
                {
                    if (pPed->CanBeDeleted())
                    {
                        Dist = (TheCamera.GetPosition() - pPed->GetPosition()).Magnitude();
                        if (Dist < NearestDist)
                        {
                            NearestDist = Dist;
                            pNearestPed = pPed;
                        }
                    }
                }
            }

            if (pNearestPed)
            {
                CWorld::Remove(pNearestPed);
                delete pNearestPed;
            }
        }
    }
}

void CPopulation::RemoveAllRandomPeds()
{
    CPedPool &pool = CPools::GetPedPool();

    Int32 i = pool.GetSize();
    CPed *pPed;

    while (i--)
    {
        pPed = pool.GetSlot(i);
        if (pPed)
        {
            if (pPed->CanBeDeleted())
            {
                CWorld::Remove(pPed);
                delete pPed;
            }
        }
    }
}

void CPopulation::ConvertAllObjectsToDummyObjects()
{
    CObject *pObj;
    int32 i = CPools::GetObjectPool().GetSize();

    while (i--)
    {
        pObj = CPools::GetObjectPool().GetSlot(i);
        if (pObj && pObj->ObjectCreatedBy == RANDOM_OBJECT)
        {
            ConvertToDummyObject(pObj);
        }
    }
}
void CPopulation::ConvertToRealObject(CDummyObject *pDummyObject)
{
    CObject *pObject;

    if (TestSafeForRealObject(pDummyObject))
    {
        pObject = pDummyObject->CreateObject();
        if (pObject)
        {
            CWorld::Remove(pDummyObject);
            pDummyObject->m_nFlags.bIsVisible = false;

            pDummyObject->ResolveReferences();

            pObject->SetRelatedDummy(pDummyObject);

            CWorld::Add(pObject);

            if (CGlass::IsObjectGlass(pObject) && !CGlass::GlassObjectKeepsOwnModel(pObject))
            {
                pObject->m_nFlags.bIsVisible = false;
            }
            else if (pObject->GetModelIndex() == MI_BUOY || pObject->GetNeverGoStatic())
            {
                pObject->SetIsStatic(false);
                pObject->SetMoveSpeed(0.0f, 0.0f, -0.001f);
                pObject->m_nPhysicalFlags.bForceFullWaterCheck = true;
                pObject->AddToMovingList();
            }
        }
    }
}

void CPopulation::ConvertToDummyObject(CObject *pObject)
{
    CDummyObject *pDummyObject = pObject->GetRelatedDummy();

    if (pDummyObject)
    {
        if (!TestRoomForDummyObject(pObject))
            return;

        pDummyObject->m_nFlags.bIsVisible = true;
        pDummyObject->UpdateFromObject(pObject);
    }

    // a bug in the original: this runs without a related dummy too, and writes through the null pointer for glass
    if (CGlass::IsObjectGlass(pObject) && !CGlass::GlassObjectKeepsOwnModel(pObject))
    {
        pDummyObject->m_nFlags.bIsVisible = false;
    }

    CWorld::Remove(pObject);
    delete pObject;

    if (pDummyObject)
    {
        CWorld::Add(pDummyObject);
    }
}

bool CPopulation::TestRoomForDummyObject(CObject *pObject)
{
    CVector Center;
    float Radius;
    Int16 Num;

    Center = pObject->GetRelatedDummy()->GetBoundCentre();
    Radius = CModelInfo::GetColModel(pObject->GetModelIndex()).GetBoundRadius();

    CWorld::FindObjectsKindaColliding(Center, Radius, false, &Num, 2, NULL, false, true, true, false, false);

    if (Num)
        return false;

    return true;
}

bool CPopulation::TestSafeForRealObject(CDummyObject *pDummy)
{
    CColModel &cCol = CModelInfo::GetColModel(pDummy->GetModelIndex());
    int32 nLeft = MAX((Int32)CMaths::Floor((pDummy->GetPosition().x - cCol.GetBoundRadius()) / 50.0f + 60.0f), 0);
    int32 nBottom = MAX((Int32)CMaths::Floor((pDummy->GetPosition().y - cCol.GetBoundRadius()) / 50.0f + 60.0f), 0);
    int32 nRight =
        MIN((Int32)CMaths::Floor((pDummy->GetPosition().x + cCol.GetBoundRadius()) / 50.0f + 60.0f), NUM_SECTORS_X);
    int32 nTop =
        MIN((Int32)CMaths::Floor((pDummy->GetPosition().y + cCol.GetBoundRadius()) / 50.0f + 60.0f), NUM_SECTORS_Y);

    CVector centre;
    float radius = pDummy->GetBoundRadius();
    pDummy->GetBoundCentre(centre);

    // libGTASA's location list for nNoOfCollisions (DWARF 1121) holds const 0 from line 1122 until ProcessColModels'
    // result: an initialiser Android's text lacks
    int32 nNoOfCollisions = 0;
    static CColPoint aTempColPoints[MAX_COLLISION_POINTS];

    for (int32 y = nBottom; y <= nTop; y++)
    {
        for (int32 x = nLeft; x <= nRight; x++)
        {
            // the original's DWARF has the sector as rsector (Population.cpp:1128) and the head on the next line
            CRepeatSector &rsector = CWorld::GetRepeatSector(x, y);
            CPtrNode *pNode = rsector.GetOverlapVehiclePtrList().GetHeadPtr();
            while (pNode)
            {
                CEntity *pEntity3 = (CEntity *)pNode->GetPtr();
                pNode = pNode->GetNextPtr();

                if (pEntity3->GetScanCode() != CWorld::GetCurrentScanCode() && pEntity3->GetIsTouching(centre, radius))
                {
                    pEntity3->SetScanCode(CWorld::GetCurrentScanCode());
                    nNoOfCollisions =
                        CCollision::ProcessColModels(pDummy->GetMatrix(), cCol, pEntity3->GetMatrix(),
                                                     pEntity3->GetColModel(), aTempColPoints, NULL, NULL, false);
                    if (nNoOfCollisions > 0)
                        return false;
                }
            }
        }
    }

    return true;
}

void CPopulation::RemovePed(CPed *pPed)
{
    CWorld::Remove(pPed);
    delete pPed;
}

bool8 CPopulation::ArePedStatsCompatible(int32 pedStat1, int32 pedStat2)
{
    if (pedStat1 == PEDSTAT_PLAYER || pedStat2 == PEDSTAT_PLAYER || pedStat1 == PEDSTAT_COP ||
        pedStat2 == PEDSTAT_COP || pedStat1 == PEDSTAT_MEDIC || pedStat2 == PEDSTAT_MEDIC || pedStat1 == PEDSTAT_FIRE ||
        pedStat2 == PEDSTAT_FIRE || pedStat1 == PEDSTAT_TRAMP_MALE || pedStat2 == PEDSTAT_TRAMP_MALE ||
        pedStat1 == PEDSTAT_TRAMP_FEMALE || pedStat2 == PEDSTAT_TRAMP_FEMALE || pedStat1 == PEDSTAT_TOURIST ||
        pedStat2 == PEDSTAT_TOURIST || pedStat1 == PEDSTAT_PROSTITUTE || pedStat2 == PEDSTAT_PROSTITUTE ||
        pedStat1 == PEDSTAT_CRIMINAL || pedStat2 == PEDSTAT_CRIMINAL || pedStat1 == PEDSTAT_BUSKER ||
        pedStat2 == PEDSTAT_BUSKER || pedStat1 == PEDSTAT_TAXIDRIVER || pedStat2 == PEDSTAT_TAXIDRIVER ||
        pedStat1 == PEDSTAT_PSYCHO || pedStat2 == PEDSTAT_PSYCHO || pedStat1 == PEDSTAT_STEWARD ||
        pedStat2 == PEDSTAT_STEWARD || pedStat1 == PEDSTAT_SPORTSFAN || pedStat2 == PEDSTAT_SPORTSFAN ||
        pedStat1 == PEDSTAT_SHOPPER || pedStat2 == PEDSTAT_SHOPPER || pedStat1 == PEDSTAT_OLDSHOPPER ||
        pedStat2 == PEDSTAT_OLDSHOPPER || pedStat1 == PEDSTAT_BEACH_GUY || pedStat2 == PEDSTAT_BEACH_GUY ||
        pedStat1 == PEDSTAT_BEACH_GIRL || pedStat2 == PEDSTAT_BEACH_GIRL || pedStat1 == PEDSTAT_SKATER ||
        pedStat2 == PEDSTAT_SKATER || pedStat1 == PEDSTAT_STD_MISSION || pedStat2 == PEDSTAT_STD_MISSION ||
        pedStat1 == PEDSTAT_COWARD || pedStat2 == PEDSTAT_COWARD)
        return false;

    if ((pedStat1 >= PEDSTAT_GANG1 && pedStat1 <= PEDSTAT_GANG7) ||
        (pedStat2 >= PEDSTAT_GANG1 && pedStat2 <= PEDSTAT_GANG7))
        return false;

    if (pedStat1 == PEDSTAT_OLD_GUY || pedStat1 == PEDSTAT_OLD_GIRL)
    {
        if (pedStat2 == PEDSTAT_OLD_GUY || pedStat2 == PEDSTAT_OLD_GIRL)
            return true;
        return false;
    }

    return true;
}

bool CPopulation::PedMICanBeCreatedAtAttractor(Int32 MI)
{
    switch (((CPedModelInfo *)CModelInfo::GetModelInfo(MI))->GetDefaultPedType())
    {
    case PEDTYPE_DEALER:
    case PEDTYPE_MEDIC:
    case PEDTYPE_FIRE:
    case PEDTYPE_CRIMINAL:
    case PEDTYPE_BUM:
    case PEDTYPE_PROSTITUTE:
        return false;
    default:
        return true;
    }
}

bool CPopulation::PedMICanBeCreatedAtThisAttractor(Int32 MI, char *pBrain)
{
    if (pBrain == NULL)
        return true;

    ePedType PedType = ((CPedModelInfo *)CModelInfo::GetModelInfo(MI))->GetDefaultPedType();

    // the DWARF has no names for the model indices: these are the IDE files' (Core/ModelIds.h)
    if (!_stricmp(pBrain, "COPSIT") || !_stricmp(pBrain, "COPLOOK") || !_stricmp(pBrain, "BROWSE"))
    {
        if (PedType == PEDTYPE_COP)
            return true;
        return false;
    }
    else if (PedType == PEDTYPE_COP)
    {
        return false;
    }
    else if (!_stricmp(pBrain, "DANCER"))
    {
        switch (MI)
        {
        case MODEL_BFYRI:
        case MODEL_BMYRI:
        case MODEL_BMYST:
        case MODEL_HFYRI:
        case MODEL_HMYRI:
        case MODEL_OFYST:
        case MODEL_OMOST:
        case MODEL_OMYRI:
        case MODEL_OMYST:
        case MODEL_WFYRI:
        case MODEL_WFYST:
        case MODEL_WMYRI:
        case MODEL_WMYST:
            return true;
        }
        return false;
    }
    else if (!_stricmp(pBrain, "BARGUY") || !_stricmp(pBrain, "PEDROUL") || !_stricmp(pBrain, "PEDCARD") ||
             !_stricmp(pBrain, "PEDSLOT"))
    {
        switch (MI)
        {
        case MODEL_WMYCON:
        case MODEL_HMOGAR:
        case MODEL_WMYMECH:
        case MODEL_SBFYST:
        case MODEL_WMYSGRD:
        case MODEL_SWMYHP1:
        case MODEL_SWMYHP2:
        case MODEL_SWMOTR1:
        case MODEL_SBMOTR2:
        case MODEL_SWMOTR2:
        case MODEL_SBMYTR3:
        case MODEL_SWMOTR3:
        case MODEL_SBMYST:
        case MODEL_WMYCONB:
        case MODEL_SOMYST:
        case MODEL_SBFOST:
        case MODEL_SOFOST:
        case MODEL_SOFYST:
        case MODEL_SOMOST:
        case MODEL_SWMOTR5:
        case MODEL_SWFOST:
        case MODEL_SWFYST:
        case MODEL_SWMOST:
        case MODEL_SWMOTR4:
            return false;
        }
        return true;
    }
    else if (!_stricmp(pBrain, "STRIPW"))
    {
        switch (MI)
        {
        case MODEL_VWFYST1:
        case MODEL_VBFYST2:
        case MODEL_VHFYST3:
        case MODEL_SBFYSTR:
        case MODEL_SWFYSTR:
            return true;
        }
        return false;
    }
    else if (!_stricmp(pBrain, "STRIPM"))
    {
        // The ped type is read again, not through IsFemale (defined below, so cl would hold this function back for
        // it). libGTASA inlines no IsFemale here, and its row for the test (Population.cpp:2402:79) is this line's
        // `!=` when written `(CPedModelInfo*)`, without the space
        return (((CPedModelInfo *)CModelInfo::GetModelInfo(MI))->GetDefaultPedType() != PEDTYPE_CIVFEMALE);
    }

    return true;
}

bool CPopulation::PedMICanBeCreatedInInterior(Int32 MI)
{
    switch (((CPedModelInfo *)CModelInfo::GetModelInfo(MI))->GetDefaultPedType())
    {
    case PEDTYPE_COP:
    case PEDTYPE_GANG1:
    case PEDTYPE_GANG2:
    case PEDTYPE_GANG3:
    case PEDTYPE_GANG4:
    case PEDTYPE_GANG5:
    case PEDTYPE_GANG6:
    case PEDTYPE_GANG7:
    case PEDTYPE_GANG8:
    case PEDTYPE_GANG9:
    case PEDTYPE_GANG10:
    case PEDTYPE_DEALER:
    case PEDTYPE_MEDIC:
    case PEDTYPE_FIRE:
    case PEDTYPE_CRIMINAL:
    case PEDTYPE_BUM:
    case PEDTYPE_PROSTITUTE:
        return false;
    default:
        return true;
    }
}

// The end is `if (!flag) return 7;` followed by code that returns -1 on both paths. cl 13's if-conversion stage 1
// (C2 1072ed9b -> 1072f76f) is one forward pass, so it reaches the flag test while the -1 arm is still a diamond, not
// one assignment, and the test keeps its `test al, al; jne` and both epilogues. The inner diamond is converted right
// after into a select of two equal values, which leaves no code. libGTASA agrees: its select row (2522:3) sits on
// `return 7;` at two indents only when code follows that return, with 11 rowless lines to the brace. Every plain
// if/?:/switch end gets sete/lea or `dec al` (3 to 34 bytes off; docs/symptoms/2026-11-15-*-if-conversion-visits-*).
Int32 CPopulation::ChooseCivilianOccupation(bool bMustBeMale, bool bMustBeFemale, Int32 MustHaveAnimGroup,
                                            Int32 AvoidThisOccupation, Int32 compatibleWithThisPedStat,
                                            bool bOnlyOnFoots, bool bTestForUsedOccupations, bool bAtAttractor,
                                            char *pAttractorScriptName)
{
    Int32 MaxUsage;
    Int32 Usage, i;
    Int32 MI;

    // libGTASA: MaxUsage's location list is =3 =5 =7, which r15c gives for the 3 raised by 2 (a plain `= 5` or
    // Android's ternary give a register), and row 2453's columns (6, 39 for the &&, 42) fit `!= AREA_MAIN_MAP`
    MaxUsage = 3;
    if (CGame::currArea != AREA_MAIN_MAP)
        MaxUsage += 2;

    if (!bTestForUsedOccupations)
        MaxUsage = 7;

    for (Usage = 0; Usage < MaxUsage; Usage++)
    {
        for (i = 0; i < 8; i++)
        {
            MI = CStreaming::ms_pedsLoaded[i];

            if (MI >= 0 && CStreaming::HasModelLoaded(MI) && CModelInfo::GetModelInfo(MI)->GetNumRefs() == Usage &&
                MI != AvoidThisOccupation)
            {
                if ((CPopCycle::PedIsAcceptableInCurrentZone(MI) || CGame::currArea) &&
                    (bOnlyOnFoots == false || ((CPedModelInfo *)CModelInfo::GetModelInfo(MI))->CanPedDriveCars(12)))
                {
                    if (bMustBeMale == false || IsMale(MI))
                    {
                        if (bMustBeFemale == false || IsFemale(MI))
                        {
                            if (MustHaveAnimGroup < 0 ||
                                MustHaveAnimGroup ==
                                    ((CPedModelInfo *)CModelInfo::GetModelInfo(MI))->GetMotionAnimGroup())
                            {
                                if (!bAtAttractor ||
                                    (PedMICanBeCreatedAtAttractor(MI) &&
                                     PedMICanBeCreatedAtThisAttractor(MI, pAttractorScriptName)))
                                {
                                    if (!CGame::currArea || PedMICanBeCreatedInInterior(MI))
                                    {
                                        if (compatibleWithThisPedStat > -1)
                                        {
                                            if (!ArePedStatsCompatible(((CPedModelInfo *)CModelInfo::GetModelInfo(MI))
                                                                           ->GetDefaultPedStats(),
                                                                       compatibleWithThisPedStat))
                                                continue;
                                        }
                                        if (CWeather::Rain < 0.1f || !IsSunbather(MI))
                                            return MI;
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    if (!bTestForUsedOccupations)
        return MODEL_MALE01;
    // A stand-in for text neither binary can recover (was FAKEMATCH #2679), accepted as class K by the
    // maintainer (#3296, 2026-11-20).
    // A stand-in condition; any side-effect-free compare that returns -1 both ways gives these bytes
    if (bAtAttractor)
        return -1;
    return -1;
}

Int32 CPopulation::ChooseCivilianOccupationForVehicle(bool bMustBeMale, CVehicle *pVeh)
{
    Int32 Usage, i;
    Int32 MI;

    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(pVeh->GetModelIndex());
    Int32 VehicleList = pModelInfo->GetVehicleList();

    // PC has no test of VehicleList against -1 here
    for (Int32 Pass = 0; Pass < 2; Pass++)
    {
        for (Usage = 0; Usage <= 4; Usage++)
        {
            for (i = 0; i < 8; i++)
            {
                MI = CStreaming::ms_pedsLoaded[i];
                if (MI >= 0 && CStreaming::HasModelLoaded(MI) &&
                    (Usage == 4 || CModelInfo::GetModelInfo(MI)->GetNumRefs() == Usage))
                {
                    if (CCheat::IsPopulationCheatActive() ||
                        (CPopCycle::PedIsAcceptableInCurrentZone(MI) &&
                         ((CPedModelInfo *)CModelInfo::GetModelInfo(MI))->CanPedDriveCars(VehicleList)))
                    {
                        if (bMustBeMale && !IsMale(MI))
                            continue;

                        if (Pass == 1)
                            return MI;

                        bool bIdenticalPedInCar = false;
                        if (pVeh->pDriver && pVeh->pDriver->GetModelIndex() == MI)
                            bIdenticalPedInCar = true;

                        for (Int32 P = 0; P < 3; P++)
                        {
                            if (pVeh->pPassengers[P] && pVeh->pPassengers[P]->GetModelIndex() == MI)
                                bIdenticalPedInCar = true;
                        }

                        if (!bIdenticalPedInCar)
                            return MI;
                    }
                }
            }
        }
    }

    return MODEL_MALE01;
}

bool CPopulation::IsMale(const Int32 iOccupation)
{
    return ((CPedModelInfo *)CModelInfo::GetModelInfo(iOccupation))->GetDefaultPedType() == PEDTYPE_CIVMALE;
}

bool CPopulation::IsFemale(const Int32 iOccupation)
{
    return ((CPedModelInfo *)CModelInfo::GetModelInfo(iOccupation))->GetDefaultPedType() == PEDTYPE_CIVFEMALE;
}

bool CPopulation::IsSkateable(const CVector &vPos)
{
    CColPoint colPoint;
    CEntity *pColEntity = NULL;

    CWorld::ProcessVerticalLine(vPos + CVector(0.0f, 0.0f, 2.0f), vPos.z - 2.0f, colPoint, pColEntity, true, false,
                                false, false, false, false, NULL);
    if (pColEntity)
    {
        return g_surfaceInfos.IsSkateable(colPoint.GetSurfaceTypeB());
    }

    return false;
}

Int32 CPopulation::ChooseGangOccupation(int32 gang)
{
    return CGangs::ChooseGangPedModel(gang);
}

CPed *CPopulation::AddPed(ePedType PedType, UInt32 PedOcc, const CVector &vecPosition, bool bGiveDefaultTask)
{
    CPed *pPed;
    Int32 RandomInt;
    eWeaponType weaponType;

    switch (PedType)
    {
    case PEDTYPE_CIVMALE:
    case PEDTYPE_CIVFEMALE:
        pPed = new CCivilianPed(PedType, PedOcc);
        if (CCheat::IsCheatActive(CCheat::WEAPONSFORALL_CHEAT) || CCheat::IsCheatActive(CCheat::MAYHEM_CHEAT))
        {
            // PC has a case for each remainder and tests the weapon as the gangs' code does, where Android's
            // default is the pistol
            switch (CGeneral::GetRandomNumber() % 5)
            {
            case 0:
                weaponType = WEAPONTYPE_PISTOL;
                break;
            case 1:
                weaponType = WEAPONTYPE_BASEBALLBAT;
                break;
            case 2:
                weaponType = WEAPONTYPE_SHOTGUN;
                break;
            case 3:
                weaponType = WEAPONTYPE_M4;
                break;
            case 4:
                weaponType = WEAPONTYPE_ROCKETLAUNCHER;
                break;
            }
            if (weaponType)
            {
                pPed->GiveDelayedWeapon(weaponType, 25001);
                pPed->SetCurrentWeapon(CWeaponInfo::GetWeaponInfo(weaponType, 1)->m_nWeaponSlot);
            }
        }
        break;
    case PEDTYPE_COP:
        pPed = new CCopPed((eCopType)PedOcc);
        break;
    case PEDTYPE_MEDIC:
        pPed = new CEmergencyPed(PEDTYPE_MEDIC, PedOcc);
        break;
    case PEDTYPE_FIRE:
        pPed = new CEmergencyPed(PEDTYPE_FIRE, PedOcc);
        break;
    case PEDTYPE_GANG1:
    case PEDTYPE_GANG2:
    case PEDTYPE_GANG3:
    case PEDTYPE_GANG4:
    case PEDTYPE_GANG5:
    case PEDTYPE_GANG6:
    case PEDTYPE_GANG7:
    case PEDTYPE_GANG8:
    case PEDTYPE_GANG9:
    case PEDTYPE_GANG10:
    {
        pPed = new CCivilianPed(PedType, PedOcc);
        if (CCheat::IsCheatActive(CCheat::NINJA_CHEAT) && PedType == PEDTYPE_GANG7)
        {
            weaponType = WEAPONTYPE_KATANA;
        }
        else
        {
            if (CGeneral::GetRandomNumberInRange(0, 100) >= 33)
                break;

            RandomInt = CGeneral::GetRandomNumberInRange(0, 100);
            if (CGangs::Gang[PedType - PEDTYPE_GANG1].ThirdWeapon)
            {
                if (RandomInt < 33)
                    weaponType = CGangs::Gang[PedType - PEDTYPE_GANG1].FirstWeapon;
                else if (RandomInt < 66)
                    weaponType = CGangs::Gang[PedType - PEDTYPE_GANG1].SecondWeapon;
                else
                    weaponType = CGangs::Gang[PedType - PEDTYPE_GANG1].ThirdWeapon;
            }
            else if (CGangs::Gang[PedType - PEDTYPE_GANG1].SecondWeapon)
            {
                if (RandomInt < 50)
                    weaponType = CGangs::Gang[PedType - PEDTYPE_GANG1].FirstWeapon;
                else
                    weaponType = CGangs::Gang[PedType - PEDTYPE_GANG1].SecondWeapon;
            }
            else
            {
                weaponType = CGangs::Gang[PedType - PEDTYPE_GANG1].FirstWeapon;
            }
        }

        if (weaponType)
        {
            pPed->GiveDelayedWeapon(weaponType, 25001);
            pPed->SetCurrentWeapon(CWeaponInfo::GetWeaponInfo(weaponType, 1)->m_nWeaponSlot);
        }
        break;
    }
    case PEDTYPE_DEALER:
    case PEDTYPE_CRIMINAL:
    case PEDTYPE_PROSTITUTE:
    case PEDTYPE_SPECIAL:
    case PEDTYPE_MISSION1:
    case PEDTYPE_MISSION2:
    case PEDTYPE_MISSION3:
    case PEDTYPE_MISSION4:
    case PEDTYPE_MISSION5:
    case PEDTYPE_MISSION6:
    case PEDTYPE_MISSION7:
    case PEDTYPE_MISSION8:
        pPed = new CCivilianPed(PedType, PedOcc);
        break;
    }

    pPed->SetPosition(vecPosition);
    pPed->SetOrientation(0.0f, 0.0f, 0.0f);
    CWorld::Add(pPed);

    if (bGiveDefaultTask)
    {
        if (pPed->GetPedType() == PEDTYPE_COP)
        {
            pPed->GetPedIntelligence()->AddTaskPrimary(
                new CTaskComplexWanderCop(PEDMOVE_WALK, CGeneral::GetRandomNumberInRange(0, 8)), false);
            pPed->GetPedIntelligence()->AddTaskDefault(new CTaskSimpleStandStill(0, true, false, 8.0f), false);
        }
        else
        {
            pPed->GetPedIntelligence()->AddTaskDefault(CTaskComplexWander::GetWanderTaskByPedType(*pPed), false);
        }

        if (CCheat::IsCheatActive(CCheat::LOVECONQUERSALL_CHEAT) && PedType == PEDTYPE_PROSTITUTE)
        {
            CEventSexyPed event(FindPlayerPed());
            event.SetResponseTaskType(CTaskTypes::TASK_COMPLEX_GANG_HASSLE_PED);
            pPed->GetPedIntelligence()->AddEvent(event, false);
            eWeaponType sexToy = (eWeaponType)CGeneral::GetRandomNumberInRange(WEAPONTYPE_DILDO1, WEAPONTYPE_FLOWERS);
            pPed->GiveDelayedWeapon(sexToy, 0);
            pPed->SetCurrentWeapon(sexToy);
        }

        if (CCheat::IsCheatActive(CCheat::MAYHEM_CHEAT))
        {
            CPed *pClosest = NULL;
            float closestDist;

            CPedPool &pool = CPools::GetPedPool();
            CPed *pTestPed;
            int i;
            CVector dir;
            float dist;
            i = pool.GetSize();
            while (i--)
            {
                pTestPed = pool.GetSlot(i);
                if (pTestPed && pTestPed != pPed)
                {
                    dir = pPed->GetPosition() - pTestPed->GetPosition();
                    dist = dir.MagnitudeSqr();
                    if (!pClosest || dist < closestDist)
                    {
                        closestDist = dist;
                        pClosest = pTestPed;
                    }
                }
            }

            if (pClosest)
            {
                CEventAcquaintancePedHate eventHate(pClosest);
                eventHate.SetResponseTaskType(CTaskTypes::TASK_COMPLEX_KILL_PED_ON_FOOT);
                pPed->GetPedIntelligence()->AddEvent(eventHate, false);
            }
        }
    }

    return pPed;
}

CPed *CPopulation::AddPedInCar(CVehicle *pVehicle, bool bDriver, Int32 CarRating, int32 seat_num, bool bMustBeMale,
                               bool bCriminal)
{
    ePedType NewPedType;
    Int32 NewPedOccupation;
    bool assumePedIsAvailable = true;
    CVector vecDriverPosition;
    int32 defaultPed = MODEL_MALE01;
    int door = -1;
    CVector posn = FindPlayerCoors();

    vecDriverPosition = pVehicle->GetPosition();

    Int32 DriverMI = FindSpecificDriverModelForCar_ToUse(pVehicle->GetModelIndex());

    if (bDriver && DriverMI >= 0 && CStreaming::HasModelLoaded(DriverMI))
    {
        NewPedOccupation = DriverMI;
        NewPedType = ((CPedModelInfo *)CModelInfo::GetModelInfo(DriverMI))->GetDefaultPedType();
    }
    else
    {
        // the DWARF has no enum for the vehicle model IDs: these are the IDE files' (Core/ModelIds.h)
        switch (pVehicle->GetModelIndex())
        {
        case MODEL_PREDATOR:
        case MODEL_POLMAV:
        case MODEL_COPCARLA:
        case MODEL_COPCARSF:
        case MODEL_COPCARVG:
        case MODEL_COPCARRU:
            NewPedType = PEDTYPE_COP;
            NewPedOccupation = COPTYPE_NORMAL;
            break;
        // the copbike's case comes first: the case blocks follow the cop types' order
        case MODEL_COPBIKE:
            NewPedType = PEDTYPE_COP;
            NewPedOccupation = COPTYPE_MOTORCYCLE;
            break;
        case MODEL_ENFORCER:
            NewPedType = PEDTYPE_COP;
            NewPedOccupation = COPTYPE_SWAT;
            break;
        case MODEL_FBIRANCH:
            NewPedType = PEDTYPE_COP;
            NewPedOccupation = COPTYPE_FBI;
            break;
        case MODEL_RHINO:
        case MODEL_BARRACKS:
            NewPedType = PEDTYPE_COP;
            NewPedOccupation = COPTYPE_ARMY;
            break;
        case MODEL_AMBULAN:
            NewPedType = PEDTYPE_MEDIC;
            NewPedOccupation = CStreaming::GetDefaultMedicModel();
            break;
        case MODEL_FIRETRUK:
            NewPedType = PEDTYPE_FIRE;
            NewPedOccupation = CStreaming::GetDefaultFiremanModel();
            break;
        case MODEL_STREAKC:
            NewPedOccupation = ChooseCivilianOccupation(false, false, -1, -1, -1, false, true, false, NULL);
            if (NewPedOccupation == -1)
                NewPedOccupation = defaultPed;
            NewPedType = ((CPedModelInfo *)CModelInfo::GetModelInfo(NewPedOccupation))->GetDefaultPedType();
            break;
        default:
            assumePedIsAvailable = false;
            if (CarRating >= CARRATING_GANG1 && CarRating <= CARRATING_GANG10)
            {
                NewPedType = (ePedType)(CarRating - (CARRATING_GANG1 - PEDTYPE_GANG1));
                NewPedOccupation = ChooseGangOccupation(CarRating - CARRATING_GANG1);
            }
            else
            {
                NewPedOccupation = ChooseCivilianOccupationForVehicle(bMustBeMale, pVehicle);
                if (NewPedOccupation < 0)
                    NewPedOccupation = defaultPed;
                NewPedType = ((CPedModelInfo *)CModelInfo::GetModelInfo(NewPedOccupation))->GetDefaultPedType();
            }
            break;
        }
    }

    if (NewPedOccupation < 0)
        NewPedOccupation = defaultPed;

    if (!assumePedIsAvailable && !CModelInfo::GetModelInfo(NewPedOccupation)->GetRwObject())
    {
        NewPedOccupation = defaultPed;
        NewPedType = ((CPedModelInfo *)CModelInfo::GetModelInfo(NewPedOccupation))->GetDefaultPedType();
    }

    CPed *pPed = AddPed(NewPedType, NewPedOccupation, vecDriverPosition, false);

    if (seat_num < 0)
        door = 0;
    else
        door = CCarEnterExit::ComputeTargetDoorToEnterAsPassenger(*pVehicle, seat_num);

    CCarEnterExit::SetPedInCarDirect(pPed, pVehicle, door, bDriver);

    if (bCriminal)
    {
        UpdatePedCount(pPed, 1);
        pPed->SetPedType(PEDTYPE_CRIMINAL);
        UpdatePedCount(pPed, 0);
    }

    return pPed;
}

void CPopulation::UpdatePedCount(CPed *pPed, UInt8 AddOrSub)
{
    if (AddOrSub == 0)
    {
        if (pPed->m_nPedFlags.bHasBeenAddedToPopulation)
            return;
        pPed->m_nPedFlags.bHasBeenAddedToPopulation = true;
        switch (pPed->GetPedType())
        {
        case PEDTYPE_CIVMALE:
            ms_nNumCivMale++;
            return;
        case PEDTYPE_CIVFEMALE:
            ms_nNumCivFemale++;
            return;
        case PEDTYPE_COP:
            ms_nNumCop++;
            return;
        case PEDTYPE_MEDIC:
        case PEDTYPE_FIRE:
            ms_nNumEmergency++;
            return;
        case PEDTYPE_GANG1:
        case PEDTYPE_GANG2:
        case PEDTYPE_GANG3:
        case PEDTYPE_GANG4:
        case PEDTYPE_GANG5:
        case PEDTYPE_GANG6:
        case PEDTYPE_GANG7:
        case PEDTYPE_GANG8:
        case PEDTYPE_GANG9:
        case PEDTYPE_GANG10:
            ms_nNumGang[pPed->GetPedType() - PEDTYPE_GANG1]++;
            return;
        case PEDTYPE_DEALER:
            ms_nNumDealers++;
            return;
        case PEDTYPE_CRIMINAL:
            ms_nNumCivMale++;
            return;
        case PEDTYPE_PROSTITUTE:
            ms_nNumCivFemale++;
            return;
        }
    }
    else
    {
        if (!pPed->m_nPedFlags.bHasBeenAddedToPopulation)
            return;
        pPed->m_nPedFlags.bHasBeenAddedToPopulation = false;
        switch (pPed->GetPedType())
        {
        case PEDTYPE_CIVMALE:
            ms_nNumCivMale--;
            return;
        case PEDTYPE_CIVFEMALE:
            ms_nNumCivFemale--;
            return;
        case PEDTYPE_COP:
            ms_nNumCop--;
            return;
        case PEDTYPE_MEDIC:
        case PEDTYPE_FIRE:
            ms_nNumEmergency--;
            return;
        case PEDTYPE_GANG1:
        case PEDTYPE_GANG2:
        case PEDTYPE_GANG3:
        case PEDTYPE_GANG4:
        case PEDTYPE_GANG5:
        case PEDTYPE_GANG6:
        case PEDTYPE_GANG7:
        case PEDTYPE_GANG8:
        case PEDTYPE_GANG9:
        case PEDTYPE_GANG10:
            ms_nNumGang[pPed->GetPedType() - PEDTYPE_GANG1]--;
            return;
        case PEDTYPE_DEALER:
            ms_nNumDealers--;
            return;
        case PEDTYPE_CRIMINAL:
            ms_nNumCivMale--;
            return;
        case PEDTYPE_PROSTITUTE:
            ms_nNumCivFemale--;
            return;
        }
    }
}

void CPopulation::MoveCarsAndPedsOutOfAbandonedZones()
{
}

float CPopulation::PedCreationDistMultiplier()
{
    float Mult;
    if (FindPlayerVehicle())
    {
        Mult = CMaths::Sqrt(
            FindPlayerVehicle()->GetMoveSpeed().x * FindPlayerVehicle()->GetMoveSpeed().x +
            FindPlayerVehicle()->GetMoveSpeed().y * FindPlayerVehicle()->GetMoveSpeed().y) - 0.1f + 1.0f;
        if (1.0f > Mult)
            return 1.0f;
        if (1.5f < Mult)
            return 1.5f;
    }
    // the no-vehicle 1.0f goes through Mult, so that its ret is shared with the unclamped one's
    else
        Mult = 1.0f;

    return Mult;
}

bool CPopulation::IsSunbather(const Int32 iModelID)
{
    CPedModelInfo *pModelInfo = (CPedModelInfo *)CModelInfo::GetModelInfo(iModelID);
    if (pModelInfo->GetDefaultPedStats() == PEDSTAT_BEACH_GUY || pModelInfo->GetDefaultPedStats() == PEDSTAT_BEACH_GIRL)
    {
        return true;
    }
    return false;
}

void CPopulation::LoadSpecificDriverModelsForCar(Int32 CarMI)
{
    // the DWARF has no names for the model indices: these are the IDE files' (Core/ModelIds.h)
    switch (CarMI)
    {
    case MODEL_BMX:
        CStreaming::RequestModel(MODEL_WMYBMX, STRFLAG_DONTDELETE | STRFLAG_FORCE_LOAD);
        break;
    case MODEL_PIZZABOY:
        CStreaming::RequestModel(MODEL_WMYPIZZ, STRFLAG_DONTDELETE | STRFLAG_FORCE_LOAD);
        break;
    case MODEL_TAXI:
    case MODEL_CABBIE:
        CStreaming::RequestModel(CStreaming::GetDefaultCabDriverModel(), STRFLAG_DONTDELETE | STRFLAG_FORCE_LOAD);
        break;
    case MODEL_FREEWAY:
        CStreaming::RequestModel(MODEL_BIKERA, STRFLAG_DONTDELETE | STRFLAG_FORCE_LOAD);
        CStreaming::RequestModel(MODEL_BIKERB, STRFLAG_DONTDELETE | STRFLAG_FORCE_LOAD);
        break;
    case MODEL_STRETCH:
        CStreaming::RequestModel(MODEL_WMYCH, STRFLAG_DONTDELETE | STRFLAG_FORCE_LOAD);
        break;
    case MODEL_MRWHOOP:
        CStreaming::RequestModel(MODEL_WMOICE, STRFLAG_DONTDELETE | STRFLAG_FORCE_LOAD);
        break;
    case MODEL_SECURICA:
        CStreaming::RequestModel(MODEL_WMYSGRD, STRFLAG_DONTDELETE | STRFLAG_FORCE_LOAD);
        break;
    }
}

Int32 CPopulation::FindSpecificDriverModelForCar_ToUse(Int32 CarMI)
{
    switch (CarMI)
    {
    case MODEL_BMX:
        return MODEL_WMYBMX;
    case MODEL_PIZZABOY:
        return MODEL_WMYPIZZ;
    case MODEL_TAXI:
    case MODEL_CABBIE:
        return CStreaming::GetDefaultCabDriverModel();
    case MODEL_FREEWAY:
        switch (CGeneral::GetRandomNumberInRange(0, 3))
        {
        case 0:
            return MODEL_BIKERA;
        case 1:
            return MODEL_BIKERB;
        }
        break;
    case MODEL_STRETCH:
        return MODEL_WMYCH;
    case MODEL_MRWHOOP:
        return MODEL_WMOICE;
    case MODEL_SECURICA:
        return MODEL_WMYSGRD;
    }
    return -1;
}

void CPopulation::RemoveSpecificDriverModelsForCar(Int32 CarMI)
{
    switch (CarMI)
    {
    case MODEL_BMX:
        CStreaming::SetModelIsDeletable(MODEL_WMYBMX);
        CStreaming::SetModelTxdIsDeletable(MODEL_WMYBMX);
        break;
    case MODEL_PIZZABOY:
        CStreaming::SetModelIsDeletable(MODEL_WMYPIZZ);
        CStreaming::SetModelTxdIsDeletable(MODEL_WMYPIZZ);
        break;
    case MODEL_TAXI:
    case MODEL_CABBIE:
    {
        int32 cabbie = CStreaming::GetDefaultCabDriverModel();
        CStreaming::SetModelIsDeletable(cabbie);
        CStreaming::SetModelTxdIsDeletable(cabbie);
        break;
    }
    case MODEL_FREEWAY:
        CStreaming::SetModelIsDeletable(MODEL_BIKERA);
        CStreaming::SetModelTxdIsDeletable(MODEL_BIKERA);
        CStreaming::SetModelIsDeletable(MODEL_BIKERB);
        CStreaming::SetModelTxdIsDeletable(MODEL_BIKERB);
        break;
    case MODEL_STRETCH:
        CStreaming::SetModelIsDeletable(MODEL_WMYCH);
        CStreaming::SetModelTxdIsDeletable(MODEL_WMYCH);
        break;
    case MODEL_MRWHOOP:
        CStreaming::SetModelIsDeletable(MODEL_WMOICE);
        CStreaming::SetModelTxdIsDeletable(MODEL_WMOICE);
        break;
    case MODEL_SECURICA:
        CStreaming::SetModelIsDeletable(MODEL_WMYSGRD);
        CStreaming::SetModelTxdIsDeletable(MODEL_WMYSGRD);
        break;
    }
}

Int32 CPopulation::PickGangCar(Int32 Gang)
{
    return m_LoadedGangCars[Gang].PickRandomCar(false, false);
}

void CLoadedCarGroup::Clear()
{
    memset(aMembers, 0xff, sizeof(aMembers));
}

void CLoadedCarGroup::AddMember(Int32 NewMember)
{
    for (Int32 C = 0; C < MAX_LOADED_CAR_GROUP_MEMBERS; C++)
    {
        if (aMembers[C] < 0)
        {
            aMembers[C] = NewMember;
            return;
        }
    }
}

void CLoadedCarGroup::RemoveMember(Int32 OldMember)
{
    for (Int32 C = 0; C < MAX_LOADED_CAR_GROUP_MEMBERS; C++)
    {
        if (aMembers[C] == OldMember)
        {
            for (Int32 K = C; K < MAX_LOADED_CAR_GROUP_MEMBERS - 1; K++)
            {
                aMembers[K] = aMembers[K + 1];
            }
            aMembers[MAX_LOADED_CAR_GROUP_MEMBERS - 1] = -1;
            return;
        }
    }
}

Int32 CLoadedCarGroup::GetMember(Int32 Member)
{
    return aMembers[Member];
}

Int32 CLoadedCarGroup::CountMembers()
{
    Int32 Result = 0;

    for (Int32 C = 0; C < MAX_LOADED_CAR_GROUP_MEMBERS; C++)
    {
        if (aMembers[C] >= 0)
            Result++;
        else
            break;
    }

    return Result;
}

Int32 CLoadedCarGroup::PickRandomCar(bool bNotTooMany, const bool bOnlyPickNormalCars)
{
    Int32 Num = CountMembers();
    if (Num == 0)
        return -1;

    Int32 TotalFreq = 0;
    Int32 C;
    Int16 aNormalMembers[MAX_LOADED_CAR_GROUP_MEMBERS];
    Int32 NumberOfNormalCars = 0;
    int32 VehicleClass;

    if (bOnlyPickNormalCars)
    {
        for (C = 0; C < MAX_LOADED_CAR_GROUP_MEMBERS; C++)
        {
            aNormalMembers[C] = -1;
        }
        NumberOfNormalCars = 0;
        for (C = 0; C < Num; C++)
        {
            VehicleClass = ((CVehicleModelInfo *)CModelInfo::GetModelInfo(aMembers[C]))->GetVehicleList();
            switch (VehicleClass)
            {
            case CARRATING_NORMAL:
            case CARRATING_POORFAMILY:
            case CARRATING_RICHFAMILY:
            case CARRATING_MOTORBIKE:
                aNormalMembers[NumberOfNormalCars] = aMembers[C];
                TotalFreq += ((CVehicleModelInfo *)CModelInfo::GetModelInfo(aMembers[C]))->GetVehicleFreq();
                NumberOfNormalCars++;
                break;
            }
        }
    }
    else
    {
        for (C = 0; C < Num; C++)
        {
            TotalFreq += ((CVehicleModelInfo *)CModelInfo::GetModelInfo(aMembers[C]))->GetVehicleFreq();
        }
    }

    if (TotalFreq == 0)
        return -1;

    for (C = 0; C < 10; C++)
    {
        Int32 Member = 0, MI;
        Int32 FreqRandom = CGeneral::GetRandomNumberInRange(0, TotalFreq);

        if (bOnlyPickNormalCars)
            MI = aNormalMembers[Member];
        else
            MI = aMembers[Member];

        while (FreqRandom > ((CVehicleModelInfo *)CModelInfo::GetModelInfo(MI))->GetVehicleFreq())
        {
            FreqRandom -= ((CVehicleModelInfo *)CModelInfo::GetModelInfo(MI))->GetVehicleFreq();
            Member++;
            if (bOnlyPickNormalCars)
                MI = aNormalMembers[Member];
            else
                MI = aMembers[Member];
        }

        if (!CTheScripts::HasCarModelBeenSuppressed(MI) && !CTheScripts::HasVehicleModelBeenBlockedByScript(MI))
        {
            if (!CStreaming::WeAreTryingToPhaseVehicleOut(MI))
            {
                if (!bNotTooMany || CModelInfo::GetModelInfo(MI)->GetNumRefs() < 3)
                    return MI;
            }
        }
    }

    return -1;
}

void CLoadedCarGroup::SortBasedOnUsage()
{
    Int32 Num = CountMembers();

    bool bChangeMade = true;
    while (bChangeMade)
    {
        bChangeMade = false;
        for (Int32 C = 0; C < Num - 1; C++)
        {
            if (((CVehicleModelInfo *)CModelInfo::GetModelInfo(aMembers[C]))->GetNumTimesUsed() <
                ((CVehicleModelInfo *)CModelInfo::GetModelInfo(aMembers[C + 1]))->GetNumTimesUsed())
            {
                Int32 Temp = aMembers[C];
                aMembers[C] = aMembers[C + 1];
                aMembers[C + 1] = Temp;
                bChangeMade = true;
            }
        }
    }
}

Int32 CLoadedCarGroup::PickLeastUsedModel(Int32 MaxUsage)
{
    Int32 Num = CountMembers();

    Int32 MI = -1;
    Int32 BestRefs = 999;
    Int32 BestUsage = 999;

    for (Int32 C = 0; C < Num; C++)
    {
        if (CModelInfo::GetModelInfo(aMembers[C])->GetNumRefs() < BestRefs ||
            (CModelInfo::GetModelInfo(aMembers[C])->GetNumRefs() == BestRefs &&
             ((CVehicleModelInfo *)CModelInfo::GetModelInfo(aMembers[C]))->GetNumTimesUsed() < BestUsage))
        {
            MI = aMembers[C];
            BestRefs = CModelInfo::GetModelInfo(MI)->GetNumRefs();
            BestUsage = ((CVehicleModelInfo *)CModelInfo::GetModelInfo(MI))->GetNumTimesUsed();
        }
    }

    if (BestUsage <= MaxUsage)
        return MI;
    return -1;
}
