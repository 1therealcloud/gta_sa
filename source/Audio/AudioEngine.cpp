#include <new>
// an audio header first, as Android's file has AudioEngine.h first: the original holds every constructor that inlines
// CAESound() to the end (the six entity constructors at 507450-5075b0, after ResumeAllSounds, then CAudioEngine()).
// CAESound() reaches the precompiled CVector(), and it waits when its body comes ahead of CVector()'s offset in the .pch,
// that is when the unit parses AESoundManager.h first. AudioEngine.h itself can't come ahead of Camera.h (below)
#include "AEFrontendAudioEntity.h"
// for MIN_HORIZONTAL_ACCEL: the original's file works it out at startup, before AudioEngine.h's handlingMgr.h constants (84d510)
#include "../Core/Camera.h"
// Android's includes too, though its file has them after AudioEngine.h (AEStreamingChannel.h after AESoundManager.h):
// only both of them, ahead of AudioEngine.h, let the destructor come out in the original's place (#3750)
#include "AEStreamingChannel.h"
#include "../Core/Physical.h"
// placed by the original's layout, not Android's list (its file gets AEScriptAudioEntity.h and AECollisionAudioEntity.h
// only through AudioEngine.h, and has AEGlobalWeaponAudioEntity.h after it): ahead of AudioEngine.h, as the original's
// destructors come (506b20-506cd0): ~CAEFrontendAudioEntity, ~CAEExplosionAudioEntity, ~CAEScriptAudioEntity,
// ~CAECollisionAudioEntity, ~CAEWeaponAudioEntity and ~CAEGlobalWeaponAudioEntity, then AudioEngine.h's
// ~CAEPedlessSpeechAudioEntity and ~CAudioEngine. The held constructors come in the same order (507450-5075b0)
#include "AEScriptAudioEntity.h"
#include "AECollisionAudioEntity.h"
#include "AEGlobalWeaponAudioEntity.h"
#include "AudioEngine.h"
#include "PC/GameAudioEvents.h"
#include "PC/SoundBankSlots.h"
#include "PC/SoundBanks.h"
#include "AEAmbienceTrackManager.h"
#include "AEAudioHardware.h"
#include "AECutsceneTrackManager.h"
#include "AERadioTrackManager.h"
#include "AESoundManager.h"
#include "AETwinLoopSoundManager.h"
#include "AEWeaponAudioEntity.h"
#include "AEWeatherAudioEntity.h"
#include "../Core/Timer.h"
#include "../Core/player.h"

#include "AEUserRadioTrackManager.h"
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "RadioStations.h"
#include "../Core/Stats.h"
#include "AEAudioUtility.h"
#include "AEPedAudioEntity.h"
#include "AEPedSpeechAudioEntity.h"
#include "AEVehicleAudioEntity.h"
#include "AEExplosionAudioEntity.h"
#include "AEDoorAudioEntity.h"
#include "AEFireAudioEntity.h"
#include "AEWaterCannonAudioEntity.h"
#include "AudioCollisionTypes.h"
#include "PC/GlobalSpeechContexts.h"
#include "../Core/FileMgr.h"
#include "../FrontEnd/loadingscreen.h"
#include "../Maths/Maths.h"
#include "PC/ModelToVoice.h"

CAudioEngine AudioEngine;

void CAudioEngine::Service()
{
    int TrackPlayTime;

    ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_WAKEUP_AMPLIFIER, 0.0f, 1.0f);

    if (TIMER_NOT_PAUSED)
        ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP_PAUSED, 0.0f, 1.0f);

    TrackPlayTime = AEAudioHardware.GetTrackPlayTime();
    AEAudioHardware.GetChannelPlayTimes(m_nAudioStreamClientHandle, NULL);

    if (m_bPlayingMissionCompleteTrack && TrackPlayTime == -4)
    {
        m_bStoppingMissionCompleteTrack = true;
    }
    else if (m_bStoppingMissionCompleteTrack && TrackPlayTime == -6)
    {
        m_bStoppingMissionCompleteTrack = false;

        if (IsVehicleRadioActive())
            AERadioTrackManager.StartRadio(CAEVehicleAudioEntity::StaticGetPlayerVehicleAudioSettingsForRadio());
    }

    AECutsceneTrackManager.Service(TrackPlayTime);
    AEAmbienceTrackManager.Service(TrackPlayTime);
    AERadioTrackManager.Service(TrackPlayTime);

    if (FindPlayerPed(0))
        m_pGlobalWeaponAudioEntity->ServiceAmbientGunFire();

    m_CollisionAudioEntity.Service();

    if (TIMER_PAUSED)
    {
        SetMusicFaderScalingFactor(1.0f);
        SetEffectsFaderScalingFactor(1.0f);
        SetNonStreamFaderScalingFactor(1.0f);
    }
    else
        SetNonStreamFaderScalingFactor(1.0f);

    m_ScriptAudioEntity.Service();
    CAEPedSpeechAudioEntity::Service();

    AESoundManager.Service();
}

void CAudioEngine::ServiceLoadingTune(float fVolume)
{
    float fCurrentEffectsFaderScalingFactor = AEAudioHardware.GetEffectsFaderScalingFactor();

    if (fVolume > fCurrentEffectsFaderScalingFactor)
        fVolume = MIN(fCurrentEffectsFaderScalingFactor + 0.005f, fVolume);
    SetEffectsFaderScalingFactor(fVolume);

    AESoundManager.Service();
}

Bool8 CAudioEngine::IsLoadingTuneActive()
{
    return m_FrontendAudioEntity.IsLoadingTuneActive();
}

