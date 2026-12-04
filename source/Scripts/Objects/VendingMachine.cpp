#include "VendingMachine.h"
#include "../ScriptDraw.h"
#include "../../Audio/AudioEngine.h"
#include "../../Control/commands.h"
#include "../../Control/script.h"
#include "../../Core/Pad.h"
#include "../../Core/Stats.h"
#include "../../Core/Timer.h"
#include "../../Core/World.h"
#include "../../Core/player.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../../Objects/Object.h"
#include "../../Peds/PedIntelligence.h"
#include "../../Peds/PedTaskRecord.h"
#include "../../Peds/PlayerPed.h"
#include "../../Renderer/Streaming.h"
#include "../../Task/TaskBasic.h"
#include "../../Task/TaskGoTo.h"

// mission audio slot 4 and its two samples
#define VENDING_AUDIO_SLOT (4 - 1)
#define VENDING_AUDIO_DRINK 42600
#define VENDING_AUDIO_SNACK 42601
// the one-off sound when the player has no money
#define VENDING_SOUND_NO_MONEY 1053
#define VENDING_STAT 245
#define VENDING_STAT_AMOUNT 5
#define VENDING_HEALTH 30

static int32 SnackModels[3] = {-1, -1, -1};
static int32 CanModel = -1;

void CVendingMachine::Register()
{
    // main.scm's 0929s: 100%, range 6
    static const char *const Models[] = {"VENDMACHFD", "VENDMACH",     "VENDIN3",      "CJ_SPRUNK1",
                                         "CJ_CANDYVENDOR", "CJ_EXT_CANDY", "CJ_EXT_SPRUNK"};
    for (int i = 0; i < (int)(sizeof(Models) / sizeof(Models[0])); i++)
        CBrains::RegisterObjectBrain(Models[i], Create, 6.0f);

    CModelInfo::GetModelInfo("VENDIN3", &SnackModels[0]);
    CModelInfo::GetModelInfo("CJ_CANDYVENDOR", &SnackModels[1]);
    CModelInfo::GetModelInfo("CJ_EXT_CANDY", &SnackModels[2]);
    CModelInfo::GetModelInfo("CJ_JUICE_CAN", &CanModel);
}

CObjectBrain *CVendingMachine::Create(CObject *pObject)
{
    return new CVendingMachine(pObject);
}

CVendingMachine::CVendingMachine(CObject *pObject)
    : CObjectBrain(pObject), m_State(STATE_REQUEST_ANIMS), m_Timer(0), m_pCan(NULL)
{
}

CVendingMachine::~CVendingMachine()
{
    CleanUp();
}

bool CVendingMachine::IsSnackMachine() const
{
    const int32 ModelIndex = m_pObject->GetModelIndex();
    return ModelIndex == SnackModels[0] || ModelIndex == SnackModels[1] || ModelIndex == SnackModels[2];
}

void CVendingMachine::LoadAudio()
{
    AudioEngine.PreloadMissionAudio(VENDING_AUDIO_SLOT, IsSnackMachine() ? VENDING_AUDIO_SNACK : VENDING_AUDIO_DRINK);
}

