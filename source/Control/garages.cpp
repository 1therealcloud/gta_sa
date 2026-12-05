#include <string.h>
#include "gamelogic.h"
#include "../Collision/ColModel.h"
#include "../Core/Camera.h"
#include "../Core/Pad.h"
// Object.h (CEntity through CObject) and handlingMgr.h right after Pad.h: the original's copies have
// CEntity::UpdateRwMatrix (446f90) and cHandlingDataMgr::GetPointer (446fc0) after CPad's and ahead of CAESound's
#include "../Objects/Object.h"
#include "../Vehicles/handlingMgr.h"
#include "../Core/Stats.h"
#include "../Core/General.h"
#include "../Core/Pools.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/ModelInfo.h"
#include "../FrontEnd/hud.h"
#include "../FrontEnd/hud_colour.h"
#include "../Effects/fx.h"
#include "../Effects/fxSystem.h"
#include "../Effects/fxUtils.h"
#include "../Objects/DummyObject.h"
#include "../Objects/Object.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/copped.h"
#include "../Peds/PlayerPed.h"
#include "../Task/TaskTypes.h"
#include "../Renderer/Streaming.h"
#include "../Renderer/font.h"
#include "../Text/messages.h"
#include "../Text/text.h"
#include "../skeleton/skeleton.h"
#include "../Vehicles/Automobile.h"
#include "garages.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../ModelInfo/AtomicModelInfo.h"
#include "../Vehicles/Bike.h"
#include "../Vehicles/Bmx.h"
#include "../Vehicles/Boat.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/MonsterTruck.h"
#include "../Vehicles/Planes.h"
#include "../Vehicles/QuadBike.h"
#include "../Vehicles/Trailer.h"
#include "../Vehicles/Vehicle.h"
#include "../Weapons/WeaponInfo.h"
#include "../Audio/AERadioTrackManager.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Core/ModelIds.h"

// real name unknown: nothing in the original refers to 96c028-96c02b, between NumGarages and the header constants,
// so it's defined first, as the precompiled header lays out the last defined first (was unk_96c028)
int32 garagesUnreferencedWord;

CGarage CGarages::aGarages[MAX_NUM_GARAGES];
UInt32 CGarages::NumGarages;
UInt32 CGarages::MessageStartTime;
UInt32 CGarages::MessageEndTime;
char CGarages::MessageIDString[GARAGE_MESSAGE_ID_SIZE];
Int32 CGarages::MessageNumberInString;
Int32 CGarages::MessageNumberInString2;
bool CGarages::PlayerInGarage;
bool CGarages::RespraysAreFree;
bool CGarages::NoResprays;
bool CGarages::bCamShouldBeOutside;
UInt32 CGarages::LastTimeHelpMessage;
Int32 CGarages::LastGaragePlayerWasIn;
extern "C" CGarage *pOldToGarageWeAreIn;
CGarage *pOldToGarageWeAreIn;

void CGarages::Init()
{
    NumGarages = 0;
    MessageStartTime = MessageEndTime = 0;
    PlayerInGarage = false;
    LastTimeHelpMessage = 0;
    LastGaragePlayerWasIn = -1;
    NoResprays = false;
}

void CGarages::Shutdown()
{
    NumGarages = 0;

    for (int i = 0; i < MAX_NUM_GARAGES; i++)
    {
        aGarages[i].m_DoorAudioEntity.Reset();
    }
}

void CGarages::Init_AfterRestart()
{
    for (Int32 Garage = 0; Garage < NumGarages; Garage++)
    {
        aGarages[Garage].Type = aGarages[Garage].OriginalType;
        aGarages[Garage].InitDoorsAtStart();
        aGarages[Garage].m_DoorAudioEntity.Reset();
    }

    NoResprays = false;
}

void CGarages::Update()
{
    Int32 Index;
    static UInt32 GarageToBeTidied = 0;

    bCamShouldBeOutside = false;
    pOldToGarageWeAreIn = TheCamera.pToGarageWeAreIn;
    TheCamera.pToGarageWeAreIn = NULL;
    TheCamera.pToGarageWeAreInForHackAvoidFirstPerson = NULL;
    for (Index = 0; Index < MAX_NUM_GARAGES; Index++)
    {
        if (aGarages[Index].Type != CGarage::GARAGE_NONE)
        {
            aGarages[Index].Update(Index);
        }
    }

    if ((CTimer::m_FrameCounter & GARAGE_TIDY_FRAME_MASK) == GARAGE_TIDY_FRAME)
    {
        if (++GarageToBeTidied >= MAX_NUM_GARAGES)
            GarageToBeTidied = 0;
        if (aGarages[GarageToBeTidied].Type != CGarage::GARAGE_NONE)
        {
            if (ABS(TheCamera.GetPosition().x - aGarages[GarageToBeTidied].MinX) > GARAGE_TIDY_CLOSE_RANGE ||
                ABS(TheCamera.GetPosition().y - aGarages[GarageToBeTidied].MinY) > GARAGE_TIDY_CLOSE_RANGE)
            {
                aGarages[GarageToBeTidied].TidyUpGarage();
            }
            else
            {
                aGarages[GarageToBeTidied].TidyUpGarageClose();
            }
        }
    }
}

Int16 CGarages::AddOne(float BaseX, float BaseY, float BaseZ, float Point1X, float Point1Y, float Point2X,
                       float Point2Y, float CeilingZ, UInt8 Type, UInt32 ModelIndexToBeCollected, char *pName,
                       UInt32 FlagsFromMax)
{
    aGarages[NumGarages].MinX = MIN(MIN(MIN(BaseX, Point1X), Point2X), Point1X + Point2X - BaseX);
    aGarages[NumGarages].MaxX = MAX(MAX(MAX(BaseX, Point1X), Point2X), Point1X + Point2X - BaseX);
    aGarages[NumGarages].MinY = MIN(MIN(MIN(BaseY, Point1Y), Point2Y), Point1Y + Point2Y - BaseY);
    aGarages[NumGarages].MaxY = MAX(MAX(MAX(BaseY, Point1Y), Point2Y), Point1Y + Point2Y - BaseY);

    aGarages[NumGarages].BaseX = BaseX;
    aGarages[NumGarages].BaseY = BaseY;
    aGarages[NumGarages].BaseZ = BaseZ;

    aGarages[NumGarages].Delta1X = Point1X - BaseX;
    aGarages[NumGarages].Delta1Y = Point1Y - BaseY;
    aGarages[NumGarages].Delta2X = Point2X - BaseX;
    aGarages[NumGarages].Delta2Y = Point2Y - BaseY;
    aGarages[NumGarages].CeilingZ = CeilingZ;

    aGarages[NumGarages].Delta1Length = CMaths::Sqrt(aGarages[NumGarages].Delta1X * aGarages[NumGarages].Delta1X +
                                                     aGarages[NumGarages].Delta1Y * aGarages[NumGarages].Delta1Y);
    aGarages[NumGarages].Delta1X /= aGarages[NumGarages].Delta1Length;
    aGarages[NumGarages].Delta1Y /= aGarages[NumGarages].Delta1Length;

    aGarages[NumGarages].Delta2Length = CMaths::Sqrt(aGarages[NumGarages].Delta2X * aGarages[NumGarages].Delta2X +
                                                     aGarages[NumGarages].Delta2Y * aGarages[NumGarages].Delta2Y);
    aGarages[NumGarages].Delta2X /= aGarages[NumGarages].Delta2Length;
    aGarages[NumGarages].Delta2Y /= aGarages[NumGarages].Delta2Length;
    aGarages[NumGarages].Type = Type;
    aGarages[NumGarages].OriginalType = Type;

    strncpy(aGarages[NumGarages].Name, pName, GARAGE_NAME_MAX_LENGTH);

    if (FlagsFromMax & GARAGE_FLAG_ROTATING_DOOR)
        aGarages[NumGarages].Flags.bRotatyDoor = true;
    else
        aGarages[NumGarages].Flags.bRotatyDoor = false;
    if (FlagsFromMax & GARAGE_FLAG_INVERT_ROTATION)
        aGarages[NumGarages].Flags.bInvertRotation = true;
    else
        aGarages[NumGarages].Flags.bInvertRotation = false;
    if (FlagsFromMax & GARAGE_FLAG_LEAVE_CAMERA_ALONE)
        aGarages[NumGarages].Flags.bLeaveCameraAlone = true;
    else
        aGarages[NumGarages].Flags.bLeaveCameraAlone = false;

    return NumGarages++;
}

