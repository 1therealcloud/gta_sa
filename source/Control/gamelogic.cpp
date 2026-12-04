#include "gamelogic.h"
// Camera.h and Pad.h first: the original's copies of this file's header inlines start with Placeable.h's
// CSimpleTransform::GetHeading (4410b0), the precompiled CClock::GetGameClockMinutes (4410c0), Camera.h's
// ResetCamShakeForce (4410d0) and Pad.h's (4410e0-441110), ahead of WeaponInfo.h's, PedType.h's, Weapon.h's and
// Ped.h's, so Placeable.h (through CCamera's base) comes first of the headers the file parses itself. Only its
// CSimpleTransform bodies then come ahead of CPlaceable::GetHeading's in the file's own IL, which puts it at 0x74b,
// 9204 bytes short of the 0x2b3f the precompiled CMaths::ATan2 it calls has in the precompiled header's IL (cmt,
// 2026-11-26). That gap, not Placeable.h being first, makes it wait to the end of the unit
// (docs/symptoms/2026-11-25-1428-*, 2026-11-26-1812-a-header-inline-waits-*), and so does UpdateSkip, its only
// out-of-line caller: the original has GetHeading's copy at 441db0, first of the file's late batch, with UpdateSkip
// in the batch
#include "../Core/Camera.h"
#include "../Core/Pad.h"
#include "cheat.h"
#include "../Text/messages.h"
#include "../Text/text.h"
#include "../Core/references.h"
#include "carctrl.h"
#include "pickups.h"
#include "../Core/Clock.h"
#include "../Core/Game.h"
#include "../Core/Stats.h"
#include "../Core/Timer.h"
#include "../Core/Wanted.h"
#include "../Core/World.h"
#include "../Core/General.h"
#include "../Weapons/WeaponEffects.h"
#include "restart.h"
#include "../Collision/Collision.h"
#include "../Core/TimeCycle.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/audiozones.h"
#include "../Audio/PC/GlobalSpeechContexts.h"
#include "../Core/Fire.h"
#include "../Renderer/mblur.h"
#include "../Vehicles/WaterLevel.h"
#include "garages.h"
#include "shopping.h"
#include "../FrontEnd/hud.h"
#include "script.h"
#include "../Task/TaskTypes.h"
#include "../Vehicles/Automobile.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Peds/population.h"
#include "../Vehicles/Bike.h"
#include "../Core/player.h"
#include "../Maths/Maths.h"
// Weapon.h and clothes.h here, ahead of Ped.h, are placed by the original's layout: gamelogic.obj's copies run
// Weapon.h's ~CWeapon and SetFirstPersonWeaponMode (4411a0, 4411b0), then CPedClothesDesc::GetModel (4411c0), then
// Ped.h's GetIsStanding (4411d0). With clothes.h alone here, Weapon.h comes in later, through Ped.h, so its copies
// follow GetModel; with Weapon.h alone here, clothes.h's old line (after pickups.h) puts GetModel ahead of the run
#include "../Weapons/Weapon.h"
#include "../Clothes/clothes.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Renderer/PostEffects.h"
// entryexits.h after PostEffects.h: the unit parses it itself (build.SHORT_PCH_UNITS), and the original's copy run
// has CEntryExitManager::ClearEntryExitStack (441200) after CPostEffects::EffectsOff (4411f0), last ahead of the
// file's own functions (an include fitted to the original's layout, #3751 fpa)
#include "entryexits.h"
#include "../Peds/PlayerPed.h"
#include "../Renderer/Streaming.h"
#include "../Vehicles/Vehicle.h"
#include "../Weapons/WeaponInfo.h"
#include "../Core/Renderer.h"

// The DirectX 9.0b SDK's headers (#3339's way to deps). The original's file has d3d9.h's 17 IIDs and ddraw.h's 16
// GUIDs, as <initguid.h> makes them (selectany), ahead of its MAX_HORIZ_MOUSE_ACCEL (859814): 859604-859814, ddraw.h's
// IID_IDirectDrawGammaControl first and d3d9.h's IID_IDirect3D9 last, cl's reverse definition order, so d3d9.h comes in
// first. Nothing reads them. After the game's headers, as the precompiled header writes the file's data last defined
// first, and these come out ahead of its header constants that way; entryexits.cpp's, the file before, can't have them
// after its strings, as cl writes a file's data ahead of its functions' COMDATs. <windows.h> comes in ahead of
// <initguid.h>, or its own headers' GUIDs (IID_IPrintDialogServices, GUID_DEVINTERFACE_*), which the exe doesn't have,
// would be made too
#ifndef PLATFORM_LINUX // the Linux port defines no DirectX GUIDs (docs/linux-port.md)
#include <windows.h>
#include <initguid.h>
#include <d3d9.h>
#include <ddraw.h>
#endif

