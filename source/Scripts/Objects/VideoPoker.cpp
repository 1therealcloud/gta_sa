#include "VideoPoker.h"
#include "../ScriptDraw.h"
#include "../../Audio/AudioEngine.h"
#include "../../Collision/ColModel.h"
#include "../../Control/commands.h"
#include "../../Control/script.h"
#include "../../Core/Camera.h"
#include "../../Core/General.h"
#include "../../Core/Pad.h"
#include "../../Core/Stats.h"
#include "../../Core/Timer.h"
#include "../../Core/World.h"
#include "../../Core/player.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../../Objects/Object.h"
#include "../../Peds/PlayerPed.h"
#include "../../Task/TaskGoTo.h"
#include "../../Text/messages.h"

#define VIDPOK_AUDIO_SLOT (4 - 1)
#define VIDPOK_AUDIO 1800
#define VIDPOK_SOUND_BUTTON 1026
#define VIDPOK_SOUND_WIN 1025
// stats: money spent gambling, gambling skill, money won, biggest win, biggest loss
#define VIDPOK_STAT_SPENT 35
#define VIDPOK_STAT_GAMBLING 81
#define VIDPOK_STAT_WON 37
#define VIDPOK_STAT_BIGGEST_WIN 38
#define VIDPOK_STAT_BIGGEST_LOSS 39

#define NUM_CARDS 5
#define CARD_BACK_SPRITE 53
#define TVCORN_SPRITE 63

// script globals, shared by every machine as in main.scm
// $8867, the machine being played
static CVideoPoker *pActiveMachine;
// $8826, coins bet
static int32 BetCoins;
// $8844, the selected hold button, 5 the deal button. In the bet stage 0 is bet and 1 deal
static int32 Cursor;
// $8869, $8870 and $8871: cross, triangle and the stick are still held
static bool bCrossHeld;
static bool bTriangleHeld;
static bool bStickHeld;
// $8872, the stake taken for this hand
static int32 Stake;
// $8827, the cards 1-52, 0 face down
static int32 Cards[NUM_CARDS];
// $8832, held
static bool Held[NUM_CARDS];
// $8837, $8842 and $8843: the hold, bet and deal button looks
static int32 HoldButton[NUM_CARDS];
static int32 BetButton;
static int32 DealButton;
// $8866, 0 nothing to 9 royal flush
static int32 HandRank;
// $9065 and $9066, the flash of selected buttons
static int32 Flash;
static bool bFlashDown;

// the 640x448 layout the script sets up (its debug editor tunes these at run time)
static const float CardX[NUM_CARDS] = {122.0f, 222.0f, 320.0f, 419.0f, 517.0f};
static const float CardY = 314.0f;
static const float CardWidth = 91.0f;
static const float CardHeight = 137.0f;
static const float HoldOffsetY = -86.0f;
static const float HoldWidth = 49.0f;
static const float HoldHeight = 18.0f;
static const float BetX = 123.0f, BetY = 401.0f, BetWidth = 81.0f, BetHeight = 18.0f;
static const float DealX = 222.0f, DealY = 401.0f, DealWidth = 87.0f, DealHeight = 18.0f;
static const float ButtonBorder = 4.0f;
static const float ButtonTextDivisor = 2.5f;
static const float TableRowY[10] = {33.0f, 61.0f, 76.0f, 92.0f, 108.0f, 124.0f, 140.0f, 156.0f, 172.0f, 188.0f};
static const float TableNameX = 86.0f;
static const float TableColumnX[5] = {239.0f, 286.0f, 330.0f, 378.0f, 450.0f};
static const float HighlightX[5] = {222.0f, 269.0f, 314.0f, 360.0f, 421.0f};
static const float HighlightWidth[5] = {49.0f, 46.0f, 48.0f, 46.0f, 72.0f};
static const float TableLines[9][4] = {
    {384.0f, 131.0f, 2.0f, 152.0f}, {458.0f, 131.0f, 2.0f, 154.0f}, {267.0f, 207.0f, 382.0f, 2.0f},
    {77.0f, 131.0f, 2.0f, 152.0f},  {267.0f, 54.0f, 383.0f, 2.0f},  {199.0f, 131.0f, 2.0f, 152.0f},
    {246.0f, 131.0f, 2.0f, 152.0f}, {292.0f, 131.0f, 2.0f, 153.0f}, {338.0f, 131.0f, 2.0f, 153.0f},
};

// pays per coin for each hand, royal flush first, by coins bet
static const int32 PayTable[9][5] = {
    {250, 500, 750, 1000, 4000}, {50, 100, 150, 200, 250}, {25, 50, 75, 100, 125},
    {9, 18, 27, 36, 45},         {6, 12, 18, 24, 30},      {4, 8, 12, 16, 20},
    {3, 6, 9, 12, 15},           {2, 4, 6, 8, 10},         {1, 2, 3, 4, 5},
};

