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
    memset(m_szRecallBuffer, 0, sizeof(m_szRecallBuffer));
    memset(m_szCurrentBuffer, 0, sizeof(m_szCurrentBuffer));
    m_nCurrentRecall = -1;
    m_nTotalRecall = 0;
    m_nGameUiWidth = GuiScreenWidth();
    m_nGameUiHeight = GuiScreenHeight();

    // samp's chat input: a bare dxut dialog holding one edit box
    m_pDialog = new CGuiDialog;
    m_pDialog->m_dwBackColor = 0;
    m_pDialog->SetFont(GUI_FONT_DIALOG);
    m_pDialog->SetCallback(OnEvent, this);
    m_pDialog->SetVisible(false);
    m_pEditbox = m_pDialog->AddEditBox(0, "", 0, 0, 0, 0);
    m_pEditbox->SetMaxLength(MAX_CMD_INPUT);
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
    // enter is taken on its release in MsgProc, the edit box's own keydown event never comes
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
    m_pDialog->SetVisible(true);
    m_pDialog->RequestFocus(m_pEditbox);
    // samp sizes its input dialog to (width + 100, bottom + 50), the outside click test uses it
    m_nGameUiWidth = width + 100;
    m_nGameUiHeight = bottom + 50;
    m_bEnabled = TRUE;
}

void CCmdWindow::Close()
{
    if (!m_bEnabled)
        return;
    m_pDialog->ClearFocus();
    m_pDialog->SetVisible(false);
    GuiSetCursorMode(0, TRUE);
    m_bEnabled = FALSE;
}

void CCmdWindow::GetRect(RECT *rect)
{
    rect->left = 0;
    rect->top = 0;
    rect->right = m_nGameUiWidth;
    rect->bottom = m_nGameUiHeight;
}

void CCmdWindow::AddRecall(const char *text)
{
    for (int i = MAX_RECALLS - 2; i >= 0; --i)
        strcpy_s(m_szRecallBuffer[i + 1], m_szRecallBuffer[i]);
    strncpy_s(m_szRecallBuffer[0], text, _TRUNCATE);
    if (m_nTotalRecall < MAX_RECALLS)
        ++m_nTotalRecall;
}

void CCmdWindow::RecallUp()
{
    if (m_nCurrentRecall < m_nTotalRecall - 1)
    {
        if (m_nCurrentRecall == -1)
            strncpy_s(m_szCurrentBuffer, m_pEditbox->GetText(), _TRUNCATE);
        ++m_nCurrentRecall;
        m_pEditbox->SetText(m_szRecallBuffer[m_nCurrentRecall], false);
    }
}

void CCmdWindow::RecallDown()
{
    --m_nCurrentRecall;
    if (m_nCurrentRecall >= 0)
    {
        m_pEditbox->SetText(m_szRecallBuffer[m_nCurrentRecall], false);
        return;
    }
    if (m_nCurrentRecall == -1)
        m_pEditbox->SetText(m_szCurrentBuffer, false);
    m_nCurrentRecall = -1;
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

// samp's dxut edit box: enter acts on its release, every character is taken, every key press but
// escape, tab and insert is trapped; other releases go on to the game
BOOL CCmdWindow::MsgProc(UINT message, WPARAM wparam, LPARAM lparam)
{
    if (!m_bEnabled)
        return FALSE;
    switch (message)
    {
    case WM_KEYUP:
        if (wparam != VK_RETURN)
            return FALSE;
        ProcessInput();
        return TRUE;
    case WM_CHAR:
        m_pDialog->MsgProc(message, wparam, lparam);
        return TRUE;
    case WM_KEYDOWN:
        switch (wparam)
        {
        case VK_RETURN:
        case VK_UP:
        case VK_DOWN:
            // recall is on the release (ClientHandleKeyRelease)
            return TRUE;
        case VK_ESCAPE:
            return FALSE;
        case VK_TAB:
            // dxut cycles the dialog's focus, the edit box is its only control
            return TRUE;
        case VK_INSERT:
            m_pDialog->MsgProc(message, wparam, lparam);
            return FALSE;
        }
        m_pDialog->MsgProc(message, wparam, lparam);
        return TRUE;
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
        AddRecall(m_szInput);
        m_nCurrentRecall = -1;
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
    if (m_bEnabled)
    {
        if (pChatWindow)
            pChatWindow->ScrollToBottom();
        Close();
    }
}
