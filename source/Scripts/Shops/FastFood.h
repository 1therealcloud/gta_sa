// junkfud.txt (JFUD): the pizza, cluckin' bell and burger shot counters. Started by INTMAN on entering FDPIZA,
// FDCHICK or FDBURG
#pragma once

#include "../Brains.h"

class CObject;
class FxSystem_c;

class CFastFood : public CBrain
{
    // where the script resumes, one entry per label it waits at
    enum
    {
        STEP_LOOP,
        STEP_STAGE2,
        STEP_STAGE3,
        STEP_STAGE4,
        STEP_WAIT_ANIM,
        STEP_WAIT_TIME,
        STEP_WAIT_BUTTON,
        STEP_WAIT_LEAVE,
        STEP_ENTER,
        STEP_ENTER_CAMERA,
        STEP_ENTER_POSE,
        STEP_ENTER_LIFT_IN,
        STEP_ENTER_ITEM,
        STEP_ENTER_LIFT_LOOP,
        STEP_LEFT_DONE,
        STEP_RIGHT,
        STEP_RIGHT_DONE,
        STEP_WRAP,
        STEP_TRAY_RETURN,
        STEP_TRAY_NEW_ITEM,
        STEP_TRAY_LIFT_LOOP,
        STEP_SHOW_MENU,
        STEP_BUY,
        STEP_BOUGHT_DONE,
        STEP_REFUSE,
        STEP_VOMIT_WAIT,
        STEP_VOMIT_POSE,
        STEP_VOMIT_RELEASE,
        STEP_VOMIT_LEFT,
        STEP_EXIT_CHECK,
        STEP_EXIT,
        STEP_EXIT_LIFT_OUT,
        STEP_EXIT_THANK,
        STEP_EXIT_POSE,
        STEP_EXIT_DONE,
    };
    int m_Step;
    // the step after a wait
    int m_NextStep;
    // true when resuming a wait loop, whose guards run first
    bool m_bInWait;
    bool m_bTerminated;

    // the wait loops' parameters: the anim whose time is read, the timer, the button and the locate
    const char *m_pWaitAnim;
    UInt32 m_WaitStart;
    UInt32 m_WaitTime;
    int m_WaitButton;
    bool m_bLeaveSphere;
    bool m_bLeaveHandsUp;

    // s$10043, the shop the script was set up for
    char m_ShopName[8];
    // $2415 and the item models the script requested
    int32 m_KeeperModel;
    int32 m_ItemModels[8];
    int m_NumItemModels;

    // $10046
    int m_Stage;
    // $10032 and $10033
    CPed *m_pKeeper;
    bool m_bKeeperCreated;
    // $10037, the item on the tray
    CObject *m_pItem;
    // $10036, $10042, $45, $10034 and s$10039
    int32 m_NumItems;
    int32 m_ItemIndex;
    int32 m_ItemKey;
    int32 m_Price;
    char m_ItemName[8];
    // $10038, $10047, $2748, $2544 and $128
    bool m_bTrayUp;
    bool m_bBought;
    bool m_bHandsUp;
    bool m_bNoMoneyShown;
    bool m_bSphere;
    // $2417/$2418 the meal menu and $2421/$2422 the bought menu
    int32 m_Menu;
    bool m_bMenu;
    int32 m_BoughtMenu;
    bool m_bBoughtMenu;
    // $10052
    float m_fAnimTime;
    // $10056 and $10048
    int m_VomitStage;
    FxSystem_c *m_pPuke;
    // $10054
    int32 m_StoredHealth;
    // $10061-$10064
    float m_Offset[4];
    // $10057-$10060 the keeper, $10065-$10070 and $10075-$10080 the two cameras, $678-$680 the counter, $681-$683
    // the tray and $69-$71 the player
    float m_KeeperPos[4];
    CVector m_MenuCamPos, m_MenuCamLook, m_VomitCamPos, m_VomitCamLook;
    CVector m_CounterPos, m_TrayPos, m_PlayerPos;

    static CFastFood *ms_pBrain;
    // INTMAN's 0@ for the fast food shops and $1251
    static bool ms_bInShop;
    static int32 ms_ShopArea;

    bool IsPlayerPlaying() const;
    bool IsKeeperDead() const;
    bool ShopChanged() const;
    bool IsShop(const char *pName) const;
    bool IsButtonPressed(int Button) const;
    bool IsPlayerAtCounter(bool bStopped, bool bSphere);

    void PlayKeeperAnim(const char *pAnim, float fBlendDelta, bool bLoop, bool bHold);
    void ReadAnimTime(CPed *pPed, const char *pAnim);
    void KeeperSay(int Context);
    void CreateItem();
    void DeleteItem();
    void DeleteMealMenu();
    void DeleteMenus();
    void ShowMenu();
    void CheckHandsUp();
    void ReleaseModels();
    void SetPlayerHealth(int32 Health);

    // the subroutines: 9693 resets the counter, 9870 ends the script
    void ResetCounter();
    void Terminate();
    bool Abort();

    bool Wait(int Step);
    bool WaitAnim(const char *pAnim, int Next);
    bool WaitTime(UInt32 Time, int Next, const char *pAnim = NULL);
    bool EndLoop();
    bool MissionFade();

public:
    // the meal count and its timer ($674, $672 and $5285), $677 the keeper robbed and $10045 the refusal, which
    // main.scm's main loop resets
    static int32 ms_MealsEaten;
    static bool ms_bMealTimer;
    static UInt32 ms_MealTimerStart;
    static bool ms_bRobbed;
    static bool ms_bRefused;
    // mission globals $88 and $169: only the story missions set them
    static int32 ms_MissionStage;
    static int32 ms_MissionFlag;

    // INTMAN's fast food part and the brain's frame, from CBrains::Process
    static void Update();
    static void Shutdown();

    CFastFood();
    virtual ~CFastFood();
    virtual bool Process();
};