void CAudioEngine::InitialisePostLoading()
{
    m_FrontendAudioEntity.AddAudioEvent(AUDIO_EVENT_FRONTEND_LOADING_TUNE_STOP, 0.0f, 1.0f);
    AudioEngine.Service();

    m_CollisionAudioEntity.InitialisePostLoading();

    m_pGlobalWeaponAudioEntity = new CAEGlobalWeaponAudioEntity;
    m_pGlobalWeaponAudioEntity->Initialise();

    while (!(AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_COLLISIONS, SND_BANK_SLOT_COLLISIONS) &&
             AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_BULLET_HITS, SND_BANK_SLOT_BULLET_HITS) &&
             AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_VEHICLE_GEN, SND_BANK_SLOT_VEHICLE_GEN) &&
             AEAudioHardware.IsSoundBankLoaded(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC) &&
             AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_FRONTEND_GAME, SND_BANK_SLOT_FRONTEND_GAME) &&
             AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_EXPLOSIONS, SND_BANK_SLOT_EXPLOSIONS) &&
             AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_WEAPONS, SND_BANK_SLOT_WEAPON_GEN) &&
             AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_DOORS, SND_BANK_SLOT_DOORS) &&
             AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_RAIN, SND_BANK_SLOT_WEATHER) &&
             AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_HORN, SND_BANK_SLOT_HORN_AND_SIREN) &&
             AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_SWIMMING, SND_BANK_SLOT_SWIMMING) &&
             AEAudioHardware.IsSoundBankLoaded(SND_BANK_GENRL_APACHE_D, SND_BANK_SLOT_COP_HELI)))
    {
        AEAudioHardware.Service();
    }
}

void CAudioEngine::Reset()
{
    AESoundManager.Service();

    if (IsRadioOn())
    {
        AERadioTrackManager.StopRadio(NULL, true);

        while (IsRadioOn())
        {
            AERadioTrackManager.Service(AEAudioHardware.GetTrackPlayTime());
            AEAudioHardware.Service();
        }
    }
    else if (IsAmbienceTrackActive())
    {
        StopAmbienceTrack(true);
        AEAmbienceTrackManager.StopSpecialMissionAmbienceTrack();
    }
    else if (AECutsceneTrackManager.IsCutsceneTrackActive())
    {
        AECutsceneTrackManager.StopCutsceneTrack();

        while (AECutsceneTrackManager.IsCutsceneTrackActive())
        {
            AECutsceneTrackManager.Service(AEAudioHardware.GetTrackPlayTime());
            AEAudioHardware.Service();
        }
    }

    m_CollisionAudioEntity.Reset();
    AERadioTrackManager.Reset();
    AEAmbienceTrackManager.Reset();

    ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP_PAUSED, 0.0f, 1.0f);
    ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP, 0.0f, 1.0f);
    m_FrontendAudioEntity.Reset();

    m_ScriptAudioEntity.Reset();

    if (m_pGlobalWeaponAudioEntity)
        m_pGlobalWeaponAudioEntity->Reset();

    CAEWeatherAudioEntity::StaticReset();

    CAEPedSpeechAudioEntity::Reset();

    AESoundManager.Reset();
    AESoundManager.Service();
    AESoundManager.PauseManually(true);

    m_nActiveRadioStationBeforeCutscene = -1;
    m_bPlayingMissionCompleteTrack = false;
    m_bStoppingMissionCompleteTrack = false;
}

void CAudioEngine::ResetStatistics()
{
}

void CAudioEngine::Restart()
{
    AESoundManager.PauseManually(false);
}

void CAudioEngine::Shutdown()
{
    if (IsRadioOn())
        AERadioTrackManager.StopRadio(NULL, true);
    else if (IsAmbienceTrackActive())
        StopAmbienceTrack(true);
    else if (AECutsceneTrackManager.IsCutsceneTrackActive())
        AECutsceneTrackManager.StopCutsceneTrack();

    m_CollisionAudioEntity.Reset();
    AERadioTrackManager.Reset();

    ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP_PAUSED, 0.0f, 1.0f);
    ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP, 0.0f, 1.0f);
    m_FrontendAudioEntity.Reset();

    m_ScriptAudioEntity.Reset();

    CAEWeatherAudioEntity::StaticReset();

    CAEPedSpeechAudioEntity::Reset();

    delete m_pGlobalWeaponAudioEntity;

    AESoundManager.Reset();
    AESoundManager.Terminate();

    AEAudioHardware.Terminate();

    delete[] CAEAudioEntity::m_pAudioEventVolumes;
    CAEAudioEntity::m_pAudioEventVolumes = NULL;

    userTracksStuff.Func4f2fb0();
}

void CAudioEngine::SetMusicMasterVolume(Int8 Volume)
{
    AEAudioHardware.SetMusicMasterScalingFactor(Volume * (1.0f / 64.0f));
}

void CAudioEngine::SetEffectsMasterVolume(Int8 Volume)
{
    AEAudioHardware.SetEffectsMasterScalingFactor(Volume * (1.0f / 64.0f));
}

void CAudioEngine::SetMusicFaderScalingFactor(float fScalingFactor)
{
    AEAudioHardware.SetMusicFaderScalingFactor(fScalingFactor);
}

void CAudioEngine::SetEffectsFaderScalingFactor(float fScalingFactor)
{
    AEAudioHardware.SetEffectsFaderScalingFactor(fScalingFactor);
}

void CAudioEngine::SetStreamFaderScalingFactor(float fScalingFactor)
{
    AEAudioHardware.SetStreamFaderScalingFactor(fScalingFactor);
}

