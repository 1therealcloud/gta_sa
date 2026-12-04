#include <stdio.h>
#include "Blackjack.h"
#include "../ScriptDraw.h"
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
#include "../../ModelInfo/ModelInfo.h"
#include "../../Objects/Object.h"
#include "../../Peds/CivilianPed.h"
#include "../../Peds/EmergencyPed.h"
#include "../../Peds/PedGroup.h"
#include "../../Peds/PedIntelligence.h"
#include "../../Peds/PedTaskRecord.h"
#include "../../Peds/PedType.h"
#include "../../Peds/PlayerPed.h"
#include "../../Peds/population.h"
#include "../../Renderer/Streaming.h"
#include "../../Renderer/rubbish.h"
#include "../../Task/TaskBasic.h"
#include "../../Task/TaskGoTo.h"
#include "../../Task/TaskSecondary.h"
#include "../../Text/messages.h"
#include "../../Text/text.h"

// the dealer: create_char 19 with model 171
#define BLACKJACK_DEALER_PED_TYPE 19
#define BLACKJACK_DEALER_MODEL 171
#define BLACKJACK_DEALER_DECISION_MAKER 65542
#define BLACKJACK_NUM_DECKS 6
#define BLACKJACK_CARD_BACK 53
#define BLACKJACK_HAND_SIZE 8
#define BLACKJACK_NUM_CHIPS 8

#define STAT_GAMBLING_BET 35
#define STAT_GAMBLING_NET 37
#define STAT_GAMBLING_BIGGEST_WIN 38
#define STAT_GAMBLING_BIGGEST_LOSS 39
#define STAT_GAMBLING 81

// the game the active table runs: main.scm's globals $9140 to $9325, shared by every table
struct BlackjackGame
{
    int32 Card;  // $9140
    int32 Dealer[BLACKJACK_HAND_SIZE];  // $9141
    int32 Hand1[BLACKJACK_HAND_SIZE];  // $9149
    int32 Hand2[BLACKJACK_HAND_SIZE];  // $9157
    int32 CannotSplit, HasSplit, CannotDouble, Doubled1, Doubled2, Stuck1, Stuck2, Hit, DealerStuck;
    int32 Won1, Won2, DealerWinsByDefault;
    // the hands' totals with an ace as 11, and as 1 while that differs ($9179 to $9184)
    int32 Total1, Soft1, Total2, Soft2, DealerTotal, DealerSoft;
    int32 DealerAce, Ace1, Ace2;
    // 1 for a natural on one hand; 2, 3 or 4 for the first, second or both split hands
    int32 PlayerBlackjack;
    int32 DealerBlackjack;
    int32 LastBet, Bet1, Bet2, HalfBet, Refund, Stake, Payout;
    // $9205, the bet the next round starts from
    int32 RememberedBet;
    // $9206, the dealer spoke over a stat help
    int32 StatHelpSpoken;
    // $9325
    int32 WinStreak;
};

static BlackjackGame Game;
// $9217, the table whose brain runs the game
static CBlackjack *pActiveTable;
// $9207
static int32 NumTables;
// $9208 to $9215
static CObject *pChips[BLACKJACK_NUM_CHIPS];
static int32 ChipModels[BLACKJACK_NUM_CHIPS] = {-1, -1, -1, -1, -1, -1, -1, -1};

// the screen layout, set as the game starts
static float CardWidth, CardHeight, CardGap;
static float Hand1X[BLACKJACK_HAND_SIZE], Hand1Y[BLACKJACK_HAND_SIZE];
static float SplitX[BLACKJACK_HAND_SIZE], SplitY[BLACKJACK_HAND_SIZE];
static float Hand2X[BLACKJACK_HAND_SIZE], Hand2Y[BLACKJACK_HAND_SIZE];
static float DealerX[BLACKJACK_HAND_SIZE], DealerY[BLACKJACK_HAND_SIZE];
static float TextX[27], TextY[27];

static const float ChipZ = -0.14f;
static const float ChipX[BLACKJACK_NUM_CHIPS] = {0.0f, 0.045f, -0.05f, -0.01f, 0.06f, 0.02f, -0.07f, 0.065f};
static const float ChipY[BLACKJACK_NUM_CHIPS] = {-0.885f, -0.935f, -0.93f, -0.98f, -0.995f, -1.075f, -1.03f, -1.05f};
static const int32 ChipValues[BLACKJACK_NUM_CHIPS] = {1, 5, 10, 50, 100, 200, 500, 1000};

// shuffle_card_decks
static void ShuffleCardDecks(int NumDecks)
{
    static Int16 CardStackAddresses[NUM_CARDS_IN_STACK];
    for (int i = 0; i < NUM_CARDS_IN_STACK; i++)
        CTheScripts::CardStack[i] = 0;
    for (int i = 0; i < NUM_CARDS_IN_STACK; i++)
        CardStackAddresses[i] = i;
    Int16 SpacesAvailable = NumDecks * NUM_CARDS_IN_DECK;
    for (int i = 1; i < NUM_CARDS_IN_DECK + 1; i++)
    {
        for (int n = 0; n < NumDecks; n++)
        {
            const int Index = CGeneral::GetRandomNumberInRange(0, SpacesAvailable);
            CTheScripts::CardStack[CardStackAddresses[Index]] = i;
            for (int j = Index; j < SpacesAvailable; j++)
            {
                if (j > NUM_CARDS_IN_STACK - 2)
                    CardStackAddresses[j] = 0;
                else
                    CardStackAddresses[j] = CardStackAddresses[j + 1];
            }
            SpacesAvailable--;
        }
    }
    CTheScripts::CardStackPosition = 0;
}

// fetch_next_card
static int32 FetchNextCard()
{
    if (CTheScripts::CardStack[CTheScripts::CardStackPosition] == 0)
        CTheScripts::CardStackPosition = 0;
    const int32 Card = CTheScripts::CardStack[CTheScripts::CardStackPosition];
    CTheScripts::CardStackPosition++;
    if (CTheScripts::CardStackPosition == NUM_CARDS_IN_STACK)
        CTheScripts::CardStackPosition = 0;
    return Card;
}

// the card's rank, 1 to 13
static int32 CardRank(int32 Card)
{
    return Card >= 1 && Card <= 52 ? (Card - 1) % 13 + 1 : 0;
}

static int32 CardValue(int32 Card)
{
    const int32 Rank = CardRank(Card);
    return Rank > 10 ? 10 : Rank;
}

static int Rand(int Min, int Max)
{
    return CGeneral::GetRandomNumberInRange(Min, Max);
}

// is_button_pressed 0
static bool IsButtonPressed(int Button)
{
    CPad *pPad = CPad::GetPad(0);
    int32 State = 0;
    switch (Button)
    {
    case 7:
        State = pPad->GetRightShoulder2();
        break;
    case 14:
        State = pPad->GetButtonSquare();
        break;
    case 15:
        State = pPad->GetButtonTriangle();
        break;
    case 16:
        State = pPad->GetButtonCross();
        break;
    case 17:
        State = pPad->GetButtonCircle();
        break;
    }
    return State && !pPad->JustOutOfFrontEnd;
}

// is_this_help_message_being_displayed
static bool IsThisHelpShown(const char *pKey)
{
    if (!CHud::HelpMessageShown())
        return false;
    char TestMessage[400];
    CMessages::GxtStringCopy(TestMessage, TheText.Get(pKey), 400);
    CMessages::InsertPlayerControlKeysInString(TestMessage);
    return CMessages::GxtStringCompare(TestMessage, CHud::m_HelpMessageToPrint,
                                       CMessages::GetGxtStringLength(TestMessage)) != FALSE;
}

// a gambling stat's help is up
static bool IsStatHelpShown()
{
    return IsThisHelpShown("SGPUNT") || IsThisHelpShown("SGGAMB") || IsThisHelpShown("SGPROF") ||
           IsThisHelpShown("SGHIRO");
}

static bool IsMessageShown()
{
    return CMessages::BriefMessages[0].pMessage != NULL;
}

static bool IsPedDead(CPed *pPed)
{
    return pPed->GetPedState() == PED_DEAD || pPed->GetPedState() == PED_DIE ||
           pPed->GetPedState() == PED_DIE_BY_STEALTH;
}

static bool IsCharOnFootInBox(CPed *pPed, const CVector &Pos, float x, float y, float z)
{
    // locate_char_on_foot_3d without a sphere
    const CVector &CharPos = pPed->GetPosition();
    if (pPed->m_nPedFlags.bInVehicle)
        return false;
    return CharPos.x >= Pos.x - x && CharPos.x <= Pos.x + x && CharPos.y >= Pos.y - y && CharPos.y <= Pos.y + y &&
           CharPos.z >= Pos.z - z && CharPos.z <= Pos.z + z;
}

static bool IsCharOnFoot(CPed *pPed)
{
    return !pPed->m_nPedFlags.bInVehicle &&
           !pPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_PASSENGER) &&
           !pPed->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_ENTER_CAR_AS_DRIVER);
}

