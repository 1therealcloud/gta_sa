#pragma once

// retained gui controls hosted by a CGuiDialog, the native stand-in for samp's dxut controls
// coordinates are relative to the owning dialog's client area (below its caption)

#include "guibase.h"

#include <string>
#include <vector>

class CGuiFont;
class CGuiDialog;

// fonts by role, resolved through pDefaultFont each frame since they are recreated on resize
enum GuiFontId
{
    GUI_FONT_INHERIT = -1,  // the dialog's font
    GUI_FONT_MAIN = 0,      // chat font
    GUI_FONT_SMALL = 1,     // ui font, two pixels smaller
    GUI_FONT_DIALOG = 2     // samp's dxut dialog font, FontGetDialogHeight
};
CGuiFont *GuiGetFont(int id);

// events sent to the dialog callback, named after the dxut ones
enum
{
    GUI_EVENT_BUTTON_CLICKED = 0x0101,
    GUI_EVENT_CHECKBOX_CHANGED = 0x0401,
    GUI_EVENT_EDITBOX_STRING = 0x0601,  // enter pressed in the box
    GUI_EVENT_EDITBOX_CHANGE = 0x0602,
    GUI_EVENT_LISTBOX_ITEM_DBLCLK = 0x0701,
    GUI_EVENT_LISTBOX_SELECTION = 0x0702,
    GUI_EVENT_SCROLLBAR_CHANGED = 0x0801
};

enum GuiControlType
{
    GUI_CONTROL_STATIC,
    GUI_CONTROL_BUTTON,
    GUI_CONTROL_CHECKBOX,
    GUI_CONTROL_EDITBOX,
    GUI_CONTROL_LISTBOX,
    GUI_CONTROL_SCROLLBAR,
    GUI_CONTROL_IMAGE,
    GUI_CONTROL_PROGRESSBAR
};

class CGuiControl
{
public:
    CGuiControl(CGuiDialog *dialog, GuiControlType type);
    virtual ~CGuiControl() {}

    virtual void Render() {}
    // msg is WM_KEYDOWN, WM_KEYUP or WM_CHAR, true when used
    virtual bool HandleKeyboard(UINT msg, WPARAM wparam, LPARAM lparam) { return false; }
    // msg is WM_MOUSEMOVE, WM_LBUTTONDOWN, WM_LBUTTONDBLCLK, WM_LBUTTONUP or WM_MOUSEWHEEL, pt in client space
    virtual bool HandleMouse(UINT msg, POINT pt, int wheel) { return false; }
    virtual bool CanHaveFocus() { return false; }
    virtual void OnFocusIn() { m_bHasFocus = true; }
    virtual void OnFocusOut() { m_bHasFocus = false; }
    virtual void OnMouseEnter() { m_bMouseOver = true; }
    virtual void OnMouseLeave() { m_bMouseOver = false; }
    virtual void OnHotkey() {}
    virtual bool ContainsPoint(POINT pt);
    virtual void UpdateRects() {}

    void SetLocation(int x, int y) { m_nX = x, m_nY = y, UpdateRects(); }
    void SetSize(int w, int h) { m_nWidth = w, m_nHeight = h, UpdateRects(); }
    virtual void SetVisible(bool v) { m_bVisible = v; }
    virtual void SetEnabled(bool e) { m_bEnabled = e; }
    bool GetVisible() const { return m_bVisible; }
    bool GetEnabled() const { return m_bEnabled; }
    int GetID() const { return m_nID; }
    void SetID(int id) { m_nID = id; }
    GuiControlType GetType() const { return m_type; }
    void SetHotkey(UINT key) { m_nHotkey = key; }
    UINT GetHotkey() const { return m_nHotkey; }
    void SetTextColor(DWORD color) { m_dwTextColor = color; }
    void SetFont(int fontId) { m_nFont = fontId; }
    CGuiFont *GetFont() const;
    CGuiDialog *GetDialog() const { return m_pDialog; }

    // screen space origin of the control
    float ScreenX() const;
    float ScreenY() const;

    int m_nX, m_nY, m_nWidth, m_nHeight;
    bool m_bVisible, m_bEnabled, m_bHasFocus, m_bMouseOver;
    DWORD m_dwTextColor;
    void *m_pUserData;

protected:
    CGuiDialog *m_pDialog;
    int m_nFont;
    GuiControlType m_type;
    int m_nID;
    UINT m_nHotkey;
};

