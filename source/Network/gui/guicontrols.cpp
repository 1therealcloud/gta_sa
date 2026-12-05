#include "guicontrols.h"
#include "guidialog.h"
#include "fontrender.h"

#include <string.h>

CGuiFont *GuiGetFont(int id)
{
    if (!pDefaultFont)
        return nullptr;
    if (id == GUI_FONT_DIALOG)
        return pDefaultFont->m_pDialogFont;
    return id == GUI_FONT_SMALL ? pDefaultFont->m_pSmallFont : pDefaultFont->m_pFont;
}

static int GuiFontHeight(CGuiFont *font)
{
    return font ? font->GetHeight() : 16;
}

static int GuiMin(int a, int b)
{
    return a < b ? a : b;
}

static int GuiMax(int a, int b)
{
    return a > b ? a : b;
}

static bool PointInRect(const RECT &rect, POINT pt)
{
    return pt.x >= rect.left && pt.x < rect.right && pt.y >= rect.top && pt.y < rect.bottom;
}

static void DrawClientRect(CGuiDialog *dialog, const RECT &rect, DWORD color)
{
    GuiDrawRect((float)(dialog->ClientX() + rect.left), (float)(dialog->ClientY() + rect.top),
                (float)(rect.right - rect.left), (float)(rect.bottom - rect.top), color);
}

// control

CGuiControl::CGuiControl(CGuiDialog *dialog, GuiControlType type)
    : m_nX(0), m_nY(0), m_nWidth(0), m_nHeight(0), m_bVisible(true), m_bEnabled(true), m_bHasFocus(false),
      m_bMouseOver(false), m_dwTextColor(0xffffffff), m_pUserData(nullptr), m_pDialog(dialog),
      m_nFont(GUI_FONT_INHERIT), m_type(type), m_nID(0), m_nHotkey(0)
{
}

bool CGuiControl::ContainsPoint(POINT pt)
{
    return pt.x >= m_nX && pt.y >= m_nY && pt.x < m_nX + m_nWidth && pt.y < m_nY + m_nHeight;
}

CGuiFont *CGuiControl::GetFont() const
{
    return m_nFont == GUI_FONT_INHERIT ? m_pDialog->GetFont() : GuiGetFont(m_nFont);
}

float CGuiControl::ScreenX() const
{
    return (float)(m_pDialog->ClientX() + m_nX);
}

float CGuiControl::ScreenY() const
{
    return (float)(m_pDialog->ClientY() + m_nY);
}

// static

CGuiStatic::CGuiStatic(CGuiDialog *dialog, GuiControlType type)
    : CGuiControl(dialog, type), m_dwFormat(0), m_bShadow(false)
{
}

void CGuiStatic::Render()
{
    CGuiFont *font = GetFont();
    if (!font || m_text.empty())
        return;
    RECT rect = {(LONG)ScreenX(), (LONG)ScreenY(), (LONG)ScreenX() + m_nWidth, (LONG)ScreenY() + m_nHeight};
    DWORD color = m_bEnabled ? m_dwTextColor : FontDarkenColor(m_dwTextColor, 0x60);
    font->DrawTextRect(m_text.c_str(), rect, color, m_dwFormat, m_bShadow);
}

// button

CGuiButton::CGuiButton(CGuiDialog *dialog, GuiControlType type)
    : CGuiStatic(dialog, type), m_bPressed(false), m_dwBackColor(0xff222222), m_dwHoverColor(0xff3c3c3c),
      m_dwPressedColor(0xff505050), m_dwBorderColor(0xff646464)
{
    m_dwFormat = GUI_DT_CENTER | GUI_DT_VCENTER;
}

bool CGuiButton::HandleMouse(UINT msg, POINT pt, int wheel)
{
    switch (msg)
    {
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
        if (ContainsPoint(pt))
        {
            m_bPressed = true;
            return true;
        }
        break;
    case WM_LBUTTONUP:
        if (m_bPressed)
        {
            m_bPressed = false;
            if (ContainsPoint(pt))
                m_pDialog->SendEvent(GUI_EVENT_BUTTON_CLICKED, this);
            return true;
        }
        break;
    }
    return false;
}

void CGuiButton::OnHotkey()
{
    m_pDialog->SendEvent(GUI_EVENT_BUTTON_CLICKED, this);
}

void CGuiButton::Render()
{
    float x = ScreenX(), y = ScreenY();
    DWORD back = m_bPressed && m_bMouseOver ? m_dwPressedColor : m_bMouseOver ? m_dwHoverColor : m_dwBackColor;
    GuiDrawRect(x, y, (float)m_nWidth, (float)m_nHeight, back);
    GuiDrawFrame(x, y, (float)m_nWidth, (float)m_nHeight, m_dwBorderColor);
    CGuiStatic::Render();
}

// check box

CGuiCheckBox::CGuiCheckBox(CGuiDialog *dialog) : CGuiButton(dialog, GUI_CONTROL_CHECKBOX), m_bChecked(false)
{
    m_dwFormat = GUI_DT_VCENTER;
}

