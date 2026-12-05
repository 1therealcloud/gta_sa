#pragma once

// gui primitives drawn through the game's 2d path, the widgets live in guicontrols.h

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
void GuiDrawTriangle(float x0, float y0, float x1, float y1, float x2, float y2, DWORD argb);
