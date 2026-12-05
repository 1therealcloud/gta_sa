#include "PopCycle.h"
#include "PlayerPed.h"
#include "population.h"
#include "../Control/gamelogic.h"
#include "../Control/script.h"
#include "../Core/Clock.h"
#include "../Core/General.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/ClumpModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/PedModelInfo.h"
#include "../Pipes/CustomBuildingRenderer.h"
#include "../Renderer/Streaming.h"
#include "../Vehicles/Vehicle.h"
#include "../Renderer/weather.h"


uint8 CPopCycle::m_nMaxNumPeds[POPCYCLE_TIMESLOTS][POPCYCLE_TIMESOFWEEK][POPCYCLE_ZONETYPES];
uint8 CPopCycle::m_nMaxNumCars[POPCYCLE_TIMESLOTS][POPCYCLE_TIMESOFWEEK][POPCYCLE_ZONETYPES];
uint8 CPopCycle::m_nPercDealers[POPCYCLE_TIMESLOTS][POPCYCLE_TIMESOFWEEK][POPCYCLE_ZONETYPES];
uint8 CPopCycle::m_nPercCops[POPCYCLE_TIMESLOTS][POPCYCLE_TIMESOFWEEK][POPCYCLE_ZONETYPES];
uint8 CPopCycle::m_nPercOther[POPCYCLE_TIMESLOTS][POPCYCLE_TIMESOFWEEK][POPCYCLE_ZONETYPES];
uint8 CPopCycle::m_nPercTypeGroup[POPCYCLE_TIMESLOTS][POPCYCLE_TIMESOFWEEK][POPCYCLE_ZONETYPES][POPCYCLE_TYPEGROUPS];
Int32 CPopCycle::m_nCurrentTimeIndex;
Int32 CPopCycle::m_nCurrentTimeOfWeek;
Int32 CPopCycle::m_nCurrentZoneType;
CZoneInfo *CPopCycle::m_pCurrZoneInfo;
CZone *CPopCycle::m_pCurrZone;
float CPopCycle::m_fPercDealers;
float CPopCycle::m_fPercCops;
float CPopCycle::m_fPercOther;
float CPopCycle::m_NumDealers_Peds;
float CPopCycle::m_NumCops_Peds;
float CPopCycle::m_NumOther_Peds;
float CPopCycle::m_NumDealers_Cars;
float CPopCycle::m_NumCops_Cars;
float CPopCycle::m_NumOther_Cars;

// unconfirmed: none of these names is in the DWARF; the values are the ones the original uses
enum
{
    POPCYCLE_GROUP_DEALERS = 28,
};

enum
{
    MI_TAXI = 420,
    MI_CABBIE = 438,
};

#include "../Core/Globals.h"

void CPopCycle::Update()
{
    switch (CClock::CurrentDay)
    {
    case 0:
    case 7:
        m_nCurrentTimeOfWeek = POPCYCLE_WEEKEND;
        break;
    case 1:
        if (CClock::GetGameClockHours() < 20)
            m_nCurrentTimeOfWeek = POPCYCLE_WEEKEND;
        else
            m_nCurrentTimeOfWeek = POPCYCLE_WEEKDAY;
        break;
    case 2:
    case 3:
    case 4:
    case 5:
        m_nCurrentTimeOfWeek = POPCYCLE_WEEKDAY;
        break;
    case 6:
        if (CClock::GetGameClockHours() >= 20)
            m_nCurrentTimeOfWeek = POPCYCLE_WEEKEND;
        else
            m_nCurrentTimeOfWeek = POPCYCLE_WEEKDAY;
        break;
    }

    m_nCurrentTimeIndex = CClock::GetGameClockHours() / 2;

    CPlayerInfo *pPlayer;
    CVector PlayerPos = FindPlayerCentreOfWorld(CWorld::PlayerInFocus);

    if (PlayerPos.z < WORLD_INTERIOR_MIN_Z || m_pCurrZoneInfo == NULL)
    {
        m_pCurrZoneInfo = CTheZones::GetZoneInfo(&PlayerPos, &m_pCurrZone);
        m_nCurrentZoneType = m_pCurrZoneInfo->ZonePopulationType;
    }

    UpdatePercentages();
}

void CPopCycle::Display()
{
}

