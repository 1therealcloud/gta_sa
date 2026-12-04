#pragma once

#include "netgame.h"

#define MAX_LABELS_TOTAL MAX_LABELS

struct TEXT_LABELS
{
    char *text;
    DWORD color;
    CVector pos;
    float drawDistance;
    bool useLineOfSight;
    WORD attachedToPlayerID;
    WORD attachedToVehicleID;
};

class CLabelPool
{
public:
    CLabelPool();
    ~CLabelPool();

    void New(WORD wLabelID, const char *szText, DWORD dwColor, CVector vecPos, float fDrawDistance, bool bUseLOS, WORD wAttachedToPlayerID, WORD wAttachedToVehicleID);
    bool Delete(WORD wLabelID);
    void Draw();

    TEXT_LABELS *GetAt(WORD wLabelID) { return wLabelID < MAX_LABELS_TOTAL && m_bSlotState[wLabelID] ? &m_Labels[wLabelID] : nullptr; }
    bool GetSlotState(WORD wLabelID) { return wLabelID < MAX_LABELS_TOTAL && m_bSlotState[wLabelID]; }

private:
    TEXT_LABELS m_Labels[MAX_LABELS_TOTAL];
    bool m_bSlotState[MAX_LABELS_TOTAL];
};
