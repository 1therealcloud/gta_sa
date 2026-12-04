#include "WheelOfFortune.h"
#include "../ScriptDraw.h"
#include "../../Audio/AudioEngine.h"
#include "../../Control/commands.h"
#include "../../Control/script.h"
#include "../../Core/Camera.h"
#include "../../Core/General.h"
#include "../../Core/Pad.h"
#include "../../Core/Stats.h"
#include "../../Core/Timer.h"
#include "../../Core/World.h"
#include "../../Core/player.h"
#include "../../FrontEnd/Frontend.h"
#include "../../FrontEnd/hud.h"
#include "../../FrontEnd/hud_colour.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../../Objects/Object.h"
#include "../../Peds/CivilianPed.h"
#include "../../Peds/PedGroup.h"
#include "../../Peds/PedIntelligence.h"
#include "../../Peds/population.h"
#include "../../Renderer/Streaming.h"
#include "../../Task/TaskBasic.h"
#include "../../Task/TaskGoTo.h"
#include "../../Text/messages.h"
#include "../../Text/text.h"
#include "../../Vehicles/Vehicle.h"

// create_char 5 11: the croupier
#define WOF_CROUPIER_PED_TYPE 5
#define WOF_CROUPIER_MODEL 11
#define WOF_CROUPIER_DECISION_MAKER 65542
#define WOF_SOUND_CLICK 1027
#define WOF_STAT_GAMBLING 81
#define WOF_STAT_MONEY_SPENT 35
#define WOF_STAT_MONEY_WON 37
#define WOF_STAT_BIGGEST_WIN 38
#define WOF_STAT_BIGGEST_LOSS 39
// $9387, the chips' base height on the table
#define WOF_CHIP_BASE_Z (-0.118f)
// one segment of the 54 on the wheel, in degrees, and half of one
#define WOF_SEGMENT 6.667f
#define WOF_HALF_SEGMENT 3.333f

enum
{
    MODEL_CHIP_STACK07,
    MODEL_CHIP_STACK08,
    MODEL_CHIP_STACK09,
    MODEL_CHIP_STACK10,
    MODEL_CHIP_STACK11,
    MODEL_CHIP_STACK12,
    MODEL_CHIP_STACK13,
    MODEL_CHIP_STACK14,
    MODEL_ROULETTE_MARKER,
    MODEL_WHEEL_SUPPORT,
    MODEL_WHEEL_TABLE,
    MODEL_CLICKER,
    NUM_WOF_MODELS
};

static const char *const ModelNames[NUM_WOF_MODELS] = {
    "CHIP_STACK07", "CHIP_STACK08", "CHIP_STACK09",    "CHIP_STACK10",  "CHIP_STACK11", "CHIP_STACK12",
    "CHIP_STACK13", "CHIP_STACK14", "ROULETTE_MARKER", "WHEEL_SUPPORT", "WHEEL_TABLE",  "CLICKER"};
static int32 Models[NUM_WOF_MODELS];

// the stacks by denomination ($9339 to $9381), their models and their offsets from the first stack
static const int32 ChipValues[WOF_NUM_CHIP_STACKS] = {1, 5, 10, 50, 100, 200, 500, 1000};
static const int ChipModels[WOF_NUM_CHIP_STACKS] = {MODEL_CHIP_STACK07, MODEL_CHIP_STACK08, MODEL_CHIP_STACK09,
                                                    MODEL_CHIP_STACK10, MODEL_CHIP_STACK11, MODEL_CHIP_STACK12,
                                                    MODEL_CHIP_STACK13, MODEL_CHIP_STACK14};
static const float ChipOffsets[WOF_NUM_CHIP_STACKS][2] = {{0.0f, 0.0f},    {0.07f, 0.0f},  {-0.07f, 0.0f},
                                                          {0.07f, 0.07f},  {0.07f, -0.07f}, {-0.07f, 0.07f},
                                                          {-0.07f, -0.07f}, {0.0f, 0.07f}};
// each bet's place on the table; the first stack is made at -0.634, the marker goes to -0.635
static const float BetPositions[WOF_NUM_BETS][2] = {{-0.635f, 0.253f},  {-0.201f, 0.253f},  {0.243f, 0.253f},
                                                    {-0.635f, -0.106f}, {-0.201f, -0.106f}, {0.243f, -0.106f}};

// the multiplier under each of the wheel's 54 segments
static const int32 SegmentMultipliers[54] = {40, 2, 10, 1, 2,  1, 5,  1, 2, 10, 1, 2, 1, 5, 2, 1, 20, 1,
                                             2,  5, 10, 1, 2,  1, 5,  1, 2, 1,  40, 2, 1, 2, 1, 2, 5, 1,
                                             2,  1, 5,  1, 20, 1, 10, 1, 2, 1,  5, 1, 2, 1, 5, 1, 2, 1};

// $9440, the wheel being played
static CWheelOfFortune *pActiveWheel;
// $9450
static int32 NumWheels;

// the cashwin script that start_new_script runs: the result in the middle of the screen
static bool bCashWinActive;
static int32 CashWinAmount;
static UInt32 CashWinEndTime;
static UInt32 CashWinFrame;

// script globals the other casino scripts and main.scm share
static int32 &GlobalInt(int Index)
{
    return *(int32 *)&CTheScripts::ScriptSpace[Index * 4];
}
#define GLOBAL_CASINO_OFF 1249
#define GLOBAL_CASINO_BUSY 9470
#define GLOBAL_WIN_STREAK 9325

static CPlayerInfo &GetPlayer()
{
    return CWorld::Players[0];
}

static bool IsPlayerPlaying()
{
    return GetPlayer().PlayerState == CPlayerInfo::PLAYERSTATE_PLAYING && GetPlayer().pPed != NULL;
}

// is_button_pressed
static bool IsButtonPressed(int Button)
{
    CPad *pPad = CPad::GetPad(0);
    if (pPad->JustOutOfFrontEnd)
        return false;
    switch (Button)
    {
    case 8:
        return pPad->GetDPadUp() != 0;
    case 9:
        return pPad->GetDPadDown() != 0;
    case 10:
        return pPad->GetDPadLeft() != 0;
    case 11:
        return pPad->GetDPadRight() != 0;
    case 14:
        return pPad->GetButtonSquare() != 0;
    case 15:
        return pPad->GetButtonTriangle() != 0;
    case 16:
        return pPad->GetButtonCross() != 0;
    case 17:
        return pPad->GetButtonCircle() != 0;
    }
    return false;
}

// is_this_help_message_being_displayed
static bool IsHelpBeingDisplayed(const char *pKey)
{
    if (!CHud::HelpMessageShown())
        return false;
    char TestMessage[400];
    CMessages::GxtStringCopy(TestMessage, TheText.Get(pKey), 400);
    CMessages::InsertPlayerControlKeysInString(TestMessage);
    return CMessages::GxtStringCompare(TestMessage, CHud::m_HelpMessageToPrint,
                                       CMessages::GetGxtStringLength(TestMessage)) != FALSE;
}