void CAudioEngine::SetNonStreamFaderScalingFactor(float fScalingFactor)
{
    AEAudioHardware.SetNonStreamFaderScalingFactor(fScalingFactor);
}

void CAudioEngine::DisableEffectsLoading()
{
    AEAudioHardware.DisableEffectsLoading();
}

void CAudioEngine::EnableEffectsLoading()
{
    AEAudioHardware.EnableEffectsLoading();
}

void CAudioEngine::ReportFrontendAudioEvent(tAudioEvent AudioEvent, float fVolumeOffsetdB, float fFrequencyScaling)
{
    m_FrontendAudioEntity.AddAudioEvent(AudioEvent, fVolumeOffsetdB, fFrequencyScaling);
}

void CAudioEngine::ReportCollision(CEntity *pEntityA, CEntity *pEntityB, UInt8 SurfaceA, UInt8 SurfaceB,
                                   CVector &vPosition, CVector *pvNormal, float fImpulseMagnitude, float fRelVelSqr,
                                   Bool8 bForceOneShot, Bool8 bForceLooping)
{
    m_CollisionAudioEntity.ReportCollision(pEntityA, pEntityB, SurfaceA, SurfaceB, vPosition, pvNormal,
                                           fImpulseMagnitude, fRelVelSqr, bForceOneShot, bForceLooping);
}

void CAudioEngine::ReportBulletHit(CEntity *pHitEntity, UInt8 HitSurface, CVector &vPosition, float fAngleOfIncidence)
{
    m_CollisionAudioEntity.ReportBulletHit(pHitEntity, HitSurface, vPosition, fAngleOfIncidence);
}

void CAudioEngine::ReportObjectDestruction(CEntity *pEntity)
{
    m_CollisionAudioEntity.ReportObjectDestruction(pEntity);
}

void CAudioEngine::ReportGlassCollisionEvent(tAudioEvent AudioEvent, CVector &vPosition)
{
    m_CollisionAudioEntity.ReportGlassCollisionEvent(AudioEvent, vPosition, 0);
}

void CAudioEngine::ReportWaterSplash(CPhysical *pPhysical, float fForcedVolumeOffsetdB, Bool8 bForceSplash)
{
    m_CollisionAudioEntity.ReportWaterSplash(pPhysical, fForcedVolumeOffsetdB, bForceSplash);
}

void CAudioEngine::ReportWaterSplash(CVector vPosition, float fForcedVolumeOffsetdB)
{
    m_CollisionAudioEntity.ReportWaterSplash(vPosition, fForcedVolumeOffsetdB);
}

void CAudioEngine::ReportWeaponEvent(tAudioEvent AudioEvent, eWeaponType WeaponType, CPhysical *pParentPhysical)
{
    m_pGlobalWeaponAudioEntity->AddAudioEvent(AudioEvent, WeaponType, pParentPhysical);
}

void CAudioEngine::ReportDoorMovement(CPhysical *pDoor)
{
    m_GlobalDoorAudioEntity.AddAudioEvent(AUDIO_EVENT_ENTRY_EXIT_DOOR_MOVING, pDoor);
}

void CAudioEngine::StartRadio(Int8 Station, Int8 BassSetting)
{
    if (GetBeatTrackStatus() == CUTSCENE_TRACK_STOPPED)
        AERadioTrackManager.StartRadio(Station, BassSetting, 0.0f, false);
}

void CAudioEngine::StartRadio(tVehicleAudioSettings *pSettings)
{
    if (GetBeatTrackStatus() == CUTSCENE_TRACK_STOPPED)
        AERadioTrackManager.StartRadio(pSettings);
}

void CAudioEngine::StopRadio(tVehicleAudioSettings *pSettings, Bool8 bForceStop)
{
    AERadioTrackManager.StopRadio(pSettings, bForceStop);
}

void CAudioEngine::RetuneRadio(Int8 Station)
{
    if (GetBeatTrackStatus() == CUTSCENE_TRACK_STOPPED)
        AERadioTrackManager.RetuneRadio(Station);
}

void CAudioEngine::SetRadioAutoRetuneOnOff(Bool8 On)
{
    AERadioTrackManager.SetRadioAutoRetuneOnOff(On);
}

void CAudioEngine::SetBassEnhanceOnOff(Bool8 On)
{
    AERadioTrackManager.SetBassEnhanceOnOff(On);
}

void CAudioEngine::SetRadioBassSetting(Int8 Setting)
{
    AERadioTrackManager.SetBassSetting(Setting, 1.0f);
}

void CAudioEngine::InitialiseRadioStationID(Int8 Station)
{
    AERadioTrackManager.InitialiseRadioStationID(Station);
}

Bool8 CAudioEngine::IsRadioOn()
{
    return AERadioTrackManager.IsRadioOn();
}

Bool8 CAudioEngine::HasRadioRetuneJustStarted()
{
    return AERadioTrackManager.HasRadioRetuneJustStarted();
}

Bool8 CAudioEngine::IsRadioRetuneInProgress()
{
    return m_FrontendAudioEntity.IsRadioTuneSoundActive();
}

GxtChar *CAudioEngine::GetRadioStationName(Int8 Station)
{
    return AERadioTrackManager.GetRadioStationName(Station);
}

void CAudioEngine::GetRadioStationNameKey(Int8 Station, char *KeyName)
{
    AERadioTrackManager.GetRadioStationNameKey(Station, KeyName);
}

Int32 *CAudioEngine::GetRadioStationListenTimes()
{
    return AERadioTrackManager.GetRadioStationListenTimes();
}

