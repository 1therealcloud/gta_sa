// slot_machine.txt (BANDIT): a one-armed bandit with three reels and a random stake of $1 to $50
#pragma once

#include "../Brains.h"

class CSlotMachine : public CObjectBrain
{
    // the script's 4@
    enum
    {
        STATE_CREATE_REELS,
        STATE_WAIT_FOR_PLAYER,
        STATE_IN_POSITION,
        STATE_PULL_LEVER,
        STATE_SPIN_UP,
        STATE_STOP_REELS,
        STATE_PAY_OUT,
    };
    int m_State;
    // 5@
    UInt32 m_Timer;
    // 6@, the reel being stopped
    int m_StoppingReel;
    // 1@ to 3@, 7@ to 9@ and 10@ to 12@
    CObject *m_pReels[3];
    float m_fReelRotation[3];
    float m_fReelSpeed[3];
    // 13@
    bool m_bTexturesLoaded;
    // 14@
    int m_Stake;

    void DrawReels();
    void RemoveTextures();
    void RotateReels();
    void CleanUp();

public:
    static void Register();
    static CObjectBrain *Create(CObject *pObject);

    CSlotMachine(CObject *pObject);
    virtual ~CSlotMachine();
    virtual bool Process();
};
