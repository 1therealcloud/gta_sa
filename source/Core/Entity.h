// partial: declarations are added as units need them
#pragma once

#include <rwcore.h>
#include "Game.h"
#include "Placeable.h"
#include "dma.h"
#include "../Maths/Vector.h"
#include "../Collision/ColModel.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/BaseModelInfo.h"

// constants the original could tune
typedef const float TweakFloat;

class C2dEffect;
class CColModel;
class CPhysical;
class CRect;
class CReference;
template <class T>
class CLink;

// statuses (m_info.nStatus), up to the last one used
enum
{
    ENTITY_TYPE_NOTHING,
    ENTITY_TYPE_BUILDING,
    ENTITY_TYPE_VEHICLE,
    ENTITY_TYPE_PED,
    ENTITY_TYPE_OBJECT,
    ENTITY_TYPE_DUMMY,
    ENTITY_TYPE_NOTINPOOLS,
};

enum
{
    STATUS_PLAYER,
    STATUS_PLAYER_PLAYBACKFROMBUFFER,
    STATUS_SIMPLE,
    STATUS_PHYSICS,
    STATUS_ABANDONED,
    STATUS_WRECKED,
    STATUS_TRAIN_MOVING,
    STATUS_TRAIN_NOT_MOVING,
    STATUS_PLAYER_REMOTE,
    STATUS_PLAYER_DISABLED,
    STATUS_TRAILER,
    STATUS_SIMPLE_TRAILER,
    STATUS_GHOST,
};
#define AREA_CODE_ALL 13  // visible in every area
#define LOD_CHILD_CANNOT_RENDER -128  // numLodChildrenRendered

