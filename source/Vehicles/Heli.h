// Partial: declarations are added as decompiled units need them.
#pragma once

#include "Automobile.h"

class CColModel;
class CEntity;
class CPed;
class FxSystem_c;

struct HeliSearchLight
{
    CVector vecSourcePosition;
    CVector vecTargetPosition;
    float radius;
    float brightness;
    UInt32 UniqueID;
    bool8 ClipIfColliding;
    bool8 bRenderGroundLight;
    CVector vecEllipseCentre;
    CVector vecEllipseForward;
    CVector vecEllipseSide;
};

// a new heli's lowest flight height, desired height and least height above the terrain. Real name unknown: Android
// has the literal
#define HELI_DEFAULT_FLIGHT_HEIGHT 10.0f  // real name unknown
// the search lights a frame draws, a police heli's SWAT (one to each rope,
// a rope hanging HELI_SWAT_ROPE_TIME frames after its man goes down it and living HELI_SWAT_ROPE_LIFE_TIME ms), and the
// search light's history of its target's place, sampled every HELI_SEARCHLIGHT_SAMPLE_TIME ms. Real names unknown:
// Android has the literals
#define MAX_HELI_SEARCHLIGHTS 4  // real name unknown
#define NUM_HELI_SWAT_ROPES 4  // real name unknown
#define HELI_SWAT_ROPE_TIME 170  // real name unknown
#define HELI_SWAT_ROPE_LIFE_TIME 20000  // real name unknown
#define NUM_HELI_SEARCHLIGHT_SAMPLES 6  // real name unknown
#define HELI_SEARCHLIGHT_SAMPLE_TIME 1000  // real name unknown
// the search light: full brightness up to HELI_SEARCHLIGHT_FULL_RANGE from the heli, fading out by
// HELI_SEARCHLIGHT_MAX_RANGE, and on from HELI_SEARCHLIGHT_ON_HOUR to HELI_SEARCHLIGHT_OFF_HOUR. The gun fires once its
// target is within HELI_SEARCHLIGHT_SHOOT_RANGE of the light's centre and the light has stayed on it for the wait (ms)
// that the player's wanted level gives. Real names unknown: Android has the literals
#define HELI_SEARCHLIGHT_FULL_RANGE 40.0f  // real name unknown
#define HELI_SEARCHLIGHT_MAX_RANGE 60.0f  // real name unknown
#define HELI_SEARCHLIGHT_ON_HOUR 19  // real name unknown
#define HELI_SEARCHLIGHT_OFF_HOUR 6  // real name unknown
#define HELI_SEARCHLIGHT_SHOOT_RANGE 7.0f  // real name unknown
#define HELI_FIRE_WAIT_NEVER 999999  // real name unknown: wanted levels 0 to 2
#define HELI_FIRE_WAIT_WANTED_3 10000  // real name unknown
#define HELI_FIRE_WAIT_WANTED_4 5000  // real name unknown
#define HELI_FIRE_WAIT_WANTED_5 3500  // real name unknown
#define HELI_FIRE_WAIT_WANTED_6 2000  // real name unknown
#define HELI_FIRE_WAIT_NOT_PLAYER 5000  // real name unknown: a target other than the player
// the gun's damage per round, and its time (ms) to the next round: a pause now and then, otherwise the firing interval.
// Real names unknown: Android has the literals
#define HELI_GUN_DAMAGE 20  // real name unknown
#define HELI_GUN_PAUSE_TIME 400  // real name unknown
#define HELI_GUN_FIRE_INTERVAL 150  // real name unknown
// the rotor's speed (m_aWheelAngularVelocity[1]): it spins up to HELI_ROTOR_MAX_SPEED by HELI_ROTOR_SPIN_UP a frame (an
// RC heli's by HELI_RC_ROTOR_SPIN_UP), flies from HELI_ROTOR_FLYING_SPEED, slows by HELI_ROTOR_SPIN_DOWN a time step with
// no one at the controls, and makes its "wooop" between HELI_ROTOR_WOOOP_MIN and HELI_ROTOR_WOOOP_MAX. Real names
// unknown: Android has the literals
#define HELI_ROTOR_MAX_SPEED 0.22f  // real name unknown
#define HELI_ROTOR_SPIN_UP 0.001f  // real name unknown
#define HELI_RC_ROTOR_SPIN_UP 0.003f  // real name unknown
#define HELI_ROTOR_FLYING_SPEED 0.15f  // real name unknown
#define HELI_ROTOR_SPIN_DOWN 0.00055f  // real name unknown
#define HELI_ROTOR_WOOOP_MIN 0.0044f  // real name unknown
#define HELI_ROTOR_WOOOP_MAX 0.154f  // real name unknown

