#include "textdrawpool.h"
#include "guiinterface.h"

// the gui reads the pool's TEXT_DRAW_TRANSMIT through its own TextDrawTransmit, field for field
NET_WIRE_SIZE(TextDrawTransmit, 63);
NET_WIRE_OFFSET(TextDrawTransmit, flags, offsetof(TEXT_DRAW_TRANSMIT, byteFlags));
NET_WIRE_OFFSET(TextDrawTransmit, letterWidth, offsetof(TEXT_DRAW_TRANSMIT, fLetterWidth));
NET_WIRE_OFFSET(TextDrawTransmit, letterHeight, offsetof(TEXT_DRAW_TRANSMIT, fLetterHeight));
NET_WIRE_OFFSET(TextDrawTransmit, letterColor, offsetof(TEXT_DRAW_TRANSMIT, dwLetterColor));
NET_WIRE_OFFSET(TextDrawTransmit, lineWidth, offsetof(TEXT_DRAW_TRANSMIT, fLineWidth));
NET_WIRE_OFFSET(TextDrawTransmit, lineHeight, offsetof(TEXT_DRAW_TRANSMIT, fLineHeight));
NET_WIRE_OFFSET(TextDrawTransmit, boxColor, offsetof(TEXT_DRAW_TRANSMIT, dwBoxColor));
NET_WIRE_OFFSET(TextDrawTransmit, shadow, offsetof(TEXT_DRAW_TRANSMIT, byteShadow));
NET_WIRE_OFFSET(TextDrawTransmit, outline, offsetof(TEXT_DRAW_TRANSMIT, byteOutline));
NET_WIRE_OFFSET(TextDrawTransmit, backgroundColor, offsetof(TEXT_DRAW_TRANSMIT, dwBackgroundColor));
NET_WIRE_OFFSET(TextDrawTransmit, style, offsetof(TEXT_DRAW_TRANSMIT, byteStyle));
NET_WIRE_OFFSET(TextDrawTransmit, selectable, offsetof(TEXT_DRAW_TRANSMIT, byteSelectable));
NET_WIRE_OFFSET(TextDrawTransmit, x, offsetof(TEXT_DRAW_TRANSMIT, fX));
NET_WIRE_OFFSET(TextDrawTransmit, y, offsetof(TEXT_DRAW_TRANSMIT, fY));
NET_WIRE_OFFSET(TextDrawTransmit, model, offsetof(TEXT_DRAW_TRANSMIT, wModelID));
NET_WIRE_OFFSET(TextDrawTransmit, rotation, offsetof(TEXT_DRAW_TRANSMIT, vecRot));
NET_WIRE_OFFSET(TextDrawTransmit, zoom, offsetof(TEXT_DRAW_TRANSMIT, fZoom));
NET_WIRE_OFFSET(TextDrawTransmit, vehicleColor1, offsetof(TEXT_DRAW_TRANSMIT, wColor1));
NET_WIRE_OFFSET(TextDrawTransmit, vehicleColor2, offsetof(TEXT_DRAW_TRANSMIT, wColor2));

CTextDrawPool::CTextDrawPool()
{
    memset(m_TextDraws, 0, sizeof(m_TextDraws));
    for (int i = 0; i < MAX_TEXT_DRAWS_TOTAL; i++)
    {
        m_pTextDraw[i] = nullptr;
        m_bSlotState[i] = false;
    }
}

CTextDrawPool::~CTextDrawPool()
{
    for (int i = 0; i < MAX_TEXT_DRAWS_TOTAL; i++)
        Delete((WORD)i);
}

void CTextDrawPool::New(WORD wText, TEXT_DRAW_TRANSMIT *pTransmit, const char *szText)
{
    if (wText >= MAX_TEXT_DRAWS_TOTAL || !pTransmit)
        return;
    if (m_bSlotState[wText])
        Delete(wText);

    NetTextDraw *pData = &m_TextDraws[wText];
    memcpy(&pData->transmit, pTransmit, sizeof(TEXT_DRAW_TRANSMIT));
    strncpy(pData->szText, szText ? szText : "", MAX_TEXT_DRAW_LINE);
    pData->szText[MAX_TEXT_DRAW_LINE] = 0;

    // the gui's TextDrawTransmit is the same wire layout under its own field names
    m_pTextDraw[wText] = new CTextDraw((const TextDrawTransmit *)&pData->transmit, pData->szText);
    m_bSlotState[wText] = true;
}

void CTextDrawPool::Delete(WORD wText)
{
    if (wText >= MAX_TEXT_DRAWS_TOTAL || !m_bSlotState[wText])
        return;
    delete m_pTextDraw[wText];
    m_pTextDraw[wText] = nullptr;
    m_bSlotState[wText] = false;
}

void CTextDrawPool::SetText(WORD wText, const char *szText)
{
    if (wText >= MAX_TEXT_DRAWS_TOTAL || !m_bSlotState[wText])
        return;
    NetTextDraw *pData = &m_TextDraws[wText];
    strncpy(pData->szText, szText ? szText : "", MAX_TEXT_DRAW_LINE);
    pData->szText[MAX_TEXT_DRAW_LINE] = 0;
    if (m_pTextDraw[wText])
        m_pTextDraw[wText]->SetText(pData->szText);
}

void CTextDrawPool::Draw()
{
    // as sa-mp, no textdraws under the scoreboard
    if (pScoreBoard && pScoreBoard->m_bToggle)
        return;
    for (int i = 0; i < MAX_TEXT_DRAWS_TOTAL; i++)
        if (m_bSlotState[i] && m_pTextDraw[i])
            m_pTextDraw[i]->Draw();
}
