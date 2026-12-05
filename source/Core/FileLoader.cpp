#include "FileLoader.h"
unsigned int NetGetStreamingBudget(); // sa-mp (netutil.cpp)
#include "FileMgr.h"
#include "KeyGen.h"
#include "ModelIndices.h"
#include "../Buildings/Building.h"
#include "../Collision/ColModel.h"
#include "../Collision/ColStore.h"
#include "../Collision/CollisionPlugin.h"
#include "../ModelInfo/AtomicModelInfo.h"
#include "../ModelInfo/ClumpModelInfo.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Collision/ColTriangle.h"
#include "../Maths/Quaternion.h"
#include "../Objects/DummyObject.h"
#include "../Objects/Object.h"
#include "../Renderer/glass.h"
#include "../RwStuff/ClumpLoad.h"
#include "../RwStuff/MemoryMgr.h"
#include "../RwStuff/VisibilityPlugins.h"
#include <stdio.h>
#include <string.h>
// the original's file works out Camera.h and handlingMgr.h's constants at startup (84dcf0-84dd90, #383)
#include "../Vehicles/handlingMgr.h"

#include "../win/osw.h"
#include "../RwStuff/NodeNamePlugin.h"
#include "Debug.h"
#include "Entity.h"
#include "Game.h"
#include "TimeCycle.h"
#include "Directory.h"
#include "World.h"
#include "zones.h"
#include "../Animation/AnimManager.h"
#include "../Audio/AEPedSpeechAudioEntity.h"
#include "../Audio/audiozones.h"
#include "../Buildings/IplStore.h"
#include "../Collision/ColAccel.h"
#include "../Collision/TempColModels.h"
#include "../Control/entryexits.h"
#include "../Control/garages.h"
#include "../Control/pathfind.h"
#include "../Control/pickups.h"
#include "../Scripts/ScriptState.h"
#include "../Effects/fxManager.h"
#include "../FrontEnd/loadingscreen.h"
#include "../ModelInfo/TimeModelInfo.h"
#include "../ModelInfo/PedModelInfo.h"
#include "../ModelInfo/WeaponModelInfo.h"
#include "../Objects/ObjectData.h"
#include "../Peds/PedType.h"
#include "../Peds/PopCycle.h"
#include "../Pipes/CarFXRenderer.h"
#include "../Peds/population.h"
#include "../Renderer/2DEffect.h"
#include "../Renderer/occlusion.h"
#include "../Renderer/Streaming.h"
#include "../Renderer/zonecull.h"
#include "../RwStuff/TxdStore.h"
#include "../Vehicles/train.h"
#include <new>
#include "../RwStuff/TxdLoad.h"
#include "../IOP/cdstream/CdStream.h"
#include "Main.h"

typedef struct
{
    char tag[4];
    int32 size;
} ColTag;

char CFileLoader::ms_line[FILELOADER_LINE_LEN];

static int32 gpRelatedModelInfoIndex;

// CompressTranslationVector is an inline in CompressedFloat.h, as Android's: LoadCollisionModel has it inlined, and its
// out-of-line copy (536e90), which CAutomobile::UpdateMovingCollision calls, sits just before this file's functions

char *CFileLoader::LoadLine(s_native fid)
{
    int32 linePosn;
    char *pLineStart = ms_line;

    if (!CFileMgr::ReadLine(fid, ms_line, FILELOADER_LINE_LEN))
        return NULL;

    for (linePosn = 0; ms_line[linePosn] != '\0'; linePosn++)
    {
        if ((unsigned char)ms_line[linePosn] < ' ' || ms_line[linePosn] == ',')
            ms_line[linePosn] = ' ';
    }

    while ((unsigned char)*pLineStart <= ' ' && *pLineStart != '\0')
        pLineStart++;

    return pLineStart;
}

char *CFileLoader::LoadLine(uint8 **ppData, int32 &size)
{
    char *pLineStart = (char *)PC_Scratch;
    uint8 *pData = *ppData;

    if (size <= 0 || *pData == '\0')
        return NULL;

    while (size > 0 && *pData != '\n' && *pData != '\0')
    {
        if (*pData < ' ' || *pData == ',')
            *pLineStart = ' ';
        else
            *pLineStart = *pData;
        pLineStart++;
        pData++;
        size--;
    }
    pData++;
    *ppData = pData;
    *pLineStart = '\0';

    pLineStart = (char *)PC_Scratch;
    while ((unsigned char)*pLineStart <= ' ' && *pLineStart != '\0')
        pLineStart++;

    return pLineStart;
}

RpClump *CFileLoader::LoadAtomicFile2Return(const char *pFilename)
{
    RwStream *pStream;
    RpClump *pClump = NULL;

    pStream = RwStreamOpen(rwSTREAMFILENAME, rwSTREAMREAD, pFilename);

    if (RwStreamFindChunk(pStream, rwID_CLUMP, NULL, NULL))
        pClump = RpClumpStreamRead(pStream);

    RwStreamClose(pStream, NULL);

    return pClump;
}

void GetNameAndDamage(const char *pName, char *pObjName, bool &bIsDamageModel)
{
    const char *pChar = pName;  // unused: libGTASA's DWARF (240, pName's value throughout)
    const char *pExtension;  // unused: libGTASA's DWARF declares it here, with no location
    int32 len = (int32)strlen(pName);

    if (pName[len - 4] == '_' && pName[len - 3] == 'd' && pName[len - 2] == 'a' && pName[len - 1] == 'm')
    {
        bIsDamageModel = true;
        strncpy(pObjName, pName, len - 4);
        pObjName[len - 4] = '\0';
    }
    else if (pName[len - 3] == '_' && (pName[len - 2] == 'L' || pName[len - 2] == 'l') && pName[len - 1] == '0')
    {
        bIsDamageModel = false;
        strncpy(pObjName, pName, len - 3);
        pObjName[len - 3] = '\0';
    }
    else
    {
        bIsDamageModel = false;
        strcpy(pObjName, pName);
    }
}

RpAtomic *CFileLoader::SetRelatedModelInfoCB(RpAtomic *pAtomic, void *data)
{
    CAtomicModelInfo *pModelInfo = CModelInfo::GetModelInfo(gpRelatedModelInfoIndex)->AsAtomicModelInfoPtr();
    RpClump *pClump = (RpClump *)data;
    RwFrame *pFrame = RpAtomicGetFrame(pAtomic);
    RwFrame *pNewFrame;
    char objName[21];
    bool bDamage;

    GetNameAndDamage(GetFrameNodeName(pFrame), objName, bDamage);

    CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, NULL);

    if (bDamage)
    {
        CDamageAtomicModelInfo *pDamageInfo = pModelInfo->AsDamageAtomicModelInfoPtr();
        pDamageInfo->SetDamagedAtomic(pAtomic);
    }
    else
    {
        pModelInfo->SetAtomic(pAtomic);
    }

    RpClumpRemoveAtomic(pClump, pAtomic);
    pNewFrame = RwFrameCreate();
    RpAtomicSetFrame(pAtomic, pNewFrame);

    CVisibilityPlugins::SetModelInfoIndex(pAtomic, gpRelatedModelInfoIndex);

    RpGeometry *pGeom;  // unused: libGTASA's DWARF declares it here, with no location

    return pAtomic;
}

bool CFileLoader::LoadAtomicFile(RwStream *pStream, uint32 index)
{
    RpClump *pClump;
    CAtomicModelInfo *pModelInfo = CModelInfo::GetModelInfo(index)->AsAtomicModelInfoPtr();
    bool bIsUpgrade = false;

    if (pModelInfo && pModelInfo->GetIsUpgrade())
    {
        bIsUpgrade = true;
        CVehicleModelInfo::UseCommonVehicleTexDicationary();
    }

    if (RwStreamFindChunk(pStream, rwID_CLUMP, NULL, NULL))
    {
        pClump = RpClumpStreamRead(pStream);

        if (pClump)
        {
            gpRelatedModelInfoIndex = index;
            RpClumpForAllAtomics(pClump, SetRelatedModelInfoCB, pClump);
            RpClumpDestroy(pClump);
        }
        else
        {
            if (bIsUpgrade)
                CVehicleModelInfo::StopUsingCommonVehicleTexDicationary();
            return false;
        }
    }

    if (pModelInfo->GetRwObject() == NULL)
        return false;

    if (bIsUpgrade)
        CVehicleModelInfo::StopUsingCommonVehicleTexDicationary();

    return true;
}

static RpAtomic *ClumpAtomicCloneAndAttach(RpAtomic *atomic, void *pData)
{
    RpClump *pClump = (RpClump *)pData;
    RpAtomic *newAtomic = RpAtomicClone(atomic);
    RwFrame *frame = RpAtomicGetFrame(atomic);

    RpAtomicSetFrame(newAtomic, frame->root);

    RpClumpAddAtomic(pClump, newAtomic);

    return atomic;
}

bool CFileLoader::LoadClumpFile(RwStream *pStream, uint32 index)
{
    CClumpModelInfo *pModelInfo = (CClumpModelInfo *)CModelInfo::GetModelInfo(index);
    RpClump *pClump;
    bool bIsVehicle = pModelInfo->GetModelType() == MI_TYPE_VEHICLE;

    if (pModelInfo->GetHasComplexHierarchy())
    {
        RpClump *pRootClump = RpClumpCreate();
        RwFrame *pRootFrame = RwFrameCreate();

        RpClumpSetFrame(pRootClump, pRootFrame);

        while (RwStreamFindChunk(pStream, rwID_CLUMP, NULL, NULL))
        {
            pClump = RpClumpStreamRead(pStream);

            if (pClump == NULL)
                return false;

            RwFrame *pNewFrame = _rwFrameCloneAndLinkClones(RpClumpGetFrame(pClump));
            RwFrameAddChild(pRootFrame, pNewFrame);
            RpClumpForAllAtomics(pClump, ClumpAtomicCloneAndAttach, pRootClump);

            RpClumpDestroy(pClump);
        }

        pModelInfo->SetClump(pRootClump);
    }
    else
    {
        if (!RwStreamFindChunk(pStream, rwID_CLUMP, NULL, NULL))
            return false;

        if (bIsVehicle)
        {
            CCollisionPlugin::SetModelInfo(pModelInfo);
            CVehicleModelInfo::UseCommonVehicleTexDicationary();
        }

        pClump = RpClumpStreamRead(pStream);

        if (bIsVehicle)
        {
            CCollisionPlugin::SetModelInfo(NULL);
            CVehicleModelInfo::StopUsingCommonVehicleTexDicationary();
        }

        if (pClump)
        {
            pModelInfo->SetClump(pClump);

            // model 508, the Journey in vehicles.ide (model ids stay numbers for now)
            if (index == 508)
                ((CVehicleModelInfo *)pModelInfo)->SetNumberOfDoors(2);
        }
        else
            return false;
    }

    return true;
}

bool CFileLoader::StartLoadClumpFile(RwStream *pStream, uint32 index)
{
    RpClump *pClump;
    bool rt;
    bool bIsVehicle = CModelInfo::GetModelInfo(index)->GetModelType() == MI_TYPE_VEHICLE;

    if (RwStreamFindChunk(pStream, rwID_CLUMP, NULL, NULL))
    {
        if (bIsVehicle)
            CVehicleModelInfo::UseCommonVehicleTexDicationary();

        rt = RpClumpGtaStreamRead1(pStream);

        if (bIsVehicle)
            CVehicleModelInfo::StopUsingCommonVehicleTexDicationary();

        return rt;
    }

    return false;
}

bool CFileLoader::FinishLoadClumpFile(RwStream *pStream, uint32 index)
{
    bool bIsVehicle = CModelInfo::GetModelInfo(index)->GetModelType() == MI_TYPE_VEHICLE;
    RpClump *pClump;

    if (bIsVehicle)
        CVehicleModelInfo::UseCommonVehicleTexDicationary();

    pClump = RpClumpGtaStreamRead2(pStream);

    if (bIsVehicle)
        CVehicleModelInfo::StopUsingCommonVehicleTexDicationary();

    if (pClump)
    {
        CClumpModelInfo *pModel = (CClumpModelInfo *)CModelInfo::GetModelInfo(index);
        pModel->SetClump(pClump);
        return true;
    }

    return false;
}

// iCollType below: the version of a collision file's record, from its tag
enum
{
    COLLTYPE1,
    COLLTYPE2,
    COLLTYPE3,
    COLLTYPE4,
};

bool CFileLoader::LoadCollisionFile(uint8 *pBuffer, uint32 size, uint8 level)
{
    ColTag tag;
    CBaseModelInfo *pModel = NULL;
    char colModelName[24];
    int32 index;
    int32 iCollType;

    while (size > 8)
    {
        memcpy(&tag, pBuffer, sizeof(ColTag));
        pBuffer += sizeof(ColTag);
        size -= sizeof(ColTag);

        switch (*(uint32 *)tag.tag)
        {
        case 0x4c4c4f43:  // "COLL"
            iCollType = COLLTYPE1;
            break;
        case 0x324c4f43:  // "COL2"
            iCollType = COLLTYPE2;
            break;
        case 0x334c4f43:  // "COL3"
            iCollType = COLLTYPE3;
            break;
        case 0x344c4f43:  // "COL4"
            iCollType = COLLTYPE4;
            break;
        default:
            return true;
        }

        // after the tag: the model's name (22 bytes) and its index (a uint16), 24 bytes the tag's size counts
        memcpy(colModelName, pBuffer, 22);
        // libGTASA's DWARF has `uint16 index16` here (line 680, no location; Android's `uint16 index16 = *(uint16
        // *)(pBuffer + 22); pBuffer += 24;`, row 680:20) and leaves `index` (648) unused. PC's bytes rule it out
        // (RV): PC steps pBuffer by 22 and 2 around a movzx into an int and compares signed (jge); index16 gives a
        // 16-bit unsigned compare
        pBuffer += 22;
        index = *(uint16 *)pBuffer;
        pBuffer += 2;
        size -= 24;

        if (index < NUM_MODEL_INFOS)
            pModel = CModelInfo::GetModelInfo(index);

        if (pModel == NULL || pModel->GetHashKey() != CKeyGen::GetUppercaseKey(colModelName))
            pModel =
                CModelInfo::GetModelInfo(colModelName, CColStore::GetFirstModel(level), CColStore::GetLastModel(level));

        if (pModel)
        {
            if (pModel->DoesItOwnTheColModel())
            {
                CColModel *pColModel;
                if (!pModel->HasColModel())
                {
                    pColModel = new CColModel;
                    pModel->SetColModel(pColModel, true);
                }
                else
                    pColModel = &pModel->GetColModel();

                switch (iCollType)
                {
                case COLLTYPE1:
                    LoadCollisionModel(pBuffer, *pColModel, colModelName);
                    break;
                case COLLTYPE2:
                    LoadCollisionModelVer2(pBuffer, tag.size - 24, *pColModel, colModelName);
                    break;
                case COLLTYPE3:
                    LoadCollisionModelVer3(pBuffer, tag.size - 24, *pColModel, colModelName);
                    break;
                case COLLTYPE4:
                    LoadCollisionModelVer4(pBuffer, tag.size - 24, *pColModel, colModelName);
                    break;
                }

                pColModel->SetLevel(level);

            }
        }

        pBuffer += tag.size - 24;
        size -= tag.size - 24;
    }

    return true;
}

void CFileLoader::LoadBoundingBox(uint8 *p, CBoundingBox &boundingBox)
{
    boundingBox.GetBoundSphere().m_fRadius = *(float *)p;
    p += sizeof(float);
    boundingBox.GetBoundSphere().m_vecCentre = *(CVector *)p;
    p += sizeof(CVector);
    boundingBox.GetBoundBox().m_vecMin = *(CVector *)p;
    p += sizeof(CVector);
    boundingBox.GetBoundBox().m_vecMax = *(CVector *)p;
}

// Android's static free function: as a static nothing takes the address of, cl passes cCol in ecx, as the original
// does. Android's early `return 0;` and `+ 1` on the return differ; the if around the loop matches
static uint32 GetNumOfShadTriangleVerts(const CCollisionData &cCol)
{
    uint32 nCompressedEntries = 0;

    if (cCol.m_nNoOfShadTriangles != 0)
    {
        for (int32 i = 0; i < cCol.m_nNoOfShadTriangles; i++)
        {
            if (cCol.m_pShadTriangleArray[i].m_nIndex1 > nCompressedEntries)
                nCompressedEntries = cCol.m_pShadTriangleArray[i].m_nIndex1;
            if (cCol.m_pShadTriangleArray[i].m_nIndex2 > nCompressedEntries)
                nCompressedEntries = cCol.m_pShadTriangleArray[i].m_nIndex2;
            if (cCol.m_pShadTriangleArray[i].m_nIndex3 > nCompressedEntries)
                nCompressedEntries = cCol.m_pShadTriangleArray[i].m_nIndex3;
        }
        nCompressedEntries++;
    }

    return nCompressedEntries;
}

// a pointer in a col file's model structure (CColModelFile): PC's 32-bit offset from the record's start. The ports
// (#4421) read it as the 32-bit value it is, as Android's arm64 build does
#if !defined(GTA_PORT)
#define COLFILE_PTR(T) T *
#else
#define COLFILE_PTR(T) UInt32
#endif

