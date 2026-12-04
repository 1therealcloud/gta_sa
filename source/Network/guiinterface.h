#pragma once

// minimal view of the sa-mp gui classes the net code calls into (source/Network/gui, other branch)
// replace this include with the gui/*.h headers after merging; gui_stubs.cpp goes away then

#include <windows.h>

class CVector;
struct TEXT_DRAW_TRANSMIT;

class CChatWindow
{
public:
    void AddChatMessage(const char *szNick, DWORD dwNickColor, const char *szMessage);
    void AddClientMessage(DWORD dwColor, const char *szMessage);
    void AddInfoMessage(const char *szFormat, ...);
    void AddDebugMessage(const char *szFormat, ...);
};

class CDeathWindow
{
public:
    void AddMessage(const char *szKiller, const char *szKillee, DWORD dwKillerColor, DWORD dwKilleeColor, BYTE byteWeaponID);
};

class CSpawnScreen
{
public:
    void SetSpawnText(const char *szText);
};

class CDialog
{
public:
    void Show(int iID, int iStyle, const char *szCaption, const char *szInfo, const char *szButton1, const char *szButton2, bool bServerSide);
    void Hide();
};

class CScoreBoard
{
public:
    void Hide(bool bRestoreCursor);
};

class CChatBubble
{
public:
    void AddText(WORD wPlayerID, const char *szText, DWORD dwColor, float fDistance, int iDuration);
};

class CLabel
{
public:
    void Begin();
    void End();
    void Draw(const CVector *pPos, const char *szText, DWORD dwColor, bool bShadow, bool bLineOfSight);
};

// render object of one textdraw, owns the processed text and drawing
class CTextDraw
{
public:
    CTextDraw(TEXT_DRAW_TRANSMIT *pTransmit, const char *szText);
    ~CTextDraw();
    void SetText(const char *szText);
    void Draw();
};

extern CChatWindow *pChatWindow;
extern CDeathWindow *pDeathWindow;
extern CSpawnScreen *pSpawnScreen;
extern CDialog *pDialog;
extern CScoreBoard *pScoreBoard;
extern CChatBubble *pChatBubble;
extern CLabel *pLabel;

// chat entry points used by the gui input box (implemented in netgame.cpp)
void NetSendChat(const char *szText);
void NetSendCommand(const char *szCommand);