// Maths.h's DEGTORAD and RADTODEG, which Android's file defines itself: libGTASA puts both of RADTODEG's operations at
// one column

// Android's definitions (its 63-90), in its order, which the original's .bss (96a840-96ab24) follows. Under the
// precompiled header the plain ones come out last defined first (f2PlayerStartHeading at 96a840 to ActivePlayers at
// 96a8b1), then those with a zero initialiser in definition order (bPlayersCannotTargetEachother at 96a8b2 to
// nPrintFocusHelpCounter at 96a8b8: class K, #3296), then the header constants and the constructed ones
// (SkipDestination at 96a8d4 to SavedWeaponSlots at 96a9b8). Nothing on PC reads ShortCutDropOffForMission (96a9a0),
// ShortCutDropOffOrientationForMission (96a848) or MissionDropOffReadyToBeUsed (96a844), but the original has them
UInt8 CGameLogic::ActivePlayers;
UInt8 CGameLogic::GameState;
UInt32 CGameLogic::TimeOfLastEvent;
bool CGameLogic::bPenaltyForDeathApplies = true;
bool CGameLogic::bPenaltyForArrestApplies = true;
Int32 CGameLogic::NumAfterDeathStartPoints;
CVector CGameLogic::AfterDeathStartPoints[MAX_AFTER_DEATH_START_POINTS];
float CGameLogic::AfterDeathStartPointOrientations[MAX_AFTER_DEATH_START_POINTS];
CVector CGameLogic::ShortCutDropOffForMission;
float CGameLogic::ShortCutDropOffOrientationForMission;
bool CGameLogic::MissionDropOffReadyToBeUsed;

// The functions are in libGTASA's definition order (its decl_lines, which Android's file follows)
void CGameLogic::InitAtStartOfGame()
{
    ActivePlayers = 1;

    NumAfterDeathStartPoints = 0;

    GameState = GAMESTATE_PLAYING;
    TimeOfLastEvent = 0;
}

void CGameLogic::ResetStuffUponResurrection()
{
    CPlayerInfo *pPlayerInfo = &CWorld::Players[CWorld::PlayerInFocus];

    CMessages::ClearMessages(false);
    CCarCtrl::ClearInterestingVehicleList();
    CWorld::ClearExcitingStuffFromArea(pPlayerInfo->GetPos(), RESTART_CLEAR_AREA_RANGE, true);
    PassTime(RESTART_PASS_TIME_MINUTES);
    RestorePlayerStuffDuringResurrection(pPlayerInfo->pPed, pPlayerInfo->pPed->GetPosition(),
                                         RADTODEG(pPlayerInfo->pPed->m_fCurrentHeading));
    SortOutStreamingAndMemory(pPlayerInfo->pPed->GetPosition(), pPlayerInfo->pPed->GetHeading());
    TheCamera.ResetCamShakeForce();
    TheCamera.SetMotionBlur(0, 0, 0, 0, 0);
    CPad::GetPad(0)->StopShaking(0);
    CReferences::RemoveReferencesToPlayer();
    CPad::GetPad(CWorld::PlayerInFocus)->DisablePlayerControls = 0;
    pPlayerInfo->pPed->ClearWeapons();  // PC only
    GameState = GAMESTATE_PLAYING;
    TimeOfLastEvent = 0;
}

