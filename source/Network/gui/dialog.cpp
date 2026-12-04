#include "dialog.h"
#include "cmdwindow.h"
#include "fontrender.h"
#include "guibase.h"
#include "scoreboard.h"

#include <stdlib.h>
#include <string.h>

CDialog *pDialog;

static CGuiFont *DialogFont()
{
    return pDefaultFont->m_pSmallFont;
}

CDialog::CDialog()
{
    m_nX = m_nY = 0;
    m_nWidth = 600;
    m_nHeight = 300;
    m_nButtonWidth = 100;
    m_nButtonHeight = 30;
    m_nCaptionHeight = 0;
    m_bActive = FALSE;
    m_nType = m_nId = 0;
    m_szText = nullptr;
    m_nTextWidth = m_nTextHeight = 0;
    m_szTitle[0] = 0;
    m_bServerSide = FALSE;
    m_nColumnCount = 0;
    memset(m_szColumnTitles, 0, sizeof(m_szColumnTitles));
    memset(m_nColumnWidths, 0, sizeof(m_nColumnWidths));
    m_pResponseProc = nullptr;
    m_pButton1 = new CGuiButton;
    m_pButton2 = new CGuiButton;
    m_pList = new CGuiListBox;
    m_pInput = new CGuiEditBox;
    m_pInput->m_nMaxLength = 128;
}

CDialog::~CDialog()
{
    free(m_szText);
    delete m_pButton1;
    delete m_pButton2;
    delete m_pList;
    delete m_pInput;
}

RECT *CDialog::GetRect(RECT *rect)
{
    rect->left = m_nX;
    rect->top = m_nY;
    rect->right = m_nX + m_nWidth;
    rect->bottom = m_nY + m_nHeight;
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
    m_pList->m_nColumnCount = 0;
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
        m_szColumnTitles[columns][0] = 0;
        if (header)
        {
            strcpy_s(m_szColumnTitles[columns], cell);
            int w = GetTextWidth(cell);
            if (w > widths[columns])
                widths[columns] = w;
        }
        ++columns;
    } while (column && columns < 4);
    m_nColumnCount = columns;
    m_pList->m_nColumnCount = columns - 1;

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
                    m_pList->SetSubItemText(row, col - 1, cell);
                ++col;
            } while (column && col < m_nColumnCount);
            ++row;
        }
        if (cursor && *cursor == '\n')
            ++cursor;
    }
    for (int i = 0; i < 4; i++)
    {
        m_pList->m_nColumnWidths[i] = widths[i] + 20;
        m_nColumnWidths[i] = widths[i] + 20;
    }
    size->cx = widths[0] + widths[1] + widths[2] + widths[3] + 80;
    size->cy = total;
}

void CDialog::Recalc()
{
    if (m_nWidth < m_nButtonWidth * 2 + 30)
        m_nWidth = m_nButtonWidth * 2 + 30;
    m_nX = GuiScreenWidth() / 2 - m_nWidth / 2;
    m_nY = GuiScreenHeight() / 2 - m_nHeight / 2;

    // child coordinates are relative to the client area under the caption
    int content = m_nHeight - m_nCaptionHeight;
    m_pButton1->SetSize(m_nButtonWidth, m_nButtonHeight);
    m_pButton2->SetSize(m_nButtonWidth, m_nButtonHeight);
    if (m_pButton2->GetVisible())
    {
        m_pButton1->SetLocation(m_nWidth / 2 - m_nButtonWidth - 10, content - m_nButtonHeight - 5);
        m_pButton2->SetLocation(m_nWidth / 2 + 10, content - m_nButtonHeight - 5);
    }
    else
        m_pButton1->SetLocation(m_nWidth / 2 - m_nButtonWidth / 2, content - m_nButtonHeight - 5);

    int editHeight = (int)(DialogFont()->GetHeight() * 1.5f) + 14;
    m_pInput->SetSize(m_nWidth - 10, editHeight);
    m_pInput->SetLocation(5, content - editHeight - m_nButtonHeight - 15);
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
    strncpy_s(m_szTitle, title ? title : "", _TRUNCATE);
    free(m_szText);
    size_t len = strlen(text ? text : "");
    m_szText = (char *)calloc(1, len + 64);
    if (!m_szText)
        return;
    memcpy(m_szText, text ? text : "", len + 1);

    SIZE measured = DialogFont()->MeasureText(m_szText);
    m_nTextWidth = measured.cx;
    m_nTextHeight = measured.cy;
    m_nCaptionHeight = pDefaultFont->m_pFont->GetHeight() + 4;
    m_nButtonHeight = DialogFont()->GetHeight() + 12;

    m_pButton1->m_text = button1 ? button1 : "";
    m_pButton2->m_text = button2 ? button2 : "";
    m_pButton2->SetVisible(button2 && *button2);
    m_pInput->m_bFocus = false;
    m_nColumnCount = 0;

    SIZE size = {0, 0};
    switch (type)
    {
    case DIALOG_STYLE_MSGBOX:
        m_nWidth = m_nTextWidth + 40;
        m_nHeight = m_nCaptionHeight + m_nTextHeight + m_nButtonHeight + 25;
        m_pInput->SetVisible(false);
        m_pList->SetVisible(false);
        break;
    case DIALOG_STYLE_INPUT:
    case DIALOG_STYLE_PASSWORD:
    {
        m_nWidth = m_nTextWidth + 40;
        int editHeight = (int)(DialogFont()->GetHeight() * 1.5f) + 14;
        m_nHeight = editHeight + m_nTextHeight + m_nButtonHeight + m_nCaptionHeight + 35;
        m_pInput->SetVisible(true);
        m_pInput->SetPasswordMode(type == DIALOG_STYLE_PASSWORD);
        m_pInput->SetText("");
        m_pInput->m_bFocus = true;
        m_pList->SetVisible(false);
        break;
    }
    case DIALOG_STYLE_LIST:
    case DIALOG_STYLE_TABLIST:
    case DIALOG_STYLE_TABLIST_HEADERS:
    {
        int headerHeight = 0;
        if (type == DIALOG_STYLE_LIST)
            PopulateList(m_szText, &size);
        else
        {
            PopulateTable(m_szText, &size, type == DIALOG_STYLE_TABLIST_HEADERS);
            if (type == DIALOG_STYLE_TABLIST_HEADERS)
                headerHeight = GetFontHeight() + 4;
        }
        m_nWidth = size.cx + 40;
        if (m_nWidth < 400)
        {
            // spread the leftover width over the columns
            if (type != DIALOG_STYLE_LIST && m_pList->m_nColumnCount > 0)
            {
                int extra = (360 - size.cx) / (m_pList->m_nColumnCount + 1);
                for (int i = 0; i <= m_pList->m_nColumnCount; i++)
                {
                    m_pList->m_nColumnWidths[i] += extra;
                    m_nColumnWidths[i] += extra;
                }
            }
            m_nWidth = 400;
        }
        if (m_nWidth > 800)
            m_nWidth = 800;
        int listHeight = size.cy + m_pList->m_nBorder * 2;
        if (listHeight < 200)
            listHeight = 200;
        else if (listHeight > 400)
            listHeight = 400;
        m_nHeight = m_nCaptionHeight + m_nButtonHeight + listHeight + headerHeight + 15;
        m_pList->SetLocation(5, 5 + headerHeight);
        m_pList->SetSize(m_nWidth - 10, listHeight);
        m_pList->SetVisible(true);
        m_pInput->SetVisible(false);
        break;
    }
    }

    Recalc();
    m_bActive = TRUE;
    GuiSetCursorMode(2, FALSE);
}