bool CGuiCheckBox::HandleMouse(UINT msg, POINT pt, int wheel)
{
    if (msg != WM_LBUTTONUP)
        return CGuiButton::HandleMouse(msg, pt, wheel);
    if (!m_bPressed)
        return false;
    m_bPressed = false;
    if (ContainsPoint(pt))
        OnHotkey();
    return true;
}

void CGuiCheckBox::OnHotkey()
{
    m_bChecked = !m_bChecked;
    m_pDialog->SendEvent(GUI_EVENT_CHECKBOX_CHANGED, this);
}

void CGuiCheckBox::Render()
{
    float x = ScreenX(), y = ScreenY();
    float box = (float)(m_nHeight - 4);
    GuiDrawRect(x, y + 2, box, box, m_bMouseOver ? m_dwHoverColor : m_dwBackColor);
    GuiDrawFrame(x, y + 2, box, box, m_dwBorderColor);
    if (m_bChecked)
        GuiDrawRect(x + 4, y + 6, box - 8, box - 8, m_dwTextColor);
    CGuiFont *font = GetFont();
    if (font)
    {
        RECT rect = {(LONG)(x + box + 6), (LONG)y, (LONG)x + m_nWidth, (LONG)y + m_nHeight};
        font->DrawTextRect(m_text.c_str(), rect, m_dwTextColor, m_dwFormat, m_bShadow);
    }
}

// image

CGuiImage::CGuiImage(CGuiDialog *dialog)
    : CGuiControl(dialog, GUI_CONTROL_IMAGE), m_pTexture(nullptr), m_fU0(0.0f), m_fV0(0.0f), m_fU1(1.0f), m_fV1(1.0f),
      m_dwColor(0xffffffff)
{
}

void CGuiImage::SetTexture(RwTexture *texture, float u0, float v0, float u1, float v1)
{
    m_pTexture = texture;
    m_fU0 = u0, m_fV0 = v0, m_fU1 = u1, m_fV1 = v1;
}

void CGuiImage::Render()
{
    GuiDrawTexture(m_pTexture, ScreenX(), ScreenY(), (float)m_nWidth, (float)m_nHeight, m_dwColor, m_fU0, m_fV0, m_fU1,
                   m_fV1);
}

// progress bar

CGuiProgressBar::CGuiProgressBar(CGuiDialog *dialog)
    : CGuiStatic(dialog, GUI_CONTROL_PROGRESSBAR), m_fValue(0.0f), m_dwBackColor(0xff202020), m_dwFillColor(0xff284050)
{
    m_dwFormat = GUI_DT_VCENTER;
}

void CGuiProgressBar::Render()
{
    float x = ScreenX(), y = ScreenY();
    GuiDrawRect(x, y, (float)m_nWidth, (float)m_nHeight, m_dwBackColor);
    if (m_fValue > 0.0f)
        GuiDrawRect(x, y, m_nWidth * m_fValue, (float)m_nHeight, m_dwFillColor);
    CGuiFont *font = GetFont();
    if (font && !m_text.empty())
    {
        RECT rect = {(LONG)x + 4, (LONG)y, (LONG)x + m_nWidth - 4, (LONG)y + m_nHeight};
        font->DrawTextRect(m_text.c_str(), rect, m_dwTextColor, m_dwFormat, m_bShadow);
    }
}

// scroll bar

CGuiScrollBar::CGuiScrollBar(CGuiDialog *dialog)
    : CGuiControl(dialog, GUI_CONTROL_SCROLLBAR), m_nStart(0), m_nEnd(1), m_nPosition(0), m_nPageSize(1),
      m_dwTrackColor(0x96141414), m_dwThumbColor(0xc8808080), m_dwArrowColor(0xc8a0a0a0), m_bSendEvents(true),
      m_nHeld(HELD_NONE), m_nDragOffset(0), m_dwNextRepeat(0)
{
    memset(&m_rcUp, 0, sizeof(RECT));
    m_rcDown = m_rcTrack = m_rcThumb = m_rcUp;
}

void CGuiScrollBar::UpdateRects()
{
    int arrow = m_nWidth;
    if (arrow * 2 > m_nHeight)
        arrow = m_nHeight / 2;
    m_rcUp = {m_nX, m_nY, m_nX + m_nWidth, m_nY + arrow};
    m_rcDown = {m_nX, m_nY + m_nHeight - arrow, m_nX + m_nWidth, m_nY + m_nHeight};
    m_rcTrack = {m_nX, m_rcUp.bottom, m_nX + m_nWidth, m_rcDown.top};
    UpdateThumb();
}

