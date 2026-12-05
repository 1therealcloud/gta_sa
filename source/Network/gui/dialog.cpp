#include "dialog.h"
#include "cmdwindow.h"
#include "fontrender.h"
#include "guidialog.h"
#include "scoreboard.h"

#include <stdlib.h>
#include <string.h>

CDialog *pDialog;

enum
{
    ID_TEXT = 10,
    ID_LIST,
    ID_INPUT,
    ID_BUTTON1 = 20,
    ID_BUTTON2
};

static CGuiFont *DialogFont()
{
    return pDefaultFont->m_pSmallFont;
}

CDialog::CDialog()
{
    m_nButtonWidth = 100;
    m_nButtonHeight = 30;
    m_bActive = FALSE;
    m_nType = m_nId = 0;
    m_szText = nullptr;
    m_bServerSide = FALSE;
    m_pResponseProc = nullptr;

    m_pDialog = new CGuiDialog;
    m_pDialog->EnableCaption(true);
    m_pDialog->SetModal(true);
    m_pDialog->SetFont(GUI_FONT_SMALL);
    m_pDialog->SetCaptionFont(GUI_FONT_MAIN);
    m_pDialog->SetCallback(OnEvent, this);
    m_pDialog->SetVisible(false);
    m_pText = m_pDialog->AddStatic(ID_TEXT, "", 0, 0, 0, 0);
    m_pText->SetTextColor(0xffa9c4e4);
    m_pText->m_bShadow = true;
    m_pList = m_pDialog->AddListBox(ID_LIST, 0, 0, 0, 0);
    m_pInput = m_pDialog->AddEditBox(ID_INPUT, "", 0, 0, 0, 0);
    m_pInput->SetMaxLength(128);
    m_pButton1 = m_pDialog->AddButton(ID_BUTTON1, "", 0, 0, 0, 0);
    m_pButton2 = m_pDialog->AddButton(ID_BUTTON2, "", 0, 0, 0, 0);
}

CDialog::~CDialog()
{
    free(m_szText);
    delete m_pDialog;
}

void CDialog::OnEvent(UINT event, int id, CGuiControl *control, void *context)
{
    CDialog *self = (CDialog *)context;
    switch (event)
    {
    case GUI_EVENT_BUTTON_CLICKED:
        self->Close(id == ID_BUTTON1 ? 1 : 0);
        break;
    case GUI_EVENT_LISTBOX_ITEM_DBLCLK:
    case GUI_EVENT_EDITBOX_STRING:
        self->Close(1);
        break;
    }
}

RECT *CDialog::GetRect(RECT *rect)
{
    m_pDialog->GetRect(rect);
    return rect;
}

int CDialog::GetTextWidth(const char *text)
{
    if (!text || !*text)
        return -1;
    return DialogFont()->MeasureText(text).cx;
}

int CDialog::GetFontHeight()
{
    return DialogFont()->GetHeight();
}

const char *CDialog::CopyColumn(const char *text, char *output, int limit)
{
    while (*text == '\t')
        ++text;
    int n = 0;
    while (*text && n < limit && *text != '\n' && *text != '\t')
        output[n++] = *text++;
    output[n] = 0;
    if (!*text || *text == '\n')
        return nullptr;
    return text;
}

const char *CDialog::CopyLine(const char *text, char *output, int limit)
{
    int n = 0;
    while (*text && n < limit && *text != '\n')
        output[n++] = *text++;
    output[n] = 0;
    return *text ? text : nullptr;
}

void CDialog::PopulateList(const char *text, SIZE *size)
{
    m_pList->RemoveAllItems();
    m_pList->SetColumns(1);
    m_pList->ShowHeader(false);
    int widest = 0, total = 0;
    while (text && *text)
    {
        char line[256];
        text = CopyLine(text, line, sizeof(line) - 1);
        if (line[0])
        {
            int w = GetTextWidth(line);
            if (w > widest)
                widest = w;
            total += GetFontHeight();
            m_pList->AddItem(line);
        }
        if (text && *text == '\n')
            ++text;
    }
    size->cx = widest + 20;
    size->cy = total;
}

