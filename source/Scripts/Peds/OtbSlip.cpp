#include "OtbSlip.h"

void COtbSlip::Register()
{
    CBrains::RegisterPedBrain("OTBSLP", Create);
}

CPedBrain *COtbSlip::Create(CPed *pPed, bool bCreatedAtAttractor)
{
    return new COtbSlip(pPed, bCreatedAtAttractor);
}

COtbSlip::COtbSlip(CPed *pPed, bool bCreatedAtAttractor) : CAttractorPed(pPed, bCreatedAtAttractor, "OTB", GATE_OTB)
{
}

bool COtbSlip::ProcessStep()
{
    switch (m_Step)
    {
    case 0:
        PlayAnim("BETSLP_IN", "OTB", 4.0f, false, false, false, false, -1);
        m_Step++;
        break;
    case 1:
    case 3:
        if (IsAnimDone())
        {
            PlayAnim("BETSLP_LOOP", "OTB", 4.0f, true, false, false, true, Random(4000, 8000));
            m_Step++;
        }
        break;
    case 2:
        if (IsAnimDone())
        {
            if (Random(0, 100) > 50)
                PlayAnim("BETSLP_LKABT", "OTB", 16.0f, false, false, false, false, -1);
            else
                PlayAnim("BETSLP_TNK", "OTB", 16.0f, false, false, false, false, -1);
            m_Step++;
        }
        break;
    case 4:
        if (IsAnimDone())
        {
            PlayAnim("BETSLP_OUT", "OTB", 4.0f, false, false, false, false, -1);
            m_Step++;
        }
        break;
    case 5:
        if (IsAnimDone())
            return false;
        break;
    }
    return true;
}