void CGuiScrollBar::UpdateThumb()
{
    m_rcThumb = m_rcTrack;
    if (IsFull())
    {
        m_rcThumb.bottom = m_rcThumb.top;
        return;
    }
    int track = m_rcTrack.bottom - m_rcTrack.top;
    int range = m_nEnd - m_nStart;
    int thumb = track * m_nPageSize / range;
    if (thumb < 8)
        thumb = 8;
    int top = m_rcTrack.top + (m_nPosition - m_nStart) * (track - thumb) / (range - m_nPageSize);
    m_rcThumb.top = top;
    m_rcThumb.bottom = top + thumb;
}

void CGuiScrollBar::SetTrackRange(int start, int end)
{
    m_nStart = start;
    m_nEnd = end;
    Cap();
    UpdateThumb();
}

void CGuiScrollBar::Cap()
{
    if (m_nPosition < m_nStart || IsFull())
        m_nPosition = m_nStart;
    else if (m_nPosition + m_nPageSize > m_nEnd)
        m_nPosition = m_nEnd - m_nPageSize;
}

bool CGuiScrollBar::Scroll(int delta)
{
    int old = m_nPosition;
    m_nPosition += delta;
    Cap();
    UpdateThumb();
    return old != m_nPosition;
}

void CGuiScrollBar::ShowItem(int index)
{
    if (index < 0)
        index = 0;
    if (index >= m_nEnd)
        index = m_nEnd - 1;
    if (m_nPosition > index)
        m_nPosition = index;
    else if (m_nPosition + m_nPageSize <= index)
        m_nPosition = index - m_nPageSize + 1;
    Cap();
    UpdateThumb();
}

void CGuiScrollBar::Changed(int old)
{
    if (old != m_nPosition && m_bSendEvents)
        m_pDialog->SendEvent(GUI_EVENT_SCROLLBAR_CHANGED, this);
}

bool CGuiScrollBar::HandleMouse(UINT msg, POINT pt, int wheel)
{
    int old = m_nPosition;
    switch (msg)
    {
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
        if (!ContainsPoint(pt))
            return false;
        m_dwNextRepeat = GetTickCount() + 330;
        if (PointInRect(m_rcUp, pt))
        {
            Scroll(-1);
            m_nHeld = HELD_UP;
        }
        else if (PointInRect(m_rcDown, pt))
        {
            Scroll(1);
            m_nHeld = HELD_DOWN;
        }
        else if (!IsFull() && PointInRect(m_rcThumb, pt))
        {
            m_nHeld = HELD_THUMB;
            m_nDragOffset = pt.y - m_rcThumb.top;
        }
        else if (!IsFull() && PointInRect(m_rcTrack, pt))
        {
            bool up = pt.y < m_rcThumb.top;
            Scroll(up ? -m_nPageSize : m_nPageSize);
            m_nHeld = up ? HELD_TRACK_UP : HELD_TRACK_DOWN;
        }
        Changed(old);
        return true;
    case WM_MOUSEMOVE:
        if (m_nHeld != HELD_THUMB)
            return false;
        {
            int track = m_rcTrack.bottom - m_rcTrack.top;
            int thumb = m_rcThumb.bottom - m_rcThumb.top;
            int top = pt.y - m_nDragOffset - m_rcTrack.top;
            int span = track - thumb;
            int range = m_nEnd - m_nStart - m_nPageSize;
            if (span > 0)
                SetTrackPos(m_nStart + (top * range + span / 2) / span);
        }
        Changed(old);
        return true;
    case WM_LBUTTONUP:
        if (m_nHeld == HELD_NONE)
            return false;
        m_nHeld = HELD_NONE;
        return true;
    case WM_MOUSEWHEEL:
        if (!ContainsPoint(pt))
            return false;
        {
            UINT lines = 3;
            SystemParametersInfoA(SPI_GETWHEELSCROLLLINES, 0, &lines, 0);
            Scroll(-wheel * (int)lines);
        }
        Changed(old);
        return true;
    }
    return false;
}

void CGuiScrollBar::Render()
{
    // held arrows and track repeat like a windows scroll bar
    if (m_nHeld != HELD_NONE && m_nHeld != HELD_THUMB && GetTickCount() >= m_dwNextRepeat)
    {
        int old = m_nPosition;
        int mouseY = (int)g_guiMouse.y - m_pDialog->ClientY();
        m_dwNextRepeat = GetTickCount() + 50;
        if (m_nHeld == HELD_UP)
            Scroll(-1);
        else if (m_nHeld == HELD_DOWN)
            Scroll(1);
        else if (m_nHeld == HELD_TRACK_UP && mouseY < m_rcThumb.top)
            Scroll(-m_nPageSize);
        else if (m_nHeld == HELD_TRACK_DOWN && mouseY >= m_rcThumb.bottom)
            Scroll(m_nPageSize);
        Changed(old);
    }

    float ox = (float)m_pDialog->ClientX(), oy = (float)m_pDialog->ClientY();
    DrawClientRect(m_pDialog, {m_nX, m_nY, m_nX + m_nWidth, m_nY + m_nHeight}, m_dwTrackColor);

    // arrows as small triangles
    float cx = ox + m_nX + m_nWidth / 2.0f, half = m_nWidth / 4.0f;
    float upY = oy + (m_rcUp.top + m_rcUp.bottom) / 2.0f, downY = oy + (m_rcDown.top + m_rcDown.bottom) / 2.0f;
    GuiDrawTriangle(cx, upY - half / 2, cx + half, upY + half / 2, cx - half, upY + half / 2, m_dwArrowColor);
    GuiDrawTriangle(cx, downY + half / 2, cx - half, downY - half / 2, cx + half, downY - half / 2, m_dwArrowColor);

    if (!IsFull())
    {
        RECT thumb = m_rcThumb;
        thumb.left += 2;
        thumb.right -= 2;
        DrawClientRect(m_pDialog, thumb, m_dwThumbColor);
    }
}

