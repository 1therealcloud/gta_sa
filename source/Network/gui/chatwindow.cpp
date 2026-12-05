#include "chatwindow.h"
#include "cmdwindow.h"
#include "fontrender.h"
#include "guidialog.h"
#include "gui.h"
#include "guibase.h"
#include "../../Text/messages.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

CChatWindow *pChatWindow;

CChatWindow::CChatWindow(CFontRender *fonts, const char *logPath)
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
    // the scroll bar beside the chat, usable while typing
    m_pDialog = new CGuiDialog;
    m_pDialog->m_dwBackColor = 0;
    m_pDialog->SetVisible(false);
    m_pScrollbar = m_pDialog->AddScrollBar(0, 0, 0, 0, 0);
    RecalcFontSize();
    UpdateScrollbar();
}

CChatWindow::~CChatWindow()
{
    delete m_pDialog;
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
    m_nCharHeight = m_pFontRenderer->m_pFont->GetHeight();
    m_nTimestampWidth = m_pFontRenderer->m_pFont->MeasureText("[19:58:34]").cx;
    UpdateScrollbar();
}

void CChatWindow::UpdateScrollbar()
{
    if (!m_pScrollbar)
        return;
    m_pScrollbar->SetLocation(10, 40);
    m_pScrollbar->SetSize(20, (m_nCharHeight + 1) * m_nPageSize - 60);
    m_pDialog->SetSize(40, 40 + (m_nCharHeight + 1) * m_nPageSize);
    m_pScrollbar->SetTrackRange(1, MAX_MESSAGES);
    m_pScrollbar->SetPageSize(m_nPageSize);
    m_pScrollbar->SetTrackPos(MAX_MESSAGES - m_nPageSize);
}

void CChatWindow::SetPageSize(int size)
{
    if (size >= 10 && size <= 20)
    {
        m_nPageSize = size;
        g_guiSettings.pageSize = size;
        UpdateScrollbar();
    }
}

// samp also refuses while its ime composes, there is no ime here so paging works while typing
void CChatWindow::PageUp()
{
    if (m_nMode && !GuiIsMenuVisible())
        m_pScrollbar->Scroll(-(int)m_nPageSize);
}

void CChatWindow::PageDown()
{
    if (m_nMode && !GuiIsMenuVisible())
        m_pScrollbar->Scroll(m_nPageSize);
}

void CChatWindow::ScrollToBottom()
{
    m_pScrollbar->SetTrackPos(MAX_MESSAGES);
}

void CChatWindow::Scroll(int delta)
{
    if (m_nMode)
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
    if (prefix && strlen(prefix) > 24)
        return;
    PushBack();
    ChatEntry *entry = &m_entry[MAX_MESSAGES - 1];
    entry->type = type;
    entry->textColor = color;
    entry->prefixColor = prefixColor;
    entry->timestamp = time(nullptr);
    if (prefix)
    {
        strncpy_s(entry->prefix, prefix, sizeof(entry->prefix) - 2);
        strcat_s(entry->prefix, ":");
    }
    Log(type, text, prefix);

    // long chat lines wrap onto a second entry at a word boundary like samp
    int len = (int)strlen(text);
    if (type == ENTRY_TYPE_CHAT && len > MAX_LINE_LENGTH)
    {
        int split = MAX_LINE_LENGTH;
        while (split && text[split] != ' ')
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
        entry->timestamp = time(nullptr);
        strncpy_s(entry->text, text + split + skip, _TRUNCATE);
    }
    else
        strncpy_s(entry->text, text, MAX_MESSAGE_LENGTH);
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
    CGuiFont *font = m_pFontRenderer->m_pFont;
    if (m_nMode == CHAT_WINDOW_MODE_FULL)
    {
        // samp's black outline: plain text at 1px offsets, 2px wide above 1280 wide
        static const POINT thin[] = {{0, -1}, {0, 1}, {-1, 0}, {1, 0}};
        static const POINT thick[] = {{0, -2}, {-1, -1}, {1, -1}, {0, 2}, {-1, 1}, {1, 1}, {-2, 0}, {2, 0}};
        const POINT *offsets = thin;
        int count = 4;
        if (GuiScreenWidth() > 1280)
            offsets = thick, count = 8;
        char plain[512];
        strncpy_s(plain, text, _TRUNCATE);
        ChatStripColorTags(plain);
        for (int i = 0; i < count; i++)
            font->DrawText(plain, (float)(rect.left + offsets[i].x), (float)(rect.top + offsets[i].y), 0xff000000, false);
    }
    // tags switch to opaque colours like samp's font hook
    font->DrawText(text, (float)rect.left, (float)rect.top, color | 0xff000000, true);
}

void CChatWindow::Render()
{
    RECT rect = {45, 10, 550, 110};
    char stamp[32];
    int pos = m_pScrollbar->GetTrackPos();
    if (pos < 0)
        pos = 0;
    for (unsigned int line = 0; line < m_nPageSize && pos < MAX_MESSAGES; ++line, ++pos)
    {
        ChatEntry &entry = m_entry[pos];
        stamp[0] = 0;
        if (m_bTimestamps && entry.type)
        {
            tm info;
            if (localtime_s(&info, &entry.timestamp) == 0)
                strftime(stamp, sizeof(stamp), "[%H:%M:%S]", &info);
        }
        if (entry.type == ENTRY_TYPE_CHAT)
        {
            if (stamp[0] && entry.prefix[0])
            {
                RenderEntry(stamp, rect, entry.textColor);
                rect.left = m_nTimestampWidth + 50;
            }
            if (entry.prefix[0])
            {
                RenderEntry(entry.prefix, rect, entry.prefixColor);
                rect.left += m_pFontRenderer->MeasureText(entry.prefix).cx + 5;
            }
            RenderEntry(entry.text, rect, entry.textColor);
        }
        else if (entry.type == ENTRY_TYPE_INFO || entry.type == ENTRY_TYPE_DEBUG)
        {
            if (stamp[0])
            {
                RenderEntry(stamp, rect, entry.textColor);
                rect.left = m_nTimestampWidth + 50;
            }
            RenderEntry(entry.text, rect, entry.textColor);
        }
        rect.top += m_nCharHeight + 1;
        rect.bottom = rect.top + m_nCharHeight + 1;
        rect.left = 45;
    }
    m_nWindowBottom = rect.bottom;
}

void CChatWindow::Draw()
{
    bool inputOpen = pCmdWindow && pCmdWindow->IsActive();
    bool atBottom = m_pScrollbar->GetTrackPos() >= MAX_MESSAGES - (int)m_nPageSize;
    m_pDialog->SetVisible(m_nMode && (!atBottom || inputOpen));
    m_pDialog->EnableMouseInput(inputOpen);
    if (!m_nMode)
        return;
    m_pDialog->OnRender();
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
