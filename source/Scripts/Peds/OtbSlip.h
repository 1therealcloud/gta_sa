// otbslp.txt (OTBSLP): an otb punter fills in a betting slip
#pragma once

#include "AttractorPed.h"

class COtbSlip : public CAttractorPed
{
protected:
    virtual bool ProcessStep();

public:
    static void Register();
    static CPedBrain *Create(CPed *pPed, bool bCreatedAtAttractor);

    COtbSlip(CPed *pPed, bool bCreatedAtAttractor);
};