// edit box

CGuiEditBox::CGuiEditBox(CGuiDialog *dialog)
    : CGuiControl(dialog, GUI_CONTROL_EDITBOX), m_dwBackColor(0xf0050505), m_dwBorderColor(0xc8808080),
      m_dwCaretColor(0xff969696), m_dwSelBackColor(0xff28508c), m_dwSelTextColor(0xffffffff), m_nBorder(5), m_nSpacing(4),
      m_nCaret(0), m_nSelStart(0), m_nFirstVisible(0), m_nMaxLength(128), m_bPassword(false), m_bMouseDrag(false),
      m_dwCaretBlinkStart(0), m_nHistorySize(0), m_nHistoryPos(-1)
{
}

void CGuiEditBox::OnFocusIn()
{
    CGuiControl::OnFocusIn();
    m_dwCaretBlinkStart = GetTickCount();
}

void CGuiEditBox::SetText(const char *text, bool selectAll)
{
    m_text = text ? text : "";
    if ((int)m_text.size() > m_nMaxLength)
        m_text.resize(m_nMaxLength);
    m_nCaret = (int)m_text.size();
    m_nSelStart = selectAll ? 0 : m_nCaret;
    m_nFirstVisible = 0;
}

void CGuiEditBox::AddHistory(const char *text)
{
    m_nHistoryPos = -1;
    if (!m_nHistorySize || !text || !*text)
        return;
    m_history.insert(m_history.begin(), text);
    if ((int)m_history.size() > m_nHistorySize)
        m_history.resize(m_nHistorySize);
}

void CGuiEditBox::Recall(int direction)
{
    if (direction > 0)
    {
        if (m_nHistoryPos >= (int)m_history.size() - 1)
            return;
        if (m_nHistoryPos == -1)
            m_historyPending = m_text;
        SetText(m_history[++m_nHistoryPos].c_str());
    }
    else
    {
        if (m_nHistoryPos < 0)
            return;
        --m_nHistoryPos;
        SetText(m_nHistoryPos >= 0 ? m_history[m_nHistoryPos].c_str() : m_historyPending.c_str());
    }
    Changed();
}

void CGuiEditBox::Changed()
{
    m_pDialog->SendEvent(GUI_EVENT_EDITBOX_CHANGE, this);
}

int CGuiEditBox::PrevChar(int pos) const
{
    if (pos <= 0)
        return 0;
    // dbcs aware, keeps ime input in whole characters
    const char *base = m_text.c_str();
    return (int)(::CharPrevA(base, base + pos) - base);
}

int CGuiEditBox::NextChar(int pos) const
{
    if (pos >= (int)m_text.size())
        return (int)m_text.size();
    const char *base = m_text.c_str();
    return (int)(::CharNextA(base + pos) - base);
}

int CGuiEditBox::WordPrev(int pos) const
{
    while (pos > 0 && m_text[pos - 1] == ' ')
        pos = PrevChar(pos);
    while (pos > 0 && m_text[pos - 1] != ' ')
        pos = PrevChar(pos);
    return pos;
}

int CGuiEditBox::WordNext(int pos) const
{
    int len = (int)m_text.size();
    while (pos < len && m_text[pos] != ' ')
        pos = NextChar(pos);
    while (pos < len && m_text[pos] == ' ')
        pos = NextChar(pos);
    return pos;
}

void CGuiEditBox::PlaceCaret(int pos, bool extend)
{
    if (pos < 0)
        pos = 0;
    if (pos > (int)m_text.size())
        pos = (int)m_text.size();
    m_nCaret = pos;
    if (!extend)
        m_nSelStart = pos;
    m_dwCaretBlinkStart = GetTickCount();
}

void CGuiEditBox::DeleteSelection()
{
    int a = GuiMin(m_nCaret, m_nSelStart), b = GuiMax(m_nCaret, m_nSelStart);
    m_text.erase(a, b - a);
    m_nCaret = m_nSelStart = a;
}

