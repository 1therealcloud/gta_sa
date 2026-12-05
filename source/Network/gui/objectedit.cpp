#include "objectedit.h"
#include "cmdwindow.h"
#include "fontrender.h"
#include "guibase.h"
#include "label.h"
#include "netapi.h"
#include "../objectpool.h"
#include "../pedattachments.h"
#include "../../Core/Camera.h"
#include "../../Core/Pad.h"
#include "../../Core/World.h"
#include "../../Collision/ColPoint.h"
#include "../../Objects/Object.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

CObjectSelection *pObjectSelection;
CObjectEdit *pObjectEdit;

static const float OBJECT_SELECTION_MAX_DISTANCE = 150.0f;
static const float OBJECT_EDIT_DISTANCE_SCALE = 0.125f;
static const float OBJECT_EDIT_ROTATION_FACTOR = 10.0f;
static const float OBJECT_EDIT_MUTATION_STEP = 0.1f;
static const DWORD s_axisColors[3] = {0xff9999cc, 0xffcc9999, 0xff99cc99};

// samp's GameNormalizeAngle
static float NormalizeAngle(float angle)
{
    if (angle > 180.0f)
        angle -= 360.0f;
    if (angle < -180.0f)
        angle += 360.0f;
    return angle;
}

static CNetObjectPool *GetObjectPool()
{
    return pNetGame ? pNetGame->GetObjectPool() : nullptr;
}

static float DistanceToCamera(CEntity *entity)
{
    return (entity->GetPosition() - TheCamera.GetPosition()).Magnitude();
}

// samp: holding sprint gives the mouse back to the camera
static BOOL CameraKeyHeld()
{
    return CPad::GetPad(0)->NewState.ButtonCross != 0;
}

static void ReopenCmdWindow()
{
    if (pCmdWindow && pCmdWindow->IsActive())
    {
        pCmdWindow->Close();
        pCmdWindow->Open();
    }
}

// samp's ObjectEditBuildCursorRay, inverse of CSprite::CalcScreenCoors
static void BuildCursorRay(float length, CVector *origin, CVector *end)
{
    CVector view(g_guiMouse.x / GuiScreenWidth(), g_guiMouse.y / GuiScreenHeight(), 1.0f);
    CMatrix inverse = Invert(TheCamera.GetViewMatrix());
    CVector point = inverse * view;
    *origin = TheCamera.GetPosition();
    CVector dir = point - *origin;
    float mag = dir.Magnitude();
    if (mag > 0.0f)
        dir *= 1.0f / mag;
    *end = *origin + dir * length;
}

static BOOL LineHitsSphere(const CVector &a, const CVector &b, const CVector &centre, float radius)
{
    CVector dir = b - a;
    float len2 = DotProduct(dir, dir);
    float t = len2 > 0.0f ? DotProduct(centre - a, dir) / len2 : 0.0f;
    if (t < 0.0f)
        t = 0.0f;
    if (t > 1.0f)
        t = 1.0f;
    CVector closest = a + dir * t;
    return (closest - centre).MagnitudeSqr() <= radius * radius;
}

// samp's CObjectPool::FindInRay: closest object hit by its collision, or a 1m sphere when it has none
static WORD FindObjectInRay(float maxDistance, const CVector &origin, const CVector &end)
{
    CNetObjectPool *pool = GetObjectPool();
    if (!pool)
        return INVALID_OBJECT_ID;
    WORD losHit = INVALID_OBJECT_ID;
    CColPoint colPoint;
    CEntity *hitEntity = nullptr;
    if (CWorld::ProcessLineOfSight(origin, end, colPoint, hitEntity, false, false, false, true, false, false, false, false) &&
        hitEntity)
        losHit = pool->FindIDFromGtaPtr(hitEntity);

    WORD selected = INVALID_OBJECT_ID;
    float closest = maxDistance;
    for (int i = 0; i <= pool->GetLastObjectId(); i++)
    {
        CObject *object = pool->GetAt((WORD)i);
        if (!object || !object->m_pRwObject || object->GetModelIndex() == 19300)
            continue;
        float distance = (object->GetPosition() - origin).Magnitude();
        if (!(distance < closest))
            continue;
        BOOL hit;
        if (object->GetUsesCollision())
            hit = i == losHit;
        else
            hit = LineHitsSphere(origin, end, object->GetBoundCentre(), 1.0f);
        if (hit)
        {
            closest = distance;
            selected = (WORD)i;
        }
    }
    return selected;
}