void CGameLogic::Update()
{
    CPlayerInfo *pPlayerInfo;
    UInt32 TimeSinceEvent, OldTimeSinceEvent;
    float NewHeading;
    CVector vCurrentPos;

    CStats::UpdateRespectStat(0);
    CStats::UpdateSexAppealStat();

    for (Int32 P = 0; P < 2; P++)
    {
        pPlayerInfo = &CWorld::Players[P];
        if (pPlayerInfo->pPed && pPlayerInfo->PlayerState == CPlayerInfo::PLAYERSTATE_PLAYING)
        {
            const CTask *pTaskSimplest = pPlayerInfo->pPed->GetPedIntelligence()->GetTaskActiveSimplest();

            if (pPlayerInfo->pPed->GetPedState() == PED_DEAD ||
                (pPlayerInfo->pPed->GetPedState() == PED_DIE && pPlayerInfo->pPed->m_nPedFlags.bIsDyingStuck))
            {
                pPlayerInfo->pPed->ClearAdrenaline();
                pPlayerInfo->KillPlayer();
                GameState = GAMESTATE_DEATH;
                TimeOfLastEvent = CTimer::GetTimeInMilliseconds();
            }
            if (pPlayerInfo->pPed->GetPedState() == PED_ARRESTED)
            {
                pPlayerInfo->pPed->ClearAdrenaline();
                pPlayerInfo->ArrestPlayer();
                pPlayerInfo->pPed->Say(CONTEXT_GLOBAL_ARRESTED, ARRESTED_SPEECH_DELAY, 1.0f, true, true, true);
                GameState = GAMESTATE_ARREST;
                TimeOfLastEvent = CTimer::GetTimeInMilliseconds();
            }
        }
    }

    pPlayerInfo = &CWorld::Players[0];
    switch (GameState)
    {
    case GAMESTATE_PLAYING:
        break;
    case GAMESTATE_DEATH:
    {
        CWeaponEffects::ClearCrossHairs();

        OldTimeSinceEvent = CTimer::GetPreviousTimeInMilliseconds() - TimeOfLastEvent;
        TimeSinceEvent = CTimer::GetTimeInMilliseconds() - TimeOfLastEvent;

        // (rvs) PC tests TimeSinceEvent first and only then reads the previous time (442dc1/4430d5/443467). libGTASA's
        // order is the same: r15c compiles this `&&` to libGTASA's code, the OldTimeSinceEvent compare first (309:35,
        // here and at 429/633) and the TimeSinceEvent one at line 0, both at the `&&`'s column, and that column is the
        // same as the next test's (315:35, `TimeSinceEvent > 3000 &&`), which Android's `OldTimeSinceEvent <= 3000 &&`
        // order can't give (4 apart). Ours sit 6 columns left of libGTASA's on all six of these lines, as if the first
        // operand were spelt longer (counted with the literal 3000, now RESTART_WAIT_BEFORE_FADE). Was an RV note
        // (rvn), which read the source order from the instruction order
        if (TimeSinceEvent > RESTART_WAIT_BEFORE_FADE && OldTimeSinceEvent <= RESTART_WAIT_BEFORE_FADE)
        {
            TheCamera.SetFadeColour(0, 0, 0);
            TheCamera.Fade(RESTART_FADE_OUT_TIME, CCamera::FADE_OUT);
        }

        if (TimeSinceEvent > RESTART_WAIT_BEFORE_FADE && !TheCamera.m_bFading)
        {
            CVector Temp;

            if (bPenaltyForDeathApplies)
            {
                if (pPlayerInfo->bFreeHealthCare)
                {
                    pPlayerInfo->bFreeHealthCare = false;
                }
                else
                {
                    if (pPlayerInfo->Score > 0)
                    {
                        pPlayerInfo->Score = MAX(0, pPlayerInfo->Score - DEATH_HOSPITAL_FEE);
                    }
                    pPlayerInfo->pPed->ClearWeapons();  // PC only
                }
            }

            pPlayerInfo->PlayerState = CPlayerInfo::PLAYERSTATE_PLAYING;
            GameState = GAMESTATE_PLAYING;

            if (pPlayerInfo->pPed->m_nPedFlags.bInVehicle && pPlayerInfo->pPed->m_pMyVehicle)
            {
                if (pPlayerInfo->pPed->m_pMyVehicle->pDriver == pPlayerInfo->pPed)
                {
                    CLEAR_REFERENCE(pPlayerInfo->pPed->m_pMyVehicle->pDriver);
                    pPlayerInfo->pPed->m_pMyVehicle->pDriver = NULL;

                    if (pPlayerInfo->pPed->m_pMyVehicle->GetStatus() != STATUS_WRECKED)
                    {
                        pPlayerInfo->pPed->m_pMyVehicle->SetStatus(STATUS_ABANDONED);
                    }
                }
                else
                {
                    pPlayerInfo->pPed->m_pMyVehicle->RemovePassenger(pPlayerInfo->pPed);
                }
            }

            CMessages::ClearMessages(false);
            CHud::SetHelpMessage(NULL, true, false, false);
            CCarCtrl::ClearInterestingVehicleList();
            CGarages::CloseHideOutGaragesBeforeSave();
            CWorld::ClearExcitingStuffFromArea(pPlayerInfo->GetPos(), RESTART_CLEAR_AREA_RANGE, true);

            vCurrentPos = pPlayerInfo->pPed->GetPosition();
            if (pPlayerInfo->pPed->m_pLastEntryExit)
            {
                pPlayerInfo->pPed->m_pLastEntryExit->GetPositionRelativeToOutsideWorld(vCurrentPos);
            }

            CRestart::FindClosestHospitalRestartPoint(vCurrentPos, &Temp, &NewHeading);

            PassTime(RESTART_PASS_TIME_MINUTES);

            CWorld::Players[CWorld::PlayerInFocus].TimeLastEaten = 0;

            RestorePlayerStuffDuringResurrection(pPlayerInfo->pPed, Temp, NewHeading);

            SortOutStreamingAndMemory(pPlayerInfo->pPed->GetPosition(), pPlayerInfo->pPed->GetHeading());
            TheCamera.ResetCamShakeForce();
            TheCamera.SetMotionBlur(0, 0, 0, 0, 0);
            CPad::GetPad(0)->StopShaking(0);

            CReferences::RemoveReferencesToPlayer();

            CPad::GetPad(CWorld::PlayerInFocus)->DisablePlayerControls = 0;

            if (CRestart::bFadeInAfterNextDeath)
            {
                TheCamera.SetFadeColour(0, 0, 0);
                TheCamera.Fade(RESTART_FADE_IN_TIME, CCamera::FADE_IN);
            }
            else
            {
                CRestart::bFadeInAfterNextDeath = true;
            }
        }
        break;
    }
    case GAMESTATE_ARREST:
    {
        CWeaponEffects::ClearCrossHairs();

        OldTimeSinceEvent = CTimer::GetPreviousTimeInMilliseconds() - TimeOfLastEvent;
        TimeSinceEvent = CTimer::GetTimeInMilliseconds() - TimeOfLastEvent;

        if (TimeSinceEvent > RESTART_WAIT_BEFORE_FADE && OldTimeSinceEvent <= RESTART_WAIT_BEFORE_FADE)
        {
            TheCamera.SetFadeColour(0, 0, 0);
            TheCamera.Fade(RESTART_FADE_OUT_TIME, CCamera::FADE_OUT);
        }

        // once per arrest off a mission: one time in four, status 1 and the next of the 28 bust messages (1-28),
        // else status 2
        if (!CTheScripts::IsPlayerOnAMission() && !pPlayerInfo->m_nBustedAudioStatus)
        {
            Int32 RandomInt;

            RandomInt = CGeneral::GetRandomNumberInRange(0, BUSTED_AUDIO_CHANCE);
            if (RandomInt == 0)
            {
                pPlayerInfo->m_nBustedAudioStatus = 1;
                pPlayerInfo->m_nLastBustMessageNumber = (pPlayerInfo->m_nLastBustMessageNumber % NUM_BUST_MESSAGES) + 1;
            }
            else
            {
                pPlayerInfo->m_nBustedAudioStatus = 2;
            }
        }

        if (TimeSinceEvent >= RESTART_ARREST_WAIT && !TheCamera.m_bFading)
        {
            CVector Temp;

            pPlayerInfo->PlayerState = CPlayerInfo::PLAYERSTATE_PLAYING;
            GameState = GAMESTATE_PLAYING;

            Int32 Bribe;
            switch (pPlayerInfo->PlayerPedData.m_Wanted->m_WantedLevel)
            {
            case WANTED_LEVEL2:
                Bribe = ARREST_BRIBE_LEVEL2;
                break;
            case WANTED_LEVEL3:
                Bribe = ARREST_BRIBE_LEVEL3;
                break;
            case WANTED_LEVEL4:
                Bribe = ARREST_BRIBE_LEVEL4;
                break;
            case WANTED_LEVEL5:
                Bribe = ARREST_BRIBE_LEVEL5;
                break;
            case WANTED_LEVEL6:
                Bribe = ARREST_BRIBE_LEVEL6;
                break;
            default:
                Bribe = ARREST_BRIBE_DEFAULT;
                break;
            }

            if (bPenaltyForArrestApplies)
            {
                if (pPlayerInfo->bGetOutOfJailFree)
                {
                    pPlayerInfo->bGetOutOfJailFree = false;
                }
                else
                {
                    if (pPlayerInfo->Score > 0)
                    {
                        pPlayerInfo->Score = MAX(0, pPlayerInfo->Score - Bribe);
                    }
                    pPlayerInfo->pPed->ClearWeapons();
                }
            }

            if (pPlayerInfo->pPed->m_nPedFlags.bInVehicle && pPlayerInfo->pPed->m_pMyVehicle)
            {
                if (pPlayerInfo->pPed->m_pMyVehicle->pDriver == pPlayerInfo->pPed)
                {
                    CLEAR_REFERENCE(pPlayerInfo->pPed->m_pMyVehicle->pDriver);
                    pPlayerInfo->pPed->m_pMyVehicle->pDriver = NULL;

                    if (pPlayerInfo->pPed->m_pMyVehicle->GetStatus() != STATUS_WRECKED)
                    {
                        pPlayerInfo->pPed->m_pMyVehicle->SetStatus(STATUS_ABANDONED);
                    }
                }
                else
                {
                    pPlayerInfo->pPed->m_pMyVehicle->RemovePassenger(pPlayerInfo->pPed);
                }
            }

            CMessages::ClearMessages(false);
            CHud::SetHelpMessage(NULL, true, false, false);
            CCarCtrl::ClearInterestingVehicleList();
            CGarages::CloseHideOutGaragesBeforeSave();
            CWorld::ClearExcitingStuffFromArea(pPlayerInfo->GetPos(), RESTART_CLEAR_AREA_RANGE, true);

            vCurrentPos = pPlayerInfo->pPed->GetPosition();
            if (pPlayerInfo->pPed->m_pLastEntryExit)
            {
                pPlayerInfo->pPed->m_pLastEntryExit->GetPositionRelativeToOutsideWorld(vCurrentPos);
            }

            CRestart::FindClosestPoliceRestartPoint(vCurrentPos, &Temp, &NewHeading);

            PassTime(RESTART_PASS_TIME_MINUTES);

            RestorePlayerStuffDuringResurrection(pPlayerInfo->pPed, Temp, NewHeading);

            SortOutStreamingAndMemory(pPlayerInfo->pPed->GetPosition(), pPlayerInfo->pPed->GetHeading());
            TheCamera.ResetCamShakeForce();
            TheCamera.SetMotionBlur(0, 0, 0, 0, 0);
            CPad::GetPad(0)->StopShaking(0);

            CReferences::RemoveReferencesToPlayer();

            CPad::GetPad(CWorld::PlayerInFocus)->DisablePlayerControls = 0;

            if (CRestart::bFadeInAfterNextArrest)
            {
                TheCamera.SetFadeColour(0, 0, 0);
                TheCamera.Fade(RESTART_FADE_IN_TIME, CCamera::FADE_IN);
            }
            else
            {
                CRestart::bFadeInAfterNextArrest = true;
            }
        }
        break;
    }
    case GAMESTATE_FAILEDMISSION:
    case GAMESTATE_PASSEDMISSION:
    {
        OldTimeSinceEvent = CTimer::GetPreviousTimeInMilliseconds() - TimeOfLastEvent;
        TimeSinceEvent = CTimer::GetTimeInMilliseconds() - TimeOfLastEvent;

        if (TimeSinceEvent > RESTART_WAIT_BEFORE_FADE && OldTimeSinceEvent <= RESTART_WAIT_BEFORE_FADE)
        {
            TheCamera.SetFadeColour(0, 0, 0);
            TheCamera.Fade(RESTART_FADE_OUT_TIME, CCamera::FADE_OUT);
        }

        if (TimeSinceEvent > RESTART_WAIT_BEFORE_FADE && !TheCamera.m_bFading)
        {
            CVector Temp;

            pPlayerInfo->PlayerState = CPlayerInfo::PLAYERSTATE_PLAYING;
            GameState = GAMESTATE_PLAYING;

            if (pPlayerInfo->pPed->m_nPedFlags.bInVehicle && pPlayerInfo->pPed->m_pMyVehicle)
            {
                if (pPlayerInfo->pPed->m_pMyVehicle->pDriver == pPlayerInfo->pPed)
                {
                    CLEAR_REFERENCE(pPlayerInfo->pPed->m_pMyVehicle->pDriver);
                    pPlayerInfo->pPed->m_pMyVehicle->pDriver = NULL;

                    if (pPlayerInfo->pPed->m_pMyVehicle->GetStatus() != STATUS_WRECKED)
                    {
                        pPlayerInfo->pPed->m_pMyVehicle->SetStatus(STATUS_ABANDONED);
                    }
                }
                else
                {
                    pPlayerInfo->pPed->m_pMyVehicle->RemovePassenger(pPlayerInfo->pPed);
                }
            }

            CMessages::ClearMessages(false);
            CCarCtrl::ClearInterestingVehicleList();
            CGarages::CloseHideOutGaragesBeforeSave();
            CWorld::ClearExcitingStuffFromArea(pPlayerInfo->GetPos(), RESTART_CLEAR_AREA_RANGE, true);

            vCurrentPos = pPlayerInfo->pPed->GetPosition();
            if (pPlayerInfo->pPed->m_pLastEntryExit)
            {
                pPlayerInfo->pPed->m_pLastEntryExit->GetPositionRelativeToOutsideWorld(vCurrentPos);
            }

            CRestart::FindClosestPoliceRestartPoint(vCurrentPos, &Temp, &NewHeading);

            RestorePlayerStuffDuringResurrection(pPlayerInfo->pPed, Temp, NewHeading);

            SortOutStreamingAndMemory(pPlayerInfo->pPed->GetPosition(), pPlayerInfo->pPed->GetHeading());
            TheCamera.ResetCamShakeForce();
            TheCamera.SetMotionBlur(0, 0, 0, 0, 0);
            CPad::GetPad(0)->StopShaking(0);

            CReferences::RemoveReferencesToPlayer();

            CPad::GetPad(CWorld::PlayerInFocus)->DisablePlayerControls = 0;

            TheCamera.SetFadeColour(0, 0, 0);
            TheCamera.Fade(RESTART_FADE_IN_TIME, CCamera::FADE_IN);
        }
        break;
    }
    }
}

