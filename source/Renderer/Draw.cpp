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
    // as the original (6ff420): the menu's widescreen 16:9, otherwise 4:3 (5:4 with the camera's widescreen)
    if (FrontEndMenuManager.m_PrefsUseWideScreen)
        ms_fAspectRatio = 16.0f / 9.0f;
    else if (TheCamera.m_WideScreenOn)
        ms_fAspectRatio = 5.0f / 4.0f;
    else
        ms_fAspectRatio = 4.0f / 3.0f;

    return ms_fAspectRatio;
}
