#include "spawnscreen.h"
#include "guidialog.h"
#include "gui.h"

CSpawnScreen *pSpawnScreen;

// samp's spawn dialog (gui.cpp's second dialog): 310x40, three buttons, no text
CSpawnScreen::CSpawnScreen() : m_bEnabled(FALSE), m_pButtonProc(nullptr)
{
    m_pDialog = new CGuiDialog;
    m_pDialog->m_dwBackColor = 0x960a0a0a;
    m_pDialog->SetFont(GUI_FONT_MAIN);
    m_pDialog->SetCallback(OnEvent, this);
    m_pDialog->SetSize(310, 40);
    m_pDialog->SetVisible(false);
    m_pButtons[SPAWN_BUTTON_PREV] = m_pDialog->AddButton(SPAWN_BUTTON_PREV, "<<", 10, 5, 90, 30);
    m_pButtons[SPAWN_BUTTON_NEXT] = m_pDialog->AddButton(SPAWN_BUTTON_NEXT, ">>", 110, 5, 90, 30);
    m_pButtons[SPAWN_BUTTON_SPAWN] = m_pDialog->AddButton(SPAWN_BUTTON_SPAWN, "Spawn", 210, 5, 90, 30);
}

void CSpawnScreen::OnEvent(UINT event, int id, CGuiControl *control, void *context)
{
    CSpawnScreen *self = (CSpawnScreen *)context;
    if (event == GUI_EVENT_BUTTON_CLICKED && self->m_pButtonProc)
        self->m_pButtonProc(id);
}

CSpawnScreen::~CSpawnScreen()
{
    delete m_pDialog;
}

// samp only flips the dialog's visibility, the class selection owns the cursor mode
void CSpawnScreen::Show(BOOL show)
{
    if (show && !m_bEnabled)
    {
        // samp places it once, when the class selection starts: centred, 50 above the bottom
        m_pDialog->SetLocation(GuiScreenWidth() / 2 - m_pDialog->GetWidth() / 2,
                               GuiScreenHeight() - m_pDialog->GetHeight() - 50);
    }
    m_bEnabled = show;
    m_pDialog->SetVisible(show != FALSE);
}

// samp's spawn dialog has no keyboard input and its MsgProc result is ignored, the buttons get
// their clicks through the frame's gui mouse
BOOL CSpawnScreen::MsgProc(UINT message, WPARAM wparam, LPARAM lparam)
{
    return FALSE;
}

void CSpawnScreen::Draw()
{
    if (m_bEnabled)
        m_pDialog->OnRender();
}