// the stat help that other scripts show must not be cleared
static bool IsStatHelpBeingDisplayed()
{
    return IsHelpBeingDisplayed("SGPUNT") || IsHelpBeingDisplayed("SGGAMB") || IsHelpBeingDisplayed("SGPROF") ||
           IsHelpBeingDisplayed("SGHIRO");
}

static bool IsPedDead(CPed *pPed)
{
    return pPed == NULL || pPed->GetPedState() == PED_DEAD || pPed->GetPedState() == PED_DIE ||
           pPed->GetPedState() == PED_DIE_BY_STEALTH;
}

static CVector GetObjectOffsetInWorld(CObject *pObject, float x, float y, float z)
{
    CVector Coors = Multiply3x3(pObject->GetMatrix(), CVector(x, y, z));
    Coors += pObject->GetPosition();
    return Coors;
}

static float GetGroundZ(const CVector &Pos)
{
    bool bFound;
    return CWorld::FindGroundZFor3DCoord(Pos.x, Pos.y, Pos.z, &bFound, NULL);
}

// set_object_heading
static void SetObjectHeading(CObject *pObject, float fHeading)
{
    CWorld::Remove(pObject);
    if (fHeading < 0.0f)
        fHeading += 360.0f;
    if (fHeading > 360.0f)
        fHeading -= 360.0f;
    pObject->SetHeading(DEGTORAD(fHeading));
    pObject->UpdateRwMatrix();
    pObject->UpdateRwFrame();
    CWorld::Add(pObject);
}

// set_object_rotation
static void SetObjectRotation(CObject *pObject, float x, float y, float z)
{
    CWorld::Remove(pObject);
    pObject->SetOrientation(DEGTORAD(x), DEGTORAD(y), DEGTORAD(z));
    pObject->UpdateRwMatrix();
    pObject->UpdateRwFrame();
    CWorld::Add(pObject);
}

// set_object_coordinates
static void SetObjectCoordinates(CObject *pObject, CVector Pos)
{
    if (Pos.z <= SCRIPT_FIND_GROUND_Z)
        Pos.z = CWorld::FindGroundZForCoord(Pos.x, Pos.y);
    pObject->Teleport(Pos, false);
    CTheScripts::ClearSpaceForMissionEntity(Pos, pObject);
}

// set_char_heading for a ped on foot
static void SetPedHeading(CPed *pPed, float fHeading)
{
    if (fHeading < 0.0f)
        fHeading += 360.0f;
    if (fHeading > 360.0f)
        fHeading -= 360.0f;
    if (pPed->m_nPedFlags.bInVehicle)
        return;
    pPed->m_fCurrentHeading = DEGTORAD(fHeading);
    pPed->m_fDesiredHeading = DEGTORAD(fHeading);
    pPed->SetHeading(DEGTORAD(fHeading));
    pPed->UpdateRwMatrix();
}

// set_char_coordinates for a ped on foot, as SetCharCoordinates with the gang warped and the offset
static void SetPedCoordinates(CPed *pPed, CVector Pos)
{
    if (Pos.z <= SCRIPT_FIND_GROUND_Z)
        Pos.z = CWorld::FindGroundZForCoord(Pos.x, Pos.y);
    Pos.z += pPed->GetDistanceFromCentreOfMassToBaseOfModel();
    CTheScripts::ClearSpaceForMissionEntity(Pos, pPed);
    CPedGroup *pPedGroup = CPedGroups::GetPedsGroup(pPed);
    if (pPedGroup && pPedGroup->GetGroupMembership()->IsLeader(pPed))
        pPedGroup->Teleport(Pos);
    else
        pPed->Teleport(Pos, false);
}

// locate_char_on_foot_3d, not highlighted
static bool IsPedOnFootInBox(CPed *pPed, const CVector &Pos, float dx, float dy, float dz)
{
    if (pPed->m_nPedFlags.bInVehicle)
        return false;
    const CVector &CharPos = pPed->GetPosition();
    return CharPos.x >= Pos.x - dx && CharPos.x <= Pos.x + dx && CharPos.y >= Pos.y - dy && CharPos.y <= Pos.y + dy &&
           CharPos.z >= Pos.z - dz && CharPos.z <= Pos.z + dz;
}

// is_char_on_foot
static bool IsPedOnFoot(CPed *pPed)
{
    return !pPed->m_nPedFlags.bInVehicle &&
           !pPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER) &&
           !pPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER);
}

// locate_char_any_means_object_2d
static bool IsPedNearObject2D(CPed *pPed, CObject *pObject, float dx, float dy)
{
    CVector CharPos;
    if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
        CharPos = pPed->m_pMyVehicle->GetPosition();
    else
        CharPos = pPed->GetPosition();
    const CVector &ObjectPos = pObject->GetPosition();
    return CharPos.x >= ObjectPos.x - dx && CharPos.x <= ObjectPos.x + dx && CharPos.y >= ObjectPos.y - dy &&
           CharPos.y <= ObjectPos.y + dy;
}

// the style the script's text gosub sets before each line
static intro_text_line &SetTextStyle()
{
    intro_text_line &Line = CScriptDraw::TextStyle();
    Line.ScriptTextColor = CRGBA(180, 180, 180, 255);
    Line.ScriptTextXScale = 0.471f;
    Line.ScriptTextYScale = 2.508f;
    Line.ScriptTextRightJustify = false;
    Line.ScriptTextJustify = false;
    Line.ScriptTextCentre = false;
    Line.ScriptTextWrapX = 640.0f;
    Line.ScriptTextProportional = true;
    Line.ScriptTextBackgrnd = false;
    return Line;
}

static void StartCashWin(int32 Amount, UInt32 Time)
{
    bCashWinActive = true;
    CashWinAmount = Amount;
    CashWinEndTime = CTimer::GetTimeInMilliseconds() + Time;
}

// the cashwin script's frame, once a frame whichever wheel draws it
static void DrawCashWin()
{
    if (!bCashWinActive || CashWinFrame == CTimer::m_FrameCounter)
        return;
    CashWinFrame = CTimer::m_FrameCounter;
    if (!IsPlayerPlaying() || CTimer::GetTimeInMilliseconds() > CashWinEndTime)
    {
        bCashWinActive = false;
        return;
    }

    intro_text_line &Line = CScriptDraw::TextStyle();
    Line.ScriptTextRightJustify = false;
    Line.ScriptTextJustify = false;
    Line.ScriptTextWrapX = 640.0f;
    Line.ScriptTextProportional = true;
    Line.ScriptTextBackgrnd = false;
    Line.ScriptTextXScale = 1.3f;
    Line.ScriptTextYScale = 3.36f;
    Line.ScriptTextCentre = true;
    Line.ScriptTextEdge = 2;
    Line.ScriptTextDropShadowColour = CRGBA(0, 0, 0, 255);
    Line.ScriptTextFontStyle = 3;
    CRGBA Colour = HudColour.GetRGBA(6);
    Line.ScriptTextColor = CRGBA(Colour.red, Colour.green, Colour.blue, 255);

    if (CashWinAmount == 0)
    {
        Line.ScriptTextColor = CRGBA(180, 180, 180, 255);
        CScriptDraw::Text(320.0f, 180.333f, "NOWIN");
    }
    else if (CashWinAmount > 0)
        CScriptDraw::Text(320.0f, 155.333f, "WINNER", CashWinAmount);
    else
        CScriptDraw::Text(320.0f, 155.333f, "LOSER", -CashWinAmount);
}

