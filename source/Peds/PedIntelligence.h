// Partial: declarations are added as decompiled units need them.
#pragma once

#include <stddef.h>

#include "../Core/dma.h"
#include "../Event/EventGroup.h"
#include "../Maths/Vector.h"
#include "../EventHandler/EventHandler.h"
#include "../Task/TaskManager.h"
#include "../Task/TaskTimer.h"
#include "../Task/TaskTypes.h"

class C2dEffect;
class CEntity;
class CObject;
class CPed;
class CPedGroup;
class CPtrList;
class CTaskSimpleSwim;
class CVector;
class CVehicle;

class CEntityScanner
{
    friend class CPedIntelligence;
public:
    // ScanForEntitiesInRange's iScanType: which sector list it scans
    enum
    {
        VEHICLE_SCAN,
        PED_SCAN,
        OBJECT_SCAN,
    };
    enum
    {
        MAX_NUM_ENTITIES = 16
    };
    static const int ms_iScanPeriod;
protected:
    CTickCounter m_timer;  // 0x04
    CEntity *m_entities[MAX_NUM_ENTITIES];  // 0x0c
    CEntity *m_pClosestEntity;  // 0x4c
public:
    CEntityScanner();
    ~CEntityScanner();
    CEntity **GetEntitiesInRange() { return m_entities; }
    CTickCounter *GetTimer() { return &m_timer; }
protected:
    virtual void ScanForEntitiesInRange(const int iScanType, const CPed &ped);
    CEntity *GetClosestEntity() const { return m_pClosestEntity; }
public:
    void Clear();
};

class CVehicleScanner : public CEntityScanner
{
public:
    static const float ms_fRadius;
    CVehicleScanner() {}
    ~CVehicleScanner() {}
    void ScanForVehiclesInRange(const CPed &ped);
    CVehicle *GetClosestVehicleInRange() const;
};

class CPedScanner : public CEntityScanner
{
public:
    CPedScanner() {}
    ~CPedScanner() {}
    void ScanForPedsInRange(const CPed &ped);
    CPed *GetClosestPedInRange() const;
};

class CObjectScanner : public CEntityScanner
{
public:
    CObjectScanner() {}
    ~CObjectScanner() {}
    void ScanForObjectsInRange(const CPed &ped);
    CObject *GetClosestObjectInRange() const;
};

class CAttractorScanner
{
    friend class CPedIntelligence;
    bool m_bActivated;  // 0x00
    CTaskTimer m_timer;  // 0x04
    C2dEffect *m_pPreviousEffect;  // 0x10
    CEntity *m_pPreviousEntity;  // 0x14
    CEntity *m_entities[10];  // 0x18
    C2dEffect *m_effects[10];  // 0x40
    float m_minDistanceSquared[10];  // 0x68
public:
    ~CAttractorScanner();
    void Clear();
    void SetEffectInUse(C2dEffect *pEffect) { m_pPreviousEffect = pEffect; }
    C2dEffect *GetEffectInUse() const { return m_pPreviousEffect; }
    CTaskTimer *GetTimer() { return &m_timer; }
    CAttractorScanner();
    void ScanForAttractorsInRange(const CPed &ped);
    void Activate();
    void Pause(int32);
    void ScanForAttractorsInPtrList(CPtrList &ptrList, const CPed &ped);
    void AddEffect(C2dEffect *pEffect, CEntity *pEntity, const CPed &ped);
    void GetNearestAttractorInRange(C2dEffect *&pEffect, CEntity *&pEntity) const;
    static CPed *GetNearestPedNotUsingAttractor(const C2dEffect &effect);
    static bool GetClosestAttractorOfType(const CVector &pos, const float radius, const Int32 ModelIndexToFind,
                                          const int32 queueType, const char *pTriggeredScriptName,
                                          const bool bMustBeFree, const C2dEffect *pEffectToNeglect,
                                          C2dEffect *&pClosestEffect, CEntity *&pClosestEntity);
    static const int ms_iScanPeriod;
    static const int ms_iScanLatency;
};

class CPedPotentialCollisionScanner
{
public:
    static const float ms_fPedAvoidDistance;
    CPedPotentialCollisionScanner() {}
    ~CPedPotentialCollisionScanner() {}
    void ScanForPedPotentialCollisionEvents(const CPed &ped, CPed *pClosestPed) const;
};

class CVehiclePotentialCollisionScanner
{
    friend class CPedIntelligence;
public:
    static const float ms_fVehiclePotentialRunOverDistance;
    static const float ms_fVehicleThreatMultiplier;
    static const float ms_fMinAvoidSpeed;
    static const float ms_fMinAvoidScaredSpeed;
    static const float ms_fSlowDiveDist;
    static const float ms_fFastDiveDist;
    static const float ms_fVehicleAvoidDistance;
    static const float ms_fMinIntersectionLength;
    static const int ms_iPeriod;
private:
    CTaskTimer m_timer;
public:
    CVehiclePotentialCollisionScanner() {}
    ~CVehiclePotentialCollisionScanner() {}
    void ScanForVehiclePotentialCollisionEvents(const CPed &ped, CEntity **ppNearbyVehicles, const int iMaxNumVehicles);
    void ResetTimer()
    {
        if (m_timer.IsSet())
            m_timer.Set(CTimer::GetTimeInMilliseconds(), -1);
    }
    CTaskTimer *GetTimer() { return &m_timer; }
};

