#include "fontrender.h"
#include "guibase.h"
#include "../../Renderer/sprite2d.h"

#include <string.h>
#include <stdlib.h>

CFontRender *pDefaultFont;

#define FONT_BATCH_GLYPHS 256

static RwIm2DVertex s_fontVerts[FONT_BATCH_GLYPHS * 6];
static int s_fontVertCount;

static int NextPow2(int v)
{
    int p = 64;
    while (p < v)
        p <<= 1;
    return p;
}

CGuiFont::CGuiFont() : m_pTexture(nullptr), m_nAtlasW(0), m_nAtlasH(0), m_nCellH(0), m_nLineHeight(0)
{
    memset(m_nAdvance, 0, sizeof(m_nAdvance));
}

CGuiFont::~CGuiFont()
{
    Release();
}

void CGuiFont::Release()
{
    if (m_pTexture)
    {
        RwTextureDestroy(m_pTexture);
        m_pTexture = nullptr;
    }
}

bool CGuiFont::Create(const char *face, int height, int weight)
{
    Release();

    HDC dc = CreateCompatibleDC(nullptr);
    if (!dc)
        return false;

    // samp passed the height straight to D3DXCreateFont, which is a cell height
    HFONT font = CreateFontA(height, 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                             CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, face);
    HGDIOBJ oldFont = SelectObject(dc, font);

    TEXTMETRICA tm;
    GetTextMetricsA(dc, &tm);
    m_nCellH = tm.tmHeight + 2;
    m_nLineHeight = tm.tmHeight;

    // lay out cells for chars 32..255
    int widths[256] = {0};
    int x = 1, y = 1, rowW = 512;
    for (int c = 32; c < 256; c++)
    {
        char ch = (char)c;
        SIZE sz;
        GetTextExtentPoint32A(dc, &ch, 1, &sz);
        m_nAdvance[c] = (short)sz.cx;
        // leave room for overhang of italic or bold glyphs
        widths[c] = sz.cx + tm.tmOverhang + 2;
        if (x + widths[c] + 1 > rowW)
        {
            x = 1;
            y += m_nCellH + 1;
        }
        m_nCellX[c] = (short)x;
        m_nCellY[c] = (short)y;
        m_nCellW[c] = (short)widths[c];
        x += widths[c] + 1;
    }
    m_nAtlasW = rowW;
    m_nAtlasH = NextPow2(y + m_nCellH + 1);
    m_nAdvance['\t'] = m_nAdvance[' '] * 4;

    BITMAPINFO bmi;
    memset(&bmi, 0, sizeof(bmi));
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = m_nAtlasW;
    bmi.bmiHeader.biHeight = -m_nAtlasH;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    DWORD *bits = nullptr;
    HBITMAP bitmap = CreateDIBSection(dc, &bmi, DIB_RGB_COLORS, (void **)&bits, nullptr, 0);
    HGDIOBJ oldBitmap = SelectObject(dc, bitmap);
    memset(bits, 0, m_nAtlasW * m_nAtlasH * 4);
    SetTextColor(dc, RGB(255, 255, 255));
    SetBkMode(dc, TRANSPARENT);
    for (int c = 32; c < 256; c++)
    {
        char ch = (char)c;
        TextOutA(dc, m_nCellX[c] + 1, m_nCellY[c] + 1, &ch, 1);
    }
    GdiFlush();

    RwRaster *raster = RwRasterCreate(m_nAtlasW, m_nAtlasH, 32, rwRASTERTYPETEXTURE | rwRASTERFORMAT8888);
    if (raster)
    {
        RwUInt8 *pixels = RwRasterLock(raster, 0, rwRASTERLOCKWRITE);
        if (pixels)
        {
            int stride = RwRasterGetStride(raster);
            for (int py = 0; py < m_nAtlasH; py++)
            {
                DWORD *dst = (DWORD *)(pixels + py * stride);
                const DWORD *src = bits + py * m_nAtlasW;
                for (int px = 0; px < m_nAtlasW; px++)
                {
                    // gdi greyscale coverage becomes alpha on white
                    DWORD v = src[px];
                    DWORD a = ((v & 0xff) + ((v >> 8) & 0xff) + ((v >> 16) & 0xff)) / 3;
                    dst[px] = (a << 24) | 0x00ffffff;
                }
            }
            RwRasterUnlock(raster);
        }
        m_pTexture = RwTextureCreate(raster);
        if (m_pTexture)
            RwTextureSetFilterMode(m_pTexture, rwFILTERNEAREST);
    }

    SelectObject(dc, oldBitmap);
    SelectObject(dc, oldFont);
    DeleteObject(bitmap);
    DeleteObject(font);
    DeleteDC(dc);
    return m_pTexture != nullptr;
}