void CGuiEditBox::InsertText(const char *text)
{
    if (HasSelection())
        DeleteSelection();
    std::string add;
    for (const char *p = text; *p; p++)
        if ((unsigned char)*p >= 32)
            add += *p;
    int room = m_nMaxLength - (int)m_text.size();
    if (room <= 0 || add.empty())
        return;
    if ((int)add.size() > room)
        add.resize(room);
    m_text.insert(m_nCaret, add);
    PlaceCaret(m_nCaret + (int)add.size(), false);
    Changed();
}

void CGuiEditBox::CopyToClipboard()
{
    if (m_bPassword || !HasSelection() || !OpenClipboard(nullptr))
        return;
    EmptyClipboard();
    int a = GuiMin(m_nCaret, m_nSelStart), b = GuiMax(m_nCaret, m_nSelStart);
    HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, b - a + 1);
    if (memory)
    {
        char *data = (char *)GlobalLock(memory);
        if (data)
        {
            memcpy(data, m_text.c_str() + a, b - a);
            data[b - a] = 0;
            GlobalUnlock(memory);
            if (!SetClipboardData(CF_TEXT, memory))
                GlobalFree(memory);
        }
        else
            GlobalFree(memory);
    }
    CloseClipboard();
}

void CGuiEditBox::PasteFromClipboard()
{
    if (!OpenClipboard(nullptr))
        return;
    HANDLE memory = GetClipboardData(CF_TEXT);
    if (memory)
    {
        const char *data = (const char *)GlobalLock(memory);
        if (data)
        {
            // first line only
            std::string text(data);
            size_t end = text.find_first_of("\r\n");
            if (end != std::string::npos)
                text.resize(end);
            GlobalUnlock(memory);
            InsertText(text.c_str());
        }
    }
    CloseClipboard();
}

bool CGuiEditBox::HandleKeyboard(UINT msg, WPARAM wparam, LPARAM lparam)
{
    if (msg == WM_CHAR)
    {
        if (wparam == VK_BACK)
        {
            if (HasSelection())
                DeleteSelection();
            else if (m_nCaret > 0)
            {
                int prev = PrevChar(m_nCaret);
                m_text.erase(prev, m_nCaret - prev);
                m_nCaret = m_nSelStart = prev;
            }
            else
                return true;
            PlaceCaret(m_nCaret, false);
            Changed();
            return true;
        }
        // control characters from ctrl shortcuts, enter, escape and tab
        if (wparam < 32)
            return true;
        char text[8] = {0};
        // samp: the ansi window's bytes go in as they come (the input codepage), only wide chars are converted;
        // asking IsWindowUnicode breaks once an overlay subclasses the window with a wide procedure
        if (wparam > 0xff)
        {
            wchar_t wide[2] = {(wchar_t)wparam, 0};
            WideCharToMultiByte(CP_ACP, 0, wide, 1, text, sizeof(text) - 1, nullptr, nullptr);
        }
        else
            text[0] = (char)wparam;
        InsertText(text);
        return true;
    }
    if (msg != WM_KEYDOWN)
        return false;

    bool shift = GetKeyState(VK_SHIFT) < 0, ctrl = GetKeyState(VK_CONTROL) < 0;
    int len = (int)m_text.size();
    int selMin = GuiMin(m_nCaret, m_nSelStart), selMax = GuiMax(m_nCaret, m_nSelStart);
    switch (wparam)
    {
    case VK_LEFT:
        if (ctrl)
            PlaceCaret(WordPrev(m_nCaret), shift);
        else if (HasSelection() && !shift)
            PlaceCaret(selMin, false);
        else
            PlaceCaret(PrevChar(m_nCaret), shift);
        return true;
    case VK_RIGHT:
        if (ctrl)
            PlaceCaret(WordNext(m_nCaret), shift);
        else if (HasSelection() && !shift)
            PlaceCaret(selMax, false);
        else
            PlaceCaret(NextChar(m_nCaret), shift);
        return true;
    case VK_HOME:
        PlaceCaret(0, shift);
        return true;
    case VK_END:
        PlaceCaret(len, shift);
        return true;
    case VK_DELETE:
        if (HasSelection())
        {
            if (shift)
                CopyToClipboard();
            DeleteSelection();
        }
        else if (m_nCaret < len)
            m_text.erase(m_nCaret, NextChar(m_nCaret) - m_nCaret);
        else
            return true;
        PlaceCaret(m_nCaret, false);
        Changed();
        return true;
    case VK_INSERT:
        if (ctrl)
            CopyToClipboard();
        else if (shift)
            PasteFromClipboard();
        return true;
    case 'A':
        if (!ctrl)
            return false;
        m_nSelStart = 0;
        PlaceCaret(len, true);
        return true;
    case 'C':
        if (!ctrl)
            return false;
        CopyToClipboard();
        return true;
    case 'X':
        if (!ctrl)
            return false;
        if (HasSelection() && !m_bPassword)
        {
            CopyToClipboard();
            DeleteSelection();
            Changed();
        }
        return true;
    case 'V':
        if (!ctrl)
            return false;
        PasteFromClipboard();
        return true;
    case VK_UP:
    case VK_DOWN:
        if (!m_nHistorySize)
            return false;
        Recall(wparam == VK_UP ? 1 : -1);
        return true;
    case VK_RETURN:
        m_pDialog->SendEvent(GUI_EVENT_EDITBOX_STRING, this);
        return true;
    }
    return false;
}