class CBuildingPotentialCollisionScanner
{
public:
    static const float ms_fLookAheadDistanceWalking;
    static const float ms_fLookAheadDistanceRunning;
    static const float ms_fNormalZThreshold;
    static const int ms_iPeriod;
private:
    CTaskTimer m_timer;
public:
    CBuildingPotentialCollisionScanner();
    ~CBuildingPotentialCollisionScanner() {}
    void SetTimer(const int);
    void ScanForBuildingPotentialCollisionEvents(const CPed &ped);
    CTaskTimer *GetTimer();
};

class CObjectPotentialCollisionScanner
{
    friend class CPedIntelligence;
public:
    static const float ms_fObjectAvoidDistance;
    static const float ms_fMinIntersectionLength;
    static const int ms_iPeriod;
private:
    CTaskTimer m_timer;
public:
    CObjectPotentialCollisionScanner() {}
    ~CObjectPotentialCollisionScanner() {}
    void ScanForObjectPotentialCollisionEvents(const CPed &ped);
    CTaskTimer *GetTimer() { return &m_timer; }
};

class CPedAcquaintanceScanner
{
    friend class CPedIntelligence;
public:
    static float ms_fThresholdDotProduct;
protected:
    CTaskTimer m_timer;  // 0x00
    bool m_bActivatedEverywhere;  // 0x0c
    bool m_bActivatedInVehicle;  // 0x0d
    bool m_bActivatedDuringScriptCommands;  // 0x0e
public:
    CPedAcquaintanceScanner(const bool bActivatedEverywhere, const bool bActivatedInVehicle,
                            const bool bActivatedDuringScriptCommands)
    {
        m_bActivatedEverywhere = bActivatedEverywhere;
        m_bActivatedInVehicle = bActivatedInVehicle;
        m_bActivatedDuringScriptCommands = bActivatedDuringScriptCommands;
    }
    ~CPedAcquaintanceScanner() {}
    void SetActivationState(const bool bActivatedEverywhere, const bool bActivatedInVehicle,
                            const bool bActivatedDuringScriptCommands)
    {
        m_bActivatedEverywhere = bActivatedEverywhere;
        m_bActivatedInVehicle = bActivatedInVehicle;
        m_bActivatedDuringScriptCommands = bActivatedDuringScriptCommands;
    }
    void FindClosestAcquaintance(CPed &ped, const int iAcquaintanceScanTypeExclusive, CEntity **ppNearbyPeds,
                                 const int iMaxNumPeds, CPed *&pAcquaintancePed, int &iAcquaintancePedScanType);
    void SetTimer(int32 msTime);
    CTaskTimer *GetTimer() { return &m_timer; }
    bool IsScanPermitted(const CPed &ped) const;
    static bool CanJoinLARiot(const CPed &ped, const CPed &otherPed);
    static int ms_iAcquaintanceScanPeriod;
    static int ms_iAcquaintanceLatencyPeriodDefinite;
    static int ms_iAcquaintanceLatencyPeriodMaybe;
    void ScanForPedAcquaintanceEvents(CPed &ped, CEntity **ppNearbyPeds, const int iMaxNumPeds);
protected:
    int ScanAcquaintanceTypes(const CPed &ped, const int iAcquaintanceScanTypeExclusive, const int iAddedType,
                              CPed *pOtherPed, CPed *&pAcquaintancePed, int &iAcquaintancePedScanType);
    bool AddAcquaintanceEvent(const CPed &ped, const int iAcquaintanceType, CPed *pAcquaintancePed);
};

class CSexyPedScanner
{
    friend class CPedIntelligence;
    CTaskTimer m_timer;
private:
    bool IsScanPermitted(const CPed &ped) const;
public:
    static const int32 ms_iScanPeriod;
    static const int32 ms_iSexyPedLatencyPeriod;
    static const int32 ms_fSexyPedRange;
    CSexyPedScanner() {}
    ~CSexyPedScanner() {}
    void ScanForSexyPedEvents(const CPed &ped, CEntity **ppNearbyPeds, const int iMaxNumPeds);
    CTaskTimer *GetTimer() { return &m_timer; }
};

class CVehicleThreats
{
    int m_threats[4];
public:
    CVehicleThreats();
    ~CVehicleThreats() {}
    void Add(const int);
    bool IsThreat(const CVehicle &) const { return false; }
};

class CVehicleThreatScanner
{
public:
    CVehicleThreatScanner();
    ~CVehicleThreatScanner() {}
    void ScanForVehicleThreatEvents(const CPed &ped, const CVehicleThreats &vehicleThreats, CEntity **ppNearbyVehicles,
                                    const int iMaxNumVehicles, CEventGroup *pEventGroup) const;
};

class CNearbyFireScanner
{
    friend class CPedIntelligence;
    CTaskTimer m_timer;
public:
    static const int ms_iLatencyPeriod;
    static const float ms_fNearbyFireRange;
    static const float ms_fPotentialWalkIntoFireRange;
    CNearbyFireScanner() {}
    ~CNearbyFireScanner() {}
    void ScanForNearbyFires(const CPed &ped);
    CTaskTimer *GetTimer() { return &m_timer; }
};

