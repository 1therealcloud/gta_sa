#include "fontrender.h"
#include "guibase.h"
#include "clientconfig.h"

#include <string.h>
#include <stdlib.h>
#include <vector>

CFonts *pDefaultFont;

// samp's CFontWrapper scratch (d3dhook/ID3DXFontHook.cpp)
static char s_fontOriginalText[100001];
static char s_fontStrippedText[100001];
static wchar_t s_fontWideText[20000];

static std::vector<WCHAR> s_fontWideScratch;

struct CGuiFont::ColorWalker
{
    DWORD color;
    int cursor;

    // FontNextGlyphColor: called once per drawn glyph, skips whitespace and consumes tags
    void Next()
    {
        wchar_t ch = s_fontWideText[cursor];
        while (ch && (ch == L' ' || ch == L'\t' || ch == L'\n' || ch == L'\r'))
            ch = s_fontWideText[++cursor];
        unsigned long tag = ParseWideTag(s_fontWideText + cursor);
        while (tag != 0xffffffff)
        {
            color = tag | 0xff000000;
            cursor += 8;
            ch = s_fontWideText[cursor];
            while (ch && (ch == L' ' || ch == L'\t' || ch == L'\n' || ch == L'\r'))
                ch = s_fontWideText[++cursor];
            tag = ParseWideTag(s_fontWideText + cursor);
        }
        // samp checks the ansi buffer with the utf-16 index
        if (cursor < (int)sizeof(s_fontOriginalText) && s_fontOriginalText[cursor])
            ++cursor;
    }

    static bool IsHex(wchar_t c)
    {
        return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'F') || (c >= 'a' && c <= 'f');
    }

    static unsigned long ParseWideTag(const wchar_t *text)
    {
        if (text[0] != L'{')
            return 0xffffffff;
        for (int i = 1; i <= 6; i++)
            if (!IsHex(text[i]))
                return 0xffffffff;
        if (text[7] != L'}')
            return 0xffffffff;
        wchar_t digits[7];
        memcpy(digits, text + 1, 6 * sizeof(wchar_t));
        digits[6] = 0;
        return wcstoul(digits, nullptr, 16);
    }
};

// FontAnsiToWide
static void FontAnsiToWide(const char *text, wchar_t *output, int capacity)
{
    memset(output, 0, capacity * sizeof(wchar_t));
    int length = MultiByteToWideChar(CP_ACP, 0, text, (int)strlen(text), nullptr, 0);
    if (length < capacity)
        MultiByteToWideChar(CP_ACP, 0, text, (int)strlen(text), output, length);
}

static std::vector<CGuiFont::GlyphQuad> s_fontQuads;

CGuiFont::CGuiFont()
    : m_hDC(nullptr), m_hFont(nullptr), m_hOldFont(nullptr), m_nHeight(0), m_nCharset(DEFAULT_CHARSET), m_bAntialiased(true),
      m_bColorTags(false), m_nPages(0)
{
    memset(&m_tm, 0, sizeof(m_tm));
    memset(m_pGlyphBlocks, 0, sizeof(m_pGlyphBlocks));
    memset(m_pages, 0, sizeof(m_pages));
}

CGuiFont::~CGuiFont()
{
    Release();
}

void CGuiFont::Release()
{
    for (int i = 0; i < 256; i++)
    {
        delete[] m_pGlyphBlocks[i];
        m_pGlyphBlocks[i] = nullptr;
    }
    for (int i = 0; i < m_nPages; i++)
    {
        if (m_pages[i].raster)
            RwRasterDestroy(m_pages[i].raster);
        free(m_pages[i].alpha);
    }
    memset(m_pages, 0, sizeof(m_pages));
    m_nPages = 0;
    if (m_hDC)
    {
        SelectObject(m_hDC, m_hOldFont);
        DeleteDC(m_hDC);
        m_hDC = nullptr;
    }
    if (m_hFont)
    {
        DeleteObject(m_hFont);
        m_hFont = nullptr;
    }
}