static void GuiDrawLine(float x0, float y0, float x1, float y1, float width, DWORD argb)
{
    float dx = x1 - x0, dy = y1 - y0;
    float len = sqrtf(dx * dx + dy * dy);
    if (len <= 0.0f)
        return;
    float nx = -dy / len * width * 0.5f, ny = dx / len * width * 0.5f;
    GuiDrawTriangle(x0 + nx, y0 + ny, x1 + nx, y1 + ny, x1 - nx, y1 - ny, argb);
    GuiDrawTriangle(x0 + nx, y0 + ny, x1 - nx, y1 - ny, x0 - nx, y0 - ny, argb);
}

// CObjectSelection

CObjectSelection::CObjectSelection() : m_bEnabled(FALSE), m_wObjectId(INVALID_OBJECT_ID)
{
}

void CObjectSelection::Enable(BOOL enable)
{
    if (m_bEnabled)
    {
        if (!enable)
        {
            GuiSetCursorMode(0, TRUE);
            ReopenCmdWindow();
        }
        m_bEnabled = enable;
        return;
    }
    if (enable)
    {
        // the game gets its input straight back, Process takes the mouse again unless sprint is held
        GuiSetCursorMode(0, TRUE);
        GuiForceInputEnabling();
    }
    m_bEnabled = enable;
}

WORD CObjectSelection::DefineObject()
{
    CVector origin, end;
    BuildCursorRay(OBJECT_SELECTION_MAX_DISTANCE, &origin, &end);
    return FindObjectInRay(OBJECT_SELECTION_MAX_DISTANCE, origin, end);
}

void CObjectSelection::DrawLabels()
{
    CNetObjectPool *pool = GetObjectPool();
    CObject *object = pool ? pool->GetAt(m_wObjectId) : nullptr;
    if (!object)
        return;
    float distance = DistanceToCamera(object);
    if (!(distance <= OBJECT_SELECTION_MAX_DISTANCE))
        return;
    if (pObjectEdit)
        pObjectEdit->RenderAxes(object->GetMatrix(), 1.0f);
    char text[256];
    snprintf(text, sizeof(text), "[id: %d, type: %d]\nDistance: %.2fm\n", (int)m_wObjectId, (int)object->GetModelIndex(),
             distance);
    CVector position = object->GetPosition();
    pLabel->Draw(&position, text, 0xffd47b75, TRUE, FALSE);
}

void CObjectSelection::SendNotification()
{
    CNetObjectPool *pool = GetObjectPool();
    CObject *object = pool ? pool->GetAt(m_wObjectId) : nullptr;
    if (!object || !pNetGame->GetRakClient())
        return;
    CVector position = object->GetPosition();
    RakNet::BitStream bs;
    bs.Write((DWORD)0);
    bs.Write(m_wObjectId);
    bs.Write((DWORD)object->GetModelIndex());
    bs.Write(position.x);
    bs.Write(position.y);
    bs.Write(position.z);
    pNetGame->GetRakClient()->RPC(&RPC_EnterEditObject, &bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0, false);
}

// escape (WM_CHAR) is the window procedure's
BOOL CObjectSelection::MsgProc(UINT message, WPARAM wparam, LPARAM lparam)
{
    if (m_bEnabled && message == WM_LBUTTONUP)
    {
        SendNotification();
        return TRUE;
    }
    return FALSE;
}

