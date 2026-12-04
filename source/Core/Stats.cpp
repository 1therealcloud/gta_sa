// Not Android's include order (Android Stats.cpp:18-48): in that order the header constants' initialisers this file
// emits (84e620-) come out in another order (pay10: 31 bytes differ), so the original read them in this one
#include "Stats.h"
#include "Timer.h"
#include "World.h"
#include "player.h"
#include "../Maths/Maths.h"
#include "../Peds/PlayerPed.h"
#include "../Vehicles/Automobile.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Vehicles/Bike.h"
#include "../Vehicles/Bmx.h"
#include "../Control/cheat.h"
#include "../Control/gamelogic.h"
#include "FileLoader.h"
#include "FileMgr.h"
#include "localisation.h"
#include "../Weapons/WeaponInfo.h"
#include "../Audio/RadioStations.h"
#include "../FrontEnd/hud.h"
#include "Game.h"
#include "../Audio/AudioEngine.h"
#include "Pad.h"
#include "../FrontEnd/menusystem.h"
#include "../Text/text.h"
#include "../Renderer/font.h"
#include "Debug.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Peds/PedType.h"
#include <stdio.h>
#include <string.h>


float CStats::StatTypesFloat[MAX_FLOAT_STATS];
Int32 CStats::StatTypesInt[MAX_INT_STATS];
float CStats::StatReactionValue[59];
UInt32 CStats::PedsKilledOfThisType[32];
Int32 CStats::FavoriteRadioStationList[14];
bool8 CStats::bShowUpdateStats = true;
Char CStats::LastMissionPassedName[8];
// PC only: Init clears it
bool8 CStats::m_byteB794D4 = 0;
UInt32 CStats::m_SprintStaminaCounter = 0;
UInt32 CStats::m_CycleStaminaCounter = 0;
UInt32 CStats::m_CycleSkillCounter = 0;
UInt32 CStats::m_SwimStaminaCounter = 0;
UInt32 CStats::m_SwimUnderWaterCounter = 0;
UInt32 CStats::m_DrivingCounter = 0;
UInt32 CStats::m_FlyingCounter = 0;
UInt32 CStats::m_BoatCounter = 0;
UInt32 CStats::m_BikeCounter = 0;
UInt32 CStats::m_FatCounter = 0;
UInt32 CStats::m_RunningCounter = 0;
UInt32 CStats::m_WeaponCounter = 0;
UInt32 CStats::m_DeathCounter = 0;
UInt32 CStats::m_MaxHealthCounter = 0;
UInt32 CStats::m_AddToHealthCounter = 0;
int32 CStats::m_LastWeaponTypeFired = 0;

void CStats::Init()
{
    Int32 i;

    for (i = 0; i < MAX_FLOAT_STATS; i++)
        StatTypesFloat[i] = 0.0f;

    m_byteB794D4 = false;
    CTimer::m_snTimeInMilliseconds = 0;

    for (i = 0; i < MAX_INT_STATS; i++)
        StatTypesInt[i] = 0;

    SetStatValue(MAX_HEALTH, 569.0f);
    SetStatValue(STAMINA, 100.0f);

    for (i = 0; i < 32; i++)
        PedsKilledOfThisType[i] = 0;

    memset(LastMissionPassedName, 0, 8);

    PopulateFavoriteRadioStationList();

    LoadActionReactionStats();

    m_SprintStaminaCounter = 0;
    m_CycleStaminaCounter = 0;
    m_SwimStaminaCounter = 0;
    m_DrivingCounter = 0;
    m_FlyingCounter = 0;
    m_BoatCounter = 0;
    m_BikeCounter = 0;
    m_FatCounter = 0;
    m_RunningCounter = 0;
}

char *CStats::GetStatID(UInt16 index)
{
    if (index < MAX_FLOAT_STATS)
        sprintf(gString, "stat_f_%d", index);
    else
        sprintf(gString, "stat_i_%d", index);

    return gString;
}

bool8 CStats::GetStatType(UInt16 index)
{
    if (index < MAX_FLOAT_STATS)
        return true;
    return false;
}

float CStats::GetStatValue(UInt16 index)
{
    if (index < MAX_FLOAT_STATS)
        return StatTypesFloat[index];
    return (float)StatTypesInt[index - FIRST_INT_STAT];
}

void CStats::ModifyStat(UInt16 index, float amount)
{
    if (amount >= 0.0f)
        IncrementStat(index, amount);
    else
        DecrementStat(index, -amount);
}