void CAudioEngine::DisplayRadioStationName()
{
    AERadioTrackManager.DisplayRadioStationName();
}

Int8 CAudioEngine::GetCurrentRadioStationID()
{
    return AERadioTrackManager.GetCurrentRadioStationID();
}

Bool8 CAudioEngine::IsVehicleRadioActive()
{
    return AERadioTrackManager.IsVehicleRadioActive();
}

void CAudioEngine::PlayRadioAnnouncement(UInt32 AnnouncementID)
{
}

void CAudioEngine::PlayPreloadedCutsceneTrack()
{
    AECutsceneTrackManager.PlayPreloadedCutsceneTrack();
}

void CAudioEngine::StopCutsceneTrack(Bool8 bWaitForFinish)
{
    AECutsceneTrackManager.StopCutsceneTrack();

    if (bWaitForFinish)
    {
        while (AECutsceneTrackManager.IsCutsceneTrackActive())
        {
            AECutsceneTrackManager.Service(AEAudioHardware.GetTrackPlayTime());
            AEAudioHardware.Service();
        }

        if (m_nActiveRadioStationBeforeCutscene >= 0)
        {
            if (AERadioTrackManager.IsVehicleRadioActive())
                AERadioTrackManager.StartRadio(m_nActiveRadioStationBeforeCutscene, 0, 0.0f, false);
            m_nActiveRadioStationBeforeCutscene = -1;
        }
        else if (IsVehicleRadioActive())
        {
            AERadioTrackManager.StartRadio(CAEVehicleAudioEntity::StaticGetPlayerVehicleAudioSettingsForRadio());
        }
        m_bPlayingMissionCompleteTrack = false;
    }
    else
    {
        if (m_bPlayingMissionCompleteTrack)
        {
            m_bStoppingMissionCompleteTrack = true;
            m_bPlayingMissionCompleteTrack = false;
        }
    }
}

Bool8 CAudioEngine::IsCutsceneTrackActive()
{
    return AECutsceneTrackManager.IsCutsceneTrackActive();
}

Int8 CAudioEngine::GetCutsceneTrackStatus()
{
    return AECutsceneTrackManager.GetCutsceneTrackStatus();
}

void CAudioEngine::PreloadBeatTrack(Int16 BeatTrack)
{
    if (IsRadioOn())
    {
        m_nActiveRadioStationBeforeCutscene = AERadioTrackManager.GetCurrentRadioStationID();
        AERadioTrackManager.StopRadio(CAEVehicleAudioEntity::StaticGetPlayerVehicleAudioSettingsForRadio(), true);
        ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_RADIO_RETUNE_STOP, 0.0f, 1.0f);

        while (IsRadioOn())
        {
            AERadioTrackManager.Service(AEAudioHardware.GetTrackPlayTime());
            AEAudioHardware.Service();
        }
    }
    else if (IsAmbienceTrackActive())
    {
        StopAmbienceTrack(true);
    }
    else
    {
        if (AECutsceneTrackManager.IsCutsceneTrackActive())
            AECutsceneTrackManager.StopCutsceneTrack();

        while (AECutsceneTrackManager.IsCutsceneTrackActive())
        {
            AECutsceneTrackManager.Service(AEAudioHardware.GetTrackPlayTime());
            AEAudioHardware.Service();
        }
    }

    AECutsceneTrackManager.PreloadBeatTrack(BeatTrack, false);
}

Int8 CAudioEngine::GetBeatTrackStatus()
{
    return AECutsceneTrackManager.GetCutsceneTrackStatus();
}

void CAudioEngine::PlayPreloadedBeatTrack(Bool8 bIsMissionComplete)
{
    PlayPreloadedCutsceneTrack();
    m_bPlayingMissionCompleteTrack = bIsMissionComplete;
}

void CAudioEngine::StopBeatTrack()
{
    StopCutsceneTrack(true);
}

tBeatInfo *CAudioEngine::GetBeatInfo()
{
    AEAudioHardware.GetBeatInfo(&m_BeatInfo);
    return &m_BeatInfo;
}

// PC's tests the pointer, which Android's doesn't
bool CAudioEngine::IsBeatInfoPresent()
{
    tBeatInfo *beatInfo;
    beatInfo = GetBeatInfo();
    return beatInfo && beatInfo->bBeatInfoPresent;
}

void CAudioEngine::PauseBeatTrack(Bool8 On)
{
    AECutsceneTrackManager.PauseTrack(On);
}

Bool8 CAudioEngine::IsAmbienceTrackActive()
{
    return AEAmbienceTrackManager.IsAmbienceTrackActive();
}

void CAudioEngine::StopAmbienceTrack(Bool8 bWaitForFinish)
{
    AEAmbienceTrackManager.StopAmbienceTrack();

    if (bWaitForFinish)
    {
        while (IsAmbienceTrackActive())
        {
            AEAmbienceTrackManager.Service(AEAudioHardware.GetTrackPlayTime());
            AEAudioHardware.Service();
        }
    }
}

Bool8 CAudioEngine::DoesAmbienceTrackOverrideRadio()
{
    return AEAmbienceTrackManager.DoesAmbienceTrackOverrideRadio();
}

Bool8 CAudioEngine::IsAmbienceRadioActive()
{
    return AEAmbienceTrackManager.IsAmbienceRadioActive();
}

void CAudioEngine::PreloadMissionAudio(UInt8 Slot, tAudioEvent ScriptSlotAudioEvent)
{
    m_ScriptAudioEntity.PreloadMissionAudio(Slot, ScriptSlotAudioEvent);
}

