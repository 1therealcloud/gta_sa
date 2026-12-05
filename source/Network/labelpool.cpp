#include "labelpool.h"
#include "guiinterface.h"
#include "playerpool.h"
#include "remoteplayer.h"
#include "localplayer.h"
#include "vehiclepool.h"
#include "netutil.h"
#include "../Core/Camera.h"
#include "../Peds/PlayerPed.h"
#include "../Vehicles/Vehicle.h"

CLabelPool::CLabelPool()
{
    memset(m_Labels, 0, sizeof(m_Labels));
    for (int i = 0; i < MAX_LABELS_TOTAL; i++)
        m_bSlotState[i] = false;
}

CLabelPool::~CLabelPool()
{
    for (int i = 0; i < MAX_LABELS_TOTAL; i++)
        Delete((WORD)i);
}

void CLabelPool::New(WORD wLabelID, const char *szText, DWORD dwColor, CVector vecPos, float fDrawDistance, bool bUseLOS, WORD wAttachedToPlayerID, WORD wAttachedToVehicleID)
{
    if (wLabelID >= MAX_LABELS_TOTAL)
        return;
    if (m_bSlotState[wLabelID])
        Delete(wLabelID);

    TEXT_LABELS *pLabel = &m_Labels[wLabelID];
    size_t len = szText ? strlen(szText) : 0;
    pLabel->text = new char[len + 1];
    memcpy(pLabel->text, szText ? szText : "", len + 1);
    // the server sends rgba, the label draws argb
    pLabel->color = (dwColor << 24) | (dwColor >> 8);
    pLabel->pos = vecPos;
    pLabel->drawDistance = fDrawDistance;
    pLabel->useLineOfSight = bUseLOS;
    pLabel->attachedToPlayerID = wAttachedToPlayerID;
    pLabel->attachedToVehicleID = wAttachedToVehicleID;
    m_bSlotState[wLabelID] = true;
}

bool CLabelPool::Delete(WORD wLabelID)
{
    if (wLabelID >= MAX_LABELS_TOTAL || !m_bSlotState[wLabelID])
        return false;
    delete[] m_Labels[wLabelID].text;
    m_Labels[wLabelID].text = nullptr;
    m_bSlotState[wLabelID] = false;
    return true;
}

void CLabelPool::Draw()
{
    if (!pLabel)
        return;

    CVector vecCam = TheCamera.GetPosition();
    pLabel->Begin();
    for (int i = 0; i < MAX_LABELS_TOTAL; i++)
    {
        if (!m_bSlotState[i])
            continue;
        TEXT_LABELS *pText = &m_Labels[i];

        // attached labels hold an offset from their parent
        CVector vecPos = pText->pos;
        if (pText->attachedToPlayerID != INVALID_PLAYER_ID)
        {
            if (pText->attachedToPlayerID == pNetGame->GetPlayerPool()->GetLocalPlayerID())
                continue;
            CRemotePlayer *pPlayer = pNetGame->GetPlayerPool()->GetAt(pText->attachedToPlayerID);
            CPed *pPed = pPlayer ? (CPed *)pPlayer->GetPlayerPed() : nullptr;
            if (!pPed)
                continue;
            vecPos += pPed->GetPosition();
        }
        else if (pText->attachedToVehicleID != INVALID_VEHICLE_ID)
        {
            CVehicle *pVehicle = pNetGame->GetVehiclePool()->GetAt(pText->attachedToVehicleID);
            if (!pVehicle)
                continue;
            vecPos += pVehicle->GetPosition();
        }

        if ((vecPos - vecCam).Magnitude() > pText->drawDistance)
            continue;
        #pragma todo("sa-mp label draw: player labels at bone 8 + 0.05 * camera distance up, vehicle offset through the matrix, distances from the local ped (camera when spectating), text through ChatPrepareMessage")
        // sa-mp only shadows fully opaque labels
        bool bShadow = (pText->color & 0xff000000) == 0xff000000;
        pLabel->Draw(&vecPos, pText->text, pText->color, bShadow, pText->useLineOfSight);
    }
    pLabel->End();
}
