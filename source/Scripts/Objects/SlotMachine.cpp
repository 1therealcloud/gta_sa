#include "SlotMachine.h"
#include "../ScriptDraw.h"
#include "../../Audio/AudioEngine.h"
#include "../../Control/commands.h"
#include "../../Control/script.h"
#include "../../Core/General.h"
#include "../../Core/Pad.h"
#include "../../Core/Pools.h"
#include "../../Core/Stats.h"
#include "../../Core/Timer.h"
#include "../../Core/World.h"
#include "../../Core/player.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../../Objects/Object.h"
#include "../../Peds/PedAttractor.h"
#include "../../Peds/copped.h"
#include "../../Peds/PedGroup.h"
#include "../../Peds/PedIntelligence.h"
#include "../../Peds/PlayerPed.h"
#include "../../Renderer/2DEffect.h"
#include "../../Renderer/Streaming.h"
#include "../../Task/TaskBasic.h"
#include "../../Task/TaskGoTo.h"

// mission audio slot 4 and the casino bank
#define SLOT_AUDIO_SLOT (4 - 1)
#define SLOT_AUDIO_BANK 1814
#define SLOT_SOUND_LEVER 1087
#define SLOT_SOUND_REEL_STOP 1088
#define SLOT_SOUND_SPIN 1089
#define SLOT_SOUND_WIN 1090
#define SLOT_SOUND_NO_MONEY 1053

#define SLOT_STAT_SPENT 35
#define SLOT_STAT_SPENT_THOUSANDS 81
#define SLOT_STAT_WON 37
#define SLOT_STAT_BIGGEST_WIN 38
#define SLOT_STAT_LOST 39

// main.scm's $3407 to $3412, one per sprite slot 1 to 6
static const int SymbolValues[6] = {25, 100, 250, 500, 1000, 5000};
static const char *const SymbolSprites[6] = {"CHERRY", "GRAPES", "R_69", "BELL", "BAR1_O", "BAR2_O"};

// main.scm's $3413, $3431 and $3449: the symbol under each 20 degree step of each reel
static const int ReelSymbols[3][18] = {
    {5000, 250, 1000, 500, 25, 100, 25, 100, 500, 250, 500, 1000, 25, 100, 250, 100, 500, 25},
    {250, 500, 25, 100, 5000, 500, 100, 25, 500, 1000, 100, 250, 25, 1000, 25, 250, 500, 100},
    {100, 25, 250, 500, 100, 500, 250, 100, 25, 1000, 5000, 25, 500, 250, 100, 1000, 500, 25},
};

// the window and the first sprite, $3467 to $3474
#define SLOT_WINDOW_MIN_X 219.05f
#define SLOT_WINDOW_MIN_Y 356.636f
#define SLOT_WINDOW_MAX_X 431.276f
#define SLOT_WINDOW_MAX_Y 424.336f
#define SLOT_SPRITE_X 261.355f
#define SLOT_SPRITE_Y 399.373f

static int32 ReelModels[3] = {-1, -1, -1};
// the script asks get_user_of_closest_map_attractor for main's model -4, VENDMACHFD, so it never finds a gambler
static int32 AttractorModel = -1;

void CSlotMachine::Register()
{
    // main.scm's 0929: 100%, range 6
    CBrains::RegisterObjectBrain("KB_BANDIT_U", Create, 6.0f, 100);

    CModelInfo::GetModelInfo("CJ_WHEEL_1", &ReelModels[0]);
    CModelInfo::GetModelInfo("CJ_WHEEL_02", &ReelModels[1]);
    CModelInfo::GetModelInfo("CJ_WHEEL_03", &ReelModels[2]);
    CModelInfo::GetModelInfo("VENDMACHFD", &AttractorModel);
}

CObjectBrain *CSlotMachine::Create(CObject *pObject)
{
    return new CSlotMachine(pObject);
}

CSlotMachine::CSlotMachine(CObject *pObject)
    : CObjectBrain(pObject), m_State(STATE_CREATE_REELS), m_Timer(0), m_StoppingReel(0), m_bTexturesLoaded(false)
{
    for (int i = 0; i < 3; i++)
    {
        m_pReels[i] = NULL;
        m_fReelRotation[i] = 0.0f;
        m_fReelSpeed[i] = 0.0f;
    }

    // generate_random_int_in_range 0 5, then the stake table
    static const int Stakes[5] = {1, 5, 10, 20, 50};
    m_Stake = Stakes[CGeneral::GetRandomNumberInRange(0, 5)];
}

