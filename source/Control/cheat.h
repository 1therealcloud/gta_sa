#pragma once

#include "../Core/dma.h"

class CVehicle;


// the cheats' values: the money, the wanted levels added, the time scale's limits, the dusk hour, the stats' and the
// car's full values, the suicide's damage, the jetpack's height, the tanker's trailer heading (degrees) and the gap
// between the player and a cheat's car. Real names unknown: Android has the literals

// the ammo the three weapon cheats give with each weapon (the M4 is in two of them, the micro uzi in the drive-by
// cheat too). Real names unknown: Android has the literals

class CCheat
{
public:
    // Reserved at the original game address for SA-MP compatibility; the port never tracks keyboard cheat entry.
    static bool8 m_bHasPlayerCheated;
    // Android's (libGTASA's cheat.h:197, DWARF type `int`, as Android's text spells it); nothing on PC reads it, but
    // cheat.cpp's .bss has its 4 bytes at 969190. Which mobile static they are is undetermined: Android's
    // `bool m_bShowMappings` (libGTASA's cheat.h:199) would fit the same bytes and order class, and PC reads neither
    static int m_nLastScriptBypasstime;
protected:
    static bool8 m_aCheatsActive[92];
    // Reserved at the original .bss address; the native keyboard parser no longer reads it.
    static char m_CheatString[30];

public:
    static bool8 IsCheatActive(uint32) { return false; }
    static bool IsPopulationCheatActive() { return false; }
    static bool8 IsRecruitCheatActive() { return false; }

    // Android's enum has cheats this build doesn't, so these are this build's values.
    enum eCheat
    {
        FASTWEATHER_CHEAT = 11,
        MAYHEM_CHEAT = 14,
        EVERYBODYATTACKSPLAYER_CHEAT = 15,
        WEAPONSFORALL_CHEAT = 16,
        ONLYRENDERWHEELS_CHEAT = 27,
        TRAFFICLIGHTS_CHEAT = 30,
        MADDRIVERS_CHEAT = 31,
        PINKCARS_CHEAT = 32,
        BLACKCARS_CHEAT = 33,
        ELVISLIVES_CHEAT = 39,
        VILLAGEPEOPLE_CHEAT = 40,
        BEACHPARTY_CHEAT = 41,
        GANGS_CHEAT = 42,
        GANGLAND_CHEAT = 43,
        NINJA_CHEAT = 44,
        LOVECONQUERSALL_CHEAT = 45,
        ALLCARSARESHIT_CHEAT = 46,
        ALLCARSAREGREAT_CHEAT = 47,
        FLYINGCARS_CHEAT = 48,
        CJPHONEHOME_CHEAT = 49,  // CBmx::LaunchBunnyHopCB
        STRONGGRIP_CHEAT = 28,
        BACKTOTHEFUTURE_CHEAT = 34,
        FLYINGFISH_CHEAT = 35,
        VEHICLEOFDEATH_CHEAT = 52,
        NITRO_CHEAT = 53,
        // Cars float away when hit (used by CPhysical's collision response).
        SUPERPOWERCAR_CHEAT = 54,
        MIDNIGHT_CHEAT = 55,
        DUSK_CHEAT = 56,
        BULLETPROOF_CHEAT = 61,  // Android's cheat.h:204
        SCUBA_CHEAT = 62,
        NOTWANTED_CHEAT = 65,
        SUPERPUNCH_CHEAT = 67,  // Android's cheat.h:210
        NOFOOD_CHEAT = 68,
        RIOT_CHEAT = 69,
        FUNHOUSE_CHEAT = 70,
        ADRENALINE_CHEAT = 71,
        AMMO_CHEAT = 72,
        DRIVEBY_CHEAT = 73,
        WASTELAND_CHEAT = 74,
        COUNTRYSIDEINVASION_CHEAT = 75,
        TAXINITRO_CHEAT = 91,
        NUM_CHEATS = 92,
        RECRUITME_CHEAT = 76,
        RECRUITME_AK47_CHEAT = 77,
        RECRUITME_ROCKET_CHEAT = 78,
        RESPECT_CHEAT = 79,
        SEXAPPEAL_CHEAT = 80,
        PIMP_CHEAT = 90,
        HIGHJUMP_CHEAT = 60,  // CTaskSimpleJump::Launch
    };
};