void CFileLoader::LoadCollisionModelVer4(uint8 *pData, uint32 size, CColModel &colModel, const char *pColModelName)
{
    struct CColModelFile
    {
        CBoundingBox m_box;
        int16 m_nNoOfSpheres;
        int16 m_nNoOfBoxes;
        int16 m_nNoOfTriangles;
        int8 m_nNoOfLines;
        uint8 m_level;
        uint8 m_useDisksNotLines : 1;
        uint8 m_hasCollisionVolumes : 1;
        uint8 m_useSingleAlloc : 1;
        uint8 m_useColModelSections : 1;
        uint8 m_hasShadowTris : 1;
        COLFILE_PTR(CColSphere) m_pSphereArray;
        COLFILE_PTR(CColBox) m_pBoxArray;
        COLFILE_PTR(CColLine) m_pLineArray;
        COLFILE_PTR(CollisionVector) m_pTriCompressedVectorArray;
        COLFILE_PTR(CColTriangle) m_pTriangleArray;
        COLFILE_PTR(CColTrianglePlane) m_pTrianglePlaneArray;
        int32 m_nNoOfShadTriangles;
        COLFILE_PTR(CollisionVector) m_pTriCompressedShadVectorArray;
        COLFILE_PTR(CColTriangle) m_pShadTriangleArray;
        COLFILE_PTR(uint16) m_pShadEdges;
        CColModelFile() {}
    };

#if defined(GTA_PORT)
    static_assert(sizeof(CColModelFile) == 92, "PC's col files have 92-byte models");
#endif
    CColModelFile colModelFile;
    u_native ptrOffset;

    memcpy(&colModelFile, pData, sizeof(CColModelFile));

    pData += sizeof(CColModelFile);
    size -= sizeof(CColModelFile);

    colModel.GetBoundSphere() = colModelFile.m_box.GetBoundSphere();
    colModel.GetBoundBox() = colModelFile.m_box.GetBoundBox();
    colModel.m_hasCollisionVolumes = colModelFile.m_hasCollisionVolumes;

    if (size == 0)
        return;

    uint8 *pAllocedData = (uint8 *)CMemoryMgr::Malloc(size + sizeof(CCollisionData), 0);
    colModel.m_pColData = (CCollisionData *)pAllocedData;
    // the file's pointers are offsets from the record's size field, 28 bytes before CColModelFile: the size, the
    // model's name and its index
    ptrOffset = (u_native)pAllocedData + sizeof(CCollisionData) - sizeof(CColModelFile) - 28;

    memcpy(pAllocedData + sizeof(CCollisionData), pData, size);

    colModel.m_pColData->m_nNoOfSpheres = colModelFile.m_nNoOfSpheres;
    colModel.m_pColData->m_nNoOfBoxes = colModelFile.m_nNoOfBoxes;
    colModel.m_pColData->m_nNoOfLines = colModelFile.m_nNoOfLines;
    colModel.m_pColData->m_nNoOfTriangles = colModelFile.m_nNoOfTriangles;
    colModel.m_pColData->m_useDisksNotLines = false;
    colModel.m_pColData->m_useColModelSections = colModelFile.m_useColModelSections;
    colModel.m_pColData->m_nNoOfShadTriangles = colModelFile.m_nNoOfShadTriangles;

    if (colModelFile.m_pSphereArray)
        colModel.m_pColData->m_pSphereArray = (CColSphere *)((u_native)colModelFile.m_pSphereArray + ptrOffset);
    else
        colModel.m_pColData->m_pSphereArray = NULL;

    if (colModelFile.m_pBoxArray)
        colModel.m_pColData->m_pBoxArray = (CColBox *)((u_native)colModelFile.m_pBoxArray + ptrOffset);
    else
        colModel.m_pColData->m_pBoxArray = NULL;

    if (colModelFile.m_pLineArray)
        colModel.m_pColData->m_pLineArray = (CColLine *)((u_native)colModelFile.m_pLineArray + ptrOffset);
    else
        colModel.m_pColData->m_pLineArray = NULL;

    if (colModelFile.m_pTriCompressedVectorArray)
        colModel.m_pColData->m_pTriCompressedVectorArray =
            (CollisionVector *)((u_native)colModelFile.m_pTriCompressedVectorArray + ptrOffset);
    else
        colModel.m_pColData->m_pTriCompressedVectorArray = NULL;

    if (colModelFile.m_pTriangleArray)
        colModel.m_pColData->m_pTriangleArray = (CColTriangle *)((u_native)colModelFile.m_pTriangleArray + ptrOffset);
    else
        colModel.m_pColData->m_pTriangleArray = NULL;

    if (colModelFile.m_pTriCompressedShadVectorArray)
        colModel.m_pColData->m_pTriCompressedShadVectorArray =
            (CollisionVector *)((u_native)colModelFile.m_pTriCompressedShadVectorArray + ptrOffset);
    else
        colModel.m_pColData->m_pTriCompressedShadVectorArray = NULL;

    if (colModelFile.m_pShadTriangleArray)
        colModel.m_pColData->m_pShadTriangleArray =
            (CColTriangle *)((u_native)colModelFile.m_pShadTriangleArray + ptrOffset);
    else
        colModel.m_pColData->m_pShadTriangleArray = NULL;

    if (colModelFile.m_pShadTriangleArray && colModelFile.m_pTriCompressedShadVectorArray &&
        colModelFile.m_nNoOfShadTriangles > 0)
        colModel.m_pColData->m_hasShadowTris = true;
    else
        colModel.m_pColData->m_hasShadowTris = false;

    if (colModel.m_pColData->m_hasShadowTris)
        colModel.m_pColData->m_nNoOfShadTriangleVerts = GetNumOfShadTriangleVerts(*colModel.m_pColData);
    else
        colModel.m_pColData->m_nNoOfShadTriangleVerts = 0;

    colModel.m_pColData->m_pTrianglePlaneArray = NULL;

    colModel.m_useSingleAlloc = true;
}

void CFileLoader::LoadCollisionModelVer3(uint8 *pData, uint32 size, CColModel &colModel, const char *pColModelName)
{
    struct CColModelFile
    {
        CBoundingBox m_box;
        int16 m_nNoOfSpheres;
        int16 m_nNoOfBoxes;
        int16 m_nNoOfTriangles;
        int8 m_nNoOfLines;
        uint8 m_level;
        uint8 m_useDisksNotLines : 1;
        uint8 m_hasCollisionVolumes : 1;
        uint8 m_useSingleAlloc : 1;
        uint8 m_useColModelSections : 1;
        uint8 m_hasShadowTris : 1;
        COLFILE_PTR(CColSphere) m_pSphereArray;
        COLFILE_PTR(CColBox) m_pBoxArray;
        COLFILE_PTR(CColLine) m_pLineArray;
        COLFILE_PTR(CollisionVector) m_pTriCompressedVectorArray;
        COLFILE_PTR(CColTriangle) m_pTriangleArray;
        COLFILE_PTR(CColTrianglePlane) m_pTrianglePlaneArray;
        int32 m_nNoOfShadTriangles;
        COLFILE_PTR(CollisionVector) m_pTriCompressedShadVectorArray;
        COLFILE_PTR(CColTriangle) m_pShadTriangleArray;
        CColModelFile() {}
    };

#if defined(GTA_PORT)
    static_assert(sizeof(CColModelFile) == 88, "PC's col files have 88-byte models");
#endif
    CColModelFile colModelFile;
    u_native ptrOffset;

    memcpy(&colModelFile, pData, sizeof(CColModelFile));

    pData += sizeof(CColModelFile);
    size -= sizeof(CColModelFile);

    colModel.GetBoundSphere() = colModelFile.m_box.GetBoundSphere();
    colModel.GetBoundBox() = colModelFile.m_box.GetBoundBox();
    colModel.m_hasCollisionVolumes = colModelFile.m_hasCollisionVolumes;

    if (size == 0)
        return;

    uint8 *pAllocedData = (uint8 *)CMemoryMgr::Malloc(size + sizeof(CCollisionData), 0);
    colModel.m_pColData = (CCollisionData *)pAllocedData;
    ptrOffset = (u_native)pAllocedData + sizeof(CCollisionData) - sizeof(CColModelFile) - 28;

    memcpy(pAllocedData + sizeof(CCollisionData), pData, size);

    colModel.m_pColData->m_nNoOfSpheres = colModelFile.m_nNoOfSpheres;
    colModel.m_pColData->m_nNoOfBoxes = colModelFile.m_nNoOfBoxes;
    colModel.m_pColData->m_nNoOfLines = colModelFile.m_nNoOfLines;
    colModel.m_pColData->m_nNoOfTriangles = colModelFile.m_nNoOfTriangles;
    colModel.m_pColData->m_useDisksNotLines = false;
    colModel.m_pColData->m_useColModelSections = colModelFile.m_useColModelSections;
    colModel.m_pColData->m_nNoOfShadTriangles = colModelFile.m_nNoOfShadTriangles;

    if (colModelFile.m_pSphereArray)
        colModel.m_pColData->m_pSphereArray = (CColSphere *)((u_native)colModelFile.m_pSphereArray + ptrOffset);
    else
        colModel.m_pColData->m_pSphereArray = NULL;

    if (colModelFile.m_pBoxArray)
        colModel.m_pColData->m_pBoxArray = (CColBox *)((u_native)colModelFile.m_pBoxArray + ptrOffset);
    else
        colModel.m_pColData->m_pBoxArray = NULL;

    if (colModelFile.m_pLineArray)
        colModel.m_pColData->m_pLineArray = (CColLine *)((u_native)colModelFile.m_pLineArray + ptrOffset);
    else
        colModel.m_pColData->m_pLineArray = NULL;

    if (colModelFile.m_pTriCompressedVectorArray)
        colModel.m_pColData->m_pTriCompressedVectorArray =
            (CollisionVector *)((u_native)colModelFile.m_pTriCompressedVectorArray + ptrOffset);
    else
        colModel.m_pColData->m_pTriCompressedVectorArray = NULL;

    if (colModelFile.m_pTriangleArray)
        colModel.m_pColData->m_pTriangleArray = (CColTriangle *)((u_native)colModelFile.m_pTriangleArray + ptrOffset);
    else
        colModel.m_pColData->m_pTriangleArray = NULL;

    if (colModelFile.m_pTriCompressedShadVectorArray)
        colModel.m_pColData->m_pTriCompressedShadVectorArray =
            (CollisionVector *)((u_native)colModelFile.m_pTriCompressedShadVectorArray + ptrOffset);
    else
        colModel.m_pColData->m_pTriCompressedShadVectorArray = NULL;

    if (colModelFile.m_pShadTriangleArray)
        colModel.m_pColData->m_pShadTriangleArray =
            (CColTriangle *)((u_native)colModelFile.m_pShadTriangleArray + ptrOffset);
    else
        colModel.m_pColData->m_pShadTriangleArray = NULL;

    if (colModelFile.m_pShadTriangleArray && colModelFile.m_pTriCompressedShadVectorArray &&
        colModelFile.m_nNoOfShadTriangles > 0)
        colModel.m_pColData->m_hasShadowTris = true;
    else
        colModel.m_pColData->m_hasShadowTris = false;

    if (colModel.m_pColData->m_hasShadowTris)
        colModel.m_pColData->m_nNoOfShadTriangleVerts = GetNumOfShadTriangleVerts(*colModel.m_pColData);
    else
        colModel.m_pColData->m_nNoOfShadTriangleVerts = 0;

    colModel.m_pColData->m_pTrianglePlaneArray = NULL;

    colModel.m_useSingleAlloc = true;
}

void CFileLoader::LoadCollisionModelVer2(uint8 *pData, uint32 size, CColModel &colModel, const char *pColModelName)
{
    struct CColModelFile
    {
        CBoundingBox m_box;
        int16 m_nNoOfSpheres;
        int16 m_nNoOfBoxes;
        int16 m_nNoOfTriangles;
        int8 m_nNoOfLines;
        uint8 m_level;
        uint8 m_useDisksNotLines : 1;
        uint8 m_hasCollisionVolumes : 1;
        uint8 m_useSingleAlloc : 1;
        uint8 m_useColModelSections : 1;
        COLFILE_PTR(CColSphere) m_pSphereArray;
        COLFILE_PTR(CColBox) m_pBoxArray;
        COLFILE_PTR(CColLine) m_pLineArray;
        COLFILE_PTR(CollisionVector) m_pTriCompressedVectorArray;
        COLFILE_PTR(CColTriangle) m_pTriangleArray;
        COLFILE_PTR(CColTrianglePlane) m_pTrianglePlaneArray;
        CColModelFile() {}
    };

#if defined(GTA_PORT)
    static_assert(sizeof(CColModelFile) == 76, "PC's col files have 76-byte models");
#endif
    CColModelFile colModelFile;
    u_native ptrOffset;

    memcpy(&colModelFile, pData, sizeof(CColModelFile));

    pData += sizeof(CColModelFile);
    size -= sizeof(CColModelFile);

    colModel.GetBoundSphere() = colModelFile.m_box.GetBoundSphere();
    colModel.GetBoundBox() = colModelFile.m_box.GetBoundBox();
    colModel.m_hasCollisionVolumes = colModelFile.m_hasCollisionVolumes;

    if (size == 0)
        return;

    uint8 *pAllocedData = (uint8 *)CMemoryMgr::Malloc(size + sizeof(CCollisionData), 0);
    colModel.m_pColData = (CCollisionData *)pAllocedData;
    ptrOffset = (u_native)pAllocedData + sizeof(CCollisionData) - sizeof(CColModelFile) - 28;

    memcpy(pAllocedData + sizeof(CCollisionData), pData, size);

    colModel.m_pColData->m_nNoOfSpheres = colModelFile.m_nNoOfSpheres;
    colModel.m_pColData->m_nNoOfBoxes = colModelFile.m_nNoOfBoxes;
    colModel.m_pColData->m_nNoOfLines = colModelFile.m_nNoOfLines;
    colModel.m_pColData->m_nNoOfTriangles = colModelFile.m_nNoOfTriangles;
    colModel.m_pColData->m_useDisksNotLines = false;
    colModel.m_pColData->m_hasShadowTris = false;
    colModel.m_pColData->m_useColModelSections = colModelFile.m_useColModelSections;

    if (colModelFile.m_pSphereArray)
        colModel.m_pColData->m_pSphereArray = (CColSphere *)((u_native)colModelFile.m_pSphereArray + ptrOffset);
    else
        colModel.m_pColData->m_pSphereArray = NULL;

    if (colModelFile.m_pBoxArray)
        colModel.m_pColData->m_pBoxArray = (CColBox *)((u_native)colModelFile.m_pBoxArray + ptrOffset);
    else
        colModel.m_pColData->m_pBoxArray = NULL;

    if (colModelFile.m_pLineArray)
        colModel.m_pColData->m_pLineArray = (CColLine *)((u_native)colModelFile.m_pLineArray + ptrOffset);
    else
        colModel.m_pColData->m_pLineArray = NULL;

    if (colModelFile.m_pTriCompressedVectorArray)
        colModel.m_pColData->m_pTriCompressedVectorArray =
            (CollisionVector *)((u_native)colModelFile.m_pTriCompressedVectorArray + ptrOffset);
    else
        colModel.m_pColData->m_pTriCompressedVectorArray = NULL;

    if (colModelFile.m_pTriangleArray)
        colModel.m_pColData->m_pTriangleArray = (CColTriangle *)((u_native)colModelFile.m_pTriangleArray + ptrOffset);
    else
        colModel.m_pColData->m_pTriangleArray = NULL;

    colModel.m_pColData->m_pTrianglePlaneArray = NULL;

    colModel.m_pColData->m_hasShadowTris = false;
    colModel.m_pColData->m_pTriCompressedShadVectorArray = NULL;
    colModel.m_pColData->m_pShadTriangleArray = NULL;

    colModel.m_pColData->m_nNoOfShadTriangleVerts = 0;

    colModel.m_useSingleAlloc = true;
}

void CFileLoader::LoadCollisionModel(uint8 *p, CColModel &colModel, const char *pColModelName)
{
    // the file's sphere, box and triangle records, declared here as libGTASA's DWARF has them (FileLoader.cpp:1425-1451)
    typedef struct
    {
        float radius;
        CVector centre;
        uint8 surfaceType;
        uint8 pieceType;
        uint8 audioType;
        uint8 lighting;
    } FileColSphere;

    typedef struct
    {
        CVector min;
        CVector max;
        uint8 surfaceType;
        uint8 pieceType;
        uint8 audioType;
        uint8 lighting;
    } FileColBox;

    typedef struct
    {
        int32 indices[3];
        uint8 surfaceType;
        uint8 pieceType;
        uint8 audioType;
        uint8 lighting;
    } FileColTriangle;

    int32 i;
    int32 index;
    int32 numDodgyTris = 0;  // numDodgyTris, numDodgyTris2 unused: libGTASA's DWARF (1455, 1456, const 0)
    int32 numDodgyTris2 = 0;

    // as in LoadBoundingBox
    colModel.GetBoundSphere().m_fRadius = *(float *)p;
    p += sizeof(float);
    colModel.GetBoundSphere().m_vecCentre = *(CVector *)p;
    p += sizeof(CVector);
    colModel.GetBoundBox().m_vecMin = *(CVector *)p;
    p += sizeof(CVector);
    colModel.GetBoundBox().m_vecMax = *(CVector *)p;
    p += sizeof(CVector);

    CCollisionData *pColData = new CCollisionData;
    colModel.m_pColData = pColData;

    pColData->m_nNoOfSpheres = *(int32 *)p;
    p += sizeof(int32);
    if (pColData->m_nNoOfSpheres > 0)
    {
        pColData->m_pSphereArray = (CColSphere *)CMemoryMgr::Malloc(pColData->m_nNoOfSpheres * sizeof(CColSphere), 0);

        for (i = 0; i < pColData->m_nNoOfSpheres; i++)
        {
            FileColSphere *pSphere = (FileColSphere *)p;
            pColData->m_pSphereArray[i].Set(pSphere->radius, pSphere->centre, pSphere->surfaceType, pSphere->pieceType,
                                            pSphere->lighting);
            p += sizeof(FileColSphere);
        }
    }
    else
    {
        pColData->m_pSphereArray = NULL;
    }

    pColData->m_nNoOfLines = *(int32 *)p;
    p += sizeof(int32);
    // the lines (two CVectors each) are skipped: the game keeps none
    if (pColData->m_nNoOfLines > 0)
    {
        for (i = 0; i < pColData->m_nNoOfLines; i++)
            p += 2 * sizeof(CVector);
    }
    else
    {
        pColData->m_pLineArray = NULL;
    }
    pColData->m_nNoOfLines = 0;
    pColData->m_pLineArray = NULL;

    pColData->m_nNoOfBoxes = *(int32 *)p;
    p += sizeof(int32);
    if (pColData->m_nNoOfBoxes > 0)
    {
        pColData->m_pBoxArray = (CColBox *)CMemoryMgr::Malloc(pColData->m_nNoOfBoxes * sizeof(CColBox), 0);

        for (i = 0; i < pColData->m_nNoOfBoxes; i++)
        {
            FileColBox *pBox = (FileColBox *)p;
            pColData->m_pBoxArray[i].Set(pBox->min, pBox->max, pBox->surfaceType, pBox->pieceType, pBox->lighting);
            p += sizeof(FileColBox);
        }
    }
    else
    {
        pColData->m_pBoxArray = NULL;
    }

    int32 nNoOfTriangleVectors = *(int32 *)p;
    p += sizeof(int32);
    if (nNoOfTriangleVectors > 0)
    {
        pColData->m_pTriCompressedVectorArray =
            (CollisionVector *)CMemoryMgr::Malloc(nNoOfTriangleVectors * sizeof(CompressedVector), 0);

        for (i = 0; i < nNoOfTriangleVectors; i++)
        {
            CompressTranslationVector(pColData->m_pTriCompressedVectorArray[i], *(CVector *)p);
            p += sizeof(CVector);
        }
    }
    else
    {
        pColData->m_pTriCompressedVectorArray = NULL;
    }

    pColData->m_nNoOfTriangles = *(int32 *)p;
    p += sizeof(int32);
    if (pColData->m_nNoOfTriangles > 0)
    {
        pColData->m_pTriangleArray =
            (CColTriangle *)CMemoryMgr::Malloc(pColData->m_nNoOfTriangles * sizeof(CColTriangle), 0);

        index = 0;
        for (i = 0; i < pColData->m_nNoOfTriangles; i++)
        {
            FileColTriangle *pTri = (FileColTriangle *)p;
            pColData->m_pTriangleArray[index].Set(pTri->indices[0], pTri->indices[1], pTri->indices[2],
                                                  pTri->surfaceType, pTri->lighting);
            index++;
            p += sizeof(FileColTriangle);
        }
        pColData->m_nNoOfTriangles = index;
    }
    else
    {
        pColData->m_pTriangleArray = NULL;
    }

    pColData->m_hasShadowTris = false;
    pColData->m_pShadTriangleArray = NULL;
    pColData->m_pTriCompressedShadVectorArray = NULL;
    colModel.m_pColData->m_nNoOfShadTriangleVerts = 0;

    if (pColData->m_nNoOfSpheres != 0 || pColData->m_nNoOfBoxes != 0 || pColData->m_nNoOfTriangles != 0)
        colModel.m_hasCollisionVolumes = true;
}

CEntity *CFileLoader::LoadObjectInstance(const char *pLine)
{
    char name[21];
    CFileObjectInstance objectInstance;

    sscanf(pLine, "%d %s %d %f %f %f %f %f %f %f %d", &objectInstance.instanceIndex, name,
           &objectInstance.areaCodeAndFlags, &objectInstance.posx, &objectInstance.posy, &objectInstance.posz,
           &objectInstance.quatx, &objectInstance.quaty, &objectInstance.quatz, &objectInstance.quatw,
           &objectInstance.lodIndex);

    return LoadObjectInstance(&objectInstance, name);
}