// set_char_coordinates for a ped on foot
static void SetCharCoordinates(CPed *pPed, CVector Pos)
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

// set_char_heading
static void SetCharHeading(CPed *pPed, float fHeading)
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

// get_ground_z_for_3d_coord
static float GetGroundZ(const CVector &Pos)
{
    bool bFound;
    return CWorld::FindGroundZFor3DCoord(Pos.x, Pos.y, Pos.z, &bFound, NULL);
}

// create_object_no_offset from a brain
static CObject *CreateObjectNoOffset(int32 ModelIndex, const CVector &Pos)
{
    if (ModelIndex < 0)
        return NULL;
    CBaseModelInfo *pModel = CModelInfo::GetModelInfo(ModelIndex);
    pModel->SetAlpha(255);
    CObject *pObject = CObject::Create(ModelIndex, false);
    if (pObject == NULL)
        return NULL;
    pObject->ObjectCreatedBy = MISSION_BRAIN_OBJECT;
    pObject->SetPosition(Pos.x, Pos.y, Pos.z);
    pObject->SetOrientation(0.0f, 0.0f, 0.0f);
    pObject->UpdateRwMatrix();
    pObject->UpdateRwFrame();
    if (pModel->AsLodAtomicModelInfoPtr())
        pObject->SetupBigBuilding();
    CTheScripts::ClearSpaceForMissionEntity(Pos, pObject);
    CWorld::Add(pObject);
    return pObject;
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

static void DeleteChips()
{
    for (int i = 0; i < BLACKJACK_NUM_CHIPS; i++)
    {
        CObject *pChip = pChips[i];
        if (pChip == NULL)
            continue;
        CLEAR_REFERENCE(pChips[i]);
        pChips[i] = NULL;
        CWorld::Remove(pChip);
        CWorld::RemoveReferencesToDeletedObject(pChip);
        delete pChip;
    }
}

// the credit the casino gives on top of the player's money, by the gambling stat
static int32 GetCreditLimit()
{
    const float fGambling = CStats::GetStatValue(STAT_GAMBLING);
    if (1.0f > fGambling)
        return 100;
    if (10.0f > fGambling)
        return 1000;
    if (100.0f > fGambling)
        return 10000;
    if (1000.0f > fGambling)
        return 100000;
    return 1000000;
}

static void IncrementIntStat(UInt16 Stat, int32 Amount)
{
    CStats::IncrementStat(Stat, (float)Amount);
    CStats::DisplayScriptStatUpdateMessage(true, Stat, (float)Amount);
}

// a bet's stats and money: the stake goes from the player
static void PayStake(int32 Amount)
{
    IncrementIntStat(STAT_GAMBLING_BET, Amount);
    const float fAmount = (float)Amount * 0.001f;
    CStats::IncrementStat(STAT_GAMBLING, fAmount);
    CStats::DisplayScriptStatUpdateMessage(true, STAT_GAMBLING, fAmount);
    CWorld::Players[0].Score -= Amount;
}

static void SetRectBeforeFade(bool bBeforeFade)
{
    if (CTheScripts::NumberOfIntroRectanglesThisFrame < NUM_INTRO_RECTANGLES)
        CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].ScriptRectBeforeFade = bBeforeFade;
}

// the script's text style, then its colour for a label or its scale for a number
static intro_text_line &BaseTextStyle()
{
    intro_text_line &Line = CScriptDraw::TextStyle();
    Line.ScriptTextColor = CRGBA(180, 180, 180, 255);
    Line.ScriptTextXScale = 0.471f;
    Line.ScriptTextYScale = 2.508f;
    Line.ScriptTextRightJustify = FALSE;
    Line.ScriptTextJustify = FALSE;
    Line.ScriptTextCentre = FALSE;
    Line.ScriptTextWrapX = 640.0f;
    Line.ScriptTextProportional = TRUE;
    Line.ScriptTextBackgrnd = FALSE;
    return Line;
}

static void LabelText(int Index, const char *pKey)
{
    BaseTextStyle().ScriptTextColor = CRGBA(134, 155, 184, 255);
    CScriptDraw::Text(TextX[Index], TextY[Index], pKey);
}

static void NumberTextStyle()
{
    intro_text_line &Line = BaseTextStyle();
    Line.ScriptTextXScale = 0.625f;
    Line.ScriptTextYScale = 2.788f;
}

// a hand's total, bust, or both totals while an ace can be 1 or 11
static void HandTotalText(int Index, int32 Total, int32 Soft)
{
    if (Soft == 0)
    {
        if (Total > 21)
            CScriptDraw::Text(TextX[Index], TextY[Index], "BJ_BUST");
        else
            CScriptDraw::Text(TextX[Index], TextY[Index], "BJ_0", Total);
    }
    else
        CScriptDraw::Text(TextX[Index + 1], TextY[Index + 1], "BJ_OR2", Total, Soft);
}

static void AddCardToTotal(int32 Card, int32 &Total, int32 &Soft, int32 &Ace)
{
    if (Card == 0)
        return;
    const int32 Value = CardValue(Card);
    if (Value == 1)
    {
        if (Ace == 0)
        {
            Total += 11;
            Ace = 1;
        }
        else
            Total += 1;
        Soft += 1;
    }
    else
    {
        Total += Value;
        Soft += Value;
    }
}

static void SettleTotal(int32 &Total, int32 &Soft)
{
    if (Total > Soft)
    {
        if (Total > 21)
        {
            Total = Soft;
            Soft = 0;
        }
        if (Total == 21)
            Soft = 0;
    }
    else
        Soft = 0;
}

static void ComputeTotals()
{
    Game.DealerTotal = Game.DealerSoft = 0;
    Game.Total1 = Game.Soft1 = 0;
    Game.Total2 = Game.Soft2 = 0;
    Game.DealerAce = Game.Ace1 = Game.Ace2 = 0;
    for (int i = 0; i < BLACKJACK_HAND_SIZE; i++)
    {
        AddCardToTotal(Game.Dealer[i], Game.DealerTotal, Game.DealerSoft, Game.DealerAce);
        AddCardToTotal(Game.Hand1[i], Game.Total1, Game.Soft1, Game.Ace1);
        AddCardToTotal(Game.Hand2[i], Game.Total2, Game.Soft2, Game.Ace2);
    }
    SettleTotal(Game.DealerTotal, Game.DealerSoft);
    SettleTotal(Game.Total1, Game.Soft1);
    SettleTotal(Game.Total2, Game.Soft2);
}

static void PutCardInHand(int32 *pHand, int32 Card, int &Step)
{
    for (int i = 0; i < BLACKJACK_HAND_SIZE; i++)
    {
        if (pHand[i] == 0)
        {
            pHand[i] = Card;
            Step = 99;
            return;
        }
    }
}

static void SetUpLayout()
{
    CardWidth = 51.0f;
    CardHeight = 64.0f;
    CardGap = 6.0f;
    Hand1X[0] = 233.0f;
    Hand1Y[0] = 381.0f;
    DealerX[0] = 226.0f;
    DealerY[0] = 60.0f;

    static const float BaseX[27] = {29.0f, 157.0f, 36.0f, 36.0f, 36.0f, 36.0f, 36.0f,  36.0f,  29.0f,
                                    157.0f, 36.0f,  36.0f, 36.0f, 40.0f, 40.0f, 36.0f, 40.0f,  40.0f,
                                    40.0f,  40.0f,  40.0f, 40.0f, 209.0f, 209.0f, 1.0f, 320.0f, 320.0f};
    static const float BaseY[27] = {220.0f, 409.0f, 240.0f, 260.0f, 290.0f, 310.0f, 340.0f, 360.0f, 220.0f,
                                    409.0f, 240.0f, 260.0f, 290.0f, 310.0f, 310.0f, 340.0f, 360.0f, 360.0f,
                                    360.0f, 360.0f, 382.0f, 382.0f, 293.0f, 361.0f, 4.0f,   197.0f, 233.0f};
    for (int i = 0; i < 27; i++)
    {
        TextX[i] = BaseX[i];
        TextY[i] = BaseY[i];
    }
    // the windows widen for the longer languages
    switch (FrontEndMenuManager.m_PrefsLanguage)
    {
    case 3:
        TextX[1] = 173.98f;
        break;
    }
    switch (FrontEndMenuManager.m_PrefsLanguage)
    {
    case 1:
        TextX[9] = 177.0f;
        break;
    case 2:
    case 3:
    case 4:
        TextX[9] = 169.0f;
        break;
    }

    Hand2X[0] = Hand1X[0];
    Hand2Y[0] = Hand1Y[0];
    SplitX[0] = Hand1X[0];
    SplitY[0] = Hand1Y[0] - CardHeight - CardGap;
    for (int i = 0; i < BLACKJACK_HAND_SIZE; i++)
    {
        // the sixth card on lies on the fifth
        if (i < 5)
        {
            const float Offset = (float)i * (CardWidth + CardGap);
            Hand1X[i] = Hand1X[0] + Offset;
            Hand1Y[i] = Hand1Y[0];
            SplitX[i] = SplitX[0] + Offset;
            SplitY[i] = SplitY[0];
            Hand2X[i] = Hand2X[0] + Offset;
            Hand2Y[i] = Hand2Y[0];
            DealerX[i] = DealerX[0] + Offset;
            DealerY[i] = DealerY[0];
        }
        else
        {
            Hand1X[i] = Hand1X[4];
            Hand1Y[i] = Hand1Y[4];
            SplitX[i] = SplitX[4];
            SplitY[i] = SplitY[4];
            Hand2X[i] = Hand2X[4];
            Hand2Y[i] = Hand2Y[4];
            DealerX[i] = DealerX[4];
            DealerY[i] = DealerY[4];
        }
    }
}

