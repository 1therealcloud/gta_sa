#pragma once

// small native widget layer replacing the dxut controls samp used

#include <windows.h>
#include <rwcore.h>
#include <vector>
#include <string>

class CGuiFont;

// client settings samp kept in sa-mp.cfg
struct GuiSettings
{
    int fontSize;    // -3..5 step, added twice to the base height
    int fontWeight;  // 0 bold, 1 normal
    char fontFace[64];
    int pageSize;
    BOOL timestamps;
    BOOL directMode;
    int chatMode;
};
extern GuiSettings g_guiSettings;

int GuiScreenWidth();
int GuiScreenHeight();

void GuiDrawRect(float x, float y, float w, float h, DWORD argb);
void GuiDrawFrame(float x, float y, float w, float h, DWORD argb);
void GuiDrawTexture(RwTexture *texture, float x, float y, float w, float h, DWORD argb, float u0 = 0.0f, float v0 = 0.0f,
                    float u1 = 1.0f, float v1 = 1.0f);
// world to screen, false when behind the camera
bool GuiWorldToScreen(const RwV3d &world, float *sx, float *sy, float *depth = nullptr);

// mouse cursor owned by the gui, driven from cpad deltas
struct GuiMouse
{
    float x, y;
    bool visible;
    bool left, leftPressed, leftReleased, leftDouble;
    float wheel;
    DWORD lastClickTime;
};
extern GuiMouse g_guiMouse;

// samp's SetCursorMode: 0 off, 2 cursor and controls locked, 3 cursor with camera
void GuiSetCursorMode(int mode, BOOL immediately);
int GuiGetCursorMode();
void GuiUpdateMouse();
void GuiDrawCursor();
bool GuiMouseIn(float x, float y, float w, float h);

class CGuiControl
{
public:
    int m_nX, m_nY, m_nWidth, m_nHeight;
    bool m_bVisible, m_bEnabled;

    CGuiControl() : m_nX(0), m_nY(0), m_nWidth(0), m_nHeight(0), m_bVisible(true), m_bEnabled(true) {}
    virtual ~CGuiControl() {}
    void SetLocation(int x, int y) { m_nX = x, m_nY = y; }
    void SetSize(int w, int h) { m_nWidth = w, m_nHeight = h; }
    void SetVisible(bool v) { m_bVisible = v; }
    void SetEnabled(bool e) { m_bEnabled = e; }
    bool GetVisible() const { return m_bVisible; }
    bool ContainsPoint(float px, float py, int ox, int oy) const;
};

class CGuiButton : public CGuiControl
{
public:
    std::string m_text;
    void Draw(CGuiFont *font, int ox, int oy);
    // true on click release over the button
    bool Update(int ox, int oy);
};

class CGuiEditBox : public CGuiControl
{
public:
    char m_szText[256];
    int m_nMaxLength;
    int m_nCaret;
    bool m_bPassword;
    bool m_bFocus;
    DWORD m_dwTextColor, m_dwCaretColor, m_dwBackColor, m_dwBorderColor;

    CGuiEditBox();
    const char *GetText() const { return m_szText; }
    void SetText(const char *text, bool selectAll = false);
    void SetPasswordMode(bool p) { m_bPassword = p; }
    void OnChar(unsigned char c);
    // returns true when the key was used
    bool OnKeyDown(UINT key);
    void Draw(CGuiFont *font, int ox, int oy);
};

class CGuiListBox : public CGuiControl
{
public:
    struct Item
    {
        std::string text[4];
        DWORD color;
    };
    std::vector<Item> m_items;
    int m_nSelected, m_nTop;
    int m_nColumnCount;  // extra columns besides the first
    int m_nColumnWidths[4];
    int m_nBorder;
    DWORD m_dwSelColor;
    bool m_bDoubleClicked;

    CGuiListBox();
    void RemoveAllItems();
    void AddItem(const char *text, DWORD color = 0xffffffff);
    void SetSubItemText(int row, int col, const char *text);
    int GetSelectedIndex() const { return m_nSelected; }
    void SelectItem(int i);
    int VisibleRows(CGuiFont *font) const;
    bool OnKeyDown(UINT key, CGuiFont *font);
    void Update(int ox, int oy, CGuiFont *font);
    void Draw(CGuiFont *font, int ox, int oy);
};

class CGuiScrollBar : public CGuiControl
{
public:
    int m_nStart, m_nEnd, m_nPosition, m_nPageSize;
    bool m_bDragging;
    float m_fDragOffset;

    CGuiScrollBar();
    void SetTrackRange(int start, int end);
    void SetPageSize(int size) { m_nPageSize = size; Cap(); }
    void SetTrackPos(int pos) { m_nPosition = pos; Cap(); }
    int GetTrackPos() const { return m_nPosition; }
    void Scroll(int delta) { m_nPosition += delta; Cap(); }
    void Cap();
    void Update(int ox, int oy);
    void Draw(int ox, int oy);
};
