#include "OtbTill.h"

void COtbTill::Register()
{
    CBrains::RegisterPedBrain("OTBTILL", Create);
}

CPedBrain *COtbTill::Create(CPed *pPed, bool bCreatedAtAttractor)
{
    return new COtbTill(pPed, bCreatedAtAttractor);
}

COtbTill::COtbTill(CPed *pPed, bool bCreatedAtAttractor)
    : CAttractorPed(pPed, bCreatedAtAttractor, "INT_SHOP", GATE_OTB)
{
}

bool COtbTill::ProcessStep()
{
    switch (m_Step)
    {
    case 0:
        PlayAnim("IDLE_CHAT", "PED", 4.0f, true, false, false, false, 5000);
        m_Step++;
        break;
    case 1:
        if (IsAnimDone())
        {
            PlayAnim("SHOP_PAY", "INT_SHOP", 1000.0f, false, false, false, false, 0);
            m_Step++;
        }
        break;
    case 2:
        if (IsAnimDone())
            return false;
        break;
    }
    return true;
}

void COtbTill::Leave()
{
    CAttractorPed::Leave();
    UseClosestAttractor(50.0f, "OTBWTCH");
}
