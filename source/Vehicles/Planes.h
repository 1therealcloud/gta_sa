// Partial: declarations are added as decompiled units need them.
#pragma once

#include "Automobile.h"

class CColModel;
class CEntity;
class CPed;
class CVector;
class FxSystem_c;

// a new plane's lowest flight height, desired height and least height above the terrain (its extended removal range is
// carctrl.h's CAR_MAX_EXTENDED_REMOVAL_RANGE). Real names unknown: Android has the literals
#define PLANE_DEFAULT_LOWEST_FLIGHT_HEIGHT 15.0f  // real name unknown
#define PLANE_DEFAULT_DESIRED_HEIGHT 25.0f  // real name unknown
#define PLANE_DEFAULT_MIN_HEIGHT_ABOVE_TERRAIN 20.0f  // real name unknown
// the Hydra's (Android's harrier's) jet nozzles, m_fxSysNozzle's, and a plane's fire's time (ms) after it's hit. Real
// names unknown: Android has the literals
#define HARRIER_NUM_NOZZLES 4  // real name unknown
#define PLANE_FIRE_MIN_TIME 2000  // real name unknown
#define PLANE_FIRE_MAX_TIME 4000  // real name unknown
// 0xa04 bytes: what CRemote::GivePlayerRemoteControlledCar's new CPlane asks for
class CPlane : public CAutomobile
{
public:
    static float ANDROM_COL_ANGLE_MULT;
    float m_fYawControl;  // 0x988
    float m_fPitchControl;  // 0x98c
    float m_fRollControl;  // 0x990
    float m_fThrottleControl;  // 0x994
    float m_fScriptThrottleControl;  // 0x998
    float m_fPreviousRoll;  // 0x99c
    uint32 m_nStallCounter;  // 0x9a0
    float m_TakeOffDirection;  // 0x9a4
    float m_LowestFlightHeight;  // 0x9a8
    float m_DesiredHeight;  // 0x9ac
    float m_MinHeightAboveTerrain;  // 0x9b0
    float m_FlightDirection;  // 0x9b4
    float m_FlightDirectionAvoidingTerrain;  // 0x9b8
    float m_OldTilt;  // 0x9bc
    UInt32 m_OnGroundTimer;  // 0x9c0
    float m_fEngineSpeed;  // 0x9c4
    float m_fPropellerAngle;  // 0x9c8
    float m_fLGearAngle;  // 0x9cc
    uint32 m_nDamageControlWaveCounter;  // 0x9d0
    FxSystem_c **m_GunflashFxPtrs;  // 0x9d4
    uint8 m_FiringRateMultiplier;  // 0x9d8
    uint32 m_FireMissilePressedTime;  // 0x9dc
    CEntity *m_pLastMissileTarget;  // 0x9e0
    uint32 m_LastHSMissileLOSTime : 31;  // 0x9e4
    uint32 m_bLastHSMissileLOS : 1;
    FxSystem_c *m_fxSysNozzle[HARRIER_NUM_NOZZLES];  // 0x9e8
    FxSystem_c *m_fxSysFire;  // 0x9f8
    int32 m_fireTime;  // 0x9fc
    bool8 m_fxActive;  // 0xa00

    static int16 HARRIER_NOZZLE_ROTATE_LIMIT;
    static int16 HARRIER_NOZZLE_SWITCH_LIMIT;
    static float PLANE_MIN_PROP_SPEED;
    static float PLANE_STD_PROP_SPEED;
    static float PLANE_MAX_PROP_SPEED;
    static float PLANE_ROC_PROP_SPEED;

    CPlane(int, UInt8);
    virtual ~CPlane();  // vtable 0
    virtual void ProcessControl();  // vtable 10
    virtual void ProcessControlInputs(uint8 CtrlNum);  // vtable 24
    virtual void ProcessFlyingCarStuff();  // vtable 68
    virtual void PreRender();  // vtable 17
    virtual void Render();  // vtable 18
    void IsAlreadyFlying();
    virtual void VehicleDamage(float fImpulse, uint16 nPieceType, CEntity *pDamageEntity, CVector *pVecDamagePos,
                               CVector *pVecDamageNormal, eWeaponType weaponType);  // vtable 56
    void SetGearUp();
    void SetGearDown();
    virtual bool SetUpWheelColModel(CColModel *pColModel) { return false; }  // vtable 43
    virtual bool BurstTyre(uint8 nWheelPieceType, bool bApplyForce) { return false; }  // vtable 44
    virtual void OpenDoor(CPed *pPed, int32 index, eDoors DoorID, float timeRatio,
                          bool bPlaySoundSample);  // vtable 27
    virtual void BlowUpCar(CEntity *pCulprit, Bool8 bInACutscene);  // vtable 41
    virtual void Fix();  // vtable 50
    virtual void SetupDamageAfterLoad();  // vtable 51
};
