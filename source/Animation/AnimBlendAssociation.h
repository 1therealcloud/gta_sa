// Partial: declarations are added as decompiled units need them.
#pragma once

#include "List.h"
#include "AnimBlendHierarchy.h"
#include "../Core/dma.h"

// windows.h defines this as a macro, and a file can include it before this header (replay.cpp, through
// controllerconfig.h): the original has one copy of GetCurrentTime, so every unit named it alike
#ifdef GetCurrentTime
#undef GetCurrentTime
#endif

struct RpClump;

class CAnimBlendAssociation;
class CAnimBlendHierarchy;
class CAnimBlendNode;
class CAnimBlendSequence;

enum AnimBlendCallbackType
{
    ABCB_NONE,
    ABCB_FINISH,
    ABCB_DELETE,
};

typedef void (*CAnimBlendAssocationCallback)(CAnimBlendAssociation *, void *);

class CAnimBlendStaticAssociation
{
    friend class CAnimBlendAssociation;
    friend class CAnimBlendAssocGroup;

    int16 m_iNumAnimBlendNodes;
    int16 m_animId;
    int16 m_animGrp;
    uint16 m_bitsFlag;
    CAnimBlendSequence **m_pAnimBlendSequences;
    CAnimBlendHierarchy *m_pAnimBlendHierarchy;

public:
    CAnimBlendStaticAssociation();
    CAnimBlendStaticAssociation(RpClump *pClump, CAnimBlendHierarchy *pAnimBlendHierarchy);
    virtual ~CAnimBlendStaticAssociation();
    void Init(RpClump *pClump, CAnimBlendHierarchy *pAnimBlendHierarchy);
    void AllocateSequenceArray(int32 num);
    void FreeSequenceArray();
    CAnimBlendHierarchy *GetAnimHierarchy() { return m_pAnimBlendHierarchy; }
    uint32 GetAnimHashKey() { return m_pAnimBlendHierarchy->GetHashKey(); }
    int32 GetAnimId() { return m_animId; }
    int32 GetAnimGrp() { return m_animGrp; }
    bool IsValid() { return m_pAnimBlendSequences != NULL; }
    void SetFlag(uint32 flag) { m_bitsFlag |= flag; }
    // unused
    void ClearFlag(uint32);
    uint32 GetFlags();
    void SetFlags(uint32);
    bool IsFlagSet(uint32 flag) { return (m_bitsFlag & flag) ? true : false; }
    CAnimBlendSequence *GetSequence(int32);
    int32 GetNumNodes() const;

private:
    void SetAnimId(int32 id) { m_animId = id; }
    void SetAnimGrp(int32 grp) { m_animGrp = grp; }
};

// m_bitsFlag bits
enum
{
    ABA_FLAG_ISPLAYING = 0x1,
    ABA_FLAG_ISLOOPED = 0x2,
    ABA_FLAG_ISBLENDAUTOREMOVE = 0x4,
    ABA_FLAG_ISFINISHAUTOREMOVE = 0x8,
    // a partial animation (RpAnimBlendClumpGetMainPartialAssociation picks among these); a partial one's blend amount
    // isn't scaled by the caller's partial scale (CAnimBlendNode)
    ABA_FLAG_ISPARTIAL = 0x10,
    ABA_FLAG_ISSYNCRONISED = 0x20,
    ABA_FLAG_CANEXTRACTVELOCITY = 0x40,
    ABA_FLAG_CANEXTRACTXVELOCITY = 0x80,
    ABA_FLAG_USER1 = 0x100,
    // the game's own bits. CTaskSimplePlayerOnFoot::PlayIdleAnimations marks its idle animations with USER2;
    // AnimBlendUpdate.cpp tests USER3 on partial animations, and TaskSecondary.cpp sets it
    ABA_FLAG_USER2 = 0x200,
    ABA_FLAG_USER3 = 0x400,
    ABA_FLAG_USER4 = 0x800,
    ABA_FLAG_USER5 = 0x1000,
    ABA_FLAG_IGNORE_ROOT_TRANSLATION = 0x2000,
    ABA_FLAG_REFERENCE_BLOCK = 0x4000,
    ABA_FLAG_FACIAL = 0x8000,
};

// UpdateTime's fade-out of an ABA_FLAG_ISFINISHAUTOREMOVE animation that has finished
#define ANIM_FINISHED_BLEND_OUT_DELTA 4.0f
class CAnimBlendAssociation
{
    friend class CAnimBlendNode;

