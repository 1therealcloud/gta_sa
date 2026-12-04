#include <string.h>
#include "AmmuNation.h"
#include "../ScriptDraw.h"
#include "../../Animation/RpAnimBlend.h"
#include "../../Audio/AudioEngine.h"
#include "../../Control/commands.h"
#include "../../Control/entryexits.h"
#include "../../Control/script.h"
#include "../../Control/shopping.h"
#include "../../Core/Camera.h"
#include "../../Core/Pad.h"
#include "../../Core/Pools.h"
#include "../../Core/Stats.h"
#include "../../Core/Timer.h"
#include "../../Core/World.h"
#include "../../Core/player.h"
#include "../../FrontEnd/Frontend.h"
#include "../../FrontEnd/hud.h"
#include "../../FrontEnd/menusystem.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../../Objects/Object.h"
#include "../../Peds/CivilianPed.h"
#include "../../Peds/EmergencyPed.h"
#include "../../Peds/PedGroup.h"
#include "../../Peds/PedIntelligence.h"
#include "../../Peds/PedTaskRecord.h"
#include "../../Peds/PedType.h"
#include "../../Peds/PlayerPed.h"
#include "../../Peds/copped.h"
#include "../../Peds/population.h"
#include "../../Renderer/Streaming.h"
#include "../../Task/TaskAnims.h"
#include "../../Task/TaskBasic.h"
#include "../../Task/TaskSecondary.h"
#include "../../Text/messages.h"
#include "../../Text/text.h"
#include "../../Vehicles/Vehicle.h"
#include "../../Weapons/WeaponInfo.h"
#include "../../skeleton/skeleton.h"

// $2415, the clerk, and create_char's ped type
#define AMMU_CLERK_MODEL 179
#define AMMU_CLERK_PEDTYPE 19
#define AMMU_CLERK_DECISION_MAKER 65542
// the item that is body armour, and its model
#define AMMU_ITEM_ARMOUR 48
#define AMMU_ARMOUR_MODEL 373
#define AMMU_MAX_AMMO 9999

// clerk speech contexts
#define AMMU_SAY_HELLO 333
#define AMMU_SAY_BYE 331
#define AMMU_SAY_BOUGHT 323
#define AMMU_SAY_FULL 322
#define AMMU_SAY_NO_MONEY 324

// mission audio events
#define AMMU_SOUND_GUN_DOWN 1131
#define AMMU_SOUND_BOUGHT 1052
#define AMMU_SOUND_REFUSED 1053

// is_button_pressed 0 15 and 0 16
#define AMMU_TRIANGLE() (CPad::GetPad(0)->GetButtonTriangle() && !CPad::GetPad(0)->JustOutOfFrontEnd)
#define AMMU_CROSS() (CPad::GetPad(0)->GetButtonCross() && !CPad::GetPad(0)->JustOutOfFrontEnd)

static const int32 Models[] = {346, 372, 352, 349, 342, 373, 353, 350, 347, 363, 364, 357, 358, 355, 356, 348, 351};
#define AMMU_NUM_MODELS ((int)(sizeof(Models) / sizeof(Models[0])))

// the categories: $9617 GUN1 .. $9632 GUN8, each with the script's array size
static const char *const GroupKeys[AMMU_NUM_GROUPS] = {"GUN1", "GUN2", "GUN3", "GUN4", "GUN5", "GUN8"};
static const int GroupSizes[AMMU_NUM_GROUPS] = {3, 3, 2, 1, 2, 1};

static CAmmuNation *pCounter;
// INTMAN's 0@ and $1251
static int IntManState;
static int IntManArea;

static void CopyLabel(char *pDest, const char *pSrc)
{
    strncpy(pDest, pSrc, 8);
    pDest[7] = '\0';
}

// create_menu, set_menu_column and the like turn "DUMMY" into an empty entry
static void MenuLabel(char *pDest, const char *pSrc)
{
    pDest[0] = '\0';
    if (strcasecmp(pSrc, "DUMMY") != 0)
        strcpy(pDest, pSrc);
}

static void SetMenuColumn(int Menu, int Column, const char *pHeader, const char *const *pItems)
{
    char Header[10];
    char Items[AMMU_NUM_LABELS][10];
    MenuLabel(Header, pHeader);
    for (int i = 0; i < AMMU_NUM_LABELS; i++)
        MenuLabel(Items[i], pItems[i]);
    CMenuSystem::InsertMenu(Menu, Column, Header, Items[0], Items[1], Items[2], Items[3], Items[4], Items[5], Items[6],
                            Items[7], Items[8], Items[9], Items[10], Items[11]);
}

static void SetMenuColumnWidth(int Menu, int Column, int Width)
{
    uint16 width = Width;
    width = width * (RsGlobal.screenWidth / DEFAULT_SCREEN_WIDTH);
    CMenuSystem::SetColumnWidth(Menu, Column, width);
}

static void SetMenuItemWithNumber(int Menu, int Column, int Row, const char *pKey, int Number)
{
    char Label[10];
    strcpy(Label, pKey);
    CMenuSystem::InsertOneMenuItemWithNumber(Menu, Column, Row, Label, Number, -1);
}

// SetCharCoordinates for a ped on foot
static void SetCharCoordinates(CPed *pPed, CVector Pos, bool bWarpGang)
{
    Pos.z += pPed->GetDistanceFromCentreOfMassToBaseOfModel();
    CTheScripts::ClearSpaceForMissionEntity(Pos, pPed);
    CPedGroup *pPedGroup = CPedGroups::GetPedsGroup(pPed);
    if (pPedGroup && pPedGroup->GetGroupMembership()->IsLeader(pPed) && bWarpGang)
        pPedGroup->Teleport(Pos);
    else
        pPed->Teleport(Pos, false);
}

