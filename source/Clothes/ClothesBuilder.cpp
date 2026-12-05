#include "ClothesBuilder.h"
#include "clothes.h"
#include "../Core/Directory.h"
#include "../Core/KeyGen.h"
#include "../ModelInfo/ClumpModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Renderer/Streaming.h"
#include "../RwStuff/TxdStore.h"
#include "../RwStuff/handy.h"
#include "../RwStuff/NodeNamePlugin.h"
#include "../Core/ModelIds.h"
#include <rpskin.h>
#include <string.h>

typedef struct
{
    uint8 b0;
    uint8 b1;
    uint8 b2;
    uint8 b3;
} BoneIndices;

const char *torsoDffName = "torso";
const char *headDffName = "head";
const char *handsDffName = "hands";
const char *legsDffName = "legs";
const char *feetDffName = "feet";
const char *torsoTxdName = "player_torso";
const char *legsTxdName = "player_legs";
const char *faceTxdName = "player_face";
const char *feetTxdName = "player_feet";
const char *torsoTex = "torso";
const char *legsTex = "legs";
const char *faceTex = "face";
const char *clothesTextureNames[CLOTHES_MAX_MODELS] = {"torso",    "head",  "torso",   "legs", "feet",
                                       "necklace", "watch", "glasses", "hat",  "extra1"};

static CDirectory gPlayerImageDir;
static char directoryBuffer[PLAYER_IMG_MAX_ENTRIES * sizeof(CDirectory::DirectoryInfo)];

int16 gBoneIndices[CLOTHES_MAX_MODELS][CLOTHES_MAX_BONES];

// streams a clothes txd into a special slot, or -1 for no key
static int32 LoadClothesTxd(uint32 key)
{
    int32 txd = CClothesBuilder::RequestTexture(key);
    if (txd == -1)
        return -1;
    // at init the request list is long and one pass can stop before this txd
    for (int32 i = 0; i < 16 && !CStreaming::HasModelLoaded(txd + RESOURCE_ID_TXD); i++)
        CStreaming::LoadAllRequestedModels(false);
    return CStreaming::HasModelLoaded(txd + RESOURCE_ID_TXD) ? txd : -1;
}

// a copy of the txd's named texture (or its first), the txd then dropped
static RwTexture *CopyClothesTexture(int32 txd, const char *pName)
{
    if (txd == -1)
        return NULL;
    RwTexDictionary *pTxd = CTxdStore::GetTxd(txd);
    RwTexture *pSrc = pName ? RwTexDictionaryFindNamedTexture(pTxd, pName) : NULL;
    if (pSrc == NULL)
        pSrc = GetFirstTexture(pTxd);
    RwTexture *pTexture = pSrc ? CClothesBuilder::CopyTexture(pSrc) : NULL;
    CStreaming::RemoveModel(txd + RESOURCE_ID_TXD);
    return pTexture;
}

// the clothes txd's texture drawn over the body texture
static void PutOnClothes(RwTexture *pDest, uint32 key)
{
    int32 txd = LoadClothesTxd(key);
    if (txd == -1)
        return;
    RwTexture *pTexture = GetFirstTexture(CTxdStore::GetTxd(txd));
    if (pTexture)
        CClothesBuilder::PlaceTextureOnTopOfTexture(pDest, pTexture);
    CStreaming::RemoveModel(txd + RESOURCE_ID_TXD);
}

static void AddClothesTexture(RwTexDictionary *pTargetTxd, RwTexture *pTexture, int32 model)
{
    if (pTexture == NULL)
        return;
    RwTextureSetName(pTexture, clothesTextureNames[model]);
    RwTexDictionaryAddTexture(pTargetTxd, pTexture);
}

