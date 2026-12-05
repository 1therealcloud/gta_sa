#include "CustomBuildingDNPipeline.h"
#include "CustomCarEnvMapPipeline.h"
#include "CustomPipelinesCommon.h"
#include "../../RwStuff/PipelinePlugin.h"
#include "../../RwStuff/MemoryMgr.h"
#include "../../RwStuff/lights.h"
#include <rpmatfx.h>
#include <math.h>
#include <string.h>

#include <d3d9.h>
#include "../../Core/Camera.h"

// the geometry's day and night colour tables
#define DNGEOMEXTENSION(_geometry) \
    ((CDNGeomExtension *)((uint8 *)(_geometry) + CCustomBuildingDNPipeline::ms_extraVertColourPluginOffset))
// the geometry's night colour table
#define DNGEOMNIGHTCOLTABLE(_geometry) (DNGEOMEXTENSION(_geometry)->m_pNightColTable)
// the geometry's day colour table
#define DNGEOMDAYCOLTABLE(_geometry) (DNGEOMEXTENSION(_geometry)->m_pDayColTable)

int32 CCustomBuildingDNPipeline::ms_extraVertColourPluginOffset = -1;
float CCustomBuildingDNPipeline::m_fDNBalanceParam = 1.0f;
RwBool CCustomBuildingDNPipeline::m_bDeviceSupportsVS11;
RxPipeline *CCustomBuildingDNPipeline::ObjPipeline;
uint32 CCustomBuildingDNPipeline::m_AtmDNWorkingIndex;
RwBool CCustomBuildingDNPipeline::m_bCameraChange;

CCustomBuildingDNPipeline::CCustomBuildingDNPipeline()
{
}

CCustomBuildingDNPipeline::~CCustomBuildingDNPipeline()
{
}

void CCustomBuildingDNPipeline::DestroyPipe()
{
    if (ObjPipeline)
    {
        RxPipelineDestroy(ObjPipeline);
        ObjPipeline = NULL;
    }
}

RwBool CCustomBuildingDNPipeline::UsesThisPipeline(RpAtomic *pAtomic)
{
    RxPipeline *pPipeline;

    pPipeline = pAtomic->pipeline;
    if (ObjPipeline == pPipeline)
        return TRUE;

    return FALSE;
}

