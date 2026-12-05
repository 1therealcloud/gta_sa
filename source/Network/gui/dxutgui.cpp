#include "dxutgui.h"
#include "fontrender.h"
#include "guibase.h"
#include "../../skeleton/skeleton.h"
#include "../../win/win.h"

#include <assert.h>
#include <math.h>
#include <stdlib.h>
#include <strsafe.h>

#pragma comment(lib, "usp10.lib")

bool g_dxutScrollDragging;
int g_dxutScrollThumbOffsetY;
bool g_dxutListScrollInitialized;

#define SCROLLBAR_MINTHUMBSIZE 8
#define SCROLLBAR_ARROWCLICK_DELAY 0.33
#define SCROLLBAR_ARROWCLICK_REPEAT 0.05
#define DXUT_MAX_EDITBOXLENGTH 0xFFFF

double CDXUTDialog::s_fTimeRefresh = 0.0f;
CDXUTControl *CDXUTDialog::s_pControlFocus = nullptr;
CDXUTControl *CDXUTDialog::s_pControlPressed = nullptr;
bool CDXUTEditBox::s_bHideCaret;

inline int RectWidth(RECT &rc)
{
    return ((rc).right - (rc).left);
}
inline int RectHeight(RECT &rc)
{
    return ((rc).bottom - (rc).top);
}

// samp never runs dxut's main loop, so DXUTGetTime stays at 0 (no scroll arrow auto repeat, no refresh)
static double DXUTGetTime()
{
    return 0.0;
}

HWND DXUTGetHWND()
{
    return RsGlobal.ps ? (HWND)PSGLOBAL(m_field0) : nullptr;
}

// the cursor is drawn by the gui, nothing to capture
static void DXUTSetCapture() {}
static void DXUTReleaseCapture() {}

DXUTColor::operator DWORD() const
{
    DWORD dr = r >= 1.0f ? 0xff : r <= 0.0f ? 0x00 : (DWORD)(r * 255.0f + 0.5f);
    DWORD dg = g >= 1.0f ? 0xff : g <= 0.0f ? 0x00 : (DWORD)(g * 255.0f + 0.5f);
    DWORD db = b >= 1.0f ? 0xff : b <= 0.0f ? 0x00 : (DWORD)(b * 255.0f + 0.5f);
    DWORD da = a >= 1.0f ? 0xff : a <= 0.0f ? 0x00 : (DWORD)(a * 255.0f + 0.5f);
    return (da << 24) | (dr << 16) | (dg << 8) | db;
}

// one quad through rw im2d, raster null for untextured
static void DXUTDrawQuad(RwRaster *raster, float x0, float y0, float x1, float y1, float u0, float v0, float u1,
                         float v1, DWORD topLeft, DWORD topRight, DWORD bottomRight, DWORD bottomLeft)
{
    RwIm2DVertex verts[4];
    GuiSetVertex(verts[0], x0, y0, u0, v0, topLeft);
    GuiSetVertex(verts[1], x1, y0, u1, v0, topRight);
    GuiSetVertex(verts[2], x1, y1, u1, v1, bottomRight);
    GuiSetVertex(verts[3], x0, y1, u0, v1, bottomLeft);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);
    RwRenderStateSet(rwRENDERSTATETEXTURERASTER, (void *)raster);
    if (raster)
    {
        // id3dxsprite samples linear with mips and clamps
        RwRenderStateSet(rwRENDERSTATETEXTUREFILTER, (void *)rwFILTERLINEARMIPLINEAR);
        RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSCLAMP);
    }
    RwIm2DRenderPrimitive(rwPRIMTYPETRIFAN, verts, 4);
}

// CDXUTDialog

CDXUTDialog::CDXUTDialog()
{
    m_x = 0;
    m_y = 0;
    m_width = 0;
    m_height = 0;

    m_pManager = nullptr;
    m_bVisible = true;
    m_bCaption = false;
    m_bMinimized = false;
    m_wszCaption[0] = 0;
    m_nCaptionHeight = 18;

    m_colorTopLeft = 0;
    m_colorTopRight = 0;
    m_colorBottomLeft = 0;
    m_colorBottomRight = 0;

    m_pCallbackEvent = nullptr;
    m_pCallbackEventUserContext = nullptr;

    m_fTimeLastRefresh = 0;

    m_pControlMouseOver = nullptr;

    m_pNextDialog = this;
    m_pPrevDialog = this;

    m_nDefaultControlID = 0xffff;
    m_bNonUserEvents = false;
    m_bKeyboardInput = false;
    m_bMouseInput = true;
}

CDXUTDialog::~CDXUTDialog()
{
    RemoveAllControls();
    m_Fonts.RemoveAll();
    m_Textures.RemoveAll();
    for (int i = 0; i < m_DefaultElements.GetSize(); i++)
        delete m_DefaultElements.GetAt(i);
    m_DefaultElements.RemoveAll();
}

void CDXUTDialog::Init(CDXUTDialogResourceManager *pManager)
{
    m_pManager = pManager;
    InitDefaultElements();
}

void CDXUTDialog::SetCallback(PCALLBACKDXUTGUIEVENT pCallback, void *pUserContext)
{
    m_pCallbackEvent = pCallback;
    m_pCallbackEventUserContext = pUserContext;
}

void CDXUTDialog::SetCaptionText(const char *text)
{
    char *output = m_wszCaption;
    char value;
    do
    {
        value = *text++;
        *output++ = value;
    } while (value);
}

void CDXUTDialog::RemoveControl(int ID)
{
    for (int i = 0; i < m_Controls.GetSize(); i++)
    {
        CDXUTControl *pControl = m_Controls.GetAt(i);
        if (pControl->GetID() == ID)
        {
            ClearFocus();
            if (s_pControlFocus == pControl)
                s_pControlFocus = nullptr;
            if (s_pControlPressed == pControl)
                s_pControlPressed = nullptr;
            if (m_pControlMouseOver == pControl)
                m_pControlMouseOver = nullptr;
            delete pControl;
            m_Controls.Remove(i);
            return;
        }
    }
}

void CDXUTDialog::RemoveAllControls()
{
    if (s_pControlFocus && s_pControlFocus->m_pDialog == this)
        s_pControlFocus = nullptr;
    if (s_pControlPressed && s_pControlPressed->m_pDialog == this)
        s_pControlPressed = nullptr;
    m_pControlMouseOver = nullptr;

    for (int i = 0; i < m_Controls.GetSize(); i++)
        delete m_Controls.GetAt(i);
    m_Controls.RemoveAll();
}

void CDXUTDialog::Refresh()
{
    if (s_pControlFocus)
        s_pControlFocus->OnFocusOut();
    if (m_pControlMouseOver)
        m_pControlMouseOver->OnMouseLeave();

    s_pControlFocus = nullptr;
    s_pControlPressed = nullptr;
    m_pControlMouseOver = nullptr;

    for (int i = 0; i < m_Controls.GetSize(); i++)
        m_Controls.GetAt(i)->Refresh();

    if (m_bKeyboardInput)
        FocusDefaultControl();
}

HRESULT CDXUTDialog::OnRender(float fElapsedTime)
{
    if (m_fTimeLastRefresh < s_fTimeRefresh)
    {
        m_fTimeLastRefresh = DXUTGetTime();
        Refresh();
    }

    if (!m_bVisible)
        return S_OK;

    // the background is a plain colour fan at the dialog's integer coords
    if (!m_bMinimized)
        DXUTDrawQuad(nullptr, (float)m_x, (float)m_y, (float)m_x + m_width, (float)m_y + m_height, 0.0f, 0.5f, 1.0f,
                     1.0f, m_colorTopLeft, m_colorTopRight, m_colorBottomRight, m_colorBottomLeft);

    if (m_bCaption)
    {
        RECT rc = {0, -m_nCaptionHeight, m_width, 0};
        DrawSprite(&m_CapElement, &rc);
        rc.left += 5;
        char output[256];
        StringCchCopyA(output, 256, m_wszCaption);
        DrawTextA(output, &m_CapElement, &rc, false, -1);
    }

    if (!m_bMinimized)
    {
        for (int i = 0; i < m_Controls.GetSize(); i++)
        {
            CDXUTControl *pControl = m_Controls.GetAt(i);
            // focused control is drawn last
            if (pControl == s_pControlFocus)
                continue;
            pControl->Render(fElapsedTime);
        }
        if (s_pControlFocus != nullptr && s_pControlFocus->m_pDialog == this)
            s_pControlFocus->Render(fElapsedTime);
    }
    return S_OK;
}

void CDXUTDialog::SendEvent(UINT nEvent, bool bTriggeredByUser, CDXUTControl *pControl)
{
    if (m_pCallbackEvent == nullptr)
        return;
    if (!bTriggeredByUser && !m_bNonUserEvents)
        return;
    m_pCallbackEvent(nEvent, pControl->GetID(), pControl, m_pCallbackEventUserContext);
}

DXUTFontNode *CDXUTDialog::GetFont(UINT index)
{
    if (m_pManager == nullptr)
        return nullptr;
    return m_pManager->GetFontNode(m_Fonts.GetAt(index));
}

DXUTTextureNode *CDXUTDialog::GetTexture(UINT index)
{
    if (m_pManager == nullptr)
        return nullptr;
    return m_pManager->GetTextureNode(m_Textures.GetAt(index));
}

bool CDXUTDialog::MsgProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    bool bHandled = false;

    if (!m_bVisible)
        return false;
    if (m_bMinimized)
        return false;

    // the focused control gets the first shot
    if (s_pControlFocus && s_pControlFocus->m_pDialog == this && s_pControlFocus->GetEnabled())
    {
        if (s_pControlFocus->MsgProc(uMsg, wParam, lParam))
            return true;
    }

    switch (uMsg)
    {
    case WM_SIZE:
    case WM_MOVE:
    {
        POINT pt = {-1, -1};
        OnMouseMove(pt);
        break;
    }

    case WM_ACTIVATEAPP:
        if (s_pControlFocus && s_pControlFocus->m_pDialog == this && s_pControlFocus->GetEnabled())
        {
            if (wParam)
                s_pControlFocus->OnFocusIn();
            else
                s_pControlFocus->OnFocusOut();
        }
        break;

    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
    case WM_KEYUP:
    case WM_SYSKEYUP:
    {
        if (s_pControlFocus && s_pControlFocus->m_pDialog == this && s_pControlFocus->GetEnabled())
        {
            if (s_pControlFocus->HandleKeyboard(uMsg, wParam, lParam))
                return true;
        }

        // hotkeys are not checked while an edit box has focus
        if (uMsg == WM_KEYDOWN && (!s_pControlFocus || (s_pControlFocus->GetType() != DXUT_CONTROL_EDITBOX &&
                                                         s_pControlFocus->GetType() != DXUT_CONTROL_IMEEDITBOX)))
        {
            for (int i = 0; i < m_Controls.GetSize(); i++)
            {
                CDXUTControl *pControl = m_Controls.GetAt(i);
                if (pControl->GetHotkey() == wParam)
                {
                    pControl->OnHotkey();
                    return true;
                }
            }
        }

        if (uMsg == WM_KEYDOWN)
        {
            if (!m_bKeyboardInput)
                return false;

            switch (wParam)
            {
            case VK_RIGHT:
            case VK_DOWN:
                if (s_pControlFocus != nullptr)
                    return OnCycleFocus(true);
                break;

            case VK_LEFT:
            case VK_UP:
                if (s_pControlFocus != nullptr)
                    return OnCycleFocus(false);
                break;

            case VK_TAB:
                if (s_pControlFocus == nullptr)
                {
                    FocusDefaultControl();
                }
                else
                {
                    bool bShiftDown = ((GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0);
                    return OnCycleFocus(!bShiftDown);
                }
                return true;
            }
        }
        break;
    }

    case WM_MOUSEMOVE:
    case WM_LBUTTONDOWN:
    case WM_LBUTTONUP:
    case WM_MBUTTONDOWN:
    case WM_MBUTTONUP:
    case WM_RBUTTONDOWN:
    case WM_RBUTTONUP:
    case WM_XBUTTONDOWN:
    case WM_XBUTTONUP:
    case WM_LBUTTONDBLCLK:
    case WM_MBUTTONDBLCLK:
    case WM_RBUTTONDBLCLK:
    case WM_MOUSEWHEEL:
    {
        if (!m_bMouseInput)
            return false;

        POINT mousePoint = {short(LOWORD(lParam)), short(HIWORD(lParam))};
        mousePoint.x -= m_x;
        mousePoint.y -= m_y;
        if (m_bCaption)
            mousePoint.y -= m_nCaptionHeight;

        if (s_pControlFocus && s_pControlFocus->m_pDialog == this && s_pControlFocus->GetEnabled())
        {
            if (s_pControlFocus->HandleMouse(uMsg, mousePoint, wParam, lParam))
                return true;
        }

        CDXUTControl *pControl = GetControlAtPoint(mousePoint);
        if (pControl != nullptr && pControl->GetEnabled())
        {
            bHandled = pControl->HandleMouse(uMsg, mousePoint, wParam, lParam);
            if (bHandled)
                return true;
        }
        else
        {
            // clicking empty space drops this dialog's focus
            if (uMsg == WM_LBUTTONDOWN && s_pControlFocus && s_pControlFocus->m_pDialog == this)
            {
                s_pControlFocus->OnFocusOut();
                s_pControlFocus = nullptr;
            }
        }

        switch (uMsg)
        {
        case WM_MOUSEMOVE:
            OnMouseMove(mousePoint);
            return false;
        }
        break;
    }
    }
    return false;
}