// normal body textures only: no fat/muscle blending, no tattoos
void CClothesBuilder::ConstructTextures(RwTexDictionary *pTargetTxd, uint32 *pTextureKeys)
{
    RwTexture *pTexture;

    pTexture = CopyClothesTexture(LoadClothesTxd(CKeyGen::GetUppercaseKey(torsoTxdName)), torsoTex);
    if (pTexture)
        PutOnClothes(pTexture, pTextureKeys[CLOTHES_TEX_SHIRT]);
    AddClothesTexture(pTargetTxd, pTexture, CLOTHES_SHIRT);

    pTexture = CopyClothesTexture(LoadClothesTxd(CKeyGen::GetUppercaseKey(legsTxdName)), legsTex);
    if (pTexture)
        PutOnClothes(pTexture, pTextureKeys[CLOTHES_TEX_TROUSERS]);
    AddClothesTexture(pTargetTxd, pTexture, CLOTHES_TROUSERS);

    uint32 key = pTextureKeys[CLOTHES_TEX_HEAD] ? pTextureKeys[CLOTHES_TEX_HEAD] : CKeyGen::GetUppercaseKey(faceTxdName);
    AddClothesTexture(pTargetTxd, CopyClothesTexture(LoadClothesTxd(key), faceTex), CLOTHES_HEAD);

    key = pTextureKeys[CLOTHES_TEX_SHOES] ? pTextureKeys[CLOTHES_TEX_SHOES] : CKeyGen::GetUppercaseKey(feetTxdName);
    AddClothesTexture(pTargetTxd, CopyClothesTexture(LoadClothesTxd(key), NULL), CLOTHES_SHOES);

    for (int32 model = CLOTHES_NECKLACE; model < CLOTHES_MAX_MODELS; model++)
    {
        key = pTextureKeys[CClothes::GetDependentTexture(model)];
        AddClothesTexture(pTargetTxd, CopyClothesTexture(LoadClothesTxd(key), NULL), model);
    }
}

void CClothesBuilder::LoadCdDirectory()
{
    gPlayerImageDir.Init(PLAYER_IMG_MAX_ENTRIES, directoryBuffer);
    gPlayerImageDir.ReadDirFile("MODELS\\PLAYER.IMG");
}

void CClothesBuilder::RequestGeometry(int32 index, uint32 key)
{
    uint32 posn, size;
    CClumpModelInfo *pModelInfo = (CClumpModelInfo *)CModelInfo::GetModelInfo(index);

    pModelInfo->SetHasComplexHierarchy(true);
    key = CKeyGen::AppendStringToKey(key, ".DFF");
    gPlayerImageDir.FindItem(key, posn, size);
    CStreaming::RequestFile(index, posn, size, CClothes::ms_clothesImageId,
                            STRFLAG_DONTDELETE | STRFLAG_PRIORITY_LOAD);
}

// requests a clothes texture into the next of the four special txd slots
int32 CClothesBuilder::RequestTexture(uint32 key)
{
    static int32 n;
    uint32 posn, size;
    int32 txd = CTxdStore::GetSpecialTxdSlot(n);

    if (key == 0)
        return -1;

    n++;
    if (n > 3)
        n = 0;

    uint32 fullKey = CKeyGen::AppendStringToKey(key, ".TXD");
    gPlayerImageDir.FindItem(fullKey, posn, size);
    CStreaming::RequestFile(txd + RESOURCE_ID_TXD, posn, size, CClothes::ms_clothesImageId,
                            STRFLAG_DONTDELETE | STRFLAG_PRIORITY_LOAD);
    return txd;
}

static RwTexture *RemoveTexturesCB(RwTexture *pTexture, void *data)
{
    RwTexDictionaryRemoveTexture(pTexture);
    RwTextureDestroy(pTexture);
    return pTexture;
}