    ListLink m_list;
    int16 m_iNumAnimBlendNodes;
    int16 m_animGrp;
    CAnimBlendNode *m_pAnimBlendNodes;
    CAnimBlendHierarchy *m_pAnimBlendHierarchy;
    float m_fBlendAmount;
    float m_fBlendDelta;
    float m_fCurrentTime;
    float m_fSpeed;
    float m_fTimeStep;
    int16 m_animId;
    // a plain uint16, but what tests a flag here shifts it, as a bitfield's read does
    union
    {
        uint16 m_bitsFlag;
        struct
        {
            uint16 m_bRunning : 1;
            uint16 m_bRepeat : 1;
            uint16 m_bDeleteFadedOut : 1;
            uint16 m_bFadeOutWhenDone : 1;
            uint16 m_bPartial : 1;
            uint16 m_bMovement : 1;
            uint16 m_bCanExtractVelocity : 1;  // ABA_FLAG_CANEXTRACTVELOCITY (was m_bUnknown40)
            uint16 m_bCanExtractXVelocity : 1;  // ABA_FLAG_CANEXTRACTXVELOCITY (was m_bUnknown80)
            uint16 m_bUser1 : 1;  // ABA_FLAG_USER1 (was m_bUnknown100)
            uint16 m_bIdle : 1;
            uint16 m_bUser3 : 1;  // ABA_FLAG_USER3 (was m_bUnknown400)
            uint16 m_bUser4 : 1;  // ABA_FLAG_USER4 (was m_bUnknown800)
            uint16 m_bUser5 : 1;  // ABA_FLAG_USER5 (was m_bUnknown1000)
            uint16 m_bIgnoreRootTranslation : 1;  // ABA_FLAG_IGNORE_ROOT_TRANSLATION (was m_bUnknown2000)
            uint16 m_bReferencedAnimBlock : 1;
            uint16 m_bFacial : 1;
        };
    };
    AnimBlendCallbackType m_cbType;
    CAnimBlendAssocationCallback m_cb;
    void *m_pCBData;

public:
    CAnimBlendAssociation();
    CAnimBlendAssociation(RpClump *pClump, CAnimBlendHierarchy *pAnimBlendHierarchy);
    CAnimBlendAssociation(CAnimBlendAssociation &assoc);
    explicit CAnimBlendAssociation(CAnimBlendStaticAssociation &assoc);
    virtual ~CAnimBlendAssociation();
    // GetFlags, GetNumNodes, SetAnimId, SetAnimGrp, GetCallbackFunction, HasNoFinishCallback and GetCallBackDataPtr below
    // are unused
    void CheckValidity();
    void Init(RpClump *pClump, CAnimBlendHierarchy *pAnimBlendHierarchy);
    void Init(CAnimBlendAssociation &assoc);
    void Init(CAnimBlendStaticAssociation &assoc);
    void AllocateAnimBlendNodeArray(int32 num);
    void FreeAnimBlendNodeArray();
    void ReferenceAnimBlock();
    void SetFlag(uint32 flag) { m_bitsFlag |= flag; }
    void ClearFlag(uint32 flag) { m_bitsFlag &= ~flag; }
    uint32 GetFlags();
    void SetFlags(uint32 flags) { m_bitsFlag = flags; }
    bool IsFlagSet(uint32 flag) { return (m_bitsFlag & flag) ? true : false; }
    void SetBlendAmount(float fBlendAmount) { m_fBlendAmount = fBlendAmount; }
    float GetBlendAmount() const { return m_fBlendAmount; }
    void SetBlendDelta(float fBlendDelta) { m_fBlendDelta = fBlendDelta; }
    float GetBlendDelta() const { return m_fBlendDelta; }
    void SetSpeed(float fSpeed) { m_fSpeed = fSpeed; }
    float GetSpeed() const { return m_fSpeed; }
    float GetTimeStep() const { return m_fTimeStep; }
    void SetCurrentTime(float fCurrentTime);
    float GetCurrentTime() { return m_fCurrentTime; }
    float GetTotalTime() { return m_pAnimBlendHierarchy->GetTotalTime(); }
    void SyncAnimation(CAnimBlendAssociation *pAssociation);
    CAnimBlendHierarchy *GetAnimHierarchy() { return m_pAnimBlendHierarchy; }
    CAnimBlendNode *GetNode(int32 iNodeNum);
    int32 GetNumNodes() const;
    ListLink *GetList() { return &m_list; }
    void SetBlend(float fBlendAmount, float fBlendDelta);
    void SetBlendTo(float fBlendToAmount, float fBlendDelta);
    uint32 GetAnimHashKey() { return m_pAnimBlendHierarchy->GetHashKey(); }
    int32 GetAnimId() { return m_animId; }
    int32 GetAnimGrp() { return m_animGrp; }
    void SetAnimId(int32);
    void SetAnimGrp(int32);
    void Start(float fStartTime);
    bool UpdateBlend(float fTimeStep);
    bool UpdateTime(float fTimeStep, float oneOverTotalTime);
    // defined in AnimBlendUpdate.cpp
    void UpdateTimeStep(float fTimeStep, float oneOverTotalTime);
    void SetFinishCallback(CAnimBlendAssocationCallback cb, void *pData);
    void SetDeleteCallback(CAnimBlendAssocationCallback cb, void *pData);
    // clears the type only
    void ClearCallback() { m_cbType = ABCB_NONE; }
    // AnimBlendAssociation.h:266 and 271 in the original (CTaskSimpleRunNamedAnim's users)
    AnimBlendCallbackType GetCallbackType() { return m_cbType; }
    CAnimBlendAssocationCallback GetCallbackFunction();
    bool HasNoFinishCallback();
    bool HasCallBackDataPtr() const { return m_pCBData != NULL; }
    void *GetCallBackDataPtr();
};

// the association a list link belongs to (the link follows the vtable pointer)
#define ANIMBLENDASSOC_FROM_LINK(pLink) ((CAnimBlendAssociation *)((uint8 *)(pLink) - sizeof(void *)))
