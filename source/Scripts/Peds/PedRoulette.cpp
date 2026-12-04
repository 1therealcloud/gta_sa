#include "PedRoulette.h"

void CPedRoulette::Register()
{
    CBrains::RegisterPedBrain("PEDROUL", Create);
}

CPedBrain *CPedRoulette::Create(CPed *pPed, bool bCreatedAtAttractor)
{
    return new CPedRoulette(pPed, bCreatedAtAttractor);
}

CPedRoulette::CPedRoulette(CPed *pPed, bool bCreatedAtAttractor)
    : CAttractorPed(pPed, bCreatedAtAttractor, "CASINO", GATE_CASINO)
{
}

bool CPedRoulette::ProcessStep()
{
    switch (m_Step)
    {
    case 0:
        PlayAnim("ROULETTE_IN", "CASINO", 4.0f, false, false, false, false, -1);
        m_Step++;
        break;
    case 1:
        if (IsAnimDone())
        {
            PlayAnim("ROULETTE_BET", "CASINO", 4.0f, false, false, false, false, -1);
            Say(103);
            m_Step++;
        }
        break;
    case 2:
        if (IsAnimDone())
        {
            PlayAnim("ROULETTE_LOOP", "CASINO", 4.0f, true, false, false, true, Random(8000, 15000));
            m_Step++;
        }
        break;
    case 3:
        if (IsAnimDone())
        {
            if (Random(0, 100) > 50)
            {
                PlayAnim("ROULETTE_WIN", "CASINO", 4.0f, false, false, false, false, -1);
                Say(100);
            }
            else
            {
                PlayAnim("ROULETTE_LOSE", "CASINO", 4.0f, false, false, false, false, -1);
                Say(101);
            }
            m_Step++;
        }
        break;
    case 4:
        if (IsAnimDone())
        {
            // another spin, or cash out
            if (Random(0, 100) > 50)
                m_Step = 1;
            else
            {
                PlayAnim("ROULETTE_OUT", "CASINO", 4.0f, false, false, false, false, -1);
                m_Step++;
            }
        }
        break;
    case 5:
        if (IsAnimDone())
            return false;
        break;
    }
    return true;
}
