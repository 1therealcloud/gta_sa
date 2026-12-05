#include "chatwindow.h"
#include "cmdwindow.h"
#include "fontrender.h"
#include "dxutgui.h"
#include "gui.h"
#include "guibase.h"
#include "../../Text/messages.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

CChatWindow *pChatWindow;

CChatWindow::CChatWindow(CFonts *fonts, const char *logPath)
{
    m_pFontRenderer = fonts;
    m_nMode = g_guiSettings.chatMode;
    memset(m_entry, 0, sizeof(m_entry));
    m_textColor = 0xffffffff;
    m_infoColor = 0xff88aa62;
    m_debugColor = 0xffa9c4e4;
    m_nPageSize = g_guiSettings.pageSize;
    m_bTimestamps = g_guiSettings.timestamps != FALSE;
    m_bDoesLogExist = FALSE;
    m_szLogPath[0] = 0;
    m_nWindowBottom = 0;
    if (logPath && *logPath)
    {
        strncpy_s(m_szLogPath, logPath, _TRUNCATE);
        FILE *file = nullptr;
        fopen_s(&file, m_szLogPath, "w");
        if (file)
        {
            m_bDoesLogExist = TRUE;
            fclose(file);
        }
    }
    m_pGameUi = nullptr;
    m_pScrollbar = nullptr;
    RecalcFontSize();
}

CChatWindow::~CChatWindow()
{
}

void CChatWindow::ResetDialogControls(CDXUTDialog *dialog)
{
    m_pGameUi = dialog;
    if (!dialog)
        return;
    m_pScrollbar = new CDXUTScrollBar(dialog);
    dialog->AddControl(m_pScrollbar);
    m_pScrollbar->SetVisible(true);
    m_pScrollbar->SetEnabled(true);
    UpdateScrollbar();
}

void CChatWindow::SwitchMode()
{
    // samp cycles full -> light -> off -> full
    if (m_nMode == CHAT_WINDOW_MODE_OFF)
        m_nMode = CHAT_WINDOW_MODE_FULL;
    else if (m_nMode == CHAT_WINDOW_MODE_LIGHT)
        m_nMode = CHAT_WINDOW_MODE_OFF;
    else
        m_nMode = CHAT_WINDOW_MODE_LIGHT;
    g_guiSettings.chatMode = m_nMode;
}

void CChatWindow::RecalcFontSize()
{
    RECT rect = {0, 0, 0, 0};
    m_pFontRenderer->m_pFont->DrawTextA(false, "Y", -1, &rect, DT_CALCRECT | DT_SINGLELINE, 0xff000000);
    m_nCharHeight = rect.bottom - rect.top;
    m_pFontRenderer->m_pFont->DrawTextA(false, "[19:58:34]", -1, &rect, DT_CALCRECT | DT_SINGLELINE, 0xff000000);
    m_nTimestampWidth = rect.right - rect.left;
}

void CChatWindow::UpdateScrollbar()
{
    if (!m_pScrollbar)
        return;
    m_pScrollbar->SetLocation(10, 40);
    m_pScrollbar->SetSize(20, (m_nCharHeight + 1) * m_nPageSize - 60);
    m_pScrollbar->SetTrackRange(1, MAX_MESSAGES);
    m_pScrollbar->SetPageSize(m_nPageSize);
    m_pScrollbar->SetTrackPos(MAX_MESSAGES - m_nPageSize);
}

void CChatWindow::SetPageSize(int size)
{
    // samp accepts 10-100, /pagesize itself keeps it within 10-20
    if (size >= 10 && size <= 100)
    {
        m_nPageSize = size;
        g_guiSettings.pageSize = size;
        UpdateScrollbar();
    }
}

void CChatWindow::PageUp()
{
    if (m_nMode && m_pScrollbar && !GuiIsMenuVisible() && !(pCmdWindow && pCmdWindow->IsImeActive()))
    {
        int pos = m_pScrollbar->GetTrackPos() - m_nPageSize;
        if (pos < 1)
            pos = 1;
        m_pScrollbar->SetTrackPos(pos);
    }
}

void CChatWindow::PageDown()
{
    if (m_nMode && m_pScrollbar && !GuiIsMenuVisible() && !(pCmdWindow && pCmdWindow->IsImeActive()))
    {
        int pos = m_pScrollbar->GetTrackPos();
        if (pos == 1)
            pos = m_nPageSize;
        else
            pos += m_nPageSize;
        if (pos > MAX_MESSAGES)
            pos = MAX_MESSAGES;
        m_pScrollbar->SetTrackPos(pos);
    }
}