void CWheelOfFortune::Register()
{
    // main.scm's 0929: 100%, range 70
    CBrains::RegisterObjectBrain("WHEEL_O_FORTUNE", Create, 70.0f);

    for (int i = 0; i < NUM_WOF_MODELS; i++)
    {
        Models[i] = -1;
        CModelInfo::GetModelInfo(ModelNames[i], &Models[i]);
    }
    pActiveWheel = NULL;
    NumWheels = 0;
    bCashWinActive = false;
}

CObjectBrain *CWheelOfFortune::Create(CObject *pObject)
{
    return new CWheelOfFortune(pObject);
}

CWheelOfFortune::CWheelOfFortune(CObject *pObject)
    : CObjectBrain(pObject), m_State(STATE_SETUP), m_SubState(0), m_pClicker(NULL), m_pTable(NULL),
      m_pSupport(NULL), m_pCroupier(NULL), m_fHeading(0.0f), m_fTargetAngle(0.0f), m_fAngle(0.0f), m_fSpeed(0.0f),
      m_fAccel(0.0f), m_SpinState(-1), m_fClickerAngle(0.0f), m_bClicked(false), m_bQuit(false), m_bHelpShown(false),
      m_bTriangleHeld(false), m_CrossState(0), m_Direction(0), m_CircleState(0), m_MaxBet(0), m_TimerA(0), m_TimerB(0),
      m_BetTotal(0), m_Selected(0), m_Multiplier(0), m_RoundStake(0), m_HeldStake(0), m_pMarker(NULL),
      m_bModelsRequested(false), m_bPedModelRequested(false)
{
    for (int i = 0; i < WOF_NUM_BETS; i++)
    {
        m_aBets[i] = 0;
        for (int j = 0; j < WOF_NUM_CHIP_STACKS; j++)
            m_apChips[j][i] = NULL;
    }
    m_TimerA = CGeneral::GetRandomNumberInRange(0, 30000);
}

CWheelOfFortune::~CWheelOfFortune()
{
    // the brain can go mid-game when the wheel is deleted; the script would leave the player stuck
    if (pActiveWheel == this)
    {
        EndGame();
        pActiveWheel = NULL;
    }
    CleanUp();
}

CObject *CWheelOfFortune::CreateObject(int32 ModelIndex, const CVector &Pos, CObject **ppSlot)
{
    // create_object_no_offset
    *ppSlot = NULL;
    if (ModelIndex < 0 || !CStreaming::HasModelLoaded(ModelIndex))
        return NULL;
    CBaseModelInfo *pModel = CModelInfo::GetModelInfo(ModelIndex);
    pModel->SetAlpha(255);
    CObject *pObject = CObject::Create(ModelIndex, false);
    if (pObject == NULL)
        return NULL;
    pObject->ObjectCreatedBy = MISSION_BRAIN_OBJECT;
    CVector NewPos = Pos;
    if (NewPos.z <= SCRIPT_FIND_GROUND_Z)
        NewPos.z = CWorld::FindGroundZForCoord(NewPos.x, NewPos.y);
    pObject->SetPosition(NewPos.x, NewPos.y, NewPos.z);
    pObject->SetOrientation(0.0f, 0.0f, 0.0f);
    pObject->UpdateRwMatrix();
    pObject->UpdateRwFrame();
    if (pModel->AsLodAtomicModelInfoPtr())
        pObject->SetupBigBuilding();
    CTheScripts::ClearSpaceForMissionEntity(NewPos, pObject);
    CWorld::Add(pObject);
    *ppSlot = pObject;
    REGISTER_REFERENCE(pObject, (CEntity **)ppSlot);
    return pObject;
}

// delete_object
void CWheelOfFortune::DeleteObject(CObject **ppObject)
{
    CObject *pObject = *ppObject;
    if (pObject == NULL)
        return;
    CLEAR_REFERENCE(*ppObject);
    *ppObject = NULL;
    CWorld::Remove(pObject);
    CWorld::RemoveReferencesToDeletedObject(pObject);
    delete pObject;
}

// mark_object_as_no_longer_needed
void CWheelOfFortune::MarkObjectNoLongerNeeded(CObject **ppObject)
{
    if (*ppObject == NULL)
        return;
    CTheScripts::CleanUpThisObject(*ppObject);
    CLEAR_REFERENCE(*ppObject);
    *ppObject = NULL;
}

bool CWheelOfFortune::IsCroupierAlive() const
{
    return !IsPedDead(m_pCroupier);
}

// set_char_say_script 7@ sample 1 1 0
void CWheelOfFortune::CroupierSay(int Sample)
{
    if (m_pCroupier)
        m_pCroupier->SayScript((tAudioEvent)Sample, true, true, false);
}

// the script's croupier line for the result
void CWheelOfFortune::SayResult()
{
    if (!IsCroupierAlive())
        return;
    switch (m_Multiplier)
    {
    case 1:
        CroupierSay(43655);
        break;
    case 2:
        CroupierSay(43656);
        break;
    case 5:
        CroupierSay(43657);
        break;
    case 10:
        CroupierSay(43658);
        break;
    case 20:
        CroupierSay(43659);
        break;
    case 40:
        CroupierSay(CGeneral::GetRandomNumberInRange(0, 2) == 0 ? 43660 : 43661);
        break;
    }
}

// the player's gambling skill is too low for this table; both of the script's choices are the same line
void CWheelOfFortune::SayRefused()
{
    CGeneral::GetRandomNumberInRange(0, 2);
    CroupierSay(43651);
}

// the gambling stat's limit on a bet
int32 CWheelOfFortune::MaxBetFromStat()
{
    const float fStat = CStats::GetStatValue(WOF_STAT_GAMBLING);
    if (fStat < 1.0f)
        return 100;
    if (fStat < 10.0f)
        return 1000;
    if (fStat < 100.0f)
        return 10000;
    if (fStat < 1000.0f)
        return 100000;
    return 1000000;
}

// the table's maximum: the first wheel's by the stat, the others' at random
void CWheelOfFortune::SetMaxBet()
{
    if (NumWheels == 0)
    {
        m_MaxBet = MaxBetFromStat();
        NumWheels++;
        return;
    }
    switch (CGeneral::GetRandomNumberInRange(0, 5))
    {
    case 0:
        m_MaxBet = 100;
        break;
    case 1:
        m_MaxBet = 1000;
        break;
    case 2:
        m_MaxBet = 10000;
        break;
    case 3:
        m_MaxBet = 100000;
        break;
    case 4:
        m_MaxBet = 1000000;
        break;
    }
}

