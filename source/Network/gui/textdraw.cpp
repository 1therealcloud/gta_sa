#include "textdraw.h"
#include "guibase.h"
#include "../../Renderer/font.h"
#include "../../Renderer/sprite2d.h"
#include "../../Renderer/Streaming.h"
#include "../../ModelInfo/ModelInfo.h"
#include "../../ModelInfo/BaseModelInfo.h"
#include "../../RwStuff/TxdStore.h"
#include "../../RwStuff/setup.h"
#include "../../Text/messages.h"

#include <rpworld.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <vector>
#include <algorithm>

#define PREVIEW_SIZE 256

static std::vector<CTextDraw *> s_textDraws;

static CRGBA ToRGBA(DWORD color)
{
    // samp packs the colour in CRGBA byte order
    CRGBA rgba;
    memcpy(&rgba, &color, 4);
    return rgba;
}

static DWORD RGBAToARGB(DWORD color)
{
    CRGBA c = ToRGBA(color);
    return ((DWORD)c.alpha << 24) | ((DWORD)c.red << 16) | ((DWORD)c.green << 8) | c.blue;
}

CTextDraw::CTextDraw(const TextDrawTransmit *info, const char *text)
{
    memset(&m_data, 0, sizeof(m_data));
    m_data.letterWidth = info->letterWidth;
    m_data.letterHeight = info->letterHeight;
    m_data.letterColor = info->letterColor;
    m_data.centered = (info->flags >> 3) & 1;
    m_data.box = info->flags & 1;
    m_data.lineWidth = info->lineWidth;
    m_data.lineHeight = info->lineHeight;
    m_data.boxColor = info->boxColor;
    m_data.proportional = (info->flags >> 4) & 1;
    m_data.backgroundColor = info->backgroundColor;
    m_data.shadow = info->shadow;
    m_data.outline = info->outline;
    m_data.alignLeft = (info->flags >> 1) & 1;
    m_data.alignRight = (info->flags >> 2) & 1;
    m_data.style = info->style;
    m_data.x = info->x;
    m_data.y = info->y;
    m_data.selectable = info->selectable;
    m_data.model = info->model;
    memcpy(m_data.rotation, info->rotation, sizeof(m_data.rotation));
    m_data.zoom = info->zoom;
    m_data.vehicleColor1 = info->vehicleColor1;
    m_data.vehicleColor2 = info->vehicleColor2;

    m_bHasKeyCodes = false;
    m_bHasSelectableRect = false;
    memset(&m_rcSelectable, 0, sizeof(m_rcSelectable));
    m_bHovered = false;
    m_dwHoverColor = 0;
    m_pTexture = nullptr;
    m_bOwnsTexture = false;
    m_bPreviewDone = false;
    m_szText[0] = 0;
    SetText(text);
    s_textDraws.push_back(this);
}

CTextDraw::~CTextDraw()
{
    ReleaseTexture();
    s_textDraws.erase(std::remove(s_textDraws.begin(), s_textDraws.end(), this), s_textDraws.end());
}

void CTextDraw::ReleaseTexture()
{
    if (m_pTexture && m_bOwnsTexture)
        RwTextureDestroy(m_pTexture);
    m_pTexture = nullptr;
    m_bOwnsTexture = false;
    m_bPreviewDone = false;
}

void CTextDraw::OnLostDevice()
{
    // camera texture rasters do not survive a device reset
    if (m_data.style == 5)
        ReleaseTexture();
}

