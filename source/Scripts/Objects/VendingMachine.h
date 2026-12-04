// vending_machine.txt (VENDING): buy a drink or a snack for $1 and 30 health
#pragma once

#include "../Brains.h"

class CVendingMachine : public CObjectBrain
{
    // the script's 1@
    enum
    {
        STATE_REQUEST_ANIMS,
        STATE_WAIT_FOR_PLAYER,
        STATE_IN_POSITION,
        STATE_BUYING,
        STATE_FINISHING,
    };
    int m_State;
    // 2@
    UInt32 m_Timer;
    // 3@, the can
    CObject *m_pCan;

    bool IsSnackMachine() const;
    void LoadAudio();
    void CleanUp();

public:
    static void Register();
    static CObjectBrain *Create(CObject *pObject);

    CVendingMachine(CObject *pObject);
    virtual ~CVendingMachine();
    virtual bool Process();
};