// terminate_this_script's cleanup
void CWheelOfFortune::CleanUp()
{
    if (m_pCroupier)
    {
        CTheScripts::CleanUpThisPed(m_pCroupier);
        CLEAR_REFERENCE(m_pCroupier);
        m_pCroupier = NULL;
    }
    MarkObjectNoLongerNeeded(&m_pSupport);
    MarkObjectNoLongerNeeded(&m_pTable);
    MarkObjectNoLongerNeeded(&m_pClicker);
    RemoveAnimation("CASINO");
    NumWheels--;

    // the models the brain asked for, which the script never had to
    if (m_bPedModelRequested)
        CStreaming::SetMissionDoesntRequireModel(WOF_CROUPIER_MODEL);
    if (m_bModelsRequested)
    {
        for (int i = 0; i < NUM_WOF_MODELS; i++)
        {
            if (Models[i] >= 0)
                CStreaming::SetMissionDoesntRequireModel(Models[i]);
        }
    }
    m_bPedModelRequested = false;
    m_bModelsRequested = false;
}

bool CWheelOfFortune::Process()
{
    DrawCashWin();

    const UInt32 TimeStep = CTimer::GetTimeElapsedInMillisecondsNonClipped();
    m_TimerA += TimeStep;
    m_TimerB += TimeStep;

    if (GlobalInt(GLOBAL_CASINO_OFF) != 0)
        return false;

    if (pActiveWheel == NULL)
    {
        if (!IsPlayerPlaying())
            return false;

        // the states fall through within a frame, as the script's ifs do
        if (m_State == STATE_SETUP)
            Setup();
        if (m_State == STATE_WAITING)
            Idle();

        CPed *pPlayerPed = GetPlayer().pPed;
        if (TheCamera.IsSphereVisible(m_pObject->GetBoundCentre(), m_pObject->GetBoundRadius()) ||
            IsPedNearObject2D(pPlayerPed, m_pObject, 5.0f, 5.0f))
            UpdateSpin();
    }
    else if (pActiveWheel == this && IsPlayerPlaying())
    {
        if (!m_bQuit)
        {
            UpdateSpin();
            ProcessGame();
        }
        else
        {
            EndGame();
            pActiveWheel = NULL;
        }
    }
    return true;
}

// the croupier, the table and its parts, made once the models are in
void CWheelOfFortune::Setup()
{
    if (m_SubState == 0)
    {
        CStreaming::RequestModel(WOF_CROUPIER_MODEL, STRFLAG_MISSION_REQUIRED | STRFLAG_FORCE_LOAD);
        m_bPedModelRequested = true;
        RequestAnimation("CASINO");
        // the script takes these as loaded with the casino; the brain asks for them
        if (!m_bModelsRequested)
        {
            for (int i = 0; i < NUM_WOF_MODELS; i++)
            {
                if (Models[i] >= 0)
                    CStreaming::RequestModel(Models[i], STRFLAG_MISSION_REQUIRED);
            }
            m_bModelsRequested = true;
        }
        m_SubState++;
    }

    if (m_SubState == 1)
    {
        bool bLoaded = CStreaming::HasModelLoaded(WOF_CROUPIER_MODEL) && HasAnimationLoaded("CASINO");
        for (int i = 0; i < NUM_WOF_MODELS && bLoaded; i++)
        {
            if (Models[i] >= 0 && !CStreaming::HasModelLoaded(Models[i]))
                bLoaded = false;
        }
        if (bLoaded)
            m_SubState++;
    }

    if (m_SubState == 2)
    {
        if (m_pCroupier == NULL)
        {
            m_fHeading = GetHeading();
            CVector Pos = GetOffsetInWorld(0.5f, -0.397f, 0.0f);
            Pos.z = GetGroundZ(Pos);

            // create_char
            m_pCroupier = new CCivilianPed((ePedType)WOF_CROUPIER_PED_TYPE, WOF_CROUPIER_MODEL);
            m_pCroupier->GetPedIntelligence()->AddTaskDefault(
                new CTaskSimpleStandStill(SCRIPT_STAND_STILL_FOREVER, true, false, 8.0f), false);
            m_pCroupier->SetCharCreatedBy(MISSION_CHAR);
            m_pCroupier->m_nPedFlags.bAllowMedicsToReviveMe = false;
            if (Pos.z <= SCRIPT_FIND_GROUND_Z)
                Pos.z = CWorld::FindGroundZForCoord(Pos.x, Pos.y);
            Pos.z += 1.0f;
            m_pCroupier->SetPosition(Pos);
            m_pCroupier->SetOrientation(0.0f, 0.0f, 0.0f);
            CTheScripts::ClearSpaceForMissionEntity(Pos, m_pCroupier);
            CWorld::Add(m_pCroupier);
            CPopulation::ms_nTotalMissionPeds++;
            REGISTER_REFERENCE(m_pCroupier, (CEntity **)&m_pCroupier);

            m_pCroupier->GetPedIntelligence()->SetPedDecisionMakerType(
                CTheScripts::GetActualScriptThingIndex(WOF_CROUPIER_DECISION_MAKER, SCRIPT_THING_DECISION_MAKER));
            SetPedHeading(m_pCroupier, m_fHeading + 180.0f);
            m_pCroupier->m_nPhysicalFlags.bNotDamagedByBullets = true;
            m_pCroupier->m_nPhysicalFlags.bNotDamagedByFlames = true;
            m_pCroupier->m_nPhysicalFlags.bIgnoresExplosions = true;
            m_pCroupier->m_nPhysicalFlags.bNotDamagedByCollisions = true;
            m_pCroupier->m_nPhysicalFlags.bNotDamagedByMelee = true;
            m_pCroupier->m_nPhysicalFlags.bCoorsFrozenByScript = true;

            CStreaming::SetMissionDoesntRequireModel(WOF_CROUPIER_MODEL);
            m_bPedModelRequested = false;
        }

        if (m_pSupport == NULL)
        {
            if (CreateObject(Models[MODEL_WHEEL_SUPPORT], GetOffsetInWorld(0.0f, 0.159f, 0.0f), &m_pSupport))
                SetObjectHeading(m_pSupport, m_fHeading);
        }

        if (m_pTable == NULL)
        {
            CVector Pos = GetOffsetInWorld(-0.132f, -1.049f, -0.834f);
            Pos.z = GetGroundZ(Pos) + 1.0f;
            if (CreateObject(Models[MODEL_WHEEL_TABLE], Pos, &m_pTable))
                SetObjectHeading(m_pTable, m_fHeading);
            SetMaxBet();
        }

        if (m_pClicker == NULL)
        {
            if (CreateObject(Models[MODEL_CLICKER], GetOffsetInWorld(0.0f, 0.0f, 1.05f), &m_pClicker))
                SetObjectHeading(m_pClicker, m_fHeading);
        }
        m_SubState++;
    }

    if (m_SubState == 3)
    {
        m_TimerA = CGeneral::GetRandomNumberInRange(0, 50000);
        m_State++;
    }
}