void CTextDraw::SetText(const char *text)
{
    memset(m_szText, 0, sizeof(m_szText));
    if (strlen(text) >= MAX_TEXT_DRAW_LINE)
        return;
    strcpy_s(m_szText, text);
    m_bHasKeyCodes = false;

    // validate ~tokens~ like samp, a broken token crashes the game font
    bool inside = false, valid = true;
    int length = 0;
    for (const char *p = m_szText; *p; ++p)
    {
        if (*p == '~')
        {
            if (!inside)
            {
                inside = true;
                if (p[1] == 'k' || p[1] == 'K')
                    m_bHasKeyCodes = true;
            }
            else
            {
                length = 0;
                inside = false;
                continue;
            }
        }
        if (inside && ++length > 24)
            valid = false;
    }
    if (!valid || inside)
    {
        strcpy_s(m_szText, "Error: unmatched tilde");
        m_bHasKeyCodes = false;
    }
    if (m_bHasKeyCodes && strlen(m_szText) > 255)
    {
        strcpy_s(m_szText, "Error: can't use k-codes in long string");
        m_bHasKeyCodes = false;
    }
    if (m_data.style == 4)
    {
        ReleaseTexture();
        LoadTexture();
    }
}

void CTextDraw::LoadTexture()
{
    // text is "dictionary:texture"
    const char *colon = strchr(m_szText, ':');
    if (!colon || strlen(m_szText) >= 64 || strchr(m_szText, '\\') || strchr(m_szText, '/'))
        return;
    char dictionary[65] = {0}, texture[65] = {0};
    memcpy(dictionary, m_szText, colon - m_szText);
    strcpy_s(texture, colon + 1);

    const char *file = dictionary;
    if (!_stricmp(dictionary, "vehicleprev"))
        file = "vehicles128";
    int slot = CTxdStore::FindTxdSlot(dictionary);
    if (slot == -1)
    {
        char path[MAX_PATH];
        sprintf_s(path, "models\\txd\\%s.txd", file);
        slot = CTxdStore::AddTxdSlot(dictionary);
        if (!CTxdStore::LoadTxd(slot, path))
        {
            CTxdStore::RemoveTxdSlot(slot);
            return;
        }
        CTxdStore::AddRef(slot);
    }
    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(slot);
    m_pTexture = RwTextureRead(texture, nullptr);
    CTxdStore::PopCurrentTxd();
    // the dictionary keeps its own reference, ours is released on change
    m_bOwnsTexture = m_pTexture != nullptr;
}

RECT *CTextDraw::GetSelectableRect()
{
    return m_data.selectable && m_bHasSelectableRect ? &m_rcSelectable : nullptr;
}

void CTextDraw::SetHover(BYTE active, DWORD color)
{
    m_bHovered = active != 0;
    m_dwHoverColor = color;
}

void CTextDraw::Draw()
{
    if (m_data.style == 4 || m_data.style == 5)
        DrawTexture();
    else
        DrawText();
}

void CTextDraw::DrawTexture()
{
    float sx = GuiScreenWidth() / 640.0f, sy = GuiScreenHeight() / 448.0f;
    float x = m_data.x * sx, y = m_data.y * sy;
    float w = m_data.lineWidth * sx, h = m_data.lineHeight * sy;
    DWORD color = RGBAToARGB(m_bHovered ? m_dwHoverColor : m_data.letterColor);

    if (m_data.style == 5)
    {
        // preview background then the rendered model
        if (!m_pTexture)
            GuiDrawRect(x, y, w, h, RGBAToARGB(m_data.backgroundColor));
        else
            GuiDrawTexture(m_pTexture, x, y, w, h, color);
    }
    else if (m_pTexture)
        GuiDrawTexture(m_pTexture, x, y, w, h, color);

    m_rcSelectable.left = (LONG)x;
    m_rcSelectable.top = (LONG)y;
    m_rcSelectable.right = (LONG)(x + w);
    m_rcSelectable.bottom = (LONG)(y + h);
    m_bHasSelectableRect = true;
}

