#include "scoreboard.h"
#include "fontrender.h"
#include "guidialog.h"
#include "netapi.h"

#include <algorithm>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>

CScoreBoard *pScoreBoard;

// column split of the list like samp
static const float s_idRatio = 0.1f, s_nameRatio = 0.6f, s_scoreRatio = 0.15f;

CScoreBoard::CScoreBoard()
    : m_bToggle(FALSE), m_nPlayerCount(-1), m_nSortMode(0), m_dwLastUpdateTick(0), m_pClickProc(nullptr),
      m_pUpdateProc(nullptr)
{
    m_pDialog = new CGuiDialog;
    m_pDialog->m_dwBackColor = 0;
    m_pDialog->SetFont(GUI_FONT_SMALL);
    m_pDialog->SetModal(true);
    m_pDialog->SetCallback(OnEvent, this);
    m_pDialog->SetVisible(false);
    m_pHostName = m_pDialog->AddStatic(0, "", 0, 0, 0, 0);
    m_pPlayerCount = m_pDialog->AddStatic(1, "", 0, 0, 0, 0, GUI_DT_RIGHT);
    m_pHostName->m_bShadow = m_pPlayerCount->m_bShadow = true;
    m_pHostName->SetTextColor(0xffbebebe);
    m_pPlayerCount->SetTextColor(0xffbebebe);
    m_pList = m_pDialog->AddListBox(2, 0, 0, 0, 0);
    m_pList->SetColumns(4);
    const char *titles[4] = {"id", "name", "score", "ping"};
    for (int i = 0; i < 4; i++)
        m_pList->SetColumnTitle(i, titles[i]);
    m_pList->ShowHeader(true);
    m_pList->m_dwHeaderTextColor = 0xff95b0d0;
    m_pList->m_dwHeaderColor = 0xc8000000;
    m_pList->m_bColorTags = false;
    m_pList->m_bShadow = true;
    Recalc();
}

CScoreBoard::~CScoreBoard()
{
    delete m_pDialog;
}

void CScoreBoard::OnEvent(UINT event, int id, CGuiControl *control, void *context)
{
    // double click sends RPC_ClickPlayer
    if (event == GUI_EVENT_LISTBOX_ITEM_DBLCLK)
        ((CScoreBoard *)context)->SendNotification();
}

void CScoreBoard::Recalc()
{
    if (GuiScreenWidth() <= 800)
    {
        m_fWidth = 640.0f;
        m_fHeight = 360.0f;
    }
    else
    {
        m_fWidth = GuiScreenWidth() * 0.5f;
        m_fHeight = GuiScreenHeight() * 0.5f;
    }
    // host line above the list, the list carries the column titles
    m_fHeaderHeight = (float)(pDefaultFont->m_nSmallFontHeight + 10);
    m_fX = GuiScreenWidth() / 2 - m_fWidth / 2;
    m_fY = GuiScreenHeight() / 2 - m_fHeight / 2;
    m_pDialog->SetLocation((int)m_fX, (int)m_fY);
    m_pDialog->SetSize((int)m_fWidth, (int)m_fHeight);
    m_pHostName->SetLocation(5, 5);
    m_pHostName->SetSize((int)m_fWidth - 10, (int)m_fHeaderHeight - 5);
    m_pPlayerCount->SetLocation(5, 5);
    m_pPlayerCount->SetSize((int)m_fWidth - 10, (int)m_fHeaderHeight - 5);
    m_pList->SetLocation(0, (int)m_fHeaderHeight);
    m_pList->SetSize((int)m_fWidth, (int)(m_fHeight - m_fHeaderHeight));
    m_pList->SetColumnWidth(0, (int)(s_idRatio * m_fWidth));
    m_pList->SetColumnWidth(1, (int)(s_nameRatio * m_fWidth));
    m_pList->SetColumnWidth(2, (int)(s_scoreRatio * m_fWidth));
}

void CScoreBoard::GetRect(RECT *rect)
{
    rect->left = (LONG)m_fX;
    rect->top = (LONG)m_fY;
    rect->right = (LONG)(m_fX + m_fWidth);
    rect->bottom = (LONG)(m_fY + m_fHeight);
}

void CScoreBoard::Show(BOOL show)
{
    if (show && !m_bToggle)
    {
        Recalc();
        m_nPlayerCount = -1;
        m_bToggle = TRUE;
        // samp: mode 3, mouse only, the player can still move
        GuiSetCursorMode(3, FALSE);
        m_pDialog->SetVisible(true);
        m_pDialog->BringToFront();
        m_pDialog->RequestFocus(m_pList);
        if (m_pUpdateProc)
            m_pUpdateProc();
        m_dwLastUpdateTick = GetTickCount();
    }
    else if (!show && m_bToggle)
        Close(true);
}