void CGameLogic::ForceDeathRestart()
{
    CPlayerInfo *pPlayerInfo = &CWorld::Players[CWorld::PlayerInFocus];

    pPlayerInfo->PlayerState = CPlayerInfo::PLAYERSTATE_HASDIED;
    GameState = GAMESTATE_DEATH;
    TimeOfLastEvent = CTimer::GetTimeInMilliseconds() - FORCE_DEATH_TIME_PAST_EVENT;
    TheCamera.SetFadeColour(0, 0, 0);
    TheCamera.Fade(FORCE_DEATH_FADE_OUT_TIME, CCamera::FADE_OUT);
}

void CGameLogic::SortOutStreamingAndMemory(const CVector &posn, float heading)
{
    CTimer::Stop();
    float farClip = CTimeCycle::FindFarClipForCoors(posn);
    RwCameraSetFarClipPlane(TheCamera, farClip);
    CStreaming::FlushRequestList();
    CStreaming::DeleteRwObjectsAfterDeath(posn);
    CStreaming::RemoveUnusedModelsInLoadedList();
    CGame::DrasticTidyUpMemory(true);
    CStreaming::LoadSceneCollision(posn);
    CRenderer::RequestObjectsInDirection(posn, heading, STRFLAG_LOADSCENE);
    CStreaming::LoadScene(posn);
    CTimer::Update();
}

