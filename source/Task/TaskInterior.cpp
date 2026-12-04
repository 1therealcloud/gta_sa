#include "TaskInterior.h"
#include "../Animation/AnimBlendAssociation.h"
#include "../Animation/AnimManager.h"
#include "../Animation/RpAnimBlend.h"
#include "../Audio/PC/GlobalSpeechContexts.h"
#include "../Control/pathfind.h"
#include "../Core/General.h"
#include "../Core/Timer.h"
#include "../Event/Events.h"
#include "../Interiors/Interior.h"
#include "../Interiors/InteriorGroup.h"
#include "../Interiors/InteriorManager.h"
#include "../Maths/Maths.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PedType.h"
#include "../Ragdoll/IKChain.h"
#include "TaskAnims.h"
#include "TaskBasic.h"
#include "TaskCarUtils.h"
#include "TaskManager.h"

CTaskInteriorGoToInfo::CTaskInteriorGoToInfo(InteriorInfo_t *pInteriorInfo, Interior_c *pInterior, bool8 doInstantly)
    : CTaskComplex()
{
    m_pInteriorInfo = pInteriorInfo;
    m_pInterior = pInterior;
    m_doInstantly = doInstantly;
}

CTaskInteriorGoToInfo::~CTaskInteriorGoToInfo()
{
}

CTask *CTaskInteriorGoToInfo::Clone() const
{
    CTaskInteriorGoToInfo *pTask = new CTaskInteriorGoToInfo(m_pInteriorInfo, m_pInterior, m_doInstantly);
    return pTask;
}

CTask *CTaskInteriorGoToInfo::CreateNextSubTask(CPed *pPed)
{
    if (m_pInteriorInfo == NULL)
        return NULL;

    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_FOLLOW_NODE_ROUTE ||
        m_pSubTask->GetTaskType() == CTaskTypes::TASK_SIMPLE_GO_TO_POINT)
    {
        CVector vec = pPed->GetPosition() - CVector(m_pInteriorInfo->pos);
        vec.z = 0.0f;
        float distSq = vec.MagnitudeSqr();
        if (distSq <= INTERIOR_GO_TO_INFO_TARGET_RADIUS * INTERIOR_GO_TO_INFO_TARGET_RADIUS)
        {
            CVector dir(m_pInteriorInfo->dir);
            // heading takes both calls, on two lines, as the original's line table has them
            float heading = CGeneral::GetRadianAngleBetweenPoints(dir.x, dir.y, 0.0f, 0.0f);
            heading = CGeneral::LimitRadianAngle(heading);
            return new CTaskSimpleAchieveHeading(heading, CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                                                 CTaskSimpleAchieveHeading::ms_fHeadingTolerance);
        }
        return new CTaskComplexFollowNodeRoute(
            PEDMOVE_WALK, CVector(m_pInteriorInfo->pos), INTERIOR_GO_TO_INFO_TARGET_RADIUS,
            CTaskComplexFollowNodeRoute::ms_fSlowDownDistance,
            CTaskComplexFollowNodeRoute::ms_fFollowNodeThresholdHeightChange, false, -1, true);
    }
    return NULL;
}

CTask *CTaskInteriorGoToInfo::CreateFirstSubTask(CPed *pPed)
{
    if (m_pInteriorInfo == NULL)
        return NULL;

    if (m_doInstantly)
    {
        CVector dir = m_pInteriorInfo->dir;
        pPed->SetPosition(m_pInteriorInfo->pos);
        // heading takes both calls, on two lines, as the original's line table has them
        float heading = CGeneral::GetRadianAngleBetweenPoints(dir.x, dir.y, 0.0f, 0.0f);
        heading = CGeneral::LimitRadianAngle(heading);
        pPed->SetDesiredHeading(heading);
        pPed->SetCurrentHeading(heading);
        pPed->SetHeading(heading);
        return NULL;
    }
    else
    {
        // no ped is in an interior group, so none is inside one
        if (m_pInterior == NULL)
        {
            CTask *p = new CTaskSimpleGoToPoint(PEDMOVE_WALK, CVector(m_pInteriorInfo->pos),
                                                INTERIOR_GO_TO_INFO_TARGET_RADIUS, false, false);
            return p;
        }
        else
        {
            CVector doorPos = ThePaths.FindNodePointer(m_pInterior->m_doorAddr)->GetCoors();
            CTaskComplexFollowNodeRoute *pTask = new CTaskComplexFollowNodeRoute(
                PEDMOVE_WALK, doorPos, INTERIOR_GO_TO_INFO_TARGET_RADIUS,
                CTaskComplexFollowNodeRoute::ms_fSlowDownDistance,
                CTaskComplexFollowNodeRoute::ms_fFollowNodeThresholdHeightChange, false, -1, true);
            return pTask;
        }
    }
}