void CStats::SetStatValue(UInt16 index, float NewValue)
{
    if (index < MAX_FLOAT_STATS)
        StatTypesFloat[index] = NewValue;
    else
        StatTypesInt[index - FIRST_INT_STAT] = (Int16)NewValue;
}

// Android's FindLeastFavoriteRadioStation stops at RS_MP3; PC's loop runs to 13 (RS_OFF), as FindMostFavoriteRadioStation's
// does.
bool8 CStats::PopulateFavoriteRadioStationList()
{
    Bool8 bStillZero = true;
    Int32 *pStationListenTimes = AudioEngine.GetRadioStationListenTimes();

    for (int i = 0; i < NUM_RADIO_STATIONS; i++)
    {
        FavoriteRadioStationList[i] = pStationListenTimes[i];
        if (FavoriteRadioStationList[i] != 0)
            bStillZero = false;
    }

    return bStillZero;
}

float CStats::GetFavoriteRadioStationList(Int32 station)
{
    return 0.0f;
}

Int32 *CStats::GetFullFavoriteRadioStationList()
{
    return FavoriteRadioStationList;
}

Int32 CStats::FindMostFavoriteRadioStation()
{
    Int32 MaxListenTime = 0;
    Int32 FavouriteStation = RS_CLASSIC_HIP_HOP;

    for (int i = RS_CLASSIC_HIP_HOP; i < RS_OFF; i++)
    {
        if (FavoriteRadioStationList[i] > MaxListenTime)
        {
            MaxListenTime = FavoriteRadioStationList[i];
            FavouriteStation = i;
        }
    }

    return FavouriteStation;
}

Int32 CStats::FindLeastFavoriteRadioStation()
{
    Int32 MinListenTime = FavoriteRadioStationList[RS_CLASSIC_HIP_HOP];
    Int32 LeastFavouriteStation = RS_CLASSIC_HIP_HOP;

    for (int i = RS_CLASSIC_HIP_HOP; i < RS_OFF; i++)
    {
        if (FavoriteRadioStationList[i] < MinListenTime)
        {
            MinListenTime = FavoriteRadioStationList[i];
            LeastFavouriteStation = i;
        }
    }

    return LeastFavouriteStation;
}


void CStats::LoadActionReactionStats()
{
    char name[80];
    float value = 0.0f;
    int32 num = 0;
    char *pLine;
    s_native fid;

    CFileMgr::SetDir("");
    fid = CFileMgr::OpenFile("DATA\\AR_STATS.DAT", "rb");

    while ((pLine = CFileLoader::LoadLine(fid)) != NULL)
    {
        if (*pLine == '#' || *pLine == '\0')
            continue;
        sscanf(pLine, "%d %s %f", &num, name, &value);
        StatReactionValue[num] = value;
    }
    CFileMgr::CloseFile(fid);
}

Int32 CStats::FindMaxNumberOfGroupMembers()
{
    float StatVal = GetStatValue(RESPECT_TOTAL);
    Int32 ReturnVal;

    if (StatVal < 10.0f)
        ReturnVal = 0;
    else if (StatVal < 60.0f)
        ReturnVal = 2;
    else if (StatVal < 160.0f)
        ReturnVal = 3;
    else if (StatVal < 330.0f)
        ReturnVal = 4;
    else if (StatVal < 540.0f)
        ReturnVal = 5;
    else if (StatVal < 800.0f)
        ReturnVal = 6;
    else
        ReturnVal = 7;

    return ReturnVal;
}

