#include "spawnscreen.h"
#include "fontrender.h"
#include "guidialog.h"
#include "gui.h"

#include <string.h>
#include <stdlib.h>

CSpawnScreen *pSpawnScreen;

CSpawnScreen::CSpawnScreen() : m_szSpawnText(nullptr), m_bEnabled(FALSE), m_pButtonProc(nullptr)
{
    // samp's class selection: a bare dialog with three buttons
    m_pDialog = new CGuiDialog;
    m_pDialog->m_dwBackColor = 0;
    m_pDialog->SetFont(GUI_FONT_MAIN);
    m_pDialog->SetCallback(OnEvent, this);
    m_pDialog->SetVisible(false);
    const char *labels[3] = {"<<", ">>", "Spawn"};
    for (int i = 0; i < 3; i++)
        m_pButtons[i] = m_pDialog->AddButton(SPAWN_BUTTON_PREV + i, labels[i], 0, 0, 0, 0);
}

void CSpawnScreen::OnEvent(UINT event, int id, CGuiControl *control, void *context)
{
    CSpawnScreen *self = (CSpawnScreen *)context;
    if (event == GUI_EVENT_BUTTON_CLICKED && self->m_pButtonProc)
        self->m_pButtonProc(id);
}

CSpawnScreen::~CSpawnScreen()
{
    free(m_szSpawnText);
    delete m_pDialog;
}

void CSpawnScreen::SetText(const char *text)
{
    free(m_szSpawnText);
    m_szSpawnText = text ? _strdup(text) : nullptr;
}

void CSpawnScreen::Show(BOOL show)
{
    m_bEnabled = show;
    m_pDialog->SetVisible(show != FALSE);
    GuiSetCursorMode(show ? 3 : 0, !show);
}

// keys are left to the pad (CLocalPlayer::ProcessClassSelection), so never swallowed here
BOOL CSpawnScreen::MsgProc(UINT message, WPARAM wparam, LPARAM lparam)
{
    return FALSE;
}

void CSpawnScreen::Draw()
{
    if (!m_bEnabled)
        return;

    int bottom = GuiScreenHeight() - 30;
    if (m_szSpawnText)
    {
        SIZE size = pDefaultFont->MeasureText(m_szSpawnText);
        RECT rect = {20, bottom - size.cy, 20 + size.cx, bottom};
        pDefaultFont->RenderText(m_szSpawnText, rect, 0xffffffff, TRUE);
        bottom -= size.cy;
    }

    // class selection buttons centred near the bottom of the screen
    CGuiFont *font = pDefaultFont->m_pFont;
    int bw = 100, bh = font->GetHeight() + 14;
    int total = bw * 3 + 20;
    int x = GuiScreenWidth() / 2 - total / 2, y = GuiScreenHeight() - bh - 60;
    m_pDialog->SetLocation(x, y);
    m_pDialog->SetSize(total, bh);
    for (int i = 0; i < 3; i++)
    {
        m_pButtons[i]->SetLocation(i * (bw + 10), 0);
        m_pButtons[i]->SetSize(bw, bh);
    }
    m_pDialog->OnRender();

    char version[64];
    strcpy_s(version, "SA-MP ");
    strcat_s(version, GuiGetVersionString());
    SIZE size = pDefaultFont->MeasureText(version);
    int left = 20 + (185 - size.cx) / 2;
    RECT rect = {left, bottom - 30, left + size.cx, bottom - 30 + size.cy};
    pDefaultFont->RenderText(version, rect, 0xff27abfa, TRUE);
}