SIZE CGuiFont::MeasureText(const char *text, int length, bool colorTags) const
{
    SIZE size = {0, 0};
    if (!text)
        return size;
    if (length < 0)
        length = (int)strlen(text);
    int line = 0, lines = 1;
    for (int i = 0; i < length; i++)
    {
        unsigned char c = (unsigned char)text[i];
        if (c == '\n')
        {
            if (line > size.cx)
                size.cx = line;
            line = 0;
            lines++;
            continue;
        }
        if (colorTags && c == '{' && i + 7 < length + 1 && ChatParseColorTag(text + i) != 0xffffffff)
        {
            i += 7;
            continue;
        }
        line += m_nAdvance[c];
    }
    if (line > size.cx)
        size.cx = line;
    size.cy = lines * m_nLineHeight;
    return size;
}

void CGuiFont::Flush()
{
    if (!s_fontVertCount || !m_pTexture)
    {
        s_fontVertCount = 0;
        return;
    }
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)RwTextureGetRaster(m_pTexture));
    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERNEAREST);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwIm2DRenderPrimitive(rwPRIMTYPETRILIST, s_fontVerts, s_fontVertCount);
    s_fontVertCount = 0;
}

void CGuiFont::AddGlyph(unsigned char c, float x, float y, DWORD color)
{
    if (c < 32 || !m_pTexture)
        return;
    if (s_fontVertCount + 6 > FONT_BATCH_GLYPHS * 6)
        Flush();

    // half texel offset maps texels to pixels 1:1 on d3d9
    // glyphs sit one texel into their cell, so this lands them where d3dx drew them
    float x0 = x - 1.5f, y0 = y - 1.5f;
    float x1 = x0 + m_nCellW[c], y1 = y0 + m_nCellH;
    float u0 = (float)m_nCellX[c] / m_nAtlasW, v0 = (float)m_nCellY[c] / m_nAtlasH;
    float u1 = (float)(m_nCellX[c] + m_nCellW[c]) / m_nAtlasW, v1 = (float)(m_nCellY[c] + m_nCellH) / m_nAtlasH;
    float z = CSprite2d::NearScreenZ, rz = CSprite2d::RecipNearClip;
    RwUInt8 a = (RwUInt8)(color >> 24), r = (RwUInt8)(color >> 16), g = (RwUInt8)(color >> 8), b = (RwUInt8)color;

    float px[6] = {x0, x1, x1, x0, x1, x0};
    float py[6] = {y0, y0, y1, y0, y1, y1};
    float pu[6] = {u0, u1, u1, u0, u1, u0};
    float pv[6] = {v0, v0, v1, v0, v1, v1};
    for (int i = 0; i < 6; i++)
    {
        RwIm2DVertex *v = &s_fontVerts[s_fontVertCount++];
        RwIm2DVertexSetScreenX(v, px[i]);
        RwIm2DVertexSetScreenY(v, py[i]);
        RwIm2DVertexSetScreenZ(v, z);
        RwIm2DVertexSetRecipCameraZ(v, rz);
        RwIm2DVertexSetU(v, pu[i], rz);
        RwIm2DVertexSetV(v, pv[i], rz);
        RwIm2DVertexSetIntRGBA(v, r, g, b, a);
    }
}

float CGuiFont::DrawText(const char *text, float x, float y, DWORD color, bool colorTags, int length)
{
    if (!text || !m_pTexture)
        return x;
    if (length < 0)
        length = (int)strlen(text);
    float startX = x;
    DWORD alpha = color & 0xff000000;
    for (int i = 0; i < length; i++)
    {
        unsigned char c = (unsigned char)text[i];
        if (c == '\n')
        {
            x = startX;
            y += m_nLineHeight;
            continue;
        }
        if (colorTags && c == '{')
        {
            unsigned long tag = ChatParseColorTag(text + i);
            if (tag != 0xffffffff)
            {
                color = alpha | (tag & 0xffffff);
                i += 7;
                continue;
            }
        }
        AddGlyph(c, x, y, color);
        x += m_nAdvance[c];
    }
    Flush();
    return x;
}