void CStats::UpdateFatAndMuscleStats(uint32 nExerciseRate)
{
    static uint8 dispMessage;

    if (m_FatCounter > StatReactionValue[STAT_TIMELIMIT_FAT_ADJUST] * 1000.0f)
    {
        m_FatCounter = 0;

        if (GetStatValue(FAT) > 0.0f)
        {
            DecrementStat(FAT, StatReactionValue[STAT_DEC_FAT]);
            IncrementStat(BODY_MUSCLE, StatReactionValue[STAT_INC_BODY_MUSCLE]);

            if (dispMessage == 1)
                dispMessage = 2;
            else
                dispMessage = 1;

            if (dispMessage == 1)
                DisplayScriptStatUpdateMessage(0, FAT, StatReactionValue[STAT_DEC_FAT]);
            else
                DisplayScriptStatUpdateMessage(1, BODY_MUSCLE, StatReactionValue[STAT_INC_BODY_MUSCLE]);
        }
        else
        {
            DecrementStat(BODY_MUSCLE, StatReactionValue[STAT_DEC_BODY_MUSCLE]);
            dispMessage = 3;
            DisplayScriptStatUpdateMessage(0, BODY_MUSCLE, StatReactionValue[STAT_DEC_BODY_MUSCLE]);
        }
    }
    else
        m_FatCounter += CTimer::GetTimeElapsedInMilliseconds() * nExerciseRate / 10;

    if (m_MaxHealthCounter > StatReactionValue[STAT_TIMELIMIT_MAX_HEALTH] * 1000.0f)
    {
        IncrementStat(MAX_HEALTH, StatReactionValue[STAT_INC_MAX_HEALTH]);
        DisplayScriptStatUpdateMessage(1, MAX_HEALTH, StatReactionValue[STAT_INC_MAX_HEALTH]);
        m_MaxHealthCounter = 0;
    }
    else
        m_MaxHealthCounter += CTimer::GetTimeElapsedInMilliseconds();
}

void CStats::UpdateStatsWhenSprinting()
{
    UpdateFatAndMuscleStats(StatReactionValue[STAT_EXERCISE_RATE_SPRINT]);

    if (m_SprintStaminaCounter > StatReactionValue[STAT_TIMELIMIT_SPRINT_STAMINA] * 1000.0f)
    {
        m_SprintStaminaCounter = 0;
        IncrementStat(STAMINA, StatReactionValue[STAT_INC_SPRINT_STAMINA]);
        DisplayScriptStatUpdateMessage(1, STAMINA, StatReactionValue[STAT_INC_SPRINT_STAMINA]);
    }
    else
        m_SprintStaminaCounter += CTimer::GetTimeElapsedInMilliseconds();
}

void CStats::UpdateStatsWhenRunning()
{
    UpdateFatAndMuscleStats(StatReactionValue[STAT_EXERCISE_RATE_RUN]);

    if (m_RunningCounter > StatReactionValue[STAT_TIMELIMIT_RUNNING] * 1000.0f)
    {
        m_RunningCounter = 0;
        IncrementStat(STAMINA, StatReactionValue[STAT_INC_RUNNING]);
        DisplayScriptStatUpdateMessage(1, STAMINA, StatReactionValue[STAT_INC_RUNNING]);
    }
    else
        m_RunningCounter += CTimer::GetTimeElapsedInMilliseconds();
}

// libGTASA's DWARF: TweakFloats of this file (no DW_AT_external), declared at 2575-2579, right before UpdateStatsWhenCycling
// (2581). cl writes them as the file's own .rdata (863e54) in definition order, not as the __real@ copies other functions share
static TweakFloat CYCLE_SKILL_SPEED_STD = 0.2f;
static TweakFloat CYCLE_SKILL_SPEED_INAIR = 0.05f;
static TweakFloat CYCLE_SKILL_INC_STD = 1.0f;
static TweakFloat CYCLE_SKILL_INC_SPRINT = 1.5f;
static TweakFloat CYCLE_SKILL_INC_SPECIAL = 3.0f;