void CPopCycle::UpdatePercentages()
{
    m_fPercDealers = MIN(0.1f, m_pCurrZoneInfo->DealerStrength / 100.0f);
    m_fPercCops = 0.02f;

    switch (m_pCurrZoneInfo->ZonePopulationType)
    {
    case POPCYCLE_ZONE_RESIDENTIAL_RICH:
    case POPCYCLE_ZONE_SHOPPING_POSH:
    case POPCYCLE_ZONE_AIRPORT:
        m_fPercCops = CMaths::Max(m_fPercCops, 0.1f);
        break;
    case POPCYCLE_ZONE_RESIDENTIAL_AVERAGE:
        m_fPercCops = CMaths::Max(m_fPercCops, 0.05f);
        break;
    case POPCYCLE_ZONE_BEACH:
    case POPCYCLE_ZONE_GOLF_CLUB:
        m_fPercCops = 0.0f;
        break;
    }

    float TotalPercSoFar = m_fPercCops + m_fPercDealers;

    if (TotalPercSoFar > 1.0f)
    {
        m_fPercDealers /= TotalPercSoFar;
        m_fPercCops /= TotalPercSoFar;
        m_fPercOther = 0.0f;
    }
    else
    {
        m_fPercOther = 1.0f - m_fPercDealers - m_fPercCops;
    }

    float LocalPercDealers, LocalPercCops, LocalPercOther_Peds, LocalPercOther_Cars;

    LocalPercDealers = m_fPercDealers * GetCurrentPercDealers() * 0.01f;
    LocalPercCops = m_fPercCops * GetCurrentPercCops() * 0.01f;
    LocalPercOther_Cars = m_fPercOther * GetCurrentPercOther_Cars() * 0.01f;
    LocalPercOther_Peds = m_fPercOther * GetCurrentPercOther_Peds() * 0.01f;

    Int32 CurrentMaxNumPeds = GetCurrentMaxNumPeds();

    m_NumDealers_Peds = LocalPercDealers * CurrentMaxNumPeds;
    m_NumCops_Peds = LocalPercCops * CurrentMaxNumPeds;
    m_NumOther_Peds = LocalPercOther_Peds * CurrentMaxNumPeds;

    m_NumDealers_Cars = LocalPercDealers * GetCurrentMaxNumCars();
    m_NumCops_Cars = LocalPercCops * GetCurrentMaxNumCars();
    m_NumOther_Cars = LocalPercOther_Cars * GetCurrentMaxNumCars();
}

Int32 CPopCycle::PickPedMIToStreamInForCurrentZone()
{
    Int32 GroupTry, i, MI;
    bool bHappy = false;

    for (GroupTry = 0; GroupTry < 10; GroupTry++)
    {
        Int32 Random = CGeneral::GetRandomNumberInRange(0, 100);
        Int32 TypeGroup = 0;

        while (
            Random >=
            m_nPercTypeGroup[m_nCurrentTimeIndex][m_nCurrentTimeOfWeek][m_pCurrZoneInfo->ZonePopulationType][TypeGroup])
        {
            Random -= m_nPercTypeGroup[m_nCurrentTimeIndex][m_nCurrentTimeOfWeek][m_pCurrZoneInfo->ZonePopulationType]
                                      [TypeGroup];
            TypeGroup++;
        }

        Int32 Tries = 0;
        while ((!bHappy) && Tries < CPopulation::GetNumPedsInGroup(TypeGroup, CPopulation::CurrentWorldZone))
        {
            CStreaming::ms_NextPedToLoadFromGroup[TypeGroup] =
                (CStreaming::ms_NextPedToLoadFromGroup[TypeGroup] + 1) %
                CPopulation::GetNumPedsInGroup(TypeGroup, CPopulation::CurrentWorldZone);
            MI = CPopulation::GetPedGroupPed(TypeGroup, CStreaming::ms_NextPedToLoadFromGroup[TypeGroup],
                                             CPopulation::CurrentWorldZone);

            bHappy = true;
            for (i = 0; i < 8; i++)
            {
                if (CStreaming::ms_pedsLoaded[i] == MI)
                    bHappy = false;
            }

            Int32 PedRace = ((CPedModelInfo *)CModelInfo::GetModelInfo(MI))->GetRace();
            if (PedRace != 0 && !(m_pCurrZoneInfo->ZonePopulationRace & (1 << (PedRace - 1))))
                bHappy = false;

            Tries++;
        }

        if (bHappy)
            return MI;
    }

    return -1;
}

