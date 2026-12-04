#include <string.h>
#include "Brains.h"
#include "../Animation/AnimManager.h"
#include "../Control/commands.h"
#include "../Control/script.h"
#include "../Core/General.h"
#include "../Core/player.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Event/Events.h"
#include "../FrontEnd/hud_colour.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Objects/Object.h"
#include "../Peds/PedGroup.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PedTaskRecord.h"
#include "../Renderer/Streaming.h"
#include "../Task/TaskAnims.h"
#include "../Task/TaskBasic.h"
#include "../Task/TaskSecondary.h"
#include "ScriptDraw.h"

#include "Objects/Blackjack.h"
#include "Objects/Roulette.h"
#include "Objects/SlotMachine.h"
#include "Objects/VendingMachine.h"
#include "Shops/FastFood.h"
#include "Shops/CarMod.h"
#include "Objects/WheelOfFortune.h"
#include "Shops/AmmuNation.h"
#include "Objects/VideoPoker.h"
#include "Peds/OtbSlip.h"
#include "Peds/OtbTill.h"
#include "Peds/OtbWatch.h"
#include "Peds/PedCard.h"
#include "Peds/PedRoulette.h"
#include "Peds/PedSlot.h"
#include "Peds/Ticket.h"

#define MAX_OBJECT_BRAIN_DEFS 32
#define MAX_PED_BRAIN_DEFS 16
#define MAX_OBJECT_BRAINS 128
#define MAX_PED_BRAINS 48
#define MAX_BRAIN_ANIMS 64
#define MAX_CASH_WINS 4

const float CBrains::DEFAULT_OBJECT_RANGE = 5.0f;

struct ObjectBrainDef
{
    int32 ModelIndex;
    ObjectBrainFactory Factory;
    float Range;
    int Percentage;
};

struct PedBrainDef
{
    char Name[SCRIPT_TEXT_LABEL_LENGTH];
    PedBrainFactory Factory;
};

// an object waiting for the player to come in range, as EntitiesWaitingForScriptBrain, and its brain once running
struct ObjectBrainSlot
{
    CObject *pObject;
    int16 Def;
    CObjectBrain *pBrain;
};

struct AnimRef
{
    int32 Block;
    CBrain *pOwner;
};

static ObjectBrainDef ObjectDefs[MAX_OBJECT_BRAIN_DEFS];
static int NumObjectDefs;
static PedBrainDef PedDefs[MAX_PED_BRAIN_DEFS];
static int NumPedDefs;
static ObjectBrainSlot ObjectSlots[MAX_OBJECT_BRAINS];
static CPedBrain *PedBrains[MAX_PED_BRAINS];
static AnimRef AnimRefs[MAX_BRAIN_ANIMS];

static void ReleaseAnimations(CBrain *pOwner)
{
    for (int i = 0; i < MAX_BRAIN_ANIMS; i++)
    {
        if (AnimRefs[i].pOwner != pOwner)
            continue;
        int32 Block = AnimRefs[i].Block;
        AnimRefs[i].pOwner = NULL;
        bool bOtherUser = false;
        for (int j = 0; j < MAX_BRAIN_ANIMS; j++)
        {
            if (AnimRefs[j].pOwner && AnimRefs[j].Block == Block)
                bOtherUser = true;
        }
        if (!bOtherUser)
            CStreaming::SetMissionDoesntRequireAnimations(Block);
    }
}

CBrain::CBrain() : m_pBrainPed(NULL)
{
}

CBrain::~CBrain()
{
    ReleaseAnimations(this);
}

void CBrain::RequestAnimation(const char *pBlockName)
{
    int32 Block = CAnimManager::GetAnimationBlockIndex(pBlockName);
    CStreaming::RequestAnimations(Block, STRFLAG_MISSION_REQUIRED);

    int free_index = -1;
    for (int i = 0; i < MAX_BRAIN_ANIMS; i++)
    {
        if (AnimRefs[i].pOwner == this && AnimRefs[i].Block == Block)
            return;
        if (AnimRefs[i].pOwner == NULL)
            free_index = i;
    }
    if (free_index >= 0)
    {
        AnimRefs[free_index].Block = Block;
        AnimRefs[free_index].pOwner = this;
    }
}

