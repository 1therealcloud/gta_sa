// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "../Templates/LinkList.h"

class CDirectory;
class CEntity;
class CLoadedCarGroup;
class CPtrList;
// .img files streamed from; was 8, too few for sa-mp's extra images plus player.img
#define STREAMING_MAX_IMAGES 16

struct CStreamingFile;
class CStreamingInfo;
class CVector;

// CStreamingInfo's flags
enum
{
    STRFLAG_ONHARDDRIVE = 0x1,
    STRFLAG_DONTDELETE = 0x2,
    STRFLAG_MISSION_REQUIRED = 0x4,
    STRFLAG_FORCE_LOAD = 0x8,
    STRFLAG_PRIORITY_LOAD = 0x10,
    STRFLAG_LOADSCENE = 0x20,
    STRFLAG_READFROMHD = 0x40,
    STRFLAG_CPU_TEXTURE = 0x80,
};

#define RESOURCE_ID_TXD 20000
#define RESOURCE_ID_COL 25000
#define RESOURCE_ID_IPL 25255
#define RESOURCE_ID_DAT 25511
#define RESOURCE_ID_IFP 25575
#define RESOURCE_ID_RRR 25755
#define RESOURCE_ID_SCM 26230
#define RESOURCE_ID_LISTS 26312
#define NUM_RESOURCE_IDS 26316

// the streaming channels (CdStream's first two) and the models one channel's read can hold
#define NUM_STREAMING_CHANNELS 2
#define NUM_STREAMING_CHANNEL_MODELS 16

// CStreamingInfo::m_status
enum
{
    STRINFO_NOTLOADED,
    STRINFO_LOADED,
    STRINFO_LOADREQUESTED,
    STRINFO_LOADING,
    STRINFO_LOADING_LARGEFILE,
};

// 0x14 bytes: LoadEverythingBecauseCutsceneDeletedAllOfIt indexes ms_aInfoForModel with that stride, and reads m_flags at 6
class CStreamingInfo
{
    int16 m_nextIndex;
    int16 m_prevIndex;
    int16 m_nextModelOnCd;
    uint8 m_flags;
    uint8 m_image;
    uint32 m_cdPosn;
    uint32 m_cdSize;
    uint8 m_status;
    static CStreamingInfo *ms_pArrayBase;
    friend class CStreaming;
public:
    void Init();
    int32 GetStatus() { return m_status; }
    void SetStatus(int32 status) { m_status = status; }
    void ClearFlags() { m_flags = 0; }
    uint8 GetFlags() { return m_flags; }
    void ClearFlag(int32 flag) { m_flags &= ~flag; }
    void SetFlag(int32 flag) { m_flags |= flag; }
    uint8 IsFlagSet(int32 flag) { return m_flags & flag; }
    void AddToList(CStreamingInfo *pListHead);
    void RemoveFromList();
    CStreamingInfo *GetNext();
    CStreamingInfo *GetPrev();
    bool InList();
    uint32 GetCdPosn();
    uint32 GetCdSize();
    bool GetCdPosnAndSize(uint32 &posn, uint32 &size);
    void SetCdPosnAndSize(uint32 posn, uint32 size);
    int16 GetNextModelOnCd() { return m_nextModelOnCd; }
    void SetNextModelOnCd(int16 next) { m_nextModelOnCd = next; }
    void SetCdImage(int32 image) { m_image = image; }
    static void SetArrayBase(CStreamingInfo *pBase) { ms_pArrayBase = pBase; }
};

struct CStreamingFile
{
    char m_name[40];
    bool m_bRegister;
    int32 m_lsn;
};

