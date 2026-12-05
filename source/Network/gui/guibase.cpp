#include "guibase.h"
#include "../nethooks.h"
#include "../../win/osw.h"
#include "fontrender.h"
#include "../../Renderer/sprite2d.h"
#include "../../Renderer/Sprite.h"
#include "../../Core/Pad.h"
#include "../../Maths/Rect.h"
#include "../../skeleton/skeleton.h"
#include "../../win/win.h"

#include <rtpng.h>
#include <wincodec.h>
#include <string.h>

#pragma comment(lib, "windowscodecs.lib")

GuiSettings g_guiSettings = {0, 0, "Arial", 10, FALSE, FALSE, 2};
GuiMouse g_guiMouse;
static int s_cursorMode;
static int s_inputEnableWaitFrames;

int GuiScreenWidth()
{
    return RsGlobal.screenWidth;
}

int GuiScreenHeight()
{
    return RsGlobal.screenHeight;
}

void GuiDrawRect(float x, float y, float w, float h, DWORD argb)
{
    CRGBA color((argb >> 16) & 0xff, (argb >> 8) & 0xff, argb & 0xff, argb >> 24);
    CSprite2d::DrawRect(CRect(x, y, x + w, y + h), color);
    // DrawRect leaves vertex alpha off, the rest of the gui relies on it
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
}

void GuiDrawFrame(float x, float y, float w, float h, DWORD argb)
{
    GuiDrawRect(x, y, w, 1, argb);
    GuiDrawRect(x, y + h - 1, w, 1, argb);
    GuiDrawRect(x, y, 1, h, argb);
    GuiDrawRect(x + w - 1, y, 1, h, argb);
}

void GuiDrawTexture(RwTexture *texture, float x, float y, float w, float h, DWORD argb, float u0, float v0, float u1,
                    float v1)
{
    if (!texture)
        return;
    RwIm2DVertex verts[4];
    float z = CSprite2d::NearScreenZ, rz = CSprite2d::RecipNearClip;
    float px[4] = {x, x + w, x + w, x};
    float py[4] = {y, y, y + h, y + h};
    float pu[4] = {u0, u1, u1, u0};
    float pv[4] = {v0, v0, v1, v1};
    for (int i = 0; i < 4; i++)
    {
        RwIm2DVertexSetScreenX(&verts[i], px[i]);
        RwIm2DVertexSetScreenY(&verts[i], py[i]);
        RwIm2DVertexSetScreenZ(&verts[i], z);
        RwIm2DVertexSetRecipCameraZ(&verts[i], rz);
        RwIm2DVertexSetU(&verts[i], pu[i], rz);
        RwIm2DVertexSetV(&verts[i], pv[i], rz);
        RwIm2DVertexSetIntRGBA(&verts[i], (argb >> 16) & 0xff, (argb >> 8) & 0xff, argb & 0xff, argb >> 24);
    }
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)RwTextureGetRaster(texture));
    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEAR);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwIm2DRenderPrimitive(rwPRIMTYPETRIFAN, verts, 4);
}

bool GuiWorldToScreen(const RwV3d &world, float *sx, float *sy, float *depth)
{
    RwV3d out;
    float w, h;
    if (!CSprite::CalcScreenCoors(world, &out, &w, &h, true, true))
        return false;
    *sx = out.x;
    *sy = out.y;
    if (depth)
        *depth = out.z;
    return true;
}

HWND GuiGetWindow()
{
    return (HWND)PSGLOBAL(m_field0);
}

// the gui lays out in RsGlobal's screen size, samp in client pixels: the same unless they ever differ
static void GuiClientScale(float *sx, float *sy)
{
    RECT rect;
    GetClientRect(GuiGetWindow(), &rect);
    *sx = rect.right > 0 ? (float)GuiScreenWidth() / rect.right : 1.0f;
    *sy = rect.bottom > 0 ? (float)GuiScreenHeight() / rect.bottom : 1.0f;
}