static void SetCharHeading(CPed *pPed, float fHeading)
{
    if (fHeading < 0.0f)
        fHeading += 360.0f;
    if (fHeading > 360.0f)
        fHeading -= 360.0f;
    if (pPed->m_nPedFlags.bInVehicle)
        return;
    pPed->m_fCurrentHeading = DEGTORAD(fHeading);
    pPed->m_fDesiredHeading = DEGTORAD(fHeading);
    pPed->SetHeading(DEGTORAD(fHeading));
    pPed->UpdateRwMatrix();
}

// locate_char_on_foot_3d and locate_stopped_char_on_foot_3d
static bool LocateCharOnFoot(CPed *pPed, const CVector &Target, float Width, float Depth, float Height, bool bStopped)
{
    CVector CharPos;
    if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
        CharPos = pPed->m_pMyVehicle->GetPosition();
    else
        CharPos = pPed->GetPosition();
    if (bStopped && !CTheScripts::IsPedStopped(pPed))
        return false;
    if (pPed->m_nPedFlags.bInVehicle)
        return false;
    return CharPos.x >= Target.x - Width && CharPos.x <= Target.x + Width && CharPos.y >= Target.y - Depth &&
           CharPos.y <= Target.y + Depth && CharPos.z >= Target.z - Height && CharPos.z <= Target.z + Height;
}

CAmmuNation::CAmmuNation()
    : m_State(0), m_SubState(0), m_PlayerHeading(0.0f), m_ClerkHeading(0.0f), m_pClerk(NULL), m_pGun(NULL),
      m_NumItems(0), m_CategoryMenu(0), m_bCategoryMenu(false), m_ItemMenu(0), m_bItemMenu(false), m_BuyMenu(0),
      m_bBuyMenu(false), m_BoughtMenu(0), m_bBoughtMenu(false), m_NumCategories(0), m_Item(0), m_Price(0),
      m_WeaponSlot(0), m_WeaponModel(0), m_AnimTime(0.0f), m_bNoMoneySaid(false), m_bRefusedSaid(false),
      m_Timer32(0), m_Timer33(0), m_bCleanedUp(false)
{
    m_ShopName[0] = '\0';
    m_Category[0] = '\0';
    m_ItemName[0] = '\0';
    m_LiftAnim[0] = '\0';
    m_LiftEndAnim[0] = '\0';
    m_ReturnStartAnim[0] = '\0';
    m_ReturnAnim[0] = '\0';
    memset(m_Labels, 0, sizeof(m_Labels));
    memset(m_GroupItems, 0, sizeof(m_GroupItems));
    memset(m_GroupCount, 0, sizeof(m_GroupCount));
    memset(m_ListItems, 0, sizeof(m_ListItems));
    m_CounterPos = m_ClerkPos = m_CamPos = m_CamTarget = m_GunPos = CVector(0.0f, 0.0f, 0.0f);
    m_PlayerPos = CWorld::Players[0].pPed ? CWorld::Players[0].pPed->GetPosition() : CVector(0.0f, 0.0f, 0.0f);

    // INTMAN read the shop into $706 just before starting the script
    ReadLoadedShop();

    for (int i = 0; i < AMMU_NUM_MODELS; i++)
        CStreaming::RequestModel(Models[i], STRFLAG_MISSION_REQUIRED | STRFLAG_FORCE_LOAD);
    CStreaming::RequestModel(AMMU_CLERK_MODEL, STRFLAG_MISSION_REQUIRED | STRFLAG_FORCE_LOAD);
    CTimer::Suspend();
    CStreaming::LoadAllRequestedModels(false);
    CTimer::Resume();
}

CAmmuNation::~CAmmuNation()
{
    CleanUp();
}

void CAmmuNation::ReadLoadedShop()
{
    // get_loaded_shop upper-cases the name
    CopyLabel(m_LoadedShop, CShopping::GetShopLoaded());
    for (int i = 0; m_LoadedShop[i]; i++)
    {
        if (m_LoadedShop[i] >= 'a' && m_LoadedShop[i] <= 'z')
            m_LoadedShop[i] -= 'a' - 'A';
    }
}

bool CAmmuNation::HasShopChanged()
{
    return strncmp(m_LoadedShop, m_ShopName, 8) != 0;
}

bool CAmmuNation::IsClerkDead() const
{
    if (m_pClerk == NULL)
        return true;
    return m_pClerk->GetPedState() == PED_DEAD || m_pClerk->GetPedState() == PED_DIE ||
           m_pClerk->GetPedState() == PED_DIE_BY_STEALTH;
}

// task_play_anim_non_interruptable clerk name WEAPONS 1000.0 loop 0 0 !loop -1
void CAmmuNation::PlayClerkAnim(const char *pAnimName, bool bLoop)
{
    int32 flags = ABA_FLAG_ISPARTIAL;
    if (bLoop)
        flags |= ABA_FLAG_ISLOOPED | ABA_FLAG_ISFINISHAUTOREMOVE;
    const bool bRunInSequence = CTaskSequences::ms_iActiveSequence >= 0;
    CTask *pTask =
        new CTaskSimpleRunNamedAnim(pAnimName, "WEAPONS", flags, 1000.0f, -1, true, bRunInSequence, false, false);
    GivePedTask(m_pClerk, pTask, COMMAND_TASK_PLAY_ANIM_NON_INTERRUPTABLE);
    m_AnimTime = 0.0f;
}

// is_char_playing_anim then get_char_anim_current_time
void CAmmuNation::UpdateClerkAnimTime(const char *pAnimName)
{
    CAnimBlendAssociation *pAnim = RpAnimBlendClumpGetAssociation((RpClump *)m_pClerk->m_pRwObject, pAnimName);
    if (pAnim)
        m_AnimTime = pAnim->GetCurrentTime() / pAnim->GetTotalTime();
}

// set_char_say_context_important clerk phrase 0 0 1
void CAmmuNation::ClerkSay(int Phrase)
{
    m_pClerk->Say(Phrase, 0, 1.0f, false, false, true);
}

void CAmmuNation::ClearPrints()
{
    static const char *const Keys[] = {"AMMUA", "SHOPNO", "AMMUC", "AMMUD"};
    for (int i = 0; i < 4; i++)
        CMessages::ClearThisPrint(TheText.Get(Keys[i]));
}

