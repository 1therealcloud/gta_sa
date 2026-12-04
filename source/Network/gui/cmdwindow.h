#pragma once

#include <windows.h>

class CGuiEditBox;

typedef void (*CMDPROC)(char *params);
typedef CMDPROC InputCommand;

#define MAX_CMDS 144
#define MAX_CMD_INPUT 128
#define MAX_CMD_STRLEN 32
#define MAX_RECALLS 10

class CCmdWindow
{
public:
    CGuiEditBox *m_pEditbox;
    CMDPROC m_pCommandProc[MAX_CMDS];
    char m_szCommandName[MAX_CMDS][MAX_CMD_STRLEN + 1];
    int m_nCommandCount;
    BOOL m_bEnabled;
    char m_szInput[MAX_CMD_INPUT + 1];
    char m_szRecallBuffer[MAX_RECALLS][MAX_CMD_INPUT + 1];
    char m_szCurrentBuffer[MAX_CMD_INPUT + 1];
    int m_nCurrentRecall, m_nTotalRecall;
    CMDPROC m_pDefaultCommand;
    // sends an unknown /command to the server (RPC_ServerCommand), set by the netcode
    CMDPROC m_pSendCommand;

    CCmdWindow();
    ~CCmdWindow();

    void Open();
    void Close();
    void Draw();
    void AddRecall(const char *text);
    void RecallUp();
    void RecallDown();
    void EnableCursor();
    CMDPROC GetCommandHandler(const char *name);
    void SetDefaultCommand(CMDPROC command) { m_pDefaultCommand = command; }
    void SetSendCommand(CMDPROC command) { m_pSendCommand = command; }
    void AddCommand(const char *name, CMDPROC command);
    // wndproc input while open, true when consumed
    BOOL MsgProc(UINT message, WPARAM wparam, LPARAM lparam);
    void Send(const char *text);
    void ProcessInput();
    bool IsActive() { return m_bEnabled != FALSE; }
    DWORD GetEnabledState() { return m_bEnabled; }
};

// the reconstruction's class name
typedef CCmdWindow CInput;

extern CCmdWindow *pCmdWindow;