void CDialog::PopulateTable(const char *text, SIZE *size, BOOL header)
{
    m_pList->RemoveAllItems();
    int widths[4] = {0, 0, 0, 0};
    char line[256], cell[129];
    int total = 0;

    const char *cursor = text;
    const char *next = CopyLine(text, line, sizeof(line) - 1);
    if (header)
        cursor = next ? next + 1 : nullptr;

    // first line decides the column count
    int columns = 0;
    const char *column = line;
    do
    {
        column = CopyColumn(column, cell, 128);
        m_pList->SetColumnTitle(columns, header ? cell : "");
        if (header)
        {
            int w = GetTextWidth(cell);
            if (w > widths[columns])
                widths[columns] = w;
        }
        ++columns;
    } while (column && columns < 4);
    m_pList->SetColumns(columns);
    m_pList->ShowHeader(header != FALSE);

    int row = 0;
    while (cursor && *cursor)
    {
        cursor = CopyLine(cursor, line, sizeof(line) - 1);
        if (line[0])
        {
            int col = 0;
            column = line;
            do
            {
                column = CopyColumn(column, cell, 128);
                int w = GetTextWidth(cell);
                if (w > widths[col])
                    widths[col] = w;
                if (col == 0)
                {
                    m_pList->AddItem(cell);
                    total += GetFontHeight();
                }
                else
                    m_pList->SetItemText(row, col, cell);
                ++col;
            } while (column && col < columns);
            ++row;
        }
        if (cursor && *cursor == '\n')
            ++cursor;
    }
    for (int i = 0; i < 4; i++)
        m_pList->SetColumnWidth(i, widths[i] + 20);
    size->cx = widths[0] + widths[1] + widths[2] + widths[3] + 80;
    size->cy = total;
}

void CDialog::Recalc()
{
    int width = m_pDialog->GetWidth();
    if (width < m_nButtonWidth * 2 + 30)
        width = m_nButtonWidth * 2 + 30;
    m_pDialog->SetSize(width, m_pDialog->GetHeight());
    m_pDialog->CenterOnScreen();

    // child coordinates are relative to the client area under the caption
    int content = m_pDialog->ClientHeight();
    m_pButton1->SetSize(m_nButtonWidth, m_nButtonHeight);
    m_pButton2->SetSize(m_nButtonWidth, m_nButtonHeight);
    if (m_pButton2->GetVisible())
    {
        m_pButton1->SetLocation(width / 2 - m_nButtonWidth - 10, content - m_nButtonHeight - 5);
        m_pButton2->SetLocation(width / 2 + 10, content - m_nButtonHeight - 5);
    }
    else
        m_pButton1->SetLocation(width / 2 - m_nButtonWidth / 2, content - m_nButtonHeight - 5);

    int editHeight = (int)(DialogFont()->GetHeight() * 1.5f) + 14;
    m_pInput->SetSize(width - 10, editHeight);
    m_pInput->SetLocation(5, content - editHeight - m_nButtonHeight - 15);
    m_pText->SetLocation(20, 5);
    m_pText->SetSize(width - 20, content - 5);
}

void CDialog::Show(int id, int type, const char *title, const char *text, const char *button1, const char *button2,
                   BOOL serverSide)
{
    if (id < 0)
    {
        if (m_bActive)
            Hide();
        return;
    }
    if (pCmdWindow && pCmdWindow->IsActive())
        pCmdWindow->Close();

    m_nId = id;
    m_nType = type;
    m_bServerSide = serverSide;
    m_pDialog->SetCaptionText(title);
    free(m_szText);
    size_t len = strlen(text ? text : "");
    m_szText = (char *)calloc(1, len + 64);
    if (!m_szText)
        return;
    memcpy(m_szText, text ? text : "", len + 1);

    SIZE measured = DialogFont()->MeasureText(m_szText);
    int captionHeight = pDefaultFont->m_pFont->GetHeight() + 4;
    m_pDialog->SetCaptionHeight(captionHeight);
    m_nButtonHeight = DialogFont()->GetHeight() + 12;

    m_pButton1->SetText(button1);
    m_pButton2->SetText(button2);
    m_pButton2->SetVisible(button2 && *button2);
    m_pText->SetText(m_szText);
    m_pDialog->ClearFocus();

    int width = 0, height = 0;
    SIZE size = {0, 0};
    switch (type)
    {
    case DIALOG_STYLE_MSGBOX:
        width = measured.cx + 40;
        height = captionHeight + measured.cy + m_nButtonHeight + 25;
        m_pText->SetVisible(true);
        m_pInput->SetVisible(false);
        m_pList->SetVisible(false);
        break;
    case DIALOG_STYLE_INPUT:
    case DIALOG_STYLE_PASSWORD:
    {
        width = measured.cx + 40;
        int editHeight = (int)(DialogFont()->GetHeight() * 1.5f) + 14;
        height = editHeight + measured.cy + m_nButtonHeight + captionHeight + 35;
        m_pText->SetVisible(true);
        m_pInput->SetVisible(true);
        m_pInput->SetPasswordMode(type == DIALOG_STYLE_PASSWORD);
        m_pInput->SetText("");
        m_pList->SetVisible(false);
        m_pDialog->RequestFocus(m_pInput);
        break;
    }
    case DIALOG_STYLE_LIST:
    case DIALOG_STYLE_TABLIST:
    case DIALOG_STYLE_TABLIST_HEADERS:
    {
        if (type == DIALOG_STYLE_LIST)
            PopulateList(m_szText, &size);
        else
            PopulateTable(m_szText, &size, type == DIALOG_STYLE_TABLIST_HEADERS);
        int headerHeight = m_pList->GetHeaderHeight();
        width = size.cx + 40;
        if (width < 400)
        {
            // spread the leftover width over the columns
            int columns = m_pList->GetColumns();
            if (type != DIALOG_STYLE_LIST && columns > 1)
            {
                int extra = (360 - size.cx) / columns;
                for (int i = 0; i < columns; i++)
                    m_pList->SetColumnWidth(i, m_pList->GetColumnWidth(i) + extra);
            }
            width = 400;
        }
        if (width > 800)
            width = 800;
        int listHeight = size.cy + m_pList->m_nBorder * 2;
        if (listHeight < 200)
            listHeight = 200;
        else if (listHeight > 400)
            listHeight = 400;
        height = captionHeight + m_nButtonHeight + listHeight + headerHeight + 15;
        m_pList->SetLocation(5, 5);
        m_pList->SetSize(width - 10, listHeight + headerHeight);
        m_pList->SelectItem(0);
        m_pList->SetVisible(true);
        m_pText->SetVisible(false);
        m_pInput->SetVisible(false);
        m_pDialog->RequestFocus(m_pList);
        break;
    }
    }

    m_pDialog->SetSize(width, height);
    Recalc();
    m_pDialog->SetVisible(true);
    m_pDialog->BringToFront();
    m_bActive = TRUE;
}

