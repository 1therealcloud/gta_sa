#include "actorpool.h"
#include "guiinterface.h"
#include "netutil.h"
#include "../Core/Timer.h"
#include "../Core/Camera.h"
#include "../Collision/Collision.h"
#include "../Collision/ColLine.h"
#include "../Collision/ColSphere.h"
#include "../Collision/ColModel.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Core/World.h"
#include "../Core/Pools.h"
#include "../Event/Events.h"
#include "../Scripts/ScriptState.h"
#include "../Weapons/WeaponInfo.h"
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

#define ACTOR_DECISION_MAKER 0x10006  // script handle of DECISION_MAKER_PED_EMPTY

static void SetActorProofs(CPed *pPed, bool bInvulnerable)
{
    // COMMAND_SET_CHAR_PROOFS, sa-mp keeps the collision proof on vulnerable actors
    pPed->m_nPhysicalFlags.bNotDamagedByBullets = bInvulnerable;
    pPed->m_nPhysicalFlags.bNotDamagedByFlames = bInvulnerable;
    pPed->m_nPhysicalFlags.bIgnoresExplosions = bInvulnerable;
    pPed->m_nPhysicalFlags.bNotDamagedByCollisions = true;
    pPed->m_nPhysicalFlags.bNotDamagedByMelee = bInvulnerable;
}