bool CBrain::HasAnimationLoaded(const char *pBlockName)
{
    return CAnimManager::GetAnimationBlock(pBlockName)->m_loaded == true;
}

void CBrain::RemoveAnimation(const char *pBlockName)
{
    int32 Block = CAnimManager::GetAnimationBlockIndex(pBlockName);
    bool bOtherUser = false;
    for (int i = 0; i < MAX_BRAIN_ANIMS; i++)
    {
        if (AnimRefs[i].pOwner == NULL || AnimRefs[i].Block != Block)
            continue;
        if (AnimRefs[i].pOwner == this)
            AnimRefs[i].pOwner = NULL;
        else
            bOtherUser = true;
    }
    if (!bOtherUser)
        CStreaming::SetMissionDoesntRequireAnimations(Block);
}

void CBrain::GivePedTask(CPed *pPed, CTask *pTask, int iCommand)
{
    if (pPed == NULL)
    {
        CTaskSequences::ms_taskSequence[CTaskSequences::ms_iActiveSequence].AddTask(pTask);
        return;
    }

    if (pPed->m_nPedFlags.bHasAScriptBrain && m_pBrainPed != pPed)
    {
        delete pTask;
        return;
    }

    CPedGroup *pPedGroup = CPedGroups::GetPedsGroup(pPed);
    if (m_pBrainPed)
    {
        if (CScriptedBrainTaskStore::SetTask(pPed, pTask))
        {
            const int iVacantSlot = CPedScriptedTaskRecord::GetVacantSlot();
            CPedScriptedTaskRecord::ms_scriptedTasks[iVacantSlot].SetAsAttractorScriptTask(pPed, iCommand, pTask);
        }
    }
    else if (pPedGroup && !pPed->IsPlayer())
    {
        pPedGroup->GetGroupIntelligence()->SetScriptCommandTask(pPed, *pTask);
        const CTask *pTaskInGroup = pPedGroup->GetGroupIntelligence()->GetTaskScriptCommand(pPed);
        const int iVacantSlot = CPedScriptedTaskRecord::GetVacantSlot();
        CPedScriptedTaskRecord::ms_scriptedTasks[iVacantSlot].SetAsGroupTask(pPed, iCommand, pTaskInGroup);
        delete pTask;
    }
    else
    {
        CEventScriptCommand event(TASK_PRIORITY_PRIMARY, pTask, false);
        CEvent *pEvent = pPed->GetPedIntelligence()->AddEvent(event, false);
        if (pEvent)
        {
            const int iVacantSlot = CPedScriptedTaskRecord::GetVacantSlot();
            CPedScriptedTaskRecord::ms_scriptedTasks[iVacantSlot].Set(pPed, iCommand,
                                                                      (const CEventScriptCommand *)pEvent);
        }
    }
}

int CBrain::GetPedTaskStatus(CPed *pPed, int iCommand)
{
    int iStatus = CPedScriptedTaskRecord::GetStatus(pPed, iCommand);
    if (iStatus == -1)
        iStatus = CPedScriptedTaskRecordData::MAX_NUM_STAGES;
    return iStatus;
}

int CBrain::OpenSequence()
{
    // brain scripts aren't mission scripts, so they take the ambient half
    const int iTaskID = CTaskSequences::GetAvailableSlot(false);
    if (iTaskID < 0 || iTaskID >= CTaskSequences::MAX_NUM_SEQUENCE_TASKS)
        return -1;
    CTaskSequences::ms_bIsOpened[iTaskID] = true;
    CTaskSequences::ms_taskSequence[iTaskID].Flush();
    CTaskSequences::ms_iActiveSequence = iTaskID;
    return iTaskID;
}

void CBrain::CloseSequence(int iSequence)
{
    if (iSequence < 0)
        return;
    CTaskSequences::ms_bIsOpened[iSequence] = false;
    CTaskSequences::ms_iActiveSequence = -1;
}

void CBrain::PerformSequence(CPed *pPed, int iSequence)
{
    if (iSequence >= 0)
        GivePedTask(pPed, new CTaskComplexUseSequence(iSequence), COMMAND_PERFORM_SEQUENCE_TASK);
}

