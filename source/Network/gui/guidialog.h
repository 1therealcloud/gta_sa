#pragma once

// a retained window hosting gui controls, the native stand-in for samp's CDXUTDialog
// drawn only through the game's 2d path (CSprite2d / RwIm2D) and the gdi glyph atlas fonts

#include "guicontrols.h"

#include <vector>

typedef void (*GuiEventCallback)(UINT event, int controlId, CGuiControl *control, void *context);

class CGuiDialog
{
public:
    CGuiDialog();
    virtual ~CGuiDialog();

    // controls, owned and deleted by the dialog
    CGuiStatic *AddStatic(int id, const char *text, int x, int y, int w, int h, DWORD format = 0);
    CGuiButton *AddButton(int id, const char *text, int x, int y, int w, int h, UINT hotkey = 0);
    CGuiCheckBox *AddCheckBox(int id, const char *text, int x, int y, int w, int h, bool checked = false);
    CGuiEditBox *AddEditBox(int id, const char *text, int x, int y, int w, int h);
    CGuiListBox *AddListBox(int id, int x, int y, int w, int h);
    CGuiScrollBar *AddScrollBar(int id, int x, int y, int w, int h);
    CGuiImage *AddImage(int id, RwTexture *texture, int x, int y, int w, int h);
    CGuiProgressBar *AddProgressBar(int id, int x, int y, int w, int h);
    void AddControl(CGuiControl *control);
    void RemoveControl(int id);
    void RemoveAllControls();
    CGuiControl *GetControl(int id);
    int GetControlCount() const { return (int)m_controls.size(); }
    CGuiControl *GetControlAt(int index) { return m_controls[index]; }

    void SetCallback(GuiEventCallback callback, void *context) { m_pCallback = callback, m_pCallbackContext = context; }
    void SendEvent(UINT event, CGuiControl *control);

    void SetLocation(int x, int y) { m_nX = x, m_nY = y; }
    void SetSize(int w, int h) { m_nWidth = w, m_nHeight = h; }
    void CenterOnScreen();
    int GetX() const { return m_nX; }
    int GetY() const { return m_nY; }
    int GetWidth() const { return m_nWidth; }
    int GetHeight() const { return m_nHeight; }
    void GetRect(RECT *rect) const;
    // client area origin and height, below the caption
    int ClientX() const { return m_nX; }
    int ClientY() const { return m_nY + GetCaptionHeight(); }
    int ClientHeight() const { return m_nHeight - GetCaptionHeight(); }

    void SetCaptionText(const char *text);
    const char *GetCaptionText() const { return m_szCaption; }
    void EnableCaption(bool enable) { m_bCaption = enable; }
    void SetCaptionHeight(int height) { m_nCaptionHeight = height; }
    int GetCaptionHeight() const { return m_bCaption ? m_nCaptionHeight : 0; }

    void SetVisible(bool visible);
    bool GetVisible() const { return m_bVisible; }
    // a visible modal dialog takes every click
    void SetModal(bool modal) { m_bModal = modal; }
    void SetDraggable(bool draggable) { m_bDraggable = draggable; }
    void EnableMouseInput(bool enable);
    void EnableKeyboardInput(bool enable) { m_bKeyboardInput = enable; }

    void SetFont(int fontId) { m_nFont = fontId; }
    CGuiFont *GetFont() const { return GuiGetFont(m_nFont); }
    void SetCaptionFont(int fontId) { m_nCaptionFont = fontId; }

    void RequestFocus(CGuiControl *control);
    void ClearFocus();
    CGuiControl *GetFocus() const { return m_pFocus; }
    void BringToFront();

    // keyboard input from the wndproc, false leaves the message to the owner
    bool MsgProc(UINT message, WPARAM wparam, LPARAM lparam);
    // pt in screen space, true when the dialog used the message
    bool HandleMouse(UINT message, POINT pt, int wheel);
    bool ContainsPoint(POINT pt) const;
    virtual void OnRender();

    // routes the gui cursor to the dialogs as mouse messages, once a frame
    // true when a dialog took the wheel
    static bool ProcessMouse();

    DWORD m_dwBackColor, m_dwBorderColor, m_dwCaptionColor, m_dwCaptionTextColor;

private:
    void ReleaseMouse();
    CGuiControl *ControlAtPoint(POINT pt);

    std::vector<CGuiControl *> m_controls;
    GuiEventCallback m_pCallback;
    void *m_pCallbackContext;
    int m_nX, m_nY, m_nWidth, m_nHeight;
    char m_szCaption[256];
    bool m_bCaption, m_bVisible, m_bModal, m_bDraggable, m_bMouseInput, m_bKeyboardInput, m_bDrag;
    int m_nCaptionHeight;
    POINT m_dragOffset;
    int m_nFont, m_nCaptionFont;
    CGuiControl *m_pFocus, *m_pMouseOver, *m_pPressed;

    static std::vector<CGuiDialog *> s_dialogs;  // z order, last on top
    static CGuiDialog *s_pCapture;
};