void CClothesBuilder::PreprocessClothesDesc(CPedClothesDesc &clothesDesc)
{
    int32 i, k, j;
    uint32 ignoreList[CLOTHES_IGNORE_LIST_SIZE];
    bool ignoreListState[CLOTHES_IGNORE_LIST_SIZE];
    uint32 key;
    uint32 replace;
    uint32 tex;
    int32 comp;

    for (i = 0; i < CLOTHES_IGNORE_LIST_SIZE; i++)
        ignoreList[i] = CLOTHES_IGNORE_NONE;

    i = 0;
    while (i < CClothes::ms_numRuleTags)
    {
        int32 rule = CClothes::ms_clothesRules[i++];
        comp = -1;

        switch (rule)
        {
        case IGNORE_ADD:
            for (j = 0; j < CLOTHES_IGNORE_LIST_SIZE; j++)
            {
                if (ignoreList[j] == CLOTHES_IGNORE_NONE)
                {
                    ignoreList[j] = CClothes::ms_clothesRules[i++];
                    ignoreListState[j] = true;
                    break;
                }
            }
            break;

        case IGNORE_REMOVE:
            key = CClothes::ms_clothesRules[i++];
            for (j = 0; j < CLOTHES_IGNORE_LIST_SIZE; j++)
            {
                if (ignoreList[j] == key)
                {
                    ignoreList[j] = CLOTHES_IGNORE_NONE;
                    ignoreListState[j] = true;
                    break;
                }
            }
            break;

        case EXCLUSIVE_ADD:
            for (j = 0; j < CLOTHES_IGNORE_LIST_SIZE; j++)
            {
                if (ignoreList[j] == CLOTHES_IGNORE_NONE)
                {
                    ignoreList[j] = CClothes::ms_clothesRules[i++];
                    ignoreListState[j] = false;
                    break;
                }
            }
            break;

        case EXCLUSIVE_REMOVE:
            key = CClothes::ms_clothesRules[i++];
            for (j = 0; j < CLOTHES_IGNORE_LIST_SIZE; j++)
            {
                if (ignoreList[j] == key)
                {
                    ignoreList[j] = CLOTHES_IGNORE_NONE;
                    ignoreListState[j] = false;
                    break;
                }
            }
            break;

        case CUTSCENE_REPLACE:
            // cutscene models only
            i += 2;
            continue;

        case CLOTHES_REPLACE:
            key = CClothes::ms_clothesRules[i++];
            comp = CClothes::ms_clothesRules[i++];
            replace = CClothes::ms_clothesRules[i++];
            tex = CClothes::ms_clothesRules[i++];
            break;

        case CLOTHES_TEXTURE:
            key = CClothes::ms_clothesRules[i++];
            tex = CClothes::ms_clothesRules[i++];
            break;

        case HIDE_CLOTHES:
            key = CClothes::ms_clothesRules[i++];
            comp = CClothes::ms_clothesRules[i++];
            break;
        }

        for (k = 0; k < CLOTHES_MAX_MODELS; k++)
        {
            int32 compToChange = k;
            if (comp != -1)
                compToChange = comp;

            for (j = 0; j < CLOTHES_IGNORE_LIST_SIZE; j++)
            {
                if (ignoreList[j] != CLOTHES_IGNORE_NONE &&
                    (clothesDesc.GetModel(compToChange) == ignoreList[j]) == ignoreListState[j])
                {
                    break;
                }
            }
            if (j != CLOTHES_IGNORE_LIST_SIZE)
                continue;

            switch (rule)
            {
            case CLOTHES_REPLACE:
                if (clothesDesc.GetModel(k) == key)
                {
                    if (comp != CLOTHES_HANDS)
                    {
                        if (tex == 0)
                            tex = clothesDesc.GetTexture(CClothes::GetDependentTexture(comp));
                        if (replace == 0)
                            replace = clothesDesc.GetModel(comp);
                        clothesDesc.SetTextureAndModel(tex, replace, CClothes::GetDependentTexture(comp));
                    }
                    else
                        clothesDesc.SetModel(replace, CLOTHES_HANDS);
                }
                break;
            case CLOTHES_TEXTURE:
                if (clothesDesc.GetModel(k) == key)
                    clothesDesc.SetTextureAndModel(tex, key, CClothes::GetDependentTexture(k));
                break;
            case HIDE_CLOTHES:
                if (clothesDesc.GetModel(k) == key)
                    clothesDesc.SetModel((uint32)0, comp);
                break;
            }
        }
    }
}