void CStats::UpdateStatsWhenCycling(bool bSprinting, CBmx *pBmx)
{
    // StatReactionValue: [27] and [26] STAT_EXERCISE_RATE_CYCLE_SPRINT and _CYCLE, [33] STAT_TIMELIMIT_CYCLE_STAMINA,
    // [0] STAT_INC_CYCLE_STAMINA, [39] STAT_TIMELIMIT_CYCLE_SKILL, [6] STAT_INC_CYCLE_SKILL; stats 22 STAMINA and 230
    // CYCLE_SKILL. PC takes the gas pedal's absolute value, and tests fIncMult before adding it
    if (CMaths::Abs(pBmx->m_fGasPedal) > 0.0f || bSprinting)
    {
        UpdateFatAndMuscleStats(bSprinting ? StatReactionValue[STAT_EXERCISE_RATE_CYCLE_SPRINT]
                                           : StatReactionValue[STAT_EXERCISE_RATE_CYCLE]);

        if (m_CycleStaminaCounter > StatReactionValue[STAT_TIMELIMIT_CYCLE_STAMINA] * 1000.0f)
        {
            m_CycleStaminaCounter = 0;
            IncrementStat(STAMINA, StatReactionValue[STAT_INC_CYCLE_STAMINA]);
            DisplayScriptStatUpdateMessage(1, STAMINA, StatReactionValue[STAT_INC_CYCLE_STAMINA]);
        }
        else
            m_CycleStaminaCounter += CTimer::GetTimeElapsedInMilliseconds();
    }

    if (m_CycleSkillCounter > StatReactionValue[STAT_TIMELIMIT_CYCLE_SKILL] * 1000.0f)
    {
        m_CycleSkillCounter = 0;
        IncrementStat(CYCLE_SKILL, StatReactionValue[STAT_INC_CYCLE_SKILL]);
        DisplayScriptStatUpdateMessage(1, CYCLE_SKILL, StatReactionValue[STAT_INC_CYCLE_SKILL]);
    }
    else
    {
        float fIncMult = 0.0f;
        if (pBmx->nNoOfContactWheels < 2 &&
            pBmx->m_vecMoveSpeed.MagnitudeSqr() > CYCLE_SKILL_SPEED_INAIR * CYCLE_SKILL_SPEED_INAIR)
            fIncMult = CYCLE_SKILL_INC_SPECIAL;
        else if (pBmx->m_vecMoveSpeed.MagnitudeSqr() > CYCLE_SKILL_SPEED_STD * CYCLE_SKILL_SPEED_STD)
        {
            if (bSprinting)
                fIncMult = CYCLE_SKILL_INC_SPRINT;
            else
                fIncMult = CYCLE_SKILL_INC_STD;
        }

        if (fIncMult > 0.0f)
            m_CycleSkillCounter += (UInt32)CMaths::Ceil(fIncMult * CTimer::GetTimeElapsedInMilliseconds());
    }
}

void CStats::UpdateStatsWhenSwimming(bool bUnderWater, bool bSprinting)
{
    // StatReactionValue[29] and [28]: STAT_EXERCISE_RATE_SWIM_SPRINT and STAT_EXERCISE_RATE_SWIM
    UpdateFatAndMuscleStats((bUnderWater || bSprinting) ? StatReactionValue[STAT_EXERCISE_RATE_SWIM_SPRINT]
                                                        : StatReactionValue[STAT_EXERCISE_RATE_SWIM]);

    if (m_SwimStaminaCounter > StatReactionValue[STAT_TIMELIMIT_SWIM_STAMINA] * 1000.0f)
    {
        m_SwimStaminaCounter = 0;
        IncrementStat(STAMINA, StatReactionValue[STAT_INC_SWIM_STAMINA]);
        DisplayScriptStatUpdateMessage(1, STAMINA, StatReactionValue[STAT_INC_SWIM_STAMINA]);
    }
    else
        m_SwimStaminaCounter += CTimer::GetTimeElapsedInMilliseconds();

    if (bUnderWater)  // no == true here
    {
        if (m_SwimUnderWaterCounter > StatReactionValue[STAT_TIMELIMIT_BREATH_UNDERWATER] * 1000.0f)
        {
            m_SwimUnderWaterCounter = 0;
            IncrementStat(UNDERWATER_BREATH_STAMINA, StatReactionValue[STAT_INC_BREATH_UNDERWATER]);
            DisplayScriptStatUpdateMessage(1, UNDERWATER_BREATH_STAMINA, StatReactionValue[STAT_INC_BREATH_UNDERWATER]);
        }
        else
            m_SwimUnderWaterCounter += CTimer::GetTimeElapsedInMilliseconds();
    }
}

// libGTASA's DWARF: TweakFloats of this file, declared at 2668-2671, right before UpdateStatsWhenDriving (2673); 863e68
static TweakFloat DRIVING_STD_STAT_SPEED = 0.2f;
static TweakFloat DRIVING_STD_STAT_RATE = 0.5f;
static TweakFloat DRIVING_FAST_STAT_SPEED = 0.8f;
static TweakFloat DRIVING_FAST_STAT_RATE = 1.5f;

