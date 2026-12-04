#include "PedCard.h"

void CPedCard::Register()
{
    CBrains::RegisterPedBrain("PEDCARD", Create);
}

CPedBrain *CPedCard::Create(CPed *pPed, bool bCreatedAtAttractor)
{
    return new CPedCard(pPed, bCreatedAtAttractor);
}

CPedCard::CPedCard(CPed *pPed, bool bCreatedAtAttractor)
    : CAttractorPed(pPed, bCreatedAtAttractor, "CASINO", GATE_CASINO)
{
}

bool CPedCard::ProcessStep()
{
    switch (m_Step)
    {
    case 0:
        PlayAnim("CARDS_IN", "CASINO", 4.0f, false, false, false, false, -1);
        Say(93);
        m_Step++;
        break;
    case 1:
        if (IsAnimDone())
        {
            PlayAnim("CARDS_PICK_01", "CASINO", 4.0f, false, false, false, false, -1);
            m_Step++;
        }
        break;
    case 2:
        if (IsAnimDone())
        {
            PlayAnim("CARDS_LOOP", "CASINO", 4.0f, true, false, false, true, Random(8000, 15000));
            m_Step++;
        }
        break;
    case 3:
        if (IsAnimDone())
        {
            if (Random(0, 100) > 50)
            {
                PlayAnim("CARDS_RAISE", "CASINO", 4.0f, false, false, false, false, -1);
                Say(98);
            }
            else
            {
                PlayAnim("CARDS_PICK_02", "CASINO", 4.0f, false, false, false, false, -1);
                Say(93);
            }
            m_Step++;
        }
        break;
    case 4:
        if (IsAnimDone())
        {
            PlayAnim("CARDS_LOOP", "CASINO", 4.0f, true, false, false, true, Random(1500, 5000));
            Say(95);
            m_Step++;
        }
        break;
    case 5:
        if (IsAnimDone())
        {
            if (Random(0, 100) > 50)
            {
                PlayAnim("CARDS_WIN", "CASINO", 4.0f, false, false, false, false, -1);
                Say(96);
            }
            else
            {
                PlayAnim("CARDS_LOSE", "CASINO", 4.0f, false, false, false, false, -1);
                Say(94);
            }
            m_Step++;
        }
        break;
    case 6:
        if (IsAnimDone())
        {
            // another hand, or cash out
            if (Random(0, 100) > 50)
                m_Step = 1;
            else
            {
                PlayAnim("CARDS_OUT", "CASINO", 4.0f, false, false, false, false, -1);
                m_Step++;
            }
        }
        break;
    case 7:
        if (IsAnimDone())
            return false;
        break;
    }
    return true;
}