void CGarage::InitDoorsAtStart()
{
    State = GSTATE_CLOSED;
    TimeOfNextEvent = 0;

    Flags.bDeActivated = false;
    Flags.bResprayHappened = false;
    Flags.bFreeResprays = false;
    Flags.bShouldDoorsHaveCollision = true;

    if (Type == GARAGE_RESPRAY)
    {
        SetState(GSTATE_OPEN);
        Openness = 1.0f;
    }
    else
    {
        State = GSTATE_CLOSED;
        Openness = 0.0f;
    }
}

bool CGarage::SlideDoorOpen()
{
    Openness += GARAGE_DOOR_OPEN_SPEED * CTimer::GetTimeStep();

    if (Openness >= 1.0f)
    {
        Openness = 1.0f;

        CObject *pDoor1 = NULL, *pDoor2 = NULL;
        FindDoorsWithGarage(&pDoor1, &pDoor2);
        if (pDoor1)
            m_DoorAudioEntity.AddAudioEvent(AUDIO_EVENT_GARAGE_DOOR_OPENED, pDoor1->GetPosition(), 0.0f, 1.0f);
        return true;
    }

    CObject *pDoor1 = NULL, *pDoor2 = NULL;
    FindDoorsWithGarage(&pDoor1, &pDoor2);
    if (pDoor1)
        m_DoorAudioEntity.AddAudioEvent(AUDIO_EVENT_GARAGE_DOOR_OPENING, pDoor1->GetPosition(), 0.0f, 1.0f);
    return false;
}

bool CGarage::SlideDoorClosed()
{
    Openness -= GARAGE_DOOR_CLOSE_SPEED * CTimer::GetTimeStep();

    if (Openness <= 0.0f)
    {
        Openness = 0.0f;

        CObject *pDoor1 = NULL, *pDoor2 = NULL;
        FindDoorsWithGarage(&pDoor1, &pDoor2);
        if (pDoor1)
            m_DoorAudioEntity.AddAudioEvent(AUDIO_EVENT_GARAGE_DOOR_CLOSED, pDoor1->GetPosition(), 0.0f, 1.0f);
        return true;
    }

    CObject *pDoor1 = NULL, *pDoor2 = NULL;
    FindDoorsWithGarage(&pDoor1, &pDoor2);
    if (pDoor1)
        m_DoorAudioEntity.AddAudioEvent(AUDIO_EVENT_GARAGE_DOOR_CLOSING, pDoor1->GetPosition(), 0.0f, 1.0f);
    return false;
}

// Equivalent: the original looks rewritten after compiling (docs/symptoms/2026-11-06-2358-some-of-the-original-isnt-what-cl-emits.md),
// and the cracked exe (deps/game/gta_sa.exe) starts this function with a jmp into .HOODLUM, so it is one of the moved ones:
// `or ax, -1` is 66 83 C8 FF here, where cl gives 66 0D FF FF: nothing else differs
Int16 CGarages::FindGarageIndex(char *pName)
{
    Int16 C;

    for (C = 0; C < NumGarages; C++)
    {
        if (!stricmp(pName, aGarages[C].Name))
            return C;
    }
    return -1;
}

void CGarages::ChangeGarageType(Int16 NumGarage, UInt8 NewType, UInt32 ModelIndexToBeCollected)
{
    // the original's local: its DWARF declares CGarage *pGarage (garages.cpp:723), where Android indexes each time
    CGarage *pGarage = &aGarages[NumGarage];

    pGarage->Type = NewType;

    if (NewType == CGarage::GARAGE_RESPRAY)
    {
        if (pGarage->GetState() == CGarage::GSTATE_CLOSED)
        {
            pGarage->SetState(CGarage::GSTATE_OPEN);
            pGarage->Openness = 1.0f;
        }
    }
    else
    {
        pGarage->SetState(CGarage::GSTATE_CLOSED);
        pGarage->Openness = 0.0f;
    }
}