// D3D9 instancing of a building's vertices, with the prelit colours coming from the night table. Nothing refers to it:
// CreateCustomObjPipe keeps the all-in-one node's own instance callback
RwBool DNInstance(void *object, RxD3D9ResEntryHeader *resEntryHeader, RwBool reinstance)
{
    RpAtomic *atomic = (RpAtomic *)object;
    RpGeometry *geometry = RpAtomicGetGeometry(atomic);
    RwUInt32 geometryFlags = RpGeometryGetFlags(geometry);
    RpMorphTarget *morphTarget = &geometry->morphTarget[0];
    bool textured = (geometryFlags & (rpGEOMETRYTEXTURED | rpGEOMETRYTEXTURED2)) != 0;
    bool normals = (geometryFlags & rpGEOMETRYNORMALS) != 0;
    bool prelit = (geometryFlags & rpGEOMETRYPRELIT) != 0;
    D3DVERTEXELEMENT9 declaration[5];
    RxD3D9VertexStream *vertexStream;
    RwUInt8 *lockedVertexBuffer;
    RwUInt32 lockFlags;
    IDirect3DVertexBuffer9 *vertexBuffer;
    RwInt32 i;

    if (!reinstance)
    {
        RwUInt32 declarationIndex;
        RwUInt32 offset;
        RwInt32 numMeshes;
        RxD3D9InstanceData *instancedData;

        resEntryHeader->totalNumVertex = geometry->numVertices;

        vertexStream = &resEntryHeader->vertexStream[0];
        if (vertexStream->vertexBuffer != NULL)
        {
            RwD3D9DestroyVertexBuffer(vertexStream->stride, vertexStream->stride * resEntryHeader->totalNumVertex,
                                      vertexStream->vertexBuffer, vertexStream->offset);
            vertexStream->vertexBuffer = NULL;
        }

        vertexStream->offset = 0;
        vertexStream->managed = FALSE;
        vertexStream->dynamicLock = FALSE;

        declaration[0].Stream = 0;
        declaration[0].Offset = 0;
        declaration[0].Type = D3DDECLTYPE_FLOAT3;
        declaration[0].Method = D3DDECLMETHOD_DEFAULT;
        declaration[0].Usage = D3DDECLUSAGE_POSITION;
        declaration[0].UsageIndex = 0;
        declarationIndex = 1;
        offset = sizeof(RwV3d);
        vertexStream->stride = sizeof(RwV3d);
        vertexStream->geometryFlags = rpGEOMETRYLOCKVERTICES;

        if (textured)
        {
            declaration[declarationIndex].Stream = 0;
            declaration[declarationIndex].Offset = (RwUInt16)offset;
            declaration[declarationIndex].Type = D3DDECLTYPE_FLOAT2;
            declaration[declarationIndex].Method = D3DDECLMETHOD_DEFAULT;
            declaration[declarationIndex].Usage = D3DDECLUSAGE_TEXCOORD;
            declaration[declarationIndex].UsageIndex = 0;
            declarationIndex++;
            offset += sizeof(RwV2d);
            vertexStream->stride += sizeof(RwV2d);
            vertexStream->geometryFlags |= rpGEOMETRYLOCKTEXCOORDS;
        }

        if (normals)
        {
            declaration[declarationIndex].Stream = 0;
            declaration[declarationIndex].Offset = (RwUInt16)offset;
            declaration[declarationIndex].Type = D3DDECLTYPE_FLOAT3;
            declaration[declarationIndex].Method = D3DDECLMETHOD_DEFAULT;
            declaration[declarationIndex].Usage = D3DDECLUSAGE_NORMAL;
            declaration[declarationIndex].UsageIndex = 0;
            declarationIndex++;
            offset += sizeof(RwV3d);
            vertexStream->stride += sizeof(RwV3d);
            vertexStream->geometryFlags |= rpGEOMETRYLOCKNORMALS;
        }

        if (prelit)
        {
            declaration[declarationIndex].Stream = 0;
            declaration[declarationIndex].Offset = (RwUInt16)offset;
            declaration[declarationIndex].Type = D3DDECLTYPE_D3DCOLOR;
            declaration[declarationIndex].Method = D3DDECLMETHOD_DEFAULT;
            declaration[declarationIndex].Usage = D3DDECLUSAGE_COLOR;
            declaration[declarationIndex].UsageIndex = 0;
            declarationIndex++;
            vertexStream->stride += sizeof(RwRGBA);
            vertexStream->geometryFlags |= rpGEOMETRYLOCKPRELIGHT;
        }

        declaration[declarationIndex].Stream = 0xFF;
        declaration[declarationIndex].Offset = 0;
        declaration[declarationIndex].Type = D3DDECLTYPE_UNUSED;
        declaration[declarationIndex].Method = 0;
        declaration[declarationIndex].Usage = 0;
        declaration[declarationIndex].UsageIndex = 0;

        if (!RwD3D9CreateVertexDeclaration(declaration, &resEntryHeader->vertexDeclaration))
            return FALSE;

        RwUInt32 vbSize = vertexStream->stride * resEntryHeader->totalNumVertex;
        vertexStream->managed = TRUE;

        if (!RwD3D9CreateVertexBuffer(vertexStream->stride, vbSize, &vertexStream->vertexBuffer, &vertexStream->offset))
            return FALSE;

        resEntryHeader->useOffsets = FALSE;

        instancedData = (RxD3D9InstanceData *)(resEntryHeader + 1);
        numMeshes = resEntryHeader->numMeshes;
        while (numMeshes-- > 0)
        {
            instancedData->baseIndex = instancedData->minVert + vertexStream->offset / vertexStream->stride;
            instancedData++;
        }
    }
    else
    {
        RwUInt32 numElements = 0;
        IDirect3DVertexDeclaration9 *vertexDeclaration = (IDirect3DVertexDeclaration9 *)resEntryHeader->vertexDeclaration;
        vertexDeclaration->GetDeclaration(declaration, &numElements);
    }

    lockedVertexBuffer = NULL;
    if (!reinstance)
    {
        lockFlags = rpGEOMETRYLOCKALL;
        vertexStream = &resEntryHeader->vertexStream[0];
        vertexBuffer = (IDirect3DVertexBuffer9 *)vertexStream->vertexBuffer;
        vertexBuffer->Lock(vertexStream->offset,
                                   vertexStream->stride * resEntryHeader->totalNumVertex, (void **)&lockedVertexBuffer,
                                   D3DLOCK_NOSYSLOCK);
    }
    else
    {
        lockFlags = geometry->lockedSinceLastInst;
        vertexStream = &resEntryHeader->vertexStream[0];
        if (lockFlags == rpGEOMETRYLOCKALL || (lockFlags & vertexStream->geometryFlags))
        {
            vertexBuffer = (IDirect3DVertexBuffer9 *)vertexStream->vertexBuffer;
            vertexBuffer->Lock(vertexStream->offset,
                                       vertexStream->stride * resEntryHeader->totalNumVertex,
                                       (void **)&lockedVertexBuffer, D3DLOCK_NOSYSLOCK);
        }
    }

    if (lockedVertexBuffer == NULL)
        return TRUE;

    if (lockFlags & rpGEOMETRYLOCKVERTICES)
    {
        const RwV3d *pos = morphTarget->verts;

        i = 0;
        while (declaration[i].Usage != D3DDECLUSAGE_POSITION || declaration[i].UsageIndex != 0)
            i++;

        _rpD3D9VertexDeclarationInstV3d(declaration[i].Type, lockedVertexBuffer + declaration[i].Offset, pos,
                                        resEntryHeader->totalNumVertex,
                                        resEntryHeader->vertexStream[declaration[i].Stream].stride);
    }

    if (textured && (lockFlags & rpGEOMETRYLOCKTEXCOORDS))
    {
        const RwV2d *texCoord = (const RwV2d *)geometry->texCoords[0];

        i = 0;
        while (declaration[i].Usage != D3DDECLUSAGE_TEXCOORD || declaration[i].UsageIndex != 0)
            i++;

        _rpD3D9VertexDeclarationInstV2d(declaration[i].Type, lockedVertexBuffer + declaration[i].Offset, texCoord,
                                        resEntryHeader->totalNumVertex,
                                        resEntryHeader->vertexStream[declaration[i].Stream].stride);
    }

    if (normals && (lockFlags & rpGEOMETRYLOCKNORMALS))
    {
        const RwV3d *normal = morphTarget->normals;

        i = 0;
        while (declaration[i].Usage != D3DDECLUSAGE_NORMAL || declaration[i].UsageIndex != 0)
            i++;

        _rpD3D9VertexDeclarationInstV3d(declaration[i].Type, lockedVertexBuffer + declaration[i].Offset, normal,
                                        resEntryHeader->totalNumVertex,
                                        resEntryHeader->vertexStream[declaration[i].Stream].stride);
    }

    if (prelit && (lockFlags & rpGEOMETRYLOCKPRELIGHT))
    {
        const RwRGBA *color;
        RwUInt32 stride;
        RwInt32 numMeshes;
        RxD3D9InstanceData *instancedData;

        i = 0;
        while (declaration[i].Usage != D3DDECLUSAGE_COLOR || declaration[i].UsageIndex != 0)
            i++;

        color = DNGEOMEXTENSION(geometry)->m_pNightColTable;
        stride = resEntryHeader->vertexStream[0].stride;
        numMeshes = resEntryHeader->numMeshes;
        instancedData = (RxD3D9InstanceData *)(resEntryHeader + 1);
        do
        {
            instancedData->vertexAlpha = _rpD3D9VertexDeclarationInstColor(
                lockedVertexBuffer + declaration[i].Offset + instancedData->minVert * stride,
                color + instancedData->minVert, instancedData->numVertices, stride);
            instancedData++;
        } while (--numMeshes);
    }

    if (lockedVertexBuffer != NULL)
    {
        vertexBuffer = (IDirect3DVertexBuffer9 *)vertexStream->vertexBuffer;
        vertexBuffer->Unlock();
    }

    return TRUE;
}

