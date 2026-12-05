#include "CustomCarEnvMapPipeline.h"
#include "CustomPipelinesCommon.h"
#include "../../Maths/Vector.h"
#include "../../RwStuff/PipelinePlugin.h"
#include <rpmatfx.h>
#include <math.h>
#include <string.h>
// Direct3D 9 (the DirectX 9.0b SDK's)
#include <d3d9.h>
#include "../../Core/Camera.h"
#include "../../Effects/fx.h"
#include "../../ModelInfo/VehicleModelInfo.h"
#include "../../Renderer/clouds.h"
#include "../../RwStuff/lights.h"

#include "../../RwStuff/VisibilityPlugins.h"

// defined below, after CreatePipe, its caller
RwBool IsEnvirinmentMappingSupprted();

// a material's slot in the specular map plugin
#define SPECMAPPIPEDATAPTRPTR(_material) \
    ((CustomSpecMapPipeMaterialData **)((uint8 *)(_material) + CCustomCarEnvMapPipeline::ms_specularMapPluginOffset))
// the specular map plugin's data itself, as ENVMAPPIPEDATAPTR is the env map plugin's
#define SPECMAPPIPEDATAPTR(_material) (*SPECMAPPIPEDATAPTRPTR(_material))

int32 CCustomCarEnvMapPipeline::ms_envMapPluginOffset = -1;
int32 CCustomCarEnvMapPipeline::ms_envMapAtmPluginOffset = -1;
int32 CCustomCarEnvMapPipeline::ms_specularMapPluginOffset = -1;
float CCustomCarEnvMapPipeline::m_EnvMapLightingMult = 1.0f;
CustomSpecMapPipeMaterialDataPool *CCustomCarEnvMapPipeline::m_gSpecMapPipeMatDataPool;
CustomEnvMapPipeAtomicDataPool *CCustomCarEnvMapPipeline::m_gEnvMapPipeAtmDataPool;
CustomEnvMapPipeMaterialDataPool *CCustomCarEnvMapPipeline::m_gEnvMapPipeMatDataPool;
RxPipeline *CCustomCarEnvMapPipeline::ObjPipeline;
CustomEnvMapPipeMaterialData CCustomCarEnvMapPipeline::fakeEnvMapPipeMatData;
// the light the specular pass sets: a D3DLIGHT9, filled by CClouds::RenderHorizon
D3DLIGHT9 specularLight;

CCustomCarEnvMapPipeline::CCustomCarEnvMapPipeline()
{
}

CCustomCarEnvMapPipeline::~CCustomCarEnvMapPipeline()
{
}

RpMaterial *CCustomCarEnvMapPipeline::CustomPipeMaterialSetup(RpMaterial *pMaterial, void *__unused__)
{
    CARFX_SET_PASS_CFG(pMaterial, 0);

    const RpMatFXMaterialFlags effects = RpMatFXMaterialGetEffects(pMaterial);
    if (effects == rpMATFXEFFECTENVMAP)
        SetFxEnvTexture(pMaterial, NULL);

    uint32 passMask = 0;

    if (GetFxEnvShininess(pMaterial) != 0.0f)
    {
        RwTexture *pEnvMapTex = GetFxEnvTexture(pMaterial);
        if (pEnvMapTex)
        {
            if (IsTextureUsingEnvMap2FX(GetFxEnvTexture(pMaterial)))
                passMask = CARFX_ENVMAP2_PASS_BIT;
            else
                passMask = CARFX_ENVMAP1_PASS_BIT;
        }
    }

    if (GetFxSpecSpecularity(pMaterial) != 0.0f && GetFxSpecTexture(pMaterial))
        passMask |= CARFX_SPECMAP_PASS_BIT;

    uint32 matPassMask = CARFX_GET_PASS_CFG(pMaterial);
    matPassMask &= ~CARFX_PASS_BITS;
    matPassMask |= passMask;
    CARFX_SET_PASS_CFG(pMaterial, matPassMask);

    return pMaterial;
}

RpAtomic *CCustomCarEnvMapPipeline::CustomPipeAtomicSetup(RpAtomic *pAtomic)
{
    RpGeometry *pGeometry = RpAtomicGetGeometry(pAtomic);

    RpGeometryForAllMaterials(pGeometry, CustomPipeMaterialSetup, NULL);
    pAtomic->pipeline = ObjPipeline;
    SetPipelineID(pAtomic, CUSTOM_CAR_ENVMAP_PIPE_ID);

    return pAtomic;
}