std::string CGuiEditBox::DisplayText() const
{
    return m_bPassword ? std::string(m_text.size(), '*') : m_text;
}

int CGuiEditBox::HitTest(int x) const
{
    CGuiFont *font = GetFont();
    if (!font)
        return m_nCaret;
    std::string shown = DisplayText();
    int local = x - (m_nX + m_nBorder + m_nSpacing);
    int pos = m_nFirstVisible, len = (int)shown.size();
    while (pos < len)
    {
        int next = m_bPassword ? pos + 1 : NextChar(pos);
        int left = font->MeasureText(shown.c_str() + m_nFirstVisible, pos - m_nFirstVisible, false).cx;
        int right = font->MeasureText(shown.c_str() + m_nFirstVisible, next - m_nFirstVisible, false).cx;
        if (local < (left + right) / 2)
            return pos;
        pos = next;
    }
    return len;
}

bool CGuiEditBox::HandleMouse(UINT msg, POINT pt, int wheel)
{
    switch (msg)
    {
    case WM_LBUTTONDOWN:
        if (!ContainsPoint(pt))
            return false;
        PlaceCaret(HitTest(pt.x), GetKeyState(VK_SHIFT) < 0);
        m_bMouseDrag = true;
        return true;
    case WM_LBUTTONDBLCLK:
        if (!ContainsPoint(pt))
            return false;
        m_nSelStart = 0;
        PlaceCaret((int)m_text.size(), true);
        return true;
    case WM_MOUSEMOVE:
        if (!m_bMouseDrag)
            return false;
        PlaceCaret(HitTest(pt.x), true);
        return true;
    case WM_LBUTTONUP:
        if (!m_bMouseDrag)
            return false;
        m_bMouseDrag = false;
        return true;
    }
    return false;
}

void CGuiEditBox::Render()
{
    float x = ScreenX(), y = ScreenY();
    GuiDrawRect(x, y, (float)m_nWidth, (float)m_nHeight, m_dwBackColor);
    GuiDrawFrame(x, y, (float)m_nWidth, (float)m_nHeight, m_dwBorderColor);
    CGuiFont *font = GetFont();
    if (!font)
        return;

    std::string shown = DisplayText();
    const char *text = shown.c_str();
    int len = (int)shown.size();
    int pad = m_nBorder + m_nSpacing;
    int inner = m_nWidth - pad * 2;

    // scroll so the caret stays visible
    if (m_nFirstVisible > m_nCaret)
        m_nFirstVisible = m_nCaret;
    if (m_nFirstVisible > len)
        m_nFirstVisible = len;
    while (m_nFirstVisible < m_nCaret &&
           font->MeasureText(text + m_nFirstVisible, m_nCaret - m_nFirstVisible, false).cx > inner)
        m_nFirstVisible = m_bPassword ? m_nFirstVisible + 1 : NextChar(m_nFirstVisible);
    int end = m_nFirstVisible;
    while (end < len)
    {
        int next = m_bPassword ? end + 1 : NextChar(end);
        if (font->MeasureText(text + m_nFirstVisible, next - m_nFirstVisible, false).cx > inner)
            break;
        end = next;
    }

    float tx = x + pad;
    float ty = (float)(int)(y + (m_nHeight - font->GetHeight()) / 2.0f);
    auto offset = [&](int pos) {
        pos = pos < m_nFirstVisible ? m_nFirstVisible : pos > end ? end : pos;
        return (float)font->MeasureText(text + m_nFirstVisible, pos - m_nFirstVisible, false).cx;
    };

    int selMin = GuiMin(m_nCaret, m_nSelStart), selMax = GuiMax(m_nCaret, m_nSelStart);
    if (selMin != selMax && m_bHasFocus)
    {
        float sx0 = offset(selMin), sx1 = offset(selMax);
        if (sx1 > sx0)
            GuiDrawRect(tx + sx0, ty, sx1 - sx0, (float)font->GetHeight(), m_dwSelBackColor);
    }
    font->DrawText(text + m_nFirstVisible, tx, ty, m_dwTextColor, false, end - m_nFirstVisible);
    if (selMin != selMax && m_bHasFocus)
    {
        // selected text redrawn in the selection text colour like dxut
        int s0 = GuiMax(selMin, m_nFirstVisible), s1 = GuiMin(selMax, end);
        if (s1 > s0)
            font->DrawText(text + s0, tx + offset(s0), ty, m_dwSelTextColor, false, s1 - s0);
    }

    // dxut caret: 2px wide, spans the text rect, blinks at the system rate
    UINT blink = GetCaretBlinkTime();
    if (!blink || blink == INFINITE)
        blink = 500;
    if (m_bHasFocus && ((GetTickCount() - m_dwCaretBlinkStart) / blink) % 2 == 0)
    {
        float cy = y + pad, ch = (float)(m_nHeight - pad * 2);
        if (ch < font->GetHeight())
            cy = ty, ch = (float)font->GetHeight();
        GuiDrawRect(tx + offset(m_nCaret) - 1, cy, 2, ch, m_dwCaretColor);
    }
}

