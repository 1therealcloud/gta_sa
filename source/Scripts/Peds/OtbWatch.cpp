#include "OtbWatch.h"

void COtbWatch::Register()
{
    CBrains::RegisterPedBrain("OTBWTCH", Create);
}

CPedBrain *COtbWatch::Create(CPed *pPed, bool bCreatedAtAttractor)
{
    return new COtbWatch(pPed, bCreatedAtAttractor);
}

COtbWatch::COtbWatch(CPed *pPed, bool bCreatedAtAttractor) : CAttractorPed(pPed, bCreatedAtAttractor, "OTB", GATE_OTB)
{
}

bool COtbWatch::ProcessStep()
{
    switch (m_Step)
    {
    case 0:
        PlayAnim("WTCHRACE_IN", "OTB", 4.0f, false, false, false, false, -1);
        m_Step++;
        break;
    case 1:
    case 3:
        if (IsAnimDone())
        {
            PlayAnim("WTCHRACE_LOOP", "OTB", 4.0f, true, false, false, true, Random(4000, 8000));
            m_Step++;
        }
        break;
    case 2:
        if (IsAnimDone())
        {
            if (Random(0, 100) > 50)
                PlayAnim("WTCHRACE_CMON", "OTB", 4.0f, false, false, false, false, -1);
            else
                PlayAnim("WTCHRACE_LOOP", "OTB", 4.0f, true, false, false, false, 1000);
            m_Step++;
        }
        break;
    case 4:
        if (IsAnimDone())
        {
            if (Random(0, 100) > 50)
                PlayAnim("WTCHRACE_WIN", "OTB", 4.0f, false, false, false, false, -1);
            else
                PlayAnim("WTCHRACE_LOSE", "OTB", 4.0f, false, false, false, false, -1);
            m_Step++;
        }
        break;
    case 5:
        if (IsAnimDone())
        {
            PlayAnim("WTCHRACE_OUT", "OTB", 4.0f, false, false, false, false, -1);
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

void COtbWatch::Leave()
{
    CAttractorPed::Leave();
    UseClosestAttractor(100.0f, "OTBSLP");
}
