// Partial: declarations are added as decompiled units need them.
#pragma once

#include "PedType.h"
#include "../Core/dma.h"
#include "../Core/Game.h"
#include "../Maths/Vector.h"

class CObject;
class CPed;
class CVehicle;
class CVector;

// the world zone a ped group's models are read for (CPopulation::GetNumPedsInGroup, GetPedGroupPed)
enum
{
    POP_WORLD_ZONE_DEFAULT,
    POP_WORLD_ZONE_SF,
    POP_WORLD_ZONE_VEGAS,
    POP_WORLD_ZONES,
};

// a ped model's race (CPopulation::FindPedRaceFromName)
enum
{
    RACE_UNKNOWN,
    RACE_BLACK,
    RACE_WHITE,
    RACE_ORIENTAL,
    RACE_HISPANIC,
};

// CPopulation's ped and car groups: the type groups' (one for each world zone, but where m_TranslationArray shares
// one), the gangs' and the special ones after them, and the most models one group holds; a group's empty slots hold
// POP_GROUP_EMPTY_SLOT
#define NUM_PED_GROUPS 57
#define NUM_POP_PED_GROUPS 33  // m_TranslationArray's rows, the ped groups before the world zones
#define MAX_PEDS_IN_PED_GROUP 21
#define NUM_CAR_GROUPS 34
#define MAX_CARS_IN_CAR_GROUP 23
#define POP_GROUP_EMPTY_SLOT 2000
// the most models a CLoadedCarGroup holds
#define MAX_LOADED_CAR_GROUP_MEMBERS 23
// the most random peds, as Initialise sets it
#define POP_DEFAULT_MAX_PEDS 25
// gangs are kept this much further out than other peds
#define POP_GANG_EXTRA_DIST 30.0f
// ManagePed: the distances past which a random ped goes (always, unless it's culled extra far away, and when off
// screen), and how long a ped seen on screen keeps the larger range
#define POP_PED_REMOVAL_FAR_DIST 65.0f
#define POP_PED_REMOVAL_DIST 54.5f
#define POP_PED_REMOVAL_OFFSCREEN_DIST 25.0f
#define POP_COP_ONSCREEN_KEEP_TIME 10000
#define POP_PED_ONSCREEN_KEEP_TIME 4000
// how long a dead ped lies before it fades: normally, in a frenzy and in a gang war
#define POP_DEAD_PED_FADE_TIME 30000
// ManageAllPopulation's batches of the object and dummy pools (one a frame), and the free ped slots below which
// RemovePedsIfThePoolGetsFull removes one
#define POP_NUM_MANAGE_BATCHES 32
#define POP_MIN_FREE_PED_SLOTS 8

class CLoadedCarGroup
{
public:
    Int16 aMembers[MAX_LOADED_CAR_GROUP_MEMBERS];
    void Clear();
    void AddMember(Int32 NewMember);
    void RemoveMember(Int32 OldMember);
    Int32 GetMember(Int32 Member);
    Int32 CountMembers();
    Int32 PickRandomCar(bool bNotTooMany, const bool bOnlyPickNormalCars);
    Int32 PickLeastUsedModel(Int32 MaxUsage);
    void SortBasedOnUsage();
};