CDXUTControl *CDXUTDialog::GetControlAtPoint(POINT pt)
{
    for (int i = 0; i < m_Controls.GetSize(); i++)
    {
        CDXUTControl *pControl = m_Controls.GetAt(i);
        if (pControl == nullptr)
            continue;
        if (pControl->ContainsPoint(pt) && pControl->GetEnabled() && pControl->GetVisible())
            return pControl;
    }
    return nullptr;
}

void CDXUTDialog::OnMouseUp(POINT pt)
{
    s_pControlPressed = nullptr;
    m_pControlMouseOver = nullptr;
}

void CDXUTDialog::OnMouseMove(POINT pt)
{
    CDXUTControl *pControl = GetControlAtPoint(pt);
    if (pControl == m_pControlMouseOver)
        return;
    if (m_pControlMouseOver)
        m_pControlMouseOver->OnMouseLeave();
    m_pControlMouseOver = pControl;
    if (pControl != nullptr)
        m_pControlMouseOver->OnMouseEnter();
}

HRESULT CDXUTDialog::SetDefaultElement(UINT nControlType, UINT iElement, CDXUTElement *pElement)
{
    for (int i = 0; i < m_DefaultElements.GetSize(); i++)
    {
        DXUTElementHolder *pElementHolder = m_DefaultElements.GetAt(i);
        if (pElementHolder->nControlType == nControlType && pElementHolder->iElement == iElement)
        {
            pElementHolder->Element = *pElement;
            return S_OK;
        }
    }
    DXUTElementHolder *pNewHolder = new DXUTElementHolder;
    pNewHolder->nControlType = nControlType;
    pNewHolder->iElement = iElement;
    pNewHolder->Element = *pElement;
    m_DefaultElements.Add(pNewHolder);
    return S_OK;
}

CDXUTElement *CDXUTDialog::GetDefaultElement(UINT nControlType, UINT iElement)
{
    for (int i = 0; i < m_DefaultElements.GetSize(); i++)
    {
        DXUTElementHolder *pElementHolder = m_DefaultElements.GetAt(i);
        if (pElementHolder->nControlType == nControlType && pElementHolder->iElement == iElement)
            return &pElementHolder->Element;
    }
    return nullptr;
}

HRESULT CDXUTDialog::InitControl(CDXUTControl *pControl)
{
    if (pControl == nullptr)
        return E_INVALIDARG;

    pControl->m_Index = m_Controls.GetSize();

    for (int i = 0; i < m_DefaultElements.GetSize(); i++)
    {
        DXUTElementHolder *pElementHolder = m_DefaultElements.GetAt(i);
        if (pElementHolder->nControlType == pControl->GetType())
            pControl->SetElement(pElementHolder->iElement, &pElementHolder->Element);
    }
    return pControl->OnInit();
}

HRESULT CDXUTDialog::AddControl(CDXUTControl *pControl)
{
    HRESULT hr = InitControl(pControl);
    if (FAILED(hr))
        return hr;
    return m_Controls.Add(pControl);
}

HRESULT CDXUTDialog::AddIMEEditBox(int id, const char *text, int x, int y, int width, int height, bool isDefault,
                                   CDXUTIMEEditBox **created)
{
    CDXUTIMEEditBox *edit = new CDXUTIMEEditBox(this);
    if (created)
        *created = edit;
    HRESULT result = AddControl(edit);
    if (FAILED(result))
        return result;
    edit->SetID(id);
    edit->SetLocation(x, y);
    edit->SetSize(width, height);
    edit->m_bIsDefault = isDefault;
    if (text)
        edit->SetText(text);
    return S_OK;
}

CDXUTControl *CDXUTDialog::GetControl(int ID)
{
    for (int i = 0; i < m_Controls.GetSize(); i++)
    {
        CDXUTControl *pControl = m_Controls.GetAt(i);
        if (pControl->GetID() == ID)
            return pControl;
    }
    return nullptr;
}

CDXUTControl *CDXUTDialog::GetControl(int ID, UINT nControlType)
{
    for (int i = 0; i < m_Controls.GetSize(); i++)
    {
        CDXUTControl *pControl = m_Controls.GetAt(i);
        if (pControl->GetID() == ID && pControl->GetType() == nControlType)
            return pControl;
    }
    return nullptr;
}

CDXUTControl *CDXUTDialog::GetNextControl(CDXUTControl *pControl)
{
    int index = pControl->m_Index + 1;
    CDXUTDialog *pDialog = pControl->m_pDialog;
    // wrap into the next dialog in the chain
    while (index >= (int)pDialog->m_Controls.GetSize())
    {
        pDialog = pDialog->m_pNextDialog;
        index = 0;
    }
    return pDialog->m_Controls.GetAt(index);
}

CDXUTControl *CDXUTDialog::GetPrevControl(CDXUTControl *pControl)
{
    int index = pControl->m_Index - 1;
    CDXUTDialog *pDialog = pControl->m_pDialog;
    while (index < 0)
    {
        pDialog = pDialog->m_pPrevDialog;
        if (pDialog == nullptr)
            pDialog = pControl->m_pDialog;
        index = pDialog->m_Controls.GetSize() - 1;
    }
    return pDialog->m_Controls.GetAt(index);
}

void CDXUTDialog::RequestFocus(CDXUTControl *pControl)
{
    if (s_pControlFocus == pControl)
        return;
    if (!pControl->CanHaveFocus())
        return;
    if (s_pControlFocus)
        s_pControlFocus->OnFocusOut();
    pControl->OnFocusIn();
    s_pControlFocus = pControl;
}

HRESULT CDXUTDialog::DrawRect(RECT *pRect, D3DCOLOR color)
{
    RECT rcScreen = *pRect;
    OffsetRect(&rcScreen, m_x, m_y);
    if (m_bCaption)
        OffsetRect(&rcScreen, 0, m_nCaptionHeight);
    DXUTDrawQuad(nullptr, (float)rcScreen.left - 0.5f, (float)rcScreen.top - 0.5f, (float)rcScreen.right - 0.5f,
                 (float)rcScreen.bottom - 0.5f, 0, 0, 0, 0, color, color, color, color);
    return S_OK;
}

HRESULT CDXUTDialog::DrawSprite(CDXUTElement *pElement, RECT *prcDest)
{
    if (pElement->TextureColor.Current.a == 0)
        return S_OK;

    RECT rcTexture = pElement->rcTexture;
    RECT rcScreen = *prcDest;
    OffsetRect(&rcScreen, m_x, m_y);
    if (m_bCaption)
        OffsetRect(&rcScreen, 0, m_nCaptionHeight);

    DXUTTextureNode *pTextureNode = GetTexture(pElement->iTexture);
    if (pTextureNode == nullptr)
        return E_FAIL;
    if (!pTextureNode->pTexture || !RectWidth(rcTexture) || !RectHeight(rcTexture))
        return S_OK;

    // the sprite is scaled from the texture rect onto the destination rect
    float fScaleX = (float)RectWidth(rcScreen) / RectWidth(rcTexture);
    float fScaleY = (float)RectHeight(rcScreen) / RectHeight(rcTexture);
    float x0 = (float)rcScreen.left, y0 = (float)rcScreen.top;
    float x1 = x0 + RectWidth(rcTexture) * fScaleX, y1 = y0 + RectHeight(rcTexture) * fScaleY;
    float tw = (float)pTextureNode->nRasterWidth, th = (float)pTextureNode->nRasterHeight;
    DWORD color = pElement->TextureColor.Current;
    DXUTDrawQuad(pTextureNode->pTexture, x0 - 0.5f, y0 - 0.5f, x1 - 0.5f, y1 - 0.5f, rcTexture.left / tw,
                 rcTexture.top / th, rcTexture.right / tw, rcTexture.bottom / th, color, color, color, color);
    return S_OK;
}

HRESULT CDXUTDialog::CalcTextRect(LPCWSTR strText, CDXUTElement *pElement, RECT *prcDest, int nCount)
{
    DXUTFontNode *pFontNode = GetFont(pElement->iFont);
    if (pFontNode == nullptr)
        return E_FAIL;
    DWORD dwTextFormat = pElement->dwTextFormat | DT_CALCRECT;
    // only computing the rect, no sprite
    if (pFontNode->pFont)
        pFontNode->pFont->DrawTextW(false, strText, nCount, prcDest, dwTextFormat, pElement->FontColor.Current);
    return S_OK;
}

HRESULT CDXUTDialog::DrawTextW(LPCWSTR strText, CDXUTElement *pElement, RECT *prcDest, bool bShadow, int nCount)
{
    if (pElement->FontColor.Current.a == 0)
        return S_OK;

    RECT rcScreen = *prcDest;
    OffsetRect(&rcScreen, m_x, m_y);
    if (m_bCaption)
        OffsetRect(&rcScreen, 0, m_nCaptionHeight);

    DXUTFontNode *pFontNode = GetFont(pElement->iFont);
    if (!pFontNode->pFont)
    {
        m_pManager->CreateFont(pElement->iFont);
        return S_OK;
    }
    if (bShadow)
    {
        RECT rcShadow = rcScreen;
        OffsetRect(&rcShadow, 1, 1);
        pFontNode->pFont->DrawTextW(true, strText, nCount, &rcShadow, pElement->dwTextFormat,
                                    (DWORD)(pElement->FontColor.Current.a * 255) << 24);
    }
    pFontNode->pFont->DrawTextW(true, strText, nCount, &rcScreen, pElement->dwTextFormat, pElement->FontColor.Current);
    return S_OK;
}

HRESULT CDXUTDialog::DrawTextA(const char *strText, CDXUTElement *pElement, RECT *prcDest, bool bShadow, int nCount)
{
    if (pElement->FontColor.Current.a == 0)
        return S_OK;

    RECT rcScreen = *prcDest;
    OffsetRect(&rcScreen, m_x, m_y);
    if (m_bCaption)
        OffsetRect(&rcScreen, 0, m_nCaptionHeight);

    DXUTFontNode *pFontNode = GetFont(pElement->iFont);
    if (!pFontNode->pFont)
    {
        m_pManager->CreateFont(pElement->iFont);
        return S_OK;
    }
    if (bShadow)
    {
        RECT rcShadow = rcScreen;
        OffsetRect(&rcShadow, 1, 1);
        pFontNode->pFont->DrawTextA(true, strText, nCount, &rcShadow, pElement->dwTextFormat,
                                    (DWORD)(pElement->FontColor.Current.a * 255) << 24);
    }
    pFontNode->pFont->DrawTextA(true, strText, nCount, &rcScreen, pElement->dwTextFormat, pElement->FontColor.Current);
    return S_OK;
}

void CDXUTDialog::SetBackgroundColors(D3DCOLOR colorTopLeft, D3DCOLOR colorTopRight, D3DCOLOR colorBottomLeft,
                                      D3DCOLOR colorBottomRight)
{
    m_colorTopLeft = colorTopLeft;
    m_colorTopRight = colorTopRight;
    m_colorBottomLeft = colorBottomLeft;
    m_colorBottomRight = colorBottomRight;
}

void CDXUTDialog::ClearFocus()
{
    if (s_pControlFocus)
    {
        s_pControlFocus->OnFocusOut();
        s_pControlFocus = nullptr;
    }
    DXUTReleaseCapture();
}

void CDXUTDialog::FocusDefaultControl()
{
    for (int i = 0; i < m_Controls.GetSize(); i++)
    {
        CDXUTControl *pControl = m_Controls.GetAt(i);
        if (pControl->m_bIsDefault)
        {
            ClearFocus();
            s_pControlFocus = pControl;
            s_pControlFocus->OnFocusIn();
            return;
        }
    }
}

bool CDXUTDialog::OnCycleFocus(bool bForward)
{
    if (s_pControlFocus == nullptr || s_pControlFocus->m_pDialog != this)
        return false;

    CDXUTControl *pControl = s_pControlFocus;
    for (int i = 0; i < 0xffff; i++)
    {
        pControl = (bForward) ? GetNextControl(pControl) : GetPrevControl(pControl);
        if (pControl == s_pControlFocus)
            return true;
        if (pControl->m_pDialog->m_bKeyboardInput && pControl->CanHaveFocus())
        {
            s_pControlFocus->OnFocusOut();
            s_pControlFocus = pControl;
            s_pControlFocus->OnFocusIn();
            return true;
        }
    }
    return false;
}

HRESULT CDXUTDialog::SetFont(UINT index, const char *face, LONG height, LONG weight)
{
    for (UINT i = m_Fonts.GetSize(); i <= index; ++i)
        m_Fonts.Add(-1);
    int font = m_pManager->AddFont(face, height, weight);
    m_Fonts.SetAt(index, font);
    return S_OK;
}

HRESULT CDXUTDialog::SetTexture(UINT index, const char *strFilename)
{
    for (UINT i = m_Textures.GetSize(); i <= index; i++)
        m_Textures.Add(-1);
    int iTexture = m_pManager->AddTexture(strFilename);
    m_Textures.SetAt(index, iTexture);
    return S_OK;
}

void CDXUTDialog::InitFont()
{
    int height = FontGetDialogHeight();
    int weight = FontGetWeight();
    SetFont(0, FontGetFace(), height, weight);
    SetFont(1, FontGetFace(), height - 2, weight);
}