void CAmmuNation::SetPlayerControl(bool bOn)
{
    CWorld::Players[0].MakePlayerSafe(!bOn, 10.0f);
}

void CAmmuNation::SetMinigameInProgress(bool bOn)
{
    CTheScripts::bMiniGameInProgress = bOn;
    CTheScripts::bDisplayNonMiniGameHelpMessages = !bOn;
}

// set_current_char_weapon player 0
void CAmmuNation::DisarmPlayer()
{
    CPed *pPlayerPed = CWorld::Players[0].pPed;
    if (pPlayerPed)
        pPlayerPed->GetPlayerData()->m_nChosenWeapon = WEAPONSLOT_TYPE_UNARMED;
}

// create_object at the clerk
CObject *CAmmuNation::CreateGun()
{
    if (!CStreaming::HasModelLoaded(m_WeaponModel))
    {
        CStreaming::RequestModel(m_WeaponModel, STRFLAG_MISSION_REQUIRED | STRFLAG_FORCE_LOAD);
        CStreaming::LoadAllRequestedModels(false);
    }
    CBaseModelInfo *pModel = CModelInfo::GetModelInfo(m_WeaponModel);
    pModel->SetAlpha(255);
    CObject *pObject = CObject::Create(m_WeaponModel, false);
    if (pObject == NULL)
        return NULL;
    pObject->ObjectCreatedBy = MISSION_BRAIN_OBJECT;
    CVector Pos = m_ClerkPos;
    Pos.z += pObject->GetDistanceFromCentreOfMassToBaseOfModel();
    pObject->SetPosition(Pos.x, Pos.y, Pos.z);
    pObject->SetOrientation(0.0f, 0.0f, 0.0f);
    pObject->UpdateRwMatrix();
    pObject->UpdateRwFrame();
    if (pModel->AsLodAtomicModelInfoPtr())
        pObject->SetupBigBuilding();
    CTheScripts::ClearSpaceForMissionEntity(Pos, pObject);
    CWorld::Add(pObject);
    return pObject;
}

void CAmmuNation::DeleteGun()
{
    if (m_pGun == NULL)
        return;
    CObject *pObject = m_pGun;
    CLEAR_REFERENCE(m_pGun);
    m_pGun = NULL;
    CWorld::Remove(pObject);
    CWorld::RemoveReferencesToDeletedObject(pObject);
    delete pObject;
}

// task_pick_up_object clerk gun 0 0 0 6 16 NULL NULL 0, then freeze_object_position gun 0
void CAmmuNation::PickUpGun()
{
    if (m_pGun == NULL)
        return;
    CVector Offset(0.0f, 0.0f, 0.0f);
    CTask *pTask = new CTaskSimpleHoldEntity(m_pGun, &Offset, 6, 16, ANIM_STD_NUM, ANIM_STD_PED, false);
    m_pClerk->GetPedIntelligence()->AddTaskSecondaryPartialAnim(pTask);
    const int iVacantSlot = CPedScriptedTaskRecord::GetVacantSlot();
    CPedScriptedTaskRecord::ms_scriptedTasks[iVacantSlot].Set(m_pClerk, COMMAND_TASK_PICK_UP_OBJECT, pTask);
    m_pGun->m_nPhysicalFlags.bInfiniteMass = false;
    m_pGun->m_nPhysicalFlags.bCoorsFrozenByScript = false;
}

// drop_object clerk 0, set_object_coordinates gun on the counter, freeze_object_position gun 1
void CAmmuNation::DropGun()
{
    if (m_pClerk->GetPedIntelligence()->GetTaskHold(false))
        m_pClerk->GetPedIntelligence()->GetTaskHold(false)->DropEntity(m_pClerk, false);
    if (m_pGun == NULL)
        return;
    m_pGun->Teleport(m_GunPos, false);
    CTheScripts::ClearSpaceForMissionEntity(m_GunPos, m_pGun);
    m_pGun->m_nPhysicalFlags.bInfiniteMass = true;
    m_pGun->m_nPhysicalFlags.bCoorsFrozenByScript = true;
}

// create_menu 'AMMUN' x y size columns input 1 1
int CAmmuNation::CreateMenu(float x, float y, float ColumnSize, int NumColumns, bool bInput)
{
    char Title[10] = "AMMUN";
    x = x * (RsGlobal.screenWidth / DEFAULT_SCREEN_WIDTH);
    ColumnSize = ColumnSize * (RsGlobal.screenWidth / DEFAULT_SCREEN_WIDTH);
    y = y * (RsGlobal.screenHeight / DEFAULT_SCREEN_HEIGHT);
    return CMenuSystem::CreateNewMenu(MENU_TYPE_STANDARD, Title, x, y, ColumnSize, NumColumns, bInput, true, 1);
}

void CAmmuNation::DeleteMenu(int &Menu, bool &bShown, bool bClearHelp)
{
    if (!bShown)
        return;
    if (bClearHelp)
        CScriptDraw::ClearHelp();
    CMenuSystem::SwitchOffMenu(Menu);
    bShown = false;
}

void CAmmuNation::DeleteMenus(bool bClearHelpForBought)
{
    DeleteMenu(m_CategoryMenu, m_bCategoryMenu, true);
    DeleteMenu(m_ItemMenu, m_bItemMenu, true);
    DeleteMenu(m_BuyMenu, m_bBuyMenu, true);
    DeleteMenu(m_BoughtMenu, m_bBoughtMenu, bClearHelpForBought);
}

void CAmmuNation::SetUpCounter(float OffsetX, float OffsetY, float OffsetZ)
{
    const CVector Offset(OffsetX, OffsetY, OffsetZ);
    m_PlayerHeading = 180.0f;
    m_ClerkHeading = 0.0f;
    CopyLabel(m_ShopName, m_LoadedShop);
    m_SubState = 0;
    m_State = 1;

    // the counter in AMMUN1, the others offset from it
    m_CounterPos = CVector(296.506f, -38.168f, 1000.55f) + Offset;
    m_ClerkPos = CVector(296.506f, -40.35f, 1000.54f) + Offset;
    m_CamPos = CVector(296.585f, -38.345f, 1002.24f) + Offset;
    m_CamTarget = CVector(296.501f, -39.298f, 1001.94f) + Offset;
}