void CBrain::ClearSequence(int iSequence)
{
    if (iSequence < 0)
        return;
    CTaskSequences::ms_bIsOpened[iSequence] = false;
    CTaskSequences::ms_taskSequence[iSequence].SetCanBeEmptied(true);
}

CTask *CBrain::CreatePlayAnimTask(const char *pAnimName, const char *pGroupName, float fBlendDelta, bool bLoop,
                                  bool bLockX, bool bLockY, bool bHoldLastFrame, int iTime, bool bSecondary)
{
    int32 flags = ABA_FLAG_ISPARTIAL;
    if (bLoop || (iTime > 0 && !bHoldLastFrame))
        flags |= ABA_FLAG_ISLOOPED;
    if (bLockX)
        flags |= ABA_FLAG_CANEXTRACTVELOCITY;
    if (bLockY)
        flags |= ABA_FLAG_CANEXTRACTXVELOCITY;
    if (!bHoldLastFrame)
        flags |= ABA_FLAG_ISFINISHAUTOREMOVE;
    if (bSecondary)
        flags |= ABA_FLAG_USER3;

    const bool bRunInSequence = CTaskSequences::ms_iActiveSequence >= 0;
    CTask *pTask = new CTaskSimpleRunNamedAnim(pAnimName, pGroupName, flags, fBlendDelta, iTime > 0 ? iTime : -1,
                                               false, bRunInSequence, false, false);
    if (bSecondary)
        pTask = new CTaskSimpleAffectSecondaryBehaviour(true, TASK_SECONDARY_PARTIAL_ANIM, pTask);
    return pTask;
}

CObjectBrain::CObjectBrain(CObject *pObject) : m_pObject(pObject)
{
    REGISTER_REFERENCE(m_pObject, (CEntity **)&m_pObject);
}

CObjectBrain::~CObjectBrain()
{
    if (m_pObject)
        CLEAR_REFERENCE(m_pObject);
}

CVector CObjectBrain::GetOffsetInWorld(float x, float y, float z) const
{
    CVector Coors = Multiply3x3(m_pObject->GetMatrix(), CVector(x, y, z));
    Coors += m_pObject->GetPosition();
    return Coors;
}

float CObjectBrain::GetHeading() const
{
    float fHeading = RADTODEG(m_pObject->GetHeading());
    if (fHeading < 0.0f)
        fHeading += 360.0f;
    if (fHeading > 360.0f)
        fHeading -= 360.0f;
    return fHeading;
}

CPedBrain::CPedBrain(CPed *pPed, bool bCreatedAtAttractor) : m_bCreatedAtAttractor(bCreatedAtAttractor)
{
    m_pBrainPed = pPed;
    REGISTER_REFERENCE(m_pBrainPed, (CEntity **)&m_pBrainPed);
    m_pBrainPed->m_nPedFlags.bHasAScriptBrain = true;
}

CPedBrain::~CPedBrain()
{
    // as a CODE_ATTRACTOR_PED script's termination
    if (m_pBrainPed)
    {
        m_pBrainPed->m_nPedFlags.bHasAScriptBrain = false;
        CScriptedBrainTaskStore::SetTask(m_pBrainPed, new CTaskSimpleFinishBrain());
        CLEAR_REFERENCE(m_pBrainPed);
    }
}

static void RegisterAll()
{
    CVendingMachine::Register();
    CBlackjack::Register();
    CWheelOfFortune::Register();
    CRoulette::Register();
    CVideoPoker::Register();
    COtbSlip::Register();
    COtbTill::Register();
    COtbWatch::Register();
    CPedCard::Register();
    CPedRoulette::Register();
    CPedSlot::Register();
    CTicket::Register();
    CSlotMachine::Register();
}

struct CashWin
{
    bool bActive;
    int Amount;
    int Type;
    UInt32 EndTime;
};
static CashWin CashWins[MAX_CASH_WINS];

void CBrains::StartCashWin(int Amount, int Time, int Type)
{
    for (int i = 0; i < MAX_CASH_WINS; i++)
    {
        if (!CashWins[i].bActive)
        {
            CashWins[i].bActive = true;
            CashWins[i].Amount = Amount;
            CashWins[i].Type = Type;
            CashWins[i].EndTime = CTimer::GetTimeInMilliseconds() + (Time == 0 ? 3000 : Time);
            return;
        }
    }
}

