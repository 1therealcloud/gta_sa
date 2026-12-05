#pragma once

#include <windows.h>
#include <rwcore.h>
#include <stdint.h>

#define MAX_TEXT_DRAW_LINE 800

#pragma pack(push, 1)
// wire layout of RPC_ShowTextDraw
struct TextDrawTransmit
{
    uint8_t flags;  // 1 box, 2 left, 4 right, 8 center, 16 proportional
    float letterWidth, letterHeight;
    uint32_t letterColor;
    float lineWidth, lineHeight;
    uint32_t boxColor;
    uint8_t shadow, outline;
    uint32_t backgroundColor;
    uint8_t style, selectable;
    float x, y;
    int16_t model;
    float rotation[3];
    float zoom;
    int16_t vehicleColor1, vehicleColor2;
};
#pragma pack(pop)

struct TextDrawData
{
    float letterWidth, letterHeight;
    DWORD letterColor;
    BYTE centered, box;
    float lineWidth, lineHeight;
    DWORD boxColor;
    BYTE proportional;
    DWORD backgroundColor;
    BYTE shadow, outline, alignLeft, alignRight;
    DWORD style;
    float x, y;
    BYTE selectable;
    short model;
    float rotation[3];
    float zoom;
    short vehicleColor1, vehicleColor2;
};

// colors are in the byte order of CRGBA, as samp sends them

class CTextDraw
{
public:
    char m_szText[MAX_TEXT_DRAW_LINE + 1];
    char m_szString[MAX_TEXT_DRAW_LINE * 4];
    TextDrawData m_data;
    bool m_bHasKeyCodes;
    bool m_bHasSelectableRect;
    RECT m_rcSelectable;
    bool m_bHovered;
    DWORD m_dwHoverColor;
    RwTexture *m_pTexture;  // style 4 sprite or style 5 preview
    bool m_bOwnsTexture;
    bool m_bPreviewDone;

    CTextDraw(const TextDrawTransmit *info, const char *text);
    ~CTextDraw();

    void SetText(const char *text);
    const char *GetText() { return m_szText; }
    TextDrawData *GetData() { return &m_data; }
    RECT *GetSelectableRect();
    void SetHover(BYTE active, DWORD color);
    void Draw();
    // style 5 render-to-texture, must run outside the main camera update
    void PrepareModelPreview();
    void OnLostDevice();

private:
    void LoadTexture();
    void ReleaseTexture();
    void DrawTexture();
    void DrawText();
};

// renders pending style 5 previews of every live textdraw, called before the main camera update
void TextDrawPrepareModelPreviews();
void TextDrawShutdownPreviews();
