#include "guidialog.h"
#include "fontrender.h"

#include <algorithm>
#include <string.h>

std::vector<CGuiDialog *> CGuiDialog::s_dialogs;
CGuiDialog *CGuiDialog::s_pCapture;

CGuiDialog::CGuiDialog()
    : m_pCallback(nullptr), m_pCallbackContext(nullptr), m_nX(0), m_nY(0), m_nWidth(0), m_nHeight(0), m_bCaption(false),
      m_bVisible(true), m_bModal(false), m_bDraggable(false), m_bMouseInput(true), m_bKeyboardInput(true),
      m_bDrag(false), m_nCaptionHeight(18), m_nFont(GUI_FONT_SMALL), m_nCaptionFont(GUI_FONT_MAIN), m_pFocus(nullptr),
      m_pMouseOver(nullptr), m_pPressed(nullptr)
{
    // samp's dialog look
    m_dwBackColor = 0xdc000000;
    m_dwBorderColor = 0;
    m_dwCaptionColor = 0xff141414;
    m_dwCaptionTextColor = 0xffa9c4e4;
    m_szCaption[0] = 0;
    m_dragOffset.x = m_dragOffset.y = 0;
    s_dialogs.push_back(this);
}

CGuiDialog::~CGuiDialog()
{
    ReleaseMouse();
    RemoveAllControls();
    s_dialogs.erase(std::remove(s_dialogs.begin(), s_dialogs.end(), this), s_dialogs.end());
}

void CGuiDialog::AddControl(CGuiControl *control)
{
    m_controls.push_back(control);
}

CGuiStatic *CGuiDialog::AddStatic(int id, const char *text, int x, int y, int w, int h, DWORD format)
{
    CGuiStatic *control = new CGuiStatic(this);
    control->SetID(id);
    control->SetText(text);
    control->SetLocation(x, y);
    control->SetSize(w, h);
    control->m_dwFormat = format;
    AddControl(control);
    return control;
}

CGuiButton *CGuiDialog::AddButton(int id, const char *text, int x, int y, int w, int h, UINT hotkey)
{
    CGuiButton *control = new CGuiButton(this);
    control->SetID(id);
    control->SetText(text);
    control->SetLocation(x, y);
    control->SetSize(w, h);
    control->SetHotkey(hotkey);
    AddControl(control);
    return control;
}

CGuiCheckBox *CGuiDialog::AddCheckBox(int id, const char *text, int x, int y, int w, int h, bool checked)
{
    CGuiCheckBox *control = new CGuiCheckBox(this);
    control->SetID(id);
    control->SetText(text);
    control->SetLocation(x, y);
    control->SetSize(w, h);
    control->SetChecked(checked);
    AddControl(control);
    return control;
}

CGuiEditBox *CGuiDialog::AddEditBox(int id, const char *text, int x, int y, int w, int h)
{
    CGuiEditBox *control = new CGuiEditBox(this);
    control->SetID(id);
    control->SetLocation(x, y);
    control->SetSize(w, h);
    control->SetText(text);
    AddControl(control);
    return control;
}

CGuiListBox *CGuiDialog::AddListBox(int id, int x, int y, int w, int h)
{
    CGuiListBox *control = new CGuiListBox(this);
    control->SetID(id);
    control->SetLocation(x, y);
    control->SetSize(w, h);
    AddControl(control);
    return control;
}

CGuiScrollBar *CGuiDialog::AddScrollBar(int id, int x, int y, int w, int h)
{
    CGuiScrollBar *control = new CGuiScrollBar(this);
    control->SetID(id);
    control->SetLocation(x, y);
    control->SetSize(w, h);
    AddControl(control);
    return control;
}

CGuiImage *CGuiDialog::AddImage(int id, RwTexture *texture, int x, int y, int w, int h)
{
    CGuiImage *control = new CGuiImage(this);
    control->SetID(id);
    control->SetTexture(texture);
    control->SetLocation(x, y);
    control->SetSize(w, h);
    AddControl(control);
    return control;
}

CGuiProgressBar *CGuiDialog::AddProgressBar(int id, int x, int y, int w, int h)
{
    CGuiProgressBar *control = new CGuiProgressBar(this);
    control->SetID(id);
    control->SetLocation(x, y);
    control->SetSize(w, h);
    AddControl(control);
    return control;
}

void CGuiDialog::RemoveControl(int id)
{
    for (size_t i = 0; i < m_controls.size(); i++)
    {
        CGuiControl *control = m_controls[i];
        if (control->GetID() != id)
            continue;
        if (m_pFocus == control)
            m_pFocus = nullptr;
        if (m_pMouseOver == control)
            m_pMouseOver = nullptr;
        if (m_pPressed == control)
            m_pPressed = nullptr;
        delete control;
        m_controls.erase(m_controls.begin() + i);
        return;
    }
}

void CGuiDialog::RemoveAllControls()
{
    for (CGuiControl *control : m_controls)
        delete control;
    m_controls.clear();
    m_pFocus = m_pMouseOver = m_pPressed = nullptr;
}