bool CGuiFont::Create(int height, int width, int weight, BYTE charset, BYTE quality, const char *face)
{
    Release();
    m_hDC = CreateCompatibleDC(nullptr);
    if (!m_hDC)
        return false;
    m_hFont = CreateFontA(height, width, 0, 0, weight, FALSE, FALSE, FALSE, charset, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                          quality, DEFAULT_PITCH, face);
    if (!m_hFont)
    {
        DeleteDC(m_hDC);
        m_hDC = nullptr;
        return false;
    }
    m_hOldFont = SelectObject(m_hDC, m_hFont);
    GetTextMetricsW(m_hDC, &m_tm);
    m_nHeight = height;
    m_nCharset = charset;
    if (quality == NONANTIALIASED_QUALITY)
        m_bAntialiased = false;
    else if (quality == ANTIALIASED_QUALITY || quality == CLEARTYPE_QUALITY || quality == CLEARTYPE_NATURAL_QUALITY)
        m_bAntialiased = true;
    else
    {
        // default quality follows the desktop smoothing setting like gdi does for d3dx
        BOOL smoothing = TRUE;
        SystemParametersInfoA(SPI_GETFONTSMOOTHING, 0, &smoothing, 0);
        m_bAntialiased = smoothing != FALSE;
    }
    return true;
}

HDC CGuiFont::GetDC()
{
    return m_hDC;
}

bool CGuiFont::AllocGlyph(int w, int h, Glyph &glyph)
{
    if (w + 2 > PAGE_SIZE || h + 2 > PAGE_SIZE)
        return false;
    Page *page = m_nPages ? &m_pages[m_nPages - 1] : nullptr;
    if (page && page->cursorX + w + 1 > PAGE_SIZE)
    {
        page->cursorX = 1;
        page->cursorY += page->rowHeight + 1;
        page->rowHeight = 0;
    }
    if (!page || page->cursorY + h + 1 > PAGE_SIZE)
    {
        if (m_nPages == MAX_PAGES)
            return false;
        RwRaster *raster = RwRasterCreate(PAGE_SIZE, PAGE_SIZE, 32, rwRASTERTYPETEXTURE | rwRASTERFORMAT8888);
        if (!raster)
            return false;
        page = &m_pages[m_nPages++];
        page->raster = raster;
        page->alpha = (BYTE *)calloc(PAGE_SIZE, PAGE_SIZE);
        page->cursorX = page->cursorY = 1;
        page->rowHeight = 0;
        page->dirty = true;
    }
    glyph.page = (short)(page - m_pages);
    glyph.x = (short)page->cursorX;
    glyph.y = (short)page->cursorY;
    glyph.w = (short)w;
    glyph.h = (short)h;
    page->cursorX += w + 1;
    if (h > page->rowHeight)
        page->rowHeight = h;
    return true;
}