CTask *CTaskInteriorGoToInfo::ControlSubTask(CPed *pPed)
{
    if (m_pInteriorInfo == NULL)
        return NULL;
    return m_pSubTask;
}

CTaskInteriorUseInfo::CTaskInteriorUseInfo(InteriorInfo_t *pInteriorInfo, Interior_c *pInterior, int32 duration,
                                           bool8 doInstantly)
    : CTaskComplex()
{
    m_pInteriorInfo = pInteriorInfo;
    m_pInterior = pInterior;
    m_duration = duration;
    m_doInstantly = doInstantly;
}

CTaskInteriorUseInfo::~CTaskInteriorUseInfo()
{
    if (m_pInteriorInfo)
        m_pInteriorInfo->beingUsed = false;
}

CTask *CTaskInteriorUseInfo::Clone() const
{
    CTaskInteriorUseInfo *pTask = new CTaskInteriorUseInfo(m_pInteriorInfo, m_pInterior, m_duration, m_doInstantly);
    return pTask;
}

bool CTaskInteriorUseInfo::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (m_pInteriorInfo->pNoCollisionEntity)
        pPed->m_pNOCollisionVehicle = NULL;
    return m_pSubTask->MakeAbortable(pPed, iPriority, pEvent);
}

CTask *CTaskInteriorUseInfo::CreateNextSubTask(CPed *pPed)
{
    if (m_pInteriorInfo == NULL)
        return NULL;

    if (m_pSubTask->GetTaskType() == CTaskTypes::TASK_INTERIOR_GOTO_INFO)
    {
        if (m_pInteriorInfo->type == 3)
            return new CTaskInteriorLieInBed(m_duration, m_pInteriorInfo, false, m_doInstantly);
        else if (m_pInteriorInfo->type == 4)
            return new CTaskInteriorLieInBed(m_duration, m_pInteriorInfo, true, m_doInstantly);
        else if (m_pInteriorInfo->type == 1)
            return new CTaskInteriorSitInChair(m_duration, m_pInteriorInfo, m_doInstantly);
        else if (m_pInteriorInfo->type == 2)
            return new CTaskSimpleStandStill(INTERIOR_USE_INFO_STAND_FOREVER_TIME, false, false, 8.0f);
        else if (m_pInteriorInfo->type == 5)
        {
            if (g_interiorMan.AreAnimsLoaded(0))
            {
                float blendTime = 4.0f;
                if (m_doInstantly)
                    blendTime = 1000.0f;
                return new CTaskSimpleRunTimedAnim(ANIM_INT_HOUSE_PED, ANIM_INT_KITCHEN_SINK, blendTime, 4.0f,
                                                   m_duration, false);
            }
        }
        else if (m_pInteriorInfo->type == 6)
            return new CTaskInteriorSitAtDesk(m_duration, m_pInteriorInfo, m_doInstantly);
        else if (m_pInteriorInfo->type == 7)
        {
            if (g_interiorMan.AreAnimsLoaded(2))
                return new CTaskSimpleStandStill(INTERIOR_USE_INFO_OFFICE_STAND_TIME, false, false, 8.0f);
        }
        else if (m_pInteriorInfo->type == 8)
        {
            if (g_interiorMan.AreAnimsLoaded(1))
            {
                pPed->Say(CONTEXT_GLOBAL_SHOP_BROWSE, 0, 1.0f, false, false, false);
                return new CTaskSimpleRunAnim(ANIM_INT_SHOP_PED, ANIM_INT_SHOP_SHELF, 4.0f, false);
            }
        }
        else if (m_pInteriorInfo->type == 10)
            return new CTaskSimpleStandStill(0, true, false, 8.0f);
    }

    if (m_pInteriorInfo->pNoCollisionEntity)
        pPed->m_pNOCollisionVehicle = NULL;
    return NULL;
}

