#include "label.h"
#include "fontrender.h"
#include "guibase.h"
#include "../../Core/Camera.h"
#include "../../Core/World.h"
#include "../../Maths/Vector.h"

CLabel *pLabel;

CLabel::CLabel()
{
}

CLabel::~CLabel()
{
}

BOOL CLabel::HasLineOfSight(float x, float y, float z)
{
    CVector target(x, y, z);
    return CWorld::GetIsLineOfSightClear(TheCamera.GetPosition(), target, true, false, false, true, false, true, false);
}

void CLabel::Begin()
{
}

void CLabel::End()
{
}

void CLabel::Draw(const CVector *position, const char *text, DWORD color, BOOL shadow, BOOL testLOS)
{
    if (testLOS && !HasLineOfSight(position->x, position->y, position->z))
        return;
    RwV3d world = {position->x, position->y, position->z};
    float sx, sy;
    if (!GuiWorldToScreen(world, &sx, &sy))
        return;
    int x = (int)sx, y = (int)sy;
    RECT rect = {x - 1000, y, x + 1000, y + 1};
    pDefaultFont->RenderSmallerText(text, rect, color, shadow, GUI_DT_CENTER);
}
