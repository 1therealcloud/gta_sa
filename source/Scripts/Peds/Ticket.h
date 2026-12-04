// ticket.txt (TICKET): a ped plays a ticket machine
#pragma once

#include "AttractorPed.h"

class CTicket : public CAttractorPed
{
protected:
    virtual bool ProcessStep();

public:
    static void Register();
    static CPedBrain *Create(CPed *pPed, bool bCreatedAtAttractor);

    CTicket(CPed *pPed, bool bCreatedAtAttractor);
};
