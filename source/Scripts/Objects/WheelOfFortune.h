// wheelo.txt (WOF): the casino wheel of fortune, with its croupier, betting table and chips
#pragma once

#include "../Brains.h"

#define WOF_NUM_BETS 6
#define WOF_NUM_CHIP_STACKS 8

class CWheelOfFortune : public CObjectBrain
{
    // the script's 5@: setup and waiting while idle, then the game's stages
    enum
    {
        STATE_SETUP,
        STATE_WAITING,
        STATE_SPIN,
        STATE_CAMERA,
        STATE_WAIT_FOR_STOP,
        STATE_PAYOUT,
        STATE_PLAY_AGAIN,
    };
    int m_State;
    // 6@
    int m_SubState;

    // 1@, 2@, 4@ and 7@
    CObject *m_pClicker;
    CObject *m_pTable;
    CObject *m_pSupport;
    CPed *m_pCroupier;

    // 20@ to 27@: heading, target, angle, speed and acceleration of the wheel, its spin stage and the clicker
    float m_fHeading;
    float m_fTargetAngle;
    float m_fAngle;
    float m_fSpeed;
    float m_fAccel;
    int m_SpinState;
    float m_fClickerAngle;
    bool m_bClicked;

    // 13@ to 19@
    bool m_bQuit;
    bool m_bHelpShown;
    bool m_bTriangleHeld;
    int m_CrossState;
    int m_Direction;
    int m_CircleState;
    int m_MaxBet;

    // 32@ and 33@
    int32 m_TimerA;
    int32 m_TimerB;

    // the game's globals: $9327 bets, $9333 their total, $9334 the selected bet, $9337 the result,
    // $9438 the round's stake and $9439 the stake not yet confirmed
    int32 m_aBets[WOF_NUM_BETS];
    int32 m_BetTotal;
    int32 m_Selected;
    int32 m_Multiplier;
    int32 m_RoundStake;
    int32 m_HeldStake;

    // $9339 to $9381 by denomination, and $9436
    CObject *m_apChips[WOF_NUM_CHIP_STACKS][WOF_NUM_BETS];
    CObject *m_pMarker;

    // the models the brain asked for
    bool m_bModelsRequested;
    bool m_bPedModelRequested;

    CObject *CreateObject(int32 ModelIndex, const CVector &Pos, CObject **ppSlot);
    static void DeleteObject(CObject **ppObject);
    static void MarkObjectNoLongerNeeded(CObject **ppObject);
    bool IsCroupierAlive() const;
    void CroupierSay(int Sample);
    void SayResult();
    void SayRefused();
    void SetMaxBet();
    static int32 MaxBetFromStat();

    void Setup();
    void Idle();
    void UpdateSpin();
    void ProcessGame();
    void StartGame();
    void Betting();
    void DrawBetWindow();
    void Spin();
    void Payout();
    void UpdateChips();
    void EndGame();
    void CleanUp();

public:
    static void Register();
    static CObjectBrain *Create(CObject *pObject);

    CWheelOfFortune(CObject *pObject);
    virtual ~CWheelOfFortune();
    virtual bool Process();
};