const CGuiFont::Glyph &CGuiFont::GetGlyph(WCHAR ch)
{
    Glyph *&block = m_pGlyphBlocks[ch >> 8];
    if (!block)
    {
        block = new Glyph[256];
        memset(block, 0, sizeof(Glyph) * 256);
    }
    Glyph &glyph = block[ch & 0xff];
    if (glyph.loaded)
        return glyph;
    glyph.loaded = true;
    glyph.page = -1;

    WORD index = 0xffff;
    WCHAR c = ch;
    if (GetGlyphIndicesW(m_hDC, &c, 1, &index, GGI_MARK_NONEXISTING_GLYPHS) == GDI_ERROR)
        index = 0xffff;
    // symbol fonts keep their glyphs in the f0xx private range
    if (index == 0xffff && m_nCharset == SYMBOL_CHARSET && ch < 0x100)
    {
        c = (WCHAR)(0xf000 | ch);
        if (GetGlyphIndicesW(m_hDC, &c, 1, &index, GGI_MARK_NONEXISTING_GLYPHS) == GDI_ERROR)
            index = 0xffff;
    }
    if (index == 0xffff)
    {
        c = ch;
        GetGlyphIndicesW(m_hDC, &c, 1, &index, 0);
    }

    static const MAT2 identity = {{0, 1}, {0, 0}, {0, 0}, {0, 1}};
    GLYPHMETRICS gm;
    UINT format = (m_bAntialiased ? GGO_GRAY8_BITMAP : GGO_BITMAP) | GGO_GLYPH_INDEX;
    DWORD size = GetGlyphOutlineW(m_hDC, index, format, &gm, 0, nullptr, &identity);
    if (size == GDI_ERROR)
    {
        if (GetGlyphOutlineW(m_hDC, index, GGO_METRICS | GGO_GLYPH_INDEX, &gm, 0, nullptr, &identity) == GDI_ERROR)
            return glyph;
        size = 0;
    }
    glyph.advance = (short)gm.gmCellIncX;
    glyph.originX = (short)gm.gmptGlyphOrigin.x;
    glyph.originY = (short)gm.gmptGlyphOrigin.y;
    if (!size)
        return glyph;

    std::vector<BYTE> bits(size);
    if (GetGlyphOutlineW(m_hDC, index, format, &gm, size, bits.data(), &identity) == GDI_ERROR)
        return glyph;
    int w = gm.gmBlackBoxX, h = gm.gmBlackBoxY;
    if (!AllocGlyph(w, h, glyph))
        return glyph;
    Page &page = m_pages[glyph.page];
    int pitch = m_bAntialiased ? ((w + 3) & ~3) : (((w + 31) / 32) * 4);
    for (int y = 0; y < h; y++)
    {
        BYTE *out = page.alpha + (glyph.y + y) * PAGE_SIZE + glyph.x;
        const BYTE *row = bits.data() + y * pitch;
        for (int x = 0; x < w; x++)
        {
            if (m_bAntialiased)
                out[x] = row[x] >= 64 ? 255 : (BYTE)(row[x] * 255 / 64);
            else
                out[x] = (row[x >> 3] & (0x80 >> (x & 7))) ? 255 : 0;
        }
    }
    page.dirty = true;
    return glyph;
}

