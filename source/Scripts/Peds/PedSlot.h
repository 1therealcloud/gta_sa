// pedslot.txt (PEDSLOT): a casino ped plays a slot machine
#pragma once

#include "AttractorPed.h"

class CPedSlot : public CAttractorPed
{
protected:
    virtual bool ProcessStep();

public:
    static void Register();
    static CPedBrain *Create(CPed *pPed, bool bCreatedAtAttractor);

    CPedSlot(CPed *pPed, bool bCreatedAtAttractor);
};
