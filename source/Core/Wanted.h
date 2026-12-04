#pragma once

#include "dma.h"

// the player's wanted state, reduced to the stars the hud draws: sa-mp sets them itself, nothing else reads them
class CWanted
{
public:
    uint8 m_nWantedLevel;
    bool m_EverybodyBackOff;  // MakePlayerSafe: attackers leave the player alone

    void Initialise()
    {
        m_nWantedLevel = 0;
        m_EverybodyBackOff = false;
    }
    void SetWantedLevel(uint8 NewLev) { m_nWantedLevel = NewLev; }
    uint8 GetWantedLevel() const { return m_nWantedLevel; }
};
