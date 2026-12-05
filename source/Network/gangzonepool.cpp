#include "gangzonepool.h"
#include "nethooks.h"
#include "netutil.h"
#include "../Maths/Rect.h"
#include "../Renderer/color.h"
#include "../FrontEnd/Radar.h"

#define GANG_ZONE_FLASH_TIME 500

CGangZonePool::CGangZonePool()
{
    for (int i = 0; i < MAX_GANG_ZONES; i++)
    {
        m_pGangZone[i] = nullptr;
        m_bSlotState[i] = false;
    }
}

CGangZonePool::~CGangZonePool()
{
    for (int i = 0; i < MAX_GANG_ZONES; i++)
        Delete((WORD)i);
}

void CGangZonePool::New(WORD wZone, float fMinX, float fMinY, float fMaxX, float fMaxY, DWORD dwColor)
{
    if (wZone >= MAX_GANG_ZONES)
        return;
    if (m_bSlotState[wZone])
        Delete(wZone);

    GANG_ZONE *pZone = new GANG_ZONE;
    pZone->fRect[0] = fMinX;
    pZone->fRect[1] = fMinY;
    pZone->fRect[2] = fMaxX;
    pZone->fRect[3] = fMaxY;
    pZone->dwColor = dwColor;
    pZone->dwAltColor = dwColor;
    pZone->bFlashing = false;
    m_pGangZone[wZone] = pZone;
    m_bSlotState[wZone] = true;
}

void CGangZonePool::Flash(WORD wZone, DWORD dwColor)
{
    if (wZone >= MAX_GANG_ZONES || !m_bSlotState[wZone])
        return;
    m_pGangZone[wZone]->dwAltColor = dwColor;
    m_pGangZone[wZone]->bFlashing = true;
}

void CGangZonePool::StopFlash(WORD wZone)
{
    if (wZone >= MAX_GANG_ZONES || !m_bSlotState[wZone])
        return;
    m_pGangZone[wZone]->dwAltColor = m_pGangZone[wZone]->dwColor;
    m_pGangZone[wZone]->bFlashing = false;
}

void CGangZonePool::Delete(WORD wZone)
{
    if (wZone >= MAX_GANG_ZONES || !m_bSlotState[wZone])
        return;
    delete m_pGangZone[wZone];
    m_pGangZone[wZone] = nullptr;
    m_bSlotState[wZone] = false;
}

void CGangZonePool::Draw(bool bFullMap)
{
    bool bAlt = (NetGetTickCount() / GANG_ZONE_FLASH_TIME) & 1;
    for (int i = 0; i < MAX_GANG_ZONES; i++)
    {
        if (!m_bSlotState[i])
            continue;
        GANG_ZONE *pZone = m_pGangZone[i];
        DWORD c = pZone->bFlashing && bAlt ? pZone->dwAltColor : pZone->dwColor;
        // sa-mp hands over min x, max y, max x, min y as the rect's memory (left, top, right, bottom) and the
        // colour dword as the CRGBA's bytes, so red is the low byte
        CRect rect(pZone->fRect[0], pZone->fRect[1], pZone->fRect[2], pZone->fRect[3]);
        CRadar::DrawAreaOnRadar(rect, CRGBA((UInt8)c, (UInt8)(c >> 8), (UInt8)(c >> 16), (UInt8)(c >> 24)), bFullMap);
    }
}

void NetDrawGangZones(bool bFullMap)
{
    if (pNetGame && pNetGame->GetGangZonePool())
        pNetGame->GetGangZonePool()->Draw(bFullMap);
}

void NetHook_DrawRadarAreas()
{
    NetDrawGangZones(false);
}