void CAmmuNation::ShowBuyMenu()
{
    if (m_bBuyMenu)
        return;
    CScriptDraw::PrintHelp("AMMU_H3", true);
    m_BuyMenu = CreateMenu(29.0f, 95.0f, 93.0f, 2, false);
    CMenuSystem::SetColumnOrientation(m_BuyMenu, 0, 1);
    const char *const Column0[AMMU_NUM_LABELS] = {m_ItemName, "DUMMY", "DUMMY", "DUMMY", "DUMMY", "DUMMY",
                                                  "DUMMY",    "DUMMY", "DUMMY", "DUMMY", "DUMMY", "DUMMY"};
    SetMenuColumn(m_BuyMenu, 0, "WEAPON", Column0);
    CMenuSystem::SetColumnOrientation(m_BuyMenu, 1, 0);
    const char *const Column1[AMMU_NUM_LABELS] = {"DUMMY", "DUMMY", "DUMMY", "DUMMY", "DUMMY", "DUMMY",
                                                  "DUMMY", "DUMMY", "DUMMY", "DUMMY", "DUMMY", "DUMMY"};
    SetMenuColumn(m_BuyMenu, 1, "COST", Column1);
    SetMenuItemWithNumber(m_BuyMenu, 1, 0, "DOLLAR", m_Price);
    SetMenuColumnWidth(m_BuyMenu, 0, 140);
    SetMenuColumnWidth(m_BuyMenu, 1, 46);
    m_bBuyMenu = true;
}

void CAmmuNation::ResetCounter()
{
    DeleteMenus(false);
    if (m_State >= 1)
        CScriptDraw::ClearHelp();
    ClearPrints();
    m_SubState = 0;
    m_bNoMoneySaid = false;
    m_bRefusedSaid = false;
    m_State = 2;
}

bool CAmmuNation::ResetAndCheckShop()
{
    ResetCounter();
    ReadLoadedShop();
    if (HasShopChanged())
    {
        CleanUp();
        return false;
    }
    return true;
}

void CAmmuNation::CleanUp()
{
    if (m_bCleanedUp)
        return;
    m_bCleanedUp = true;

    DeleteMenus(false);
    if (m_State >= 1)
        CScriptDraw::ClearHelp();
    ClearPrints();
    m_SubState = 0;
    m_bNoMoneySaid = false;
    m_bRefusedSaid = false;
    m_State = 0;

    for (int i = 0; i < AMMU_NUM_MODELS; i++)
        CStreaming::SetMissionDoesntRequireModel(Models[i]);
    // use_text_commands 0
    CTheScripts::UseTextCommands = 1;
    CStreaming::SetMissionDoesntRequireModel(AMMU_CLERK_MODEL);
    if (m_pClerk)
    {
        CPed *pClerk = m_pClerk;
        CLEAR_REFERENCE(m_pClerk);
        m_pClerk = NULL;
        CTheScripts::RemoveThisPed(pClerk);
    }
    // not in the script, which leaves the gun behind when it ends mid-sale
    DeleteGun();
    CStats::bShowUpdateStats = TRUE;
    CHud::bScriptDontDisplayRadar = false;
    SetMinigameInProgress(false);
}

void CAmmuNation::SetLiftAnims()
{
    float OffsetX, OffsetY, OffsetZ;
    switch (m_WeaponModel)
    {
    case 349:
    case 351:
    case 355:
    case 356:
    case 358:
    case 357:
    case 350:
        strcpy(m_LiftAnim, "SHP_2H_LIFT");
        strcpy(m_LiftEndAnim, "SHP_2H_LIFT_END");
        OffsetX = 0.231f;
        OffsetY = 0.636f;
        OffsetZ = 1.053f;
        break;
    case 346:
    case 347:
    case 348:
    case 352:
    case 353:
    case 363:
    case 372:
        strcpy(m_LiftAnim, "SHP_1H_LIFT");
        strcpy(m_LiftEndAnim, "SHP_1H_LIFT_END");
        OffsetX = 0.108f;
        OffsetY = 0.654f;
        OffsetZ = 1.053f;
        break;
    case AMMU_ARMOUR_MODEL:
        strcpy(m_LiftAnim, "SHP_AR_LIFT");
        strcpy(m_LiftEndAnim, "SHP_AR_LIFT_END");
        OffsetX = 0.175f;
        OffsetY = 0.676f;
        OffsetZ = 1.5f;
        break;
    default:
        return;
    }
    m_GunPos = m_ClerkPos + CVector(OffsetX, OffsetY, OffsetZ);
}

void CAmmuNation::SetReturnAnims()
{
    switch (m_WeaponModel)
    {
    case 349:
    case 351:
    case 355:
    case 356:
    case 358:
    case 357:
    case 350:
        strcpy(m_ReturnStartAnim, "SHP_2H_RET_S");
        strcpy(m_ReturnAnim, "SHP_2H_RET");
        break;
    case 346:
    case 347:
    case 348:
    case 352:
    case 353:
    case 363:
    case 372:
        strcpy(m_ReturnStartAnim, "SHP_1H_RET_S");
        strcpy(m_ReturnAnim, "SHP_1H_RET");
        break;
    case AMMU_ARMOUR_MODEL:
        strcpy(m_ReturnStartAnim, "SHP_AR_RET_S");
        strcpy(m_ReturnAnim, "SHP_AR_RET");
        break;
    }
}

