#include <string.h>
#include "FastFood.h"
#include "../ScriptDraw.h"
#include "../../Animation/AnimBlendAssociation.h"
#include "../../Animation/AnimManager.h"
#include "../../Animation/RpAnimBlend.h"
#include "../../Audio/AudioEngine.h"
#include "../../Control/commands.h"
#include "../../Control/darkel.h"
#include "../../Control/entryexits.h"
#include "../../Control/script.h"
#include "../../Control/shopping.h"
#include "../../Core/Camera.h"
#include "../../Core/Pad.h"
#include "../../Core/Stats.h"
#include "../../Core/Timer.h"
#include "../../Core/World.h"
#include "../../Core/player.h"
#include "../../Event/Events.h"
#include "../../Effects/fxManager.h"
#include "../../Effects/fxSystem.h"
#include "../../FrontEnd/Frontend.h"
#include "../../FrontEnd/hud.h"
#include "../../FrontEnd/menusystem.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../../Objects/Object.h"
#include "../../Peds/EmergencyPed.h"
#include "../../Peds/PedIntelligence.h"
#include "../../Peds/PedTaskRecord.h"
#include "../../Peds/PlayerPed.h"
#include "../../Peds/population.h"
#include "../../Renderer/Streaming.h"
#include "../../Task/TaskAnims.h"
#include "../../Task/TaskBasic.h"
#include "../../Task/TaskSecondary.h"
#include "../../Text/messages.h"
#include "../../Text/text.h"
#include "../../Weapons/WeaponInfo.h"
#include "../../skeleton/skeleton.h"

// winbase.h's
#undef GetCurrentTime

// mission audio slot 4: the shop's sample bank
#define FOOD_AUDIO_SLOT (4 - 1)
#define FOOD_AUDIO_BANK 1828
#define FOOD_SOUND_TRAY 1145
#define FOOD_SOUND_BUY 1054
#define FOOD_SOUND_NO 1055
#define FOOD_SOUND_BURP 1168
#define FOOD_SOUND_VOMIT 1169

// set_char_say_context
#define SAY_REFUSE 322
#define SAY_BOUGHT 323
#define SAY_NO_MONEY 324
#define SAY_VOMIT_KEEPER 325
#define SAY_ROBBED 327
#define SAY_THANKS 331
#define SAY_GREET 333
#define SAY_VOMIT_PLAYER 353

// the meals before the player throws up
#define MAX_MEALS 11
// main.scm resets the meal count three minutes after the first meal
#define MEAL_RESET_TIME 180000

// 65542: the default decision maker 6
#define KEEPER_DECISION_MAKER 65542

CFastFood *CFastFood::ms_pBrain;
bool CFastFood::ms_bInShop;
int32 CFastFood::ms_ShopArea;
int32 CFastFood::ms_MealsEaten;
bool CFastFood::ms_bMealTimer;
UInt32 CFastFood::ms_MealTimerStart;
bool CFastFood::ms_bRobbed;
bool CFastFood::ms_bRefused;
int32 CFastFood::ms_MissionStage;
int32 CFastFood::ms_MissionFlag;

static bool IsFastFoodShop(const char *pName)
{
    return strncmp(pName, "FDPIZA", 8) == 0 || strncmp(pName, "FDCHICK", 8) == 0 || strncmp(pName, "FDBURG", 8) == 0;
}

// get_loaded_shop
static void GetLoadedShop(char *pName)
{
    strncpy(pName, CShopping::GetShopLoaded(), 8);
    for (int i = 0; i < 8 && pName[i]; i++)
    {
        if (pName[i] >= 'a' && pName[i] <= 'z')
            pName[i] -= 'a' - 'A';
    }
}

static void RequestModel(int32 ModelIndex)
{
    if (ModelIndex >= 0)
        CStreaming::RequestModel(ModelIndex, STRFLAG_MISSION_REQUIRED | STRFLAG_FORCE_LOAD);
}

static void ReleaseModel(int32 ModelIndex)
{
    if (ModelIndex >= 0)
        CStreaming::SetMissionDoesntRequireModel(ModelIndex);
}

// load_all_models_now
static void LoadAllModelsNow()
{
    CTimer::Suspend();
    CStreaming::LoadAllRequestedModels(false);
    CTimer::Resume();
}

// main.scm's object table entries INTMAN requests
static const char *const PizzaModels[] = {"PIZZAHIGH", "CJ_PIZZA_1", "CJ_PIZZA_2"};
static const char *const BurgerModels[] = {"BURGERHIGH", "CJ_BURG_1", "CJ_BURG_2"};
// the keepers, $2415
#define MODEL_KEEPER_PIZZA 155
#define MODEL_KEEPER_CHICKEN 167
#define MODEL_KEEPER_BURGER 205

static void RequestNamedModels(const char *const *pNames, bool bRequest)
{
    for (int i = 0; i < 3; i++)
    {
        int32 ModelIndex = -1;
        if (CModelInfo::GetModelInfo(pNames[i], &ModelIndex))
        {
            if (bRequest)
                RequestModel(ModelIndex);
            else
                ReleaseModel(ModelIndex);
        }
    }
}

static int32 GetKeeperModel(const char *pName)
{
    if (strncmp(pName, "FDCHICK", 8) == 0)
        return MODEL_KEEPER_CHICKEN;
    if (strncmp(pName, "FDBURG", 8) == 0)
        return MODEL_KEEPER_BURGER;
    return MODEL_KEEPER_PIZZA;
}

// INTMAN's 55864: what it requested for the shops
static void ReleaseIntmanResources()
{
    CStreaming::SetMissionDoesntRequireAnimations(CAnimManager::GetAnimationBlockIndex("INT_SHOP"));
    CStreaming::SetMissionDoesntRequireAnimations(CAnimManager::GetAnimationBlockIndex("FOOD"));
    ReleaseModel(MODEL_KEEPER_PIZZA);
    RequestNamedModels(PizzaModels, false);
    ReleaseModel(MODEL_KEEPER_CHICKEN);
    RequestNamedModels(BurgerModels, false);
    ReleaseModel(MODEL_KEEPER_BURGER);
}