// CASHWIN's text style gosub
static void SetCashWinStyle()
{
    intro_text_line &Style = CScriptDraw::TextStyle();
    Style.ScriptTextRightJustify = false;
    Style.ScriptTextJustify = false;
    Style.ScriptTextWrapX = 640.0f;
    Style.ScriptTextProportional = true;
    Style.ScriptTextBackgrnd = false;
    Style.ScriptTextXScale = 1.3f;
    Style.ScriptTextYScale = 3.36f;
    Style.ScriptTextCentre = true;
    Style.ScriptTextEdge = 2;
    Style.ScriptTextDropShadowColour = CRGBA(0, 0, 0, 255);
    Style.ScriptTextFontStyle = 3;
    const CRGBA Colour = HudColour.GetRGBA(6);
    Style.ScriptTextColor = CRGBA(Colour.red, Colour.green, Colour.blue, 255);
}

static void ProcessCashWins()
{
    for (int i = 0; i < MAX_CASH_WINS; i++)
    {
        CashWin &Win = CashWins[i];
        if (!Win.bActive)
            continue;
        if (CWorld::Players[0].PlayerState != CPlayerInfo::PLAYERSTATE_PLAYING ||
            CTimer::GetTimeInMilliseconds() > Win.EndTime)
        {
            Win.bActive = false;
            continue;
        }

        SetCashWinStyle();
        if (Win.Amount == 0)
        {
            CScriptDraw::TextStyle().ScriptTextColor = CRGBA(180, 180, 180, 255);
            CScriptDraw::Text(320.0f, 180.333f, Win.Type == 69 ? "BJ_PUSH" : "NOWIN");
        }
        else if (Win.Amount > 0)
            CScriptDraw::Text(320.0f, 155.333f, Win.Type == 45 ? "ALLRACE" : Win.Type == 80 ? "PL_07" : "WINNER",
                              Win.Amount);
        else
            CScriptDraw::Text(320.0f, 155.333f, Win.Type == 80 ? "PL_10" : "LOSER", -Win.Amount);
    }
}

void CBrains::Init()
{
    Shutdown();
    for (int i = 0; i < MAX_CASH_WINS; i++)
        CashWins[i].bActive = false;
    NumObjectDefs = 0;
    NumPedDefs = 0;
    RegisterAll();
}

void CBrains::Shutdown()
{
    CFastFood::Shutdown();
    CCarMod::Shutdown();
    CAmmuNation::Shutdown();
    for (int i = 0; i < MAX_OBJECT_BRAINS; i++)
    {
        delete ObjectSlots[i].pBrain;
        ObjectSlots[i].pBrain = NULL;
        if (ObjectSlots[i].pObject)
            CLEAR_REFERENCE(ObjectSlots[i].pObject);
        ObjectSlots[i].pObject = NULL;
    }
    for (int i = 0; i < MAX_PED_BRAINS; i++)
    {
        delete PedBrains[i];
        PedBrains[i] = NULL;
    }
}

void CBrains::RegisterObjectBrain(const char *pModelName, ObjectBrainFactory Factory, float fRange, int Percentage)
{
    int32 ModelIndex = -1;
    if (NumObjectDefs >= MAX_OBJECT_BRAIN_DEFS || !CModelInfo::GetModelInfo(pModelName, &ModelIndex))
        return;
    ObjectDefs[NumObjectDefs].ModelIndex = ModelIndex;
    ObjectDefs[NumObjectDefs].Factory = Factory;
    ObjectDefs[NumObjectDefs].Range = fRange > 0.0f ? fRange : DEFAULT_OBJECT_RANGE;
    ObjectDefs[NumObjectDefs].Percentage = Percentage;
    NumObjectDefs++;
}

void CBrains::RegisterPedBrain(const char *pScriptName, PedBrainFactory Factory)
{
    if (NumPedDefs >= MAX_PED_BRAIN_DEFS)
        return;
    strncpy(PedDefs[NumPedDefs].Name, pScriptName, SCRIPT_TEXT_LABEL_LENGTH - 1);
    PedDefs[NumPedDefs].Name[SCRIPT_TEXT_LABEL_LENGTH - 1] = '\0';
    PedDefs[NumPedDefs].Factory = Factory;
    NumPedDefs++;
}

