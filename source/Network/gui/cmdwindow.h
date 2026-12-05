#pragma once

#include <windows.h>

class CDXUTDialog;
class CDXUTIMEEditBox;

typedef void (*CMDPROC)(char *params);
typedef CMDPROC InputCommand;

#define MAX_CMDS 144
#define MAX_CMD_INPUT 128
#define MAX_CMD_STRLEN 32
#define MAX_RECALLS 10

// samp's CInput: an ime edit box on the shared game ui dialog
class CCmdWindow
{
public:
    CDXUTDialog *m_pGameUi;
    CDXUTIMEEditBox *m_pEditbox;
    CMDPROC m_pCommandProc[MAX_CMDS];
    char m_szCommandName[MAX_CMDS][MAX_CMD_STRLEN + 1];
    int m_nCommandCount;
    BOOL m_bEnabled;
    char m_szInput[MAX_CMD_INPUT + 1];
    // samp's recall, the newest first
    char m_szRecallBuffer[MAX_RECALLS][MAX_CMD_INPUT + 1];
    char m_szCurrentBuffer[MAX_CMD_INPUT + 1];
    int m_nCurrentRecall, m_nTotalRecall;
    CMDPROC m_pDefaultCommand;
    // sends an unknown /command to the server (RPC_ServerCommand), set by the netcode
    CMDPROC m_pSendCommand;

    CCmdWindow();
    ~CCmdWindow();

    void ResetDialogControls(CDXUTDialog *dialog);
    // samp's game ui dialog rect, (0, 0) to its size takes clicks without closing
    void GetRect(RECT *rect);
    void Open();
    void Close();
    // the game ui dialog is drawn by the gui, kept for callers
    void Draw() {}
    // samp: mode 2 every frame while open
    void EnableCursor();
    void AddRecall(const char *text);
    void RecallUp();
    void RecallDown();
    CMDPROC GetCommandHandler(const char *name);
    void SetDefaultCommand(CMDPROC command) { m_pDefaultCommand = command; }
    void SetSendCommand(CMDPROC command) { m_pSendCommand = command; }
    void AddCommand(const char *name, CMDPROC command);
    // samp's input dialog MsgProc while open, true when the edit box used the message
    BOOL MsgProc(UINT message, WPARAM wparam, LPARAM lparam);
    void Send(const char *text);
    void ProcessInput();
    // the box is open, samp tests m_bEnabled for this
    bool IsActive() { return m_bEnabled != FALSE; }
    // samp's CInput::IsActive: an ime composition is running in the box
    bool IsImeActive();
    DWORD GetEnabledState() { return m_bEnabled; }
};

// the reconstruction's class name
typedef CCmdWindow CInput;

extern CCmdWindow *pCmdWindow;