void CBlackjack::Register()
{
    // main.scm's 0929: 100%, range 70
    CBrains::RegisterObjectBrain("BLCK_JACK", Create, 70.0f, 100);

    static const char *const ChipNames[BLACKJACK_NUM_CHIPS] = {"CHIP_STACK07", "CHIP_STACK08", "CHIP_STACK09",
                                                               "CHIP_STACK10", "CHIP_STACK11", "CHIP_STACK12",
                                                               "CHIP_STACK13", "CHIP_STACK14"};
    for (int i = 0; i < BLACKJACK_NUM_CHIPS; i++)
        CModelInfo::GetModelInfo(ChipNames[i], &ChipModels[i]);
}

CObjectBrain *CBlackjack::Create(CObject *pObject)
{
    return new CBlackjack(pObject);
}

CBlackjack::CBlackjack(CObject *pObject)
    : CObjectBrain(pObject), m_pDealer(NULL), m_Stage(0), m_SubStage(0), m_Step(0), m_bQuit(false), m_HelpState(0),
      m_TriangleState(0), m_CrossState(0), m_SquareState(0), m_CircleState(0), m_DealerModel(BLACKJACK_DEALER_MODEL),
      m_bDealerModelRequested(false), m_bTableModelRequested(false), m_MaxBet(-99), m_MinBet(0), m_Timer(0),
      m_bMiniGame(false)
{
}

CBlackjack::~CBlackjack()
{
    CleanUp();
}

// the script's cleanup as it terminates
void CBlackjack::CleanUp()
{
    // the script can't end mid game; a brain can, at a shutdown
    if (pActiveTable == this)
    {
        EndGame();
        pActiveTable = NULL;
    }
    if (m_pObject)
        m_pObject->m_nObjectFlags.bEnableDisabledAttractors = false;
    if (m_pDealer)
    {
        CTheScripts::CleanUpThisPed(m_pDealer);
        CLEAR_REFERENCE(m_pDealer);
        m_pDealer = NULL;
    }
    RemoveAnimation("CASINO");
    NumTables--;
    m_Stage = 0;

    // the script's models go with it
    if (m_bDealerModelRequested)
        CStreaming::SetMissionDoesntRequireModel(m_DealerModel);
    if (m_bTableModelRequested && m_pObject)
        CStreaming::SetMissionDoesntRequireModel(m_pObject->GetModelIndex());
    m_bDealerModelRequested = false;
    m_bTableModelRequested = false;
}

bool CBlackjack::IsDealerDead() const
{
    return m_pDealer == NULL || IsPedDead(m_pDealer);
}

void CBlackjack::DealerSay(int Phrase)
{
    m_pDealer->SayScript(Phrase, true, true, false);
}

void CBlackjack::DealerFacialTalk(int Time)
{
    ((CTaskComplexFacial *)m_pDealer->GetPedIntelligence()->GetTaskSecondaryFacialComplex())
        ->SetRequest(CTaskSimpleFacial::FACIAL_TALKING, Time, -1, 0);
}

// print_help_forever: this brain is the mini game while it runs the game
void CBlackjack::PrintHelpForever(const char *pKey)
{
    char *pString = TheText.Get(pKey);
    if (CTheScripts::bDisplayNonMiniGameHelpMessages || m_bMiniGame || !CTheScripts::bMiniGameInProgress)
    {
        CHud::SetHelpMessage(pString, false, true, false);
        if (CTheScripts::bAddNextMessageToPreviousBriefs)
            CMessages::AddToPreviousBriefArray(pString, -1, -1, -1, -1, -1, -1, NULL);
    }
    CTheScripts::bAddNextMessageToPreviousBriefs = true;
}

void CBlackjack::PlayerCash(int32 &Cash) const
{
    Cash = CWorld::Players[0].Score + GetCreditLimit();
}

void CBlackjack::SayNoMoney()
{
    if (!IsDealerDead())
        DealerSay(5823 + Rand(0, 3));
}

void CBlackjack::ClearHelpUnlessStats()
{
    if (!IsStatHelpShown())
        CScriptDraw::ClearHelp();
}

bool CBlackjack::Process()
{
    m_Timer += CTimer::GetTimeElapsedInMillisecondsNonClipped();

    // the script's $1249 (an interior switch) and $9470 are never set natively, so they read as 0
    CPlayerInfo &Player = CWorld::Players[0];
    const bool bPlaying = Player.PlayerState == CPlayerInfo::PLAYERSTATE_PLAYING && Player.pPed != NULL;

    if (pActiveTable == NULL)
    {
        if (!bPlaying)
            return false;
        ProcessIdle();
    }
    else if (pActiveTable == this && bPlaying)
    {
        if (!m_bQuit)
            ProcessGame();
        else
        {
            EndGame();
            pActiveTable = NULL;
        }
    }
    return true;
}