void CGarage::Update(Int32 MyIndex)
{
    UInt8 NewCol1, NewCol2, NewCol3, NewCol4;
    bool bChangedColour, bInHeightRange, bChargeMoney, bDone;
    float DistanceSqr;

    {
        if (State <= GSTATE_MISSIONCOMPLETED)
        {
            if (FindPlayerPed())
            {
                if (!Flags.bLeaveCameraAlone)
                {
                    CVehicle *PlayerVehicle;
                    PlayerVehicle = FindPlayerVehicle();

                    CEntity *pEntityToTest = FindPlayerPed();

                    if (FindPlayerPed()->m_nPedFlags.bInVehicle && FindPlayerPed()->m_pMyVehicle)
                    {
                        if (FindPlayerPed()->m_pMyVehicle->GetModelIndex() == MODEL_KART)
                        {
                            pEntityToTest = FindPlayerPed()->m_pMyVehicle;
                        }
                    }

                    if (IsEntityEntirelyInside3D(pEntityToTest, GARAGE_CAMERA_INSIDE_MARGIN) == true)
                    {
                        CGarages::bCamShouldBeOutside = true;
                        TheCamera.pToGarageWeAreIn = this;
                    }

                    if (PlayerVehicle)
                    {
                        if (!IsEntityEntirelyOutside(PlayerVehicle, 0.0f))
                        {
                            TheCamera.pToGarageWeAreInForHackAvoidFirstPerson = this;
                        }

                        if (PlayerVehicle->GetModelIndex() == MODEL_MRWHOOP)
                        {
                            bool VehicleEnteredGarageCameraZone = false;
                            CVector PlayPos = PlayerVehicle->GetPosition();
                            if (PlayPos.x > MinX - GARAGE_CAMERA_ZONE_MARGIN &&
                                PlayPos.x < MaxX + GARAGE_CAMERA_ZONE_MARGIN &&
                                PlayPos.y > MinY - GARAGE_CAMERA_ZONE_MARGIN &&
                                PlayPos.y < MaxY + GARAGE_CAMERA_ZONE_MARGIN)
                            {
                                VehicleEnteredGarageCameraZone = true;
                            }

                            if (VehicleEnteredGarageCameraZone)
                            {
                                CGarages::bCamShouldBeOutside = true;
                                TheCamera.pToGarageWeAreIn = this;
                            }
                        }
                    }
                }
            }
        }
    }

    // libGTASA's DWARF has no inlined GetState() on this line (858: a plain State load at column 40); its only GetState
    // is the respray switch's (885). With both of those as the DWARF has them, cl's bytes are the original's. (lev2,
    // 2026-11-21: either alone differs, 48 bytes from +1096)
    if (Flags.bDeActivated && State == GSTATE_CLOSED)
        return;

    if (Flags.bRotatyDoor)
    {
        // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3473).
        // libGTASA's DWARF has no inlined GetState() on this line (867; Android's text reads State).
        // cl's bytes follow the count of these inlined `this` temporaries more than where they are: with the DWARF's
        // forms at 858 and 885 (above and below) it matches, and this line's or 1112's form as well is one fewer and
        // differs (lev2, 2026-11-21: 858+867+885, 858+885+1112 and all four differ; 867+885 alone matches too)
        if ((GetState() == GSTATE_OPENING && Openness > GARAGE_ROTATING_DOOR_NO_COLLISION_OPENNESS) ||
            State == GSTATE_OPEN)
        {
            Flags.bShouldDoorsHaveCollision = false;
        }
        else
        {
            Flags.bShouldDoorsHaveCollision = true;
        }
    }

    switch (Type)
    {
    case GARAGE_RESPRAY:
        if (FindPlayerCoors().z < WORLD_INTERIOR_MIN_Z)
        {
            // libGTASA's DWARF has GetState() inlined on this switch (885)
            switch (GetState())
            {
            case GSTATE_OPEN:
                if (CGarages::NoResprays)
                    break;

                if (IsStaticPlayerCarEntirelyInside())
                {
                    // every vehicle is sprayable
                    if (CWorld::Players[CWorld::PlayerInFocus].Score >= RESPRAY_COST || CGarages::RespraysAreFree)
                    {
                        SetState(GSTATE_CLOSING);
                        CPad::GetPad(0)->DisableControlsGarages();
                        FindPlayerVehicle()->SetBodyDirtLevel(0.0f);
                    }
                    else
                    {
                        CGarages::TriggerMessage("GA_3", -1, GARAGE_MESSAGE_TIME, -1);
                        SetState(GSTATE_OPENEDWAITINGTOBEREACTIVATED);
                        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_CAR_NO_CASH, 0.0f, 1.0f);
                    }

                    CGarages::LastGaragePlayerWasIn = MyIndex;
                }
                else if (!IsPlayerOutsideGarage(0.0f))
                {
                    CGarages::LastGaragePlayerWasIn = MyIndex;
                }

                if (FindPlayerVehicle() &&
                    CalcDistToGarageRectangleSquared(FindPlayerVehicle()->GetPosition().x,
                                                     FindPlayerVehicle()->GetPosition().y) <
                        RESPRAY_CALL_OFF_CHASE_DIST_SQR)
                {
                    CWorld::CallOffChaseForArea(MinX - RESPRAY_CALL_OFF_CHASE_MARGIN,
                                                MinY - RESPRAY_CALL_OFF_CHASE_MARGIN,
                                                MaxX + RESPRAY_CALL_OFF_CHASE_MARGIN,
                                                MaxY + RESPRAY_CALL_OFF_CHASE_MARGIN);
                }
                break;

            case GSTATE_CLOSING:
                if (FindPlayerVehicle())
                    ThrowCarsNearDoorOutOfGarage(FindPlayerVehicle());
                if (SlideDoorClosed())
                {
                    SetState(GSTATE_CLOSED);
                    AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_CAR_RESPRAY, 0.0f, 1.0f);
                    TimeOfNextEvent = CTimer::GetTimeInMilliseconds() + GARAGE_REOPEN_DELAY;

                    CStats::IncrementStat(TOTAL_LEGITIMATE_KILLS, CStats::GetStatValue(KILLS_SINCE_LAST_CHECKPOINT));
                    CStats::SetStatValue(KILLS_SINCE_LAST_CHECKPOINT, 0.0f);
                }

                if (FindPlayerVehicle())
                {
                    // original bug: a bike is sprayable too, and this writes CAutomobile's m_BlowUpTimer into it
                    ((CAutomobile *)FindPlayerVehicle())->m_BlowUpTimer = 0.0f;
                    FindPlayerVehicle()->m_nVehicleFlags.bDisableParticles = true;
                }
                CWorld::CallOffChaseForArea(MinX - RESPRAY_CALL_OFF_CHASE_MARGIN, MinY - RESPRAY_CALL_OFF_CHASE_MARGIN,
                                            MaxX + RESPRAY_CALL_OFF_CHASE_MARGIN, MaxY + RESPRAY_CALL_OFF_CHASE_MARGIN);
                break;

            case GSTATE_CLOSED:
                if (!CGarages::NoResprays)
                {
                    if (CTimer::GetTimeInMilliseconds() > TimeOfNextEvent)
                    {
                        SetState(GSTATE_OPENING);
                        bChargeMoney = false;

                        if (FindPlayerVehicle() &&
                            (FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_CAR ||
                             FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_BIKE))
                        {
                            if (FindPlayerVehicle()->m_nHealth < RESPRAY_CHARGE_HEALTH)
                                bChargeMoney = true;

                            FindPlayerVehicle()->m_nHealth =
                                CMaths::Max(VEHICLE_HEALTH_FULL, FindPlayerVehicle()->m_nHealth);

                            if (FindPlayerVehicle()->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
                            {
                                ((CAutomobile *)FindPlayerVehicle())->m_BlowUpTimer = 0.0f;
                                FindPlayerVehicle()->Fix();
                            }
                            else
                            {
                                ((CBike *)FindPlayerVehicle())->m_BlowUpTimer = 0.0f;
                                FindPlayerVehicle()->Fix();
                            }

                            CStats::IncrementStat(SPRAYINGS, 1.0f);

                            // upside down: turn it the right way up (the up and right vectors negated)
                            if (FindPlayerVehicle()->GetMatrix().zz < 0.0f)
                            {
                                FindPlayerVehicle()->GetMatrix().xz =
                                    -FindPlayerVehicle()->GetMatrix().xz;
                                FindPlayerVehicle()->GetMatrix().yz =
                                    -FindPlayerVehicle()->GetMatrix().yz;
                                FindPlayerVehicle()->GetMatrix().zz =
                                    -FindPlayerVehicle()->GetMatrix().zz;

                                FindPlayerVehicle()->GetMatrix().xx =
                                    -FindPlayerVehicle()->GetMatrix().xx;
                                FindPlayerVehicle()->GetMatrix().yx =
                                    -FindPlayerVehicle()->GetMatrix().yx;
                                FindPlayerVehicle()->GetMatrix().zx =
                                    -FindPlayerVehicle()->GetMatrix().zx;
                            }

                            bChangedColour = false;
                            CVehicle *pPlayerVehicle = FindPlayerVehicle();
                            if (!((CAutomobile *)pPlayerVehicle)->m_nAutomobileFlags.bShouldNotChangeColour &&
                                pPlayerVehicle->GetRemapIndex() < 0)
                            {
                                CVehicleModelInfo *pVehicleModelInfo =
                                    (CVehicleModelInfo *)CModelInfo::GetModelInfo(pPlayerVehicle->GetModelIndex());
                                pVehicleModelInfo->ChooseVehicleColour(NewCol1, NewCol2, NewCol3, NewCol4, 1);

                                if (pPlayerVehicle->m_colour1 != NewCol1 || pPlayerVehicle->m_colour2 != NewCol2 ||
                                    pPlayerVehicle->m_colour3 != NewCol3 || pPlayerVehicle->m_colour4 != NewCol4)
                                {
                                    bChangedColour = true;
                                }

                                pPlayerVehicle->m_colour1 = NewCol1;
                                pPlayerVehicle->m_colour2 = NewCol2;
                                pPlayerVehicle->m_colour3 = NewCol3;
                                pPlayerVehicle->m_colour4 = NewCol4;

                                pPlayerVehicle->SetRemap(-1);

                                if (bChangedColour)
                                {
                                    FxPrtMult_c fxMults(1.0f, 0.0f, 0.0f, RESPRAY_SMOKE_ALPHA, RESPRAY_SMOKE_SIZE, 1.0f,
                                                        RESPRAY_SMOKE_LIFE);

                                    RwRGBA col = CVehicleModelInfo::GetVehicleColour(pPlayerVehicle->m_colour1);
                                    fxMults.m_red = col.red / 255.0f;
                                    fxMults.m_green = col.green / 255.0f;
                                    fxMults.m_blue = col.blue / 255.0f;

                                    CVector vel(0.0f, 0.0f, 0.0f);

                                    for (int32 i = 0; i < RESPRAY_SMOKE_NUM_PARTICLES; i++)
                                    {
                                        CVector pos = pPlayerVehicle->GetPosition();
                                        pos.x += CGeneral::GetRandomNumberInRange(-RESPRAY_SMOKE_SPREAD,
                                                                                  RESPRAY_SMOKE_SPREAD);
                                        pos.y += CGeneral::GetRandomNumberInRange(-RESPRAY_SMOKE_SPREAD,
                                                                                  RESPRAY_SMOKE_SPREAD);

                                        vel.z = CGeneral::GetRandomNumberInRange(0.0f, RESPRAY_SMOKE_MAX_RISE);
                                        g_fx.m_fxSysSmokeHuge->AddParticle(&pos, &vel, 0.0f, &fxMults, FX_NO_ZROT,
                                                                           FX_LIGHT_MULT_FULL, FX_LIGHT_MULT_LIMIT, 0);
                                    }
                                }
                            }

                            // Accepted as readable (maintainer, 2026-11-24; was FAKEMATCH #3473).
                            // libGTASA's DWARF has no inlined SetBodyDirtLevel on this line (1112;
                            // Android's text stores nBodyDirtLevel); with `nBodyDirtLevel = 0.0f` cl differs (see the
                            // rotary door's State above)
                            pPlayerVehicle->SetBodyDirtLevel(0.0f);

                            pPlayerVehicle->m_nVehicleFlags.bDisableParticles = false;
                        }

                        if (Flags.bFreeResprays)
                        {
                            CGarages::TriggerMessage("GA_22", -1, GARAGE_MESSAGE_TIME, -1);
                        }
                        else if (bChargeMoney && !CGarages::RespraysAreFree)
                        {
                            if (CWorld::Players[CWorld::PlayerInFocus].Score > 0)
                            {
                                CWorld::Players[CWorld::PlayerInFocus].Score =
                                    MAX(0, CWorld::Players[CWorld::PlayerInFocus].Score - RESPRAY_COST);
                            }
                            CStats::IncrementStat(SPRAYING_BUDGET, RESPRAY_COST_STAT);

                            CGarages::TriggerMessage("GA_XX", -1, GARAGE_MESSAGE_TIME, -1);
                        }
                        else if (bChangedColour)
                        {
                            if (CGeneral::GetRandomNumber() & 1)
                            {
                                CGarages::TriggerMessage("GA_15", -1, GARAGE_MESSAGE_TIME, -1);
                            }
                            else
                            {
                                CGarages::TriggerMessage("GA_16", -1, GARAGE_MESSAGE_TIME, -1);
                            }
                        }

                        Flags.bResprayHappened = true;

                        if (FindPlayerVehicle())
                        {
                            FindPlayerVehicle()->m_nVehicleFlags.bHasBeenResprayed = true;
                        }
                    }
                    CWorld::CallOffChaseForArea(MinX - RESPRAY_CALL_OFF_CHASE_MARGIN,
                                                MinY - RESPRAY_CALL_OFF_CHASE_MARGIN,
                                                MaxX + RESPRAY_CALL_OFF_CHASE_MARGIN,
                                                MaxY + RESPRAY_CALL_OFF_CHASE_MARGIN);
                }
                break;

            case GSTATE_OPENING:
                if (SlideDoorOpen())
                {
                    SetState(GSTATE_OPENEDWAITINGTOBEREACTIVATED);
                }
                if (Openness > GARAGE_CONTROLS_BACK_OPENNESS)
                {
                    CPad::GetPad(0)->EnableControlsGarages();
                }
                break;

            case GSTATE_OPENEDWAITINGTOBEREACTIVATED:
                if (IsPlayerOutsideGarage(0.0f))
                {
                    SetState(GSTATE_OPEN);
                }
                break;
            }
        }
        break;

    case GARAGE_OPEN_FOR_LOW_RIDERS:
    case GARAGE_OPEN_FOR_STREET_RACERS:
    case GARAGE_OPEN_FOR_NORMAL_CARS:
        switch (State)
        {
        case GSTATE_OPEN:
            DistanceSqr =
                ((FindPlayerCoors().x - (MinX + MaxX) * 0.5f) * (FindPlayerCoors().x - (MinX + MaxX) * 0.5f)) +
                ((FindPlayerCoors().y - (MinY + MaxY) * 0.5f) * (FindPlayerCoors().y - (MinY + MaxY) * 0.5f));

            if (DistanceSqr > GARAGE_CLOSE_DISTANCE * GARAGE_CLOSE_DISTANCE)
            {
                if ((CTimer::m_FrameCounter & GARAGE_CLOSE_CHECK_FRAME_MASK) == 0)
                {
                    if (!RightModTypeForThisGarage(FindPlayerVehicle()) ||
                        !IsEntityTouching3D(FindPlayerVehicle()))
                    {
                        if (!IsAnyOtherCarTouchingGarage(NULL))
                        {
                            SetState(GSTATE_CLOSING);
                            Flags.bClosingEmpty = true;
                        }
                    }
                }
            }
            break;

        case GSTATE_CLOSING:
            if (FindPlayerVehicle())
                ThrowCarsNearDoorOutOfGarage(FindPlayerVehicle());
            if (SlideDoorClosed())
                SetState(GSTATE_CLOSED);
            break;

        case GSTATE_CLOSED:
            if (RightModTypeForThisGarage(FindPlayerVehicle()) &&
                CalcDistToGarageRectangleSquared(FindPlayerVehicle()->GetPosition().x,
                                                 FindPlayerVehicle()->GetPosition().y) < GARAGE_OPEN_FOR_CAR_DIST_SQR)
            {
                SetState(GSTATE_OPENING);
            }
            break;

        case GSTATE_OPENING:
            if (SlideDoorOpen())
                SetState(GSTATE_OPEN);
            break;
        }
        break;

    default:
        break;
    }
}