// text with {RRGGBB} tags and GUI_DT_* alignment
class CGuiStatic : public CGuiControl
{
public:
    CGuiStatic(CGuiDialog *dialog, GuiControlType type = GUI_CONTROL_STATIC);
    void SetText(const char *text) { m_text = text ? text : ""; }
    const char *GetText() const { return m_text.c_str(); }
    void Render() override;
    bool ContainsPoint(POINT pt) override { return false; }

    std::string m_text;
    DWORD m_dwFormat;
    bool m_bShadow;
};

class CGuiButton : public CGuiStatic
{
public:
    CGuiButton(CGuiDialog *dialog, GuiControlType type = GUI_CONTROL_BUTTON);
    bool HandleMouse(UINT msg, POINT pt, int wheel) override;
    void OnHotkey() override;
    bool ContainsPoint(POINT pt) override { return CGuiControl::ContainsPoint(pt); }
    void Render() override;

    bool m_bPressed;
    DWORD m_dwBackColor, m_dwHoverColor, m_dwPressedColor, m_dwBorderColor;
};

class CGuiCheckBox : public CGuiButton
{
public:
    CGuiCheckBox(CGuiDialog *dialog);
    bool HandleMouse(UINT msg, POINT pt, int wheel) override;
    void OnHotkey() override;
    void Render() override;
    bool GetChecked() const { return m_bChecked; }
    void SetChecked(bool checked) { m_bChecked = checked; }

    bool m_bChecked;
};

class CGuiImage : public CGuiControl
{
public:
    CGuiImage(CGuiDialog *dialog);
    void SetTexture(RwTexture *texture, float u0 = 0.0f, float v0 = 0.0f, float u1 = 1.0f, float v1 = 1.0f);
    void Render() override;
    bool ContainsPoint(POINT pt) override { return false; }

    RwTexture *m_pTexture;
    float m_fU0, m_fV0, m_fU1, m_fV1;
    DWORD m_dwColor;
};

class CGuiProgressBar : public CGuiStatic
{
public:
    CGuiProgressBar(CGuiDialog *dialog);
    void SetValue(float value) { m_fValue = value < 0.0f ? 0.0f : value > 1.0f ? 1.0f : value; }
    void Render() override;

    float m_fValue;
    DWORD m_dwBackColor, m_dwFillColor;
};

class CGuiScrollBar : public CGuiControl
{
public:
    CGuiScrollBar(CGuiDialog *dialog);
    bool HandleMouse(UINT msg, POINT pt, int wheel) override;
    void Render() override;
    void UpdateRects() override;

    void SetTrackRange(int start, int end);
    void SetPageSize(int size) { m_nPageSize = size < 1 ? 1 : size, Cap(), UpdateThumb(); }
    void SetTrackPos(int pos) { m_nPosition = pos, Cap(), UpdateThumb(); }
    int GetTrackPos() const { return m_nPosition; }
    int GetPageSize() const { return m_nPageSize; }
    // true when the position moved
    bool Scroll(int delta);
    void ShowItem(int index);
    // hidden thumb, nothing to scroll
    bool IsFull() const { return m_nEnd - m_nStart <= m_nPageSize; }

    int m_nStart, m_nEnd, m_nPosition, m_nPageSize;
    DWORD m_dwTrackColor, m_dwThumbColor, m_dwArrowColor;
    // scrollbars embedded in a list box report through it
    bool m_bSendEvents;

private:
    void Cap();
    void UpdateThumb();
    void Changed(int old);

    enum
    {
        HELD_NONE,
        HELD_UP,
        HELD_DOWN,
        HELD_TRACK_UP,
        HELD_TRACK_DOWN,
        HELD_THUMB
    };
    RECT m_rcUp, m_rcDown, m_rcTrack, m_rcThumb;
    int m_nHeld;
    int m_nDragOffset;
    DWORD m_dwNextRepeat;
};

class CGuiEditBox : public CGuiControl
{
public:
    CGuiEditBox(CGuiDialog *dialog);
    bool HandleKeyboard(UINT msg, WPARAM wparam, LPARAM lparam) override;
    bool HandleMouse(UINT msg, POINT pt, int wheel) override;
    bool CanHaveFocus() override { return m_bVisible && m_bEnabled; }
    void OnFocusIn() override;
    void Render() override;