// samp's Draw: mode 3 keeps the keyboard, holding sprint gives the mouse back to the camera
void CObjectSelection::Process()
{
    if (!m_bEnabled)
        return;
    if (CameraKeyHeld())
        GuiSetCursorMode(0, TRUE);
    else
    {
        GuiShowCursor(true);
        GuiSetCursorMode(3, FALSE);
    }
    m_wObjectId = INVALID_OBJECT_ID;
    if (!GuiGetCursorMode())
        return;
    WORD id = DefineObject();
    CNetObjectPool *pool = GetObjectPool();
    CObject *object = pool ? pool->GetAt(id) : nullptr;
    if (!object || !(DistanceToCamera(object) <= OBJECT_SELECTION_MAX_DISTANCE))
        return;
    m_wObjectId = id;
    DrawLabels();
}

// CObjectEdit

CObjectEdit::CObjectEdit()
    : m_nButtonW(0), m_nButtonH(0), m_nTarget(OBJECT_EDIT_NONE), m_nMode(0), m_bEditing(FALSE), m_bControlsVisible(FALSE),
      m_wObjectId(INVALID_OBJECT_ID), m_iAttachedSlot(0), m_bPlayerObject(FALSE), m_dwLastTick(GetTickCount()),
      m_bShowScale(FALSE), m_bDragging(FALSE), m_nHovered(OBJECT_EDIT_CTRL_NONE), m_pSmallFont(nullptr),
      m_pLargeFont(nullptr)
{
    memset(m_rcButtons, 0, sizeof(m_rcButtons));
    memset(m_fRotation, 0, sizeof(m_fRotation));
    memset(m_bReverse, 0, sizeof(m_bReverse));
    memset(m_bVertical, 0, sizeof(m_bVertical));
    memset(&m_ptDragAnchor, 0, sizeof(m_ptDragAnchor));
    memset(&m_ptDragStart, 0, sizeof(m_ptDragStart));
}

CObjectEdit::~CObjectEdit()
{
    delete m_pSmallFont;
    delete m_pLargeFont;
}

void CObjectEdit::CreateFonts()
{
    if (m_pSmallFont)
        return;
    m_pSmallFont = new CGuiFont;
    m_pSmallFont->Create(22, 0, 400, SYMBOL_CHARSET, DEFAULT_QUALITY, "SAMPAUX3");
    m_pLargeFont = new CGuiFont;
    m_pLargeFont->Create(28, 0, 400, SYMBOL_CHARSET, DEFAULT_QUALITY, "SAMPAUX3");
    RECT measured = {0, 0, 0, 0};
    m_pLargeFont->DrawTextA(false, "C", -1, &measured, DT_CALCRECT | DT_NOCLIP | DT_VCENTER | DT_CENTER, 0xff000000);
    m_nButtonW = measured.right - measured.left;
    m_nButtonH = measured.bottom - measured.top;
}

void CObjectEdit::EnterEditObject(WORD id, BOOL playerObject)
{
    m_bEditing = TRUE;
    m_nTarget = OBJECT_EDIT_OBJECT;
    SetEditMode(0);
    m_wObjectId = id;
    m_bPlayerObject = playerObject;
    m_bShowScale = FALSE;
    m_bDragging = FALSE;
    GuiSetCursorMode(0, TRUE);
    GuiForceInputEnabling();
    CNetObjectPool *pool = GetObjectPool();
    NetObject *net = pool ? pool->GetNetObject(id) : nullptr;
    if (net && net->pObject)
    {
        m_fRotation[0] = net->vecTargetRot.x;
        m_fRotation[1] = net->vecTargetRot.y;
        m_fRotation[2] = net->vecTargetRot.z;
    }
}

void CObjectEdit::EnterEditAttachedObject(int index)
{
    m_bEditing = TRUE;
    m_nTarget = OBJECT_EDIT_ATTACHED;
    SetEditMode(0);
    m_iAttachedSlot = index;
    m_wObjectId = INVALID_OBJECT_ID;
    m_bShowScale = TRUE;
    m_bDragging = FALSE;
    GuiSetCursorMode(0, TRUE);
    GuiForceInputEnabling();
}

