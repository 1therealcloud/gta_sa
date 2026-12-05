#include "vehiclepool.h"
#include "netutil.h"
#include "playerpool.h"
#include "localplayer.h"
#include "guiinterface.h"
#include "remoteplayer.h"
#include "nethooks.h"

#include "../Core/World.h"
#include "../Core/Pools.h"
#include "../Control/carctrl.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Vehicles/Vehicle.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Planes.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/Bike.h"
#include "../Vehicles/train.h"
#include "../Renderer/CustomCarPlateMgr.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/Population.h"
#include "../FrontEnd/Radar.h"
#include "../Renderer/HierarchyIds.h"

#include <string.h>
#include <math.h>

#define VEHICLE_RESPAWN_DELAY 15000
#define VEHICLE_MARKER_RANGE 200.0f
#define UNOCCUPIED_SYNC_RATE 100

CNetVehiclePool::CNetVehiclePool()
{
    memset(m_Vehicles, 0, sizeof(m_Vehicles));
    memset(m_bVehicleSlotState, 0, sizeof(m_bVehicleSlotState));
    memset(m_bIsActive, 0, sizeof(m_bIsActive));
    memset(m_bIsWasted, 0, sizeof(m_bIsWasted));
    memset(m_bWaitingSlot, 0, sizeof(m_bWaitingSlot));
    m_iLastVehicleId = -1;
    m_pLastTrain = nullptr;
}

CNetVehiclePool::~CNetVehiclePool()
{
    for (WORD i = 0; i < MAX_VEHICLES; i++)
        if (m_bVehicleSlotState[i])
            Delete(i);
}

static float DistToLocalPed(CVehicle *pVehicle)
{
    CPlayerPed *pPed = NetGetLocalPed();
    if (!pPed)
        return 99999.0f;
    CVector d = pVehicle->GetPosition() - pPed->GetPosition();
    return sqrtf(d.x * d.x + d.y * d.y + d.z * d.z);
}

static bool IsTrainModel(int iModel)
{
    return iModel == 537 || iModel == 538 || iModel == 569 || iModel == 570;
}

void CNetVehiclePool::ApplyDamage(CVehicle *pVehicle, DWORD dwPanels, DWORD dwDoors, BYTE byteLights, BYTE byteTires)
{
    int type = pVehicle->GetVehicleType();
    if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
    {
        CAutomobile *pCar = (CAutomobile *)pVehicle;
        if (type == VEHICLE_TYPE_CAR || type == VEHICLE_TYPE_PLANE || type == VEHICLE_TYPE_MONSTERTRUCK || type == VEHICLE_TYPE_QUADBIKE)
        {
            if (dwPanels || dwDoors || byteLights)
            {
                pCar->Damage.m_Panels = dwPanels;
                pCar->Damage.m_Door[0] = (uint8)(dwDoors);
                pCar->Damage.m_Door[1] = (uint8)(dwDoors >> 8);
                pCar->Damage.m_Door[2] = (uint8)(dwDoors >> 16);
                pCar->Damage.m_Door[3] = (uint8)(dwDoors >> 24);
                pCar->Damage.m_Lights = byteLights;
                pCar->SetupDamageAfterLoad();
            }
            else if (pCar->Damage.m_Panels || pCar->Damage.m_Lights || pCar->Damage.m_Door[0] || pCar->Damage.m_Door[1] ||
                     pCar->Damage.m_Door[2] || pCar->Damage.m_Door[3])
            {
                pCar->Fix();
            }
        }
    }
    ApplyTires(pVehicle, byteTires);
}