// 0x18 bytes, from 0x174 of CPedIntelligence; healths kept in bytes
class CMentalState
{
public:
    enum
    {
        ANGER_LOW = 3,
        ANGER_HIGH = 6,
    };
    enum
    {
        HEALTH_LOW = 50,
        HEALTH_REALLY_LOW = 10,
        CAR_HEALTH_LOW = 600,
        CAR_HEALTH_REALLY_LOW = 300,
    };
    enum
    {
        ANGER_RECOVERY_TIME = 3000,
    };
private:
    uint8 m_iAngerAtPlayer;  // 0x00
    uint8 m_iLastAngerAtPlayer;  // 0x01
    CTaskTimer m_angerTimer;  // 0x04
    uint8 m_iHealth;  // 0x10
    uint8 m_iLastHealth;  // 0x11
    uint8 m_iCarHealth;  // 0x12
    uint8 m_iLastCarHealth;  // 0x13
    uint8 m_bInCarLastTime;  // 0x14
public:
    CMentalState()
        : m_iAngerAtPlayer(0),
          m_bInCarLastTime(false)
    {
        m_angerTimer.Set(CTimer::GetTimeInMilliseconds(), 0);
    }
    ~CMentalState() {}
    void IncrementAnger(const int iAnger)
    {
        if (m_angerTimer.IsOutOfTime())
        {
            m_angerTimer.Set(CTimer::GetTimeInMilliseconds(), ANGER_RECOVERY_TIME);
            m_iAngerAtPlayer += iAnger;
        }
    }
    void Process(const CPed &ped);
};

// 0xd4 bytes, from 0x18c of CPedIntelligence
class CEventScanner
{
    friend class CPedIntelligence;
public:
    // ScanForEventsNow's iScanType: which scanner to run at once
    enum
    {
        VEHICLE_POTENTIAL_COLLISION_SCAN,
        BUILDING_POTENTIAL_COLLISION_SCAN,
        OBJECT_POTENTIAL_COLLISION_SCAN,
        PED_POTENTIAL_COLLISION_SCAN,
        ATTRACTOR_SCAN,
        PED_ACQUAINTANCE_SCAN,
        SEXY_PED_SCAN,
    };
private:
    int32 m_startTime;  // 0x00
    CVehiclePotentialCollisionScanner m_vehicleCollisionScanner;  // 0x04
    CObjectPotentialCollisionScanner m_objectCollisionScanner;  // 0x10
    CAttractorScanner m_attractorScanner;  // 0x1c
    CPedAcquaintanceScanner m_acquaintanceScanner;  // 0xac
    CSexyPedScanner m_sexyPedScanner;  // 0xbc
    CNearbyFireScanner m_fireScanner;  // 0xc8
public:
    CEventScanner();
    ~CEventScanner();
    void Clear();
    void ScanForEventsNow(const CPed &ped, const int iScanType);
    void ScanForEvents(CPed &ped);
    static uint32 m_sDeadPedWalkingTimer;
};

class CPedStuckChecker
{
    CVector m_vecPreviousPos;  // 0x00
    uint16 m_nStuckCounter;  // 0x0c
    uint16 m_nStuck;  // 0x0e
public:
    CPedStuckChecker();
    bool TestPedStuck(CPed *pPed, CEventGroup *pEventGroup);
    uint16 IsPedStuck() { return m_nStuck; }
    void ClearPedStuck()
    {
        m_nStuckCounter = 0;
        m_nStuck = 0;
    }
    // m_nStuck's values
    enum
    {
        PED_NOT_STUCK,
        PED_STUCK_STAND_FOR_JUMP,
        PED_STUCK_JUMP_FALLOFF_SIDE,
    };
};

class CCollisionEventScanner
{
public:
    bool m_bAlreadyHitByCar;  // 0x00
    static const float ms_fMinVelToDamagePedSqr;
    static const float ms_fTrailerMinVelToDamagePedSqr;
    CCollisionEventScanner() { m_bAlreadyHitByCar = false; }
    ~CCollisionEventScanner() {}
    void SetHitByCar() { m_bAlreadyHitByCar = true; }
    void ScanForCollisionEvents(CPed &ped, CEventGroup *pEventGroup);
};

class CDecision
{
    friend class CDecisionMaker;
public:
    // the responses one decision chooses among
    enum
    {
        MAX_NUM_CHOICES = 6
    };
private:
    CTaskTypes::eTaskType m_tasks[MAX_NUM_CHOICES];  // 0x00
    uint8 m_probs[MAX_NUM_CHOICES][4];  // 0x18: per event source (CEventSource's EVENT_SOURCE_*)
    bool m_bools[MAX_NUM_CHOICES][2];  // 0x30: whether the response applies on foot, in a vehicle
public:
    CDecision();
    CDecision(const CDecision &);
    CDecision &operator=(const CDecision &src)
    {
        From(src);
        return *this;
    }
    void Set(int *pTasks, float (*probs)[4], int (*bools)[2], float (*facialProbs)[6]);
    void Add(const int iTaskType, float *pProbs, int *pBools);
    void SetDefault();
    bool HasResponse() const;
private:
    void From(const CDecision &src);
    void MakeDecision(const int iEventSourceType, const bool bInVehicle, const int iTaskTypeToReject1,
                      const int iTaskTypeToReject2, const int iTaskTypeToReject3, const int iTaskTypeToSeek,
                      int16 &iTask, int16 &iFacialTask) const;
};

