#include "Wanted.h"
// placed by the original's layout, not Android's list: ahead of the unit's functions, CPlaceable::GetPosition's body
// holds IsClosestCop and ComputePursuitCopToDisplace a pass, as the original emits them (5627d0, 562b00)
#include "Placeable.h"
#include <stdio.h>
#include <float.h>
#include "Game.h"
#include "Pools.h"
#include "Stats.h"
#include "Timer.h"
#include "player.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Control/cheat.h"
#include "../Control/darkel.h"
#include "../Control/gamelogic.h"
#include "../Control/gangwars.h"
#include "../Maths/Maths.h"
#include "../Peds/PedType.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/copped.h"
#include "../Renderer/weather.h"
#include "../Vehicles/Heli.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Vehicles/Vehicle.h"
#include "ModelIds.h"

eWantedLevel CWanted::MaximumWantedLevel = WANTED_LEVEL6;
int32 CWanted::nMaximumWantedLevel = WANTED_POINTS_MAX;
bool CWanted::bUseNewsHeliInAdditionToPolice;

void CWanted::InitialiseStaticVariables()
{
    MaximumWantedLevel = WANTED_LEVEL6;
    nMaximumWantedLevel = WANTED_POINTS_MAX;
    bUseNewsHeliInAdditionToPolice = false;
}

void CWanted::SetMaximumWantedLevel(Int32 NewMaxLev)
{
    switch (NewMaxLev)
    {
    case WANTED_LEVEL1:
        MaximumWantedLevel = WANTED_LEVEL1;
        nMaximumWantedLevel = WANTED_POINTS_MAX_LEVEL1;
        break;
    case WANTED_LEVEL2:
        MaximumWantedLevel = WANTED_LEVEL2;
        nMaximumWantedLevel = WANTED_POINTS_MAX_LEVEL2;
        break;
    case WANTED_LEVEL3:
        MaximumWantedLevel = WANTED_LEVEL3;
        nMaximumWantedLevel = WANTED_POINTS_MAX_LEVEL3;
        break;
    case WANTED_LEVEL4:
        MaximumWantedLevel = WANTED_LEVEL4;
        nMaximumWantedLevel = WANTED_POINTS_MAX_LEVEL4;
        break;
    case WANTED_LEVEL5:
        MaximumWantedLevel = WANTED_LEVEL5;
        nMaximumWantedLevel = WANTED_POINTS_MAX_LEVEL5;
        break;
    case WANTED_LEVEL6:
        MaximumWantedLevel = WANTED_LEVEL6;
        nMaximumWantedLevel = WANTED_POINTS_MAX_LEVEL6;
        break;
    case WANTED_CLEAN:
        MaximumWantedLevel = WANTED_CLEAN;
        nMaximumWantedLevel = 0;
        break;
    }
}

bool CWanted::AreMiamiViceRequired()
{
    return m_WantedLevel >= WANTED_LEVEL3;
}

bool CWanted::AreSwatRequired()
{
    return m_WantedLevel == WANTED_LEVEL4 || m_swatRequired;
}

bool CWanted::AreFbiRequired()
{
    return m_WantedLevel == WANTED_LEVEL5 || m_fbiRequired;
}

bool CWanted::AreArmyRequired()
{
    return m_WantedLevel == WANTED_LEVEL6 || m_armyRequired;
}

Int32 CWanted::NumOfHelisRequired()
{
    if (PoliceBackOff())
        return 0;

    switch (m_WantedLevel)
    {
    case WANTED_LEVEL4:
    case WANTED_LEVEL5:
    case WANTED_LEVEL6:
        return 2;
    case WANTED_LEVEL3:
        return 1;
    default:
        return 0;
    }
}

void CWanted::ClearQdCrimes()
{
    Int32 C;
    for (C = 0; C < MAX_CRIMES_QD; C++)
    {
        CrimesBeingQd[C].CrimeType = CRIME_NONE;
    }
}

