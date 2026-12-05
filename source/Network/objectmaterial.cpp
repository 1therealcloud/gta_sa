#include "objectmaterial.h"
#include "objectpool.h"
#include "nethooks.h"
#include "../Objects/Object.h"
#include "../Renderer/font.h"
#include "../Renderer/sprite2d.h"
#include "../Renderer/Streaming.h"
#include "../RwStuff/TxdStore.h"
#include "../RwStuff/setup.h"

#include <rpworld.h>
#include <string.h>
#include <ctype.h>
#include <unordered_map>
#include <vector>

#define MATERIAL_TEXT_MAX_SIZE 512

// objects holding any material, looked up from their render
static std::unordered_map<CObject *, NetObject *> s_objects;

// state the render swap saves, restored after
struct SavedMaterial
{
    RpMaterial *pMaterial;
    RwTexture *pTexture;
    RwRGBA color;
};
struct SavedGeometry
{
    RpGeometry *pGeometry;
    RwUInt32 flags;
};
static std::vector<SavedMaterial> s_savedMaterials;
static std::vector<SavedGeometry> s_savedGeometries;
static NetObject *s_pRendering;

static RwCamera *s_pTextCamera;
static RwRaster *s_pTextZRaster;

static bool HasMaterials(NetObject *pNet)
{
    for (int i = 0; i < MAX_OBJECT_MATERIALS; i++)
        if (pNet->Materials[i].byteType)
            return true;
    return false;
}

static void UpdateRegistration(NetObject *pNet)
{
    if (!pNet->pObject)
        return;
    if (HasMaterials(pNet))
        s_objects[pNet->pObject] = pNet;
    else
        s_objects.erase(pNet->pObject);
}

// sa-mp's OBJECT_MATERIAL_SIZE_* (10 to 140 in steps of 10)
static bool GetMaterialSize(BYTE byteSize, int *w, int *h)
{
    static const int sizes[14][2] = {{32, 32},   {64, 32},   {64, 64},   {128, 32},  {128, 64},  {128, 128}, {256, 32},
                                     {256, 64},  {256, 128}, {256, 256}, {512, 64},  {512, 128}, {512, 256}, {512, 512}};
    int i = byteSize / 10 - 1;
    if (byteSize % 10 || i < 0 || i >= 14)
        return false;
    *w = sizes[i][0];
    *h = sizes[i][1];
    return true;
}

// windows font faces onto the game's four fonts
static uint8 GetFontStyle(const char *szFont)
{
    char face[64];
    size_t i;
    for (i = 0; szFont[i] && i < sizeof(face) - 1; i++)
        face[i] = (char)tolower((unsigned char)szFont[i]);
    face[i] = 0;
    if (strstr(face, "pricedown") || strstr(face, "impact"))
        return FO_FONT_STYLE_HEADING;
    if (strstr(face, "gothic") || strstr(face, "diploma") || strstr(face, "times") || strstr(face, "georgia") ||
        strstr(face, "serif") && !strstr(face, "sans"))
        return FO_FONT_STYLE_BANK;
    if (strstr(face, "courier") || strstr(face, "mono") || strstr(face, "lucida console") || strstr(face, "consol"))
        return FO_FONT_STYLE_SPACEAGE;
    return FO_FONT_STYLE_STANDARD;
}

static CRGBA ArgbToRGBA(DWORD argb)
{
    return CRGBA((argb >> 16) & 0xFF, (argb >> 8) & 0xFF, argb & 0xFF, (argb >> 24) & 0xFF);
}

// sa-mp text: {RRGGBB} embeds become cfont colour tokens where they match one, newlines become ~n~
static void ConvertText(const char *szIn, char *szOut, size_t size)
{
    size_t o = 0;
    for (const char *p = szIn; *p && o + 4 < size; p++)
    {
        if (*p == '\n')
        {
            memcpy(szOut + o, "~n~", 3);
            o += 3;
            continue;
        }
        if (*p == '\r')
            continue;
        if (*p == '{' && strlen(p) >= 8 && p[7] == '}')
        {
            bool hex = true;
            for (int i = 1; i < 7; i++)
                hex = hex && isxdigit((unsigned char)p[i]);
            if (hex)
            {
                p += 7;
                continue;
            }
        }
        szOut[o++] = *p;
    }
    szOut[o] = 0;
}