class CDecisionSimple
{
    CTaskTypes::eTaskType m_tasks[CDecision::MAX_NUM_CHOICES];  // 0x00
    float m_probs[CDecision::MAX_NUM_CHOICES];  // 0x18
    int m_iSize;  // 0x30
public:
    CDecisionSimple()
    {
        for (int i = 0; i < CDecision::MAX_NUM_CHOICES; i++)
        {
            m_tasks[i] = CTaskTypes::TASK_NONE;
            m_probs[i] = 0;
        }
    }
    CDecisionSimple(const CDecisionSimple &);
    ~CDecisionSimple() {}
    CDecisionSimple &operator=(const CDecisionSimple &);
    void Set(int *pTasks, uint8 *pProbs, const int iSize);
    void SetDefault();
    void MakeDecision(const int iTaskTypeToSeek, int16 &iTaskType, int &index) const;
private:
    void From(const CDecisionSimple &);
};

class CDecisionMaker
{
    friend class CDecisionMakerTypes;
public:
    // one decision per event the decision makers respond to (m_eventIndices' values)
    enum
    {
        MAX_NUM_DECISIONS = 41
    };
private:
    CDecision m_decisions[MAX_NUM_DECISIONS];
public:
    CDecisionMaker() { SetDefault(); }
    CDecisionMaker(const CDecisionMaker &);
    ~CDecisionMaker() {}
    CDecisionMaker &operator=(const CDecisionMaker &src);
    void AddDecision(const int index, const CDecision &decision);
    void FlushDecision(const int index);
    void AddEventResponse(const int index, const int iTaskType, float *pProbs, int *pBools);
    void SetDefault();
    bool HasResponse(const int index) const;
private:
    void From(const CDecisionMaker &src);
    void MakeDecision(const int index, const int iEventSourceType, const bool bInVehicle, const int iTaskTypeToReject1,
                      const int iTaskTypeToReject2, const int iTaskTypeToReject3, const int iTaskTypeToSeek,
                      int16 &iTask, int16 &iFacialTask) const;
};

class CDecisionMakerTypes
{
public:
    enum
    {
        DECISION_MAKER_PED_GROUPMEMBER,
        DECISION_MAKER_PED_COP,
        DECISION_MAKER_PED_RANDOM1,
        DECISION_MAKER_PED_RANDOM2,
        DECISION_MAKER_PED_RANDOM3,
        DECISION_MAKER_PED_FIREMAN,
        DECISION_MAKER_PED_EMPTY,
        DECISION_MAKER_PED_INDOORS,
        DECISION_MAKER_GROUP_RANDOM_AGGRESSIVE,
        DECISION_MAKER_GROUP_RANDOM_PASSIVE,
        DECISION_MAKER_MISSION0,
        DECISION_MAKER_MISSION1,
        DECISION_MAKER_MISSION2,
        DECISION_MAKER_MISSION3,
        DECISION_MAKER_MISSION4,
        DECISION_MAKER_MISSION5,
        DECISION_MAKER_MISSION6,
        DECISION_MAKER_MISSION7,
        DECISION_MAKER_MISSION8,
        DECISION_MAKER_MISSION9,
        MAX_NUM_DECISION_MAKER_TYPES
    };
    enum
    {
        DEFAULT_DECISION_MAKER = -1,
        PLAYER_DECISION_MAKER = -2
    };
    int m_iNoOfDecisionMakers;  // 0x0000
    CDecisionMaker m_decisionMakers[MAX_NUM_DECISION_MAKER_TYPES];  // 0x0004
    static bool m_bIsActive[MAX_NUM_DECISION_MAKER_TYPES];
    static UInt16 ScriptReferenceIndex[MAX_NUM_DECISION_MAKER_TYPES];
    static uint8 m_types[MAX_NUM_DECISION_MAKER_TYPES];
private:
    int m_eventIndices[96];  // 0xc034
    CDecisionMaker m_defaultRandomPedDecisionMaker;  // 0xc1b4
    CDecisionMaker m_defaultMissionPedDecisionMaker;  // 0xcb50
    CDecisionMaker m_defaultPlayerPedDecisionMaker;  // 0xd4ec
    CDecisionMaker m_defaultRandomPedGroupDecisionMaker;  // 0xde88
    CDecisionMaker m_defaultMissionPedGroupDecisionMaker;  // 0xe824
    static CDecisionMakerTypes *m_pPedDecisionTypes;
public:
    static CDecisionMakerTypes *GetDecisionMakerTypes()
    {
        if (!m_pPedDecisionTypes)
            m_pPedDecisionTypes = new CDecisionMakerTypes;
        return m_pPedDecisionTypes;
    }
    ~CDecisionMakerTypes();
    void Init() { Flush(); }
    void Flush();
    // no indexToReplace: takes the first free slot
    int AddDecisionMaker(const CDecisionMaker &decisionMaker, const uint8 iType, const Bool8 bDecisionMakerForMission);
    void RemoveDecisionMaker(const int iDecisionMakerIndex);
    int CopyDecisionMaker(const int index, const int iType, const Bool8 bDecisionMakerForMission);
    void FlushDecisionMakerEventResponse(const int iDecisionMakerIndex, const int iEventType);
    void AddEventResponse(const int iDecisionMakerIndex, const int iEventType, const int iTaskType, float *pProbs,
                          int *pBools);
    void SetDefaultRandomPedDecisionMaker(const CDecisionMaker &decisionMaker);
    void SetDefaultMissionPedDecisionMaker(const CDecisionMaker &decisionMaker);
    void SetDefaultPlayerPedDecisionMaker(const CDecisionMaker &decisionMaker);
    void SetDefaultRandomPedGroupDecisionMaker(const CDecisionMaker &decisionMaker);
    void SetDefaultMissionPedGroupDecisionMaker(const CDecisionMaker &decisionMaker);
    void MakeDecision(const CPed &ped, const int iEventType, const int iEventSourceType, const bool bInVehicle,
                      const int iTaskToAvoid1, const int iTaskToAvoid2, const int iTaskToAvoid3, const int iTaskToSeek,
                      const bool bUseInGroupDecisionMaker, int16 &iTaskType, int16 &iFacialTaskType) const;
    int MakeDecision(const CPedGroup &pedGroup, const int iEventType, const int iEventSourceType, const bool bInVehicle,
                     const int iTaskToAvoid1, const int iTaskToAvoid2, const int iTaskToAvoid3,
                     const int iTaskToSeek) const;
    bool HasResponse(const CPed &ped, const int *pEventTypes, const int iNoOfEventTypes) const;
    void LoadEventIndices();
    int GetEventIndex(const int iEventType) const;
private:
    CDecisionMakerTypes()
        : m_iNoOfDecisionMakers(0)
    {
        for (int i = 0; i < MAX_NUM_DECISION_MAKER_TYPES; i++)
        {
            m_bIsActive[i] = false;
            ScriptReferenceIndex[i] = 1;
            m_types[i] = 0;
        }
    }
    void LoadEventIndices(int *pMap, const char *pName);
};