// list box

CGuiListBox::CGuiListBox(CGuiDialog *dialog)
    : CGuiControl(dialog, GUI_CONTROL_LISTBOX), m_nBorder(6), m_nMargin(4), m_nScrollBarWidth(16),
      m_dwBackColor(0x96000000), m_dwSelColor(0xff284050), m_dwHeaderColor(0), m_dwHeaderTextColor(0xffa9c4e4),
      m_bColorTags(true), m_bShadow(false), m_ScrollBar(dialog), m_nSelected(-1), m_nColumns(1), m_bHeader(false),
      m_bDrag(false)
{
    memset(m_nColumnWidths, 0, sizeof(m_nColumnWidths));
    memset(&m_rcText, 0, sizeof(m_rcText));
    m_ScrollBar.m_bSendEvents = false;
    m_ScrollBar.SetTrackRange(0, 0);
}

int CGuiListBox::GetRowHeight() const
{
    return GuiFontHeight(GetFont());
}

int CGuiListBox::GetHeaderHeight() const
{
    return m_bHeader ? GetRowHeight() + 4 : 0;
}

int CGuiListBox::GetVisibleRows() const
{
    int rows = (m_rcText.bottom - m_rcText.top) / GetRowHeight();
    return rows < 1 ? 1 : rows;
}

void CGuiListBox::UpdateRects()
{
    int header = GetHeaderHeight();
    m_rcText.left = m_nX + m_nBorder;
    m_rcText.top = m_nY + header + m_nBorder;
    m_rcText.right = m_nX + m_nWidth - m_nBorder - m_nScrollBarWidth;
    m_rcText.bottom = m_nY + m_nHeight - m_nBorder;
    m_ScrollBar.SetLocation(m_nX + m_nWidth - m_nScrollBarWidth, m_nY + header);
    m_ScrollBar.SetSize(m_nScrollBarWidth, m_nHeight - header);
    m_ScrollBar.SetPageSize(GetVisibleRows());
}

int CGuiListBox::AddItem(const char *text, DWORD color, void *data)
{
    Item item;
    item.text[0] = text ? text : "";
    item.color = color;
    item.data = data;
    m_items.push_back(item);
    m_ScrollBar.SetTrackRange(0, (int)m_items.size());
    if (m_nSelected < 0)
        m_nSelected = 0;
    return (int)m_items.size() - 1;
}

void CGuiListBox::SetItemText(int row, int column, const char *text)
{
    if (row >= 0 && row < (int)m_items.size() && column >= 0 && column < GUI_LISTBOX_MAX_COLUMNS)
        m_items[row].text[column] = text ? text : "";
}

void CGuiListBox::RemoveAllItems()
{
    m_items.clear();
    m_nSelected = -1;
    m_ScrollBar.SetTrackRange(0, 0);
}

void CGuiListBox::SetColumns(int count)
{
    m_nColumns = count < 1 ? 1 : count > GUI_LISTBOX_MAX_COLUMNS ? GUI_LISTBOX_MAX_COLUMNS : count;
}

void CGuiListBox::SetColumnWidth(int column, int width)
{
    if (column >= 0 && column < GUI_LISTBOX_MAX_COLUMNS)
        m_nColumnWidths[column] = width;
}

void CGuiListBox::SetColumnTitle(int column, const char *title)
{
    if (column >= 0 && column < GUI_LISTBOX_MAX_COLUMNS)
        m_titles[column] = title ? title : "";
}

void CGuiListBox::Select(int index, bool notify)
{
    if (m_items.empty())
        return;
    if (index < 0)
        index = 0;
    if (index >= (int)m_items.size())
        index = (int)m_items.size() - 1;
    bool changed = index != m_nSelected;
    m_nSelected = index;
    m_ScrollBar.ShowItem(index);
    if (notify && changed)
        m_pDialog->SendEvent(GUI_EVENT_LISTBOX_SELECTION, this);
}

void CGuiListBox::SelectItem(int index)
{
    if (index < 0 || m_items.empty())
    {
        m_nSelected = -1;
        return;
    }
    Select(index, false);
}

int CGuiListBox::RowAt(POINT pt) const
{
    if (pt.y < m_rcText.top)
        return m_ScrollBar.GetTrackPos() - 1;
    return m_ScrollBar.GetTrackPos() + (pt.y - m_rcText.top) / GetRowHeight();
}