// CheckIfNewEntityNeedsScript for objects
bool CBrains::CheckIfNewObjectNeedsBrain(CObject *pObject)
{
    if (pObject->m_nObjectFlags.ScriptBrainStatus != CObject::OBJECT_DOESNT_USE_SCRIPT_BRAIN)
        return false;

    for (int Def = 0; Def < NumObjectDefs; Def++)
    {
        if (ObjectDefs[Def].ModelIndex != pObject->GetModelIndex())
            continue;

        // the model is native: never fall back to the scm brain, even when the roll fails
        if (CGeneral::GetRandomNumberInRange(0, 100) >= ObjectDefs[Def].Percentage)
            return true;

        for (int i = 0; i < MAX_OBJECT_BRAINS; i++)
        {
            if (ObjectSlots[i].pObject == pObject)
                return true;
        }
        for (int i = 0; i < MAX_OBJECT_BRAINS; i++)
        {
            if (ObjectSlots[i].pObject == NULL && ObjectSlots[i].pBrain == NULL)
            {
                ObjectSlots[i].pObject = pObject;
                ObjectSlots[i].Def = Def;
                REGISTER_REFERENCE(pObject, (CEntity **)&ObjectSlots[i].pObject);
                break;
            }
        }
        return true;
    }
    return false;
}

static int FindPedDef(const char *pScriptName)
{
    for (int i = 0; i < NumPedDefs; i++)
    {
        if (strcasecmp(PedDefs[i].Name, pScriptName) == 0)
            return i;
    }
    return -1;
}

bool CBrains::HasPedBrain(const char *pScriptName)
{
    return FindPedDef(pScriptName) >= 0;
}

// StartAttractorScriptBrainWithThisName
bool CBrains::StartPedBrain(const char *pScriptName, CPed *pPed, bool bCreatedAtAttractor)
{
    int Def = FindPedDef(pScriptName);
    if (Def < 0)
        return false;
    if (pPed->m_nPedFlags.bHasAScriptBrain || pPed->m_nPedFlags.bWaitingForScriptBrainToLoad)
        return true;

    for (int i = 0; i < MAX_PED_BRAINS; i++)
    {
        if (PedBrains[i] == NULL)
        {
            PedBrains[i] = PedDefs[Def].Factory(pPed, bCreatedAtAttractor);
            break;
        }
    }
    return true;
}

void CBrains::Process()
{
    CCarMod::Update();
    CAmmuNation::Update();

    // ProcessWaitingForScriptBrainArray and is_object_within_brain_activation_range
    CVector PlayerPos;
    const bool bHavePlayer = CWorld::Players[CWorld::PlayerInFocus].pPed != NULL;
    if (bHavePlayer)
        PlayerPos = FindPlayerCentreOfWorld(CWorld::PlayerInFocus);

    for (int i = 0; i < MAX_OBJECT_BRAINS; i++)
    {
        ObjectBrainSlot &Slot = ObjectSlots[i];
        if (Slot.pObject == NULL)
        {
            // the object was deleted
            delete Slot.pBrain;
            Slot.pBrain = NULL;
            continue;
        }

        const bool bInRange =
            bHavePlayer && (PlayerPos - Slot.pObject->GetPosition()).Magnitude() < ObjectDefs[Slot.Def].Range;

        if (Slot.pBrain == NULL && bInRange)
            Slot.pBrain = ObjectDefs[Slot.Def].Factory(Slot.pObject);

        if (Slot.pBrain && (!bInRange || !Slot.pBrain->Process()))
        {
            delete Slot.pBrain;
            Slot.pBrain = NULL;
        }
    }

    for (int i = 0; i < MAX_PED_BRAINS; i++)
    {
        if (PedBrains[i] && (PedBrains[i]->GetPed() == NULL || !PedBrains[i]->Process()))
        {
            delete PedBrains[i];
            PedBrains[i] = NULL;
        }
    }

    CFastFood::Update();
    ProcessCashWins();
}
