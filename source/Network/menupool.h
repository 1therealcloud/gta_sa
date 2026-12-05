#pragma once

#include "netgame.h"

#define MAX_MENU_ITEMS 12
#define MAX_MENU_LINE 32
#define MAX_COLUMNS 2

#pragma pack(push, 1)
// wire layout of the InitMenu interaction block (0.3.7)
struct MENU_INT
{
    int32_t bMenu;
    int32_t bRow[MAX_MENU_ITEMS];
    int32_t bPadding[8 - ((MAX_MENU_ITEMS + 1) % 8)];
};
#pragma pack(pop)
// only bMenu and bRow are sent (13 dwords), the padding keeps sa-mp's 64 byte block
NET_WIRE_SIZE(MENU_INT, 64);
NET_WIRE_OFFSET(MENU_INT, bMenu, 0);
NET_WIRE_OFFSET(MENU_INT, bRow, 4);
NET_WIRE_OFFSET(MENU_INT, bPadding, 52);

// sa-mp side data of one script menu, shown through the engine's CMenuSystem
struct NetMenu
{
    BYTE byteMenuID;
    char szTitle[MAX_MENU_LINE];
    char szItems[MAX_MENU_ITEMS][MAX_COLUMNS][MAX_MENU_LINE];
    char szHeaders[MAX_COLUMNS][MAX_MENU_LINE];
    bool bItemEnabled[MAX_MENU_ITEMS];
    MENU_INT interaction;
    float fXPos, fYPos;
    float fCol1Width, fCol2Width;
    BYTE byteColumns;
    BYTE byteColCount[MAX_COLUMNS];
};

class CMenuPool
{
public:
    CMenuPool();
    ~CMenuPool();

    NetMenu *New(BYTE byteMenuID, const char *szTitle, float fX, float fY, BYTE byteColumns, float fCol1Width, float fCol2Width, MENU_INT *pInteraction);
    bool Delete(BYTE byteMenuID);
    void ShowMenu(BYTE byteMenuID);
    void HideMenu(BYTE byteMenuID);
    void Process();

    NetMenu *GetAt(BYTE byteMenuID) { return byteMenuID < MAX_MENUS && m_bMenuSlotState[byteMenuID] ? m_pMenus[byteMenuID] : nullptr; }
    bool GetSlotState(BYTE byteMenuID) { return byteMenuID < MAX_MENUS && m_bMenuSlotState[byteMenuID]; }

    void SetColumnTitle(BYTE byteMenuID, BYTE byteColumn, const char *szTitle);
    void AddMenuItem(BYTE byteMenuID, BYTE byteColumn, const char *szText);
    char *GetTextPointer(const char *szSuffix);

private:
    NetMenu *m_pMenus[MAX_MENUS];
    bool m_bMenuSlotState[MAX_MENUS];
    BYTE m_byteCurrentMenu;   // MAX_MENUS when none
    bool m_bPendingClose;     // a row was picked or the menu quit, it hides next frame
    int m_iEngineMenu;        // CMenuSystem panel id, -1 when none
};
