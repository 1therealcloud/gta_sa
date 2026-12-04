#include "PedSlot.h"

void CPedSlot::Register()
{
    CBrains::RegisterPedBrain("PEDSLOT", Create);
}

CPedBrain *CPedSlot::Create(CPed *pPed, bool bCreatedAtAttractor)
{
    return new CPedSlot(pPed, bCreatedAtAttractor);
}

CPedSlot::CPedSlot(CPed *pPed, bool bCreatedAtAttractor)
    : CAttractorPed(pPed, bCreatedAtAttractor, "CASINO", GATE_CASINO)
{
}

bool CPedSlot::ProcessStep()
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
            PlayAnim("SLOT_WAIT", "CASINO", 4.0f, true, false, false, true, Random(1500, 5000));
            m_Step++;
        }
        break;
    case 3:
        if (IsAnimDone())
        {
            if (Random(0, 100) > 50)
                PlayAnim("SLOT_BET_02", "CASINO", 4.0f, false, false, false, false, -1);
            else
                PlayAnim("SLOT_WAIT", "CASINO", 4.0f, false, false, false, false, -1);
            m_Step++;
        }
        break;
    case 4:
        if (IsAnimDone())
        {
            if (Random(0, 100) > 50)
            {
                PlayAnim("SLOT_WIN_OUT", "CASINO", 4.0f, false, false, false, false, -1);
                Say(104);
            }
            else
                PlayAnim("SLOT_LOSE_OUT", "CASINO", 4.0f, false, false, false, false, -1);
            m_Step++;
        }
        break;
    case 5:
        if (IsAnimDone())
        {
            // play again from the start, or leave
            if (Random(0, 100) > 50)
                m_Step = 0;
            else
                return false;
        }
        break;
    }
    return true;
}