CEntity *CFileLoader::LoadObjectInstance(CFileObjectInstance *pObject, const char *pName)
{
    CBaseModelInfo *pModel = CModelInfo::GetModelInfo(pObject->instanceIndex);

    if (pModel == NULL)
        return NULL;

    CEntity *pEntity;

    if (pModel->IsDynamic())
    {
        pEntity = new CDummyObject;
        pEntity->SetModelIndexNoCreate(pObject->instanceIndex);
        if (CGlass::IsObjectGlass(pEntity) && !CGlass::GlassObjectKeepsOwnModel(pEntity))
            pEntity->m_nFlags.bIsVisible = false;
    }
    else
    {
        if (pModel->GetModelType() == MI_TYPE_CLUMP && ((CClumpModelInfo *)pModel)->GetIsAnimated())
            pEntity = new CAnimatedBuilding;
        else
            pEntity = new CBuilding;

        pEntity->SetModelIndexNoCreate(pObject->instanceIndex);

        if (pModel->GetDontCastShadowsOn())
            pEntity->m_nFlags.bDontCastShadowsOn = true;
        if (pModel->GetLodDistanceUnscaled() < 2.0f)
            pEntity->m_nFlags.bIsVisible = false;
    }

    if (CMaths::Abs(pObject->quatx) > 0.05f || CMaths::Abs(pObject->quaty) > 0.05f ||
        ((pObject->aaf.flags & CFileObjectInstance::FLAG_FULLMATRIX) && pObject->quatx != 0.0f &&
         pObject->quaty != 0.0f))
    {
        pObject->quatx = -pObject->quatx;
        pObject->quaty = -pObject->quaty;
        pObject->quatz = -pObject->quatz;
        pEntity->AllocateStaticMatrix();
        pEntity->GetMatrix().SetRotate(CQuaternion(pObject->quatx, pObject->quaty, pObject->quatz, pObject->quatw));
    }
    else
    {
        if (pObject->quatz < 0.0f)
            pEntity->SetHeading(2.0f * CMaths::ACos(pObject->quatw));
        else
            pEntity->SetHeading(-2.0f * CMaths::ACos(pObject->quatw));
    }

    pEntity->SetPosition(pObject->posx, pObject->posy, pObject->posz);

    if (pObject->aaf.flags & CFileObjectInstance::FLAG_UNDERWATER)
        pEntity->m_nFlags.bUnderwater = true;
    if (pObject->aaf.flags & CFileObjectInstance::FLAG_TUNNEL)
        pEntity->m_nFlags.bTunnel = true;
    if (pObject->aaf.flags & CFileObjectInstance::FLAG_TUNNELTRANSITION)
        pEntity->m_nFlags.bTunnelTransition = true;
    if (pObject->aaf.flags & CFileObjectInstance::FLAG_LOWPRIORITY)
        pEntity->SetIsUnimportantStream(true);

    pEntity->SetAreaCode(pObject->aaf.areacode);
    pEntity->SetLodIndex(pObject->lodIndex);

    if (pObject->instanceIndex == MI_TRAINCROSSING)
    {
        pEntity->GetMatrix();
        pEntity->AllocateStaticMatrix();
        CObject::SetMatrixForTrainCrossing(&pEntity->GetMatrix(), PI * 0.43f);
    }

    if (CModelInfo::GetModelInfo(pEntity->GetModelIndex())->HasColModel())
    {
        CColModel &colModel = CModelInfo::GetModelInfo(pEntity->GetModelIndex())->GetColModel();
        if (!colModel.m_hasCollisionVolumes)
            pEntity->SetUsesCollision(false);
        else if (colModel.GetLevel() != 0)
            CColStore::GetBoundingBox(colModel.GetLevel()) += pEntity->GetBoundRect();

        if (pEntity->GetPosition().z + pModel->GetBoundingBox().GetBoundBoxMin().z < 0.0f)
            pEntity->m_nFlags.bUnderwater = true;
    }

    return pEntity;
}


void MatchAllModelStrings();

const char *GetFilename(const char *pPath)
{
    const char *pLastSlash = strrchr(pPath, '\\');
    // the rows can't tell this `else return pPath;` from an else-less return after a blank line (sel2)
    if (pLastSlash)
        return pLastSlash + 1;
    else
        return pPath;
}

void LoadingScreenLoadingFile(const char *pFilename)
{
    sprintf(gString, "Loading %s", GetFilename(pFilename));
    LoadingScreen("Loading the Game", gString, NULL);
}

void PrintGapsInModelInfoArray()
{
    int32 i;
    int32 start = -1;

    for (i = 0; i < NUM_MODEL_INFOS; i++)
    {
        if (start == -1)
        {
            if (CModelInfo::GetModelInfo(i) == NULL)
                start = i;
        }
        else if (CModelInfo::GetModelInfo(i) != NULL)
            start = -1;
    }
}

RwTexDictionary *CFileLoader::LoadTexDictionary(const char *pFilename)
{
    RwTexDictionary *pTxd = NULL;
    RwStream *pStream = RwStreamOpen(rwSTREAMFILENAME, rwSTREAMREAD, pFilename);

    if (pStream)
    {
        if (RwStreamFindChunk(pStream, rwID_TEXDICTIONARY, NULL, NULL))
            pTxd = RwTexDictionaryGtaStreamRead(pStream);
        RwStreamClose(pStream, NULL);
    }

    if (pTxd == NULL)
        pTxd = RwTexDictionaryCreate();
    return pTxd;
}

void CFileLoader::SaveTexDictionary(RwTexDictionary *pTxd, const char *pFilename)
{
    RwStream *pStream = RwStreamOpen(rwSTREAMFILENAME, rwSTREAMWRITE, pFilename);

    if (pStream)
    {
        RwTexDictionaryStreamWrite(pTxd, pStream);
        RwStreamClose(pStream, NULL);
    }
}

static RwTexture *MoveTexturesCB(RwTexture *pTexture, void *pData)
{
    RwTexDictionary *pTxd = (RwTexDictionary *)pData;
    RwTexDictionaryAddTexture(pTxd, pTexture);
    return pTexture;
}

void CFileLoader::AddTexDictionaries(RwTexDictionary *pMasterTxd, RwTexDictionary *pTxd)
{
    RwTexDictionaryForAllTextures(pTxd, MoveTexturesCB, pMasterTxd);
}

RpAtomic *CFileLoader::FindRelatedModelInfoCB(RpAtomic *pAtomic, void *data)
{
    RpClump *pClump = (RpClump *)data;
    RwFrame *pFrame;
    RwFrame *pNewFrame;
    char objName[21];
    int32 index;
    CBaseModelInfo *pModel;
    bool bDamage;

    pFrame = RpAtomicGetFrame(pAtomic);
    GetNameAndDamage(GetFrameNodeName(pFrame), objName, bDamage);
    pModel = CModelInfo::GetModelInfo(objName, &index);
    if (pModel)
    {
        CAtomicModelInfo *pAtomicModel = pModel->AsAtomicModelInfoPtr();
        CVisibilityPlugins::SetAtomicRenderCallback(pAtomic, NULL);
        if (bDamage)
        {
            CDamageAtomicModelInfo *pDamageModel = pAtomicModel->AsDamageAtomicModelInfoPtr();
            pDamageModel->SetDamagedAtomic(pAtomic);
        }
        else
            pAtomicModel->SetAtomic(pAtomic);

        RpGeometry *pGeom;  // unused: libGTASA's DWARF declares it here, with no location

        RpClumpRemoveAtomic(pClump, pAtomic);
        pNewFrame = RwFrameCreate();
        RpAtomicSetFrame(pAtomic, pNewFrame);
        CVisibilityPlugins::SetModelInfoIndex(pAtomic, index);
    }
    return pAtomic;
}

void CFileLoader::LoadAtomicFile(const char *pFilename)
{
    RwStream *pStream;
    RpClump *pClump;

    pStream = RwStreamOpen(rwSTREAMFILENAME, rwSTREAMREAD, pFilename);

    if (RwStreamFindChunk(pStream, rwID_CLUMP, NULL, NULL))
    {
        pClump = RpClumpStreamRead(pStream);
        if (pClump)
        {
            RpClumpForAllAtomics(pClump, FindRelatedModelInfoCB, pClump);
            RpClumpDestroy(pClump);
        }
    }
    RwStreamClose(pStream, NULL);
}

void CFileLoader::LoadClumpFile(const char *pFilename)
{
    RwStream *pStream;
    RpClump *pClump;

    pStream = RwStreamOpen(rwSTREAMFILENAME, rwSTREAMREAD, pFilename);
    while (RwStreamFindChunk(pStream, rwID_CLUMP, NULL, NULL))
    {
        pClump = RpClumpStreamRead(pStream);
        if (pClump)
        {
            RwFrame *pFrame = RpClumpGetFrame(pClump);
            CClumpModelInfo *pModel = (CClumpModelInfo *)CModelInfo::GetModelInfo(GetFrameNodeName(pFrame), NULL);
            if (pModel)
                pModel->SetClump(pClump);
            else
                RpClumpDestroy(pClump);
        }
    }
    RwStreamClose(pStream, NULL);
}

// LoadObjectTypes and LoadScene are defined in libGTASA's order (FileLoader_overlay.cpp:651, ahead of ReloadObjectTypes
// :837, and :2204, between Load2dEffect :1773 and LoadEntryExit :2445). Their forward calls hold them a round longer, so
// they still come out after LoadCdDirectory, behind the CPool<CVehicleStructure> ctor's and CLinkList<CEntity *>::Init's
// copies, which the original has there (5b8340, 5b83a0; ours write those two the other way round)
void CFileLoader::LoadObjectTypes(const char *pFilename)
{
    enum IDELoadingStatus
    {
        LOADING_NOTHING,
        LOADING_OBJECTS,
        LOADING_MLO,
        LOADING_TIMEOBJS,
        LOADING_WEAPONS,
        LOADING_CLUMP,
        LOADING_ANIMATED_CLUMP,
        LOADING_VEHICLES,
        LOADING_PEDS,
        LOADING_PATHS,
        LOADING_2DEFFECTS,
        LOADING_TXDPARENTS,
    };

    char *pLine;
    int32 lineNum = 0;
    IDELoadingStatus status = LOADING_NOTHING;
    int32 currentMlo = 0;
    int32 pathNode = -1, pathId;
    int32 pathType;
    enum PathTypeEnum
    {
        LOADING_PED_PATH,
        LOADING_CAR_PATH,
        LOADING_WATER_PATH,
    };
    int32 maxIndex = -1;
    int32 minIndex = 0x7ffffff;
    int32 index;

    s_native id;
    id = CFileMgr::OpenFile(pFilename, "rb");

    char strFilename[255];
    strcpy(strFilename, pFilename);

    while ((pLine = LoadLine(id)) != NULL)
    {
        if (LINE_IS_EMPTY_OR_COMMENT(pLine))
            continue;

        if (status == LOADING_NOTHING)
        {
            if (pLine[0] == 'o' && pLine[1] == 'b' && pLine[2] == 'j' && pLine[3] == 's')
                status = LOADING_OBJECTS;
            else if (pLine[0] == 't' && pLine[1] == 'o' && pLine[2] == 'b' && pLine[3] == 'j')
                status = LOADING_TIMEOBJS;
            else if (pLine[0] == 'w' && pLine[1] == 'e' && pLine[2] == 'a' && pLine[3] == 'p')
                status = LOADING_WEAPONS;
            else if (pLine[0] == 'h' && pLine[1] == 'i' && pLine[2] == 'e' && pLine[3] == 'r')
                status = LOADING_CLUMP;
            else if (pLine[0] == 'a' && pLine[1] == 'n' && pLine[2] == 'i' && pLine[3] == 'm')
                status = LOADING_ANIMATED_CLUMP;
            else if (pLine[0] == 'c' && pLine[1] == 'a' && pLine[2] == 'r' && pLine[3] == 's')
                status = LOADING_VEHICLES;
            else if (pLine[0] == 'p' && pLine[1] == 'e' && pLine[2] == 'd' && pLine[3] == 's')
                status = LOADING_PEDS;
            else if (pLine[0] == 'p' && pLine[1] == 'a' && pLine[2] == 't' && pLine[3] == 'h')
                status = LOADING_PATHS;
            else if (pLine[0] == '2' && pLine[1] == 'd' && pLine[2] == 'f' && pLine[3] == 'x')
                status = LOADING_2DEFFECTS;
            else if (pLine[0] == 't' && pLine[1] == 'x' && pLine[2] == 'd' && pLine[3] == 'p')
                status = LOADING_TXDPARENTS;
        }
        else if (pLine[0] == 'e' && pLine[1] == 'n' && pLine[2] == 'd')
        {
            status = LOADING_NOTHING;
        }
        else
        {
            // nothing reads maxIndex or minIndex
            index = -1;
            switch (status)
            {
            case LOADING_OBJECTS:
                index = LoadObject(pLine);
                break;
            case LOADING_TIMEOBJS:
                index = LoadTimeObject(pLine);
                break;
            case LOADING_WEAPONS:
                index = LoadWeaponObject(pLine);
                break;
            case LOADING_CLUMP:
                index = LoadClumpObject(pLine);
                break;
            case LOADING_ANIMATED_CLUMP:
                index = LoadAnimatedClumpObject(pLine);
                break;
            case LOADING_VEHICLES:
                index = LoadVehicleObject(pLine);
                break;
            case LOADING_PEDS:
                index = LoadPedObject(pLine);
                break;
            case LOADING_PATHS:
                if (pathNode == -1)
                {
                    pathId = LoadPathHeader(pLine, pathType);
                    pathNode = 0;
                }
                else
                {
                    if (pathType == LOADING_PED_PATH)
                        LoadPedPathNode(pLine, pathId, pathNode);
                    else if (pathType == LOADING_CAR_PATH)
                        LoadCarPathNode(pLine, pathId, pathNode, false);
                    else if (pathType == LOADING_WATER_PATH)
                        LoadCarPathNode(pLine, pathId, pathNode, true);
                    pathNode++;
                    // a path is its header line and 12 node lines
                    if (pathNode == 12)
                        pathNode = -1;
                }
                break;
            case LOADING_2DEFFECTS:
                Load2dEffect(pLine);
                break;
            case LOADING_TXDPARENTS:
                LoadTXDParent(pLine);
                break;
            }
            if (index != -1)
            {
                if (index > maxIndex)
                    maxIndex = index;
                if (index < minIndex)
                    minIndex = index;
            }
        }
    }

    CFileMgr::CloseFile(id);
}

void CFileLoader::ReloadObjectTypes(const char *pFilename)
{
}

void CFileLoader::ReloadPaths(const char *pFilename)
{
    enum IDELoadingStatus
    {
        LOADING_NOTHING,
        LOADING_PATHS,
    };

    char *pLine;
    int32 lineNum = 0; // libGTASA's DWARF declares it here (858), a constant 0
    IDELoadingStatus status = LOADING_NOTHING;
    int32 currentMlo = 0;
    int32 pathNode = -1, pathId;
    int32 pathType;
    enum PathTypeEnum
    {
        LOADING_PED_PATH,
        LOADING_CAR_PATH,
        LOADING_WATER_PATH,
    };

    s_native id;
    id = CFileMgr::OpenFile(pFilename, "r");

    while ((pLine = LoadLine(id)) != NULL)
    {
        if (LINE_IS_EMPTY_OR_COMMENT(pLine))
            continue;

        if (status == LOADING_NOTHING)
        {
            if (*pLine == 'p' && *(pLine + 1) == 'a' && *(pLine + 2) == 't' && *(pLine + 3) == 'h')
            {
                status = LOADING_PATHS;
                ThePaths.AllocatePathFindInfoMem();
            }
        }
        else
        {
            if (*pLine == 'e' && *(pLine + 1) == 'n' && *(pLine + 2) == 'd')
            {
                status = LOADING_NOTHING;
            }
            else
            {
                switch (status)
                {
                case LOADING_PATHS:
                    if (pathNode == -1)
                    {
                        pathId = LoadPathHeader(pLine, pathType);
                        pathNode = 0;
                    }
                    else
                    {
                        if (pathType == LOADING_PED_PATH)
                            LoadPedPathNode(pLine, pathId, pathNode);
                        else if (pathType == LOADING_CAR_PATH)
                            LoadCarPathNode(pLine, pathId, pathNode, false);
                        else if (pathType == LOADING_WATER_PATH)
                            LoadCarPathNode(pLine, pathId, pathNode, true);
                        pathNode++;
                        if (pathNode == 12)
                            pathNode = -1;
                    }
                    break;
                }
            }
        }
    }

    CFileMgr::CloseFile(id);
}

void SetBaseModelInfoFlags(CBaseModelInfo *pModelInfo, uint32 flags)
{
    pModelInfo->SetDrawLast(flags & 0xc);  // 4 draws last; 8, additive, draws last too
    pModelInfo->SetDrawAdditive(flags & 8);
    pModelInfo->SetDontWriteZBuffer(flags & 0x40);
    pModelInfo->SetDontCastShadowsOn(flags & 0x80);
    pModelInfo->SetIsBackFaceCulled(!(flags & 0x200000));
}

void SetAtomicModelInfoFlags(CAtomicModelInfo *pModelInfo, uint32 flags)
{
    SetBaseModelInfoFlags(pModelInfo, flags);
    pModelInfo->SetWetRoadReflection(flags & 1);
    pModelInfo->SetIsCodeGlass(flags & 0x200);
    pModelInfo->SetIsArtistGlass(flags & 0x400);
    pModelInfo->SetIsGarageDoor(flags & 0x800);
    pModelInfo->SetIsTree(flags & 0x2000);
    pModelInfo->SetIsPalmTree(flags & 0x4000);
    pModelInfo->SetDontCollideWithFlyer(flags & 0x8000);
    pModelInfo->SetIsTag(flags & 0x100000);
    pModelInfo->SetDoesNotProvideCover(flags & 0x400000);
    pModelInfo->SetIsDisplayInWetOnly(flags & 0x80000);
}

void SetClumpModelInfoFlags(CClumpModelInfo *pModelInfo, uint32 flags)
{
    SetBaseModelInfoFlags(pModelInfo, flags);
    pModelInfo->SetIsDoor(flags & 0x20);
}

int32 CFileLoader::LoadObject(const char *pLine)
{
    int32 modelIndex;
    char name[21];
    char txdName[21];
    float lodDist;
    uint32 flags;

    if (sscanf(pLine, "%d %s %s %f %d", &modelIndex, name, txdName, &lodDist, &flags) != 5 || lodDist < 4.0f)
    {
        int32 numberLod;
        float lodDists[2];

        if (sscanf(pLine, "%d %s %s %d", &modelIndex, name, txdName, &numberLod) != 4)
            return -1;

        switch (numberLod)
        {
        case 1:
            sscanf(pLine, "%d %s %s %d %f %d", &modelIndex, name, txdName, &numberLod, &lodDist, &flags);
            break;
        case 2:
            sscanf(pLine, "%d %s %s %d %f %f %d", &modelIndex, name, txdName, &numberLod, &lodDist, &lodDists[0],
                   &flags);
            break;
        case 3:
            sscanf(pLine, "%d %s %s %d %f %f %f %d", &modelIndex, name, txdName, &numberLod, &lodDist, &lodDists[0],
                   &lodDists[1], &flags);
            break;
        }
    }

    CAtomicModelInfo *pModelInfo;
    if (flags & 0x1000)  // a damageable object: a second atomic for its damaged state
        pModelInfo = CModelInfo::AddDamageAtomicModel(modelIndex);
    else
        pModelInfo = CModelInfo::AddAtomicModel(modelIndex);

    pModelInfo->SetLodDistance(lodDist);
    pModelInfo->SetModelName(name);
    pModelInfo->SetTexDictionary(txdName);
    SetAtomicModelInfoFlags(pModelInfo, flags);

    return modelIndex;
}

int32 CFileLoader::LoadTimeObject(const char *pLine)
{
    int32 modelIndex;
    char name[21];
    char txdName[21];
    float lodDist;
    uint32 flags;
    int32 timeOn, timeOff;

    if (sscanf(pLine, "%d %s %s %f %d %d %d", &modelIndex, name, txdName, &lodDist, &flags, &timeOn, &timeOff) != 7 ||
        lodDist < 4.0f)
    {
        int32 numberLod;
        float lodDists[2];

        if (sscanf(pLine, "%d %s %s %d", &modelIndex, name, txdName, &numberLod) != 4)
            return -1;

        switch (numberLod)
        {
        case 1:
            sscanf(pLine, "%d %s %s %d %f %d %d %d", &modelIndex, name, txdName, &numberLod, &lodDist, &flags, &timeOn,
                   &timeOff);
            break;
        case 2:
            sscanf(pLine, "%d %s %s %d %f %f %d %d %d", &modelIndex, name, txdName, &numberLod, &lodDist, &lodDists[0],
                   &flags, &timeOn, &timeOff);
            break;
        case 3:
            sscanf(pLine, "%d %s %s %d %f %f %f %d %d %d", &modelIndex, name, txdName, &numberLod, &lodDist,
                   &lodDists[0], &lodDists[1], &flags, &timeOn, &timeOff);
            break;
        }
    }

    CAtomicModelInfo *pModelInfo = CModelInfo::AddTimeModel(modelIndex);
    CTimeInfo *pTimeInfo = pModelInfo->GetTimeInfo();

    pModelInfo->SetLodDistance(lodDist);
    pModelInfo->SetModelName(name);
    pModelInfo->SetTexDictionary(txdName);

    pTimeInfo->SetTimes(timeOn, timeOff);

    SetAtomicModelInfoFlags(pModelInfo, flags);

    CTimeInfo *pOtherTimeInfo = pTimeInfo->FindOtherTimeModel(name);
    if (pOtherTimeInfo)
        pOtherTimeInfo->SetOtherTimeModel(modelIndex);

    return modelIndex;
}

