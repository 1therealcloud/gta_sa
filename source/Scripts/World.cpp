#include "World.h"
#include <string.h>
#include "../Buildings/IplStore.h"
#include "../Clothes/clothes.h"
#include "../Control/carctrl.h"
#include "../Control/cheat.h"
#include "../Control/entryexits.h"
#include "../Control/garages.h"
#include "../Control/pathfind.h"
#include "../Control/restart.h"
#include "../Control/script.h"
#include "../Control/shopping.h"
#include "../Control/tag.h"
#include "../Core/Clock.h"
#include "../Core/KeyGen.h"
#include "../Core/Pad.h"
#include "../Core/Pools.h"
#include "../Core/Stats.h"
#include "../Core/Timer.h"
#include "../Core/Wanted.h"
#include "../Core/World.h"
#include "../Core/localisation.h"
#include "../Core/player.h"
#include "../Effects/fxManager.h"
#include "../FrontEnd/hud.h"
#include "../Maths/Maths.h"
#include "../Maths/Rect.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Objects/CutsceneObject.h"
#include "../Objects/Object.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/population.h"
#include "../Renderer/weather.h"
#include "../Renderer/zonecull.h"
#include "../Text/messages.h"
#include "../Text/text.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Vehicle.h"

#define STUNT_BONUS_VAR_OFFSET (709 * 4)  // 0xa4a474 - 0xa49960

#define SCRIPT_MAX_ENTITIES_FOUND_WORLD 16
#define WORLD_ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))

enum
{
    OBJ_OFFSET = 0x01,       // create_object, not create_object_no_offset
    OBJ_NO_DAMAGE_FX = 0x02, // set_object_collision_damage_effect 0
    OBJ_FROZEN = 0x04,       // freeze_object_position 1
    OBJ_STATIC = 0x08,       // set_object_dynamic 0
    OBJ_PROOF = 0x10,        // set_object_proofs 1 1 1 1 1
    OBJ_HEADING = 0x20,      // set_object_heading
};

struct tWorldObject
{
    const char *pModel;
    float x, y, z;
    float heading;
    UInt8 flags;
};

// INITIAL's doors, posters and shutters, in script order
static const tWorldObject s_initialObjects[] = {
    {"TRDCSGRGDOOR_LVS", 1903.38f, 967.62f, 11.438f, 0.0f, OBJ_HEADING},
    {"MD_POSTER", 2167.82f, -1518.19f, 20.237f, 0.0f, OBJ_HEADING},
    {"CR_DOOR_01", 2322.84f, 8.304f, 25.483f, 0.0f, OBJ_NO_DAMAGE_FX | OBJ_FROZEN},
    {"CR_DOOR_01", 2316.23f, 0.712f, 25.742f, 270.0f, OBJ_HEADING | OBJ_FROZEN | OBJ_NO_DAMAGE_FX},
    {"CR_DOOR_03", 2304.26f, -17.744f, 25.742f, 0.0f, OBJ_FROZEN | OBJ_NO_DAMAGE_FX},
    {"CR_DOOR_03", 2304.26f, -14.583f, 25.742f, 180.0f, OBJ_FROZEN | OBJ_HEADING | OBJ_NO_DAMAGE_FX},
    {"SHUTTER_VEGAS", 1055.63f, 2087.67f, 12.469f, 0.0f, 0},
    {"CR1_DOOR", 2352.85f, -1171.03f, 26.967f, 90.0f, OBJ_OFFSET | OBJ_HEADING | OBJ_STATIC | OBJ_NO_DAMAGE_FX | OBJ_PROOF},
    {"CT_GATEXR", -2179.35f, 661.232f, 50.214f, 0.0f, OBJ_NO_DAMAGE_FX},

    // portakabins
    {"PORTAKABIN", -2108.0f, 155.0f, 34.049f, 178.0f, OBJ_OFFSET | OBJ_HEADING | OBJ_STATIC},
    {"PORTAKABIN", -2089.0f, 172.0f, 34.049f, 267.0f, OBJ_OFFSET | OBJ_HEADING | OBJ_STATIC},
    {"PORTAKABIN", -2069.0f, 229.0f, 35.021f, 270.0f, OBJ_OFFSET | OBJ_HEADING | OBJ_STATIC},
    {"PORTAKABIN", -2077.0f, 271.0f, 33.748f, 0.0f, OBJ_OFFSET | OBJ_HEADING | OBJ_STATIC},
    {"PORTAKABIN", -2096.0f, 261.0f, 34.581f, 264.0f, OBJ_OFFSET | OBJ_HEADING | OBJ_STATIC},
    {"PORTAKABIN", -2129.0f, 306.0f, 33.724f, 0.0f, OBJ_OFFSET | OBJ_HEADING | OBJ_STATIC},

    // flat doors
    {"AD_FLATDOOR", 1833.36f, -1995.45f, 12.5f, 90.0f, OBJ_OFFSET | OBJ_HEADING},
    {"AD_FLATDOOR", 1819.81f, -1994.66f, 12.5f, 0.0f, OBJ_OFFSET},
    {"AD_FLATDOOR", 1827.68f, -1980.0f, 12.5f, 270.0f, OBJ_OFFSET | OBJ_HEADING},
    {"AD_FLATDOOR", 1851.84f, -1990.67f, 12.5f, 0.0f, OBJ_OFFSET},
    {"AD_FLATDOOR", 1867.29f, -1984.96f, 12.5f, 270.0f, OBJ_OFFSET | OBJ_HEADING},
    {"AD_FLATDOOR", 1866.52f, -1998.53f, 12.5f, 90.0f, OBJ_OFFSET | OBJ_HEADING},
    {"AD_FLATDOOR", 1899.75f, -1984.95f, 12.5f, 270.0f, OBJ_OFFSET | OBJ_HEADING},
    {"AD_FLATDOOR", 1914.39f, -1992.82f, 12.5f, 180.0f, OBJ_OFFSET | OBJ_HEADING},
    {"AD_FLATDOOR", 1899.01f, -1998.5f, 12.5f, 90.0f, OBJ_OFFSET | OBJ_HEADING},
    {"AD_FLATDOOR", 1900.89f, -2020.11f, 12.5f, 0.0f, OBJ_OFFSET},
    {"AD_FLATDOOR", 1914.4f, -2020.91f, 12.5f, 180.0f, OBJ_OFFSET | OBJ_HEADING},
    {"AD_FLATDOOR", 1906.54f, -2035.52f, 12.5f, 90.0f, OBJ_OFFSET | OBJ_HEADING},
    {"AD_FLATDOOR", 1851.86f, -2020.14f, 12.5f, 0.0f, OBJ_OFFSET},
    {"AD_FLATDOOR", 1865.42f, -2020.89f, 12.5f, 180.0f, OBJ_OFFSET | OBJ_HEADING},
    {"AD_FLATDOOR", 1857.55f, -2035.52f, 12.5f, 90.0f, OBJ_OFFSET | OBJ_HEADING},

    {"IMY_SHASH_WALL", 2522.01f, -1272.93f, 35.609f, 0.0f, OBJ_NO_DAMAGE_FX | OBJ_FROZEN},
};