void CTextDraw::DrawText()
{
    if (!m_szText[0])
        return;
    strcpy_s(m_szString, m_szText);

    float screenW = (float)GuiScreenWidth(), screenH = (float)GuiScreenHeight();
    const float hudX = 1.0f / 640.0f, hudY = 1.0f / 448.0f;

    CFont::SetScale(screenW * m_data.letterWidth * hudX, screenH * m_data.letterHeight * hudY * 0.5f);
    CFont::SetColor(ToRGBA(m_bHovered ? m_dwHoverColor : m_data.letterColor));
    CFont::SetJustify(false);
    CFont::SetOrientation(m_data.alignRight ? FO_RIGHT : (m_data.centered ? FO_CENTRE : FO_LEFT));
    float wrapX = screenW * m_data.lineWidth * hudX;
    float wrapY = screenW * m_data.lineHeight * hudX;
    CFont::SetWrapx(wrapX);
    CFont::SetCentreSize(wrapY);
    CFont::SetBackground(m_data.box != 0, false);
    CFont::SetBackgroundColor(ToRGBA(m_data.boxColor));
    CFont::SetProportional(m_data.proportional != 0);
    CFont::SetDropColor(ToRGBA(m_data.backgroundColor));
    if (m_data.outline)
        CFont::SetEdge((int8)m_data.outline);
    else
        CFont::SetDropShadowPosition((int8)m_data.shadow);
    CFont::SetFontStyle((uint8)m_data.style);
    if (m_bHasKeyCodes)
        CMessages::InsertPlayerControlKeysInString(m_szString);

    float posX = screenW - (640.0f - m_data.x) * (screenW * hudX);
    float posY = screenH - (448.0f - m_data.y) * (screenH * hudY);
    CFont::PrintString(posX, posY, m_szString);
    CFont::SetEdge(0);

    if (m_data.alignRight)
    {
        m_rcSelectable.left = (LONG)(posX - (wrapX - posX));
        m_rcSelectable.right = (LONG)posX;
    }
    else if (m_data.centered)
    {
        m_rcSelectable.left = (LONG)(posX - wrapY * 0.5f);
        m_rcSelectable.right = m_rcSelectable.left + (LONG)wrapY;
    }
    else
    {
        m_rcSelectable.left = (LONG)posX;
        m_rcSelectable.right = (LONG)wrapX;
    }
    m_rcSelectable.top = (LONG)posY;
    m_rcSelectable.bottom = (LONG)(posY + (!m_data.alignRight && m_data.centered ? wrapX : wrapY));
    m_bHasSelectableRect = true;
}

// model preview through a private rw camera rendering into a texture raster

static RwCamera *s_previewCamera;
static RwRaster *s_previewZRaster;

static bool CreatePreviewCamera()
{
    if (s_previewCamera)
        return true;
    s_previewCamera = RwCameraCreate();
    if (!s_previewCamera)
        return false;
    RwCameraSetFrame(s_previewCamera, RwFrameCreate());
    s_previewZRaster = RwRasterCreate(PREVIEW_SIZE, PREVIEW_SIZE, 0, rwRASTERTYPEZBUFFER);
    RwCameraSetZRaster(s_previewCamera, s_previewZRaster);
    RwCameraSetNearClipPlane(s_previewCamera, 0.05f);
    RwCameraSetFarClipPlane(s_previewCamera, 300.0f);
    RwV2d view = {0.5f, 0.5f};
    RwCameraSetViewWindow(s_previewCamera, &view);
    RwCameraSetProjection(s_previewCamera, rwPERSPECTIVE);
    // world lights give the model the current time of day lighting
    if (Scene.world)
        RpWorldAddCamera(Scene.world, s_previewCamera);
    return true;
}

void TextDrawShutdownPreviews()
{
    if (!s_previewCamera)
        return;
    if (Scene.world)
        RpWorldRemoveCamera(Scene.world, s_previewCamera);
    RwFrame *frame = RwCameraGetFrame(s_previewCamera);
    RwCameraSetFrame(s_previewCamera, nullptr);
    if (frame)
        RwFrameDestroy(frame);
    RwCameraSetZRaster(s_previewCamera, nullptr);
    RwCameraSetRaster(s_previewCamera, nullptr);
    if (s_previewZRaster)
        RwRasterDestroy(s_previewZRaster);
    RwCameraDestroy(s_previewCamera);
    s_previewCamera = nullptr;
    s_previewZRaster = nullptr;
}