void CStats::UpdateStatsWhenDriving(CVehicle *pVehicle)
{
    CAutomobile *pCar = NULL;
    if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
        pCar = (CAutomobile *)pVehicle;

    if (m_DrivingCounter > StatReactionValue[STAT_TIMELIMIT_DRIVING_SKILL] * 1000.0f)
    {
        m_DrivingCounter = 0;
        IncrementStat(DRIVING_SKILL, StatReactionValue[STAT_INC_DRIVING_SKILL]);
        DisplayScriptStatUpdateMessage(1, DRIVING_SKILL, StatReactionValue[STAT_INC_DRIVING_SKILL]);
    }
    else
    {
        float fSpeed = pVehicle->m_vecMoveSpeed.Magnitude();
        if (fSpeed > DRIVING_FAST_STAT_SPEED || (pCar && pCar->nNoOfContactWheels == 0))
            m_DrivingCounter += DRIVING_FAST_STAT_RATE * CTimer::GetTimeElapsedInMilliseconds();
        else if (fSpeed > DRIVING_STD_STAT_SPEED)
            m_DrivingCounter += DRIVING_STD_STAT_RATE * CTimer::GetTimeElapsedInMilliseconds();
    }
}

// libGTASA's DWARF: TweakFloats of this file, declared at 2705-2708, right before UpdateStatsWhenFlying (2710); 863e78
static TweakFloat FLYING_STD_STAT_SPEED = 0.5f;
static TweakFloat FLYING_STD_STAT_RATE = 0.5f;
static TweakFloat FLYING_FAST_STAT_SPEED = 1.3f;
static TweakFloat FLYING_FAST_STAT_RATE = 1.5f;

void CStats::UpdateStatsWhenFlying(CVehicle *pVehicle)
{
    if (pVehicle->GetBaseVehicleType() != VEHICLE_TYPE_CAR)
        return;

    CAutomobile *pCar = (CAutomobile *)pVehicle;

    if (m_FlyingCounter > StatReactionValue[STAT_TIMELIMIT_FLYING_SKILL] * 1000.0f)
    {
        m_FlyingCounter = 0;
        IncrementStat(FLYING_SKILL, StatReactionValue[STAT_INC_FLYING_SKILL]);
        DisplayScriptStatUpdateMessage(1, FLYING_SKILL, StatReactionValue[STAT_INC_FLYING_SKILL]);
    }
    else if (pCar->nNoOfContactWheels == 0)
    {
        float fSpeed = pVehicle->m_vecMoveSpeed.Magnitude();
        if (fSpeed > FLYING_FAST_STAT_SPEED || pVehicle->GetMatrix().GetUp().z < 0.0f)
            m_FlyingCounter += FLYING_FAST_STAT_RATE * CTimer::GetTimeElapsedInMilliseconds();
        else if (fSpeed > FLYING_STD_STAT_SPEED)
            m_FlyingCounter += FLYING_STD_STAT_RATE * CTimer::GetTimeElapsedInMilliseconds();
    }
}

// libGTASA's DWARF: TweakFloats of this file, declared at 2773-2777, right before UpdateStatsWhenOnMotorBike (2779); 863e88
static TweakFloat MOTORBIKE_STD_STAT_SPEED = 0.2f;
static TweakFloat MOTORBIKE_STD_STAT_RATE = 0.5f;
static TweakFloat MOTORBIKE_FAST_STAT_SPEED = 0.6f;
static TweakFloat MOTORBIKE_FAST_STAT_RATE = 1.5f;
static TweakFloat MOTORBIKE_STD_STAT_SPEED_MIN = 0.1f;

void CStats::UpdateStatsWhenOnMotorBike(CBike *pBike)
{
    if (m_BikeCounter > StatReactionValue[STAT_TIMELIMIT_MOTORBIKE_SKILL] * 1000.0f)
    {
        m_BikeCounter = 0;
        IncrementStat(BIKE_SKILL, StatReactionValue[STAT_INC_MOTORBIKE_SKILL]);
        DisplayScriptStatUpdateMessage(1, BIKE_SKILL, StatReactionValue[STAT_INC_MOTORBIKE_SKILL]);
    }
    else
    {
        // the wheels before the speed here, where Android tests the speed first
        float fSpeed = pBike->m_vecMoveSpeed.Magnitude();
        if (fSpeed > MOTORBIKE_FAST_STAT_SPEED ||
            (pBike->nNoOfContactWheels < 3 && fSpeed > MOTORBIKE_STD_STAT_SPEED_MIN))
            m_BikeCounter += MOTORBIKE_FAST_STAT_RATE * CTimer::GetTimeElapsedInMilliseconds();
        else if (fSpeed > MOTORBIKE_STD_STAT_SPEED)
            m_BikeCounter += MOTORBIKE_STD_STAT_RATE * CTimer::GetTimeElapsedInMilliseconds();
    }
}

