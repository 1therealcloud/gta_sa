// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Animation/AnimManager.h"
#include "../Core/dma.h"
#include "Task.h"
#include "TaskGoTo.h"
#include "TaskTimer.h"
#include "TaskTypes.h"

// Using an interior info: the walk's target radius, the stand-still times (ms) for a lounge spot (in effect forever)
// and an office stand, the get-up anims' speed, and the most a sitting or lying ped slides to its spot each frame
#define INTERIOR_GO_TO_INFO_TARGET_RADIUS 0.2f  // real name unknown
#define INTERIOR_USE_INFO_STAND_FOREVER_TIME 9999999  // real name unknown
#define INTERIOR_USE_INFO_OFFICE_STAND_TIME 5000  // real name unknown
#define INTERIOR_GET_UP_ANIM_SPEED 3.0f  // real name unknown
#define INTERIOR_SIT_ALIGN_MAX_STEP 0.02f  // real name unknown

// CTaskInteriorSitAtDesk's rolls (of 100) above which it types, idles, reads, drinks or checks the time, and the loop
// anims' time ranges (ms): typing's, and the idle and bored loops'
#define INTERIOR_DESK_TYPE_ROLL 40  // real name unknown
#define INTERIOR_DESK_IDLE_ROLL 10  // real name unknown
#define INTERIOR_DESK_READ_ROLL 60  // real name unknown
#define INTERIOR_DESK_DRINK_ROLL 35  // real name unknown
#define INTERIOR_DESK_WATCH_ROLL 10  // real name unknown
#define INTERIOR_DESK_TYPE_MIN_TIME 7000  // real name unknown
#define INTERIOR_DESK_TYPE_MAX_TIME 12000  // real name unknown
#define INTERIOR_DESK_SHORT_LOOP_MIN_TIME 2000  // real name unknown
#define INTERIOR_DESK_SHORT_LOOP_MAX_TIME 5000  // real name unknown

class CAnimBlendAssociation;
class CEvent;
class CPed;
class CTask;
struct InteriorInfo_t;
class Interior_c;

class CTaskInteriorGoToInfo : public CTaskComplex
{
    InteriorInfo_t *m_pInteriorInfo;
    Interior_c *m_pInterior;
    bool8 m_doInstantly;
public:
    CTaskInteriorGoToInfo(InteriorInfo_t *pInteriorInfo, Interior_c *pInterior, bool8 doInstantly);
    virtual ~CTaskInteriorGoToInfo();
    virtual CTask *Clone() const;
    virtual int GetTaskType() const { return CTaskTypes::TASK_INTERIOR_GOTO_INFO; }
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
};

class CTaskInteriorUseInfo : public CTaskComplex
{
    InteriorInfo_t *m_pInteriorInfo;
    Interior_c *m_pInterior;
    int32 m_duration;
    bool8 m_doInstantly;
public:
    CTaskInteriorUseInfo(InteriorInfo_t *pInteriorInfo, Interior_c *pInterior, int32 duration, bool8 doInstantly);
    virtual ~CTaskInteriorUseInfo();
    virtual CTask *Clone() const;
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    virtual int GetTaskType() const { return CTaskTypes::TASK_INTERIOR_USE_INFO; }
    virtual CTask *CreateNextSubTask(CPed *pPed);
    virtual CTask *CreateFirstSubTask(CPed *pPed);
    virtual CTask *ControlSubTask(CPed *pPed);
};

class CTaskInteriorSitInChair : public CTaskSimple
{
    int32 m_duration;
    InteriorInfo_t *m_pInteriorInfo;
    bool8 m_doInstantly;
    CAnimBlendAssociation *m_pAnim;
    AnimationId m_prevAnimId;
    CTaskTimer m_taskTimer;
    bool8 m_updatePedPos;
    bool8 m_taskFinished;
    bool8 m_taskAborting;
public:
    CTaskInteriorSitInChair(int32 duration, InteriorInfo_t *pInteriorInfo, bool8 doInstantly);
    virtual ~CTaskInteriorSitInChair();
    virtual CTask *Clone() const;
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    virtual int GetTaskType() const { return CTaskTypes::TASK_INTERIOR_SIT_ON_CHAIR; }
    virtual bool ProcessPed(CPed *pPed);
private:
    static void FinishAnimCB(CAnimBlendAssociation *pAnim, void *pData);
};

class CTaskInteriorLieInBed : public CTaskSimple
{
    int32 m_duration;
    InteriorInfo_t *m_pInteriorInfo;
    bool8 m_rightHandSide;
    bool8 m_doInstantly;
    CAnimBlendAssociation *m_pAnim;
    AnimationId m_prevAnimId;
    CTaskTimer m_taskTimer;
    bool8 m_updatePedPos;
    bool8 m_taskFinished;
    bool8 m_taskAborting;
    int32 m_animOffset;
public:
    CTaskInteriorLieInBed(int32 duration, InteriorInfo_t *pInteriorInfo, bool8 rightHandSide, bool8 doInstantly);
    virtual ~CTaskInteriorLieInBed();
    virtual CTask *Clone() const;
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    virtual int GetTaskType() const { return CTaskTypes::TASK_INTERIOR_LIE_IN_BED; }
    virtual bool ProcessPed(CPed *pPed);
private:
    static void FinishAnimCB(CAnimBlendAssociation *pAnim, void *pData);
};

class CTaskInteriorSitAtDesk : public CTaskSimple
{
    int32 m_duration;
    InteriorInfo_t *m_pInteriorInfo;
    bool8 m_doInstantly;
    CAnimBlendAssociation *m_pAnim;
    AnimationId m_prevAnimId;
    CTaskTimer m_taskTimer;
    CTaskTimer m_animTimer;
    bool8 m_updatePedPos;
    bool8 m_taskFinished;
    bool8 m_taskAborting;
public:
    CTaskInteriorSitAtDesk(int32 duration, InteriorInfo_t *pInteriorInfo, bool8 doInstantly);
    virtual ~CTaskInteriorSitAtDesk();
    virtual CTask *Clone() const;
    virtual bool MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent);
    virtual int GetTaskType() const { return CTaskTypes::TASK_INTERIOR_SIT_AT_DESK; }
    virtual bool ProcessPed(CPed *pPed);
private:
    void StartRandomLoopAnim(CPed *pPed, float blendSpeed);
    void StartRandomOneOffAnim(CPed *pPed);
    static void FinishAnimCB(CAnimBlendAssociation *pAnim, void *pData);
};