// stages 0 and 1 while no table runs the game: the dealer waits for the player
void CBlackjack::ProcessIdle()
{
    CPlayerInfo &Player = CWorld::Players[0];
    CPed *pPlayerPed = Player.pPed;

    if (m_Stage == 0)
    {
        if (m_SubStage == 0)
        {
            // the script picks between two dealer models, both 171
            Rand(0, 2);
            if (!CStreaming::HasModelLoaded(m_DealerModel))
            {
                CStreaming::RequestModel(m_DealerModel, STRFLAG_MISSION_REQUIRED | STRFLAG_FORCE_LOAD);
                m_bDealerModelRequested = true;
            }
            if (!HasAnimationLoaded("CASINO"))
                RequestAnimation("CASINO");

            if (m_MaxBet == -99)
            {
                static const int32 MaxBets[5] = {100, 1000, 10000, 100000, 1000000};
                static const int32 MinBets[5] = {1, 10, 100, 1000, 10000};
                int Tier;
                if (NumTables == 0)
                {
                    // the first table goes by the player's gambling
                    const float fGambling = CStats::GetStatValue(STAT_GAMBLING);
                    if (1.0f > fGambling)
                        Tier = 0;
                    else if (10.0f > fGambling)
                        Tier = 1;
                    else if (100.0f > fGambling)
                        Tier = 2;
                    else if (1000.0f > fGambling)
                        Tier = 3;
                    else
                        Tier = 4;
                    NumTables++;
                }
                else
                    Tier = Rand(0, 5);
                m_MaxBet = MaxBets[Tier];
                m_MinBet = MinBets[Tier];
            }
            m_SubStage++;
        }

        if (m_SubStage == 1)
        {
            if (CStreaming::HasModelLoaded(m_DealerModel) && HasAnimationLoaded("CASINO"))
                m_SubStage++;
        }

        if (m_SubStage == 2)
        {
            if (m_pDealer == NULL)
            {
                CVector Pos = GetOffsetInWorld(0.0f, 0.4f, 0.0f);
                Pos.z = GetGroundZ(Pos);

                // create_char
                CPed *pPed;
                if (BLACKJACK_DEALER_PED_TYPE == PEDTYPE_MEDIC || BLACKJACK_DEALER_PED_TYPE == PEDTYPE_FIRE)
                    pPed = new CEmergencyPed(BLACKJACK_DEALER_PED_TYPE, m_DealerModel);
                else
                    pPed = new CCivilianPed((ePedType)BLACKJACK_DEALER_PED_TYPE, m_DealerModel);
                pPed->GetPedIntelligence()->AddTaskDefault(
                    new CTaskSimpleStandStill(SCRIPT_STAND_STILL_FOREVER, true, false, 8.0f), false);
                pPed->SetCharCreatedBy(MISSION_CHAR);
                pPed->m_nPedFlags.bAllowMedicsToReviveMe = false;
                if (Pos.z <= SCRIPT_FIND_GROUND_Z)
                    Pos.z = CWorld::FindGroundZForCoord(Pos.x, Pos.y);
                Pos.z += 1.0f;
                pPed->SetPosition(Pos);
                pPed->SetOrientation(0.0f, 0.0f, 0.0f);
                CTheScripts::ClearSpaceForMissionEntity(Pos, pPed);
                CWorld::Add(pPed);
                CPopulation::ms_nTotalMissionPeds++;
                m_pDealer = pPed;
                REGISTER_REFERENCE(m_pDealer, (CEntity **)&m_pDealer);

                // set_char_proofs 1 1 1 1 1
                pPed->m_nPhysicalFlags.bNotDamagedByBullets = true;
                pPed->m_nPhysicalFlags.bNotDamagedByFlames = true;
                pPed->m_nPhysicalFlags.bIgnoresExplosions = true;
                pPed->m_nPhysicalFlags.bNotDamagedByCollisions = true;
                pPed->m_nPhysicalFlags.bNotDamagedByMelee = true;

                pPed->GetPedIntelligence()->SetPedDecisionMakerType(
                    CTheScripts::GetActualScriptThingIndex(BLACKJACK_DEALER_DECISION_MAKER, SCRIPT_THING_DECISION_MAKER));
                SetCharHeading(pPed, GetHeading() + 180.0f);

                if (m_bDealerModelRequested)
                    CStreaming::SetMissionDoesntRequireModel(m_DealerModel);
                m_bDealerModelRequested = false;
                m_pObject->m_nObjectFlags.bEnableDisabledAttractors = true;
            }
            m_Stage++;
            m_SubStage = 0;
        }
    }

    if (m_Stage != 1 || IsDealerDead())
        return;

    if (IsCharOnFootInBox(m_pDealer, GetOffsetInWorld(0.0f, 0.4f, 0.0f), 0.4f, 0.4f, 2.0f) &&
        IsCharOnFootInBox(pPlayerPed, GetOffsetInWorld(0.0f, -1.5f, 0.0f), 0.5f, 0.5f, 2.0f))
    {
        if (!IsCharOnFoot(pPlayerPed))
            return;

        if (m_TriangleState == 0)
        {
            if (IsButtonPressed(15))
            {
                int32 Cash;
                PlayerCash(Cash);
                if (Cash > m_MinBet)
                {
                    // the high tables want a gambler
                    const float fGambling = CStats::GetStatValue(STAT_GAMBLING);
                    float fNeeded = 0.0f;
                    switch (m_MaxBet)
                    {
                    case 1000000:
                        fNeeded = 1000.0f;
                        break;
                    case 100000:
                        fNeeded = 100.0f;
                        break;
                    case 10000:
                        fNeeded = 10.0f;
                        break;
                    case 1000:
                        fNeeded = 1.0f;
                        break;
                    }
                    const bool bTooLow = fNeeded > fGambling;
                    if (bTooLow)
                        CScriptDraw::PrintNow("GAMBSTA", 5000, 1);

                    if (!bTooLow)
                    {
                        if (m_HelpState == 1)
                        {
                            CMessages::ClearMessages(false);
                            CScriptDraw::ClearHelp();
                            m_HelpState = 0;
                        }
                        m_Stage = 0;
                        m_SubStage = 0;
                        pActiveTable = this;
                        Game.RememberedBet = 0;
                        m_TriangleState = 1;
                    }
                    else if (!IsDealerDead())
                    {
                        DealerSay(Rand(0, 2) == 0 ? 5850 : 5851);
                        DealerFacialTalk(2000);
                    }
                }
                else
                {
                    CScriptDraw::PrintNow("BJ_2", 5000, 1);
                    SayNoMoney();
                }
            }
            else if (m_HelpState != 1 && !IsStatHelpShown())
            {
                textBoxWidth = 200.0f;
                switch (m_MaxBet)
                {
                case 100:
                    PrintHelpForever("BJ_1A");
                    break;
                case 1000:
                    PrintHelpForever("BJ_1B");
                    break;
                case 10000:
                    PrintHelpForever("BJ_1C");
                    break;
                case 100000:
                    PrintHelpForever("BJ_1D");
                    break;
                case 1000000:
                    PrintHelpForever("BJ_1E");
                    break;
                }
                m_HelpState = 1;
            }
        }
        else if (!IsButtonPressed(15))
            m_TriangleState = 0;
    }
    else if (m_HelpState == 1)
    {
        CMessages::ClearThisPrint(TheText.Get("BJ_2"));
        CMessages::ClearThisPrint(TheText.Get("GAMBSTA"));
        CScriptDraw::ClearHelp();
        m_HelpState = 0;
    }
}

// the game, while this table runs it
void CBlackjack::ProcessGame()
{
    CPlayerInfo &Player = CWorld::Players[0];

    if (IsStatHelpShown())
    {
        if (Game.StatHelpSpoken != 1)
        {
            if (!IsDealerDead())
                DealerSay(5820 + Rand(0, 3));
            Game.StatHelpSpoken = 1;
            m_Timer = 0;
        }

        // a press clears the stat help
        if (m_CrossState == 0)
        {
            if (IsButtonPressed(16))
            {
                CScriptDraw::ClearHelp();
                m_CrossState = 1;
            }
        }
        else if (!IsButtonPressed(16))
            m_CrossState = 0;

        if (m_CircleState == 0)
        {
            if (IsButtonPressed(17))
            {
                CScriptDraw::ClearHelp();
                m_CircleState = 1;
            }
        }
        else if (!IsButtonPressed(17))
            m_CircleState = 0;

        if (m_SquareState == 0)
        {
            if (IsButtonPressed(14))
            {
                CScriptDraw::ClearHelp();
                m_SquareState = 1;
            }
        }
        else if (!IsButtonPressed(14))
            m_SquareState = 0;
    }
    else if (Game.StatHelpSpoken != 0)
        Game.StatHelpSpoken = 0;

    switch (m_Stage)
    {
    case 0:
        StageSetUp();
        break;
    case 1:
        StageBet();
        break;
    case 2:
        StageDeal();
        break;
    case 3:
        StageCheckBlackjack();
        break;
    case 4:
        StagePlay();
        break;
    case 5:
        StageDealer();
        break;
    case 6:
        StageResult();
        break;
    }

    // triangle quits, but not while the cards are dealt; an unplaced bet comes back
    if (m_TriangleState == 0)
    {
        if (IsButtonPressed(15) && m_Stage != 2)
        {
            if (!IsDealerDead())
                DealerSay(Rand(0, 2) == 0 ? 5852 : 5853);
            m_bQuit = true;
            m_TriangleState = 1;
            if (Game.Refund != 0)
                Player.Score += Game.Refund;
            Game.LastBet = 0;
        }
    }
    else if (!IsButtonPressed(15))
        m_TriangleState = 0;

    if (IsDealerDead())
        m_bQuit = true;
}

// the script's end of the game
void CBlackjack::EndGame()
{
    CPlayerInfo &Player = CWorld::Players[0];

    CTheScripts::bMiniGameInProgress = FALSE;
    CTheScripts::bDisplayNonMiniGameHelpMessages = TRUE;
    m_bMiniGame = false;
    m_Stage = 0;
    m_SubStage = 0;
    m_Step = 0;
    m_bQuit = false;
    ClearHelpUnlessStats();
    TheCamera.Restore();
    DeleteChips();
    if (!IsDealerDead())
    {
        CTaskSimpleSetStayInSamePlace Task(true);
        Task.ProcessPed(m_pDealer);
    }
    if (Player.pPed)
        Player.MakePlayerSafe(false, 10.0f);
    TheCamera.RestoreWithJumpCut();
    RemoveAnimation("CASINO");
    CScriptDraw::RemoveTextureDictionary();
    CTheScripts::UseTextCommands = 1;
    CHud::bScriptDontDisplayRadar = false;
    CRubbish::SetVisibility(true);
    textBoxWidth = 200.0f;
}

// task_play_anim DEALONE and fetch_next_card
void CBlackjack::FetchCard()
{
    Game.Card = FetchNextCard();
    if (!IsDealerDead())
        GivePedTask(m_pDealer, CreatePlayAnimTask("DEALONE", "CASINO", 6.0f, false, false, false, false, 500, false),
                    COMMAND_TASK_PLAY_ANIM);
}

bool CBlackjack::HasDealerDealt() const
{
    return !IsDealerDead() &&
           GetPedTaskStatus(m_pDealer, COMMAND_TASK_PLAY_ANIM) == CPedScriptedTaskRecordData::MAX_NUM_STAGES;
}

// the dealer calls the player's hand
void CBlackjack::AnnounceHand()
{
    ComputeTotals();
    if (IsDealerDead())
        return;

    int32 Total, Soft;
    if (Game.HasSplit == 0 || Game.Stuck1 == 0)
    {
        Total = Game.Total1;
        Soft = Game.Soft1;
    }
    else
    {
        Total = Game.Total2;
        Soft = Game.Soft2;
    }

    if (Soft == 0)
    {
        if (Total >= 4 && Total <= 9)
            DealerSay(5841 + Total - 4);
        else if (Total >= 10 && Total <= 21)
            DealerSay(5829 + Total - 10);
        else
            DealerSay(Rand(0, 2) == 0 ? 5813 : 5814);
        DealerFacialTalk(1500);
    }
    else
    {
        if (Total >= 12 && Total <= 19)
            DealerSay(5801 + Total - 12);
        else if (Total == 20)
            DealerSay(5800);
        else if (Total == 21)
            DealerSay(65535);
        else
            DealerSay(Rand(0, 2) == 0 ? 5813 : 5814);
        DealerFacialTalk(3000);
    }
}

