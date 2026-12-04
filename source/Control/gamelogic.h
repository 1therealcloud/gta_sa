// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "../Maths/Vector.h"

// AfterDeathStartPoints' size. Real names unknown here and below: Android has the literals
#define MAX_AFTER_DEATH_START_POINTS 16  // real name unknown

// the restart after a death, an arrest or a mission's end (Update, ResetStuffUponResurrection,
// RestorePlayerStuffDuringResurrection, ForceDeathRestart): waits in ms, fades in seconds
#define RESTART_WAIT_BEFORE_FADE 3000  // real name unknown: from the death or the mission's end to the fade out
#define RESTART_ARREST_WAIT 4000  // real name unknown: from the arrest to the restart
#define RESTART_FADE_OUT_TIME 2.0f  // real name unknown
#define RESTART_FADE_IN_TIME 3.0f  // real name unknown
#define RESTART_CLEAR_AREA_RANGE 4000.0f  // real name unknown: ClearExcitingStuffFromArea's range
#define RESTART_PASS_TIME_MINUTES 720  // real name unknown: the 12 game hours a death or an arrest takes
#define FORCE_DEATH_TIME_PAST_EVENT 3001  // real name unknown: just past RESTART_WAIT_BEFORE_FADE
#define FORCE_DEATH_FADE_OUT_TIME 4.0f  // real name unknown

// what a death and an arrest cost, by wanted level, and the arrest's speech and bust messages
#define DEATH_HOSPITAL_FEE 100  // real name unknown
#define ARREST_BRIBE_DEFAULT 100  // real name unknown
#define ARREST_BRIBE_LEVEL2 200  // real name unknown
#define ARREST_BRIBE_LEVEL3 400  // real name unknown
#define ARREST_BRIBE_LEVEL4 600  // real name unknown
#define ARREST_BRIBE_LEVEL5 900  // real name unknown
#define ARREST_BRIBE_LEVEL6 1500  // real name unknown
#define ARRESTED_SPEECH_DELAY 2300  // real name unknown: Say's StartTimeDelay
#define BUSTED_AUDIO_CHANCE 4  // real name unknown: one arrest off a mission in this many gets a bust message
#define NUM_BUST_MESSAGES 28  // real name unknown

#define PASS_TIME_PICKUP_MS_PER_MINUTE 1000  // real name unknown: what PassTime hands CPickups::PassTime per minute

// the forbidden territories: the test line's length, the areas' point counts, the 32-frame cycle's frame and the
// height above which the player is in an interior
#define LINE_AREA_TEST_LINE_LENGTH 1000000.0f  // real name unknown
#define NUM_AREA_SANFRAN_POINTS 9  // real name unknown
#define NUM_AREA_LASVEGAS_POINTS 10  // real name unknown
#define FORBIDDEN_TERRITORIES_FRAME_MASK 31  // real name unknown
#define FORBIDDEN_TERRITORIES_FRAME 18  // real name unknown

class CPed;
class CPlayerPed;
class CVehicle;
class CWeapon;

class CGameLogic
{
public:
    // From the DWARF: an anonymous enum in the original's CGameLogic (gamelogic.h line 32), GameState's values
    enum
    {
        GAMESTATE_PLAYING,
        GAMESTATE_DEATH,
        GAMESTATE_ARREST,
        GAMESTATE_FAILEDMISSION,
        GAMESTATE_PASSEDMISSION,
    };

    static UInt8 ActivePlayers;
    static UInt8 GameState;
    static UInt32 TimeOfLastEvent;
    static bool bPenaltyForDeathApplies;
    static bool bPenaltyForArrestApplies;
    static Int32 NumAfterDeathStartPoints;
    static CVector AfterDeathStartPoints[MAX_AFTER_DEATH_START_POINTS];
    static float AfterDeathStartPointOrientations[MAX_AFTER_DEATH_START_POINTS];
    static CVector ShortCutDropOffForMission;
    static float ShortCutDropOffOrientationForMission;
    static bool MissionDropOffReadyToBeUsed;
    static void InitAtStartOfGame();
    static void Update();
    static void ForceDeathRestart();
    static void SortOutStreamingAndMemory(const CVector &posn, float heading);
    static void RestorePlayerStuffDuringResurrection(CPlayerPed *pPlayerPed, CVector NewCoors, float NewHeading);
    // libGTASA's DWARF declares this (GameLogic.h:124); no libGTASA unit defines it
    static void PlayerFailedCriticalMission();
    static void ResetStuffUponResurrection();
    static void PassTime(UInt32 GameMinutes);
    static bool IsPointWithinLineArea(CVector *pPointArray, Int32 NumPoints, CVector TestPoint);
    static float CalcDistanceToForbiddenTrainCrossing(CVector Point, CVector Forward, bool bIgnoreSpeed,
                                                      CVector *pVecToBarrier);
    static Int32 FindCityClosestToPoint(CVector Point);
    static bool Save();
    static bool Load();
};