// INITIL2's aircraft carrier lifts
static const tWorldObject s_carrierLifts[] = {
    {"CARRIER_LIFT2_SFSE", -1414.45f, 516.453f, 16.688f, 0.0f, OBJ_STATIC | OBJ_NO_DAMAGE_FX | OBJ_PROOF},
    {"CARRIER_LIFT1_SFSE", -1456.72f, 501.297f, 16.953f, 0.0f, OBJ_STATIC | OBJ_NO_DAMAGE_FX | OBJ_PROOF},
};

struct tSearchLight
{
    CVector source;
    CVector pointAt;
    float radius;
    CVector object;
};

// INITIL2's area 51 searchlights, source radius 0.5
static const tSearchLight s_searchLights[] = {
    {CVector(161.513f, 1932.98f, 35.391f), CVector(108.51f, 1917.27f, 17.63f), 12.5f, CVector(103.946f, 1901.05f, 36.246f)},
    {CVector(233.067f, 1934.89f, 33.139f), CVector(180.018f, 1904.21f, 17.255f), 10.5f, CVector(161.962f, 1933.04f, 36.246f)},
    {CVector(266.713f, 1894.98f, 34.139f), CVector(239.08f, 1904.09f, 16.899f), 10.5f, CVector(233.486f, 1934.79f, 36.246f)},
    {CVector(261.97f, 1808.07f, 34.05f), CVector(166.119f, 1857.38f, 16.764f), 10.5f, CVector(267.116f, 1895.24f, 36.246f)},
    {CVector(164.228f, 1837.89f, 34.05f), CVector(191.28f, 1822.46f, 16.83f), 10.5f, CVector(262.145f, 1807.62f, 36.246f)},
    {CVector(103.887f, 1901.06f, 35.723f), CVector(138.07f, 1823.01f, 16.88f), 10.5f, CVector(166.003f, 1849.94f, 36.246f)},
    {CVector(261.97f, 1808.07f, 36.05f), CVector(192.9f, 1809.56f, 16.8f), 10.5f, CVector(113.439f, 1814.41f, 36.246f)},
};

static const char *s_mainEntryExitsOn[] = {
    "CARLS",   "AMMUN1",  "AMMUN2", "AMMUN3", "AMMUN4",  "AMMUN5",  "BARBERS", "BARBER2", "BARBER3", "FDPIZA",
    "FDCHICK", "FDBURG",  "TATTOO", "CSCHP",  "CSSPRT",  "LACS1",   "CLOTHGP", "CSDESGN", "CSEXL",   "GYM1",
    "GYM2",    "GYM3",    "PDOMES", "PDOMES2", "MADDOGS", "MDDOGS", "GANG",    "RCPLAY",  "PAPER",   "ABATOIR",
    "LACRAK",
};

static const char *s_initialEntryExitsOff[] = {
    "FDREST1", "REST2", "DINER1", "DINER2", "TSDINER", "GF1", "GF2", "GF3", "GF4", "GF5", "GF6",
};

struct tGarageType
{
    const char *pName;
    UInt8 type;
};

static const tGarageType s_garageTypes[] = {
    {"HBGDSFS", 19}, {"GHOSTDR", 19}, {"BODLAWN", 38}, {"MODLAST", 36}, {"MDSSFSE", 38}, {"MDS1SFS", 37}, {"VECMOD", 38},
};

static bool s_bPlayerInitDone;
static UInt32 s_nNextStatReset;

// opcode helpers: each mirrors its handler in Control/script*.cpp

static Int32 GetModelIndex(const char *pName)
{
    Int32 index = -1;
    CModelInfo::GetModelInfo(pName, &index);
    return index;
}