UInt8 CAudioEngine::GetMissionAudioLoadingStatus(UInt8 Slot)
{
    return m_ScriptAudioEntity.GetMissionAudioLoadingStatus(Slot);
}

void CAudioEngine::PlayLoadedMissionAudio(UInt8 Slot)
{
    m_ScriptAudioEntity.PlayLoadedMissionAudio(Slot);
}

Bool8 CAudioEngine::IsMissionAudioSampleFinished(UInt8 Slot)
{
    return m_ScriptAudioEntity.IsMissionAudioSampleFinished(Slot);
}

tAudioEvent CAudioEngine::GetMissionAudioEvent(UInt8 Slot)
{
    return m_ScriptAudioEntity.GetMissionAudioEvent(Slot);
}

CVector *CAudioEngine::GetMissionAudioPosition(UInt8 Slot)
{
    return m_ScriptAudioEntity.GetMissionAudioPosition(Slot);
}

void CAudioEngine::ClearMissionAudio(UInt8 Slot)
{
    m_ScriptAudioEntity.ClearMissionAudio(Slot);
}

void CAudioEngine::SetMissionAudioPosition(UInt8 Slot, CVector &vPosition)
{
    m_ScriptAudioEntity.SetMissionAudioPosition(Slot, vPosition);
}

void CAudioEngine::AttachMissionAudioToPed(UInt8 Slot, CPed *pPed)
{
    m_ScriptAudioEntity.AttachMissionAudioToPhysical(Slot, (CPhysical *)pPed);
}

void CAudioEngine::AttachMissionAudioToObject(UInt8 Slot, CObject *pObject)
{
    m_ScriptAudioEntity.AttachMissionAudioToPhysical(Slot, (CPhysical *)pObject);
}

void CAudioEngine::AttachMissionAudioToPhysical(UInt8 Slot, CPhysical *pPhysical)
{
    m_ScriptAudioEntity.AttachMissionAudioToPhysical(Slot, pPhysical);
}

void CAudioEngine::ReportMissionAudioEvent(UInt16 Event, CVector &vPosition)
{
    m_ScriptAudioEntity.ReportMissionAudioEvent(Event, vPosition);
}

void CAudioEngine::ReportMissionAudioEvent(UInt16 Event, CObject *pObject)
{
    m_ScriptAudioEntity.ReportMissionAudioEvent(Event, (CPhysical *)pObject, 0.0f, 1.0f);
}

void CAudioEngine::ReportMissionAudioEvent(UInt16 Event, CPed *pPed)
{
    m_ScriptAudioEntity.ReportMissionAudioEvent(Event, (CPhysical *)pPed, 0.0f, 1.0f);
}

void CAudioEngine::ReportMissionAudioEvent(UInt16 Event, CVehicle *pVehicle)
{
    m_ScriptAudioEntity.ReportMissionAudioEvent(Event, (CPhysical *)pVehicle, 0.0f, 1.0f);
}

void CAudioEngine::ReportMissionAudioEvent(UInt16 Event, CPhysical *pPhysical, float fVolumeOffsetdB,
                                           float fFrequencyScaling)
{
    m_ScriptAudioEntity.ReportMissionAudioEvent(Event, pPhysical, fVolumeOffsetdB, fFrequencyScaling);
}

void CAudioEngine::SayPedless(tAudioEvent AudioEvent, Int16 GlobalSpeechContext, CEntity *pEntityAttachedTo,
                              UInt32 StartTimeDelay, float Probability, Bool8 OverideSilence, Bool8 bForceAudible,
                              Bool8 bFrontEnd)
{
    m_PedlessSpeechAudioEntity.AddSayEvent(AudioEvent, GlobalSpeechContext, pEntityAttachedTo, StartTimeDelay,
                                           Probability, OverideSilence, bForceAudible, bFrontEnd);
}

void CAudioEngine::StartLoadingTune()
{
    m_FrontendAudioEntity.AddAudioEvent(AUDIO_EVENT_FRONTEND_LOADING_TUNE_START, 0.0f, 1.0f);
    AESoundManager.Service();
}

void CAudioEngine::PauseAllSounds()
{
    AEAudioHardware.PauseAllSounds();
}

void CAudioEngine::ResumeAllSounds()
{
    AEAudioHardware.ResumeAllSounds();
}

#define AUDIO_EVENT_VOLUMES_SIZE 45401

signed char *CAEAudioEntity::m_pAudioEventVolumes;

Int16 CAEAudioHardware::AllocateChannels(UInt16 NumChannels)
{
    int ChannelsAllocated;

    // an early return when there aren't enough channels: the copy inlined into CAudioEngine::Initialise then keeps the
    // found-a-slot block right after the loop, as the original does
    if (NumChannels > m_nAvailableChannels || NumChannels < 1)
        return -1;

    // PC has 64 channels, where Android has 30
    // Android tests and steps by the array element itself. The original reads it once (movzx to 32 bits) and tests it
    // signed (jle) before adding the same register: an int local. On the element itself, even cast to int, cl folds
    // the <= 0 into an unsigned 16-bit test and reads the element again for the step
    for (int Channel = 0; Channel < 64;)
    {
        ChannelsAllocated = m_ClientChannelAllocationList[Channel];
        if (ChannelsAllocated <= 0)
        {
            m_ClientChannelAllocationList[Channel] = NumChannels;
            m_nAvailableChannels -= NumChannels;
            return Channel;
        }
        Channel += ChannelsAllocated;
    }

    return -1;
}