void CObjectEdit::Disable(BOOL send)
{
    m_bEditing = FALSE;
    m_bDragging = FALSE;
    m_bControlsVisible = FALSE;
    GuiSetCursorMode(0, TRUE);
    ReopenCmdWindow();
    // status 1 final, 0 cancel
    if (m_nTarget == OBJECT_EDIT_ATTACHED)
        SendAttachedEditEndNotification(send ? 1 : 0);
    if (m_nTarget == OBJECT_EDIT_OBJECT)
        SendEditEndNotification(send ? 1 : 0);
}

void CObjectEdit::SetEditMode(int mode)
{
    // objects can't scale
    if (m_nTarget == OBJECT_EDIT_OBJECT && mode == 2)
        mode = 0;
    m_nMode = mode;
}

const char *CObjectEdit::GetRenderChar(int axis)
{
    static const char *glyphs[3][3] = {{"6", "3", "9"}, {"7", "4", "A"}, {"8", "5", "B"}};
    if (axis < 0 || axis > 2 || m_nMode < 0 || m_nMode > 2)
        return "0";
    return glyphs[axis][m_nMode];
}

BOOL CObjectEdit::RenderAxes(const CMatrix &matrix, float axisSize)
{
    for (int axis = 0; axis < 3; axis++)
    {
        CVector delta(0.0f, 0.0f, 0.0f);
        ((float *)&delta)[axis] = axisSize;
        CVector p0 = matrix * delta;
        ((float *)&delta)[axis] = -axisSize;
        CVector p1 = matrix * delta;
        float x0, y0, x1, y1;
        if (!GuiWorldToScreen(p0, &x0, &y0) || !GuiWorldToScreen(p1, &x1, &y1))
            return FALSE;
        GuiDrawLine(x0, y0, x1, y1, 1.5f, 0xffcc9999);
    }
    return TRUE;
}

// background square glyph with the control glyph over it, centred on x, y
void CObjectEdit::DrawButton(int control, float x, float y)
{
    DWORD background = 0x99222222, foreground = 0xff999999;
    int slot;
    const char *glyph;
    if (control >= 0 && control <= 2)
    {
        slot = control;
        if (m_nHovered == control)
            background = m_bDragging ? 0xff774444 : 0xffaaaaaa;
        foreground = s_axisColors[control];
        glyph = GetRenderChar(control);
    }
    else if (control >= OBJECT_EDIT_CTRL_MOVE && control <= OBJECT_EDIT_CTRL_SCALE)
    {
        slot = control;
        if (m_nHovered == control)
            background = 0xffaaaaaa;
        if (m_nMode == control - OBJECT_EDIT_CTRL_MOVE)
            background = 0xff774444;
        static const char *modeGlyphs[3] = {"2", "0", "1"};
        glyph = modeGlyphs[control - OBJECT_EDIT_CTRL_MOVE];
    }
    else if (control == OBJECT_EDIT_CTRL_SAVE)
    {
        slot = 6;
        if (m_nHovered == OBJECT_EDIT_CTRL_SAVE)
            background = 0xffaaaaaa;
        glyph = "H";
    }
    else
        return;
    // glyphs centred on the point like samp's DT_CENTER | DT_VCENTER on an empty rect
    RECT point = {(LONG)x, (LONG)y, (LONG)x, (LONG)y};
    m_pLargeFont->DrawTextA(true, "C", 1, &point, DT_NOCLIP | DT_VCENTER | DT_CENTER, background);
    m_pSmallFont->DrawTextA(true, glyph, 1, &point, DT_NOCLIP | DT_VCENTER | DT_CENTER, foreground);
    RECT &rect = m_rcButtons[slot];
    rect.left = (LONG)x - m_nButtonW / 2;
    rect.right = rect.left + m_nButtonW;
    rect.top = (LONG)y - m_nButtonH / 2;
    rect.bottom = rect.top + m_nButtonH;
}

