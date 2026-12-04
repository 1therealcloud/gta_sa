// placeholder bodies for the gui classes until source/Network/gui lands
// chat goes to the debug output so the net code is observable without a gui

#include "guiinterface.h"

#include <stdio.h>
#include <stdarg.h>

CChatWindow *pChatWindow = nullptr;
CDeathWindow *pDeathWindow = nullptr;
CSpawnScreen *pSpawnScreen = nullptr;
CDialog *pDialog = nullptr;
CScoreBoard *pScoreBoard = nullptr;
CChatBubble *pChatBubble = nullptr;
CLabel *pLabel = nullptr;

static void StubPrint(const char *szPrefix, const char *szText)
{
    char szBuf[1024];
    _snprintf_s(szBuf, sizeof(szBuf), _TRUNCATE, "[samp] %s%s\r\n", szPrefix, szText);
    OutputDebugStringA(szBuf);
}

void CChatWindow::AddChatMessage(const char *szNick, DWORD dwNickColor, const char *szMessage)
{
    (void)dwNickColor;
    char szBuf[512];
    _snprintf_s(szBuf, sizeof(szBuf), _TRUNCATE, "%s: %s", szNick, szMessage);
    StubPrint("chat ", szBuf);
}

void CChatWindow::AddClientMessage(DWORD dwColor, const char *szMessage)
{
    (void)dwColor;
    StubPrint("", szMessage);
}

void CChatWindow::AddInfoMessage(const char *szFormat, ...)
{
    char szBuf[512];
    va_list args;
    va_start(args, szFormat);
    _vsnprintf_s(szBuf, sizeof(szBuf), _TRUNCATE, szFormat, args);
    va_end(args);
    StubPrint("info ", szBuf);
}

void CChatWindow::AddDebugMessage(const char *szFormat, ...)
{
    char szBuf[512];
    va_list args;
    va_start(args, szFormat);
    _vsnprintf_s(szBuf, sizeof(szBuf), _TRUNCATE, szFormat, args);
    va_end(args);
    StubPrint("debug ", szBuf);
}

void CDeathWindow::AddMessage(const char *, const char *, DWORD, DWORD, BYTE) {}

void CSpawnScreen::SetSpawnText(const char *) {}

void CDialog::Show(int, int, const char *, const char *, const char *, const char *, bool) {}
void CDialog::Hide() {}

void CScoreBoard::Hide(bool) {}

void CChatBubble::AddText(WORD, const char *, DWORD, float, int) {}

void CLabel::Begin() {}
void CLabel::End() {}
void CLabel::Draw(const CVector *, const char *, DWORD, bool, bool) {}

CTextDraw::CTextDraw(TEXT_DRAW_TRANSMIT *, const char *) {}
CTextDraw::~CTextDraw() {}
void CTextDraw::SetText(const char *) {}
void CTextDraw::Draw() {}