CGuiControl *CGuiDialog::GetControl(int id)
{
    for (CGuiControl *control : m_controls)
        if (control->GetID() == id)
            return control;
    return nullptr;
}

void CGuiDialog::SendEvent(UINT event, CGuiControl *control)
{
    if (m_pCallback)
        m_pCallback(event, control ? control->GetID() : 0, control, m_pCallbackContext);
}

void CGuiDialog::CenterOnScreen()
{
    m_nX = GuiScreenWidth() / 2 - m_nWidth / 2;
    m_nY = GuiScreenHeight() / 2 - m_nHeight / 2;
}

void CGuiDialog::GetRect(RECT *rect) const
{
    rect->left = m_nX;
    rect->top = m_nY;
    rect->right = m_nX + m_nWidth;
    rect->bottom = m_nY + m_nHeight;
}

void CGuiDialog::SetCaptionText(const char *text)
{
    strncpy_s(m_szCaption, text ? text : "", _TRUNCATE);
}

void CGuiDialog::SetVisible(bool visible)
{
    if (!visible)
        ReleaseMouse();
    m_bVisible = visible;
}

void CGuiDialog::EnableMouseInput(bool enable)
{
    if (!enable)
        ReleaseMouse();
    m_bMouseInput = enable;
}

void CGuiDialog::ReleaseMouse()
{
    if (m_pMouseOver)
        m_pMouseOver->OnMouseLeave();
    if (m_pPressed)
    {
        // let the control drop its pressed or drag state
        POINT away = {-100000, -100000};
        m_pPressed->HandleMouse(WM_LBUTTONUP, away, 0);
    }
    m_pMouseOver = m_pPressed = nullptr;
    m_bDrag = false;
    if (s_pCapture == this)
        s_pCapture = nullptr;
}

void CGuiDialog::RequestFocus(CGuiControl *control)
{
    if (m_pFocus == control)
        return;
    if (control && !control->CanHaveFocus())
        return;
    if (m_pFocus)
        m_pFocus->OnFocusOut();
    m_pFocus = control;
    if (m_pFocus)
        m_pFocus->OnFocusIn();
}

void CGuiDialog::ClearFocus()
{
    RequestFocus(nullptr);
}

void CGuiDialog::BringToFront()
{
    s_dialogs.erase(std::remove(s_dialogs.begin(), s_dialogs.end(), this), s_dialogs.end());
    s_dialogs.push_back(this);
}

bool CGuiDialog::ContainsPoint(POINT pt) const
{
    return pt.x >= m_nX && pt.y >= m_nY && pt.x < m_nX + m_nWidth && pt.y < m_nY + m_nHeight;
}

CGuiControl *CGuiDialog::ControlAtPoint(POINT pt)
{
    for (int i = (int)m_controls.size() - 1; i >= 0; i--)
    {
        CGuiControl *control = m_controls[i];
        if (control->GetVisible() && control->GetEnabled() && control->ContainsPoint(pt))
            return control;
    }
    return nullptr;
}

bool CGuiDialog::MsgProc(UINT message, WPARAM wparam, LPARAM lparam)
{
    if (!m_bVisible || !m_bKeyboardInput)
        return false;
    if (m_pFocus && m_pFocus->GetVisible() && m_pFocus->GetEnabled() &&
        m_pFocus->HandleKeyboard(message, wparam, lparam))
        return true;
    if (message == WM_KEYDOWN)
    {
        for (CGuiControl *control : m_controls)
        {
            if (control->GetHotkey() && control->GetHotkey() == wparam && control->GetVisible() &&
                control->GetEnabled())
            {
                control->OnHotkey();
                return true;
            }
        }
    }
    return false;
}

bool CGuiDialog::HandleMouse(UINT message, POINT pt, int wheel)
{
    if (!m_bVisible || !m_bMouseInput)
        return false;
    POINT client = {pt.x - ClientX(), pt.y - ClientY()};

    // caption drag
    if (m_bDrag)
    {
        if (message == WM_MOUSEMOVE)
        {
            m_nX = pt.x - m_dragOffset.x;
            m_nY = pt.y - m_dragOffset.y;
        }
        else if (message == WM_LBUTTONUP)
            m_bDrag = false;
        return true;
    }

    // a pressed control keeps the mouse until release
    if (m_pPressed)
    {
        CGuiControl *pressed = m_pPressed;
        if (message == WM_LBUTTONUP)
            m_pPressed = nullptr;
        pressed->HandleMouse(message, client, wheel);
        return true;
    }

    CGuiControl *over = ControlAtPoint(client);
    if (over != m_pMouseOver)
    {
        if (m_pMouseOver)
            m_pMouseOver->OnMouseLeave();
        m_pMouseOver = over;
        if (over)
            over->OnMouseEnter();
    }

    bool inside = ContainsPoint(pt);
    if ((message == WM_LBUTTONDOWN || message == WM_LBUTTONDBLCLK) && inside)
    {
        BringToFront();
        if (m_bDraggable && m_bCaption && pt.y < ClientY() && !over)
        {
            m_bDrag = true;
            m_dragOffset.x = pt.x - m_nX;
            m_dragOffset.y = pt.y - m_nY;
            return true;
        }
    }

    if (over)
    {
        if (message == WM_LBUTTONDOWN || message == WM_LBUTTONDBLCLK)
        {
            if (over->CanHaveFocus())
                RequestFocus(over);
        }
        if (over->HandleMouse(message, client, wheel))
        {
            if (message == WM_LBUTTONDOWN || message == WM_LBUTTONDBLCLK)
                m_pPressed = over;
            return true;
        }
    }
    // a focused control gets the wheel anywhere over the dialog
    if (message == WM_MOUSEWHEEL && inside && m_pFocus && m_pFocus != over && m_pFocus->GetVisible())
        if (m_pFocus->HandleMouse(message, client, wheel))
            return true;
    return inside && message != WM_MOUSEMOVE;
}