void CDXUTDialog::InitDefaultElements()
{
    SetTexture(0, "sampgui.png");
    InitFont();

    CDXUTElement element;
    RECT rect;
    // dxut leaves the element uninitialised, only font state matters for the static
    memset(&element, 0, sizeof(element));
    m_CapElement.SetFont(1, 0xffffffff, 5);
    SetRect(&rect, 17, 269, 241, 287);
    m_CapElement.SetTexture(0, &rect, 0xffffffff);
    m_CapElement.TextureColor.States[DXUT_STATE_NORMAL] = 0xc80a0a0a;
    m_CapElement.FontColor.States[DXUT_STATE_NORMAL] = 0xffd2d2d2;
    m_CapElement.SetFont(1, 0xffd2d2d2, 4);
    m_CapElement.TextureColor.Blend(DXUT_STATE_NORMAL, 10.0f);
    m_CapElement.FontColor.Blend(DXUT_STATE_NORMAL, 10.0f);
    element.SetFont(1, 0xffffffff, 5);
    element.SetFont(1, 0xffbebebe, 0x44);
    element.FontColor.States[DXUT_STATE_DISABLED] = 0xc8c8c8c8;
    SetDefaultElement(DXUT_CONTROL_STATIC, 0, &element);
    SetRect(&rect, 0, 0, 136, 54);
    element.SetTexture(0, &rect, 0xffffffff);
    element.SetFont(0, 0xffffffff, 5);
    element.TextureColor.States[DXUT_STATE_NORMAL] = 0xc8ffffff;
    element.TextureColor.States[DXUT_STATE_PRESSED] = 0xff95b0d0;
    element.TextureColor.States[DXUT_STATE_MOUSEOVER] = 0xffb92228;
    element.FontColor.States[DXUT_STATE_MOUSEOVER] = 0xffffffff;
    element.FontColor.States[DXUT_STATE_NORMAL] = 0xffc8c8c8;
    SetDefaultElement(DXUT_CONTROL_BUTTON, 0, &element);
    SetRect(&rect, 0, 0, 136, 54);
    element.SetTexture(0, &rect, 0xffffff);
    element.TextureColor.States[DXUT_STATE_MOUSEOVER] = 0xffb92228;
    element.TextureColor.States[DXUT_STATE_PRESSED] = 0x3c505050;
    element.TextureColor.States[DXUT_STATE_FOCUS] = 0xc8ffffff;
    SetDefaultElement(DXUT_CONTROL_BUTTON, 1, &element);
    SetRect(&rect, 0, 54, 27, 81);
    element.SetTexture(0, &rect, 0xffffffff);
    element.SetFont(0, 0xffffffff, 4);
    element.FontColor.States[DXUT_STATE_DISABLED] = 0xc8c8c8c8;
    element.TextureColor.States[DXUT_STATE_NORMAL] = 0x96ffffff;
    element.TextureColor.States[DXUT_STATE_FOCUS] = 0xc8ffffff;
    element.TextureColor.States[DXUT_STATE_PRESSED] = 0xffffffff;
    SetDefaultElement(DXUT_CONTROL_CHECKBOX, 0, &element);
    SetRect(&rect, 27, 54, 54, 81);
    element.SetTexture(0, &rect, 0xffffffff);
    SetDefaultElement(DXUT_CONTROL_CHECKBOX, 1, &element);
    SetRect(&rect, 54, 54, 81, 81);
    element.SetTexture(0, &rect, 0xffffffff);
    element.SetFont(0, 0xffffffff, 4);
    element.FontColor.States[DXUT_STATE_DISABLED] = 0xc8c8c8c8;
    element.TextureColor.States[DXUT_STATE_NORMAL] = 0x96ffffff;
    element.TextureColor.States[DXUT_STATE_FOCUS] = 0xc8ffffff;
    element.TextureColor.States[DXUT_STATE_PRESSED] = 0xffffffff;
    SetDefaultElement(DXUT_CONTROL_RADIOBUTTON, 0, &element);
    SetRect(&rect, 81, 54, 108, 81);
    element.SetTexture(0, &rect, 0xffffffff);
    SetDefaultElement(DXUT_CONTROL_RADIOBUTTON, 1, &element);
    SetRect(&rect, 7, 81, 247, 123);
    element.SetTexture(0, &rect, 0xffffffff);
    element.SetFont(0, 0xffffffff, 5);
    element.TextureColor.States[DXUT_STATE_NORMAL] = 0xc8ffffff;
    element.TextureColor.States[DXUT_STATE_MOUSEOVER] = 0xffb92228;
    element.TextureColor.States[DXUT_STATE_FOCUS] = 0xffb92228;
    element.TextureColor.States[DXUT_STATE_DISABLED] = 0x46c8c8c8;
    element.FontColor.States[DXUT_STATE_MOUSEOVER] = 0xffffffff;
    element.FontColor.States[DXUT_STATE_PRESSED] = 0xff000000;
    element.FontColor.States[DXUT_STATE_DISABLED] = 0xc8c8c8c8;
    SetDefaultElement(DXUT_CONTROL_COMBOBOX, 0, &element);
    SetRect(&rect, 272, 0, 325, 49);
    element.SetTexture(0, &rect, 0xffffffff);
    element.TextureColor.States[DXUT_STATE_NORMAL] = 0xc8ffffff;
    element.TextureColor.States[DXUT_STATE_PRESSED] = 0xff969696;
    element.TextureColor.States[DXUT_STATE_FOCUS] = 0xff969696;
    element.TextureColor.States[DXUT_STATE_DISABLED] = 0x46ffffff;
    SetDefaultElement(DXUT_CONTROL_COMBOBOX, 1, &element);
    SetRect(&rect, 7, 123, 241, 265);
    element.SetTexture(0, &rect, 0xffffffff);
    element.SetFont(0, 0xffffffff, 0);
    element.TextureColor.Init(0xffb92228, 0xc8808080, 0);
    SetDefaultElement(DXUT_CONTROL_COMBOBOX, 2, &element);
    SetRect(&rect, 7, 266, 241, 289);
    element.SetTexture(0, &rect, 0xffffffff);
    element.SetFont(0, 0xffffffff, 0);
    element.TextureColor.Init(0xffc8c8c8, 0xc8808080, 0);
    SetDefaultElement(DXUT_CONTROL_COMBOBOX, 3, &element);
    SetRect(&rect, 1, 290, 280, 331);
    element.SetTexture(0, &rect, 0xffffffff);
    element.TextureColor.States[DXUT_STATE_NORMAL] = 0x96ffffff;
    element.TextureColor.States[DXUT_STATE_FOCUS] = 0xc8ffffff;
    element.TextureColor.States[DXUT_STATE_DISABLED] = 0x46ffffff;
    SetDefaultElement(DXUT_CONTROL_SLIDER, 0, &element);
    SetRect(&rect, 54, 54, 81, 81);
    element.SetTexture(0, &rect, 0xffffffff);
    element.TextureColor.Init(0xffb92228, 0xff95b0d0, 0);
    element.TextureColor.States[DXUT_STATE_MOUSEOVER] = 0xfff0f0f0;
    element.TextureColor.States[DXUT_STATE_PRESSED] = 0xffb92228;
    element.TextureColor.States[DXUT_STATE_FOCUS] = 0xffdcdcdc;
    SetDefaultElement(DXUT_CONTROL_SLIDER, 1, &element);
    SetRect(&rect, 243, 144, 265, 155);
    element.SetTexture(0, &rect, 0xffffffff);
    element.TextureColor.Init(0xffffffff, 0xffffffff, 0);
    SetDefaultElement(DXUT_CONTROL_SCROLLBAR, 0, &element);
    SetRect(&rect, 243, 124, 265, 144);
    element.SetTexture(0, &rect, 0xffffffff);
    element.TextureColor.Init(0xffffffff, 0xffffffff, 0);
    SetDefaultElement(DXUT_CONTROL_SCROLLBAR, 1, &element);
    SetRect(&rect, 243, 155, 265, 176);
    element.SetTexture(0, &rect, 0xffffffff);
    element.TextureColor.Init(0xffffffff, 0xffffffff, 0);
    SetDefaultElement(DXUT_CONTROL_SCROLLBAR, 2, &element);
    SetRect(&rect, 266, 123, 286, 167);
    element.SetTexture(0, &rect, 0xffffffff);
    element.TextureColor.Init(0xffb92228, 0xff95b0d0, 0);
    SetDefaultElement(DXUT_CONTROL_SCROLLBAR, 3, &element);
    element.SetFont(0, 0xff000000, 4);
    SetRect(&rect, 14, 90, 241, 113);
    element.SetTexture(0, &rect, 0xffffffff);
    SetDefaultElement(DXUT_CONTROL_EDITBOX, 0, &element);
    SetRect(&rect, 8, 82, 14, 90);
    element.SetTexture(0, &rect, 0xffffffff);
    SetDefaultElement(DXUT_CONTROL_EDITBOX, 1, &element);
    SetRect(&rect, 14, 82, 241, 90);
    element.SetTexture(0, &rect, 0xffffffff);
    SetDefaultElement(DXUT_CONTROL_EDITBOX, 2, &element);
    SetRect(&rect, 241, 82, 246, 90);
    element.SetTexture(0, &rect, 0xffffffff);
    SetDefaultElement(DXUT_CONTROL_EDITBOX, 3, &element);
    SetRect(&rect, 8, 90, 14, 113);
    element.SetTexture(0, &rect, 0xffffffff);
    SetDefaultElement(DXUT_CONTROL_EDITBOX, 4, &element);
    SetRect(&rect, 241, 90, 246, 113);
    element.SetTexture(0, &rect, 0xffffffff);
    SetDefaultElement(DXUT_CONTROL_EDITBOX, 5, &element);
    SetRect(&rect, 8, 113, 14, 121);
    element.SetTexture(0, &rect, 0xffffffff);
    SetDefaultElement(DXUT_CONTROL_EDITBOX, 6, &element);
    SetRect(&rect, 14, 113, 241, 121);
    element.SetTexture(0, &rect, 0xffffffff);
    SetDefaultElement(DXUT_CONTROL_EDITBOX, 7, &element);
    SetRect(&rect, 241, 113, 246, 121);
    element.SetTexture(0, &rect, 0xffffffff);
    SetDefaultElement(DXUT_CONTROL_EDITBOX, 8, &element);
    element.SetFont(0, 0xff000000, 4);
    SetRect(&rect, 14, 90, 241, 113);
    element.SetTexture(0, &rect, 0xffffffff);
    SetDefaultElement(DXUT_CONTROL_IMEEDITBOX, 0, &element);
    SetRect(&rect, 8, 82, 14, 90);
    element.SetTexture(0, &rect, 0xffffffff);
    SetDefaultElement(DXUT_CONTROL_IMEEDITBOX, 1, &element);
    SetRect(&rect, 14, 82, 241, 90);
    element.SetTexture(0, &rect, 0xffffffff);
    SetDefaultElement(DXUT_CONTROL_IMEEDITBOX, 2, &element);
    SetRect(&rect, 241, 82, 246, 90);
    element.SetTexture(0, &rect, 0xffffffff);
    SetDefaultElement(DXUT_CONTROL_IMEEDITBOX, 3, &element);
    SetRect(&rect, 8, 90, 14, 113);
    element.SetTexture(0, &rect, 0xffffffff);
    SetDefaultElement(DXUT_CONTROL_IMEEDITBOX, 4, &element);
    SetRect(&rect, 241, 90, 246, 113);
    element.SetTexture(0, &rect, 0xffffffff);
    SetDefaultElement(DXUT_CONTROL_IMEEDITBOX, 5, &element);
    SetRect(&rect, 8, 113, 14, 121);
    element.SetTexture(0, &rect, 0xffffffff);
    SetDefaultElement(DXUT_CONTROL_IMEEDITBOX, 6, &element);
    SetRect(&rect, 14, 113, 241, 121);
    element.SetTexture(0, &rect, 0xffffffff);
    SetDefaultElement(DXUT_CONTROL_IMEEDITBOX, 7, &element);
    SetRect(&rect, 241, 113, 246, 121);
    element.SetTexture(0, &rect, 0xffffffff);
    SetDefaultElement(DXUT_CONTROL_IMEEDITBOX, 8, &element);
    SetRect(&rect, 0, 0, 136, 54);
    element.SetTexture(0, &rect, 0xffffffff);
    element.SetFont(0, 0xffffffff, 5);
    SetDefaultElement(DXUT_CONTROL_IMEEDITBOX, 9, &element);
    SetRect(&rect, 13, 124, 241, 265);
    element.SetTexture(0, &rect, 0xffffffff);
    element.SetFont(1, 0xffffffff, 0x40);
    SetDefaultElement(DXUT_CONTROL_LISTBOX, 0, &element);
    SetRect(&rect, 17, 269, 241, 287);
    element.SetTexture(0, &rect, 0xffffffff);
    element.SetFont(1, 0xffffffff, 0x40);
    element.TextureColor.Init(0xffb92228, 0xc8808080, 0);
    SetDefaultElement(DXUT_CONTROL_LISTBOX, 1, &element);
}

// CDXUTDialogResourceManager

CDXUTDialogResourceManager::CDXUTDialogResourceManager() : m_bDevice(false) {}

CDXUTDialogResourceManager::~CDXUTDialogResourceManager()
{
    OnDestroyDevice();
    for (int i = 0; i < m_FontCache.GetSize(); i++)
        delete m_FontCache.GetAt(i);
    m_FontCache.RemoveAll();
    for (int i = 0; i < m_TextureCache.GetSize(); i++)
        delete m_TextureCache.GetAt(i);
    m_TextureCache.RemoveAll();
}