RpClump *CClothesBuilder::CreateSkinnedClump(RpClump *pBones, RwTexDictionary *pTxd, CPedClothesDesc &clothesDesc)
{
    RpMaterial *materialArray[CLOTHES_MAX_MODELS];
    RpGeometry *geomArray[CLOTHES_MAX_MODELS];
    CPedClothesDesc clothesDescCopy;

    LoadCdDirectory();

    if (clothesDesc.GetModel(CLOTHES_SHIRT) == 0)
        clothesDesc.SetModel(torsoDffName, CLOTHES_SHIRT);
    if (clothesDesc.GetModel(CLOTHES_HEAD) == 0)
        clothesDesc.SetModel(headDffName, CLOTHES_HEAD);
    if (clothesDesc.GetModel(CLOTHES_HANDS) == 0)
        clothesDesc.SetModel(handsDffName, CLOTHES_HANDS);
    if (clothesDesc.GetModel(CLOTHES_TROUSERS) == 0)
        clothesDesc.SetModel(legsDffName, CLOTHES_TROUSERS);
    if (clothesDesc.GetModel(CLOTHES_SHOES) == 0)
        clothesDesc.SetModel(feetDffName, CLOTHES_SHOES);

    clothesDescCopy = clothesDesc;
    PreprocessClothesDesc(clothesDescCopy);
    RwTexDictionaryForAllTextures(pTxd, RemoveTexturesCB, NULL);
    ConstructTextures(pTxd, clothesDescCopy.GetTextureKeyArray());

    for (int32 i = 0; i < CLOTHES_MAX_MODELS; i++)
    {
        RwTexture *pTexture = RwTexDictionaryFindNamedTexture(pTxd, clothesTextureNames[i]);
        if (pTexture)
        {
            RwRGBA white = {255, 255, 255, 255};
            materialArray[i] = RpMaterialCreate();
            RpMaterialSetColor(materialArray[i], &white);
            RpMaterialSetTexture(materialArray[i], pTexture);
        }
        else
            materialArray[i] = NULL;
    }

    ConstructGeometryArray(geomArray, clothesDescCopy.GetModelKeyArray());

    RpAtomic *pBoneAtomic = GETATOMICFROMCLUMP(pBones);
    RpGeometry *pBoneGeometry = RpAtomicGetGeometry(pBoneAtomic);
    RpSkin *pBoneSkin = RpSkinGeometryGetSkin(pBoneGeometry);
    RpHAnimHierarchy *pBoneHier = RpSkinAtomicGetHAnimHierarchy(pBoneAtomic);

    RpGeometry *pGeometry;
    RwMatrixWeights *pWeights;
    uint32 *pIndices;
    ConstructGeometryAndSkinArrays(pBoneHier, &pGeometry, &pWeights, &pIndices, CLOTHES_MAX_MODELS, geomArray,
                                   materialArray);

    int32 numVerts = pGeometry->numVertices;
    int32 numBones = RpSkinGetNumBones(pBoneSkin);
    RpSkin *pSkin =
        RpSkinCreate(numVerts, numBones, pWeights, pIndices, (RwMatrix *)RpSkinGetSkinToBoneMatrices(pBoneSkin));
    RpSkinGeometrySetSkin(pGeometry, pSkin);
    DestroySkinArrays(pWeights, pIndices);

    RpHAnimHierarchy *pHier = RpHAnimHierarchyCreateFromHierarchy(pBoneHier, (RpHAnimHierarchyFlag)pBoneHier->flags,
                                                                  pBoneHier->currentAnim->maxInterpKeyFrameSize);
    RwFrame *pFrame = RwFrameCreate();
    RpHAnimFrameSetHierarchy(pFrame, pHier);

    RpAtomic *pAtomic = RpAtomicCreate();
    RpAtomicSetGeometry(pAtomic, pGeometry, 0);
    RpSkinAtomicSetHAnimHierarchy(pAtomic, pHier);
    RpAtomicSetFrame(pAtomic, pFrame);
    RpSkinAtomicSetType(pAtomic, rpSKINTYPEGENERIC);

    RwFrame *pParentFrame = RwFrameCreate();
    RwFrameAddChild(pParentFrame, pFrame);

    RpClump *pClump = RpClumpCreate();
    RpClumpSetFrame(pClump, pParentFrame);
    RpClumpAddAtomic(pClump, pAtomic);
    RpGeometryDestroy(pGeometry);

    uint32 geomFlags = RpGeometryGetFlags(pGeometry);
    RpGeometrySetFlags(pGeometry, geomFlags | rpGEOMETRYPOSITIONS);

    RwTexDictionarySetCurrent(pTxd);

    for (int32 i = 0; i < CLOTHES_MAX_MODELS; i++)
    {
        if (geomArray[i])
            RpGeometryDestroy(geomArray[i]);
        if (materialArray[i])
            RpMaterialDestroy(materialArray[i]);
    }
    return pClump;
}