// the wheel idles, now and then spun by the croupier, until the player sits at the table
void CWheelOfFortune::Idle()
{
    CPlayerInfo &Player = GetPlayer();
    CPed *pPlayerPed = Player.pPed;

    if (IsCroupierAlive() && m_TimerA > 50000)
    {
        GivePedTask(m_pCroupier,
                    CreatePlayAnimTask("WOF", "CASINO", 4.0f, false, false, false, false, -1, false),
                    COMMAND_TASK_PLAY_ANIM);
        switch (CGeneral::GetRandomNumberInRange(0, 3))
        {
        case 0:
            CroupierSay(43608);
            break;
        case 1:
            CroupierSay(43609);
            break;
        case 2:
            CroupierSay(43610);
            break;
        }
        m_SpinState = 0;
        m_TimerA = 0;
    }

    if (!IsCroupierAlive() || m_pTable == NULL)
        return;

    const CVector SeatPos = GetObjectOffsetInWorld(m_pTable, 0.0f, -1.0f, 0.0f);
    if (GlobalInt(GLOBAL_CASINO_BUSY) != 0)
        return;

    if (!IsPedOnFootInBox(pPlayerPed, SeatPos, 0.5f, 0.5f, 2.0f))
    {
        if (m_bHelpShown)
        {
            CScriptDraw::ClearHelp();
            m_bHelpShown = false;
        }
        return;
    }
    if (!IsPedOnFoot(pPlayerPed))
        return;

    if (m_bTriangleHeld)
    {
        if (!IsButtonPressed(15))
            m_bTriangleHeld = false;
        return;
    }

    if (IsButtonPressed(15))
    {
        // the gambling stat must be high enough for the table's limit
        bool bRefused = false;
        const float fStat = CStats::GetStatValue(WOF_STAT_GAMBLING);
        if ((m_MaxBet == 1000000 && fStat < 1000.0f) || (m_MaxBet == 100000 && fStat < 100.0f) ||
            (m_MaxBet == 10000 && fStat < 10.0f) || (m_MaxBet == 1000 && fStat < 1.0f))
        {
            CScriptDraw::PrintNow("GAMBSTA", 5000, 1);
            SayRefused();
            bRefused = true;
        }

        if (!bRefused)
        {
            if (m_bHelpShown)
            {
                CScriptDraw::ClearHelp();
                m_bHelpShown = false;
            }
            m_State = STATE_SETUP;
            m_SubState = 0;
            pActiveWheel = this;
            m_bTriangleHeld = true;
        }
    }
    else if (!m_bHelpShown && !IsStatHelpBeingDisplayed())
    {
        switch (m_MaxBet)
        {
        case 100:
            CScriptDraw::PrintHelp("WOF_06A", true);
            break;
        case 1000:
            CScriptDraw::PrintHelp("WOF_06B", true);
            break;
        case 10000:
            CScriptDraw::PrintHelp("WOF_06C", true);
            break;
        case 100000:
            CScriptDraw::PrintHelp("WOF_06D", true);
            break;
        case 1000000:
            CScriptDraw::PrintHelp("WOF_06E", true);
            break;
        default:
            CScriptDraw::PrintHelp("WOF_06", true);
            break;
        }
        m_bHelpShown = true;
    }
}

// the wheel's spin: speed up for half a second, slow down, then settle in the middle of a segment
void CWheelOfFortune::UpdateSpin()
{
    const float fTimeStep = CTimer::GetTimeStep();

    switch (m_SpinState)
    {
    case 0:
        m_fAccel = CGeneral::GetRandomNumberInRange(0.1f, 0.15f);
        m_TimerB = 0;
        m_SpinState++;
        break;
    case 1:
        m_fSpeed += m_fAccel * fTimeStep;
        m_fAngle += m_fSpeed * fTimeStep;
        if (m_TimerB > 500)
        {
            m_fAccel = -0.005f;
            m_SpinState++;
        }
        break;
    case 2:
        m_fSpeed += m_fAccel * fTimeStep;
        m_fAngle += m_fSpeed * fTimeStep;
        if (m_fSpeed < 0.3f)
        {
            // aim at the next segment's edge
            m_fTargetAngle = m_fAngle;
            float f = m_fTargetAngle / WOF_SEGMENT;
            f -= (float)(int32)f;
            f += -1.0f;
            f *= -1.0f;
            f *= WOF_SEGMENT;
            m_fTargetAngle += f;
            if (m_fTargetAngle > 360.0f)
                m_fTargetAngle += -360.0f;
            m_SpinState++;
        }
        break;
    case 3:
    {
        // rock about the target until it stops
        float fDiff = m_fAngle - m_fTargetAngle;
        if (fDiff < -180.0f)
            fDiff += 360.0f;
        if (fDiff > 180.0f)
            fDiff += -360.0f;
        if (m_fSpeed > 0.01f)
        {
            if (fDiff > WOF_HALF_SEGMENT)
            {
                m_fAngle = m_fTargetAngle + WOF_HALF_SEGMENT;
                if (m_fAngle > 360.0f)
                    m_fAngle += -360.0f;
                m_fSpeed *= -1.0f;
                m_fAccel *= -1.0f;
            }
        }
        else if (m_fSpeed < -0.01f)
        {
            if (fDiff < -WOF_HALF_SEGMENT)
            {
                m_fAngle = m_fTargetAngle - WOF_HALF_SEGMENT;
                if (m_fAngle < 0.0f)
                    m_fAngle += 360.0f;
                m_fSpeed *= -1.0f;
                m_fAccel *= -1.0f;
            }
        }
        else
        {
            m_fSpeed = 0.0f;
            m_fAccel = 0.0f;
            m_SpinState++;
        }
        m_fSpeed += m_fAccel * fTimeStep;
        m_fAngle += m_fSpeed * fTimeStep;
        break;
    }
    }

    if (m_fSpeed != 0.0f)
    {
        if (m_fAngle > 360.0f)
            m_fAngle += -360.0f;
        if (m_fAngle < 0.0f)
            m_fAngle += 360.0f;
        SetObjectRotation(m_pObject, 0.0f, m_fAngle, m_fHeading);
    }

    if (m_pClicker == NULL)
        return;

    // the clicker flicks over each peg
    if (m_fSpeed > 0.2f)
    {
        if (m_fSpeed < 0.8f)
        {
            float f = (m_fAngle + WOF_HALF_SEGMENT) / WOF_SEGMENT;
            f -= (float)(int32)f;
            f += -1.0f;
            f *= -1.0f;
            f *= WOF_SEGMENT;
            if (f > 5.0f)
            {
                f += -5.0f;
                f /= 1.667f;
                f += -1.0f;
                f *= -1.0f;
                f *= 5.0f;
                m_fClickerAngle = -f;
                if (!m_bClicked)
                {
                    AudioEngine.ReportMissionAudioEvent(WOF_SOUND_CLICK, m_pClicker);
                    m_bClicked = true;
                }
            }
            else
            {
                m_fClickerAngle += 0.5f * fTimeStep;
                if (m_fClickerAngle > 0.0f)
                    m_fClickerAngle = 0.0f;
                if (m_bClicked)
                    m_bClicked = false;
            }
        }
        else if (m_fClickerAngle == -5.0f)
        {
            m_fClickerAngle = -2.0f;
            AudioEngine.ReportMissionAudioEvent(WOF_SOUND_CLICK, m_pClicker);
        }
        else
            m_fClickerAngle = -5.0f;
    }
    else if (m_fClickerAngle < 0.0f)
    {
        m_fClickerAngle += 0.5f * fTimeStep;
        if (m_fClickerAngle > 0.0f)
            m_fClickerAngle = 0.0f;
    }
    SetObjectRotation(m_pClicker, 0.0f, m_fClickerAngle, m_fHeading);
}