bool CDXUTDialogResourceManager::MsgProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    if (CDXUTIMEEditBox::StaticMsgProc(uMsg, wParam, lParam))
        return true;
    return false;
}

HRESULT CDXUTDialogResourceManager::OnCreateDevice()
{
    m_bDevice = true;
    for (int i = 0; i < m_FontCache.GetSize(); ++i)
        CreateFont(i);
    for (int j = 0; j < m_TextureCache.GetSize(); ++j)
        CreateTexture(j);
    InputResetIme();
    return S_OK;
}

void CDXUTDialogResourceManager::OnDestroyDevice()
{
    m_bDevice = false;
    for (int i = 0; i < m_FontCache.GetSize(); i++)
    {
        DXUTFontNode *pFontNode = m_FontCache.GetAt(i);
        delete pFontNode->pFont;
        pFontNode->pFont = nullptr;
    }
    for (int i = 0; i < m_TextureCache.GetSize(); i++)
    {
        DXUTTextureNode *pTextureNode = m_TextureCache.GetAt(i);
        if (pTextureNode->pTexture)
            RwRasterDestroy(pTextureNode->pTexture);
        pTextureNode->pTexture = nullptr;
    }
}

int CDXUTDialogResourceManager::AddFont(const char *face, LONG height, LONG weight)
{
    for (int i = 0; i < m_FontCache.GetSize(); ++i)
    {
        DXUTFontNode *node = m_FontCache.GetAt(i);
        if (!_strnicmp(node->strFace, face, MAX_PATH - 1) && node->nHeight == height && node->nWeight == weight)
            return i;
    }
    DXUTFontNode *node = new DXUTFontNode;
    ZeroMemory(node, sizeof(DXUTFontNode));
    StringCchCopyA(node->strFace, MAX_PATH, face);
    node->nHeight = height;
    node->nWeight = weight;
    m_FontCache.Add(node);
    int index = m_FontCache.GetSize() - 1;
    if (m_bDevice)
        CreateFont(index);
    return index;
}

HRESULT CDXUTDialogResourceManager::CreateFont(UINT index)
{
    DXUTFontNode *node = m_FontCache.GetAt(index);
    delete node->pFont;
    node->pFont = new CGuiFont;
    node->pFont->Create(node->nHeight, 0, node->nWeight, DEFAULT_CHARSET, DEFAULT_QUALITY, node->strFace);
    // samp wraps every dialog font in CFontWrapper
    node->pFont->SetColorTags(true);
    return S_OK;
}

int CDXUTDialogResourceManager::AddTexture(const char *strFilename)
{
    for (int i = 0; i < m_TextureCache.GetSize(); i++)
    {
        DXUTTextureNode *pTextureNode = m_TextureCache.GetAt(i);
        if (0 == _strnicmp(pTextureNode->strFilename, strFilename, MAX_PATH - 1))
            return i;
    }
    DXUTTextureNode *pNewTextureNode = new DXUTTextureNode();
    ZeroMemory(pNewTextureNode, sizeof(DXUTTextureNode));
    StringCchCopyA(pNewTextureNode->strFilename, MAX_PATH, strFilename);
    m_TextureCache.Add(pNewTextureNode);
    int iTexture = m_TextureCache.GetSize() - 1;
    if (m_bDevice)
        CreateTexture(iTexture);
    return iTexture;
}

HRESULT CDXUTDialogResourceManager::CreateTexture(UINT iTexture)
{
    DXUTTextureNode *pTextureNode = m_TextureCache.GetAt(iTexture);
    if (pTextureNode->strFilename[0] == 0)
        return S_OK;
    if (pTextureNode->pTexture)
        return S_OK;
    // D3DXCreateTextureFromFileEx with default sizes, mip chain and filters
    GuiImage image;
    if (!GuiLoadImage(pTextureNode->strFilename, image))
        return E_FAIL;
    pTextureNode->pTexture = GuiCreateRaster(image, true);
    if (!pTextureNode->pTexture)
        return E_FAIL;
    pTextureNode->dwWidth = image.width;
    pTextureNode->dwHeight = image.height;
    pTextureNode->nRasterWidth = RwRasterGetWidth(pTextureNode->pTexture);
    pTextureNode->nRasterHeight = RwRasterGetHeight(pTextureNode->pTexture);
    return S_OK;
}

// DXUTBlendColor / CDXUTElement

void DXUTBlendColor::Init(D3DCOLOR defaultColor, D3DCOLOR disabledColor, D3DCOLOR hiddenColor)
{
    for (int i = 0; i < MAX_CONTROL_STATES; i++)
        States[i] = defaultColor;
    States[DXUT_STATE_DISABLED] = disabledColor;
    States[DXUT_STATE_HIDDEN] = hiddenColor;
    Current = hiddenColor;
}

void DXUTBlendColor::Blend(UINT iState, float fElapsedTime, float fRate)
{
    DXUTColor destColor = States[iState];
    float s = 1.0f - powf(fRate, 30 * fElapsedTime);
    Current.r += s * (destColor.r - Current.r);
    Current.g += s * (destColor.g - Current.g);
    Current.b += s * (destColor.b - Current.b);
    Current.a += s * (destColor.a - Current.a);
}

void CDXUTElement::SetTexture(UINT iTexture, RECT *prcTexture, D3DCOLOR defaultTextureColor)
{
    this->iTexture = iTexture;
    if (prcTexture)
        rcTexture = *prcTexture;
    else
        SetRectEmpty(&rcTexture);
    TextureColor.Init(defaultTextureColor);
}

void CDXUTElement::SetFont(UINT iFont, D3DCOLOR defaultFontColor, DWORD dwTextFormat)
{
    this->iFont = iFont;
    this->dwTextFormat = dwTextFormat;
    FontColor.Init(defaultFontColor);
}

void CDXUTElement::Refresh()
{
    TextureColor.Current = TextureColor.States[DXUT_STATE_HIDDEN];
    FontColor.Current = FontColor.States[DXUT_STATE_HIDDEN];
}

// CDXUTControl

CDXUTControl::CDXUTControl(CDXUTDialog *pDialog)
{
    m_Type = DXUT_CONTROL_BUTTON;
    m_pDialog = pDialog;
    m_ID = 0;
    m_Index = 0;
    m_pUserData = nullptr;
    // dxut leaves the hotkey uninitialised, 0 never matches a key
    m_nHotkey = 0;

    m_bEnabled = true;
    m_bVisible = true;
    m_bMouseOver = false;
    m_bHasFocus = false;
    m_bIsDefault = false;

    // dxut resets the parent here, every subclass assigns it again
    m_pDialog = nullptr;

    m_x = 0;
    m_y = 0;
    m_width = 0;
    m_height = 0;

    ZeroMemory(&m_rcBoundingBox, sizeof(m_rcBoundingBox));
}

CDXUTControl::~CDXUTControl()
{
    for (int i = 0; i < m_Elements.GetSize(); ++i)
        delete m_Elements[i];
    m_Elements.RemoveAll();
}

void CDXUTControl::SetTextColor(D3DCOLOR Color)
{
    CDXUTElement *pElement = m_Elements.GetSize() ? m_Elements.GetAt(0) : nullptr;
    if (pElement)
        pElement->FontColor.States[DXUT_STATE_NORMAL] = Color;
}

HRESULT CDXUTControl::SetElement(UINT iElement, CDXUTElement *pElement)
{
    if (pElement == nullptr)
        return E_INVALIDARG;
    for (UINT i = m_Elements.GetSize(); i <= iElement; i++)
    {
        CDXUTElement *pNewElement = new CDXUTElement();
        memset(pNewElement, 0, sizeof(CDXUTElement));
        m_Elements.Add(pNewElement);
    }
    *m_Elements.GetAt(iElement) = *pElement;
    return S_OK;
}

void CDXUTControl::Refresh()
{
    m_bMouseOver = false;
    m_bHasFocus = false;
    for (int i = 0; i < m_Elements.GetSize(); i++)
        m_Elements.GetAt(i)->Refresh();
}

void CDXUTControl::UpdateRects()
{
    SetRect(&m_rcBoundingBox, m_x, m_y, m_x + m_width, m_y + m_height);
}

// CDXUTScrollBar

CDXUTScrollBar::CDXUTScrollBar(CDXUTDialog *pDialog)
{
    m_Type = DXUT_CONTROL_SCROLLBAR;
    m_pDialog = pDialog;

    m_bShowThumb = true;

    SetRect(&m_rcUpButton, 0, 0, 0, 0);
    SetRect(&m_rcDownButton, 0, 0, 0, 0);
    SetRect(&m_rcTrack, 0, 0, 0, 0);
    SetRect(&m_rcThumb, 0, 0, 0, 0);
    m_nPosition = 0;
    m_nPageSize = 1;
    m_nStart = 0;
    m_nEnd = 1;
    m_LastMouse.x = m_LastMouse.y = 0;
    m_Arrow = CLEAR;
    m_dArrowTS = 0.0;
}

CDXUTScrollBar::~CDXUTScrollBar() {}

void CDXUTScrollBar::UpdateRects()
{
    CDXUTControl::UpdateRects();

    // the arrows are square, the track fills the rest
    SetRect(&m_rcUpButton, m_rcBoundingBox.left, m_rcBoundingBox.top, m_rcBoundingBox.right,
            m_rcBoundingBox.top + RectWidth(m_rcBoundingBox));
    SetRect(&m_rcDownButton, m_rcBoundingBox.left, m_rcBoundingBox.bottom - RectWidth(m_rcBoundingBox),
            m_rcBoundingBox.right, m_rcBoundingBox.bottom);
    SetRect(&m_rcTrack, m_rcUpButton.left, m_rcUpButton.bottom, m_rcDownButton.right, m_rcDownButton.top);
    m_rcThumb.left = m_rcUpButton.left;
    m_rcThumb.right = m_rcUpButton.right;

    UpdateThumbRect();
}

void CDXUTScrollBar::UpdateThumbRect()
{
    if (m_nEnd - m_nStart > m_nPageSize)
    {
        int nThumbHeight = __max(RectHeight(m_rcTrack) * m_nPageSize / (m_nEnd - m_nStart), SCROLLBAR_MINTHUMBSIZE);
        int nMaxPosition = m_nEnd - m_nStart - m_nPageSize;
        m_rcThumb.top =
            m_rcTrack.top + (m_nPosition - m_nStart) * (RectHeight(m_rcTrack) - nThumbHeight) / nMaxPosition;
        m_rcThumb.bottom = m_rcThumb.top + nThumbHeight;
        m_bShowThumb = true;
    }
    else
    {
        // no content to scroll
        m_rcThumb.bottom = m_rcThumb.top;
        m_bShowThumb = false;
    }
}

void CDXUTScrollBar::Scroll(int nDelta)
{
    m_nPosition += nDelta;
    Cap();
    UpdateThumbRect();
}

void CDXUTScrollBar::ShowItem(int nIndex)
{
    if (nIndex < 0)
        nIndex = 0;
    if (nIndex >= m_nEnd)
        nIndex = m_nEnd - 1;
    if (m_nPosition > nIndex)
        m_nPosition = nIndex;
    else if (m_nPosition + m_nPageSize <= nIndex)
        m_nPosition = nIndex - m_nPageSize + 1;
    UpdateThumbRect();
}

bool CDXUTScrollBar::HandleKeyboard(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    return false;
}

bool CDXUTScrollBar::HandleMouse(UINT uMsg, POINT pt, WPARAM wParam, LPARAM lParam)
{
    m_LastMouse = pt;
    switch (uMsg)
    {
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
    {
        if (PtInRect(&m_rcUpButton, pt))
        {
            DXUTSetCapture();
            if (m_nPosition > m_nStart)
                --m_nPosition;
            UpdateThumbRect();
            m_Arrow = CLICKED_UP;
            m_dArrowTS = DXUTGetTime();
            return true;
        }
        if (PtInRect(&m_rcDownButton, pt))
        {
            DXUTSetCapture();
            if (m_nPosition + m_nPageSize < m_nEnd)
                ++m_nPosition;
            UpdateThumbRect();
            m_Arrow = CLICKED_DOWN;
            m_dArrowTS = DXUTGetTime();
            return true;
        }
        if (PtInRect(&m_rcThumb, pt))
        {
            DXUTSetCapture();
            g_dxutScrollThumbOffsetY = pt.y - m_rcThumb.top;
            g_dxutScrollDragging = true;
            return true;
        }
        // a click on the track pages
        if (m_rcThumb.left <= pt.x && m_rcThumb.right > pt.x)
        {
            DXUTSetCapture();
            if (m_rcThumb.top > pt.y && m_rcTrack.top <= pt.y)
            {
                Scroll(-(m_nPageSize - 1));
                return true;
            }
            else if (m_rcThumb.bottom <= pt.y && m_rcTrack.bottom > pt.y)
            {
                Scroll(m_nPageSize - 1);
                return true;
            }
        }
        break;
    }

    case WM_LBUTTONUP:
    {
        g_dxutScrollDragging = false;
        DXUTReleaseCapture();
        UpdateThumbRect();
        m_Arrow = CLEAR;
        break;
    }

    case WM_MOUSEMOVE:
    {
        if (g_dxutScrollDragging)
        {
            m_rcThumb.bottom += pt.y - g_dxutScrollThumbOffsetY - m_rcThumb.top;
            m_rcThumb.top = pt.y - g_dxutScrollThumbOffsetY;
            if (m_rcThumb.top < m_rcTrack.top)
                OffsetRect(&m_rcThumb, 0, m_rcTrack.top - m_rcThumb.top);
            else if (m_rcThumb.bottom > m_rcTrack.bottom)
                OffsetRect(&m_rcThumb, 0, m_rcTrack.bottom - m_rcThumb.bottom);

            int nMaxFirstItem = m_nEnd - m_nStart - m_nPageSize;
            int nMaxThumb = RectHeight(m_rcTrack) - RectHeight(m_rcThumb);
            // dxut divides by these unchecked, a full track would crash
            if (nMaxFirstItem > 0 && nMaxThumb > 0)
                m_nPosition =
                    m_nStart + (m_rcThumb.top - m_rcTrack.top + nMaxThumb / (nMaxFirstItem * 2)) * nMaxFirstItem /
                                   nMaxThumb;
            return true;
        }
        break;
    }
    }
    return false;
}