void CNetVehiclePool::ApplyTires(CVehicle *pVehicle, BYTE byteTires)
{
    if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
    {
        CAutomobile *pCar = (CAutomobile *)pVehicle;
        // sa-mp tyre bits are rear right first
        pCar->Damage.m_Wheel[3] = byteTires & 1;
        pCar->Damage.m_Wheel[2] = (byteTires >> 1) & 1;
        pCar->Damage.m_Wheel[1] = (byteTires >> 2) & 1;
        pCar->Damage.m_Wheel[0] = (byteTires >> 3) & 1;
    }
    else if (pVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
    {
        CBike *pBike = (CBike *)pVehicle;
        pBike->m_nWheelStatus[1] = byteTires & 1;
        pBike->m_nWheelStatus[0] = (byteTires >> 1) & 1;
    }
}

void CNetVehiclePool::SetTires(WORD VehicleID, BYTE byteTires)
{
    NetVehicle *nv = GetNetVehicle(VehicleID);
    if (nv && nv->pVehicle)
        ApplyTires(nv->pVehicle, byteTires);
}

#define VEHICLE_CREATE_LIFT 0.25f

bool CNetVehiclePool::Create(NEW_VEHICLE *pNew)
{
    WORD id = pNew->VehicleId;
    int iModel = pNew->iVehicleType;
    CVehicle *pVehicle = nullptr;

    if (IsTrainModel(iModel))
    {
        if (iModel == 569 || iModel == 570)
        {
            // carriages come out of the last engine's chain
            if (m_pLastTrain)
                pVehicle = ((CTrain *)m_pLastTrain)->pLinkedToBackward;
        }
        else
        {
            NetLoadModel(538);
            NetLoadModel(570);
            NetLoadModel(537);
            NetLoadModel(569);
            NetLoadModel(449);
            UInt32 config = iModel == 537 ? 5 : (iModel == 538 ? 3 : 9);
            CTrain *pEngine = nullptr;
            CTrain::CreateMissionTrain(pNew->vecPos, pNew->fRotation > 180.0f, config, &pEngine, nullptr, true);
            pVehicle = pEngine;
        }
        if (pVehicle)
        {
            if (pVehicle->pDriver)
            {
                CPed *pDriver = pVehicle->pDriver;
                pVehicle->RemoveDriver(false);
                CPopulation::RemovePed(pDriver);
            }
            m_pLastTrain = pVehicle;
        }
    }
    else
    {
        CVector pos = pNew->vecPos;
        pVehicle = CCarCtrl::CreateCarForScript(iModel, pos, false);
        if (pVehicle)
        {
            // set_car_heading
            pVehicle->SetHeading(pNew->fRotation * 3.14159265f / 180.0f);
            pVehicle->UpdateRwMatrix();
            pVehicle->m_eDoorLockState = CARLOCK_UNLOCKED;
            pVehicle->nBodyDirtLevel = 0.0f;
            // set_petrol_tank_weakpoint 0, set_car_hydraulics 0, set_can_burst_car_tyres 0
            pVehicle->m_nVehicleFlags.bPetrolTankIsWeakPoint = false;
            pVehicle->hFlagsLocal &= ~HF_HYDRAULICS_INSTALLED;
            pVehicle->m_nVehicleFlags.bTyresDontBurst = true;
            // lifted a little, except bikes and boats
            if (pVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BIKE && pVehicle->GetBaseVehicleType() != VEHICLE_TYPE_BOAT)
            {
                CVector vecPlace = pNew->vecPos;
                vecPlace.z += VEHICLE_CREATE_LIFT;
                pVehicle->SetPosition(vecPlace);
            }
        }
    }

    if (!pVehicle)
        return false;

    NetVehicle *nv = &m_Vehicles[id];
    memset(nv, 0, sizeof(NetVehicle));
    nv->pVehicle = pVehicle;
    nv->wTrailerID = 0xFFFF;
    nv->wUnoccupiedSyncer = INVALID_PLAYER_ID;
    nv->iObjectiveMarker = -1;
    nv->iMarker = -1;
    nv->iEngineState = -1;
    nv->iLightsState = -1;
    nv->bSiren = pNew->byteAddSiren != 0;

    if (pNew->aColor1 != -1 || pNew->aColor2 != -1)
    {
        if (pNew->aColor1 != -1)
            pVehicle->m_colour1 = (uint8)pNew->aColor1;
        if (pNew->aColor2 != -1)
            pVehicle->m_colour2 = (uint8)pNew->aColor2;
    }
    nv->byteColor1 = pVehicle->m_colour1;
    nv->byteColor2 = pVehicle->m_colour2;

    pVehicle->m_nHealth = pNew->fHealth;
    pVehicle->SetAreaCode(pNew->byteInterior);
    nv->iInterior = pNew->byteInterior;

    ApplyDamage(pVehicle, pNew->dwPanelDamageStatus, pNew->dwDoorDamageStatus, pNew->byteLightDamageStatus,
                pNew->byteTireDamageStatus);
    // mods, paintjob and tuning colours ride on the create, so queued vehicles get them too
    if (pVehicle->GetVehicleType() == VEHICLE_TYPE_CAR)
    {
        for (int i = 0; i < 14; i++)
            if (pNew->byteModSlots[i] && NetLoadModel(pNew->byteModSlots[i] + 999))
                pVehicle->AddVehicleUpgrade(pNew->byteModSlots[i] + 999);
        if (pNew->bytePaintjob)
            pVehicle->SetRemap(pNew->bytePaintjob - 1);
    }
    if (pNew->cColor1 != -1)
        pVehicle->m_colour1 = (uint8)pNew->cColor1;
    if (pNew->cColor2 != -1)
        pVehicle->m_colour2 = (uint8)pNew->cColor2;
    nv->byteColor1 = pVehicle->m_colour1;
    nv->byteColor2 = pVehicle->m_colour2;

    m_bVehicleSlotState[id] = true;
    m_bIsActive[id] = true;
    m_bIsWasted[id] = false;
    UpdateLastVehicleId();
    return true;
}

bool CNetVehiclePool::New(NEW_VEHICLE *pNewVehicle)
{
    WORD id = pNewVehicle->VehicleId;
    if (id >= MAX_VEHICLES)
        return false;

    if (m_bVehicleSlotState[id])
    {
        if (pChatWindow)
            pChatWindow->AddDebugMessage("Warning: vehicle %u was not deleted", id);
        Delete(id);
    }

    int iModel = pNewVehicle->iVehicleType;
    if (!NetIsValidVehicleModel(iModel) || !NetLoadModel(iModel))
    {
        // queue it, ProcessWaitingList retries
        for (int i = 0; i < 100; i++)
        {
            if (!m_bWaitingSlot[i])
            {
                m_WaitingList[i] = *pNewVehicle;
                m_bWaitingSlot[i] = true;
                return true;
            }
        }
        return false;
    }
    return Create(pNewVehicle);
}

void CNetVehiclePool::ProcessWaitingList()
{
    for (int i = 0; i < 100; i++)
    {
        if (!m_bWaitingSlot[i])
            continue;
        int iModel = m_WaitingList[i].iVehicleType;
        if (!NetIsValidVehicleModel(iModel))
        {
            m_bWaitingSlot[i] = false;
            continue;
        }
        if (NetLoadModel(iModel))
        {
            m_bWaitingSlot[i] = false;
            Create(&m_WaitingList[i]);
        }
    }
}

bool CNetVehiclePool::Delete(WORD VehicleID)
{
    if (VehicleID >= MAX_VEHICLES || !m_bVehicleSlotState[VehicleID])
        return false;

    NetVehicle *nv = &m_Vehicles[VehicleID];
    CVehicle *pVehicle = nv->pVehicle;

    if (nv->iMarker != -1)
        CRadar::ClearBlip(nv->iMarker);
    if (nv->iObjectiveMarker != -1)
        CRadar::ClearBlip(nv->iObjectiveMarker);

    if (pVehicle)
    {
        for (int i = 0; i < pVehicle->m_nMaxPassengers; i++)
            if (pVehicle->pPassengers[i])
                pVehicle->RemovePassenger(pVehicle->pPassengers[i]);
        if (pVehicle->pDriver)
            pVehicle->RemoveDriver(false);
        if (pVehicle->m_pVehicleBeingTowed || pVehicle->m_pTowingVehicle)
            pVehicle->BreakTowLink();

        if (pVehicle == m_pLastTrain)
            m_pLastTrain = nullptr;

        int iModel = pVehicle->GetModelIndex();
        if (iModel == 537 || iModel == 538)
        {
            CTrain::RemoveOneMissionTrain((CTrain *)pVehicle);
        }
        else if (iModel != 569 && iModel != 570)
        {
            // delete_car
            CWorld::Remove(pVehicle);
            CWorld::RemoveReferencesToDeletedObject(pVehicle);
            delete pVehicle;
        }
        // carriages go with their engine
    }

    memset(nv, 0, sizeof(NetVehicle));
    m_bVehicleSlotState[VehicleID] = false;
    m_bIsActive[VehicleID] = false;
    m_bIsWasted[VehicleID] = false;
    UpdateLastVehicleId();
    return true;
}

void CNetVehiclePool::UpdateLastVehicleId()
{
    m_iLastVehicleId = -1;
    for (int i = MAX_VEHICLES - 1; i >= 0; i--)
    {
        if (m_bVehicleSlotState[i])
        {
            m_iLastVehicleId = i;
            break;
        }
    }
}

WORD CNetVehiclePool::FindIDFromGtaPtr(CEntity *pGtaVehicle)
{
    if (!pGtaVehicle)
        return 0xFFFF;
    for (int i = 0; i <= m_iLastVehicleId; i++)
        if (m_bVehicleSlotState[i] && (CEntity *)m_Vehicles[i].pVehicle == pGtaVehicle)
            return (WORD)i;
    return 0xFFFF;
}

WORD CNetVehiclePool::FindNearestToLocalPlayerPed()
{
    float fNearest = 10000.0f;
    WORD wNearest = 0xFFFF;
    for (int i = 0; i <= m_iLastVehicleId; i++)
    {
        if (!m_bVehicleSlotState[i] || !m_Vehicles[i].pVehicle || !m_bIsActive[i])
            continue;
        float d = DistToLocalPed(m_Vehicles[i].pVehicle);
        if (d < fNearest)
        {
            fNearest = d;
            wNearest = (WORD)i;
        }
    }
    return wNearest;
}

void CNetVehiclePool::SetForRespawn(WORD VehicleID)
{
    if (!GetSlotState(VehicleID))
        return;
    m_bIsWasted[VehicleID] = true;
    m_bIsActive[VehicleID] = false;
    m_Vehicles[VehicleID].dwWastedTick = NetGetTickCount();
}

void CNetVehiclePool::NotifyVehicleDeath(WORD VehicleID)
{
    SendDestroyNotification(VehicleID);
}

void CNetVehiclePool::SendDestroyNotification(WORD VehicleID)
{
    CLocalPlayer *pLocal = pNetGame ? pNetGame->GetPlayerPool()->GetLocalPlayer() : nullptr;
    if (!pLocal || pLocal->m_wLastVehicleID != VehicleID)
        return;
    RakNet::BitStream bs;
    bs.Write(VehicleID);
    pNetGame->GetRakClient()->RPC(&RPC_VehicleDestroyed, &bs, HIGH_PRIORITY, RELIABLE_SEQUENCED, 0, false);
    pLocal->m_wLastVehicleID = 0xFFFF;
}

void CNetVehiclePool::AssignSpecialParams(WORD VehicleID, BYTE byteObjective, BYTE byteDoorsLocked)
{
    NetVehicle *nv = GetNetVehicle(VehicleID);
    if (!nv || !nv->pVehicle)
        return;
    nv->byteObjective = byteObjective;
    nv->bLocked = byteDoorsLocked != 0;
    nv->pVehicle->m_eDoorLockState = byteDoorsLocked ? CARLOCK_LOCKED : CARLOCK_UNLOCKED;
}

void CNetVehiclePool::LinkToInterior(WORD VehicleID, int iInterior)
{
    NetVehicle *nv = GetNetVehicle(VehicleID);
    if (!nv || !nv->pVehicle)
        return;
    nv->iInterior = iInterior;
    nv->pVehicle->SetAreaCode((uint8)iInterior);
}

void CNetVehiclePool::SetNumberPlate(WORD VehicleID, const char *szPlate)
{
    NetVehicle *nv = GetNetVehicle(VehicleID);
    if (!nv)
        return;
    strncpy(nv->szNumberPlate, szPlate, sizeof(nv->szNumberPlate) - 1);
    nv->szNumberPlate[sizeof(nv->szNumberPlate) - 1] = 0;
    CVehicle *pVehicle = nv->pVehicle;
    if (!pVehicle)
        return;
    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(pVehicle->GetModelIndex());
    if (!pModelInfo || !pModelInfo->CustomCarPlatingAvailable())
        return;

    // the charset plate holds 8 characters, centred like the game's own
    char szText[CARPLATE_NUM_CHARS + 1];
    memset(szText, ' ', CARPLATE_NUM_CHARS);
    szText[CARPLATE_NUM_CHARS] = 0;
    size_t len = strlen(nv->szNumberPlate);
    if (len > CARPLATE_NUM_CHARS)
        len = CARPLATE_NUM_CHARS;
    memcpy(szText + (CARPLATE_NUM_CHARS - len) / 2, nv->szNumberPlate, len);

    // as CVehicle::CustomCarPlate_TextureCreate, the vehicle's own plate texture swapped in at render
    RwTexture *pTex = CCustomCarPlateMgr::CreatePlateTexture(szText, pModelInfo->GetCustomCarPlateDesign());
    if (!pTex)
        return;
    pVehicle->CustomCarPlate_TextureDestroy();
    pVehicle->pCustomPlateTexture = pTex;
}

void CNetVehiclePool::SetParamsEx(WORD VehicleID, const BYTE params[16])
{
    BYTE engine = params[0], lights = params[1], alarm = params[2], doors = params[3];
    BYTE bonnet = params[4], boot = params[5], objective = params[6];
    NetVehicle *nv = GetNetVehicle(VehicleID);
    if (!nv || !nv->pVehicle)
        return;
    CVehicle *pVehicle = nv->pVehicle;
    // 0xFF means unset on the wire
    nv->iEngineState = engine == 0xFF ? -1 : engine;
    nv->iLightsState = lights == 0xFF ? -1 : lights;
    if (alarm <= 1)
    {
        pVehicle->m_nVehicleFlags.bSirenOrAlarm = alarm != 0;
        pVehicle->CarAlarmState = alarm ? 20000 : 0;
    }
    if (params[7] <= 1)
        pVehicle->m_nVehicleFlags.bSirenOrAlarm = params[7] != 0;
    if (doors != 0xFF)
        AssignSpecialParams(VehicleID, objective == 0xFF ? nv->byteObjective : objective, doors);
    else if (objective != 0xFF)
        nv->byteObjective = objective;
    // door ratios only do anything on automobiles (CVehicle::OpenDoor is empty)
    if (bonnet <= 1)
        pVehicle->OpenDoor(nullptr, CAR_BONNET, BONNET, bonnet ? 1.0f : 0.0f, false);
    if (boot <= 1)
        pVehicle->OpenDoor(nullptr, CAR_BOOT, BOOT, boot ? 1.0f : 0.0f, false);
    // driver, passenger, rear left, rear right
    static const int32 doorNodes[4] = {CAR_DOOR_LF, CAR_DOOR_RF, CAR_DOOR_LR, CAR_DOOR_RR};
    for (int i = 0; i < 4; i++)
    {
        if (params[8 + i] <= 1)
            pVehicle->OpenDoor(nullptr, doorNodes[i], (eDoors)(FRONT_LEFT_DOOR + i), params[8 + i] ? 1.0f : 0.0f, false);
        // windows are inverted: 0 is open
        if (params[12 + i] == 0)
            pVehicle->SetWindowOpenFlag((uint8)doorNodes[i]);
        else if (params[12 + i] == 1)
            pVehicle->ClearWindowOpenFlag((uint8)doorNodes[i]);
    }
}

void CNetVehiclePool::UpdateDamage(WORD VehicleID, DWORD dwPanels, DWORD dwDoors, BYTE byteLights, BYTE byteTires)
{
    NetVehicle *nv = GetNetVehicle(VehicleID);
    if (!nv || !nv->pVehicle)
        return;
    ApplyDamage(nv->pVehicle, dwPanels, dwDoors, byteLights, byteTires);
}

void CNetVehiclePool::ProcessMarkers(WORD VehicleID)
{
    NetVehicle *nv = &m_Vehicles[VehicleID];
    CVehicle *pVehicle = nv->pVehicle;
    int iPoolIndex = CPools::GetVehiclePool().GetIndex(pVehicle);

    if (nv->byteObjective)
    {
        if (nv->iMarker != -1)
        {
            CRadar::ClearBlip(nv->iMarker);
            nv->iMarker = -1;
        }
        if (nv->iObjectiveMarker == -1)
        {
            // samp colour 1006: yellow, raw rgba passes through GetRadarTraceColour
            nv->iObjectiveMarker = CRadar::SetEntityBlip(BLIPTYPE_CAR, iPoolIndex, 0xE2C063FF, BLIPDISPLAY_BOTH, (Char *)"");
            CRadar::ChangeBlipDisplay(nv->iObjectiveMarker, BLIPDISPLAY_BOTH);
        }
        return;
    }

    if (nv->iObjectiveMarker != -1)
    {
        CRadar::ClearBlip(nv->iObjectiveMarker);
        nv->iObjectiveMarker = -1;
    }

    bool bOccupied = pVehicle->pDriver != nullptr;
    for (int p = 0; p < pVehicle->m_nMaxPassengers; p++)
        bOccupied = bOccupied || pVehicle->pPassengers[p];
    bool bShow = !bOccupied && DistToLocalPed(pVehicle) < VEHICLE_MARKER_RANGE;
    if (bShow && nv->iMarker == -1)
    {
        // samp colour 1004: faint grey-blue, alpha 0x40
        nv->iMarker = CRadar::SetEntityBlip(BLIPTYPE_CAR, iPoolIndex, 0x89A4C440, BLIPDISPLAY_BLIPONLY, (Char *)"");
    }
    else if (!bShow && nv->iMarker != -1)
    {
        CRadar::ClearBlip(nv->iMarker);
        nv->iMarker = -1;
    }
}

void CNetVehiclePool::Process()
{
    CPlayerPed *pLocalPed = NetGetLocalPed();
    CLocalPlayer *pLocal = pNetGame ? pNetGame->GetPlayerPool()->GetLocalPlayer() : nullptr;
    bool bManual = pNetGame && pNetGame->GetSettings()->bManualVehicleEngineAndLight;
    DWORD dwNow = NetGetTickCount();
    int iUnoccupiedSent = 0;

    for (int i = 0; i <= m_iLastVehicleId; i++)
    {
        if (!m_bVehicleSlotState[i])
            continue;
        NetVehicle *nv = &m_Vehicles[i];
        CVehicle *pVehicle = nv->pVehicle;

        if (m_bIsWasted[i])
        {
            if (dwNow - nv->dwWastedTick > VEHICLE_RESPAWN_DELAY)
                Delete((WORD)i);
            continue;
        }
        if (!m_bIsActive[i] || !pVehicle)
            continue;

        // remote driven vehicles only take damage from their driver's sync
        bool bInvulnerable = pVehicle->pDriver != (CPed *)pLocalPed;
        pVehicle->m_nPhysicalFlags.bNotDamagedByBullets = bInvulnerable;
        pVehicle->m_nPhysicalFlags.bNotDamagedByFlames = bInvulnerable;
        pVehicle->m_nPhysicalFlags.bIgnoresExplosions = bInvulnerable;
        pVehicle->m_nPhysicalFlags.bNotDamagedByCollisions = bInvulnerable;
        pVehicle->m_nPhysicalFlags.bNotDamagedByMelee = bInvulnerable;
        pVehicle->SetCanBeDamaged(!bInvulnerable);

        if (pVehicle->m_nHealth <= 0.0f)
        {
            SendDestroyNotification((WORD)i);
            m_bIsWasted[i] = true;
            nv->dwWastedTick = dwNow;
            continue;
        }

        if (pVehicle->GetVehicleType() != VEHICLE_TYPE_BOAT && pVehicle->m_nPhysicalFlags.bIsInWater &&
            DistToLocalPed(pVehicle) < VEHICLE_MARKER_RANGE)
        {
            SendDestroyNotification((WORD)i);
        }

        if (pVehicle->pDriver)
        {
            nv->bHasBeenDriven = true;
            nv->dwLastDrivenTime = dwNow;
        }

        // unoccupied sync, at most 3 vehicles a frame, each every 100ms
        bool bTowedTrailer = NetIsTrailerModel(pVehicle->GetModelIndex()) && pVehicle->m_pTowingVehicle;
        if (pLocal && !pVehicle->pDriver && !bTowedTrailer && iUnoccupiedSent < 3 &&
            dwNow - nv->dwLastUnoccupiedSync > UNOCCUPIED_SYNC_RATE && pLocal->ProcessUnoccupiedSync((WORD)i, pVehicle))
        {
            nv->dwLastUnoccupiedSync = NetGetTickCount();
            iUnoccupiedSent++;
        }

        // engine and lights
        bool bEngine, bLights;
        if (bManual)
        {
            bEngine = nv->iEngineState > 0;
            bLights = nv->iLightsState > 0;
        }
        else
        {
            bEngine = nv->iEngineState == -1 ? pVehicle->pDriver != nullptr : nv->iEngineState == 1;
            bLights = nv->iLightsState != 0;
        }
        pVehicle->m_nVehicleFlags.bEngineOn = bEngine;
        nv->bEngineOn = bEngine;
        if (!bLights)
        {
            pVehicle->OverrideLights = FORCE_CAR_LIGHTS_OFF;
            pVehicle->m_nVehicleFlags.bLightsOn = false;
        }
        else
        {
            pVehicle->OverrideLights = nv->iLightsState == 1 ? FORCE_CAR_LIGHTS_ON : NO_CAR_LIGHT_OVERRIDE;
        }
        nv->bLightsOn = bLights;

        // colours
        if (nv->bColorChanged && !nv->bInModShop && (pVehicle->m_colour1 != nv->byteColor1 || pVehicle->m_colour2 != nv->byteColor2))
        {
            pVehicle->m_colour1 = nv->byteColor1;
            pVehicle->m_colour2 = nv->byteColor2;
            nv->bColorChanged = false;
        }

        ProcessMarkers((WORD)i);
    }
}

// as sa-mp's siren override: a vehicle added with a siren gets one whatever its model
bool NetHook_VehicleHasSiren(const CVehicle *pVehicle)
{
    if (!pNetGame || !pNetGame->GetVehiclePool())
        return false;
    WORD wID = pNetGame->GetVehiclePool()->FindIDFromGtaPtr((CEntity *)pVehicle);
    if (wID == INVALID_VEHICLE_ID)
        return false;
    NetVehicle *pNet = pNetGame->GetVehiclePool()->GetNetVehicle(wID);
    return pNet && pNet->bSiren;
}

#pragma todo("sa-mp hooks not ported: cheat processing off (0x438576), sniper camera shake off (0x73ace2), horn status forcing (0x501b1d), tow link blocked while a remote vehicle owns the trailer (0x6a49d0), passenger camera position (0x586c0a), font scale 40/50 around 0x717d30 (0x718599), train speed sign kept on derail (0x6f8cf8), collision shape test off in net mode (0x41af80)")

// as sa-mp's collision filters: with /DisableVehicleCollisions two vehicles that both have a driver pass through each other
bool NetHook_BlockVehicleCollision(CEntity *pThis, CEntity *pOther)
{
    if (!pNetGame || !pNetGame->m_bDisableVehicleCollisions || !pThis || !pOther)
        return false;
    if (!pThis->GetIsTypeVehicle() || !pOther->GetIsTypeVehicle())
        return false;
    if (pOther->m_nModelIndex < 400 || pOther->m_nModelIndex > 611)
        return false;
    return ((CVehicle *)pThis)->pDriver && ((CVehicle *)pOther)->pDriver;
}

// as sa-mp's vehicle damage filter: only the vehicle the local player drives, only from a teammate
bool NetHook_BlockVehicleDamage(CVehicle *pVehicle, CEntity *pInflictor)
{
    if (!pNetGame || !pInflictor || !pNetGame->GetSettings()->bVehicleFriendlyFire)
        return false;
    CPlayerPed *pLocalPed = NetGetLocalPed();
    if (!pLocalPed || pVehicle->pDriver != (CPed *)pLocalPed)
        return false;
    CPlayerPool *pPlayerPool = pNetGame->GetPlayerPool();
    if (!pPlayerPool)
        return false;
    CPed *pAttacker = nullptr;
    if (pInflictor->GetIsTypePed())
        pAttacker = (CPed *)pInflictor;
    else if (pInflictor->GetIsTypeVehicle())
        pAttacker = ((CVehicle *)pInflictor)->pDriver;
    if (!pAttacker)
        return false;
    WORD wAttacker = pPlayerPool->FindRemotePlayerIDFromPed(pAttacker);
    CRemotePlayer *pRemote = wAttacker != INVALID_PLAYER_ID ? pPlayerPool->GetAt(wAttacker) : nullptr;
    BYTE byteTeam = pPlayerPool->GetLocalPlayer()->GetTeam();
    return pRemote && byteTeam != 0xFF && pRemote->GetTeam() == byteTeam;
}