bool CGarage::RightModTypeForThisGarage(CVehicle *pVeh)
{
    if (!pVeh)
        return false;

    CVehicleModelInfo *pModelInfo = (CVehicleModelInfo *)CModelInfo::GetModelInfo(pVeh->GetModelIndex());
    int32 nHandlingIndex = pModelInfo->GetHandlingId();
    tHandlingData *pHandling = mod_HandlingManager.GetPointer(nHandlingIndex);

    switch (Type)
    {
    case GARAGE_OPEN_FOR_LOW_RIDERS:
        if (pHandling->hFlags & HF_LOW_RIDER)
            return true;
        break;
    case GARAGE_OPEN_FOR_STREET_RACERS:
        if (pHandling->hFlags & HF_STREET_RACER)
            return true;
        break;
    case GARAGE_OPEN_FOR_NORMAL_CARS:
        if (!(pHandling->hFlags & (HF_LOW_RIDER | HF_STREET_RACER)))
            return true;
        break;
    }
    return false;
}

bool CGarage::IsStaticPlayerCarEntirelyInside()
{
    float SpeedX, SpeedY, SpeedZ, SpeedSqr;
    CAutomobile *pCar;

    if (!FindPlayerVehicle())
        return false;
    if (FindPlayerVehicle()->GetBaseVehicleType() != VEHICLE_TYPE_CAR &&
        FindPlayerVehicle()->GetBaseVehicleType() != VEHICLE_TYPE_BIKE)
        return false;

    if (FindPlayerPed()->GetPedIntelligence()->FindTaskActiveByType(CTaskTypes::TASK_COMPLEX_LEAVE_CAR))
        return false;

    pCar = (CAutomobile *)FindPlayerVehicle();

    if (pCar->GetPosition().x < MinX || pCar->GetPosition().x > MaxX || pCar->GetPosition().y < MinY ||
        pCar->GetPosition().y > MaxY)
        return false;

    SpeedX = ABS(pCar->m_vecMoveSpeed.x);
    if (SpeedX > GARAGE_STATIC_CAR_MAX_SPEED)
        return false;
    SpeedY = ABS(pCar->m_vecMoveSpeed.y);
    if (SpeedY > GARAGE_STATIC_CAR_MAX_SPEED)
        return false;
    SpeedZ = ABS(pCar->m_vecMoveSpeed.z);
    if (SpeedZ > GARAGE_STATIC_CAR_MAX_SPEED)
        return false;

    SpeedSqr = SpeedX * SpeedX + SpeedY * SpeedY + SpeedZ * SpeedZ;

    if (SpeedSqr > GARAGE_STATIC_CAR_MAX_SPEED_SQR)
        return false;

    return IsEntityEntirelyInside3D(pCar, 0.0f);
}

