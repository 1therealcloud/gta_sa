// pedroul.txt (PEDROUL): a casino ped plays roulette
#pragma once

#include "AttractorPed.h"

class CPedRoulette : public CAttractorPed
{
protected:
    virtual bool ProcessStep();

public:
    static void Register();
    static CPedBrain *Create(CPed *pPed, bool bCreatedAtAttractor);

    CPedRoulette(CPed *pPed, bool bCreatedAtAttractor);
};