Bool8 CAERadioTrackManager::Initialise(int HardwareClientHandle)
{
    int i, i2;

    m_nHardwareClientHandle = HardwareClientHandle;
    m_nRadioStatus = RADIO_STOPPED;
    m_bStationChangePending = false;
    m_bDisplayNewStationName = false;

    memcpy(m_nStationListenTimes, CStats::GetFullFavoriteRadioStationList(), sizeof(m_nStationListenTimes));

    for (i = 0; i < NUM_RADIO_STATIONS; i++)
    {
        for (i2 = 0; i2 < 20; i2++)
            m_nMusicTrackIndexHistory[i][i2] = -1;
        for (i2 = 0; i2 < 8; i2++)
            m_nIdentIndexHistory[i][i2] = -1;
        for (i2 = 0; i2 < 40; i2++)
            m_nAdvertIndexHistory[i][i2] = -1;
        for (i2 = 0; i2 < 15; i2++)
            m_nDJBanterIndexHistory[i][i2] = -1;

        m_StationTrackingList[i].GameTimeWhenStartedMs = -1;
        m_StationTrackingList[i].GameTimeWhenStoppedMs = -1;
        m_StationTrackingList[i].GameClockDaysWhenStopped = -1;
        m_StationTrackingList[i].GameClockHoursWhenStopped = -1;
        m_StationTrackingList[i].OldPlayTimeMs = -1;
        for (i2 = 0; i2 < 3; i2++)
        {
            m_StationTrackingList[i].TrackingPeriodsMs[i2] = 0;
            m_StationTrackingList[i].OldTrackIDs[i2] = -1;
            m_StationTrackingList[i].OldTrackTypes[i2] = RADIO_TRACK_TYPE_NONE;
        }

        m_nTracksSinceLastAdvertOrDJList[i] = 0;
    }

    m_RequestedSettings.StationID = CAEAudioUtility::GetRandomNumberInRange(RS_CLASSIC_HIP_HOP, RS_OFF);
    m_RequestedSettings.BassSetting = BASS_NORMAL;
    m_RequestedSettings.TrackFlags = 2;  // not looped (STREAM_FLAG_LOOP); bit 1 isn't tested by the streaming code
    for (i2 = 0; i2 < 5; i2++)
    {
        m_RequestedSettings.MusicTrackIndices[i2] = -1;
        m_RequestedSettings.TrackIDs[i2] = -1;
        m_RequestedSettings.TrackTypes[i2] = RADIO_TRACK_TYPE_NONE;
    }
    m_RequestedSettings.PlayingTrackID = -1;
    m_RequestedSettings.PreviousTrackID = -1;
    m_RequestedSettings.PlayingTrackType = RADIO_TRACK_TYPE_NONE;
    m_RequestedSettings.PlayingTrackMusicTrackIndex = -1;
    m_RequestedSettings.PreviousTrackType = RADIO_TRACK_TYPE_NONE;
    m_RequestedSettings.PreviousMusicTrackIndex = -1;
    m_RequestedSettings.PlayTime = 0;
    m_RequestedSettings.TrackLengthMs = 0;

    m_ActiveSettings = m_RequestedSettings;

    m_nRetunesPending = 0;
    m_nPreviousRetunesPending = 0;
    m_nLastRetuneTimeMs = 0;
    m_nStationNameDisplayEndTimeMs = 0;
    m_nLastVehicleExitTimeMs = 0;
    m_nLastVehicleExitGameClockDays = -1;
    m_nLastVehicleExitGameClockHours = -1;
    m_nLastVehicleStationID = -1;
    m_bReadyToRetune = false;
    m_nLastPlayStartTimeMs = 0;
    m_nRetuneTimeMs = 0;
    m_nRetuneStationID = -1;
    m_bPlayRadioDuringPause = false;
    m_nScriptRetuneStationID = -1;
    m_bUseRadioAutoRetune = true;
    m_bUseBassEnhance = true;
    m_bPausedLastFrame = false;
    m_bRetuneStartedThisFrame = false;
    m_fDialogueRadioDuckingVolume = 0.0f;
    m_fDialogueRadioDuckingReleaseStep = 0.0f;

    m_numInvalidTracks = 0;
    m_lastRadioMode = userTracksStuff.GetPlayMode();

    return true;
}

Bool8 CAECutsceneTrackManager::Initialise(int HardwareClientHandle)
{
    m_nHardwareClientHandle = HardwareClientHandle;
    m_nCutsceneStatus = CUTSCENE_STOPPED;
    m_bStartCutscenePlayback = false;
    m_bManuallyPauseTrack = false;
    m_RequestedSettings.TrackFlags = 0;
    m_RequestedSettings.TrackID = -1;
    m_RequestedSettings.PlayingTrackID = -1;
    m_RequestedSettings.PlayTime = 0;
    m_RequestedSettings.TrackLengthMs = 0;
    return true;
}

Bool8 CAEAmbienceTrackManager::Initialise(int HardwareClientHandle)
{
    m_nHardwareClientHandle = HardwareClientHandle;
    m_nAmbienceStatus = AMBIENCE_STOPPED;
    m_fAmbienceVolume = AE_VOLUME_SILENT;
    m_fAmbienceFrequencyScalingFactor = 1.0f;
    m_RequestedSettings.TrackFlags = 3;  // looped (STREAM_FLAG_LOOP), and bit 1 as the radio's
    m_RequestedSettings.TrackID = -1;
    m_RequestedSettings.PlayingTrackID = -1;
    return true;
}