bool CGarage::IsEntityEntirelyInside3D(CEntity *pEntity, float Margin)
{
    if (pEntity->GetPosition().x < MinX - Margin || pEntity->GetPosition().x > MaxX + Margin ||
        pEntity->GetPosition().y < MinY - Margin || pEntity->GetPosition().y > MaxY + Margin ||
        pEntity->GetPosition().z < BaseZ - Margin || pEntity->GetPosition().z > CeilingZ + Margin)
        return false;

    Int16 ColSphere;
    CColModel *pColModel = &pEntity->GetColModel();
    CCollisionData *pColData = pColModel->GetCollisionData();
    CVector Center;

    if (pColData)
    {
        for (ColSphere = 0; ColSphere < pColData->GetNoOfSpheres(); ColSphere++)
        {
            Center = pEntity->GetMatrix() * pColData->GetSphere(ColSphere).m_vecCentre;

            if (!IsPointInsideGarage(Center, Margin - pColData->GetSphere(ColSphere).m_fRadius))
                return false;
        }
    }
    return true;
}

bool CGarage::IsEntityEntirelyOutside(CEntity *pEntity, float Margin)
{
    if (pEntity->GetPosition().x > MinX - Margin && pEntity->GetPosition().x < MaxX + Margin &&
        pEntity->GetPosition().y > MinY - Margin && pEntity->GetPosition().y < MaxY + Margin)
        return false;

    Int16 ColSphere;
    CColModel *pColModel = &pEntity->GetColModel();
    CCollisionData *pColData = pColModel->GetCollisionData();
    CVector Center;

    if (pColData)
    {
        for (ColSphere = 0; ColSphere < pColData->GetNoOfSpheres(); ColSphere++)
        {
            Center = pEntity->GetMatrix() * pColData->GetSphere(ColSphere).m_vecCentre;

            if (IsPointInsideGarage(Center, Margin + pColData->GetSphere(ColSphere).m_fRadius))
                return false;
        }
    }
    return true;
}

bool CGarage::IsPlayerOutsideGarage(float Margin)
{
    if (FindPlayerVehicle())
    {
        return IsEntityEntirelyOutside(FindPlayerVehicle(), Margin);
    }
    else
    {
        return IsEntityEntirelyOutside(FindPlayerPed(), Margin);
    }
}

bool CGarage::IsEntityTouching3D(CEntity *pEntity)
{
    float Radius = pEntity->GetBoundRadius();

    if (pEntity->GetPosition().x < MinX - Radius || pEntity->GetPosition().x > MaxX + Radius ||
        pEntity->GetPosition().y < MinY - Radius || pEntity->GetPosition().y > MaxY + Radius ||
        pEntity->GetPosition().z < BaseZ - Radius || pEntity->GetPosition().z > CeilingZ + Radius)
        return false;

    Int32 ColSphere;
    CColModel *pColModel = &pEntity->GetColModel();
    CCollisionData *pColData = pColModel->GetCollisionData();
    CVector Center;

    for (ColSphere = 0; ColSphere < pColData->GetNoOfSpheres(); ColSphere++)
    {
        Center = pEntity->GetMatrix() * pColData->GetSphere(ColSphere).m_vecCentre;

        if (IsPointInsideGarage(Center, pColData->GetSphere(ColSphere).m_fRadius))
            return true;
    }
    return false;
}

