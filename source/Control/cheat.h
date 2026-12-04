#pragma once

#include "../Core/dma.h"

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
    enum
    {
        NUM_CHEATS = 92,
    };
};