void CWheelOfFortune::ProcessGame()
{
    switch (m_State)
    {
    case STATE_SETUP:
        StartGame();
        break;
    case STATE_WAITING:
        Betting();
        break;
    case STATE_SPIN:
        Spin();
        break;
    case STATE_CAMERA:
        // the camera follows the wheel down once it has slowed
        if (m_fSpeed < 2.0f && m_SpinState > 1 && m_pSupport)
        {
            TheCamera.SetCamPositionForFixedMode(GetObjectOffsetInWorld(m_pSupport, -0.306f, -0.938f, 0.423f),
                                                 CVector(0.0f, 0.0f, 0.0f));
            TheCamera.SetParametersForScriptInterpolation(0.0f, 100.0f, 6000);
            TheCamera.TakeControlNoEntity(GetObjectOffsetInWorld(m_pSupport, -0.03f, -0.052f, 0.793f), 1, 1);
            m_State++;
        }
        break;
    case STATE_WAIT_FOR_STOP:
        if (m_SpinState == 4)
        {
            m_SubState = 0;
            m_State++;
        }
        break;
    case STATE_PAYOUT:
        Payout();
        break;
    case STATE_PLAY_AGAIN:
        if (IsButtonPressed(16))
        {
            m_CrossState = -1;
            CMessages::ClearMessages(false);
            CScriptDraw::ClearHelp();
            m_State = STATE_WAITING;
            m_SubState = 0;
        }
        break;
    }

    UpdateChips();

    // triangle leaves the table while betting
    if (m_State == STATE_WAITING)
    {
        if (!m_bTriangleHeld)
        {
            if (IsButtonPressed(15))
            {
                m_bQuit = true;
                m_bTriangleHeld = true;
            }
        }
        else if (!IsButtonPressed(15))
            m_bTriangleHeld = false;
    }

    if (!IsCroupierAlive() && m_State > STATE_SETUP)
        m_bQuit = true;
}

// sit the player down: the chips, the marker, the camera
void CWheelOfFortune::StartGame()
{
    if (m_SubState == 0)
    {
        if (IsPlayerPlaying() && m_pTable)
        {
            CPlayerInfo &Player = GetPlayer();
            CTheScripts::bMiniGameInProgress = TRUE;
            CTheScripts::bDisplayNonMiniGameHelpMessages = FALSE;
            Player.MakePlayerSafe(true, 10.0f);
            GivePedTask(Player.pPed,
                        new CTaskComplexTurnToFaceEntityOrCoord(m_pObject->GetPosition(),
                                                                CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                                                                CTaskSimpleAchieveHeading::ms_fHeadingTolerance),
                        COMMAND_TASK_TURN_CHAR_TO_FACE_COORD);
            CTheScripts::UseTextCommands = 2;
            CHud::bScriptDontDisplayRadar = true;
            RequestAnimation("CASINO");
            CMessages::ClearMessages(false);

            for (int i = 0; i < WOF_NUM_BETS; i++)
            {
                const CVector Pos =
                    GetObjectOffsetInWorld(m_pTable, i == 0 ? -0.634f : BetPositions[i][0], BetPositions[i][1],
                                           WOF_CHIP_BASE_Z);
                if (CreateObject(Models[MODEL_CHIP_STACK07], Pos, &m_apChips[0][i]))
                    SetObjectHeading(m_apChips[0][i], m_fHeading);
            }
            for (int j = 1; j < WOF_NUM_CHIP_STACKS; j++)
            {
                for (int i = 0; i < WOF_NUM_BETS; i++)
                {
                    if (m_apChips[0][i] == NULL)
                        continue;
                    CreateObject(Models[ChipModels[j]],
                                 GetObjectOffsetInWorld(m_apChips[0][i], ChipOffsets[j][0], ChipOffsets[j][1], 0.0f),
                                 &m_apChips[j][i]);
                }
            }
            GlobalInt(GLOBAL_WIN_STREAK) = 0;
            CreateObject(Models[MODEL_ROULETTE_MARKER], GetObjectOffsetInWorld(m_pTable, -0.635f, 0.253f, 0.041f),
                         &m_pMarker);
        }
        m_SubState++;
    }

    if (m_SubState == 1 && HasAnimationLoaded("CASINO"))
        m_SubState++;

    if (m_SubState == 2)
        m_SubState = 99;

    if (m_SubState == 99)
    {
        m_State++;
        m_SubState = 0;
    }
}