int32 CFileLoader::LoadWeaponObject(const char *pLine)
{
    int32 index;
    char name[21];
    char txdName[21];
    char animFileName[16];
    int32 numLods;
    float lodDist;

    sscanf(pLine, "%d %s %s %s %d %f", &index, name, txdName, animFileName, &numLods, &lodDist);

    CWeaponModelInfo *pModelInfo = CModelInfo::AddWeaponModel(index);
    pModelInfo->SetModelName(name);
    pModelInfo->SetLodDistance(lodDist);
    pModelInfo->SetTexDictionary(txdName);
    pModelInfo->SetAnimFile(animFileName);
    pModelInfo->SetColModel(&CTempColModels::ms_colModelWeapon, false);

    return index;
}

int32 CFileLoader::LoadClumpObject(const char *pLine)
{
    int32 id = -1;
    char name[24];
    char txdname[24];
    CClumpModelInfo *pModel;
    float lodDistance = 2000.0f;  // unused: libGTASA's DWARF (1367, its location list holds 2000.0f)

    if (sscanf(pLine, "%d %s %s", &id, name, txdname) != 3)
        return -1;

    pModel = CModelInfo::AddClumpModel(id);
    pModel->SetModelName(name);
    pModel->SetTexDictionary(txdname);
    pModel->SetColModel(&CTempColModels::ms_colModelBBox, false);
    return id;
}

int32 CFileLoader::LoadAnimatedClumpObject(const char *pLine)
{
    int32 id = -1;
    char name[24];
    char txdname[24];
    char animFileName[16] = "null";
    CClumpModelInfo *pModel;
    float lodDistance = 2000.0f;
    int flags;

    if (sscanf(pLine, "%d %s %s %s %f %d", &id, name, txdname, animFileName, &lodDistance, &flags) != 6)
        return -1;

    pModel = CModelInfo::AddClumpModel(id);
    pModel->SetModelName(name);
    pModel->SetTexDictionary(txdname);
    pModel->SetLodDistance(lodDistance);
    pModel->SetAnimFile(animFileName);

    SetClumpModelInfoFlags(pModel, flags);

    if (strcmp(animFileName, "null"))
        pModel->SetIsAnimated(true);
    return id;
}

int32 CFileLoader::LoadPathHeader(const char *pLine, int32 &type)
{
    char *PathName[21];  // the DWARF's type: an array of pointers, used as the name's (large enough) buffer
    int32 nPathIndex;

    sscanf(pLine, "%d %d %s", &type, &nPathIndex, PathName);
    return nPathIndex;
}

void CFileLoader::LoadPedPathNode(const char *pLine, int32 pathId, int32 nodeId)
{
    int32 type, linkedTo, linkType, lanesIn, lanesOut, speed, flags, special;
    float x, y, z, width, density;
    int32 numArgs;

    density = 1.0f;
    special = 0;

    numArgs = sscanf(pLine, "%d %d %d %f %f %f %f %d %d %d %d %f %d", &type, &linkedTo, &linkType, &x, &y, &z, &width,
                     &lanesIn, &lanesOut, &speed, &flags, &density, &special);

    if (pathId == -1)
        ThePaths.StoreDetachedNodeInfoPed(nodeId, type, linkedTo, (Int16)x, (Int16)y, (Int16)z, width, linkType,
                                          flags & 1, flags & 4, density * 15.0f, flags & 0x800, special, false);
    else
        ThePaths.StoreNodeInfoPed(pathId, nodeId, type, linkedTo, x, y, z, width, linkType, density * 15.0f, special,
                                  0);
}

void CFileLoader::LoadCarPathNode(const char *pLine, int32 pathId, int32 nodeId, bool bOnWater)
{
    int32 type, linkedTo, linkType, lanesIn, lanesOut, speed, flags, special;
    float x, y, z, islandWidth, density;
    int32 numArgs;

    density = 1.0f;
    special = 0;

    numArgs = sscanf(pLine, "%d %d %d %f %f %f %f %d %d %d %d %f %d", &type, &linkedTo, &linkType, &x, &y, &z,
                     &islandWidth, &lanesIn, &lanesOut, &speed, &flags, &density, &special);

    if (pathId == -1)
        ThePaths.StoreDetachedNodeInfoCar(nodeId, type, linkedTo, (Int16)x, (Int16)y, (Int16)z, islandWidth, lanesIn,
                                          lanesOut, flags & 1, flags & 4, speed, flags & 2, bOnWater, density * 15.0f,
                                          false, special);
    else
        ThePaths.StoreNodeInfoCar(pathId, nodeId, type, linkedTo, x, y, z, islandWidth, lanesIn, lanesOut, flags & 1,
                                  flags & 4, speed, flags & 2, bOnWater, density * 15.0f, special);
}

void CFileLoader::LoadGarage(const char *pLine)
{
    float x1, y1, z1;
    float x2, y2;
    float x3, y3;
    float ztop;
    int32 flag;
    int32 type;
    char cBuffer[8];

    if (sscanf(pLine, "%f %f %f %f %f %f %f %f %d %d %s", &x1, &y1, &z1, &x2, &y2, &x3, &y3, &ztop, &flag, &type,
               cBuffer) == 11)
        CGarages::AddOne(x1, y1, z1, x2, y2, x3, y3, ztop, type, 0, cBuffer, flag);
}

void CFileLoader::LoadZone(const char *pLine)
{
    char name[21];
    char text_label[10];
    RwV3d min, max;
    int32 type;
    int32 level;

    if (sscanf(pLine, "%s %d %f %f %f %f %f %f %d %s", name, &type, &min.x, &min.y, &min.z, &max.x, &max.y, &max.z,
               &level, text_label) == 10)
        CTheZones::CreateZone(name, (eZoneType)type, min.x, min.y, min.z, max.x, max.y, max.z, (eLevelName)level,
                              text_label);
}

void CFileLoader::LoadCullZone(const char *pLine)
{
    CVector posn;
    float Vec1X, Vec1Y, MinZ, Vec2X, Vec2Y, MaxZ;
    int32 Flags;
    int32 wantedLevelDrop = 0;
    float MirrorNormalX, MirrorNormalY, MirrorNormalZ, MirrorV;

    if (sscanf(pLine, "%f %f %f %f %f %f %f %f %f %d %f %f %f %f", &posn.x, &posn.y, &posn.z, &Vec1X, &Vec1Y, &MinZ,
               &Vec2X, &Vec2Y, &MaxZ, &Flags, &MirrorNormalX, &MirrorNormalY, &MirrorNormalZ, &MirrorV) == 14)
    {
        CCullZones::AddMirrorAttributeZone(posn, Vec1X, Vec1Y, MinZ, Vec2X, Vec2Y, MaxZ, Flags, MirrorV, MirrorNormalX,
                                           MirrorNormalY, MirrorNormalZ);
    }
    else
    {
        sscanf(pLine, "%f %f %f %f %f %f %f %f %f %d %d", &posn.x, &posn.y, &posn.z, &Vec1X, &Vec1Y, &MinZ, &Vec2X,
               &Vec2Y, &MaxZ, &Flags, &wantedLevelDrop);
        CCullZones::AddCullZone(posn, Vec1X, Vec1Y, MinZ, Vec2X, Vec2Y, MaxZ, Flags, wantedLevelDrop);
    }
}

void CFileLoader::LoadOcclusionVolume(const char *pLine, const char *pFilename)
{
    CVector posn;
    float width, length, height;
    float zRot, yRot = 0.0f, xRot = 0.0f;
    Int32 flags = 0;

    sscanf(pLine, "%f %f %f %f %f %f %f %f %f %d ", &posn.x, &posn.y, &posn.z, &width, &length, &height, &zRot, &yRot,
           &xRot, &flags);

    posn.z += height * 0.5f;

    bool bInterior = false;

    Int32 StrLength = (Int32)strlen(pFilename);
    if (pFilename[StrLength - 7] == 'i' && pFilename[StrLength - 6] == 'n' && pFilename[StrLength - 5] == 't')
        bInterior = true;

    COcclusion::AddOne(posn.x, posn.y, posn.z, width, length, height, zRot, yRot, xRot, flags, bInterior);
}

void CFileLoader::LoadAudioZone(const char *pLine)
{
    char Name[16];
    Int32 Sound, Active;
    float MinCoorsX, MinCoorsY, MinCoorsZ;
    float MaxCoorsX, MaxCoorsY, MaxCoorsZ;
    float Range;

    if (sscanf(pLine, "%s %d %d %f %f %f %f %f %f", Name, &Sound, &Active, &MinCoorsX, &MinCoorsY, &MinCoorsZ,
               &MaxCoorsX, &MaxCoorsY, &MaxCoorsZ) == 9)
    {
        CAudioZones::RegisterAudioBox(Name, Sound, Active != 0, MinCoorsX, MinCoorsY, MinCoorsZ, MaxCoorsX, MaxCoorsY,
                                      MaxCoorsZ);
    }
    else
    {
        sscanf(pLine, "%s %d %d %f %f %f %f", Name, &Sound, &Active, &MinCoorsX, &MinCoorsY, &MinCoorsZ, &Range);
        CAudioZones::RegisterAudioSphere(Name, Sound, Active != 0, MinCoorsX, MinCoorsY, MinCoorsZ, Range);
    }
}

void CFileLoader::LoadCollisionFile(const char *pFilename, uint8 level)
{
    static uint8 tempBuffer[32768];
    ColTag tag;
    s_native fileId;
    CBaseModelInfo *pModel;
    char colModelName[24];
    int32 iCollType;
    CColModel *pColModel;

    fileId = CFileMgr::OpenFile(pFilename, "rb");

    while (CFileMgr::Read(fileId, (char *)&tag, sizeof(ColTag)))
    {
        switch (*(uint32 *)tag.tag)
        {
        case 0x4c4c4f43:  // "COLL"
            iCollType = COLLTYPE1;
            break;
        case 0x324c4f43:  // "COL2"
            iCollType = COLLTYPE2;
            break;
        case 0x334c4f43:  // "COL3"
            iCollType = COLLTYPE3;
            break;
        }

        CFileMgr::Read(fileId, colModelName, 24);
        CFileMgr::Read(fileId, (char *)tempBuffer, tag.size - 24);

        pModel = CModelInfo::GetModelInfo(colModelName, NULL);
        if (pModel)
        {
            if (pModel->DoesItOwnTheColModel())
            {
                // the new CColModel goes into an inner pColModel, so the outer one keeps what it had (as in Android)
                if (pModel->HasColModel())
                    pColModel = &pModel->GetColModel();
                else
                {
                    CColModel *pColModel = new CColModel;
                    pModel->SetColModel(pColModel, true);
                }

                switch (iCollType)
                {
                case COLLTYPE1:
                    LoadCollisionModel(tempBuffer, *pColModel, colModelName);
                    break;
                case COLLTYPE2:
                    LoadCollisionModelVer2(tempBuffer, tag.size - 24, *pColModel, colModelName);
                    break;
                case COLLTYPE3:
                    LoadCollisionModelVer3(tempBuffer, tag.size - 24, *pColModel, colModelName);
                    break;
                }

                pColModel->SetLevel(level);
            }
        }
    }

    CFileMgr::CloseFile(fileId);
}

// the other way round from Android's: the precompiled header lays out the last defined first, and the original has
// the count first (bcc0d8)
static CEntity *gpLoadedBuildings[4096];
static int32 gNumLoadedBuildings;

bool CFileLoader::LoadCollisionFileFirstTime(uint8 *pBuffer, uint32 size, uint8 level)
{
    ColTag tag;
    CBaseModelInfo *pModel = NULL;
    char colModelName[24];
    int32 index;
    int32 iCollType;

    while (size > 8)
    {
        tag = *(ColTag *)pBuffer;
        pBuffer += sizeof(ColTag);
        size -= sizeof(ColTag);

        switch (*(uint32 *)tag.tag)
        {
        case 0x4c4c4f43:  // "COLL"
            iCollType = COLLTYPE1;
            break;
        case 0x324c4f43:  // "COL2"
            iCollType = COLLTYPE2;
            break;
        case 0x334c4f43:  // "COL3"
            iCollType = COLLTYPE3;
            break;
        default:
            return true;
        }

        memcpy(colModelName, pBuffer, 22);
        pBuffer += 22;
        index = *(uint16 *)pBuffer;
        pBuffer += 2;
        size -= 24;

        if (index < NUM_MODEL_INFOS)
            pModel = CModelInfo::GetModelInfo(index);

        if (pModel == NULL || pModel->GetHashKey() != CKeyGen::GetUppercaseKey(colModelName))
            pModel = CModelInfo::GetModelInfo(colModelName, &index);

        if (pModel)
        {
            CColStore::IncludeModelIndex(level, index);

            if (pModel->DoesItOwnTheColModel())
            {
                CColModel *pColModel = new CColModel;

                switch (iCollType)
                {
                case COLLTYPE1:
                    LoadCollisionModel(pBuffer, *pColModel, colModelName);
                    break;
                case COLLTYPE2:
                    LoadCollisionModelVer2(pBuffer, tag.size - 24, *pColModel, colModelName);
                    break;
                case COLLTYPE3:
                    LoadCollisionModelVer3(pBuffer, tag.size - 24, *pColModel, colModelName);
                    break;
                }

                pColModel->SetLevel(level);
                pModel->SetColModel(pColModel, true);
                CColAccel::addCacheCol(index, *pColModel);
            }
        }

        pBuffer += tag.size - 24;
        size -= tag.size - 24;
    }

    return true;
}

static void AddBuildingInstancesToWorld(uint32 extra)
{
    CEntity *pEntity;
    CEntity *pLod;
    int32 i;

    // an instance's LOD index counts this file's instances
    for (i = 0; i < gNumLoadedBuildings; i++)
    {
        pEntity = gpLoadedBuildings[i];
        if (pEntity->GetLodIndex() != -1)
        {
            pEntity->SetLod(gpLoadedBuildings[pEntity->GetLodIndex()]);
            pEntity->GetLod()->AddLodChild();
        }
        else
            pEntity->SetLod(NULL);
    }

    // extra: the related IPLs' instances SetupRelatedIpls put after this file's
    for (i = 0; i < gNumLoadedBuildings + extra; i++)
    {
        if (!CColAccel::isCacheLoading() || i < gNumLoadedBuildings)
        {
            if (i >= gNumLoadedBuildings)
                CColAccel::addIPLEntity(gpLoadedBuildings, gNumLoadedBuildings, i);

            pEntity = gpLoadedBuildings[i];

            if (pEntity->GetNumLodChildren() > 0 ||
                CModelInfo::GetModelInfo(pEntity->GetModelIndex())->GetLodDistance() > 300.0f)
                pEntity->SetupBigBuilding();

            pLod = pEntity->GetLod();
            if (pLod)
            {
                CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(pEntity->GetModelIndex());
                CBaseModelInfo *pLodModelInfo = CModelInfo::GetModelInfo(pLod->GetModelIndex());

                // a LOD standing for one building takes on its water flag and its collision
                if (pLod->GetNumLodChildren() == 1)
                {
                    if (pEntity->m_nFlags.bUnderwater)
                        pLod->m_nFlags.bUnderwater = true;

                    if (&pLodModelInfo->GetColModel() != &pModelInfo->GetColModel() && pModelInfo->HasColModel())
                    {
                        pLodModelInfo->DeleteCollisionModel();
                        pLodModelInfo->SetColModel(&pModelInfo->GetColModel(), false);
                    }
                }
                else if (pModelInfo->GetIsLod())
                    pModelInfo->SetLodDistance(400.0f);
                else
                {
                    pLod->RemoveLodChild();
                    pEntity->SetLod(NULL);
                }
            }
        }
    }

    CColAccel::cacheIPLSection(gpLoadedBuildings, gNumLoadedBuildings);

    for (i = 0; i < gNumLoadedBuildings; i++)
    {
        pEntity = gpLoadedBuildings[i];
        CWorld::Add(pEntity);
    }
}