void CGameLogic::RestorePlayerStuffDuringResurrection(CPlayerPed *pPlayerPed, CVector NewCoors, float NewHeading)
{
    CPlayerInfo *pPlayer;

    if (pPlayerPed->m_nHealth <= 0.0f)
        CStats::UpdateStatsOnRespawn();

    pPlayer = pPlayerPed->GetPlayerInfoForThisPlayerPed();
    pPlayerPed->m_nHealth = pPlayer->MaxHealth;
    pPlayerPed->m_nArmour = 0.0f;
    pPlayerPed->m_nFlags.bIsVisible = true;
    pPlayerPed->m_nTimeOfDeath = 0;
    pPlayerPed->m_nPedFlags.bDoBloodyFootprints = false;
    pPlayerPed->m_nPhysicalFlags.bRenderScorched = false;

    pPlayerPed->GetPlayerData()->m_nDrunkenness = 0;
    pPlayerPed->GetPlayerData()->m_bFadeDrunkenness = false;
    CMBlur::ClearDrunkBlur();
    pPlayerPed->GetPlayerData()->m_nDrugLevel = 0;

    pPlayerPed->ClearAdrenaline();
    pPlayerPed->ResetSprintEnergy();

    if (pPlayerPed->m_pFire)
    {
        pPlayerPed->m_pFire->m_bCreatedByScript = false;
        pPlayerPed->m_pFire->Extinguish();
        pPlayerPed->m_pFire = NULL;
    }

    pPlayerPed->m_PedAudioEntity.TurnOffJetPack();

    pPlayerPed->m_nPedFlags.bInVehicle = false;
    CLEAR_REFERENCE(pPlayerPed->m_pMyVehicle);
    pPlayerPed->m_pMyVehicle = NULL;

    pPlayerPed->GetPlayerWanted()->Reset();

    pPlayerPed->RestartNonPartialAnims();

    pPlayer->MakePlayerSafe(false, PLAYER_SAFE_EXTINGUISH_RANGE);

    pPlayerPed->m_nFlags.bRemoveFromWorld = false;
    pPlayerPed->ClearWeaponTarget();
    pPlayerPed->SetInitialState();
    pPlayerPed->m_acquaintances = CPedType::GetPedTypeAcquaintances(pPlayerPed->GetPedType());

    CCarCtrl::ClearInterestingVehicleList();

    pPlayerPed->Teleport(NewCoors + CVector(0.0f, 0.0f, 1.0f), false);
    pPlayerPed->SetMoveSpeed(0.0f, 0.0f, 0.0f);

    pPlayerPed->m_fCurrentHeading = DEGTORAD(NewHeading);
    pPlayerPed->m_fDesiredHeading = pPlayerPed->m_fCurrentHeading;
    pPlayerPed->SetHeading(DEGTORAD(NewHeading));

    CTheScripts::ClearSpaceForMissionEntity(NewCoors, pPlayerPed);
    CWorld::ClearExcitingStuffFromArea(NewCoors, RESTART_CLEAR_AREA_RANGE, true);
    pPlayerPed->RestoreHeadingRate();

    pPlayerPed->SetAreaCode(AREA_MAIN_MAP);
    pPlayerPed->m_pLastEntryExit = NULL;
    CEntryExitManager::ClearEntryExitStack();

    CGame::currArea = AREA_MAIN_MAP;
    CStreaming::RemoveBuildingsNotInArea(AREA_MAIN_MAP);

    TheCamera.SetCameraDirectlyBehindForFollowPed_CamOnAString();
    TheCamera.RestoreWithJumpCut();

    CReferences::RemoveReferencesToPlayer();
    CGarages::PlayerArrestedOrDied();
    CStats::SetStatValue(KILLS_SINCE_LAST_CHECKPOINT, 0.0f);

    CShopping::RemoveLoadedShop();

    CWorld::Remove(pPlayerPed);
    CWorld::Add(pPlayerPed);

    CHud::ResetWastedText();

    CStreaming::StreamZoneModels(NewCoors);
    CPostEffects::m_waterEnable = false;

    CTimeCycle::StopExtraColour(false);
    CPostEffects::EffectsOff();

    bool bRebuildPlayer = false;  // unused: libGTASA's DWARF (1188, const 0)
    CPedClothesDesc *pClothes = pPlayerPed->GetPlayerData()->m_pClothes;

    if (pClothes->GetModel(CLOTHES_EXTRA1))
    {
        pClothes->SetTextureAndModel((UInt32)0, (UInt32)0, CLOTHES_TEX_EXTRA1);
        CClothes::RebuildPlayer(pPlayerPed);
    }
    else
        CClothes::RebuildPlayerIfNeeded(pPlayerPed);

    CAudioZones::Update(true, NewCoors);
    AudioEngine.StopPoliceScanner(true);
    CWaterLevel::FindNearestWaterAndItsFlow();
    TheCamera.DistanceToWater = 99999.9f;
}