// the stake's chip stacks grow from the smallest chip up, ten chips a stack at most
void CBlackjack::UpdateChips()
{
    int32 Remaining = Game.Stake;
    for (int i = 0; i < BLACKJACK_NUM_CHIPS; i++)
    {
        float fCount = (float)Remaining / (float)ChipValues[i];
        if (fCount > 10.0f)
            fCount = 10.0f;
        const int32 Count = (int32)fCount;
        const float fZ = ChipZ + (float)Count * 0.013f;
        Remaining -= Count * ChipValues[i];
        if (pChips[i])
        {
            CVector Pos = pChips[i]->GetPosition();
            Pos.z = GetOffsetInWorld(0.0f, 0.0f, fZ).z;
            pChips[i]->Teleport(Pos, false);
            CTheScripts::ClearSpaceForMissionEntity(Pos, pChips[i]);
        }
    }
}

void CBlackjack::DrawBetWindow()
{
    SetRectBeforeFade(false);
    CScriptDraw::Window(TextX[0], TextY[0], TextX[1], TextY[1], "BJ_TITL", 2);
    LabelText(2, "BJ_01");
    NumberTextStyle();
    CScriptDraw::Text(TextX[3], TextY[3], "DOLLAR", Game.Stake);
    LabelText(4, "BJ_02");
    NumberTextStyle();
    CScriptDraw::Text(TextX[5], TextY[5], "DOLLAR", m_MinBet);
    LabelText(6, "BJ_03");
    NumberTextStyle();
    CScriptDraw::Text(TextX[7], TextY[7], "DOLLAR", m_MaxBet);
}

void CBlackjack::DrawGameWindow()
{
    SetRectBeforeFade(false);
    CScriptDraw::Window(TextX[8], TextY[8], TextX[9], TextY[9], "BJ_TITL", 2);
    LabelText(10, "BJ_01");
    NumberTextStyle();
    CScriptDraw::Text(TextX[11], TextY[11], "DOLLAR", Game.Stake);
    LabelText(12, "BJ_04");
    NumberTextStyle();
    // the dealer's total shows once he plays
    if (m_Stage > 4)
        HandTotalText(13, Game.DealerTotal, Game.DealerSoft);
    else
        CScriptDraw::Text(TextX[13], TextY[13], "BJ_HIDE");
    LabelText(15, "BJ_05");
    if (Game.Total2 == 0)
    {
        NumberTextStyle();
        HandTotalText(16, Game.Total1, Game.Soft1);
    }
    else
    {
        NumberTextStyle();
        HandTotalText(18, Game.Total1, Game.Soft1);
        NumberTextStyle();
        HandTotalText(20, Game.Total2, Game.Soft2);
    }
}

void CBlackjack::DrawCards()
{
    if (IsMessageShown())
        return;

    const float HalfW = CardWidth / 2.0f;
    const float HalfH = CardHeight / 2.0f;
    const CRGBA CardColour(128, 128, 128, 255);

    SetRectBeforeFade(true);
    if (Game.HasSplit == 0)
        CScriptDraw::Window(Hand1X[0] - HalfW - CardGap, Hand1Y[0] - HalfH - CardGap, Hand1X[4] + HalfW + CardGap,
                            Hand1Y[4] + HalfH + CardGap, "DUMMY", 0);
    else
        CScriptDraw::Window(SplitX[0] - HalfW - CardGap, SplitY[0] - HalfH - CardGap, Hand2X[4] + HalfW + CardGap,
                            Hand2Y[4] + HalfH + CardGap, "DUMMY", 0);

    const bool bStatHelp = IsStatHelpShown();
    if (!bStatHelp)
    {
        SetRectBeforeFade(true);
        CScriptDraw::Window(DealerX[0] - HalfW - CardGap, DealerY[0] - HalfH - CardGap, DealerX[4] + HalfW + CardGap,
                            DealerY[4] + HalfH + CardGap, "DUMMY", 0);
    }

    for (int i = 0; i < BLACKJACK_HAND_SIZE; i++)
    {
        if (Game.HasSplit == 0)
        {
            if (Game.Hand1[i] != 0)
            {
                SetRectBeforeFade(true);
                CScriptDraw::Sprite(Game.Hand1[i], Hand1X[i], Hand1Y[i], CardWidth, CardHeight, CardColour);
            }
        }
        else
        {
            if (Game.Hand1[i] != 0)
            {
                SetRectBeforeFade(true);
                CScriptDraw::Sprite(Game.Hand1[i], SplitX[i], SplitY[i], CardWidth, CardHeight, CardColour);
            }
            if (Game.Hand2[i] != 0)
            {
                SetRectBeforeFade(true);
                CScriptDraw::Sprite(Game.Hand2[i], Hand2X[i], Hand2Y[i], CardWidth, CardHeight, CardColour);
            }
        }

        if (!bStatHelp)
        {
            if (Game.Dealer[i] != 0)
            {
                // the hole card stays face down until the hand plays out
                int Slot = Game.Dealer[i];
                if (i == 0 && (Game.HasSplit == 0 ? Game.Stuck1 == 0 : Game.Stuck2 == 0))
                    Slot = BLACKJACK_CARD_BACK;
                SetRectBeforeFade(true);
                CScriptDraw::Sprite(Slot, DealerX[i], DealerY[i], CardWidth, CardHeight, CardColour);
            }
        }
        else
            textBoxWidth = 200.0f;
    }
}

// stage 0: the table, camera, cards and chips are set up
void CBlackjack::StageSetUp()
{
    CPlayerInfo &Player = CWorld::Players[0];
    CPed *pPlayerPed = Player.pPed;

    if (m_SubStage == 0)
    {
        CTheScripts::bMiniGameInProgress = TRUE;
        CTheScripts::bDisplayNonMiniGameHelpMessages = FALSE;
        m_bMiniGame = true;
        Player.MakePlayerSafe(true, 10.0f);
        Game.WinStreak = 0;
        SetUpLayout();
        CStreaming::RequestModel(m_pObject->GetModelIndex(), STRFLAG_MISSION_REQUIRED | STRFLAG_FORCE_LOAD);
        m_bTableModelRequested = true;
        RequestAnimation("CASINO");
        m_SubStage++;
    }

    if (m_SubStage == 1)
    {
        if (CStreaming::HasModelLoaded(m_pObject->GetModelIndex()) && HasAnimationLoaded("CASINO"))
            m_SubStage++;
    }

    if (m_SubStage == 2)
    {
        CTheScripts::UseTextCommands = 2;
        CScriptDraw::LoadTextureDictionary("LD_CARD");
        static const char Suits[4] = {'C', 'D', 'S', 'H'};
        for (int Suit = 0; Suit < 4; Suit++)
        {
            for (int Rank = 1; Rank <= 13; Rank++)
            {
                char Name[8];
                sprintf(Name, "CD%d%c", Rank, Suits[Suit]);
                CScriptDraw::LoadSprite(Suit * 13 + Rank, Name);
            }
        }
        CScriptDraw::LoadSprite(BLACKJACK_CARD_BACK, "CDBACK");
        ShuffleCardDecks(BLACKJACK_NUM_DECKS);
        CHud::bScriptDontDisplayRadar = true;
        CRubbish::SetVisibility(false);

        const float fHeading = GetHeading() + 180.0f;
        CVector Pos = GetOffsetInWorld(0.0f, 0.4f, 0.0f);
        Pos.z = GetGroundZ(Pos) - 0.4f;
        if (!IsDealerDead())
        {
            m_pDealer->GetPedIntelligence()->FlushImmediately(true);
            SetCharCoordinates(m_pDealer, Pos);
            SetCharHeading(m_pDealer, fHeading);
        }

        Pos = GetOffsetInWorld(0.319f, -1.633f, 0.141f);
        Pos.z = GetGroundZ(Pos) - 0.4f;
        SetCharCoordinates(pPlayerPed, Pos);
        if (!IsDealerDead())
        {
            GivePedTask(pPlayerPed,
                        new CTaskComplexTurnToFaceEntityOrCoord(m_pDealer,
                                                                CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                                                                CTaskSimpleAchieveHeading::ms_fHeadingTolerance),
                        COMMAND_TASK_TURN_CHAR_TO_FACE_CHAR);
        }

        TheCamera.SetCamPositionForFixedMode(GetOffsetInWorld(-0.438f, -2.243f, 1.16f), CVector(0.0f, 0.0f, 0.0f));
        TheCamera.TakeControlNoEntity(GetOffsetInWorld(-0.282f, -1.326f, 0.794f), 2, 1);

        for (int i = 0; i < BLACKJACK_NUM_CHIPS; i++)
        {
            pChips[i] = CreateObjectNoOffset(ChipModels[i], GetOffsetInWorld(ChipX[i], ChipY[i], ChipZ));
            if (pChips[i])
            {
                REGISTER_REFERENCE(pChips[i], (CEntity **)&pChips[i]);
                SetObjectHeading(pChips[i], fHeading);
            }
        }
        m_SubStage = 99;
    }

    if (m_SubStage == 99)
    {
        if (!IsDealerDead())
            DealerSay(Rand(0, 2) == 0 ? 5809 : 5810);
        m_Stage++;
        m_SubStage = 0;
    }
}

