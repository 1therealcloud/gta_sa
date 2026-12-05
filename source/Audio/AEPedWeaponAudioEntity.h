#pragma once

#include <stddef.h>
#include "AEBasicDefinitions.h"
#include "AEWeaponAudioEntity.h"
#include "../Core/dma.h"

class CEntity;
class CPed;

class CAEPedWeaponAudioEntity : public CAEWeaponAudioEntity
{
    Bool8 m_bInitialised;  // 0xa0
    CPed *m_pParentPed;  // 0xa4
public:
    CAEPedWeaponAudioEntity()
    {
        m_pParentPed = NULL;
        m_bInitialised = false;
    }
    ~CAEPedWeaponAudioEntity() {}
    void AddAudioEvent(tAudioEvent AudioEvent);
    void Initialise(CEntity *pPed);
    void Terminate();
    void Service();
};
