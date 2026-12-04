#pragma once

#include "../Core/dma.h"
#include "../Maths/Vector.h"

#define MAX_RESTART_POINTS 10

// how many times farther a restart point counts when it lies in another level than the point searched from
#define RESTART_OTHER_LEVEL_DIST_MULT 6.0f  // real name unknown

class CRestart
{
public:
    static CVector HospitalRestartPoints[MAX_RESTART_POINTS];
    static float HospitalRestartHeadings[MAX_RESTART_POINTS];
    static Int32 HospitalRestartWhenToUse[MAX_RESTART_POINTS];
    static UInt16 NumberOfHospitalRestarts;

    static void Initialise();
    static void AddHospitalRestartPoint(const CVector &NewPoint, const float NewHeading, Int32 WhenToUse);
    static void FindClosestHospitalRestartPoint(CVector TestPoint, CVector *ClosestPoint, float *pHeading);
    static bool Save();
    static bool Load();
};