// 0xa18 bytes, the vehicle pool's stride: the vehicle pool's storage is sized by CHeli (Pools.h)
class CHeli : public CAutomobile
{
public:
    static HeliSearchLight HeliSearchLights[MAX_HELI_SEARCHLIGHTS];
    static UInt32 NumberOfSearchLights;
    static bool bHeliControlsCheat;
    struct CHeliFlags
    {
        UInt8 bStopFlyingForAWhile : 1;
        UInt8 bUseSearchLightOnTarget : 1;
        UInt8 bWarnTarger : 1;
    };
    CHeli::CHeliFlags m_nHeliFlags;  // 0x988
    float m_fYawControl;  // 0x98c
    float m_fPitchControl;  // 0x990
    float m_fRollControl;  // 0x994
    float m_fThrottleControl;  // 0x998
    float m_fEngineSpeed;  // 0x99c
    float m_fMainRotorAngle;  // 0x9a0
    float m_fRearRotorAngle;  // 0x9a4
    float m_LowestFlightHeight;  // 0x9a8
    float m_DesiredHeight;  // 0x9ac
    float m_MinHeightAboveTerrain;  // 0x9b0
    float m_FlightDirection;  // 0x9b4
    bool m_bStopFlyingForAWhile;  // 0x9b8
    UInt8 m_nSwatOnBoard;  // 0x9b9
    UInt8 m_SwatRopeActive[NUM_HELI_SWAT_ROPES];  // 0x9ba
    float m_OldSearchLightX[NUM_HELI_SEARCHLIGHT_SAMPLES];  // 0x9c0
    float m_OldSearchLightY[NUM_HELI_SEARCHLIGHT_SAMPLES];  // 0x9d8
    UInt32 m_LastSearchLightSample;  // 0x9f0
    float m_SearchLightX;  // 0x9f4
    float m_SearchLightY;  // 0x9f8
    float m_SearchLightZ;  // 0x9fc
    float m_LightBrightness;  // 0xa00
    UInt32 m_LastTimeSearchLightWasTooFarAwayToShoot;  // 0xa04
    UInt32 m_nNextTalkTimer;  // 0xa08
    FxSystem_c **m_GunflashFxPtrs;  // 0xa0c
    uint8 m_FiringRateMultiplier;  // 0xa10
    bool8 m_bSearchLightOn;  // 0xa11
    float m_crashAndBurnTurnSpeed;  // 0xa14

    CHeli(int, UInt8);
    // the virtuals are in the order of _ZTV5CHeli
    virtual ~CHeli();  // vtable 0
    virtual void ProcessControl();  // vtable 10
    virtual void PreRender();  // vtable 17
    virtual void Render();  // vtable 18
    virtual void ProcessControlInputs(uint8 CtrlNum);  // vtable 24
    virtual void BlowUpCar(CEntity *pCulprit, Bool8 bInACutscene);  // vtable 41
    virtual bool SetUpWheelColModel(CColModel *pColModel) { return false; }  // vtable 43
    virtual bool BurstTyre(uint8 nWheelPieceType, bool bApplyForce) { return false; }  // vtable 44
    virtual void Fix();  // vtable 50
    virtual void SetupDamageAfterLoad();  // vtable 51
    virtual void ProcessFlyingCarStuff();  // vtable 68
    bool SendDownSwat();
    CVector FindSwatPositionRelativeToHeli(Int32 SwatNumber);
    static void InitHelis();
    static void UpdateHelis();
    static void AddHeliSearchLight(const CVector &vecSource, const CVector &vecDest, const float radius,
                                   const float brightness, UInt32 UniqueID, bool8 clipIfColliding,
                                   bool8 bRenderGroundLight);
    static void SearchLightCone(Int32 UniqueID, CVector position, CVector targetPos, float radius, float brightness,
                                bool8 clipIfColliding, bool8 doGroundLight, CVector *pVecEllipseCentre,
                                CVector *pVecEllipseForward, CVector *pVecEllipseSide, bool bFromScript,
                                float topRadius, float normalX, float normalY, float normalZ);
    static void Pre_SearchLightCone();
    static void Post_SearchLightCone();
    static void RenderAllHeliSearchLights();
    // libGTASA's DWARF declares this (Heli.h:122); no libGTASA unit defines it. Android's header has this body
    static UInt32 GetNumberOfHeliSearchLights() { return NumberOfSearchLights; }
    // Android has no such function, only PC's label names it. Static: CRenderer::PreRender calls it with nothing in ecx
    static void SpecialHeliPreRender();
};
