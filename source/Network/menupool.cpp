#include "menupool.h"
#include "netutil.h"
#include "../Core/Pad.h"
#include "../FrontEnd/menusystem.h"
#include "../skeleton/skeleton.h"
#include "nethooks.h"
#include <stdio.h>
#include <string.h>

CMenuPool::CMenuPool()
{
    for (int i = 0; i < MAX_MENUS; i++)
    {
        m_pMenus[i] = nullptr;
        m_bMenuSlotState[i] = false;
    }
    m_byteCurrentMenu = MAX_MENUS;
    m_byteExited = 0;
    m_iEngineMenu = -1;
}

CMenuPool::~CMenuPool()
{
    for (int i = 0; i < MAX_MENUS; i++)
        Delete((BYTE)i);
}

NetMenu *CMenuPool::New(BYTE byteMenuID, const char *szTitle, float fX, float fY, BYTE byteColumns, float fCol1Width, float fCol2Width, MENU_INT *pInteraction)
{
    if (byteMenuID >= MAX_MENUS)
        return nullptr;
    if (m_bMenuSlotState[byteMenuID])
        Delete(byteMenuID);

    NetMenu *pMenu = new NetMenu;
    memset(pMenu, 0, sizeof(NetMenu));
    pMenu->byteMenuID = byteMenuID;
    strncpy(pMenu->szTitle, szTitle ? szTitle : "", MAX_MENU_LINE - 1);
    pMenu->fXPos = fX;
    pMenu->fYPos = fY;
    pMenu->byteColumns = byteColumns < 1 ? 1 : (byteColumns > MAX_COLUMNS ? MAX_COLUMNS : byteColumns);
    pMenu->fCol1Width = fCol1Width;
    pMenu->fCol2Width = fCol2Width;
    if (pInteraction)
        memcpy(&pMenu->interaction, pInteraction, sizeof(MENU_INT));
    for (int i = 0; i < MAX_MENU_ITEMS; i++)
        pMenu->bItemEnabled[i] = pInteraction ? pInteraction->bRow[i] != 0 : true;

    m_pMenus[byteMenuID] = pMenu;
    m_bMenuSlotState[byteMenuID] = true;
    return pMenu;
}

bool CMenuPool::Delete(BYTE byteMenuID)
{
    if (byteMenuID >= MAX_MENUS || !m_bMenuSlotState[byteMenuID])
        return false;
    if (m_byteCurrentMenu == byteMenuID)
        HideMenu(byteMenuID);
    delete m_pMenus[byteMenuID];
    m_pMenus[byteMenuID] = nullptr;
    m_bMenuSlotState[byteMenuID] = false;
    return true;
}

void CMenuPool::SetColumnTitle(BYTE byteMenuID, BYTE byteColumn, const char *szTitle)
{
    NetMenu *pMenu = GetAt(byteMenuID);
    if (!pMenu || byteColumn >= MAX_COLUMNS)
        return;
    strncpy(pMenu->szHeaders[byteColumn], szTitle ? szTitle : "", MAX_MENU_LINE - 1);
}

void CMenuPool::AddMenuItem(BYTE byteMenuID, BYTE byteColumn, const char *szText)
{
    NetMenu *pMenu = GetAt(byteMenuID);
    if (!pMenu || byteColumn >= MAX_COLUMNS)
        return;
    BYTE row = pMenu->byteColCount[byteColumn];
    if (row >= MAX_MENU_ITEMS)
        return;
    strncpy(pMenu->szItems[row][byteColumn], szText ? szText : "", MAX_MENU_LINE - 1);
    pMenu->byteColCount[byteColumn]++;
}

