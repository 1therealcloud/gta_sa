#include "objectmaterialtext.h"
#include "fontrender.h"

#include <string.h>

CObjectMaterialText *pObjectMaterialText;

CObjectMaterialText::CObjectMaterialText()
{
}

CObjectMaterialText::~CObjectMaterialText()
{
}

void CObjectMaterialText::GetMaterialSize(BYTE materialSize, int *width, int *height)
{
    static const int sizes[14][2] = {{32, 32},   {64, 32},   {64, 64},   {128, 32},  {128, 64},  {128, 128}, {256, 32},
                                     {256, 64},  {256, 128}, {256, 256}, {512, 64},  {512, 128}, {512, 256}, {512, 512}};
    int index = materialSize / 10 - 1;
    if (index < 0 || index > 13)
        index = 7;
    *width = sizes[index][0];
    *height = sizes[index][1];
}

RwTexture *CObjectMaterialText::Create(const char *text, const char *fontFace, BYTE fontSize, BYTE materialSize,
                                       DWORD fontColor, DWORD backgroundColor, BYTE bold, BYTE align)
{
    int width, height;
    GetMaterialSize(materialSize, &width, &height);

    HDC dc = CreateCompatibleDC(nullptr);
    if (!dc)
        return nullptr;
    BITMAPINFO bmi;
    memset(&bmi, 0, sizeof(bmi));
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = width;
    bmi.bmiHeader.biHeight = -height;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    DWORD *bits = nullptr;
    HBITMAP bitmap = CreateDIBSection(dc, &bmi, DIB_RGB_COLORS, (void **)&bits, nullptr, 0);
    if (!bitmap)
    {
        DeleteDC(dc);
        return nullptr;
    }
    HGDIOBJ oldBitmap = SelectObject(dc, bitmap);
    HFONT font = CreateFontA(fontSize, 0, 0, 0, bold ? FW_BOLD : FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                             OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH,
                             fontFace && *fontFace ? fontFace : "Arial");
    HGDIOBJ oldFont = SelectObject(dc, font);

    // white coverage mask, coloured while copying into the raster
    memset(bits, 0, width * height * 4);
    SetTextColor(dc, RGB(255, 255, 255));
    SetBkMode(dc, TRANSPARENT);
    char plain[2048];
    strncpy_s(plain, text ? text : "", _TRUNCATE);
    ChatStripColorTags(plain);
    UINT format = DT_NOCLIP | DT_VCENTER;
    if (align == OBJECT_MATERIAL_TEXT_ALIGN_CENTER)
        format |= DT_CENTER;
    else if (align == OBJECT_MATERIAL_TEXT_ALIGN_RIGHT)
        format |= DT_RIGHT;
    // vertical centring of multiple lines needs the measured block height
    RECT measure = {0, 0, width, height};
    DrawTextA(dc, plain, -1, &measure, (format & ~DT_VCENTER) | DT_CALCRECT);
    int blockH = measure.bottom - measure.top;
    RECT rect = {0, (height - blockH) / 2, width, (height - blockH) / 2 + blockH};
    DrawTextA(dc, plain, -1, &rect, format & ~DT_VCENTER);
    GdiFlush();

    RwTexture *texture = nullptr;
    RwRaster *raster = RwRasterCreate(width, height, 32, rwRASTERTYPETEXTURE | rwRASTERFORMAT8888);
    if (raster)
    {
        RwUInt8 *pixels = RwRasterLock(raster, 0, rwRASTERLOCKWRITE);
        if (pixels)
        {
            int stride = RwRasterGetStride(raster);
            float fa = (fontColor >> 24) / 255.0f;
            for (int y = 0; y < height; y++)
            {
                DWORD *dst = (DWORD *)(pixels + y * stride);
                const DWORD *src = bits + y * width;
                for (int x = 0; x < width; x++)
                {
                    // blend the text over the background colour
                    DWORD v = src[x];
                    float cov = (((v & 0xff) + ((v >> 8) & 0xff) + ((v >> 16) & 0xff)) / 3) / 255.0f * fa;
                    DWORD out = 0;
                    for (int shift = 0; shift < 32; shift += 8)
                    {
                        float f = (float)((fontColor >> shift) & 0xff), b = (float)((backgroundColor >> shift) & 0xff);
                        if (shift == 24)
                            f = 255.0f;
                        DWORD c = (DWORD)(b + (f - b) * cov);
                        out |= (c > 255 ? 255 : c) << shift;
                    }
                    dst[x] = out;
                }
            }
            RwRasterUnlock(raster);
        }
        texture = RwTextureCreate(raster);
        if (texture)
            RwTextureSetFilterMode(texture, rwFILTERLINEAR);
        else
            RwRasterDestroy(raster);
    }

    SelectObject(dc, oldFont);
    SelectObject(dc, oldBitmap);
    DeleteObject(font);
    DeleteObject(bitmap);
    DeleteDC(dc);
    return texture;
}