Bool8 CAESoundManager::Initialise()
{
    UInt16 AvailableChannels;
    Int16 i;

    AvailableChannels = AEAudioHardware.GetNumAvailableChannels();
    if (AvailableChannels <= 10)
        return false;

    m_AllocatedPhysicalChannels = AvailableChannels < MAX_VIRTUAL_SOUNDS ? AvailableChannels : MAX_VIRTUAL_SOUNDS;
    m_AudioHardwareHandle = AEAudioHardware.AllocateChannels(m_AllocatedPhysicalChannels);
    if (m_AudioHardwareHandle == -1)
        return false;

    m_PhysicallyPlayingSoundList = new CAEPhysicallyPlayingSound[m_AllocatedPhysicalChannels];
    m_ChannelPosition = new Int16[m_AllocatedPhysicalChannels];
    m_PrioritisedSoundList = new tSoundReference[m_AllocatedPhysicalChannels];

    for (i = 0; i < MAX_VIRTUAL_SOUNDS; i++)
    {
        m_VirtuallyPlayingSoundList[i].SetCurrentlyInUse(false);
        m_VirtuallyPlayingSoundList[i].SetPhysicallyPlaying(false);
    }

    for (i = 0; i < m_AllocatedPhysicalChannels; i++)
        m_PhysicallyPlayingSoundList[i].SetSoundReference(-1);

    m_TimeLastCalled = CTimer::GetTimeInMilliseconds();
    m_GamePausedLastFrame = false;
    m_TimeLastCalledUnpaused = 0;
    m_bManualPause = false;

    printf("Initialised SoundManager\n");

    return true;
}

void CAEAudioUtility::StaticInitialise()
{
    Int16 i;

    m_sfLogLookup[0][0] = 0.0f;
    m_sfLogLookup[0][1] = AE_VOLUME_SILENT;
    m_sfLogLookup[1][0] = 0.00001f;
    m_sfLogLookup[1][1] = AE_VOLUME_SILENT;

    for (i = 2; i < 50; i++)
    {
        float fRatio = 10.0f / CMaths::Pow(1.2f, 49 - i);
        m_sfLogLookup[i][0] = fRatio;
        m_sfLogLookup[1][1] = CMaths::Log10(fRatio);
    }

    // PC times the audio with the performance counter
    if (!QueryPerformanceFrequency(&Frequency))
        GetLastError();
    StartTimeInMilliseconds = 0;
    StartTimeInMilliseconds = GetCurrentTimeInMilliseconds();
}

void CAEPedAudioEntity::StaticInitialise()
{
    AEAudioHardware.LoadSoundBank(SND_BANK_FEET_GENERIC, SND_BANK_SLOT_FOOTSTEPS_GENERIC);
    AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_SWIMMING, SND_BANK_SLOT_SWIMMING);
}

void CAEPedSpeechAudioEntity::StaticInitialise()
{
    Int16 i;

    for (i = 0; i < 6; i++)
        s_PedSpeechSlots[i].Initialise();

    for (i = 0; i < 150; i++)
    {
        s_PhraseMemory[i][0] = -1;
        s_PhraseMemory[i][1] = -1;
    }

    s_NextSpeechSlot = 0;
    Reset();

    for (i = 0; i < CONTEXT_GLOBAL_END; i++)
        gGlobalSpeechContextNextPlayTime[i] =
            CTimer::GetTimeInMilliseconds() + CAEAudioUtility::GetRandomNumberInRange(3000, 7000);

    s_pConversationPed1 = NULL;
    s_pConversationPed2 = NULL;
    s_pConversationPedSlot1 = -1;
    s_pConversationPedSlot2 = -1;
    s_bPedConversationHappening = false;
    for (i = 0; i < 4; i++)
    {
        s_Conversation[i][0] = -1;
        s_Conversation[i][1] = -1;
    }
    s_NextSpeechSlot = 0;
    s_bAllSpeechDisabled = false;
    s_bAPlayerSpeaking = false;
    s_bForceAudible = false;
    s_nCJMoodOverrideTime = 0;
    s_nCJBasicMood = -1;
    s_nCJGangBanging = -1;
    s_nCJFat = -1;
    s_nCJWellDressed = -1;
}

void CAEVehicleAudioEntity::StaticInitialise()
{
    Int16 i;

    for (i = 0; i < 10; i++)
    {
        s_DummyEngineSlots[i].BankId = -1;
        s_DummyEngineSlots[i].NumberOfUsers = 0;
    }

    AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_VEHICLE_GEN, SND_BANK_SLOT_VEHICLE_GEN);
    AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_APACHE_D, SND_BANK_SLOT_COP_HELI);
    AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_HORN, SND_BANK_SLOT_HORN_AND_SIREN);

    s_pVehicleAudioSettingsForRadio = NULL;
    s_pPlayerAttachedForRadio = NULL;
    s_pPlayerDriver = NULL;
    s_NextDummyEngineSlot = 0;
    s_HelicoptorsDisabled = false;
}

void CAEExplosionAudioEntity::StaticInitialise()
{
    AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_EXPLOSIONS, SND_BANK_SLOT_EXPLOSIONS);
}

void CAEWeatherAudioEntity::StaticInitialise()
{
    AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_RAIN, SND_BANK_SLOT_WEATHER);
}

void CAEDoorAudioEntity::StaticInitialise()
{
    AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_DOORS, SND_BANK_SLOT_DOORS);
}

void CAEFireAudioEntity::StaticInitialise()
{
    AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_EXPLOSIONS, SND_BANK_SLOT_EXPLOSIONS);
}

void CAEWaterCannonAudioEntity::StaticInitialise()
{
}

