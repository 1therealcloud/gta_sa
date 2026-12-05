#pragma once

#include "../Core/dma.h"
#include "Ped.h"

class CEmergencyPed : public CPed
{
public:
    CEmergencyPed(uint32, uint32);
    virtual ~CEmergencyPed();
    virtual void ProcessControl();
    void MedicAI();
    void FiremanAI();
    bool InRange(CPed *pInjuredPed);
};