CTask *CTaskInteriorUseInfo::CreateFirstSubTask(CPed *pPed)
{
    if (m_pInteriorInfo == NULL)
        return NULL;
    m_pInteriorInfo->beingUsed = true;
    return new CTaskInteriorGoToInfo(m_pInteriorInfo, m_pInterior, m_doInstantly);
}

CTask *CTaskInteriorUseInfo::ControlSubTask(CPed *pPed)
{
    if (m_pInteriorInfo == NULL)
        return NULL;
    if (m_pInteriorInfo->pNoCollisionEntity)
        pPed->m_pNOCollisionVehicle = m_pInteriorInfo->pNoCollisionEntity;
    return m_pSubTask;
}

CTaskInteriorSitInChair::CTaskInteriorSitInChair(int32 duration, InteriorInfo_t *pInteriorInfo, bool8 doInstantly)
    : CTaskSimple()
{
    m_duration = duration;
    m_pInteriorInfo = pInteriorInfo;
    m_doInstantly = doInstantly;
    m_pAnim = NULL;
    m_prevAnimId = (AnimationId)-1;
    m_taskFinished = false;
    m_updatePedPos = false;
    m_taskAborting = false;
}

CTaskInteriorSitInChair::~CTaskInteriorSitInChair()
{
    if (m_pAnim)
        m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
}

CTask *CTaskInteriorSitInChair::Clone() const
{
    return new CTaskInteriorSitInChair(m_duration, m_pInteriorInfo, m_doInstantly);
}

bool CTaskInteriorSitInChair::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (g_ikChainMan.IsLooking(pPed))
            g_ikChainMan.AbortLookAt(pPed);
        if (m_pAnim)
        {
            m_pAnim->SetBlendDelta(-1000.0f);
            m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = NULL;
        }
        return true;
    }
    m_taskAborting = true;
    return false;
}