class CStreaming
{
    friend class CStreamingInfo;
public:
    enum Status
    {
        STATUS_IDLE,
        STATUS_LOADING,
        STATUS_LOADING_LARGEFILE,
        STATUS_ERROR,
    };
    struct StreamChannel
    {
        int32 currentLoading[NUM_STREAMING_CHANNEL_MODELS];
        int32 bufferOffset[NUM_STREAMING_CHANNEL_MODELS];
        CStreaming::Status status;
        int32 loadTime;
        int32 loadStart;
        int32 loadSize;
        int32 attempts;
        int32 error;
    };
    static void Init();
    static void Init2();
    static void ReadIniFile();
    static void ReInit();
    static void Update();
    static bool IsInitialised();
    static void InitImageList();
    static int32 AddImageToList(const char *pImageName, bool bRegisterFiles);
    static void UpdateForAnimViewer();
    static void Shutdown();
    static void DisableStreaming() { ms_disableStreaming = true; }
    static void EnableStreaming() { ms_disableStreaming = false; }
    static bool IsStreamingDisabled() { return ms_disableStreaming; }
    static bool HasModelLoaded(int32 index) { return ms_aInfoForModel[index].GetStatus() == STRINFO_LOADED; }
    static uint32 GetModelFlags(int32 index) { return ms_aInfoForModel[index].GetFlags(); }
    static bool IsObjectInCdImage(int32 index);
    static int32 GetNumberModelsRequested() { return ms_numModelsRequested; }
    static void ClearFlagForAll(uint32 flag);
    static char *GetStreamingBuffer() { return ms_pStreamingBuffer[0]; }
    // returns the size in bytes
    static int32 GetStreamingBufferSize() { return ms_streamingBufferSize << 12; }
    static bool IsVeryBusy();
    static void DeleteFarAwayRwObjects(const CVector &posn);
    static void DeleteAllRwObjects();
    static void DeleteRwObjectsAfterDeath(const CVector &posn);
    static void AddModelsToRequestList(const CVector &posn, uint32 reqFlag);
    static void AddLodsToRequestList(const CVector &posn, uint32 reqFlag);
    static void InstanceLoadedModels(const CVector &posn);
    static void RequestModel(int32 index, int32 flags);
    static void RemoveModel(int32 index);
    static void RemoveAllUnusedModels();
    static void RemoveUnusedModelsInLoadedList();
    static void LoadAllRequestedModels(bool bPriorityRequestsOnly);
    static void LoadRequestedModels();
    static void RequestFilesInChannel(int32 ch);
    static void FlushChannels();
    static void FlushRequestList();
    static void LoadScene(const CVector &posn);
    static void LoadSceneCollision(const CVector &posn);
    static void SetModelIsDeletable(int32 index);
    static void SetModelTxdIsDeletable(int32 index);
    static void SetMissionDoesntRequireModel(int32 index);
    static void RequestSpecialModel(int32 index, const char *pName, int32 flags);
    static void RequestPlayerSection(int32 index, const char *pName, int32 flags);
    static void RequestFile(int32 index, int32 posn, int32 size, int32 image, int32 flags);
    static void MakeSpaceFor(int32 bytes);
    static void ImGonnaUseStreamingMemory();
    static void IHaveUsedStreamingMemory();
    static void UpdateMemoryUsed();
    static void RemoveBigBuildings();
    static void RequestBigBuildings(const CVector &posn);
    static void RemoveBuildingsNotInArea(int32 area);
    static void RequestAllModels();
    static void RequestModelStream(int32 ch);
    static void PurgeRequestList();
    static int32 GetDefaultCopModel();
    static int32 GetDefaultCopCarModel(Bool bNoBikes);
    static void StreamCopModels(int32 level);
    static void DisableCopBikes(bool disable);
    static int32 GetDefaultMedicModel();
    static int32 GetDefaultAmbulanceModel();
    static int32 GetDefaultFiremanModel();
    static int32 GetDefaultFireEngineModel();
    static int32 GetDefaultCabDriverModel();
    static bool StreamAmbulanceAndMedic(bool bInMemory);
    static bool StreamFireEngineAndFireman(bool bInMemory);
    static void StreamZoneModels(const CVector &posn);
    static void LoadInitialPeds();
    static void RemoveInappropriatePedModels();
    static void RequestSpecialChar(int32 index, const char *pName, int32 flags);
    static bool HasSpecialCharLoaded(int32 index);
    static void SetSpecialCharIsDeletable(int32 index);
    static void SetMissionDoesntRequireSpecialChar(int32 index);
    static void ReclassifyLoadedCars();
    static bool IsCarModelNeededInCurrentZone(Int32 MI);
    static void RemoveCurrentZonesModels();
    static bool RemoveLoadedZoneModel();
    static void StreamPedsIntoRandomSlots(Int32 *pMI);
    static void RemoveDodgyPedsFromRandomSlots();
    static void LoadInitialVehicles();
    static bool CarIsCandateForRemoval(Int32 MI);
    static bool RemoveLoadedVehicle();
    static void RemoveCarModel(Int32 modelId);
    static void SetLoadVehiclesInLoadScene(bool bLoad);
    static void LoadInitialWeapons();
    // the txd pair
    static void RequestTxd(int32 index, int32 flags);  // named as the groups below
    static void RemoveTxd(int32 index) { RemoveModel(index + RESOURCE_ID_TXD); }  // as RequestTxd
    static void RequestCollisionModels(int32 index, int32 flags) { RequestModel(index + RESOURCE_ID_COL, flags); }
    static void RemoveCollisionModels(int32 index) { RemoveModel(index + RESOURCE_ID_COL); }
    static uint32 GetCollisionFlags(int32 index) { return GetModelFlags(index + RESOURCE_ID_COL); }
    static void RequestIpl(int32 index, int32 flags) { RequestModel(index + RESOURCE_ID_IPL, flags); }
    static void RemoveIpl(int32 index) { RemoveModel(index + RESOURCE_ID_IPL); }
    static uint32 GetIplFlags(int32 index) { return GetModelFlags(index + RESOURCE_ID_IPL); }
    static void RequestPathRegion(int32 index, int32 flags) { RequestModel(index + RESOURCE_ID_DAT, flags); }
    static void RemovePathRegion(int32 index) { 0 ? RemoveScript(index) : RemoveModel(index + RESOURCE_ID_DAT); }
    static void RequestAnimations(int32 index, int32 flags) { RequestModel(index + RESOURCE_ID_IFP, flags); }
    static void RemoveAnimations(int32 index) { RemoveModel(index + RESOURCE_ID_IFP); }
    static void SetAnimationsAreDeletable(int32 index) { SetModelIsDeletable(index + RESOURCE_ID_IFP); }
    static void SetMissionDoesntRequireAnimations(int32 index)
    {
        SetMissionDoesntRequireModel(index + RESOURCE_ID_IFP);
    }
    static void RequestScript(int32 index, int32 flags) { RequestModel(index + RESOURCE_ID_SCM, flags); }
    static void RemoveScript(int32 index) { RemoveModel(index + RESOURCE_ID_SCM); }
    static bool HasScriptLoaded(int32 index) { return HasModelLoaded(index + RESOURCE_ID_SCM); }
    static void SetMissionDoesntRequireScript(int32 index) { SetMissionDoesntRequireModel(index + RESOURCE_ID_SCM); }
    static void RequestVehicleUpgrade(int32 modelId, int32 flags);
    static bool HasVehicleUpgradeLoaded(int32 modelId);
    static CLink<CEntity *> *AddEntity(CEntity *pEntity);
    static void RenderEntity(CLink<CEntity *> *pLink);
    static void StartRenderEntities();
    static void RemoveEntity(CLink<CEntity *> *pLink);
    static bool DeleteLeastUsedEntityRwObject(bool bVisibleOnly, uint32 ignoreFlags);
    static bool Save();
    static bool Load();
    static int32 GetDiscInDrive();
    static void ForceLayerToRead(int32 layer);
    static uint32 ms_memoryAvailable;
    static void PossiblyStreamCarOutAfterCreation(Int32 MI);
    static bool WeAreTryingToPhaseVehicleOut(Int32 MI);
    static void ClearSlots(Int32 SlotsToClear);
    static void StreamPedsForInterior(Int32 InteriorType);
    static Int32 FindMIPedSlotForInterior(Int32 Slot);
    static int32 GetGta3ImageIndex();
    static void LoadCdDirectory();
    static void LoadCdDirectory(const char *pDirName, int32 imgIndex);
    static void DeleteRwObjectsInSectorList(CPtrList &list, Int32 x = -1, Int32 y = -1);
    static void ProcessEntitiesInSectorList(CPtrList &list, float CenterX, float CenterY, float MinX, float MinY,
                                            float MaxX, float MaxY, float radius, uint32 reqFlag);
    static void ProcessEntitiesInSectorList(CPtrList &list, uint32 reqFlag);
    static void InstanceLoadedModelsInSectorList(CPtrList &list);
    static bool RemoveLeastUsedModel(uint32 ignoreFlags);
    static void DeleteRwObjectsBehindCamera(int32 memory);
    static bool DeleteRwObjectsBehindCameraInSectorList(CPtrList &list, int32 memory);
    static bool DeleteRwObjectsNotInFrustumInSectorList(CPtrList &list, int32 memory);
    static bool AreAnimsUsedByRequestedModels(int32 index);
    static bool IsTxdUsedByRequestedModels(int32 txd);
    // removes unreferenced txds until memory is free
    static bool RemoveUnusedTxds(int32 memory);
    // removes loaded txds from the least used until memory is free
    static bool RemoveLeastUsedTxds(int32 memory);
    static void RemoveModelsNotVisibleFromCullzone();
    static void RemoveModelsNotVisibleFromCullzoneInSectorList(CPtrList &list);
    static int32 GetCdImageOffset(int32 cdPosn);
    static int32 GetNextFileOnCd(int32 cdPosn, bool bUsePriority);
    static bool ProcessLoadingChannel(int32 ch);
    static bool ConvertBufferToObject(char *pBuffer, int32 index, int32 ch);
    static bool FinishLoadingLargeFile(char *pBuffer, int32 index);
    static void RetryLoadFile(int32 ch);
    static bool PlayerIsFlyingFast();
    static void StreamVehiclesAndPeds_Always(const CVector &posn);
    static void StreamVehiclesAndPeds();
    static bool AddToLoadedVehiclesList(int32 MI);
private:
    static bool ms_disableStreaming;
public:
    static CStreamingInfo ms_aInfoForModel[NUM_RESOURCE_IDS];
private:
    static uint32 ms_imageOffsets[6];
    static uint32 ms_imageSizes[6];
    static uint32 ms_interiorImageOffsets[2];
    static uint32 ms_imageSize;
    static uint32 ms_lastImageRead;
    static CStreamingInfo *ms_pStartLoadedList;
    static CStreamingInfo *ms_pEndLoadedList;
    static CStreamingInfo *ms_pStartRequestedList;
    static CStreamingInfo *ms_pEndRequestedList;
    static int32 ms_numModelsRequested;
    static int32 ms_memoryUsed;
    static bool ms_bEnableRequestListPurge;
    static int32 desiredNumVehiclesLoaded;
    static Int32 ms_currentZoneType;
    static int32 ms_lastCullZone;
    static int32 ms_numPriorityRequests;
    static bool m_bHarvesterModelsRequested;
    static int32 ms_oldSectorX;
    static int32 ms_oldSectorY;
    static int32 ms_channelError;
    static int32 ms_bIsInitialised;
    static CStreaming::StreamChannel ms_channel[NUM_STREAMING_CHANNELS];
    static char *ms_pStreamingBuffer[NUM_STREAMING_CHANNELS];
    static int32 ms_streamingBufferSize;
    static bool ms_bLoadingBigModel;
    static CDirectory *ms_pExtraObjectsDir;
    static CLinkList<CEntity *> ms_rwObjectInstances;
    static CStreamingFile ms_files[STREAMING_MAX_IMAGES];
    static bool m_bBoatsNeeded;
public:
    static int32 ms_numPedsLoaded;
    static Int32 ms_NextPedToLoadFromGroup[18];
    static Int32 ms_pedsLoaded[8];
    static bool m_bStreamHarvesterModelsThisFrame;
    static CLoadedCarGroup ms_vehiclesLoaded;
};