// samp's RenderControlsForObject
BOOL CObjectEdit::RenderControls(const CMatrix &matrix, float axisSize)
{
    CreateFonts();
    float x0 = 0.0f, y0 = 0.0f, x1 = 0.0f, y1 = 0.0f;
    for (int axis = 0; axis < 3; axis++)
    {
        CVector delta(0.0f, 0.0f, 0.0f);
        ((float *)&delta)[axis] = axisSize;
        CVector p0 = matrix * delta;
        ((float *)&delta)[axis] = -axisSize;
        CVector p1 = matrix * delta;
        if (!GuiWorldToScreen(p0, &x0, &y0) || !GuiWorldToScreen(p1, &x1, &y1))
            return FALSE;
        GuiDrawLine(x0, y0, x1, y1, 1.5f, s_axisColors[axis]);
        if (!m_bDragging)
        {
            BOOL horizontal = fabsf(y0 - y1) < fabsf(x0 - x1);
            m_bReverse[axis] = horizontal ? x0 < x1 : y0 < y1;
            m_bVertical[axis] = !horizontal;
        }
        DrawButton(axis, x0, y0);
    }
    // save on the negative z end, the mode buttons to its left
    float x = x1, y = y1;
    DrawButton(OBJECT_EDIT_CTRL_SAVE, x, y);
    float step = (float)(m_nButtonW + 2);
    if (m_bShowScale)
    {
        x -= step;
        DrawButton(OBJECT_EDIT_CTRL_SCALE, x, y);
    }
    else
        SetRectEmpty(&m_rcButtons[OBJECT_EDIT_CTRL_SCALE]);
    x -= step;
    DrawButton(OBJECT_EDIT_CTRL_ROTATE, x, y);
    x -= step;
    DrawButton(OBJECT_EDIT_CTRL_MOVE, x, y);
    return TRUE;
}

void CObjectEdit::TryChangeProcessType()
{
    m_nHovered = OBJECT_EDIT_CTRL_NONE;
    if (!m_bControlsVisible || !GuiGetCursorMode())
        return;
    POINT point;
    GuiGetCursorPos(&point);
    static const int controls[7] = {0, 1, 2, OBJECT_EDIT_CTRL_MOVE, OBJECT_EDIT_CTRL_ROTATE, OBJECT_EDIT_CTRL_SCALE,
                                    OBJECT_EDIT_CTRL_SAVE};
    for (int i = 0; i < 7; i++)
    {
        if (PtInRect(&m_rcButtons[i], point))
        {
            m_nHovered = controls[i];
            return;
        }
    }
}

// samp puts the cursor on the client centre's numbers taken as screen coordinates, the anchor with it
void CObjectEdit::ResetMousePos()
{
    RECT rect;
    GetClientRect(GuiGetWindow(), &rect);
    m_ptDragAnchor.x = (rect.right - rect.left) / 2;
    m_ptDragAnchor.y = (rect.bottom - rect.top) / 2;
    SetCursorPos(m_ptDragAnchor.x, m_ptDragAnchor.y);
}

// WM_MOUSEMOVE while dragging: the offset from the anchor is the step, then the cursor goes back
void CObjectEdit::ProcessMouseMove()
{
    int axis = m_nHovered;
    if (axis < 0 || axis > 2)
        return;
    POINT point;
    GetCursorPos(&point);
    BOOL vertical = m_bVertical[axis];
    // rotation drags across the line, move and scale along it
    BOOL useY = m_nMode == 1 ? !vertical : vertical;
    int delta;
    if (useY)
        delta = m_bReverse[axis] ? m_ptDragAnchor.y - point.y : point.y - m_ptDragAnchor.y;
    else
        delta = m_bReverse[axis] ? m_ptDragAnchor.x - point.x : point.x - m_ptDragAnchor.x;
    if (delta)
    {
        ApplyChanges(axis, delta * 0.01f);
        ResetMousePos();
    }
}