static CObject *CreateObject(const char *pModel, const CVector &pos, bool bOffset)
{
    Int32 modelIndex = GetModelIndex(pModel);
    if (modelIndex < 0)
        return NULL;

    CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(modelIndex);
    pModelInfo->SetAlpha(255);
    CObject *pObject = CObject::Create(modelIndex, false);
    pObject->ObjectCreatedBy = MISSION_OBJECT;
    float z = pos.z;
    if (bOffset)
        z += pObject->GetDistanceFromCentreOfMassToBaseOfModel();
    pObject->SetPosition(pos.x, pos.y, z);
    pObject->SetOrientation(0.0f, 0.0f, 0.0f);
    pObject->UpdateRwMatrix();
    pObject->UpdateRwFrame();
    if (pModelInfo->AsLodAtomicModelInfoPtr())
        pObject->SetupBigBuilding();
    CTheScripts::ClearSpaceForMissionEntity(CVector(pos.x, pos.y, z), pObject);
    CWorld::Add(pObject);
    return pObject;
}

static void SetObjectHeading(CObject *pObj, float heading)
{
    CWorld::Remove(pObj);
    if (heading < 0.0f)
        heading += 360.0f;
    if (heading > 360.0f)
        heading -= 360.0f;
    pObj->SetHeading(DEGTORAD(heading));
    pObj->UpdateRwMatrix();
    pObj->UpdateRwFrame();
    CWorld::Add(pObj);
}

static float GetObjectHeading(CObject *pObj)
{
    float heading = RADTODEG(pObj->GetHeading());
    if (heading < 0.0f)
        heading += 360.0f;
    if (heading > 360.0f)
        heading -= 360.0f;
    return heading;
}

static void SetObjectRotation(CObject *pObj, float x, float y, float z)
{
    CWorld::Remove(pObj);
    pObj->SetOrientation(DEGTORAD(x), DEGTORAD(y), DEGTORAD(z));
    pObj->UpdateRwMatrix();
    pObj->UpdateRwFrame();
    CWorld::Add(pObj);
}

static CVector GetOffsetFromObject(CObject *pObj, const CVector &offset)
{
    CVector coors = Multiply3x3(pObj->GetMatrix(), offset);
    coors += pObj->GetPosition();
    return coors;
}

static void SetObjectStatic(CObject *pObj)
{
    if (!pObj->m_nFlags.bIsStatic)
    {
        pObj->SetIsStatic(true);
        pObj->RemoveFromMovingList();
    }
}

static void DisableCollisionDamageEffect(CObject *pObj)
{
    if (pObj->m_nCollisionDamageEffect)
    {
        pObj->m_nStoredCollisionDamageEffect = pObj->m_nCollisionDamageEffect;
        pObj->m_nCollisionDamageEffect = D_EFFECT_NONE;
    }
}

static void ConnectLods(CObject *pObj, CObject *pLod)
{
    CTheScripts::ScriptConnectLodsFunction(CPools::GetObjectPool().GetIndex(pObj), CPools::GetObjectPool().GetIndex(pLod));
    CTheScripts::AddToListOfConnectedLodObjects(pObj, pLod);
}

// create_object_no_offset at another object's position and heading, as the scm builds its lods
static CObject *CreateObjectAtObject(const char *pModel, CObject *pAt)
{
    CVector pos = pAt->GetPosition();
    float heading = GetObjectHeading(pAt);
    CObject *pObj = CreateObject(pModel, pos, false);
    if (pObj)
        SetObjectHeading(pObj, heading);
    return pObj;
}

static CObject *CreateObjectAtOffset(const char *pModel, CObject *pFrom, const CVector &offset)
{
    CVector pos = GetOffsetFromObject(pFrom, offset);
    float heading = GetObjectHeading(pFrom);
    CObject *pObj = CreateObject(pModel, pos, false);
    if (pObj)
        SetObjectHeading(pObj, heading);
    return pObj;
}

static CObject *CreateWorldObject(const tWorldObject &def)
{
    CObject *pObj = CreateObject(def.pModel, CVector(def.x, def.y, def.z), (def.flags & OBJ_OFFSET) != 0);
    if (!pObj)
        return NULL;
    if (def.flags & OBJ_HEADING)
        SetObjectHeading(pObj, def.heading);
    if (def.flags & OBJ_STATIC)
        SetObjectStatic(pObj);
    if (def.flags & OBJ_NO_DAMAGE_FX)
        DisableCollisionDamageEffect(pObj);
    if (def.flags & OBJ_FROZEN)
    {
        pObj->m_nPhysicalFlags.bInfiniteMass = true;
        pObj->m_nPhysicalFlags.bCoorsFrozenByScript = true;
    }
    if (def.flags & OBJ_PROOF)
    {
        pObj->m_nPhysicalFlags.bNotDamagedByBullets = true;
        pObj->m_nPhysicalFlags.bNotDamagedByFlames = true;
        pObj->m_nPhysicalFlags.bIgnoresExplosions = true;
        pObj->m_nPhysicalFlags.bNotDamagedByCollisions = true;
        pObj->m_nPhysicalFlags.bNotDamagedByMelee = true;
    }
    return pObj;
}

