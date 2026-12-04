// vidpok.txt (VIDPOK): jacks or better video poker on the casino slot machines
#pragma once

#include "../Brains.h"

class CVideoPoker : public CObjectBrain
{
    // the script's 3@ and 4@
    enum
    {
        STAGE_INIT,
        STAGE_BET,
        STAGE_DEAL,
        STAGE_HOLD,
        STAGE_DRAW,
        STAGE_EVALUATE,
        STAGE_PAYOUT,
    };
    int m_Stage;
    int m_Step;
    // 1@, the stake of one coin
    int32 m_CoinValue;
    // 2@, VP01 is showing
    bool m_bHelpShown;
    // 7@
    bool m_bQuit;
    // 14@
    int32 m_Payout;
    // 32@, timera
    int32 m_Timer;
    // the first game frame has run, so quitting has something to undo
    bool m_bStarted;

    bool IsPlayerAtMachine(CPed *pPlayerPed);
    void Play();
    void Quit();
    void Draw();
    void ProcessInit();
    void ProcessBet();
    void ProcessDeal();
    void ProcessHold();
    void ProcessDraw();
    void ProcessEvaluate();
    void ProcessPayout();

public:
    static void Register();
    static CObjectBrain *Create(CObject *pObject);

    CVideoPoker(CObject *pObject);
    virtual ~CVideoPoker();
    virtual bool Process();
};