void CDXUTScrollBar::Render(float fElapsedTime)
{
    // arrow auto repeat, dead in samp since DXUTGetTime never advances
    if (m_Arrow != CLEAR)
    {
        double dCurrTime = DXUTGetTime();
        if (PtInRect(&m_rcUpButton, m_LastMouse))
        {
            switch (m_Arrow)
            {
            case CLICKED_UP:
                if (SCROLLBAR_ARROWCLICK_DELAY < dCurrTime - m_dArrowTS)
                {
                    Scroll(-1);
                    m_Arrow = HELD_UP;
                    m_dArrowTS = dCurrTime;
                }
                break;
            case HELD_UP:
                if (SCROLLBAR_ARROWCLICK_REPEAT < dCurrTime - m_dArrowTS)
                {
                    Scroll(-1);
                    m_dArrowTS = dCurrTime;
                }
                break;
            default:
                break;
            }
        }
        else if (PtInRect(&m_rcDownButton, m_LastMouse))
        {
            switch (m_Arrow)
            {
            case CLICKED_DOWN:
                if (SCROLLBAR_ARROWCLICK_DELAY < dCurrTime - m_dArrowTS)
                {
                    Scroll(1);
                    m_Arrow = HELD_DOWN;
                    m_dArrowTS = dCurrTime;
                }
                break;
            case HELD_DOWN:
                if (SCROLLBAR_ARROWCLICK_REPEAT < dCurrTime - m_dArrowTS)
                {
                    Scroll(1);
                    m_dArrowTS = dCurrTime;
                }
                break;
            default:
                break;
            }
        }
    }

    DXUT_CONTROL_STATE iState = DXUT_STATE_NORMAL;
    if (m_bVisible == false)
        iState = DXUT_STATE_HIDDEN;
    else if (m_bEnabled == false || m_bShowThumb == false)
        iState = DXUT_STATE_DISABLED;
    else if (m_bMouseOver)
        iState = DXUT_STATE_MOUSEOVER;
    else if (m_bHasFocus)
        iState = DXUT_STATE_FOCUS;

    float fBlendRate = (iState == DXUT_STATE_PRESSED) ? 0.0f : 0.8f;

    CDXUTElement *pElement = m_Elements.GetAt(0);
    pElement->TextureColor.Blend(iState, fElapsedTime, fBlendRate);
    m_pDialog->DrawSprite(pElement, &m_rcTrack);

    pElement = m_Elements.GetAt(1);
    pElement->TextureColor.Blend(iState, fElapsedTime, fBlendRate);
    m_pDialog->DrawSprite(pElement, &m_rcUpButton);

    pElement = m_Elements.GetAt(2);
    pElement->TextureColor.Blend(iState, fElapsedTime, fBlendRate);
    m_pDialog->DrawSprite(pElement, &m_rcDownButton);

    pElement = m_Elements.GetAt(3);
    pElement->TextureColor.Blend(iState, fElapsedTime, fBlendRate);
    m_pDialog->DrawSprite(pElement, &m_rcThumb);
}

void CDXUTScrollBar::SetTrackRange(int nStart, int nEnd)
{
    m_nStart = nStart;
    m_nEnd = nEnd;
    Cap();
    UpdateThumbRect();
}

void CDXUTScrollBar::Cap()
{
    if (m_nPosition < m_nStart || m_nEnd - m_nStart <= m_nPageSize)
        m_nPosition = m_nStart;
    else if (m_nPosition + m_nPageSize > m_nEnd)
        m_nPosition = m_nEnd - m_nPageSize;
}

// CUniBuffer

// samp converts WM_CHAR bytes with CP_ACP; the window is ansi, so the bytes arrive in the keyboard
// layout's code page and are converted with that one to show other scripts correctly
static UINT InputCharCodePage()
{
    char value[8];
    LCID locale = MAKELCID(LOWORD(GetKeyboardLayout(0)), SORT_DEFAULT);
    if (GetLocaleInfoA(locale, LOCALE_IDEFAULTANSICODEPAGE, value, sizeof(value)))
    {
        UINT cp = (UINT)atoi(value);
        if (cp)
            return cp;
    }
    return CP_ACP;
}

CUniBuffer::CUniBuffer(int nInitialSize)
{
    m_nBufferSize = 0;
    m_pwszBuffer = nullptr;
    m_bAnalyseRequired = true;
    m_Analysis = nullptr;
    m_pFontNode = nullptr;
    m_pendingLeadByte = 0;
    m_nativeMaskText = false;

    if (nInitialSize > 0)
        SetBufferSize(nInitialSize);
}

CUniBuffer::~CUniBuffer()
{
    delete[] m_pwszBuffer;
    if (m_Analysis)
        ScriptStringFree(&m_Analysis);
}

bool CUniBuffer::SetBufferSize(int nNewSize)
{
    if (m_nBufferSize == DXUT_MAX_EDITBOXLENGTH)
        return false;

    int nAllocateSize = (nNewSize == -1 || nNewSize < m_nBufferSize * 2) ? (m_nBufferSize ? m_nBufferSize * 2 : 256)
                                                                         : nNewSize * 2;
    if (nAllocateSize > DXUT_MAX_EDITBOXLENGTH)
        nAllocateSize = DXUT_MAX_EDITBOXLENGTH;

    WCHAR *pTempBuffer = new WCHAR[nAllocateSize];
    if (m_pwszBuffer)
    {
        CopyMemory(pTempBuffer, m_pwszBuffer, m_nBufferSize * sizeof(WCHAR));
        delete[] m_pwszBuffer;
    }
    else
    {
        ZeroMemory(pTempBuffer, sizeof(WCHAR) * nAllocateSize);
    }
    m_pwszBuffer = pTempBuffer;
    m_nBufferSize = nAllocateSize;
    return true;
}

HRESULT CUniBuffer::Analyse()
{
    if (m_Analysis)
        ScriptStringFree(&m_Analysis);

    SCRIPT_CONTROL control;
    SCRIPT_STATE state;
    ZeroMemory(&control, sizeof(control));
    ZeroMemory(&state, sizeof(state));
    ScriptApplyDigitSubstitution(nullptr, &control, &state);

    if (!m_pFontNode)
        return E_FAIL;

    const bool masked = m_nativeMaskText;
    CGuiFont *font = m_pFontNode->pFont;
    HDC dc = font ? font->GetDC() : nullptr;
    const WCHAR *text = masked ? InputMaskWideText(m_pwszBuffer) : m_pwszBuffer;
    int glyphCount = lstrlenW(text) * 3 / 2 + 16;
    int characterCount = lstrlenW(text) + 1;
    HRESULT result = ScriptStringAnalyse(dc, text, characterCount, glyphCount, -1,
                                         SSA_BREAK | SSA_GLYPHS | SSA_FALLBACK | SSA_LINK, 0, &control, &state, nullptr,
                                         nullptr, nullptr, &m_Analysis);
    if (SUCCEEDED(result))
        m_bAnalyseRequired = false;
    return result;
}

WCHAR &CUniBuffer::operator[](int n)
{
    m_bAnalyseRequired = true;
    return m_pwszBuffer[n];
}

void CUniBuffer::Clear()
{
    *m_pwszBuffer = L'\0';
    m_bAnalyseRequired = true;
}

// returns false while a dbcs lead byte waits for its trail
bool CUniBuffer::AnsiCharToWide(char value, WCHAR *out)
{
    UINT cp = InputCharCodePage();
    DWORD wide = 0;
    if (m_pendingLeadByte)
    {
        char bytes[3];
        bytes[0] = (char)m_pendingLeadByte;
        bytes[1] = value;
        bytes[2] = 0;
        MultiByteToWideChar(cp, 0, bytes, 2, (LPWSTR)&wide, 1);
        m_pendingLeadByte = 0;
        *out = (WCHAR)wide;
        return true;
    }
    if (IsDBCSLeadByteEx(cp, (BYTE)value))
    {
        m_pendingLeadByte = (BYTE)value;
        return false;
    }
    MultiByteToWideChar(cp, 0, &value, 1, (LPWSTR)&wide, 1);
    *out = (WCHAR)wide;
    return true;
}

bool CUniBuffer::InsertChar(int index, char value)
{
    WCHAR wide;
    if (!AnsiCharToWide(value, &wide))
        return false;
    InsertChar(index, wide);
    return true;
}

bool CUniBuffer::OverwriteAnsiChar(int index, char value)
{
    WCHAR wide;
    bool trail = m_pendingLeadByte != 0;
    if (!AnsiCharToWide(value, &wide))
        return false;
    // samp inserts a completed dbcs pair here
    if (trail)
    {
        InsertChar(index, wide);
        return true;
    }
    // samp's native code corrupts memory here (this[index] = CUniBuffer(...)), overwrite the char instead
    (*this)[index] = wide;
    return true;
}

bool CUniBuffer::InsertChar(int nIndex, WCHAR wChar)
{
    if (nIndex < 0 || nIndex > lstrlenW(m_pwszBuffer))
        return false;
    if (GetTextSize() + 1 >= DXUT_MAX_EDITBOXLENGTH)
        return false;
    if (lstrlenW(m_pwszBuffer) + 1 >= m_nBufferSize)
    {
        if (!SetBufferSize(-1))
            return false;
    }

    // shift the tail right by one, terminator included
    WCHAR *dest = m_pwszBuffer + lstrlenW(m_pwszBuffer) + 1;
    WCHAR *stop = m_pwszBuffer + nIndex;
    WCHAR *src = dest - 1;
    while (dest > stop)
        *dest-- = *src--;

    m_pwszBuffer[nIndex] = wChar;
    m_bAnalyseRequired = true;
    return true;
}

bool CUniBuffer::RemoveChar(int nIndex)
{
    if (!lstrlenW(m_pwszBuffer) || nIndex < 0 || nIndex >= lstrlenW(m_pwszBuffer))
        return false;
    MoveMemory(m_pwszBuffer + nIndex, m_pwszBuffer + nIndex + 1, sizeof(WCHAR) * (lstrlenW(m_pwszBuffer) - nIndex));
    m_bAnalyseRequired = true;
    return true;
}

bool CUniBuffer::InsertString(int nIndex, const WCHAR *pStr, int nCount)
{
    if (nIndex > lstrlenW(m_pwszBuffer))
        return false;
    if (-1 == nCount)
        nCount = lstrlenW(pStr);
    if (GetTextSize() + nCount >= DXUT_MAX_EDITBOXLENGTH)
        return false;
    if (lstrlenW(m_pwszBuffer) + nCount >= m_nBufferSize)
    {
        if (!SetBufferSize(lstrlenW(m_pwszBuffer) + nCount + 1))
            return false;
    }
    MoveMemory(m_pwszBuffer + nIndex + nCount, m_pwszBuffer + nIndex,
               sizeof(WCHAR) * (lstrlenW(m_pwszBuffer) - nIndex + 1));
    CopyMemory(m_pwszBuffer + nIndex, pStr, nCount * sizeof(WCHAR));
    m_bAnalyseRequired = true;
    return true;
}

bool CUniBuffer::SetText(const char *text)
{
    if (lstrlenA(text) > 1024)
        return false;
    wchar_t converted[2048];
    InputBufferAnsiToWide(text, converted, 2048);
    SetText(converted);
    return true;
}

bool CUniBuffer::SetText(LPCWSTR wszText)
{
    int nRequired = lstrlenW(wszText) + 1;
    if (nRequired >= DXUT_MAX_EDITBOXLENGTH)
        return false;
    while (GetBufferSize() < nRequired)
        if (!SetBufferSize(-1))
            break;
    if (GetBufferSize() >= nRequired)
    {
        StringCchCopyW(m_pwszBuffer, GetBufferSize(), wszText);
        m_bAnalyseRequired = true;
        return true;
    }
    return false;
}

HRESULT CUniBuffer::CPtoX(int nCP, BOOL bTrail, int *pX)
{
    *pX = 0;
    HRESULT hr = S_OK;
    if (m_bAnalyseRequired)
        hr = Analyse();
    if (SUCCEEDED(hr))
        hr = ScriptStringCPtoX(m_Analysis, nCP, bTrail, pX);
    return hr;
}

HRESULT CUniBuffer::XtoCP(int nX, int *pCP, int *pnTrail)
{
    *pCP = 0;
    *pnTrail = FALSE;
    HRESULT hr = S_OK;
    if (m_bAnalyseRequired)
        hr = Analyse();
    if (SUCCEEDED(hr))
        hr = ScriptStringXtoCP(m_Analysis, nX, pCP, pnTrail);

    // uniscribe returns -1/trail left of the string and past the end on the right
    if (*pCP == -1 && *pnTrail == TRUE)
    {
        *pCP = 0;
        *pnTrail = FALSE;
    }
    else if (*pCP > lstrlenW(m_pwszBuffer) && *pnTrail == FALSE)
    {
        *pCP = lstrlenW(m_pwszBuffer);
        *pnTrail = TRUE;
    }
    return hr;
}

