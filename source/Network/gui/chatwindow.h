#pragma once

#include <windows.h>
#include <time.h>

class CFonts;
class CDXUTDialog;
class CDXUTScrollBar;

#define CHAT_WINDOW_MODE_OFF 0
#define CHAT_WINDOW_MODE_LIGHT 1
#define CHAT_WINDOW_MODE_FULL 2

class CChatWindow
{
public:
    enum EntryType
    {
        ENTRY_TYPE_NONE = 0,
        ENTRY_TYPE_CHAT = 2,
        ENTRY_TYPE_INFO = 4,
        ENTRY_TYPE_DEBUG = 8
    };
    enum
    {
        MAX_MESSAGES = 100,
        MAX_LINE_LENGTH = 72,
        MAX_MESSAGE_LENGTH = 144
    };
    struct ChatEntry
    {
        time_t timestamp;
        char prefix[28];
        char text[MAX_MESSAGE_LENGTH + 1];
        int type;
        DWORD textColor, prefixColor;
    };

    unsigned int m_nPageSize;
    int m_nMode;
    bool m_bTimestamps;
    BOOL m_bDoesLogExist;
    char m_szLogPath[MAX_PATH];
    CDXUTDialog *m_pGameUi;
    CDXUTScrollBar *m_pScrollbar;
    DWORD m_textColor, m_infoColor, m_debugColor;
    long m_nWindowBottom;
    ChatEntry m_entry[MAX_MESSAGES];
    CFonts *m_pFontRenderer;
    long m_nCharHeight, m_nTimestampWidth;

    CChatWindow(CFonts *fonts, const char *logPath);
    ~CChatWindow();

    int GetMode() { return m_nMode; }
    void SwitchMode();
    void RecalcFontSize();
    void SetTimestamps(BYTE enabled) { m_bTimestamps = enabled != 0; }
    BYTE GetTimestamps() { return m_bTimestamps; }
    LONG GetChatWindowBottom() { return m_nWindowBottom; }

    void ResetDialogControls(CDXUTDialog *dialog);
    void UpdateScrollbar();
    void SetPageSize(int size);
    void PageUp();
    void PageDown();
    void ScrollToBottom();
    void Scroll(int delta);

    void FilterOutInvalidChars(char *text);
    void PushBack();
    void Log(int type, const char *text, const char *prefix);
    void AddEntry(int type, const char *text, const char *prefix, DWORD color, DWORD prefixColor);

    // samp api used by the netcode
    void AddChatMessage(const char *prefix, DWORD prefixColor, const char *text);
    // color is rgba as sent by the server
    void AddClientMessage(DWORD color, const char *text);
    void AddMessage(DWORD color, const char *text) { AddClientMessage(color, text); }
    void AddInfoMessage(const char *format, ...);
    void AddDebugMessage(const char *format, ...);

    void RenderEntry(const char *text, RECT rect, DWORD color);
    void Render();
    void Draw();
};

// the reconstruction's class name
typedef CChatWindow CChat;

int ChatPrepareMessage(char *text, int maximumLength);

extern CChatWindow *pChatWindow;