void CFastFood::Update()
{
    // main.scm's main loop
    if (ms_bMealTimer && CTimer::GetTimeInMilliseconds() - ms_MealTimerStart >= MEAL_RESET_TIME)
    {
        ms_bMealTimer = false;
        ms_MealsEaten = 0;
        ms_bRefused = false;
    }

    CPlayerPed *pPlayer = CWorld::Players[0].pPed;
    if (pPlayer)
    {
        // INTMAN: 55006 while outside, 55704 once in a shop
        const int32 Area = pPlayer->GetAreaCode();
        if (!ms_bInShop)
        {
            if (Area != 0 && pPlayer->m_pLastEntryExit && pPlayer->m_pLastEntryExit->cTitle[0] != '\0')
            {
                if (!CTheScripts::IsPlayerOnAMission())
                    ms_bRobbed = false;

                const char *pTitle = pPlayer->m_pLastEntryExit->cTitle;
                if (IsFastFoodShop(pTitle))
                {
                    ms_ShopArea = Area;
                    CStreaming::RequestAnimations(CAnimManager::GetAnimationBlockIndex("FOOD"), STRFLAG_MISSION_REQUIRED);
                    CStreaming::RequestAnimations(CAnimManager::GetAnimationBlockIndex("INT_SHOP"),
                                                  STRFLAG_MISSION_REQUIRED);
                    RequestModel(GetKeeperModel(pTitle));
                    RequestNamedModels(strncmp(pTitle, "FDPIZA", 8) == 0 ? PizzaModels : BurgerModels, true);
                    LoadAllModelsNow();
                    if (ms_pBrain == NULL)
                        ms_pBrain = new CFastFood();
                    ms_bInShop = true;
                }
            }
        }
        else if (Area != ms_ShopArea)
        {
            ReleaseIntmanResources();
            ms_bInShop = false;
        }
    }

    if (ms_pBrain && !ms_pBrain->Process())
    {
        delete ms_pBrain;
        ms_pBrain = NULL;
    }
}

void CFastFood::Shutdown()
{
    delete ms_pBrain;
    ms_pBrain = NULL;
    if (ms_bInShop)
        ReleaseIntmanResources();
    ms_bInShop = false;
    ms_bMealTimer = false;
    ms_MealsEaten = 0;
    ms_bRobbed = false;
    ms_bRefused = false;
}

CFastFood::CFastFood()
    : m_Step(STEP_LOOP), m_NextStep(STEP_LOOP), m_bInWait(false), m_bTerminated(false), m_pWaitAnim(NULL),
      m_WaitStart(0), m_WaitTime(0), m_WaitButton(0), m_bLeaveSphere(false), m_bLeaveHandsUp(false),
      m_NumItemModels(0), m_Stage(0), m_pKeeper(NULL), m_bKeeperCreated(false), m_pItem(NULL), m_NumItems(0),
      m_ItemIndex(0), m_ItemKey(-1), m_Price(0), m_bTrayUp(false), m_bBought(false), m_bHandsUp(false),
      m_bNoMoneyShown(false), m_bSphere(true), m_Menu(0), m_bMenu(false), m_BoughtMenu(0), m_bBoughtMenu(false),
      m_fAnimTime(0.0f), m_VomitStage(0), m_pPuke(NULL), m_StoredHealth(0)
{
    char ShopName[8];
    GetLoadedShop(ShopName);
    memset(m_ShopName, 0, sizeof(m_ShopName));
    memset(m_ItemName, 0, sizeof(m_ItemName));
    for (int i = 0; i < 4; i++)
        m_Offset[i] = m_KeeperPos[i] = 0.0f;

    // the script's four food models are the shop's items
    m_KeeperModel = GetKeeperModel(ShopName);
    for (int32 i = 0; i < CShopping::GetNumItemsInShop() && m_NumItemModels < 8; i++)
    {
        m_ItemModels[m_NumItemModels] = CShopping::GetItemInShop(i);
        RequestModel(m_ItemModels[m_NumItemModels++]);
    }
    AudioEngine.PreloadMissionAudio(FOOD_AUDIO_SLOT, FOOD_AUDIO_BANK);
    RequestModel(m_KeeperModel);
    LoadAllModelsNow();
}

CFastFood::~CFastFood()
{
    if (!m_bTerminated)
        Terminate();
    // the script leaves the item in the world; a native brain cleans it up
    DeleteItem();
}

bool CFastFood::IsPlayerPlaying() const
{
    return CWorld::Players[0].PlayerState == CPlayerInfo::PLAYERSTATE_PLAYING && CWorld::Players[0].pPed != NULL;
}

bool CFastFood::IsKeeperDead() const
{
    if (m_pKeeper == NULL)
        return true;
    const int State = m_pKeeper->GetPedState();
    return State == PED_DEAD || State == PED_DIE || State == PED_DIE_BY_STEALTH;
}

bool CFastFood::ShopChanged() const
{
    char ShopName[8];
    GetLoadedShop(ShopName);
    return strncmp(ShopName, m_ShopName, 8) != 0;
}

bool CFastFood::IsShop(const char *pName) const
{
    char ShopName[8];
    GetLoadedShop(ShopName);
    return strncmp(ShopName, pName, 8) == 0;
}

// is_button_pressed 0
bool CFastFood::IsButtonPressed(int Button) const
{
    CPad *pPad = CPad::GetPad(0);
    if (pPad->JustOutOfFrontEnd)
        return false;
    switch (Button)
    {
    case 10:
        return pPad->GetDPadLeft() != 0;
    case 11:
        return pPad->GetDPadRight() != 0;
    case 15:
        return pPad->GetButtonTriangle() != 0;
    case 16:
        return pPad->GetButtonCross() != 0;
    }
    return false;
}

// locate_(stopped_)char_on_foot_3d $3 at the counter, 1 x 1 x 4
bool CFastFood::IsPlayerAtCounter(bool bStopped, bool bSphere)
{
    CPed *pPed = CWorld::Players[0].pPed;
    const CVector &Pos = m_CounterPos;
    bool bResult = false;
    if (!bStopped || CTheScripts::IsPedStopped(pPed))
    {
        const CVector CharPos =
            pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle ? pPed->m_pMyVehicle->GetPosition() : pPed->GetPosition();
        bResult = !pPed->m_nPedFlags.bInVehicle && CharPos.x >= Pos.x - 1.0f && CharPos.x <= Pos.x + 1.0f &&
                  CharPos.y >= Pos.y - 1.0f && CharPos.y <= Pos.y + 1.0f && CharPos.z >= Pos.z - 4.0f &&
                  CharPos.z <= Pos.z + 4.0f;
    }
    if (bSphere)
        CTheScripts::HighlightImportantArea((u_native)this + (bStopped ? 1 : 2), Pos.x - 1.0f, Pos.y - 1.0f,
                                            Pos.x + 1.0f, Pos.y + 1.0f, Pos.z);
    return bResult;
}