static void SetVisibilityOfClosestObjectOfType(const CVector &pos, float radius, const char *pModel, bool bVisible)
{
    Int32 modelIndex = GetModelIndex(pModel);
    if (modelIndex < 0)
        return;

    Int16 numEntities;
    CEntity *apEntities[SCRIPT_MAX_ENTITIES_FOUND_WORLD];
    CWorld::FindObjectsOfTypeInRange(modelIndex, pos, radius, true, &numEntities, SCRIPT_MAX_ENTITIES_FOUND_WORLD,
                                     apEntities, true, false, false, true, true);
    if (numEntities == 0)
        CWorld::FindLodOfTypeInRange(modelIndex, pos, radius, true, &numEntities, SCRIPT_MAX_ENTITIES_FOUND_WORLD,
                                     apEntities);

    CEntity *pClosest = NULL;
    float closestDist = radius * 2.0f;
    for (Int16 i = 0; i < numEntities; i++)
    {
        float dist = (apEntities[i]->GetPosition() - pos).Magnitude();
        if (dist < closestDist)
        {
            closestDist = dist;
            pClosest = apEntities[i];
        }
    }
    if (pClosest)
    {
        pClosest->m_nFlags.bUsesCollision = bVisible;
        pClosest->m_nFlags.bIsVisible = bVisible;
        CTheScripts::AddToInvisibilitySwapArray(pClosest, bVisible);
    }
}

static void ChangeGarageType(const char *pName, UInt8 type)
{
    char name[16];
    strncpy(name, pName, sizeof(name));
    Int16 index = CGarages::FindGarageIndex(name);
    if (index >= 0)
        CGarages::ChangeGarageType(index, type, 0);
}

static void PrintWithNumbers(const char *pLabel, UInt32 duration, UInt16 colour, Int32 n1, Int32 n2 = -1, Int32 n3 = -1,
                             Int32 n4 = -1, Int32 n5 = -1, Int32 n6 = -1)
{
    CMessages::AddMessageWithNumber(TheText.Get(pLabel), duration, colour, n1, n2, n3, n4, n5, n6,
                                    CTheScripts::bAddNextMessageToPreviousBriefs);
    CTheScripts::bAddNextMessageToPreviousBriefs = true;
}

static void RegisterStat(UInt16 index, float value)
{
    CStats::SetNewRecordStat(index, value);
    CStats::DisplayScriptStatUpdateMessage(true, index, value);
}

bool CScriptWorld::IsStuntBonusEnabled()
{
    return *(Int32 *)&CTheScripts::ScriptSpace[STUNT_BONUS_VAR_OFFSET] > 0;
}

void CScriptWorld::Init()
{
    s_bPlayerInitDone = false;
    s_nNextStatReset = 0;

    InitMain();
    InitInitial();
    InitInitil2();

    // MAIN, after the missions
    CRect tagArea(-3000.0f, -3000.0f, 3000.0f, 3000.0f);
    CTagManager::SetAlphaInArea(tagArea, 255);
    CHud::bScriptDontDisplayAreaName = true;
    CWeather::ForceWeatherNow(14);

    // no ambient traffic or peds anywhere
    ThePaths.SwitchRoadsOffInArea(-100000.0f, 100000.0f, -100000.0f, 100000.0f, -100000.0f, 100000.0f, true, true, false);
    ThePaths.SwitchPedRoadsOffInArea(-100000.0f, 100000.0f, -100000.0f, 100000.0f, -100000.0f, 100000.0f, true, false);
    CCarCtrl::CarDensityMultiplier = 0.0f;
    CPopulation::PedDensityMultiplier = 0.0f;

    InitPlayer();
}

void CScriptWorld::InitMain()
{
    CWanted::SetMaximumWantedLevel(0);
    CClock::SetGameClock(1, 0, 0);
    CCarCtrl::CarDensityMultiplier = 0.0f;
    CPopulation::PedDensityMultiplier = 0.0f;

    CStats::SetStatValue(BODY_MUSCLE, 0.0f);
    CStats::SetStatValue(STAMINA, 999.0f);
    CStats::SetStatValue(UNDERWATER_BREATH_STAMINA, 999.0f);
    CStats::SetStatValue(FAT, 0.0f);
    CStats::SetStatValue(DRIVING_SKILL, 0.0f);
    CStats::SetStatValue(CITIES_PASSED, 4.0f);
    CStats::SetStatValue(RESPECT, 0.0f);
    CStats::SetStatValue(SEX_APPEAL_CLOTHES, 10.0f);

    CPad::GetPad(0)->bDisablePlayerDisplayVitalStats = TRUE;

    for (UInt32 i = 0; i < WORLD_ARRAY_SIZE(s_mainEntryExitsOn); i++)
        CEntryExitManager::SetEnabledByName(s_mainEntryExitsOn[i], true);

    CCullZones::bMilitaryZonesDisabled = true;
    CObject::bAircraftCarrierSamSiteDisabled = true;
    CObject::bArea51SamSiteDisabled = true;

    // grove street
    ThePaths.SwitchRoadsOffInArea(2430.0f, 2500.0f, -1677.0f, -1653.0f, 0.0f, 20.0f, true, true, false);

    // san fierro crack factory, intact
    CIplStore::RequestIplAndIgnore(CIplStore::FindIplSlot("CRACK"));
    SetVisibilityOfClosestObjectOfType(CVector(-2166.86f, -236.5f, 40.86f), 40.0f, "CRACKFACT_SFS", true);
    SetVisibilityOfClosestObjectOfType(CVector(-2185.49f, -215.55f, 34.31f), 40.0f, "CF_EXT_DEM_SFS", false);
    SetVisibilityOfClosestObjectOfType(CVector(-2166.86f, -236.5f, 40.86f), 40.0f, "LODCRACKFACT_SFS", true);
    SetVisibilityOfClosestObjectOfType(CVector(-2185.49f, -215.55f, 34.31f), 40.0f, "LODEXT_DEM_SFS", false);
}