void CScoreBoard::Close(bool restoreCursor)
{
    m_bToggle = FALSE;
    m_pDialog->SetVisible(false);
    if (restoreCursor)
        GuiSetCursorMode(0, TRUE);
}

void CScoreBoard::SendNotification()
{
    int sel = m_pList->GetSelectedIndex();
    CGuiListBox::Item *item = m_pList->GetItem(sel);
    if (item && m_pClickProc)
        m_pClickProc((WORD)atoi(item->text[0].c_str()), 0);
    Close(true);
}

void CScoreBoard::UpdateList()
{
    CPlayerPool *players = pNetGame ? pNetGame->GetPlayerPool() : nullptr;
    if (!players)
        return;
    int selected = m_pList->GetSelectedIndex();
    int top = m_pList->GetTopIndex();

    std::vector<ScoreboardRow> rows;
    ScoreboardRow local;
    local.id = players->GetLocalPlayerID();
    strncpy_s(local.name, players->GetLocalPlayerName(), _TRUNCATE);
    local.score = players->GetLocalPlayerScore();
    local.ping = players->GetLocalPlayerPing();
    local.color = players->GetLocalPlayer() ? players->GetLocalPlayer()->GetPlayerColorAsARGB() : 0xffffffff;
    rows.push_back(local);

    for (int id = 0; id <= players->GetLastPlayerId() && id < MAX_PLAYERS; id++)
    {
        if (id == local.id)
            continue;
        if (!players->GetSlotState((WORD)id))
            continue;
        CRemotePlayer *remote = players->GetAt((WORD)id);
        ScoreboardRow row;
        row.id = (WORD)id;
        strncpy_s(row.name, players->GetPlayerName((WORD)id), _TRUNCATE);
        row.score = players->GetPlayerScore((WORD)id);
        row.ping = players->GetPlayerPing((WORD)id);
        row.color = remote ? remote->GetPlayerColorAsARGB() : 0xffffffff;
        rows.push_back(row);
    }
    if (m_nSortMode == 1)
        std::stable_sort(rows.begin() + 1, rows.end(),
                         [](const ScoreboardRow &a, const ScoreboardRow &b) { return strcmp(a.name, b.name) < 0; });
    else if (m_nSortMode == 2)
        std::stable_sort(rows.begin() + 1, rows.end(),
                         [](const ScoreboardRow &a, const ScoreboardRow &b) { return a.score > b.score; });

    m_pList->RemoveAllItems();
    char text[32];
    for (size_t i = 0; i < rows.size(); i++)
    {
        sprintf_s(text, "%u", rows[i].id);
        m_pList->AddItem(text, rows[i].color | 0xff000000);
        m_pList->SetItemText((int)i, 1, rows[i].name);
        sprintf_s(text, "%d", rows[i].score);
        m_pList->SetItemText((int)i, 2, text);
        sprintf_s(text, "%u", rows[i].ping);
        m_pList->SetItemText((int)i, 3, text);
    }
    m_pList->SelectItem(selected < (int)rows.size() ? selected : -1);
    m_pList->SetTopIndex(top);
    m_nPlayerCount = (int)rows.size();
}

BOOL CScoreBoard::MsgProc(UINT message, WPARAM wparam, LPARAM lparam)
{
    if (!m_bToggle)
        return FALSE;
    if (message == WM_KEYDOWN)
    {
        if (wparam == VK_RETURN)
        {
            SendNotification();
            return TRUE;
        }
        if (wparam == VK_ESCAPE || wparam == VK_TAB)
        {
            Close(true);
            return TRUE;
        }
        return m_pDialog->MsgProc(message, wparam, lparam) ? TRUE : FALSE;
    }
    if (message == WM_KEYUP && (wparam == VK_ESCAPE || wparam == VK_RETURN || wparam == VK_TAB))
        return TRUE;
    return FALSE;
}

void CScoreBoard::Draw()
{
    if (!m_bToggle)
        return;
    // samp asks the server for fresh scores and pings while the board is up
    if (GetTickCount() - m_dwLastUpdateTick > 3000)
    {
        m_dwLastUpdateTick = GetTickCount();
        if (m_pUpdateProc)
            m_pUpdateProc();
        m_nPlayerCount = -1;
    }
    if (m_nPlayerCount < 0)
        UpdateList();

    char counter[64];
    sprintf_s(counter, "Players: %d", m_nPlayerCount < 0 ? 0 : m_nPlayerCount);
    m_pHostName->SetText(pNetGame ? pNetGame->GetHostName() : "SA-MP");
    m_pPlayerCount->SetText(counter);

    // clicks only while the cursor is up
    m_pDialog->EnableMouseInput(GuiGetCursorMode() != 0);
    GuiDrawRect(m_fX, m_fY, m_fWidth, m_fHeaderHeight, 0xc8000000);
    m_pDialog->OnRender();
}