inline CDecisionMaker &CDecisionMaker::operator=(const CDecisionMaker &src)
{
    From(src);
    return *this;
}

inline void CDecisionMaker::MakeDecision(const int index, const int iEventSourceType, const bool bInVehicle,
                                         const int iTaskTypeToReject1, const int iTaskTypeToReject2,
                                         const int iTaskTypeToReject3, const int iTaskTypeToSeek, int16 &iTask,
                                         int16 &iFacialTask) const
{
    const CDecision &decision = m_decisions[index];
    decision.MakeDecision(iEventSourceType, bInVehicle, iTaskTypeToReject1, iTaskTypeToReject2, iTaskTypeToReject3,
                          iTaskTypeToSeek, iTask, iFacialTask);
}

inline void CDecisionMaker::AddDecision(const int index, const CDecision &decision)
{
    m_decisions[index] = decision;
}

inline void CDecisionMaker::FlushDecision(const int index)
{
    m_decisions[index].SetDefault();
}

inline void CDecisionMaker::AddEventResponse(const int index, const int iTaskType, float *pProbs, int *pBools)
{
    m_decisions[index].Add(iTaskType, pProbs, pBools);
}

inline bool CDecisionMaker::HasResponse(const int index) const
{
    const CDecision &decision = m_decisions[index];
    return decision.HasResponse();
}

inline void CDecisionMaker::SetDefault()
{
    int i;
    for (i = 0; i < MAX_NUM_DECISIONS; i++)
    {
        m_decisions[i].SetDefault();
    }
}

inline void CDecisionMakerTypes::Flush()
{
}

inline void CDecisionMaker::From(const CDecisionMaker &src)
{
    int i;
    for (i = 0; i < MAX_NUM_DECISIONS; i++)
    {
        m_decisions[i] = src.m_decisions[i];
    }
}

inline void CDecisionMakerTypes::SetDefaultRandomPedDecisionMaker(const CDecisionMaker &decisionMaker)
{
    m_defaultRandomPedDecisionMaker = decisionMaker;
}

inline void CDecisionMakerTypes::SetDefaultMissionPedDecisionMaker(const CDecisionMaker &decisionMaker)
{
    m_defaultMissionPedDecisionMaker = decisionMaker;
}

inline void CDecisionMakerTypes::SetDefaultPlayerPedDecisionMaker(const CDecisionMaker &decisionMaker)
{
    m_defaultPlayerPedDecisionMaker = decisionMaker;
}

inline void CDecisionMakerTypes::SetDefaultRandomPedGroupDecisionMaker(const CDecisionMaker &decisionMaker)
{
    m_defaultRandomPedGroupDecisionMaker = decisionMaker;
}

inline void CDecisionMakerTypes::SetDefaultMissionPedGroupDecisionMaker(const CDecisionMaker &decisionMaker)
{
    m_defaultMissionPedGroupDecisionMaker = decisionMaker;
}

inline int CDecisionMakerTypes::GetEventIndex(const int iEventType) const
{
    return m_eventIndices[iEventType];
}