// WorkOutPolicePresence to RemovePursuitCop(CCopPed *): placed by the original's layout, not libGTASA's. Their order
// among themselves is libGTASA's (its Wanted.cpp:644, 756, 992, 1026, 1105, 1195); here, ahead of ReportCrimeNow,
// each waits a pass, so the original's second pass comes out whole: ClearWantedLevelAndGoOnParole, then these six
// (5625f0-562c10), then RemoveExcessPursuitCops
// PC clamps the wanted points with MAX(0, x) (setl/dec/and, no branch), and the re-sorting loop has a flag of its own:
// with Android's bHoleInList reused there, cl keeps it in memory and has a register less (no push ebp)
bool CWanted::CanCopJoinPursuit(CCopPed *pCopPed, const uint8 nMaxCopsInPursuit, CCopPed **ppCopsInPursuit,
                                uint8 &nCopsInPursuit)
{
    if (nMaxCopsInPursuit == 0)
        return false;

    if (nCopsInPursuit < nMaxCopsInPursuit)
        return true;
    else
    {
        // libGTASA's DWARF has pCopToBeDisplaced in a block (1011); Android's `if (>=) {...} return true;` fits the
        // rows as well, but only this order keeps cl's block order
        CCopPed *pCopToBeDisplaced = ComputePursuitCopToDisplace(pCopPed, ppCopsInPursuit);
        if (pCopToBeDisplaced == NULL)
            return false;
        RemovePursuitCop(pCopToBeDisplaced, ppCopsInPursuit, nCopsInPursuit);
        return CanCopJoinPursuit(pCopPed, nMaxCopsInPursuit, ppCopsInPursuit, nCopsInPursuit);
    }
}

bool CWanted::IsClosestCop(CPed *pPed, const int iClosest) const
{
    CCopPed *pCopsInPursuit[MAX_COPS_IN_PURSUIT];
    int i;
    int N = 0;
    for (i = 0; i < MAX_COPS_IN_PURSUIT; i++)
    {
        if (m_pCopsInPursuit[i])
        {
            pCopsInPursuit[N] = m_pCopsInPursuit[i];
            N++;
        }
    }

    CCopPed *pOrderedCops[MAX_COPS_IN_PURSUIT];
    float fDist2[MAX_COPS_IN_PURSUIT];
    for (i = 0; i < MAX_COPS_IN_PURSUIT; i++)
    {
        pOrderedCops[i] = NULL;
        fDist2[i] = FLT_MAX;
    }

    const CVector &vPlayerPos = FindPlayerPed()->GetPosition();
    for (i = 0; i < N; i++)
    {
        CVector vDiff;
        vDiff.FromSubtract(vPlayerPos, pCopsInPursuit[i]->GetPosition());
        fDist2[i] = vDiff.MagnitudeSqr();
    }

    int j;
    for (j = 0; j < iClosest; j++)
    {
        float f2 = FLT_MAX;
        int index = -1;
        for (i = 0; i < N; i++)
        {
            if (fDist2[i] < f2)
            {
                f2 = fDist2[i];
                index = i;
            }
        }

        if (index != -1)
        {
            pOrderedCops[j] = pCopsInPursuit[index];
            pCopsInPursuit[index] = NULL;
            fDist2[index] = FLT_MAX;
        }
    }

    bool b = false;
    for (i = 0; i < iClosest; i++)
    {
        if (pOrderedCops[i] == pPed)
        {
            b = true;
            break;
        }
    }
    return b;
}

CCopPed *CWanted::ComputePursuitCopToDisplace(CCopPed *pCopPed, CCopPed **ppCopsInPursuit)
{
    CCopPed *pFurthestCop = NULL;
    float fDist2 = 1.0f;

    if (pCopPed)
    {
        CVector vDiff;
        vDiff.FromSubtract(FindPlayerPed()->GetPosition(), pCopPed->GetPosition());
        fDist2 = vDiff.MagnitudeSqr();
    }

    if (fDist2 < 1.0f)
        fDist2 = 1.0f;

    int i;
    for (i = 0; i < MAX_COPS_IN_PURSUIT; i++)
    {
        if (ppCopsInPursuit[i])
        {
            if (!ppCopsInPursuit[i]->IsAlive())
            {
                pFurthestCop = ppCopsInPursuit[i];
                break;
            }

            CVector vDiff;
            vDiff.FromSubtract(FindPlayerPed()->GetPosition(), ppCopsInPursuit[i]->GetPosition());
            const float f2 = vDiff.MagnitudeSqr();
            if (f2 > fDist2)
            {
                fDist2 = f2;
                pFurthestCop = ppCopsInPursuit[i];
            }
        }
    }

    return pFurthestCop;
}

void CWanted::RemovePursuitCop(CCopPed *pCopPed)
{
    RemovePursuitCop(pCopPed, m_pCopsInPursuit, m_nCopsInPursuit);
}

bool CWanted::CanCopJoinPursuit(CCopPed *pCopPed) const
{
    if (PoliceBackOff())
        return false;

    CCopPed *pCopsInPursuit[MAX_COPS_IN_PURSUIT];
    int i;
    for (i = 0; i < MAX_COPS_IN_PURSUIT; i++)
    {
        pCopsInPursuit[i] = m_pCopsInPursuit[i];
    }
    uint8 nCopsInPursuit = m_nCopsInPursuit;
    const uint8 nMaxCopsInPursuit = m_nMaxCopsInPursuit;
    return CanCopJoinPursuit(pCopPed, nMaxCopsInPursuit, pCopsInPursuit, nCopsInPursuit);
}