void CAmmuNation::BuildCategories()
{
    bool bGroupListed[AMMU_NUM_GROUPS] = {false, false, false, false, false, false};
    m_NumCategories = 0;
    memset(m_GroupCount, 0, sizeof(m_GroupCount));

    for (int i = 0; i < m_NumItems; i++)
    {
        const int Item = CShopping::GetItemInShop(i);
        int Group;
        switch (Item)
        {
        case 22:
        case 23:
        case 24:
            Group = 0;
            break;
        case 25:
        case 26:
        case 27:
            Group = 1;
            break;
        case 28:
        case 32:
            Group = 2;
            break;
        case 29:
            Group = 3;
            break;
        case 30:
        case 31:
            Group = 4;
            break;
        case AMMU_ITEM_ARMOUR:
            Group = 5;
            break;
        default:
            // 16, 33, 34 and 39 aren't sold at the counter
            continue;
        }
        // the script's arrays would overrun into the next ones
        if (m_GroupCount[Group] < GroupSizes[Group])
            m_GroupItems[Group][m_GroupCount[Group]++] = Item;
        if (!bGroupListed[Group] && m_NumCategories < AMMU_NUM_LABELS)
        {
            CopyLabel(m_Labels[m_NumCategories++], GroupKeys[Group]);
            bGroupListed[Group] = true;
        }
    }

    for (int i = m_NumCategories; i < AMMU_NUM_LABELS; i++)
        CopyLabel(m_Labels[i], "DUMMY");
}

void CAmmuNation::ShowCategoryMenu()
{
    if (m_bCategoryMenu)
        return;
    CScriptDraw::PrintHelp("AMMU_H", true);
    // German needs the menu lower
    const float y = FrontEndMenuManager.m_PrefsLanguage == 2 ? 165.0f : 145.0f;
    m_CategoryMenu = CreateMenu(29.0f, y, 186.0f, 1, true);
    CMenuSystem::SetColumnOrientation(m_CategoryMenu, 0, 1);
    const char *Rows[AMMU_NUM_LABELS];
    for (int i = 0; i < AMMU_NUM_LABELS; i++)
        Rows[i] = m_Labels[i];
    SetMenuColumn(m_CategoryMenu, 0, "DUMMY", Rows);
    m_bCategoryMenu = true;
}

void CAmmuNation::ShowItemMenu()
{
    int NumListed = 0;
    for (int Group = 0; Group < AMMU_NUM_GROUPS; Group++)
    {
        if (strcmp(m_Category, GroupKeys[Group]) != 0)
            continue;
        for (; NumListed < m_GroupCount[Group]; NumListed++)
        {
            CopyLabel(m_ItemName, CShopping::GetNameTag(m_GroupItems[Group][NumListed]));
            CopyLabel(m_Labels[NumListed], m_ItemName);
            m_ListItems[NumListed] = m_GroupItems[Group][NumListed];
        }
    }
    for (int i = NumListed; i < AMMU_NUM_LABELS; i++)
        CopyLabel(m_Labels[i], "DUMMY");

    if (m_bItemMenu)
        return;
    CScriptDraw::PrintHelp("AMMU_H2", true);
    const float y = FrontEndMenuManager.m_PrefsLanguage == 2 ? 165.0f : 145.0f;
    m_ItemMenu = CreateMenu(29.0f, y, 186.0f, 1, true);
    CMenuSystem::SetColumnOrientation(m_ItemMenu, 0, 1);
    const char *Rows[AMMU_NUM_LABELS];
    for (int i = 0; i < AMMU_NUM_LABELS; i++)
        Rows[i] = m_Labels[i];
    SetMenuColumn(m_ItemMenu, 0, "DUMMY", Rows);
    m_bItemMenu = true;
}

bool CAmmuNation::Process()
{
    return ProcessCounter();
}

