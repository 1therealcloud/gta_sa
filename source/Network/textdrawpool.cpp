#include "textdrawpool.h"
#include "guiinterface.h"

static_assert(sizeof(TextDrawTransmit) == sizeof(TEXT_DRAW_TRANSMIT), "TextDrawTransmit");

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
