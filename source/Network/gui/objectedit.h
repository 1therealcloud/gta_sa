#pragma once

// samp's CObjectSelection (SelectObject) and CObjectEdit (EditObject, EditAttachedObject)

#include <windows.h>

class CMatrix;
class CGuiFont;

class CObjectSelection
{
public:
    BOOL m_bEnabled;
    WORD m_wObjectId;

    CObjectSelection();

    void Enable(BOOL enable);
    BOOL IsActive() { return m_bEnabled; }
    WORD DefineObject();
    void DrawLabels();
    void SendNotification();
    BOOL MsgProc(UINT message, WPARAM wparam, LPARAM lparam);
    void Process();
};

// edit targets
#define OBJECT_EDIT_NONE 0
#define OBJECT_EDIT_OBJECT 1
#define OBJECT_EDIT_ATTACHED 2

// hovered controls, samp's ids
#define OBJECT_EDIT_CTRL_NONE -1
#define OBJECT_EDIT_CTRL_MOVE 3
#define OBJECT_EDIT_CTRL_ROTATE 4
#define OBJECT_EDIT_CTRL_SCALE 5
#define OBJECT_EDIT_CTRL_SAVE 10

class CObjectEdit
{
public:
    // button hit rects: axes 0..2, move, rotate, scale, save
    RECT m_rcButtons[7];
    int m_nButtonW, m_nButtonH;
    int m_nTarget, m_nMode;
    BOOL m_bEditing, m_bControlsVisible;
    WORD m_wObjectId;
    int m_iAttachedSlot;
    BOOL m_bPlayerObject;
    float m_fRotation[3];
    DWORD m_dwLastTick;
    BOOL m_bShowScale;
    BOOL m_bDragging;
    // per axis, from the projected line: drag direction flipped, line closer to vertical
    BOOL m_bReverse[3];
    BOOL m_bVertical[3];
    // samp's drag anchor (screen, the cursor goes back to it after every step) and press point (client)
    POINT m_ptDragAnchor, m_ptDragStart;
    int m_nHovered;
    CGuiFont *m_pSmallFont, *m_pLargeFont;

    CObjectEdit();
    ~CObjectEdit();

    BOOL IsActive() { return m_bEditing; }
    void EnterEditObject(WORD id, BOOL playerObject);
    void EnterEditAttachedObject(int index);
    void Disable(BOOL send);
    void SetEditMode(int mode);
    // axis lines through a matrix, also used by the selection highlight
    BOOL RenderAxes(const CMatrix &matrix, float axisSize);
    BOOL MsgProc(UINT message, WPARAM wparam, LPARAM lparam);
    void Process();

private:
    void CreateFonts();
    const char *GetRenderChar(int axis);
    void DrawButton(int control, float x, float y);
    BOOL RenderControls(const CMatrix &matrix, float axisSize);
    void TryChangeProcessType();
    void ResetMousePos();
    void ProcessMouseMove();
    void ApplyChanges(int axis, float difference);
    void ApplyObjectChanges(int axis, float difference);
    void ApplyAttachedChanges(int axis, float difference);
    void SendEditEndNotification(int status);
    void SendAttachedEditEndNotification(int status);
};

extern CObjectSelection *pObjectSelection;
extern CObjectEdit *pObjectEdit;
