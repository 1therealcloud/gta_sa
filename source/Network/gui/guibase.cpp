#include "guibase.h"
#include "fontrender.h"
#include "../../Renderer/sprite2d.h"
#include "../../Renderer/Sprite.h"
#include "../../Core/Pad.h"
#include "../../Maths/Rect.h"
#include "../../skeleton/skeleton.h"
#include "../../win/win.h"

#include <string.h>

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
    g_guiMouse.visible = show;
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

void GuiDrawCursor()
{
    if (!g_guiMouse.visible)
        return;
    float x = (float)(int)g_guiMouse.x, y = (float)(int)g_guiMouse.y;
    CSprite2d::Draw2DPolygon(x + 1, y + 1, x + 1, y + 1, x + 1, y + 17, x + 13, y + 13, CRGBA(0, 0, 0, 200));
    CSprite2d::Draw2DPolygon(x, y, x, y, x, y + 15, x + 11, y + 11, CRGBA(255, 255, 255, 255));
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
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
