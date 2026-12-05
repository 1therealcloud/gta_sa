#pragma once

#include "netgame.h"

class CPed;

#pragma pack(push, 1)
// wire layout of CreateActor (0.3.7)
struct NEW_ACTOR
{
    uint16_t wActorID;
    int32_t iSkinID;
    CVector vecPos;
    float fRotation;
    float fHealth;
    uint8_t bInvulnerable;
};
#pragma pack(pop)
NET_WIRE_SIZE(NEW_ACTOR, 27);
NET_WIRE_OFFSET(NEW_ACTOR, wActorID, 0);
NET_WIRE_OFFSET(NEW_ACTOR, iSkinID, 2);
NET_WIRE_OFFSET(NEW_ACTOR, vecPos, 6);
NET_WIRE_OFFSET(NEW_ACTOR, fRotation, 18);
NET_WIRE_OFFSET(NEW_ACTOR, fHealth, 22);
NET_WIRE_OFFSET(NEW_ACTOR, bInvulnerable, 26);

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
    WORD FindInRay(float fMaxCameraDistance, const CVector &vecOrigin, const CVector &vecEnd);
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