    void SetText(const char *text, bool selectAll = false);
    const char *GetText() const { return m_text.c_str(); }
    int GetTextLength() const { return (int)m_text.size(); }
    void ClearText() { SetText(""); }
    void SetMaxLength(int length) { m_nMaxLength = length; }
    void SetPasswordMode(bool password) { m_bPassword = password; }
    // up/down recall of previous strings, 0 disables
    void SetHistorySize(int size) { m_nHistorySize = size; }
    void AddHistory(const char *text);
    void ResetHistoryPosition() { m_nHistoryPos = -1; }

    DWORD m_dwBackColor, m_dwBorderColor, m_dwCaretColor, m_dwSelBackColor, m_dwSelTextColor;
    // dxut's border and inner text spacing
    int m_nBorder, m_nSpacing;

private:
    void PlaceCaret(int pos, bool extend);
    void DeleteSelection();
    bool HasSelection() const { return m_nSelStart != m_nCaret; }
    void InsertText(const char *text);
    void CopyToClipboard();
    void PasteFromClipboard();
    int PrevChar(int pos) const;
    int NextChar(int pos) const;
    int WordPrev(int pos) const;
    int WordNext(int pos) const;
    int HitTest(int x) const;
    std::string DisplayText() const;
    void Changed();
    void Recall(int pos);

    std::string m_text;
    int m_nCaret, m_nSelStart, m_nFirstVisible, m_nMaxLength;
    bool m_bPassword, m_bMouseDrag;
    DWORD m_dwCaretBlinkStart;
    std::vector<std::string> m_history;
    int m_nHistorySize, m_nHistoryPos;
    std::string m_historyPending;
};

#define GUI_LISTBOX_MAX_COLUMNS 4

class CGuiListBox : public CGuiControl
{
public:
    struct Item
    {
        std::string text[GUI_LISTBOX_MAX_COLUMNS];
        DWORD color;
        void *data;
    };

    CGuiListBox(CGuiDialog *dialog);
    bool HandleKeyboard(UINT msg, WPARAM wparam, LPARAM lparam) override;
    bool HandleMouse(UINT msg, POINT pt, int wheel) override;
    bool CanHaveFocus() override { return m_bVisible && m_bEnabled; }
    void Render() override;
    void UpdateRects() override;

    int AddItem(const char *text, DWORD color = 0xffffffff, void *data = nullptr);
    void SetItemText(int row, int column, const char *text);
    Item *GetItem(int index) { return index >= 0 && index < (int)m_items.size() ? &m_items[index] : nullptr; }
    int GetSize() const { return (int)m_items.size(); }
    void RemoveAllItems();
    int GetSelectedIndex() const { return m_nSelected; }
    // keeps the item in view, no event
    void SelectItem(int index);
    int GetTopIndex() const { return m_ScrollBar.GetTrackPos(); }
    void SetTopIndex(int index) { m_ScrollBar.SetTrackPos(index); }

    void SetColumns(int count);
    int GetColumns() const { return m_nColumns; }
    void SetColumnWidth(int column, int width);
    int GetColumnWidth(int column) const { return m_nColumnWidths[column]; }
    // a header row above the items, empty titles hide it
    void SetColumnTitle(int column, const char *title);
    void ShowHeader(bool show) { m_bHeader = show, UpdateRects(); }
    int GetRowHeight() const;
    int GetHeaderHeight() const;
    int GetVisibleRows() const;

    std::vector<Item> m_items;
    int m_nBorder, m_nMargin, m_nScrollBarWidth;
    DWORD m_dwBackColor, m_dwSelColor, m_dwHeaderColor, m_dwHeaderTextColor;
    bool m_bColorTags, m_bShadow;

private:
    int RowAt(POINT pt) const;
    void Select(int index, bool notify);

    CGuiScrollBar m_ScrollBar;
    int m_nSelected;
    int m_nColumns;
    int m_nColumnWidths[GUI_LISTBOX_MAX_COLUMNS];
    std::string m_titles[GUI_LISTBOX_MAX_COLUMNS];
    bool m_bHeader, m_bDrag;
    RECT m_rcText;
};