void CUniBuffer::GetPriorItemPos(int nCP, int *pPrior)
{
    *pPrior = nCP;
    if (m_bAnalyseRequired)
        if (FAILED(Analyse()))
            return;

    const SCRIPT_LOGATTR *pLogAttr = ScriptString_pLogAttr(m_Analysis);
    if (!pLogAttr)
        return;
    if (!ScriptString_pcOutChars(m_Analysis))
        return;
    int nInitial = *ScriptString_pcOutChars(m_Analysis);
    if (nCP - 1 < nInitial)
        nInitial = nCP - 1;
    for (int i = nInitial; i > 0; --i)
        if (pLogAttr[i].fWordStop || (!pLogAttr[i].fWhiteSpace && pLogAttr[i - 1].fWhiteSpace))
        {
            *pPrior = i;
            return;
        }
    *pPrior = 0;
}

void CUniBuffer::GetNextItemPos(int nCP, int *pPrior)
{
    *pPrior = nCP;
    HRESULT hr = S_OK;
    if (m_bAnalyseRequired)
        hr = Analyse();
    if (FAILED(hr))
        return;

    const SCRIPT_LOGATTR *pLogAttr = ScriptString_pLogAttr(m_Analysis);
    if (!pLogAttr)
        return;
    if (!ScriptString_pcOutChars(m_Analysis))
        return;
    int nInitial = *ScriptString_pcOutChars(m_Analysis);
    if (nCP + 1 < nInitial)
        nInitial = nCP + 1;
    for (int i = nInitial; i < *ScriptString_pcOutChars(m_Analysis) - 1; ++i)
    {
        if (pLogAttr[i].fWordStop)
        {
            *pPrior = i;
            return;
        }
        else if (pLogAttr[i].fWhiteSpace && !pLogAttr[i + 1].fWhiteSpace)
        {
            *pPrior = i + 1;
            return;
        }
    }
    *pPrior = *ScriptString_pcOutChars(m_Analysis) - 1;
}

// CDXUTEditBox

CDXUTEditBox::CDXUTEditBox(CDXUTDialog *pDialog)
{
    m_Type = DXUT_CONTROL_EDITBOX;
    m_pDialog = pDialog;

    m_nBorder = 5;
    m_nSpacing = 4;

    m_bCaretOn = true;
    s_bHideCaret = false;

    m_nFirstVisible = 0;
    m_nSelStart = 0;
    m_nCaret = 0;
    m_bMouseDrag = false;
    m_nativeFlag126 = false;

    m_TextColor = 0xff101010;
    m_SelTextColor = 0xffffffff;
    m_SelBkColor = 0xff28325c;
    m_CaretColor = 0xff000000;
    m_bInsertMode = true;
    ZeroMemory(&m_rcText, sizeof(m_rcText));
    ZeroMemory(m_rcRender, sizeof(m_rcRender));
}

CDXUTEditBox::~CDXUTEditBox() {}

void CDXUTEditBox::PlaceCaret(int nCP)
{
    m_nCaret = nCP;

    int nX1st, nX, nX2;
    m_Buffer.CPtoX(m_nFirstVisible, FALSE, &nX1st);
    m_Buffer.CPtoX(nCP, FALSE, &nX);
    if (nCP == m_Buffer.GetTextSize())
        nX2 = nX;
    else
        m_Buffer.CPtoX(nCP, TRUE, &nX2);

    // scroll so the caret stays inside the text rect
    if (nX < nX1st)
    {
        m_nFirstVisible = nCP;
    }
    else if (nX2 > nX1st + RectWidth(m_rcText))
    {
        int nXNewLeft = nX2 - RectWidth(m_rcText);
        int nCPNew1st, nNewTrail;
        m_Buffer.XtoCP(nXNewLeft, &nCPNew1st, &nNewTrail);
        int nXNew1st;
        m_Buffer.CPtoX(nCPNew1st, FALSE, &nXNew1st);
        if (nXNew1st < nXNewLeft)
            ++nCPNew1st;
        m_nFirstVisible = nCPNew1st;
    }
}

void CDXUTEditBox::ClearText()
{
    m_Buffer.Clear();
    m_nFirstVisible = 0;
    PlaceCaret(0);
    m_nSelStart = 0;
}

void CDXUTEditBox::SetText(LPCWSTR wszText, bool bSelected)
{
    m_Buffer.SetText(wszText);
    m_nFirstVisible = 0;
    PlaceCaret(m_Buffer.GetTextSize());
    m_nSelStart = bSelected ? 0 : m_nCaret;
}

void CDXUTEditBox::SetText(const char *text, bool selected)
{
    m_Buffer.SetText(text);
    m_nFirstVisible = 0;
    PlaceCaret(m_Buffer.GetTextSize());
    m_nSelStart = selected ? 0 : m_nCaret;
}

const char *CDXUTEditBox::GetText()
{
    return InputWideToAnsi(m_Buffer.GetBuffer());
}

void CDXUTEditBox::SetPasswordMode(bool enabled)
{
    m_nativeFlag126 = enabled;
    m_Buffer.m_nativeMaskText = enabled;
}

void CDXUTEditBox::DeleteSelectionText()
{
    int nFirst = __min(m_nCaret, m_nSelStart);
    int nLast = __max(m_nCaret, m_nSelStart);
    PlaceCaret(nFirst);
    m_nSelStart = m_nCaret;
    for (int i = nFirst; i < nLast; ++i)
        m_Buffer.RemoveChar(nFirst);
}

void CDXUTEditBox::UpdateRects()
{
    CDXUTControl::UpdateRects();

    m_rcText = m_rcBoundingBox;
    InflateRect(&m_rcText, -m_nBorder, -m_nBorder);

    // the nine border pieces
    m_rcRender[0] = m_rcText;
    SetRect(&m_rcRender[1], m_rcBoundingBox.left, m_rcBoundingBox.top, m_rcText.left, m_rcText.top);
    SetRect(&m_rcRender[2], m_rcText.left, m_rcBoundingBox.top, m_rcText.right, m_rcText.top);
    SetRect(&m_rcRender[3], m_rcText.right, m_rcBoundingBox.top, m_rcBoundingBox.right, m_rcText.top);
    SetRect(&m_rcRender[4], m_rcBoundingBox.left, m_rcText.top, m_rcText.left, m_rcText.bottom);
    SetRect(&m_rcRender[5], m_rcText.right, m_rcText.top, m_rcBoundingBox.right, m_rcText.bottom);
    SetRect(&m_rcRender[6], m_rcBoundingBox.left, m_rcText.bottom, m_rcText.left, m_rcBoundingBox.bottom);
    SetRect(&m_rcRender[7], m_rcText.left, m_rcText.bottom, m_rcText.right, m_rcBoundingBox.bottom);
    SetRect(&m_rcRender[8], m_rcText.right, m_rcText.bottom, m_rcBoundingBox.right, m_rcBoundingBox.bottom);

    InflateRect(&m_rcText, -m_nSpacing, -m_nSpacing);
}

void CDXUTEditBox::CopyToClipboard()
{
    if (m_nCaret != m_nSelStart && OpenClipboard(nullptr))
    {
        EmptyClipboard();
        HGLOBAL hBlock = GlobalAlloc(GMEM_MOVEABLE, sizeof(WCHAR) * (m_Buffer.GetTextSize() + 1));
        if (hBlock)
        {
            WCHAR *pwszText = (WCHAR *)GlobalLock(hBlock);
            if (pwszText)
            {
                int nFirst = __min(m_nCaret, m_nSelStart);
                int nLast = __max(m_nCaret, m_nSelStart);
                if (nLast - nFirst > 0)
                    CopyMemory(pwszText, m_Buffer.GetBuffer() + nFirst, (nLast - nFirst) * sizeof(WCHAR));
                pwszText[nLast - nFirst] = L'\0';
                GlobalUnlock(hBlock);
            }
            // the clipboard owns the block once set, dxut freed it afterwards
            if (!SetClipboardData(CF_UNICODETEXT, hBlock))
                GlobalFree(hBlock);
        }
        CloseClipboard();
    }
}

void CDXUTEditBox::PasteFromClipboard()
{
    DeleteSelectionText();
    if (OpenClipboard(nullptr))
    {
        HANDLE handle = GetClipboardData(CF_UNICODETEXT);
        if (handle)
        {
            WCHAR *pwszText = (WCHAR *)GlobalLock(handle);
            if (pwszText)
            {
                if (m_Buffer.InsertString(m_nCaret, pwszText))
                    PlaceCaret(m_nCaret + lstrlenW(pwszText));
                m_nSelStart = m_nCaret;
                GlobalUnlock(handle);
            }
        }
        CloseClipboard();
    }
}

bool CDXUTEditBox::HandleKeyboard(UINT uMsg, WPARAM wParam, LPARAM lParam)
{
    if (!m_bEnabled || !m_bVisible)
        return false;

    bool bHandled = false;
    switch (uMsg)
    {
    case WM_KEYDOWN:
    {
        switch (wParam)
        {
        case VK_TAB:
            // the dialog cycles focus
            break;

        case VK_HOME:
            PlaceCaret(0);
            if (GetKeyState(VK_SHIFT) >= 0)
                m_nSelStart = m_nCaret;
            ResetCaretBlink();
            bHandled = true;
            break;

        case VK_END:
            PlaceCaret(m_Buffer.GetTextSize());
            if (GetKeyState(VK_SHIFT) >= 0)
                m_nSelStart = m_nCaret;
            ResetCaretBlink();
            bHandled = true;
            break;

        case VK_INSERT:
            if (GetKeyState(VK_CONTROL) < 0)
                CopyToClipboard();
            else if (GetKeyState(VK_SHIFT) < 0)
                PasteFromClipboard();
            else
                m_bInsertMode = !m_bInsertMode;
            break;

        case VK_DELETE:
            if (m_nCaret != m_nSelStart)
            {
                DeleteSelectionText();
                m_pDialog->SendEvent(EVENT_EDITBOX_CHANGE, true, this);
            }
            else
            {
                if (m_Buffer.RemoveChar(m_nCaret))
                    m_pDialog->SendEvent(EVENT_EDITBOX_CHANGE, true, this);
            }
            ResetCaretBlink();
            bHandled = true;
            break;

        case VK_LEFT:
            if (GetKeyState(VK_CONTROL) < 0)
            {
                m_Buffer.GetPriorItemPos(m_nCaret, &m_nCaret);
                PlaceCaret(m_nCaret);
            }
            else if (m_nCaret > 0)
                PlaceCaret(m_nCaret - 1);
            if (GetKeyState(VK_SHIFT) >= 0)
                m_nSelStart = m_nCaret;
            ResetCaretBlink();
            bHandled = true;
            break;

        case VK_RIGHT:
            if (GetKeyState(VK_CONTROL) < 0)
            {
                m_Buffer.GetNextItemPos(m_nCaret, &m_nCaret);
                PlaceCaret(m_nCaret);
            }
            else if (m_nCaret < m_Buffer.GetTextSize())
                PlaceCaret(m_nCaret + 1);
            if (GetKeyState(VK_SHIFT) >= 0)
                m_nSelStart = m_nCaret;
            ResetCaretBlink();
            bHandled = true;
            break;

        case VK_UP:
        case VK_DOWN:
            // trapped so focus does not cycle
            bHandled = true;
            break;

        default:
            bHandled = wParam != VK_ESCAPE;
        }
    }
    }
    return bHandled;
}

bool CDXUTEditBox::HandleMouse(UINT uMsg, POINT pt, WPARAM wParam, LPARAM lParam)
{
    if (!m_bEnabled || !m_bVisible)
        return false;

    switch (uMsg)
    {
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
    {
        if (!m_bHasFocus)
            m_pDialog->RequestFocus(this);
        if (!ContainsPoint(pt))
            return false;

        m_bMouseDrag = true;
        DXUTSetCapture();
        int nCP, nTrail, nX1st;
        m_Buffer.CPtoX(m_nFirstVisible, FALSE, &nX1st);
        if (SUCCEEDED(m_Buffer.XtoCP(pt.x - m_rcText.left + nX1st, &nCP, &nTrail)))
        {
            if (nTrail && nCP < m_Buffer.GetTextSize())
                PlaceCaret(nCP + 1);
            else
                PlaceCaret(nCP);
            m_nSelStart = m_nCaret;
            ResetCaretBlink();
        }
        return true;
    }

    case WM_LBUTTONUP:
        DXUTReleaseCapture();
        m_bMouseDrag = false;
        break;

    case WM_MOUSEMOVE:
        if (m_bMouseDrag)
        {
            int nCP, nTrail, nX1st;
            m_Buffer.CPtoX(m_nFirstVisible, FALSE, &nX1st);
            if (SUCCEEDED(m_Buffer.XtoCP(pt.x - m_rcText.left + nX1st, &nCP, &nTrail)))
            {
                if (nTrail && nCP < m_Buffer.GetTextSize())
                    PlaceCaret(nCP + 1);
                else
                    PlaceCaret(nCP);
            }
        }
        break;
    }
    return false;
}

void CDXUTEditBox::OnFocusIn()
{
    CDXUTControl::OnFocusIn();
    ResetCaretBlink();
}