// Android has it here too, between AddBuildingInstancesToWorld and MatchAllModelStrings, as the exe does (5b5360)
void CObjectData::Initialise(char *pFilename, bool bReload)
{
    UInt32 loop;
    Bool8 bFound;

    ms_aObjectInfo[0].m_fMass = 99999.0f;
    ms_aObjectInfo[0].m_fTurnMass = 99999.0f;
    ms_aObjectInfo[0].m_fAirResistance = 0.99f;
    ms_aObjectInfo[0].m_fElasticity = 0.1f;
    ms_aObjectInfo[0].m_fBuoyancyConstant = 99999.0f * PHYSICAL_GRAVITY * (100.0f / 50.0f);
    ms_aObjectInfo[0].m_fUprootLimit = 0.0f;
    ms_aObjectInfo[0].m_fCollisionDamageMultiplier = 1.0f;
    ms_aObjectInfo[0].m_nCollisionDamageEffect = 0;
    ms_aObjectInfo[0].m_nCollisionSpecial = OB_COL_DEFAULT;
    ms_aObjectInfo[0].m_CamAvoidThis = CAMERA_ALLOW_COLLISION;

    ms_aObjectInfo[1] = ms_aObjectInfo[0];
    ms_aObjectInfo[1].m_CamAvoidThis = CAMERA_DISALLOW_COLLISION;

    ms_aObjectInfo[2] = ms_aObjectInfo[0];
    ms_aObjectInfo[2].m_nCollisionSpecial = OB_COL_FENCE;

    ms_aObjectInfo[3] = ms_aObjectInfo[0];
    ms_aObjectInfo[3].m_nCollisionSpecial = OB_COL_FENCE;
    ms_aObjectInfo[3].m_CamAvoidThis = CAMERA_DISALLOW_COLLISION;

    ms_aObjectInfo[4] = ms_aObjectInfo[0];
    ms_aObjectInfo[4].m_nCollisionSpecial = OB_COL_GRENADE;

    s_native fid;
    char *pLine;

    CFileMgr::SetDir("");
    fid = CFileMgr::OpenFile(pFilename, "rb");

    int32 nObjectIndex = 5;

    for (pLine = CFileLoader::LoadLine(fid); pLine; pLine = CFileLoader::LoadLine(fid))
    {
        if (*pLine == ';' || *pLine == '\0')
            continue;

        if (*pLine == '*')
            break;
        memset(&ms_aObjectInfo[nObjectIndex], 0, sizeof(CObjectInfo));

        char name[256];
        char fxName[256];
        int32 fxMode;
        int32 causesExplosion;
        float fPercentSubmerged;
        UInt32 Num1, Num2, CamAvoid;

        sscanf(pLine, "%s %f %f %f %f %f %f %f %d %d %d %d %d %f %f %f %s %f %f %f %f %f %d %d", name,
               &ms_aObjectInfo[nObjectIndex].m_fMass, &ms_aObjectInfo[nObjectIndex].m_fTurnMass,
               &ms_aObjectInfo[nObjectIndex].m_fAirResistance, &ms_aObjectInfo[nObjectIndex].m_fElasticity,
               &fPercentSubmerged, &ms_aObjectInfo[nObjectIndex].m_fUprootLimit,
               &ms_aObjectInfo[nObjectIndex].m_fCollisionDamageMultiplier, &Num1, &Num2, &CamAvoid, &causesExplosion,
               &fxMode, &ms_aObjectInfo[nObjectIndex].m_fxOffset.x, &ms_aObjectInfo[nObjectIndex].m_fxOffset.y,
               &ms_aObjectInfo[nObjectIndex].m_fxOffset.z, fxName, &ms_aObjectInfo[nObjectIndex].m_smashMult,
               &ms_aObjectInfo[nObjectIndex].m_breakVelX, &ms_aObjectInfo[nObjectIndex].m_breakVelY,
               &ms_aObjectInfo[nObjectIndex].m_breakVelZ, &ms_aObjectInfo[nObjectIndex].m_breakVelRand,
               &ms_aObjectInfo[nObjectIndex].m_gunBreakMode, &ms_aObjectInfo[nObjectIndex].m_produceSparks);

        ms_aObjectInfo[nObjectIndex].m_pFxSysBP = NULL;
        ms_aObjectInfo[nObjectIndex].m_fxMode = fxMode;
        if (fxMode > 0)
            ms_aObjectInfo[nObjectIndex].m_pFxSysBP = g_fxMan.FindFxSystemBP(fxName);

        ms_aObjectInfo[nObjectIndex].m_fBuoyancyConstant =
            ms_aObjectInfo[nObjectIndex].m_fMass * (100.0f / fPercentSubmerged) * PHYSICAL_GRAVITY;
        ms_aObjectInfo[nObjectIndex].m_nCollisionDamageEffect = Num1;
        ms_aObjectInfo[nObjectIndex].m_nCollisionSpecial = Num2;
        ms_aObjectInfo[nObjectIndex].m_CamAvoidThis = CamAvoid;
        ms_aObjectInfo[nObjectIndex].m_causesExplosion = causesExplosion;

        CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(name, NULL);
        if (pModelInfo)
        {
            if (ms_aObjectInfo[nObjectIndex].m_fMass == ms_aObjectInfo[0].m_fMass &&
                ms_aObjectInfo[nObjectIndex].m_fCollisionDamageMultiplier ==
                    ms_aObjectInfo[0].m_fCollisionDamageMultiplier &&
                ms_aObjectInfo[nObjectIndex].m_nCollisionDamageEffect == ms_aObjectInfo[0].m_nCollisionDamageEffect &&
                (ms_aObjectInfo[nObjectIndex].m_nCollisionSpecial == ms_aObjectInfo[0].m_nCollisionSpecial ||
                 ms_aObjectInfo[nObjectIndex].m_nCollisionSpecial == ms_aObjectInfo[2].m_nCollisionSpecial))
            {
                if (ms_aObjectInfo[nObjectIndex].m_nCollisionSpecial == ms_aObjectInfo[0].m_nCollisionSpecial)
                {
                    if (ms_aObjectInfo[nObjectIndex].m_CamAvoidThis == CAMERA_DISALLOW_COLLISION)
                        pModelInfo->SetDynamicIndex(1);
                    else
                        pModelInfo->SetDynamicIndex(0);
                }
                else
                {
                    if (ms_aObjectInfo[nObjectIndex].m_CamAvoidThis == CAMERA_DISALLOW_COLLISION)
                        pModelInfo->SetDynamicIndex(3);
                    else
                        pModelInfo->SetDynamicIndex(2);
                }
            }
            else
            {
                bFound = false;
                loop = 0;
                while (loop < nObjectIndex && !bFound)
                {
                    if ((ms_aObjectInfo[nObjectIndex].m_fMass == ms_aObjectInfo[loop].m_fMass) &&
                        (ms_aObjectInfo[nObjectIndex].m_fTurnMass == ms_aObjectInfo[loop].m_fTurnMass) &&
                        (ms_aObjectInfo[nObjectIndex].m_fAirResistance == ms_aObjectInfo[loop].m_fAirResistance) &&
                        (ms_aObjectInfo[nObjectIndex].m_fElasticity == ms_aObjectInfo[loop].m_fElasticity) &&
                        (ms_aObjectInfo[nObjectIndex].m_fBuoyancyConstant ==
                         ms_aObjectInfo[loop].m_fBuoyancyConstant) &&
                        (ms_aObjectInfo[nObjectIndex].m_fUprootLimit == ms_aObjectInfo[loop].m_fUprootLimit) &&
                        (ms_aObjectInfo[nObjectIndex].m_fCollisionDamageMultiplier ==
                         ms_aObjectInfo[loop].m_fCollisionDamageMultiplier) &&
                        (ms_aObjectInfo[nObjectIndex].m_nCollisionDamageEffect ==
                         ms_aObjectInfo[loop].m_nCollisionDamageEffect) &&
                        (ms_aObjectInfo[nObjectIndex].m_nCollisionSpecial ==
                         ms_aObjectInfo[loop].m_nCollisionSpecial) &&
                        (ms_aObjectInfo[nObjectIndex].m_CamAvoidThis == ms_aObjectInfo[loop].m_CamAvoidThis) &&
                        (ms_aObjectInfo[nObjectIndex].m_causesExplosion == ms_aObjectInfo[loop].m_causesExplosion) &&
                        (ms_aObjectInfo[nObjectIndex].m_fxMode == ms_aObjectInfo[loop].m_fxMode) &&
                        (ms_aObjectInfo[nObjectIndex].m_fxOffset.x == ms_aObjectInfo[loop].m_fxOffset.x) &&
                        (ms_aObjectInfo[nObjectIndex].m_fxOffset.y == ms_aObjectInfo[loop].m_fxOffset.y) &&
                        (ms_aObjectInfo[nObjectIndex].m_fxOffset.z == ms_aObjectInfo[loop].m_fxOffset.z) &&
                        (ms_aObjectInfo[nObjectIndex].m_pFxSysBP == ms_aObjectInfo[loop].m_pFxSysBP) &&
                        (ms_aObjectInfo[nObjectIndex].m_smashMult == ms_aObjectInfo[loop].m_smashMult) &&
                        (ms_aObjectInfo[nObjectIndex].m_breakVelX == ms_aObjectInfo[loop].m_breakVelX) &&
                        (ms_aObjectInfo[nObjectIndex].m_breakVelY == ms_aObjectInfo[loop].m_breakVelY) &&
                        (ms_aObjectInfo[nObjectIndex].m_breakVelZ == ms_aObjectInfo[loop].m_breakVelZ) &&
                        (ms_aObjectInfo[nObjectIndex].m_breakVelRand == ms_aObjectInfo[loop].m_breakVelRand) &&
                        (ms_aObjectInfo[nObjectIndex].m_gunBreakMode == ms_aObjectInfo[loop].m_gunBreakMode) &&
                        (ms_aObjectInfo[nObjectIndex].m_produceSparks == ms_aObjectInfo[loop].m_produceSparks))
                    {
                        bFound = true;
                        pModelInfo->SetDynamicIndex(loop);
                    }
                    else
                        loop++;
                }

                if (!bFound)
                {
                    pModelInfo->SetDynamicIndex(nObjectIndex);
                    nObjectIndex++;
                }
            }
        }
    }

    CFileMgr::CloseFile(fid);
}

// Android's, less its eight palms and the gas station
void MatchAllModelStrings()
{
    CModelInfo::GetModelInfoUInt16("fire_hydrant", &miFireHydrant);
    CModelInfo::GetModelInfoUInt16("phonesign", &miPhonesign);
    CModelInfo::GetModelInfoUInt16("noparkingsign1", &miNoparkingsign);
    CModelInfo::GetModelInfoUInt16("bussign1", &miBussign1);
    CModelInfo::GetModelInfoUInt16("DYN_ROADBARRIER_6", &MI_ROADWORKBARRIER1);
    CModelInfo::GetModelInfoUInt16("la_fuckcar1", &MI_ROADBLOCKFUCKEDCAR1);
    CModelInfo::GetModelInfoUInt16("la_fuckcar2", &MI_ROADBLOCKFUCKEDCAR2);
    CModelInfo::GetModelInfoUInt16("dump1", &miDump1);
    CModelInfo::GetModelInfoUInt16("trafficcone", &miTrafficcone);
    CModelInfo::GetModelInfoUInt16("newsstand1", &miNewsstand1);
    CModelInfo::GetModelInfoUInt16("postbox1", &miPostbox1);
    CModelInfo::GetModelInfoUInt16("bin1", &miBin1);
    CModelInfo::GetModelInfoUInt16("wastebin", &miWastebin);
    CModelInfo::GetModelInfoUInt16("phonebooth1", &MI_PHONEBOOTH1);
    CModelInfo::GetModelInfoUInt16("parkingmeter", &MI_PARKINGMETER);
    CModelInfo::GetModelInfoUInt16("parkingmeterg", &miParkingmeterG);
    CModelInfo::GetModelInfoUInt16("mall_fans", &miMallFans);
    CModelInfo::GetModelInfoUInt16("htl_fan_rotate_nt", &miHtlFanRotateNt);
    CModelInfo::GetModelInfoUInt16("htl_fan_rotate_dy", &miHtlFanRotateDy);
    CModelInfo::GetModelInfoUInt16("hotroomfan", &miHotroomfan);
    CModelInfo::GetModelInfoUInt16("trafficlight1", &MI_TRAFFICLIGHTS);
    CModelInfo::GetModelInfoUInt16("MTraffic4", &MI_TRAFFICLIGHTS_VERTICAL);
    CModelInfo::GetModelInfoUInt16("MTraffic1", &MI_TRAFFICLIGHTS_MIAMI);
    CModelInfo::GetModelInfoUInt16("vgsstriptlights1", &MI_TRAFFICLIGHTS_VEGAS);
    CModelInfo::GetModelInfoUInt16("MTraffic2", &MI_TRAFFICLIGHTS_TWOVERTICAL);
    CModelInfo::GetModelInfoUInt16("lamppost1", &miLamppost1);
    CModelInfo::GetModelInfoUInt16("lamppost2", &miLamppost2);
    CModelInfo::GetModelInfoUInt16("lamppost3", &miLamppost3);
    CModelInfo::GetModelInfoUInt16("doublestreetlght1", &miDoublestreetlight1);
    CModelInfo::GetModelInfoUInt16("Streetlamp1", &miStreetlamp1);
    CModelInfo::GetModelInfoUInt16("Streetlamp2", &miStreetlamp2);
    CModelInfo::GetModelInfoUInt16("doc_crane_cab0", &miDocCraneCab0);
    CModelInfo::GetModelInfoUInt16("doc_crane_cab01", &miDocCraneCab01);
    CModelInfo::GetModelInfoUInt16("doc_crane_cab02", &miDocCraneCab02);
    CModelInfo::GetModelInfoUInt16("doc_crane_cab03", &miDocCraneCab03);
    CModelInfo::GetModelInfoUInt16("boatcranelg0", &miBoatcraneleg0);
    CModelInfo::GetModelInfoUInt16("LODnetopa0", &miLODnetopa0);
    CModelInfo::GetModelInfoUInt16("package1", &MI_COLLECTABLE1);
    CModelInfo::GetModelInfoUInt16("Money", &MI_MONEY);
    CModelInfo::GetModelInfoUInt16("barrel1", &MI_CARMINE);
    CModelInfo::GetModelInfoUInt16("barrel2", &MI_NAUTICALMINE);
    CModelInfo::GetModelInfoUInt16("DYN_TV_2", &MI_TELLY);
    CModelInfo::GetModelInfoUInt16("briefcase", &MI_BRIEFCASE);
    CModelInfo::GetModelInfoUInt16("wglasssmash", &MI_GLASS1);
    CModelInfo::GetModelInfoUInt16("glassfx_composh", &MI_GLASS8);
    CModelInfo::GetModelInfoUInt16("adrenaline", &MI_PICKUP_ADRENALINE);
    CModelInfo::GetModelInfoUInt16("bodyarmour", &MI_PICKUP_BODYARMOUR);
    CModelInfo::GetModelInfoUInt16("info", &MI_PICKUP_INFO);
    CModelInfo::GetModelInfoUInt16("health", &MI_PICKUP_HEALTH);
    CModelInfo::GetModelInfoUInt16("bonus", &MI_PICKUP_BONUS);
    CModelInfo::GetModelInfoUInt16("bribe", &MI_PICKUP_BRIBE);
    CModelInfo::GetModelInfoUInt16("killfrenzy", &MI_PICKUP_KILLFRENZY);
    CModelInfo::GetModelInfoUInt16("camerapickup", &MI_PICKUP_CAMERA);
    CModelInfo::GetModelInfoUInt16("gun_para", &miGunPara);
    CModelInfo::GetModelInfoUInt16("para_pack", &miParaPack);
    CModelInfo::GetModelInfoUInt16("bigdollar", &MI_PICKUP_REVENUE);
    CModelInfo::GetModelInfoUInt16("pickupsave", &MI_PICKUP_SAVEGAME);
    CModelInfo::GetModelInfoUInt16("property_locked", &MI_PICKUP_PROPERTY);
    CModelInfo::GetModelInfoUInt16("property_fsale", &MI_PICKUP_PROPERTY_FORSALE);
    CModelInfo::GetModelInfoUInt16("clothesp", &MI_PICKUP_CLOTHES);
    CModelInfo::GetModelInfoUInt16("killfrenzy2plyr", &MI_PICKUP_2P_KILLFRENZY);
    CModelInfo::GetModelInfoUInt16("2player", &mi2player);
    CModelInfo::GetModelInfoUInt16("bollardlight", &miBollardlight);
    CModelInfo::GetModelInfoUInt16("bar_barrier10", &miBarBarrier10);
    CModelInfo::GetModelInfoUInt16("bar_barrier12", &miBarBarrier12);
    CModelInfo::GetModelInfoUInt16("bouy", &MI_BUOY);
    CModelInfo::GetModelInfoUInt16("parktable1", &miParktable1);
    CModelInfo::GetModelInfoUInt16("CJ_OYSTER", &MI_OYSTER);
    CModelInfo::GetModelInfoUInt16("cj_horse_Shoe", &MI_HORSESHOE);
    CModelInfo::GetModelInfoUInt16("wheel_or1", &MI_OFFROAD_WHEEL);
    CModelInfo::GetModelInfoUInt16("nto_b_s", &MI_NITRO_BOTTLE_SMALL);
    CModelInfo::GetModelInfoUInt16("nto_b_l", &MI_NITRO_BOTTLE_LARGE);
    CModelInfo::GetModelInfoUInt16("nto_b_tw", &MI_NITRO_BOTTLE_DOUBLE);
    CModelInfo::GetModelInfoUInt16("lamppost1", &miLamppost1_1);
    CModelInfo::GetModelInfoUInt16("mlamppost", &miMlamppost);
    CModelInfo::GetModelInfoUInt16("roadworkbarrier1", &miRoadworkbarrier);
    CModelInfo::GetModelInfoUInt16("littleha_police", &miLittlehaPolice);
    CModelInfo::GetModelInfoUInt16("telgrphpole02", &miTelgrphpole02);
    CModelInfo::GetModelInfoUInt16("trafficlight1", &miTrafficlight1_0);
    CModelInfo::GetModelInfoUInt16("parkbench1", &MI_PARKBENCH);
    CModelInfo::GetModelInfoUInt16("Money", &MI_MONEY);
    CModelInfo::GetModelInfoUInt16("od_lightbeam", &miOdLightbeam);
    CModelInfo::GetModelInfoUInt16("ap_radar1_01", &miApRadar101);
    CModelInfo::GetModelInfoUInt16("rcbomb", &miRcbomb);
    CModelInfo::GetModelInfoUInt16("beachball", &MI_BEACHBALL);
    CModelInfo::GetModelInfoUInt16("sandcastle1", &miSandcastle1);
    CModelInfo::GetModelInfoUInt16("sandcastle2", &miSandcastle2);
    CModelInfo::GetModelInfoUInt16("jellyfish", &MI_JELLYFISH);
    CModelInfo::GetModelInfoUInt16("jellyfish01", &MI_JELLYFISH01);
    CModelInfo::GetModelInfoUInt16("fish1single", &miFish1single);
    CModelInfo::GetModelInfoUInt16("fish1s", &miFish1s);
    CModelInfo::GetModelInfoUInt16("fish2single", &miFish2single);
    CModelInfo::GetModelInfoUInt16("fish2s", &miFish2s);
    CModelInfo::GetModelInfoUInt16("fish3single", &miFish3single);
    CModelInfo::GetModelInfoUInt16("fish3s", &miFish3s);
    CModelInfo::GetModelInfoUInt16("turtle", &miTurtle);
    CModelInfo::GetModelInfoUInt16("dolphin", &miDolphin);
    CModelInfo::GetModelInfoUInt16("shark", &miShark);
    CModelInfo::GetModelInfoUInt16("submarine", &miSubmarine);
    CModelInfo::GetModelInfoUInt16("Esc_step", &MI_ESCALATORSTEP);
    CModelInfo::GetModelInfoUInt16("Esc_step8", &MI_ESCALATORSTEP8);
    CModelInfo::GetModelInfoUInt16("lounge_wood_up", &miLoungeWoodUp);
    CModelInfo::GetModelInfoUInt16("lounge_towel_up", &miLoungeTowelUp);
    CModelInfo::GetModelInfoUInt16("lounge_wood_dn", &miLoungeWoodDn);
    CModelInfo::GetModelInfoUInt16("lotion", &miLotion);
    CModelInfo::GetModelInfoUInt16("beachtowel01", &MI_BEACHTOWEL01);
    CModelInfo::GetModelInfoUInt16("beachtowel02", &miBeachtowel02);
    CModelInfo::GetModelInfoUInt16("beachtowel03", &miBeachtowel03);
    CModelInfo::GetModelInfoUInt16("beachtowel04", &MI_BEACHTOWEL04);
    CModelInfo::GetModelInfoUInt16("blimp_night", &miBlimpNight);
    CModelInfo::GetModelInfoUInt16("blimp_day", &miBlimpDay);
    CModelInfo::GetModelInfoUInt16("yt_main_body", &miYtMainBody);
    CModelInfo::GetModelInfoUInt16("yt_main_body2", &miYtMainBody2);
    CModelInfo::GetModelInfoUInt16("mil_samsite", &MI_SAMSITE);
    CModelInfo::GetModelInfoUInt16("samsite_SFXRF", &MI_SAMSITE2);
    CModelInfo::GetModelInfoUInt16("traincross2", &MI_TRAINCROSSING);
    CModelInfo::GetModelInfoUInt16("traincross1", &miTraincross1);
    CModelInfo::GetModelInfoUInt16("MagnoCrane_03", &miMagnoCrane03);
    CModelInfo::GetModelInfoUInt16("TwrCrane_M_02", &miTwrCraneM02);
    CModelInfo::GetModelInfoUInt16("quarry_cranearm", &miQuarryCranearm);
    CModelInfo::GetModelInfoUInt16("kmb_container_red", &MI_OBJECTFORMAGNOCRANE1);
    CModelInfo::GetModelInfoUInt16("kmb_container_yel", &MI_OBJECTFORMAGNOCRANE2);
    CModelInfo::GetModelInfoUInt16("kmb_container_blue", &MI_OBJECTFORMAGNOCRANE3);
    CModelInfo::GetModelInfoUInt16("barrel4", &MI_OBJECTFORMAGNOCRANE4);
    CModelInfo::GetModelInfoUInt16("kmb_container_open", &MI_OBJECTFORMAGNOCRANE5);
    CModelInfo::GetModelInfoUInt16("blockpallet", &MI_OBJECTFORBUILDINGSITECRANE1);
    CModelInfo::GetModelInfoUInt16("magnocrane5_SFS", &miMagnocrane5SFS);
    CModelInfo::GetModelInfoUInt16("kmb_deadarm", &MI_HARVESTERBODYPART1);
    CModelInfo::GetModelInfoUInt16("kmb_deadleg", &MI_HARVESTERBODYPART2);
    CModelInfo::GetModelInfoUInt16("kmb_deadhead", &MI_HARVESTERBODYPART3);
    CModelInfo::GetModelInfoUInt16("kmb_deadtorso", &MI_HARVESTERBODYPART4);
    CModelInfo::GetModelInfoUInt16("grasshouse", &MI_GRASSHOUSE);
    CModelInfo::GetModelInfoUInt16("grassplant", &MI_GRASSPLANT);
    CModelInfo::GetModelInfoUInt16("INDUS_MAGNET", &MI_CRANE_MAGNET);
    CModelInfo::GetModelInfoUInt16("CJ_PLAYER_HARNESS", &MI_CRANE_HARNESS);
    CModelInfo::GetModelInfoUInt16("dyn_quarryrock01", &MI_QUARY_ROCK1);
    CModelInfo::GetModelInfoUInt16("dyn_quarryrock02", &MI_QUARY_ROCK2);
    CModelInfo::GetModelInfoUInt16("dyn_quarryrock03", &MI_QUARY_ROCK3);
    CModelInfo::GetModelInfoUInt16("KMB_ATM3", &miKmbAtm3);
    CModelInfo::GetModelInfoUInt16("dead_tied_cop", &MI_DEAD_TIED_COP);
    CModelInfo::GetModelInfoUInt16("bonyrd_windsock", &miBonyrdwindsock);
    CModelInfo::GetModelInfoUInt16("DYN_WREKING_BALL", &MI_WRECKING_BALL);
    CModelInfo::GetModelInfoUInt16("bomb", &miBomb);
    CModelInfo::GetModelInfoUInt16("mini_magnet", &MI_MINI_MAGNET);
    CModelInfo::GetModelInfoUInt16("ab_carcass", &miAbCarcass);
    CModelInfo::GetModelInfoUInt16("wong_dish", &MI_WONG_DISH);
    CModelInfo::GetModelInfoUInt16("CJ_BEAR_BOTTLE", &miCjBearBottle);
    CModelInfo::GetModelInfoUInt16("CJ_CIGGY", &miCjCiggy);
    CModelInfo::GetModelInfoUInt16("CJ_TRAFFIC_LIGHT3", &MI_TRAFFICLIGHTS_3);
    CModelInfo::GetModelInfoUInt16("CJ_TRAFFIC_LIGHT4", &MI_TRAFFICLIGHTS_4);
    CModelInfo::GetModelInfoUInt16("CJ_TRAFFIC_LIGHT5", &MI_TRAFFICLIGHTS_5);
    CModelInfo::GetModelInfoUInt16("GAY_TRAFFIC_LIGHT", &MI_TRAFFICLIGHTS_GAY);
    CModelInfo::GetModelInfoUInt16("imy_shash_wall", &miImySmashWall);
    CModelInfo::GetModelInfoUInt16("flare", &MI_FLARE);
    CModelInfo::GetModelInfoUInt16("hydralics", &MI_HYDRAULICS);
    CModelInfo::GetModelInfoUInt16("stereo", &MI_STEREO_UPGRADE);
    CModelInfo::GetModelInfoUInt16("BBALL_COL", &miBballCol);
    CModelInfo::GetModelInfoUInt16("k_poolballcue", &MI_POOL_CUE_BALL);
    CModelInfo::GetModelInfoUInt16("punchbagnu", &miPunchbagnu);
    CModelInfo::GetModelInfoUInt16("imy_bbox", &miImyBbox);
}