bool CTaskInteriorSitInChair::ProcessPed(CPed *pPed)
{
    int32 currAnimId = -1;
    if (m_pAnim)
        currAnimId = m_pAnim->GetAnimId();
    pPed->SetMoveState(PEDMOVE_STILL);

    if (m_taskFinished)
    {
        CAnimBlendAssociation *pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_INT_LOUNGE_CHAIR_OUT);
        if (!pAnim)
            return true;
    }

    if (m_taskAborting)
    {
        if (!g_interiorMan.AreAnimsLoaded(0))
            return true;
        if (currAnimId == ANIM_INT_LOUNGE_CHAIR_IN)
            m_pAnim->SetBlendDelta(-8.0f);
        else if (currAnimId == ANIM_INT_LOUNGE_CHAIR_LOOP)
        {
            if (!m_updatePedPos)
            {
                m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
                m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_INT_HOUSE_PED,
                                                       ANIM_INT_LOUNGE_CHAIR_OUT, 1000.0f);
                m_pAnim->SetFinishCallback(FinishAnimCB, this);
                m_updatePedPos = true;
                return false;
            }
        }
        else if (currAnimId == ANIM_INT_LOUNGE_CHAIR_OUT)
            m_pAnim->SetSpeed(INTERIOR_GET_UP_ANIM_SPEED);
    }

    if (m_pAnim == NULL)
    {
        if (g_interiorMan.AreAnimsLoaded(0))
        {
            if (m_prevAnimId == -1)
            {
                if (m_doInstantly)
                {
                    if (m_duration >= 0)
                        m_taskTimer.Set(CTimer::GetTimeInMilliseconds(), m_duration);
                    m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_INT_HOUSE_PED,
                                                           ANIM_INT_LOUNGE_CHAIR_LOOP, 1000.0f);
                    m_pAnim->SetFinishCallback(FinishAnimCB, this);
                    m_updatePedPos = true;
                }
                else
                {
                    m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_INT_HOUSE_PED,
                                                           ANIM_INT_LOUNGE_CHAIR_IN, 4.0f);
                    m_pAnim->SetFinishCallback(FinishAnimCB, this);
                }
            }
            else if (m_prevAnimId == ANIM_INT_LOUNGE_CHAIR_IN)
            {
                if (m_duration >= 0)
                    m_taskTimer.Set(CTimer::GetTimeInMilliseconds(), m_duration);
                m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_INT_HOUSE_PED,
                                                       ANIM_INT_LOUNGE_CHAIR_LOOP, 1000.0f);
                m_pAnim->SetFinishCallback(FinishAnimCB, this);
                m_updatePedPos = true;
            }
        }
    }
    else
    {
        if (m_updatePedPos)
        {
            CVector pedPos = pPed->GetPosition();
            float pedZ = pedPos.z;
            if (currAnimId == ANIM_INT_LOUNGE_CHAIR_LOOP)
            {
                pedPos = pPed->GetMatrix() * CCarEnterExit::ms_vecPedChairAnimOffset;
                float heading = CGeneral::LimitRadianAngle(pPed->GetCurrentHeading() + PI);
                pPed->SetDesiredHeading(heading);
                pPed->SetCurrentHeading(heading);
                pPed->SetHeading(heading);
            }
            else if (currAnimId == ANIM_INT_LOUNGE_CHAIR_OUT)
                pedPos = pPed->GetMatrix() * CCarEnterExit::ms_vecPedChairAnimOffset;
            pedPos.z = pedZ;
            pPed->SetPosition(pedPos);
            m_updatePedPos = false;
        }

        if (m_taskTimer.IsSet() && m_taskTimer.IsOutOfTime())
        {
            if (m_pAnim->GetAnimId() != ANIM_INT_LOUNGE_CHAIR_OUT)
            {
                m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
                m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_INT_HOUSE_PED,
                                                       ANIM_INT_LOUNGE_CHAIR_OUT, 1000.0f);
                m_pAnim->SetFinishCallback(FinishAnimCB, this);
                m_updatePedPos = true;
            }
        }

        if (m_pAnim->GetAnimId() == ANIM_INT_LOUNGE_CHAIR_IN)
        {
            CVector vec = m_pInteriorInfo->pos - pPed->GetPosition();
            float len = vec.Magnitude();
            // MIN, not CMaths::Min: libGTASA's DWARF has no inlined call; row 1188 has the vmin at one column (17)
            float dist = MIN(len, INTERIOR_SIT_ALIGN_MAX_STEP);
            vec = vec / len * dist;
            CVector pedRight = pPed->GetMatrix().GetRight();
            CVector pedForward = pPed->GetMatrix().GetForward();
            pPed->m_extractedVelocity.x = DotProduct(vec, pedRight);
            pPed->m_extractedVelocity.y = DotProduct(vec, pedForward);
            // the original's DWARF has one heading here, and the asm stores the angle to its slot and pushes it from
            // there, as cl passes a named float local: so the angle goes into heading first (Android's text nests the
            // two calls, whose inner result cl stores straight to the argument slot)
            float heading = CGeneral::GetRadianAngleBetweenPoints(m_pInteriorInfo->dir.x, m_pInteriorInfo->dir.y, 0.0f, 0.0f);
            heading = CGeneral::LimitRadianAngle(heading);
            pPed->SetDesiredHeading(heading);
        }
    }

    if (!(m_pAnim && m_pAnim->GetAnimId() == ANIM_INT_LOUNGE_CHAIR_LOOP))
    {
        if (g_ikChainMan.IsLooking(pPed))
            g_ikChainMan.AbortLookAt(pPed);
    }

    return false;
}

void CTaskInteriorSitInChair::FinishAnimCB(CAnimBlendAssociation *pAnim, void *pData)
{
    CTaskInteriorSitInChair *pTask = (CTaskInteriorSitInChair *)pData;
    pTask->m_prevAnimId = (AnimationId)pAnim->GetAnimId();
    if (pTask->m_prevAnimId == ANIM_INT_LOUNGE_CHAIR_OUT)
    {
        pAnim->SetBlendDelta(-1000.0f);
        pTask->m_taskFinished = true;
    }
    if (pTask->m_taskAborting && pTask->m_prevAnimId == ANIM_INT_LOUNGE_CHAIR_IN)
    {
        pAnim->SetBlendDelta(-1000.0f);
        pTask->m_taskFinished = true;
    }
    pTask->m_pAnim = NULL;
}

CTaskInteriorLieInBed::CTaskInteriorLieInBed(int32 duration, InteriorInfo_t *pInteriorInfo, bool8 rightHandSide,
                                             bool8 doInstantly)
    : CTaskSimple()
{
    m_duration = duration;
    m_pInteriorInfo = pInteriorInfo;
    m_doInstantly = doInstantly;
    m_pAnim = NULL;
    m_prevAnimId = (AnimationId)-1;
    m_taskFinished = false;
    m_updatePedPos = false;
    m_taskAborting = false;
    if (rightHandSide)
        m_animOffset = ANIM_INT_BEDRM_BED_IN_R;
    else
        m_animOffset = ANIM_INT_BEDRM_BED_IN_L;
}