// the all-in-one node's reinstance callback
static RwBool CustomPipeReinstanceCB(void *object, RwResEntry *resEntry, RxD3D9AllInOneInstanceCallBack instanceCallback)
{
    if (instanceCallback && !instanceCallback(object, (RxD3D9ResEntryHeader *)(resEntry + 1), TRUE))
        return FALSE;

    return TRUE;
}

// lights a building from the game's own ambient and directional lights, the way the D3D9 lighting callbacks do.
// Nothing refers to it
void SetupBuildingLighting(RpAtomic *pAtomic)
{
    if (RpGeometryGetFlags(RpAtomicGetGeometry(pAtomic)) & rpGEOMETRYLIGHT)
    {
        const RwRGBAReal *pColor = RpLightGetColor(pAmbient);
        AmbientSaturated.red = pColor->red;
        AmbientSaturated.green = pColor->green;
        AmbientSaturated.blue = pColor->blue;
        AmbientSaturated.alpha = 1.0f;

        RwBool bLighting = _rwD3D9LightDirectionalEnable(pDirect);
        _rwD3D9LightsEnable(bLighting, rpATOMIC);
    }
    else
    {
        _rwD3D9LightsEnable(FALSE, rpATOMIC);
        RwD3D9SetRenderState(D3DRS_AMBIENT, 0);
    }
}

