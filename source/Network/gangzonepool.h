#pragma once

#include "netgame.h"

struct GANG_ZONE
{
    float fRect[4]; // min x, min y, max x, max y
    DWORD dwColor;
    DWORD dwAltColor;
    bool bFlashing;
};

class CGangZonePool
{
public:
    CGangZonePool();
    ~CGangZonePool();

    void New(WORD wZone, float fMinX, float fMinY, float fMaxX, float fMaxY, DWORD dwColor);
    void Flash(WORD wZone, DWORD dwColor);
    void StopFlash(WORD wZone);
    void Delete(WORD wZone);

    // called from the radar draw (see nethooks.h)
    void Draw(bool bFullMap = false);

private:
    GANG_ZONE *m_pGangZone[MAX_GANG_ZONES];
    bool m_bSlotState[MAX_GANG_ZONES];
};

// draws the net game's gang zones, on the radar or the full map (Frontend.cpp)
void NetDrawGangZones(bool bFullMap);