// Equivalent: the original looks rewritten after compiling (docs/symptoms/2026-11-06-2358-some-of-the-original-isnt-what-cl-emits.md),
// and the cracked exe (deps/game/gta_sa.exe) starts this function with a jmp into .HOODLUM, so it is one of the moved ones:
// the same instructions, with the base and index of three references swapped, a 2-byte loop padding, one `je` short where cl has it long, and junk after the last `ret`
bool CGarage::IsAnyOtherCarTouchingGarage(CVehicle *pException)
{
    CVehiclePool &pool = CPools::GetVehiclePool();
    CVehicle *pVehicle;
    int32 i = pool.GetSize();
    while (i--)
    {
        pVehicle = pool.GetSlot(i);
        if (pVehicle && pVehicle != pException && pVehicle->GetStatus() != STATUS_WRECKED)
        {
            if (IsEntityTouching3D(pVehicle))
            {
                Int32 ColSphere;
                CColModel *pColModel = &pVehicle->GetColModel();
                CCollisionData *pColData = pColModel->GetCollisionData();
                CVector Center;

                for (ColSphere = 0; ColSphere < pColData->GetNoOfSpheres(); ColSphere++)
                {
                    Center = pVehicle->GetMatrix() * pColData->GetSphere(ColSphere).m_vecCentre;

                    if (IsPointInsideGarage(Center, pColData->GetSphere(ColSphere).m_fRadius))
                        return true;
                }
            }
        }
    }
    return false;
}

void CGarage::ThrowCarsNearDoorOutOfGarage(CVehicle *pException)
{
    CVehiclePool &pool = CPools::GetVehiclePool();
    CVehicle *pVehicle;
    int32 i = pool.GetSize();
    while (i--)
    {
        pVehicle = pool.GetSlot(i);
        if (pVehicle && pVehicle != pException)
        {
            if (IsEntityTouching3D(pVehicle))
            {
                Int32 ColSphere;
                CColModel *pColModel = &pVehicle->GetColModel();
                CCollisionData *pColData = pColModel->GetCollisionData();
                CVector Center;

                for (ColSphere = 0; ColSphere < pColData->GetNoOfSpheres(); ColSphere++)
                {
                    Center = pVehicle->GetMatrix() * pColData->GetSphere(ColSphere).m_vecCentre;

                    if (!IsPointInsideGarage(Center, 0.0f))
                    {
                        CVector Diff;

                        Diff.x = pVehicle->GetPosition().x - (MinX + MaxX) * 0.5f;
                        Diff.y = pVehicle->GetPosition().y - (MinY + MaxY) * 0.5f;
                        Diff.z = 0.0f;
                        Diff.Normalise();
                        pVehicle->SetMoveSpeed(pVehicle->GetMoveSpeed() +
                                               Diff * GARAGE_THROW_OUT_ACCEL * CTimer::GetTimeStep());
                        ColSphere = pColData->GetNoOfSpheres();
                    }
                }
            }
        }
    }
}

void CGarages::PrintMessages()
{
    if (CTimer::GetTimeInMilliseconds() >= MessageStartTime && CTimer::GetTimeInMilliseconds() < MessageEndTime)
    {
        // the original's DWARF declares pString here (Android's text nests TheText.Get in each call): cl evaluates
        // arguments right to left, and the original calls Get before the numbers are pushed
        char *pString;

        CFont::SetScale(GARAGE_MESSAGE_SCALE_X * (RsGlobal.screenWidth * (1.0f / DEFAULT_SCREEN_WIDTH)),
                        GARAGE_MESSAGE_SCALE_Y * (RsGlobal.screenHeight * (1.0f / DEFAULT_SCREEN_HEIGHT)));
        CFont::SetProportional(true);
        CFont::SetBackground(false, false);
        CFont::SetCentreSize(RsGlobal.screenWidth -
                             GARAGE_MESSAGE_SIDE_MARGIN * (RsGlobal.screenWidth * (1.0f / DEFAULT_SCREEN_WIDTH)));
        CFont::SetOrientation(FO_CENTRE);
        CFont::SetFontStyle(FO_FONT_STYLE_SPACEAGE);
        CFont::SetColor(HudColour.GetRGBA(HUD_COLOUR_LIGHTBLUE));
        CFont::SetEdge(2);
        CFont::SetDropColor(CRGBA(0, 0, 0, 255));

        if (MessageNumberInString2 >= 0)
        {
            pString = TheText.Get(MessageIDString);
            CMessages::InsertNumberInString(pString, MessageNumberInString, MessageNumberInString2, -1, -1, -1, -1,
                                            gGxtString);
            CFont::PrintString(RsGlobal.screenWidth / 2,
                               GARAGE_MESSAGE_Y * (RsGlobal.screenHeight * (1.0f / DEFAULT_SCREEN_HEIGHT)), gGxtString);
        }
        else if (MessageNumberInString >= 0)
        {
            pString = TheText.Get(MessageIDString);
            CMessages::InsertNumberInString(pString, MessageNumberInString, -1, -1, -1, -1, -1, gGxtString);
            CFont::PrintString(RsGlobal.screenWidth / 2,
                               GARAGE_MESSAGE_Y * (RsGlobal.screenHeight * (1.0f / DEFAULT_SCREEN_HEIGHT)), gGxtString);
        }
        else
        {
            pString = TheText.Get(MessageIDString);
            CFont::PrintString(RsGlobal.screenWidth / 2,
                               GARAGE_MESSAGE_Y * (RsGlobal.screenHeight * (1.0f / DEFAULT_SCREEN_HEIGHT)), pString);
        }
    }
    else
    {
        MessageIDString[0] = '\0';
    }
}

void CGarage::BuildRotatedDoorMatrix(CEntity *pDoor, float RotationAmount)
{
    float Rotation = RotationAmount * -HALFPI;
    float SinRot = CMaths::Sin(Rotation);
    float CosRot = CMaths::Cos(Rotation);

    CVector UpVector(-SinRot * pDoor->GetMatrix().yy, SinRot * pDoor->GetMatrix().xy, CosRot);
    CVector SideVector = CrossProduct(pDoor->GetMatrix().GetForward(), UpVector);

    pDoor->GetMatrix().xx = SideVector.x;
    pDoor->GetMatrix().yx = SideVector.y;
    pDoor->GetMatrix().zx = SideVector.z;
    pDoor->GetMatrix().xz = UpVector.x;
    pDoor->GetMatrix().yz = UpVector.y;
    pDoor->GetMatrix().zz = UpVector.z;
}

// Equivalent: the original looks rewritten after compiling (docs/symptoms/2026-11-06-2358-some-of-the-original-isnt-what-cl-emits.md),
// and the cracked exe (deps/game/gta_sa.exe) starts this function with a jmp into .HOODLUM, so it is one of the moved ones:
// the inlined strcmp's first `cmp al, bl` is 38 D8 here, where cl gives 3A C3: nothing else differs
void CGarages::TriggerMessage(char *pMessageID, Int16 NumberInString, UInt16 Duration, Int16 NumberInString2)
{
    if (strcmp(pMessageID, MessageIDString) == 0 && CTimer::GetTimeInMilliseconds() >= MessageStartTime &&
        CTimer::GetTimeInMilliseconds() <= MessageEndTime)
    {
        if (CTimer::GetTimeInMilliseconds() - MessageStartTime > GARAGE_MESSAGE_REPEAT_AGE)
        {
            MessageStartTime = CTimer::GetTimeInMilliseconds() - GARAGE_MESSAGE_REPEAT_AGE;
            MessageEndTime = MessageStartTime + Duration;
            MessageNumberInString = NumberInString;
            MessageNumberInString2 = NumberInString2;
        }
    }
    else
    {
        strcpy(MessageIDString, pMessageID);
        MessageStartTime = CTimer::GetTimeInMilliseconds();
        MessageEndTime = CTimer::GetTimeInMilliseconds() + Duration;
        MessageNumberInString = NumberInString;
        MessageNumberInString2 = NumberInString2;
    }
}

