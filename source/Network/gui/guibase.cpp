#include "guibase.h"
#include "fontrender.h"
#include "../../Renderer/sprite2d.h"
#include "../../Renderer/Sprite.h"
#include "../../Core/Pad.h"
#include "../../Maths/Rect.h"
#include "../../skeleton/skeleton.h"

#include <string.h>

// cpad DisablePlayerControls bit owned by the gui
#define DISABLE_CONTROLS_SAMP_GUI 0x200

GuiSettings g_guiSettings = {0, 0, "Arial", 10, FALSE, FALSE, 2};
GuiMouse g_guiMouse;
static int s_cursorMode;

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

void GuiSetCursorMode(int mode, BOOL immediately)
{
    if (mode != 0 && s_cursorMode == 0)
    {
        g_guiMouse.x = GuiScreenWidth() / 2.0f;
        g_guiMouse.y = GuiScreenHeight() / 2.0f;
    }
    s_cursorMode = mode;
    g_guiMouse.visible = mode != 0;
}

int GuiGetCursorMode()
{
    return s_cursorMode;
}

void GuiUpdateMouse()
{
    CPad *pad = CPad::GetPad(0);
    CMouseControllerState &ms = CPad::NewMouseControllerState;

    bool prev = g_guiMouse.left;
    g_guiMouse.leftPressed = g_guiMouse.leftReleased = g_guiMouse.leftDouble = false;
    g_guiMouse.wheel = 0.0f;
    if (ms.m_bWheelMovedUp)
        g_guiMouse.wheel = 1.0f;
    else if (ms.m_bWheelMovedDown)
        g_guiMouse.wheel = -1.0f;

    if (!s_cursorMode)
    {
        g_guiMouse.left = false;
        pad->DisablePlayerControls &= ~DISABLE_CONTROLS_SAMP_GUI;
        return;
    }

    g_guiMouse.x += ms.m_AmountMoved.x;
    g_guiMouse.y -= ms.m_AmountMoved.y;
    if (g_guiMouse.x < 0) g_guiMouse.x = 0;
    if (g_guiMouse.y < 0) g_guiMouse.y = 0;
    if (g_guiMouse.x > GuiScreenWidth() - 1) g_guiMouse.x = (float)GuiScreenWidth() - 1;
    if (g_guiMouse.y > GuiScreenHeight() - 1) g_guiMouse.y = (float)GuiScreenHeight() - 1;

    g_guiMouse.left = ms.m_bLeftButton != 0;
    g_guiMouse.leftPressed = g_guiMouse.left && !prev;
    g_guiMouse.leftReleased = !g_guiMouse.left && prev;
    if (g_guiMouse.leftPressed)
    {
        DWORD now = GetTickCount();
        g_guiMouse.leftDouble = now - g_guiMouse.lastClickTime < GetDoubleClickTime();
        g_guiMouse.lastClickTime = now;
    }
    // samp: the cursor owns the whole mouse (look, buttons, wheel), mode 2 also takes the keyboard
    ms.m_AmountMoved.x = ms.m_AmountMoved.y = 0.0f;
    ms.m_bLeftButton = ms.m_bRightButton = ms.m_bWheelMovedUp = ms.m_bWheelMovedDown = false;
    if (s_cursorMode == 2)
        pad->DisablePlayerControls |= DISABLE_CONTROLS_SAMP_GUI;
    else
        pad->DisablePlayerControls &= ~DISABLE_CONTROLS_SAMP_GUI;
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