CTaskInteriorLieInBed::~CTaskInteriorLieInBed()
{
    if (m_pAnim)
        m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
}

CTask *CTaskInteriorLieInBed::Clone() const
{
    return new CTaskInteriorLieInBed(m_duration, m_pInteriorInfo, m_rightHandSide, m_doInstantly);
}

bool CTaskInteriorLieInBed::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (m_pAnim)
        {
            m_pAnim->SetBlendDelta(-1000.0f);
            m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = NULL;
        }
        pPed->GetPedIntelligence()->SetPedThreatScannerActivationState(true, false, false);
        return true;
    }
    m_taskAborting = true;
    return false;
}

bool CTaskInteriorLieInBed::ProcessPed(CPed *pPed)
{
    int32 currAnimId = -1;
    if (m_pAnim)
        currAnimId = m_pAnim->GetAnimId();
    pPed->SetMoveState(PEDMOVE_STILL);

    if (m_taskFinished)
    {
        CAnimBlendAssociation *pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, (AnimationId)(m_animOffset + 2));
        if (!pAnim)
        {
            pPed->GetPedIntelligence()->SetPedThreatScannerActivationState(true, false, false);
            return true;
        }
    }

    if (m_taskAborting)
    {
        if (!g_interiorMan.AreAnimsLoaded(0))
        {
            pPed->GetPedIntelligence()->SetPedThreatScannerActivationState(true, false, false);
            return true;
        }
        if (currAnimId == m_animOffset)
            m_pAnim->SetBlendDelta(-8.0f);
        else if (currAnimId == m_animOffset + 1)
        {
            if (!m_updatePedPos)
            {
                m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
                m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_INT_HOUSE_PED,
                                                       (AnimationId)(m_animOffset + 2), 1000.0f);
                m_pAnim->SetFinishCallback(FinishAnimCB, this);
                m_updatePedPos = true;
                return false;
            }
        }
        else if (currAnimId == m_animOffset + 2)
            m_pAnim->SetSpeed(INTERIOR_GET_UP_ANIM_SPEED);
    }

    if (m_pAnim == NULL)
    {
        if (!g_interiorMan.AreAnimsLoaded(0))
            return false;

        if (m_prevAnimId == -1)
        {
            pPed->GetPedIntelligence()->SetPedThreatScannerActivationState(false, false, false);
            if (m_doInstantly)
            {
                if (m_duration >= 0)
                    m_taskTimer.Set(CTimer::GetTimeInMilliseconds(), m_duration);
                m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_INT_HOUSE_PED,
                                                       (AnimationId)(m_animOffset + 1), 1000.0f);
                m_pAnim->SetFinishCallback(FinishAnimCB, this);
                m_updatePedPos = true;
            }
            else
            {
                m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_INT_HOUSE_PED,
                                                       (AnimationId)m_animOffset, 4.0f);
                m_pAnim->SetFinishCallback(FinishAnimCB, this);
            }
        }
        else if (m_prevAnimId == m_animOffset)
        {
            if (m_duration >= 0)
                m_taskTimer.Set(CTimer::GetTimeInMilliseconds(), m_duration);
            m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_INT_HOUSE_PED,
                                                   (AnimationId)(m_animOffset + 1), 1000.0f);
            m_pAnim->SetFinishCallback(FinishAnimCB, this);
            m_updatePedPos = true;
        }
    }
    else
    {
        if (m_updatePedPos)
        {
            CVector pedPos = pPed->GetPosition();
            float pedZ = pedPos.z;
            if (currAnimId == ANIM_INT_BEDRM_BED_IN_L + 1 || currAnimId == ANIM_INT_BEDRM_BED_IN_L + 2)
                pedPos = pPed->GetMatrix() * CCarEnterExit::ms_vecPedBedLAnimOffset;
            else if (currAnimId == ANIM_INT_BEDRM_BED_IN_R + 1 || currAnimId == ANIM_INT_BEDRM_BED_IN_R + 2)
                pedPos = pPed->GetMatrix() * CCarEnterExit::ms_vecPedBedRAnimOffset;
            pedPos.z = pedZ;
            pPed->SetPosition(pedPos);
            m_updatePedPos = false;

            if (currAnimId == m_animOffset + 1)
            {
                float heading = CGeneral::LimitRadianAngle(pPed->GetCurrentHeading() + PI);
                pPed->SetDesiredHeading(heading);
                pPed->SetCurrentHeading(heading);
                pPed->SetHeading(heading);
            }
        }

        if (m_taskTimer.IsSet() && m_taskTimer.IsOutOfTime() && m_pAnim->GetAnimId() != m_animOffset + 2)
        {
            m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_INT_HOUSE_PED,
                                                   (AnimationId)(m_animOffset + 2), 1000.0f);
            m_pAnim->SetFinishCallback(FinishAnimCB, this);
            m_updatePedPos = true;
        }

        if (m_pAnim->GetAnimId() == m_animOffset)
        {
            CVector vec = m_pInteriorInfo->pos - pPed->GetPosition();
            float len = vec.Magnitude();
            // MIN, not CMaths::Min: libGTASA's DWARF has no inlined call; row 1531 has the vmin at one column (17)
            float dist = MIN(len, INTERIOR_SIT_ALIGN_MAX_STEP);
            vec = vec / len * dist;
            CVector pedRight = pPed->GetMatrix().GetRight();
            CVector pedForward = pPed->GetMatrix().GetForward();
            pPed->m_extractedVelocity.x = DotProduct(vec, pedRight);
            pPed->m_extractedVelocity.y = DotProduct(vec, pedForward);
            // the original's DWARF has one heading here, and the asm stores the angle to its slot and pushes it from
            // there, as cl passes a named float local: so the angle goes into heading first (Android's text nests the
            // two calls, whose inner result cl stores straight to the argument slot)
            float heading = CGeneral::GetRadianAngleBetweenPoints(m_pInteriorInfo->dir.x, m_pInteriorInfo->dir.y, 0.0f, 0.0f);
            heading = CGeneral::LimitRadianAngle(heading);
            pPed->SetDesiredHeading(heading);
        }
    }

    return false;
}

