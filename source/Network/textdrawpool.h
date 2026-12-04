#pragma once

#include "netgame.h"

#pragma pack(push, 1)
// wire layout of ShowTextDraw (0.3.7)
struct TEXT_DRAW_TRANSMIT
{
    union
    {
        BYTE byteFlags;
        struct
        {
            BYTE byteBox : 1;
            BYTE byteLeft : 1;
            BYTE byteRight : 1;
            BYTE byteCenter : 1;
            BYTE byteProportional : 1;
            BYTE bytePadding : 3;
        };
    };
    float fLetterWidth;
    float fLetterHeight;
    DWORD dwLetterColor;
    float fLineWidth;
    float fLineHeight;
    DWORD dwBoxColor;
    BYTE byteShadow;
    BYTE byteOutline;
    DWORD dwBackgroundColor;
    BYTE byteStyle;
    BYTE byteSelectable;
    float fX;
    float fY;
    WORD wModelID;
    CVector vecRot;
    float fZoom;
    WORD wColor1;
    WORD wColor2;
};
static_assert(sizeof(TEXT_DRAW_TRANSMIT) == 63, "TEXT_DRAW_TRANSMIT");
#pragma pack(pop)

#define MAX_TEXT_DRAW_LINE 800

// a textdraw's data; the gui's CTextDraw renders it
struct NetTextDraw
{
    TEXT_DRAW_TRANSMIT transmit;
    char szText[MAX_TEXT_DRAW_LINE + 1];
};

class CTextDraw; // gui render object

// ids 0..2047 global, 2048..2303 per-player
#define MAX_TEXT_DRAWS_TOTAL (MAX_TEXT_DRAWS + MAX_PLAYER_TEXT_DRAWS)

class CTextDrawPool
{
public:
    CTextDrawPool();
    ~CTextDrawPool();

    void New(WORD wText, TEXT_DRAW_TRANSMIT *pTransmit, const char *szText);
    void Delete(WORD wText);
    void SetText(WORD wText, const char *szText);
    void Draw();

    NetTextDraw *GetData(WORD wText) { return wText < MAX_TEXT_DRAWS_TOTAL && m_bSlotState[wText] ? &m_TextDraws[wText] : nullptr; }
    CTextDraw *GetAt(WORD wText) { return wText < MAX_TEXT_DRAWS_TOTAL && m_bSlotState[wText] ? m_pTextDraw[wText] : nullptr; }
    bool GetSlotState(WORD wText) { return wText < MAX_TEXT_DRAWS_TOTAL && m_bSlotState[wText]; }

private:
    NetTextDraw m_TextDraws[MAX_TEXT_DRAWS_TOTAL];
    CTextDraw *m_pTextDraw[MAX_TEXT_DRAWS_TOTAL];
    bool m_bSlotState[MAX_TEXT_DRAWS_TOTAL];
};