// stage 1: the bet. Square raises it, circle lowers it and cross places it
void CBlackjack::StageBet()
{
    CPlayerInfo &Player = CWorld::Players[0];
    int32 Cash;

    if (m_SubStage == 0)
    {
        Game.Card = 0;
        for (int i = 0; i < BLACKJACK_HAND_SIZE; i++)
            Game.Dealer[i] = Game.Hand1[i] = Game.Hand2[i] = 0;
        Game.CannotSplit = Game.HasSplit = Game.CannotDouble = Game.Doubled1 = Game.Doubled2 = 0;
        Game.Stuck1 = Game.Stuck2 = Game.Hit = Game.DealerStuck = 0;
        Game.Won1 = Game.Won2 = Game.DealerWinsByDefault = 0;
        Game.Total1 = Game.Soft1 = Game.Total2 = Game.Soft2 = Game.DealerTotal = Game.DealerSoft = 0;
        Game.DealerAce = Game.Ace1 = Game.Ace2 = 0;
        Game.Refund = 0;

        if (m_MinBet > Game.RememberedBet)
            Game.RememberedBet = m_MinBet;
        Game.Bet1 = Game.RememberedBet;
        Game.Bet2 = 0;
        PlayerCash(Cash);
        if (Game.Bet1 > Cash)
            Game.Bet1 = m_MinBet;
        if (Game.Bet1 > Cash)
        {
            CScriptDraw::PrintNow("BJ_2", 5000, 1);
            SayNoMoney();
            m_bQuit = true;
            return;
        }

        // the stake is taken now and refunded if the player walks away before placing it
        Player.Score -= Game.Bet1;
        Game.Refund = Game.Bet1;
        Game.Stake = Game.Bet1;
        if (!IsDealerDead())
            DealerSay(Rand(0, 2) == 0 ? 5809 : 5810);
        m_SubStage++;
    }

    if (m_SubStage == 1)
    {
        if (!IsMessageShown())
        {
            if (!IsStatHelpShown() && !CHud::HelpMessageShown())
            {
                textBoxWidth = 200.0f;
                PrintHelpForever("BJ_H1");
            }

            PlayerCash(Cash);
            if (IsButtonPressed(14))
            {
                if (m_SquareState != 1 && m_SquareState != -1)
                {
                    int32 Step;
                    if (Game.Bet1 >= 10000)
                        Step = 1000;
                    else if (Game.Bet1 >= 1000)
                        Step = 100;
                    else if (Game.Bet1 >= 100)
                        Step = 10;
                    else if (Game.Bet1 == 0)
                        Step = 2;
                    else
                        Step = 1;
                    if (Step > Cash)
                        Step = Cash;
                    if (Game.Bet1 + Step > m_MaxBet)
                        Step = m_MaxBet - Game.Bet1;
                    if (0 > Step)
                        Step = -Step;
                    Game.Bet1 += Step;
                    Game.Refund += Step;
                    Game.Stake += Step;
                    Player.Score -= Step;

                    // the first press waits 500ms before it repeats
                    m_SquareState++;
                    if (m_SquareState > 1)
                        m_SquareState = 2;
                    else
                        m_Timer = 0;
                }
                else if (m_SquareState == 1 && m_Timer > 500)
                    m_SquareState = 2;
            }
            else
            {
                if (m_CircleState != 0)
                    m_CircleState = 0;

                if (IsButtonPressed(17))
                {
                    if (m_CircleState != 1)
                    {
                        int32 Step;
                        if (Game.Bet1 > 10000)
                            Step = -1000;
                        else if (Game.Bet1 > 1000)
                            Step = -100;
                        else if (Game.Bet1 > 100)
                            Step = -10;
                        else
                            Step = -1;
                        const int32 OldBet = Game.Bet1;
                        Game.Bet1 += Step;
                        if (m_MinBet > Game.Bet1)
                        {
                            Game.Bet1 = 0;
                            Step = -OldBet;
                        }
                        if (m_MinBet > Game.Bet1)
                            Game.Bet1 = m_MinBet;
                        else
                        {
                            Step = -Step;
                            Game.Refund -= Step;
                            Game.Stake -= Step;
                            Player.Score += Step;
                        }

                        m_CircleState++;
                        if (m_CircleState > 1)
                            m_CircleState = 2;
                        else
                            m_Timer = 0;
                    }
                    else if (m_Timer > 500)
                        m_CircleState = 2;
                }
                else if (m_CircleState != 0)
                    m_CircleState = 0;
            }

            if (m_CrossState == 0)
            {
                if (IsButtonPressed(16))
                {
                    Game.RememberedBet = Game.Bet1;
                    IncrementIntStat(STAT_GAMBLING_BET, Game.Bet1);
                    const float fAmount = (float)Game.Bet1 * 0.001f;
                    CStats::IncrementStat(STAT_GAMBLING, fAmount);
                    CStats::DisplayScriptStatUpdateMessage(true, STAT_GAMBLING, fAmount);
                    Game.Refund = 0;
                    Game.LastBet = Game.Bet1;
                    DrawBetWindow();
                    m_CrossState = 1;
                    m_SubStage = 99;
                }
            }
            else if (!IsButtonPressed(16))
                m_CrossState = 0;

            UpdateChips();
            if (m_SubStage != 99)
                m_SubStage++;
        }
        else
        {
            if (m_CrossState == 0)
            {
                if (IsButtonPressed(16))
                {
                    m_CrossState = 1;
                    CMessages::ClearMessages(false);
                }
            }
            else if (!IsButtonPressed(16))
                m_CrossState = 0;
        }
    }

    if (m_SubStage == 2)
    {
        DrawBetWindow();
        m_SubStage = 1;
    }

    if (m_SubStage == 99)
    {
        ClearHelpUnlessStats();
        m_SubStage = 0;
        m_Stage++;
    }
}

// stage 2: two cards each, the dealer's first face down
void CBlackjack::StageDeal()
{
    if (m_SubStage == 0)
    {
        FetchCard();
        if (Game.Card != 0)
            Game.Hand1[0] = Game.Card;
        m_SubStage++;
    }
    if (m_SubStage == 1 && HasDealerDealt())
        m_SubStage++;
    if (m_SubStage == 2)
    {
        FetchCard();
        if (Game.Card != 0)
            Game.Dealer[0] = Game.Card;
        m_SubStage++;
    }
    if (m_SubStage == 3 && HasDealerDealt())
        m_SubStage++;
    if (m_SubStage == 4)
    {
        FetchCard();
        if (Game.Card != 0)
            Game.Hand1[1] = Game.Card;
        m_SubStage++;
    }
    if (m_SubStage == 5 && HasDealerDealt())
        m_SubStage++;
    if (m_SubStage == 6)
    {
        FetchCard();
        if (Game.Card != 0)
            Game.Dealer[1] = Game.Card;
        m_SubStage++;
    }
    if (m_SubStage == 7 && HasDealerDealt())
        m_SubStage = 99;
    if (m_SubStage == 99)
    {
        m_HelpState = 0;
        m_SubStage = 0;
        m_Stage++;
    }

    ComputeTotals();
    DrawCards();
    DrawGameWindow();
}

// stage 3: a natural for either side ends the hand
void CBlackjack::StageCheckBlackjack()
{
    ClearHelpUnlessStats();
    if (m_SubStage == 0)
    {
        ComputeTotals();
        Game.PlayerBlackjack = 0;
        Game.DealerBlackjack = 0;
        if (Game.Total1 == 21 || Game.DealerTotal == 21)
        {
            if (Game.Total1 == 21)
                Game.PlayerBlackjack = 1;
            if (Game.DealerTotal == 21)
                Game.DealerBlackjack = 1;
            Game.Stuck1 = 1;
            Game.DealerStuck = 1;
            m_Stage += 2;
            m_SubStage = 0;
        }
        else
            m_SubStage = 99;
    }

    if (m_SubStage == 99)
    {
        m_SubStage = 0;
        m_Step = 0;
        m_HelpState = 0;
        m_Stage++;
    }

    ComputeTotals();
    DrawCards();
    DrawGameWindow();
    if (Game.PlayerBlackjack == 0)
        AnnounceHand();
    else if (Game.DealerTotal != 21)
    {
        if (!IsDealerDead())
            DealerSay(Rand(0, 2) == 0 ? 5811 : 5812);
    }
    else
        AnnounceHand();
}