INT CGuiFont::Layout(const WCHAR *text, INT count, RECT *rect, DWORD format, DWORD color, ColorWalker *walker)
{
    if (!m_hDC || !text || !rect)
        return 0;
    if (count < 0)
        count = (INT)wcslen(text);
    if (count == 0)
        return 0;

    struct Line
    {
        int start, length, width;
    };
    static std::vector<Line> lines;
    lines.clear();

    bool singleLine = (format & DT_SINGLELINE) != 0;
    bool expandTabs = (format & DT_EXPANDTABS) != 0;
    int tabWidth = 8 * m_tm.tmAveCharWidth;
    int maxWidth = 0;
    int pos = 0;
    while (pos < count)
    {
        int start = pos, width = 0;
        for (; pos < count; pos++)
        {
            WCHAR ch = text[pos];
            if (ch == L'\n' || ch == L'\r')
            {
                if (!singleLine)
                    break;
                continue;
            }
            if (ch == L'\t')
            {
                if (expandTabs && tabWidth > 0)
                    width = (width / tabWidth + 1) * tabWidth;
                continue;
            }
            width += GetGlyph(ch).advance;
        }
        Line line = {start, pos - start, width};
        lines.push_back(line);
        if (width > maxWidth)
            maxWidth = width;
        if (pos < count)
        {
            if (text[pos] == L'\r' && pos + 1 < count && text[pos + 1] == L'\n')
                pos += 2;
            else
                pos++;
        }
    }

    int lineHeight = m_tm.tmHeight;
    int textHeight = (int)lines.size() * lineHeight;
    if (format & DT_CALCRECT)
    {
        rect->right = rect->left + maxWidth;
        rect->bottom = rect->top + textHeight;
        return textHeight;
    }

    int y = rect->top;
    if (format & DT_BOTTOM)
        y = rect->bottom - textHeight;
    else if (format & DT_VCENTER)
        y = rect->top + (rect->bottom - rect->top - textHeight) / 2;
    bool clip = !(format & DT_NOCLIP);
    float texel = 1.0f / PAGE_SIZE;

    for (size_t l = 0; l < lines.size(); l++, y += lineHeight)
    {
        const Line &line = lines[l];
        int x = rect->left;
        if (format & DT_CENTER)
            x = (rect->left + rect->right - line.width) / 2;
        else if (format & DT_RIGHT)
            x = rect->right - line.width;
        int penX = x;
        for (int i = line.start; i < line.start + line.length; i++)
        {
            WCHAR ch = text[i];
            if (ch == L'\n' || ch == L'\r')
                continue;
            if (ch == L'\t')
            {
                if (expandTabs && tabWidth > 0)
                    penX = x + ((penX - x) / tabWidth + 1) * tabWidth;
                continue;
            }
            const Glyph &glyph = GetGlyph(ch);
            if (walker && ch != L' ')
                walker->Next();
            if (glyph.page >= 0 && glyph.w > 0 && glyph.h > 0)
            {
                GlyphQuad quad;
                quad.page = glyph.page;
                quad.x0 = (float)(penX + glyph.originX);
                quad.y0 = (float)(y + m_tm.tmAscent - glyph.originY);
                quad.x1 = quad.x0 + glyph.w;
                quad.y1 = quad.y0 + glyph.h;
                quad.u0 = glyph.x * texel;
                quad.v0 = glyph.y * texel;
                quad.u1 = (glyph.x + glyph.w) * texel;
                quad.v1 = (glyph.y + glyph.h) * texel;
                quad.color = walker ? walker->color : color;
                bool visible = true;
                if (clip)
                {
                    // the quads are whole pixels, so clipping the uvs keeps point sampling exact
                    if (quad.x0 < rect->left)
                    {
                        quad.u0 += (rect->left - quad.x0) * texel;
                        quad.x0 = (float)rect->left;
                    }
                    if (quad.y0 < rect->top)
                    {
                        quad.v0 += (rect->top - quad.y0) * texel;
                        quad.y0 = (float)rect->top;
                    }
                    if (quad.x1 > rect->right)
                    {
                        quad.u1 -= (quad.x1 - rect->right) * texel;
                        quad.x1 = (float)rect->right;
                    }
                    if (quad.y1 > rect->bottom)
                    {
                        quad.v1 -= (quad.y1 - rect->bottom) * texel;
                        quad.y1 = (float)rect->bottom;
                    }
                    visible = quad.x0 < quad.x1 && quad.y0 < quad.y1;
                }
                if (visible && (quad.color >> 24))
                    s_fontQuads.push_back(quad);
            }
            penX += glyph.advance;
        }
    }
    Flush();
    return textHeight;
}