void CScriptWorld::InitInitial()
{
    char garage[16] = "CN2GAR2";
    Int16 garageIndex = CGarages::FindGarageIndex(garage);
    if (garageIndex >= 0)
        CGarages::DeActivateGarage(garageIndex);

    CRestart::AddHospitalRestartPoint(CVector(2488.56f, -1666.86f, 12.8757f), 200.0f, 0);

    CObject *pObj;
    for (UInt32 i = 0; i < WORLD_ARRAY_SIZE(s_initialObjects); i++)
    {
        CreateWorldObject(s_initialObjects[i]);

        // the casino door sits in the four dragons interior, right after the portakabins
        if (i == 14)
        {
            pObj = CreateObject("AB_CASDORLOK", CVector(2168.64f, 1619.43f, 1000.3f), false);
            if (pObj)
            {
                pObj->SetAreaCode(1);
                SetObjectHeading(pObj, 270.0f);
            }
        }
    }

    // san fierro tower crane
    CObject *pCraneA = CreateObject("TWRCRANE_M_04", CVector(-2080.44f, 256.015f, 66.869f), false);
    CObject *pCraneB = CreateObject("TWRCRANE_M_01", CVector(-2080.44f, 256.007f, 99.408f), false);
    CreateObject("TWRCRANE_M_02", CVector(-2080.44f, 296.46f, 102.861f), false);
    if (pCraneA && pCraneB)
    {
        CObject *pLodA = CreateObjectAtObject("LODCRANE_M_04", pCraneA);
        CObject *pLodB = CreateObjectAtObject("LODCRANE_M_01", pCraneB);
        if (pLodA)
            ConnectLods(pCraneA, pLodA);
        if (pLodB)
            ConnectLods(pCraneB, pLodB);
    }

    // san fierro docks magnet crane
    CObject *pMagnoA = CreateObject("MAGNOCRANE_01", CVector(-1547.98f, 123.988f, 26.933f), false);
    if (pMagnoA)
    {
        SetObjectHeading(pMagnoA, 45.0f);
        CObject *pMagnoB = CreateObject("MAGNOCRANE_02", GetOffsetFromObject(pMagnoA, CVector(0.0f, 0.0f, 0.0f)), false);
        if (pMagnoB)
        {
            SetObjectHeading(pMagnoB, 140.0f);
            float heading = GetObjectHeading(pMagnoB);
            CObject *pMagnoC =
                CreateObject("MAGNOCRANE_03", GetOffsetFromObject(pMagnoB, CVector(0.0f, -2.185f, 8.51f)), false);
            if (pMagnoC)
            {
                SetObjectRotation(pMagnoC, 15.0f, 0.0f, heading);

                CObject *pLodA = CreateObjectAtObject("LODNOCRANE_01", pMagnoA);
                CObject *pLodB = CreateObjectAtObject("LODNOCRANE_02", pMagnoB);
                CObject *pLodC = CreateObjectAtObject("LODNOCRANE_03", pMagnoC);
                if (pLodC)
                    SetObjectRotation(pLodC, 15.0f, 0.0f, GetObjectHeading(pMagnoC));
                if (pLodA)
                    ConnectLods(pMagnoA, pLodA);
                if (pLodB)
                    ConnectLods(pMagnoB, pLodB);
                if (pLodC)
                    ConnectLods(pMagnoC, pLodC);
            }
        }
    }

    // hunter quarry crane
    CObject *pQuarryBase = CreateObject("QUARRY_CRANEBASE", CVector(709.45f, 915.93f, -19.66f), false);
    if (pQuarryBase)
    {
        SetObjectHeading(pQuarryBase, 135.0f);
        CObject *pQuarryCrane = CreateObjectAtOffset("QUARRY_CRANE", pQuarryBase, CVector(0.0f, 0.0f, 4.069f));
        if (pQuarryCrane)
        {
            float heading = GetObjectHeading(pQuarryCrane);
            CObject *pQuarryArm = CreateObjectAtOffset("QUARRY_CRANEARM", pQuarryCrane, CVector(0.0f, 0.0f, 1.021f));
            if (pQuarryArm)
                SetObjectRotation(pQuarryArm, 0.0f, 45.0f, heading);
        }
    }

    // las venturas tower crane
    pCraneA = CreateObject("TWRCRANE_M_04", CVector(2399.2f, 1879.14f, 37.55f), false);
    if (pCraneA)
    {
        SetObjectHeading(pCraneA, 0.0f);
        pCraneB = CreateObjectAtOffset("TWRCRANE_M_01", pCraneA, CVector(0.0f, 0.0f, 32.521f));
        if (pCraneB)
        {
            CreateObjectAtOffset("TWRCRANE_M_02", pCraneB, CVector(0.0f, 20.0f, 3.789f));
            CObject *pLodA = CreateObjectAtObject("LODCRANE_M_04", pCraneA);
            CObject *pLodB = CreateObjectAtObject("LODCRANE_M_01", pCraneB);
            if (pLodA)
                ConnectLods(pCraneA, pLodA);
            if (pLodB)
                ConnectLods(pCraneB, pLodB);
        }
    }

    for (UInt32 i = 0; i < WORLD_ARRAY_SIZE(s_garageTypes); i++)
        ChangeGarageType(s_garageTypes[i].pName, s_garageTypes[i].type);

    for (UInt32 i = 0; i < WORLD_ARRAY_SIZE(s_initialEntryExitsOff); i++)
        CEntryExitManager::SetEnabledByName(s_initialEntryExitsOff[i], false);
}