// task_play_anim_non_interruptable on the keeper, then the script's $10052 = 0 and its time read
void CFastFood::PlayKeeperAnim(const char *pAnim, float fBlendDelta, bool bLoop, bool bHold)
{
    int32 flags = ABA_FLAG_ISPARTIAL;
    if (bLoop)
        flags |= ABA_FLAG_ISLOOPED;
    if (!bHold)
        flags |= ABA_FLAG_ISFINISHAUTOREMOVE;
    GivePedTask(m_pKeeper, new CTaskSimpleRunNamedAnim(pAnim, "FOOD", flags, fBlendDelta, -1, true, false, false, false),
                COMMAND_TASK_PLAY_ANIM_NON_INTERRUPTABLE);
    m_fAnimTime = 0.0f;
    ReadAnimTime(m_pKeeper, pAnim);
}

// is_char_playing_anim and get_char_anim_current_time
void CFastFood::ReadAnimTime(CPed *pPed, const char *pAnim)
{
    if (pPed == NULL)
        return;
    CAnimBlendAssociation *pAnimAssoc = RpAnimBlendClumpGetAssociation((RpClump *)pPed->m_pRwObject, pAnim);
    if (pAnimAssoc)
        m_fAnimTime = pAnimAssoc->GetCurrentTime() / pAnimAssoc->GetTotalTime();
}

void CFastFood::KeeperSay(int Context)
{
    if (m_pKeeper)
        m_pKeeper->Say(Context, 0, 1.0f, false, false, false);
}

// 0760 to 078c: the current item on the keeper's tray
void CFastFood::CreateItem()
{
    m_ItemKey = CShopping::GetItemInShop(m_ItemIndex);

    // create_object; 9693 releases the models, so make sure the item is there
    if (!CStreaming::HasModelLoaded(m_ItemKey))
    {
        RequestModel(m_ItemKey);
        LoadAllModelsNow();
    }
    CBaseModelInfo *pModel = CModelInfo::GetModelInfo(m_ItemKey);
    pModel->SetAlpha(255);
    m_pItem = CObject::Create(m_ItemKey, false);
    if (m_pItem)
    {
        m_pItem->ObjectCreatedBy = MISSION_BRAIN_OBJECT;
        const CVector Pos(m_TrayPos.x, m_TrayPos.y,
                          m_TrayPos.z + m_pItem->GetDistanceFromCentreOfMassToBaseOfModel());
        m_pItem->SetPosition(Pos);
        m_pItem->SetOrientation(0.0f, 0.0f, 0.0f);
        m_pItem->UpdateRwMatrix();
        m_pItem->UpdateRwFrame();
        if (pModel->AsLodAtomicModelInfoPtr())
            m_pItem->SetupBigBuilding();
        CTheScripts::ClearSpaceForMissionEntity(Pos, m_pItem);
        CWorld::Add(m_pItem);
        REGISTER_REFERENCE(m_pItem, (CEntity **)&m_pItem);
    }

    m_Price = CShopping::GetPrice(m_ItemKey);
    strncpy(m_ItemName, CShopping::GetNameTag(m_ItemKey), 8);
}

// 12910: delete_object
void CFastFood::DeleteItem()
{
    if (m_pItem)
    {
        CObject *pItem = m_pItem;
        CLEAR_REFERENCE(m_pItem);
        m_pItem = NULL;
        CWorld::Remove(pItem);
        CWorld::RemoveReferencesToDeletedObject(pItem);
        delete pItem;
    }
}

void CFastFood::DeleteMealMenu()
{
    if (m_bMenu)
    {
        CMenuSystem::SwitchOffMenu(m_Menu);
        CScriptDraw::ClearHelp();
        m_bMenu = false;
    }
}

void CFastFood::DeleteMenus()
{
    DeleteMealMenu();
    if (m_bBoughtMenu)
    {
        CMenuSystem::SwitchOffMenu(m_BoughtMenu);
        CScriptDraw::ClearHelp();
        m_bBoughtMenu = false;
    }
}

static int32 CreateMenu(float y)
{
    // create_menu 'FOODCHO' 29 y 93 2 0 1 1
    char Title[] = "FOODCHO";
    const float ScaleX = RsGlobal.screenWidth / DEFAULT_SCREEN_WIDTH;
    return CMenuSystem::CreateNewMenu(MENU_TYPE_STANDARD, Title, 29.0f * ScaleX,
                                      y * (RsGlobal.screenHeight / DEFAULT_SCREEN_HEIGHT), 93.0f * ScaleX, 2, false,
                                      true, 1);
}

// the two columns: the meal and its cost
static void SetMenuColumns(int32 Menu, const char *pItem, int32 Price)
{
    char Meal[] = "MEAL", Cost[] = "COST", Dollar[] = "DOLLAR", Empty[] = "";
    char Item[10];
    strncpy(Item, pItem, 9);
    Item[9] = '\0';

    CMenuSystem::SetColumnOrientation(Menu, 0, 1);
    CMenuSystem::InsertMenu(Menu, 0, Meal, Item, Empty, Empty, Empty, Empty, Empty, Empty, Empty, Empty, Empty, Empty,
                            Empty);
    CMenuSystem::SetColumnOrientation(Menu, 1, 2);
    CMenuSystem::InsertMenu(Menu, 1, Cost, Empty, Empty, Empty, Empty, Empty, Empty, Empty, Empty, Empty, Empty, Empty,
                            Empty);
    CMenuSystem::InsertOneMenuItemWithNumber(Menu, 1, 0, Dollar, Price, -1);

    // set_menu_column_width scales a uint16
    uint16 Width = 140;
    Width = Width * (RsGlobal.screenWidth / DEFAULT_SCREEN_WIDTH);
    CMenuSystem::SetColumnWidth(Menu, 0, Width);
    Width = 46;
    Width = Width * (RsGlobal.screenWidth / DEFAULT_SCREEN_WIDTH);
    CMenuSystem::SetColumnWidth(Menu, 1, Width);
}

// 12269
void CFastFood::ShowMenu()
{
    if (m_bMenu)
        return;

    // print_help_forever from the mini game script itself
    char *pString = TheText.Get("FOOD_H");
    CHud::SetHelpMessage(pString, false, true, false);
    if (CTheScripts::bAddNextMessageToPreviousBriefs)
        CMessages::AddToPreviousBriefArray(pString, -1, -1, -1, -1, -1, -1, NULL);
    CTheScripts::bAddNextMessageToPreviousBriefs = true;

    // german takes more room
    m_Menu = CreateMenu(FrontEndMenuManager.m_PrefsLanguage == 2 ? 165.0f : 145.0f);
    SetMenuColumns(m_Menu, m_ItemName, m_Price);
    m_bMenu = true;
}

// the keeper puts his hands up once shot at or robbed
void CFastFood::CheckHandsUp()
{
    if (m_bHandsUp || m_pKeeper == NULL)
        return;
    if (CDarkel::CheckDamagedWeaponType(m_pKeeper->LastDamagedWeaponType, WEAPONTYPE_ANYWEAPON) || ms_bRobbed)
    {
        KeeperSay(SAY_ROBBED);
        GivePedTask(m_pKeeper, new CTaskSimpleHandsUp(SCRIPT_LOOK_AT_FOREVER), COMMAND_TASK_HANDS_UP);
        ms_bRobbed = true;
        m_bHandsUp = true;
    }
}

