#include "labelpool.h"
#include "guiinterface.h"
#include "playerpool.h"
#include "remoteplayer.h"
#include "localplayer.h"
#include "vehiclepool.h"
#include "netutil.h"
#include "gui/chatwindow.h"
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

    CPlayerPed *pLocalPed = pNetGame->GetPlayerPool()->GetLocalPlayer()->GetPed();
    if (!pLocalPed)
        return;
    CLocalPlayer *pLocal = pNetGame->GetPlayerPool()->GetLocalPlayer();
    CVector vecCam = TheCamera.GetPosition();
    // distance reference is the camera while spectating or in rc mode
    CVector vecRef = (pLocal->IsSpectating() || pLocal->IsInRCMode()) ? vecCam : pLocalPed->GetPosition();

    pLabel->Begin();
    for (int i = 0; i < MAX_LABELS_TOTAL; i++)
    {
        if (!m_bSlotState[i])
            continue;
        TEXT_LABELS *pText = &m_Labels[i];
        if (!pText->text || !*pText->text)
            continue;
        // sa-mp only shadows fully opaque labels
        bool bShadow = (pText->color & 0xff000000) == 0xff000000;

        CVector vecPos;
        if (pText->attachedToPlayerID != INVALID_PLAYER_ID)
        {
            if (pText->attachedToPlayerID == pNetGame->GetPlayerPool()->GetLocalPlayerID())
                continue;
            CRemotePlayer *pPlayer = pNetGame->GetPlayerPool()->GetAt(pText->attachedToPlayerID);
            CPed *pPed = pPlayer ? (CPed *)pPlayer->GetPlayerPed() : nullptr;
            if (!pPed)
                continue;
            if ((pPed->GetPosition() - vecRef).Magnitude() > pText->drawDistance)
                continue;
            CVector vecBone;
            pPed->GetBonePosition(vecBone, BONETAG_JAW, false);
            float fHeight = (pPed->GetPosition() - vecCam).Magnitude() * 0.05f;
            vecPos.x = vecBone.x + pText->pos.x;
            vecPos.y = vecBone.y + pText->pos.y;
            vecPos.z = fHeight + pText->pos.z + vecBone.z;
        }
        else if (pText->attachedToVehicleID != INVALID_VEHICLE_ID)
        {
            CVehicle *pVehicle = pNetGame->GetVehiclePool()->GetAt(pText->attachedToVehicleID);
            if (!pVehicle)
                continue;
            if ((pVehicle->GetPosition() - vecRef).Magnitude() > pText->drawDistance)
                continue;
            vecPos = pVehicle->GetMatrix() * pText->pos;
        }
        else
        {
            if ((pLocalPed->GetPosition() - pText->pos).Magnitude() > pText->drawDistance)
                continue;
            vecPos = pText->pos;
        }
        pLabel->Draw(&vecPos, pText->text, pText->color, bShadow, pText->useLineOfSight);
    }
    pLabel->End();
}