void CStats::UpdateStatsWhenWeaponHit(int32 nWeaponType)
{
    int32 nStatIndex = CWeaponInfo::GetSkillStatIndex((eWeaponType)nWeaponType);
    int32 nWeaponIndex = nStatIndex - WEAPONTYPE_PISTOL_SKILL;
    float fOldSkill = GetStatValue(nStatIndex);

    if (!CGameLogic::IsCoopGameGoingOn() && fOldSkill < 1000.0f)
    {
        // the skill's STAT_INC_*_SKILL and STAT_TIMELIMIT_*_SKILL rows, by weapon index here where Android counts back
        // from nStatIndex (- 57 and - 23), and the miss first
        IncrementStat(nStatIndex, StatReactionValue[nWeaponIndex + STAT_INC_PISTOL_SKILL]);

        if (m_LastWeaponTypeFired != nWeaponIndex)
        {
            m_WeaponCounter = 0;
            m_LastWeaponTypeFired = nWeaponIndex;
        }
        else if (m_WeaponCounter > StatReactionValue[nWeaponIndex + STAT_TIMELIMIT_PISTOL_SKILL])
        {
            DisplayScriptStatUpdateMessage(1, nStatIndex,
                                           StatReactionValue[nWeaponIndex + STAT_INC_PISTOL_SKILL] * m_WeaponCounter);
            m_WeaponCounter = 0;
        }
        else
            m_WeaponCounter++;
    }
}

void CStats::UpdateStatsWhenFighting()
{
    UpdateFatAndMuscleStats(StatReactionValue[STAT_EXERCISE_RATE_FIGHT]);
}

void CStats::UpdateStatsOnRespawn()
{
    if (m_DeathCounter > StatReactionValue[STAT_TIMELIMIT_DEATH_HEALTH])
    {
        if (GetStatValue(MAX_HEALTH) > 400.0f)
        {
            IncrementStat(MAX_HEALTH, StatReactionValue[STAT_DEC_MAX_HEALTH]);
            DisplayScriptStatUpdateMessage(0, MAX_HEALTH, StatReactionValue[STAT_DEC_MAX_HEALTH]);
        }
        m_DeathCounter = 0;
    }
    else
        m_DeathCounter++;
}

void CStats::UpdateStatsAddToHealth(uint32 nAdd)
{
    m_AddToHealthCounter += nAdd;

    if (m_AddToHealthCounter > StatReactionValue[STAT_TIMELIMIT_ADD_TO_HEALTH])
    {
        IncrementStat(MAX_HEALTH, StatReactionValue[STAT_INC_MAX_HEALTH]);
        DisplayScriptStatUpdateMessage(1, MAX_HEALTH, StatReactionValue[STAT_INC_MAX_HEALTH]);
        m_AddToHealthCounter = 0;
    }
}