void CGuiFont::Flush()
{
    if (s_fontQuads.empty())
        return;

    for (int p = 0; p < m_nPages; p++)
    {
        Page &page = m_pages[p];
        if (!page.dirty)
            continue;
        RwUInt8 *pixels = RwRasterLock(page.raster, 0, rwRASTERLOCKWRITE);
        if (pixels)
        {
            int stride = RwRasterGetStride(page.raster);
            for (int y = 0; y < PAGE_SIZE; y++)
            {
                DWORD *row = (DWORD *)(pixels + y * stride);
                const BYTE *alpha = page.alpha + y * PAGE_SIZE;
                for (int x = 0; x < PAGE_SIZE; x++)
                    row[x] = ((DWORD)alpha[x] << 24) | 0xffffff;
            }
            RwRasterUnlock(page.raster);
        }
        page.dirty = false;
    }

    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERNEAREST);
    RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSCLAMP);

    const int batch = 256;
    static RwIm2DVertex verts[batch * 6];
    for (int p = 0; p < m_nPages; p++)
    {
        int n = 0;
        RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)m_pages[p].raster);
        for (size_t i = 0; i < s_fontQuads.size(); i++)
        {
            const GlyphQuad &q = s_fontQuads[i];
            if (q.page != p)
                continue;
            // d3d9 pixel centres sit on integers, -0.5 maps texels 1:1
            float x0 = q.x0 - 0.5f, y0 = q.y0 - 0.5f, x1 = q.x1 - 0.5f, y1 = q.y1 - 0.5f;
            GuiSetVertex(verts[n + 0], x0, y0, q.u0, q.v0, q.color);
            GuiSetVertex(verts[n + 1], x1, y0, q.u1, q.v0, q.color);
            GuiSetVertex(verts[n + 2], x0, y1, q.u0, q.v1, q.color);
            GuiSetVertex(verts[n + 3], x1, y0, q.u1, q.v0, q.color);
            GuiSetVertex(verts[n + 4], x1, y1, q.u1, q.v1, q.color);
            GuiSetVertex(verts[n + 5], x0, y1, q.u0, q.v1, q.color);
            n += 6;
            if (n == batch * 6)
            {
                RwIm2DRenderPrimitive(rwPRIMTYPETRILIST, verts, n);
                n = 0;
            }
        }
        if (n)
            RwIm2DRenderPrimitive(rwPRIMTYPETRILIST, verts, n);
    }
    s_fontQuads.clear();
}

INT CGuiFont::DrawTextW(bool sprite, const WCHAR *text, INT count, RECT *rect, DWORD format, DWORD color)
{
    return Layout(text, count, rect, format, color, nullptr);
}

INT CGuiFont::DrawTextA(bool sprite, const char *text, INT count, RECT *rect, DWORD format, DWORD color)
{
    if (!text)
        return 0;
    ColorWalker walker;
    ColorWalker *colors = nullptr;
    const char *source = text;
    if (sprite && m_bColorTags)
    {
        // CFontWrapper::DrawTextA: lay out the stripped text, colour glyphs from the tagged one
        if (strlen(text) > 100000)
            return 0;
        strncpy_s(s_fontOriginalText, sizeof(s_fontOriginalText), text, _TRUNCATE);
        strncpy_s(s_fontStrippedText, sizeof(s_fontStrippedText), text, _TRUNCATE);
        FontAnsiToWide(s_fontOriginalText, s_fontWideText, 20000);
        ChatStripColorTags(s_fontStrippedText);
        source = s_fontStrippedText;
        count = (INT)strlen(s_fontStrippedText);
        walker.color = color;
        walker.cursor = 0;
        colors = &walker;
    }
    if (count < 0)
        count = (INT)strlen(source);
    if (count == 0)
        return 0;
    int length = MultiByteToWideChar(CP_ACP, 0, source, count, nullptr, 0);
    if (length <= 0)
        return 0;
    s_fontWideScratch.resize(length + 1);
    MultiByteToWideChar(CP_ACP, 0, source, count, s_fontWideScratch.data(), length);
    s_fontWideScratch[length] = 0;
    return Layout(s_fontWideScratch.data(), length, rect, format, color, colors);
}

// CFonts

CFonts::CFonts()
    : m_pFont(nullptr), m_pLittleFont(nullptr), m_pShadow(nullptr), m_pLittleShadow(nullptr), m_pLicensePlateFont(nullptr),
      m_szTempBuffer(nullptr), m_nFontHeight(0), m_nLittleFontHeight(0)
{
    m_szTempBuffer = (char *)calloc(1, 100001);
    Reset();
}

CFonts::~CFonts()
{
    delete m_pFont;
    delete m_pLittleFont;
    delete m_pShadow;
    delete m_pLittleShadow;
    delete m_pLicensePlateFont;
    free(m_szTempBuffer);
}