void CScriptWorld::InitInitil2()
{
    for (UInt32 i = 0; i < WORLD_ARRAY_SIZE(s_carrierLifts); i++)
        CreateWorldObject(s_carrierLifts[i]);

    for (UInt32 i = 0; i < WORLD_ARRAY_SIZE(s_searchLights); i++)
    {
        const tSearchLight &light = s_searchLights[i];
        Int32 lightIndex = CTheScripts::AddScriptSearchLight(light.source.x, light.source.y, light.source.z, NULL,
                                                             light.pointAt.x, light.pointAt.y, light.pointAt.z,
                                                             light.radius, 0.5f);
        CObject *pBulb = CreateObject("A51_SPOTBULB", light.object, false);
        CObject *pHousing = CreateObject("A51_SPOTHOUSING", light.object, false);
        CObject *pBase = CreateObject("A51_SPOTBASE", light.object, false);
        if (!pBulb || !pHousing || !pBase)
            continue;

        CTheScripts::AttachSearchlightToSearchlightObject(lightIndex, pBase, pHousing, pBulb, 0.0f, 1.181f, 0.768f);
        pBulb->m_fHealth = 5000.0f;
        pBulb->m_nPhysicalFlags.bOnlyDamagedByPlayer = TRUE;

        // the effect shot lights play, attached to the bulb
        RwV3d fxPos = {0.0f, 1.181f, 0.768f};
        if (!pBulb->GetRwObject())
            pBulb->CreateRwObject();
        RwMatrix *pParentMat = pBulb->GetRwMatrix();
        if (pParentMat)
        {
            char fxName[] = "SHOOTLIGHT";
            FxSystem_c *pFx = g_fxMan.CreateFxSystem(fxName, &fxPos, pParentMat, true);
            if (pFx)
                CTheScripts::AddScriptEffectSystem(pFx);
        }
    }
}

// MAIN's block for a playing player: default clothes, max health and the wanted multiplier
void CScriptWorld::InitPlayer()
{
    CPlayerInfo *pPlayer = &CWorld::Players[0];
    if (s_bPlayerInitDone || !pPlayer->pPed || pPlayer->PlayerState != CPlayerInfo::PLAYERSTATE_PLAYING)
        return;
    s_bPlayerInitDone = true;

    static const char *s_clothes[][2] = {
        {"VEST", "VEST"}, {"JEANSDENIM", "JEANS"}, {"SNEAKERBINCBLK", "SNEAKER"}, {"PLAYER_FACE", "HEAD"}};
    static const Int32 s_clothesTypes[] = {0, 2, 3, 1};
    for (UInt32 i = 0; i < WORLD_ARRAY_SIZE(s_clothesTypes); i++)
    {
        pPlayer->PlayerPedData.m_pClothes->SetTextureAndModel(s_clothes[i][0], s_clothes[i][1], s_clothesTypes[i]);
        CShopping::SetPlayerHasBought(CKeyGen::GetUppercaseKey(s_clothes[i][0]));
    }

    pPlayer->MaxHealth += 100;
    pPlayer->pPed->m_nHealth = pPlayer->MaxHealth;
    CClothes::RebuildPlayer(pPlayer->pPed);
    CShopping::StoreClothesState();

    FindPlayerWanted(0)->m_fMultiplier = 0.0f;
}

void CScriptWorld::Process()
{
    InitPlayer();
    ProcessStatReset();
    ProcessStuntBonus();
}

// keeps the player thin and unmuscled, every 100ms
void CScriptWorld::ProcessStatReset()
{
    if (CTimer::m_snTimeInMilliseconds < s_nNextStatReset)
        return;
    s_nNextStatReset = CTimer::m_snTimeInMilliseconds + 100;

    if (CWorld::Players[0].PlayerState != CPlayerInfo::PLAYERSTATE_PLAYING)
        return;

    CStats::SetStatValue(FAT, 0.0f);
    CStats::SetStatValue(BODY_MUSCLE, 0.0f);
    CHud::SetHelpMessage(NULL, true, false, false);
}

// HJ: the insane stunt and wheelie bonuses. the engine has no native stunt bonus (stunts.cpp is empty)

enum
{
    HJ_IDLE,
    HJ_IN_AIR,
};

static Int32 s_hjState = HJ_IDLE;
static Int32 s_hjVehicle = -1;
static Int32 s_hjFrames;            // $1301
static bool s_hjStarted;            // $1291
static bool s_hjUpsideDown;         // $1295
static Int32 s_hjFlips;             // $1296
static float s_hjHeading;           // $1314
static float s_hjLastHeading;       // $1315
static float s_hjRotation;          // $1318
static Int32 s_hjSpins;             // $1300
static CVector s_hjStart;           // $1308-$1310
static float s_hjZ;                 // $1307
static float s_hjMaxZ;              // $1304
static bool s_hjPassengerSaid;      // $1340
static Int32 s_hjTwoWheelFeet;      // $1322, which the scm's metric message prints stale