POINT GuiMessagePoint(LPARAM lparam)
{
    float sx, sy;
    GuiClientScale(&sx, &sy);
    POINT point = {(LONG)((short)LOWORD(lparam) * sx), (LONG)((short)HIWORD(lparam) * sy)};
    return point;
}

void GuiGetCursorPos(POINT *point)
{
    GetCursorPos(point);
    ScreenToClient(GuiGetWindow(), point);
    float sx, sy;
    GuiClientScale(&sx, &sy);
    point->x = (LONG)(point->x * sx);
    point->y = (LONG)(point->y * sy);
}

void GuiSetMousePos(int x, int y)
{
    float sx, sy;
    GuiClientScale(&sx, &sy);
    POINT point = {(LONG)(x / sx), (LONG)(y / sy)};
    ClientToScreen(GuiGetWindow(), &point);
    SetCursorPos(point.x, point.y);
}

void GuiShowCursor(bool show)
{
    // the exclusive mouse eats windows' mouse messages: the pad makes it again for the new state
    if (g_guiMouse.visible != show)
        DIReleaseMouse();
    g_guiMouse.visible = show;
}

bool NetHook_GuiCursorVisible()
{
    return g_guiMouse.visible;
}

// samp: *(float *)0xb73424 = *(float *)0xb73428 = 0, CPad::ClearMouseHistory and maybe CPad::UpdatePads
static void GuiClearPadMouse(bool updatePads)
{
    CPad::NewMouseControllerState.m_AmountMoved.x = 0.0f;
    CPad::NewMouseControllerState.m_AmountMoved.y = 0.0f;
    CPad::GetPad(0)->ClearMouseHistory();
    if (updatePads)
        CPad::UpdatePads();
}

void GuiSetCursorMode(int mode, BOOL immediately)
{
    if (mode == 2)
    {
        // reapplied every call like samp's
        gbPadKeyboardDisabled = true;
        gbPadMouseDisabled = true;
        GuiClearPadMouse(true);
        gbMouseSetPosDisabled = true;
        GuiShowCursor(true);
        s_cursorMode = 2;
    }
    else if (mode == 1)
    {
        if (s_cursorMode != 1)
        {
            gbPadKeyboardDisabled = true;
            s_cursorMode = 1;
        }
    }
    else if (mode == 3)
    {
        if (s_cursorMode != 3)
        {
            gbPadMouseDisabled = true;
            GuiClearPadMouse(true);
            gbMouseSetPosDisabled = true;
            GuiShowCursor(true);
            s_cursorMode = 3;
        }
    }
    else if (mode == 4)
    {
        if (s_cursorMode != 4)
        {
            CPad::PCTempMouseControllerState.m_fWheelMoved = 0.0f;
            CPad::PCTempMouseControllerState.m_AmountMoved.x = 0.0f;
            CPad::PCTempMouseControllerState.m_AmountMoved.y = 0.0f;
            gbPadMousePointersDisabled = true;
            GuiClearPadMouse(true);
            gbMouseSetPosDisabled = true;
            s_cursorMode = 4;
        }
    }
    else if (mode == 0 && s_cursorMode != 0)
    {
        s_inputEnableWaitFrames = immediately ? 0 : 10;
        GuiShowCursor(false);
        s_cursorMode = 0;
    }
}

int GuiGetCursorMode()
{
    return s_cursorMode;
}

void GuiProcessInputEnabling()
{
    if (s_cursorMode != 0)
        return;
    if (s_inputEnableWaitFrames == 0)
    {
        gbPadKeyboardDisabled = false;
        gbPadMouseDisabled = false;
        gbPadMousePointersDisabled = false;
        // one read swallows what the mouse moved under the cursor
        GuiClearPadMouse(true);
        GuiClearPadMouse(false);
        gbMouseSetPosDisabled = false;
        GuiShowCursor(false);
        --s_inputEnableWaitFrames;
    }
    else if (s_inputEnableWaitFrames > 0)
        --s_inputEnableWaitFrames;
}

void GuiForceInputEnabling()
{
    s_inputEnableWaitFrames = 0;
    GuiProcessInputEnabling();
}