static void ReleaseTexture(NetObjectMaterial *pMat)
{
    // drops our ref on a txd texture, destroys a text texture with its raster
    if (pMat->pTexture)
    {
        RwTextureDestroy(pMat->pTexture);
        pMat->pTexture = nullptr;
    }
    if (pMat->iTxdSlot >= 0)
    {
        CTxdStore::RemoveRef(pMat->iTxdSlot);
        pMat->iTxdSlot = -1;
    }
}

static void LoadTexture(NetObjectMaterial *pMat)
{
    pMat->iTxdSlot = -1;
    if (!pMat->szTxd[0] || !_stricmp(pMat->szTxd, "none") || !pMat->szTexture[0])
        return;
    int slot = CTxdStore::FindTxdSlot(pMat->szTxd);
    // model 0 is sa-mp's shared blanktex, loaded once from its own txd and kept
    if (slot < 0 && pMat->iModel == 0)
    {
        slot = CTxdStore::AddTxdSlot(pMat->szTxd);
        if (!CTxdStore::LoadTxd(slot, "SAMP\\blanktex.txd"))
        {
            CTxdStore::RemoveTxdSlot(slot);
            return;
        }
        CTxdStore::AddRef(slot);
    }
    if (slot < 0)
        return;
    if (!CTxdStore::GetTxd(slot))
    {
        CStreaming::RequestModel(slot + RESOURCE_ID_TXD, STRFLAG_FORCE_LOAD | STRFLAG_PRIORITY_LOAD);
        CStreaming::LoadAllRequestedModels(false);
        if (!CTxdStore::GetTxd(slot))
            return;
    }
    RwTexture *pTex = RwTexDictionaryFindNamedTexture(CTxdStore::GetTxd(slot), pMat->szTexture);
    if (!pTex)
        return;
    // the ref keeps the txd from being streamed out while the object uses it
    CTxdStore::AddRef(slot);
    pMat->iTxdSlot = slot;
    RwTextureAddRef(pTex);
    pMat->pTexture = pTex;
}

static void CreateTextTexture(NetObjectMaterial *pMat)
{
    int w, h;
    // an unknown size gets no text texture, as sa-mp's ConstructMaterialText
    if (!GetMaterialSize(pMat->byteMaterialSize, &w, &h))
        return;
    RwRaster *pRaster = RwRasterCreate(w, h, 32, rwRASTERTYPECAMERATEXTURE | rwRASTERFORMAT8888);
    if (!pRaster)
        return;
    pMat->pTexture = RwTextureCreate(pRaster);
    if (!pMat->pTexture)
    {
        RwRasterDestroy(pRaster);
        return;
    }
    RwTextureSetFilterMode(pMat->pTexture, rwFILTERLINEAR);
}

void NetObjectMaterialApply(NetObject *pNet, NetObjectMaterial *pMat)
{
    pMat->iTxdSlot = -1;
    pMat->pTexture = nullptr;
    if (pMat->byteType == 1)
        LoadTexture(pMat);
    else if (pMat->byteType == 2)
        CreateTextTexture(pMat);
    UpdateRegistration(pNet);
}

void NetObjectMaterialRelease(NetObject *pNet, NetObjectMaterial *pMat)
{
    if (pMat->byteType)
        ReleaseTexture(pMat);
    pMat->byteType = 0;
    if (pNet->pObject)
    {
        bool bAny = false;
        for (int i = 0; i < MAX_OBJECT_MATERIALS; i++)
            if (&pNet->Materials[i] != pMat && pNet->Materials[i].byteType)
                bAny = true;
        if (!bAny)
            s_objects.erase(pNet->pObject);
    }
}

static bool CreateTextCamera()
{
    if (s_pTextCamera)
        return true;
    s_pTextCamera = RwCameraCreate();
    if (!s_pTextCamera)
        return false;
    RwCameraSetFrame(s_pTextCamera, RwFrameCreate());
    // one depth buffer as big as the largest material serves them all
    s_pTextZRaster = RwRasterCreate(MATERIAL_TEXT_MAX_SIZE, MATERIAL_TEXT_MAX_SIZE, 0, rwRASTERTYPEZBUFFER);
    RwCameraSetZRaster(s_pTextCamera, s_pTextZRaster);
    RwCameraSetNearClipPlane(s_pTextCamera, RwCameraGetNearClipPlane(Scene.camera));
    RwCameraSetFarClipPlane(s_pTextCamera, RwCameraGetFarClipPlane(Scene.camera));
    RwCameraSetProjection(s_pTextCamera, rwPARALLEL);
    return true;
}