// the script's cleanup when the player stops playing, leaves the range or the machine goes
void CVendingMachine::CleanUp()
{
    if (m_State > STATE_REQUEST_ANIMS)
    {
        if (m_State > STATE_WAIT_FOR_PLAYER)
        {
            CScriptDraw::ClearHelp();
            CPad::GetPad(0)->bDisablePlayerEnterCar = FALSE;
        }
        if (m_State > STATE_IN_POSITION && m_pCan)
        {
            CTheScripts::CleanUpThisObject(m_pCan);
            CLEAR_REFERENCE(m_pCan);
            m_pCan = NULL;
        }
        RemoveAnimation("VENDING");
        m_State = STATE_REQUEST_ANIMS;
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

bool CVendingMachine::Process()
{
    CPlayerInfo &Player = CWorld::Players[0];
    CPed *pPlayerPed = Player.pPed;
    CPad *pPad = CPad::GetPad(0);

    if (Player.PlayerState != CPlayerInfo::PLAYERSTATE_PLAYING || pPlayerPed == NULL)
    {
        CleanUp();
        return true;
    }

    // the states fall through within a frame, as the script's ifs do
    if (m_State == STATE_REQUEST_ANIMS)
    {
        RequestAnimation("VENDING");
        m_State++;
    }

    if (m_State == STATE_WAIT_FOR_PLAYER)
    {
        if (HasAnimationLoaded("VENDING"))
        {
            if (IsPlayerOnFootAt(pPlayerPed, GetOffsetInWorld(0.0f, -1.0f, 0.5f)))
            {
                LoadAudio();
                CScriptDraw::PrintHelp(IsSnackMachine() ? "SLOT_04" : "SLOT_05", true);
                pPad->bDisablePlayerEnterCar = TRUE;
                m_State++;
            }
        }
        else
            RequestAnimation("VENDING");
    }

    if (m_State == STATE_IN_POSITION)
    {
        if (HasAnimationLoaded("VENDING"))
        {
            const CVector StandPos = GetOffsetInWorld(0.0f, -1.0f, 0.5f);
            LoadAudio();
            if (IsPlayerOnFootAt(pPlayerPed, StandPos))
            {
                if (pPad->GetButtonTriangle() && !pPad->JustOutOfFrontEnd &&
                    ((CPlayerPed *)pPlayerPed)->CanPlayerStartMission())
                {
                    if (Player.Score > 0)
                    {
                        if (AudioEngine.GetMissionAudioLoadingStatus(VENDING_AUDIO_SLOT) == 1)
                        {
                            const float fHeading = GetHeading();

                            // create_object_no_offset: the script makes the can at the origin and never moves it
                            if (CanModel >= 0 && CStreaming::HasModelLoaded(CanModel))
                            {
                                CModelInfo::GetModelInfo(CanModel)->SetAlpha(255);
                                m_pCan = CObject::Create(CanModel, false);
                                if (m_pCan)
                                {
                                    m_pCan->ObjectCreatedBy = MISSION_BRAIN_OBJECT;
                                    m_pCan->SetPosition(0.0f, 0.0f, 0.0f);
                                    m_pCan->SetOrientation(0.0f, 0.0f, 0.0f);
                                    m_pCan->UpdateRwMatrix();
                                    m_pCan->UpdateRwFrame();
                                    CTheScripts::ClearSpaceForMissionEntity(CVector(0.0f, 0.0f, 0.0f), m_pCan);
                                    CWorld::Add(m_pCan);
                                    REGISTER_REFERENCE(m_pCan, (CEntity **)&m_pCan);
                                }
                            }

                            const int iSequence = OpenSequence();
                            if (iSequence >= 0)
                            {
                                // task_char_slide_to_coord_and_play_anim -1 .. 0.4 VEND_USE VENDING 4.0 0 0 0 1 0
                                const CVector SlidePos = GetOffsetInWorld(0.2f, -1.0f, 0.0f);
                                CTaskComplexSequence *pSlide = new CTaskComplexSequence;
                                pSlide->AddTask(new CTaskComplexGoToPointAndStandStill(
                                    PEDMOVE_WALK, SlidePos, CTaskComplexGoToPointAndStandStill::ms_fTargetRadius,
                                    CTaskComplexGoToPointAndStandStill::ms_fSlowDownDistance, false, false));
                                pSlide->AddTask(new CTaskSimpleSlideToCoord(SlidePos, DEGTORAD(fHeading), 0.4f,
                                                                            "VEND_USE", "VENDING", ABA_FLAG_ISPARTIAL,
                                                                            4.0f, true, -1));
                                GivePedTask(NULL, pSlide, COMMAND_TASK_CHAR_SLIDE_TO_COORD_AND_PLAY_ANIM);

                                // the script's get_model_dimensions for the drink is dead: its results go unused
                                if (IsSnackMachine())
                                {
                                    GivePedTask(NULL,
                                                CreatePlayAnimTask("VEND_EAT_P", "VENDING", 4.0f, false, false, false,
                                                                   false, -1, true),
                                                COMMAND_TASK_PLAY_ANIM_SECONDARY);
                                }
                                else
                                {
                                    GivePedTask(NULL,
                                                CreatePlayAnimTask("VEND_USE_PT2", "VENDING", 4.0f, false, false,
                                                                   false, false, -1, true),
                                                COMMAND_TASK_PLAY_ANIM_SECONDARY);
                                    GivePedTask(NULL,
                                                CreatePlayAnimTask("VEND_DRINK2_P", "VENDING", 4.0f, false, false,
                                                                   false, false, -1, true),
                                                COMMAND_TASK_PLAY_ANIM_SECONDARY);
                                }
                                CloseSequence(iSequence);
                                PerformSequence(pPlayerPed, iSequence);
                                ClearSequence(iSequence);
                            }

                            Player.Score -= 1;
                            CScriptDraw::ClearHelp();
                            LoadAudio();
                            if (AudioEngine.GetMissionAudioLoadingStatus(VENDING_AUDIO_SLOT) == 1)
                            {
                                AudioEngine.AttachMissionAudioToPed(VENDING_AUDIO_SLOT, pPlayerPed);
                                AudioEngine.PlayLoadedMissionAudio(VENDING_AUDIO_SLOT);
                            }
                            m_Timer = CTimer::GetTimeInMilliseconds() + 3000;
                            m_State++;
                        }
                    }
                    else
                    {
                        CVector CharPos = pPlayerPed->GetPosition();
                        AudioEngine.ReportMissionAudioEvent(VENDING_SOUND_NO_MONEY, CharPos);
                    }
                }
            }
            else
            {
                CScriptDraw::ClearHelp();
                pPad->bDisablePlayerEnterCar = FALSE;
                m_State = STATE_WAIT_FOR_PLAYER;
            }
        }
        else
            RequestAnimation("VENDING");
    }

    if (m_State == STATE_BUYING)
    {
        if (GetPedTaskStatus(pPlayerPed, COMMAND_PERFORM_SEQUENCE_TASK) == CPedScriptedTaskRecordData::MAX_NUM_STAGES)
        {
            CStats::IncrementStat(VENDING_STAT, VENDING_STAT_AMOUNT);
            CStats::DisplayScriptStatUpdateMessage(true, VENDING_STAT, VENDING_STAT_AMOUNT);

            // get_char_health truncates to an int; set_char_health caps the player at his max
            const int32 Health = (int32)pPlayerPed->m_nHealth + VENDING_HEALTH;
            pPlayerPed->m_nHealth = MIN(Player.MaxHealth, Health);

            if (m_pCan)
            {
                CTheScripts::CleanUpThisObject(m_pCan);
                CLEAR_REFERENCE(m_pCan);
                m_pCan = NULL;
            }
            CScriptDraw::ClearHelp();
            pPad->bDisablePlayerEnterCar = FALSE;
            m_Timer = CTimer::GetTimeInMilliseconds() + 1500;
            m_State++;
        }
    }

    if (m_State == STATE_FINISHING)
    {
        if (CTimer::GetTimeInMilliseconds() > m_Timer)
        {
            pPlayerPed->GetPedIntelligence()->ClearTasks(true, true);
            RemoveAnimation("VENDING");
            m_State = STATE_REQUEST_ANIMS;
        }
    }

    return true;
}