void CTaskInteriorLieInBed::FinishAnimCB(CAnimBlendAssociation *pAnim, void *pData)
{
    CTaskInteriorLieInBed *pTask = (CTaskInteriorLieInBed *)pData;
    pTask->m_prevAnimId = (AnimationId)pAnim->GetAnimId();
    if (pTask->m_prevAnimId == pTask->m_animOffset + 2)
    {
        pAnim->SetBlendDelta(-1000.0f);
        pTask->m_taskFinished = true;
    }
    if (pTask->m_taskAborting && pTask->m_prevAnimId == pTask->m_animOffset)
    {
        pAnim->SetBlendDelta(-1000.0f);
        pTask->m_taskFinished = true;
    }
    pTask->m_pAnim = NULL;
}

CTaskInteriorSitAtDesk::CTaskInteriorSitAtDesk(int32 duration, InteriorInfo_t *pInteriorInfo, bool8 doInstantly)
    : CTaskSimple()
{
    m_duration = duration;
    m_pInteriorInfo = pInteriorInfo;
    m_doInstantly = doInstantly;
    m_pAnim = NULL;
    m_prevAnimId = (AnimationId)-1;
    m_taskFinished = false;
    m_updatePedPos = false;
    m_taskAborting = false;
}

CTaskInteriorSitAtDesk::~CTaskInteriorSitAtDesk()
{
    if (m_pAnim)
        m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
}

CTask *CTaskInteriorSitAtDesk::Clone() const
{
    return new CTaskInteriorSitAtDesk(m_duration, m_pInteriorInfo, m_doInstantly);
}

bool CTaskInteriorSitAtDesk::MakeAbortable(CPed *pPed, const int iPriority, const CEvent *pEvent)
{
    if (iPriority == ABORT_PRIORITY_IMMEDIATE)
    {
        if (m_pAnim)
        {
            m_pAnim->SetBlendDelta(-1000.0f);
            m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
            m_pAnim = NULL;
        }
        return true;
    }
    m_taskAborting = true;
    return false;
}

