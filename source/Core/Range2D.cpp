// nothing calls these
#include "Range2D.h"
#include "Debug.h"
#include "../Maths/Maths.h"
#include "../Maths/Vector.h"
#include <stdlib.h>

CRange2D::CRange2D(CVector2D vec2DTopLeft, CVector2D vec2DBotRight)
{
    m_vec2DTopLeft = vec2DTopLeft;
    m_vec2DBotRight = vec2DBotRight;
}

CRange2D::~CRange2D()
{
}

bool CRange2D::IsInRange(CVector2D vec2DCoord)
{
    if (vec2DCoord.x > m_vec2DTopLeft.x && vec2DCoord.x < m_vec2DBotRight.x && vec2DCoord.y > m_vec2DTopLeft.y &&
        vec2DCoord.y < m_vec2DBotRight.y)
        return true;
    return false;
}

CVector2D CRange2D::GetRandomPointInRange()
{
    int32 nRandomRangeX, nRandomRangeY;

    nRandomRangeX = (int32)ABS(m_vec2DBotRight.x - m_vec2DTopLeft.x);
    nRandomRangeY = (int32)ABS(m_vec2DBotRight.y - m_vec2DTopLeft.y);

    CVector2D vec2DRandomPoint;

    vec2DRandomPoint.x = m_vec2DTopLeft.x + rand() % nRandomRangeX;
    vec2DRandomPoint.y = m_vec2DTopLeft.y + rand() % nRandomRangeY;

    return vec2DRandomPoint;
}

void CRange2D::DebugShowRange(float fRangeZ, int32 nColour)
{
    // dead code
    if (0)
    {
        CDebug::DebugLine3D(CVector(m_vec2DTopLeft.x, m_vec2DTopLeft.y, fRangeZ),
                            CVector(m_vec2DBotRight.x, m_vec2DTopLeft.y, fRangeZ), nColour, nColour);
        CDebug::DebugLine3D(CVector(m_vec2DBotRight.x, m_vec2DTopLeft.y, fRangeZ),
                            CVector(m_vec2DBotRight.x, m_vec2DBotRight.y, fRangeZ), nColour, nColour);
        CDebug::DebugLine3D(CVector(m_vec2DBotRight.x, m_vec2DBotRight.y, fRangeZ),
                            CVector(m_vec2DTopLeft.x, m_vec2DBotRight.y, fRangeZ), nColour, nColour);
        CDebug::DebugLine3D(CVector(m_vec2DTopLeft.x, m_vec2DBotRight.y, fRangeZ),
                            CVector(m_vec2DTopLeft.x, m_vec2DTopLeft.y, fRangeZ), nColour, nColour);
    }
}
