// otbwtch.txt (OTBWTCH): an otb punter watches a race, then goes to fill in a slip
#pragma once

#include "AttractorPed.h"

class COtbWatch : public CAttractorPed
{
protected:
    virtual bool ProcessStep();
    virtual void Leave();

public:
    static void Register();
    static CPedBrain *Create(CPed *pPed, bool bCreatedAtAttractor);

    COtbWatch(CPed *pPed, bool bCreatedAtAttractor);
};