void CObjectEdit::ApplyChanges(int axis, float difference)
{
    if (m_nTarget == OBJECT_EDIT_OBJECT)
        ApplyObjectChanges(axis, difference);
    else if (m_nTarget == OBJECT_EDIT_ATTACHED)
        ApplyAttachedChanges(axis, difference);
}

void CObjectEdit::ApplyObjectChanges(int axis, float difference)
{
    CNetObjectPool *pool = GetObjectPool();
    CObject *object = pool ? pool->GetAt(m_wObjectId) : nullptr;
    if (!object || axis < 0 || axis > 2)
        return;
    if (m_nMode == 0)
    {
        CVector delta(0.0f, 0.0f, 0.0f);
        ((float *)&delta)[axis] = difference;
        pool->StopObject(m_wObjectId);
        pool->SetPosition(m_wObjectId, object->GetMatrix() * delta);
    }
    else if (m_nMode == 1)
    {
        m_fRotation[axis] = NormalizeAngle(difference * OBJECT_EDIT_ROTATION_FACTOR + m_fRotation[axis]);
        pool->StopObject(m_wObjectId);
        pool->SetRotation(m_wObjectId, CVector(m_fRotation[0], m_fRotation[1], m_fRotation[2]));
    }
    SendEditEndNotification(2);
}

void CObjectEdit::ApplyAttachedChanges(int axis, float difference)
{
    NET_ATTACHED_OBJECT *info = NetGetLocalAttachedObject(m_iAttachedSlot, nullptr, nullptr);
    if (!info || axis < 0 || axis > 2)
        return;
    if (m_nMode == 0)
        ((float *)&info->vecOffset)[axis] += difference * OBJECT_EDIT_MUTATION_STEP;
    else if (m_nMode == 1)
    {
        float *value = &((float *)&info->vecRot)[axis];
        *value = NormalizeAngle(difference * OBJECT_EDIT_ROTATION_FACTOR + *value);
    }
    else if (m_nMode == 2)
    {
        float *value = &((float *)&info->vecScale)[axis];
        *value += difference * OBJECT_EDIT_MUTATION_STEP;
        if (*value < 0.0f)
            *value = 0.0f;
    }
}

// status 0 cancel, 1 final, 2 update (throttled to 250ms)
void CObjectEdit::SendEditEndNotification(int status)
{
    CNetObjectPool *pool = GetObjectPool();
    CObject *object = pool ? pool->GetAt(m_wObjectId) : nullptr;
    if (!object || !pNetGame->GetRakClient())
        return;
    if (status == 2 && (LONG)(GetTickCount() - m_dwLastTick) < 250)
        return;
    m_dwLastTick = GetTickCount();
    CVector position = object->GetPosition();
    RakNet::BitStream bs;
    bs.Write(m_bPlayerObject != FALSE);
    bs.Write(m_wObjectId);
    bs.Write((DWORD)status);
    bs.Write(position.x);
    bs.Write(position.y);
    bs.Write(position.z);
    bs.Write(m_fRotation[0]);
    bs.Write(m_fRotation[1]);
    bs.Write(m_fRotation[2]);
    pNetGame->GetRakClient()->RPC(&RPC_EditObject, &bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0, false);
}

void CObjectEdit::SendAttachedEditEndNotification(int status)
{
    if (!pNetGame || !pNetGame->GetRakClient())
        return;
    NET_ATTACHED_OBJECT empty;
    memset(&empty, 0, sizeof(empty));
    NET_ATTACHED_OBJECT *info = NetGetLocalAttachedObject(m_iAttachedSlot, nullptr, nullptr);
    RakNet::BitStream bs;
    bs.Write((DWORD)status);
    bs.Write((DWORD)m_iAttachedSlot);
    bs.Write((const char *)(info ? info : &empty), sizeof(NET_ATTACHED_OBJECT));
    pNetGame->GetRakClient()->RPC(&RPC_EditAttachedObject, &bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0, false);
}

