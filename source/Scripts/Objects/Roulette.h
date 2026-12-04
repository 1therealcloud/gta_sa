// roulette.txt (ROULETE): the casino roulette table with its croupier, betting board and wheel
#pragma once

#include "../Brains.h"

class CRoulette : public CObjectBrain
{
    // the script's 1@
    enum
    {
        STATE_REQUEST_CROUPIER,
        STATE_CREATE_CROUPIER,
        STATE_CREATE_WHEEL,
        STATE_WAIT_FOR_PLAYER,
        STATE_IN_POSITION,
        STATE_PLAYING,
    };
    int m_State;
    // 2@ to 5@ and 12@ to 15@: the cursor's left, right, up and down repeat
    int32 m_CursorHeld[4];
    int32 m_CursorTimer[4];
    // 6@ and 11@: removing a chip and its repeat delay
    int32 m_RemoveTimer;
    int32 m_RemoveDelay;
    // 7@
    int32 m_CrossHeld;
    // 8@ and 10@: placing a chip and its repeat delay
    int32 m_PlaceTimer;
    int32 m_PlaceDelay;
    // 9@
    int32 m_TriangleHeld;
    // 17@, the chip value, 19@ its model and 21@ the table limit
    int32 m_ChipValue;
    int32 m_ChipModel;
    int32 m_TableLimit;
    // 18@, the number the ball lands on
    int32 m_Number;
    // 20@, the bet under the cursor
    int32 m_ThisBet;
    // 23@
    int32 m_CroupierModel;
    // 24@ and 25@: the wheel's speed and angle
    float m_fWheelSpeed;
    float m_fWheelAngle;
    // 26@
    CPed *m_pCroupier;
    // 27@
    CObject *m_pWheel;
    // 28@
    bool m_bSaidCredit;
    bool m_bModelRequested;

    bool IsCroupierAlive() const;
    void CroupierSay(int Line);
    void PlaceAndRemoveBets(int32 Now);
    void PayOut();
    void MoveCursor(int32 Now);
    void DrawBoard();
    void EndGame();
    void CleanUp();

public:
    static void Register();
    static CObjectBrain *Create(CObject *pObject);

    CRoulette(CObject *pObject);
    virtual ~CRoulette();
    virtual bool Process();
};
