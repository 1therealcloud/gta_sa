#include "cmdwindow.h"
#include "chatwindow.h"
#include "fontrender.h"
#include "guidialog.h"
#include "gui.h"

#include <string.h>

CCmdWindow *pCmdWindow;

CCmdWindow::CCmdWindow()
{
    m_bEnabled = FALSE;
    m_nCommandCount = 0;
    m_pDefaultCommand = nullptr;
    m_pSendCommand = nullptr;
    memset(m_szInput, 0, sizeof(m_szInput));

    // samp's chat input: a bare dxut dialog holding one edit box
    m_pDialog = new CGuiDialog;
    m_pDialog->m_dwBackColor = 0;
    m_pDialog->SetFont(GUI_FONT_DIALOG);
    m_pDialog->SetCallback(OnEvent, this);
    m_pDialog->SetVisible(false);
    m_pEditbox = m_pDialog->AddEditBox(0, "", 0, 0, 0, 0);
    m_pEditbox->SetMaxLength(MAX_CMD_INPUT);
    m_pEditbox->SetHistorySize(MAX_RECALLS);
    // samp's edit box colours
    m_pEditbox->SetTextColor(0xffffffff);
    m_pEditbox->m_dwBackColor = 0xf0050505;
    m_pEditbox->m_dwCaretColor = 0xff969696;
    m_pEditbox->m_dwSelBackColor = 0xffb92228;
    m_pEditbox->m_dwSelTextColor = 0xff0a0a0f;
}

CCmdWindow::~CCmdWindow()
{
    delete m_pDialog;
}

void CCmdWindow::OnEvent(UINT event, int id, CGuiControl *control, void *context)
{
    if (event == GUI_EVENT_EDITBOX_STRING)
        ((CCmdWindow *)context)->ProcessInput();
}

void CCmdWindow::Open()
{
    if (m_bEnabled)
        return;
    int width = (int)(GuiScreenWidth() * 0.6f);
    if (width > 800)
        width = 800;
    // samp: 14 - (int)(dialog font height * -1.5f)
    int height = 14 + (int)(FontGetDialogHeight() * 1.5f);
    int bottom = pChatWindow ? pChatWindow->m_nWindowBottom : 120;
    m_pDialog->SetLocation(40, bottom);
    m_pDialog->SetSize(width, height);
    m_pEditbox->SetSize(width, height);
    m_pEditbox->ResetHistoryPosition();
    m_pDialog->SetVisible(true);
    m_pDialog->RequestFocus(m_pEditbox);
    m_bEnabled = TRUE;
}

void CCmdWindow::Close()
{
    if (!m_bEnabled)
        return;
    m_pDialog->ClearFocus();
    m_pDialog->SetVisible(false);
    m_bEnabled = FALSE;
}

void CCmdWindow::Draw()
{
    if (m_bEnabled)
        m_pDialog->OnRender();
}

void CCmdWindow::EnableCursor()
{
    if (m_bEnabled)
        GuiSetCursorMode(2, FALSE);
}

CMDPROC CCmdWindow::GetCommandHandler(const char *name)
{
    for (int i = 0; i < m_nCommandCount; ++i)
        if (!_stricmp(name, m_szCommandName[i]))
            return m_pCommandProc[i];
    return nullptr;
}

void CCmdWindow::AddCommand(const char *name, CMDPROC command)
{
    if (m_nCommandCount < MAX_CMDS && strlen(name) <= MAX_CMD_STRLEN)
    {
        m_pCommandProc[m_nCommandCount] = command;
        strcpy_s(m_szCommandName[m_nCommandCount], name);
        ++m_nCommandCount;
    }
}

BOOL CCmdWindow::MsgProc(UINT message, WPARAM wparam, LPARAM lparam)
{
    if (!m_bEnabled)
        return FALSE;
    switch (message)
    {
    case WM_CHAR:
        m_pDialog->MsgProc(message, wparam, lparam);
        return TRUE;
    case WM_KEYDOWN:
        switch (wparam)
        {
        case VK_ESCAPE:
            Close();
            return TRUE;
        case VK_PRIOR:
            if (pChatWindow)
                pChatWindow->m_pScrollbar->Scroll(-(int)pChatWindow->m_nPageSize);
            return TRUE;
        case VK_NEXT:
            if (pChatWindow)
                pChatWindow->m_pScrollbar->Scroll(pChatWindow->m_nPageSize);
            return TRUE;
        }
        // enter comes back through OnEvent
        m_pDialog->MsgProc(message, wparam, lparam);
        return TRUE;
    case WM_KEYUP:
        // the escape release would otherwise open the pause menu
        return wparam == VK_ESCAPE || wparam == VK_RETURN;
    }
    return FALSE;
}

void CCmdWindow::Send(const char *text)
{
    if (m_pSendCommand)
        m_pSendCommand((char *)text);
}

void CCmdWindow::ProcessInput()
{
    strncpy_s(m_szInput, m_pEditbox->GetText(), _TRUNCATE);
    if (m_szInput[0])
    {
        m_pEditbox->AddHistory(m_szInput);
        if (m_szInput[0] != '/')
        {
            if (m_pDefaultCommand)
                m_pDefaultCommand(m_szInput);
        }
        else
        {
            char full[MAX_CMD_INPUT + 1];
            strcpy_s(full, m_szInput);
            char *name = m_szInput + 1;
            char *space = strchr(name, ' ');
            char *params = (char *)"";
            if (space)
            {
                *space = 0;
                params = space + 1;
            }
            CMDPROC command = GetCommandHandler(name);
            if (command)
                command(params);
            else if (m_pSendCommand)
                Send(full);
            else if (pChatWindow)
                pChatWindow->AddDebugMessage("I don't know that command.");
        }
        m_szInput[0] = 0;
        m_pEditbox->SetText("");
    }
    if (pChatWindow)
        pChatWindow->ScrollToBottom();
    Close();
}