// CActor::SetHealth, kills through COMMAND_EXPLODE_CHAR_HEAD at <= 0
static void SetActorHealth(CPed *pPed, float fHealth)
{
    pPed->m_nHealth = fHealth;
    if (pPed->m_nHealth > 0.0f)
        return;
    CPedDamageResponseCalculator damageResponseCalculator(NULL, 1000.0f, WEAPONTYPE_SNIPERRIFLE, PED_SPHERE_HEAD, false);
    CEventDamage event(NULL, CTimer::GetTimeInMilliseconds(), WEAPONTYPE_SNIPERRIFLE, PED_SPHERE_HEAD, 0, false,
                       pPed->m_nPedFlags.bInVehicle);
    if (event.AffectsPed(pPed))
        damageResponseCalculator.ComputeDamageResponse(pPed, event.GetDamageResponseData(), true);
    else
        event.GetDamageResponseData().SetDamageCalculated();
    pPed->GetPedIntelligence()->AddEvent(event, false);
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
    {
        if (pChatWindow)
            pChatWindow->AddDebugMessage("Warning: actor %u was not deleted", wActorID);
        Delete(wActorID);
    }
    if (!NetLoadModel(pNewActor->iSkinID))
        return false;

    // COMMAND_CREATE_CHAR, pedtype 5 one unit below the requested position
    CPed *pPed = new CCivilianPed(PEDTYPE_CIVFEMALE, pNewActor->iSkinID);
    pPed->GetPedIntelligence()->AddTaskDefault(new CTaskSimpleStandStill(0, true, false, 8.0f), false);
    pPed->SetCharCreatedBy(MISSION_CHAR);
    pPed->m_nPedFlags.bAllowMedicsToReviveMe = false;
    CVector vecPos = pNewActor->vecPos;
    vecPos.z -= 1.0f;
    if (vecPos.z <= -100.0f)
        vecPos.z = CWorld::FindGroundZForCoord(vecPos.x, vecPos.y);
    vecPos.z += pPed->GetDistanceFromCentreOfMassToBaseOfModel();
    pPed->SetPosition(vecPos);
    pPed->SetOrientation(0.0f, 0.0f, 0.0f);
    CScriptState::ClearSpaceForMissionEntity(vecPos, pPed);
    CWorld::Add(pPed);
    CPopulation::ms_nTotalMissionPeds++;

    NetSetPedHeading(pPed, pNewActor->fRotation);
    // COMMAND_SET_CHAR_SUFFERS_CRITICAL_HITS 0
    pPed->m_nPedFlags.bNoCriticalHits = true;
    // COMMAND_SET_CHAR_DECISION_MAKER
    int iDecisionMaker = ACTOR_DECISION_MAKER & 0xFFFF;
    if (CDecisionMakerTypes::ScriptReferenceIndex[iDecisionMaker] != (ACTOR_DECISION_MAKER >> 16) ||
        !CDecisionMakerTypes::m_bIsActive[iDecisionMaker])
        iDecisionMaker = -1;
    pPed->GetPedIntelligence()->SetPedDecisionMakerType(iDecisionMaker);

    SetActorHealth(pPed, pNewActor->fHealth);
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

// sa-mp's GameTestEntityLineSphere: the ray against a sphere round the entity's bound centre
static bool TestEntityLineSphere(const CVector &vecOrigin, const CVector &vecEnd, CEntity *pEntity, const CVector &vecCentre, float fScale)
{
    if (!pEntity->m_pRwObject)
        return false;
    CBaseModelInfo *pModel = CModelInfo::GetModelInfo(pEntity->m_nModelIndex);
    if (!pModel || !pModel->HasColModel())
        return false;
    float fBoundRadius = pModel->GetColModel().GetBoundSphere().m_fRadius;
    RwSphere cameraSphere;
    cameraSphere.center.x = vecCentre.x;
    cameraSphere.center.y = vecCentre.y;
    cameraSphere.center.z = vecCentre.z;
    cameraSphere.radius = fBoundRadius;
    if (RwCameraFrustumTestSphere(TheCamera.m_pRwCamera, &cameraSphere) == rwSPHEREOUTSIDE)
        return false;
    CColLine line(vecOrigin - vecCentre, vecEnd - vecCentre);
    double dRadius = fBoundRadius;
    if (dRadius < 0.5)
        dRadius = 0.5;
    if (dRadius < 1.0)
        dRadius *= 1.5;
    CColSphere sphere;
    sphere.Set((float)(dRadius * fScale), CVector(0.0f, 0.0f, 0.0f), 0, 0, 0);
    return CCollision::TestLineSphere(line, sphere);
}

// sa-mp's CActorPool::FindInRay: the nearest actor within maxCameraDistance whose bound sphere the ray crosses
WORD CActorPool::FindInRay(float fMaxCameraDistance, const CVector &vecOrigin, const CVector &vecEnd)
{
    float fClosest = 100000.0f;
    WORD wSelected = INVALID_ACTOR_ID;
    for (int i = 0; i <= m_iLastActorId; i++)
    {
        CPed *pPed = GetAt((WORD)i);
        if (!pPed || !pPed->m_pRwObject)
            continue;
        if (!((pPed->GetPosition() - TheCamera.GetPosition()).Magnitude() < fMaxCameraDistance))
            continue;
        CVector vecCentre;
        pPed->GetBoundCentre(vecCentre);
        if (!TestEntityLineSphere(vecOrigin, vecEnd, pPed, vecCentre, 1.5f))
            continue;
        float fDistance = (pPed->GetPosition() - vecOrigin).Magnitude();
        if (fDistance < fClosest)
        {
            fClosest = fDistance;
            wSelected = (WORD)i;
        }
    }
    return wSelected;
}

void CActorPool::ApplyAnimation(WORD wActorID, const char *szAnimLib, const char *szAnimName, float fDelta, bool bLoop, bool bLockX, bool bLockY, bool bFreeze, int iTime)
{
    CPed *pPed = GetAt(wActorID);
    if (pPed)
        NetApplyPedAnimation(pPed, szAnimLib, szAnimName, fDelta, bLoop, bLockX, bLockY, bFreeze, iTime);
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
    if (!pPed)
        return;
    // as sa-mp's CActor::SetRotation: only the desired heading, the ped turns to it; outside 0..360 is 0
    float fRad;
    if (fAngle > 360.0f || fAngle < 0.0f)
        fRad = 0.0f;
    else if (fAngle > 180.0f)
        fRad = -(PI - (fAngle - 180.0f) * PI / 180.0f);
    else
        fRad = fAngle * PI / 180.0f;
    pPed->m_fDesiredHeading = fRad;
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
    pNet->fHealth = fHealth;
    SetActorHealth(pNet->pPed, fHealth);
}
