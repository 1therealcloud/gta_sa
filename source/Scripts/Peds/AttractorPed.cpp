#include "AttractorPed.h"
#include "../../Control/commands.h"
#include "../../Control/script.h"
#include "../../Core/General.h"
#include "../../Event/Events.h"
#include "../../Peds/Ped.h"
#include "../../Peds/PedAttractor.h"
#include "../../Peds/PedIntelligence.h"
#include "../../Peds/PedTaskRecord.h"
#include "../../Renderer/2DEffect.h"
#include "../../Task/TaskBasic.h"
#include "../../Task/TaskSecondary.h"

// the casino brains' literal decision maker handle
#define CASINO_DECISION_MAKER 65542

int CAttractorPed::ms_iShopCleanUp = 0;
int CAttractorPed::ms_iOtbDuck = 0;
int CAttractorPed::ms_iCasinoDuck = 0;
int CAttractorPed::ms_iShopDecisionMaker = -1;

CAttractorPed::CAttractorPed(CPed *pPed, bool bCreatedAtAttractor, const char *pAnimBlock, int Gate)
    : CPedBrain(pPed, bCreatedAtAttractor), m_Step(0), m_Var(0), m_pAnimBlock(pAnimBlock),
      m_State(STATE_REQUEST_ANIMS), m_Gate(Gate)
{
}

bool CAttractorPed::IsPedDead() const
{
    CPed *pPed = GetPed();
    if (pPed == NULL)
        return true;
    return pPed->GetPedState() == PED_DEAD || pPed->GetPedState() == PED_DIE ||
           pPed->GetPedState() == PED_DIE_BY_STEALTH;
}

bool CAttractorPed::Process()
{
    if (m_State == STATE_REQUEST_ANIMS)
    {
        RequestAnimation(m_pAnimBlock);
        m_State = STATE_WAIT_FOR_ANIMS;
    }

    if (m_State == STATE_WAIT_FOR_ANIMS)
    {
        // the main loop starts with a wait, so the first step is next frame
        if (HasAnimationLoaded(m_pAnimBlock))
        {
            m_Step = 0;
            m_State = STATE_RUNNING;
        }
        return true;
    }

    // the ticket brain checks only for death
    const bool bAlive = !IsPedDead() && (m_Gate == GATE_NONE || ms_iShopCleanUp == 0);
    if (!bAlive)
    {
        Leave();
        return false;
    }

    CPed *pPed = GetPed();
    if (m_State == STATE_DUCKING)
    {
        if (GetPedTaskStatus(pPed, COMMAND_TASK_DUCK) == CPedScriptedTaskRecordData::MAX_NUM_STAGES)
            GivePedTask(pPed, new CTaskSimpleDuck(DUCK_STANDALONE, 0, -1), COMMAND_TASK_DUCK);
        return true;
    }

    if (!GetPedAttractorManager()->IsPedRegisteredWithEffect(pPed))
    {
        Leave();
        return false;
    }

    if (m_Gate != GATE_NONE && (m_Gate == GATE_OTB ? ms_iOtbDuck : ms_iCasinoDuck) != 0)
    {
        const int Handle = m_Gate == GATE_OTB ? ms_iShopDecisionMaker : CASINO_DECISION_MAKER;
        int iDecisionMakerIndex = -1;
        if (Handle != -1)
            iDecisionMakerIndex = CTheScripts::GetActualScriptThingIndex(Handle, SCRIPT_THING_DECISION_MAKER);
        pPed->GetPedIntelligence()->SetPedDecisionMakerType(iDecisionMakerIndex);
        m_State = STATE_DUCKING;
        return true;
    }

    if (!ProcessStep())
    {
        Leave();
        return false;
    }
    return true;
}

void CAttractorPed::Leave()
{
    RemoveAnimation(m_pAnimBlock);
}

void CAttractorPed::PlayAnim(const char *pAnimName, const char *pGroupName, float fBlendDelta, bool bLoop,
                             bool bLockX, bool bLockY, bool bHoldLastFrame, int iTime)
{
    GivePedTask(GetPed(),
                CreatePlayAnimTask(pAnimName, pGroupName, fBlendDelta, bLoop, bLockX, bLockY, bHoldLastFrame, iTime,
                                   false),
                COMMAND_TASK_PLAY_ANIM);
}

bool CAttractorPed::IsAnimDone()
{
    m_Var = GetPedTaskStatus(GetPed(), COMMAND_TASK_PLAY_ANIM);
    return m_Var == CPedScriptedTaskRecordData::MAX_NUM_STAGES;
}

int CAttractorPed::Random(int iMin, int iMax)
{
    m_Var = CGeneral::GetRandomNumberInRange(iMin, iMax);
    return m_Var;
}

void CAttractorPed::Say(int iContext)
{
    m_Var = GetPed()->Say(iContext, 0, 1.0f, false, false, false);
}

void CAttractorPed::UseClosestAttractor(float fRadius, const char *pScriptName)
{
    CPed *pPed = GetPed();
    if (IsPedDead())
        return;

    C2dEffect *pNearestEffect = NULL;
    CEntity *pNearestEntity = NULL;
    CAttractorScanner::GetClosestAttractorOfType(pPed->GetPosition(), fRadius, -1, QT_TRIGGER_SCRIPT, pScriptName,
                                                 true, pPed->GetPedIntelligence()->GetEffectInUse(), pNearestEffect,
                                                 pNearestEntity);
    if (pNearestEffect == NULL)
        return;

    // a brain script shuts itself down before the ped takes the new attractor
    pPed->m_nPedFlags.bHasAScriptBrain = false;
    CScriptedBrainTaskStore::SetTask(pPed, new CTaskSimpleFinishBrain());
    CLEAR_REFERENCE(m_pBrainPed);
    m_pBrainPed = NULL;

    CEventAttractor event(pNearestEffect, pNearestEntity, true);
    event.SetResponseTaskType(CTaskTypes::TASK_COMPLEX_USE_EFFECT);
    pPed->GetPedIntelligence()->AddEvent(event, true);
    pPed->GetPedIntelligence()->SetEffectInUse(pNearestEffect);
}
