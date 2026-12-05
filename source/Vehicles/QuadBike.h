#pragma once

#include "../Core/dma.h"
#include "Automobile.h"
#include "handlingMgr.h"

class CPed;

// 0x9bc bytes
class CQuadBike : public CAutomobile
{
public:
    tBikeHandlingData *pBikeHandling;  // 0x988
    CRideAnimData RideAnimData;  // 0x98c
    float m_fSwingArmLength;  // 0x9a8
    float m_fForkYOffset;  // 0x9ac
    float m_fForkZOffset;  // 0x9b0
    float m_fSteerAngleTan;  // 0x9b4
    UInt8 bWheelieForCamera : 1;  // 0x9b8
    CQuadBike(int, UInt8);
    virtual ~CQuadBike();
    virtual void SetupSuspensionLines();
    virtual void ResetSuspension();
    virtual void ProcessControl();
    virtual bool ProcessAI(uint32 &nProcContFlags);
    virtual void ProcessControlInputs(uint8 CtrlNum);
    virtual void ProcessSuspension();
    virtual void ProcessDrivingAnims(CPed *pPed, bool8 playRadioAnim);
    virtual CRideAnimData *GetRideAnimData() { return &RideAnimData; }
    virtual void PreRender();
    virtual void Fix();
    virtual void SetupDamageAfterLoad();
};