bool CPopCycle::IsPedAppropriateForCurrentZone(Int32 PedMI)
{
    Int32 PedRace = ((CPedModelInfo *)CModelInfo::GetModelInfo(PedMI))->GetRace();

    if (PedRace != 0 && !(m_pCurrZoneInfo->ZonePopulationRace & (1 << (PedRace - 1))))
        return false;

    for (Int32 TypeGroup = 0; TypeGroup < POPCYCLE_TYPEGROUPS; TypeGroup++)
    {
        if (m_nPercTypeGroup[m_nCurrentTimeIndex][m_nCurrentTimeOfWeek][m_pCurrZoneInfo->ZonePopulationType]
                            [TypeGroup] > 0)
        {
            for (Int32 PedInGroup = 0;
                 PedInGroup < CPopulation::GetNumPedsInGroup(TypeGroup, CPopulation::CurrentWorldZone); PedInGroup++)
            {
                if (PedMI == CPopulation::GetPedGroupPed(TypeGroup, PedInGroup, CPopulation::CurrentWorldZone))
                    return true;
            }
        }
    }

    return false;
}

bool CPopCycle::IsPedInGroup(Int32 PedMI, Int32 PopGroup)
{
    for (Int32 WorldZone = 0; WorldZone < 3; WorldZone++)
    {
        for (Int32 PedInGroup = 0; PedInGroup < CPopulation::GetNumPedsInGroup(PopGroup, WorldZone); PedInGroup++)
        {
            if (PedMI == CPopulation::GetPedGroupPed(PopGroup, PedInGroup, WorldZone))
                return true;
        }
    }

    return false;
}

Int32 CPopCycle::GetCurrentMaxNumPeds()
{
    return m_nMaxNumPeds[m_nCurrentTimeIndex][m_nCurrentTimeOfWeek][m_nCurrentZoneType];
}

Int32 CPopCycle::GetCurrentMaxNumCars()
{
    return m_nMaxNumCars[m_nCurrentTimeIndex][m_nCurrentTimeOfWeek][m_nCurrentZoneType];
}

Int32 CPopCycle::GetCurrentPercDealers()
{
    return m_nPercDealers[m_nCurrentTimeIndex][m_nCurrentTimeOfWeek][m_nCurrentZoneType];
}

Int32 CPopCycle::GetCurrentPercCops()
{
    return m_nPercCops[m_nCurrentTimeIndex][m_nCurrentTimeOfWeek][m_nCurrentZoneType];
}

Int32 CPopCycle::GetCurrentPercOther_Peds()
{
    Int32 Result = m_nPercOther[m_nCurrentTimeIndex][m_nCurrentTimeOfWeek][m_nCurrentZoneType];

    const float fMinWeatherMultiplier = 0.2f;
    float fWeatherMultiplier = 1.0f - (1.0f - fMinWeatherMultiplier) * CMaths::Sqrt(CWeather::Rain);

    if (CTheScripts::IsPlayerOnAMission())
    {
        CPlayerPed *pPlayer = FindPlayerPed();
        if (pPlayer)
        {
            if (pPlayer->m_nPedFlags.bInVehicle && pPlayer->m_pMyVehicle)
            {
                const int iModelID = pPlayer->m_pMyVehicle->GetModelIndex();
                if (iModelID == MI_TAXI || iModelID == MI_CABBIE)
                    fWeatherMultiplier = 1.0f;
            }
        }
    }

    Result = Result * fWeatherMultiplier;

    return Result;
}

Int32 CPopCycle::GetCurrentPercOther_Cars()
{
    return m_nPercOther[m_nCurrentTimeIndex][m_nCurrentTimeOfWeek][m_nCurrentZoneType];
}

Int32 CPopCycle::PickARandomGroupOfOtherPeds()
{
    Int32 Random = CGeneral::GetRandomNumberInRange(0, 100);
    Int32 Group = 0;

    while (m_nPercTypeGroup[m_nCurrentTimeIndex][m_nCurrentTimeOfWeek][m_pCurrZoneInfo->ZonePopulationType][Group] <
           Random)
    {
        Random -=
            m_nPercTypeGroup[m_nCurrentTimeIndex][m_nCurrentTimeOfWeek][m_pCurrZoneInfo->ZonePopulationType][Group];
        Group++;
    }

    return Group;
}

bool CPopCycle::PedIsAcceptableInCurrentZone(Int32 MI)
{
    if (!m_pCurrZoneInfo)
        return false;

    Int32 PedRace = ((CPedModelInfo *)CModelInfo::GetModelInfo(MI))->GetRace();

    if (PedRace != 0 && !(m_pCurrZoneInfo->ZonePopulationRace & (1 << (PedRace - 1))))
        return false;

    return true;
}