bool CAmmuNation::ProcessCounter()
{
    CPlayerInfo &Player = CWorld::Players[0];
    CPed *pPlayerPed = Player.pPed;

    if (Player.PlayerState != CPlayerInfo::PLAYERSTATE_PLAYING || pPlayerPed == NULL || m_LoadedShop[0] == '\0')
    {
        CleanUp();
        return false;
    }

    if (m_State > 0 && FrontEndMenuManager.HasLanguageChanged())
    {
        CScriptDraw::ClearHelp();
        DeleteMenus(false);
    }

    if (m_State == 0)
    {
        if (strcmp(m_LoadedShop, "AMMUN1") == 0)
            SetUpCounter(0.0f, 0.0f, 0.0f);
        else if (strcmp(m_LoadedShop, "AMMUN2") == 0)
            SetUpCounter(-0.765f, -42.311f, -0.013f);
        else if (strcmp(m_LoadedShop, "AMMUN3") == 0)
            SetUpCounter(-6.264f, -71.34f, -0.002f);
        else if (strcmp(m_LoadedShop, "AMMUN4") == 0)
            SetUpCounter(11.642f, -102.936f, -1.929f);
        else if (strcmp(m_LoadedShop, "AMMUN5") == 0)
            SetUpCounter(16.285f, -127.781f, -1.929f);
    }

    if (m_State == 1)
    {
        CTheScripts::UseTextCommands = 2;
        CStats::bShowUpdateStats = FALSE;

        // create_char 19 clerk at the counter
        CPed *pPed;
        if (AMMU_CLERK_PEDTYPE == PEDTYPE_COP)
            pPed = new CCopPed(COPTYPE_NORMAL);
        else if (AMMU_CLERK_PEDTYPE == PEDTYPE_MEDIC || AMMU_CLERK_PEDTYPE == PEDTYPE_FIRE)
            pPed = new CEmergencyPed(AMMU_CLERK_PEDTYPE, AMMU_CLERK_MODEL);
        else
            pPed = new CCivilianPed((ePedType)AMMU_CLERK_PEDTYPE, AMMU_CLERK_MODEL);
        pPed->GetPedIntelligence()->AddTaskDefault(
            new CTaskSimpleStandStill(SCRIPT_STAND_STILL_FOREVER, true, false, 8.0f), false);
        pPed->SetCharCreatedBy(MISSION_CHAR);
        pPed->m_nPedFlags.bAllowMedicsToReviveMe = false;
        CVector Pos = m_ClerkPos;
        Pos.z += 1.0f;
        pPed->SetPosition(Pos);
        pPed->SetOrientation(0.0f, 0.0f, 0.0f);
        CTheScripts::ClearSpaceForMissionEntity(Pos, pPed);
        CWorld::Add(pPed);
        CPopulation::ms_nTotalMissionPeds++;
        m_pClerk = pPed;
        REGISTER_REFERENCE(m_pClerk, (CEntity **)&m_pClerk);

        SetCharHeading(m_pClerk, m_ClerkHeading);
        m_pClerk->m_nPhysicalFlags.bOnlyDamagedByPlayer = true;
        m_pClerk->m_nPhysicalFlags.bNotDamagedByBullets = true;
        m_pClerk->m_nPhysicalFlags.bNotDamagedByFlames = true;
        m_pClerk->m_nPhysicalFlags.bIgnoresExplosions = true;
        m_pClerk->m_nPhysicalFlags.bNotDamagedByCollisions = true;
        m_pClerk->m_nPhysicalFlags.bNotDamagedByMelee = true;

        // set_char_decision_maker clerk 65542: the script thing index of decision maker 6
        int iDecisionMaker = AMMU_CLERK_DECISION_MAKER & 0xFFFF;
        if (CDecisionMakerTypes::ScriptReferenceIndex[iDecisionMaker] != (AMMU_CLERK_DECISION_MAKER >> 16) ||
            !CDecisionMakerTypes::m_bIsActive[iDecisionMaker])
            iDecisionMaker = -1;
        m_pClerk->GetPedIntelligence()->SetPedDecisionMakerType(iDecisionMaker);

        m_NumItems = CShopping::GetNumItemsInShop();
        m_State = 2;
    }

    if (m_State == 2)
    {
        ReadLoadedShop();
        if (HasShopChanged())
        {
            CleanUp();
            return false;
        }

        if (IsClerkDead())
            return ResetAndCheckShop();

        if (m_SubState == 0)
        {
            PlayClerkAnim("SHP_TRAY_POSE", true);
            m_SubState = 1;
        }

        if (LocateCharOnFoot(pPlayerPed, m_CounterPos, 1.0f, 1.0f, 4.0f, true) &&
            ((CPlayerPed *)pPlayerPed)->CanPlayerStartMission())
        {
            m_SubState = 0;
            m_State = 3;
        }
        // the locate's highlight, by this brain and the command's offset
        CTheScripts::HighlightImportantArea((u_native)this + 2429, m_CounterPos.x - 1.0f, m_CounterPos.y - 1.0f,
                                            m_CounterPos.x + 1.0f, m_CounterPos.y + 1.0f, m_CounterPos.z);
    }

    if (m_State == 3)
    {
        SetPlayerControl(false);
        SetMinigameInProgress(true);
        DisarmPlayer();
        pPlayerPed->GetPedIntelligence()->FlushImmediately(true);
        // clear_area at $69, where the player last stood at a counter
        CWorld::ClearExcitingStuffFromArea(m_PlayerPos, 1.0f, true);
        CMessages::ClearThisPrint(TheText.Get("SHOPNO"));
        m_Timer32 = CTimer::GetTimeInMilliseconds();
        m_State = 4;
    }

    if (m_State == 4)
    {
        if (IsClerkDead())
            return ResetAndCheckShop();

        if (m_SubState == 0 && CTimer::GetTimeInMilliseconds() - m_Timer32 >= 300)
        {
            // the counter's locate becomes where the player stands
            m_CounterPos = pPlayerPed->GetPosition();
            SetCharCoordinates(pPlayerPed, m_CounterPos, false);
            SetCharHeading(pPlayerPed, m_PlayerHeading);
            const CVector ClerkPos = m_pClerk->GetPosition();
            if (ClerkPos.x != m_ClerkPos.x && ClerkPos.y != m_ClerkPos.y && ClerkPos.z != m_ClerkPos.z)
            {
                SetCharCoordinates(m_pClerk, m_ClerkPos, true);
                SetCharHeading(m_pClerk, m_ClerkHeading);
            }
            TheCamera.SetCamPositionForFixedMode(m_CamPos, CVector(0.0f, 0.0f, 0.0f));
            TheCamera.TakeControlNoEntity(m_CamTarget, 2, 1);
            ClerkSay(AMMU_SAY_HELLO);
            m_PlayerPos = pPlayerPed->GetPosition();
            CHud::bScriptDontDisplayRadar = true;
            m_State = 5;
            m_SubState = 0;
        }
    }

    // the categories
    if (m_State == 5)
    {
        if (IsClerkDead())
            return ResetAndCheckShop();

        if (m_SubState < 1 && !m_bCategoryMenu)
        {
            BuildCategories();
            ShowCategoryMenu();
        }

        if (m_SubState == 0)
        {
            if (AMMU_CROSS())
                m_SubState = 3;
            if (AMMU_TRIANGLE())
                m_SubState = 1;
        }

        // leave the counter
        if (m_SubState == 1 && !AMMU_TRIANGLE())
        {
            DeleteMenus(false);
            ClearPrints();
            ClerkSay(AMMU_SAY_BYE);
            TheCamera.RestoreWithJumpCut();
            SetPlayerControl(true);
            SetMinigameInProgress(false);
            CHud::bScriptDontDisplayRadar = false;
            m_SubState = 2;
            DisarmPlayer();
        }

        if (m_SubState == 2 && !LocateCharOnFoot(pPlayerPed, m_CounterPos, 1.0f, 1.0f, 4.0f, false))
        {
            m_bCategoryMenu = m_bItemMenu = m_bBuyMenu = m_bBoughtMenu = false;
            m_State = 2;
            m_SubState = 0;
        }

        if (m_SubState == 3 && !AMMU_CROSS())
        {
            int Accepted = CMenuSystem::CheckForAccept(m_CategoryMenu);
            // the script reads row -1 before it clamps, this clamps first
            if (Accepted < 0)
                Accepted = 0;
            CopyLabel(m_Category, m_Labels[Accepted]);
            DeleteMenu(m_CategoryMenu, m_bCategoryMenu, true);
            if (!m_bItemMenu)
                ShowItemMenu();
            m_SubState = 0;
            m_State = 6;
        }
    }

    // the items of a category
    if (m_State == 6)
    {
        if (IsClerkDead())
            return ResetAndCheckShop();

        if (m_SubState < 1 && !m_bItemMenu)
            ShowItemMenu();

        if (m_SubState == 0)
        {
            if (AMMU_CROSS())
                m_SubState = 2;
            if (AMMU_TRIANGLE())
                m_SubState = 1;
        }

        // back to the categories
        if (m_SubState == 1 && !AMMU_TRIANGLE())
        {
            DeleteMenu(m_ItemMenu, m_bItemMenu, true);
            if (!m_bCategoryMenu)
            {
                BuildCategories();
                ShowCategoryMenu();
            }
            m_SubState = 0;
            m_State = 5;
        }

        // the clerk brings the gun
        if (m_SubState == 2 && !AMMU_CROSS())
        {
            int Accepted = CMenuSystem::CheckForAccept(m_ItemMenu);
            if (Accepted < 0)
                Accepted = 0;
            if (Accepted >= AMMU_GROUP_SIZE)
                Accepted = AMMU_GROUP_SIZE - 1;
            m_Item = m_ListItems[Accepted];
            CopyLabel(m_ItemName, CShopping::GetNameTag(m_Item));
            m_Price = CShopping::GetPrice(m_Item);
            if (m_Item != AMMU_ITEM_ARMOUR)
            {
                CWeaponInfo *pInfo = CWeaponInfo::GetWeaponInfo((eWeaponType)m_Item, 1);
                m_WeaponSlot = pInfo->m_nWeaponSlot;
                m_WeaponModel = pInfo->GetModelId();
            }
            else
                m_WeaponModel = AMMU_ARMOUR_MODEL;
            DeleteMenu(m_ItemMenu, m_bItemMenu, true);
            PlayClerkAnim("SHP_G_LIFT_IN", false);
            UpdateClerkAnimTime("SHP_G_LIFT_IN");
            m_SubState = 3;
        }

        if (m_SubState == 3)
        {
            UpdateClerkAnimTime("SHP_G_LIFT_IN");
            if (m_AnimTime == 1.0f)
                m_SubState = 4;
        }

        if (m_SubState == 4)
        {
            CObject *pGun = CreateGun();
            DeleteGun();
            m_pGun = pGun;
            if (m_pGun)
                REGISTER_REFERENCE(m_pGun, (CEntity **)&m_pGun);
            SetLiftAnims();
            SetReturnAnims();
            PickUpGun();
            PlayClerkAnim(m_LiftAnim, false);
            UpdateClerkAnimTime(m_LiftAnim);
            m_SubState = 5;
        }

        if (m_SubState == 5)
        {
            UpdateClerkAnimTime(m_LiftAnim);
            if (m_AnimTime == 1.0f)
            {
                DropGun();
                AudioEngine.ReportMissionAudioEvent(AMMU_SOUND_GUN_DOWN, m_PlayerPos);
                PlayClerkAnim(m_LiftEndAnim, false);
                UpdateClerkAnimTime(m_LiftEndAnim);
                m_SubState = 6;
            }
        }

        if (m_SubState == 6)
        {
            UpdateClerkAnimTime(m_LiftEndAnim);
            if (m_AnimTime == 1.0f)
            {
                PlayClerkAnim("SHP_TRAY_POSE", true);
                if (!m_bBuyMenu)
                    ShowBuyMenu();
                if (m_Item != AMMU_ITEM_ARMOUR)
                {
                    // get_char_weapon_in_slot player slot + 1: another gun in the slot is swapped out
                    const CWeapon &Weapon = pPlayerPed->m_WeaponSlots[m_WeaponSlot];
                    if (Weapon.m_eWeaponType != m_Item && Weapon.m_nAmmoTotal > 0)
                        CScriptDraw::PrintNow("AMMUA", 5000, 1);
                }
                m_State = 7;
                m_SubState = 0;
            }
        }
    }

    // the gun on the counter
    if (m_State == 7)
    {
        if (IsClerkDead())
            return ResetAndCheckShop();

        if (m_SubState < 1 && !m_bBuyMenu)
            ShowBuyMenu();

        if (m_SubState == 0)
        {
            if (AMMU_CROSS())
                m_SubState = 5;
            if (AMMU_TRIANGLE())
                m_SubState = 1;
        }

        // the clerk takes the gun back
        if (m_SubState == 1 && !AMMU_TRIANGLE())
        {
            DeleteMenu(m_BuyMenu, m_bBuyMenu, true);
            PlayClerkAnim(m_ReturnStartAnim, false);
            UpdateClerkAnimTime(m_ReturnStartAnim);
            m_SubState = 2;
        }

        if (m_SubState == 2)
        {
            UpdateClerkAnimTime(m_ReturnStartAnim);
            if (m_AnimTime == 1.0f)
            {
                PickUpGun();
                PlayClerkAnim(m_ReturnAnim, false);
                UpdateClerkAnimTime(m_ReturnAnim);
                m_SubState = 3;
            }
        }

        if (m_SubState == 3)
        {
            UpdateClerkAnimTime(m_ReturnAnim);
            if (m_AnimTime == 1.0f)
            {
                DropGun();
                DeleteGun();
                PlayClerkAnim("SHP_G_LIFT_OUT", false);
                UpdateClerkAnimTime("SHP_G_LIFT_OUT");
                m_SubState = 4;
            }
        }

        if (m_SubState == 4)
        {
            UpdateClerkAnimTime("SHP_G_LIFT_OUT");
            if (m_AnimTime == 1.0f)
            {
                PlayClerkAnim("SHP_TRAY_POSE", true);
                m_SubState = 0;
                m_State = 6;
            }
        }

        // buy
        if (m_SubState == 5 && !AMMU_CROSS())
        {
            ClearPrints();
            DisarmPlayer();
            m_bNoMoneySaid = false;
            m_bRefusedSaid = false;
            if (Player.Score >= m_Price)
            {
                if (m_Item != AMMU_ITEM_ARMOUR)
                {
                    // get_ammo_in_char_weapon
                    int32 Ammo = 0;
                    for (int i = 0; i < NUM_WEAPON_SLOTS; i++)
                    {
                        if (pPlayerPed->m_WeaponSlots[i].m_eWeaponType == m_Item)
                            Ammo = pPlayerPed->m_WeaponSlots[i].m_nAmmoTotal;
                    }
                    if (Ammo < AMMU_MAX_AMMO)
                    {
                        CShopping::Buy(m_Item, 0);
                        ClerkSay(AMMU_SAY_BOUGHT);
                        AudioEngine.ReportMissionAudioEvent(AMMU_SOUND_BOUGHT, m_PlayerPos);
                        m_SubState = 6;
                        m_Timer33 = CTimer::GetTimeInMilliseconds();
                    }
                    else if (!m_bRefusedSaid)
                    {
                        AudioEngine.ReportMissionAudioEvent(AMMU_SOUND_REFUSED, m_PlayerPos);
                        CScriptDraw::PrintNow("AMMUC", 5000, 1);
                        ClerkSay(AMMU_SAY_FULL);
                        m_SubState = 0;
                        m_bRefusedSaid = true;
                    }
                }
                else
                {
                    if (Player.MaxArmour > (int32)pPlayerPed->m_nArmour)
                    {
                        ClerkSay(AMMU_SAY_BOUGHT);
                        CShopping::Buy(m_Item, 0);
                        AudioEngine.ReportMissionAudioEvent(AMMU_SOUND_BOUGHT, m_PlayerPos);
                        m_SubState = 6;
                        m_Timer33 = CTimer::GetTimeInMilliseconds();
                    }
                    else if (!m_bRefusedSaid)
                    {
                        AudioEngine.ReportMissionAudioEvent(AMMU_SOUND_REFUSED, m_PlayerPos);
                        ClerkSay(AMMU_SAY_FULL);
                        CScriptDraw::PrintNow("AMMUD", 5000, 1);
                        m_SubState = 0;
                        m_bRefusedSaid = true;
                    }
                }
            }
            else if (!m_bNoMoneySaid)
            {
                AudioEngine.ReportMissionAudioEvent(AMMU_SOUND_REFUSED, m_PlayerPos);
                ClerkSay(AMMU_SAY_NO_MONEY);
                CScriptDraw::PrintNow("SHOPNO", 5000, 1);
                m_SubState = 0;
                m_bNoMoneySaid = true;
            }
        }

        // the bought menu for a second
        if (m_SubState == 6)
        {
            if (m_bBuyMenu)
            {
                CMenuSystem::SwitchOffMenu(m_BuyMenu);
                CScriptDraw::ClearHelp();
                m_bBuyMenu = false;
            }
            if (!m_bBoughtMenu)
            {
                m_BoughtMenu = CreateMenu(29.0f, 20.0f, 93.0f, 2, false);
                CMenuSystem::SetColumnOrientation(m_BoughtMenu, 0, 1);
                const char *const Column0[AMMU_NUM_LABELS] = {"BOUGHT", "DUMMY", "DUMMY", "DUMMY", "DUMMY", "DUMMY",
                                                              "DUMMY",  "DUMMY", "DUMMY", "DUMMY", "DUMMY", "DUMMY"};
                SetMenuColumn(m_BoughtMenu, 0, "WEAPON", Column0);
                CMenuSystem::SetColumnOrientation(m_BoughtMenu, 1, 0);
                const char *const Column1[AMMU_NUM_LABELS] = {"DUMMY", "DUMMY", "DUMMY", "DUMMY", "DUMMY", "DUMMY",
                                                              "DUMMY", "DUMMY", "DUMMY", "DUMMY", "DUMMY", "DUMMY"};
                SetMenuColumn(m_BoughtMenu, 1, "COST", Column1);
                SetMenuItemWithNumber(m_BoughtMenu, 1, 0, "DOLLAR", m_Price);
                SetMenuColumnWidth(m_BoughtMenu, 0, 140);
                SetMenuColumnWidth(m_BoughtMenu, 1, 46);
                m_bBoughtMenu = true;
            }
            m_Timer33 = CTimer::GetTimeInMilliseconds();
            m_SubState = 7;
        }

        if (m_SubState == 7 && CTimer::GetTimeInMilliseconds() - m_Timer33 >= 1000)
        {
            DeleteMenu(m_BoughtMenu, m_bBoughtMenu, false);
            m_SubState = 0;
            if (!m_bBuyMenu)
                ShowBuyMenu();
        }
    }

    return true;
}