void MatchModelStringUint16(char *pName, UInt16 ModelIndex)
{
}

int32 CFileLoader::LoadVehicleObject(const char *pLine)
{
    int32 vehicleId = -1;
    char name[24];
    char txdName[24];
    char typeString[8];
    char handlingString[16];
    char animFileName[16];
    char gameName[32];
    CVehicleModelInfo *pModel;
    // RV (#3296): libGTASA's location lists start wheelId at a constant 0 (+0x12) and wheelScale/wheelScaleRear at 1.0f
    // (+0x2a/+0x2e), which Android's `int32 wheelId = 0; float wheelScale = 1.0f, wheelScaleRear = 1.0f;` reproduces under
    // r15c. Their addresses go to sscanf, so cl 13 keeps those stores (1064 bytes off from +0x15), and PC has none (cro)
    int32 wheelId;
    float wheelScale, wheelScaleRear;
    int32 wheelClass = -1;
    char rating[16];
    int32 freq;
    char *pChar;
    int32 flags;
    uint32 rules;
    int32 vehicleTxdSlot = CTxdStore::FindTxdSlot("vehicle");

    if (vehicleTxdSlot == -1)
        vehicleTxdSlot = CTxdStore::AddTxdSlot("vehicle");

    sscanf(pLine, "%d %s %s %s %s %s %s %s %d %d %x %d %f %f %d", &vehicleId, name, txdName, typeString, handlingString,
           gameName, animFileName, rating, &freq, &flags, &rules, &wheelId, &wheelScale, &wheelScaleRear, &wheelClass);

    pModel = CModelInfo::AddVehicleModel(vehicleId);
    pModel->SetModelName(name);
    pModel->SetTexDictionary(txdName);
    CTxdStore::SetParentTxdSlot(pModel->GetTexDictionary(), vehicleTxdSlot);
    pModel->SetAnimFile(animFileName);

    // underscores in the game name become spaces; the pointer moves before the test, so the first character is never
    // checked (harmless with the game's names)
    pChar = gameName;
    while (*pChar++)
    {
        if (*pChar == '_')
            *pChar = ' ';
    }
    pModel->SetGameName(gameName);
    pModel->SetFlags(flags);
    pModel->SetComponentRulesMask(rules);

    if (!strcmp(typeString, "car"))
    {
        pModel->SetWheels(wheelId, wheelScale, wheelScaleRear);
        pModel->SetVehicleClass(VEHICLE_TYPE_CAR);
    }
    else if (!strcmp(typeString, "mtruck"))
    {
        pModel->SetWheels(wheelId, wheelScale, wheelScaleRear);
        pModel->SetVehicleClass(VEHICLE_TYPE_MONSTERTRUCK);
    }
    else if (!strcmp(typeString, "quad"))
    {
        pModel->SetWheels(wheelId, wheelScale, wheelScaleRear);
        pModel->SetVehicleClass(VEHICLE_TYPE_QUADBIKE);
    }
    else if (!strcmp(typeString, "heli"))
    {
        pModel->SetWheels(wheelId, wheelScale, wheelScaleRear);
        pModel->SetVehicleClass(VEHICLE_TYPE_HELI);
    }
    else if (!strcmp(typeString, "plane"))
    {
        pModel->SetWheels(wheelId, wheelScale, wheelScaleRear);
        pModel->SetVehicleClass(VEHICLE_TYPE_PLANE);
    }
    else if (!strcmp(typeString, "boat"))
    {
        pModel->SetVehicleClass(VEHICLE_TYPE_BOAT);
    }
    else if (!strcmp(typeString, "train"))
    {
        pModel->SetVehicleClass(VEHICLE_TYPE_TRAIN);
    }
    else if (!strcmp(typeString, "f_heli"))
    {
        pModel->SetVehicleClass(VEHICLE_TYPE_HELI);
    }
    else if (!strcmp(typeString, "f_plane"))
    {
        pModel->SetWheels(wheelId, 1.0f, 1.0f);
        pModel->SetVehicleClass(VEHICLE_TYPE_FAKE_PLANE);
    }
    else if (!strcmp(typeString, "bike"))
    {
        pModel->SetBikeVars(wheelId, wheelScale, wheelScaleRear);
        pModel->SetVehicleClass(VEHICLE_TYPE_BIKE);
    }
    else if (!strcmp(typeString, "bmx"))
    {
        pModel->SetBikeVars(wheelId, wheelScale, wheelScaleRear);
        pModel->SetVehicleClass(VEHICLE_TYPE_BMX);
    }
    else if (!strcmp(typeString, "trailer"))
    {
        pModel->SetWheels(wheelId, wheelScale, wheelScaleRear);
        pModel->SetVehicleClass(VEHICLE_TYPE_TRAILER);
    }

    pModel->SetHandlingId(mod_HandlingManager.GetHandlingId(handlingString));
    pModel->SetWheelUpgradeClass(wheelClass);

    if (!strcmp(rating, "normal"))
        pModel->SetVehicleList(0);
    else if (!strcmp(rating, "poorfamily"))
        pModel->SetVehicleList(1);
    else if (!strcmp(rating, "richfamily"))
        pModel->SetVehicleList(2);
    else if (!strcmp(rating, "executive"))
        pModel->SetVehicleList(3);
    else if (!strcmp(rating, "worker"))
        pModel->SetVehicleList(4);
    else if (!strcmp(rating, "big"))
        pModel->SetVehicleList(5);
    else if (!strcmp(rating, "taxi"))
        pModel->SetVehicleList(6);
    else if (!strcmp(rating, "moped"))
        pModel->SetVehicleList(7);
    else if (!strcmp(rating, "motorbike"))
        pModel->SetVehicleList(8);
    else if (!strcmp(rating, "leisureboat"))
        pModel->SetVehicleList(9);
    else if (!strcmp(rating, "workerboat"))
        pModel->SetVehicleList(10);
    else if (!strcmp(rating, "bicycle"))
        pModel->SetVehicleList(11);
    else if (!strcmp(rating, "ignore"))
    {
        pModel->SetVehicleList(-1);
        return vehicleId;
    }

    pModel->SetVehicleFreq(freq);

    return vehicleId;
}

int32 CFileLoader::LoadPedObject(const char *pLine)
{
    int32 id = -1;
    char name[24];
    char txdname[24];
    char animtype[24];
    char animFileName[16];
    char pedtype[24];
    char pedstats[24];
    CPedModelInfo *pModel;
    AssocGroupId animGrp = (AssocGroupId)CAnimManager::GetNumAnimAssocDefinitions();
    uint32 bDrivesCars, Flags;
    int32 radio1, radio2;
    char audioPedType[20];
    Int16 audioPedTypeNum;
    char firstVoice[60];
    char lastVoice[60];

    sscanf(pLine, "%d %s %s %s %s %s %x %x %s %d %d %s %s %s", &id, name, txdname, pedtype, pedstats, animtype,
           &bDrivesCars, &Flags, animFileName, &radio1, &radio2, audioPedType, firstVoice, lastVoice);

    pModel = CModelInfo::AddPedModel(id);
    pModel->SetModelName(name);
    pModel->SetTexDictionary(txdname);
    pModel->SetAnimFile(animFileName);
    pModel->SetColModel(&CTempColModels::ms_colModelPed1, false);

    pModel->SetDefaultPedType(CPedType::FindPedType(pedtype));
    pModel->SetDefaultPedStats(CPedStats::GetPedStatType(pedstats));

    for (int32 i = 0; i < CAnimManager::GetNumAnimAssocDefinitions(); i++)
    {
        if (!strcmp(animtype, CAnimManager::GetAnimGroupName((AssocGroupId)i)))
        {
            animGrp = (AssocGroupId)i;
            break;
        }
    }

    pModel->SetMotionAnimGroup(animGrp);
    pModel->SetCanDriveCars(bDrivesCars);
    pModel->SetFlags(Flags);
    pModel->SetRadioStations(radio1 + 1, radio2 + 1);
    pModel->SetRace(CPopulation::FindPedRaceFromName(name));

    audioPedTypeNum = CAEPedSpeechAudioEntity::GetAudioPedType(audioPedType);
    pModel->SetAudioPedType(audioPedTypeNum);
    pModel->SetFirstVoice(CAEPedSpeechAudioEntity::GetVoice(firstVoice, audioPedTypeNum));
    pModel->SetLastVoice(CAEPedSpeechAudioEntity::GetVoice(lastVoice, audioPedTypeNum));
    pModel->SetNextVoice(pModel->GetFirstVoice());

    return id;
}

void CFileLoader::LoadTXDParent(const char *pLine)
{
    char txdName[32];
    char txdParentName[32];

    sscanf(pLine, "%s %s", txdName, txdParentName);

    int32 txdSlot = CTxdStore::FindTxdSlot(txdName);
    if (txdSlot == -1)
        txdSlot = CTxdStore::AddTxdSlot(txdName);

    int32 txdParentSlot = CTxdStore::FindTxdSlot(txdParentName);
    if (txdParentSlot == -1)
        txdParentSlot = CTxdStore::AddTxdSlot(txdParentName);

    CTxdStore::SetParentTxdSlot(txdSlot, txdParentSlot);
}

void CFileLoader::Load2dEffect(const char *pLine)
{
    int32 id;
    int32 type;
    float x, y, z;

    sscanf(pLine, "%d %f %f %f %d", &id, &x, &y, &z, &type);

    CTxdStore::PushCurrentTxd();
    CTxdStore::SetCurrentTxd(CTxdStore::FindTxdSlot("particle"));

    CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(id);

    C2dEffect *pEffect = CModelInfo::Get2dEffectStore().GetNextItem();

    pModelInfo->Add2dEffect(pEffect);
    pEffect->m_posn.x = x;
    pEffect->m_posn.y = y;
    pEffect->m_posn.z = z;
    pEffect->m_type = type;

    switch (type)
    {
    case ET_ROADSIGN:
    {
        float rsWidth, rsHeight, rsRotX, rsRotY, rsRotZ;
        uint32 flags32;
        char text1[33] = {' '};
        char text2[33] = {' '};
        char text3[33] = {' '};
        char text4[33] = {' '};

        sscanf(pLine, "%d %f %f %f %d %f %f %f %f %f %d %s %s %s %s", &id, &x, &y, &z, &type, &rsWidth, &rsHeight,
               &rsRotX, &rsRotY, &rsRotZ, &flags32, text1, text2, text3, text4);

        pEffect->attr.rs.width = rsWidth;
        pEffect->attr.rs.height = rsHeight;
        pEffect->attr.rs.rotX = rsRotX;
        pEffect->attr.rs.rotY = rsRotY;
        pEffect->attr.rs.rotZ = rsRotZ;
        pEffect->attr.rs.flags = flags32;

        // the sign's four lines, 16 characters each, in one table
        char *textTabPtr = (char *)CMemoryMgr::Malloc(64, 0);
        pEffect->attr.rs.textTabPtr = textTabPtr;
        char *dstText1 = textTabPtr;
        char *dstText2 = textTabPtr + 16;
        char *dstText3 = textTabPtr + 32;
        char *dstText4 = textTabPtr + 48;
        memcpy(dstText1, text1, 16);
        memcpy(dstText2, text2, 16);
        memcpy(dstText3, text3, 16);
        memcpy(dstText4, text4, 16);

        pEffect->attr.rs.m_rsAtomic = NULL;
        break;
    }
    case ET_LIGHT:
    {
        char coronaName[32];
        char shadowName[32];
        char *pName;
        int32 shadowAlpha, flashiness, reflectionType, lensFlareType, flags;
        int32 colR, colG, colB, colA, shadowDepth, lightDirX, lightDirY, lightDirZ;

        sscanf(pLine, "%d %f %f %f %d %d %d %d %d", &id, &x, &y, &z, &type, &colR, &colG, &colB, &colA);

        while (*pLine++ != '"')
            ;
        pName = coronaName;
        while (*pLine != '"')
            *pName++ = *pLine++;
        *pName = '\0';
        pLine++;
        while (*pLine++ != '"')
            ;
        pName = shadowName;
        while (*pLine != '"')
            *pName++ = *pLine++;
        *pName = '\0';
        pLine++;

        sscanf(pLine, "%f %f %f %f %d %d %d %d %d %d %d %d %d", &pEffect->attr.l.m_lodDistance, &pEffect->attr.l.m_size,
               &pEffect->attr.l.m_coronaSize, &pEffect->attr.l.m_shadowSize, &shadowAlpha, &flashiness, &reflectionType,
               &lensFlareType, &flags, &shadowDepth, &lightDirX, &lightDirY, &lightDirZ);

        pEffect->attr.l.m_colour.red = colR;
        pEffect->attr.l.m_colour.green = colG;
        pEffect->attr.l.m_colour.blue = colB;
        pEffect->attr.l.m_colour.alpha = colA;
        pEffect->attr.l.m_shadowAlpha = shadowAlpha;
        pEffect->attr.l.m_flashiness = flashiness;
        pEffect->attr.l.m_reflectionType = reflectionType;
        pEffect->attr.l.m_lensFlareType = lensFlareType;
        pEffect->attr.l.m_flags = flags;
        pEffect->attr.l.m_shadowDepth = shadowDepth;
        pEffect->attr.l.m_lightDirX = lightDirX;
        pEffect->attr.l.m_lightDirY = lightDirY;
        pEffect->attr.l.m_lightDirZ = lightDirZ;

        pEffect->attr.l.m_pCoronaTex = RwTextureRead(coronaName, NULL);
        pEffect->attr.l.m_pShadowTex = RwTextureRead(shadowName, NULL);

        if (flags & LIGHT_FLAG_FOG_ALWAYS)
            pEffect->attr.l.m_flags &= ~LIGHT_FLAG_FOG_ON;
        break;
    }
    case ET_PARTICLE:
        sscanf(pLine, "%d %f %f %f %d %s", &id, &x, &y, &z, &type, pEffect->attr.p.m_name);
        break;
    case ET_PEDQUEUE:
    {
        int32 lookatType;
        int32 interest, lookAt;
        char scriptName[128];

        sscanf(pLine, "%d %f %f %f %d %d %f %f %f %f %f %f %f %f %f %d %d %s", &id, &x, &y, &z, &type, &lookatType,
               &pEffect->attr.q.m_queueDir.x, &pEffect->attr.q.m_queueDir.y, &pEffect->attr.q.m_queueDir.z,
               &pEffect->attr.q.m_useDir.x, &pEffect->attr.q.m_useDir.y, &pEffect->attr.q.m_useDir.z,
               &pEffect->attr.q.m_forwardDir.x, &pEffect->attr.q.m_forwardDir.y, &pEffect->attr.q.m_forwardDir.z,
               &interest, &lookAt, scriptName);

        pEffect->attr.q.m_type = lookatType;

        strcpy(pEffect->attr.q.m_scriptName, scriptName);
        pEffect->attr.q.m_interest = interest;
        pEffect->attr.q.m_lookAt = lookAt;
        break;
    }
    case ET_INTERIOR:
    {
        float width, depth, height;
        int32 seed, door;
        int32 group = -1;
        int32 status = 50;
        int32 lDoorStart = -1;
        int32 lDoorEnd = -1;
        int32 tDoorStart = -1;
        int32 tDoorEnd = -1;
        int32 rDoorStart = -1;
        int32 rDoorEnd = -1;
        int32 lWindowStart = -1;
        int32 lWindowEnd = -1;
        int32 tWindowStart = -1;
        int32 tWindowEnd = -1;
        int32 rWindowStart = -1;
        int32 rWindowEnd = -1;

        int32 noGoLeft[3] = {-1, -1, -1};
        int32 noGoBottom[3] = {-1, -1, -1};
        int32 noGoWidth[3] = {-1, -1, -1};
        int32 noGoDepth[3] = {-1, -1, -1};

        // the type is read with %d straight into the effect (a byte), so it writes the next three too, which are set below
        sscanf(
            pLine,
            "%d %f %f %f %d %d %f %f %f %f %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d  %d %d %d %d  %d %d %d %d "
            " %d %d %d %d",
            &id, &x, &y, &z, &type, &pEffect->attr.i.m_type, &width, &depth, &height, &pEffect->attr.i.m_rot,
            &door, &seed, &group, &status, &lDoorStart, &lDoorEnd, &tDoorStart, &tDoorEnd, &rDoorStart, &rDoorEnd,
            &lWindowStart, &lWindowEnd, &tWindowStart, &tWindowEnd, &rWindowStart, &rWindowEnd, &noGoLeft[0],
            &noGoBottom[0], &noGoWidth[0], &noGoDepth[0], &noGoLeft[1], &noGoBottom[1], &noGoWidth[1], &noGoDepth[1],
            &noGoLeft[2], &noGoBottom[2], &noGoWidth[2], &noGoDepth[2]);

        pEffect->attr.i.m_width = width;
        pEffect->attr.i.m_depth = depth;
        pEffect->attr.i.m_height = height;
        pEffect->attr.i.m_door = door;
        pEffect->attr.i.m_seed = seed;

        pEffect->attr.i.m_group = group;
        pEffect->attr.i.m_status = status;
        pEffect->attr.i.m_lDoorStart = lDoorStart;
        pEffect->attr.i.m_lDoorEnd = lDoorEnd;
        pEffect->attr.i.m_tDoorStart = tDoorStart;
        pEffect->attr.i.m_tDoorEnd = tDoorEnd;
        pEffect->attr.i.m_rDoorStart = rDoorStart;
        pEffect->attr.i.m_rDoorEnd = rDoorEnd;
        pEffect->attr.i.m_lWindowStart = lWindowStart;
        pEffect->attr.i.m_lWindowEnd = lWindowEnd;
        pEffect->attr.i.m_tWindowStart = tWindowStart;
        pEffect->attr.i.m_tWindowEnd = tWindowEnd;
        pEffect->attr.i.m_rWindowStart = rWindowStart;
        pEffect->attr.i.m_rWindowEnd = rWindowEnd;

        pEffect->attr.i.m_noGoLeft[0] = noGoLeft[0];
        pEffect->attr.i.m_noGoBottom[0] = noGoBottom[0];
        pEffect->attr.i.m_noGoWidth[0] = noGoWidth[0];
        pEffect->attr.i.m_noGoDepth[0] = noGoDepth[0];

        pEffect->attr.i.m_noGoLeft[1] = noGoLeft[1];
        pEffect->attr.i.m_noGoBottom[1] = noGoBottom[1];
        pEffect->attr.i.m_noGoWidth[1] = noGoWidth[1];
        pEffect->attr.i.m_noGoDepth[1] = noGoDepth[1];

        pEffect->attr.i.m_noGoLeft[2] = noGoLeft[2];
        pEffect->attr.i.m_noGoBottom[2] = noGoBottom[2];
        pEffect->attr.i.m_noGoWidth[2] = noGoWidth[2];
        pEffect->attr.i.m_noGoDepth[2] = noGoDepth[2];
        break;
    }
    case ET_ENTRYEXIT:
    {
        int32 areacode;
        int32 flags;
        int32 extracol;
        char name[16];

        sscanf(pLine, "%d %f %f %f %d %f %f %f %f %f %f %f %d %d %s %d", &id, &x, &y, &z, &type, &pEffect->attr.e.prot,
               &pEffect->attr.e.wx, &pEffect->attr.e.wy, &pEffect->attr.e.spawnx, &pEffect->attr.e.spawny,
               &pEffect->attr.e.spawnz, &pEffect->attr.e.spawnrot, &areacode, &flags, name, &extracol);

        pEffect->attr.e.areacode = areacode;
        pEffect->attr.e.flags = flags;
        pEffect->attr.e.extracol = extracol;
        strncpy(pEffect->attr.e.cTitle, name, 8);
        break;
    }
    case ET_SUNGLARE:
        break;
    case ET_TRIGGERPOINT:
        Int32 ArgIndex;
        sscanf(pLine, "%d %f %f %f %d %d", &id, &x, &y, &z, &type, &ArgIndex);
        pEffect->attr.t.Index = ArgIndex;
        break;
    case ET_COVERPOINT:
        Int32 Usage;
        float DirX, DirY;
        sscanf(pLine, "%d %f %f %f %d %f %f %d", &id, &x, &y, &z, &type, &DirX, &DirY, &Usage);
        pEffect->attr.c.DirOfCoverX = DirX;
        pEffect->attr.c.DirOfCoverY = DirY;
        pEffect->attr.c.Usage = Usage;
        break;
    case ET_ESCALATOR:
        float Crs1X, Crs1Y, Crs1Z, Crs2X, Crs2Y, Crs2Z, Crs3X, Crs3Y, Crs3Z;
        Int32 GoingUp;
        sscanf(pLine, "%d %f %f %f %d %f %f %f %f %f %f %f %f %f %d", &id, &x, &y, &z, &type, &Crs1X, &Crs1Y, &Crs1Z,
               &Crs2X, &Crs2Y, &Crs2Z, &Crs3X, &Crs3Y, &Crs3Z, &GoingUp);
        pEffect->attr.es.Coors1X = Crs1X;
        pEffect->attr.es.Coors1Y = Crs1Y;
        pEffect->attr.es.Coors1Z = Crs1Z;
        pEffect->attr.es.Coors2X = Crs2X;
        pEffect->attr.es.Coors2Y = Crs2Y;
        pEffect->attr.es.Coors2Z = Crs2Z;
        pEffect->attr.es.Coors3X = Crs3X;
        pEffect->attr.es.Coors3Y = Crs3Y;
        pEffect->attr.es.Coors3Z = Crs3Z;
        pEffect->attr.es.bGoingUp = GoingUp != 0;
        break;
    default:
        break;
    }

    CTxdStore::PopCurrentTxd();
}