void CDialog::Hide()
{
    GuiSetCursorMode(0, FALSE);
    m_pDialog->SetVisible(false);
    m_bActive = FALSE;
}

void CDialog::Close(char response)
{
    Hide();
    if (!m_bServerSide || !m_pResponseProc)
        return;
    int item = -1;
    if (m_nType == DIALOG_STYLE_LIST || m_nType == DIALOG_STYLE_TABLIST || m_nType == DIALOG_STYLE_TABLIST_HEADERS)
        item = m_pList->GetSelectedIndex();
    const char *input = "";
    if (m_nType == DIALOG_STYLE_INPUT || m_nType == DIALOG_STYLE_PASSWORD)
        input = m_pInput->GetText();
    else if (CGuiListBox::Item *entry = m_pList->GetItem(item))
        input = entry->text[0].c_str();
    m_pResponseProc((WORD)m_nId, (BYTE)response, (WORD)item, input);
}

// samp's server dxut dialog MsgProc, the window procedure checks it is up and acts on the result.
// the focused input box (samp's edit box) takes every character, every key press but escape, tab and
// insert, and enter's release (event 19 closes with 1); the list only its arrows and paging keys
BOOL CDialog::MsgProc(UINT message, WPARAM wparam, LPARAM lparam)
{
    if (!m_bActive)
        return FALSE;
    bool inputFocused = m_pInput->GetVisible() && m_pDialog->GetFocus() == m_pInput;
    switch (message)
    {
    case WM_KEYUP:
        if (inputFocused && wparam == VK_RETURN)
        {
            Close(1);
            return TRUE;
        }
        return FALSE;
    case WM_CHAR:
        if (!inputFocused)
            return FALSE;
        m_pDialog->MsgProc(message, wparam, lparam);
        return TRUE;
    case WM_KEYDOWN:
        if (inputFocused)
        {
            switch (wparam)
            {
            case VK_RETURN:
            case VK_UP:
            case VK_DOWN:
                // trapped, enter acts on its release
                return TRUE;
            case VK_ESCAPE:
                return FALSE;
            case VK_TAB:
                // dxut cycles the focus
                return TRUE;
            case VK_INSERT:
                m_pDialog->MsgProc(message, wparam, lparam);
                return FALSE;
            }
            m_pDialog->MsgProc(message, wparam, lparam);
            return TRUE;
        }
        if (m_pDialog->MsgProc(message, wparam, lparam))
            return TRUE;
        // dxut cycles the focus on tab, and on the arrows while a control has it
        if (wparam == VK_TAB)
            return TRUE;
        if (m_pDialog->GetFocus() &&
            (wparam == VK_LEFT || wparam == VK_RIGHT || wparam == VK_UP || wparam == VK_DOWN))
            return TRUE;
        return FALSE;
    }
    return FALSE;
}

void CDialog::Draw()
{
    bool shown = m_bActive && !(pCmdWindow && pCmdWindow->IsActive()) && !(pScoreBoard && pScoreBoard->m_bToggle);
    m_pDialog->SetVisible(shown);
    if (!shown)
        return;
    GuiSetCursorMode(2, FALSE);
    m_pDialog->OnRender();
}