static RpAtomic *FindAtomicFromNameCB(RpAtomic *pAtomic, void *pData)
{
    RwFrame *pFrame = RpAtomicGetFrame(pAtomic);
    if (!_stricmp(((RwObjectNameAssoc *)pData)->pName, GetFrameNodeName(pFrame)))
    {
        ((RwObjectNameAssoc *)pData)->pObject = (RwObject *)pAtomic;
        return NULL;
    }
    return pAtomic;
}

static RpAtomic *GetAtomicWithName(RpClump *pClump, const char *pName)
{
    RwObjectNameAssoc nameAssoc;
    nameAssoc.pObject = NULL;
    nameAssoc.pName = pName;
    RpClumpForAllAtomics(pClump, FindAtomicFromNameCB, &nameAssoc);
    return (RpAtomic *)nameAssoc.pObject;
}

void CClothesBuilder::StoreBoneArray(RpClump *pClump, int32 num)
{
    RpAtomic *pAtomic = GetAtomicWithName(pClump, "normal");
    RpHAnimHierarchy *pHier = RpSkinAtomicGetHAnimHierarchy(pAtomic);
    int32 i;

    for (i = 0; i < pHier->numNodes; i++)
    {
        uint32 boneId = pHier->pNodeInfo[i].nodeID;
        gBoneIndices[num][i] = boneId;
    }
    if (i < CLOTHES_MAX_BONES)
        gBoneIndices[num][i] = -1;
}

// the parts' "normal" geometry, kept past the part's model
void CClothesBuilder::ConstructGeometryArray(RpGeometry **ppGeometry, uint32 *pModelKeys)
{
    for (int32 i = 0; i < CLOTHES_MAX_MODELS; i++)
    {
        ppGeometry[i] = NULL;
        if (pModelKeys[i] == 0)
            continue;
        RequestGeometry(i + MODEL_CLOTHES01, pModelKeys[i]);
        for (int32 j = 0; j < 16 && !CStreaming::HasModelLoaded(i + MODEL_CLOTHES01); j++)
            CStreaming::LoadAllRequestedModels(false);
        CClumpModelInfo *pModelInfo = (CClumpModelInfo *)CModelInfo::GetModelInfo(i + MODEL_CLOTHES01);
        RpAtomic *pAtomic = pModelInfo->GetClump() ? GetAtomicWithName(pModelInfo->GetClump(), "normal") : NULL;
        if (pAtomic)
        {
            ppGeometry[i] = RpAtomicGetGeometry(pAtomic);
            _rpGeometryAddRef(ppGeometry[i]);
            StoreBoneArray(pModelInfo->GetClump(), i);
        }
        CStreaming::RemoveModel(i + MODEL_CLOTHES01);
    }
}