// the six text styles of the script's style gosubs
struct VidpokTextStyle
{
    float XScale, YScale;
    uint8 r, g, b;
    int32 Font;
    bool bCentre;
    int8 Edge;
    uint8 er, eg, eb;
};
static const VidpokTextStyle TextStyles[6] = {
    {0.82f, 3.02f, 128, 0, 0, 1, true, 1, 200, 200, 0},  {0.52f, 2.39f, 128, 0, 0, 1, false, 1, 200, 200, 0},
    {0.36f, 1.53f, 200, 200, 0, 1, false, 1, 0, 0, 0},   {0.36f, 1.72f, 200, 200, 0, 1, false, 1, 0, 0, 0},
    {0.42f, 1.6f, 200, 200, 0, 1, false, 1, 0, 0, 0},    {0.44f, 1.35f, 200, 200, 0, 1, true, 1, 0, 0, 0},
};

static intro_text_line &SetTextStyle(int Style)
{
    const VidpokTextStyle &s = TextStyles[Style];
    intro_text_line &Line = CScriptDraw::TextStyle();
    Line.ScriptTextXScale = s.XScale;
    Line.ScriptTextYScale = s.YScale;
    Line.ScriptTextColor = CRGBA(s.r, s.g, s.b, 255);
    if (s.bCentre)
        Line.ScriptTextCentre = true;
    Line.ScriptTextFontStyle = s.Font;
    Line.ScriptTextDropShadowColour = CRGBA(s.er, s.eg, s.eb, 255);
    Line.ScriptTextEdge = s.Edge;
    Line.ScriptTextWrapX = 2000.0f;
    Line.ScriptTextProportional = true;
    return Line;
}

// is_button_pressed 0: GetPadState and not just out of the frontend
static bool IsButtonPressed(int Button)
{
    CPad *pPad = CPad::GetPad(0);
    int32 State = 0;
    switch (Button)
    {
    case 8: State = pPad->GetDPadUp(); break;
    case 9: State = pPad->GetDPadDown(); break;
    case 10: State = pPad->GetDPadLeft(); break;
    case 11: State = pPad->GetDPadRight(); break;
    case 15: State = pPad->GetButtonTriangle(); break;
    case 16: State = pPad->GetButtonCross(); break;
    }
    return State && !pPad->JustOutOfFrontEnd;
}

static void PlayButtonSound(int32 Event)
{
    CVector Pos(-1000.0f, -1000.0f, -1000.0f);
    AudioEngine.ReportMissionAudioEvent(Event, Pos);
}

// L34873, $9200: how far into debt the gambling skill lets the player bet
static int32 GetCreditLimit()
{
    const float fSkill = CStats::GetStatValue(VIDPOK_STAT_GAMBLING);
    if (fSkill < 50.0f)
        return 100;
    if (fSkill < 150.0f)
        return 1000;
    if (fSkill < 350.0f)
        return 10000;
    if (fSkill < 1000.0f)
        return 100000;
    return 1000000;
}

static int32 GetCredit()
{
    return CWorld::Players[0].Score + GetCreditLimit();
}

