#pragma once

#include <rwcore.h>
#include <rpworld.h>
#include <rphanim.h>
#include <rpskin.h>

#include "../Core/dma.h"

class CPedClothesDesc;

// the player's clothes archive (MODELS\PLAYER.IMG): the directory entries LoadCdDirectory makes room for
#define PLAYER_IMG_MAX_ENTRIES 550  // real name unknown
// a clothes model's bones (gBoneIndices' rows, -1 after the last)
#define CLOTHES_MAX_BONES 64  // real name unknown
// PreprocessClothesDesc's ignore list, and its empty entry
#define CLOTHES_IGNORE_LIST_SIZE 8  // real name unknown
#define CLOTHES_IGNORE_NONE 0xffffffff  // real name unknown

// builds the player's skinned clump from player.img parts, once at startup
class CClothesBuilder
{
public:
    static void LoadCdDirectory();
    static void RequestGeometry(int32 index, uint32 key);
    // a clothes texture into the next special txd slot
    static int32 RequestTexture(uint32 key);
    static void PreprocessClothesDesc(CPedClothesDesc &clothesDesc);
    static void StoreBoneArray(RpClump *pClump, int32 num);
    static void ConstructGeometryArray(RpGeometry **ppGeometry, uint32 *pModelKeys);
    static void ConstructGeometryAndSkinArrays(RpHAnimHierarchy *pBoneHier, RpGeometry **ppGeometry,
                                               RwMatrixWeights **ppWeights, uint32 **ppIndices, uint32 numModels,
                                               RpGeometry **pGeometrys, RpMaterial **pMaterials);
    static void DestroySkinArrays(RwMatrixWeights *pWeights, uint32 *pBones);
    static void BuildBoneIndexConversionTable(uint8 *pTable, RpHAnimHierarchy *pSkinHier, int32 index);
    static RwTexture *CopyTexture(RwTexture *pSrc);
    static void PlaceTextureOnTopOfTexture(RwTexture *pDest, RwTexture *pSrc);
    static void ConstructTextures(RwTexDictionary *pTargetTxd, uint32 *pTextureKeys);
    static RpClump *CreateSkinnedClump(RpClump *pBones, RwTexDictionary *pTxd, CPedClothesDesc &clothesDesc);
};