CSlotMachine::~CSlotMachine()
{
    CleanUp();
}

static void DeleteObject(CObject *&pObject)
{
    if (pObject)
    {
        CObject *pDelete = pObject;
        CLEAR_REFERENCE(pObject);
        pObject = NULL;
        CWorld::Remove(pDelete);
        CWorld::RemoveReferencesToDeletedObject(pDelete);
        delete pDelete;
    }
}

void CSlotMachine::RemoveTextures()
{
    if (m_bTexturesLoaded)
    {
        CScriptDraw::RemoveTextureDictionary();
        m_bTexturesLoaded = false;
    }
}

// the script's cleanup when the player stops playing, leaves the range or the machine goes.
// like the script it leaves player control and the mini game flag as they are
void CSlotMachine::CleanUp()
{
    if (m_State > STATE_CREATE_REELS)
    {
        if (m_State > STATE_WAIT_FOR_PLAYER)
        {
            CScriptDraw::ClearHelp();
            CPad::GetPad(0)->bDisablePlayerEnterCar = FALSE;
        }
        if (m_State > STATE_IN_POSITION)
            RemoveAnimation("CASINO");
        for (int i = 0; i < 3; i++)
            DeleteObject(m_pReels[i]);
        m_State = STATE_CREATE_REELS;
    }
    RemoveTextures();
}

static void SetBeforeFade()
{
    // set_sprites_draw_before_fade 1 marks the next rectangle
    if (CTheScripts::NumberOfIntroRectanglesThisFrame < NUM_INTRO_RECTANGLES)
        CTheScripts::IntroRectangles[CTheScripts::NumberOfIntroRectanglesThisFrame].ScriptRectBeforeFade = true;
}

// the script's draw gosub
void CSlotMachine::DrawReels()
{
    if (!m_bTexturesLoaded)
        return;

    SetBeforeFade();
    CScriptDraw::Window(SLOT_WINDOW_MIN_X, SLOT_WINDOW_MIN_Y, SLOT_WINDOW_MAX_X, SLOT_WINDOW_MAX_Y, "DUMMY", 0);
    for (int i = 0; i < 3; i++)
    {
        const int Symbol = ReelSymbols[i][(int32)(m_fReelRotation[i] / 20.0f)];
        for (int s = 0; s < 6; s++)
        {
            if (Symbol == SymbolValues[s])
            {
                SetBeforeFade();
                CScriptDraw::Sprite(s + 1, SLOT_SPRITE_X + 64.0f * i, SLOT_SPRITE_Y, 64.0f, 64.0f,
                                    CRGBA(200, 200, 200, 255));
            }
        }
    }
}

void CSlotMachine::RotateReels()
{
    const float fHeading = GetHeading();
    for (int i = 0; i < 3; i++)
    {
        if (m_fReelSpeed[i] > 0.0f)
        {
            m_fReelRotation[i] += m_fReelSpeed[i] * CTimer::GetTimeStep();
            if (m_fReelRotation[i] >= 360.0f)
                m_fReelRotation[i] -= 360.0f;

            // set_object_rotation
            CObject *pReel = m_pReels[i];
            if (pReel)
            {
                CWorld::Remove(pReel);
                pReel->SetOrientation(DEGTORAD(m_fReelRotation[i]), 0.0f, DEGTORAD(fHeading));
                pReel->UpdateRwMatrix();
                pReel->UpdateRwFrame();
                CWorld::Add(pReel);
            }
        }
    }
}

static bool IsPlayerOnFootAt(CPed *pPed, const CVector &Pos)
{
    // locate_char_on_foot_3d with a 0.6 x 0.6 x 1 box
    const CVector &CharPos = pPed->GetPosition();
    if (pPed->m_nPedFlags.bInVehicle)
        return false;
    return CharPos.x >= Pos.x - 0.6f && CharPos.x <= Pos.x + 0.6f && CharPos.y >= Pos.y - 0.6f &&
           CharPos.y <= Pos.y + 0.6f && CharPos.z >= Pos.z - 1.0f && CharPos.z <= Pos.z + 1.0f;
}

