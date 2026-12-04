#include "actorpool.h"
#include "netutil.h"
#include "../Core/World.h"
#include "../Core/Pools.h"
#include "../Maths/Maths.h"
#include "../Animation/AnimBlendAssociation.h"
#include "../Animation/AnimManager.h"
#include "../Peds/CivilianPed.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/Population.h"
#include "../Renderer/Streaming.h"
#include "../Task/TaskAnims.h"
#include "../Task/TaskBasic.h"
#include "../Task/TaskManager.h"

static void SetActorProofs(CPed *pPed, bool bInvulnerable)
{
    // COMMAND_SET_CHAR_PROOFS
    pPed->m_nPhysicalFlags.bNotDamagedByBullets = bInvulnerable;
    pPed->m_nPhysicalFlags.bNotDamagedByFlames = bInvulnerable;
    pPed->m_nPhysicalFlags.bIgnoresExplosions = bInvulnerable;
    pPed->m_nPhysicalFlags.bNotDamagedByCollisions = bInvulnerable;
    pPed->m_nPhysicalFlags.bNotDamagedByMelee = bInvulnerable;
}

CActorPool::CActorPool()
{
    memset(m_Actors, 0, sizeof(m_Actors));
    for (int i = 0; i < MAX_ACTORS; i++)
        m_bActorSlotState[i] = false;
    m_iLastActorId = 0;
}

CActorPool::~CActorPool()
{
    for (int i = 0; i < MAX_ACTORS; i++)
        Delete((WORD)i);
}

void CActorPool::UpdateLastActorId()
{
    m_iLastActorId = 0;
    for (int i = 0; i < MAX_ACTORS; i++)
        if (m_bActorSlotState[i])
            m_iLastActorId = i;
}

bool CActorPool::New(NEW_ACTOR *pNewActor)
{
    WORD wActorID = pNewActor->wActorID;
    if (wActorID >= MAX_ACTORS)
        return false;
    if (m_bActorSlotState[wActorID])
        Delete(wActorID);
    if (!NetLoadModel(pNewActor->iSkinID))
        return false;

    // COMMAND_CREATE_CHAR
    CPed *pPed = new CCivilianPed(PEDTYPE_CIVMALE, pNewActor->iSkinID);
    pPed->GetPedIntelligence()->AddTaskDefault(new CTaskSimpleStandStill(0, true, false, 8.0f), false);
    pPed->SetCharCreatedBy(MISSION_CHAR);
    pPed->m_nPedFlags.bAllowMedicsToReviveMe = false;
    pPed->SetPosition(pNewActor->vecPos);
    pPed->SetOrientation(0.0f, 0.0f, 0.0f);
    CWorld::Add(pPed);
    CPopulation::ms_nTotalMissionPeds++;

    NetSetPedHeading(pPed, pNewActor->fRotation);
    pPed->m_nHealth = pNewActor->fHealth;
    SetActorProofs(pPed, pNewActor->bInvulnerable != 0);

    NetActor *pNet = &m_Actors[wActorID];
    pNet->pPed = pPed;
    pNet->iSkin = pNewActor->iSkinID;
    pNet->fHealth = pNewActor->fHealth;
    pNet->bInvulnerable = pNewActor->bInvulnerable != 0;

    m_bActorSlotState[wActorID] = true;
    UpdateLastActorId();
    return true;
}

bool CActorPool::Delete(WORD wActorID)
{
    if (wActorID >= MAX_ACTORS || !m_bActorSlotState[wActorID])
        return false;

    // CScriptState::RemoveThisPed, actors never sit in vehicles
    CPed *pPed = m_Actors[wActorID].pPed;
    if (pPed)
    {
        CWorld::Remove(pPed);
        CWorld::RemoveReferencesToDeletedObject(pPed);
        delete pPed;
        CPopulation::ms_nTotalMissionPeds--;
    }
    memset(&m_Actors[wActorID], 0, sizeof(NetActor));
    m_bActorSlotState[wActorID] = false;
    UpdateLastActorId();
    return true;
}

WORD CActorPool::FindIDFromGtaPtr(CPed *pGtaPed)
{
    for (int i = 0; i <= m_iLastActorId; i++)
        if (m_bActorSlotState[i] && m_Actors[i].pPed == pGtaPed)
            return (WORD)i;
    return INVALID_ACTOR_ID;
}

void CActorPool::ApplyAnimation(WORD wActorID, const char *szAnimLib, const char *szAnimName, float fDelta, bool bLoop, bool bLockX, bool bLockY, bool bFreeze, int iTime)
{
    CPed *pPed = GetAt(wActorID);
    if (!pPed || !szAnimLib || !szAnimName)
        return;

    // COMMAND_REQUEST_ANIMATION, loaded synchronously
    int iBlock = CAnimManager::GetAnimationBlockIndex(szAnimLib);
    if (iBlock < 0)
        return;
    CStreaming::RequestAnimations(iBlock, STRFLAG_MISSION_REQUIRED);
    CStreaming::LoadAllRequestedModels(false);

    // COMMAND_TASK_PLAY_ANIM flags (lock x/y, hold the last frame)
    Int32 flags = ABA_FLAG_ISPARTIAL;
    if (bLoop || (iTime > 0 && !bFreeze))
        flags |= ABA_FLAG_ISLOOPED;
    if (bLockX)
        flags |= ABA_FLAG_CANEXTRACTVELOCITY;
    if (bLockY)
        flags |= ABA_FLAG_CANEXTRACTXVELOCITY;
    if (!bFreeze)
        flags |= ABA_FLAG_ISFINISHAUTOREMOVE;

    CTask *pTask = new CTaskSimpleRunNamedAnim(szAnimName, szAnimLib, flags, fDelta, iTime > 0 ? iTime : -1, false,
                                               false, false, false);
    pPed->GetPedIntelligence()->GetTaskManager().SetTask(pTask, TASK_PRIORITY_PRIMARY, false);
}

void CActorPool::ClearAnimations(WORD wActorID)
{
    CPed *pPed = GetAt(wActorID);
    if (!pPed)
        return;
    // COMMAND_CLEAR_CHAR_TASKS_IMMEDIATELY
    pPed->GetPedIntelligence()->FlushImmediately(true);
}

void CActorPool::SetFacingAngle(WORD wActorID, float fAngle)
{
    CPed *pPed = GetAt(wActorID);
    if (pPed)
        NetSetPedHeading(pPed, fAngle);
}

void CActorPool::SetPos(WORD wActorID, CVector vecPos)
{
    CPed *pPed = GetAt(wActorID);
    if (pPed)
        NetTeleportPed(pPed, vecPos);
}

void CActorPool::SetHealth(WORD wActorID, float fHealth)
{
    NetActor *pNet = GetNetActor(wActorID);
    if (!pNet || !pNet->pPed)
        return;
    // COMMAND_SET_CHAR_HEALTH, 0 doesn't kill (sa-mp actors only die from damage)
    pNet->fHealth = fHealth;
    pNet->pPed->m_nHealth = fHealth;
    if (pNet->pPed->m_nMaxHealth < fHealth)
        pNet->pPed->m_nMaxHealth = fHealth;
}