void CFastFood::ReleaseModels()
{
    for (int i = 0; i < m_NumItemModels; i++)
        ReleaseModel(m_ItemModels[i]);
}

// set_char_health $3
void CFastFood::SetPlayerHealth(int32 Health)
{
    CPed *pPed = CWorld::Players[0].pPed;
    if (Health == 0)
    {
        CTask *pTask = new CTaskComplexDie(WEAPONTYPE_UNARMED, ANIM_STD_PED, ANIM_STD_KO_FRONT, 4.0f, 0.0f, false, false,
                                           0, false);
        CEventScriptCommand Event(TASK_PRIORITY_PRIMARY, pTask, false);
        pPed->GetPedIntelligence()->AddEvent(Event, false);
    }
    else
        pPed->m_nHealth = MIN(CWorld::Players[0].MaxHealth, Health);
}

// 9693
void CFastFood::ResetCounter()
{
    CMessages::ClearThisPrint(TheText.Get("SHOPNO"));
    CMessages::ClearThisPrint(TheText.Get("FOOD1"));
    DeleteMenus();
    m_bTrayUp = false;
    m_ItemIndex = 0;
    m_bBought = false;
    m_Stage = 2;
    m_bNoMoneyShown = false;
    ReleaseModels();
    if (m_bKeeperCreated)
        CScriptDraw::ClearHelp();
}

// 9870: terminate_this_script
void CFastFood::Terminate()
{
    m_bTerminated = true;
    CMessages::ClearThisPrint(TheText.Get("SHOPNO"));
    CMessages::ClearThisPrint(TheText.Get("FOOD1"));
    if (m_bKeeperCreated)
        CScriptDraw::ClearHelp();
    DeleteMenus();
    m_bKeeperCreated = false;
    m_ItemIndex = 0;
    m_bTrayUp = false;
    m_bBought = false;
    m_bHandsUp = false;
    m_VomitStage = 0;
    m_Stage = 0;
    m_bNoMoneyShown = false;
    // $10045 is cleared too
    ms_bRefused = false;
    if (m_pPuke)
    {
        m_pPuke->Kill();
        m_pPuke = NULL;
    }
    if (m_pKeeper)
    {
        CPed *pKeeper = m_pKeeper;
        CLEAR_REFERENCE(m_pKeeper);
        m_pKeeper = NULL;
        CTheScripts::RemoveThisPed(pKeeper);
    }
    ReleaseModel(m_KeeperModel);
    ReleaseModels();
    CTheScripts::UseTextCommands = 1;
    CStats::bShowUpdateStats = TRUE;
    CTheScripts::bMiniGameInProgress = FALSE;
    CTheScripts::bDisplayNonMiniGameHelpMessages = TRUE;
    AudioEngine.ClearMissionAudio(FOOD_AUDIO_SLOT);
}

// a dead keeper inside a wait: 9693, 9870 if the shop changed, then back to the main loop
bool CFastFood::Abort()
{
    ResetCounter();
    if (ShopChanged())
    {
        Terminate();
        return false;
    }
    return EndLoop();
}

bool CFastFood::Wait(int Step)
{
    m_Step = Step;
    m_bInWait = true;
    return true;
}

bool CFastFood::WaitAnim(const char *pAnim, int Next)
{
    m_pWaitAnim = pAnim;
    m_NextStep = Next;
    m_Step = STEP_WAIT_ANIM;
    return false;
}

// the script's 32@ loops
bool CFastFood::WaitTime(UInt32 Time, int Next, const char *pAnim)
{
    m_pWaitAnim = pAnim;
    m_WaitStart = CTimer::GetTimeInMilliseconds();
    m_WaitTime = Time;
    m_NextStep = Next;
    return Wait(STEP_WAIT_TIME);
}

// goto 574, whose first line is wait 0
bool CFastFood::EndLoop()
{
    m_Step = STEP_LOOP;
    m_bInWait = false;
    return true;
}

// $88 == 2: a mission takes the player away from the counter
bool CFastFood::MissionFade()
{
    if (ms_MissionStage != 2)
        return false;
    TheCamera.SetFadeColour(0, 0, 0);
    TheCamera.Fade(0.0f, 0);
    DeleteItem();
    if (m_pKeeper)
    {
        CPed *pKeeper = m_pKeeper;
        CLEAR_REFERENCE(m_pKeeper);
        m_pKeeper = NULL;
        CTheScripts::RemoveThisPed(pKeeper);
    }
    ms_MissionStage = 3;
    m_bMenu = false;
    m_bBoughtMenu = false;
    m_bNoMoneyShown = false;
    m_bTrayUp = false;
    m_ItemIndex = 0;
    m_Stage = 2;
    return true;
}