void CClothesBuilder::ConstructGeometryAndSkinArrays(RpHAnimHierarchy *pBoneHier, RpGeometry **ppGeometry,
                                                     RwMatrixWeights **ppWeights, uint32 **ppIndices, uint32 numModels,
                                                     RpGeometry **pGeometrys, RpMaterial **pMaterials)
{
    int32 vertOffset = 0;
    int32 numVerts = 0;
    int32 numTris = 0;
    int32 i, j;
    uint8 conversionTable[CLOTHES_MAX_BONES];

    for (i = 0; i < numModels; i++)
    {
        if (pGeometrys[i] == NULL)
            continue;

        RpGeometry *pSrcGeometry = pGeometrys[i];

        numVerts += pSrcGeometry->numVertices;
        numTris += pSrcGeometry->numTriangles;
    }

    *ppGeometry = RpGeometryCreate(numVerts, numTris,
                                   rpGEOMETRYTRISTRIP | rpGEOMETRYTEXTURED | rpGEOMETRYNORMALS | rpGEOMETRYLIGHT);
    RpGeometry *pGeometry = *ppGeometry;
    RpMorphTarget *pMorphTarget = RpGeometryGetMorphTarget(pGeometry, 0);
    RwV3d *pVerts = RpMorphTargetGetVertices(pMorphTarget);
    RwV3d *pNormals = pMorphTarget->normals;
    RwTexCoords *pTexCoords = RpGeometryGetVertexTexCoords(pGeometry, rwTEXTURECOORDINATEINDEX0);
    RpTriangle *pTri = RpGeometryGetTriangles(pGeometry);

    for (i = 0; i < numModels; i++)
    {
        if (pGeometrys[i] == NULL)
            continue;

        RpGeometry *pSrcGeometry = pGeometrys[i];
        int32 numSrcTris = pSrcGeometry->numTriangles;
        int32 numSrcVerts = pSrcGeometry->numVertices;
        RpMorphTarget *pSrcMorphTarget = RpGeometryGetMorphTarget(pSrcGeometry, 0);

        for (j = 0; j < numSrcVerts; j++)
        {
            *pVerts = RpMorphTargetGetVertices(pSrcMorphTarget)[j];
            *pNormals = pSrcMorphTarget->normals[j];
            *pTexCoords = RpGeometryGetVertexTexCoords(pSrcGeometry, rwTEXTURECOORDINATEINDEX0)[j];
            pVerts++;
            pNormals++;
            pTexCoords++;
        }

        RpTriangle *pSrcTri = RpGeometryGetTriangles(pSrcGeometry);
        for (j = 0; j < numSrcTris; j++)
        {
            RpGeometryTriangleSetVertexIndices(pGeometry, pTri, pSrcTri->vertIndex[0] + vertOffset,
                                               pSrcTri->vertIndex[1] + vertOffset, pSrcTri->vertIndex[2] + vertOffset);
            RpGeometryTriangleSetMaterial(pGeometry, pTri, pMaterials[i]);
            pTri++;
            pSrcTri++;
        }
        vertOffset += numSrcVerts;
    }

    RwSphere boundingSphere;
    RpMorphTargetCalcBoundingSphere(pMorphTarget, &boundingSphere);
    RpMorphTargetSetBoundingSphere(pMorphTarget, &boundingSphere);
    RpGeometryUnlock(pGeometry);

    *ppWeights = new RwMatrixWeights[numVerts];
    *ppIndices = new uint32[numVerts];

    BoneIndices *pIndices = (BoneIndices *)*ppIndices;
    RwMatrixWeights *pWeights = *ppWeights;
    for (i = 0; i < numModels; i++)
    {
        if (pGeometrys[i] == NULL)
            continue;

        RpGeometry *pSrcGeometry = pGeometrys[i];
        RpSkin *pSrcSkin = RpSkinGeometryGetSkin(pSrcGeometry);
        int32 numSrcVerts = pSrcGeometry->numVertices;

        BuildBoneIndexConversionTable(conversionTable, pBoneHier, i);
        for (j = 0; j < numSrcVerts; j++)
        {
            BoneIndices *pSrc = (BoneIndices *)&RpSkinGetVertexBoneIndices(pSrcSkin)[j];
            pIndices->b0 = conversionTable[pSrc->b0];
            pIndices->b1 = conversionTable[pSrc->b1];
            pIndices->b2 = conversionTable[pSrc->b2];
            pIndices->b3 = conversionTable[pSrc->b3];
            *pWeights = *(RpSkinGetVertexBoneWeights(pSrcSkin) + j);
            pIndices++;
            pWeights++;
        }
    }
}