// get_random_char_in_area_offset_no_save with a 0.6 x 0.6 x 1 box
static bool IsRandomCharInArea(const CVector &Pos)
{
    const CVector Min = Pos - CVector(0.6f, 0.6f, 1.0f);
    const CVector Max = Pos + CVector(0.6f, 0.6f, 1.0f);
    int32 PedPoolIndex = CPools::GetPedPool().GetSize();
    while (PedPoolIndex--)
    {
        CPed *pPed = CPools::GetPedPool().GetSlot(PedPoolIndex);
        if (pPed && pPed->GetCharCreatedBy() == RANDOM_CHAR && !pPed->m_nFlags.bRemoveFromWorld &&
            !pPed->m_nPedFlags.bFadeOut && pPed->GetPedState() != PED_DEAD &&
            pPed->GetPedState() != PED_DIE && pPed->GetPedState() != PED_DIE_BY_STEALTH && !pPed->m_nPedFlags.bInVehicle &&
            CPedGroups::GetPedsGroup(pPed) == NULL)
        {
            const CVector &CharPos = pPed->GetPosition();
            if (CharPos.x >= Min.x && CharPos.x <= Max.x && CharPos.y >= Min.y && CharPos.y <= Max.y &&
                CharPos.z >= Min.z && CharPos.z <= Max.z)
                return true;
        }
    }
    return false;
}

// get_user_of_closest_map_attractor 1.5 "PEDSLOT"
static bool IsAttractorInUse(const CVector &Pos)
{
    char ScriptBrainName[SCRIPT_TEXT_LABEL_LENGTH] = "PEDSLOT";
    C2dEffect *pNearestEffect = NULL;
    CEntity *pNearestEntity = NULL;
    CAttractorScanner::GetClosestAttractorOfType(Pos, 1.5f, AttractorModel, QT_TRIGGER_SCRIPT, ScriptBrainName, false,
                                                 NULL, pNearestEffect, pNearestEntity);
    return pNearestEffect && GetPedAttractorManager()->GetPedUsingEffect(pNearestEffect, pNearestEntity);
}

static void PlayMissionAudioEvent(int Event)
{
    // load_mission_audio 4 1814, then the event once it has loaded
    AudioEngine.PreloadMissionAudio(SLOT_AUDIO_SLOT, SLOT_AUDIO_BANK);
    if (AudioEngine.GetMissionAudioLoadingStatus(SLOT_AUDIO_SLOT) == 1)
    {
        CVector Origin(0.0f, 0.0f, 0.0f);
        AudioEngine.ReportMissionAudioEvent(Event, Origin);
    }
}

static void SetMiniGameInProgress(bool bInProgress)
{
    CTheScripts::bMiniGameInProgress = bInProgress;
    CTheScripts::bDisplayNonMiniGameHelpMessages = !bInProgress;
}