// a press on an axis button starts a drag, the release ends it or works the mode and save buttons;
// escape (WM_CHAR) is the window procedure's
BOOL CObjectEdit::MsgProc(UINT message, WPARAM wparam, LPARAM lparam)
{
    if (!m_bEditing)
        return FALSE;
    HWND window = GuiGetWindow();
    if (message == WM_LBUTTONDOWN)
    {
        if (!m_bDragging && m_nHovered >= 0 && m_nHovered <= 2)
        {
            m_bDragging = TRUE;
            GetCursorPos(&m_ptDragAnchor);
            GetCursorPos(&m_ptDragStart);
            ScreenToClient(window, &m_ptDragStart);
            SetCapture(window);
            // samp hides the windows cursor here, the game keeps it hidden
            ClipCursor(NULL);
            return TRUE;
        }
    }
    else if (message == WM_LBUTTONUP)
    {
        if (m_bDragging)
        {
            m_bDragging = FALSE;
            ReleaseCapture();
            // back onto the dragged axis button's corner, else where the drag started
            if (m_nHovered >= 0 && m_nHovered <= 2)
                GuiSetMousePos(m_rcButtons[m_nHovered].left, m_rcButtons[m_nHovered].top);
            else
            {
                POINT point = m_ptDragStart;
                ClientToScreen(window, &point);
                SetCursorPos(point.x, point.y);
            }
            TryChangeProcessType();
            return TRUE;
        }
        switch (m_nHovered)
        {
        case OBJECT_EDIT_CTRL_MOVE:
            SetEditMode(0);
            return TRUE;
        case OBJECT_EDIT_CTRL_ROTATE:
            SetEditMode(1);
            return TRUE;
        case OBJECT_EDIT_CTRL_SCALE:
            SetEditMode(2);
            return TRUE;
        case OBJECT_EDIT_CTRL_SAVE:
            Disable(TRUE);
            return TRUE;
        }
    }
    else if (message == WM_MOUSEMOVE && m_bDragging)
    {
        ProcessMouseMove();
        return TRUE;
    }
    return FALSE;
}

// samp's Render: the cursor hides while dragging, holding sprint gives the mouse back to the camera
void CObjectEdit::Process()
{
    m_bControlsVisible = FALSE;
    if (!m_bEditing)
        return;
    if (m_bDragging)
        GuiShowCursor(false);
    else if (CameraKeyHeld())
        GuiSetCursorMode(0, TRUE);
    else
    {
        GuiShowCursor(true);
        GuiSetCursorMode(3, TRUE);
    }
    if (!pNetGame)
        return;

    if (m_nTarget == OBJECT_EDIT_OBJECT)
    {
        CNetObjectPool *pool = GetObjectPool();
        CObject *object = pool ? pool->GetAt(m_wObjectId) : nullptr;
        if (object && RenderControls(object->GetMatrix(), DistanceToCamera(object) * OBJECT_EDIT_DISTANCE_SCALE))
            m_bControlsVisible = TRUE;
    }
    else if (m_nTarget == OBJECT_EDIT_ATTACHED)
    {
        CObject *object = nullptr;
        CMatrix bone;
        NET_ATTACHED_OBJECT *info = NetGetLocalAttachedObject(m_iAttachedSlot, &object, &bone);
        if (info && object)
        {
            CMatrix matrix(object->GetMatrix());
            // offsets are in bone space, so move along the bone's axes
            if (m_nMode == 0)
            {
                matrix.GetRight() = bone.GetRight();
                matrix.GetForward() = bone.GetForward();
                matrix.GetUp() = bone.GetUp();
            }
            if (RenderControls(matrix, DistanceToCamera(object) * OBJECT_EDIT_DISTANCE_SCALE))
                m_bControlsVisible = TRUE;
        }
    }
    if (!m_bDragging)
        TryChangeProcessType();
}