void CGameLogic::PassTime(UInt32 GameMinutes)
{
    Int32 Minutes;
    Int32 Hours;
    int32 Days;

    Minutes = CClock::GetGameClockMinutes() + GameMinutes;
    Hours = CClock::GetGameClockHours();
    Days = CClock::CurrentDay;

    while (Minutes >= 60)
    {
        Minutes -= 60;
        Hours++;
    }

    while (Hours >= 24)
    {
        Hours -= 24;
        Days++;
        if (Days > 7)
            Days = 1;
        CStats::IncrementStat(DAYS_PASSED, 1.0f);
    }

    CClock::SetGameClock(Hours, Minutes, Days);
    CPickups::PassTime(GameMinutes * PASS_TIME_PICKUP_MS_PER_MINUTE);
}

bool CGameLogic::IsPointWithinLineArea(CVector *pPointArray, Int32 NumPoints, CVector TestPoint)
{
    Int32 NumTimesLineCrossed = 0;

    for (Int32 C = 0; C < NumPoints; C++)
    {
        if (CCollision::Test2DLineAgainst2DLine(TestPoint.x, TestPoint.y, LINE_AREA_TEST_LINE_LENGTH, 0.0f,
                                                pPointArray[C].x, pPointArray[C].y,
                                                pPointArray[(C + 1) % NumPoints].x - pPointArray[C].x,
                                                pPointArray[(C + 1) % NumPoints].y - pPointArray[C].y))
            NumTimesLineCrossed++;
    }

    return NumTimesLineCrossed & 1;
}

