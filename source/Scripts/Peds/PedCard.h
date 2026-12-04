// pedcard.txt (PEDCARD): a casino ped plays cards
#pragma once

#include "AttractorPed.h"

class CPedCard : public CAttractorPed
{
protected:
    virtual bool ProcessStep();

public:
    static void Register();
    static CPedBrain *Create(CPed *pPed, bool bCreatedAtAttractor);

    CPedCard(CPed *pPed, bool bCreatedAtAttractor);
};