void NetObjectMaterialsShutdown()
{
    if (!s_pTextCamera)
        return;
    RwFrame *pFrame = RwCameraGetFrame(s_pTextCamera);
    RwCameraSetFrame(s_pTextCamera, nullptr);
    if (pFrame)
        RwFrameDestroy(pFrame);
    RwCameraSetZRaster(s_pTextCamera, nullptr);
    RwCameraSetRaster(s_pTextCamera, nullptr);
    if (s_pTextZRaster)
        RwRasterDestroy(s_pTextZRaster);
    RwCameraDestroy(s_pTextCamera);
    s_pTextCamera = nullptr;
    s_pTextZRaster = nullptr;
}

// draws one text material with cfont into its raster
static void RenderText(NetObjectMaterial *pMat)
{
    RwRaster *pRaster = RwTextureGetRaster(pMat->pTexture);
    float w = (float)RwRasterGetWidth(pRaster), h = (float)RwRasterGetHeight(pRaster);

    RwCameraSetRaster(s_pTextCamera, pRaster);
    CRGBA bg = ArgbToRGBA(pMat->dwBackgroundColor);
    RwRGBA clear = {bg.red, bg.green, bg.blue, bg.alpha};
    RwCameraClear(s_pTextCamera, &clear, rwCAMERACLEARIMAGE | rwCAMERACLEARZ);
    if (!RwCameraBeginUpdate(s_pTextCamera))
    {
        RwCameraSetRaster(s_pTextCamera, nullptr);
        return;
    }
    RwRenderStateSet(rwRENDERSTATEZTESTENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEZWRITEENABLE, (void *)FALSE);
    RwRenderStateSet(rwRENDERSTATEVERTEXALPHAENABLE, (void *)TRUE);
    RwRenderStateSet(rwRENDERSTATESRCBLEND, (void *)rwBLENDSRCALPHA);
    RwRenderStateSet(rwRENDERSTATEDESTBLEND, (void *)rwBLENDINVSRCALPHA);

    static char szText[2048 + 512];
    ConvertText(pMat->szText ? pMat->szText : "", szText, sizeof(szText));

    // font size is the pixel height sa-mp's d3dx font had, a cfont glyph is ScaleY * 16 pixels high
    float fScaleY = (pMat->byteFontSize ? pMat->byteFontSize : 24) / 16.0f;
    float fScaleX = fScaleY * 0.5f;
    CFont::SetFontStyle(GetFontStyle(pMat->szFont));
    CFont::SetScale(fScaleX, fScaleY);
    CFont::SetColor(ArgbToRGBA(pMat->dwFontColor));
    CFont::SetProportional(true);
    CFont::SetJustify(false);
    CFont::SetBackground(false, false);
    CFont::SetDropShadowPosition(0);
    CFont::SetAlphaFade(255.0f);
    // bold through the font's own edge, drawn in the text colour
    CFont::SetEdge(pMat->byteBold ? 1 : 0);
    CFont::SetDropColor(ArgbToRGBA(pMat->dwFontColor));

    float x;
    switch (pMat->byteAlignment)
    {
    case 0:  // left
        CFont::SetOrientation(FO_LEFT);
        CFont::SetWrapx(w);
        x = 0.0f;
        break;
    case 2:  // right
        CFont::SetOrientation(FO_RIGHT);
        CFont::SetRightJustifyWrap(0.0f);
        x = w;
        break;
    default:  // centre
        CFont::SetOrientation(FO_CENTRE);
        CFont::SetCentreSize(w);
        x = w * 0.5f;
        break;
    }
    // centred vertically as sa-mp's DT_VCENTER
    int lines = CFont::GetNumberLines(x, 0.0f, szText);
    float y = (h - lines * CFont::GetHeight()) * 0.5f;
    CFont::PrintString(x, y, szText);
    CFont::RenderFontBuffer();
    CFont::SetEdge(0);

    RwCameraEndUpdate(s_pTextCamera);
    RwCameraSetRaster(s_pTextCamera, nullptr);
}

