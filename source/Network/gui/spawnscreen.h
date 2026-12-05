#pragma once

#include <windows.h>

class CGuiDialog;
class CGuiControl;
class CGuiButton;

enum
{
    SPAWN_BUTTON_PREV = 0,
    SPAWN_BUTTON_NEXT = 1,
    SPAWN_BUTTON_SPAWN = 2
};

// class selection input, handled by the local player's class selection in the netcode
typedef void (*SpawnScreenButtonProc)(int button);

class CSpawnScreen
{
public:
    BOOL m_bEnabled;
    CGuiDialog *m_pDialog;
    CGuiButton *m_pButtons[3];
    SpawnScreenButtonProc m_pButtonProc;

    CSpawnScreen();
    ~CSpawnScreen();

    void Show(BOOL show);
    BOOL IsVisible() { return m_bEnabled; }
    BOOL MsgProc(UINT message, WPARAM wparam, LPARAM lparam);
    void Draw();
    void SetButtonHandler(SpawnScreenButtonProc proc) { m_pButtonProc = proc; }

private:
    static void OnEvent(UINT event, int id, CGuiControl *control, void *context);
};

extern CSpawnScreen *pSpawnScreen;
