#include "Draw.h"
#include "../Core/Camera.h"
#include "../FrontEnd/Frontend.h"
#include "../skeleton/skeleton.h" // RsGlobal

int32 CDraw::Drawn;
int32 CDraw::NotDrawn;
UInt8 CDraw::FadeValue;
UInt8 CDraw::FadeBlue;
UInt8 CDraw::FadeGreen;
UInt8 CDraw::FadeRed;
float CDraw::ms_fAspectRatio;
float CDraw::ms_fNearClipZ;
float CDraw::ms_fFarClipZ;
float CDraw::ms_fLODDistance;
float CDraw::ms_fFOV = 45.0f;
extern "C" int32 gnNumSimple;
extern "C" int32 gnNumMLO;
int32 gnNumSimple;
int32 gnNumMLO;

void CDraw::SetFOV(float fFOV)
{
    ms_fFOV = fFOV;
}

float CDraw::CalculateAspectRatio()
{
    // any resolution: the ratio comes from the real screen size
    if (RsGlobal.screenWidth > 0 && RsGlobal.screenHeight > 0)
        ms_fAspectRatio = (float)RsGlobal.screenWidth / (float)RsGlobal.screenHeight;
    else
        ms_fAspectRatio = 4.0f / 3.0f;

    return ms_fAspectRatio;
}