// left button and wheel messages since the last frame
static bool s_mouseDown, s_mouseUp, s_mouseDouble, s_mouseLeft;
static int s_mouseWheel;

void GuiMouseMessage(UINT message, WPARAM wparam, LPARAM lparam)
{
    switch (message)
    {
    case WM_LBUTTONDOWN:
        s_mouseDown = s_mouseLeft = true;
        break;
    case WM_LBUTTONDBLCLK:
        s_mouseDown = s_mouseDouble = s_mouseLeft = true;
        break;
    case WM_LBUTTONUP:
        s_mouseUp = true;
        s_mouseLeft = false;
        break;
    case WM_MOUSEWHEEL:
        // dxut's whole notches per message
        s_mouseWheel += (short)HIWORD(wparam) / WHEEL_DELTA;
        break;
    }
}

void GuiUpdateMouse()
{
    POINT point;
    GuiGetCursorPos(&point);
    if (point.x < 0)
        point.x = 0;
    if (point.y < 0)
        point.y = 0;
    if (point.x > GuiScreenWidth() - 1)
        point.x = GuiScreenWidth() - 1;
    if (point.y > GuiScreenHeight() - 1)
        point.y = GuiScreenHeight() - 1;
    g_guiMouse.x = (float)point.x;
    g_guiMouse.y = (float)point.y;
    g_guiMouse.left = s_mouseLeft;
    g_guiMouse.leftPressed = s_mouseDown;
    g_guiMouse.leftDouble = s_mouseDouble;
    g_guiMouse.leftReleased = s_mouseUp;
    g_guiMouse.wheel = (float)s_mouseWheel;
    s_mouseDown = s_mouseUp = s_mouseDouble = false;
    s_mouseWheel = 0;
}

void GuiSetVertex(RwIm2DVertex &vertex, float x, float y, float u, float v, DWORD argb)
{
    float rz = CSprite2d::RecipNearClip;
    RwIm2DVertexSetScreenX(&vertex, x);
    RwIm2DVertexSetScreenY(&vertex, y);
    RwIm2DVertexSetScreenZ(&vertex, CSprite2d::NearScreenZ);
    RwIm2DVertexSetRecipCameraZ(&vertex, rz);
    RwIm2DVertexSetU(&vertex, u, rz);
    RwIm2DVertexSetV(&vertex, v, rz);
    RwIm2DVertexSetIntRGBA(&vertex, (argb >> 16) & 0xff, (argb >> 8) & 0xff, argb & 0xff, argb >> 24);
}

static bool LoadImageRw(const char *file, GuiImage &image)
{
    if (GetFileAttributesA(file) == INVALID_FILE_ATTRIBUTES)
        return false;
    RwImage *rw = RtPNGImageRead(file);
    if (!rw)
        return false;
    int w = RwImageGetWidth(rw), h = RwImageGetHeight(rw), depth = RwImageGetDepth(rw), stride = RwImageGetStride(rw);
    RwUInt8 *pixels = RwImageGetPixels(rw);
    RwRGBA *palette = RwImageGetPalette(rw);
    if (!pixels || w <= 0 || h <= 0 || !(depth == 32 || (depth == 8 && palette)))
    {
        RwImageDestroy(rw);
        return false;
    }
    image.width = w;
    image.height = h;
    image.pixels.resize(w * h);
    for (int y = 0; y < h; y++)
    {
        const RwUInt8 *row = pixels + y * stride;
        for (int x = 0; x < w; x++)
        {
            RwRGBA c = depth == 32 ? ((const RwRGBA *)row)[x] : palette[row[x]];
            image.pixels[y * w + x] = ((DWORD)c.alpha << 24) | ((DWORD)c.red << 16) | ((DWORD)c.green << 8) | c.blue;
        }
    }
    RwImageDestroy(rw);
    return true;
}