bool CGuiListBox::HandleKeyboard(UINT msg, WPARAM wparam, LPARAM lparam)
{
    if (msg != WM_KEYDOWN || m_items.empty())
        return false;
    int rows = GetVisibleRows();
    switch (wparam)
    {
    case VK_UP: Select(m_nSelected - 1, true); return true;
    case VK_DOWN: Select(m_nSelected + 1, true); return true;
    case VK_PRIOR: Select(m_nSelected - rows, true); return true;
    case VK_NEXT: Select(m_nSelected + rows, true); return true;
    case VK_HOME: Select(0, true); return true;
    case VK_END: Select((int)m_items.size() - 1, true); return true;
    }
    return false;
}

bool CGuiListBox::HandleMouse(UINT msg, POINT pt, int wheel)
{
    if (!m_bDrag && !m_ScrollBar.IsFull() && m_ScrollBar.HandleMouse(msg, pt, wheel))
        return true;
    switch (msg)
    {
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
    {
        if (!ContainsPoint(pt))
            return false;
        int row = RowAt(pt);
        if (pt.x < m_rcText.right && pt.y >= m_rcText.top && row >= 0 && row < (int)m_items.size())
        {
            if (msg == WM_LBUTTONDBLCLK && row == m_nSelected)
            {
                m_pDialog->SendEvent(GUI_EVENT_LISTBOX_ITEM_DBLCLK, this);
                return true;
            }
            Select(row, true);
            m_bDrag = true;
        }
        return true;
    }
    case WM_MOUSEMOVE:
        if (!m_bDrag)
            return false;
        {
            int row = RowAt(pt);
            if (row != m_nSelected)
                Select(row, true);
        }
        return true;
    case WM_LBUTTONUP:
        if (!m_bDrag)
            return false;
        m_bDrag = false;
        return true;
    case WM_MOUSEWHEEL:
        if (!ContainsPoint(pt))
            return false;
        {
            UINT lines = 3;
            SystemParametersInfoA(SPI_GETWHEELSCROLLLINES, 0, &lines, 0);
            m_ScrollBar.Scroll(-wheel * (int)lines);
        }
        return true;
    }
    return false;
}

void CGuiListBox::Render()
{
    CGuiFont *font = GetFont();
    if (!font)
        return;
    // the font can change size with the screen
    UpdateRects();

    float x = ScreenX(), y = ScreenY();
    int ox = m_pDialog->ClientX(), oy = m_pDialog->ClientY();
    GuiDrawRect(x, y, (float)m_nWidth, (float)m_nHeight, m_dwBackColor);
    int lh = GetRowHeight();

    // column clip widths, the last runs to the text edge
    int widths[GUI_LISTBOX_MAX_COLUMNS];
    int left = m_rcText.left + m_nMargin;
    for (int c = 0; c < m_nColumns; c++)
    {
        widths[c] = c == m_nColumns - 1 ? m_rcText.right - left : m_nColumnWidths[c] - 4;
        left += m_nColumnWidths[c];
    }
    auto drawCell = [&](const std::string &text, float cx, float cy, int width, DWORD color) {
        if (text.empty() || width <= 0)
            return;
        int n = (int)text.size();
        while (n > 0 && font->MeasureText(text.c_str(), n, m_bColorTags).cx > width)
            --n;
        if (m_bShadow)
        {
            RECT rect = {(LONG)cx, (LONG)cy, (LONG)cx + width, (LONG)cy + lh};
            std::string cut(text, 0, n);
            font->DrawTextRect(cut.c_str(), rect, color, m_bColorTags ? 0 : GUI_DT_NOCOLORTAGS, true);
        }
        else
            font->DrawText(text.c_str(), cx, cy, color, m_bColorTags, n);
    };

    if (m_bHeader)
    {
        if (m_dwHeaderColor >> 24)
            GuiDrawRect(x, y, (float)m_nWidth, (float)GetHeaderHeight(), m_dwHeaderColor);
        float cx = (float)(ox + m_rcText.left + m_nMargin);
        for (int c = 0; c < m_nColumns; c++)
        {
            drawCell(m_titles[c], cx, y + 2, widths[c], m_dwHeaderTextColor);
            cx += m_nColumnWidths[c];
        }
    }

    int rows = GetVisibleRows(), top = m_ScrollBar.GetTrackPos();
    for (int i = 0; i < rows && top + i < (int)m_items.size(); i++)
    {
        int index = top + i;
        float ry = (float)(oy + m_rcText.top + i * lh);
        if (index == m_nSelected)
            GuiDrawRect(x + 2, ry, (float)(m_rcText.right - m_nX - 2), (float)lh, m_dwSelColor);
        float cx = (float)(ox + m_rcText.left + m_nMargin);
        for (int c = 0; c < m_nColumns; c++)
        {
            drawCell(m_items[index].text[c], cx, ry, widths[c], m_items[index].color);
            cx += m_nColumnWidths[c];
        }
    }

    if (!m_ScrollBar.IsFull())
        m_ScrollBar.Render();
}
