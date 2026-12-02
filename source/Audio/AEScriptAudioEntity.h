// Partial: declarations are added as decompiled units need them.
#pragma once

#include "AEAudioEntity.h"
#include "AEBasicDefinitions.h"
#include "AEDoorAudioEntity.h"
#include "AEExplosionAudioEntity.h"
#include "../Core/dma.h"
#include "../Maths/Vector.h"

class CAESound;
class CPhysical;
class CVector;

typedef struct
{
    CVector vAudioPosition;
    CPhysical *pAttachedPhysical;
    CAESound *pSound;
    tAudioEvent AudioEvent;
    int BankID;
    int SoundID;
} tMissionSlotSettings;

class CAEScriptAudioEntity : public CAEAudioEntity
{
    Bool8 m_bMiniGameOneShotTriggered;
    Bool8 m_bInACrane;
    Int8 m_nMeshGateTriggerCount;
    UInt32 m_nLastMiniGameLoopTriggerTimeMs;
    float m_fCraneVolume;
    float m_fCraneFrequencyScaling;
    float m_fMissionSoundEnvelopePhase;
    tMissionSlotSettings m_MissionSlotSettings[4];
    CPhysical *m_pCrane;
    CAEDoorAudioEntity m_DoorAudioEntity;
    CAEExplosionAudioEntity m_ExplosionAudioEntity;
public:
    CAEScriptAudioEntity()
    {
        m_nLastMiniGameLoopTriggerTimeMs = 0;
        m_nMeshGateTriggerCount = 0;
        m_bMiniGameOneShotTriggered = false;
        m_fCraneVolume = 0.0f;
        m_fCraneFrequencyScaling = 1.0f;
        m_pCrane = NULL;
        m_bInACrane = false;
        m_fMissionSoundEnvelopePhase = 0.0f;
    }
    ~CAEScriptAudioEntity() {}
    void Initialise();
    void Reset();
    void Service();
    void AddAudioEvent(tAudioEvent AudioEvent);
    virtual void UpdateParameters(CAESound *pSound, Int16 PlayTime);
    void PreloadMissionAudio(UInt8 Slot, tAudioEvent ScriptSlotAudioEvent);
    UInt8 GetMissionAudioLoadingStatus(UInt8 Slot);
    void PlayLoadedMissionAudio(UInt8 Slot);
    Bool8 IsMissionAudioSampleFinished(UInt8 Slot);
    tAudioEvent GetMissionAudioEvent(UInt8 Slot);
    CVector *GetMissionAudioPosition(UInt8 Slot);
    void ClearMissionAudio(UInt8 Slot);
    void SetMissionAudioPosition(UInt8 Slot, CVector &vPosition);
    void AttachMissionAudioToPhysical(UInt8 Slot, CPhysical *pPhysical);
    void ReportMissionAudioEvent(UInt16 Event, CVector &vPosition);
    void ReportMissionAudioEvent(UInt16 Event, CPhysical *pPhysical, float fVolumeOffsetdB, float fFrequencyScaling);
    tMissionSlotSettings *GetMissionSettings(int i) { return &m_MissionSlotSettings[i]; }
private:
    void ProcessMissionAudioEvent(UInt16 Event, CVector &vPosition, CPhysical *pPhysical, float fVolumeOffsetdB,
                                  float fFrequencyScaling);
    void PlayResidentSoundEvent(Int16 BankSlotID, Int16 BankID, Int16 SoundID, UInt16 Event, CVector &vPosition,
                                CPhysical *pPhysical, float fVolumeOffsetdB, float fFrequencyScaling,
                                Int16 StartPercentage, float fRolloff);
    void PlayMissionBankSound(UInt16 Event, CVector &vPosition, CPhysical *pPhysical, Int16 SoundID, UInt8 Slot,
                              Bool8 bInhibitOverlap, float fVolumeOffsetdB, float fRolloff, float fFrequencyScaling);
};