static bool LoadImageWic(const char *file, GuiImage &image)
{
    HRESULT init = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    bool ok = false;
    IWICImagingFactory *factory = nullptr;
    IWICBitmapDecoder *decoder = nullptr;
    IWICBitmapFrameDecode *frame = nullptr;
    IWICFormatConverter *converter = nullptr;
    wchar_t path[MAX_PATH];
    UINT w = 0, h = 0;
    if (MultiByteToWideChar(CP_ACP, 0, file, -1, path, MAX_PATH) &&
        SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory))) &&
        SUCCEEDED(factory->CreateDecoderFromFilename(path, nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &decoder)) &&
        SUCCEEDED(decoder->GetFrame(0, &frame)) && SUCCEEDED(factory->CreateFormatConverter(&converter)) &&
        SUCCEEDED(converter->Initialize(frame, GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, nullptr, 0.0,
                                        WICBitmapPaletteTypeCustom)) &&
        SUCCEEDED(converter->GetSize(&w, &h)) && w && h)
    {
        image.width = (int)w;
        image.height = (int)h;
        image.pixels.resize(w * h);
        ok = SUCCEEDED(converter->CopyPixels(nullptr, w * 4, w * h * 4, (BYTE *)image.pixels.data()));
    }
    if (converter)
        converter->Release();
    if (frame)
        frame->Release();
    if (decoder)
        decoder->Release();
    if (factory)
        factory->Release();
    if (SUCCEEDED(init))
        CoUninitialize();
    return ok;
}

bool GuiLoadImage(const char *file, GuiImage &image)
{
    return LoadImageRw(file, image) || LoadImageWic(file, image);
}

static int GuiNextPow2(int v)
{
    int p = 1;
    while (p < v)
        p <<= 1;
    return p;
}

// d3dx triangle filter approximated with a bilinear stretch, only hit by non power of two files
static void GuiResample(const GuiImage &image, int w, int h, std::vector<DWORD> &out)
{
    out.resize(w * h);
    for (int y = 0; y < h; y++)
    {
        float fy = (y + 0.5f) * image.height / h - 0.5f;
        int y0 = (int)floorf(fy);
        float ty = fy - y0;
        int ya = y0 < 0 ? 0 : (y0 >= image.height ? image.height - 1 : y0);
        int yb = y0 + 1 >= image.height ? image.height - 1 : (y0 + 1 < 0 ? 0 : y0 + 1);
        for (int x = 0; x < w; x++)
        {
            float fx = (x + 0.5f) * image.width / w - 0.5f;
            int x0 = (int)floorf(fx);
            float tx = fx - x0;
            int xa = x0 < 0 ? 0 : (x0 >= image.width ? image.width - 1 : x0);
            int xb = x0 + 1 >= image.width ? image.width - 1 : (x0 + 1 < 0 ? 0 : x0 + 1);
            DWORD c00 = image.pixels[ya * image.width + xa], c10 = image.pixels[ya * image.width + xb];
            DWORD c01 = image.pixels[yb * image.width + xa], c11 = image.pixels[yb * image.width + xb];
            DWORD result = 0;
            for (int shift = 0; shift < 32; shift += 8)
            {
                float a = (float)((c00 >> shift) & 0xff) * (1 - tx) + (float)((c10 >> shift) & 0xff) * tx;
                float b = (float)((c01 >> shift) & 0xff) * (1 - tx) + (float)((c11 >> shift) & 0xff) * tx;
                result |= (DWORD)(a * (1 - ty) + b * ty + 0.5f) << shift;
            }
            out[y * w + x] = result;
        }
    }
}