bool CFastFood::Process()
{
    // every loop starts with is_player_playing after its wait
    if (!IsPlayerPlaying())
    {
        Terminate();
        return false;
    }

    CPlayerPed *pPlayer = CWorld::Players[0].pPed;

    if (m_bInWait)
    {
        m_bInWait = false;
        if (m_Step == STEP_VOMIT_WAIT)
        {
            if (m_VomitStage == 0 && m_fAnimTime >= 0.463f)
            {
                if (AudioEngine.GetMissionAudioLoadingStatus(FOOD_AUDIO_SLOT) == 1)
                    AudioEngine.ReportMissionAudioEvent(FOOD_SOUND_VOMIT, (CPed *)pPlayer);
                m_VomitStage = 1;
            }
            if (m_VomitStage == 1 && m_fAnimTime >= 0.52f)
            {
                if (m_pPuke)
                    m_pPuke->Play();
                m_VomitStage = 2;
            }
            // read without the is_char_playing_anim check
            m_fAnimTime = 0.0f;
            ReadAnimTime(pPlayer, "EAT_VOMIT_P");
            if (IsKeeperDead())
                return Abort();
        }
        else
        {
            if (IsKeeperDead())
                return Abort();
            if (m_pWaitAnim && (m_Step == STEP_WAIT_ANIM || m_Step == STEP_WAIT_TIME))
                ReadAnimTime(m_pKeeper, m_pWaitAnim);
            if (m_Step == STEP_WAIT_LEAVE && m_bLeaveHandsUp)
                CheckHandsUp();
        }
    }

    for (;;)
    {
        switch (m_Step)
        {
        case STEP_WAIT_ANIM:
            if (m_fAnimTime != 1.0f)
                return Wait(STEP_WAIT_ANIM);
            m_Step = m_NextStep;
            break;

        case STEP_WAIT_TIME:
            if (CTimer::GetTimeInMilliseconds() - m_WaitStart < m_WaitTime)
                return Wait(STEP_WAIT_TIME);
            m_Step = m_NextStep;
            break;

        case STEP_WAIT_BUTTON:
            if (IsButtonPressed(m_WaitButton))
                return Wait(STEP_WAIT_BUTTON);
            m_Step = m_NextStep;
            break;

        case STEP_WAIT_LEAVE:
            if (IsPlayerAtCounter(false, m_bLeaveSphere))
                return Wait(STEP_WAIT_LEAVE);
            m_Step = m_NextStep;
            break;

        // 574
        case STEP_LOOP:
        {
            char ShopName[8];
            GetLoadedShop(ShopName);
            if (ShopName[0] == '\0')
            {
                Terminate();
                return false;
            }

            if (m_Stage > 0 && FrontEndMenuManager.HasLanguageChanged())
            {
                CScriptDraw::ClearHelp();
                if (m_bMenu)
                    CMenuSystem::SwitchOffMenu(m_Menu);
                if (m_bBoughtMenu)
                    CMenuSystem::SwitchOffMenu(m_BoughtMenu);
                m_bMenu = false;
                m_bBoughtMenu = false;
            }

            if (m_Stage == 0)
            {
                m_NumItems = CShopping::GetNumItemsInShop();
                // the counter's offset from the pizza stack's
                if (IsShop("FDCHICK"))
                {
                    m_Offset[0] = -5.211f;
                    m_Offset[1] = 112.784f;
                    m_Offset[2] = 0.3f;
                }
                else if (IsShop("FDBURG"))
                {
                    m_Offset[0] = 1.566f;
                    m_Offset[1] = 51.419f;
                    m_Offset[2] = 0.01f;
                }
                if (IsFastFoodShop(ShopName))
                {
                    m_Offset[3] = 0.0f;
                    strncpy(m_ShopName, ShopName, 8);
                    m_Stage = 1;
                }
            }

            if (m_Stage == 1)
            {
                CTheScripts::UseTextCommands = 2;
                CStats::bShowUpdateStats = FALSE;
                m_KeeperPos[0] = 374.0f + m_Offset[0];
                m_KeeperPos[1] = -117.141f + m_Offset[1];
                m_KeeperPos[2] = 1000.54f + m_Offset[2];
                m_KeeperPos[3] = 180.0f + m_Offset[3];
                m_MenuCamPos = CVector(374.0f + m_Offset[0], -119.187f + m_Offset[1], 1002.02f + m_Offset[2]);
                m_MenuCamLook = CVector(373.953f + m_Offset[0], -118.189f + m_Offset[1], 1001.97f + m_Offset[2]);
                m_VomitCamPos = CVector(374.717f + m_Offset[0], -122.55f + m_Offset[1], 1002.57f + m_Offset[2]);
                m_VomitCamLook = CVector(374.599f + m_Offset[0], -121.608f + m_Offset[1], 1002.26f + m_Offset[2]);

                if (!m_bKeeperCreated)
                {
                    // create_char 19 (an emergency ped type)
                    if (!CStreaming::HasModelLoaded(m_KeeperModel))
                    {
                        RequestModel(m_KeeperModel);
                        LoadAllModelsNow();
                    }
                    CPed *pPed = new CEmergencyPed(PEDTYPE_FIRE, m_KeeperModel);
                    pPed->GetPedIntelligence()->AddTaskDefault(
                        new CTaskSimpleStandStill(SCRIPT_STAND_STILL_FOREVER, true, false, 8.0f), false);
                    pPed->SetCharCreatedBy(MISSION_CHAR);
                    pPed->m_nPedFlags.bAllowMedicsToReviveMe = false;
                    const CVector Pos(m_KeeperPos[0], m_KeeperPos[1], m_KeeperPos[2] + 1.0f);
                    pPed->SetPosition(Pos);
                    pPed->SetOrientation(0.0f, 0.0f, 0.0f);
                    CTheScripts::ClearSpaceForMissionEntity(Pos, pPed);
                    CWorld::Add(pPed);
                    CPopulation::ms_nTotalMissionPeds++;
                    m_pKeeper = pPed;
                    REGISTER_REFERENCE(m_pKeeper, (CEntity **)&m_pKeeper);

                    // set_char_proofs 1 1 1 1 1
                    pPed->m_nPhysicalFlags.bNotDamagedByBullets = true;
                    pPed->m_nPhysicalFlags.bNotDamagedByFlames = true;
                    pPed->m_nPhysicalFlags.bIgnoresExplosions = true;
                    pPed->m_nPhysicalFlags.bNotDamagedByCollisions = true;
                    pPed->m_nPhysicalFlags.bNotDamagedByMelee = true;
                    const float fHeading = DEGTORAD(m_KeeperPos[3]);
                    pPed->m_fCurrentHeading = fHeading;
                    pPed->m_fDesiredHeading = fHeading;
                    pPed->SetHeading(fHeading);
                    pPed->UpdateRwMatrix();
                    pPed->m_nPhysicalFlags.bOnlyDamagedByPlayer = true;
                    pPed->GetPedIntelligence()->SetPedDecisionMakerType(
                        CTheScripts::GetActualScriptThingIndex(KEEPER_DECISION_MAKER, SCRIPT_THING_DECISION_MAKER));
                    pPed->m_nHealth = 500.0f;
                    if (pPed->m_nMaxHealth == 100.0f)
                        pPed->m_nMaxHealth = 500.0f;
                    m_CounterPos = Multiply3x3(pPed->GetMatrix(), CVector(0.0f, 2.5f, 0.0f)) + pPed->GetPosition();
                    m_bHandsUp = false;
                    m_bKeeperCreated = true;
                }
                m_Stage = 2;
            }
            m_Step = STEP_STAGE2;
            break;
        }

        // 1450: waiting for the player at the counter
        case STEP_STAGE2:
            if (m_Stage == 2)
            {
                if (ShopChanged())
                {
                    Terminate();
                    return false;
                }
                if (IsKeeperDead() || m_bHandsUp)
                    return Abort();

                CheckHandsUp();
                if (!m_bHandsUp)
                {
                    if (ms_MealsEaten < MAX_MEALS)
                    {
                        m_bSphere = true;
                        if (IsPlayerAtCounter(true, m_bSphere) && pPlayer->CanPlayerStartMission())
                        {
                            KeeperSay(SAY_GREET);
                            // a mission's money for a meal
                            if (ms_MissionStage < 2 && ms_MissionFlag == 1 && CWorld::Players[0].Score < 2)
                                CWorld::Players[0].Score += 2;
                            m_Stage = 3;
                        }
                    }
                    else
                    {
                        // the script tests is_char_dead where it means the opposite, so it never says FOOD1 here
                        if (!ms_bRefused)
                            return Abort();
                        if (ShopChanged())
                        {
                            Terminate();
                            return false;
                        }
                    }
                }
            }
            m_Step = STEP_STAGE3;
            break;

        case STEP_STAGE3:
            m_Step = m_Stage == 3 ? STEP_ENTER : STEP_STAGE4;
            break;

        // 2044: the player steps up and the keeper brings the tray
        case STEP_ENTER:
        {
            CWorld::Players[0].MakePlayerSafe(true, 10.0f);
            CTheScripts::bMiniGameInProgress = TRUE;
            CTheScripts::bDisplayNonMiniGameHelpMessages = FALSE;
            // set_char_coordinates_dont_warp_gang_no_offset
            CTheScripts::ClearSpaceForMissionEntity(m_CounterPos, pPlayer);
            pPlayer->Teleport(m_CounterPos, false);
            m_PlayerPos = pPlayer->GetPosition();
            // set_char_heading $3 $10055, which is always 0
            pPlayer->m_fCurrentHeading = 0.0f;
            pPlayer->m_fDesiredHeading = 0.0f;
            pPlayer->SetHeading(0.0f);
            pPlayer->UpdateRwMatrix();
            m_StoredHealth = (int32)pPlayer->m_nHealth;
            pPlayer->GetPedIntelligence()->FlushImmediately(true);
            CWorld::ClearExcitingStuffFromArea(m_PlayerPos, 1.0f, 1);

            if (IsKeeperDead())
                return Abort();
            const CVector &KeeperPos = m_pKeeper->GetPosition();
            if (KeeperPos.x != m_KeeperPos[0] || KeeperPos.y != m_KeeperPos[1] || KeeperPos.z != m_KeeperPos[2])
            {
                // set_char_coordinates and set_char_heading
                const CVector Pos(m_KeeperPos[0], m_KeeperPos[1],
                                  m_KeeperPos[2] + m_pKeeper->GetDistanceFromCentreOfMassToBaseOfModel());
                CTheScripts::ClearSpaceForMissionEntity(Pos, m_pKeeper);
                m_pKeeper->Teleport(Pos, false);
                const float fHeading = DEGTORAD(m_KeeperPos[3]);
                m_pKeeper->m_fCurrentHeading = fHeading;
                m_pKeeper->m_fDesiredHeading = fHeading;
                m_pKeeper->SetHeading(fHeading);
                m_pKeeper->UpdateRwMatrix();
            }
            m_TrayPos = Multiply3x3(m_pKeeper->GetMatrix(), CVector(0.0f, 0.8f, 0.1f)) + m_pKeeper->GetPosition();
            if (RpAnimBlendClumpGetAssociation((RpClump *)m_pKeeper->m_pRwObject, "SHP_TRAY_POSE") == NULL)
                PlayKeeperAnim("SHP_TRAY_IN", 4.0f, false, true);
            KeeperSay(SAY_GREET);
            ReadAnimTime(m_pKeeper, "SHP_TRAY_IN");
            return WaitTime(600, STEP_ENTER_CAMERA, "SHP_TRAY_IN");
        }

        case STEP_ENTER_CAMERA:
            pPlayer->GetPlayerData()->m_nChosenWeapon = WEAPONSLOT_TYPE_UNARMED;
            TheCamera.SetCamPositionForFixedMode(m_MenuCamPos, CVector(0.0f, 0.0f, 0.0f));
            TheCamera.TakeControlNoEntity(m_MenuCamLook, 2, 1);
            if (RpAnimBlendClumpGetAssociation((RpClump *)m_pKeeper->m_pRwObject, "SHP_TRAY_POSE") == NULL)
                WaitAnim("SHP_TRAY_IN", STEP_ENTER_POSE);
            else
                m_Step = STEP_ENTER_POSE;
            break;

        case STEP_ENTER_POSE:
            if (IsKeeperDead())
                return Abort();
            PlayKeeperAnim("SHP_TRAY_POSE", 4.0f, false, true);
            WaitAnim("SHP_TRAY_POSE", STEP_ENTER_LIFT_IN);
            break;

        case STEP_ENTER_LIFT_IN:
            if (IsKeeperDead())
                return Abort();
            PlayKeeperAnim("SHP_TRAY_LIFT_IN", 4.0f, false, true);
            WaitAnim("SHP_TRAY_LIFT_IN", STEP_ENTER_ITEM);
            break;

        case STEP_ENTER_ITEM:
            AudioEngine.ReportMissionAudioEvent(FOOD_SOUND_TRAY, m_PlayerPos);
            m_ItemIndex = 0;
            m_bTrayUp = false;
            CreateItem();
            if (IsKeeperDead())
                return Abort();
            {
                // task_pick_up_object $10032 $10037 0 0 0 6 16 "NULL" "NULL" 0
                CVector Offset(0.0f, 0.0f, 0.0f);
                CTask *pTask = new CTaskSimpleHoldEntity(m_pItem, &Offset, 6, 16, ANIM_STD_NUM, ANIM_STD_PED, false);
                m_pKeeper->GetPedIntelligence()->AddTaskSecondaryPartialAnim(pTask);
                const int iVacantSlot = CPedScriptedTaskRecord::GetVacantSlot();
                CPedScriptedTaskRecord::ms_scriptedTasks[iVacantSlot].Set(m_pKeeper, COMMAND_TASK_PICK_UP_OBJECT, pTask);
            }
            PlayKeeperAnim("SHP_TRAY_LIFT", 1000.0f, false, true);
            m_bTrayUp = true;
            WaitAnim("SHP_TRAY_LIFT", STEP_ENTER_LIFT_LOOP);
            break;

        case STEP_ENTER_LIFT_LOOP:
            if (IsKeeperDead())
                return Abort();
            PlayKeeperAnim("SHP_TRAY_LIFT_LOOP", 1000.0f, true, false);
            m_Stage = 4;
            m_Step = STEP_STAGE4;
            break;

        // 4349: the menu
        case STEP_STAGE4:
        {
            if (m_Stage != 4)
                return EndLoop();
            if (ms_bRefused)
            {
                m_Step = STEP_EXIT_CHECK;
                break;
            }
            if (CPad::GetPad(0)->NewState.LeftStickX < -100 || IsButtonPressed(10))
            {
                DeleteMealMenu();
                m_bNoMoneyShown = false;
                m_ItemIndex--;
                return WaitTime(150, STEP_LEFT_DONE);
            }
            m_Step = STEP_RIGHT;
            break;
        }

        case STEP_LEFT_DONE:
            m_bBought = false;
            m_bTrayUp = false;
            m_Step = STEP_RIGHT;
            break;

        case STEP_RIGHT:
            if (CPad::GetPad(0)->NewState.LeftStickX > 100 || IsButtonPressed(11))
            {
                DeleteMealMenu();
                m_bNoMoneyShown = false;
                m_ItemIndex++;
                return WaitTime(150, STEP_RIGHT_DONE);
            }
            m_Step = STEP_WRAP;
            break;

        case STEP_RIGHT_DONE:
            m_bTrayUp = false;
            m_bBought = false;
            m_Step = STEP_WRAP;
            break;

        case STEP_WRAP:
            if (m_ItemIndex < 0)
                m_ItemIndex = m_NumItems - 1;
            if (m_ItemIndex == m_NumItems)
                m_ItemIndex = 0;
            m_Step = m_bTrayUp ? STEP_SHOW_MENU : STEP_TRAY_RETURN;
            break;

        // the keeper swaps the item on the tray
        case STEP_TRAY_RETURN:
            if (IsKeeperDead())
                return Abort();
            PlayKeeperAnim("SHP_TRAY_RETURN", 4.0f, false, true);
            WaitAnim("SHP_TRAY_RETURN", STEP_TRAY_NEW_ITEM);
            break;

        case STEP_TRAY_NEW_ITEM:
            DeleteItem();
            CreateItem();
            AudioEngine.ReportMissionAudioEvent(FOOD_SOUND_TRAY, m_PlayerPos);
            if (IsKeeperDead())
                return Abort();
            {
                CVector Offset(0.0f, 0.0f, 0.0f);
                CTask *pTask = new CTaskSimpleHoldEntity(m_pItem, &Offset, 6, 16, ANIM_STD_NUM, ANIM_STD_PED, false);
                m_pKeeper->GetPedIntelligence()->AddTaskSecondaryPartialAnim(pTask);
                const int iVacantSlot = CPedScriptedTaskRecord::GetVacantSlot();
                CPedScriptedTaskRecord::ms_scriptedTasks[iVacantSlot].Set(m_pKeeper, COMMAND_TASK_PICK_UP_OBJECT, pTask);
            }
            PlayKeeperAnim("SHP_TRAY_LIFT", 1000.0f, false, true);
            WaitAnim("SHP_TRAY_LIFT", STEP_TRAY_LIFT_LOOP);
            break;

        case STEP_TRAY_LIFT_LOOP:
            if (IsKeeperDead())
                return Abort();
            PlayKeeperAnim("SHP_TRAY_LIFT_LOOP", 1000.0f, true, false);
            m_bTrayUp = true;
            m_Step = STEP_SHOW_MENU;
            break;

        case STEP_SHOW_MENU:
            if (!ms_bRefused)
                ShowMenu();
            if (IsButtonPressed(16))
            {
                m_WaitButton = 16;
                m_NextStep = STEP_BUY;
                return Wait(STEP_WAIT_BUTTON);
            }
            m_Step = STEP_EXIT_CHECK;
            break;

        // 6101: cross released
        case STEP_BUY:
        {
            m_bNoMoneyShown = false;
            CMessages::ClearThisPrint(TheText.Get("SHOPNO"));
            CMessages::ClearThisPrint(TheText.Get("FOOD1"));
            const int32 Score = CWorld::Players[0].Score;
            if (Score >= m_Price)
            {
                if (ms_MealsEaten < MAX_MEALS)
                {
                    CShopping::Buy(m_ItemKey, 0);
                    m_bBought = true;
                    if (AudioEngine.GetMissionAudioLoadingStatus(FOOD_AUDIO_SLOT) == 1 &&
                        AudioEngine.IsMissionAudioSampleFinished(FOOD_AUDIO_SLOT))
                        AudioEngine.ReportMissionAudioEvent(FOOD_SOUND_BURP, (CPed *)pPlayer);
                    if (!ms_bMealTimer)
                    {
                        ms_MealTimerStart = CTimer::GetTimeInMilliseconds();
                        ms_bMealTimer = true;
                    }
                    AudioEngine.ReportMissionAudioEvent(FOOD_SOUND_BUY, m_PlayerPos);
                    ms_MealsEaten++;
                    if (IsKeeperDead())
                        return Abort();
                    KeeperSay(SAY_BOUGHT);

                    DeleteMealMenu();
                    if (!m_bBoughtMenu)
                    {
                        char Bought[] = "BOUGHT";
                        m_BoughtMenu = CreateMenu(25.0f);
                        SetMenuColumns(m_BoughtMenu, Bought, m_Price);
                        m_bBoughtMenu = true;
                    }
                    // 1000 >= 32@
                    return WaitTime(1001, STEP_BOUGHT_DONE);
                }
                if (!ms_bRefused)
                {
                    m_Step = STEP_REFUSE;
                    break;
                }
            }
            else if (!m_bNoMoneyShown)
            {
                if (IsKeeperDead())
                    return Abort();
                AudioEngine.ReportMissionAudioEvent(FOOD_SOUND_NO, m_PlayerPos);
                KeeperSay(SAY_NO_MONEY);
                CScriptDraw::PrintNow("SHOPNO", 5000, 1);
                m_bNoMoneyShown = true;
            }
            m_Step = STEP_EXIT_CHECK;
            break;
        }

        case STEP_BOUGHT_DONE:
            if (m_bBoughtMenu)
            {
                CMenuSystem::SwitchOffMenu(m_BoughtMenu);
                m_bBoughtMenu = false;
            }
            if (!m_bMenu)
                ShowMenu();
            if (ms_MissionStage == 1)
                ms_MissionStage = 2;
            m_Step = STEP_EXIT_CHECK;
            break;

        // 7007: one meal too many
        case STEP_REFUSE:
        {
            if (IsKeeperDead())
                return Abort();
            KeeperSay(SAY_REFUSE);
            AudioEngine.ReportMissionAudioEvent(FOOD_SOUND_NO, m_PlayerPos);
            CScriptDraw::PrintNow("FOOD1", 5000, 1);
            DeleteMenus();
            if (ms_MissionStage == 2)
            {
                TheCamera.SetIgnoreFadingForMusic(true);
                MissionFade();
                m_bTrayUp = false;
                SetPlayerHealth(m_StoredHealth);
                // $28 = 1 is the mission's
                return EndLoop();
            }

            ResetCounter();
            DeleteItem();
            if (m_StoredHealth >= 10)
            {
                m_StoredHealth -= 10;
                if (m_StoredHealth < 10)
                    m_StoredHealth = 10;
            }
            SetPlayerHealth(m_StoredHealth);
            TheCamera.SetCamPositionForFixedMode(m_VomitCamPos, CVector(0.0f, 0.0f, 0.0f));
            TheCamera.TakeControlNoEntity(m_VomitCamLook, 2, 1);

            m_PlayerPos = pPlayer->GetPosition();
            RwV3d PukePos;
            PukePos.x = m_PlayerPos.x + 0.355f;
            PukePos.y = m_PlayerPos.y - 0.116f;
            PukePos.z = m_PlayerPos.z - 0.048f;
            m_pPuke = g_fxMan.CreateFxSystem((char *)"PUKE", &PukePos, NULL, true);
            GivePedTask(pPlayer,
                        new CTaskSimpleRunNamedAnim("EAT_VOMIT_P", "FOOD", ABA_FLAG_ISPARTIAL | ABA_FLAG_ISFINISHAUTOREMOVE,
                                                    4.0f, -1, true, false, false, false),
                        COMMAND_TASK_PLAY_ANIM_NON_INTERRUPTABLE);
            m_fAnimTime = 0.0f;
            pPlayer->Say(SAY_VOMIT_PLAYER, 0, 1.0f, false, false, false);

            if (IsKeeperDead())
                return Abort();
            GivePedTask(m_pKeeper,
                        new CTaskSimpleRunNamedAnim("EAT_VOMIT_SK", "FOOD",
                                                    ABA_FLAG_ISPARTIAL | ABA_FLAG_ISFINISHAUTOREMOVE, 1000.0f, -1, true,
                                                    false, false, false),
                        COMMAND_TASK_PLAY_ANIM_NON_INTERRUPTABLE);
            KeeperSay(SAY_VOMIT_KEEPER);
            ReadAnimTime(pPlayer, "EAT_VOMIT_P");
            m_Step = STEP_VOMIT_WAIT;
            break;
        }

        case STEP_VOMIT_WAIT:
            if (m_fAnimTime != 1.0f)
                return Wait(STEP_VOMIT_WAIT);
            if (m_pPuke)
            {
                m_pPuke->Stop();
                m_pPuke->Kill();
                m_pPuke = NULL;
            }
            m_Step = STEP_VOMIT_POSE;
            break;

        // 8863
        case STEP_VOMIT_POSE:
            if (IsKeeperDead())
                return Abort();
            PlayKeeperAnim("SHP_TRAY_POSE", 1000.0f, false, true);
            WaitAnim("SHP_TRAY_POSE", STEP_VOMIT_RELEASE);
            break;

        // 9227
        case STEP_VOMIT_RELEASE:
            CWorld::Players[0].MakePlayerSafe(false, 10.0f);
            CTheScripts::bMiniGameInProgress = FALSE;
            CTheScripts::bDisplayNonMiniGameHelpMessages = TRUE;
            TheCamera.SetCameraDirectlyBehindForFollowPed_CamOnAString();
            TheCamera.RestoreWithJumpCut();
            m_bLeaveSphere = false;
            m_bLeaveHandsUp = true;
            m_NextStep = STEP_VOMIT_LEFT;
            m_Step = STEP_WAIT_LEAVE;
            break;

        case STEP_VOMIT_LEFT:
            m_bMenu = false;
            m_bBoughtMenu = false;
            m_bTrayUp = false;
            m_ItemIndex = 0;
            m_Stage = 2;
            ms_bRefused = true;
            m_Step = STEP_EXIT_CHECK;
            break;

        // 10115: triangle leaves the counter
        case STEP_EXIT_CHECK:
            if (!IsButtonPressed(15))
                return EndLoop();
            DeleteMenus();
            m_WaitButton = 15;
            m_NextStep = STEP_EXIT;
            return Wait(STEP_WAIT_BUTTON);

        case STEP_EXIT:
            CMessages::ClearThisPrint(TheText.Get("SHOPNO"));
            CMessages::ClearThisPrint(TheText.Get("FOOD1"));
            if (MissionFade())
                return EndLoop();
            m_bSphere = false;
            if (m_bBought)
            {
                const char *pEatAnim = NULL;
                if (IsShop("FDBURG"))
                    pEatAnim = "EAT_BURGER";
                else if (IsShop("FDPIZA"))
                    pEatAnim = "EAT_PIZZA";
                else if (IsShop("FDCHICK"))
                    pEatAnim = "EAT_CHICKEN";
                if (pEatAnim)
                    GivePedTask(pPlayer,
                                CreatePlayAnimTask(pEatAnim, "FOOD", 4.0f, false, false, false, false, -1, false),
                                COMMAND_TASK_PLAY_ANIM);
            }
            if (IsKeeperDead())
                return Abort();
            KeeperSay(SAY_THANKS);
            PlayKeeperAnim("SHP_TRAY_RETURN", 1000.0f, false, true);
            WaitAnim("SHP_TRAY_RETURN", STEP_EXIT_LIFT_OUT);
            break;

        case STEP_EXIT_LIFT_OUT:
            DeleteItem();
            if (IsKeeperDead())
                return Abort();
            PlayKeeperAnim("SHP_TRAY_LIFT_OUT", 1000.0f, false, true);
            WaitAnim("SHP_TRAY_LIFT_OUT", STEP_EXIT_THANK);
            break;

        case STEP_EXIT_THANK:
            if (m_bBought && AudioEngine.GetMissionAudioLoadingStatus(FOOD_AUDIO_SLOT) == 1 &&
                AudioEngine.IsMissionAudioSampleFinished(FOOD_AUDIO_SLOT))
                AudioEngine.ReportMissionAudioEvent(FOOD_SOUND_BURP, (CPed *)pPlayer);
            m_bTrayUp = false;
            m_ItemIndex = 0;
            m_Stage = 2;
            m_bMenu = false;
            m_bBoughtMenu = false;
            m_bBought = false;
            // the script leaves the mini game flag set until it ends
            CWorld::Players[0].MakePlayerSafe(false, 10.0f);
            TheCamera.RestoreWithJumpCut();
            if (m_bKeeperCreated)
                CScriptDraw::ClearHelp();
            DeleteItem();
            if (IsKeeperDead())
                return Abort();
            PlayKeeperAnim("SHP_THANK", 1000.0f, false, true);
            KeeperSay(SAY_THANKS);
            WaitAnim("SHP_THANK", STEP_EXIT_POSE);
            break;

        case STEP_EXIT_POSE:
            if (IsKeeperDead())
                return Abort();
            PlayKeeperAnim("SHP_TRAY_POSE", 1000.0f, false, true);
            m_bLeaveSphere = true;
            m_bLeaveHandsUp = false;
            m_NextStep = STEP_EXIT_DONE;
            m_Step = STEP_WAIT_LEAVE;
            break;

        case STEP_EXIT_DONE:
            m_bSphere = true;
            return EndLoop();

        default:
            return EndLoop();
        }
    }
}
