#pragma once

#include <windows.h>

class CDXUTDialog;
class CDXUTListBoxDL;
class CDXUTIMEEditBox;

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

// samp's server dialog on the shared server CDXUTDialog: caption, text, ime input or list, two buttons
class CDialog
{
public:
    int m_nX, m_nY, m_nWidth, m_nHeight, m_nButtonWidth, m_nButtonHeight;
    CDXUTDialog *m_pDialog;
    CDXUTListBoxDL *m_pList;
    CDXUTIMEEditBox *m_pInput;
    BOOL m_bActive;
    int m_nType, m_nId;
    char *m_szText;
    int m_nTextWidth, m_nTextHeight;
    char m_szTitle[65];
    BOOL m_bServerSide;
    int m_nColumnCount;
    char m_szColumnTitles[4][129];
    int m_nColumnWidths[4];
    DialogResponseProc m_pResponseProc;

    CDialog();
    ~CDialog();

    void ResetDialogControls(CDXUTDialog *dialog);
    void Show(int id, int type, const char *title, const char *text, const char *button1, const char *button2,
              BOOL serverSide);
    void Hide();
    // samp's response: 1 for the first button, 0 for the second or escape
    void Close(char response);
    // the server dialog's part of samp's wndproc, true when consumed
    BOOL MsgProc(UINT message, WPARAM wparam, LPARAM lparam);
    // an ime composition runs in the input
    bool IsInputHidden();
    void Draw();
    void Recalc();
    RECT *GetRect(RECT *rect);
    bool IsActive() { return m_bActive != FALSE; }
    void SetResponseHandler(DialogResponseProc proc) { m_pResponseProc = proc; }

private:
    int GetTextWidth(const char *text);
    int GetFontHeight();
    const char *CopyColumn(const char *text, char *output, int limit);
    const char *CopyLine(const char *text, char *output, int limit);
    BOOL PopulateList(const char *text, SIZE *size);
    int PopulateTable(const char *text, SIZE *size, BOOL header);
};

extern CDialog *pDialog;