void CFonts::Reset()
{
    delete m_pFont;
    delete m_pLittleFont;
    delete m_pShadow;
    delete m_pLittleShadow;
    delete m_pLicensePlateFont;

    int height = FontGetHeight();
    int smallHeight = height - 2;
    int weight = FontGetWeight();
    const char *face = FontGetFace();
    m_pFont = new CGuiFont;
    m_pFont->Create(height, 0, weight, DEFAULT_CHARSET, ANTIALIASED_QUALITY, face);
    m_pFont->SetColorTags(true);
    m_pShadow = new CGuiFont;
    m_pShadow->Create(height, 0, weight, DEFAULT_CHARSET, ANTIALIASED_QUALITY, face);
    m_pLittleFont = new CGuiFont;
    m_pLittleFont->Create(smallHeight, 0, weight, DEFAULT_CHARSET, ANTIALIASED_QUALITY, face);
    m_pLittleFont->SetColorTags(true);
    m_pLittleShadow = new CGuiFont;
    m_pLittleShadow->Create(smallHeight, 0, weight, DEFAULT_CHARSET, ANTIALIASED_QUALITY, face);
    m_pLicensePlateFont = new CGuiFont;
    m_pLicensePlateFont->Create(38, 10, 700, DEFAULT_CHARSET, ANTIALIASED_QUALITY, "Arial");
    m_pLicensePlateFont->SetColorTags(true);
    m_nFontHeight = GetTextScreenSize("Y", 0).cy;
    m_nLittleFontHeight = GetLittleTextScreenSize("Y", 0).cy;
}

FontSize CFonts::GetTextScreenSize(const char *text, int format)
{
    FontSize size = {0, 0};
    if (strlen(text) > 100000)
        return size;
    strncpy_s(m_szTempBuffer, 100001, text, _TRUNCATE);
    ChatStripColorTags(m_szTempBuffer);
    RECT rect = {0, 0, 0, 0};
    m_pFont->DrawTextA(false, m_szTempBuffer, -1, &rect, format | DT_CALCRECT, 0xff000000);
    size.cx = rect.right - rect.left;
    size.cy = rect.bottom - rect.top;
    return size;
}

FontSize CFonts::GetLittleTextScreenSize(const char *text, int format)
{
    FontSize size = {0, 0};
    if (strlen(text) > 100000)
        return size;
    strncpy_s(m_szTempBuffer, 100001, text, _TRUNCATE);
    ChatStripColorTags(m_szTempBuffer);
    RECT rect = {0, 0, 0, 0};
    m_pLittleFont->DrawTextA(false, m_szTempBuffer, -1, &rect, format | DT_CALCRECT, 0xff000000);
    size.cx = rect.right - rect.left;
    size.cy = rect.bottom - rect.top;
    return size;
}

void CFonts::DrawText(const char *text, RECT rect, DWORD color, BOOL shadow)
{
    if (!text || !*text)
        return;
    if (shadow)
    {
        if (strlen(text) > 100000)
            return;
        strncpy_s(m_szTempBuffer, 100001, text, _TRUNCATE);
        ChatStripColorTags(m_szTempBuffer);
        int length = (int)strlen(m_szTempBuffer);
        --rect.top;
        m_pShadow->DrawTextA(true, m_szTempBuffer, length, &rect, DT_NOCLIP, 0xff000000);
        rect.top += 2;
        m_pShadow->DrawTextA(true, m_szTempBuffer, length, &rect, DT_NOCLIP, 0xff000000);
        --rect.top;
        --rect.left;
        m_pShadow->DrawTextA(true, m_szTempBuffer, length, &rect, DT_NOCLIP, 0xff000000);
        rect.left += 2;
        m_pShadow->DrawTextA(true, m_szTempBuffer, length, &rect, DT_NOCLIP, 0xff000000);
        --rect.left;
    }
    m_pFont->DrawTextA(true, text, -1, &rect, DT_NOCLIP, color);
}