// 0x38 bytes, the dummy pool's stride (CPools::ms_pDummyPool)
class CEntity : public CPlaceable
{
public:
    RwObject *m_pRwObject;  // 0x18
    // 32 bits here; RandomSeed follows at 0x20
    struct CFlags
    {
        uint32 bUsesCollision : 1;
        uint32 bCollisionProcessed : 1;
        uint32 bIsStatic : 1;
        uint32 bHasContacted : 1;
        uint32 bIsStuck : 1;
        uint32 bIsInSafePosition : 1;
        uint32 bWasPostponed : 1;
        uint32 bIsVisible : 1;
        uint32 bIsBIGBuilding : 1;
        uint32 bRenderDamaged : 1;
        uint32 bStreamingDontDelete : 1;
        uint32 bRemoveFromWorld : 1;
        uint32 bHasHitWall : 1;
        uint32 bImBeingRendered : 1;
        uint32 bDrawLast : 1;
        uint32 bDistanceFade : 1;
        uint32 bDontCastShadowsOn : 1;
        uint32 bOffscreen : 1;
        uint32 bIsStaticWaitingForCollision : 1;
        uint32 bDontStream : 1;
        uint32 bUnderwater : 1;
        uint32 bHasPreRenderEffects : 1;
        uint32 bIsTempBuilding : 1;
        uint32 bDontUpdateHierarchy : 1;
        uint32 bHasRoadsignText : 1;
        uint32 bDisplayedSuperLowLOD : 1;
        uint32 bIsProcObject : 1;
        uint32 bBackfaceCulled : 1;
        uint32 bLightObject : 1;
        uint32 bUnimportantStream : 1;
        uint32 bTunnel : 1;
        uint32 bTunnelTransition : 1;
    };
    CEntity::CFlags m_nFlags;  // 0x1c
    uint16 RandomSeed;  // 0x20
    int16 m_nModelIndex;  // 0x22
    CReference *pReferences;  // 0x24
protected:
    CLink<CEntity *> *m_pLastRenderedLink;  // 0x28
    uint16 m_nScanCode;  // 0x2c
    uint8 m_iplIndex;  // 0x2e
    uint8 m_areaCode;  // 0x2f
    CEntity *m_pLod;  // 0x30
    uint8 numLodChildren;  // 0x34
    int8 numLodChildrenRendered;  // 0x35
public:
    struct CEntityInfo
    {
        uint8 nType : 3;
        uint8 nStatus : 5;
    };
protected:
    CEntity::CEntityInfo m_info;  // 0x36
public:
    CEntity();
    virtual ~CEntity();
    virtual void Add();
    virtual void Add(const CRect &unclippedRect);
    virtual void Remove();
    void SetTypeBuilding() { m_info.nType = ENTITY_TYPE_BUILDING; }
    void SetTypeVehicle() { m_info.nType = ENTITY_TYPE_VEHICLE; }
    void SetTypePed() { m_info.nType = ENTITY_TYPE_PED; }
    void SetTypeObject() { m_info.nType = ENTITY_TYPE_OBJECT; }
    void SetTypeDummy() { m_info.nType = ENTITY_TYPE_DUMMY; }
    bool GetIsTypeBuilding() const { return m_info.nType == ENTITY_TYPE_BUILDING; }
    bool GetIsTypeVehicle() const { return m_info.nType == ENTITY_TYPE_VEHICLE; }
    bool GetIsTypePed() const { return m_info.nType == ENTITY_TYPE_PED; }
    bool GetIsTypeObject() const { return m_info.nType == ENTITY_TYPE_OBJECT; }
    bool GetIsTypeDummy() const { return m_info.nType == ENTITY_TYPE_DUMMY; }
    // a range: compares with 1 and 5
    bool GetIsPhysical() const { return m_info.nType > ENTITY_TYPE_BUILDING && m_info.nType < ENTITY_TYPE_DUMMY; }
    void SetType(int32 nType) { m_info.nType = nType; }
    int32 GetType() const { return m_info.nType; }
    void SetStatus(int32 nStatus) { m_info.nStatus = nStatus; }
    int32 GetStatus() const { return m_info.nStatus; }
    bool TreatAsPlayerForCollisions() { return GetStatus() == STATUS_PLAYER ? true : false; }
    void SetUsesCollision(bool bUsesCollision) { m_nFlags.bUsesCollision = bUsesCollision; }
    bool GetUsesCollision() const { return m_nFlags.bUsesCollision; }
    void SetCollisionProcessed(bool bCollisionProcessed) { m_nFlags.bCollisionProcessed = bCollisionProcessed; }
    bool GetCollisionProcessed() const { return m_nFlags.bCollisionProcessed; }
    virtual void SetIsStatic(bool bIsStatic) { m_nFlags.bIsStatic = bIsStatic; }
    bool GetIsStatic() const { return m_nFlags.bIsStatic || m_nFlags.bIsStaticWaitingForCollision; }
    void SetHasContacted(bool bHasContacted) { m_nFlags.bHasContacted = bHasContacted; }
    bool GetHasContacted() const { return m_nFlags.bHasContacted; }
    void SetIsStuck(bool bIsStuck) { m_nFlags.bIsStuck = bIsStuck; }
    bool GetIsStuck() const { return m_nFlags.bIsStuck; }
    void SetIsInSafePosition(bool bIsInSafePosition) { m_nFlags.bIsInSafePosition = bIsInSafePosition; }
    bool GetIsInSafePosition() const { return m_nFlags.bIsInSafePosition; }
    void SetWasPostponed(bool bWasPostponed) { m_nFlags.bWasPostponed = bWasPostponed; }
    bool GetWasPostponed() const { return m_nFlags.bWasPostponed; }
    void SetIsVisible(bool bIsVisible) { m_nFlags.bIsVisible = bIsVisible; }
    bool GetIsVisible() const { return m_nFlags.bIsVisible; }
    void SetHasHitWall(bool bHitWall) { m_nFlags.bHasHitWall = bHitWall; }
    bool GetHasHitWall() const { return m_nFlags.bHasHitWall; }
    void SetIsBackfaceCulled(bool bBackfaceCulled) { m_nFlags.bBackfaceCulled = bBackfaceCulled; }
    bool GetIsBackfaceCulled() const;
    void SetIsUnimportantStream(bool bUnimportantStream) { m_nFlags.bUnimportantStream = bUnimportantStream; }
    void SetScanCode(uint16 nScanCode) { m_nScanCode = nScanCode; }
    uint16 GetScanCode() const { return m_nScanCode; }
    void SetAreaCode(uint8 areaCode) { m_areaCode = areaCode; }
    uint8 GetAreaCode() const { return m_areaCode; }
    void SetIplIndex(uint8 index) { m_iplIndex = index; }
    // CIplStore reads m_iplIndex directly
    friend class CIplStore;
    friend class CStreaming;  // DeleteLeastUsedEntityRwObject walks m_pLod directly
    uint8 GetIplIndex() { return m_iplIndex; }
    virtual void SetModelIndex(uint32 index);
    virtual void SetModelIndexNoCreate(uint32 index);
    uint32 GetModelIndex() const { return m_nModelIndex; }
    RwObject *GetRwObject() const { return m_pRwObject; }
    virtual void CreateRwObject();
    void AttachToRwObject(RwObject *pObj, bool bUpdateMatrix);
    void DetachFromRwObject();
    virtual void DeleteRwObject();
    RwMatrix *GetRwMatrix()
    {
        if (m_pRwObject)
            return &((RwFrame *)m_pRwObject->parent)->modelling;
        return NULL;
    }
    void UpdateRwMatrix()
    {
        if (m_pRwObject)
        {
            RwMatrix *pRwMatrix = &((RwFrame *)m_pRwObject->parent)->modelling;
            if (m_pMat)
                m_pMat->UpdateRwMatrix(pRwMatrix);
            else
                m_transform.UpdateRwMatrix(pRwMatrix);
        }
    }
    CVector GetBoundCentre() const;
    void GetBoundCentre(CVector &centre) const;
    float GetBoundRadius() const;  // defined after the class
    virtual CRect GetBoundRect() const;
    CColModel &GetColModel();
    bool GetIsTouching(CEntity *pEntity) const;
    bool GetIsTouching(const CVector &centre, float radius) const;
    bool GetIsOnScreen();
    bool GetIsBoundingBoxOnScreen();
    bool IsEntityOccluded();
    CEntity *GetLod() { return m_pLod; }
    bool IsInCurrentArea() { return m_areaCode == CGame::currArea || m_areaCode == AREA_CODE_ALL ? true : false; }
    bool IsInArea(int32 area) { return (GetAreaCode() == area || GetAreaCode() == AREA_CODE_ALL) ? true : false; }
    bool IsVisible();
    bool IsVisibleComplex();
    virtual void ProcessControl() {}
    virtual void ProcessCollision() {}
    virtual void ProcessShift() {}
    virtual bool TestCollision(bool bApplySpeed) { return false; }
    virtual void Teleport(CVector NewCoors, Bool8 bClearOrientation) {}
    virtual void SpecialEntityPreCollisionStuff(CPhysical *pPhysical, bool bDoingShift, bool &bSkipTestEntirely,
                                                bool &bSkipCol, bool &bForceBuildingCol, bool &bForceSoftCol)
    {
    }
    virtual uint8 SpecialEntityCalcCollisionSteps(bool &bDoPreCheckAtFullSpeed, bool &bDoPreCheckAtHalfSpeed)
    {
        return 1;
    }
    void UpdateRwFrame();
    void UpdateRpHAnim();
    bool HasPreRenderEffects();
    bool DoesNotCollideWithFlyers();
    virtual void PreRender();
    virtual void Render();
    void UpdateAnim();
    void BuildWindSockMatrix();
    bool LivesInThisNonOverlapSector(Int32 x, Int32 y);
    float GetDistanceFromCentreOfMassToBaseOfModel();
    void ProcessLightsForEntity();
    void RemoveEscalatorsForEntity();
    virtual bool SetupLighting();
    virtual void RemoveLighting(bool reset);
    void SetupBigBuilding();
    void RegisterReference(CEntity **ppAddress);
    void CleanUpOldReference(CEntity **ppAddress);
    void ResolveReferences();
    void PruneReferences();
    void ModifyMatrixForTreeInWind();
    void ModifyMatrixForBannerInWind();
    void ModifyMatrixForCrane();
    void PreRenderForGlassWindow();
    virtual void FlagToDestroyWhenNextProcessed() {}
    void SetRwObjectAlpha(int32 nAlpha);
    void CreateEffects();
    void DestroyEffects();
    void RenderEffects();
    void SetLodIndex(s_native index) { m_pLod = (CEntity *)index; }
    s_native GetLodIndex() { return (s_native)m_pLod; }
    void SetLod(CEntity *pEntity) { m_pLod = pEntity; }
    void AddLodChild() { numLodChildren++; }
    void RemoveLodChild() { numLodChildren--; }
    int32 GetNumLodChildren() { return numLodChildren; }
    void AddLodChildRendered() { numLodChildrenRendered++; }
    void ResetLodRenderedCounter() { numLodChildrenRendered = 0; }
    bool HasLodChildBeenRendered() { return numLodChildrenRendered > 0; }
    int32 GetNumLodChildrenRendered() { return numLodChildrenRendered; }
    void SetLodChildCannotRender() { numLodChildrenRendered = LOD_CHILD_CANNOT_RENDER; }
    bool CanLodChildRender() { return numLodChildrenRendered != LOD_CHILD_CANNOT_RENDER; }
    CVector FindTriggerPointCoors(Int32 ArgIndex);
    void CalculateBBProjection(CVector *pPoint1, CVector *pPoint2, CVector *pPoint3, CVector *pPoint4);
    C2dEffect *GetRandom2dEffect(int32 effectType, bool8 mustBeFree);
};

inline float CEntity::GetBoundRadius() const
{
    return CModelInfo::GetBoundingBox(m_nModelIndex).GetBoundRadius();
}

// clears a reference registered with RegisterReference
#define CLEAR_REFERENCE(p) \
    if (p) \
    { \
        (p)->CleanUpOldReference((CEntity **)&(p)); \
    }

// registers / cleans up a reference
#define REGISTER_REFERENCE(p, pp) (p)->RegisterReference(pp)
#define CLEAN_UP_REFERENCE(p, pp) (p)->CleanUpOldReference(pp)

// Entity.cpp's: whether an entity pointer points at a live object in one of the pools, and the wind sway table the
// plant manager reads too
bool IsEntityPointerValid(CEntity *pEntity);
extern float WindTabel[16];
