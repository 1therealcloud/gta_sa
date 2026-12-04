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
    // samp: the cursor owns the mouse, keep it away from the camera and weapons
    ms.m_AmountMoved.x = ms.m_AmountMoved.y = 0.0f;
    if (s_cursorMode == 2)
    {
        ms.m_bLeftButton = ms.m_bRightButton = ms.m_bWheelMovedUp = ms.m_bWheelMovedDown = false;
        pad->DisablePlayerControls |= DISABLE_CONTROLS_SAMP_GUI;
    }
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

bool CGuiControl::ContainsPoint(float px, float py, int ox, int oy) const
{
    return px >= ox + m_nX && py >= oy + m_nY && px < ox + m_nX + m_nWidth && py < oy + m_nY + m_nHeight;
}

void CGuiButton::Draw(CGuiFont *font, int ox, int oy)
{
    if (!m_bVisible)
        return;
    bool hover = GuiMouseIn((float)(ox + m_nX), (float)(oy + m_nY), (float)m_nWidth, (float)m_nHeight);
    DWORD back = hover ? (g_guiMouse.left ? 0xff505050 : 0xff3c3c3c) : 0xff222222;
    GuiDrawRect((float)(ox + m_nX), (float)(oy + m_nY), (float)m_nWidth, (float)m_nHeight, back);
    GuiDrawFrame((float)(ox + m_nX), (float)(oy + m_nY), (float)m_nWidth, (float)m_nHeight, 0xff646464);
    RECT r = {ox + m_nX, oy + m_nY, ox + m_nX + m_nWidth, oy + m_nY + m_nHeight};
    font->DrawTextRect(m_text.c_str(), r, 0xffffffff, GUI_DT_CENTER | GUI_DT_VCENTER, false);
}

bool CGuiButton::Update(int ox, int oy)
{
    return m_bVisible && m_bEnabled && g_guiMouse.leftReleased && ContainsPoint(g_guiMouse.x, g_guiMouse.y, ox, oy);
}

CGuiEditBox::CGuiEditBox()
    : m_nMaxLength(128), m_nCaret(0), m_bPassword(false), m_bFocus(false), m_dwTextColor(0xffffffff),
      m_dwCaretColor(0xff969696), m_dwBackColor(0xf0050505), m_dwBorderColor(0xc8808080)
{
    m_szText[0] = 0;
}

void CGuiEditBox::SetText(const char *text, bool selectAll)
{
    strncpy_s(m_szText, text ? text : "", m_nMaxLength);
    m_nCaret = (int)strlen(m_szText);
}

void CGuiEditBox::OnChar(unsigned char c)
{
    int len = (int)strlen(m_szText);
    if (c == 8)
    {
        if (m_nCaret > 0)
        {
            memmove(m_szText + m_nCaret - 1, m_szText + m_nCaret, len - m_nCaret + 1);
            m_nCaret--;
        }
        return;
    }
    if (c < 32 || len >= m_nMaxLength)
        return;
    memmove(m_szText + m_nCaret + 1, m_szText + m_nCaret, len - m_nCaret + 1);
    m_szText[m_nCaret++] = (char)c;
}

bool CGuiEditBox::OnKeyDown(UINT key)
{
    int len = (int)strlen(m_szText);
    switch (key)
    {
    case VK_LEFT:
        if (m_nCaret > 0)
            m_nCaret--;
        return true;
    case VK_RIGHT:
        if (m_nCaret < len)
            m_nCaret++;
        return true;
    case VK_HOME:
        m_nCaret = 0;
        return true;
    case VK_END:
        m_nCaret = len;
        return true;
    case VK_DELETE:
        if (m_nCaret < len)
            memmove(m_szText + m_nCaret, m_szText + m_nCaret + 1, len - m_nCaret);
        return true;
    }
    return false;
}