// D3D9 instancing of a car's vertices (positions, both sets of texture coordinates and normals in one stream); nothing
// refers to it
RwBool CustomCarPipeInstanceD3D9CB(void *object, RxD3D9ResEntryHeader *resEntryHeader, RwBool reinstance)
{
    RpAtomic *atomic = (RpAtomic *)object;
    RpGeometry *geometry = RpAtomicGetGeometry(atomic);
    RwUInt32 geometryFlags = RpGeometryGetFlags(geometry);
    RpMorphTarget *morphTarget = &geometry->morphTarget[0];
    bool textured = (geometryFlags & (rpGEOMETRYTEXTURED | rpGEOMETRYTEXTURED2)) != 0;
    bool textured2 = (geometryFlags & rpGEOMETRYTEXTURED2) != 0;
    bool normals = (geometryFlags & rpGEOMETRYNORMALS) != 0;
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

        if (textured2)
        {
            declaration[declarationIndex].Stream = 0;
            declaration[declarationIndex].Offset = (RwUInt16)offset;
            declaration[declarationIndex].Type = D3DDECLTYPE_FLOAT2;
            declaration[declarationIndex].Method = D3DDECLMETHOD_DEFAULT;
            declaration[declarationIndex].Usage = D3DDECLUSAGE_TEXCOORD;
            declaration[declarationIndex].UsageIndex = 1;
            declarationIndex++;
            offset += sizeof(RwV2d);
            vertexStream->stride += sizeof(RwV2d);
            vertexStream->geometryFlags |= rpGEOMETRYLOCKTEXCOORDS2;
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
        vertexBuffer->Lock(vertexStream->offset, vertexStream->stride * resEntryHeader->totalNumVertex,
                           (void **)&lockedVertexBuffer, D3DLOCK_NOSYSLOCK);
    }
    else
    {
        lockFlags = geometry->lockedSinceLastInst;
        vertexStream = &resEntryHeader->vertexStream[0];
        if (lockFlags == rpGEOMETRYLOCKALL || (lockFlags & vertexStream->geometryFlags))
        {
            vertexBuffer = (IDirect3DVertexBuffer9 *)vertexStream->vertexBuffer;
            vertexBuffer->Lock(vertexStream->offset, vertexStream->stride * resEntryHeader->totalNumVertex,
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

    if (textured2 && (lockFlags & rpGEOMETRYLOCKTEXCOORDS2))
    {
        const RwV2d *texCoord = (const RwV2d *)geometry->texCoords[1];

        i = 0;
        while (declaration[i].Usage != D3DDECLUSAGE_TEXCOORD || declaration[i].UsageIndex != 1)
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

    if (lockedVertexBuffer != NULL)
    {
        vertexBuffer = (IDirect3DVertexBuffer9 *)vertexStream->vertexBuffer;
        vertexBuffer->Unlock();
    }

    return TRUE;
}

// the all-in-one node's reinstance callback
RwBool CCustomCarEnvMapPipeline::CustomPipeInstanceCB(void *object, RwResEntry *resEntry,
                                                      RxD3D9AllInOneInstanceCallBack instanceCallback)
{
    if (instanceCallback && !instanceCallback(object, (RxD3D9ResEntryHeader *)(resEntry + 1), TRUE))
        return FALSE;

    return TRUE;
}

// _rpMatFXSyncEnvMap1Data
static RwBool D3D9GetTransScaleVector(CustomEnvMapPipeMaterialData *pEnvMatData, RpAtomic *pAtomic, RwV2d *outVec)
{
    float fTransSclX = pEnvMatData->GetfEnvTransSclX();
    float fTransSclY = pEnvMatData->GetfEnvTransSclY();
    const float WIDTH_OF_SECTOR = fTransSclX * 50.0f;
    const float DEPTH_OF_SECTOR = fTransSclY * 50.0f;

    RpClump *currentClump = RpAtomicGetClump(pAtomic);
    const RwMatrix *atomicLtm;

    if (currentClump)
        atomicLtm = RwFrameGetLTM(RpClumpGetFrame(currentClump));
    else
        atomicLtm = RwFrameGetLTM(RpAtomicGetFrame(pAtomic));

    RwV3d MapPos = atomicLtm->pos;

    float fInvWidth = 1.0f / WIDTH_OF_SECTOR;
    outVec->x = -((MapPos.x - WIDTH_OF_SECTOR * (int)(MapPos.x * fInvWidth)) * fInvWidth);
    float fInvDepth = 1.0f / DEPTH_OF_SECTOR;
    outVec->y = -((MapPos.y - DEPTH_OF_SECTOR * (int)(MapPos.y * fInvDepth)) * fInvDepth);

    return TRUE;
}

// slides the second environment map pass's map along as the vehicle moves
static bool CalculateEnvMapTransScale(RpAtomic *pAtomic, CustomEnvMapPipeMaterialData *pEnvMatData,
                       CustomEnvMapPipeAtomicData *pAtomicData, RwV2d *outVec)
{
    RpClump *currentClump = RpAtomicGetClump(pAtomic);
    const RwMatrix *atomicLtm;

    if (currentClump)
        atomicLtm = RwFrameGetLTM(RpClumpGetFrame(currentClump));
    else
        atomicLtm = RwFrameGetLTM(RpAtomicGetFrame(pAtomic));

    float fTransSclX = pEnvMatData->GetfEnvTransSclX();
    float fTransSclY = pEnvMatData->GetfEnvTransSclY();
    const float WIDTH_OF_SECTOR = fTransSclX * 50.0f;
    const float DEPTH_OF_SECTOR = fTransSclY * 50.0f;
    RwV3d MapPos = atomicLtm->pos;
    float fOffsetU = pAtomicData->fOffsetU;
    uint16 nFrame = (uint16)RWSRCGLOBAL(renderFrame);

    if (pEnvMatData->nCurrentRenderFrame != nFrame)
    {
        pEnvMatData->nCurrentRenderFrame = nFrame;

        int32 nSectorY = (1.0f / DEPTH_OF_SECTOR) * MapPos.y;
        int32 nSectorX = (1.0f / WIDTH_OF_SECTOR) * MapPos.x;

        // Each sector's fraction counts up across an odd sector and down across an even one
        float fU = (nSectorX & 1) ? CMaths::Abs((nSectorX * WIDTH_OF_SECTOR - MapPos.x) * (1.0f / WIDTH_OF_SECTOR))
                                  : 1.0f - CMaths::Abs((nSectorX * WIDTH_OF_SECTOR - MapPos.x) * (1.0f / WIDTH_OF_SECTOR));
        float fV = (nSectorY & 1) ? CMaths::Abs((nSectorY * DEPTH_OF_SECTOR - MapPos.y) * (1.0f / DEPTH_OF_SECTOR))
                                  : 1.0f - CMaths::Abs((nSectorY * DEPTH_OF_SECTOR - MapPos.y) * (1.0f / DEPTH_OF_SECTOR));
        float fDist = fV + fU;

        float fPrevX = pAtomicData->fPrevMapPosX;
        float fPrevY = pAtomicData->fPrevMapPosY;

        int32 nPrevSectorY = (1.0f / DEPTH_OF_SECTOR) * fPrevY;
        int32 nPrevSectorX = (1.0f / WIDTH_OF_SECTOR) * fPrevX;

        fU = (nPrevSectorX & 1) ? CMaths::Abs((nPrevSectorX * WIDTH_OF_SECTOR - fPrevX) * (1.0f / WIDTH_OF_SECTOR))
                                : 1.0f - CMaths::Abs((nPrevSectorX * WIDTH_OF_SECTOR - fPrevX) * (1.0f / WIDTH_OF_SECTOR));
        fV = (nPrevSectorY & 1) ? CMaths::Abs((nPrevSectorY * DEPTH_OF_SECTOR - fPrevY) * (1.0f / DEPTH_OF_SECTOR))
                                : 1.0f - CMaths::Abs((nPrevSectorY * DEPTH_OF_SECTOR - fPrevY) * (1.0f / DEPTH_OF_SECTOR));
        float fPrevDist = fV + fU;

        CVector vecMove(MapPos.x - fPrevX, MapPos.y - fPrevY, 0.0f);

        bool bBackwards = false;
        if (vecMove.MagnitudeSqr() > 0.0f)
        {
            CVector vecForward(atomicLtm->up);

            vecMove.Normalise();
            vecForward.Normalise();

            if (DotProduct(vecForward, vecMove) < 0.0f)
                bBackwards = true;
        }

        if (bBackwards)
        {
            fOffsetU -= CMaths::Abs(fPrevDist - fDist);
            if (fOffsetU < 0.0f)
                fOffsetU += 1.0f;
        }
        else
        {
            fOffsetU += CMaths::Abs(fPrevDist - fDist);
            if (fOffsetU >= 1.0f)
                fOffsetU -= 1.0f;
        }

        pAtomicData->fOffsetU = fOffsetU;
        pAtomicData->fPrevMapPosX = MapPos.x;
        pAtomicData->fPrevMapPosY = MapPos.y;
    }

    RwV3d vecAt = atomicLtm->at;
    float fV = vecAt.x + vecAt.y;

    fV = MIN(fV, 0.1f);
    fV = MAX(fV, 0.0f);

    if (vecAt.z < 0.0f)
        fV = 1.0f - fV;

    outVec->x = -fOffsetU;
    outVec->y = fV;

    return true;
}


// D3D9 render callback
void CCustomCarEnvMapPipeline::CustomPipeRenderCB(RwResEntry *repEntry, void *object, RwUInt8 type, RwUInt32 flags)
{
    RxD3D9ResEntryHeader *resEntryHeader;
    RxD3D9InstanceData *instancedData;
    RwInt32 numMeshes;
    RwBool noLighting;
    RwUInt32 lighting = FALSE;
    float fLightingMult = m_EnvMapLightingMult * 1.85f;
    RpAtomic *atomic = (RpAtomic *)object;
    const RwUInt32 geometryFlags = RpGeometryGetFlags(RpAtomicGetGeometry(atomic));
    const bool bNoExtraPasses = (CVisibilityPlugins::GetAtomicId(atomic) &
                                 (VEHICLE_ATOMIC_PIPE_NO_EXTRA_PASSES_LOD | VEHICLE_ATOMIC_PIPE_NO_EXTRA_PASSES)) != 0;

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
        RpMaterial *pMaterial = instancedData->material;
        uint32 passMask = CARFX_GET_PASS_CFG(pMaterial);
        CustomEnvMapPipeMaterialData *pEnvMatData = ENVMAPPIPEDATAPTR(pMaterial);
        bool bEnvMap1 = (passMask & CARFX_ENVMAP1_PASS_BIT) && !bNoExtraPasses;
        bool bEnvMap2 = (passMask & CARFX_ENVMAP2_PASS_BIT) && !bNoExtraPasses &&
                        ((geometryFlags & rpGEOMETRYTEXTURED2) ? true : false);
        bool bSpecMap;
        float fSpecular;
        float fPower;

        if (g_fx.GetFxQuality() >= FX_QUALITY_HIGH)
            bSpecMap = (passMask >> 2) & 1;
        else
            bSpecMap = (passMask & CARFX_SPECMAP_PASS_BIT) && !bNoExtraPasses;

        if (bSpecMap && lighting)
        {
            CustomSpecMapPipeMaterialData *pSpecMatData = SPECMAPPIPEDATAPTR(pMaterial);

            RwD3D9SetLight(1, &specularLight);
            RwD3D9EnableLight(1, TRUE);

            fSpecular = fLightingMult * pSpecMatData->fSpecularity * 2.0f;
            if (fSpecular > 1.0f)
                fSpecular = 1.0f;

            fPower = pSpecMatData->fSpecularity * 100.0f;

            RwD3D9SetRenderState(D3DRS_SPECULARENABLE, TRUE);
            RwD3D9SetRenderState(D3DRS_LOCALVIEWER, FALSE);
            RwD3D9SetRenderState(D3DRS_SPECULARMATERIALSOURCE, D3DMCS_MATERIAL);
        }
        else
        {
            RwD3D9SetRenderState(D3DRS_SPECULARENABLE, FALSE);
            fSpecular = 0.0f;
            fPower = 0.0f;
        }

        RwD3D9SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
        RwD3D9SetTextureStageState(2, D3DTSS_COLOROP, D3DTOP_DISABLE);

        if (bEnvMap1)
        {
            static RwReal matrix[4][4];
            RwV2d transScale;

            RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSWRAP);

            transScale.x = 0.0f;
            transScale.y = 0.0f;

            matrix[0][0] = pEnvMatData->GetfEnvScaleX();
            matrix[1][1] = pEnvMatData->GetfEnvScaleY();
            matrix[2][2] = matrix[3][3] = 1.0f;

            D3D9GetTransScaleVector(pEnvMatData, atomic, &transScale);

            matrix[2][0] = transScale.x;
            matrix[2][1] = transScale.y;

            RwD3D9SetTransform(D3DTS_TEXTURE1, matrix);
            RwD3D9SetTexture(pEnvMatData->pEnvTexture, 1);

            int32 shininess = pEnvMatData->GetfShininess() * fLightingMult * ENVMAP_SHININESS_SCALE;
            if (shininess > 255)
                shininess = 255;

            RwD3D9SetRenderState(D3DRS_TEXTUREFACTOR,
                                 D3DCOLOR_ARGB(0xFF, (RwUInt8)shininess, (RwUInt8)shininess, (RwUInt8)shininess));
            RwD3D9SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_MULTIPLYADD);
            RwD3D9SetTextureStageState(1, D3DTSS_COLORARG0, D3DTA_CURRENT);
            RwD3D9SetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_TEXTURE);
            RwD3D9SetTextureStageState(1, D3DTSS_COLORARG2, D3DTA_TFACTOR);
            RwD3D9SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
            RwD3D9SetTextureStageState(1, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
            RwD3D9SetTextureStageState(1, D3DTSS_ALPHAARG2, D3DTA_CURRENT);
            RwD3D9SetTextureStageState(1, D3DTSS_TEXCOORDINDEX, D3DTSS_TCI_CAMERASPACENORMAL | 1);
            RwD3D9SetTextureStageState(1, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT3 | D3DTTFF_PROJECTED);
            RwD3D9SetTextureStageState(2, D3DTSS_COLOROP, D3DTOP_DISABLE);
        }

        if (bEnvMap2)
        {
            static RwReal matrix2[4][4];
            RwV2d transScale;

            RwRenderStateSet(rwRENDERSTATETEXTUREADDRESS, (void *)rwTEXTUREADDRESSWRAP);

            transScale.x = 0.0f;
            transScale.y = 0.0f;

            CustomEnvMapPipeAtomicData *pAtomicData = AllocEnvMapPipeAtomicData(atomic);
            if (pAtomicData)
                CalculateEnvMapTransScale(atomic, pEnvMatData, pAtomicData, &transScale);

            matrix2[0][0] = matrix2[1][1] = matrix2[2][2] = matrix2[3][3] = 1.0f;
            matrix2[2][0] = transScale.x;
            matrix2[2][1] = transScale.y;

            RwD3D9SetTransform(D3DTS_TEXTURE1, matrix2);
            RwD3D9SetTexture(pEnvMatData->pEnvTexture, 1);

            int32 shininess = fLightingMult * 24.0f;
            if (shininess > 255)
                shininess = 255;

            RwD3D9SetRenderState(D3DRS_TEXTUREFACTOR, ((RwUInt8)shininess << 24) | 0xFFFFFF);
            RwD3D9SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_BLENDFACTORALPHA);
            RwD3D9SetTextureStageState(1, D3DTSS_COLORARG1, D3DTA_TEXTURE);
            RwD3D9SetTextureStageState(1, D3DTSS_COLORARG2, D3DTA_CURRENT);
            RwD3D9SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
            RwD3D9SetTextureStageState(1, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
            RwD3D9SetTextureStageState(1, D3DTSS_ALPHAARG2, D3DTA_CURRENT);
            RwD3D9SetTextureStageState(1, D3DTSS_TEXCOORDINDEX, 1);
            RwD3D9SetTextureStageState(1, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT2);
            RwD3D9SetTextureStageState(2, D3DTSS_COLOROP, D3DTOP_DISABLE);
        }

        if (instancedData->vertexAlpha || instancedData->material->color.alpha != 0xFF)
            _rwD3D9RenderStateVertexAlphaEnable(TRUE);
        else
            _rwD3D9RenderStateVertexAlphaEnable(FALSE);

        if (!noLighting)
        {
            if (lighting)
            {
                RwRGBA color;
                color.red = instancedData->material->color.red;
                color.green = instancedData->material->color.green;
                color.blue = instancedData->material->color.blue;
                color.alpha = instancedData->material->color.alpha;

                // the colours the car paints stand in for
                switch (*(RwUInt32 *)&color & 0xFFFFFF)
                {
                case 0x3CFF:
                case 0xAFFF:
                case 0xFF3C:
                case 0xFFB9:
                case 0xAF00FF:
                case 0xC8FF00:
                case 0xFF00FF:
                case 0xFFFF00:
                    color.red = color.green = color.blue = 0;
                    break;
                }

                SetSurfacePropertiesWithSpecular(&instancedData->material->surfaceProps, &color, flags, fSpecular, fPower);
            }

            D3D9RenderPreLit(resEntryHeader, instancedData, flags, instancedData->material->texture);
        }
        else
        {
            D3D9RenderNotLit(resEntryHeader, instancedData);
        }

        if (bSpecMap && lighting)
        {
            RwD3D9SetRenderState(D3DRS_SPECULARENABLE, FALSE);
            RwD3D9EnableLight(1, FALSE);
        }

        instancedData++;
    }

    RestoreSurfaceProperties();

    RwD3D9SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
    RwD3D9SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
    RwD3D9SetTextureStageState(1, D3DTSS_TEXCOORDINDEX, 1);
    RwD3D9SetTextureStageState(1, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
}

RxPipeline *CCustomCarEnvMapPipeline::CreateCustomD3D9ObjPipe()
{
    RxPipeline *pipe = RxPipelineCreate();

    if (pipe)
    {
        RxLockedPipe *lpipe = RxPipelineLock(pipe);
        if (lpipe)
        {
            RxNodeDefinition *instanceNode = RxNodeDefinitionGetD3D9AtomicAllInOne();

            lpipe = RxLockedPipeAddFragment(lpipe, NULL, instanceNode, NULL);
            if (RxLockedPipeUnlock(lpipe))
            {
                RxPipelineNode *allinone = RxPipelineFindNodeByName(pipe, instanceNode->name, NULL, NULL);

                RxD3D9AllInOneSetInstanceCallBack(allinone, RxD3D9AllInOneGetInstanceCallBack(allinone));
                RxD3D9AllInOneSetReinstanceCallBack(allinone, CustomPipeInstanceCB);
                RxD3D9AllInOneSetRenderCallBack(allinone, CustomPipeRenderCB);

                pipe->pluginId = CUSTOM_CAR_ENVMAP_PIPE_ID;
                pipe->pluginData = CUSTOM_CAR_ENVMAP_PIPE_ID;

                return pipe;
            }
        }

        RxPipelineDestroy(pipe);
    }

    return NULL;
}

RwBool CCustomCarEnvMapPipeline::CreatePipe()
{
    ObjPipeline = CreateCustomD3D9ObjPipe();
    if (!ObjPipeline)
        return FALSE;

    if (!IsEnvirinmentMappingSupprted())
        return FALSE;

    memset(&specularLight, 0, sizeof(specularLight));

    m_gEnvMapPipeMatDataPool = new CustomEnvMapPipeMaterialDataPool(NUM_ENVMAP_PIPE_MATERIAL_DATA, "CustomEnvMapPipeMatDataPool");
    m_gEnvMapPipeAtmDataPool = new CustomEnvMapPipeAtomicDataPool(NUM_ENVMAP_PIPE_ATOMIC_DATA, "CustomEnvMapPipeAtmDataPool");
    m_gSpecMapPipeMatDataPool = new CustomSpecMapPipeMaterialDataPool(NUM_SPECMAP_PIPE_MATERIAL_DATA, "CustomSpecMapPipeMaterialDataPool");

    return TRUE;
}

void CCustomCarEnvMapPipeline::DestroyPipe()
{
    delete m_gEnvMapPipeMatDataPool;
    m_gEnvMapPipeMatDataPool = NULL;

    delete m_gEnvMapPipeAtmDataPool;
    m_gEnvMapPipeAtmDataPool = NULL;

    delete m_gSpecMapPipeMatDataPool;
    m_gSpecMapPipeMatDataPool = NULL;

    if (ObjPipeline)
    {
        RxPipelineDestroy(ObjPipeline);
        ObjPipeline = NULL;
    }
}

// the light's direction is copied a float at a time, as D3DVECTOR has no conversion from CVector
void CClouds::RenderHorizon()
{
    memset(&specularLight, 0, sizeof(specularLight));

    RwMatrix *pMatrix = RwFrameGetMatrix(RpLightGetFrame(pDirect));
    CVector dir = pMatrix->at;
    dir.Normalise();
    specularLight.Direction.x = dir.x;
    specularLight.Direction.y = dir.y;
    specularLight.Direction.z = dir.z;

    specularLight.Type = D3DLIGHT_DIRECTIONAL;
    specularLight.Diffuse.r = 0.25f;
    specularLight.Diffuse.g = 0.25f;
    specularLight.Diffuse.b = 0.25f;
    specularLight.Diffuse.a = 1.0f;
    specularLight.Ambient.r = 0.75f;
    specularLight.Ambient.g = 0.75f;
    specularLight.Ambient.b = 0.75f;
    specularLight.Ambient.a = 1.0f;
    specularLight.Specular.r = 0.65f;
    specularLight.Specular.g = 0.65f;
    specularLight.Specular.b = 0.65f;
    specularLight.Specular.a = 1.0f;
    specularLight.Range = 1000.0f;
    specularLight.Falloff = 0.0f;
    specularLight.Attenuation0 = 1.0f;
    specularLight.Attenuation1 = 0.0f;
    specularLight.Attenuation2 = 0.0f;
}

// bDebug's dead second def is kept as is
RwBool IsEnvirinmentMappingSupprted()
{
    const D3DCAPS9 *pCaps = (const D3DCAPS9 *)RwD3D9GetCaps();

    struct { UInt8 a, b, c; } f;
    UInt8 ok = FALSE;
    // d3d9caps.h's MaxTextureBlendStages is a DWORD, and this test is signed (`cmp [eax+94h], 1; jle`)
    if ((Int32)pCaps->MaxTextureBlendStages > 1)
    {
        f.a = pCaps->MaxSimultaneousTextures >= 2;
        f.b = (pCaps->TextureOpCaps >> 24) & 1;
        f.c = (pCaps->TextureOpCaps >> 13) & 1;
        ok = f.a;
    }
    if (!ok)
        return FALSE;
    if (!f.c)
        return FALSE;
    if (!f.b)
        return FALSE;
    else
    {
        RwBool r = (bool8)(pCaps->ShadeCaps >> 9);
        bool bDebug = false;
        if (bDebug)
            r = FALSE;
        return r & 1;
    }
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

void CCustomCarEnvMapPipeline::SetFxEnvTexture(RpMaterial *pMaterial, RwTexture *fxTexture)
{
    CustomEnvMapPipeMaterialData *pData = DuplicateCustomEnvMapPipeMaterialData(ENVMAPPIPEDATAPTRPTR(pMaterial));
    if (!pData)
        return;

    if (!fxTexture)
    {
        pData->pEnvTexture = GetFXMatEnvTexture(pMaterial);

        if ((pData->pEnvTexture == NULL || pData->GetfShininess() == 0.0f) == true)
        {
            m_gEnvMapPipeMatDataPool->Delete(pData);
            CustomEnvMapPipeMaterialData **ppData = ENVMAPPIPEDATAPTRPTR(pMaterial);
            *ppData = &fakeEnvMapPipeMatData;
            pData = *ppData;
        }
    }
    else
    {
        pData->pEnvTexture = fxTexture;
    }

    RwTexture *pTexture = pData->pEnvTexture;
    if (pTexture)
    {
        RwTextureSetAddressing(pTexture, rwTEXTUREADDRESSWRAP);
        RwTextureSetFilterMode(pTexture, rwFILTERLINEAR);
    }
}

RwTexture *CCustomCarEnvMapPipeline::GetFxEnvTexture(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return NULL;

    return pData->pEnvTexture;
}

void CCustomCarEnvMapPipeline::SetFxEnvScale(RpMaterial *pMaterial, float envScaleX, float envScaleY)
{
    CustomEnvMapPipeMaterialData *pData = DuplicateCustomEnvMapPipeMaterialData(ENVMAPPIPEDATAPTRPTR(pMaterial));
    if (!pData)
        return;

    pData->SetfEnvScaleX(envScaleX);
    pData->SetfEnvScaleY(envScaleY);
}

float CCustomCarEnvMapPipeline::GetFxEnvScaleX(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfEnvScaleX();
}

float CCustomCarEnvMapPipeline::GetFxEnvScaleY(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfEnvScaleY();
}

void CCustomCarEnvMapPipeline::SetFxEnvTransScl(RpMaterial *pMaterial, float envTransX, float envTransY)
{
    CustomEnvMapPipeMaterialData *pData = DuplicateCustomEnvMapPipeMaterialData(ENVMAPPIPEDATAPTRPTR(pMaterial));
    if (!pData)
        return;

    pData->SetfEnvTransSclX(envTransX);
    pData->SetfEnvTransSclY(envTransY);
}

float CCustomCarEnvMapPipeline::GetFxEnvTransSclX(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfEnvTransSclX();
}

float CCustomCarEnvMapPipeline::GetFxEnvTransSclY(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfEnvTransSclY();
}

void CCustomCarEnvMapPipeline::SetFxEnvShininess(RpMaterial *pMaterial, float envShininess)
{
    CustomEnvMapPipeMaterialData *pData = DuplicateCustomEnvMapPipeMaterialData(ENVMAPPIPEDATAPTRPTR(pMaterial));
    if (pData)
        pData->SetfShininess(envShininess);
}

// Materials with the default settings share fakeEnvMapPipeMatData: one about to change gets its own copy from the pool
// first (and keeps the shared one if the pool is full)
CustomEnvMapPipeMaterialData *
CCustomCarEnvMapPipeline::DuplicateCustomEnvMapPipeMaterialData(CustomEnvMapPipeMaterialData **ppData)
{
    CustomEnvMapPipeMaterialData *pData = *ppData;

    if (pData == &fakeEnvMapPipeMatData)
    {
        // stored and tested through ppData: the callers that inline this test New's result in eax, then copy it
        *ppData = m_gEnvMapPipeMatDataPool->New();
        // returns early here
        if (!*ppData)
            return NULL;
        pData = *ppData;
        *pData = fakeEnvMapPipeMatData;
    }

    return pData;
}

float CCustomCarEnvMapPipeline::GetFxEnvShininess(RpMaterial *pMaterial)
{
    CustomEnvMapPipeMaterialData *pData = ENVMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->GetfShininess();
}

void CCustomCarEnvMapPipeline::SetFxSpecTexture(RpMaterial *pMaterial, RwTexture *customTexture)
{
    CustomSpecMapPipeMaterialData *pData = SPECMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return;

    if (customTexture)
    {
        if (pData->pSpecularTexture)
        {
            RwTextureDestroy(pData->pSpecularTexture);
            pData->pSpecularTexture = NULL;
        }

        pData->pSpecularTexture = customTexture;
        RwTextureAddRef(customTexture);
    }

    RwTexture *pSpecTexture = pData->pSpecularTexture;
    if (pSpecTexture)
    {
        RwTextureSetAddressing(pSpecTexture, rwTEXTUREADDRESSWRAP);
        RwTextureSetFilterMode(pSpecTexture, rwFILTERLINEAR);
    }
}

RwTexture *CCustomCarEnvMapPipeline::GetFxSpecTexture(RpMaterial *pMaterial)
{
    CustomSpecMapPipeMaterialData *pData = SPECMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return NULL;

    return pData->pSpecularTexture;
}

void CCustomCarEnvMapPipeline::SetFxSpecSpecularity(RpMaterial *pMaterial, float specularity)
{
    CustomSpecMapPipeMaterialData *pData = SPECMAPPIPEDATAPTR(pMaterial);
    if (pData)
        pData->fSpecularity = specularity;
}

float CCustomCarEnvMapPipeline::GetFxSpecSpecularity(RpMaterial *pMaterial)
{
    CustomSpecMapPipeMaterialData *pData = SPECMAPPIPEDATAPTR(pMaterial);
    if (!pData)
        return 0.0f;

    return pData->fSpecularity;
}

RwBool CCustomCarEnvMapPipeline::RegisterPlugin()
{
    ms_envMapPluginOffset =
        RpMaterialRegisterPlugin(sizeof(CustomEnvMapPipeMaterialData *), rwID_CUSTOMENVMAPMATPLUGIN,
                                 pluginEnvMatConstructorCB, pluginEnvMatDestructorCB, pluginEnvMatCopyConstructorCB);
    if (ms_envMapPluginOffset < 0)
        return FALSE;

    if (RpMaterialRegisterPluginStream(rwID_CUSTOMENVMAPMATPLUGIN, pluginEnvMatStreamReadCB, pluginEnvMatStreamWriteCB,
                                       pluginEnvMatStreamGetSizeCB) < 0)
    {
        ms_envMapPluginOffset = -1;
        return FALSE;
    }

    SetCustomEnvMapPipeMaterialDataDefaults(&fakeEnvMapPipeMatData);

    ms_envMapAtmPluginOffset =
        RpAtomicRegisterPlugin(sizeof(CustomEnvMapPipeAtomicData *), rwID_CUSTOMENVMAPATMPLUGIN,
                               pluginEnvAtmConstructorCB, pluginEnvAtmDestructorCB, pluginEnvAtmCopyConstructorCB);
    if (ms_envMapAtmPluginOffset < 0)
        return FALSE;

    ms_specularMapPluginOffset =
        RpMaterialRegisterPlugin(sizeof(CustomSpecMapPipeMaterialData *), rwID_CUSTOMSPECMAPMATPLUGIN,
                                 pluginSpecMatConstructorCB, pluginSpecMatDestructorCB, pluginSpecMatCopyConstructorCB);
    if (ms_specularMapPluginOffset < 0)
        return FALSE;

    if (RpMaterialRegisterPluginStream(rwID_CUSTOMSPECMAPMATPLUGIN, pluginSpecMatStreamReadCB, pluginSpecMatStreamWriteCB,
                                       pluginSpecMatStreamGetSizeCB) < 0)
    {
        ms_specularMapPluginOffset = -1;
        return FALSE;
    }

    return TRUE;
}

void CCustomCarEnvMapPipeline::SetCustomEnvMapPipeMaterialDataDefaults(CustomEnvMapPipeMaterialData *pData)
{
    pData->SetfEnvScaleX(1.0f);
    pData->SetfEnvScaleY(1.0f);
    pData->SetfEnvTransSclX(1.0f);
    pData->SetfEnvTransSclY(1.0f);
    pData->SetfShininess(1.0f);
    pData->pEnvTexture = NULL;
    pData->nCurrentRenderFrame = 0;
}

void *CCustomCarEnvMapPipeline::pluginEnvMatConstructorCB(void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    CustomEnvMapPipeMaterialData **ppData = (CustomEnvMapPipeMaterialData **)((uint8 *)object + offsetInObject);
    *ppData = &fakeEnvMapPipeMatData;
    return object;
}

void *CCustomCarEnvMapPipeline::pluginEnvMatDestructorCB(void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    CustomEnvMapPipeMaterialData **ppData = (CustomEnvMapPipeMaterialData **)((uint8 *)object + offsetInObject);
    CustomEnvMapPipeMaterialData *pData = *ppData;

    if (pData != &fakeEnvMapPipeMatData && pData)
    {
        m_gEnvMapPipeMatDataPool->Delete(pData);
        *ppData = NULL;
        return object;
    }

    return object;
}

void *CCustomCarEnvMapPipeline::pluginEnvMatCopyConstructorCB(void *dstObject, const void *srcObject,
                                                              RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    CustomEnvMapPipeMaterialData **ppSrcData = (CustomEnvMapPipeMaterialData **)((uint8 *)srcObject + offsetInObject);
    CustomEnvMapPipeMaterialData **ppDstData = (CustomEnvMapPipeMaterialData **)((uint8 *)dstObject + offsetInObject);

    CustomEnvMapPipeMaterialData *pSrcData = *ppSrcData;
    CustomEnvMapPipeMaterialData *pDstData = *ppDstData;

    if (!pSrcData)
        return dstObject;

    if (!pDstData)
    {
        // pNew only keeps pDstData separate from New()'s result
        CustomEnvMapPipeMaterialData *pNew = m_gEnvMapPipeMatDataPool->New();
        *ppDstData = pNew;
        if (!pNew)
        {
            *ppDstData = &fakeEnvMapPipeMatData;
            return dstObject;
        }
        pDstData = pNew;
    }

    // original bug: sizeInObject is the plugin's slot, a pointer, so only the data's first 4 bytes are copied
    memcpy(pDstData, pSrcData, sizeInObject);
    return dstObject;
}

void CopyCustomEnvMapPipeMaterialDataDiskToMem(CustomEnvMapPipeMaterialDiskData *pDiskData,
                                                      CustomEnvMapPipeMaterialData *pMemData)
{
    pMemData->SetfEnvScaleX(pDiskData->fEnvScaleX);
    pMemData->SetfEnvScaleY(pDiskData->fEnvScaleY);
    pMemData->SetfEnvTransSclX(pDiskData->fEnvTransSclX);
    pMemData->SetfEnvTransSclY(pDiskData->fEnvTransSclY);
    pMemData->SetfShininess(pDiskData->fShininess);
    pMemData->pEnvTexture = pDiskData->pEnvTexture;
    pMemData->nCurrentRenderFrame = 0;
}

void CopyCustomEnvMapPipeMaterialDataMemToDisk(CustomEnvMapPipeMaterialData *pMemData,
                                                      CustomEnvMapPipeMaterialDiskData *pDiskData)
{
    pDiskData->fEnvScaleX = pMemData->GetfEnvScaleX();
    pDiskData->fEnvScaleY = pMemData->GetfEnvScaleY();
    pDiskData->fEnvTransSclX = pMemData->GetfEnvTransSclX();
    pDiskData->fEnvTransSclY = pMemData->GetfEnvTransSclY();
    pDiskData->fShininess = pMemData->GetfShininess();
    pDiskData->pEnvTexture = pMemData->pEnvTexture;
}

RwStream *CCustomCarEnvMapPipeline::pluginEnvMatStreamReadCB(RwStream *stream, RwInt32 binaryLength, void *object,
                                                             RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    CustomEnvMapPipeMaterialDiskData tempDiskData;

    RwStreamRead(stream, &tempDiskData, binaryLength);

    CustomEnvMapPipeMaterialData **ppData = (CustomEnvMapPipeMaterialData **)((uint8 *)object + offsetInObject);

    CustomEnvMapPipeMaterialData tempData;
    CopyCustomEnvMapPipeMaterialDataDiskToMem(&tempDiskData, &tempData);

    if (IsCustomEnvMapPipeMaterialDataDefault(&tempData))
    {
        *ppData = &fakeEnvMapPipeMatData;
    }
    else
    {
        CustomEnvMapPipeMaterialData *pData = m_gEnvMapPipeMatDataPool->New();
        *ppData = pData;
        if (pData == NULL)
        {
            *ppData = &fakeEnvMapPipeMatData;
            return stream;
        }
        *pData = tempData;
    }

    return stream;
}

RwStream *CCustomCarEnvMapPipeline::pluginEnvMatStreamWriteCB(RwStream *stream, RwInt32 binaryLength,
                                                              const void *object, RwInt32 offsetInObject,
                                                              RwInt32 sizeInObject)
{
    CustomEnvMapPipeMaterialData **ppData = (CustomEnvMapPipeMaterialData **)((uint8 *)object + offsetInObject);
    CustomEnvMapPipeMaterialData *pData = *ppData;
    CustomEnvMapPipeMaterialDiskData diskData;

    if (pData)
    {
        CustomEnvMapPipeMaterialData tempData;
        CopyCustomEnvMapPipeMaterialDataMemToDisk(pData, &diskData);
        RwStreamWrite(stream, &diskData, binaryLength);
        return stream;
    }

    CopyCustomEnvMapPipeMaterialDataMemToDisk(pData, &diskData);
    RwStreamWrite(stream, &diskData, binaryLength);
    return stream;
}

RwInt32 CCustomCarEnvMapPipeline::pluginEnvMatStreamGetSizeCB(const void *object, RwInt32 offsetInObject,
                                                              RwInt32 sizeInObject)
{
    if (!object)
        return 0;

    return sizeof(CustomEnvMapPipeMaterialDiskData);
}

void CCustomCarEnvMapPipeline::SetCustomEnvMapPipeAtomicDataDefaults(CustomEnvMapPipeAtomicData *pData)
{
    pData->fOffsetU = 0.0f;
    pData->fPrevMapPosY = 0.0f;
    pData->fPrevMapPosX = 0.0f;
}

CustomEnvMapPipeAtomicData *CCustomCarEnvMapPipeline::AllocEnvMapPipeAtomicData(RpAtomic *pAtomic)
{
    CustomEnvMapPipeAtomicData **ppData = (CustomEnvMapPipeAtomicData **)((uint8 *)pAtomic + ms_envMapAtmPluginOffset);
    CustomEnvMapPipeAtomicData *pData = *ppData;

    if (pData == NULL)
    {
        *ppData = m_gEnvMapPipeAtmDataPool->New();
        if (*ppData == NULL)
            return NULL;
        pData = *ppData;
        SetCustomEnvMapPipeAtomicDataDefaults(pData);
    }

    return pData;
}

void *CCustomCarEnvMapPipeline::pluginEnvAtmConstructorCB(void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    CustomEnvMapPipeAtomicData **ppData = (CustomEnvMapPipeAtomicData **)((uint8 *)object + offsetInObject);
    *ppData = NULL;
    return object;
}

void *CCustomCarEnvMapPipeline::pluginEnvAtmDestructorCB(void *object, RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    CustomEnvMapPipeAtomicData **ppData = (CustomEnvMapPipeAtomicData **)((uint8 *)object + offsetInObject);
    CustomEnvMapPipeAtomicData *pData = *ppData;

    if (pData)
    {
        m_gEnvMapPipeAtmDataPool->Delete(pData);
        *ppData = NULL;
    }

    return object;
}

void *CCustomCarEnvMapPipeline::pluginEnvAtmCopyConstructorCB(void *dstObject, const void *srcObject,
                                                              RwInt32 offsetInObject, RwInt32 sizeInObject)
{
    CustomEnvMapPipeAtomicData **ppSrcData = (CustomEnvMapPipeAtomicData **)((uint8 *)srcObject + offsetInObject);
    CustomEnvMapPipeAtomicData **ppDstData = (CustomEnvMapPipeAtomicData **)((uint8 *)dstObject + offsetInObject);

    CustomEnvMapPipeAtomicData *pSrcData = *ppSrcData;
    CustomEnvMapPipeAtomicData *pDstData = *ppDstData;

    if (!pSrcData)
        return dstObject;

    if (!pDstData)
    {
        // pNew only keeps pDstData separate from New()'s result
        CustomEnvMapPipeAtomicData *pNew = m_gEnvMapPipeAtmDataPool->New();
        *ppDstData = pNew;
        if (!pNew)
            return dstObject;
        pDstData = pNew;
    }

    // original bug: sizeInObject is the plugin's slot, a pointer, so only the data's first 4 bytes are copied
    memcpy(pDstData, pSrcData, sizeInObject);
    return dstObject;
}

void *CCustomCarEnvMapPipeline::pluginSpecMatConstructorCB(void *object, int offsetInObject, int sizeInObject)
{
    CustomSpecMapPipeMaterialData **ppExtData = SPECMAPPIPEDATAPTRPTR(object);
    *ppExtData = NULL;
    return object;
}

void *CCustomCarEnvMapPipeline::pluginSpecMatDestructorCB(void *object, int offsetInObject, int sizeInObject)
{
    CustomSpecMapPipeMaterialData **ppExtData = SPECMAPPIPEDATAPTRPTR(object);
    CustomSpecMapPipeMaterialData *pExtData = *ppExtData;

    if (pExtData)
    {
        if (pExtData->pSpecularTexture)
        {
            RwTextureDestroy(pExtData->pSpecularTexture);
            pExtData->pSpecularTexture = NULL;
        }

        m_gSpecMapPipeMatDataPool->Delete(pExtData);
        *ppExtData = NULL;
    }

    return object;
}

void *CCustomCarEnvMapPipeline::pluginSpecMatCopyConstructorCB(void *dstObject, const void *srcObject,
                                                               int offsetInObject, int sizeInObject)
{
    CustomSpecMapPipeMaterialData *pSrcData = SPECMAPPIPEDATAPTR(srcObject);
    CustomSpecMapPipeMaterialData **ppDstData = SPECMAPPIPEDATAPTRPTR(dstObject);
    CustomSpecMapPipeMaterialData *pDstData = *ppDstData;

    if (pSrcData)
    {
        if (!pDstData)
        {
            pDstData = m_gSpecMapPipeMatDataPool->New();
            *ppDstData = pDstData;
            if (!pDstData)
                return dstObject;
        }

        pDstData->fSpecularity = pSrcData->fSpecularity;
        pDstData->pSpecularTexture = pSrcData->pSpecularTexture;
        if (pDstData->pSpecularTexture)
            RwTextureAddRef(pDstData->pSpecularTexture);
    }

    return dstObject;
}

// a return after the texture's block and one after the specularity's: that keeps pStream in ebx and the slot in esi,
// as the original does
RwStream *CCustomCarEnvMapPipeline::pluginSpecMatStreamReadCB(RwStream *pStream, RwInt32 len, void *pData,
                                                              RwInt32 offset, RwInt32 size)
{
    CustomSpecMapPipeMaterialData **ppExtData = SPECMAPPIPEDATAPTRPTR(pData);
    CustomSpecMapPipeMaterialData *pExtData;

    CustomSpecMapPipeMaterialDiskData diskData;
    RwStreamRead(pStream, &diskData, len);

    if (diskData.fSpecularity != 0.0f)
    {
        RwTexture *specTex = RwTextureRead(diskData.cName, NULL);
        if (specTex)
        {
            pExtData = m_gSpecMapPipeMatDataPool->New();
            *ppExtData = pExtData;
            if (pExtData)
            {
                pExtData->pSpecularTexture = specTex;
                pExtData->fSpecularity = diskData.fSpecularity;
            }
            return pStream;
        }
        return pStream;
    }

    return pStream;
}

RwStream *CCustomCarEnvMapPipeline::pluginSpecMatStreamWriteCB(RwStream *pStream, RwInt32 len, const void *pData,
                                                               RwInt32 offset, RwInt32 size)
{
    CustomSpecMapPipeMaterialData *pExtData = SPECMAPPIPEDATAPTR(pData);
    CustomSpecMapPipeMaterialDiskData diskData = {0.0f};

    if (pExtData)
    {
        diskData.fSpecularity = pExtData->fSpecularity;
        if (pExtData->pSpecularTexture)
            strncpy(diskData.cName, pExtData->pSpecularTexture->name, sizeof(diskData.cName));
    }

    RwStreamWrite(pStream, &diskData, len);

    return pStream;
}

RwInt32 CCustomCarEnvMapPipeline::pluginSpecMatStreamGetSizeCB(const void *pData, RwInt32 offset, RwInt32 size)
{
    // unused
    CustomSpecMapPipeMaterialData *pExtData = SPECMAPPIPEDATAPTR(pData);

    if (ms_specularMapPluginOffset != -1)
        return sizeof(CustomSpecMapPipeMaterialDiskData);
    else
        return -1;
}