class CDecisionMakerTypesFileLoader
{
public:
    static char *ms_ped_DM_Names[];
    static char *ms_grp_DM_Names[];
    CDecisionMakerTypesFileLoader();
    ~CDecisionMakerTypesFileLoader();
    static void LoadDefaultDecisionMaker();
    // no indexToReplace
    static int LoadDecisionMaker(const char *pFileName, const uint8 iType, const Bool8 bDecisionMakerForMission);
    static bool LoadDecisionMaker(const char *pFileName, CDecisionMaker &decisionMaker);
    static void UnloadDecisionMaker(const int iDecisionMakerIndex);
    static void ReStart();
    static void GetPedDMName(const int index, char *pName);
    static void GetGrpDMName(const int index, char *pName);
};

class CPedIntelligence
{
    friend class CRunningScript;
    CPed *m_pPed;
    CTaskManager m_taskManager;
    CEventHandler m_eventHandler;  // 0x34
    CEventGroup m_eventGroup;  // 0x68
    int m_iDecisionMakerType;  // 0xB4
    int m_iDecisionMakerTypeInGroup;  // 0xB8
    float m_fHearingRange;  // 0xBC
    float m_fSeeingRange;  // 0xC0
    int m_iMaxNumFriendsToInform;  // 0xC4
    float m_fMaxInformFriendDistance;  // 0xC8
    float m_fFollowNodeThresholdDistance;  // 0xCC
    int8 m_iNextEventResponseSequence;  // 0xD0
    uint8 m_iHighestPriorityEventType;  // 0xD1
    uint8 m_iHighestPriorityEventPriority;  // 0xD2
    CVehicleScanner m_vehicleScanner;  // 0xD4
    CPedScanner m_pedScanner;  // 0x124
    CMentalState m_mentalState;  // 0x174
    CEventScanner m_eventScanner;  // 0x18C
    CCollisionEventScanner m_collisionEventScanner;  // 0x260
    CPedStuckChecker m_stuckChecker;  // 0x264
    int m_iStaticCounter;  // 0x274
    uint32 m_iNumFramesWithoutCollision;  // 0x278
    CVector m_vPedPositionAtFirstCollision;  // 0x27C
    CEntity *m_pInterestingEntities[3];  // 0x288
public:
    CPedIntelligence(CPed *pPed);
    ~CPedIntelligence();
    static void *operator new(size_t nSize);
    static void *operator new(size_t nSize, int32 index);
    static void operator delete(void *pVoid);
    static void operator delete(void *pVoid, int32 index);
    float CanSeeEntityWithLights(const CEntity *pTargetEnt, bool bHasSeenEnt) const;
    void ProcessFirst();
    static const int ms_iStaticCounterStuckCount;
    static const float ms_fSenseRange;
    static const float ms_fSenseRangeOfMissionPeds;
    static const float ms_fSenseRangeOfGangPeds;
    static const float ms_fFollowNodeThresholdDistance;
    static int ms_iDesiredMoveState;
    int GetCurrentEventType() const { return m_eventHandler.GetCurrentEventType(); }
    CEvent *GetCurrentEvent() const { return m_eventHandler.GetCurrentEvent(); }
    int GetNumEventsInQueue() const { return m_eventGroup.GetNumEventsInQueue(); }
    int GetStaticCounter() const { return m_iStaticCounter; }
    CEventScanner *GetEventScanner() { return &m_eventScanner; }
    float GetSenseRange() const { return MAX(m_fHearingRange, m_fSeeingRange); }
    void SetInformRespectedFriends(const float f, const int N)
    {
        m_fMaxInformFriendDistance = f;
        m_iMaxNumFriendsToInform = N;
    }
    int GetMaxNumRespectedFriendsToInform() const { return m_iMaxNumFriendsToInform; }
    float GetMaxInformRespectedFriendDistance() const { return m_fMaxInformFriendDistance; }
    void SetFollowNodeThresholdDistance(const float f) { m_fFollowNodeThresholdDistance = f; }
    void FlushIntelligence();
    int CountTasks(SArray<CTask *> &) const;
    int CountEvents() const;
    class CEntity **GetNearbyPeds() { return m_pedScanner.GetEntitiesInRange(); }
    void AddTaskPrimary(CTask *pTask, const bool bForce)
    {
        m_taskManager.SetTask(pTask, TASK_PRIORITY_PRIMARY, bForce);
    }
    CTask *GetTaskSecondaryFacialComplex() const { return m_taskManager.GetTaskSecondary(TASK_SECONDARY_FACIAL_COMPLEX); }
    float GetFollowNodeThresholdDistance() const { return m_fFollowNodeThresholdDistance; }
    class CEntity **GetNearbyVehicles() { return m_vehicleScanner.GetEntitiesInRange(); }
    int GetMaxNumVehiclesInRange() const { return CEntityScanner::MAX_NUM_ENTITIES; }
    void SetPedDecisionMakerType(const int iType);
    int GetPedDecisionMakerType() const { return m_iDecisionMakerType; }
    CTaskManager &GetTaskManager() { return m_taskManager; }
    void AddTaskDefault(CTask *pTask, const bool bForce) { m_taskManager.SetTask(pTask, TASK_PRIORITY_DEFAULT, bForce); }
    void AddTaskSecondarySay(CTask *pTask) { m_taskManager.SetTaskSecondary(pTask, TASK_SECONDARY_SAY); }
    void AddTaskSecondaryAttack(CTask *pTask) { m_taskManager.SetTaskSecondary(pTask, TASK_SECONDARY_ATTACK); }
    void AddTaskSecondaryFacialComplex(CTask *pTask)
    {
        m_taskManager.SetTaskSecondary(pTask, TASK_SECONDARY_FACIAL_COMPLEX);
    }
    void AddTaskSecondaryPartialAnim(CTask *pTask) { m_taskManager.SetTaskSecondary(pTask, TASK_SECONDARY_PARTIAL_ANIM); }
    void AddTaskSecondaryIK(CTask *pTask) { m_taskManager.SetTaskSecondary(pTask, TASK_SECONDARY_IK); }
    void AddTaskSecondary(CTask *pTask, const int iType) { m_taskManager.SetTaskSecondary(pTask, iType); }
    int GetNextEventResponseSequence() const { return m_iNextEventResponseSequence; }
    void StopTimers(const CEvent *pEvent) { m_taskManager.StopTimers(pEvent); }
    CTask *GetTaskPhysResponse() const { return m_taskManager.GetTask(TASK_PRIORITY_PHYSICAL_RESPONSE); }
    CTask *GetTaskEventResponse() const
    {
        CTask *p = m_taskManager.GetTask(TASK_PRIORITY_PHYSICAL_RESPONSE);
        if (p == NULL)
            p = m_taskManager.GetTask(TASK_PRIORITY_EVENT_RESPONSE_TEMP);
        if (p == NULL)
            p = m_taskManager.GetTask(TASK_PRIORITY_EVENT_RESPONSE_NONTEMP);
        return p;
    }
    CTask *GetTempTaskEventResponse() const { return m_taskManager.GetTask(TASK_PRIORITY_EVENT_RESPONSE_TEMP); }
    CTask *GetNonTempTaskEventResponse() const
    {
        CTask *p = m_taskManager.GetTask(TASK_PRIORITY_PHYSICAL_RESPONSE);
        if (p == NULL)
            p = m_taskManager.GetTask(TASK_PRIORITY_EVENT_RESPONSE_NONTEMP);
        return p;
    }
    CTask *GetTaskPrimary() const { return m_taskManager.GetTask(TASK_PRIORITY_PRIMARY); }
    CTask *GetTaskDefault() const { return m_taskManager.GetTask(TASK_PRIORITY_DEFAULT); }
    CTask *GetTaskSecondaryDuck() const { return m_taskManager.GetTaskSecondary(TASK_SECONDARY_DUCK); }
    CTask *GetTaskSecondarySay() const { return m_taskManager.GetTaskSecondary(TASK_SECONDARY_SAY); }
    void ClearTaskEventResponse() { m_taskManager.ClearTaskEventResponse(); }
    CTask *GetTaskSecondaryAttack() const { return m_taskManager.GetTaskSecondary(TASK_SECONDARY_ATTACK); }
    uint16 IsPedStuckInAir() { return m_stuckChecker.IsPedStuck(); }
    CTask *GetTaskSecondaryPartialAnim() const { return m_taskManager.GetTaskSecondary(TASK_SECONDARY_PARTIAL_ANIM); }
    CTask *GetTaskSecondaryIK() const { return m_taskManager.GetTaskSecondary(TASK_SECONDARY_IK); }
    CTask *GetTaskSecondary(const int iType) const { return m_taskManager.GetTaskSecondary(iType); }
    void IncrementAngerAtPlayer(const int iAnger) { m_mentalState.IncrementAnger(iAnger); }
    CTask *GetTaskActive() const { return m_taskManager.GetActiveTask(); }
    CTask *GetTaskActiveSimplest() const { return m_taskManager.GetSimplestActiveTask(); }
    bool HasTaskSecondary(const CTask *pTask) const { return m_taskManager.HasTaskSecondary(pTask); }
    void ClearTasks(const bool bClearMainTask, const bool bClearSecondaryTask);
    void FlushImmediately(const bool bRestartDefaultTasks);
    CEvent *AddEvent(CEvent &rEvent, const bool bForcePersistence)
    {
        return m_eventGroup.Add(rEvent, bForcePersistence);
    }
    void RemoveEvent(CEvent *pEvent) { m_eventGroup.Remove(pEvent); }
    CEvent *GetEventOfType(const int iEventType) const { return m_eventGroup.GetEventOfType(iEventType); }
    bool HasEvent(const CEvent *pEvent) const { return m_eventGroup.HasEvent(pEvent); }
    void TickEvents() { m_eventGroup.TickEvents(); }
    void RemoveInvalidEvents(bool bEverythingButScriptEvents)
    {
        m_eventGroup.RemoveInvalidEvents(bEverythingButScriptEvents);
    }
    void ReorganiseEvents() { m_eventGroup.Reorganise(); }
    CEvent *GetHighestPriorityEvent() const { return m_eventGroup.GetHighestPriorityEvent(); }
    bool IsFriendlyWith(const CPed &otherPed) const;
    bool IsThreatenedBy(const CPed &otherPed) const;
    CPed *GetClosestPedInRange() const { return m_pedScanner.GetClosestPedInRange(); }
    CVehicle *GetClosestVehicleInRange() const { return m_vehicleScanner.GetClosestVehicleInRange(); }
    void Process();
    void ProcessAfterPreRender();
    void ProcessEventHandler();
    void RecordEventForScript(const int iEventType, const int iEventPriority);
    uint8 GetRecordedEventForScript() const { return m_iHighestPriorityEventType; }
    void ClearPedStuckInAir() { m_stuckChecker.ClearPedStuck(); }
    bool IsPedGoingForCarDoor();
    class CTaskSimpleFight *GetTaskFighting() const;
    int GetPedDecisionMakerTypeInGroup() const { return m_iDecisionMakerTypeInGroup; }
    CMentalState &GetMentalState() { return m_mentalState; }
    void AddTaskSecondaryDuck(CTask *pTask) { m_taskManager.SetTaskSecondary(pTask, TASK_SECONDARY_DUCK); }
    CTask *FindTaskEventResponseByType(const int iType) const
    {
        CTask *p = m_taskManager.FindTaskByType(TASK_PRIORITY_EVENT_RESPONSE_TEMP, iType);
        if (!p)
            p = m_taskManager.FindTaskByType(TASK_PRIORITY_EVENT_RESPONSE_NONTEMP, iType);
        return p;
    }
    CTask *FindTaskPrimaryByType(const int iType) const { return m_taskManager.FindTaskByType(TASK_PRIORITY_PRIMARY, iType); }
    CTask *FindTaskDefaultByType(const int iType) const { return m_taskManager.FindTaskByType(TASK_PRIORITY_DEFAULT, iType); }
    CTask *FindTaskByType(const int iType) const;
    int GetMoveStateFromGoToTask() const;
    CVehicle *IsInACarOrEnteringOne();
    class CTaskSimpleUseGun *GetTaskUseGun() const;
    CTask *FindTaskActiveByType(const int iType) const { return m_taskManager.FindActiveTaskByType(iType); }
    CTaskSimpleSwim *GetTaskSwim() const;
    void SetTaskDuckSecondary(uint16 nTime);
    void SetPedThreatScannerActivationState(const bool bActivatedEverywhere, const bool bActivatedInVehicle,
                                            const bool bActivatedDuringScriptCommands)
    {
        m_eventScanner.m_acquaintanceScanner.SetActivationState(bActivatedEverywhere, bActivatedInVehicle,
                                                                bActivatedDuringScriptCommands);
    }
    class CTaskSimpleHoldEntity *GetTaskHold(const bool bOnlyReturnSecondaryTask) const;
    class CTaskSimpleJetPack *GetTaskJetPack() const;
    class CTaskSimpleInAir *GetTaskInAir() const;
    class CTaskSimpleClimb *GetTaskClimb() const;
    void SetPedDecisionMakerTypeInGroup(const int iType);
    void RestorePedDecisionMakerType();
    void AddTaskPhysResponse(CTask *pTask, const bool bForce);
    void AddTaskEventResponseTemp(CTask *pTask, const bool bForce);
    void AddTaskEventResponseNonTemp(CTask *pTask, const bool bForce);
    void AddTaskPrimaryMaybeInGroup(CTask *pTask, const bool bAcceptWhenDead);
    int GetMaxNumPedsInRange() const { return CEntityScanner::MAX_NUM_ENTITIES; }
    bool IsRespondingToEvent(const int iEventType) const;
    CCollisionEventScanner *GetCollisionScanner() { return &m_collisionEventScanner; }
    void SetHearingRange(const float fRange);
    void SetSeeingRange(const float fRange);
    bool IsInHearingRange(const CVector &vTarget) const;
    bool IsInSeeingRange(const CVector &vTarget) const;
    bool FindRespectedFriendInInformRange();
    class CTaskSimpleThrowProjectile *GetTaskThrow() const;
    bool GetUsingParachute() const;
    void ClearTaskDuckSecondary();
    void ActivateEffectScanner();
    void DeActivateEffectScanner();
    C2dEffect *GetEffectInUse() const;
    void SetEffectInUse(C2dEffect *pEffect);
    class CTaskSimpleDuck *GetTaskDuck(bool bSecondaryVersionOnly) const;
    static bool8 AreFriends(const CPed &ped1, const CPed &ped2);
    bool Respects(const CPed &otherPed) const;
    bool IsInSeeingRange(CEntity *entity) const;
    void ProcessAfterProcCol();
    bool IsPedGoingSomewhereOnFoot() const;
    bool TestForStealthKill(CPed *pTargetPed, bool bAboutToDoKill);
    bool8 HasInterestingEntites();
    bool8 IsInterestingEntity(CEntity *pEntity);
    void LookAtInterestingEntities();
    void AddInterestingEntity(CEntity *pEntity);
    bool8 RemoveInterestingEntity(CEntity *pEntity);
    void RemoveAllInterestingEntities();
    friend class CDecisionMakerTypes;
private:
    static const uint32 ms_iNumCollisionFramesTolerance;
    static const float ms_iStaticCountColPosToleranceSqr;
private:
    void ProcessStaticCounter();
public:
    bool HasEventOfType(const CEvent *pEvent) const { return m_eventGroup.HasEventOfType(pEvent); }
    static void SortAndStaggerAllPedsEventScannerTimers();
};
