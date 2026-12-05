#pragma once

#include <windows.h>

class CGuiDialog;
class CGuiControl;
class CGuiStatic;
class CGuiListBox;

// RPC_ClickPlayer and the periodic RPC_UpdateScoresPingsIPs request, set by the netcode
typedef void (*ScoreBoardClickProc)(WORD playerId, BYTE source);
typedef void (*ScoreBoardUpdateProc)();

struct ScoreboardRow
{
    WORD id;
    char name[25];
    int score;
    DWORD ping;
    DWORD color;
};

class CScoreBoard
{
public:
    BOOL m_bToggle;
    float m_fX, m_fY, m_fWidth, m_fHeight, m_fHeaderHeight;
    int m_nPlayerCount;
    int m_nSortMode;  // 0 id, 1 name, 2 score
    DWORD m_dwLastUpdateTick;
    CGuiDialog *m_pDialog;
    CGuiStatic *m_pHostName;
    CGuiStatic *m_pPlayerCount;
    CGuiListBox *m_pList;
    ScoreBoardClickProc m_pClickProc;
    ScoreBoardUpdateProc m_pUpdateProc;

    CScoreBoard();
    ~CScoreBoard();

    void Show(BOOL show);
    void Enable() { Show(TRUE); }
    void Close(bool restoreCursor);
    void Recalc();
    void GetRect(RECT *rect);
    void UpdateList();
    void SendNotification();
    BOOL MsgProc(UINT message, WPARAM wparam, LPARAM lparam);
    void Draw();

private:
    static void OnEvent(UINT event, int id, CGuiControl *control, void *context);
};

// the reconstruction's class name
typedef CScoreBoard CScoreboard;

extern CScoreBoard *pScoreBoard;
