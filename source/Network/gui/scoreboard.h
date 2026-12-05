#pragma once

#include <windows.h>

class CDXUTDialog;
class CDXUTListBoxDL;

// RPC_ClickPlayer and the periodic RPC_UpdateScoresPingsIPs request, set by the netcode
typedef void (*ScoreBoardClickProc)(WORD playerId, BYTE source);
typedef void (*ScoreBoardUpdateProc)();

struct ScoreboardRow
{
    DWORD color;
    char name[29];
    DWORD id;
    int score;
    DWORD ping;
};

// samp's CScoreboard: a list box on the shared scoreboard dialog, header text drawn on top
class CScoreBoard
{
public:
    BOOL m_bToggle;
    int m_nPlayerCount;
    float m_fX, m_fY, m_fScale, m_fWidth, m_fHeight, m_fHeaderHeight;
    float m_fIdWidthRatio, m_fScoreWidthRatio, m_fNameWidthRatio;
    CDXUTDialog *m_pDialog;
    CDXUTListBoxDL *m_pList;
    int m_nSortMode;  // 0 id, 1 name, 2 score
    ScoreBoardClickProc m_pClickProc;
    ScoreBoardUpdateProc m_pUpdateProc;

    CScoreBoard();
    ~CScoreBoard();

    void ResetDialogControls(CDXUTDialog *dialog);
    void Show(BOOL show);
    void Enable();
    void Close(bool restoreCursor);
    void Recalc();
    void GetRect(RECT *rect);
    void UpdateList();
    void SendNotification();
    // the scoreboard's part of samp's wndproc while it is up, true when consumed
    BOOL MsgProc(UINT message, WPARAM wparam, LPARAM lparam);
    void Draw();
};

// the reconstruction's class name
typedef CScoreBoard CScoreboard;

extern CScoreBoard *pScoreBoard;