void CGuiFont::DrawTextRect(const char *text, const RECT &rect, DWORD color, DWORD format, bool shadow)
{
    bool tags = !(format & GUI_DT_NOCOLORTAGS);
    SIZE size = MeasureText(text, -1, tags);
    float y = (float)rect.top;
    if (format & GUI_DT_VCENTER)
        y = rect.top + ((rect.bottom - rect.top) - size.cy) / 2.0f;
    else if (format & GUI_DT_BOTTOM)
        y = (float)(rect.bottom - size.cy);

    // per line horizontal alignment
    const char *line = text;
    while (line)
    {
        const char *end = strchr(line, '\n');
        int len = end ? (int)(end - line) : (int)strlen(line);
        float x = (float)rect.left;
        if (format & (GUI_DT_CENTER | GUI_DT_RIGHT))
        {
            int w = MeasureText(line, len, tags).cx;
            if (format & GUI_DT_CENTER)
                x = rect.left + ((rect.right - rect.left) - w) / 2.0f;
            else
                x = (float)(rect.right - w);
        }
        x = (float)(int)x;
        if (shadow)
        {
            // samp's shadow pass drew the plain text in black at 1px offsets
            DWORD black = color & 0xff000000;
            char plain[1024];
            int n = len < 1023 ? len : 1023;
            memcpy(plain, line, n);
            plain[n] = 0;
            if (tags)
                ChatStripColorTags(plain);
            DrawText(plain, x + 1, y, black, false);
            DrawText(plain, x - 1, y, black, false);
            DrawText(plain, x, y + 1, black, false);
            DrawText(plain, x, y - 1, black, false);
        }
        DrawText(line, x, y, color, tags, len);
        y += m_nLineHeight;
        line = end ? end + 1 : nullptr;
    }
}

CFontRender::CFontRender()
    : m_pFont(nullptr), m_pSmallFont(nullptr), m_pDeathFont(nullptr), m_pPlateFont(nullptr), m_pDialogFont(nullptr), m_nFontHeight(0),
      m_nSmallFontHeight(0)
{
    CreateFonts();
}

CFontRender::~CFontRender()
{
    DestroyFonts();
}

void CFontRender::CreateFonts()
{
    DestroyFonts();
    int height = FontGetHeight();
    int smallHeight = height - 2;
    int weight = FontGetWeight();
    m_pFont = new CGuiFont;
    m_pFont->Create(FontGetFace(), height, weight);
    m_pSmallFont = new CGuiFont;
    m_pSmallFont->Create(FontGetFace(), smallHeight, weight);
    m_pDeathFont = new CGuiFont;
    m_pDeathFont->Create(FontGetFace(), FontGetDeathWindowHeight(), weight);
    m_pPlateFont = new CGuiFont;
    m_pPlateFont->Create("Arial", 38, 700);
    m_pDialogFont = new CGuiFont;
    m_pDialogFont->Create(FontGetFace(), FontGetDialogHeight(), weight);
    m_nFontHeight = m_pFont->GetHeight();
    m_nSmallFontHeight = m_pSmallFont->GetHeight();
}

void CFontRender::DestroyFonts()
{
    delete m_pFont;
    delete m_pSmallFont;
    delete m_pDeathFont;
    delete m_pPlateFont;
    delete m_pDialogFont;
    m_pFont = m_pSmallFont = m_pDeathFont = m_pPlateFont = m_pDialogFont = nullptr;
}

SIZE CFontRender::MeasureText(const char *text, DWORD format)
{
    return m_pFont->MeasureText(text, -1, !(format & GUI_DT_NOCOLORTAGS));
}

SIZE CFontRender::MeasureSmallerText(const char *text, DWORD format)
{
    return m_pSmallFont->MeasureText(text, -1, !(format & GUI_DT_NOCOLORTAGS));
}

void CFontRender::RenderText(const char *text, RECT rect, DWORD color, BOOL shadow, DWORD format)
{
    m_pFont->DrawTextRect(text, rect, color, format, shadow != FALSE);
}

void CFontRender::RenderSmallerText(const char *text, RECT rect, DWORD color, BOOL shadow, DWORD format)
{
    m_pSmallFont->DrawTextRect(text, rect, color, format, shadow != FALSE);
}

DWORD FontDarkenColor(DWORD color, BYTE amount)
{
    int r = (int)((color >> 16) & 0xff) - amount, g = (int)((color >> 8) & 0xff) - amount, b = (int)(color & 0xff) - amount;
    if (r < 0) r = 0;
    if (g < 0) g = 0;
    if (b < 0) b = 0;
    return (color & 0xff000000) | (r << 16) | (g << 8) | b;
}

DWORD FontLightenColor(DWORD color, BYTE amount)
{
    int r = (int)((color >> 16) & 0xff) + amount, g = (int)((color >> 8) & 0xff) + amount, b = (int)(color & 0xff) + amount;
    if (r > 255) r = 255;
    if (g > 255) g = 255;
    if (b > 255) b = 255;
    return (color & 0xff000000) | (r << 16) | (g << 8) | b;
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