static CVehicle *GetHJVehicle()
{
    return s_hjVehicle >= 0 ? CPools::GetVehiclePool().GetAt(s_hjVehicle) : NULL;
}

static bool IsCarInAirProper(CVehicle *pVehicle)
{
    for (Int32 i = 0; i < pVehicle->m_nNoOfCollisionRecords; i++)
    {
        CEntity *pEntity = pVehicle->m_aCollisionRecordPtrs[i];
        if (pEntity && (pEntity->GetIsTypeBuilding() || pEntity->GetIsTypeVehicle()))
            return false;
    }
    return true;
}

static float GetCarHeading(CVehicle *pVehicle)
{
    float heading = RADTODEG(pVehicle->GetHeading());
    if (heading < 0.0f)
        heading += 360.0f;
    if (heading > 360.0f)
        heading -= 360.0f;
    return heading;
}

static bool IsCarDead(CVehicle *pVehicle)
{
    if (!pVehicle)
        return true;
    if (pVehicle->GetStatus() == STATUS_WRECKED)
        return true;
    return pVehicle->m_nVehicleFlags.bIsDrowning;
}

static void ProcessWheelieStats(CPlayerInfo *pPlayer)
{
    Int32 twoWheelsTime = pPlayer->nBestCarTwoWheelsTimeMs;
    float twoWheelsDist = pPlayer->fBestCarTwoWheelsDistM;
    Int32 wheelieTime = pPlayer->nBestBikeWheelieTimeMs;
    float wheelieDist = pPlayer->fBestBikeWheelieDistM;
    Int32 stoppieTime = pPlayer->nBestBikeStoppieTimeMs;
    float stoppieDist = pPlayer->fBestBikeStoppieDistM;
    pPlayer->nBestCarTwoWheelsTimeMs = 0;
    pPlayer->fBestCarTwoWheelsDistM = 0.0f;
    pPlayer->nBestBikeWheelieTimeMs = 0;
    pPlayer->fBestBikeWheelieDistM = 0.0f;
    pPlayer->nBestBikeStoppieTimeMs = 0;
    pPlayer->fBestBikeStoppieDistM = 0.0f;

    if (twoWheelsDist > 0.0f)
    {
        twoWheelsTime /= 1000;
        Int32 dist = (Int32)twoWheelsDist;
        Int32 bonus = (twoWheelsTime + dist) / 2;
        pPlayer->Score += bonus;
        if (!CLocalisation::Metric())
            s_hjTwoWheelFeet = (Int32)(twoWheelsDist / 0.3f);
        PrintWithNumbers("WHEEL02", 3000, 1, bonus, s_hjTwoWheelFeet, twoWheelsTime);
    }

    if (wheelieDist > 0.0f)
    {
        wheelieTime /= 1000;
        Int32 dist = (Int32)wheelieDist;
        Int32 frac = (Int32)((wheelieDist - (float)dist) * 100.0f);
        Int32 bonus = dist * 2 / 5 / 2;
        pPlayer->Score += bonus;
        if (CLocalisation::Metric())
            PrintWithNumbers("WHEEL06", 3000, 1, bonus, dist, frac, wheelieTime);
        else
            PrintWithNumbers("WHEEL07", 3000, 1, bonus, (Int32)(wheelieDist / 0.3f), wheelieTime);
    }

    if (stoppieDist > 0.0f)
    {
        stoppieTime /= 1000;
        Int32 dist = (Int32)stoppieDist;
        Int32 frac = (Int32)((stoppieDist - (float)dist) * 100.0f);
        Int32 bonus = dist / 2;
        pPlayer->Score += bonus;
        if (CLocalisation::Metric())
            PrintWithNumbers("WHEEL11", 3000, 1, bonus, dist, frac, stoppieTime);
        else
            PrintWithNumbers("WHEEL12", 3000, 1, bonus, (Int32)(stoppieDist / 0.3f), stoppieTime);
    }
}

// the jump loop's part before its wait
static void HJSample(CVehicle *pVehicle)
{
    s_hjFrames++;
    CVector pos = pVehicle->GetPosition();
    s_hjZ = pos.z;
    s_hjLastHeading = s_hjHeading;
    if (!s_hjStarted)
    {
        s_hjLastHeading = GetCarHeading(pVehicle);
        s_hjStart = pos;
        s_hjStarted = true;
    }
}