void CGarages::DeActivateGarage(Int16 NumGarage)
{
    // the original's local: its DWARF declares CGarage *pGarage (garages.cpp:3484), where Android indexes each time
    CGarage *pGarage = &aGarages[NumGarage];

    pGarage->Flags.bDeActivated = true;
}

void CGarages::ActivateGarage(Int16 NumGarage)
{
    // the original's local: its DWARF declares CGarage *pGarage (garages.cpp:3500), where Android indexes each time
    CGarage *pGarage = &aGarages[NumGarage];

    pGarage->Flags.bDeActivated = false;
}

bool CGarages::IsGarageOpen(Int16 NumGarage)
{
    // the original's local: its DWARF declares CGarage *pGarage (garages.cpp:3648), where Android indexes each time
    CGarage *pGarage = &aGarages[NumGarage];

    if (pGarage->GetState() == CGarage::GSTATE_OPEN ||
        pGarage->GetState() == CGarage::GSTATE_OPENEDWAITINGTOBEREACTIVATED)
    {
        return true;
    }
    return false;
}

bool CGarages::IsGarageClosed(Int16 NumGarage)
{
    CGarage *pGarage = &aGarages[NumGarage];

    if (pGarage->GetState() == CGarage::GSTATE_CLOSED)
    {
        return true;
    }
    return false;
}

void CGarage::OpenThisGarage()
{
    if (State == GSTATE_CLOSED || State == GSTATE_CLOSING || State == GSTATE_MISSIONCOMPLETED)
    {
        SetState(GSTATE_OPENING);
    }
}

void CGarage::CloseThisGarage()
{
    if (State == GSTATE_OPEN || State == GSTATE_OPENING)
    {
        SetState(GSTATE_CLOSING);
    }
}

float CGarage::CalcDistToGarageRectangleSquared(float X, float Y)
{
    float DistX, DistY;

    if (X < MinX)
        DistX = X - MinX;
    else if (X > MaxX)
        DistX = X - MaxX;
    else
        DistX = 0.0f;

    if (Y < MinY)
        DistY = Y - MinY;
    else if (Y > MaxY)
        DistY = Y - MaxY;
    else
        DistY = 0.0f;

    return DistX * DistX + DistY * DistY;
}

bool CGarages::IsPointInAGarageCameraZone(CVector Coors)
{
    Int32 Index;

    for (Index = 0; Index < MAX_NUM_GARAGES; Index++)
    {
        if (aGarages[Index].Type != CGarage::GARAGE_NONE &&
            aGarages[Index].IsPointInsideGarage(Coors, GARAGE_CAMERA_ZONE_MARGIN))
            return true;
    }
    return false;
}

bool CGarages::CameraShouldBeOutside()
{
    return bCamShouldBeOutside;
}

float CGarages::FindDoorHeightForMI(UInt32 MI)
{
    return CModelInfo::GetColModel(MI).GetBoundBox().m_vecMax.z -
           CModelInfo::GetModelInfo(MI)->GetColModel().GetBoundBox().m_vecMin.z - GARAGE_DOOR_HEIGHT_MARGIN;
}

void CGarage::TidyUpGarage()
{
    CVehiclePool &pool = CPools::GetVehiclePool();
    CVehicle *pVeh;
    int32 i = pool.GetSize();

    while (--i)
    {
        pVeh = pool.GetSlot(i);
        if (pVeh && (pVeh->GetBaseVehicleType() == VEHICLE_TYPE_CAR || pVeh->GetBaseVehicleType() == VEHICLE_TYPE_BIKE))
        {
            if (IsPointInsideGarage(pVeh->GetPosition()))
            {
                if (pVeh->GetStatus() == STATUS_WRECKED || pVeh->GetMatrix().GetUp().z < GARAGE_TIDY_UPSIDE_DOWN_UP_Z)
                {
                    CWorld::Remove(pVeh);
                    delete pVeh;
                }
            }
        }
    }
}

void CGarage::TidyUpGarageClose()
{
    CVehiclePool &pool = CPools::GetVehiclePool();
    CVehicle *pVeh;
    int32 i = pool.GetSize();
    Int32 ColSphere;
    CVector Center;
    bool bRemove;

    while (--i)
    {
        pVeh = pool.GetSlot(i);
        if (pVeh &&
            (pVeh->GetBaseVehicleType() == VEHICLE_TYPE_CAR || pVeh->GetBaseVehicleType() == VEHICLE_TYPE_BIKE) &&
            pVeh->GetStatus() == STATUS_WRECKED)
        {
            if (IsEntityTouching3D(pVeh))
            {
                bRemove = false;

                if (State != GSTATE_CLOSED)
                {
                    CColModel *pColModel = &pVeh->GetColModel();
                    CCollisionData *pColData = pColModel->GetCollisionData();

                    for (ColSphere = 0; ColSphere < pColData->GetNoOfSpheres(); ColSphere++)
                    {
                        Center = pVeh->GetMatrix() * pColData->GetSphere(ColSphere).m_vecCentre;

                        if (!IsPointInsideGarage(Center, pColData->GetSphere(ColSphere).m_fRadius))
                            bRemove = true;
                    }
                }
                else
                {
                    bRemove = true;
                }

                if (bRemove)
                {
                    CWorld::Remove(pVeh);
                    delete pVeh;
                    // The original has a line here its closing braces don't need, and tests the call above with
                    // `cmp r0, #1; bne`: SelectionDAG inverts a branch whose true successor comes next in the IR. This
                    // continue's edge is the loop's oldest backedge, so LoopSimplify puts the backedge block after the
                    // remove block rather than after the call's block.
                    continue;
                }
            }
        }
    }
}

void CGarages::PlayerArrestedOrDied()
{
    Int32 Index;
    // unused: libGTASA's DWARF lists it (4959, no location) before Index (4958, const 0), so it is a static (a plain
    // local with no location would come after the ones with a value)
    static UInt32 GarageToBeTidied;

    for (Index = 0; Index < MAX_NUM_GARAGES; Index++)
    {
        if (aGarages[Index].Type != CGarage::GARAGE_NONE)
            aGarages[Index].PlayerArrestedOrDied();
    }

    MessageStartTime = MessageEndTime = 0;
}

void CGarage::PlayerArrestedOrDied()
{
    switch (Type)
    {
    case GARAGE_RESPRAY:
        switch (State)
        {
        case GSTATE_CLOSED:
        case GSTATE_CLOSING:
        case GSTATE_OPENING:
            SetState(GSTATE_OPENING);
            break;
        }
        break;
    case GARAGE_OPEN_FOR_LOW_RIDERS:
    case GARAGE_OPEN_FOR_STREET_RACERS:
    case GARAGE_OPEN_FOR_NORMAL_CARS:
        switch (GetState())
        {
        case GSTATE_OPEN:
        case GSTATE_CLOSING:
        case GSTATE_OPENING:
            SetState(GSTATE_CLOSING);
            break;
        }
        break;
    }
}