void CWheelOfFortune::Betting()
{
    CPlayerInfo &Player = GetPlayer();
    CPad *pPad = CPad::GetPad(0);

    if (m_SubState == 0)
    {
        for (int i = 0; i < WOF_NUM_BETS; i++)
            m_aBets[i] = 0;
        m_BetTotal = 0;
        m_Selected = 0;
        m_TimerA = 0;
        m_TimerB = 0;
        CScriptDraw::PrintHelp("WOFHD01", true);

        if (m_pTable)
        {
            CVector Pos = GetObjectOffsetInWorld(m_pTable, 0.0f, -0.7f, 0.0f);
            Pos.z = GetGroundZ(Pos);
            SetPedCoordinates(Player.pPed, Pos);
            SetPedHeading(Player.pPed, m_fHeading);
            TheCamera.SetCamPositionForFixedMode(GetObjectOffsetInWorld(m_pTable, -0.773f, -0.633f, 0.988f),
                                                 CVector(0.0f, 0.0f, 0.0f));
            TheCamera.TakeControlNoEntity(GetObjectOffsetInWorld(m_pTable, -0.468f, -0.063f, 0.225f), 2, 1);
        }
        if (m_pMarker)
            m_pMarker->m_nFlags.bIsVisible = true;

        m_fSpeed = 0.0f;
        m_fAccel = 0.0f;
        m_RoundStake = 0;
        m_HeldStake = 0;
        if (IsCroupierAlive())
            CroupierSay(CGeneral::GetRandomNumberInRange(0, 2) == 0 ? 43600 : 43601);
        m_SubState++;
    }

    if (m_SubState == 1)
    {
        // move between the six bets with the d-pad or the left stick
        const int32 StickX = pPad->NewState.LeftStickX;
        const int32 StickY = pPad->NewState.LeftStickY;
        if (m_Direction != 0)
        {
            const bool bHeld = IsButtonPressed(8) || IsButtonPressed(9) || IsButtonPressed(10) ||
                               IsButtonPressed(11) || StickY > 100 || StickY < -100 || StickX > 100 ||
                               StickX < -100;
            if (!bHeld)
                m_Direction = 0;
        }
        const int PrevDirection = m_Direction;
        if (IsButtonPressed(8) || StickY < -100)
            m_Direction = 1;
        if (IsButtonPressed(9) || StickY > 100)
            m_Direction = 2;
        if (IsButtonPressed(10) || StickX < -100)
            m_Direction = 3;
        if (IsButtonPressed(11) || StickX > 100)
            m_Direction = 4;

        if (m_Direction != PrevDirection)
        {
            if (m_Direction == 4)
            {
                if (m_Selected == 0 || m_Selected == 1 || m_Selected == 3 || m_Selected == 4)
                    m_Selected += 1;
                else
                    m_Selected += -2;
                m_TimerA = 0;
            }
            if (m_Direction == 3)
            {
                if (m_Selected == 1 || m_Selected == 2 || m_Selected == 4 || m_Selected == 5)
                    m_Selected += -1;
                else
                    m_Selected += 2;
                m_TimerA = 0;
            }
            if (m_Direction == 1 || m_Direction == 2)
            {
                if (m_Selected == 0 || m_Selected == 1 || m_Selected == 2)
                    m_Selected += 3;
                else
                    m_Selected += -3;
                m_TimerA = 0;
            }
        }

        int32 &Bet = m_aBets[m_Selected];
        if (IsButtonPressed(14))
        {
            // square raises the bet
            if (m_CrossState != 1 && m_CrossState != -1)
            {
                int32 Delta;
                if (Bet >= 100000)
                    Delta = 10000;
                else if (Bet >= 10000)
                    Delta = 1000;
                else if (Bet >= 1000)
                    Delta = 100;
                else if (Bet >= 100)
                    Delta = 10;
                else if (Bet == 0)
                    Delta = m_Selected == 2 ? 5 : 2;
                else
                    Delta = 1;

                int32 Limit = Player.Score + MaxBetFromStat();
                if (Delta > Limit)
                    Delta = Limit;
                m_BetTotal = 0;
                for (int i = 0; i < WOF_NUM_BETS; i++)
                    m_BetTotal += m_aBets[i];
                Limit = m_MaxBet - m_BetTotal;
                if (Delta > Limit)
                    Delta = Limit;
                if (Delta < 0)
                    Delta *= -1;

                Bet += Delta;
                m_RoundStake += Delta;
                m_HeldStake += Delta;
                Player.Score -= Delta;

                m_CrossState++;
                if (m_CrossState > 1)
                    m_CrossState = 2;
                else
                    m_TimerA = 0;
            }
            else if (m_CrossState == 1 && m_TimerA > 500)
                m_CrossState = 2;
        }
        else if (IsButtonPressed(17))
        {
            // circle lowers it
            if (m_CircleState != 1)
            {
                int32 Delta;
                if (Bet > 100000)
                    Delta = -10000;
                else if (Bet > 10000)
                    Delta = -1000;
                else if (Bet > 1000)
                    Delta = -100;
                else if (Bet > 100)
                    Delta = -10;
                else
                    Delta = -1;

                const int32 OldBet = Bet;
                Bet += Delta;
                if (m_Selected == 2 ? Bet < 5 : Bet < 2)
                {
                    Bet = 0;
                    Delta = -OldBet;
                }

                if (Bet < 0)
                    Bet = 0;
                else
                {
                    m_RoundStake += Delta;
                    m_HeldStake += Delta;
                    Player.Score -= Delta;
                }

                m_CircleState++;
                if (m_CircleState > 1)
                    m_CircleState = 2;
                else
                    m_TimerA = 0;
            }
            else if (m_TimerA > 500)
                m_CircleState = 2;
        }
        else if (m_CircleState != 0)
            m_CircleState = 0;

        m_BetTotal = 0;
        for (int i = 0; i < WOF_NUM_BETS; i++)
            m_BetTotal += m_aBets[i];

        if (m_pMarker && m_pTable)
            SetObjectCoordinates(m_pMarker, GetObjectOffsetInWorld(m_pTable, BetPositions[m_Selected][0],
                                                                   BetPositions[m_Selected][1], 0.041f));

        DrawBetWindow();

        // cross places the bets and spins
        if (IsButtonPressed(16))
        {
            if (m_CrossState == 0)
            {
                if (m_BetTotal > 0)
                {
                    CStats::IncrementStat(WOF_STAT_MONEY_SPENT, (float)m_BetTotal);
                    CStats::DisplayScriptStatUpdateMessage(true, WOF_STAT_MONEY_SPENT, (float)m_BetTotal);
                    const float fGambled = (float)m_BetTotal * 0.001f;
                    CStats::IncrementStat(WOF_STAT_GAMBLING, fGambled);
                    CStats::DisplayScriptStatUpdateMessage(true, WOF_STAT_GAMBLING, fGambled);
                    m_TimerA = 0;
                    m_HeldStake = 0;
                    m_SubState = 99;
                }
                m_CrossState = 1;
            }
        }
        else if (m_CrossState != 0)
            m_CrossState = 0;
    }

    if (m_SubState == 99)
    {
        CScriptDraw::ClearHelp();
        m_State++;
        m_SubState = 0;
    }
}

void CWheelOfFortune::DrawBetWindow()
{
    // get_current_language: the window is wider in one language
    CScriptDraw::Window(29.0f, 220.0f, FrontEndMenuManager.m_PrefsLanguage == 3 ? 173.0f : 157.0f, 409.0f, "BJ_TITL",
                        2);

    SetTextStyle().ScriptTextColor = CRGBA(134, 155, 184, 255);
    CScriptDraw::Text(36.0f, 240.0f, "WOF_04");
    intro_text_line *pLine = &SetTextStyle();
    pLine->ScriptTextXScale = 0.625f;
    pLine->ScriptTextYScale = 2.788f;
    CScriptDraw::Text(36.0f, 260.0f, "DOLLAR", m_aBets[m_Selected]);

    SetTextStyle().ScriptTextColor = CRGBA(134, 155, 184, 255);
    CScriptDraw::Text(36.0f, 290.0f, "WOF_05");
    pLine = &SetTextStyle();
    pLine->ScriptTextXScale = 0.625f;
    pLine->ScriptTextYScale = 2.788f;
    CScriptDraw::Text(36.0f, 310.0f, "DOLLAR", m_BetTotal);

    SetTextStyle().ScriptTextColor = CRGBA(134, 155, 184, 255);
    CScriptDraw::Text(36.0f, 340.0f, "BJ_03");
    pLine = &SetTextStyle();
    pLine->ScriptTextXScale = 0.625f;
    pLine->ScriptTextYScale = 2.788f;
    CScriptDraw::Text(36.0f, 360.0f, "DOLLAR", m_MaxBet);
}

// the croupier spins the wheel
void CWheelOfFortune::Spin()
{
    if (!IsCroupierAlive())
        return;
    GivePedTask(m_pCroupier, CreatePlayAnimTask("WOF", "CASINO", 4.0f, false, false, false, false, -1, false),
                COMMAND_TASK_PLAY_ANIM);
    switch (CGeneral::GetRandomNumberInRange(0, 3))
    {
    case 0:
        CroupierSay(43608);
        break;
    case 1:
        CroupierSay(43609);
        break;
    case 2:
        CroupierSay(43610);
        break;
    }
    m_SpinState = 0;
    if (m_pTable)
    {
        TheCamera.SetCamPositionForFixedMode(GetObjectOffsetInWorld(m_pTable, -1.368f, -2.009f, 0.732f),
                                             CVector(0.0f, 0.0f, 0.0f));
        TheCamera.TakeControlNoEntity(GetObjectOffsetInWorld(m_pTable, -0.815f, -1.175f, 0.74f), 2, 1);
    }
    if (m_pMarker)
        m_pMarker->m_nFlags.bIsVisible = false;
    m_State++;
}