// stage 4: the player hits, stands, doubles or splits
void CBlackjack::StagePlay()
{
    int32 Cash;

    if (m_SubStage == 0)
    {
        if (Game.CannotSplit == 0)
        {
            // only a first pair of the same rank splits
            if (CardRank(Game.Hand1[0]) == CardRank(Game.Hand1[1]))
            {
                if (Game.Hand1[2] != 0)
                {
                    ClearHelpUnlessStats();
                    Game.CannotSplit = 1;
                }
            }
            else
            {
                ClearHelpUnlessStats();
                Game.CannotSplit = 1;
            }
            if (Game.HasSplit != 0)
            {
                ClearHelpUnlessStats();
                Game.CannotSplit = 1;
            }
        }

        if (Game.CannotDouble == 0)
        {
            const int32 *pHand = Game.HasSplit == 0 || Game.Stuck1 == 0 ? Game.Hand1 : Game.Hand2;
            const int32 Bet = Game.HasSplit == 0 || Game.Stuck1 == 0 ? Game.Bet1 : Game.Bet2;
            if (pHand[2] != 0)
            {
                ClearHelpUnlessStats();
                Game.CannotDouble = 1;
            }
            PlayerCash(Cash);
            if (Bet > Cash)
            {
                ClearHelpUnlessStats();
                Game.CannotDouble = 1;
            }
        }

        if (!IsStatHelpShown())
        {
            const char *pHelp = NULL;
            if (Game.CannotSplit == 0 && Game.CannotDouble == 0)
            {
                pHelp = "BJ_H3";
                m_HelpState = 1;
            }
            else if (Game.CannotSplit == 1 && Game.CannotDouble == 0)
            {
                pHelp = "BJ_H2";
                m_HelpState = 2;
            }
            else if (Game.CannotSplit == 1 && Game.CannotDouble == 1)
            {
                pHelp = "BJ_H5";
                m_HelpState = 3;
            }
            if (pHelp && !CHud::HelpMessageShown())
            {
                textBoxWidth = 128.0f;
                PrintHelpForever(pHelp);
            }
        }

        if (!IsMessageShown())
        {
            bool bChosen = false;
            if (m_CircleState == 0)
            {
                if (IsButtonPressed(17))
                {
                    Game.Hit = 1;
                    m_Step = 0;
                    m_SubStage++;
                    m_CircleState = 1;
                    bChosen = true;
                }
            }
            else if (!IsButtonPressed(17))
                m_CircleState = 0;

            if (!bChosen && Game.CannotSplit == 0 && Game.HasSplit == 0 && IsButtonPressed(7))
            {
                Game.HasSplit = 1;
                m_SubStage++;
                m_Step = 0;
                bChosen = true;
            }

            if (!bChosen && Game.CannotDouble == 0 && IsButtonPressed(14))
            {
                if (Game.Stuck1 == 0)
                    Game.Doubled1 = 1;
                else
                    Game.Doubled2 = 1;
                m_SubStage++;
                bChosen = true;
            }

            if (!bChosen)
            {
                if (m_CrossState == 0)
                {
                    if (IsButtonPressed(16))
                    {
                        if (Game.Stuck1 == 0)
                            Game.Stuck1 = 1;
                        else
                            Game.Stuck2 = 1;
                        m_CrossState = 1;
                        m_SubStage++;
                    }
                }
                else if (!IsButtonPressed(16))
                    m_CrossState = 0;
            }
        }
        else
        {
            if (m_CircleState == 0)
            {
                if (IsButtonPressed(17))
                {
                    m_CircleState = 1;
                    CMessages::ClearMessages(false);
                }
            }
            else if (!IsButtonPressed(17))
                m_CircleState = 0;
        }
    }

    if (m_SubStage == 1)
    {
        if (Game.Hit == 1)
        {
            if (m_Step == 0)
            {
                FetchCard();
                m_Step++;
            }
            if (m_Step == 1 && HasDealerDealt())
                m_Step++;
            if (m_Step == 2)
                PutCardInHand(Game.HasSplit == 0 || Game.Stuck1 == 0 ? Game.Hand1 : Game.Hand2, Game.Card, m_Step);
            if (m_Step == 99)
            {
                Game.Hit = 0;
                AnnounceHand();
            }
        }

        // the split: a second stake, the pair parted and a card dealt to the first hand
        if (Game.HasSplit == 1 && (Game.Hand2[0] == 0 || Game.Hand1[1] == 0))
        {
            if (m_Step == 0)
            {
                Game.HalfBet = Game.Bet1;
                PlayerCash(Cash);
                if (Game.HalfBet > Cash)
                {
                    Game.HasSplit = 0;
                    m_Step = 99;
                    CScriptDraw::PrintNow("BJ_3", 5000, 1);
                    SayNoMoney();
                }
                else
                    m_Step++;
            }
            if (m_Step == 1)
            {
                PayStake(Game.HalfBet);
                Game.Bet1 += Game.HalfBet;
                Game.Stake += Game.HalfBet;
                UpdateChips();
                m_Step++;
            }
            if (m_Step == 2)
            {
                Game.Hand2[0] = Game.Hand1[0];
                Game.Hand1[0] = Game.Hand1[1];
                Game.Hand1[1] = 0;
                FetchCard();
                m_Step++;
            }
            if (m_Step == 3 && HasDealerDealt())
            {
                Game.Hand1[1] = Game.Card;
                m_Step++;
            }
            if (m_Step == 4)
            {
                Game.HalfBet = (int32)((float)Game.Bet1 / 2.0f);
                Game.Bet1 = Game.HalfBet;
                Game.Bet2 = Game.HalfBet;
                Game.CannotDouble = 0;
                ClearHelpUnlessStats();
                AnnounceHand();
                m_Step = 99;
            }
        }

        // the script jumps back here once the first split hand is done
        for (;;)
        {
            if (Game.HasSplit == 1 && Game.Stuck1 == 1 && Game.Hand2[1] == 0)
            {
                if (m_Step == 0)
                {
                    FetchCard();
                    m_Step++;
                }
                if (m_Step == 1 && HasDealerDealt())
                    m_Step++;
                if (m_Step == 2)
                {
                    Game.Hand2[1] = Game.Card;
                    Game.CannotDouble = 0;
                    ClearHelpUnlessStats();
                    AnnounceHand();
                    m_Step = 99;
                }
            }

            bool bBackToSplit = false;
            if (Game.Doubled1 == 1 && Game.Stuck1 == 0)
            {
                // double down: the stake again for one more card
                if (m_Step == 0)
                {
                    Game.HalfBet = Game.Bet1;
                    PlayerCash(Cash);
                    if (Game.HalfBet > Cash)
                    {
                        Game.Doubled1 = 0;
                        m_Step = 99;
                        CScriptDraw::PrintNow("BJ_3", 5000, 1);
                        SayNoMoney();
                    }
                    else
                        m_Step++;
                }
                if (m_Step == 1)
                {
                    PayStake(Game.HalfBet);
                    Game.Bet1 += Game.HalfBet;
                    Game.Stake += Game.HalfBet;
                    UpdateChips();
                    FetchCard();
                    m_Step++;
                }
                if (m_Step == 2 && HasDealerDealt())
                    m_Step++;
                if (m_Step == 3)
                {
                    Game.Hand1[2] = Game.Card;
                    Game.Stuck1 = 1;
                    AnnounceHand();
                    if (Game.HasSplit == 0)
                        m_Step = 99;
                    else
                    {
                        m_Step = 0;
                        bBackToSplit = true;
                    }
                }
            }
            if (bBackToSplit)
                continue;

            if (Game.HasSplit != 0 && Game.Doubled2 == 1 && Game.Stuck2 == 0)
            {
                if (m_Step == 0)
                {
                    // the script stakes the first hand's bet here
                    Game.HalfBet = Game.Bet1;
                    PlayerCash(Cash);
                    if (Game.HalfBet > Cash)
                    {
                        Game.Doubled2 = 0;
                        m_Step = 99;
                        CScriptDraw::PrintNow("BJ_3", 5000, 1);
                        SayNoMoney();
                    }
                    else
                        m_Step++;
                }
                if (m_Step == 1)
                {
                    PayStake(Game.HalfBet);
                    Game.Bet2 += Game.HalfBet;
                    Game.Stake += Game.HalfBet;
                    UpdateChips();
                    FetchCard();
                    m_Step++;
                }
                if (m_Step == 2 && HasDealerDealt())
                    m_Step++;
                if (m_Step == 3)
                {
                    Game.Hand2[2] = Game.Card;
                    Game.Stuck2 = 1;
                    AnnounceHand();
                    m_Step = 99;
                }
            }

            // 21 or more, or five cards, stands
            ComputeTotals();
            if (Game.HasSplit == 0)
            {
                if (Game.Total1 > 20)
                    Game.Stuck1 = 1;
                if (Game.Hand1[4] != 0)
                    Game.Stuck1 = 1;
            }
            else
            {
                if (Game.Stuck1 == 0 && (Game.Total1 > 20 || Game.Hand1[4] != 0))
                {
                    Game.Stuck1 = 1;
                    m_Step = 0;
                    continue;
                }
                if (Game.Total2 > 20)
                    Game.Stuck2 = 1;
                if (Game.Hand2[4] != 0)
                    Game.Stuck2 = 1;
            }
            break;
        }

        // a split hand of two cards to 21 is a natural too
        if (Game.HasSplit == 1 && Game.Stuck1 == 1 && Game.Stuck2 == 1)
        {
            const bool bNatural1 = Game.Total1 == 21 && Game.Hand1[2] == 0;
            const bool bNatural2 = Game.Total2 == 21 && Game.Hand2[2] == 0;
            if (bNatural1)
                Game.PlayerBlackjack = bNatural2 ? 4 : 2;
            else if (bNatural2)
                Game.PlayerBlackjack = 3;
        }

        const bool bDone = Game.HasSplit == 0 ? Game.Stuck1 == 1 : Game.Stuck1 == 1 && Game.Stuck2 == 1;
        if (bDone)
            m_SubStage = 99;
        else if (m_Step == 99)
        {
            m_SubStage = 0;
            m_Step = 0;
        }
    }

    // the arrow at the split hand in play
    if (Game.HasSplit == 1)
    {
        intro_text_line &Line = CScriptDraw::TextStyle();
        Line.ScriptTextColor = CRGBA(255, 255, 0, 255);
        Line.ScriptTextDropShadowColour = CRGBA(0, 0, 0, 255);
        Line.ScriptTextEdge = 2;
        Line.ScriptTextXScale = TextX[24];
        Line.ScriptTextYScale = TextY[24];
        Line.ScriptTextRightJustify = FALSE;
        Line.ScriptTextJustify = FALSE;
        Line.ScriptTextCentre = TRUE;
        Line.ScriptTextWrapX = 640.0f;
        Line.ScriptTextProportional = TRUE;
        Line.ScriptTextBackgrnd = FALSE;
        if (Game.Stuck1 == 0)
            CScriptDraw::Text(TextX[22], TextY[22], "BJ_ARR");
        else
            CScriptDraw::Text(TextX[23], TextY[23], "BJ_ARR");
    }

    if (m_SubStage == 99)
    {
        ClearHelpUnlessStats();
        m_SubStage = 0;
        m_Stage++;
    }

    ComputeTotals();
    DrawCards();
    DrawGameWindow();
}