void NetObjectMaterialsPreRender()
{
    if (s_objects.empty() || !Scene.camera)
        return;
    bool bCamera = false;
    for (auto &it : s_objects)
    {
        NetObject *pNet = it.second;
        // only streamed in objects draw, a lost render target is filled again on the next frame
        if (!pNet->pObject || !pNet->pObject->m_pRwObject)
            continue;
        for (int i = 0; i < MAX_OBJECT_MATERIALS; i++)
        {
            NetObjectMaterial *pMat = &pNet->Materials[i];
            if (pMat->byteType != 2 || !pMat->pTexture)
                continue;
            if (!bCamera)
            {
                if (!CreateTextCamera())
                    return;
                bCamera = true;
            }
            RenderText(pMat);
        }
    }
}

// swaps one atomic's materials for the object's overrides
static RpAtomic *SwapAtomicMaterials(RpAtomic *pAtomic, void *data)
{
    NetObject *pNet = (NetObject *)data;
    RpGeometry *pGeometry = RpAtomicGetGeometry(pAtomic);
    if (!pGeometry)
        return pAtomic;
    bool bColour = false;
    int count = RpGeometryGetNumMaterials(pGeometry);
    for (int i = 0; i < count && i < MAX_OBJECT_MATERIALS; i++)
    {
        NetObjectMaterial *pMat = &pNet->Materials[i];
        if (!pMat->byteType)
            continue;
        RpMaterial *pMaterial = RpGeometryGetMaterial(pGeometry, i);
        SavedMaterial saved = {pMaterial, RpMaterialGetTexture(pMaterial), *RpMaterialGetColor(pMaterial)};
        // as the car plate swap, the extra ref keeps the original alive while it is out of the material
        if (saved.pTexture)
            RwTextureAddRef(saved.pTexture);
        s_savedMaterials.push_back(saved);
        if (pMat->pTexture)
            RpMaterialSetTexture(pMaterial, pMat->pTexture);
        if (pMat->byteType == 1 && pMat->dwColor)
        {
            CRGBA col = ArgbToRGBA(pMat->dwColor);
            RwRGBA rgba = {col.red, col.green, col.blue, col.alpha};
            RpMaterialSetColor(pMaterial, &rgba);
            bColour = true;
        }
    }
    if (bColour)
    {
        SavedGeometry saved = {pGeometry, RpGeometryGetFlags(pGeometry)};
        s_savedGeometries.push_back(saved);
        RpGeometrySetFlags(pGeometry, (saved.flags | rpGEOMETRYMODULATEMATERIALCOLOR) & ~rpGEOMETRYPRELIT);
    }
    return pAtomic;
}

bool NetHook_ObjectRenderBegin(CObject *pObject)
{
    if (s_objects.empty() || s_pRendering)
        return false;
    auto it = s_objects.find(pObject);
    if (it == s_objects.end() || !pObject->m_pRwObject)
        return false;
    s_pRendering = it->second;
    if (RwObjectGetType(pObject->m_pRwObject) == rpCLUMP)
        RpClumpForAllAtomics((RpClump *)pObject->m_pRwObject, SwapAtomicMaterials, s_pRendering);
    else
        SwapAtomicMaterials((RpAtomic *)pObject->m_pRwObject, s_pRendering);
    return true;
}

void NetHook_ObjectRenderEnd(CObject *pObject)
{
    for (size_t i = s_savedMaterials.size(); i-- > 0;)
    {
        SavedMaterial &saved = s_savedMaterials[i];
        RpMaterialSetTexture(saved.pMaterial, saved.pTexture);
        if (saved.pTexture)
            RwTextureDestroy(saved.pTexture);
        RpMaterialSetColor(saved.pMaterial, &saved.color);
    }
    for (size_t i = s_savedGeometries.size(); i-- > 0;)
        RpGeometrySetFlags(s_savedGeometries[i].pGeometry, s_savedGeometries[i].flags);
    s_savedMaterials.clear();
    s_savedGeometries.clear();
    s_pRendering = nullptr;
}
