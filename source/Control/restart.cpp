#include "restart.h"
#include "../Core/Stats.h"
#include "../Core/zones.h"
// for MIN_HORIZONTAL_ACCEL: the original's file works it out at startup (84a560)
#include "../Core/Camera.h"

CVector CRestart::HospitalRestartPoints[MAX_RESTART_POINTS];
float CRestart::HospitalRestartHeadings[MAX_RESTART_POINTS];
Int32 CRestart::HospitalRestartWhenToUse[MAX_RESTART_POINTS];
UInt16 CRestart::NumberOfHospitalRestarts;

void CRestart::Initialise()
{
    UInt16 loop;

    for (loop = 0; loop < MAX_RESTART_POINTS; loop++)
    {
        HospitalRestartPoints[loop] = CVector(0.0f, 0.0f, 0.0f);
        HospitalRestartHeadings[loop] = 0.0f;
    }

    NumberOfHospitalRestarts = 0;
}

// sa-mp adds its spawn point here on every spawn (opcode 0x16c): the point replaces slot 0, so the list never grows
void CRestart::AddHospitalRestartPoint(const CVector &NewPoint, const float NewHeading, Int32 WhenToUse)
{
    HospitalRestartPoints[0] = NewPoint;
    HospitalRestartHeadings[0] = NewHeading;
    HospitalRestartWhenToUse[0] = WhenToUse;
    NumberOfHospitalRestarts = 1;
}

void CRestart::FindClosestHospitalRestartPoint(CVector TestPoint, CVector *ClosestPoint, float *pHeading)
{
    float ClosestMag, DiffDist;
    Int16 ClosestIndex = -1;
    UInt16 loop;

    eLevelName LevelForTestPoint = CTheZones::GetLevelFromPosition(&TestPoint);

    ClosestMag = 10000000.0f;
    for (loop = 0; loop < NumberOfHospitalRestarts; loop++)
    {
        if (HospitalRestartWhenToUse[loop] > CStats::GetStatValue(CITIES_PASSED))
            continue;

        DiffDist = (TestPoint - HospitalRestartPoints[loop]).Magnitude();

        if (LevelForTestPoint != LEVEL_GENERIC &&
            LevelForTestPoint != CTheZones::GetLevelFromPosition(&HospitalRestartPoints[loop]))
            DiffDist *= RESTART_OTHER_LEVEL_DIST_MULT;

        if (DiffDist < ClosestMag)
        {
            ClosestMag = DiffDist;
            ClosestIndex = loop;
        }
    }

    if (ClosestIndex < 0)
        return;

    *ClosestPoint = HospitalRestartPoints[ClosestIndex];
    *pHeading = HospitalRestartHeadings[ClosestIndex];
}
