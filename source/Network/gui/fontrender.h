#pragma once

// id3dxfont emulation (gdi glyphs in rw rasters) and samp's CFonts on top of it

#include <windows.h>
#include <rwcore.h>

// one D3DXCreateFont font: glyphs are rasterised on demand, layout follows d3dx DrawText
// (DT_LEFT/CENTER/RIGHT, DT_TOP/VCENTER/BOTTOM, DT_SINGLELINE, DT_EXPANDTABS, DT_NOCLIP, DT_CALCRECT)
class CGuiFont
{
public:
    CGuiFont();
    ~CGuiFont();

    // D3DXCreateFontA arguments, mip levels / italic / precision / pitch are fixed like samp passes them
    bool Create(int height, int width, int weight, BYTE charset, BYTE quality, const char *face);
    void Release();

    // samp's CFontWrapper: DrawTextA through a sprite applies {RRGGBB} colour tags
    void SetColorTags(bool enable) { m_bColorTags = enable; }

    // sprite mirrors the ID3DXSprite argument: the wrapper only parses tags when one is given
    INT DrawTextA(bool sprite, const char *text, INT count, RECT *rect, DWORD format, DWORD color);
    INT DrawTextW(bool sprite, const WCHAR *text, INT count, RECT *rect, DWORD format, DWORD color);

    // ID3DXFont::GetDC, the font is selected into it (uniscribe in the edit box uses it)
    HDC GetDC();
    const TEXTMETRICW &GetMetrics() const { return m_tm; }
    int GetHeight() const { return m_nHeight; }

    struct GlyphQuad
    {
        int page;
        float x0, y0, x1, y1, u0, v0, u1, v1;
        DWORD color;
    };

private:
    struct Glyph
    {
        bool loaded;
        short page, x, y, w, h;
        short originX, originY;
        short advance;
    };
    enum
    {
        PAGE_SIZE = 512,
        MAX_PAGES = 16
    };
    struct Page
    {
        RwRaster *raster;
        BYTE *alpha;
        int cursorX, cursorY, rowHeight;
        bool dirty;
    };
    struct ColorWalker;

    INT Layout(const WCHAR *text, INT count, RECT *rect, DWORD format, DWORD color, ColorWalker *walker);
    const Glyph &GetGlyph(WCHAR ch);
    bool AllocGlyph(int w, int h, Glyph &glyph);
    void Flush();

    HDC m_hDC;
    HFONT m_hFont;
    HGDIOBJ m_hOldFont;
    TEXTMETRICW m_tm;
    int m_nHeight;
    BYTE m_nCharset;
    bool m_bAntialiased;
    bool m_bColorTags;
    Glyph *m_pGlyphBlocks[256];
    Page m_pages[MAX_PAGES];
    int m_nPages;
};

// samp names the screen size of a string FontSize
typedef SIZE FontSize;

// render/fontrender.cpp: the chat font, the little font, their shadow twins and the plate font
class CFonts
{
public:
    CGuiFont *m_pFont;
    CGuiFont *m_pLittleFont;
    CGuiFont *m_pShadow;
    CGuiFont *m_pLittleShadow;
    CGuiFont *m_pLicensePlateFont;
    char *m_szTempBuffer;
    int m_nFontHeight;
    int m_nLittleFontHeight;

    CFonts();
    ~CFonts();

    void Reset();
    FontSize GetTextScreenSize(const char *text, int format = 0);
    FontSize GetLittleTextScreenSize(const char *text, int format = 0);
    void DrawText(const char *text, RECT rect, DWORD color, BOOL shadow);
    void DrawLittleText(const char *text, RECT rect, int format, DWORD color, BOOL shadow);
    void DrawLicensePlateText(const char *text, RECT rect, DWORD color);
};

typedef CFonts CFontRender;

int FontGetHeight();
int FontGetDeathWindowHeight();
int FontGetWeight();
const char *FontGetFace();
int FontGetDialogHeight();

// parses a {RRGGBB} tag at text, returns 0xffffffff when none
unsigned long ChatParseColorTag(const char *text);
void ChatStripColorTags(char *text);

extern CFonts *pDefaultFont;