static void CheckBetAffordable(int32 CoinValue)
{
    if (BetCoins * CoinValue > GetCredit())
        BetCoins = 1;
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

// shuffle_card_decks
static void ShuffleCardDecks(int NumDecks)
{
    static int16 Addresses[NUM_CARDS_IN_STACK];
    for (int i = 0; i < NUM_CARDS_IN_STACK; i++)
        CTheScripts::CardStack[i] = 0;
    for (int i = 0; i < NUM_CARDS_IN_STACK; i++)
        Addresses[i] = i;
    int16 SpacesAvailable = NumDecks * NUM_CARDS_IN_DECK;
    for (int i = 1; i < NUM_CARDS_IN_DECK + 1; i++)
    {
        for (int n = 0; n < NumDecks; n++)
        {
            const int32 Index = CGeneral::GetRandomNumberInRange(0, SpacesAvailable);
            CTheScripts::CardStack[Addresses[Index]] = i;
            for (int j = Index; j < SpacesAvailable; j++)
            {
                if (j > NUM_CARDS_IN_STACK - 2)
                    Addresses[j] = 0;
                else
                    Addresses[j] = Addresses[j + 1];
            }
            SpacesAvailable--;
        }
    }
    CTheScripts::CardStackPosition = 0;
}

// L33378 and L33526
static int32 GetCardRank(int32 Card)
{
    if (Card > 13 && Card < 27)
        return Card - 13;
    if (Card > 26 && Card < 40)
        return Card - 26;
    if (Card > 39 && Card < 53)
        return Card - 39;
    return Card;
}

static int32 GetCardSuit(int32 Card)
{
    if (Card < 14)
        return 1;
    if (Card < 27)
        return 2;
    if (Card < 40)
        return 3;
    return 4;
}

void CVideoPoker::Register()
{
    // main.scm's 0929s: 100%, range 4
    CBrains::RegisterObjectBrain("NEIL_SLOT", Create, 4.0f);
    CBrains::RegisterObjectBrain("CJ_SLOT_BANK", Create, 4.0f);
}

CObjectBrain *CVideoPoker::Create(CObject *pObject)
{
    return new CVideoPoker(pObject);
}

CVideoPoker::CVideoPoker(CObject *pObject)
    : CObjectBrain(pObject), m_Stage(STAGE_INIT), m_Step(0), m_CoinValue(0), m_bHelpShown(false), m_bQuit(false),
      m_Payout(0), m_Timer(0), m_bStarted(false)
{
    // the coin, rolled once from the player's money
    if (CWorld::Players[0].PlayerState == CPlayerInfo::PLAYERSTATE_PLAYING)
    {
        static const int32 Coins[10] = {1, 5, 10, 25, 50, 100, 500, 1000, 5000, 10000};
        const int32 Score = CWorld::Players[0].Score;
        int32 Range;
        if (Score < 100)
            Range = 5;
        else if (Score < 1000)
            Range = 6;
        else if (Score < 10000)
            Range = 7;
        else if (Score < 50000)
            Range = 8;
        else if (Score < 100000)
            Range = 9;
        else
            Range = 10;
        m_CoinValue = Coins[CGeneral::GetRandomNumberInRange(0, Range)];
    }
}

CVideoPoker::~CVideoPoker()
{
    // the script would leave $8867 set and lock every machine; a native brain going away ends the game cleanly
    if (pActiveMachine == this)
    {
        if (m_bStarted)
            Quit();
        pActiveMachine = NULL;
    }
    if (m_bHelpShown)
        CScriptDraw::ClearHelp();
}

static bool IsCharOnFootInBox(CPed *pPed, const CVector &Pos, float rx, float ry, float rz)
{
    const CVector &CharPos = pPed->GetPosition();
    if (pPed->m_nPedFlags.bInVehicle)
        return false;
    return CharPos.x >= Pos.x - rx && CharPos.x <= Pos.x + rx && CharPos.y >= Pos.y - ry &&
           CharPos.y <= Pos.y + ry && CharPos.z >= Pos.z - rz && CharPos.z <= Pos.z + rz;
}

bool CVideoPoker::IsPlayerAtMachine(CPed *pPlayerPed)
{
    // a bank of machines has five seats
    const CBox &Box = CModelInfo::GetColModel(m_pObject->GetModelIndex()).GetBoundBox();
    if (Box.m_vecMax.x - Box.m_vecMin.x > 4.0f)
    {
        static const float Seats[5] = {0.0f, -0.838f, -1.676f, 0.838f, 1.676f};
        for (int i = 0; i < 5; i++)
        {
            if (IsCharOnFootInBox(pPlayerPed, GetOffsetInWorld(Seats[i], -1.0f, 0.0f), 0.3f, 0.3f, 1.5f))
                return true;
        }
        return false;
    }
    return IsCharOnFootInBox(pPlayerPed, GetOffsetInWorld(0.0f, -1.0f, 0.0f), 0.3f, 0.3f, 1.5f);
}

bool CVideoPoker::Process()
{
    CPlayerInfo &Player = CWorld::Players[0];
    CPed *pPlayerPed = Player.pPed;
    m_Timer += CTimer::GetTimeElapsedInMillisecondsNonClipped();

    if (pActiveMachine == NULL)
    {
        // the script terminates here; the native brain waits instead, as it would be restarted at once
        const CVector &CharPos = pPlayerPed ? pPlayerPed->GetPosition() : CVector(0.0f, 0.0f, 0.0f);
        const CVector &ObjPos = m_pObject->GetPosition();
        if (Player.PlayerState != CPlayerInfo::PLAYERSTATE_PLAYING || pPlayerPed == NULL ||
            pPlayerPed->m_nPedFlags.bInVehicle || CharPos.x < ObjPos.x - 5.0f || CharPos.x > ObjPos.x + 5.0f ||
            CharPos.y < ObjPos.y - 5.0f || CharPos.y > ObjPos.y + 5.0f)
        {
            if (m_bHelpShown)
            {
                CScriptDraw::ClearHelp();
                m_bHelpShown = false;
            }
            return true;
        }

        if (IsPlayerAtMachine(pPlayerPed))
        {
            if (!bTriangleHeld)
            {
                if (IsButtonPressed(15))
                {
                    if (m_bHelpShown)
                    {
                        CScriptDraw::ClearHelp();
                        m_bHelpShown = false;
                    }
                    m_Stage = STAGE_INIT;
                    m_Step = 0;
                    pActiveMachine = this;
                }
                else if (!m_bHelpShown)
                {
                    CScriptDraw::PrintHelp("VP01", true);
                    m_bHelpShown = true;
                }
            }
            else if (!IsButtonPressed(15))
                bTriangleHeld = false;
        }
        else if (m_bHelpShown)
        {
            CScriptDraw::ClearHelp();
            m_bHelpShown = false;
        }
    }
    else if (pActiveMachine == this && Player.PlayerState == CPlayerInfo::PLAYERSTATE_PLAYING && pPlayerPed)
    {
        if (!m_bQuit)
            Play();
        else
        {
            Quit();
            pActiveMachine = NULL;
        }
    }
    return true;
}

// L1693, one frame of the game
void CVideoPoker::Play()
{
    m_bStarted = true;
    if (m_Stage == STAGE_INIT)
        ProcessInit();
    if (m_Stage == STAGE_BET)
        ProcessBet();
    if (m_Stage == STAGE_DEAL)
        ProcessDeal();
    if (m_Stage == STAGE_HOLD)
        ProcessHold();
    if (m_Stage == STAGE_DRAW)
        ProcessDraw();
    if (m_Stage == STAGE_EVALUATE)
        ProcessEvaluate();
    if (m_Stage == STAGE_PAYOUT)
        ProcessPayout();

    if (m_Stage > STAGE_INIT && IsButtonPressed(15))
    {
        m_bQuit = true;
        bTriangleHeld = true;
    }
}

// L35037
void CVideoPoker::Quit()
{
    CTheScripts::bMiniGameInProgress = FALSE;
    CTheScripts::bDisplayNonMiniGameHelpMessages = TRUE;
    m_Stage = STAGE_INIT;
    m_Step = 0;
    m_bQuit = false;
    m_bStarted = false;
    // terminate_all_scripts_with_this_name CASHWIN has nothing to end: no script starts it
    CMessages::ClearMessages(false);
    CScriptDraw::ClearHelp();
    AudioEngine.ClearMissionAudio(VIDPOK_AUDIO_SLOT);
    CScriptDraw::RemoveTextureDictionary();
    CTheScripts::UseTextCommands = 1;
    CWorld::Players[0].MakePlayerSafe(false, 10.0f);
    CTheScripts::bDisplayHud = TRUE;
    TheCamera.SetCameraDirectlyBehindForFollowPed_CamOnAString();
    TheCamera.RestoreWithJumpCut();
}

void CVideoPoker::ProcessInit()
{
    CPed *pPlayerPed = CWorld::Players[0].pPed;

    if (m_Step == 0)
    {
        CTheScripts::bMiniGameInProgress = TRUE;
        CTheScripts::bDisplayNonMiniGameHelpMessages = FALSE;
        const float fHeading = GetHeading();
        CWorld::Players[0].MakePlayerSafe(true, 10.0f);
        GivePedTask(pPlayerPed,
                    new CTaskSimpleAchieveHeading(DEGTORAD(fHeading), CTaskSimpleAchieveHeading::ms_fHeadingChangeRateFrac,
                                                  CTaskSimpleAchieveHeading::ms_fHeadingTolerance),
                    COMMAND_TASK_ACHIEVE_HEADING);
        CTheScripts::bDisplayHud = FALSE;
        m_Step++;
    }
    if (m_Step == 1)
    {
        TheCamera.Fade(0.5f, CCamera::FADE_OUT);
        m_Step++;
    }
    if (m_Step == 2)
    {
        if (!TheCamera.GetFading())
            m_Step++;
    }
    if (m_Step == 3)
    {
        static const char *const SpriteNames[] = {
            "CD1C", "CD2C", "CD3C", "CD4C", "CD5C", "CD6C", "CD7C", "CD8C", "CD9C", "CD10C", "CD11C", "CD12C", "CD13C",
            "CD1D", "CD2D", "CD3D", "CD4D", "CD5D", "CD6D", "CD7D", "CD8D", "CD9D", "CD10D", "CD11D", "CD12D", "CD13D",
            "CD1S", "CD2S", "CD3S", "CD4S", "CD5S", "CD6S", "CD7S", "CD8S", "CD9S", "CD10S", "CD11S", "CD12S", "CD13S",
            "CD1H", "CD2H", "CD3H", "CD4H", "CD5H", "CD6H", "CD7H", "CD8H", "CD9H", "CD10H", "CD11H", "CD12H", "CD13H",
            "CDBACK", "ADDCOIN"};
        CTheScripts::UseTextCommands = 2;
        CScriptDraw::LoadTextureDictionary("LD_POKE");
        for (int i = 0; i < (int)(sizeof(SpriteNames) / sizeof(SpriteNames[0])); i++)
            CScriptDraw::LoadSprite(i + 1, SpriteNames[i]);
        CScriptDraw::LoadSprite(57, "DEAL");
        CScriptDraw::LoadSprite(60, "HOLDOFF");
        CScriptDraw::LoadSprite(61, "HOLDMID");
        CScriptDraw::LoadSprite(62, "HOLDON");
        CScriptDraw::LoadSprite(63, "TVCORN");
        CScriptDraw::LoadSprite(64, "BACKRED");
        CScriptDraw::LoadSprite(65, "BACKCYAN");
        AudioEngine.PreloadMissionAudio(VIDPOK_AUDIO_SLOT, VIDPOK_AUDIO);
        m_Step++;
    }
    if (m_Step == 4)
    {
        // the script's wait loop for the audio
        if (AudioEngine.GetMissionAudioLoadingStatus(VIDPOK_AUDIO_SLOT) == 1)
        {
            if (CWorld::Players[0].PlayerState == CPlayerInfo::PLAYERSTATE_PLAYING)
                BetCoins = 1;
            TheCamera.Fade(0.0f, CCamera::FADE_IN);
            m_Step = 99;
        }
    }
    if (m_Step == 99)
    {
        Cursor = 0;
        m_Stage++;
        m_Step = 0;
    }
}

// d-pad or stick: 1 right, -1 left, 0 centred, 2 in between
static int GetHorizontalInput()
{
    const int16 StickX = CPad::GetPad(0)->NewState.LeftStickX;
    if (IsButtonPressed(11) || StickX > 64)
        return 1;
    if (IsButtonPressed(10) || StickX < -64)
        return -1;
    if (StickX > -64 && StickX < 64)
        return 0;
    return 2;
}

void CVideoPoker::ProcessBet()
{
    if (m_Step == 0)
    {
        DealButton = 2;
        BetButton = 2;
        for (int i = 0; i < NUM_CARDS; i++)
        {
            Cards[i] = 0;
            HoldButton[i] = 0;
        }
        CheckBetAffordable(m_CoinValue);
        m_Step++;
    }
    if (m_Step == 1)
    {
        if (Cursor == 0)
        {
            BetButton = 3;
            DealButton = 2;
        }
        else
        {
            BetButton = 2;
            DealButton = 3;
        }

        bool bMoved = false;
        const int Dir = GetHorizontalInput();
        if (Dir == 1 || Dir == -1)
        {
            if (!bStickHeld)
            {
                Cursor = Cursor == 0 ? 1 : 0;
                bStickHeld = true;
                bMoved = true;
            }
        }
        else if (Dir == 0)
            bStickHeld = false;

        if (!bMoved)
        {
            if (!bCrossHeld)
            {
                if (IsButtonPressed(16))
                {
                    bCrossHeld = true;
                    PlayButtonSound(VIDPOK_SOUND_BUTTON);
                    if (Cursor == 0)
                        m_Step++;
                    else
                    {
                        DealButton = 2;
                        m_Timer = 0;
                        m_Step += 3;
                    }
                }
            }
            else if (!IsButtonPressed(16))
                bCrossHeld = false;
        }
    }
    if (m_Step == 2)
    {
        if (BetCoins < 5)
            BetCoins++;
        else
            BetCoins = 1;
        CheckBetAffordable(m_CoinValue);
        m_Timer = 0;
        m_Step++;
    }
    if (m_Step == 3)
        m_Step = 1;
    if (m_Step == 4)
    {
        if (BetCoins * m_CoinValue > GetCredit())
            m_Step = 1;
        else
            m_Step = 99;
    }
    if (m_Step == 99)
    {
        if (BetCoins == 6)
            BetCoins = 4;
        if (BetCoins == 7)
            BetCoins = 3;
        if (BetCoins == 8)
            BetCoins = 2;
        if (BetCoins == 9)
            BetCoins = 1;
        const int32 Bet = BetCoins * m_CoinValue;
        CStats::IncrementStat(VIDPOK_STAT_SPENT, Bet);
        CStats::IncrementStat(VIDPOK_STAT_GAMBLING, Bet * 0.001f);
        Stake = Bet;
        CWorld::Players[0].Score -= Bet;
        m_Step = 0;
        m_Stage++;
        return;
    }
    Draw();
}

void CVideoPoker::ProcessDeal()
{
    if (m_Step == 0)
    {
        DealButton = 0;
        BetButton = 0;
        for (int i = 0; i < NUM_CARDS; i++)
        {
            Cards[i] = 0;
            HoldButton[i] = 0;
        }
        ShuffleCardDecks(1);
        m_Step++;
    }
    // odd steps deal a card, even ones wait 400ms, the last 800ms
    for (int i = 0; i < NUM_CARDS; i++)
    {
        if (m_Step == 1 + i * 2)
        {
            Cards[i] = FetchNextCard();
            m_Timer = 0;
            m_Step++;
        }
        if (m_Step == 2 + i * 2)
        {
            if (m_Timer > (i == NUM_CARDS - 1 ? 800 : 400))
                m_Step = i == NUM_CARDS - 1 ? 99 : m_Step + 1;
        }
    }
    if (m_Step == 99)
    {
        m_Step = 0;
        m_Stage++;
        return;
    }
    Draw();
}

void CVideoPoker::ProcessHold()
{
    if (m_Step == 0)
    {
        DealButton = 2;
        BetButton = 0;
        for (int i = 0; i < NUM_CARDS; i++)
        {
            HoldButton[i] = 2;
            Held[i] = false;
        }
        Cursor = 0;
        m_Step++;
    }
    if (m_Step == 1)
    {
        bool bDone = false;
        const int16 StickX = CPad::GetPad(0)->NewState.LeftStickX;
        const int16 StickY = CPad::GetPad(0)->NewState.LeftStickY;
        if (IsButtonPressed(11) || StickX > 64)
        {
            if (!bStickHeld && Cursor < 5)
            {
                Cursor++;
                if (Cursor == 5)
                    Cursor = 0;
                m_Step++;
                m_Timer = 0;
                bStickHeld = true;
                bDone = true;
            }
        }
        else if (IsButtonPressed(10) || StickX < -64)
        {
            if (!bStickHeld && Cursor > -1 && Cursor < 5)
            {
                Cursor--;
                if (Cursor == -1)
                    Cursor = 4;
                m_Step++;
                bStickHeld = true;
                m_Timer = 0;
                bDone = true;
            }
        }
        else if (StickX > -64 && StickX < 64)
            bStickHeld = false;

        if (!bDone)
        {
            if (IsButtonPressed(9) || StickY > 64)
            {
                Cursor = 5;
                m_Step++;
                m_Timer = 0;
                bDone = true;
            }
            else if ((IsButtonPressed(8) || StickY < -64) && Cursor == 5)
            {
                Cursor = 1;
                m_Step++;
                m_Timer = 0;
                bDone = true;
            }
        }

        if (!bDone)
        {
            if (IsButtonPressed(16))
            {
                if (!bCrossHeld)
                {
                    if (Cursor < 5)
                    {
                        Held[Cursor] = !Held[Cursor];
                        m_Timer = 0;
                        PlayButtonSound(VIDPOK_SOUND_BUTTON);
                        m_Step++;
                        bCrossHeld = true;
                    }
                    else
                    {
                        PlayButtonSound(VIDPOK_SOUND_BUTTON);
                        m_Timer = 0;
                        m_Step += 2;
                        bCrossHeld = true;
                    }
                }
            }
            else if (bCrossHeld)
                bCrossHeld = false;
        }

        for (int i = 0; i < NUM_CARDS; i++)
        {
            if (i != Cursor)
                HoldButton[i] = Held[i] ? 4 : 2;
            else
                HoldButton[i] = Held[i] ? 5 : 3;
        }
        DealButton = Cursor != 5 ? 2 : 3;
    }
    if (m_Step == 2)
        m_Step = 1;
    if (m_Step == 3)
        m_Step = 99;
    if (m_Step == 99)
    {
        m_Step = 0;
        m_Stage++;
        return;
    }
    Draw();
}

void CVideoPoker::ProcessDraw()
{
    if (m_Step == 0)
    {
        DealButton = 0;
        BetButton = 0;
        for (int i = 0; i < NUM_CARDS; i++)
            HoldButton[i] = 0;
        // the script also counts the held high cards here, for its debug display only
        m_Step++;
    }
    if (m_Step == 1)
    {
        for (int i = 0; i < NUM_CARDS; i++)
        {
            if (!Held[i])
                Cards[i] = 0;
        }
        m_Timer = 0;
        m_Step++;
    }
    if (m_Step == 2)
    {
        if (m_Timer > 500)
            m_Step++;
    }
    // steps 3, 5, 7, 9 and 11 replace a card or skip a held one, the steps after wait
    for (int i = 0; i < NUM_CARDS; i++)
    {
        if (m_Step == 3 + i * 2)
        {
            if (!Held[i])
            {
                Cards[i] = FetchNextCard();
                m_Timer = 0;
                m_Step++;
            }
            else
                m_Step += 2;
        }
        if (m_Step == 4 + i * 2)
        {
            if (m_Timer > 400)
                m_Step++;
        }
    }
    if (m_Step == 13)
    {
        if (m_Timer > 800)
            m_Step = 99;
    }
    if (m_Step == 99)
    {
        m_Step = 0;
        m_Stage++;
        return;
    }
    Draw();
}

void CVideoPoker::ProcessEvaluate()
{
    if (m_Step == 0)
        m_Step++;
    if (m_Step == 1)
    {
        bool bRoyalFlush = false, bStraightFlush = false, bFourOfAKind = false, bFullHouse = false;
        bool bFlush = false, bStraight = false, bThreeOfAKind = false, bTwoPair = false, bJacksOrBetter = false;
        int32 Pair1 = 0, Pair2 = 0;
        int32 Ranks[NUM_CARDS], Suits[NUM_CARDS];
        for (int i = 0; i < NUM_CARDS; i++)
        {
            Ranks[i] = GetCardRank(Cards[i]);
            Suits[i] = GetCardSuit(Cards[i]);
        }

        // bubble sort, aces low
        int Swaps = 1;
        while (Swaps > 0)
        {
            Swaps = 0;
            for (int i = 0; i < NUM_CARDS - 1; i++)
            {
                if (Ranks[i] > Ranks[i + 1])
                {
                    const int32 Temp = Ranks[i + 1];
                    Ranks[i + 1] = Ranks[i];
                    Ranks[i] = Temp;
                    Swaps++;
                }
            }
        }

        if (Suits[0] == Suits[1] && Suits[1] == Suits[2] && Suits[2] == Suits[3] && Suits[3] == Suits[4])
            bFlush = true;
        if (Ranks[0] + 1 == Ranks[1] && Ranks[1] + 1 == Ranks[2] && Ranks[2] + 1 == Ranks[3] &&
            Ranks[3] + 1 == Ranks[4])
        {
            bStraight = true;
            if (bFlush)
                bStraightFlush = true;
        }
        if (Ranks[0] == 1 && Ranks[1] == 10 && Ranks[2] == 11 && Ranks[3] == 12 && Ranks[4] == 13)
        {
            bStraight = true;
            if (bFlush)
            {
                bStraightFlush = true;
                bRoyalFlush = true;
            }
        }

        // runs of equal ranks: 1 match a pair, 2 three of a kind, 3 four
        int Matches = 0;
        for (int i = 0; i < NUM_CARDS; i++)
        {
            const int j = i + 1;
            if (j >= NUM_CARDS)
                continue;
            if (Ranks[i] == Ranks[j])
            {
                Matches++;
                if (j != 4)
                    continue;
            }
            if (Matches > 0)
            {
                if (Matches == 1)
                {
                    if (Pair1 == 0)
                        Pair1 = Ranks[i];
                    else
                        Pair2 = Ranks[i];
                }
                if (Matches == 2)
                    bThreeOfAKind = true;
                if (Matches == 3)
                    bFourOfAKind = true;
                Matches = 0;
            }
        }
        if (bThreeOfAKind && Pair1 != 0)
            bFullHouse = true;
        if (Pair1 != 0 && Pair2 != 0)
            bTwoPair = true;
        // only the first pair is looked at
        if (Pair1 != 0 && (Pair1 > 10 || Pair1 == 1))
            bJacksOrBetter = true;

        if (bRoyalFlush)
            HandRank = 9;
        else if (bStraightFlush)
            HandRank = 8;
        else if (bFourOfAKind)
            HandRank = 7;
        else if (bFullHouse)
            HandRank = 6;
        else if (bFlush)
            HandRank = 5;
        else if (bStraight)
            HandRank = 4;
        else if (bThreeOfAKind)
            HandRank = 3;
        else if (bTwoPair)
            HandRank = 2;
        else if (bJacksOrBetter)
            HandRank = 1;
        else
            HandRank = 0;
        m_Step++;
    }
    if (m_Step == 2)
        m_Step = 99;
    if (m_Step == 99)
    {
        m_Stage++;
        m_Step = 0;
        m_Timer = 0;
        return;
    }
    Draw();
}

void CVideoPoker::ProcessPayout()
{
    if (m_Step == 0)
    {
        if (HandRank != 0 && BetCoins >= 1 && BetCoins <= 5)
            m_Payout = m_CoinValue * PayTable[9 - HandRank][BetCoins - 1];
        m_Step++;
    }

    // on after four seconds or cross; cross isn't debounced here
    if (m_Timer > 4000 || IsButtonPressed(16))
    {
        if (HandRank != 0)
        {
            PlayButtonSound(VIDPOK_SOUND_WIN);
            CWorld::Players[0].Score += m_Payout;
            const int32 Profit = m_Payout - Stake;
            CStats::IncrementStat(VIDPOK_STAT_WON, Profit);
            CStats::bShowUpdateStats = FALSE;
            CStats::SetNewRecordStat(VIDPOK_STAT_BIGGEST_WIN, Profit);
            CStats::DisplayScriptStatUpdateMessage(true, VIDPOK_STAT_BIGGEST_WIN, Profit);
            CStats::bShowUpdateStats = TRUE;
        }
        else
        {
            CStats::bShowUpdateStats = FALSE;
            CStats::SetNewRecordStat(VIDPOK_STAT_BIGGEST_LOSS, Stake);
            CStats::DisplayScriptStatUpdateMessage(true, VIDPOK_STAT_BIGGEST_LOSS, Stake);
            CStats::bShowUpdateStats = TRUE;
        }
        Stake = 0;
        bCrossHeld = true;
        m_Stage = STAGE_BET;
        m_Step = 0;
        Cursor = 1;
    }
    Draw();
}

// draw_rect pairs and the label of the hold, bet and deal buttons by their look
static void DrawButton(float x, float y, float Width, float Height, int32 Look, const char *pKey)
{
    const CRGBA Black(0, 0, 0, 255);
    const CRGBA FlashColour(255, Flash, 0, 255);
    const CRGBA Grey(128, 128, 128, 255);
    const CRGBA Green(0, 128, 0, 255);
    const CRGBA Red(128, 0, 0, 255);
    CRGBA Border, Fill, Text;
    bool bFaintEdge = false;
    switch (Look)
    {
    case 0: Border = CRGBA(0, 0, 0, 128); Fill = Grey; Text = Grey; bFaintEdge = true; break;
    case 1: Border = CRGBA(255, Flash, 0, 128); Fill = Grey; Text = Grey; bFaintEdge = true; break;
    case 2: Border = Black; Fill = Green; Text = CRGBA(0, 255, 0, 255); break;
    case 3: Border = FlashColour; Fill = Green; Text = CRGBA(200, Flash, 0, 255); break;
    case 4: Border = Black; Fill = Red; Text = CRGBA(255, 0, 0, 255); break;
    case 5: Border = FlashColour; Fill = Red; Text = CRGBA(200, Flash, 0, 255); break;
    default: return;
    }
    CScriptDraw::Rect(x, y, Width + ButtonBorder, Height + ButtonBorder, Border);
    CScriptDraw::Rect(x, y, Width, Height, Fill);
    intro_text_line &Line = SetTextStyle(5);
    Line.ScriptTextColor = Text;
    if (bFaintEdge)
    {
        Line.ScriptTextDropShadowColour = CRGBA(0, 0, 0, 128);
        Line.ScriptTextEdge = 1;
    }
    CScriptDraw::Text(x, y - Height / ButtonTextDivisor, pKey);
}

// L26528
void CVideoPoker::Draw()
{
    if (!bFlashDown)
    {
        Flash += 10;
        if (Flash >= 255)
        {
            Flash = 255;
            bFlashDown = true;
        }
    }
    else
    {
        Flash -= 10;
        if (Flash <= 0)
        {
            Flash = 0;
            bFlashDown = false;
        }
    }

    // the tiled BACKRED and BACKCYAN backgrounds are only reachable from the debug editor
    CScriptDraw::Rect(320.0f, 240.0f, 640.0f, 480.0f, CRGBA(6, 16, 140, 255));
    const CRGBA Tint(150, 150, 150, 255);
    CScriptDraw::Sprite(TVCORN_SPRITE, 160.0f, 112.0f, 320.0f, 224.0f, Tint);
    CScriptDraw::Sprite(TVCORN_SPRITE, 480.0f, 112.0f, -320.0f, 224.0f, Tint);
    CScriptDraw::Sprite(TVCORN_SPRITE, 480.0f, 336.0f, -320.0f, -224.0f, Tint);
    CScriptDraw::Sprite(TVCORN_SPRITE, 160.0f, 336.0f, 320.0f, -224.0f, Tint);

    intro_text_line *pLine = &SetTextStyle(1);
    pLine->ScriptTextRightJustify = false;
    pLine->ScriptTextCentre = true;
    CScriptDraw::Text(529.0f, 57.0f, "VP02");

    pLine = &SetTextStyle(0);
    pLine->ScriptTextRightJustify = false;
    pLine->ScriptTextCentre = true;
    CScriptDraw::Text(531.0f, 79.0f, "DOLLAR", m_CoinValue);

    // the player's money, or VP18 once he is at his credit limit
    const int32 Score = CWorld::Players[0].Score;
    const int32 Limit = GetCreditLimit();
    pLine = &SetTextStyle(0);
    pLine->ScriptTextRightJustify = true;
    if (-Limit >= Score)
        CScriptDraw::Text(565.0f, 384.0f, "VP18");
    else
        CScriptDraw::Text(565.0f, 384.0f, "VP16", Score);

    pLine = &SetTextStyle(1);
    pLine->ScriptTextRightJustify = false;
    pLine->ScriptTextCentre = true;
    CScriptDraw::Text(527.0f, 133.0f, "VP03");
    pLine = &SetTextStyle(0);
    pLine->ScriptTextRightJustify = false;
    pLine->ScriptTextCentre = true;
    CScriptDraw::Text(527.0f, 157.0f, "DOLLAR", BetCoins * m_CoinValue);

    pLine = &SetTextStyle(3);
    pLine->ScriptTextCentre = true;
    CScriptDraw::Text(320.0f, 413.0f, "VP17");

    CScriptDraw::Rect(268.0f, 130.0f, 384.0f, 152.0f, CRGBA(0, 0, 0, 255));
    if (m_Stage != STAGE_PAYOUT && BetCoins >= 1 && BetCoins <= 5)
        CScriptDraw::Rect(HighlightX[BetCoins - 1], 130.0f, HighlightWidth[BetCoins - 1], 152.0f, CRGBA(128, 0, 0, 255));

    if (m_Stage == STAGE_PAYOUT)
    {
        if (HandRank != 0)
        {
            if (BetCoins >= 1 && BetCoins <= 5)
                CScriptDraw::Rect(HighlightX[BetCoins - 1], TableRowY[10 - HandRank] + 9.0f,
                                  HighlightWidth[BetCoins - 1], 18.0f, CRGBA(255, Flash, 0, 255));
        }
        else
            m_Payout = 0;
        pLine = &SetTextStyle(0);
        pLine->ScriptTextRightJustify = false;
        pLine->ScriptTextCentre = true;
        CScriptDraw::Text(323.0f, 291.0f, "VP04", m_Payout);
    }

    // the paytable: hand names, the coins header and the pays
    static const char *const HandKeys[9] = {"VP06", "VP07", "VP08", "VP09", "VP10", "VP11", "VP12", "VP13", "VP14"};
    for (int Row = 0; Row < 9; Row++)
    {
        SetTextStyle(2);
        CScriptDraw::Text(TableNameX, TableRowY[Row + 1], HandKeys[Row]);
    }
    SetTextStyle(3).ScriptTextColor = CRGBA(255, 255, 255, 255);
    CScriptDraw::Text(79.0f, 34.0f, "VP05");
    for (int Column = 0; Column < 5; Column++)
    {
        pLine = &SetTextStyle(3);
        pLine->ScriptTextRightJustify = true;
        pLine->ScriptTextColor = CRGBA(255, 255, 255, 255);
        CScriptDraw::Text(TableColumnX[Column], TableRowY[0], "VP15", Column + 1);
        for (int Row = 0; Row < 9; Row++)
        {
            pLine = &SetTextStyle(4);
            pLine->ScriptTextRightJustify = true;
            CScriptDraw::Text(TableColumnX[Column], TableRowY[Row + 1], "VP15", PayTable[Row][Column]);
        }
    }

    for (int i = 0; i < 9; i++)
        CScriptDraw::Rect(TableLines[i][0], TableLines[i][1], TableLines[i][2], TableLines[i][3],
                          CRGBA(200, 200, 0, 255));

    const CRGBA CardTint(128, 128, 128, 255);
    for (int i = 0; i < NUM_CARDS; i++)
    {
        CScriptDraw::Sprite(Cards[i] == 0 ? CARD_BACK_SPRITE : Cards[i], CardX[i], CardY, CardWidth, CardHeight,
                            CardTint);
        DrawButton(CardX[i], CardY + HoldOffsetY, HoldWidth, HoldHeight, HoldButton[i], "VP19");
    }
    DrawButton(BetX, BetY, BetWidth, BetHeight, BetButton, "VP20");
    DrawButton(DealX, DealY, DealWidth, DealHeight, DealButton, "VP21");
}
