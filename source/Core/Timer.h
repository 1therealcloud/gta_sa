#pragma once

#include "dma.h"

// the time step is a 50th of a second (20 ms): a speed per step times this is per second. Real name unknown: Android
// has the literals
#define TIMER_STEPS_PER_SECOND 50.0f  // real name unknown

class CTimer
{
public:
    static uint32 m_snTimeInMilliseconds;
    static uint32 m_snTimeInMillisecondsNonClipped;
    static uint32 m_snPreviousTimeInMilliseconds;
    static uint32 m_snPPreviousTimeInMilliseconds;
    static uint32 m_snPPPreviousTimeInMilliseconds;
    static uint32 m_snPPPPreviousTimeInMilliseconds;
    static uint32 m_snPreviousTimeInMillisecondsNonClipped;
    static uint32 m_snTimeInMillisecondsPauseMode;
    static float game_FPS;
    static float ms_fSlowMotionScale;
    static float ms_fTimeScale;
    static float ms_fTimeStep;
    static float ms_fTimeStepNonClipped;
    static float ms_fOldTimeStep;
    static UInt32 m_FrameCounter;
    static bool m_UserPause;
    static bool m_CodePause;
    static bool8 bSlowMotionActive;
    static bool8 bSkipProcessThisFrame;
    static void Initialise();
    static void Shutdown();
    static void Stop();
    static void Update();
    static void UpdateVariables(float timeElapsed);
    static void Suspend();
    static void Resume();
    static uint32 GetTimeInMilliseconds() { return m_snTimeInMilliseconds; }
    static uint32 GetTimeInMillisecondsNonClipped() { return m_snTimeInMillisecondsNonClipped; }
    static uint32 GetPreviousTimeInMilliseconds() { return m_snPreviousTimeInMilliseconds; }
    static uint32 GetPPreviousTimeInMilliseconds() { return m_snPPreviousTimeInMilliseconds; }
    static uint32 GetPPPreviousTimeInMilliseconds() { return m_snPPPreviousTimeInMilliseconds; }
    static uint32 GetPPPPreviousTimeInMilliseconds() { return m_snPPPPreviousTimeInMilliseconds; }
    static uint32 GetPreviousTimeInMillisecondsNonClipped() { return m_snPreviousTimeInMillisecondsNonClipped; }
    // ahead of GetTimeElapsedInMilliseconds, which calls it: cl 13 compiles an inline that calls one whose body comes
    // later at the end of the unit, and its callers wait for it, where the original has CIdleCam::ProcessIdleCamTicker,
    // CTaskSimplePlayerOnFoot::PlayerControlFighter and CTaskSimpleChoking::ProcessPed in place (#3750, ord6)
    static float GetTimeStep() { return ms_fTimeStep; }
    // through GetTimeStep: carai.cpp's run has this copy (41bd30) and GetTimeStep's (41bd50) but no
    // GetTimeStepInSeconds (the first is carctrl.cpp's, 420b00). Android's `ms_fTimeStep / 50.0f * 1000.0f` folds the
    // constants another way (gangwars.cpp), and with the member in brackets CTaskSimpleGunControl::ProcessPed's later
    // MagnitudeSqr keeps other operands: the inline call is part of what it spends (#3751)
    static uint32 GetTimeElapsedInMilliseconds() { return (GetTimeStep() / TIMER_STEPS_PER_SECOND) * 1000.0f; }
    static float GetTimeElapsedInSeconds() { return GetTimeElapsedInMilliseconds() / 1000.0f; }
    // the member, as Android's: script.cpp's run has this copy (4633b0) and no GetTimeStepInSecondsNonClipped (the
    // first is 5328a0), and the original has no GetTimeStepNonClipped at all. Without the brackets 4633b0 differs
    // (inl4, #3751)
    static uint32 GetTimeElapsedInMillisecondsNonClipped()
    {
        return (ms_fTimeStepNonClipped / TIMER_STEPS_PER_SECOND) * 1000.0f;
    }
    // GetTimeScale's body ahead of SetTimeScale's: the original's copies in cheat.cpp's run are GetTimeScale (4383e0)
    // then SetTimeScale (4383f0). libGTASA declares SetTimeScale first (Timer.h:88, GetTimeScale :89) but defines it
    // after the class (:115). Defined after the class here, it changes PedGroup's count-fragile 5f8180 (9 bytes), so
    // the two swap places in the class instead (#3750, phi)
    static float GetTimeScale() { return ms_fTimeScale; }
    static void SetTimeScale(float fTimeScale) { ms_fTimeScale = fTimeScale; }
    // PC's: Android's `timeStep > 0.00001f ? timeStep : 0.00001f` stores either arm with an integer mov, where
    // CPhysical::ApplySpeed and ProcessCollision pick the value on the x87 stack and store it once (#6)
    static void SetTimeStep(float timeStep)
    {
        if (timeStep <= 0.00001f)
            timeStep = 0.00001f;
        ms_fTimeStep = timeStep;
    }
    static float GetTimeStepNonClipped() { return ms_fTimeStepNonClipped; }
    static float GetTimeStepInSeconds() { return (ms_fTimeStep / TIMER_STEPS_PER_SECOND); }
    static float GetTimeStepInSecondsNonClipped() { return (ms_fTimeStepNonClipped / TIMER_STEPS_PER_SECOND); }
    static float GetOldTimeStep() { return ms_fOldTimeStep; }
    // libGTASA's DWARF declares it here (Timer.h:96) and nothing has code for it; PC's copy is script.obj's 4633d0,
    // `xor eax, eax; ret`, after GetTimeElapsedInMillisecondsNonClipped's 4633b0 (stb's 2026-11-27-1331, #3751). Its
    // IL moves every later .pch record 0x56 on, which Ped.h's readers take with ~CAEPedWeaponAudioEntity's (pch7)
    static uint32 GetDebugTimer() { return 0; }
    static uint32 GetCyclesPerMillisecond();
    static uint32 GetCyclesPerFrame();
    static uint32 GetCurrentTimeInCycles();
    static uint32 GetCurrentTimeInMilleseconds() { return GetCurrentTimeInCycles() / GetCyclesPerMillisecond(); }
    static uint32 GetCurrentTimeInPauseMode() { return m_snTimeInMillisecondsPauseMode; }
    static bool GetIsSlowMotionActive();
    static void StartUserPause();
    static void EndUserPause();
};

// either pause. libGTASA's rows put all of a `CTimer::m_UserPause || CTimer::m_CodePause` test (both loads and both
// branches) at one column, where the two written out have a column each: a macro (#2777). real name unknown: named
// from what it tests
#define TIMER_PAUSED (CTimer::m_UserPause || CTimer::m_CodePause)
// and neither: the rows put a negated test's code at the condition's first column too, where `!TIMER_PAUSED` has it
// one column on (after the `!`) and `TIMER_NOT_PAUSED` adds the comparison's column inside an `&&`. real name
// unknown: named from what it tests
#define TIMER_NOT_PAUSED (!CTimer::m_UserPause && !CTimer::m_CodePause)