static void HJFinish(CPlayerInfo *pPlayer, CVehicle *pVehicle)
{
    Int32 distance = 0;      // $1299
    Int32 distanceFrac = 0;  // $1298
    Int32 height = 0;        // $1292
    Int32 heightFrac = 0;    // $1297

    if (s_hjStarted)
    {
        CVector pos = pVehicle->GetPosition();
        float dist = (CVector2D(pos) - CVector2D(s_hjStart)).Magnitude();
        RegisterStat(MAX_JUMP_DISTANCE, dist);
        distance = (Int32)dist;
        s_hjMaxZ -= s_hjStart.z;
        RegisterStat(MAX_JUMP_HEIGHT, s_hjMaxZ);
        height = (Int32)s_hjMaxZ;
        distanceFrac = (Int32)((dist - (float)distance) * 100.0f);
        s_hjMaxZ -= (float)height;
        heightFrac = (Int32)(s_hjMaxZ * 100.0f);
        RegisterStat(MAX_JUMP_FLIPS, (float)s_hjFlips);
        RegisterStat(MAX_JUMP_SPINS, (float)s_hjSpins);
    }

    // the scm tests the height's fraction here, so this one never counts
    Int32 stunts = 0;
    if (s_hjMaxZ > 4.0f)
        stunts++;
    if (distance > 40)
        stunts++;
    if (s_hjFlips > 1)
        stunts++;
    if (s_hjSpins > 360)
        stunts++;
    if (stunts <= 0)
        return;

    Int32 bonus = s_hjFlips * 180 + s_hjSpins + distance * 6 + height * 45;
    bonus = bonus * stunts / 3 / 5;
    pPlayer->Score += bonus;

    static const char *s_labels[] = {"HJ_IS", "HJ_DIS", "HJ_TIS", "HJ_QIS"};
    if (stunts <= 4)
    {
        PrintWithNumbers(s_labels[stunts - 1], 2000, 1, bonus);
        RegisterStat(BEST_STUNT, (float)(stunts * 2 - 1));
    }

    if (CLocalisation::Metric())
        PrintWithNumbers("HJSTAT", 5000, 5, distance, distanceFrac, height, heightFrac, s_hjFlips, s_hjSpins);
    else
        PrintWithNumbers("HJSTATF", 5000, 5, (Int32)(distance / 0.3f), (Int32)(height / 0.3f), s_hjFlips, s_hjSpins);
}

void CScriptWorld::ProcessStuntBonus()
{
    CPlayerInfo *pPlayer = &CWorld::Players[0];
    CPlayerPed *pPed = pPlayer->pPed;

    if (s_hjState == HJ_IN_AIR)
    {
        // the jump loop's part after its wait
        CVehicle *pVehicle = GetHJVehicle();
        if (IsCarDead(pVehicle) || pPlayer->PlayerState != CPlayerInfo::PLAYERSTATE_PLAYING || !pPed ||
            !pPed->m_nPedFlags.bInVehicle)
        {
            s_hjState = HJ_IDLE;
            return;
        }

        bool bUpright = pVehicle->GetMatrix().GetUp().z >= 0.0f;
        if (!bUpright && !s_hjUpsideDown)
            s_hjUpsideDown = true;
        if (bUpright && s_hjUpsideDown)
        {
            s_hjFlips++;
            s_hjUpsideDown = false;
        }

        s_hjHeading = GetCarHeading(pVehicle);
        float turn = s_hjHeading - s_hjLastHeading;
        if (turn > 180.0f)
            turn = 360.0f - turn;
        else if (turn < -180.0f)
            turn = 360.0f + turn;
        if (turn < 0.0f)
            turn = -turn;
        s_hjRotation += turn;
        s_hjSpins = (Int32)s_hjRotation;

        if (s_hjZ > s_hjMaxZ)
            s_hjMaxZ = s_hjZ;
        s_hjZ = 0.0f;

        if (!s_hjPassengerSaid)
        {
            CVector pos = pVehicle->GetPosition();
            if ((CVector2D(s_hjStart) - CVector2D(pos)).Magnitude() > 20.0f)
            {
                CPed *pPassenger = pVehicle->PickRandomPassenger();
                if (pPassenger)
                    pPassenger->Say(37, 0, 1.0f, FALSE, FALSE, FALSE);
                s_hjPassengerSaid = true;
            }
        }

        if (IsCarInAirProper(pVehicle) || s_hjFrames < 10)
        {
            HJSample(pVehicle);
            return;
        }

        s_hjState = HJ_IDLE;
        HJFinish(pPlayer, pVehicle);
        return;
    }

    if (pPlayer->PlayerState != CPlayerInfo::PLAYERSTATE_PLAYING || !pPed)
        return;
    if (CCheat::IsCheatActive(CCheat::STRONGGRIP_CHEAT) || CCheat::IsCheatActive(CCheat::BACKTOTHEFUTURE_CHEAT) ||
        CCheat::IsCheatActive(CCheat::FLYINGFISH_CHEAT))
        return;
    if (!pPed->m_nPedFlags.bInVehicle || !pPed->m_pMyVehicle)
        return;

    CVehicle *pVehicle = pPed->m_pMyVehicle;
    if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_TRAIN)
        return;
    if (pVehicle->GetVehicleAppearance() == APR_PLANE || pVehicle->GetVehicleAppearance() == APR_HELI ||
        pVehicle->GetVehicleAppearance() == APR_BOAT)
        return;
    if (pVehicle->m_nModelIndex == 539)  // vortex
        return;
    if (CPad::GetPad(0)->DisablePlayerControls & DISABLE_CONTROLS_SCRIPT)
        return;
    if (!IsStuntBonusEnabled())
        return;

    s_hjVehicle = CPools::GetVehiclePool().GetIndex(pVehicle);
    ProcessWheelieStats(pPlayer);

    if (!IsCarInAirProper(pVehicle))
        return;

    s_hjSpins = 0;
    s_hjHeading = 0.0f;
    s_hjFlips = 0;
    s_hjUpsideDown = false;
    s_hjStarted = false;
    s_hjMaxZ = -100.0f;
    s_hjZ = 0.0f;
    s_hjStart = CVector(0.0f, 0.0f, 0.0f);
    s_hjRotation = 0.0f;
    s_hjLastHeading = 0.0f;
    s_hjFrames = 0;
    s_hjPassengerSaid = false;

    HJSample(pVehicle);
    s_hjState = HJ_IN_AIR;
}