void CDXUTEditBox::ResetCaretBlink()
{
    m_bCaretOn = true;
}

bool CDXUTEditBox::MsgProc(UINT message, WPARAM wparam, LPARAM lparam)
{
    if (!m_bEnabled || !m_bVisible)
        return false;

    if (message == WM_KEYUP)
    {
        if (wparam != VK_RETURN)
            return false;
        m_pDialog->SendEvent(EVENT_EDITBOX_STRING, true, this);
        return true;
    }
    if (message != WM_CHAR)
        return false;

    WCHAR value = (WCHAR)wparam;
    switch (value)
    {
    case VK_BACK:
        if (m_nCaret != m_nSelStart)
        {
            DeleteSelectionText();
            m_pDialog->SendEvent(EVENT_EDITBOX_CHANGE, true, this);
        }
        else if (m_nCaret > 0)
        {
            PlaceCaret(m_nCaret - 1);
            m_nSelStart = m_nCaret;
            m_Buffer.RemoveChar(m_nCaret);
            m_pDialog->SendEvent(EVENT_EDITBOX_CHANGE, true, this);
        }
        ResetCaretBlink();
        break;

    case 3: // ctrl-c
    case 24: // ctrl-x
        CopyToClipboard();
        if (value == 24)
        {
            DeleteSelectionText();
            m_pDialog->SendEvent(EVENT_EDITBOX_CHANGE, true, this);
        }
        break;

    case 22: // ctrl-v
        PasteFromClipboard();
        m_pDialog->SendEvent(EVENT_EDITBOX_CHANGE, true, this);
        break;

    case 1: // ctrl-a
        if (m_nSelStart == m_nCaret)
        {
            m_nSelStart = 0;
            PlaceCaret(m_Buffer.GetTextSize());
        }
        break;

    default:
    {
        // other control characters
        if (value >= 2 && value <= 29)
            break;
        if (m_nCaret != m_nSelStart)
            DeleteSelectionText();
        // samp caps the text at 128 bytes in the ansi code page
        if (strlen(InputWideToAnsi(m_Buffer.GetBuffer())) >= 128)
            break;
        bool inserted;
        if (!m_bInsertMode && m_nCaret < m_Buffer.GetTextSize())
        {
            if (value > 255)
            {
                m_Buffer[m_nCaret] = value;
                inserted = true;
            }
            else
                inserted = m_Buffer.OverwriteAnsiChar(m_nCaret, (char)wparam);
        }
        else
        {
            if (value > 255)
                inserted = m_Buffer.InsertChar(m_nCaret, value);
            else
                inserted = m_Buffer.InsertChar(m_nCaret, (char)wparam);
        }
        if (inserted)
        {
            PlaceCaret(m_nCaret + 1);
            m_nSelStart = m_nCaret;
        }
        ResetCaretBlink();
        m_pDialog->SendEvent(EVENT_EDITBOX_CHANGE, true, this);
        break;
    }
    }
    return true;
}

void CDXUTEditBox::Render(float fElapsedTime)
{
    if (!m_bVisible)
        return;

    int selectionX = 0, caretX = 0;
    CDXUTElement *element = m_Elements.GetAt(0);
    if (element)
    {
        m_Buffer.SetFontNode(m_pDialog->GetFont(element->iFont));
        PlaceCaret(m_nCaret);
    }

    for (int e = 0; e < 9; ++e)
    {
        element = m_Elements.GetAt(e);
        element->TextureColor.Blend(DXUT_STATE_NORMAL, fElapsedTime, 0.7f);
        m_pDialog->DrawSprite(element, &m_rcRender[e]);
    }

    int firstX;
    m_Buffer.CPtoX(m_nFirstVisible, FALSE, &firstX);
    m_Buffer.CPtoX(m_nCaret, FALSE, &caretX);
    if (m_nCaret != m_nSelStart)
        m_Buffer.CPtoX(m_nSelStart, FALSE, &selectionX);
    else
        selectionX = caretX;

    RECT selection = {0, 0, 0, 0};
    if (m_nCaret != m_nSelStart)
    {
        int left = caretX, right = selectionX;
        if (left > right)
        {
            int temporary = left;
            left = right;
            right = temporary;
        }
        SetRect(&selection, left, m_rcText.top, right, m_rcText.bottom);
        OffsetRect(&selection, m_rcText.left - firstX, 0);
        IntersectRect(&selection, &m_rcText, &selection);
        m_pDialog->DrawRect(&selection, m_SelBkColor);
    }

    m_Elements.GetAt(0)->FontColor.Current = m_TextColor;
    const WCHAR *text = m_Buffer.GetBuffer() + m_nFirstVisible;
    if (m_nativeFlag126)
        text = InputMaskWideText(text);
    m_pDialog->DrawTextW(text, m_Elements.GetAt(0), &m_rcText, false, -1);

    if (m_nCaret != m_nSelStart)
    {
        int first = __max(m_nFirstVisible, __min(m_nSelStart, m_nCaret));
        int count = __max(m_nSelStart, m_nCaret) - first;
        m_Elements.GetAt(0)->FontColor.Current = m_SelTextColor;
        text = m_Buffer.GetBuffer() + first;
        if (m_nativeFlag126)
            text = InputMaskWideText(text);
        m_pDialog->DrawTextW(text, m_Elements.GetAt(0), &selection, false, count);
    }

    // samp drops the caret blink, it is drawn every frame
    if (m_bVisible && m_bEnabled)
    {
        RECT caret = {m_rcText.left - firstX + caretX - 1, m_rcText.top, m_rcText.left - firstX + caretX + 1,
                      m_rcText.bottom};
        if (!m_bInsertMode)
        {
            int right;
            m_Buffer.CPtoX(m_nCaret, TRUE, &right);
            caret.right = m_rcText.left - firstX + right;
        }
        m_pDialog->DrawRect(&caret, m_CaretColor);
    }
}

// CDXUTStaticDL / CDXUTButtonDL

CDXUTStaticDL::CDXUTStaticDL(CDXUTDialog *parent) : CDXUTControl(nullptr)
{
    m_pDialog = parent;
    m_Type = DXUT_CONTROL_STATIC;
    memset(text, 0, sizeof(text));
    for (int i = 0; i < m_Elements.GetSize(); ++i)
        delete m_Elements[i];
    m_Elements.RemoveAll();
}

CDXUTStaticDL::~CDXUTStaticDL() {}

BOOL CDXUTStaticDL::ContainsPoint(POINT)
{
    return FALSE;
}

void CDXUTStaticDL::Render(float elapsed)
{
    if (!m_bVisible)
        return;
    UINT state = m_bEnabled ? DXUT_STATE_NORMAL : DXUT_STATE_DISABLED;
    CDXUTElement *element = m_Elements.GetAt(0);
    element->FontColor.Blend(state, elapsed, 0.7f);
    m_pDialog->DrawTextA(text, element, &m_rcBoundingBox, true, -1);
}

HRESULT CDXUTStaticDL::SetText(const char *value)
{
    if (!value)
    {
        text[0] = 0;
        return S_OK;
    }
    StringCchCopyA(text, 260, value);
    return S_OK;
}

CDXUTButtonDL::CDXUTButtonDL(CDXUTDialog *parent) : CDXUTStaticDL(nullptr)
{
    m_pDialog = parent;
    m_Type = DXUT_CONTROL_BUTTON;
    pressed = false;
    m_nHotkey = 0;
}

CDXUTButtonDL::~CDXUTButtonDL() {}

BOOL CDXUTButtonDL::ContainsPoint(POINT point)
{
    return PtInRect(&m_rcBoundingBox, point);
}

bool CDXUTButtonDL::CanHaveFocus()
{
    return m_bVisible && m_bEnabled;
}

void CDXUTButtonDL::OnHotkey()
{
    m_pDialog->RequestFocus(this);
    m_pDialog->SendEvent(EVENT_BUTTON_CLICKED, true, this);
}

bool CDXUTButtonDL::HandleKeyboard(UINT message, WPARAM wparam, LPARAM)
{
    if (!m_bEnabled || !m_bVisible)
        return false;
    if (message == WM_KEYDOWN && wparam == VK_SPACE)
    {
        pressed = true;
        return true;
    }
    if (message == WM_KEYUP && wparam == VK_SPACE)
    {
        if (pressed == true)
        {
            pressed = false;
            m_pDialog->SendEvent(EVENT_BUTTON_CLICKED, true, this);
        }
        return true;
    }
    return false;
}

bool CDXUTButtonDL::HandleMouse(UINT message, POINT point, WPARAM, LPARAM)
{
    if (!m_bEnabled || !m_bVisible)
        return false;
    if (message == WM_LBUTTONDOWN || message == WM_LBUTTONDBLCLK)
    {
        if (!ContainsPoint(point))
            return false;
        pressed = true;
        DXUTSetCapture();
        m_pDialog->SendEvent(EVENT_BUTTON_PRESSED, true, this);
        if (!m_bHasFocus)
            m_pDialog->RequestFocus(this);
        return true;
    }
    if (message == WM_LBUTTONUP && pressed)
    {
        pressed = false;
        DXUTReleaseCapture();
        if (!m_pDialog->m_bKeyboardInput)
            CDXUTDialog::ClearFocus();
        if (ContainsPoint(point))
            m_pDialog->SendEvent(EVENT_BUTTON_CLICKED, true, this);
        return true;
    }
    return false;
}

void CDXUTButtonDL::Render(float elapsed)
{
    int offsetX = 0, offsetY = 0;
    UINT state = DXUT_STATE_NORMAL;
    if (!m_bVisible)
        state = DXUT_STATE_HIDDEN;
    else if (!m_bEnabled)
        state = DXUT_STATE_DISABLED;
    else if (pressed)
    {
        state = DXUT_STATE_PRESSED;
        offsetX = 1;
        offsetY = 2;
    }
    else if (m_bMouseOver)
    {
        state = DXUT_STATE_MOUSEOVER;
        offsetX = -1;
        offsetY = -2;
    }
    else if (m_bHasFocus)
        state = DXUT_STATE_FOCUS;

    CDXUTElement *element = m_Elements.GetAt(0);
    float rate = state == DXUT_STATE_PRESSED ? 0.0f : 0.8f;
    RECT rect = m_rcBoundingBox;
    OffsetRect(&rect, offsetX, offsetY);
    element->TextureColor.Blend(state, elapsed, rate);
    element->FontColor.Blend(state, elapsed, rate);
    m_pDialog->DrawSprite(element, &rect);
    m_pDialog->DrawTextA(text, element, &rect, false, -1);

    // second layer, transparent unless hovered, pressed or focused
    element = m_Elements.GetAt(1);
    element->TextureColor.Blend(state, elapsed, rate);
    element->FontColor.Blend(state, elapsed, rate);
    m_pDialog->DrawSprite(element, &rect);
    m_pDialog->DrawTextA(text, element, &rect, false, -1);
}

CDXUTButtonDL *CDXUTDialogDL::GetButton(CDXUTDialog *dialog, int id)
{
    return (CDXUTButtonDL *)dialog->GetControl(id, DXUT_CONTROL_BUTTON);
}

HRESULT CDXUTDialogDL::AddButton(CDXUTDialog *dialog, int id, const char *text, int x, int y, int width, int height,
                                 UINT hotkey, bool isDefault, CDXUTButtonDL **created)
{
    CDXUTButtonDL *button = new CDXUTButtonDL(dialog);
    if (created)
        *created = button;
    HRESULT result = dialog->AddControl(button);
    if (FAILED(result))
        return result;
    button->SetID(id);
    button->SetText(text);
    button->SetLocation(x, y);
    button->SetSize(width, height);
    button->SetHotkey(hotkey);
    button->m_bIsDefault = isDefault;
    return S_OK;
}

// CDXUTListBoxDL

CDXUTListBoxDL::CDXUTListBoxDL(CDXUTDialog *parent) : CDXUTControl(nullptr), scrollBar(parent)
{
    m_pDialog = parent;
    style = 0;
    selectionStart = 0;
    drag = false;
    textHeight = 0;
    columnCount = 0;
    m_Type = DXUT_CONTROL_LISTBOX;
    scrollBarWidth = 16;
    selected = -1;
    border = 6;
    margin = 5;
    columnWidths[0] = columnWidths[1] = columnWidths[2] = 0;
    ZeroMemory(&textRect, sizeof(textRect));
    ZeroMemory(&selectionRect, sizeof(selectionRect));
}

CDXUTListBoxDL::~CDXUTListBoxDL()
{
    RemoveAllItems();
}

bool CDXUTListBoxDL::HandleKeyboard(UINT message, WPARAM key, LPARAM lparam)
{
    if (!m_bEnabled || !m_bVisible)
        return false;
    if (scrollBar.HandleKeyboard(message, key, lparam))
        return true;
    if (message != WM_KEYDOWN)
        return false;
    switch (key)
    {
    case VK_UP:
    case VK_DOWN:
    case VK_NEXT:
    case VK_PRIOR:
    case VK_HOME:
    case VK_END:
        break;
    default:
        return false;
    }
    int count = items.GetSize();
    if (!count)
        return true;
    int old = selected;
    switch (key)
    {
    case VK_UP:
        --selected;
        break;
    case VK_DOWN:
        ++selected;
        break;
    case VK_NEXT:
        selected += scrollBar.m_nPageSize - 1;
        break;
    case VK_PRIOR:
        selected -= scrollBar.m_nPageSize - 1;
        break;
    case VK_HOME:
        selected = 0;
        break;
    case VK_END:
        selected = count - 1;
        break;
    }
    if (selected < 0)
        selected = 0;
    if (selected >= count)
        selected = count - 1;
    if (old != selected)
    {
        if (style & 1)
        {
            for (int i = 0; i < items.GetSize(); ++i)
                items[i]->selected = false;
            if (GetKeyState(VK_SHIFT) < 0)
            {
                int first = selectionStart, last = selected;
                if (first > last)
                {
                    int swap = first;
                    first = last;
                    last = swap;
                }
                for (int i = first; i <= last; ++i)
                    items[i]->selected = true;
            }
            else
            {
                items[selected]->selected = true;
                selectionStart = selected;
            }
        }
        else
            selectionStart = selected;
        scrollBar.ShowItem(selected);
        m_pDialog->SendEvent(EVENT_LISTBOX_SELECTION, true, this);
    }
    return true;
}

