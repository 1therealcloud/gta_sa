#include "textdrawselection.h"
#include "cmdwindow.h"
#include "guibase.h"
#include "netapi.h"
#include "textdraw.h"
#include "../../FrontEnd/Hud.h"
#include "../../Scripts/ScriptState.h"

CTextDrawSelection *pTextDrawSelection;

CTextDrawSelection::CTextDrawSelection()
    : m_bEnabled(FALSE), m_wHoveredId(0xffff), m_dwHoverColor(0xffffffff), m_pClickProc(nullptr)
{
}

void CTextDrawSelection::Enable(DWORD color)
{
    m_bEnabled = TRUE;
    // keep the CRGBA byte order the textdraws use
    m_dwHoverColor = ((color & 0xff) << 24) | ((color & 0xff00) << 8) | ((color & 0xff0000) >> 8) | ((color & 0xff000000) >> 24);
    m_wHoveredId = 0xffff;
}

void CTextDrawSelection::Disable()
{
    m_bEnabled = FALSE;
    GuiSetCursorMode(0, FALSE);
    if (pCmdWindow && pCmdWindow->IsActive())
    {
        pCmdWindow->Close();
        pCmdWindow->Open();
    }
    m_wHoveredId = 0xffff;
    SendNotification();
    ResetTextDraws();
}

void CTextDrawSelection::ResetTextDraws()
{
    CTextDrawPool *pool = pNetGame ? pNetGame->GetTextDrawPool() : nullptr;
    if (!pool)
        return;
    for (int id = 0; id < MAX_TEXT_DRAWS_TOTAL; id++)
    {
        CTextDraw *textDraw = pool->GetAt((WORD)id);
        if (textDraw)
            textDraw->SetHover(0, 0);
    }
}

void CTextDrawSelection::UpdateHovered()
{
    CTextDrawPool *pool = pNetGame ? pNetGame->GetTextDrawPool() : nullptr;
    m_wHoveredId = 0xffff;
    if (!pool)
        return;
    // samp reads the system cursor here
    POINT point;
    GuiGetCursorPos(&point);
    for (int id = 0; id < MAX_TEXT_DRAWS_TOTAL; id++)
    {
        CTextDraw *textDraw = pool->GetAt((WORD)id);
        if (!textDraw)
            continue;
        textDraw->SetHover(0, 0);
        RECT *rect = textDraw->GetSelectableRect();
        if (!rect || !PtInRect(rect, point))
            continue;
        m_wHoveredId = (WORD)id;
        textDraw->SetHover(1, m_dwHoverColor);
    }
}

void CTextDrawSelection::SendNotification()
{
    if (m_pClickProc)
        m_pClickProc(m_wHoveredId);
}

// escape (WM_CHAR) is the window procedure's
BOOL CTextDrawSelection::MsgProc(UINT message, WPARAM wparam, LPARAM lparam)
{
    if (m_bEnabled && message == WM_LBUTTONUP)
    {
        if (m_wHoveredId != 0xffff)
            SendNotification();
        return TRUE;
    }
    return FALSE;
}

void CTextDrawSelection::Process()
{
    if (!m_bEnabled)
        return;
    GuiSetCursorMode(2, FALSE);
    CScriptState::bDisplayHud = false;
    CHud::bScriptDontDisplayRadar = true;
    UpdateHovered();
}
