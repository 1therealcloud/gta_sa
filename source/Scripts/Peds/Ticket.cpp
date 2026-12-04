#include "Ticket.h"

void CTicket::Register()
{
    CBrains::RegisterPedBrain("TICKET", Create);
}

CPedBrain *CTicket::Create(CPed *pPed, bool bCreatedAtAttractor)
{
    return new CTicket(pPed, bCreatedAtAttractor);
}

CTicket::CTicket(CPed *pPed, bool bCreatedAtAttractor) : CAttractorPed(pPed, bCreatedAtAttractor, "CASINO", GATE_NONE)
{
}

bool CTicket::ProcessStep()
{
    switch (m_Step)
    {
    case 0:
        PlayAnim("SLOT_IN", "CASINO", 4.0f, false, false, false, false, -1);
        m_Step++;
        break;
    case 1:
        if (IsAnimDone())
        {
            // the script passes 2@ as the time, which still holds the task status
            PlayAnim("SLOT_BET_01", "CASINO", 4.0f, false, false, false, false, m_Var);
            m_Step++;
        }
        break;
    case 2:
        if (IsAnimDone())
        {
            PlayAnim("SLOT_WAIT", "CASINO", 4.0f, true, false, false, true, Random(5000, 10000));
            m_Step++;
        }
        break;
    case 3:
        if (IsAnimDone())
        {
            PlayAnim("SLOT_BET_02", "CASINO", 4.0f, false, false, false, false, -1);
            m_Step++;
        }
        break;
    case 4:
        if (IsAnimDone())
        {
            PlayAnim("SLOT_LOSE_OUT", "CASINO", 4.0f, false, false, false, false, -1);
            m_Step++;
        }
        break;
    case 5:
        if (IsAnimDone())
        {
            PlayAnim("SLOT_WAIT", "CASINO", 4.0f, true, false, false, true, Random(4000, 8000));
            m_Step++;
        }
        break;
    case 6:
        if (IsAnimDone())
            return false;
        break;
    }
    return true;
}