bool CDXUTListBoxDL::HandleMouse(UINT message, POINT point, WPARAM keys, LPARAM lparam)
{
    if (!m_bEnabled || !m_bVisible)
        return false;
    if (message == WM_LBUTTONDOWN && !m_bHasFocus)
        m_pDialog->RequestFocus(this);
    if (scrollBar.HandleMouse(message, point, keys, lparam))
        return true;
    switch (message)
    {
    case WM_LBUTTONDOWN:
    case WM_LBUTTONDBLCLK:
        if (items.GetSize() > 0 && PtInRect(&selectionRect, point))
        {
            int clicked = textHeight ? scrollBar.m_nPosition + (point.y - textRect.top) / textHeight : -1;
            if (clicked < scrollBar.m_nPosition || clicked >= items.GetSize() ||
                clicked >= scrollBar.m_nPosition + scrollBar.m_nPageSize)
                return true;
            DXUTSetCapture();
            if (message == WM_LBUTTONDBLCLK)
            {
                m_pDialog->SendEvent(EVENT_LISTBOX_ITEM_DBLCLK, true, this);
                return true;
            }
            selected = clicked;
            if (!(keys & MK_SHIFT))
                selectionStart = clicked;
            if (style & 1)
            {
                DXUTListBoxItemDL *item = items[clicked];
                int modifiers = keys & (MK_SHIFT | MK_CONTROL);
                if (modifiers == MK_CONTROL)
                    item->selected = !item->selected;
                else if (modifiers == MK_SHIFT)
                {
                    int first = selectionStart, last = clicked;
                    if (first > last)
                    {
                        int swap = first;
                        first = last;
                        last = swap;
                    }
                    for (int i = 0; i < first; ++i)
                        items[i]->selected = false;
                    for (int i = last + 1; i < items.GetSize(); ++i)
                        items[i]->selected = false;
                    for (int i = first; i <= last; ++i)
                        items[i]->selected = true;
                }
                else if (modifiers == (MK_SHIFT | MK_CONTROL))
                {
                    int first = selectionStart, last = clicked;
                    if (first > last)
                    {
                        int swap = first;
                        first = last;
                        last = swap;
                    }
                    bool state = items[selectionStart]->selected;
                    for (int i = first + 1; i < last; ++i)
                        items[i]->selected = state;
                    item->selected = true;
                    selected = selectionStart;
                }
                else
                {
                    for (int i = 0; i < items.GetSize(); ++i)
                        items[i]->selected = false;
                    item->selected = true;
                }
            }
            m_pDialog->SendEvent(EVENT_LISTBOX_SELECTION, true, this);
            return true;
        }
        break;

    case WM_LBUTTONUP:
        DXUTReleaseCapture();
        drag = false;
        if (selected < items.GetSize() && selected != -1)
        {
            int first = selectionStart, last = selected;
            if (first > last)
            {
                int swap = first;
                first = last;
                last = swap;
            }
            for (int i = first + 1; i < last; ++i)
                items[i]->selected = items[selectionStart]->selected;
            items[selected]->selected = items[selectionStart]->selected;
            if (selectionStart != selected)
                m_pDialog->SendEvent(EVENT_LISTBOX_SELECTION, true, this);
        }
        break;

    case WM_MOUSEMOVE:
        if (drag)
        {
            int item = textHeight ? scrollBar.m_nPosition + (point.y - textRect.top) / textHeight : -1;
            if (item >= scrollBar.m_nPosition && item < items.GetSize() &&
                item < scrollBar.m_nPosition + scrollBar.m_nPageSize)
                selected = item;
            else if (item < scrollBar.m_nPosition)
            {
                scrollBar.Scroll(-1);
                selected = scrollBar.m_nPosition;
            }
            else if (item >= scrollBar.m_nPosition + scrollBar.m_nPageSize)
            {
                scrollBar.Scroll(1);
                int last = scrollBar.m_nPosition + scrollBar.m_nPageSize;
                if (items.GetSize() < last)
                    last = items.GetSize();
                selected = last - 1;
            }
            else
                break;
            m_pDialog->SendEvent(EVENT_LISTBOX_SELECTION, true, this);
        }
        break;

    case WM_MOUSEWHEEL:
    {
        UINT lines = 3;
        SystemParametersInfoA(SPI_GETWHEELSCROLLLINES, 0, &lines, 0);
        int amount = (short)HIWORD(keys) / WHEEL_DELTA * lines;
        scrollBar.Scroll(-amount);
        return true;
    }
    }
    return false;
}

void CDXUTListBoxDL::Render(float elapsed)
{
    if (!m_bVisible)
        return;
    CDXUTElement *normal = m_Elements.GetAt(0);
    normal->TextureColor.Blend(DXUT_STATE_NORMAL, elapsed, 0.7f);
    normal->FontColor.Blend(DXUT_STATE_NORMAL, elapsed, 0.7f);
    CDXUTElement *selection = m_Elements.GetAt(1);
    selection->TextureColor.Blend(DXUT_STATE_NORMAL, elapsed, 0.7f);
    selection->FontColor.Blend(DXUT_STATE_NORMAL, elapsed, 0.7f);
    m_pDialog->DrawSprite(normal, &m_rcBoundingBox);
    if (items.GetSize() > 0)
    {
        RECT text = textRect, highlight = selectionRect;
        text.bottom = text.top + m_pDialog->GetFont(normal->iFont)->nHeight;
        textHeight = text.bottom - text.top;
        if (scrollBar.m_nPosition < 0)
        {
            scrollBar.m_nPosition = 0;
            scrollBar.Cap();
            scrollBar.UpdateThumbRect();
        }
        // samp sizes the page once per process from the first list drawn
        if (!g_dxutListScrollInitialized)
        {
            scrollBar.m_nPageSize =
                textHeight ? (textRect.bottom - textRect.top) / textHeight : textRect.bottom - textRect.top;
            scrollBar.Cap();
            scrollBar.UpdateThumbRect();
            g_dxutListScrollInitialized = true;
        }
        text.right = textRect.right;
        for (int i = scrollBar.m_nPosition; i < items.GetSize(); ++i)
        {
            if (text.bottom > textRect.bottom)
                break;
            DXUTListBoxItemDL *item = items[i];
            bool selectedStyle = false;
            if (!(style & 1) && i == selected)
                selectedStyle = true;
            else if (style & 1)
            {
                if (drag && ((i >= selected && i < selectionStart) || (i <= selected && i > selectionStart)))
                    selectedStyle = items[selectionStart]->selected;
                else if (item->selected)
                    selectedStyle = true;
            }
            CDXUTElement *element = normal;
            if (!item->flag && selectedStyle)
            {
                highlight.top = text.top;
                highlight.bottom = text.bottom;
                m_pDialog->DrawSprite(selection, &highlight);
                element = selection;
            }
            else if (item->color)
            {
                // the row colour sticks to the element until the next blend
                const float scale = 1.0f / 255.0f;
                normal->FontColor.Current.r = (float)((item->color >> 16) & 255) * scale;
                normal->FontColor.Current.g = (float)((item->color >> 8) & 255) * scale;
                normal->FontColor.Current.b = (float)(item->color & 255) * scale;
                normal->FontColor.Current.a = (float)(item->color >> 24) * scale;
            }
            m_pDialog->DrawTextA(item->text, element, &text, false, -1);
            if (columnCount > 0)
            {
                int left = text.left;
                for (int column = 0; column < columnCount; ++column)
                {
                    text.left += columnWidths[column];
                    m_pDialog->DrawTextA(item->subitems[column], element, &text, false, -1);
                }
                text.left = left;
            }
            OffsetRect(&text, 0, textHeight);
        }
    }
    scrollBar.Render(elapsed);
}

HRESULT CDXUTListBoxDL::OnInit()
{
    return m_pDialog->InitControl(&scrollBar);
}

bool CDXUTListBoxDL::CanHaveFocus()
{
    return m_bVisible && m_bEnabled;
}

void CDXUTListBoxDL::UpdateRects()
{
    CDXUTControl::UpdateRects();
    selectionRect = m_rcBoundingBox;
    selectionRect.right -= scrollBarWidth;
    InflateRect(&selectionRect, -border, -border);
    textRect = selectionRect;
    InflateRect(&textRect, -margin, 0);
    scrollBar.SetLocation(m_rcBoundingBox.right - scrollBarWidth, m_rcBoundingBox.top);
    scrollBar.SetSize(scrollBarWidth, m_height);
    DXUTFontNode *font = m_pDialog->GetFont(GetElement(0)->iFont);
    if (font && font->nHeight)
    {
        scrollBar.m_nPageSize = (textRect.bottom - textRect.top) / font->nHeight;
        scrollBar.Cap();
        scrollBar.UpdateThumbRect();
        scrollBar.ShowItem(selected);
    }
}

HRESULT CDXUTListBoxDL::AddItem(const char *value, void *data, int row)
{
    DXUTListBoxItemDL *item = new DXUTListBoxItemDL;
    StringCchCopyA(item->text, 256, value);
    item->data = data;
    SetRect(&item->activeRect, 0, 0, 0, 0);
    item->selected = false;
    item->color = row;
    item->flag = false;
    memset(item->subitems, 0, sizeof(item->subitems));
    HRESULT result = items.Add(item);
    if (FAILED(result))
    {
        delete item;
        return result;
    }
    scrollBar.SetTrackRange(0, items.GetSize());
    return result;
}

void CDXUTListBoxDL::SetSubItemText(int row, int column, const char *value)
{
    if (row < 0 || row >= items.GetSize() || column < 0 || column >= columnCount)
        return;
    memset(items[row]->subitems[column], 0, 128);
    strncpy_s(items[row]->subitems[column], value, 128);
}

DXUTListBoxItemDL *CDXUTListBoxDL::GetItem(int row)
{
    if (row < 0 || row >= items.GetSize())
        return nullptr;
    return items[row];
}

void CDXUTListBoxDL::RemoveAllItems()
{
    for (int i = 0; i < items.GetSize(); ++i)
        delete items[i];
    items.RemoveAll();
    scrollBar.SetTrackRange(0, 1);
}

void CDXUTListBoxDL::RemoveItem(int index)
{
    if (index < 0 || index >= items.GetSize())
        return;
    delete items[index];
    items.Remove(index);
    scrollBar.SetTrackRange(0, items.GetSize());
    if (selected >= items.GetSize())
        selected = items.GetSize() - 1;
    m_pDialog->SendEvent(EVENT_LISTBOX_SELECTION, true, this);
}

void CDXUTListBoxDL::SelectItem(int index)
{
    int count = items.GetSize();
    if (!count)
        return;
    int old = selected;
    selected = index;
    if (selected < 0)
        selected = 0;
    if (selected >= count)
        selected = count - 1;
    if (old != selected)
    {
        if (style & 1)
            items[selected]->selected = true;
        selectionStart = selected;
        scrollBar.ShowItem(selected);
    }
    m_pDialog->SendEvent(EVENT_LISTBOX_SELECTION, true, this);
}

int CDXUTListBoxDL::GetSelectedIndex(int previous)
{
    if (previous < -1)
        return -1;
    if (style & 1)
    {
        int count = items.GetSize();
        for (int i = previous + 1; i < count; ++i)
            if (items[i]->selected)
                return i;
        return -1;
    }
    return selected;
}

// samp input helpers

char g_inputAnsiText[2049];

const char *InputWideToAnsi(const wchar_t *text)
{
    memset(g_inputAnsiText, 0, 2048);
    int length = WideCharToMultiByte(CP_ACP, 0, text, (int)wcslen(text), nullptr, 0, nullptr, nullptr);
    if (length <= 2048)
    {
        WideCharToMultiByte(CP_ACP, 0, text, (int)wcslen(text), g_inputAnsiText, length, nullptr, nullptr);
        g_inputAnsiText[length] = 0;
    }
    return g_inputAnsiText;
}

void InputBufferAnsiToWide(const char *text, wchar_t *output, int capacity)
{
    memset(output, 0, capacity * sizeof(wchar_t));
    int length = MultiByteToWideChar(CP_ACP, 0, text, (int)strlen(text), nullptr, 0);
    if (length < capacity)
        MultiByteToWideChar(CP_ACP, 0, text, (int)strlen(text), output, length);
}

wchar_t g_inputMaskedText[256];

const wchar_t *InputMaskWideText(const wchar_t *text)
{
    memset(g_inputMaskedText, 0, 511);
    int length = (int)wcslen(text);
    int i = 0;
    if (length <= 255)
    {
        for (; i != length; ++i)
            g_inputMaskedText[i] = 0x25cf;
        g_inputMaskedText[i] = 0;
    }
    return g_inputMaskedText;
}