void CGarage::FindDoorsWithGarage(CObject **ppDoor1, CObject **ppDoor2)
{
    *ppDoor1 = *ppDoor2 = NULL;

    Int8 OurIndex = this - CGarages::aGarages;

    float Dist1 = 99999.9f;
    float Dist2 = 99999.9f;
    CVector TestCoors = CVector(BaseX, BaseY, BaseZ);
    TestCoors += CVector(Delta1X, Delta1Y, 0.0f) * (0.5f * Delta1Length);
    TestCoors += CVector(Delta2X, Delta2Y, 0.0f) * (0.5f * Delta2Length);

    CObjectPool &ObjectPool = CPools::GetObjectPool();
    CObject *pObj;
    Int32 i = ObjectPool.GetSize();

    while (i--)
    {
        pObj = ObjectPool.GetSlot(i);

        if (pObj && pObj->m_Garage == OurIndex)
        {
            float Dist = (TestCoors - pObj->GetPosition()).Magnitude2D();

            if (*ppDoor1)
            {
                if (Dist < Dist1)
                {
                    *ppDoor2 = *ppDoor1;
                    Dist2 = Dist1;
                    *ppDoor1 = pObj;
                    Dist1 = Dist;
                }
                // The null test comes first: line 5229's load is at the condition's start, its || 16 columns on (17 here:
                // the exact spelling is unconfirmed).
                else if (*ppDoor2 == NULL || Dist < Dist2)
                {
                    *ppDoor2 = pObj;
                    Dist2 = Dist;
                }
            }
            else
            {
                *ppDoor1 = pObj;
                Dist1 = Dist;
            }
        }
    }
}

bool CGarage::IsPointInsideGarage(CVector Point)
{
    float DotProd;

    if (Point.z < BaseZ)
        return false;
    if (Point.z > CeilingZ)
        return false;

    DotProd = (Point.x - BaseX) * Delta1X + (Point.y - BaseY) * Delta1Y;
    if (DotProd < 0.0f)
        return false;
    if (DotProd > Delta1Length)
        return false;

    DotProd = (Point.x - BaseX) * Delta2X + (Point.y - BaseY) * Delta2Y;
    if (DotProd < 0.0f)
        return false;
    if (DotProd > Delta2Length)
        return false;

    return true;
}

bool CGarage::IsPointInsideGarage(CVector Point, float Margin)
{
    float DotProd;

    if (Point.z < BaseZ - Margin)
        return false;
    if (Point.z > CeilingZ + Margin)
        return false;

    DotProd = (Point.x - BaseX) * Delta1X + (Point.y - BaseY) * Delta1Y;
    if (DotProd < -Margin)
        return false;
    if (DotProd > Delta1Length + Margin)
        return false;

    DotProd = (Point.x - BaseX) * Delta2X + (Point.y - BaseY) * Delta2Y;
    if (DotProd < -Margin)
        return false;
    if (DotProd > Delta2Length + Margin)
        return false;

    return true;
}

// Equivalent: the original looks rewritten after compiling (docs/symptoms/2026-11-06-2358-some-of-the-original-isnt-what-cl-emits.md),
// and the cracked exe (deps/game/gta_sa.exe) starts this function with a jmp into .HOODLUM, so it is one of the moved ones:
// the loop's padding is three `nop`s, where cl has a `lea ecx, [ecx]`
bool CGarages::IsPointWithinAnyGarage(CVector &Point)
{
    Int32 Garage;

    for (Garage = 0; Garage < MAX_NUM_GARAGES; Garage++)
    {
        switch (aGarages[Garage].Type)
        {
        case CGarage::GARAGE_NONE:
            break;
        default:
            if (aGarages[Garage].IsPointInsideGarage(Point))
                return true;
            break;
        }
    }
    return false;
}

Int32 CGarages::FindGarageForObject(CObject *pObject)
{
    float ClosestDist = 99999.9f;
    Int32 ClosestGarage = -1;

    for (Int32 G = 0; G < NumGarages; G++)
    {
        if (aGarages[G].IsPointInsideGarage(pObject->GetPosition(), GARAGE_DOOR_SEARCH_MARGIN))
        {
            CVector GarageCenter = CVector(aGarages[G].BaseX, aGarages[G].BaseY, aGarages[G].BaseZ);
            GarageCenter += CVector(aGarages[G].Delta1X, aGarages[G].Delta1Y, 0.0f) * (aGarages[G].Delta1Length * 0.5f);
            GarageCenter += CVector(aGarages[G].Delta2X, aGarages[G].Delta2Y, 0.0f) * (aGarages[G].Delta2Length * 0.5f);

            float Dist = (pObject->GetPosition() - GarageCenter).Magnitude();

            if (Dist < ClosestDist)
            {
                ClosestDist = Dist;
                ClosestGarage = G;
            }
        }
    }
    return ClosestGarage;
}

void CObject::ProcessGarageDoorBehaviour()
{
    if (m_Garage < 0)
    {
        m_Garage = CGarages::FindGarageForObject(this);
    }

    if (m_Garage >= 0)
    {
        CVector BaseCoors = m_pRelatedDummy->GetPosition();
        float DoorHeight = CGarages::FindDoorHeightForMI(GetModelIndex());

        if (CGarages::aGarages[m_Garage].Flags.bRotatyDoor)
        {
            GetMatrix().tz =
                DoorHeight * CGarages::aGarages[m_Garage].Openness * GARAGE_ROTATING_DOOR_RISE + BaseCoors.z;

            float Angle = CGarages::aGarages[m_Garage].Openness;
            if (CGarages::aGarages[m_Garage].Flags.bInvertRotation)
                Angle = -Angle;
            CGarage::BuildRotatedDoorMatrix(this, Angle);
        }
        else
        {
            GetMatrix().tz =
                DoorHeight * CGarages::aGarages[m_Garage].Openness / GARAGE_DOOR_RISE_DIVISOR + BaseCoors.z;
        }

        m_nFlags.bUsesCollision = CGarages::aGarages[m_Garage].Flags.bShouldDoorsHaveCollision;

        UpdateRwMatrix();
        UpdateRwFrame();
    }
}

bool CGarages::IsModelIndexADoor(Int32 MI)
{
    if (MI >= 0)
    {
        CBaseModelInfo *pModelInfo = CModelInfo::GetModelInfo(MI);
        if (pModelInfo)
        {
            if (pModelInfo->AsAtomicModelInfoPtr() && pModelInfo->AsAtomicModelInfoPtr()->GetIsGarageDoor())
                return true;
        }
    }
    return false;
}

void CGarages::AllRespraysCloseOrOpen(bool bOpen)
{
    for (Int32 Garage = 0; Garage < NumGarages; Garage++)
    {
        if (aGarages[Garage].Type == CGarage::GARAGE_RESPRAY)
        {
            if (bOpen)
                aGarages[Garage].State = CGarage::GSTATE_OPEN;
            else
                aGarages[Garage].State = CGarage::GSTATE_CLOSED;
        }
    }
}