void CTextDraw::PrepareModelPreview()
{
    if (m_data.style != 5 || m_bPreviewDone)
        return;
    m_bPreviewDone = true;

    int model = m_data.model;
    if (model < 0 || model >= 20000)
        return;
    CBaseModelInfo *info = CModelInfo::GetModelInfo(model);
    if (!info || !CreatePreviewCamera())
        return;
    if (!CStreaming::HasModelLoaded(model))
    {
        CStreaming::RequestModel(model, STRFLAG_DONTDELETE);
        CStreaming::LoadAllRequestedModels(false);
        if (!CStreaming::HasModelLoaded(model))
            return;
    }

    RwRaster *raster = RwRasterCreate(PREVIEW_SIZE, PREVIEW_SIZE, 0, rwRASTERTYPECAMERATEXTURE);
    if (!raster)
        return;
    RwObject *object = info->CreateInstance();
    if (!object)
    {
        RwRasterDestroy(raster);
        return;
    }

    // orient the model with the textdraw rotation and back the camera off by its bounds
    bool isClump = RwObjectGetType(object) == rpCLUMP;
    RwFrame *frame = isClump ? RpClumpGetFrame((RpClump *)object) : RpAtomicGetFrame((RpAtomic *)object);
    RwMatrix *matrix = RwFrameGetMatrix(frame);
    RwMatrixSetIdentity(matrix);
    RwV3d axisX = {1, 0, 0}, axisY = {0, 1, 0}, axisZ = {0, 0, 1};
    RwMatrixRotate(matrix, &axisX, m_data.rotation[0], rwCOMBINEREPLACE);
    RwMatrixRotate(matrix, &axisY, m_data.rotation[1], rwCOMBINEPOSTCONCAT);
    RwMatrixRotate(matrix, &axisZ, m_data.rotation[2], rwCOMBINEPOSTCONCAT);
    RwFrameUpdateObjects(frame);

    float radius = info->GetColModel().GetBoundRadius();
    float distance = (radius > 0.1f ? radius : 1.0f) * 2.2f * (m_data.zoom > 0.0f ? m_data.zoom : 1.0f);
    RwFrame *camFrame = RwCameraGetFrame(s_previewCamera);
    RwMatrix *cam = RwFrameGetMatrix(camFrame);
    RwMatrixSetIdentity(cam);
    cam->right.x = -1.0f; cam->right.y = 0; cam->right.z = 0;
    cam->up.x = 0; cam->up.y = 0; cam->up.z = 1.0f;
    cam->at.x = 0; cam->at.y = 1.0f; cam->at.z = 0;
    cam->pos.x = 0; cam->pos.y = -distance; cam->pos.z = 0;
    RwMatrixUpdate(cam);
    RwFrameUpdateObjects(camFrame);

    RwCameraSetRaster(s_previewCamera, raster);
    CRGBA bg = ToRGBA(m_data.backgroundColor);
    RwRGBA clear = {bg.red, bg.green, bg.blue, bg.alpha};
    RwCameraClear(s_previewCamera, &clear, rwCAMERACLEARIMAGE | rwCAMERACLEARZ);
    if (RwCameraBeginUpdate(s_previewCamera))
    {
        RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)TRUE);
        RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)TRUE);
        RwRenderStateSet(rwRENDERSTATECULLMODE, (void *)rwCULLMODECULLNONE);
        if (isClump)
            RpClumpRender((RpClump *)object);
        else
            RpAtomicRender((RpAtomic *)object);
        RwCameraEndUpdate(s_previewCamera);
    }
    RwCameraSetRaster(s_previewCamera, nullptr);

    if (isClump)
        RpClumpDestroy((RpClump *)object);
    else
    {
        RpAtomicSetFrame((RpAtomic *)object, nullptr);
        RpAtomicDestroy((RpAtomic *)object);
        RwFrameDestroy(frame);
    }

    m_pTexture = RwTextureCreate(raster);
    m_bOwnsTexture = m_pTexture != nullptr;
    if (!m_pTexture)
        RwRasterDestroy(raster);
}

void TextDrawPrepareModelPreviews()
{
    for (size_t i = 0; i < s_textDraws.size(); i++)
        s_textDraws[i]->PrepareModelPreview();
}