void CDialog::Hide()
{
    GuiSetCursorMode(0, FALSE);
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
    else if (item >= 0 && item < (int)m_pList->m_items.size())
        input = m_pList->m_items[item].text[0].c_str();
    m_pResponseProc((WORD)m_nId, (BYTE)response, (WORD)item, input);
}

BOOL CDialog::MsgProc(UINT message, WPARAM wparam, LPARAM lparam)
{
    if (!m_bActive || (pCmdWindow && pCmdWindow->IsActive()))
        return FALSE;
    switch (message)
    {
    case WM_CHAR:
        if (m_pInput->GetVisible() && wparam != VK_RETURN && wparam != VK_ESCAPE && wparam != VK_TAB)
            m_pInput->OnChar((unsigned char)wparam);
        return TRUE;
    case WM_KEYDOWN:
        if (wparam == VK_RETURN)
            Close(1);
        else if (wparam == VK_ESCAPE)
            Close(0);
        else if (m_pList->GetVisible())
            m_pList->OnKeyDown((UINT)wparam, DialogFont());
        else if (m_pInput->GetVisible())
            m_pInput->OnKeyDown((UINT)wparam);
        return TRUE;
    case WM_KEYUP:
        return TRUE;
    }
    return FALSE;
}

void CDialog::Draw()
{
    if (!m_bActive || (pCmdWindow && pCmdWindow->IsActive()) || (pScoreBoard && pScoreBoard->m_bToggle))
        return;
    GuiSetCursorMode(2, FALSE);

    CGuiFont *font = DialogFont();
    GuiDrawRect((float)m_nX, (float)m_nY, (float)m_nWidth, (float)m_nHeight, 0xdc000000);
    GuiDrawRect((float)m_nX, (float)m_nY, (float)m_nWidth, (float)m_nCaptionHeight, 0xff141414);
    RECT caption = {m_nX + 10, m_nY, m_nX + m_nWidth, m_nY + m_nCaptionHeight};
    pDefaultFont->m_pFont->DrawTextRect(m_szTitle, caption, 0xffa9c4e4, GUI_DT_VCENTER, false);

    int ox = m_nX, oy = m_nY + m_nCaptionHeight;
    if (m_nType == DIALOG_STYLE_MSGBOX || m_nType == DIALOG_STYLE_INPUT || m_nType == DIALOG_STYLE_PASSWORD)
    {
        RECT text = {ox + 20, oy + 5, ox + m_nWidth, oy + m_nHeight};
        font->DrawTextRect(m_szText, text, 0xffa9c4e4, 0, true);
    }
    if (m_nType == DIALOG_STYLE_TABLIST_HEADERS)
    {
        float x = (float)(ox + 5 + m_pList->m_nBorder + 4);
        for (int i = 0; i < m_nColumnCount; i++)
        {
            font->DrawText(m_szColumnTitles[i], x, (float)oy + 3, 0xffa9c4e4);
            x += m_nColumnWidths[i];
        }
    }

    m_pList->Update(ox, oy, font);
    m_pList->Draw(font, ox, oy);
    m_pInput->Draw(font, ox, oy);
    m_pButton1->Draw(font, ox, oy);
    m_pButton2->Draw(font, ox, oy);

    if (m_pList->m_bDoubleClicked || m_pButton1->Update(ox, oy))
        Close(1);
    else if (m_pButton2->Update(ox, oy))
        Close(0);
}