void CChatWindow::ScrollToBottom()
{
    // samp sets 90, the bottom only for the default page size of 10
    if (m_pScrollbar)
        m_pScrollbar->SetTrackPos(MAX_MESSAGES - m_nPageSize);
}

void CChatWindow::Scroll(int delta)
{
    if (m_nMode && m_pScrollbar)
    {
        UINT lines = 3;
        SystemParametersInfoA(SPI_GETWHEELSCROLLLINES, 0, &lines, 0);
        m_pScrollbar->Scroll(-(int)(lines * delta));
    }
}

void CChatWindow::FilterOutInvalidChars(char *text)
{
    for (; *text; ++text)
        if (*text > 0 && *text < ' ')
            *text = ' ';
}

void CChatWindow::PushBack()
{
    memmove(m_entry, m_entry + 1, sizeof(ChatEntry) * (MAX_MESSAGES - 1));
    memset(&m_entry[MAX_MESSAGES - 1], 0, sizeof(ChatEntry));
}

void CChatWindow::Log(int type, const char *text, const char *prefix)
{
    if (!m_bDoesLogExist)
        return;
    FILE *file = nullptr;
    fopen_s(&file, m_szLogPath, "a");
    if (!file)
        return;
    char stamp[32] = {0};
    time_t now = time(nullptr);
    tm info;
    if (localtime_s(&info, &now) == 0)
        strftime(stamp, sizeof(stamp), "[%H:%M:%S]", &info);
    if (type == ENTRY_TYPE_CHAT)
        fprintf(file, "%s <%s> %s\r\n", stamp, prefix ? prefix : "", text);
    else
        fprintf(file, "%s %s\r\n", stamp, text);
    fclose(file);
}

void CChatWindow::AddEntry(int type, const char *text, const char *prefix, DWORD color, DWORD prefixColor)
{
    // samp pushes before the prefix check, a long prefix leaves an empty line
    PushBack();
    if (prefix && strlen(prefix) > 24)
        return;
    ChatEntry *entry = &m_entry[MAX_MESSAGES - 1];
    entry->type = type;
    entry->textColor = color;
    entry->prefixColor = prefixColor;
    entry->timestamp = time(nullptr);
    if (prefix)
    {
        strncpy_s(entry->prefix, prefix, sizeof(entry->prefix) - 2);
        strncat_s(entry->prefix, ":", _TRUNCATE);
    }
    else
        entry->prefix[0] = 0;
    Log(type, text, prefix);
    // long chat lines wrap onto a second entry at a word boundary
    if (type == ENTRY_TYPE_CHAT && strlen(text) > MAX_LINE_LENGTH)
    {
        int split = MAX_LINE_LENGTH;
        while (text[split] != ' ' && split)
            --split;
        int skip = 1;
        if (MAX_LINE_LENGTH - split > 12)
        {
            split = MAX_LINE_LENGTH;
            skip = 0;
        }
        strncpy_s(entry->text, text, split);
        PushBack();
        entry->type = type;
        entry->textColor = color;
        entry->prefixColor = prefixColor;
        entry->prefix[0] = 0;
        strncpy_s(entry->text, text + split + skip, _TRUNCATE);
    }
    else
        strncpy_s(entry->text, text, _TRUNCATE);
}

void CChatWindow::AddChatMessage(const char *prefix, DWORD prefixColor, const char *text)
{
    char buffer[MAX_MESSAGE_LENGTH + 1];
    strncpy_s(buffer, text, _TRUNCATE);
    FilterOutInvalidChars(buffer);
    AddEntry(ENTRY_TYPE_CHAT, buffer, prefix, m_textColor, prefixColor);
}

void CChatWindow::AddClientMessage(DWORD color, const char *text)
{
    if (strlen(text) > MAX_MESSAGE_LENGTH)
        return;
    char buffer[512];
    strncpy_s(buffer, text, _TRUNCATE);
    ChatPrepareMessage(buffer, 255);
    FilterOutInvalidChars(buffer);
    AddEntry(ENTRY_TYPE_INFO, buffer, nullptr, (color >> 8) | 0xff000000, 0);
}

void CChatWindow::AddInfoMessage(const char *format, ...)
{
    char text[512];
    va_list args;
    va_start(args, format);
    vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    FilterOutInvalidChars(text);
    AddEntry(ENTRY_TYPE_INFO, text, nullptr, m_infoColor, 0);
}

void CChatWindow::AddDebugMessage(const char *format, ...)
{
    char text[512];
    va_list args;
    va_start(args, format);
    vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    FilterOutInvalidChars(text);
    AddEntry(ENTRY_TYPE_DEBUG, text, nullptr, m_debugColor, 0);
}