// stage 5: the dealer draws to 17, unless the player is bust
void CBlackjack::StageDealer()
{
    if (m_SubStage == 0)
    {
        const bool bBust = Game.HasSplit == 0 ? Game.Total1 > 21 : Game.Total1 > 21 && Game.Total2 > 21;
        if (bBust)
        {
            Game.DealerStuck = 1;
            Game.DealerWinsByDefault = 1;
            m_SubStage = 99;
        }
        if (m_SubStage != 99)
            m_SubStage++;
    }

    if (m_SubStage == 1)
    {
        if (Game.DealerTotal > 16)
            Game.DealerStuck = 1;
        else
            m_SubStage++;
        if (Game.Dealer[4] != 0)
            Game.DealerStuck = 1;
        if (Game.DealerStuck == 1)
            m_SubStage = 99;
    }

    if (m_SubStage == 2)
    {
        FetchCard();
        m_SubStage++;
    }

    if (m_SubStage == 3 && HasDealerDealt())
        m_SubStage++;

    if (m_SubStage == 4)
    {
        for (int i = 0; i < BLACKJACK_HAND_SIZE; i++)
        {
            if (Game.Dealer[i] == 0)
            {
                Game.Dealer[i] = Game.Card;
                break;
            }
        }
        m_SubStage = 0;
    }

    if (m_SubStage == 99)
    {
        m_Stage++;
        m_SubStage = 0;
    }

    ComputeTotals();
    DrawCards();
    DrawGameWindow();
}

// 1 won, 2 a push, 0 lost
static int32 GetHandResult(int32 Total, bool bNatural)
{
    if (Total > 21)
        return 0;
    if (Game.DealerTotal > 21)
        return 1;
    if (Total > Game.DealerTotal)
        return 1;
    if (Total == Game.DealerTotal)
    {
        if (bNatural)
            return Game.DealerBlackjack == 1 ? 2 : 1;
        return Game.DealerBlackjack == 1 ? 0 : 2;
    }
    return 0;
}

// stage 6: the payout, 3 to 2 on a natural, 1 to 1 on a win
void CBlackjack::StageResult()
{
    CPlayerInfo &Player = CWorld::Players[0];

    if (m_SubStage == 0)
    {
        const int32 Natural = Game.PlayerBlackjack;
        if (Game.HasSplit == 0)
            Game.Won1 = GetHandResult(Game.Total1, Natural == 1);
        else
        {
            Game.Won1 = GetHandResult(Game.Total1, Natural == 2 || Natural == 4);
            Game.Won2 = GetHandResult(Game.Total2, Natural == 3 || Natural == 4);
        }

        m_Timer = 0;
        Game.Payout = 0;
        if (Game.HasSplit == 0)
        {
            if (Game.Won1 == 1)
                Game.Payout = (Natural == 1 ? 3 : 2) * Game.Bet1;
            else if (Game.Won1 == 2)
                Game.Payout = Game.Bet1;
        }
        else
        {
            if (Game.Won1 == 1)
                Game.Payout = (Natural == 2 || Natural == 4 ? 3 : 2) * Game.Bet1;
            else if (Game.Won1 == 2)
                Game.Payout = Game.Bet1;
            if (Game.Won2 == 1)
                Game.Payout += (Natural == 3 || Natural == 4 ? 3 : 2) * Game.Bet2;
            else if (Game.Won2 == 2)
                Game.Payout += Game.Bet2;
        }

        int32 Net = Game.Payout - Game.Stake;
        IncrementIntStat(STAT_GAMBLING_NET, Net);
        Player.Score += Game.Payout;
        // the script starts main.scm's CASHWIN here with the net, 3000 and 69: not in the disassembly, so not ported
        CStats::bShowUpdateStats = FALSE;
        if (Net > 0)
        {
            CStats::SetNewRecordStat(STAT_GAMBLING_BIGGEST_WIN, (float)Net);
            CStats::DisplayScriptStatUpdateMessage(true, STAT_GAMBLING_BIGGEST_WIN, (float)Net);
            const float fRatio = (float)Net / (float)m_MaxBet;
            Game.WinStreak++;
            if (5 > Game.WinStreak)
            {
                if (!IsDealerDead())
                {
                    const int Phrase = fRatio > 0.8f ? Rand(0, 4) : Rand(0, 3);
                    if (Phrase < 3)
                        DealerSay(5847 + Phrase);
                    else if (Player.PlayerState == CPlayerInfo::PLAYERSTATE_PLAYING)
                        Player.pPed->Say(100, 0, 1.0f, false, false, false);
                }
            }
            else
            {
                if (!IsDealerDead())
                    DealerSay(5854 + Rand(0, 3));
                Game.WinStreak = 0;
            }
        }
        else
        {
            CStats::SetNewRecordStat(STAT_GAMBLING_BIGGEST_LOSS, (float)-Net);
            CStats::DisplayScriptStatUpdateMessage(true, STAT_GAMBLING_BIGGEST_LOSS, (float)-Net);
            Game.WinStreak = 0;
            const float fRatio = (float)-Net / (float)m_MaxBet;
            if (!IsDealerDead())
            {
                if (0 > Net)
                {
                    const int Phrase = fRatio > 0.8f ? Rand(0, 4) : Rand(0, 3);
                    if (Phrase < 3)
                        DealerSay(5817 + Phrase);
                    else if (Player.PlayerState == CPlayerInfo::PLAYERSTATE_PLAYING)
                        Player.pPed->Say(101, 0, 1.0f, false, false, false);
                }
                else
                    DealerSay(Rand(0, 2) == 0 ? 5815 : 5816);
            }
        }
        CStats::bShowUpdateStats = TRUE;
        Game.Stake = 0;
        UpdateChips();
        m_SubStage++;
    }

    if (m_SubStage == 1)
    {
        if (m_Timer > 3000)
            m_SubStage++;
        else if (m_CrossState == 0)
        {
            if (IsButtonPressed(16))
            {
                m_CrossState = 1;
                m_SubStage++;
            }
        }
        else if (!IsButtonPressed(16))
            m_CrossState = 0;
    }

    if (m_SubStage == 2)
    {
        m_Timer = 0;
        m_SubStage++;
    }

    if (m_SubStage == 3)
    {
        if (IsButtonPressed(16))
        {
            m_CrossState = 1;
            m_SubStage = 99;
        }
        else if (!IsStatHelpShown() && !CHud::HelpMessageShown())
        {
            textBoxWidth = 128.0f;
            PrintHelpForever("BJ_H4");
        }
    }

    if (m_SubStage == 99)
    {
        ClearHelpUnlessStats();
        m_Stage = 1;
        m_SubStage = 0;
    }

    DrawCards();
    DrawGameWindow();
}