void CWheelOfFortune::Payout()
{
    CPlayerInfo &Player = GetPlayer();

    if (m_SubState == 0)
    {
        // the segment under the clicker and what it pays
        float f = m_fTargetAngle - WOF_HALF_SEGMENT;
        if (f < 0.0f)
            f += 360.0f;
        f /= WOF_SEGMENT;
        const int32 Segment = (int32)f + 1;
        if (Segment >= 1 && Segment <= 54)
            m_Multiplier = SegmentMultipliers[Segment - 1];

        int32 Payout = 0;
        if (m_Multiplier == 1 && m_aBets[2] > 0)
            Payout = 2 * m_aBets[2];
        if (m_Multiplier == 2 && m_aBets[4] > 0)
            Payout = 3 * m_aBets[4];
        if (m_Multiplier == 5 && m_aBets[1] > 0)
            Payout = 6 * m_aBets[1];
        if (m_Multiplier == 10 && m_aBets[3] > 0)
            Payout = 11 * m_aBets[3];
        if (m_Multiplier == 20 && m_aBets[0] > 0)
            Payout = 21 * m_aBets[0];
        if (m_Multiplier == 40 && m_aBets[5] > 0)
            Payout = 41 * m_aBets[5];

        m_TimerA = 0;
        int32 Winnings = Payout - m_RoundStake;
        Player.Score += Payout;
        if (Winnings > 0)
        {
            CStats::IncrementStat(WOF_STAT_MONEY_WON, (float)Winnings);
            CStats::DisplayScriptStatUpdateMessage(true, WOF_STAT_MONEY_WON, (float)Winnings);
        }

        StartCashWin(Winnings, 3000);
        CStats::bShowUpdateStats = FALSE;
        if (Winnings > 0)
        {
            CStats::SetNewRecordStat(WOF_STAT_BIGGEST_WIN, (float)Winnings);
            CStats::DisplayScriptStatUpdateMessage(true, WOF_STAT_BIGGEST_WIN, (float)Winnings);
            const float fRatio = (float)Winnings / (float)m_MaxBet;
            int32 &WinStreak = GlobalInt(GLOBAL_WIN_STREAK);
            WinStreak += 1;
            if (WinStreak < 3)
            {
                if (fRatio > 0.9f)
                {
                    if (IsPlayerPlaying() && IsCroupierAlive())
                    {
                        switch (CGeneral::GetRandomNumberInRange(0, 5))
                        {
                        case 0:
                            CroupierSay(43648);
                            break;
                        case 1:
                            CroupierSay(43649);
                            break;
                        case 2:
                            CroupierSay(43650);
                            break;
                        case 3:
                            Player.pPed->Say(100, 0, 1.0f, false, false, false);
                            break;
                        default:
                            SayResult();
                            break;
                        }
                    }
                }
                else if (IsCroupierAlive())
                {
                    switch (CGeneral::GetRandomNumberInRange(0, 10))
                    {
                    case 0:
                        CroupierSay(43648);
                        break;
                    case 1:
                        CroupierSay(43649);
                        break;
                    case 2:
                        CroupierSay(43650);
                        break;
                    default:
                        SayResult();
                        break;
                    }
                }
            }
            else
            {
                if (IsCroupierAlive())
                {
                    switch (CGeneral::GetRandomNumberInRange(0, 3))
                    {
                    case 0:
                        CroupierSay(43662);
                        break;
                    case 1:
                        CroupierSay(43663);
                        break;
                    case 2:
                        CroupierSay(43664);
                        break;
                    }
                }
                WinStreak = 0;
            }
        }
        else
        {
            CStats::SetNewRecordStat(WOF_STAT_BIGGEST_LOSS, (float)-Winnings);
            CStats::DisplayScriptStatUpdateMessage(true, WOF_STAT_BIGGEST_LOSS, (float)-Winnings);
            SayResult();
            GlobalInt(GLOBAL_WIN_STREAK) = 0;
        }
        CStats::bShowUpdateStats = TRUE;
        m_SubState++;
    }

    if (m_SubState == 1 && m_TimerA >= 3000)
        m_SubState++;

    if (m_SubState == 2)
    {
        CScriptDraw::PrintHelp("WOF_09", true);
        for (int i = 0; i < WOF_NUM_BETS; i++)
            m_aBets[i] = 0;
        m_TimerA = 0;
        m_SubState = 99;
    }

    if (m_SubState == 99)
    {
        m_TimerA = 0;
        m_State++;
    }
}

// each bet's chips stacked by denomination, ten at most to a stack
void CWheelOfFortune::UpdateChips()
{
    if (m_pTable == NULL)
        return;
    for (int i = 0; i < WOF_NUM_BETS; i++)
    {
        int32 Remaining = m_aBets[i];
        for (int j = 0; j < WOF_NUM_CHIP_STACKS; j++)
        {
            float f = (float)Remaining / (float)ChipValues[j];
            if (f > 10.0f)
                f = 10.0f;
            const int32 NumChips = (int32)f;
            float fHeight = (float)NumChips * 0.013f;
            if (NumChips > 0)
                fHeight += 0.03f;
            fHeight += WOF_CHIP_BASE_Z;
            Remaining -= NumChips * ChipValues[j];

            CObject *pChips = m_apChips[j][i];
            if (pChips)
            {
                CVector Pos = pChips->GetPosition();
                Pos.z = GetObjectOffsetInWorld(m_pTable, 0.0f, 0.0f, fHeight).z;
                SetObjectCoordinates(pChips, Pos);
            }
        }
    }
}

// the player leaves the table: bets not yet placed come back
void CWheelOfFortune::EndGame()
{
    CPlayerInfo &Player = GetPlayer();

    CTheScripts::bMiniGameInProgress = FALSE;
    CTheScripts::bDisplayNonMiniGameHelpMessages = TRUE;
    m_bQuit = false;
    m_State = STATE_SETUP;
    m_SubState = 0;
    if (m_HeldStake > 0)
        Player.Score += m_HeldStake;
    m_HeldStake = 0;
    if (IsCroupierAlive())
        CroupierSay(CGeneral::GetRandomNumberInRange(0, 2) == 0 ? 43653 : 43654);
    if (IsPlayerPlaying())
        Player.MakePlayerSafe(false, 10.0f);
    bCashWinActive = false;
    CTheScripts::UseTextCommands = 1;
    CHud::bScriptDontDisplayRadar = false;
    TheCamera.SetCameraDirectlyBehindForFollowPed_CamOnAString();
    TheCamera.RestoreWithJumpCut();

    for (int i = 0; i < WOF_NUM_BETS; i++)
    {
        for (int j = 0; j < WOF_NUM_CHIP_STACKS; j++)
            DeleteObject(&m_apChips[j][i]);
    }
    DeleteObject(&m_pMarker);
    if (!IsStatHelpBeingDisplayed())
        CScriptDraw::ClearHelp();
}
