#include "mblur.h"

#include "../Core/Camera.h"
#include "../Core/Timer.h"
#include "../Maths/Maths.h"

// nothing reads these; a quad's two triangles, as specialfx.cpp's MirrorIndex
static RwImVertexIndex BlurIndices[6] = {0, 1, 2, 0, 2, 3};
bool CMBlur::BlurOn = true;
// nothing reads ms_bJustInitialised or pBufVertCount
int32 CMBlur::pBufVertCount;
float CMBlur::Drunkness;
RwRaster *CMBlur::pFrontBuffer;
bool CMBlur::ms_bJustInitialised;

static RwRGBA drunkColor = {128, 128, 128, 255};
// nothing reads it
static int32 mblurUnreadData = 1;

CMBlur::CMBlur()
{
    pFrontBuffer = NULL;
}

CMBlur::~CMBlur()
{
    MotionBlurClose();
}

// Motion blur is compiled out of this build too: these keep their signatures and do nothing
void CMBlur::CreateImmediateModeData(RwCamera *camera, RwRect *rect)
{
}

void CMBlur::CreateImmediateModeData(RwCamera *camera, RwRect *rect, RwIm2DVertex *vertex, RwRGBA col, float du,
                                     float dv, float dU, float dV, float ZValue, RwBool Mask)
{
}

void CMBlur::OverlayRender(RwCamera *camera, RwRaster *ras, RwRGBA col, int Type, int ExtraAlpha)
{
}

void CMBlur::OverlayRenderFx(RwCamera *camera, RwRaster *ras)
{
}

void CMBlur::MotionBlurRender(RwCamera *camera, RwUInt32 m_BlurRed, RwUInt32 m_BlurGreen, RwUInt32 m_BlurBlue,
                              RwUInt32 alpha, int BlurType, RwUInt32 AddAlpha)
{
}

RwBool CMBlur::MotionBlurOpen(RwCamera *camera)
{
    RwRect rect;

    return TRUE;
}

RwBool CMBlur::MotionBlurClose()
{
    return TRUE;
}

// value is clamped to [0, 1]
void CMBlur::SetDrunkBlur(float value)
{
    value = MIN(value, 1.0f);
    value = MAX(value, 0.0f);

    Drunkness = value;
}

void CMBlur::ClearDrunkBlur()
{
    CTimer::SetTimeScale(1.0f);
    Drunkness = 0.0f;
}
