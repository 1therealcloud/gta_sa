// ammu.txt (AMUNAT): the Ammu-Nation counter, started by INTMAN in the AMMUN1-5 interiors
#pragma once

#include "../Brains.h"

class CObject;

#define AMMU_NUM_LABELS 12
#define AMMU_NUM_GROUPS 6
#define AMMU_GROUP_SIZE 3

class CAmmuNation : public CBrain
{
    // $9579 and $9584
    int m_State;
    int m_SubState;

    // $9547, the shop this counter was set up for, and $706, the last get_loaded_shop
    char m_ShopName[8];
    char m_LoadedShop[8];

    // $678, $689, $686, $9591 and $69: the counter locate, the clerk, the camera, its target and the player
    CVector m_CounterPos;
    CVector m_ClerkPos;
    CVector m_CamPos;
    CVector m_CamTarget;
    CVector m_PlayerPos;
    // $9583 and $9582
    float m_PlayerHeading;
    float m_ClerkHeading;

    // $9540 and $9543
    CPed *m_pClerk;
    CObject *m_pGun;

    // $9542
    int m_NumItems;

    // $2419/$2420 categories, $2423/$2424 items, $2417/$2418 the item and price, $2421/$2422 bought
    int m_CategoryMenu;
    bool m_bCategoryMenu;
    int m_ItemMenu;
    bool m_bItemMenu;
    int m_BuyMenu;
    bool m_bBuyMenu;
    int m_BoughtMenu;
    bool m_bBoughtMenu;

    // $2450: the menu's rows, the categories or the items of one
    char m_Labels[AMMU_NUM_LABELS][8];
    // $9616
    int m_NumCategories;
    // $9617, $9620, $9623, $9625, $9626 and $9632 with their counts $9598 to $9602 and $9605
    int m_GroupItems[AMMU_NUM_GROUPS][AMMU_GROUP_SIZE];
    int m_GroupCount[AMMU_NUM_GROUPS];
    // $9633: the items of the open category
    int m_ListItems[AMMU_GROUP_SIZE];
    // $9549
    char m_Category[8];

    // $9552, $9545, $9541, $9551 and $9553
    int m_Item;
    char m_ItemName[8];
    int m_Price;
    int m_WeaponSlot;
    int m_WeaponModel;

    // $9554, $9558, $9562 and $9566, and $9585: where the gun lies on the counter
    char m_LiftAnim[16];
    char m_LiftEndAnim[16];
    char m_ReturnStartAnim[16];
    char m_ReturnAnim[16];
    CVector m_GunPos;
    // $9581
    float m_AnimTime;

    // $2544 and $9596: a refusal is said once
    bool m_bNoMoneySaid;
    bool m_bRefusedSaid;

    // 32@ and 33@
    UInt32 m_Timer32;
    UInt32 m_Timer33;

    bool m_bCleanedUp;

    void SetUpCounter(float OffsetX, float OffsetY, float OffsetZ);
    bool IsClerkDead() const;
    void PlayClerkAnim(const char *pAnimName, bool bLoop);
    void UpdateClerkAnimTime(const char *pAnimName);
    void ClerkSay(int Phrase);
    void ClearPrints();
    void ReadLoadedShop();
    bool HasShopChanged();
    void SetPlayerControl(bool bOn);
    void SetMinigameInProgress(bool bOn);
    void DisarmPlayer();
    CObject *CreateGun();
    void DeleteGun();
    void PickUpGun();
    void DropGun();
    int CreateMenu(float x, float y, float ColumnSize, int NumColumns, bool bInput);
    void DeleteMenu(int &Menu, bool &bShown, bool bClearHelp);
    void DeleteMenus(bool bClearHelpForBought);

    // the gosubs
    void ShowBuyMenu();          // L7252
    void ResetCounter();         // L7893
    void CleanUp();              // L8155
    void SetLiftAnims();         // L8579
    void SetReturnAnims();       // L9226
    void BuildCategories();      // L9583
    void ShowCategoryMenu();     // L10451
    void ShowItemMenu();         // L10853

    // L7893 then the shop check: false once the script terminates
    bool ResetAndCheckShop();
    bool ProcessCounter();

public:
    CAmmuNation();
    virtual ~CAmmuNation();
    virtual bool Process();

    // INTMAN's ammu-nation part: starts the counter on entering an AMMUN interior and ticks it
    static void Update();
    static void Shutdown();
};
