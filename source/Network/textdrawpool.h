#pragma once

#include "netgame.h"

#pragma pack(push, 1)
// wire layout of ShowTextDraw (0.3.7)
// flag bits of TEXT_DRAW_TRANSMIT::byteFlags, explicit masks instead of compiler bitfields
#define TD_FLAG_BOX 0x01
#define TD_FLAG_LEFT 0x02
#define TD_FLAG_RIGHT 0x04
#define TD_FLAG_CENTER 0x08
#define TD_FLAG_PROPORTIONAL 0x10

struct TEXT_DRAW_TRANSMIT
{
    uint8_t byteFlags;
    float fLetterWidth;
    float fLetterHeight;
    uint32_t dwLetterColor;
    float fLineWidth;
    float fLineHeight;
    uint32_t dwBoxColor;
    uint8_t byteShadow;
    uint8_t byteOutline;
    uint32_t dwBackgroundColor;
    uint8_t byteStyle;
    uint8_t byteSelectable;
    float fX;
    float fY;
    int16_t wModelID;
    CVector vecRot;
    float fZoom;
    int16_t wColor1;  // -1 is the model's own colour
    int16_t wColor2;
};
#pragma pack(pop)
NET_WIRE_SIZE(TEXT_DRAW_TRANSMIT, 63);
NET_WIRE_OFFSET(TEXT_DRAW_TRANSMIT, byteFlags, 0);
NET_WIRE_OFFSET(TEXT_DRAW_TRANSMIT, fLetterWidth, 1);
NET_WIRE_OFFSET(TEXT_DRAW_TRANSMIT, fLetterHeight, 5);
NET_WIRE_OFFSET(TEXT_DRAW_TRANSMIT, dwLetterColor, 9);
NET_WIRE_OFFSET(TEXT_DRAW_TRANSMIT, fLineWidth, 13);
NET_WIRE_OFFSET(TEXT_DRAW_TRANSMIT, fLineHeight, 17);
NET_WIRE_OFFSET(TEXT_DRAW_TRANSMIT, dwBoxColor, 21);
NET_WIRE_OFFSET(TEXT_DRAW_TRANSMIT, byteShadow, 25);
NET_WIRE_OFFSET(TEXT_DRAW_TRANSMIT, byteOutline, 26);
NET_WIRE_OFFSET(TEXT_DRAW_TRANSMIT, dwBackgroundColor, 27);
NET_WIRE_OFFSET(TEXT_DRAW_TRANSMIT, byteStyle, 31);
NET_WIRE_OFFSET(TEXT_DRAW_TRANSMIT, byteSelectable, 32);
NET_WIRE_OFFSET(TEXT_DRAW_TRANSMIT, fX, 33);
NET_WIRE_OFFSET(TEXT_DRAW_TRANSMIT, fY, 37);
NET_WIRE_OFFSET(TEXT_DRAW_TRANSMIT, wModelID, 41);
NET_WIRE_OFFSET(TEXT_DRAW_TRANSMIT, vecRot, 43);
NET_WIRE_OFFSET(TEXT_DRAW_TRANSMIT, fZoom, 55);
NET_WIRE_OFFSET(TEXT_DRAW_TRANSMIT, wColor1, 59);
NET_WIRE_OFFSET(TEXT_DRAW_TRANSMIT, wColor2, 61);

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