bool CTaskInteriorSitAtDesk::ProcessPed(CPed *pPed)
{
    int32 currAnimId = -1;
    if (m_pAnim)
        currAnimId = m_pAnim->GetAnimId();
    pPed->SetMoveState(PEDMOVE_STILL);

    if (m_taskFinished)
    {
        CAnimBlendAssociation *pAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, ANIM_INT_OFFICE_DESK_OUT);
        if (!pAnim)
        {
            float heading = CGeneral::LimitRadianAngle(pPed->GetCurrentHeading() + PI);
            pPed->SetDesiredHeading(heading);
            pPed->SetCurrentHeading(heading);
            pPed->SetHeading(heading);
            return true;
        }
    }

    if (m_taskAborting)
    {
        if (!g_interiorMan.AreAnimsLoaded(2))
            return true;
        if (currAnimId == ANIM_INT_OFFICE_DESK_IN)
            m_pAnim->SetBlendDelta(-8.0f);
        else if (currAnimId >= ANIM_INT_OFFICE_DESK_IDLELOOP && currAnimId <= ANIM_INT_OFFICE_DESK_WATCH)
        {
            if (!m_updatePedPos)
            {
                m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
                m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_INT_OFFICE_PED,
                                                       ANIM_INT_OFFICE_DESK_OUT, 1000.0f);
                m_pAnim->SetFinishCallback(FinishAnimCB, this);
                m_updatePedPos = true;
                return false;
            }
        }
        else if (currAnimId == ANIM_INT_OFFICE_DESK_OUT)
            m_pAnim->SetSpeed(2.0f);
    }

    if (m_pAnim == NULL)
    {
        if (!g_interiorMan.AreAnimsLoaded(2))
            return false;
        if (m_prevAnimId == -1)
        {
            if (m_doInstantly)
            {
                if (m_duration >= 0)
                    m_taskTimer.Set(CTimer::GetTimeInMilliseconds(), m_duration);
                StartRandomLoopAnim(pPed, 1000.0f);
                m_updatePedPos = true;
                return false;
            }
            m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_INT_OFFICE_PED,
                                                   ANIM_INT_OFFICE_DESK_IN, 4.0f);
            m_pAnim->SetFinishCallback(FinishAnimCB, this);
        }
        else if (m_prevAnimId == ANIM_INT_OFFICE_DESK_IN)
        {
            if (m_duration >= 0)
                m_taskTimer.Set(CTimer::GetTimeInMilliseconds(), m_duration);
            StartRandomLoopAnim(pPed, 1000.0f);
            m_updatePedPos = true;
            return false;
        }
        else if (m_prevAnimId >= ANIM_INT_OFFICE_DESK_CRASH && m_prevAnimId <= ANIM_INT_OFFICE_DESK_WATCH)
            StartRandomLoopAnim(pPed, 4.0f);
    }
    else
    {
        if (m_updatePedPos)
        {
            CVector pedPos = pPed->GetPosition();
            float pedZ = pedPos.z;
            if (currAnimId >= ANIM_INT_OFFICE_DESK_IDLELOOP && currAnimId <= ANIM_INT_OFFICE_DESK_BOREDLOOP)
                pedPos = pPed->GetMatrix() * CCarEnterExit::ms_vecPedDeskAnimOffset;
            else if (currAnimId == ANIM_INT_OFFICE_DESK_OUT)
                pedPos = pPed->GetMatrix() * -CCarEnterExit::ms_vecPedDeskAnimOffset;
            pedPos.z = pedZ;
            pPed->SetPosition(pedPos);
            m_updatePedPos = false;
        }

        if (m_taskTimer.IsSet() && m_taskTimer.IsOutOfTime())
        {
            if (m_pAnim->GetAnimId() != ANIM_INT_OFFICE_DESK_OUT)
            {
                m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);
                m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_INT_OFFICE_PED,
                                                       ANIM_INT_OFFICE_DESK_OUT, 1000.0f);
                m_pAnim->SetFinishCallback(FinishAnimCB, this);
                m_updatePedPos = true;
            }
        }
        else if (m_animTimer.IsSet() && m_animTimer.IsOutOfTime())
        {
            m_animTimer.Unset();
            if (CGeneral::GetRandomTrueFalse())
                StartRandomOneOffAnim(pPed);
            else
                StartRandomLoopAnim(pPed, 4.0f);
        }

        if (m_pAnim->GetAnimId() == ANIM_INT_OFFICE_DESK_IN)
        {
            CVector vec = m_pInteriorInfo->pos - pPed->GetPosition();
            float len = vec.Magnitude();
            // MIN, not CMaths::Min: libGTASA's DWARF has no inlined call; row 1840 has the vmin at one column (17)
            float dist = MIN(len, INTERIOR_SIT_ALIGN_MAX_STEP);
            vec = vec / len * dist;
            CVector pedRight = pPed->GetMatrix().GetRight();
            CVector pedForward = pPed->GetMatrix().GetForward();
            pPed->m_extractedVelocity.x = DotProduct(vec, pedRight);
            pPed->m_extractedVelocity.y = DotProduct(vec, pedForward);
            // the original's DWARF has one heading here, and the asm stores the angle to its slot and pushes it from
            // there, as cl passes a named float local: so the angle goes into heading first (Android's text nests the
            // two calls, whose inner result cl stores straight to the argument slot)
            float heading = CGeneral::GetRadianAngleBetweenPoints(m_pInteriorInfo->dir.x, m_pInteriorInfo->dir.y, 0.0f, 0.0f);
            heading = CGeneral::LimitRadianAngle(heading);
            pPed->SetDesiredHeading(heading);
        }
    }

    return false;
}

