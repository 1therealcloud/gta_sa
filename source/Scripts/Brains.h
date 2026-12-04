// native replacements for the scm brain scripts that main.scm registers with 0929 (objects) and 0884 (attractors)
#pragma once

#include "../Maths/Vector.h"

class CEntity;
class CObject;
class CPed;
class CTask;

// one running brain, the native form of one streamed brain script instance. Process() is one script frame
class CBrain
{
public:
    CBrain();
    virtual ~CBrain();
    // false ends the brain, as terminate_this_script
    virtual bool Process() = 0;

protected:
    // the brain's ped for an attractor brain, as its script's 0@
    CPed *m_pBrainPed;

    // request_animation, has_animation_loaded and remove_animation; what is still requested is released with the brain
    void RequestAnimation(const char *pBlockName);
    bool HasAnimationLoaded(const char *pBlockName);
    void RemoveAnimation(const char *pBlockName);

    // GivePedScriptedTask: a NULL ped adds the task to the open sequence
    void GivePedTask(CPed *pPed, CTask *pTask, int iCommand);
    // get_script_task_status: CPedScriptedTaskRecordData::MAX_NUM_STAGES once the task is done
    static int GetPedTaskStatus(CPed *pPed, int iCommand);

    // open_sequence_task, close_sequence_task, perform_sequence_task and clear_sequence_task
    static int OpenSequence();
    static void CloseSequence(int iSequence);
    void PerformSequence(CPed *pPed, int iSequence);
    static void ClearSequence(int iSequence);

    // the task that task_play_anim and task_play_anim_secondary give
    static CTask *CreatePlayAnimTask(const char *pAnimName, const char *pGroupName, float fBlendDelta, bool bLoop,
                                     bool bLockX, bool bLockY, bool bHoldLastFrame, int iTime, bool bSecondary);
};

// a brain run for an object of a registered model while the player is in range
class CObjectBrain : public CBrain
{
public:
    // NULL once the object is deleted
    CObject *m_pObject;

    CObjectBrain(CObject *pObject);
    virtual ~CObjectBrain();

    // get_offset_from_object_in_world_coords
    CVector GetOffsetInWorld(float x, float y, float z) const;
    // get_object_heading, in degrees
    float GetHeading() const;
};

// a brain started for a ped using a QT_TRIGGER_SCRIPT attractor
class CPedBrain : public CBrain
{
public:
    // the script's 1@
    bool m_bCreatedAtAttractor;

    CPedBrain(CPed *pPed, bool bCreatedAtAttractor);
    virtual ~CPedBrain();

    // NULL once the ped is deleted
    CPed *GetPed() const { return m_pBrainPed; }
};

typedef CObjectBrain *(*ObjectBrainFactory)(CObject *pObject);
typedef CPedBrain *(*PedBrainFactory)(CPed *pPed, bool bCreatedAtAttractor);

// the registry: owns the live brains, starts them by the original rules and ticks them once a frame
class CBrains
{
public:
    // the default of 0929's activation range
    static const float DEFAULT_OBJECT_RANGE;

    // clears the live brains and registers every native brain
    static void Init();
    static void Shutdown();
    static void Process();

    // 0929: allocate_streamed_script_to_object, by model name
    static void RegisterObjectBrain(const char *pModelName, ObjectBrainFactory Factory,
                                    float fRange = DEFAULT_OBJECT_RANGE, int Percentage = 100);
    // 0884: register_attractor_script_brain_for_code_use
    static void RegisterPedBrain(const char *pScriptName, PedBrainFactory Factory);

    // engine hooks: true when a native brain takes the entity, so the scm brain is skipped
    static bool CheckIfNewObjectNeedsBrain(CObject *pObject);
    static bool HasPedBrain(const char *pScriptName);
    static bool StartPedBrain(const char *pScriptName, CPed *pPed, bool bCreatedAtAttractor);

    // CASHWIN, main.scm's casino result text: a win, a loss (negative) or NOWIN (0). Time 0 is 3000 ms, and Type 45
    // and 80 pick the race texts, 69 the blackjack push
    static void StartCashWin(int Amount, int Time = 0, int Type = 0);
};