bool CGuiDialog::ProcessMouse()
{
    static POINT last = {-1, -1};
    if (!g_guiMouse.visible)
    {
        if (s_pCapture)
            s_pCapture->ReleaseMouse();
        for (CGuiDialog *dialog : s_dialogs)
            if (dialog->m_pMouseOver)
            {
                dialog->m_pMouseOver->OnMouseLeave();
                dialog->m_pMouseOver = nullptr;
            }
        last.x = last.y = -1;
        return false;
    }

    POINT pt = {(LONG)g_guiMouse.x, (LONG)g_guiMouse.y};
    UINT messages[4];
    int count = 0;
    if (pt.x != last.x || pt.y != last.y)
        messages[count++] = WM_MOUSEMOVE;
    if (g_guiMouse.leftPressed)
        messages[count++] = g_guiMouse.leftDouble ? WM_LBUTTONDBLCLK : WM_LBUTTONDOWN;
    if (g_guiMouse.leftReleased)
        messages[count++] = WM_LBUTTONUP;
    if (g_guiMouse.wheel != 0.0f)
        messages[count++] = WM_MOUSEWHEEL;
    last = pt;
    int wheel = (int)g_guiMouse.wheel;
    bool wheelUsed = false;

    for (int m = 0; m < count; m++)
    {
        UINT message = messages[m];
        if (s_pCapture)
        {
            CGuiDialog *dialog = s_pCapture;
            if (message == WM_LBUTTONUP)
                s_pCapture = nullptr;
            if (dialog->HandleMouse(message, pt, wheel) && message == WM_MOUSEWHEEL)
                wheelUsed = true;
            continue;
        }

        // modal dialog on top takes it all
        CGuiDialog *modal = nullptr;
        for (CGuiDialog *dialog : s_dialogs)
            if (dialog->m_bVisible && dialog->m_bModal && dialog->m_bMouseInput)
                modal = dialog;

        // copy, handlers may reorder the list
        std::vector<CGuiDialog *> order(s_dialogs.rbegin(), s_dialogs.rend());
        bool used = false;
        for (CGuiDialog *dialog : order)
        {
            if (modal && dialog != modal)
                continue;
            if (!dialog->m_bVisible || !dialog->m_bMouseInput)
                continue;
            if (used || (message != WM_MOUSEMOVE && !dialog->ContainsPoint(pt) && dialog != modal))
            {
                // hover leaves dialogs that did not get the cursor
                if (message == WM_MOUSEMOVE && dialog->m_pMouseOver)
                {
                    dialog->m_pMouseOver->OnMouseLeave();
                    dialog->m_pMouseOver = nullptr;
                }
                continue;
            }
            if (dialog->HandleMouse(message, pt, wheel) || dialog->ContainsPoint(pt))
            {
                used = true;
                if (message == WM_MOUSEWHEEL)
                    wheelUsed = true;
                if ((message == WM_LBUTTONDOWN || message == WM_LBUTTONDBLCLK) &&
                    (dialog->m_pPressed || dialog->m_bDrag))
                    s_pCapture = dialog;
            }
        }
    }
    return wheelUsed;
}

void CGuiDialog::OnRender()
{
    if (!m_bVisible)
        return;
    if (m_dwBackColor >> 24)
        GuiDrawRect((float)m_nX, (float)m_nY, (float)m_nWidth, (float)m_nHeight, m_dwBackColor);
    if (m_dwBorderColor >> 24)
        GuiDrawFrame((float)m_nX, (float)m_nY, (float)m_nWidth, (float)m_nHeight, m_dwBorderColor);
    if (m_bCaption)
    {
        GuiDrawRect((float)m_nX, (float)m_nY, (float)m_nWidth, (float)m_nCaptionHeight, m_dwCaptionColor);
        CGuiFont *font = GuiGetFont(m_nCaptionFont);
        if (font)
        {
            RECT caption = {m_nX + 10, m_nY, m_nX + m_nWidth, m_nY + m_nCaptionHeight};
            font->DrawTextRect(m_szCaption, caption, m_dwCaptionTextColor, GUI_DT_VCENTER, false);
        }
    }
    for (CGuiControl *control : m_controls)
        if (control->GetVisible())
            control->Render();
}
