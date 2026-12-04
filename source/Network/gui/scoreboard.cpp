#include "scoreboard.h"
#include "fontrender.h"
#include "guibase.h"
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
    m_pList = new CGuiListBox;
    m_pList->m_nColumnCount = 3;
    Recalc();
}

CScoreBoard::~CScoreBoard()
{
    delete m_pList;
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
    m_fHeaderHeight = (float)(pDefaultFont->m_nSmallFontHeight * 2 + 15);
    m_fX = GuiScreenWidth() / 2 - m_fWidth / 2;
    m_fY = GuiScreenHeight() / 2 - m_fHeight / 2;
    m_pList->SetLocation(0, (int)m_fHeaderHeight);
    m_pList->SetSize((int)m_fWidth, (int)(m_fHeight - m_fHeaderHeight));
    m_pList->m_nColumnWidths[0] = (int)(s_idRatio * m_fWidth);
    m_pList->m_nColumnWidths[1] = (int)(s_nameRatio * m_fWidth);
    m_pList->m_nColumnWidths[2] = (int)(s_scoreRatio * m_fWidth);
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
        GuiSetCursorMode(2, FALSE);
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
    if (restoreCursor)
        GuiSetCursorMode(0, TRUE);
}

void CScoreBoard::SendNotification()
{
    int sel = m_pList->GetSelectedIndex();
    if (sel >= 0 && sel < (int)m_pList->m_items.size() && m_pClickProc)
        m_pClickProc((WORD)atoi(m_pList->m_items[sel].text[0].c_str()), 0);
    Close(true);
}

void CScoreBoard::UpdateList()
{
    CPlayerPool *players = pNetGame ? pNetGame->GetPlayerPool() : nullptr;
    if (!players)
        return;
    int selected = m_pList->GetSelectedIndex();
    int top = m_pList->m_nTop;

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
        m_pList->SetSubItemText((int)i, 0, rows[i].name);
        sprintf_s(text, "%d", rows[i].score);
        m_pList->SetSubItemText((int)i, 1, text);
        sprintf_s(text, "%u", rows[i].ping);
        m_pList->SetSubItemText((int)i, 2, text);
    }
    m_pList->m_nSelected = selected < (int)rows.size() ? selected : -1;
    m_pList->m_nTop = top;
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
        return m_pList->OnKeyDown((UINT)wparam, pDefaultFont->m_pSmallFont) ? TRUE : FALSE;
    }
    if (message == WM_KEYUP && (wparam == VK_ESCAPE || wparam == VK_RETURN || wparam == VK_TAB))
        return TRUE;
    return FALSE;
}

void CScoreBoard::Draw()
{
    if (!m_bToggle)
        return;
    CGuiFont *font = pDefaultFont->m_pSmallFont;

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

    int ox = (int)m_fX, oy = (int)m_fY;
    GuiDrawRect(m_fX, m_fY, m_fWidth, m_fHeaderHeight, 0xc8000000);

    // clicking a row selects, double click or enter sends RPC_ClickPlayer
    if (GuiGetCursorMode())
        m_pList->Update(ox, oy, font);
    m_pList->Draw(font, ox, oy);
    if (m_pList->m_bDoubleClicked)
    {
        SendNotification();
        return;
    }

    char counter[64];
    sprintf_s(counter, "Players: %d", m_nPlayerCount < 0 ? 0 : m_nPlayerCount);
    RECT host = {ox + 5, oy + 5, ox + (int)m_fWidth - 5, oy + (int)m_fHeaderHeight};
    font->DrawTextRect(pNetGame ? pNetGame->GetHostName() : "SA-MP", host, 0xffbebebe, 0, true);
    font->DrawTextRect(counter, host, 0xffbebebe, GUI_DT_RIGHT, true);

    const char *titles[4] = {"id", "name", "score", "ping"};
    float x = (float)(ox + m_pList->m_nBorder + 4);
    float y = (float)(oy + (int)m_fHeaderHeight - font->GetHeight() - 3);
    for (int i = 0; i < 4; i++)
    {
        RECT r = {(LONG)x, (LONG)y, (LONG)x + 200, (LONG)y + font->GetHeight()};
        font->DrawTextRect(titles[i], r, 0xff95b0d0, 0, true);
        x += m_pList->m_nColumnWidths[i];
    }
}
