#include "spawnscreen.h"
#include "fontrender.h"
#include "guibase.h"
#include "gui.h"

#include <string.h>
#include <stdlib.h>

CSpawnScreen *pSpawnScreen;

CSpawnScreen::CSpawnScreen() : m_szSpawnText(nullptr), m_bEnabled(FALSE), m_pButtonProc(nullptr)
{
    const char *labels[3] = {"<<", ">>", "Spawn"};
    for (int i = 0; i < 3; i++)
    {
        m_pButtons[i] = new CGuiButton;
        m_pButtons[i]->m_text = labels[i];
    }
}

CSpawnScreen::~CSpawnScreen()
{
    free(m_szSpawnText);
    for (int i = 0; i < 3; i++)
        delete m_pButtons[i];
}

void CSpawnScreen::SetText(const char *text)
{
    free(m_szSpawnText);
    m_szSpawnText = text ? _strdup(text) : nullptr;
}

void CSpawnScreen::Show(BOOL show)
{
    m_bEnabled = show;
    GuiSetCursorMode(show ? 3 : 0, !show);
}

BOOL CSpawnScreen::MsgProc(UINT message, WPARAM wparam, LPARAM lparam)
{
    if (!m_bEnabled || message != WM_KEYDOWN || !m_pButtonProc)
        return FALSE;
    switch (wparam)
    {
    case VK_LEFT:
        m_pButtonProc(SPAWN_BUTTON_PREV);
        return TRUE;
    case VK_RIGHT:
        m_pButtonProc(SPAWN_BUTTON_NEXT);
        return TRUE;
    case VK_SHIFT:
        m_pButtonProc(SPAWN_BUTTON_SPAWN);
        return TRUE;
    }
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
    for (int i = 0; i < 3; i++)
    {
        m_pButtons[i]->SetLocation(x + i * (bw + 10), y);
        m_pButtons[i]->SetSize(bw, bh);
        m_pButtons[i]->Draw(font, 0, 0);
        if (m_pButtons[i]->Update(0, 0) && m_pButtonProc)
            m_pButtonProc(i);
    }

    char version[64];
    strcpy_s(version, "SA-MP ");
    strcat_s(version, GuiGetVersionString());
    SIZE size = pDefaultFont->MeasureText(version);
    int left = 20 + (185 - size.cx) / 2;
    RECT rect = {left, bottom - 30, left + size.cx, bottom - 30 + size.cy};
    pDefaultFont->RenderText(version, rect, 0xff27abfa, TRUE);
}