static CVector AreaSanFran[NUM_AREA_SANFRAN_POINTS] = {
    CVector(28.0f, -3000.0f, 0.0f),   CVector(-30.0f, -1280.0f, 0.0f),  CVector(-148.0f, -911.0f, 0.0f),
    CVector(-487.0f, -372.0f, 0.0f),  CVector(-1028.0f, -424.0f, 0.0f), CVector(-1145.0f, 479.0f, 0.0f),
    CVector(-1461.0f, 1488.0f, 0.0f), CVector(-3000.0f, 1668.0f, 0.0f), CVector(-3000.0f, -3000.0f, 0.0f),
};

static CVector AreaLasVegas[NUM_AREA_LASVEGAS_POINTS] = {
    CVector(3000.0f, 535.0f, 0.0f),   CVector(1759.0f, 576.0f, 0.0f),   CVector(989.0f, 693.0f, 0.0f),
    CVector(-128.0f, 490.0f, 0.0f),   CVector(-845.0f, 707.0f, 0.0f),   CVector(-1477.0f, 1677.0f, 0.0f),
    CVector(-2154.0f, 2497.0f, 0.0f), CVector(-2971.0f, 2180.0f, 0.0f), CVector(-3000.0f, 3000.0f, 0.0f),
    CVector(3000.0f, 3000.0f, 0.0f),
};

