#pragma once

#include <windows.h>
#include <rwcore.h>

// text format flags, a subset of the DT_* values samp passed to ID3DXFont
#define GUI_DT_LEFT 0x0
#define GUI_DT_CENTER 0x1
#define GUI_DT_RIGHT 0x2
#define GUI_DT_VCENTER 0x4
#define GUI_DT_BOTTOM 0x8
#define GUI_DT_NOCOLORTAGS 0x100

// one gdi face rasterised into a glyph atlas texture, drawn through rw im2d
class CGuiFont
{
public:
    CGuiFont();
    ~CGuiFont();

    bool Create(const char *face, int height, int weight);
    void Release();

    int GetHeight() const { return m_nLineHeight; }
    int GetCharWidth(unsigned char c) const { return m_nAdvance[c]; }
    SIZE MeasureText(const char *text, int length = -1, bool colorTags = true) const;
    // draws one or more lines; returns the advanced x of the last line
    float DrawText(const char *text, float x, float y, DWORD color, bool colorTags = true, int length = -1);
    void DrawTextRect(const char *text, const RECT &rect, DWORD color, DWORD format, bool shadow);

private:
    void Flush();
    void AddGlyph(unsigned char c, float x, float y, DWORD color);

    RwTexture *m_pTexture;
    int m_nAtlasW, m_nAtlasH, m_nCellH, m_nLineHeight;
    short m_nAdvance[256];
    short m_nCellX[256], m_nCellY[256], m_nCellW[256];
};

// samp's font renderer: main chat font, smaller ui font, death window font
class CFontRender
{
public:
    CGuiFont *m_pFont;
    CGuiFont *m_pSmallFont;
    CGuiFont *m_pDeathFont;
    CGuiFont *m_pPlateFont;
    CGuiFont *m_pDialogFont;
    int m_nFontHeight, m_nSmallFontHeight;

    CFontRender();
    ~CFontRender();

    void CreateFonts();
    void DestroyFonts();

    SIZE MeasureText(const char *text, DWORD format = 0);
    SIZE MeasureSmallerText(const char *text, DWORD format = 0);
    void RenderText(const char *text, RECT rect, DWORD color, BOOL shadow = TRUE, DWORD format = 0);
    void RenderSmallerText(const char *text, RECT rect, DWORD color, BOOL shadow = TRUE, DWORD format = 0);
};

// samp names for the reconstruction's CFonts helpers
typedef CFontRender CFonts;

DWORD FontDarkenColor(DWORD color, BYTE amount);
DWORD FontLightenColor(DWORD color, BYTE amount);
int FontGetHeight();
int FontGetDeathWindowHeight();
int FontGetWeight();
const char *FontGetFace();
int FontGetDialogHeight();

// parses a {RRGGBB} tag at text, returns 0xffffffff when none
unsigned long ChatParseColorTag(const char *text);
void ChatStripColorTags(char *text);

extern CFontRender *pDefaultFont;