// D3D9 render callback
void CCustomBuildingDNPipeline::CustomPipeRenderCB(RwResEntry *repEntry, void *object, RwUInt8 type, RwUInt32 flags)
{
    RxD3D9ResEntryHeader *resEntryHeader;
    RxD3D9InstanceData *instancedData;
    RwInt32 numMeshes;
    RwBool noLighting;
    RwUInt32 lighting = FALSE;

    RpAtomic *atomic = (RpAtomic *)object;
    _rwD3D9EnableClippingIfNeeded(atomic, type);

    RwD3D9GetRenderState(D3DRS_LIGHTING, &lighting);
    if (!lighting && !(flags & rxGEOMETRY_PRELIT))
    {
        noLighting = TRUE;

        RwD3D9SetTexture(NULL, 0);
        RwD3D9SetRenderState(D3DRS_TEXTUREFACTOR, 0xFF000000);
        RwD3D9SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG2);
        RwD3D9SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TFACTOR);
        RwD3D9SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
        RwD3D9SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_TFACTOR);
    }
    else
    {
        noLighting = FALSE;
    }

    resEntryHeader = (RxD3D9ResEntryHeader *)(repEntry + 1);
    instancedData = (RxD3D9InstanceData *)(resEntryHeader + 1);

    if (resEntryHeader->indexBuffer != NULL)
        RwD3D9SetIndices(resEntryHeader->indexBuffer);

    _rwD3D9SetStreams(resEntryHeader->vertexStream, resEntryHeader->useOffsets);

    RwD3D9SetVertexDeclaration(resEntryHeader->vertexDeclaration);

    numMeshes = resEntryHeader->numMeshes;
    while (numMeshes-- > 0)
    {
        RpMaterial *material = instancedData->material;
        CustomEnvMapPipeMaterialData *pEnvMatData = ENVMAPPIPEDATAPTR(material);
        const uint32 matPassMask = CBMATFX_GET_PASS_CFG(material);
        const bool envMap = matPassMask & CBMATFX_ENVMAP_PASS_BIT;

        RwD3D9SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
        RwD3D9SetTextureStageState(2, D3DTSS_COLOROP, D3DTOP_DISABLE);

        if (envMap)
        {
            // a texture transform for the environment map's stage, which nothing else reads
            static RwReal envMatrixDN[4][4];

            RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSWRAP);

            envMatrixDN[0][0] = pEnvMatData->GetfEnvScaleX();
            envMatrixDN[1][1] = pEnvMatData->GetfEnvScaleY();
            envMatrixDN[2][2] = envMatrixDN[3][3] = 1.0f;

            RwD3D9SetTexture(pEnvMatData->pEnvTexture, 1);

            int32 shininess = pEnvMatData->GetfShininess() * ENVMAP_SHININESS_SCALE;
            if (shininess > 255)
                shininess = 255;

            RwD3D9SetRenderState(D3DRS_TEXTUREFACTOR, D3DCOLOR_ARGB(0xFF, (RwUInt8)shininess, (RwUInt8)shininess, (RwUInt8)shininess));
            RwD3D9SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_MULTIPLYADD);
            RwD3D9SetTextureStageState(1, D3DTSS_COLORARG0, D3DTA_CURRENT);
            RwD3D9SetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_TEXTURE);
            RwD3D9SetTextureStageState(1, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
            RwD3D9SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
            RwD3D9SetTextureStageState(1, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
            RwD3D9SetTextureStageState(1, D3DTSS_ALPHAARG2, D3DTA_CURRENT);
            RwD3D9SetTextureStageState(1, D3DTSS_TEXCOORDINDEX, D3DTSS_TCI_CAMERASPACENORMAL | 1);
            RwD3D9SetTextureStageState(1, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
            RwD3D9SetTextureStageState(2, D3DTSS_COLOROP, D3DTOP_DISABLE);
        }

        if (instancedData->vertexAlpha || instancedData->material->color.alpha != 0xFF)
            _rwD3D9RenderStateVertexAlphaEnable(TRUE);
        else
            _rwD3D9RenderStateVertexAlphaEnable(FALSE);

        if (!noLighting)
        {
            if (lighting)
                RwD3D9SetSurfaceProperties(&instancedData->material->surfaceProps, &instancedData->material->color,
                                           flags);

            D3D9RenderPreLit(resEntryHeader, instancedData, flags, instancedData->material->texture);
        }
        else
        {
            D3D9RenderNotLit(resEntryHeader, instancedData);
        }

        instancedData++;
    }

    RwD3D9SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    RwD3D9SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
    RwD3D9SetTextureStageState(1, D3DTSS_TEXCOORDINDEX, 1);
    RwD3D9SetTextureStageState(1, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
}

RxPipeline *CCustomBuildingDNPipeline::CreateCustomObjPipe()
{
    RxPipeline *pipe = RxPipelineCreate();
    RxNodeDefinition *nodedef = RxNodeDefinitionGetD3D9AtomicAllInOne();

    if (pipe)
    {
        RxLockedPipe *lpipe = RxPipelineLock(pipe);
        if (lpipe && RxLockedPipeAddFragment(lpipe, NULL, nodedef, NULL) && RxLockedPipeUnlock(lpipe))
        {
            RxPipelineNode *allinone = RxPipelineFindNodeByName(pipe, nodedef->name, NULL, NULL);

            if (m_bDeviceSupportsVS11)
            {
                RxD3D9AllInOneSetInstanceCallBack(allinone, RxD3D9AllInOneGetInstanceCallBack(allinone));
                RxD3D9AllInOneSetReinstanceCallBack(allinone, CustomPipeReinstanceCB);
            }
            else
            {
                RxD3D9AllInOneSetInstanceCallBack(allinone, RxD3D9AllInOneGetInstanceCallBack(allinone));
                RxD3D9AllInOneSetReinstanceCallBack(allinone, RxD3D9AllInOneGetReinstanceCallBack(allinone));
            }

            RxD3D9AllInOneSetRenderCallBack(allinone, CustomPipeRenderCB);

            pipe->pluginId = CUSTOM_BUILDING_DN_PIPE_ID;
            pipe->pluginData = CUSTOM_BUILDING_DN_PIPE_ID;

            return pipe;
        }

        RxPipelineDestroy(pipe);
    }

    return NULL;
}

void UpdateDNWorkingIndex(uint32 index)
{
    CCustomBuildingDNPipeline::m_bCameraChange = (CCustomBuildingDNPipeline::m_bCameraChange + 1) & 0xF;
    CCustomBuildingDNPipeline::m_AtmDNWorkingIndex = index;
}

// blends the night and day tables into the geometry's prelit colours
void UpdateAtomicPrelitColours(RpAtomic *pAtomic, float fBalance)
{
    RpGeometry *pGeom = RpAtomicGetGeometry(pAtomic);
    DNGEOMEXTENSION(pGeom)->m_fCurrentDNValue = fBalance;

    RwRGBA *pPrelit = pGeom->preLitLum;
    RwRGBA *pNightTable = DNGEOMEXTENSION(pGeom)->m_pNightColTable;
    RwRGBA *pDayTable = DNGEOMEXTENSION(pGeom)->m_pDayColTable;
    int32 numVertices = pGeom->numVertices;
    RpGeometry *pLocked = RpGeometryLock(pGeom, rpGEOMETRYLOCKPRELIGHT);

    if (fBalance < 0.0f)
        fBalance = 0.0f;
    else if (fBalance > 1.0f)
        fBalance = 1.0f;

    float fInverse = 1.0f - fBalance;

    for (int32 i = 0; i < numVertices; i++)
    {
        pPrelit[i].red = (pDayTable[i].red * fInverse) + (pNightTable[i].red * fBalance);
        pPrelit[i].blue = (pDayTable[i].blue * fInverse) + (pNightTable[i].blue * fBalance);
        pPrelit[i].green = (pDayTable[i].green * fInverse) + (pNightTable[i].green * fBalance);
        pPrelit[i].alpha = (pDayTable[i].alpha * fInverse) + (pNightTable[i].alpha * fBalance);
    }

    RpGeometryUnlock(pLocked);
}

void *CCustomBuildingDNPipeline::pluginExtraVertColourConstructorCB(void *object, RwInt32 offset, RwInt32 size)
{
    RpGeometry *pGeom = (RpGeometry *)object;

    if (ms_extraVertColourPluginOffset > 0)
    {
        memset((uint8 *)pGeom + ms_extraVertColourPluginOffset, 0, sizeof(CDNGeomExtension));
    }

    return object;
}

void *CCustomBuildingDNPipeline::pluginExtraVertColourDestructorCB(void *object, RwInt32 offset, RwInt32 size)
{
    RpGeometry *pGeom = (RpGeometry *)object;

    RwRGBA *pTable = DNGEOMNIGHTCOLTABLE(pGeom);
    if (pTable)
    {
        CMemoryMgr::Free(pTable);
        DNGEOMNIGHTCOLTABLE(pGeom) = NULL;
    }

    pTable = DNGEOMDAYCOLTABLE(pGeom);
    if (pTable)
    {
        CMemoryMgr::Free(pTable);
        DNGEOMDAYCOLTABLE(pGeom) = NULL;
    }

    return object;
}

// writes the table's first four bytes and then treats them as the pointer to write from
RwStream *CCustomBuildingDNPipeline::pluginExtraVertColourStreamWriteCB(RwStream *pStream, RwInt32 len,
                                                                        const void *pData, RwInt32 offset, RwInt32 size)
{
    RpGeometry *pGeom = (RpGeometry *)pData;
    uint8 **pInfo = (uint8 **)DNGEOMNIGHTCOLTABLE(pGeom);

    RwStreamWrite(pStream, pInfo, sizeof(uint32));

    if (!*pInfo)
        return pStream;

    RwStreamWrite(pStream, *pInfo, pGeom->numVertices * sizeof(RwRGBA));

    return pStream;
}

RwInt32 CCustomBuildingDNPipeline::pluginExtraVertColourStreamGetSizeCB(const void *pData, RwInt32 offset, RwInt32 size)
{
    RpGeometry *pGeom = (RpGeometry *)pData;

    if (pGeom == NULL)
        return 0;

    const uint32 uiSize = sizeof(uint32) + pGeom->numVertices * 2 * sizeof(RwRGBA);
    return uiSize;
}

RwStream *CCustomBuildingDNPipeline::pluginExtraVertColourStreamReadCB(RwStream *pStream, RwInt32 len, void *pData,
                                                                       RwInt32 offset, RwInt32 size)
{
    RpGeometry *pGeom = (RpGeometry *)pData;
    CDNGeomExtension *pGeomExtension = DNGEOMEXTENSION(pGeom);

    uint32 trash;
    RwStreamRead(pStream, &trash, sizeof(uint32));

    if (trash)
    {
        pGeomExtension->m_pNightColTable = (RwRGBA *)CMemoryMgr::Malloc(pGeom->numVertices * sizeof(RwRGBA), 0);
        pGeomExtension->m_pDayColTable = (RwRGBA *)CMemoryMgr::Malloc(pGeom->numVertices * sizeof(RwRGBA), 0);
        pGeomExtension->m_fCurrentDNValue = 1.0f;

        RwStreamRead(pStream, pGeomExtension->m_pNightColTable, pGeom->numVertices * sizeof(RwRGBA));

        const int32 tableSize = pGeom->numVertices;
        RwRGBA *pColourTable = pGeom->preLitLum;

        if (pColourTable)
        {
            RwRGBA *pDayTable = DNGEOMEXTENSION(pGeom)->m_pDayColTable;
            RwRGBA *pNightTable = pColourTable;

            for (int32 i = 0; i < tableSize; i++)
            {
                pDayTable[i].red = pNightTable[i].red;
                pDayTable[i].blue = pNightTable[i].blue;
                pDayTable[i].green = pNightTable[i].green;
                pDayTable[i].alpha = pNightTable[i].alpha;
            }
        }
    }

    return pStream;
}

uint8 *CCustomBuildingDNPipeline::GetExtraVertColourPtr(RpGeometry *pGeom)
{
    return (uint8 *)DNGEOMNIGHTCOLTABLE(pGeom);
}

// returns the address of what follows the tables. Nothing refers to it
RwRGBA *GetExtraColorPtr(RpGeometry *pGeom)
{
    return (RwRGBA *)&DNGEOMEXTENSION(pGeom)->m_fCurrentDNValue;
}

// the material's MatFX environment map texture (its second pass's)
static RwTexture *GetFXMatEnvTexture(RpMaterial *pMaterial)
{
    if (!pMaterial)
        return NULL;

    rpMatFXMaterialData *pMaterialData = *MATFXMATERIALGETDATA(pMaterial);

    RwTexture *envTexture = pMaterialData->data[rpSECONDPASS].data.envMap.texture;
    return envTexture;
}

void CCustomBuildingDNPipeline::SetFxEnvTexture(RpMaterial *pMaterial, RwTexture *fxTexture)
{
    CustomEnvMapPipeMaterialData *pData =
        CCustomCarEnvMapPipeline::DuplicateCustomEnvMapPipeMaterialData(ENVMAPPIPEDATAPTRPTR(pMaterial));
    if (!pData)
        return;

    // sets the addressing before the filter mode
    if (fxTexture)
        pData->pEnvTexture = fxTexture;
    else
        pData->pEnvTexture = GetFXMatEnvTexture(pMaterial);

    RwTexture *pTexture = pData->pEnvTexture;
    if (pTexture)
    {
        RwTextureSetAddressing(pTexture, rwTEXTUREADDRESSWRAP);
        RwTextureSetFilterMode(pTexture, rwFILTERLINEAR);
    }
}

RwTexture *CCustomBuildingDNPipeline::GetFxEnvTexture(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return NULL;

    return pData->pEnvTexture;
}

void CCustomBuildingDNPipeline::SetFxEnvScale(RpMaterial *pMaterial, float envScaleX, float envScaleY)
{
    CustomEnvMapPipeMaterialData *pData =
        CCustomCarEnvMapPipeline::DuplicateCustomEnvMapPipeMaterialData(ENVMAPPIPEDATAPTRPTR(pMaterial));
    if (!pData)
        return;

    pData->SetfEnvScaleX(envScaleX);
    pData->SetfEnvScaleY(envScaleY);
}

float CCustomBuildingDNPipeline::GetFxEnvScaleX(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfEnvScaleX();
}

float CCustomBuildingDNPipeline::GetFxEnvScaleY(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfEnvScaleY();
}

void CCustomBuildingDNPipeline::SetFxEnvTransScl(RpMaterial *pMaterial, float envTransX, float envTransY)
{
    CustomEnvMapPipeMaterialData *pData =
        CCustomCarEnvMapPipeline::DuplicateCustomEnvMapPipeMaterialData(ENVMAPPIPEDATAPTRPTR(pMaterial));
    if (!pData)
        return;

    pData->SetfEnvTransSclX(envTransX);
    pData->SetfEnvTransSclY(envTransY);
}

float CCustomBuildingDNPipeline::GetFxEnvTransSclX(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfEnvTransSclX();
}

float CCustomBuildingDNPipeline::GetFxEnvTransSclY(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfEnvTransSclY();
}

void CCustomBuildingDNPipeline::SetFxEnvShininess(RpMaterial *pMaterial, float envShininess)
{
    CustomEnvMapPipeMaterialData *pData =
        CCustomCarEnvMapPipeline::DuplicateCustomEnvMapPipeMaterialData(ENVMAPPIPEDATAPTRPTR(pMaterial));
    if (pData)
        pData->SetfShininess(envShininess);
}

float CCustomBuildingDNPipeline::GetFxEnvShininess(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfShininess();
}

RwBool CCustomBuildingDNPipeline::CreatePipe()
{
    ObjPipeline = CreateCustomObjPipe();
    if (!ObjPipeline)
        return FALSE;

    return TRUE;
}

RpMaterial *CCustomBuildingDNPipeline::CustomPipeMaterialSetup(RpMaterial *pMaterial, void *__unused__)
{
    CBMATFX_SET_PASS_CFG(pMaterial, 0);

    const RpMatFXMaterialFlags effects = RpMatFXMaterialGetEffects(pMaterial);
    if (effects == rpMATFXEFFECTENVMAP)
        SetFxEnvTexture(pMaterial, NULL);

    uint32 passMask = 0;

    if (GetFxEnvShininess(pMaterial) != 0.0f && GetFxEnvTexture(pMaterial))
        passMask |= CBMATFX_ENVMAP_PASS_BIT;

    uint32 matPassMask = CBMATFX_GET_PASS_CFG(pMaterial);
    matPassMask &= ~CBMATFX_PASS_BITS;
    matPassMask |= passMask;
    CBMATFX_SET_PASS_CFG(pMaterial, matPassMask);

    return pMaterial;
}

RpAtomic *CCustomBuildingDNPipeline::CustomPipeAtomicSetup(RpAtomic *pAtomic)
{
    RpGeometry *pGeometry = RpAtomicGetGeometry(pAtomic);

    RpGeometryForAllMaterials(pGeometry, CustomPipeMaterialSetup, NULL);
    RpD3D9GeometrySetUsageFlags(pGeometry, rpD3D9GEOMETRYUSAGE_DYNAMICPRELIT);
    pAtomic->pipeline = ObjPipeline;
    SetPipelineID(pAtomic, CUSTOM_BUILDING_DN_PIPE_ID);

    return pAtomic;
}

// takes a share of the atomics each frame, chosen by their address, or them all at once when the balance moved further
void nvc(RpAtomic *pAtomic, RwBool bForce)
{
    if (pAtomic == NULL || CCustomBuildingDNPipeline::ObjPipeline != pAtomic->pipeline)
        return;

    float fCurrent = DNGEOMEXTENSION(RpAtomicGetGeometry(pAtomic))->m_fCurrentDNValue;
    float fDifference = fabs(fCurrent - CCustomBuildingDNPipeline::m_fDNBalanceParam);

    if (fDifference > 0.01f || bForce)
    {
        if ((((uint32)pAtomic / sizeof(RpAtomic)) & 0xF) == CCustomBuildingDNPipeline::m_bCameraChange ||
            CCustomBuildingDNPipeline::m_AtmDNWorkingIndex || bForce || fDifference > 0.3f)
            UpdateAtomicPrelitColours(pAtomic, CCustomBuildingDNPipeline::m_fDNBalanceParam);
    }
}

// calls nvc for each atomic
static RpAtomic *nvcCB(RpAtomic *pAtomic, void *pData)
{
    nvc(pAtomic, *(RwBool *)pData);
    return pAtomic;
}

// nvc: the clump's version
void nvcClump(RpClump *pClump, RwBool bForce)
{
    RpClumpForAllAtomics(pClump, nvcCB, &bForce);
}

RwBool CCustomBuildingDNPipeline::ExtraVertColourPluginAttach()
{
    ms_extraVertColourPluginOffset = -1;

    ms_extraVertColourPluginOffset =
        RpGeometryRegisterPlugin(sizeof(CDNGeomExtension), rwID_EXTRAVERTCOLOURPLUGIN,
                                 pluginExtraVertColourConstructorCB, pluginExtraVertColourDestructorCB, NULL);
    if (ms_extraVertColourPluginOffset != -1)
    {
        if (RpGeometryRegisterPluginStream(rwID_EXTRAVERTCOLOURPLUGIN, pluginExtraVertColourStreamReadCB,
                                           pluginExtraVertColourStreamWriteCB, pluginExtraVertColourStreamGetSizeCB) < 0)
            ms_extraVertColourPluginOffset = -1;
    }

    return ms_extraVertColourPluginOffset != -1;
}