float CGameLogic::CalcDistanceToForbiddenTrainCrossing(CVector Point, CVector Forward, bool bIgnoreSpeed,
                                                       CVector *pVecToBarrier)
{
    float MinDistance = 100000.0f, Dist;
    CVector Bridge;

    if (CStats::GetStatValue(CITIES_PASSED) == 0.0f)
    {
        Bridge = CVector(82.0f, -1021.0f, 0.0f);
        if (DotProduct(Bridge - Point, Forward) > 0.0f || bIgnoreSpeed)
        {
            Dist = (Point - Bridge).Magnitude2D();
            if (Dist < MinDistance)
            {
                MinDistance = Dist;
                *pVecToBarrier = Bridge - Point;
            }
        }
    }

    if (CStats::GetStatValue(CITIES_PASSED) == 1.0f)
    {
        Bridge = CVector(-1568.0f, 537.0f, 0.0f);
        if (DotProduct(Bridge - Point, Forward) > 0.0f || bIgnoreSpeed)
        {
            Dist = (Point - Bridge).Magnitude2D();
            if (Dist < MinDistance)
            {
                MinDistance = Dist;
                *pVecToBarrier = Bridge - Point;
            }
        }
    }

    if (CStats::GetStatValue(CITIES_PASSED) <= 1.0f)
    {
        Bridge = CVector(2770.0f, 277.0f, 0.0f);
        if (DotProduct(Bridge - Point, Forward) > 0.0f || bIgnoreSpeed)
        {
            Dist = (Point - Bridge).Magnitude2D();
            if (Dist < MinDistance)
            {
                MinDistance = Dist;
                *pVecToBarrier = Bridge - Point;
            }
        }
    }

    return MinDistance;
}

Int32 CGameLogic::FindCityClosestToPoint(CVector Point)
{
    float NearestDist = (Point - CVector(1670.0f, -1137.0f, 0.0f)).Magnitude2D();
    Int32 NearestCity = LEVEL_LOSANGELES;

    float TestDist = (Point - CVector(2161.0f, 2140.0f, 0.0f)).Magnitude2D();
    if (TestDist < NearestDist)
    {
        NearestDist = TestDist;
        NearestCity = LEVEL_LASVEGAS;
    }

    TestDist = (Point - CVector(-1810.0f, 884.0f, 0.0f)).Magnitude2D();
    if (TestDist < NearestDist)
    {
        NearestDist = TestDist;
        NearestCity = LEVEL_SANFRANCISCO;
    }

    return NearestCity;
}