void CAEFrontendAudioEntity::Initialise()
{
    m_LastPickupEventFrame = 0;
    m_LastPartMissionCompleteEventFrame = 0;
    m_LastBulletPassEventFrame = 0;
    m_BulletPassCount = 0;
    m_BulletPassBank = SND_BANK_GENRL_BULLET_PASS_1;
    m_nLastRetuneSoundID = -1;
    m_nResprayStartTimeMs = 0;
    m_nLastFrontendTimerCountTimeMs = 0;
    m_bWakeupAmplifierEventTriggered = false;
    m_pWakeupAmplifierSound = NULL;

    AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_FRONTEND_MENU, SND_BANK_SLOT_FRONTEND_MENU);
    AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_FRONTEND_GAME, SND_BANK_SLOT_FRONTEND_GAME);
    AEAudioHardware.LoadSoundBank(SND_BANK_GENRL_BULLET_PASS_1, SND_BANK_SLOT_BULLET_PASS);

    m_nLoadingTrackIndex = CAEAudioUtility::GetRandomNumberInRange(0, 3);
    // the loading screen music borrows the collision and weapon slots
    AEAudioHardware.LoadSound(SND_BANK_GENRL_LOADING, m_nLoadingTrackIndex * 2, SND_BANK_SLOT_COLLISIONS);
    AEAudioHardware.LoadSound(SND_BANK_GENRL_LOADING, 2 * m_nLoadingTrackIndex + 1, SND_BANK_SLOT_WEAPON_GEN);
}

void CAEScriptAudioEntity::Initialise()
{
    for (int i = 0; i < 4; i++)
    {
        m_MissionSlotSettings[i].AudioEvent = -1;
        m_MissionSlotSettings[i].BankID = -1;
        m_MissionSlotSettings[i].SoundID = -1;
        m_MissionSlotSettings[i].vAudioPosition = CVector(AE_NO_AUDIO_POSITION, AE_NO_AUDIO_POSITION, AE_NO_AUDIO_POSITION);
        m_MissionSlotSettings[i].pAttachedPhysical = NULL;
        m_MissionSlotSettings[i].pSound = NULL;
    }
}

void CAECollisionAudioEntity::Initialise()
{
    int i;

    m_nActiveCollisionSounds = 0;
    for (i = 0; i < 300; i++)
    {
        m_CollisionSoundList[i].pEntityA = NULL;
        m_CollisionSoundList[i].pEntityB = NULL;
        m_CollisionSoundList[i].SurfaceA = AE_SURFACE_TYPE_LAST;
        m_CollisionSoundList[i].SurfaceB = AE_SURFACE_TYPE_LAST;
        m_CollisionSoundList[i].pSound = NULL;
        m_CollisionSoundList[i].SoundStatus = COLLISION_SOUND_INACTIVE;
        m_CollisionSoundList[i].LoopStopTimeMs = 0;
    }

    for (i = 0; i < AE_SURFACE_TYPE_LAST; i++)
        m_CollisionSoundIDHistory[i] = -1;
    m_nLastBulletHitSoundID = -1;
}

// The handle is an int, as Android has it; AllocateChannels' early return and the cutscene manager's TrackFlags
// stored before TrackID give their inlined copies the original's layout and order.
Bool8 CAudioEngine::Initialise()
{
    s_native hFile = 0;
    int BytesRead = 0;

    CLoadingScreen::Pause();

    if (!AEAudioHardware.Initialise())
        return false;

    m_nAudioStreamClientHandle = AEAudioHardware.AllocateChannels(1);

    // PC stops if the radio doesn't start
    if (!AERadioTrackManager.Initialise(m_nAudioStreamClientHandle))
        return false;

    if (!AECutsceneTrackManager.Initialise(m_nAudioStreamClientHandle))
        return false;

    if (!AEAmbienceTrackManager.Initialise(m_nAudioStreamClientHandle))
        return false;

    if (!AESoundManager.Initialise())
        return false;

    CAEAudioEntity::m_pAudioEventVolumes = new signed char[AUDIO_EVENT_VOLUMES_SIZE];

    hFile = CFileMgr::OpenFile("AUDIO\\CONFIG\\EVENTVOL.DAT", "r");
    if (!hFile)
        return false;

    BytesRead = CFileMgr::Read(hFile, (char *)CAEAudioEntity::m_pAudioEventVolumes, AUDIO_EVENT_VOLUMES_SIZE);
    if (BytesRead != AUDIO_EVENT_VOLUMES_SIZE)
    {
        CFileMgr::CloseFile(hFile);
        return false;
    }
    CFileMgr::CloseFile(hFile);

    m_FrontendAudioEntity.Initialise();

    SetEffectsFaderScalingFactor(0.0f);

    CAEAudioUtility::StaticInitialise();
    CAEPedAudioEntity::StaticInitialise();
    CAEPedSpeechAudioEntity::StaticInitialise();
    CAEVehicleAudioEntity::StaticInitialise();
    CAEExplosionAudioEntity::StaticInitialise();
    CAEWeatherAudioEntity::StaticInitialise();
    CAEDoorAudioEntity::StaticInitialise();
    CAEFireAudioEntity::StaticInitialise();
    CAEWaterCannonAudioEntity::StaticInitialise();
    m_ScriptAudioEntity.Initialise();
    m_PedlessSpeechAudioEntity.Initialise();
    m_CollisionAudioEntity.Initialise();

    m_nActiveRadioStationBeforeCutscene = -1;
    m_bPlayingMissionCompleteTrack = false;
    m_bStoppingMissionCompleteTrack = false;

    CLoadingScreen::Continue();

    return true;
}
