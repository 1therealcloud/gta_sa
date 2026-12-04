#include "cmdwindow.h"
#include "chatwindow.h"
#include "fontrender.h"
#include "guibase.h"
#include "gui.h"

#include <string.h>

CCmdWindow *pCmdWindow;

CCmdWindow::CCmdWindow()
{
    m_bEnabled = FALSE;
    m_nCommandCount = 0;
    m_nTotalRecall = 0;
    m_nCurrentRecall = -1;
    m_pDefaultCommand = nullptr;
    m_pSendCommand = nullptr;
    memset(m_szRecallBuffer, 0, sizeof(m_szRecallBuffer));
    memset(m_szInput, 0, sizeof(m_szInput));
    memset(m_szCurrentBuffer, 0, sizeof(m_szCurrentBuffer));
    m_pEditbox = new CGuiEditBox;
    m_pEditbox->m_nMaxLength = MAX_CMD_INPUT;
    m_pEditbox->m_dwBackColor = 0xf0050505;
    m_pEditbox->m_dwBorderColor = 0xc8808080;
    m_pEditbox->SetVisible(false);
}

CCmdWindow::~CCmdWindow()
{
    delete m_pEditbox;
}

void CCmdWindow::Open()
{
    if (m_bEnabled)
        return;
    int width = (int)(GuiScreenWidth() * 0.6f);
    if (width > 800)
        width = 800;
    int bottom = pChatWindow ? pChatWindow->m_nWindowBottom : 120;
    m_pEditbox->SetLocation(40, bottom);
    m_pEditbox->SetSize(width, pDefaultFont->m_nFontHeight + 14);
    m_pEditbox->SetVisible(true);
    m_pEditbox->m_bFocus = true;
    m_bEnabled = TRUE;
}

void CCmdWindow::Close()
{
    if (!m_bEnabled)
        return;
    m_pEditbox->m_bFocus = false;
    m_pEditbox->SetVisible(false);
    m_bEnabled = FALSE;
}

void CCmdWindow::Draw()
{
    if (m_bEnabled)
        m_pEditbox->Draw(pDefaultFont->m_pFont, 0, 0);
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
    if (m_nCurrentRecall >= m_nTotalRecall - 1)
        return;
    if (m_nCurrentRecall == -1)
        strncpy_s(m_szCurrentBuffer, m_pEditbox->GetText(), _TRUNCATE);
    ++m_nCurrentRecall;
    m_pEditbox->SetText(m_szRecallBuffer[m_nCurrentRecall]);
}

void CCmdWindow::RecallDown()
{
    if (m_nCurrentRecall < 0)
        return;
    --m_nCurrentRecall;
    if (m_nCurrentRecall >= 0)
        m_pEditbox->SetText(m_szRecallBuffer[m_nCurrentRecall]);
    else
        m_pEditbox->SetText(m_szCurrentBuffer);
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
        if (wparam == VK_RETURN || wparam == VK_ESCAPE || wparam == VK_TAB)
            return TRUE;
        m_pEditbox->OnChar((unsigned char)wparam);
        return TRUE;
    case WM_KEYDOWN:
        switch (wparam)
        {
        case VK_RETURN:
            ProcessInput();
            return TRUE;
        case VK_ESCAPE:
            Close();
            return TRUE;
        case VK_UP:
            RecallUp();
            return TRUE;
        case VK_DOWN:
            RecallDown();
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
        m_pEditbox->OnKeyDown((UINT)wparam);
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
    if (pChatWindow)
        pChatWindow->ScrollToBottom();
    Close();
}
