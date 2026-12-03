#include "Crime.h"
#include "player.h"
#include "World.h"
#include "../Peds/PedType.h"
#include "../Peds/PlayerPed.h"
#include "../Text/text.h"
// the original's file works out Camera.h and handlingMgr.h's constants at startup (84d930-84d9d0, #383)

#include "../Text/messages.h"

void CCrime::ReportCrime(eCrimeType CrimeType, CEntity *pVictim, CPed *pCommitedby)
{
    if (!pCommitedby)
        return;
    if (pCommitedby->GetPedType() != PEDTYPE_PLAYER1 && pCommitedby->GetPedType() != PEDTYPE_PLAYER2)
        return;
    if (CrimeType == CRIME_HIT_PED && pVictim->GetIsTypePed() && IsPedPointerValid((CPed *)pVictim) &&
        pCommitedby->GetWantedLevel() == 0 && ((CPed *)pVictim)->m_nPedFlags.bBeingChasedByPolice)
    {
        CPed *pVictimPed = (CPed *)pVictim;
        if (pVictimPed->GetPedState() != PED_DIE && pVictimPed->GetPedState() != PED_DEAD)
        {
            CMessages::AddBigMessage(TheText.Get("GOODBOY"), 5000, 0);
            CWorld::Players[CWorld::PlayerInFocus].Score += 50;
        }
        return;
    }
}