RwRaster *GuiCreateRaster(const GuiImage &image, bool mipmaps)
{
    if (image.width <= 0 || image.height <= 0)
        return nullptr;
    int w = GuiNextPow2(image.width), h = GuiNextPow2(image.height);
    std::vector<DWORD> level;
    if (w == image.width && h == image.height)
        level = image.pixels;
    else
        GuiResample(image, w, h, level);
    RwRaster *raster =
        RwRasterCreate(w, h, 32, rwRASTERTYPETEXTURE | rwRASTERFORMAT8888 | (mipmaps ? rwRASTERFORMATMIPMAP : 0));
    if (!raster)
        return nullptr;
    int levels = RwRasterGetNumLevels(raster);
    for (int i = 0; i < levels; i++)
    {
        RwUInt8 *pixels = RwRasterLock(raster, (RwUInt8)i, rwRASTERLOCKWRITE);
        if (pixels)
        {
            int stride = RwRasterGetStride(raster);
            for (int y = 0; y < h; y++)
                memcpy(pixels + y * stride, &level[y * w], w * 4);
            RwRasterUnlock(raster);
        }
        if (i + 1 == levels)
            break;
        // D3DX_FILTER_BOX for the next level
        int nw = w > 1 ? w / 2 : 1, nh = h > 1 ? h / 2 : 1;
        std::vector<DWORD> next(nw * nh);
        for (int y = 0; y < nh; y++)
            for (int x = 0; x < nw; x++)
            {
                int x0 = x * 2, y0 = y * 2;
                int x1 = x0 + 1 < w ? x0 + 1 : x0, y1 = y0 + 1 < h ? y0 + 1 : y0;
                DWORD c[4] = {level[y0 * w + x0], level[y0 * w + x1], level[y1 * w + x0], level[y1 * w + x1]};
                DWORD result = 0;
                for (int shift = 0; shift < 32; shift += 8)
                {
                    DWORD sum = 2;
                    for (int k = 0; k < 4; k++)
                        sum += (c[k] >> shift) & 0xff;
                    result |= (sum / 4) << shift;
                }
                next[y * nw + x] = result;
            }
        level.swap(next);
        w = nw;
        h = nh;
    }
    return raster;
}

static RwRaster *s_cursorRaster;
static bool s_cursorLoaded;

void GuiReleaseCursor()
{
    if (s_cursorRaster)
        RwRasterDestroy(s_cursorRaster);
    s_cursorRaster = nullptr;
    s_cursorLoaded = false;
}

void GuiDrawCursor()
{
    if (!g_guiMouse.visible)
        return;
    if (!s_cursorLoaded)
    {
        s_cursorLoaded = true;
        // D3DXLoadSurfaceFromFile into 32x32 with D3DX_FILTER_NONE: crops, pads with transparent black
        GuiImage file;
        if (GuiLoadImage("mouse.png", file))
        {
            GuiImage surface;
            surface.width = surface.height = 32;
            surface.pixels.assign(32 * 32, 0);
            for (int y = 0; y < 32 && y < file.height; y++)
                for (int x = 0; x < 32 && x < file.width; x++)
                    surface.pixels[y * 32 + x] = file.pixels[y * file.width + x];
            s_cursorRaster = GuiCreateRaster(surface, false);
        }
    }
    if (!s_cursorRaster)
        return;
    // hardware cursor, hotspot 0,0, drawn 1:1
    float x = (float)(int)g_guiMouse.x - 0.5f, y = (float)(int)g_guiMouse.y - 0.5f;
    RwIm2DVertex verts[4];
    GuiSetVertex(verts[0], x, y, 0.0f, 0.0f, 0xffffffff);
    GuiSetVertex(verts[1], x + 32, y, 1.0f, 0.0f, 0xffffffff);
    GuiSetVertex(verts[2], x + 32, y + 32, 1.0f, 1.0f, 0xffffffff);
    GuiSetVertex(verts[3], x, y + 32, 0.0f, 1.0f, 0xffffffff);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)s_cursorRaster);
    RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERNEAREST);
    RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSCLAMP);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwIm2DRenderPrimitive(rwPRIMTYPETRIFAN, verts, 4);
}

bool GuiMouseIn(float x, float y, float w, float h)
{
    return g_guiMouse.visible && g_guiMouse.x >= x && g_guiMouse.y >= y && g_guiMouse.x < x + w && g_guiMouse.y < y + h;
}

void GuiDrawTriangle(float x0, float y0, float x1, float y1, float x2, float y2, DWORD argb)
{
    CRGBA color((argb >> 16) & 0xff, (argb >> 8) & 0xff, argb & 0xff, argb >> 24);
    CSprite2d::Draw2DPolygon(x0, y0, x0, y0, x1, y1, x2, y2, color);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
}