void CChatWindow::RenderEntry(const char *text, RECT rect, DWORD color)
{
    CGuiFont *shadow = m_pFontRenderer->m_pShadow;
    CGuiFont *font = m_pFontRenderer->m_pFont;
    const DWORD format = DT_NOCLIP | DT_SINGLELINE;
    if (m_nMode == CHAT_WINDOW_MODE_FULL)
    {
        char plain[512] = {0};
        strncpy_s(plain, text, _TRUNCATE);
        ChatStripColorTags(plain);
        int length = (int)strlen(plain);
        // black outline from the plain text, two pixels wide above 1280
        static const POINT thin[] = {{0, -1}, {0, 1}, {-1, 0}, {1, 0}};
        static const POINT thick[] = {{0, -2}, {-1, -1}, {1, -1}, {0, 2}, {-1, 1}, {1, 1}, {-2, 0}, {2, 0}};
        const POINT *offsets = thin;
        int count = 4;
        if (GuiScreenWidth() > 1280)
        {
            offsets = thick;
            count = 8;
        }
        for (int i = 0; i < count; i++)
        {
            RECT moved = rect;
            OffsetRect(&moved, offsets[i].x, offsets[i].y);
            shadow->DrawTextA(true, plain, length, &moved, format, 0xff000000);
        }
    }
    font->DrawTextA(true, text, (int)strlen(text), &rect, format, color | 0xff000000);
}

void CChatWindow::Render()
{
    RECT rect = {45, 10, 550, 110}, measure;
    char stamp[65];
    if (m_pScrollbar->GetTrackPos() < 1)
        m_pScrollbar->SetTrackPos(1);
    int pos = m_pScrollbar->GetTrackPos();
    if (pos < 1)
        pos = 1;
    for (unsigned int line = 0; line < m_nPageSize && pos < MAX_MESSAGES; ++line, ++pos)
    {
        ChatEntry &entry = m_entry[pos];
        stamp[0] = 0;
        if (m_bTimestamps)
        {
            tm info;
            if (localtime_s(&info, &entry.timestamp) == 0)
                strftime(stamp, sizeof(stamp), "[%H:%M:%S]", &info);
        }
        switch (entry.type)
        {
        case ENTRY_TYPE_CHAT:
            if (m_bTimestamps && stamp[0] && entry.prefix[0])
            {
                RenderEntry(stamp, rect, entry.textColor);
                rect.left = m_nTimestampWidth + 50;
            }
            if (entry.prefix[0])
            {
                measure = rect;
                m_pFontRenderer->m_pFont->DrawTextA(false, entry.prefix, -1, &measure, DT_CALCRECT, 0xff000000);
                RenderEntry(entry.prefix, rect, entry.prefixColor);
                rect.left += measure.right - measure.left + 5;
            }
            RenderEntry(entry.text, rect, entry.textColor);
            break;
        case ENTRY_TYPE_INFO:
        case ENTRY_TYPE_DEBUG:
            if (m_bTimestamps && stamp[0])
            {
                RenderEntry(stamp, rect, entry.textColor);
                rect.left = m_nTimestampWidth + 50;
            }
            RenderEntry(entry.text, rect, entry.textColor);
            break;
        }
        rect.top += m_nCharHeight + 1;
        rect.bottom = rect.top + m_nCharHeight + 1;
        rect.left = 45;
    }
    m_nWindowBottom = rect.bottom;
}

void CChatWindow::Draw()
{
    if (!m_pScrollbar)
        return;
    bool inputOpen = pCmdWindow && pCmdWindow->m_bEnabled;
    if (!m_nMode || (m_pScrollbar->GetTrackPos() == MAX_MESSAGES - (int)m_nPageSize && !inputOpen))
        m_pScrollbar->SetVisible(false);
    else
        m_pScrollbar->SetVisible(true);
    // samp's direct mode, no render to surface cache
    if (m_nMode)
        Render();
}

int ChatPrepareMessage(char *text, int maximumLength)
{
    // expands ~k~ key tokens with the game's own routine
    if (!text || strlen(text) >= 400 || !strstr(text, "~k~"))
        return 0;
    char buffer[2049];
    strncpy_s(buffer, text, _TRUNCATE);
    CMessages::InsertPlayerControlKeysInString(buffer);
    int length = (int)strlen(buffer);
    if (length > maximumLength)
        return 0;
    memcpy(text, buffer, length + 1);
    return length;
}