// libGTASA's place (:2204): see LoadObjectTypes
void CFileLoader::LoadScene(const char *pFilename)
{
    enum IPLLoadingStatus
    {
        LOADING_NOTHING,
        LOADING_IGNORE,
        LOADING_INSTANCES,
        LOADING_MULTIBUILDINGS,
        LOADING_ZONES,
        LOADING_CULLZONES,
        LOADING_OCCLUSION,
        LOADING_PATHS,
        LOADING_GARAGE,
        LOADING_ENTRYEXIT,
        LOADING_PICKUPS,
        LOADING_CARGENERATORS,
        LOADING_STUNTJUMPS,
        LOADING_TIMECYCLEMODS,
        LOADING_AUDIOZONES,
    };

    char *pLine;
    IPLLoadingStatus status = LOADING_NOTHING;
    int32 pathNode = -1;
    int32 pathType;
    enum PathTypeEnum
    {
        LOADING_PED_PATH,
        LOADING_CAR_PATH,
        LOADING_WATER_PATH,
    };
    CEntity *pEntity;
    s_native id;

    gNumLoadedBuildings = 0;

    id = CFileMgr::OpenFile(pFilename, "rb");

    while ((pLine = LoadLine(id)) != NULL)
    {
        if (LINE_IS_EMPTY_OR_COMMENT(pLine))
            continue;

        if (status == LOADING_NOTHING)
        {
            if (*pLine == 'i' && *(pLine + 1) == 'n' && *(pLine + 2) == 's' && *(pLine + 3) == 't')
                status = LOADING_INSTANCES;

            if (*pLine == 'm' && *(pLine + 1) == 'u' && *(pLine + 2) == 'l' && *(pLine + 3) == 't')
                status = LOADING_MULTIBUILDINGS;
            else if (*pLine == 'z' && *(pLine + 1) == 'o' && *(pLine + 2) == 'n' && *(pLine + 3) == 'e')
                status = LOADING_ZONES;
            else if (*pLine == 'c' && *(pLine + 1) == 'u' && *(pLine + 2) == 'l' && *(pLine + 3) == 'l')
                status = LOADING_CULLZONES;
            else if (*pLine == 'p' && *(pLine + 1) == 'a' && *(pLine + 2) == 't' && *(pLine + 3) == 'h')
                status = LOADING_IGNORE;
            else if (*pLine == 'o' && *(pLine + 1) == 'c' && *(pLine + 2) == 'c' && *(pLine + 3) == 'l')
                status = LOADING_OCCLUSION;
            else if (*pLine == 'g' && *(pLine + 1) == 'r' && *(pLine + 2) == 'g' && *(pLine + 3) == 'e')
                status = LOADING_GARAGE;
            else if (*pLine == 'e' && *(pLine + 1) == 'n' && *(pLine + 2) == 'e' && *(pLine + 3) == 'x')
                status = LOADING_ENTRYEXIT;
            else if (*pLine == 'p' && *(pLine + 1) == 'i' && *(pLine + 2) == 'c' && *(pLine + 3) == 'k')
                status = LOADING_PICKUPS;
            else if (*pLine == 'c' && *(pLine + 1) == 'a' && *(pLine + 2) == 'r' && *(pLine + 3) == 's')
                status = LOADING_CARGENERATORS;
            else if (*pLine == 'j' && *(pLine + 1) == 'u' && *(pLine + 2) == 'm' && *(pLine + 3) == 'p')
                status = LOADING_STUNTJUMPS;
            else if (*pLine == 't' && *(pLine + 1) == 'c' && *(pLine + 2) == 'y' && *(pLine + 3) == 'c')
                status = LOADING_TIMECYCLEMODS;
            else if (*pLine == 'a' && *(pLine + 1) == 'u' && *(pLine + 2) == 'z' && *(pLine + 3) == 'o')
                status = LOADING_AUDIOZONES;
        }
        else
        {
            if (*pLine == 'e' && *(pLine + 1) == 'n' && *(pLine + 2) == 'd')
                status = LOADING_NOTHING;
            else
            {
                switch (status)
                {
                case LOADING_INSTANCES:
                    pEntity = LoadObjectInstance(pLine);
                    gpLoadedBuildings[gNumLoadedBuildings++] = pEntity;
                    break;
                case LOADING_MULTIBUILDINGS:
                    break;
                case LOADING_ZONES:
                    LoadZone(pLine);
                    break;
                case LOADING_CULLZONES:
                    LoadCullZone(pLine);
                    break;
                case LOADING_OCCLUSION:
                    LoadOcclusionVolume(pLine, pFilename);
                    break;
                case LOADING_AUDIOZONES:
                    LoadAudioZone(pLine);
                    break;
                case LOADING_ENTRYEXIT:
                    LoadEntryExit(pLine);
                    break;
                case LOADING_GARAGE:
                    LoadGarage(pLine);
                    break;
                case LOADING_PATHS:
                    if (pathNode == -1)
                    {
                        LoadPathHeader(pLine, pathType);
                        pathNode = 0;
                    }
                    else
                    {
                        if (pathType == LOADING_PED_PATH)
                            LoadPedPathNode(pLine, -1, pathNode);
                        else if (pathType == LOADING_CAR_PATH)
                            LoadCarPathNode(pLine, -1, pathNode, false);
                        else if (pathType == LOADING_WATER_PATH)
                            LoadCarPathNode(pLine, -1, pathNode, true);
                        pathNode++;
                        if (pathNode == 12)
                            pathNode = -1;
                    }
                    break;
                case LOADING_PICKUPS:
                    // consume the section, sa-mp places its own pickups
                    break;
                case LOADING_CARGENERATORS:
                    // Consume the section without creating ambient cars.
                    break;
                case LOADING_STUNTJUMPS:
                    // consume the section, no unique stunt jumps
                    break;
                case LOADING_TIMECYCLEMODS:
                    LoadTimeCyclesModifier(pLine);
                    break;
                }

                // "path" sections aren't read here: the first line of one ends the file. Android has a
                // `case LOADING_IGNORE: goto done;` (its own note calls the goto a reconstruction), which puts the case
                // in the jump table. PC's table starts at LOADING_INSTANCES (5b8916) and tests IGNORE here (5b8a09),
                // so PC's code rules that form out (RV)
                if (status == LOADING_IGNORE)
                    break;
            }
        }
    }

    CFileMgr::CloseFile(id);

    {
        int32 iplIndex = -1;
        if (gNumLoadedBuildings > 0)
        {
            iplIndex = CIplStore::GetNewIplEntityIndexArray(gNumLoadedBuildings);
            {
                CEntity **pEntityArray = CIplStore::GetIplEntityIndexArray(iplIndex);
                for (int32 i = 0; i < gNumLoadedBuildings; i++)
                    pEntityArray[i] = gpLoadedBuildings[i];
            }
        }

        int32 num = CIplStore::SetupRelatedIpls(pFilename, iplIndex, &gpLoadedBuildings[gNumLoadedBuildings]);
        AddBuildingInstancesToWorld(num);
        CIplStore::RemoveRelatedIpls(iplIndex);
    }
}

void CFileLoader::LoadEntryExit(const char *pLine)
{
    float px, py, pz, prot;
    float wx, wy, wz;
    float spawnx, spawny, spawnz, spawnrot;
    int32 areacode, flags, extracol;
    char cTemp[32];
    char *p_cIndex;
    float posX, posY, posZ;
    float normX, normY, normZ;
    int32 numRandomPeds = 2;
    int32 openTime = 0;
    int32 shutTime = ENTRYEXIT_OPEN_ALL_DAY_SHUT_TIME;
    // dead stores, but the original has them: libGTASA's location lists give all six 0 from here on (an r15c
    // splice of this line into Android's file gives the same lists and the line-0 row)
    posX = posY = posZ = normX = normY = normZ = 0.0f;

    int32 iNumVals = sscanf(pLine, "%f %f %f %f %f %f %f %f %f %f %f %d %d %s %d %d %d %d", &px, &py, &pz, &prot, &wx,
                            &wy, &wz, &spawnx, &spawny, &spawnz, &spawnrot, &areacode, &flags, cTemp, &extracol,
                            &numRandomPeds, &openTime, &shutTime);

    p_cIndex = strrchr(cTemp, '"');
    if (p_cIndex)
    {
        *p_cIndex = '\0';
        p_cIndex = &cTemp[1];
    }

    int32 index = CEntryExitManager::AddOne(px, py, pz, prot, wx, wy, wz, spawnx, spawny, spawnz, spawnrot, areacode,
                                            flags, extracol, openTime, shutTime, numRandomPeds, p_cIndex);

    CEntryExit *pEE = CEntryExitManager::GetEntryExit(index);

    // AddOne has stored the flags already: setting the low byte's bits again changes nothing

    if (flags & EEFLAG_RUBBISH_VISIBLE)
        pEE->SetFlag(EEFLAG_RUBBISH_VISIBLE);
    if (flags & EEFLAG_SKIP_WALK_IN)
        pEE->SetFlag(EEFLAG_SKIP_WALK_IN);
    if (flags & EEFLAG_LINK_TO_PAIR)
        pEE->SetFlag(EEFLAG_LINK_TO_PAIR);
    if (flags & EEFLAG_SHOP)
        pEE->SetFlag(EEFLAG_SHOP);
    if (flags & EEFLAG_LEAVE_SHOP)
        pEE->SetFlag(EEFLAG_LEAVE_SHOP);
    if (flags & EEFLAG_CARS_ALLOWED)
        pEE->SetFlag(EEFLAG_CARS_ALLOWED);
    if (flags & EEFLAG_BIKES_ALLOWED)
        pEE->SetFlag(EEFLAG_BIKES_ALLOWED);
    if (flags & 0x80)  // a bit nothing else tests
        pEE->SetFlag(0x80);
}

void CFileLoader::LoadTimeCyclesModifier(const char *pLine)
{
    CBox bBox;
    Int32 farClip;
    Int32 index;
    float fPercentage;
    float fRange = 100.0f, fDirLightMult = 1.0f, fLODMult = 1.0f;
    float fMinX, fMinY, fMinZ, fMaxX, fMaxY, fMaxZ;

    Int32 NumArgs = sscanf(pLine, "%f %f %f %f %f %f %d %d %f %f %f %f", &fMinX, &fMinY, &fMinZ, &fMaxX, &fMaxY, &fMaxZ,
                           &farClip, &index, &fPercentage, &fRange, &fDirLightMult, &fLODMult);

    if (NumArgs < 12)
        fLODMult = fDirLightMult;

    bBox.Set(CVector(fMinX, fMinY, fMinZ), CVector(fMaxX, fMaxY, fMaxZ));

    CTimeCycle::AddOne(bBox, farClip, index, fPercentage, fRange, fLODMult);
}

void CStreaming::LoadCdDirectory()
{
    int32 prevModel = -1;  // unused: libGTASA's DWARF (4652, const -1)
    int32 i;

    ms_imageOffsets[0] = 0;
    for (i = 1; i < 6; i++)
        ms_imageOffsets[i] = -1;

    ms_imageSize = GetGTA3ImgSize();

    i = 0;
    while (i < STREAMING_MAX_IMAGES && ms_files[i].m_name[0] != '\0')
    {
        if (ms_files[i].m_bRegister)
            LoadCdDirectory(ms_files[i].m_name, i);
        i++;
    }

    ms_lastImageRead = 0;
    ms_imageSize /= CDSTREAM_SECTOR_SIZE;
}

// Android's, with PC's reads, and the unused `isValid` Android declares put to use: the unknown extension's arm clears
// it and the GetCdPosnAndSize test is skipped for it. cl threads that arm's jump straight to the `prevModel = -1`
// below, keeping the arm in place after the SCM arm as the original does (a `prevModel = -1; continue;` there, or a
// goto, is tail-merged and laid out at the end of the loop).
void CStreaming::LoadCdDirectory(const char *pDirName, int32 imgIndex)
{
    s_native fid;
    uint32 posn, size;
    int32 index;
    char *pDot;
    int32 prevModel = -1;
    bool isValid;

    fid = CFileMgr::OpenFile(pDirName, "rb");

    if (fid > 0)
    {
        char tag[5] = "";
        int32 numEntries;
        CDirectory::DirectoryInfo info;

        CFileMgr::Read(fid, tag, 4);
        CFileMgr::Read(fid, (char *)&numEntries, 4);

        while (numEntries--)
        {
            CFileMgr::Read(fid, (char *)&info, sizeof(info));

            if (info.size > ms_streamingBufferSize)
                ms_streamingBufferSize = info.size;

            info.name[23] = '\0';
            pDot = strchr(info.name, '.');

            if (pDot == NULL || pDot - info.name > 20)
            {
                info.name[23] = '\0';
                prevModel = -1;
                continue;
            }

            *pDot = '\0';
            isValid = true;

            if (!strnicmp(pDot + 1, "DFF", 3))
            {
                if (CModelInfo::GetModelInfo(info.name, &index) == NULL)
                {
                    info.posn |= imgIndex << 24;  // the image's index in the position's top byte
                    ms_pExtraObjectsDir->AddItem(info);
                    prevModel = -1;
                    continue;
                }
            }
            else if (!strnicmp(pDot + 1, "TXD", 3))
            {
                index = CTxdStore::FindTxdSlot(info.name);
                if (index == -1)
                {
                    index = CTxdStore::AddTxdSlot(info.name);
                    AddVehicleRemapTxd(info.name, index);
                }
                index += RESOURCE_ID_TXD;
            }
            else if (!strnicmp(pDot + 1, "COL", 3))
            {
                index = CColStore::FindColSlot(info.name);
                if (index == -1)
                    index = CColStore::AddColSlot(info.name);
                index += RESOURCE_ID_COL;
            }
            else if (!strnicmp(pDot + 1, "IPL", 3))
            {
                index = CIplStore::FindIplSlot(info.name);
                if (index == -1)
                    index = CIplStore::AddIplSlot(info.name);
                index += RESOURCE_ID_IPL;
            }
            else if (!strnicmp(pDot + 1, "DAT", 3))
            {
                sscanf(&info.name[5], "%d", &index);  // the path region's number, after "nodes"
                index += RESOURCE_ID_DAT;
            }
            else if (!strnicmp(pDot + 1, "IFP", 3))
            {
                index = CAnimManager::RegisterAnimBlock(info.name) + RESOURCE_ID_IFP;
            }
            else
            {
                *pDot = '.';
                isValid = false;
            }

            if (isValid && !ms_aInfoForModel[index].GetCdPosnAndSize(posn, size))
            {
                ms_aInfoForModel[index].SetCdImage(imgIndex);
                if (info.realSize != 0)
                    info.size = info.realSize;
                ms_aInfoForModel[index].SetCdPosnAndSize(info.posn, info.size);
                ms_aInfoForModel[index].ClearFlags();
                if (prevModel != -1)
                    ms_aInfoForModel[prevModel].SetNextModelOnCd(index);
                prevModel = index;
            }
            else
                prevModel = -1;
        }

        CFileMgr::CloseFile(fid);
    }
}