void CGuiEditBox::Draw(CGuiFont *font, int ox, int oy)
{
    if (!m_bVisible)
        return;
    float x = (float)(ox + m_nX), y = (float)(oy + m_nY);
    GuiDrawRect(x, y, (float)m_nWidth, (float)m_nHeight, m_dwBackColor);
    GuiDrawFrame(x, y, (float)m_nWidth, (float)m_nHeight, m_dwBorderColor);

    char shown[256];
    strcpy_s(shown, m_szText);
    if (m_bPassword)
        for (char *p = shown; *p; p++)
            *p = '*';

    // scroll so the caret stays visible
    int inner = m_nWidth - 10;
    int start = 0;
    while (start < m_nCaret && font->MeasureText(shown + start, m_nCaret - start, false).cx > inner)
        start++;
    int end = start;
    int slen = (int)strlen(shown);
    while (end < slen && font->MeasureText(shown + start, end - start + 1, false).cx <= inner)
        end++;

    float ty = y + (m_nHeight - font->GetHeight()) / 2.0f;
    font->DrawText(shown + start, x + 5, (float)(int)ty, m_dwTextColor, false, end - start);
    if (m_bFocus && (GetTickCount() / 500) & 1)
    {
        float cx = x + 5 + font->MeasureText(shown + start, m_nCaret - start, false).cx;
        GuiDrawRect(cx, (float)(int)ty, 2, (float)font->GetHeight(), m_dwCaretColor);
    }
}

CGuiListBox::CGuiListBox()
    : m_nSelected(-1), m_nTop(0), m_nColumnCount(0), m_nBorder(6), m_dwSelColor(0xff284050), m_bDoubleClicked(false)
{
    memset(m_nColumnWidths, 0, sizeof(m_nColumnWidths));
}

void CGuiListBox::RemoveAllItems()
{
    m_items.clear();
    m_nSelected = -1;
    m_nTop = 0;
}

void CGuiListBox::AddItem(const char *text, DWORD color)
{
    Item item;
    item.text[0] = text;
    item.color = color;
    m_items.push_back(item);
    if (m_nSelected < 0)
        m_nSelected = 0;
}

void CGuiListBox::SetSubItemText(int row, int col, const char *text)
{
    if (row >= 0 && row < (int)m_items.size() && col >= 0 && col < 3)
        m_items[row].text[col + 1] = text;
}

int CGuiListBox::VisibleRows(CGuiFont *font) const
{
    int rows = (m_nHeight - m_nBorder * 2) / font->GetHeight();
    return rows < 1 ? 1 : rows;
}

void CGuiListBox::SelectItem(int i)
{
    if (m_items.empty())
        return;
    if (i < 0)
        i = 0;
    if (i >= (int)m_items.size())
        i = (int)m_items.size() - 1;
    m_nSelected = i;
}

bool CGuiListBox::OnKeyDown(UINT key, CGuiFont *font)
{
    int rows = VisibleRows(font);
    switch (key)
    {
    case VK_UP: SelectItem(m_nSelected - 1); break;
    case VK_DOWN: SelectItem(m_nSelected + 1); break;
    case VK_PRIOR: SelectItem(m_nSelected - rows); break;
    case VK_NEXT: SelectItem(m_nSelected + rows); break;
    case VK_HOME: SelectItem(0); break;
    case VK_END: SelectItem((int)m_items.size() - 1); break;
    default: return false;
    }
    if (m_nSelected < m_nTop)
        m_nTop = m_nSelected;
    if (m_nSelected >= m_nTop + rows)
        m_nTop = m_nSelected - rows + 1;
    return true;
}

void CGuiListBox::Update(int ox, int oy, CGuiFont *font)
{
    m_bDoubleClicked = false;
    if (!m_bVisible || !m_bEnabled)
        return;
    int rows = VisibleRows(font);
    if (ContainsPoint(g_guiMouse.x, g_guiMouse.y, ox, oy))
    {
        if (g_guiMouse.wheel != 0.0f)
            m_nTop -= (int)g_guiMouse.wheel * 3;
        if (g_guiMouse.leftPressed)
        {
            int row = m_nTop + (int)(g_guiMouse.y - (oy + m_nY + m_nBorder)) / font->GetHeight();
            if (row >= 0 && row < (int)m_items.size())
            {
                m_bDoubleClicked = g_guiMouse.leftDouble && row == m_nSelected;
                m_nSelected = row;
            }
        }
    }
    int maxTop = (int)m_items.size() - rows;
    if (m_nTop > maxTop)
        m_nTop = maxTop;
    if (m_nTop < 0)
        m_nTop = 0;
}