void CTaskInteriorSitAtDesk::StartRandomLoopAnim(CPed *pPed, float blendSpeed)
{
    if (m_pAnim)
        m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);

    int32 animId;
    int32 animDuration;
    int32 randNum = CGeneral::GetRandomNumberInRange(0, 100);
    if (randNum > INTERIOR_DESK_TYPE_ROLL)
    {
        animId = ANIM_INT_OFFICE_DESK_TYPELOOP;
        animDuration = CGeneral::GetRandomNumberInRange(INTERIOR_DESK_TYPE_MIN_TIME, INTERIOR_DESK_TYPE_MAX_TIME);
    }
    else if (randNum > INTERIOR_DESK_IDLE_ROLL)
    {
        animId = ANIM_INT_OFFICE_DESK_IDLELOOP;
        animDuration = CGeneral::GetRandomNumberInRange(INTERIOR_DESK_SHORT_LOOP_MIN_TIME,
                                                        INTERIOR_DESK_SHORT_LOOP_MAX_TIME);
    }
    else
    {
        animId = ANIM_INT_OFFICE_DESK_BOREDLOOP;
        animDuration = CGeneral::GetRandomNumberInRange(INTERIOR_DESK_SHORT_LOOP_MIN_TIME,
                                                        INTERIOR_DESK_SHORT_LOOP_MAX_TIME);
    }

    m_pAnim = CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_INT_OFFICE_PED, (AnimationId)animId,
                                           blendSpeed);
    m_pAnim->SetFinishCallback(FinishAnimCB, this);
    m_animTimer.Set(CTimer::GetTimeInMilliseconds(), animDuration);
}

void CTaskInteriorSitAtDesk::StartRandomOneOffAnim(CPed *pPed)
{
    if (m_pAnim)
        m_pAnim->SetDeleteCallback(CDefaultAnimCallback::DefaultAnimCB, NULL);

    int32 randNum = CGeneral::GetRandomNumberInRange(0, 100);
    int32 animId;
    if (randNum > INTERIOR_DESK_READ_ROLL)
        animId = ANIM_INT_OFFICE_DESK_READ;
    else if (randNum > INTERIOR_DESK_DRINK_ROLL)
        animId = ANIM_INT_OFFICE_DESK_DRINK;
    else if (randNum > INTERIOR_DESK_WATCH_ROLL)
        animId = ANIM_INT_OFFICE_DESK_WATCH;
    else
        animId = ANIM_INT_OFFICE_DESK_CRASH;

    m_pAnim =
        CAnimManager::BlendAnimation((RpClump *)pPed->m_pRwObject, ANIM_INT_OFFICE_PED, (AnimationId)animId, 4.0f);
    m_pAnim->SetFinishCallback(FinishAnimCB, this);
}

void CTaskInteriorSitAtDesk::FinishAnimCB(CAnimBlendAssociation *pAnim, void *pData)
{
    CTaskInteriorSitAtDesk *pTask = (CTaskInteriorSitAtDesk *)pData;
    pTask->m_prevAnimId = (AnimationId)pAnim->GetAnimId();
    if (pTask->m_prevAnimId == ANIM_INT_OFFICE_DESK_OUT)
    {
        pAnim->SetBlendDelta(-1000.0f);
        pTask->m_taskFinished = true;
    }
    if (pTask->m_taskAborting && pTask->m_prevAnimId == ANIM_INT_OFFICE_DESK_IN)
    {
        pAnim->SetBlendDelta(-1000.0f);
        pTask->m_taskFinished = true;
    }
    pTask->m_pAnim = NULL;
}