bool CSlotMachine::Process()
{
    CPlayerInfo &Player = CWorld::Players[0];
    CPed *pPlayerPed = Player.pPed;
    CPad *pPad = CPad::GetPad(0);

    if (Player.PlayerState != CPlayerInfo::PLAYERSTATE_PLAYING || pPlayerPed == NULL)
    {
        CleanUp();
        return false;
    }

    // one state a frame, as the script's switch
    switch (m_State)
    {
    case STATE_CREATE_REELS:
        if (CStreaming::HasModelLoaded(m_pObject->GetModelIndex()))
        {
            const float fHeading = GetHeading();
            bool bAllReels = true;
            for (int i = 0; i < 3; i++)
            {
                if (m_pReels[i])
                    continue;
                if (ReelModels[i] < 0)
                    return false;
                // the script creates the reels straight away; wait for their models instead
                if (!CStreaming::HasModelLoaded(ReelModels[i]))
                {
                    CStreaming::RequestModel(ReelModels[i], 0);
                    bAllReels = false;
                    continue;
                }

                // get_level_design_coords_for_object, create_object_no_offset and set_object_heading
                const CVector Pos = m_pObject->FindTriggerPointCoors(i + 1);
                CModelInfo::GetModelInfo(ReelModels[i])->SetAlpha(255);
                CObject *pReel = CObject::Create(ReelModels[i], false);
                if (pReel == NULL)
                {
                    bAllReels = false;
                    continue;
                }
                pReel->ObjectCreatedBy = MISSION_BRAIN_OBJECT;
                pReel->SetPosition(Pos.x, Pos.y, Pos.z);
                pReel->SetOrientation(0.0f, 0.0f, 0.0f);
                pReel->UpdateRwMatrix();
                pReel->UpdateRwFrame();
                CTheScripts::ClearSpaceForMissionEntity(Pos, pReel);
                CWorld::Add(pReel);
                CWorld::Remove(pReel);
                pReel->SetHeading(DEGTORAD(fHeading));
                pReel->UpdateRwMatrix();
                pReel->UpdateRwFrame();
                CWorld::Add(pReel);
                m_pReels[i] = pReel;
                REGISTER_REFERENCE(m_pReels[i], (CEntity **)&m_pReels[i]);
            }
            if (bAllReels)
                m_State++;
        }
        break;

    case STATE_WAIT_FOR_PLAYER:
    {
        const CVector StandPos = GetOffsetInWorld(0.0f, -1.0f, -0.5f);
        if (!IsAttractorInUse(StandPos))
        {
            if (IsPlayerOnFootAt(pPlayerPed, StandPos))
            {
                pPad->bDisablePlayerEnterCar = TRUE;
                AudioEngine.PreloadMissionAudio(SLOT_AUDIO_SLOT, SLOT_AUDIO_BANK);
                DrawReels();
                m_State++;
            }
            else
                RemoveTextures();
        }
        break;
    }

    case STATE_IN_POSITION:
    {
        const CVector StandPos = GetOffsetInWorld(0.0f, -1.0f, -0.5f);
        if (!IsAttractorInUse(StandPos))
        {
            RequestAnimation("CASINO");
            if (HasAnimationLoaded("CASINO"))
            {
                if (IsPlayerOnFootAt(pPlayerPed, StandPos))
                {
                    if (!IsRandomCharInArea(StandPos) && !CTheScripts::bMiniGameInProgress)
                    {
                        DrawReels();
                        if (pPad->GetButtonTriangle() && !pPad->JustOutOfFrontEnd)
                        {
                            if (Player.Score > m_Stake - 1)
                            {
                                Player.MakePlayerSafe(true, 10.0f);
                                pPlayerPed->RemoveWeaponForScriptedCutscene();

                                // task_char_slide_to_coord_and_play_anim $3 .. 0.4 SLOT_PLYR CASINO 4.0 0 0 0 0 0
                                const float fHeading = GetHeading();
                                CTaskComplexSequence *pSlide = new CTaskComplexSequence;
                                pSlide->AddTask(new CTaskComplexGoToPointAndStandStill(
                                    PEDMOVE_WALK, StandPos, CTaskComplexGoToPointAndStandStill::ms_fTargetRadius,
                                    CTaskComplexGoToPointAndStandStill::ms_fSlowDownDistance, false, false));
                                pSlide->AddTask(new CTaskSimpleSlideToCoord(
                                    StandPos, DEGTORAD(fHeading), 0.4f, "SLOT_PLYR", "CASINO",
                                    ABA_FLAG_ISPARTIAL | ABA_FLAG_ISFINISHAUTOREMOVE, 4.0f, false, -1));
                                GivePedTask(pPlayerPed, pSlide, COMMAND_TASK_CHAR_SLIDE_TO_COORD_AND_PLAY_ANIM);

                                Player.Score -= m_Stake;
                                CStats::IncrementStat(SLOT_STAT_SPENT, m_Stake);
                                CStats::DisplayScriptStatUpdateMessage(true, SLOT_STAT_SPENT, m_Stake);
                                const float fSpent = (float)m_Stake * 0.001f;
                                CStats::IncrementStat(SLOT_STAT_SPENT_THOUSANDS, fSpent);
                                CStats::DisplayScriptStatUpdateMessage(true, SLOT_STAT_SPENT_THOUSANDS, fSpent);
                                CScriptDraw::ClearHelp();
                                SetMiniGameInProgress(true);
                                m_Timer = CTimer::GetTimeInMilliseconds() + 750;
                                m_State++;
                            }
                            else
                            {
                                CVector Origin(0.0f, 0.0f, 0.0f);
                                AudioEngine.ReportMissionAudioEvent(SLOT_SOUND_NO_MONEY, Origin);
                            }
                        }
                    }
                }
                else
                {
                    RemoveTextures();
                    CScriptDraw::ClearHelp();
                    pPad->bDisablePlayerEnterCar = FALSE;
                    m_State = STATE_WAIT_FOR_PLAYER;
                }
            }
        }
        else
        {
            RemoveTextures();
            CScriptDraw::ClearHelp();
            pPad->bDisablePlayerEnterCar = FALSE;
            m_State = STATE_WAIT_FOR_PLAYER;
        }
        break;
    }

    case STATE_PULL_LEVER:
        DrawReels();
        if (CTimer::GetTimeInMilliseconds() > m_Timer)
        {
            PlayMissionAudioEvent(SLOT_SOUND_LEVER);
            pPad->bDisablePlayerEnterCar = FALSE;
            // use_text_commands 1
            CTheScripts::UseTextCommands = 2;
            if (!m_bTexturesLoaded)
            {
                CScriptDraw::LoadTextureDictionary("LD_SLOT");
                for (int s = 0; s < 6; s++)
                    CScriptDraw::LoadSprite(s + 1, SymbolSprites[s]);
                m_bTexturesLoaded = true;
            }
            PlayMissionAudioEvent(SLOT_SOUND_SPIN);
            m_State++;
        }
        break;

    case STATE_SPIN_UP:
        m_fReelSpeed[0] += CTimer::GetTimeStep();
        if (m_fReelSpeed[0] > 10.0f)
        {
            m_fReelSpeed[0] = 10.0f;
            const int Delay = CGeneral::GetRandomNumberInRange(2000, 3000);
            m_StoppingReel = 0;
            m_Timer = CTimer::GetTimeInMilliseconds() + Delay;
            pPlayerPed->GetPedIntelligence()->ClearTasks(true, true);
            m_State++;
        }
        m_fReelSpeed[1] += 1.1f * CTimer::GetTimeStep();
        if (m_fReelSpeed[1] > 10.0f)
            m_fReelSpeed[1] = 10.0f;
        m_fReelSpeed[2] += 1.05f * CTimer::GetTimeStep();
        if (m_fReelSpeed[2] > 10.0f)
            m_fReelSpeed[2] = 10.0f;
        RotateReels();
        DrawReels();
        break;

    case STATE_STOP_REELS:
        if (CTimer::GetTimeInMilliseconds() > m_Timer)
        {
            float &fSpeed = m_fReelSpeed[m_StoppingReel];
            float &fRotation = m_fReelRotation[m_StoppingReel];
            fSpeed -= 0.3f * CTimer::GetTimeStep();
            if (0.6f > fSpeed)
            {
                // stop once the reel is within 10 degrees past a symbol, snapping onto it
                const float fSymbol = (float)((int32)(fRotation / 20.0f) * 20);
                if (10.0f > fRotation - fSymbol)
                {
                    fSpeed = 0.0f;
                    fRotation = (float)(int32)(fRotation / 20.0f);
                    fRotation *= 20.0f;
                    const int Delay = CGeneral::GetRandomNumberInRange(750, 1000);
                    m_Timer = CTimer::GetTimeInMilliseconds() + Delay;
                    if (2 > m_StoppingReel)
                    {
                        PlayMissionAudioEvent(SLOT_SOUND_REEL_STOP);
                        PlayMissionAudioEvent(SLOT_SOUND_SPIN);
                        m_StoppingReel++;
                    }
                    else
                    {
                        PlayMissionAudioEvent(SLOT_SOUND_REEL_STOP);
                        m_State++;
                    }
                }
                else
                    fSpeed = 0.6f;
            }
        }
        RotateReels();
        DrawReels();
        break;

    case STATE_PAY_OUT:
    {
        const int Symbol = ReelSymbols[0][(int32)(m_fReelRotation[0] / 20.0f)];
        if (Symbol == ReelSymbols[1][(int32)(m_fReelRotation[1] / 20.0f)] &&
            Symbol == ReelSymbols[2][(int32)(m_fReelRotation[2] / 20.0f)])
        {
            const int Win = m_Stake * Symbol;
            CBrains::StartCashWin(Win);
            Player.Score += Win;
            PlayMissionAudioEvent(SLOT_SOUND_WIN);
            CStats::IncrementStat(SLOT_STAT_WON, Win);
            CStats::DisplayScriptStatUpdateMessage(true, SLOT_STAT_WON, Win);
            CStats::SetNewRecordStat(SLOT_STAT_BIGGEST_WIN, Win);
            CStats::DisplayScriptStatUpdateMessage(true, SLOT_STAT_BIGGEST_WIN, Win);
        }
        else
        {
            CBrains::StartCashWin(0, 2500);
            CStats::SetNewRecordStat(SLOT_STAT_LOST, m_Stake);
            CStats::DisplayScriptStatUpdateMessage(true, SLOT_STAT_LOST, m_Stake);
        }
        Player.MakePlayerSafe(false, 10.0f);
        SetMiniGameInProgress(false);
        m_State = STATE_WAIT_FOR_PLAYER;
        DrawReels();
        break;
    }
    }

    return true;
}