void CClothesBuilder::DestroySkinArrays(RwMatrixWeights *pWeights, uint32 *pBones)
{
    delete[] pWeights;
    delete[] pBones;
}

void CClothesBuilder::BuildBoneIndexConversionTable(uint8 *pTable, RpHAnimHierarchy *pSkinHier, int32 index)
{
    for (int32 i = 0; i < CLOTHES_MAX_BONES; i++)
    {
        uint32 boneId = gBoneIndices[index][i];
        if (boneId == -1)
            break;
        uint8 index = RpHAnimIDGetIndex(pSkinHier, boneId);
        if (index == 0xff)
            index = 0;
        pTable[i] = index;
    }
}

RwTexture *CClothesBuilder::CopyTexture(RwTexture *pSrc)
{
    RwRaster *pSrcRaster = RwTextureGetRaster(pSrc);
    uint32 format = pSrcRaster->cFormat & ~((rwRASTERFORMATAUTOMIPMAP | rwRASTERFORMATMIPMAP) >> 8);

    RwRaster *pDestRaster = RwRasterCreate(RwRasterGetWidth(pSrcRaster), RwRasterGetHeight(pSrcRaster),
                                           pSrcRaster->depth, (format << 8) | rwRASTERTYPETEXTURE);

    uint8 *pSrcPixels = RwRasterLock(pSrcRaster, 0, rwRASTERLOCKREAD);
    uint8 *pDestPixels = RwRasterLock(pDestRaster, 0, rwRASTERLOCKWRITE);
    memcpy(pDestPixels, pSrcPixels, RwRasterGetHeight(pSrcRaster) * RwRasterGetStride(pSrcRaster));
    RwRasterUnlock(pSrcRaster);
    RwRasterUnlock(pDestRaster);

    RwTexture *pDestTexture = RwTextureCreate(pDestRaster);
    RwTextureSetFilterMode(pDestTexture, rwFILTERLINEAR);
    return pDestTexture;
}

void CClothesBuilder::PlaceTextureOnTopOfTexture(RwTexture *pDest, RwTexture *pSrc)
{
    RwRaster *pSrcRaster = RwTextureGetRaster(pSrc);
    RwRaster *pDestRaster = RwTextureGetRaster(pDest);
    int32 i;

    uint32 *pSrcPixels = (uint32 *)RwRasterLock(pSrcRaster, 0, rwRASTERLOCKREADWRITE);
    uint32 *pDestPixels = (uint32 *)RwRasterLock(pDestRaster, 0, rwRASTERLOCKREADWRITE);

    for (i = 0; i < RwRasterGetWidth(pSrcRaster) * RwRasterGetHeight(pSrcRaster); i++)
    {
        if (*pSrcPixels & 0xff000000)
            *pDestPixels = *pSrcPixels;
        pSrcPixels++;
        pDestPixels++;
    }

    RwRasterUnlock(pSrcRaster);
    RwRasterUnlock(pDestRaster);
}
