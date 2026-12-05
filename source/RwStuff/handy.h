#pragma once

#include <rwcore.h>
#include <rpworld.h>
#include <rphanim.h>
#include <rpskin.h>

#include "../Core/dma.h"

// Partial: declarations are added as units need them
void CreateDebugFont();
void DestroyDebugFont();
void FlushObrsPrintfs();
void DefinedState();
void DefinedState2d();
RpAtomic *GetFirstAtomic(RpClump *pClump);
RpAtomic *Get2DEffectAtomic(RpClump *pClump);
RwObject *GetFirstObject(RwFrame *pFrame);
RwFrame *GetFirstChild(RwFrame *pFrame);
RwTexture *GetFirstTexture(RwTexDictionary *pTxd);
RpHAnimHierarchy *GetAnimHierarchyFromSkinClump(RpClump *pClump);
RpHAnimHierarchy *GetAnimHierarchyFromFrame(RwFrame *pFrame);
RpHAnimHierarchy *GetAnimHierarchyFromClump(RpClump *pClump);
RpAtomic *AtomicRemoveAnimFromSkinCB(RpAtomic *pAtomic, void *data);
bool SetFilterModeOnAtomicsTextures(RpAtomic *pAtomic, RwTextureFilterMode filterMode);
bool8 RpGeometryReplaceOldMaterialWithNewMaterial(RpGeometry *pGeometry, RpMaterial *pOldMaterial,
                                                  RpMaterial *pNewMaterial);
RwTexture *RwTexDictionaryFindHashNamedTexture(RwTexDictionary *pTxd, uint32 hashKey);
RpClump *RpClumpGetBoundingSphere(RpClump *pClump, RwSphere *pSphere, bool bUseLTM);

RwBool RwIm2DRenderPrimitive_BUGFIX(RwPrimitiveType primType, RwIm2DVertex *vertices, RwInt32 numVertices);
RwBool RwIm2DRenderIndexedPrimitive_BUGFIX(RwPrimitiveType primType, RwIm2DVertex *vertices, RwInt32 numVertices,
                                           RwImVertexIndex *indices, RwInt32 numIndices);
RwBool RwIm2DRenderLine_BUGFIX(RwIm2DVertex *vertices, RwInt32 numVertices, RwInt32 vert1, RwInt32 vert2);
void SkinGetBonePositionsToTable(RpClump *pClump, RwV3d *pBoneTable);

inline void DESTROYATOMIC(RpAtomic *pAtomic)
{
    if (pAtomic)
    {
        RwFrame *pFrame = RpAtomicGetFrame(pAtomic);
        if (pFrame)
        {
            RpAtomicSetFrame(pAtomic, NULL);
            RwFrameDestroy(pFrame);
        }
        RpAtomicDestroy(pAtomic);
    }
}

inline RpAtomic *GETATOMICFROMCLUMP(RpClump *pClump)
{
    return GetFirstAtomic(pClump);
}

inline RpHAnimHierarchy *GETANIMHIERARCHYFROMCLUMP(RpClump *pClump)
{
    return GetAnimHierarchyFromClump(pClump);
}

inline RpSkin *GETSKINFROMATOMIC(RpAtomic *pAtomic)
{
    return RpSkinGeometryGetSkin(RpAtomicGetGeometry(pAtomic));
}

inline RpHAnimHierarchy *GETANIMHIERARCHYFROMATOMIC(RpAtomic *pAtomic)
{
    return RpSkinAtomicGetHAnimHierarchy(pAtomic);
}

inline RpHAnimHierarchy *GETANIMHIERARCHYFROMSKINCLUMP(RpClump *pClump)
{
    return GetAnimHierarchyFromSkinClump(pClump);
}

inline bool IsClumpSkinned(RpClump *pClump)
{
    RpAtomic *pAtomic = GetFirstAtomic(pClump);
    if (pAtomic)
    {
        RpSkin *pSkin = RpSkinGeometryGetSkin(RpAtomicGetGeometry(pAtomic));
        return pSkin != NULL;
    }
    return false;
}