void CFonts::DrawLittleText(const char *text, RECT rect, int format, DWORD color, BOOL shadow)
{
    if (!text || !*text)
        return;
    if (shadow)
    {
        if (strlen(text) > 100000)
            return;
        strncpy_s(m_szTempBuffer, 100001, text, _TRUNCATE);
        ChatStripColorTags(m_szTempBuffer);
        int length = (int)strlen(m_szTempBuffer);
        --rect.top;
        m_pLittleShadow->DrawTextA(true, m_szTempBuffer, length, &rect, format, 0xff000000);
        rect.top += 2;
        m_pLittleShadow->DrawTextA(true, m_szTempBuffer, length, &rect, format, 0xff000000);
        --rect.top;
        --rect.left;
        m_pLittleShadow->DrawTextA(true, m_szTempBuffer, length, &rect, format, 0xff000000);
        rect.left += 2;
        m_pLittleShadow->DrawTextA(true, m_szTempBuffer, length, &rect, format, 0xff000000);
        --rect.left;
    }
    m_pLittleFont->DrawTextA(true, text, -1, &rect, format, color);
}

void CFonts::DrawLicensePlateText(const char *text, RECT rect, DWORD color)
{
    if (!text || !*text)
        return;
    if (strlen(text) > 100000)
        return;
    strncpy_s(m_szTempBuffer, 100001, text, _TRUNCATE);
    ChatStripColorTags(m_szTempBuffer);
    int length = (int)strlen(m_szTempBuffer);
    const DWORD format = DT_NOCLIP | DT_CENTER | DT_VCENTER;
    rect.top -= 2;
    m_pLicensePlateFont->DrawTextA(true, m_szTempBuffer, length, &rect, format, 0xb4f0eee4);
    rect.top += 2;
    rect.left += 2;
    m_pLicensePlateFont->DrawTextA(true, m_szTempBuffer, length, &rect, format, 0xb4f0eee4);
    rect.left -= 2;
    rect.top += 2;
    m_pLicensePlateFont->DrawTextA(true, m_szTempBuffer, length, &rect, format, 0xb4f0eee4);
    rect.top -= 2;
    rect.left -= 2;
    m_pLicensePlateFont->DrawTextA(true, m_szTempBuffer, length, &rect, format, 0xb4f0eee4);
    rect.left += 2;
    m_pLicensePlateFont->DrawTextA(true, text, -1, &rect, format, color);
}

int FontGetHeight()
{
    int width = GuiScreenWidth(), height;
    if (width < 1024)
        height = 14;
    else if (width < 1400)
        height = 16;
    else if (width < 1600)
        height = 18;
    else
        height = 20;
    return height + g_guiSettings.fontSize * 2;
}

int FontGetDeathWindowHeight()
{
    int base = GuiScreenWidth() < 1024 ? 12 : 14;
    int adjusted = base + g_guiSettings.fontSize * 2;
    return adjusted < base ? base : adjusted;
}

int FontGetWeight()
{
    return g_guiSettings.fontWeight == 1 ? 400 : 700;
}

const char *FontGetFace()
{
    return g_guiSettings.fontFace[0] ? g_guiSettings.fontFace : "Arial";
}

int FontGetDialogHeight()
{
    return g_guiSettings.fontSize * 2 + 20;
}

static int IsHexDigit(char value)
{
    return (value >= '0' && value <= '9') || (value >= 'A' && value <= 'F') || (value >= 'a' && value <= 'f');
}

unsigned long ChatParseColorTag(const char *text)
{
    if (text[0] != '{')
        return 0xffffffff;
    for (int i = 1; i <= 6; i++)
        if (!IsHexDigit(text[i]))
            return 0xffffffff;
    if (text[7] != '}')
        return 0xffffffff;
    char digits[7];
    memcpy(digits, text + 1, 6);
    digits[6] = 0;
    return strtoul(digits, nullptr, 16);
}

void ChatStripColorTags(char *text)
{
    while (*text)
    {
        if (ChatParseColorTag(text) != 0xffffffff)
            memmove(text, text + 8, strlen(text + 8) + 1);
        else
            ++text;
    }
}