void CAmmuNation::Update()
{
    CPlayerInfo &Player = CWorld::Players[0];
    CPed *pPlayerPed = Player.pPed;

    // INTMAN: get_char_area_visible and get_name_of_entry_exit_char_used, while the player plays
    if (Player.PlayerState == CPlayerInfo::PLAYERSTATE_PLAYING && pPlayerPed)
    {
        const int Area = pPlayerPed->GetAreaCode();
        if (IntManState == 0)
        {
            const char *pTitle = pPlayerPed->m_pLastEntryExit ? pPlayerPed->m_pLastEntryExit->cTitle : "";
            if (Area != 0 && pTitle[0] != '\0')
            {
                IntManArea = Area;
                if (strncmp(pTitle, "AMMUN", 5) == 0 && pTitle[5] >= '1' && pTitle[5] <= '5' && pTitle[6] == '\0' &&
                    pCounter == NULL)
                {
                    pCounter = new CAmmuNation();
                    IntManState = 1;
                }
            }
        }
        else if (Area != IntManArea)
            IntManState = 0;
    }

    if (pCounter && !pCounter->Process())
    {
        delete pCounter;
        pCounter = NULL;
    }
}

void CAmmuNation::Shutdown()
{
    delete pCounter;
    pCounter = NULL;
    IntManState = 0;
}