void CGuiListBox::Draw(CGuiFont *font, int ox, int oy)
{
    if (!m_bVisible)
        return;
    float x = (float)(ox + m_nX), y = (float)(oy + m_nY);
    GuiDrawRect(x, y, (float)m_nWidth, (float)m_nHeight, 0x96000000);
    int rows = VisibleRows(font);
    int lh = font->GetHeight();
    for (int i = 0; i < rows && m_nTop + i < (int)m_items.size(); i++)
    {
        int idx = m_nTop + i;
        float ry = y + m_nBorder + i * lh;
        if (idx == m_nSelected)
            GuiDrawRect(x + 2, ry, (float)m_nWidth - 4, (float)lh, m_dwSelColor);
        float cx = x + m_nBorder + 4;
        for (int c = 0; c <= m_nColumnCount && c < 4; c++)
        {
            font->DrawText(m_items[idx].text[c].c_str(), cx, ry, m_items[idx].color, true);
            cx += m_nColumnWidths[c];
        }
    }
    // thin scroll indicator
    if ((int)m_items.size() > rows)
    {
        float track = (float)m_nHeight - 4;
        float bar = track * rows / m_items.size();
        float pos = track * m_nTop / m_items.size();
        GuiDrawRect(x + m_nWidth - 6, y + 2 + pos, 4, bar, 0xc8808080);
    }
}

CGuiScrollBar::CGuiScrollBar() : m_nStart(0), m_nEnd(1), m_nPosition(0), m_nPageSize(1), m_bDragging(false), m_fDragOffset(0)
{
}

void CGuiScrollBar::SetTrackRange(int start, int end)
{
    m_nStart = start;
    m_nEnd = end;
    Cap();
}

void CGuiScrollBar::Cap()
{
    if (m_nPosition < m_nStart || m_nEnd - m_nStart <= m_nPageSize)
        m_nPosition = m_nStart;
    else if (m_nPosition + m_nPageSize > m_nEnd)
        m_nPosition = m_nEnd - m_nPageSize;
}

void CGuiScrollBar::Update(int ox, int oy)
{
    if (!m_bVisible || !m_bEnabled)
    {
        m_bDragging = false;
        return;
    }
    float range = (float)(m_nEnd - m_nStart);
    float thumbH = m_nHeight * m_nPageSize / range;
    float thumbY = oy + m_nY + m_nHeight * (m_nPosition - m_nStart) / range;
    if (g_guiMouse.leftPressed && ContainsPoint(g_guiMouse.x, g_guiMouse.y, ox, oy))
    {
        if (g_guiMouse.y >= thumbY && g_guiMouse.y < thumbY + thumbH)
        {
            m_bDragging = true;
            m_fDragOffset = g_guiMouse.y - thumbY;
        }
        else
            Scroll(g_guiMouse.y < thumbY ? -m_nPageSize : m_nPageSize);
    }
    if (!g_guiMouse.left)
        m_bDragging = false;
    if (m_bDragging)
    {
        float t = (g_guiMouse.y - m_fDragOffset - (oy + m_nY)) / m_nHeight;
        SetTrackPos(m_nStart + (int)(t * range + 0.5f));
    }
}

void CGuiScrollBar::Draw(int ox, int oy)
{
    if (!m_bVisible)
        return;
    float range = (float)(m_nEnd - m_nStart);
    float x = (float)(ox + m_nX), y = (float)(oy + m_nY);
    GuiDrawRect(x, y, (float)m_nWidth, (float)m_nHeight, 0x96141414);
    float thumbH = m_nHeight * m_nPageSize / range;
    float thumbY = y + m_nHeight * (m_nPosition - m_nStart) / range;
    GuiDrawRect(x + 2, thumbY, (float)m_nWidth - 4, thumbH, 0xc8808080);
}
