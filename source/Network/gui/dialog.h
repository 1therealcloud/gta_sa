#pragma once

#include <windows.h>

class CGuiDialog;
class CGuiControl;
class CGuiStatic;
class CGuiButton;
class CGuiEditBox;
class CGuiListBox;

enum
{
    DIALOG_STYLE_MSGBOX = 0,
    DIALOG_STYLE_INPUT = 1,
    DIALOG_STYLE_LIST = 2,
    DIALOG_STYLE_PASSWORD = 3,
    DIALOG_STYLE_TABLIST = 4,
    DIALOG_STYLE_TABLIST_HEADERS = 5
};

// sends RPC_DialogResponse, set by the netcode
typedef void (*DialogResponseProc)(WORD id, BYTE button, WORD listItem, const char *input);

// samp's server dialog on a CGuiDialog: caption, text, input or list, two buttons
class CDialog
{
public:
    CGuiDialog *m_pDialog;
    CGuiStatic *m_pText;
    CGuiButton *m_pButton1;
    CGuiButton *m_pButton2;
    CGuiListBox *m_pList;
    CGuiEditBox *m_pInput;
    int m_nButtonWidth, m_nButtonHeight;
    BOOL m_bActive;
    int m_nType, m_nId;
    char *m_szText;
    BOOL m_bServerSide;
    DialogResponseProc m_pResponseProc;

    CDialog();
    ~CDialog();

    void Show(int id, int type, const char *title, const char *text, const char *button1, const char *button2,
              BOOL serverSide);
    void Hide();
    // samp's response: 1 for the first button, 0 for the second or escape
    void Close(char response);
    BOOL MsgProc(UINT message, WPARAM wparam, LPARAM lparam);
    void Draw();
    void Recalc();
    RECT *GetRect(RECT *rect);
    bool IsActive() { return m_bActive != FALSE; }
    void SetResponseHandler(DialogResponseProc proc) { m_pResponseProc = proc; }

private:
    static void OnEvent(UINT event, int id, CGuiControl *control, void *context);
    int GetTextWidth(const char *text);
    int GetFontHeight();
    const char *CopyColumn(const char *text, char *output, int limit);
    const char *CopyLine(const char *text, char *output, int limit);
    void PopulateList(const char *text, SIZE *size);
    void PopulateTable(const char *text, SIZE *size, BOOL header);
};

extern CDialog *pDialog;