// PC's tuning values differ from Android's (MAX_HEALTH_MULT is 176 here, and the fat multipliers are negative and added),
// and it divides by 1000 less the base level where Android has the difference worked out (800 and 950). FIGHT_SPEED
// returns where the others break, which leaves JUMP_SPEED the shared tail as in the original, and each `stat / 1000.0f`
// is bracketed so cl multiplies by the 0.001 before the tuning value. Each case's tuning statics sit inside that case, in
// braces, where libGTASA's DWARF declares them (decl_lines 2885-3030; only the base levels and MAX_HEALTH_MULT up here).
// The braces are in libGTASA's columns: a tab-indented r15c splice of braced cases (`{` one tab past the case label) into
// Android's file puts every row on libGTASA's line and depth column, with the static-holding cases' statements one tab
// deeper than CLIMB_HEIGHT's, which holds none and has no braces; Android's unbraced form is one column short on each of
// those rows. cl 13 needs the braces too (C2360 without them). The rows can't tell whether `break` sits inside the braces
// or after them, nor whether MAX_HEALTH's case is braced as well (spare lines 2978 and 2981)
float CStats::GetFatAndMuscleModifier(eStatModAbilities nAbility)
{
    static float BASE_FAT_LEVEL = 200.0f;
    static float BASE_MUSCLE_LEVEL = 50.0f;
    static float MAX_HEALTH_MULT = 176.0f;

    float fModifier = 1.0f;

    switch (nAbility)
    {
    case STAT_MODIFIER_CLIMB_HEIGHT:
        if (GetStatValue(FAT) > 800.0f)
            fModifier = 2.0f;
        else if (GetStatValue(FAT) > 400.0f)
            fModifier = 1.0f;
        else
            fModifier = 0.0f;
        break;
    case STAT_MODIFIER_CLIMB_SPEED:
    {
        static float CLIMB_FAT_MULT = -0.4f;
        static float CLIMB_MUSCLE_MULT = 0.2f;
        fModifier = 1.0f + CLIMB_FAT_MULT * CMaths::Max(0.0f, (GetStatValue(FAT) - BASE_FAT_LEVEL) /
                                                                  (1000.0f - BASE_FAT_LEVEL));
        fModifier += (GetStatValue(BODY_MUSCLE) - BASE_MUSCLE_LEVEL) * CLIMB_MUSCLE_MULT / (1000.0f - BASE_MUSCLE_LEVEL);
        if (fModifier < 0.7f)
            fModifier = 0.7f;
        break;
    }
    case STAT_MODIFIER_JUMP_SPEED:
    {
        static float JUMP_FAT_MULT = -0.2f;
        static float JUMP_MUSCLE_MULT = -0.1f;
        fModifier = 1.0f + JUMP_FAT_MULT * CMaths::Max(0.0f, (GetStatValue(FAT) - BASE_FAT_LEVEL) /
                                                                 (1000.0f - BASE_FAT_LEVEL));
        fModifier += JUMP_MUSCLE_MULT * (GetStatValue(BODY_MUSCLE) - BASE_MUSCLE_LEVEL) / (1000.0f - BASE_MUSCLE_LEVEL);
        if (fModifier < 0.8f)
            fModifier = 0.8f;
        break;
    }
    case STAT_MODIFIER_FIGHT_SPEED:
    {
        static float FIGHT_FAT_MULT = -0.2f;
        static float FIGHT_MUSCLE_MULT = -0.1f;
        fModifier = 1.0f + (GetStatValue(FAT) - BASE_FAT_LEVEL) * FIGHT_FAT_MULT / (1000.0f - BASE_FAT_LEVEL);
        fModifier += (GetStatValue(BODY_MUSCLE) - BASE_MUSCLE_LEVEL) * FIGHT_MUSCLE_MULT / (1000.0f - BASE_MUSCLE_LEVEL);
        if (fModifier < 0.8f)
            fModifier = 0.8f;
        // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3818).
        // libGTASA puts every epilogue on 3042:2, a one-tab `return fModifier;`, so the original
        // returns once; `break;` here is 46 bytes off from +10b (this case's tail lands after the next case's code)
        return fModifier;
    }
    case STAT_MODIFIER_FIGHT_DAMAGE:
    {
        static float FIGHTDAM_FAT_MULT = 0.5f;
        static float FIGHTDAM_MUSCLE_MULT = 1.0f;
        fModifier = 1.0f + (GetStatValue(FAT) - BASE_FAT_LEVEL) * FIGHTDAM_FAT_MULT / (1000.0f - BASE_FAT_LEVEL);
        fModifier +=
            (GetStatValue(BODY_MUSCLE) - BASE_MUSCLE_LEVEL) * FIGHTDAM_MUSCLE_MULT / (1000.0f - BASE_MUSCLE_LEVEL);
        if (fModifier > 2.0f)
            fModifier = 2.0f;
        break;
    }
    case STAT_MODIFIER_BMX_SPRINT_SPEED:
    {
        static float BMXSPRINT_FAT_MULT = -1.0f;
        static float BMXSPRINT_MUSCLE_MULT = 0.5f;
        static float BMXSPRINT_STAMINA_MULT = 0.5f;
        static float BMXSPRINT_SKILL_MULT = 1.0f;
        fModifier = 1.0f + (GetStatValue(FAT) - BASE_FAT_LEVEL) * BMXSPRINT_FAT_MULT / (1000.0f - BASE_FAT_LEVEL);
        fModifier +=
            (GetStatValue(BODY_MUSCLE) - BASE_MUSCLE_LEVEL) * BMXSPRINT_MUSCLE_MULT / (1000.0f - BASE_MUSCLE_LEVEL);
        fModifier += (GetStatValue(STAMINA) / 1000.0f) * BMXSPRINT_STAMINA_MULT;
        fModifier += (GetStatValue(CYCLE_SKILL) / 1000.0f) * BMXSPRINT_SKILL_MULT;
        if (fModifier > 2.0f)
            fModifier = 2.0f;
        else if (fModifier < 0.25f)
            fModifier = 0.25f;
        break;
    }
    case STAT_MODIFIER_BMX_BUNNYHOP:
    {
        static float BMXHOP_FAT_MULT = -0.5f;
        static float BMXHOP_SKILL_MULT = 1.0f;
        fModifier = 1.0f + (GetStatValue(FAT) - BASE_FAT_LEVEL) * BMXHOP_FAT_MULT / (1000.0f - BASE_FAT_LEVEL);
        fModifier += (GetStatValue(CYCLE_SKILL) / 1000.0f) * BMXHOP_SKILL_MULT;
        if (fModifier > 2.0f)
            fModifier = 2.0f;
        else if (fModifier < 0.5f)
            fModifier = 0.5f;
        break;
    }
    case STAT_MODIFIER_SPRINT_ENERGY:
    {
        static float SPRINT_MAX_TIME = 3000.0f;
        fModifier = (GetStatValue(STAMINA) / 1000.0f) * SPRINT_MAX_TIME + 150.0f;
        break;
    }
    case STAT_MODIFIER_BREATH_UNDERWATER:
    {
        static float BREATH_MAX_TIME = 3000.0f;
        fModifier =
            ((GetStatValue(UNDERWATER_BREATH_STAMINA) + GetStatValue(STAMINA)) / 2000.0f) * BREATH_MAX_TIME + 1000.0f;
        break;
    }
    case STAT_MODIFIER_MAX_HEALTH:
        fModifier = (GetStatValue(MAX_HEALTH) / 1000.0f) * MAX_HEALTH_MULT;
        break;
    case STAT_MODIFIER_MAX_HEALTH_LIMIT:
        fModifier = MAX_HEALTH_MULT;
        break;
    case STAT_MODIFIER_BIKE_WHEELIE_MULT:
    {
        static float BIKE_WHEELIE_FORCE_MULT = 0.5f;
        fModifier = 1.0f + CMaths::Min(1.0f, GetStatValue(BIKE_SKILL) / 1000.0f) * BIKE_WHEELIE_FORCE_MULT;
        break;
    }
    case STAT_MODIFIER_BIKE_BALANCE_FORCE:
    {
        static float BIKE_BALANCE_FORCE_MULT = 0.3f;
        fModifier = 1.0f + CMaths::Min(1.0f, GetStatValue(BIKE_SKILL) / 1000.0f) * BIKE_BALANCE_FORCE_MULT;
        break;
    }
    case STAT_MODIFIER_BIKE_BALANCE_DAMPING:
    {
        static float BIKE_BALANCE_DAMP_MULT = 0.25f;
        fModifier = 1.0f + CMaths::Min(1.0f, GetStatValue(BIKE_SKILL) / 1000.0f) * BIKE_BALANCE_DAMP_MULT;
        break;
    }
    case STAT_MODIFIER_CAR_INAIR_BALANCE:
    {
        static float INAIR_DRIVING_SKILL_MULT = 0.5f;
        static float INAIR_FAT_MULT = 0.5f;
        fModifier = 1.0f + (GetStatValue(DRIVING_SKILL) / 1000.0f) * INAIR_DRIVING_SKILL_MULT;
        fModifier += (GetStatValue(FAT) - BASE_FAT_LEVEL) * INAIR_FAT_MULT / (1000.0f - BASE_FAT_LEVEL);
        if (fModifier > 1.0f)
            fModifier = 1.0f;
        break;
    }
    case STAT_MODIFIER_TAKE_DAMAGE_MULT:
    {
        static float TAKE_DAMAGE_FAT_MULT = -0.5f;
        static float TAKE_DAMAGE_MUSCLE_MULT = -0.25f;
        fModifier += TAKE_DAMAGE_FAT_MULT * (GetStatValue(FAT) - BASE_FAT_LEVEL) / (1000.0f - BASE_FAT_LEVEL);
        fModifier +=
            TAKE_DAMAGE_MUSCLE_MULT * (GetStatValue(BODY_MUSCLE) - BASE_MUSCLE_LEVEL) / (1000.0f - BASE_MUSCLE_LEVEL);
        static float TAKE_DAMAGE_MIN_MOD = 0.5f;
        if (fModifier < TAKE_DAMAGE_MIN_MOD)
            fModifier = TAKE_DAMAGE_MIN_MOD;
        break;
    }
    }

    return fModifier;
}
