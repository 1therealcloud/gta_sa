#pragma once

#include "netgame.h"

class CPed;

#pragma pack(push, 1)
// wire layout of CreateActor (0.3.7)
struct NEW_ACTOR
{
    WORD wActorID;
    int iSkinID;
    CVector vecPos;
    float fRotation;
    float fHealth;
    BYTE bInvulnerable;
};
static_assert(sizeof(NEW_ACTOR) == 27, "NEW_ACTOR");
#pragma pack(pop)

struct NetActor
{
    CPed *pPed;
    int iSkin;
    float fHealth;
    bool bInvulnerable;
};

class CActorPool
{
public:
    CActorPool();
    ~CActorPool();

    bool New(NEW_ACTOR *pNewActor);
    bool Delete(WORD wActorID);

    CPed *GetAt(WORD wActorID) { return wActorID < MAX_ACTORS && m_bActorSlotState[wActorID] ? m_Actors[wActorID].pPed : nullptr; }
    NetActor *GetNetActor(WORD wActorID) { return wActorID < MAX_ACTORS && m_bActorSlotState[wActorID] ? &m_Actors[wActorID] : nullptr; }
    bool GetSlotState(WORD wActorID) { return wActorID < MAX_ACTORS && m_bActorSlotState[wActorID]; }
    WORD FindIDFromGtaPtr(CPed *pGtaPed);
    int GetLastActorId() { return m_iLastActorId; }

    void ApplyAnimation(WORD wActorID, const char *szAnimLib, const char *szAnimName, float fDelta, bool bLoop, bool bLockX, bool bLockY, bool bFreeze, int iTime);
    void ClearAnimations(WORD wActorID);
    void SetFacingAngle(WORD wActorID, float fAngle);
    void SetPos(WORD wActorID, CVector vecPos);
    void SetHealth(WORD wActorID, float fHealth);

private:
    void UpdateLastActorId();

    NetActor m_Actors[MAX_ACTORS];
    bool m_bActorSlotState[MAX_ACTORS];
    int m_iLastActorId;
};
