// otbtill.txt (OTBTILL): an otb punter pays at the till, then goes to watch a race
#pragma once

#include "AttractorPed.h"

class COtbTill : public CAttractorPed
{
protected:
    virtual bool ProcessStep();
    virtual void Leave();

public:
    static void Register();
    static CPedBrain *Create(CPed *pPed, bool bCreatedAtAttractor);

    COtbTill(CPed *pPed, bool bCreatedAtAttractor);
};