RwTexture *CreateCarColourTexture(uint8 r, uint8 g, uint8 b)
{
    RwImage *pImage = RwImageCreate(2, 2, 32);
    int32 w, h, d, f;
    uint8 *pPixels = (uint8 *)CMemoryMgr::Malloc(16, 0);
    int32 i;

    for (i = 0; i < 4; i++)
    {
        pPixels[i * 4 + 0] = r;
        pPixels[i * 4 + 1] = g;
        pPixels[i * 4 + 2] = b;
        pPixels[i * 4 + 3] = 255;
    }

    RwImageSetPixels(pImage, pPixels);
    RwImageSetStride(pImage, 8);

    RwImageFindRasterFormat(pImage, rwRASTERTYPETEXTURE, &w, &h, &d, &f);

    RwRaster *pRaster = RwRasterCreate(w, h, d, f);

    RwRasterSetFromImage(pRaster, pImage);

    RwImageDestroy(pImage);
    CMemoryMgr::Free(pPixels);

    RwTexture *pTexture = RwTextureCreate(pRaster);
    pTexture->name[0] = '@';

    return pTexture;
}

void CVehicleModelInfo::LoadVehicleUpgrades()
{
    enum ModLoadingState
    {
        LOADING_NOTHING,
        LOADING_LINKS,
        LOADING_MODS,
        LOADING_WHEELS,
    };

    ModLoadingState loadingState = LOADING_NOTHING;
    char *pLine;
    const char whitespace[] = " \t,";
    s_native fd;
    char *pToken;
    int32 i;

    fd = CFileMgr::OpenFile("DATA\\CARMODS.DAT", "r");

    for (i = 0; i < 4; i++)
        ms_numWheelUpgrades[i] = 0;

    for (pLine = CFileLoader::LoadLine(fd); pLine; pLine = CFileLoader::LoadLine(fd))
    {
        if (*pLine == '#' || *pLine == '\0')
            continue;

        if (loadingState == LOADING_NOTHING)
        {
            if (!strncmp("link", pLine, 4))
                loadingState = LOADING_LINKS;
            else if (!strncmp("mods", pLine, 4))
                loadingState = LOADING_MODS;
            else if (!strncmp("wheel", pLine, 5))
                loadingState = LOADING_WHEELS;
        }
        else
        {
            if (!strncmp("end", pLine, 3))
                loadingState = LOADING_NOTHING;

            switch (loadingState)
            {
            case LOADING_MODS:
                pToken = strtok(pLine, whitespace);
                if (pToken)
                {
                    int32 index = -1;
                    CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(pToken, &index);

                    i = 0;
                    for (pToken = strtok(NULL, whitespace); pToken; pToken = strtok(NULL, whitespace))
                    {
                        CAtomicModelInfo *pUpgradeInfo = (CAtomicModelInfo *)CModelInfo::GetModelInfo(pToken, &index);
                        pUpgradeInfo->SetupVehicleUpgradeFlags(pToken);
                        ((CVehicleModelInfo *)pModelInfo)->SetVehicleUpgrade(i++, index);
                    }

                    // every vehicle in the list can also take the hydraulics and the stereo
                    CAtomicModelInfo *pUpgradeInfo = (CAtomicModelInfo *)CModelInfo::GetModelInfo("hydralics", &index);
                    pUpgradeInfo->SetupVehicleUpgradeFlags("hydralics");
                    ((CVehicleModelInfo *)pModelInfo)->SetVehicleUpgrade(i++, index);
                    pUpgradeInfo = (CAtomicModelInfo *)CModelInfo::GetModelInfo("stereo", &index);
                    pUpgradeInfo->SetupVehicleUpgradeFlags("stereo");
                    ((CVehicleModelInfo *)pModelInfo)->SetVehicleUpgrade(i++, index);
                }
                break;
            case LOADING_LINKS:
            {
                int32 id1 = -1, id2 = -1;
                pToken = strtok(pLine, whitespace);
                if (pToken)
                {
                    CAtomicModelInfo *pUpgradeInfo = (CAtomicModelInfo *)CModelInfo::GetModelInfo(pToken, &id1);
                    pUpgradeInfo->SetupVehicleUpgradeFlags(pToken);
                    pToken = strtok(NULL, whitespace);
                    pUpgradeInfo = (CAtomicModelInfo *)CModelInfo::GetModelInfo(pToken, &id2);
                    pUpgradeInfo->SetupVehicleUpgradeFlags(pToken);
                    ms_linkedUpgrades.AddUpgradeLink(id1, id2);
                }
                break;
            }
            case LOADING_WHEELS:
            {
                int32 wheelClass;
                int32 index = -1;
                sscanf(pLine, "%d", &wheelClass);
                strtok(pLine, whitespace);
                for (pToken = strtok(NULL, whitespace); pToken; pToken = strtok(NULL, whitespace))
                {
                    CAtomicModelInfo *pWheelInfo = (CAtomicModelInfo *)CModelInfo::GetModelInfo(pToken, &index);
                    pWheelInfo->SetupVehicleUpgradeFlags(pToken);
                    AddWheelUpgrade(wheelClass, index);
                }
                break;
            }
            }
        }
    }

    CFileMgr::CloseFile(fd);
}

void CVehicleModelInfo::LoadVehicleColours()
{
    enum ColLoadingState
    {
        COLLOAD_NOTHING,
        COLLOAD_COLOURS,
        COLLOAD_CARS,
        COLLOAD_CARS4,
    };

    ColLoadingState status = COLLOAD_NOTHING;
    s_native fd;
    char line[1024];
    int32 lineStart;
    int32 colNum = 0;
    int32 r, g, b;
    char carName[64];
    int32 index[8][4];
    CVehicleModelInfo *pModelInfo;
    int32 num;
    int32 i;
    char *tempStr;

    fd = CFileMgr::OpenFile("DATA\\CARCOLS.DAT", "r");

    while (CFileMgr::ReadLine(fd, line, 1024))
    {
        for (lineStart = 0; line[lineStart] <= ' ' && line[lineStart] != '\0' && line[lineStart] != '\n';
             lineStart++)
            ;

        for (i = lineStart; line[i] != '\n' && line[i] != '\0'; i++)
        {
            if (line[i] == ',' || line[i] == '\r')
                line[i] = ' ';
        }
        line[i] = '\0';

        if (line[lineStart] == '#' || line[lineStart] == '\0')
            continue;

        if (status == COLLOAD_NOTHING)
        {
            if (line[lineStart] == 'c' && line[lineStart + 1] == 'o' && line[lineStart + 2] == 'l')
                status = COLLOAD_COLOURS;
            else if (line[lineStart] == 'c' && line[lineStart + 1] == 'a' && line[lineStart + 2] == 'r' &&
                     line[lineStart + 3] == '4')
                status = COLLOAD_CARS4;
            else if (line[lineStart] == 'c' && line[lineStart + 1] == 'a' && line[lineStart + 2] == 'r')
                status = COLLOAD_CARS;
        }
        else if (line[lineStart] == 'e' && line[lineStart + 1] == 'n' && line[lineStart + 2] == 'd')
        {
            status = COLLOAD_NOTHING;
        }
        else if (status == COLLOAD_COLOURS)
        {
            sscanf(line, "%d %d %d", &r, &g, &b);
            ms_vehicleColourTable[colNum].red = r;
            ms_vehicleColourTable[colNum].green = g;
            ms_vehicleColourTable[colNum].blue = b;
            ms_vehicleColourTable[colNum].alpha = 255;

            // finds the colour's comment (its name), but nothing uses it. original bug: a line without a '#' runs past
            // its end
            for (i = lineStart; line[i] != '#'; i++)
                ;

            colNum++;
        }
        else if (status == COLLOAD_CARS)
        {
            num = sscanf(line, "%s %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d", carName, &index[0][0],
                         &index[0][1], &index[1][0], &index[1][1], &index[2][0], &index[2][1], &index[3][0],
                         &index[3][1], &index[4][0], &index[4][1], &index[5][0], &index[5][1], &index[6][0],
                         &index[6][1], &index[7][0], &index[7][1]);

            pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(carName, NULL);

            num = num - 1;  // the values after the name, two colours per variation
            pModelInfo->m_numPossibleColours = num / 2;

            for (i = 0; i < pModelInfo->m_numPossibleColours; i++)
            {
                pModelInfo->m_possibleColours[0][i] = index[i][0];
                pModelInfo->m_possibleColours[1][i] = index[i][1];
                pModelInfo->m_possibleColours[2][i] = 0;
                pModelInfo->m_possibleColours[3][i] = 0;
            }
        }
        else if (status == COLLOAD_CARS4)
        {
            num = sscanf(
                line,
                "%s %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d",
                carName, &index[0][0], &index[0][1], &index[0][2], &index[0][3], &index[1][0], &index[1][1],
                &index[1][2], &index[1][3], &index[2][0], &index[2][1], &index[2][2], &index[2][3], &index[3][0],
                &index[3][1], &index[3][2], &index[3][3], &index[4][0], &index[4][1], &index[4][2], &index[4][3],
                &index[5][0], &index[5][1], &index[5][2], &index[5][3], &index[6][0], &index[6][1], &index[6][2],
                &index[6][3], &index[7][0], &index[7][1], &index[7][2], &index[7][3]);

            pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(carName, NULL);

            num = num - 1;  // the values after the name, four colours per variation
            pModelInfo->m_numPossibleColours = num / 4;

            for (i = 0; i < pModelInfo->m_numPossibleColours; i++)
            {
                pModelInfo->m_possibleColours[0][i] = index[i][0];
                pModelInfo->m_possibleColours[1][i] = index[i][1];
                pModelInfo->m_possibleColours[2][i] = index[i][2];
                pModelInfo->m_possibleColours[3][i] = index[i][3];
            }
        }
    }

    CFileMgr::CloseFile(fd);
}

Int32 CPopulation::FindPedRaceFromName(char *NameString)
{
    char CharToInspect;

    for (Int32 C = 0; C < 2; C++)
    {
        CharToInspect = NameString[C];

        if (CharToInspect >= 'a' && CharToInspect <= 'z')
            CharToInspect += 'A' - 'a';

        switch (CharToInspect)
        {
        case 'B':
            return RACE_BLACK;
        case 'W':
            return RACE_WHITE;
        case 'I':
        case 'O':
            return RACE_ORIENTAL;
        case 'H':
            return RACE_HISPANIC;
        }
    }
    return RACE_UNKNOWN;
}

void CStreaming::Init2()
{
    int32 i;

    for (i = 0; i < NUM_RESOURCE_IDS; i++)
        ms_aInfoForModel[i].Init();

    CStreamingInfo::SetArrayBase(ms_aInfoForModel);

    ms_pStartLoadedList = &ms_aInfoForModel[RESOURCE_ID_LISTS + 0];
    ms_pEndLoadedList = &ms_aInfoForModel[RESOURCE_ID_LISTS + 1];
    ms_pStartRequestedList = &ms_aInfoForModel[RESOURCE_ID_LISTS + 2];
    ms_pEndRequestedList = &ms_aInfoForModel[RESOURCE_ID_LISTS + 3];

    ms_pStartLoadedList->m_nextIndex = RESOURCE_ID_LISTS + 1;
    ms_pStartLoadedList->m_prevIndex = -1;
    ms_pEndLoadedList->m_nextIndex = -1;
    ms_pEndLoadedList->m_prevIndex = RESOURCE_ID_LISTS;

    ms_pStartRequestedList->m_nextIndex = RESOURCE_ID_LISTS + 3;
    ms_pStartRequestedList->m_prevIndex = -1;
    ms_pEndRequestedList->m_nextIndex = -1;
    ms_pEndRequestedList->m_prevIndex = RESOURCE_ID_LISTS + 2;

    ms_oldSectorX = 0;
    ms_oldSectorY = 0;

    // the models CModelInfo::Initialise adds itself (MODELID_CAR_DOOR to MODELID_BODYPART_2) are always loaded
    ms_aInfoForModel[374].SetStatus(STRINFO_LOADED);
    ms_aInfoForModel[375].SetStatus(STRINFO_LOADED);
    ms_aInfoForModel[376].SetStatus(STRINFO_LOADED);
    ms_aInfoForModel[377].SetStatus(STRINFO_LOADED);
    ms_aInfoForModel[378].SetStatus(STRINFO_LOADED);
    ms_aInfoForModel[379].SetStatus(STRINFO_LOADED);
    ms_aInfoForModel[380].SetStatus(STRINFO_LOADED);
    ms_aInfoForModel[381].SetStatus(STRINFO_LOADED);

    ms_streamingBufferSize = 0;
    ms_disableStreaming = false;
    ms_memoryUsed = 0;
    ms_channelError = -1;
    ms_bLoadingBigModel = false;
    ms_bEnableRequestListPurge = true;
    m_bStreamHarvesterModelsThisFrame = false;
    m_bHarvesterModelsRequested = false;

    ms_channel[0].status = STATUS_IDLE;
    ms_channel[1].status = STATUS_IDLE;

    for (i = 0; i < 16; i++)
    {
        ms_channel[0].currentLoading[i] = -1;
        ms_channel[1].currentLoading[i] = -1;
    }

    // what's already loaded (the level's model and texture files) stays loaded
    for (i = 0; i < NUM_MODEL_INFOS; i++)
    {
        CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(i);
        if (pModelInfo && pModelInfo->GetRwObject())
        {
            CAtomicModelInfo *pAtomicModelInfo = pModelInfo->AsAtomicModelInfoPtr();
            ms_aInfoForModel[i].ClearFlags();
            ms_aInfoForModel[i].SetFlag(STRFLAG_DONTDELETE);
            ms_aInfoForModel[i].SetStatus(STRINFO_LOADED);
            if (pAtomicModelInfo)
                pAtomicModelInfo->SetAlpha(255);
        }
    }

    for (i = 0; i < TXDSTORE_SIZE; i++)
    {
        if (CTxdStore::IsValidSlot(i) && CTxdStore::GetTxd(i))
            ms_aInfoForModel[i + RESOURCE_ID_TXD].SetStatus(STRINFO_LOADED);
    }

    ms_vehiclesLoaded.Clear();
    ms_numPedsLoaded = 0;

    for (i = 0; i < 8; i++)
        ms_pedsLoaded[i] = -1;

    for (i = 0; i < POPCYCLE_TYPEGROUPS; i++)
        ms_NextPedToLoadFromGroup[i] = 0;

    ms_pExtraObjectsDir = new CDirectory(550);
    ms_currentZoneType = -1;
    ms_lastCullZone = -1;
    ms_numPriorityRequests = 0;

    LoadCdDirectory();

    if (ms_streamingBufferSize & 1)
        ms_streamingBufferSize++;

    // two buffers (one per channel) of half the largest file's sectors each, rounded up to even; sectors are 2048 bytes
    ms_pStreamingBuffer[0] = (char *)CMemoryMgr::MallocAlign(ms_streamingBufferSize * CDSTREAM_SECTOR_SIZE, CDSTREAM_SECTOR_SIZE, 0);
    ms_streamingBufferSize /= 2;
    ms_pStreamingBuffer[1] = ms_pStreamingBuffer[0] + ms_streamingBufferSize * CDSTREAM_SECTOR_SIZE;

    // sa-mp: streaming budget scaled by physical memory
    ms_memoryAvailable = NetGetStreamingBudget();
    desiredNumVehiclesLoaded = 22;

    ms_rwObjectInstances.Init(1000);

    ms_bIsInitialised = true;
}

void CVehicleModelInfo::SetupCommonData()
{
    LoadVehicleColours();
    CLoadingScreen::NewChunkLoaded();

    LoadVehicleUpgrades();
    CLoadingScreen::NewChunkLoaded();

    LoadEnvironmentMaps();
    CLoadingScreen::NewChunkLoaded();

    int32 txdSlot = CTxdStore::FindTxdSlot("vehicle");
    if (txdSlot == -1)
        txdSlot = CTxdStore::AddTxdSlot("vehicle");
    CTxdStore::LoadTxd(txdSlot, "MODELS\\GENERIC\\VEHICLE.TXD");
    CTxdStore::AddRef(txdSlot);

    if (txdSlot != -1)
        vehicleTxd = CTxdStore::GetTxd(txdSlot);
    ms_pLightsTexture = RwTexDictionaryFindNamedTexture(vehicleTxd, "vehiclelights128");
    ms_pLightsOnTexture = RwTexDictionaryFindNamedTexture(vehicleTxd, "vehiclelightson128");

    CLoadingScreen::NewChunkLoaded();

    CVehicleStructure::m_pInfoPool = new CPool<CVehicleStructure, CVehicleStructure>(NUM_VEHICLE_STRUCTURES, "VehicleStruct");

    CCarFXRenderer::InitialiseDirtTexture();
}

void CStreaming::Init()
{
    Init2();
}

void CFileLoader::LoadLevel(const char *pDatFilename)
{
    s_native fd;
    char *pLine;
    char filename[64];
    char *pFilename;
    RwTexDictionary *pCurrentTxd = RwTexDictionaryGetCurrent();
    RwTexDictionary *pTxd;
    bool startedLoadingIPLs = false;

    if (pCurrentTxd == NULL)
    {
        pCurrentTxd = RwTexDictionaryCreate();
        RwTexDictionarySetCurrent(pCurrentTxd);
    }

    fd = CFileMgr::OpenFile(pDatFilename, "r");

    while ((pLine = LoadLine(fd)) != NULL)
    {
        if (*pLine == '#')
            continue;

        if (!strncmp("EXIT", pLine, 4))
            break;

        if (!strncmp("TEXDICTION", pLine, 10))
        {
            strcpy(filename, pLine + 11);
            LoadingScreenLoadingFile(filename);
            pTxd = LoadTexDictionary(filename);
            AddTexDictionaries(pCurrentTxd, pTxd);
            RwTexDictionaryDestroy(pTxd);
        }
        else if (!strncmp("IMG", pLine, 3))
        {
            pFilename = pLine + 4;
            if (strcmp(pFilename, "MODELS\\GTA_INT.IMG"))
                CStreaming::AddImageToList(pFilename, true);
        }
        else if (!strncmp("COLFILE", pLine, 7))
        {
            pFilename = pLine + 10;
            LoadingScreenLoadingFile(pFilename);
            LoadCollisionFile(pFilename, LEVEL_GENERIC);
        }
        else if (!strncmp("MODELFILE", pLine, 9))
        {
            pFilename = pLine + 10;
            LoadingScreenLoadingFile(pFilename);
            LoadAtomicFile(pFilename);
        }
        else if (!strncmp("HIERFILE", pLine, 8))
        {
            pFilename = pLine + 9;
            LoadingScreenLoadingFile(pFilename);
            LoadClumpFile(pFilename);
        }
        else if (!strncmp("IDE", pLine, 3))
        {
            pFilename = pLine + 4;
            LoadingScreenLoadingFile(pFilename);
            LoadObjectTypes(pFilename);
        }
        else if (!strncmp("IPL", pLine, 3))
        {
            if (!startedLoadingIPLs)
                MatchAllModelStrings();

            strcpy(filename, pLine + 4);

            if (!startedLoadingIPLs)
            {
                LoadingScreenLoadingFile("Object Data");
                CObjectData::Initialise("DATA\\OBJECT.DAT", false);
                LoadingScreenLoadingFile("Setup vehicle info data");
                CVehicleModelInfo::SetupCommonData();
                LoadingScreenLoadingFile("Streaming Init");
                CStreaming::Init();
                CLoadingScreen::NewChunkLoaded();
                LoadingScreenLoadingFile("Collision");
                CColStore::LoadAllBoundingBoxes();

                for (int32 i = 0; i < NUM_MODEL_INFOS; i++)
                {
                    CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(i);
                    if (pModelInfo)
                        pModelInfo->ConvertAnimFileIndex();
                }

                startedLoadingIPLs = true;
            }

            LoadingScreenLoadingFile(filename);
            LoadScene(filename);
        }
        else if (!strncmp("SPLASH", pLine, 6))
        {
            // the PC version shows no splash screen here
        }
    }

    CFileMgr::CloseFile(fd);

    RwTexDictionarySetCurrent(pCurrentTxd);

    if (startedLoadingIPLs)
    {
        CIplStore::LoadAllRemainingIpls();
        CColStore::BoundingBoxesPostProcess();
        CColStore::RemoveAllCollision();
    }
}