class CPopulation
{
public:
    static Int32 ms_nNumEmergency;
    static Int32 ms_nTotalCarPassengerPeds;
    static Int32 ms_nTotalCivPeds;
    static Int32 ms_nTotalGangPeds;
    static Int32 ms_nTotalPeds;
    static Int32 ms_nTotalMissionPeds;
    static bool m_bIsHospital;
    static bool m_bMoreCarsAndFewerPeds;
    static float PedDensityMultiplier;
    static void Initialise();
    static Int32 FindPedRaceFromName(char *NameString);
    static void ManageAllPopulation();
    static void LoadPedGroups();
    static void LoadCarGroups();
    static float FindDummyDistForModel(Int32 ModelIndex);
    static bool PedMICanBeCreatedAtAttractor(Int32 MI);
    static bool PedMICanBeCreatedInInterior(Int32 MI);
    static bool IsMale(const Int32 iOccupation);
    static bool IsFemale(const Int32 iOccupation);
    static bool IsSkateable(const CVector &vPos);
    static float PedCreationDistMultiplier();
    static bool IsSunbather(const Int32 iModelID);
    static Int32 FindSpecificDriverModelForCar_ToUse(Int32 CarMI);
    static void RemoveSpecificDriverModelsForCar(Int32 CarMI);
    static void RemoveAllRandomPeds();
    static void ConvertAllObjectsToDummyObjects();
    static void ConvertToDummyObject(CObject *pObject);
    static void ConvertToRealObject(class CDummyObject *pDummyObject);
    static bool TestRoomForDummyObject(CObject *pObject);
    static void RemovePedsIfThePoolGetsFull();
    static void ManageDummy(class CDummy *pDummy, const CVector &vecCentre);
    static void ManagePed(CPed *pPed, const CVector &vecCentre);
    static void ManageObject(CObject *pObj, const CVector &vecCentre);
    static void UpdatePedCount(CPed *pPed, UInt8 AddOrSub);
    static bool TestSafeForRealObject(class CDummyObject *pDummy);
    static Int32 MaxNumberOfPedsInUse;
    static Int32 NumMiamiViceCops;
    static UInt16 m_PedGroups[NUM_PED_GROUPS][MAX_PEDS_IN_PED_GROUP];
private:
    static Int16 m_nNumPedsInGroup[NUM_PED_GROUPS];
public:
    static UInt32 m_TranslationArray[NUM_POP_PED_GROUPS][POP_WORLD_ZONES];
    static Int32 CurrentWorldZone;
    static Int32 m_AllRandomPedsThisType;
    static Int32 ms_nNumGang[NUM_GANGS];
    static Int32 ms_nNumDealers;
    static Int32 ms_nNumCop;
    static Int32 ms_nNumCivMale;
    static Int32 ms_nNumCivFemale;
    static bool m_bOnlyCreateRandomGangMembers;
    static bool m_bDontCreateRandomGangMembers;
    static bool m_bDontCreateRandomCops;
    static CPed *AddPed(ePedType PedType, UInt32 PedOcc, const CVector &vecPosition, bool bGiveDefaultTask);
    static void RemovePed(CPed *pPed);
    static Int32 ChooseCivilianOccupation(bool bMustBeMale, bool bMustBeFemale, Int32 MustHaveAnimGroup,
                                          Int32 AvoidThisOccupation, Int32 compatibleWithThisPedStat, bool bOnlyOnFoots,
                                          bool bTestForUsedOccupations, bool bAtAttractor, char *pAttractorScriptName);
private:
    static UInt16 m_CarGroups[NUM_CAR_GROUPS][MAX_CARS_IN_CAR_GROUP];
    static Int16 m_nNumCarsInGroup[NUM_CAR_GROUPS];
public:
    static CLoadedCarGroup m_AppropriateLoadedCars;
    static CLoadedCarGroup m_InAppropriateLoadedCars;
    static CLoadedCarGroup m_LoadedBoats;
    // nothing defines or reads them yet
    static CVector RegenerationPoint_a;
    static CVector RegenerationPoint_b;
    static CVector RegenerationFront;
    static bool bZoneChangeHasHappened;
    static void Shutdown();
    static void Update();
    static void ManagePopulation();
    static bool8 ArePedStatsCompatible(int32 pedStat1, int32 pedStat2);
    static bool PedMICanBeCreatedAtThisAttractor(Int32 MI, char *pBrain);
    static int32 ChooseCivilianOccupationForVehicle(bool bMustBeMale, CVehicle *pVeh);
    static void MoveCarsAndPedsOutOfAbandonedZones();
    // declared only
    static void FindCollisionZoneForCoors(CVector *, Int32 *, eLevelName *);
    static bool IsPointInSafeZone(CVector *);
    static void FindClosestZoneForCoors(CVector *, Int32 *, eLevelName, eLevelName);
    // the group accessors
    static Int32 GetPedGroupPed(Int32 PedGroup, Int32 PedWithinGroup, Int32 WorldZone)
    {
        Int32 Result = m_PedGroups[m_TranslationArray[PedGroup][WorldZone]][PedWithinGroup];
        return Result;
    }
    static bool GetPedGroupPedIsEmpty(Int32 PedGroup, Int32 PedWithinGroup, Int32 WorldZone)
    {
        return m_PedGroups[m_TranslationArray[PedGroup][WorldZone]][PedWithinGroup] == POP_GROUP_EMPTY_SLOT;
    }
    static void SetPedGroupPed(Int32 TotalPedGroup, Int32 PedWithinGroup, Int32 MI)
    {
        m_PedGroups[TotalPedGroup][PedWithinGroup] = MI;
    }
    static void SetPedGroupPedIsEmpty(Int32 TotalPedGroup, Int32 PedWithinGroup)
    {
        m_PedGroups[TotalPedGroup][PedWithinGroup] = POP_GROUP_EMPTY_SLOT;
    }
    static Int32 GetCarGroupCar(Int32 CarGroup, Int32 CarWithinGroup)
    {
        return m_CarGroups[CarGroup][CarWithinGroup];
    }
    static bool GetCarGroupCarIsEmpty(Int32 CarGroup, Int32 CarWithinGroup)
    {
        return m_CarGroups[CarGroup][CarWithinGroup] == POP_GROUP_EMPTY_SLOT;
    }
    static void SetCarGroupCar(Int32 CarGroup, Int32 CarWithinGroup, Int32 MI)
    {
        m_CarGroups[CarGroup][CarWithinGroup] = MI;
    }
    static void SetCarGroupCarIsEmpty(Int32 CarGroup, Int32 CarWithinGroup)
    {
        m_CarGroups[CarGroup][CarWithinGroup] = POP_GROUP_EMPTY_SLOT;
    }
    static Int32 GetNumPedsInGroup(Int32 PedGroup, Int32 WorldZone)
    {
        return m_nNumPedsInGroup[m_TranslationArray[PedGroup][WorldZone]];
    }
    static void SetNumPedsInGroup(Int32 TotalPedGroup, Int32 Num)
    {
        m_nNumPedsInGroup[TotalPedGroup] = Num;
    }
    static Int32 GetNumCarsInGroup(Int32 CarGroup)
    {
        return m_nNumCarsInGroup[CarGroup];
    }
    static void SetNumCarsInGroup(Int32 CarGroup, Int32 Num);
    static bool IsCarInCarGroup(Int32 CarGroup, Int32 MI);
};

inline void CPopulation::SetNumCarsInGroup(Int32 CarGroup, Int32 Num)
{
    m_nNumCarsInGroup[CarGroup] = Num;
}

inline bool CPopulation::IsCarInCarGroup(Int32 CarGroup, Int32 MI)
{
    for (Int32 C = 0; C < m_nNumCarsInGroup[CarGroup]; C++)
    {
        if (m_CarGroups[CarGroup][C] == MI)
            return true;
    }
    return false;
}