void CWanted::RemovePursuitCop(CCopPed *pCopPed, CCopPed **ppCopsInPursuit, uint8 &nCopsInPursuit)
{
    int i;
    for (i = 0; i < MAX_COPS_IN_PURSUIT; i++)
    {
        CCopPed *p = ppCopsInPursuit[i];
        if (p == pCopPed)
        {
            ppCopsInPursuit[i] = NULL;
            nCopsInPursuit--;
            break;
        }
    }
}

bool CWanted::IsInPursuit(CCopPed *pCopPed)
{
    int i;
    for (i = 0; i < MAX_COPS_IN_PURSUIT; i++)
    {
        CCopPed *p = m_pCopsInPursuit[i];
        if (p == pCopPed)
            return true;
    }
    return false;
}

void CWanted::Initialise()
{
    m_nWantedLevel = 0;
    m_nWantedLevelBeforeParole = 0;
    m_LastTimeWantedDecreased = 0;
    m_LastTimeWantedLevelChanged = 0;
    m_TimeOfParole = 0;
    m_nCopsInPursuit = 0;
    m_nMaxCopsInPursuit = 0;
    m_nMaxCopCarsInPursuit = 0;
    m_nChanceOnRoadBlock = 0;
    m_PoliceBackOff = false;
    m_PoliceBackOffGarage = false;
    m_EverybodyBackOff = false;
    m_swatRequired = false;
    m_fbiRequired = false;
    m_armyRequired = false;
    m_fMultiplier = 1.0f;
    m_bTimeCounting = false;
    m_bStoredPoliceBackOff = false;

    m_WantedLevel = WANTED_CLEAN;
    m_WantedLevelBeforeParole = WANTED_CLEAN;
    m_nCopsBeatingSuspect = 0;

    for (int i = 0; i < MAX_COPS_IN_PURSUIT; i++)
    {
        m_pCopsInPursuit[i] = NULL;
    }

    ClearQdCrimes();
}

void CWanted::Reset()
{
    Initialise();
}

void CWanted::SetWantedLevel(Int32 NewLev)
{
    NewLev = MAX(0, MIN(NewLev, 6));
    static constexpr int32 wantedPoints[] = {
        0,
        WANTED_POINTS_LEVEL1 + WANTED_POINTS_SET_MARGIN,
        WANTED_POINTS_LEVEL2 + WANTED_POINTS_SET_MARGIN,
        WANTED_POINTS_LEVEL3 + WANTED_POINTS_SET_MARGIN,
        WANTED_POINTS_LEVEL4 + WANTED_POINTS_SET_MARGIN,
        WANTED_POINTS_LEVEL5 + WANTED_POINTS_SET_MARGIN,
        WANTED_POINTS_LEVEL6 + WANTED_POINTS_SET_MARGIN,
    };

    if (m_WantedLevel != NewLev)
        m_LastTimeWantedLevelChanged = CTimer::GetTimeInMilliseconds();
    m_WantedLevel = static_cast<eWantedLevel>(NewLev);
    m_nWantedLevel = wantedPoints[NewLev];
    m_WantedLevelBeforeParole = WANTED_CLEAN;
    m_nWantedLevelBeforeParole = 0;
    m_nMaxCopCarsInPursuit = 0;
    m_nMaxCopsInPursuit = 0;
    m_nChanceOnRoadBlock = 0;
    ClearQdCrimes();
}

bool CWanted::SetPursuitCop(CCopPed *pCopPed)
{
    if (!CanCopJoinPursuit(pCopPed))
        return false;
    else
    {
        while (m_nCopsInPursuit >= m_nMaxCopsInPursuit)
        {
            CCopPed *pCopToBeDisplaced = ComputePursuitCopToDisplace(pCopPed, m_pCopsInPursuit);
            RemovePursuitCop(pCopToBeDisplaced, m_pCopsInPursuit, m_nCopsInPursuit);
        }

        int i;
        for (i = 0; i < MAX_COPS_IN_PURSUIT; i++)
        {
            if (m_pCopsInPursuit[i] == NULL)
            {
                m_nCopsInPursuit++;
                m_pCopsInPursuit[i] = pCopPed;
                break;
            }
        }

        return true;
    }
}

void CWanted::RemoveExcessPursuitCops()
{
    while (m_nCopsInPursuit > m_nMaxCopsInPursuit)
    {
        CCopPed *pCopToBeDisplaced = ComputePursuitCopToDisplace(NULL, m_pCopsInPursuit);
        RemovePursuitCop(pCopToBeDisplaced, m_pCopsInPursuit, m_nCopsInPursuit);
    }
}