void CMenuPool::ShowMenu(BYTE byteMenuID)
{
    NetMenu *pMenu = GetAt(byteMenuID);
    if (!pMenu)
        return;
    if (m_byteCurrentMenu != MAX_MENUS)
        HideMenu(m_byteCurrentMenu);

    // COMMAND_CREATE_MENU, positions are on the 640x448 screen
    // the engine menu holds gxt keys; as sa-mp, it gets SAMP keys that NetHook_MenuText resolves to the raw text
    float fScaleX = RsGlobal.screenWidth / DEFAULT_SCREEN_WIDTH;
    float fScaleY = RsGlobal.screenHeight / DEFAULT_SCREEN_HEIGHT;
    m_byteCurrentMenu = byteMenuID;
    m_iEngineMenu = CMenuSystem::CreateNewMenu(MENU_TYPE_STANDARD, "SAMPHED", pMenu->fXPos * fScaleX,
                                               pMenu->fYPos * fScaleY, pMenu->fCol1Width * fScaleX, pMenu->byteColumns,
                                               true, true, 0);
    if (m_iEngineMenu < 0 || m_iEngineMenu >= MAX_NUM_MENUS)
    {
        m_iEngineMenu = -1;
        m_byteCurrentMenu = MAX_MENUS;
        return;
    }

    // COMMAND_SET_MENU_COLUMN / COMMAND_SET_MENU_COLUMN_WIDTH / COMMAND_ACTIVATE_MENU_ITEM
    for (BYTE col = 0; col < pMenu->byteColumns; col++)
    {
        char szKey[8];
        sprintf(szKey, "SAMPRW%d", col + 1);
        CMenuSystem::SetColumnHeader(m_iEngineMenu, col, szKey);
        for (BYTE row = 0; row < pMenu->byteColCount[col]; row++)
        {
            sprintf(szKey, "SAMP%d%02d", col, row);
            CMenuSystem::InsertOneMenuItem(m_iEngineMenu, col, row, szKey);
        }
    }
    if (pMenu->byteColumns > 1)
        CMenuSystem::SetColumnWidth(m_iEngineMenu, 1, (uint16)(pMenu->fCol2Width * fScaleX));
    for (BYTE row = 0; row < MAX_MENU_ITEMS; row++)
        CMenuSystem::ActivateOneItem(m_iEngineMenu, row, pMenu->bItemEnabled[row]);

    m_byteCurrentMenu = byteMenuID;
    m_byteExited = 0;
}

// as sa-mp's CMenuPool::GetTextPointer, szSuffix is the key past "SAMP"
char *CMenuPool::GetTextPointer(const char *szSuffix)
{
    NetMenu *pMenu = m_byteCurrentMenu != MAX_MENUS ? GetAt(m_byteCurrentMenu) : nullptr;
    if (!pMenu)
        return nullptr;
    if (!strcmp(szSuffix, "HED"))
        return pMenu->szTitle;
    if (!strcmp(szSuffix, "RW1"))
        return pMenu->szHeaders[0];
    if (!strcmp(szSuffix, "RW2"))
        return pMenu->szHeaders[1];
    // c then rr
    if ((szSuffix[0] == '0' || szSuffix[0] == '1') && szSuffix[1] >= '0' && szSuffix[1] <= '9' && szSuffix[2] >= '0' &&
        szSuffix[2] <= '9' && !szSuffix[3])
    {
        int col = szSuffix[0] - '0';
        int row = (szSuffix[1] - '0') * 10 + (szSuffix[2] - '0');
        if (row < MAX_MENU_ITEMS)
            return pMenu->szItems[row][col];
    }
    return nullptr;
}

char *NetHook_MenuText(const char *szKey)
{
    if (!pNetGame || strncmp(szKey, "SAMP", 4))
        return nullptr;
    CMenuPool *pMenuPool = pNetGame->GetMenuPool();
    return pMenuPool ? pMenuPool->GetTextPointer(szKey + 4) : nullptr;
}

void CMenuPool::HideMenu(BYTE byteMenuID)
{
    if (m_byteCurrentMenu != byteMenuID || m_byteCurrentMenu == MAX_MENUS)
        return;
    // COMMAND_DELETE_MENU
    if (m_iEngineMenu >= 0)
        CMenuSystem::SwitchOffMenu(m_iEngineMenu);
    m_iEngineMenu = -1;
    m_byteCurrentMenu = MAX_MENUS;
}

void CMenuPool::Process()
{
    if (m_byteCurrentMenu == MAX_MENUS || m_iEngineMenu < 0)
        return;

    // COMMAND_GET_MENU_ITEM_ACCEPTED
    int8 row = CMenuSystem::CheckForAccept(m_iEngineMenu);
    if (row != MENU_NONE && row >= 0)
    {
        RakNet::BitStream bs;
        bs.Write((BYTE)row);
        pNetGame->GetRakClient()->RPC(&RPC_MenuSelect, &bs, HIGH_PRIORITY, RELIABLE_SEQUENCED, 0, false);
        HideMenu(m_byteCurrentMenu);
        return;
    }

    // leaving with the enter/exit key
    if (CPad::GetPad(0)->ExitVehicleJustDown())
    {
        if (!m_byteExited)
        {
            RakNet::BitStream bs;
            pNetGame->GetRakClient()->RPC(&RPC_MenuQuit, &bs, HIGH_PRIORITY, RELIABLE_SEQUENCED, 0, false);
            m_byteExited = 1;
        }
        HideMenu(m_byteCurrentMenu);
    }
}
