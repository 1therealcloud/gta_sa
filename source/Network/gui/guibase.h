#pragma once

// gui primitives drawn through the game's 2d path, the widgets live in dxutgui.h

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
// screen space vertex for rw im2d
void GuiSetVertex(RwIm2DVertex &vertex, float x, float y, float u, float v, DWORD argb);

// a png decoded to 0xAARRGGBB pixels, rw's png reader first, wic when it fails
struct GuiImage
{
    int width, height;
    std::vector<DWORD> pixels;
};
bool GuiLoadImage(const char *file, GuiImage &image);
// D3DXCreateTextureFromFileEx with default sizes: power of two, box filtered mip chain when mipmaps is set
RwRaster *GuiCreateRaster(const GuiImage &image, bool mipmaps);

// world to screen, false when behind the camera
bool GuiWorldToScreen(const RwV3d &world, float *sx, float *sy, float *depth = nullptr);

// the gui's mouse, once a frame: position from the system cursor, clicks and wheel from the window messages
struct GuiMouse
{
    float x, y;
    // samp's d3d cursor (ShowCursor), also gates the dialogs' mouse
    bool visible;
    bool left, leftPressed, leftReleased, leftDouble;
    // wheel notches this frame
    float wheel;
    DWORD lastClickTime;
};
extern GuiMouse g_guiMouse;

// samp's CGame::SetCursorMode: 0 game input, 1 keyboard off, 2 cursor with keyboard and camera off,
// 3 cursor with camera off, 4 camera off without cursor. back to 0 the input returns in GuiProcessInputEnabling
void GuiSetCursorMode(int mode, BOOL immediately);
int GuiGetCursorMode();
// samp's CGame::ProcessInputEnabling, every frame after the 2d stuff
void GuiProcessInputEnabling();
// samp's m_nInputEnableWaitFrames = 0 then ProcessInputEnabling
void GuiForceInputEnabling();
// samp's d3d ShowCursor
void GuiShowCursor(bool show);
// window mouse messages the frame's gui mouse is built from
void GuiMouseMessage(UINT message, WPARAM wparam, LPARAM lparam);
void GuiUpdateMouse();
// the system cursor in gui coordinates, and back
void GuiGetCursorPos(POINT *point);
void GuiSetMousePos(int x, int y);
// a mouse message's client coordinates in gui coordinates
POINT GuiMessagePoint(LPARAM lparam);
HWND GuiGetWindow();
// samp's hardware cursor: mouse.png in a 32x32 surface, hotspot 0,0
void GuiDrawCursor();
void GuiReleaseCursor();
bool GuiMouseIn(float x, float y, float w, float h);
void GuiDrawTriangle(float x0, float y0, float x1, float y1, float x2, float y2, DWORD argb);
