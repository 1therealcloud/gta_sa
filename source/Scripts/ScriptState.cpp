// what is left of CTheScripts once the scm interpreter is gone: the state the engine, the native brains and the
// network code still read or write
#include "ScriptState.h"
#include "../Animation/RpAnimBlend.h"
#include "../Collision/ColModel.h"
#include "../Collision/ColPoint.h"
#include "../Collision/Collision.h"
#include "../Control/carctrl.h"
#include "../Control/record.h"
#include "../Core/Camera.h"
#include "../Core/Entity.h"
#include "../Core/Fire.h"
#include "../Core/Pools.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Event/Events.h"
#include "../FrontEnd/Frontend.h"
#include "../FrontEnd/Radar.h"
#include "../Maths/Maths.h"
#include "../Maths/Rect.h"
#include "../Maths/matrix.h"
#include "../ModelInfo/ModelInfo.h"
#include "../ModelInfo/VehicleModelInfo.h"
#include "../Objects/Object.h"
#include "../Peds/Ped.h"
#include "../Peds/PedAttractor.h"
#include "../Peds/PedGroup.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PlayerPed.h"
#include "../Peds/population.h"
#include "../Renderer/2DEffect.h"
#include "../Renderer/Shadows.h"
#include "../Renderer/font.h"
#include "../Renderer/sprite2d.h"
#include "../RwStuff/TxdStore.h"
#include "../skeleton/skeleton.h"
#include "../Task/TaskBasic.h"
#include "../Task/TaskCar.h"
#include "../Task/TaskCarAccessories.h"
#include "../Task/TaskGoTo.h"
#include "../Vehicles/Automobile.h"
#include "../Vehicles/Bike.h"
#include "../Vehicles/Heli.h"
#include "../Vehicles/Planes.h"
#include "../Vehicles/Vehicle.h"

// Camera.cpp
extern "C" bool gAllowScriptedFixedCameraCollision;

intro_text_line CScriptState::IntroTextLines[NUM_INTRO_TEXT_LINES];
UInt16 CScriptState::NumberOfIntroTextLinesThisFrame;
UInt8 CScriptState::UseTextCommands;
Bool8 CScriptState::bUseMessageFormatting;
UInt16 CScriptState::MessageCentre;
UInt16 CScriptState::MessageWidth;
intro_script_rectangle CScriptState::IntroRectangles[NUM_INTRO_RECTANGLES];
UInt16 CScriptState::NumberOfIntroRectanglesThisFrame;
CSprite2d CScriptState::ScriptSprites[NUM_SCRIPT_SPRITES];
UInt32 CScriptState::LastMissionPassedTime;
const Bool8 CScriptState::DbgFlag = FALSE;
Bool8 CScriptState::bPlayerIsOffTheMap;
UInt8 CScriptState::RadarZoomValue;
bool8 CScriptState::RadarShowBlipOnAllLevels;
bool8 CScriptState::HideAllFrontEndMapBlips;
Bool8 CScriptState::bDisplayHud;
float CScriptState::fCameraHeadingWhenPlayerIsAttached;
float CScriptState::fCameraHeadingStepWhenPlayerIsAttached;
Bool8 CScriptState::bEnableCraneRaise;
Bool8 CScriptState::bEnableCraneLower;
Bool8 CScriptState::bEnableCraneRelease;
EScriptCrossHair CScriptState::bDrawCrossHair;
Bool8 CScriptState::bAddNextMessageToPreviousBriefs;
Bool8 CScriptState::bDrawOddJobTitleBeforeFade;
Bool8 CScriptState::bDrawSubtitlesBeforeFade;
Bool8 CScriptState::bMiniGameInProgress;
Int32 CScriptState::bStuntBonusEnabled;
Int16 CScriptState::CardStack[NUM_CARDS_IN_STACK];
Int16 CScriptState::CardStackPosition;
script_searchlight_struct CScriptState::ScriptSearchLightArray[NUM_SCRIPT_SEARCHLIGHTS];
UInt16 CScriptState::NumberOfScriptSearchLights;

static void ResetIntroTextLine(intro_text_line &Line, float WrapX, float CentreSize)
{
    Line.ScriptTextXScale = INTRO_TEXT_X_SCALE;
    Line.ScriptTextYScale = INTRO_TEXT_Y_SCALE;
    Line.ScriptTextColor = CRGBA(225, 225, 225, 255);
    Line.ScriptTextJustify = FALSE;
    Line.ScriptTextRightJustify = FALSE;
    Line.ScriptTextCentre = FALSE;
    Line.ScriptTextBackgrnd = FALSE;
    Line.ScriptTextBackgrndOnlyText = FALSE;
    Line.ScriptTextWrapX = WrapX;
    Line.ScriptTextCentreSize = CentreSize;
    Line.ScriptTextBackgrndColor = CRGBA(128, 128, 128, 128);
    Line.ScriptTextProportional = TRUE;
    Line.ScriptTextDropShadowColour = CRGBA(0, 0, 0, 255);
    Line.ScriptTextDropShadow = 2;
    Line.ScriptTextEdge = 0;
    Line.ScriptTextBeforeFade = FALSE;
    Line.ScriptTextFontStyle = FO_FONT_STYLE_STANDARD;
    Line.ScriptTextAtX = 0.0f;
    Line.ScriptTextAtY = 0.0f;
    memset(Line.ScriptTextLabel, 0, sizeof(Line.ScriptTextLabel));
    Line.NumberToInsert1 = -1;
    Line.NumberToInsert2 = -1;
}

void CScriptState::Init()
{
    UInt16 Counter;

    LastMissionPassedTime = -1;

    bMiniGameInProgress = false;
    bPlayerIsOffTheMap = false;
    RadarZoomValue = 0;
    RadarShowBlipOnAllLevels = false;
    HideAllFrontEndMapBlips = false;
    bDisplayHud = true;
    fCameraHeadingWhenPlayerIsAttached = 0.0f;
    fCameraHeadingStepWhenPlayerIsAttached = 0.0f;

    bEnableCraneRaise = true;
    bEnableCraneLower = true;
    bEnableCraneRelease = true;

    bDrawCrossHair = SCRIPT_CROSSHAIR_OFF;

    gAllowScriptedFixedCameraCollision = false;

    bAddNextMessageToPreviousBriefs = true;

    bDrawOddJobTitleBeforeFade = true;
    bDrawSubtitlesBeforeFade = true;

    // on until the server turns it off
    bStuntBonusEnabled = 1;

    for (Counter = 0; Counter < NUM_INTRO_TEXT_LINES; Counter++)
        ResetIntroTextLine(IntroTextLines[Counter], (float)RsGlobal.screenWidth, (float)RsGlobal.screenWidth);

    NumberOfIntroTextLinesThisFrame = 0;

    UseTextCommands = 0;

    bUseMessageFormatting = false;
    MessageCentre = 0;
    MessageWidth = 0;

    for (Counter = 0; Counter < NUM_INTRO_RECTANGLES; Counter++)
    {
        IntroRectangles[Counter].eWindowType = WINDOW_NONE;
        IntroRectangles[Counter].ScriptRectBeforeFade = false;
        IntroRectangles[Counter].ScriptSpriteIndex = -1;
        IntroRectangles[Counter].ScriptRectMinX = 0.0f;
        IntroRectangles[Counter].ScriptRectMinY = 0.0f;
        IntroRectangles[Counter].ScriptRectMaxX = 0.0f;
        IntroRectangles[Counter].ScriptRectMaxY = 0.0f;
        IntroRectangles[Counter].ScriptRectRotation = 0.0f;
        IntroRectangles[Counter].ScriptRectColour = CRGBA(255, 255, 255, 255);
        IntroRectangles[Counter].pTitle[0] = 0;
        IntroRectangles[Counter].nSwirl = SWIRLS_BOTH;
    }

    NumberOfIntroRectanglesThisFrame = 0;

    RemoveScriptTextureDictionary();

    for (Counter = 0; Counter < NUM_SCRIPT_SEARCHLIGHTS; Counter++)
    {
        ScriptSearchLightArray[Counter].bUsed = false;
        ScriptSearchLightArray[Counter].bClipIfColliding = false;
        ScriptSearchLightArray[Counter].bRenderGroundLight = true;
        ScriptSearchLightArray[Counter].SearchLightState = SEARCHLIGHT_STATIONARY;
        ScriptSearchLightArray[Counter].ReferenceIndex = 1;
        ScriptSearchLightArray[Counter].SearchLightSource.Set(0.0f, 0.0f, 0.0f);
        ScriptSearchLightArray[Counter].SearchLightPointAt.Set(0.0f, 0.0f, 0.0f);
        ScriptSearchLightArray[Counter].Radius = 0.0f;
        ScriptSearchLightArray[Counter].SourceRadius = 0.0f;
        ScriptSearchLightArray[Counter].SearchLightPoint1.Set(0.0f, 0.0f, 0.0f);
        ScriptSearchLightArray[Counter].SearchLightPoint2.Set(0.0f, 0.0f, 0.0f);
        ScriptSearchLightArray[Counter].MoveSpeed = 0.0f;
        ScriptSearchLightArray[Counter].pSearchLightSourceEntity = NULL;
        ScriptSearchLightArray[Counter].pSearchLightTargetEntity = NULL;
        ScriptSearchLightArray[Counter].pSearchLightBase = NULL;
        ScriptSearchLightArray[Counter].pSearchLightHousing = NULL;
        ScriptSearchLightArray[Counter].pSearchLightBulb = NULL;
    }

    NumberOfScriptSearchLights = 0;

    CScripted2dEffects::Init();
    CTaskSequences::Init();
    CPedGroups::Init();
    CInformFriendsEventQueue::Init();
    CInformGroupEventQueue::Init();
    CDecisionMakerTypes::GetDecisionMakerTypes()->Init();
}

// the per-frame half of the old CScriptState::Process: searchlights and the native brains' text reset
void CScriptState::Process()
{
    UInt16 loop;

    ProcessAllSearchLights();

    if (UseTextCommands)
    {
        for (loop = 0; loop < NUM_INTRO_TEXT_LINES; loop++)
            ResetIntroTextLine(IntroTextLines[loop], INTRO_TEXT_WRAP_X, INTRO_TEXT_CENTRE_SIZE);
        NumberOfIntroTextLinesThisFrame = 0;

        for (loop = 0; loop < NUM_INTRO_RECTANGLES; loop++)
        {
            IntroRectangles[loop].eWindowType = WINDOW_NONE;
            IntroRectangles[loop].ScriptRectBeforeFade = FALSE;
        }
        NumberOfIntroRectanglesThisFrame = 0;

        if (UseTextCommands == 1)
            UseTextCommands = 0;
    }
}

Bool8 CUpsideDownCarCheck::IsCarUpsideDown(const CVehicle *pVehicleToCheck)
{
    uint32 nNumWheelsOnGround = 0;

    if (pVehicleToCheck->GetBaseVehicleType() == VEHICLE_TYPE_CAR)
        nNumWheelsOnGround = ((CAutomobile *)pVehicleToCheck)->nNoOfContactWheels;
    else if (pVehicleToCheck->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
        nNumWheelsOnGround = ((CBike *)pVehicleToCheck)->nNoOfContactWheels;

    if ((pVehicleToCheck->GetMatrix().GetUp().z < UPSIDEDOWN_CAR_MAX_UP_Z && nNumWheelsOnGround < 4) ||
        pVehicleToCheck->GetMatrix().GetUp().z < 0.0f)
    {
        if (pVehicleToCheck->CanPedStepOutCar(false))
            return true;
    }
    return false;
}

void CScriptState::DrawScriptSpritesAndRectangles(Bool8 bBeforeFade)
{
    UInt16 loop;
    float CentreX, CentreY, Width, Height;
    float x1, y1, x2, y2, x3, y3, x4, y4;
    float sin_float, cos_float;

    for (loop = 0; loop < NUM_INTRO_RECTANGLES; loop++)
    {
        if (IntroRectangles[loop].ScriptRectBeforeFade == bBeforeFade)
        {
            switch (IntroRectangles[loop].eWindowType)
            {
            case WINDOW_NONE:
                break;

            case WINDOW_HEADER_AND_TEXT:
                FrontEndMenuManager.DrawWindowedText(IntroRectangles[loop].ScriptRectMinX,
                                                     IntroRectangles[loop].ScriptRectMinY,
                                                     IntroRectangles[loop].ScriptRectMaxX, IntroRectangles[loop].pTitle,
                                                     IntroRectangles[loop].pMessage, IntroRectangles[loop].nAlignment);
                break;

            case WINDOW_HEADER_NO_TEXT:
                FrontEndMenuManager.DrawWindow(
                    CRect(IntroRectangles[loop].ScriptRectMinX, IntroRectangles[loop].ScriptRectMinY,
                          IntroRectangles[loop].ScriptRectMaxX, IntroRectangles[loop].ScriptRectMaxY),
                    IntroRectangles[loop].pTitle, 0, CRGBA(0, 0, 0, 190), IntroRectangles[loop].nSwirl, true);
                break;

            case WINDOW_SOLID_COLOUR:
                CSprite2d::DrawRect(CRect(IntroRectangles[loop].ScriptRectMinX, IntroRectangles[loop].ScriptRectMinY,
                                          IntroRectangles[loop].ScriptRectMaxX, IntroRectangles[loop].ScriptRectMaxY),
                                    IntroRectangles[loop].ScriptRectColour);
                break;

            case WINDOW_SPRITE_NO_ROTATION:
                ScriptSprites[IntroRectangles[loop].ScriptSpriteIndex].Draw(
                    CRect(IntroRectangles[loop].ScriptRectMinX, IntroRectangles[loop].ScriptRectMinY,
                          IntroRectangles[loop].ScriptRectMaxX, IntroRectangles[loop].ScriptRectMaxY),
                    IntroRectangles[loop].ScriptRectColour);
                break;

            case WINDOW_SPRITE_WITH_ROTATION:
                CentreX = (IntroRectangles[loop].ScriptRectMinX + IntroRectangles[loop].ScriptRectMaxX) * 0.5f;
                CentreY = (IntroRectangles[loop].ScriptRectMinY + IntroRectangles[loop].ScriptRectMaxY) * 0.5f;
                Width = CentreX - IntroRectangles[loop].ScriptRectMinX;
                Height = CentreY - IntroRectangles[loop].ScriptRectMinY;

                cos_float = CMaths::Cos(IntroRectangles[loop].ScriptRectRotation);
                sin_float = CMaths::Sin(IntroRectangles[loop].ScriptRectRotation);

                // the parentheses keep -Width * cos_float and -Width * sin_float whole, so each is worked out once and
                // added, as the original does: without them cl turns the additions into subtractions. The second
                // products' brackets are libGTASA's too (rows 3058/3059: their vmul at :42, one column after the bare
                // product's `*`)
                x1 = (-Width * cos_float) + (Height * sin_float);
                y1 = (-Width * sin_float) - (Height * cos_float);
                x1 += CentreX;
                y1 += CentreY;

                // The brackets round the first products are libGTASA's (rows 3063/3064: the `*` at :18 and the
                // `+`/`-` at :31, one and two columns after where the bare sum puts them)
                x2 = (Width * cos_float) + Height * sin_float;
                y2 = (Width * sin_float) - Height * cos_float;
                x2 += CentreX;
                y2 += CentreY;

                x3 = (-Width * cos_float) - Height * sin_float;
                y3 = (-Width * sin_float) + Height * cos_float;
                x3 += CentreX;
                y3 += CentreY;

                x4 = Width * cos_float - Height * sin_float;
                y4 = Width * sin_float + Height * cos_float;
                x4 += CentreX;
                y4 += CentreY;

                ScriptSprites[IntroRectangles[loop].ScriptSpriteIndex].Draw(x1, y1, x2, y2, x3, y3, x4, y4,
                                                                            IntroRectangles[loop].ScriptRectColour);
                break;
            }
        }
    }
}

void CScriptState::RemoveScriptTextureDictionary()
{
    UInt16 loop;
    Int32 txdIndex;

    for (loop = 0; loop < NUM_SCRIPT_SPRITES; loop++)
    {
        ScriptSprites[loop].Delete();
    }

    txdIndex = CTxdStore::FindTxdSlot("script");

    if (txdIndex != -1)
    {
        if (CTxdStore::GetTxd(txdIndex))
        {
            CTxdStore::RemoveTxd(txdIndex);
        }
    }
}

int32 CScriptState::GetNewUniqueScriptThingIndex(int32 ArrayIndex, UInt8 ArrayToUse)
{
    int32 UniqueId = -1;

    switch (ArrayToUse)
    {
    case SCRIPT_THING_SEARCHLIGHT:
        if (ScriptSearchLightArray[ArrayIndex].ReferenceIndex < SCRIPT_THING_MAX_REFERENCE)
            ScriptSearchLightArray[ArrayIndex].ReferenceIndex++;
        else
            ScriptSearchLightArray[ArrayIndex].ReferenceIndex = 1;
        UniqueId = (ScriptSearchLightArray[ArrayIndex].ReferenceIndex << SCRIPT_THING_REFERENCE_SHIFT) | ArrayIndex;
        break;
    case SCRIPT_THING_FIRE:
        if (gFireManager.m_Fires[ArrayIndex].ScriptReferenceIndex < SCRIPT_THING_MAX_REFERENCE)
            gFireManager.m_Fires[ArrayIndex].ScriptReferenceIndex++;
        else
            gFireManager.m_Fires[ArrayIndex].ScriptReferenceIndex = 1;
        UniqueId = (gFireManager.m_Fires[ArrayIndex].ScriptReferenceIndex << SCRIPT_THING_REFERENCE_SHIFT) | ArrayIndex;
        break;
    case SCRIPT_THING_2D_EFFECT:
        if (CScripted2dEffects::ScriptReferenceIndex[ArrayIndex] < SCRIPT_THING_MAX_REFERENCE)
            CScripted2dEffects::ScriptReferenceIndex[ArrayIndex]++;
        else
            CScripted2dEffects::ScriptReferenceIndex[ArrayIndex] = 1;
        UniqueId = (CScripted2dEffects::ScriptReferenceIndex[ArrayIndex] << SCRIPT_THING_REFERENCE_SHIFT) | ArrayIndex;
        break;
    case SCRIPT_THING_DECISION_MAKER:
        if (CDecisionMakerTypes::GetDecisionMakerTypes()->ScriptReferenceIndex[ArrayIndex] < SCRIPT_THING_MAX_REFERENCE)
            CDecisionMakerTypes::GetDecisionMakerTypes()->ScriptReferenceIndex[ArrayIndex]++;
        else
            CDecisionMakerTypes::GetDecisionMakerTypes()->ScriptReferenceIndex[ArrayIndex] = 1;
        UniqueId = (CDecisionMakerTypes::GetDecisionMakerTypes()->ScriptReferenceIndex[ArrayIndex]
                    << SCRIPT_THING_REFERENCE_SHIFT) |
                   ArrayIndex;
        break;
    case SCRIPT_THING_PED_GROUP:
        if (CPedGroups::ScriptReferenceIndex[ArrayIndex] < SCRIPT_THING_MAX_REFERENCE)
            CPedGroups::ScriptReferenceIndex[ArrayIndex]++;
        else
            CPedGroups::ScriptReferenceIndex[ArrayIndex] = 1;
        UniqueId = (CPedGroups::ScriptReferenceIndex[ArrayIndex] << SCRIPT_THING_REFERENCE_SHIFT) | ArrayIndex;
        break;
    }
    return UniqueId;
}

int32 CScriptState::GetActualScriptThingIndex(int32 Index, UInt8 ArrayToUse)
{
    UInt32 ReferenceIndexOfThisThing;
    int32 ArrayIndex;

    if (Index == -1)
        return -1;

    ArrayIndex = Index & SCRIPT_THING_INDEX_MASK;
    ReferenceIndexOfThisThing = (UInt32)Index >> SCRIPT_THING_REFERENCE_SHIFT;

    // a miss breaks out to the one `return -1`: the original has a single exit for every miss, and its own return for each hit
    switch (ArrayToUse)
    {
    case SCRIPT_THING_SEARCHLIGHT:
        if (ReferenceIndexOfThisThing != ScriptSearchLightArray[ArrayIndex].ReferenceIndex)
            break;
        if (ScriptSearchLightArray[ArrayIndex].bUsed == FALSE)
            break;
        return ArrayIndex;
    case SCRIPT_THING_FIRE:
        if (ReferenceIndexOfThisThing != gFireManager.m_Fires[ArrayIndex].ScriptReferenceIndex)
            break;
        if (gFireManager.m_Fires[ArrayIndex].m_bCreatedByScript == FALSE)
            break;
        return ArrayIndex;
    case SCRIPT_THING_2D_EFFECT:
        if (ReferenceIndexOfThisThing != CScripted2dEffects::ScriptReferenceIndex[ArrayIndex])
            break;
        if (CScripted2dEffects::ms_activated[ArrayIndex] == FALSE)
            break;
        return ArrayIndex;
    case SCRIPT_THING_DECISION_MAKER:
        if (ReferenceIndexOfThisThing != CDecisionMakerTypes::GetDecisionMakerTypes()->ScriptReferenceIndex[ArrayIndex])
            break;
        if (CDecisionMakerTypes::GetDecisionMakerTypes()->m_bIsActive[ArrayIndex] == FALSE)
            break;
        return ArrayIndex;
    case SCRIPT_THING_PED_GROUP:
        if (ReferenceIndexOfThisThing != CPedGroups::ScriptReferenceIndex[ArrayIndex])
            break;
        if (CPedGroups::ms_activeGroups[ArrayIndex] == FALSE)
            break;
        return ArrayIndex;
    }
    return -1;
}

void CScriptState::HighlightImportantArea(u_native AreaID, float X1, float Y1, float X2, float Y2, float CentreZ)
{
    float MinX, MaxX, MinY, MaxY;
    CVector Temp;

    if (X1 > X2)
    {
        MinX = X2;
        MaxX = X1;
    }
    else
    {
        MinX = X1;
        MaxX = X2;
    }

    if (Y1 > Y2)
    {
        MinY = Y2;
        MaxY = Y1;
    }
    else
    {
        MinY = Y1;
        MaxY = Y2;
    }

    Temp.x = (MinX + MaxX) * 0.5f;
    Temp.y = (MinY + MaxY) * 0.5f;

    if (CentreZ <= SCRIPT_FIND_GROUND_Z)
        Temp.z = CWorld::FindGroundZForCoord(Temp.x, Temp.y) + 2.0f;
    else
        Temp.z = CentreZ;

    CShadows::RenderIndicatorShadow(AreaID, SHAD_TYPE_ADDITIVE, NULL, &Temp, MaxX - Temp.x, 0.0f, 0.0f, Temp.y - MaxY,
                                    0);
}

Bool8 CScriptState::IsPedStopped(CPed *pPedToCheck)
{
    eMoveState PedMoveState;

    if (pPedToCheck->m_nPedFlags.bInVehicle && pPedToCheck->m_pMyVehicle)
    {
        if (pPedToCheck->m_pMyVehicle->GetDistanceTravelled() <= 0.01f * CTimer::GetTimeStep())
            return TRUE;
    }
    else
    {
        if (pPedToCheck->IsPlayer())
        {
            CAnimBlendAssociation *pTempAnim;

            pTempAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPedToCheck->m_pRwObject, ANIM_STD_RUNSTOP1);
            if (pTempAnim)
                return FALSE;
            pTempAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPedToCheck->m_pRwObject, ANIM_STD_RUNSTOP2);
            if (pTempAnim)
                return FALSE;
            pTempAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPedToCheck->m_pRwObject, ANIM_STD_JUMP_LAUNCH);
            if (pTempAnim)
                return FALSE;
            pTempAnim = RpAnimBlendClumpGetAssociation((RpClump *)pPedToCheck->m_pRwObject, ANIM_STD_JUMP_GLIDE);
            if (pTempAnim)
                return FALSE;
        }

        PedMoveState = pPedToCheck->GetMoveState();

        if (PedMoveState >= PEDMOVE_WALK)
            return FALSE;

        if (!pPedToCheck->m_nPedFlags.bIsInTheAir && !pPedToCheck->m_nPedFlags.bIsLanding &&
            pPedToCheck->m_nPedFlags.bIsStanding)
        {
            if (pPedToCheck->m_extractedVelocity.x == 0.0f && pPedToCheck->m_extractedVelocity.y == 0.0f)
                return TRUE;
        }
    }

    return FALSE;
}

void CScriptState::RemoveThisPed(CPed *pPed)
{
    if (pPed)
    {
        bool bIsMissionPed = (pPed->GetCharCreatedBy() == MISSION_CHAR);

        if (pPed->m_nPedFlags.bInVehicle)
        {
            if (pPed->m_pMyVehicle)
            {
                if (pPed->m_pMyVehicle->pDriver == pPed)
                {
                    pPed->m_pMyVehicle->RemoveDriver(false);
                    pPed->m_pMyVehicle->SetStatus(STATUS_ABANDONED);
                    if (pPed->m_pMyVehicle->m_eDoorLockState == CARLOCK_LOCKED_INITIALLY)
                        pPed->m_pMyVehicle->m_eDoorLockState = CARLOCK_UNLOCKED;
                    if (pPed->GetPedType() == PEDTYPE_COP && pPed->m_pMyVehicle->IsLawEnforcementVehicle())
                        pPed->m_pMyVehicle->ChangeLawEnforcerState(FALSE);
                }
                else
                {
                    pPed->m_pMyVehicle->RemovePassenger(pPed);
                }
            }
        }

        CWorld::RemoveReferencesToDeletedObject(pPed);

        delete pPed;

        if (bIsMissionPed)
            CPopulation::ms_nTotalMissionPeds--;
    }
}

void CScriptState::CleanUpThisPed(CPed *pPed)
{
    CPedGroup *pPedGroup;
    Bool8 bTellPedToWander = true;

    if (pPed)
    {
        if (pPed->GetCharCreatedBy() == MISSION_CHAR)
        {
            pPed->SetCharCreatedBy(RANDOM_CHAR);

            if (!pPed->m_nPedFlags.bKeepTasksAfterCleanUp)
            {
                if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
                {
                    if (pPed == pPed->m_pMyVehicle->pDriver)
                    {
                        bTellPedToWander = false;
                        if (pPed->m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_HELI)
                        {
                            // send it away high over the edge of the map
                            CHeli *pHeli = (CHeli *)pPed->m_pMyVehicle;
                            pHeli->AutoPilot.SetMission(CAutoPilot::MISSION_HELI_FLYTOCOORS);
                            pHeli->AutoPilot.TargetCoors = CVector(10000.0f, -10000.0f, 1000.0f);
                            pHeli->m_LowestFlightHeight = pHeli->m_MinHeightAboveTerrain = 1000.0f;
                        }
                        else if (pPed->m_pMyVehicle->GetVehicleType() == VEHICLE_TYPE_PLANE)
                        {
                            CPlane *pPlane = (CPlane *)pPed->m_pMyVehicle;
                            pPlane->AutoPilot.SetMission(CAutoPilot::MISSION_PLANE_FLYTOCOORS);
                            pPlane->AutoPilot.TargetCoors = CVector(10000.0f, 10000.0f, 1000.0f);
                            pPlane->m_LowestFlightHeight = pPlane->m_MinHeightAboveTerrain = 1000.0f;
                        }
                        else if (pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_CAR ||
                                 pPed->m_pMyVehicle->GetBaseVehicleType() == VEHICLE_TYPE_BIKE)
                        {
                            CCarCtrl::JoinCarWithRoadSystem(pPed->m_pMyVehicle);
                            pPed->m_pMyVehicle->AutoPilot.SetMission(CAutoPilot::MISSION_CRUISE);
                        }
                    }
                }

                pPed->SetStayInSamePlaceFlag(false);

                pPedGroup = CPedGroups::GetPedsGroup(pPed);
                if (pPedGroup)
                {
                    if (pPedGroup->GetGroupMembership()->IsFollower(pPed))
                        pPedGroup->GetGroupMembership()->RemoveMember(pPed);
                }

                if (bTellPedToWander)
                {
                    if (pPed->m_nPedFlags.bInVehicle && pPed->m_pMyVehicle)
                    {
                        bool bAlreadyAdded = false;

                        CEvent *pEvent = pPed->GetPedIntelligence()->GetEventOfType(CEventTypes::EVENT_SCRIPT_COMMAND);
                        if (pEvent)
                        {
                            CEventScriptCommand *pEventScript = (CEventScriptCommand *)pEvent;
                            CTask *pTask = pEventScript->GetTask();
                            if (pTask && pTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_SEQUENCE)
                                bAlreadyAdded = true;
                        }

                        if (!bAlreadyAdded)
                        {
                            CTask *pTask = pPed->GetPedIntelligence()->GetTaskPrimary();
                            if (pTask && pTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_SEQUENCE)
                                bAlreadyAdded = true;
                        }

                        if (!bAlreadyAdded)
                        {
                            CTaskComplexSequence *pTaskSequence = new CTaskComplexSequence;
                            CTaskComplexLeaveAnyCar *pTaskLeaveAnyCar = new CTaskComplexLeaveAnyCar(0, true, false);
                            CTaskComplexWander *pTaskWander = CTaskComplexWander::GetWanderTaskByPedType(*pPed);
                            pTaskSequence->AddTask(pTaskLeaveAnyCar);
                            pTaskSequence->AddTask(pTaskWander);
                            CEventScriptCommand event(TASK_PRIORITY_PRIMARY, pTaskSequence, false);
                            pPed->GetPedIntelligence()->AddEvent(event, false);
                        }
                    }
                    else
                    {
                        bool bAlreadyAdded = false;

                        CEvent *pEvent = pPed->GetPedIntelligence()->GetEventOfType(CEventTypes::EVENT_SCRIPT_COMMAND);
                        if (pEvent)
                        {
                            CEventScriptCommand *pEventScript = (CEventScriptCommand *)pEvent;
                            CTask *pTask = pEventScript->GetTask();
                            if (pTask && pTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_WANDER)
                                bAlreadyAdded = true;
                        }

                        if (!bAlreadyAdded)
                        {
                            CTask *pTask = pPed->GetPedIntelligence()->GetTaskPrimary();
                            if (pTask && pTask->GetTaskType() == CTaskTypes::TASK_COMPLEX_WANDER)
                                bAlreadyAdded = true;
                        }

                        if (!bAlreadyAdded)
                        {
                            CTaskComplexWander *pTaskWander = CTaskComplexWander::GetWanderTaskByPedType(*pPed);
                            CEventScriptCommand event(TASK_PRIORITY_PRIMARY, pTaskWander, false);
                            pPed->GetPedIntelligence()->AddEvent(event, false);
                        }
                    }
                }
            }

            CPopulation::ms_nTotalMissionPeds--;
        }
    }
}

void CScriptState::CleanUpThisVehicle(CVehicle *pVehicle)
{
    if (pVehicle)
    {
        if (pVehicle->GetVehicleCreatedBy() == MISSION_VEHICLE)
        {
            pVehicle->m_nVehicleFlags.bIsLocked = FALSE;
            pVehicle->m_nPhysicalFlags.bInfiniteMass = FALSE;
            pVehicle->m_nPhysicalFlags.bCoorsFrozenByScript = FALSE;
            CCarCtrl::RemoveFromInterestingVehicleList(pVehicle);

            CVehicleRecording::StopPlaybackRecordedCar(pVehicle);

            pVehicle->SetVehicleCreatedBy(RANDOM_VEHICLE);
        }
    }
}

void CScriptState::CleanUpThisObject(CObject *pObj)
{
    if (pObj)
    {
        if (pObj->ObjectCreatedBy == MISSION_OBJECT || pObj->ObjectCreatedBy == MISSION_BRAIN_OBJECT)
        {
            pObj->ObjectCreatedBy = TEMP_OBJECT;
            pObj->m_nEndOfLifeTime = CTimer::GetTimeInMilliseconds() + 20000000;  // about five and a half hours
            pObj->m_nParentModelIndex = -1;
            pObj->m_nObjectFlags.bParentIsACar = FALSE;
            CObject::nNoTempObjects++;
        }
    }
}

void CScriptState::ClearSpaceForMissionEntity(const CVector &Coors, CEntity *pEnt)
{
    static CColPoint aTempColPoints[MAX_COLLISION_POINTS];

    float Range;
    Int16 NumberOfCollisions;
    Int32 NumOfCollisionsForCurrentEnt;
    CEntity *pCollidingEnts[SCRIPT_MAX_ENTITIES_FOUND];
    CEntity *pCurrentEnt;

    CPed *pPed;
    CVehicle *pVehicle;
    UInt16 loop;

    CBaseModelInfo *pModelInfo;  // unused

    Range = pEnt->GetBoundRadius();

    NumberOfCollisions = 0;

    CWorld::FindObjectsKindaColliding(Coors, Range, false, &NumberOfCollisions, SCRIPT_MAX_ENTITIES_FOUND, pCollidingEnts,
                                      false, true, true, false, false);

    if (NumberOfCollisions > 0)
    {
        for (loop = 0; loop < NumberOfCollisions; loop++)
        {
            pCurrentEnt = pCollidingEnts[loop];

            if (pCurrentEnt != pEnt)
            {
                // the original spelled the entity types as numbers here (the unit's DWARF has no entity type enum),
                // ENTITY_TYPE_PED as 3. A switch: libGTASA's compare is at the keyword's column (6065:5) and the body
                // one level deeper (6071:11, 6073:29)
                switch (pCurrentEnt->GetType())
                {
                case ENTITY_TYPE_PED:
                    pPed = (CPed *)pCurrentEnt;

                    if (pPed->m_nPedFlags.bInVehicle)
                        pCollidingEnts[loop] = NULL;
                    break;
                }
            }
        }

        for (loop = 0; loop < NumberOfCollisions; loop++)
        {
            pCurrentEnt = pCollidingEnts[loop];

            if (pCurrentEnt != pEnt && pCurrentEnt != NULL)
            {
                CColModel &colModel = pEnt->GetColModel();
                CCollisionData *pColData = colModel.GetCollisionData();

                if (pColData)
                {
                    float nStoreLines = pColData->m_nNoOfLines;
                    if (pColData->m_nNoOfLines > 0)
                        pColData->m_nNoOfLines = 0;

                    NumOfCollisionsForCurrentEnt =
                        CCollision::ProcessColModels(pEnt->GetMatrix(), colModel, pCurrentEnt->GetMatrix(),
                                                     pCurrentEnt->GetColModel(), aTempColPoints, NULL, NULL, false);

                    if (nStoreLines > 0)
                        pColData->m_nNoOfLines = nStoreLines;

                    if (NumOfCollisionsForCurrentEnt > 0)
                    {
                        switch (pCurrentEnt->GetType())
                        {
                        case 2:  // ENTITY_TYPE_VEHICLE
                            pVehicle = (CVehicle *)pCurrentEnt;

                            if (!pVehicle->m_nVehicleFlags.bIsLocked && pVehicle->CanBeDeleted())
                            {
                                if (pVehicle->pDriver)
                                {
                                    CPopulation::RemovePed(pVehicle->pDriver);
                                    CLEAR_REFERENCE(pVehicle->pDriver);
                                    pVehicle->pDriver = NULL;
                                }

                                for (int i = 0; i < pVehicle->m_nMaxPassengers; i++)
                                {
                                    if (pVehicle->pPassengers[i])
                                    {
                                        CPed *pTempPed = pVehicle->pPassengers[i];

                                        pVehicle->RemovePassenger(pTempPed);
                                        CPopulation::RemovePed(pTempPed);
                                    }
                                }

                                CCarCtrl::RemoveFromInterestingVehicleList(pVehicle);

                                CWorld::Remove(pVehicle);
                                delete pVehicle;
                            }
                            break;

                        case ENTITY_TYPE_PED:
                            pPed = (CPed *)pCurrentEnt;

                            if (!pPed->IsPlayer() && pPed->CanBeDeleted())
                                CPopulation::RemovePed(pPed);
                            break;
                        }
                    }
                }
            }
        }
    }
}

int32 CScriptState::AddScriptSearchLight(float NewSourceX, float NewSourceY, float NewSourceZ, CEntity *pSourceEntity,
                                        float NewPointAtX, float NewPointAtY, float NewPointAtZ, float NewRadius,
                                        float NewSourceRadius)
{
    UInt32 Index = 0;

    // as in AddScriptEffectSystem, no found test: a full array writes past its end
    while ((ScriptSearchLightArray[Index].bUsed) && (Index < NUM_SCRIPT_SEARCHLIGHTS))
    {
        Index++;
    }

    ScriptSearchLightArray[Index].bUsed = TRUE;
    ScriptSearchLightArray[Index].bClipIfColliding = FALSE;
    ScriptSearchLightArray[Index].bRenderGroundLight = TRUE;
    ScriptSearchLightArray[Index].SearchLightState = SEARCHLIGHT_STATE_ACTIVE | SEARCHLIGHT_STATIONARY;
    ScriptSearchLightArray[Index].SearchLightSource.Set(NewSourceX, NewSourceY, NewSourceZ);
    ScriptSearchLightArray[Index].SearchLightPointAt.Set(NewPointAtX, NewPointAtY, NewPointAtZ);
    ScriptSearchLightArray[Index].Radius = NewRadius;
    ScriptSearchLightArray[Index].SourceRadius = NewSourceRadius;
    ScriptSearchLightArray[Index].SearchLightPoint1.Set(0.0f, 0.0f, 0.0f);
    ScriptSearchLightArray[Index].SearchLightPoint2.Set(0.0f, 0.0f, 0.0f);
    ScriptSearchLightArray[Index].MoveSpeed = 0.0f;

    CLEAR_REFERENCE(ScriptSearchLightArray[Index].pSearchLightTargetEntity);
    ScriptSearchLightArray[Index].pSearchLightTargetEntity = NULL;

    CLEAR_REFERENCE(ScriptSearchLightArray[Index].pSearchLightSourceEntity);
    ScriptSearchLightArray[Index].pSearchLightSourceEntity = pSourceEntity;
    if (pSourceEntity)
    {
        REGISTER_REFERENCE(pSourceEntity, &ScriptSearchLightArray[Index].pSearchLightSourceEntity);
    }

    CLEAR_REFERENCE(ScriptSearchLightArray[Index].pSearchLightBase);
    ScriptSearchLightArray[Index].pSearchLightBase = NULL;
    CLEAR_REFERENCE(ScriptSearchLightArray[Index].pSearchLightHousing);
    ScriptSearchLightArray[Index].pSearchLightHousing = NULL;
    CLEAR_REFERENCE(ScriptSearchLightArray[Index].pSearchLightBulb);
    ScriptSearchLightArray[Index].pSearchLightBulb = NULL;

    NumberOfScriptSearchLights++;

    return GetNewUniqueScriptThingIndex(Index, SCRIPT_THING_SEARCHLIGHT);
}

void CScriptState::RemoveScriptSearchLight(int32 ScriptSearchLightIndex)
{
    int32 ActualIndex;

    ActualIndex = GetActualScriptThingIndex(ScriptSearchLightIndex, SCRIPT_THING_SEARCHLIGHT);

    if (ActualIndex != -1)
    {
        ScriptSearchLightArray[ActualIndex].bUsed = FALSE;
        ScriptSearchLightArray[ActualIndex].bClipIfColliding = FALSE;
        ScriptSearchLightArray[ActualIndex].bRenderGroundLight = TRUE;
        ScriptSearchLightArray[ActualIndex].SearchLightState = 0;
        ScriptSearchLightArray[ActualIndex].SearchLightSource.Set(0.0f, 0.0f, 0.0f);
        ScriptSearchLightArray[ActualIndex].SearchLightPointAt.Set(0.0f, 0.0f, 0.0f);
        ScriptSearchLightArray[ActualIndex].Radius = 0.0f;
        ScriptSearchLightArray[ActualIndex].SourceRadius = 0.0f;
        ScriptSearchLightArray[ActualIndex].SearchLightPoint1.Set(0.0f, 0.0f, 0.0f);
        ScriptSearchLightArray[ActualIndex].SearchLightPoint2.Set(0.0f, 0.0f, 0.0f);
        ScriptSearchLightArray[ActualIndex].MoveSpeed = 0.0f;

        CLEAR_REFERENCE(ScriptSearchLightArray[ActualIndex].pSearchLightTargetEntity);
        ScriptSearchLightArray[ActualIndex].pSearchLightTargetEntity = NULL;
        CLEAR_REFERENCE(ScriptSearchLightArray[ActualIndex].pSearchLightSourceEntity);
        ScriptSearchLightArray[ActualIndex].pSearchLightSourceEntity = NULL;
        CLEAR_REFERENCE(ScriptSearchLightArray[ActualIndex].pSearchLightBase);
        ScriptSearchLightArray[ActualIndex].pSearchLightBase = NULL;
        CLEAR_REFERENCE(ScriptSearchLightArray[ActualIndex].pSearchLightHousing);
        ScriptSearchLightArray[ActualIndex].pSearchLightHousing = NULL;
        CLEAR_REFERENCE(ScriptSearchLightArray[ActualIndex].pSearchLightBulb);
        ScriptSearchLightArray[ActualIndex].pSearchLightBulb = NULL;

        NumberOfScriptSearchLights--;
    }
}

Bool8 CScriptState::IsPointWithinSearchLight(CVector &Position, Int32 ActualSearchlightIndex)
{
    CVector ForwardEllipseUnitVector, SideEllipseUnitVector, vecCentreOfEllipseToPoint;
    float fLengthOfForwardVector, fLengthOfSideVector;
    float ComponentOfVectorAlongForward, ComponentOfVectorAlongSide;

    Bool8 ReturnValue = FALSE;

    ForwardEllipseUnitVector = ScriptSearchLightArray[ActualSearchlightIndex].vecEllipseForward;
    SideEllipseUnitVector = ScriptSearchLightArray[ActualSearchlightIndex].vecEllipseSide;

    fLengthOfForwardVector = ForwardEllipseUnitVector.NormaliseAndMag();
    fLengthOfSideVector = SideEllipseUnitVector.NormaliseAndMag();

    vecCentreOfEllipseToPoint = Position - ScriptSearchLightArray[ActualSearchlightIndex].vecEllipseCentre;
    ComponentOfVectorAlongForward = DotProduct(vecCentreOfEllipseToPoint, ForwardEllipseUnitVector);
    ComponentOfVectorAlongSide = DotProduct(vecCentreOfEllipseToPoint, SideEllipseUnitVector);

    ComponentOfVectorAlongForward /= fLengthOfForwardVector;
    ComponentOfVectorAlongSide /= fLengthOfSideVector;

    if (ComponentOfVectorAlongForward * ComponentOfVectorAlongForward +
            ComponentOfVectorAlongSide * ComponentOfVectorAlongSide <=
        1.0f)
    {
        ReturnValue = TRUE;
    }

    return ReturnValue;
}

Bool8 CScriptState::IsEntityWithinSearchLight(int32 ScriptSearchLightIndex, CEntity *pEntityToCheck)
{
    int32 ActualIndex;
    CVector EntityPos;

    ActualIndex = GetActualScriptThingIndex(ScriptSearchLightIndex, SCRIPT_THING_SEARCHLIGHT);

    if (ActualIndex >= 0)
    {
        EntityPos = pEntityToCheck->GetPosition();

        if (IsPointWithinSearchLight(EntityPos, ActualIndex))
        {
            return TRUE;
        }
    }

    return FALSE;
}

Bool8 CScriptState::IsEntityWithinAnySearchLight(CEntity *pEntityToCheck, Int32 *pSearchLightIndex)
{
    Int32 ArrayIndex;
    CVector EntityPos;

    *pSearchLightIndex = -1;

    EntityPos = pEntityToCheck->GetPosition();

    ArrayIndex = 0;
    while (ArrayIndex < NUM_SCRIPT_SEARCHLIGHTS)
    {
        if (ScriptSearchLightArray[ArrayIndex].bUsed)
        {
            if (IsPointWithinSearchLight(EntityPos, ArrayIndex))
            {
                *pSearchLightIndex =
                    ArrayIndex | (ScriptSearchLightArray[ArrayIndex].ReferenceIndex << SCRIPT_THING_REFERENCE_SHIFT);
                return TRUE;
            }
        }
        ArrayIndex++;
    }

    return FALSE;
}

void CScriptState::MoveSearchLightBetweenTwoPoints(int32 ScriptSearchLightIndex, float X1, float Y1, float Z1, float X2,
                                                  float Y2, float Z2, float Speed)
{
    int32 ActualIndex;
    script_searchlight_struct *pSearchLight;
    float XDiff, YDiff, DistanceToPoint1Sqr, DistanceToPoint2Sqr;

    ActualIndex = GetActualScriptThingIndex(ScriptSearchLightIndex, SCRIPT_THING_SEARCHLIGHT);

    if (ActualIndex >= 0)
    {
        pSearchLight = &ScriptSearchLightArray[ActualIndex];

        XDiff = pSearchLight->SearchLightPointAt.x - X1;
        YDiff = pSearchLight->SearchLightPointAt.y - Y1;
        DistanceToPoint1Sqr = (XDiff * XDiff) + (YDiff * YDiff);

        XDiff = pSearchLight->SearchLightPointAt.x - X2;
        YDiff = pSearchLight->SearchLightPointAt.y - Y2;
        DistanceToPoint2Sqr = (XDiff * XDiff) + (YDiff * YDiff);

        pSearchLight->SearchLightPoint1.Set(X1, Y1, Z1);
        pSearchLight->SearchLightPoint2.Set(X2, Y2, Z2);

        if (DistanceToPoint1Sqr <= DistanceToPoint2Sqr)
        {
            pSearchLight->SearchLightState = SEARCHLIGHT_STATE_ACTIVE | SEARCHLIGHT_MOVING_TOWARDS_POINT1;
        }
        else
        {
            pSearchLight->SearchLightState = SEARCHLIGHT_STATE_ACTIVE | SEARCHLIGHT_MOVING_TOWARDS_POINT2;
        }

        pSearchLight->MoveSpeed = Speed;

        CLEAR_REFERENCE(pSearchLight->pSearchLightTargetEntity);
        pSearchLight->pSearchLightTargetEntity = NULL;
    }
}

void CScriptState::MoveSearchLightToEntity(int32 ScriptSearchLightIndex, CEntity *pNewSearchLightTargetEntity,
                                          float Speed)
{
    int32 ActualIndex;
    script_searchlight_struct *pSearchLight;

    ActualIndex = GetActualScriptThingIndex(ScriptSearchLightIndex, SCRIPT_THING_SEARCHLIGHT);

    if (ActualIndex >= 0)
    {
        pSearchLight = &ScriptSearchLightArray[ActualIndex];

        pSearchLight->SearchLightState = SEARCHLIGHT_STATE_ACTIVE | SEARCHLIGHT_MOVING_TOWARDS_TARGET_ENTITY;
        pSearchLight->SearchLightPoint1.Set(0.0f, 0.0f, 0.0f);
        pSearchLight->SearchLightPoint2.Set(0.0f, 0.0f, 0.0f);
        pSearchLight->MoveSpeed = Speed;

        CLEAR_REFERENCE(pSearchLight->pSearchLightTargetEntity);
        pSearchLight->pSearchLightTargetEntity = pNewSearchLightTargetEntity;
        REGISTER_REFERENCE(pNewSearchLightTargetEntity, &pSearchLight->pSearchLightTargetEntity);
    }
}

void CScriptState::MoveSearchLightToPointAndStop(int32 ScriptSearchLightIndex, float X1, float Y1, float Z1, float Speed)
{
    int32 ActualIndex;
    script_searchlight_struct *pSearchLight;

    ActualIndex = GetActualScriptThingIndex(ScriptSearchLightIndex, SCRIPT_THING_SEARCHLIGHT);

    if (ActualIndex >= 0)
    {
        pSearchLight = &ScriptSearchLightArray[ActualIndex];

        pSearchLight->SearchLightPoint1.Set(X1, Y1, Z1);
        pSearchLight->SearchLightPoint2.Set(0.0f, 0.0f, 0.0f);
        pSearchLight->SearchLightState = SEARCHLIGHT_STATE_ACTIVE | SEARCHLIGHT_MOVING_TOWARDS_POINT1_TO_STOP;
        pSearchLight->MoveSpeed = Speed;

        CLEAR_REFERENCE(pSearchLight->pSearchLightTargetEntity);
        pSearchLight->pSearchLightTargetEntity = NULL;
    }
}

void CScriptState::AttachSearchlightToSearchlightObject(int32 ScriptSearchLightIndex, CObject *pBaseObject,
                                                       CObject *pHousingObject, CObject *pBulbObject, float OffsetX,
                                                       float OffsetY, float OffsetZ)
{
    int32 ActualIndex;
    script_searchlight_struct *pSearchLight;

    ActualIndex = GetActualScriptThingIndex(ScriptSearchLightIndex, SCRIPT_THING_SEARCHLIGHT);

    if (ActualIndex >= 0)
    {
        pSearchLight = &ScriptSearchLightArray[ActualIndex];

        pSearchLight->SearchLightSource.Set(OffsetX, OffsetY, OffsetZ);

        CLEAR_REFERENCE(pSearchLight->pSearchLightSourceEntity);
        pSearchLight->pSearchLightSourceEntity = NULL;

        CLEAR_REFERENCE(pSearchLight->pSearchLightBase);
        pSearchLight->pSearchLightBase = pBaseObject;
        if (pBaseObject)
        {
            REGISTER_REFERENCE(pBaseObject, (CEntity **)&pSearchLight->pSearchLightBase);
        }

        CLEAR_REFERENCE(pSearchLight->pSearchLightHousing);
        pSearchLight->pSearchLightHousing = pHousingObject;
        if (pHousingObject)
        {
            REGISTER_REFERENCE(pHousingObject, (CEntity **)&pSearchLight->pSearchLightHousing);
        }

        CLEAR_REFERENCE(pSearchLight->pSearchLightBulb);
        pSearchLight->pSearchLightBulb = pBulbObject;
        if (pBulbObject)
        {
            REGISTER_REFERENCE(pBulbObject, (CEntity **)&pSearchLight->pSearchLightBulb);
        }
    }
}

void CScriptState::ProcessAllSearchLights()
{
    UInt8 loop;
    script_searchlight_struct *pSearchLight;
    CVector vecDiff, vecTranslation;
    float DistanceToPoint;

    for (loop = 0; loop < NUM_SCRIPT_SEARCHLIGHTS; loop++)
    {
        pSearchLight = &ScriptSearchLightArray[loop];
        if (pSearchLight->bUsed)
        {
            if (pSearchLight->SearchLightState & SEARCHLIGHT_STATE_ACTIVE)
            {
                switch (pSearchLight->SearchLightState & ~SEARCHLIGHT_STATE_ACTIVE)
                {
                case SEARCHLIGHT_STATIONARY:
                    break;
                case SEARCHLIGHT_MOVING_TOWARDS_POINT1:
                    vecDiff = pSearchLight->SearchLightPoint1 - pSearchLight->SearchLightPointAt;
                    DistanceToPoint = vecDiff.Magnitude();
                    if (DistanceToPoint <= pSearchLight->MoveSpeed)
                    {
                        pSearchLight->SearchLightPointAt = pSearchLight->SearchLightPoint1;
                        pSearchLight->SearchLightState = SEARCHLIGHT_STATE_ACTIVE | SEARCHLIGHT_MOVING_TOWARDS_POINT2;
                    }
                    else
                    {
                        vecDiff.Normalise();
                        vecDiff *= pSearchLight->MoveSpeed;
                        pSearchLight->SearchLightPointAt += vecDiff;
                    }
                    break;
                case SEARCHLIGHT_MOVING_TOWARDS_POINT2:
                    vecDiff = pSearchLight->SearchLightPoint2 - pSearchLight->SearchLightPointAt;
                    DistanceToPoint = vecDiff.Magnitude();
                    if (DistanceToPoint <= pSearchLight->MoveSpeed)
                    {
                        pSearchLight->SearchLightPointAt = pSearchLight->SearchLightPoint2;
                        pSearchLight->SearchLightState = SEARCHLIGHT_STATE_ACTIVE | SEARCHLIGHT_MOVING_TOWARDS_POINT1;
                    }
                    else
                    {
                        vecDiff.Normalise();
                        vecDiff *= pSearchLight->MoveSpeed;
                        pSearchLight->SearchLightPointAt += vecDiff;
                    }
                    break;
                case SEARCHLIGHT_MOVING_TOWARDS_TARGET_ENTITY:
                    vecDiff = pSearchLight->pSearchLightTargetEntity->GetPosition() - pSearchLight->SearchLightPointAt;
                    DistanceToPoint = vecDiff.Magnitude();
                    if (DistanceToPoint <= pSearchLight->MoveSpeed)
                    {
                        pSearchLight->SearchLightPointAt = pSearchLight->pSearchLightTargetEntity->GetPosition();
                    }
                    else
                    {
                        vecDiff.Normalise();
                        vecDiff *= pSearchLight->MoveSpeed;
                        pSearchLight->SearchLightPointAt += vecDiff;
                    }
                    break;
                case SEARCHLIGHT_MOVING_TOWARDS_POINT1_TO_STOP:
                    vecDiff = pSearchLight->SearchLightPoint1 - pSearchLight->SearchLightPointAt;
                    DistanceToPoint = vecDiff.Magnitude();
                    if (DistanceToPoint <= pSearchLight->MoveSpeed)
                    {
                        pSearchLight->SearchLightPointAt = pSearchLight->SearchLightPoint1;
                        pSearchLight->SearchLightState = SEARCHLIGHT_STATE_ACTIVE | SEARCHLIGHT_STATIONARY;
                        pSearchLight->SearchLightPoint1.Set(0.0f, 0.0f, 0.0f);
                        pSearchLight->MoveSpeed = 0.0f;
                    }
                    else
                    {
                        vecDiff.Normalise();
                        vecDiff *= pSearchLight->MoveSpeed;
                        pSearchLight->SearchLightPointAt += vecDiff;
                    }
                    break;
                }

                if (pSearchLight->pSearchLightBulb)
                {
                    vecDiff = pSearchLight->SearchLightPointAt - pSearchLight->pSearchLightBulb->GetPosition();
                    vecDiff.Normalise();

                    float fRotZ = CMaths::ATan2(-vecDiff.x, vecDiff.y);
                    float fRotX = CMaths::ATan2(vecDiff.z, vecDiff.Magnitude2D());

                    // PC reads m_pMat without GetMatrix()'s allocation, here and below
                    vecTranslation = pSearchLight->pSearchLightBulb->GetMatrix().GetTranslate();

                    pSearchLight->pSearchLightBulb->GetMatrix().SetRotateX(fRotX);
                    pSearchLight->pSearchLightBulb->GetMatrix().RotateZ(fRotZ);
                    pSearchLight->pSearchLightBulb->GetMatrix().Translate(vecTranslation);
                    pSearchLight->pSearchLightBulb->UpdateRwMatrix();
                    pSearchLight->pSearchLightBulb->UpdateRwFrame();

                    pSearchLight->pSearchLightHousing->GetMatrix().SetRotateX(fRotX);
                    pSearchLight->pSearchLightHousing->GetMatrix().RotateZ(fRotZ);
                    pSearchLight->pSearchLightHousing->GetMatrix().Translate(vecTranslation);
                    pSearchLight->pSearchLightHousing->UpdateRwMatrix();
                    pSearchLight->pSearchLightHousing->UpdateRwFrame();
                }
            }
        }
    }
}

void CScriptState::RenderAllSearchLights()
{
    UInt8 loop;
    CEntity *pLightSource;
    CVector vecSearchLightSource;

    for (loop = 0; loop < NUM_SCRIPT_SEARCHLIGHTS; loop++)
    {
        if (ScriptSearchLightArray[loop].bUsed)
        {
            pLightSource = ScriptSearchLightArray[loop].pSearchLightSourceEntity;
            if (pLightSource == NULL)
            {
                pLightSource = ScriptSearchLightArray[loop].pSearchLightBulb;
            }

            if (pLightSource == NULL)
            {
                CHeli::SearchLightCone(
                    534 + loop, ScriptSearchLightArray[loop].SearchLightSource,
                    ScriptSearchLightArray[loop].SearchLightPointAt, ScriptSearchLightArray[loop].Radius, 1.0f,
                    ScriptSearchLightArray[loop].bClipIfColliding, ScriptSearchLightArray[loop].bRenderGroundLight,
                    &ScriptSearchLightArray[loop].vecEllipseCentre, &ScriptSearchLightArray[loop].vecEllipseForward,
                    &ScriptSearchLightArray[loop].vecEllipseSide, true, ScriptSearchLightArray[loop].SourceRadius, 0.0f,
                    0.0f, 1.0f);
            }
            else
            {
                vecSearchLightSource = ScriptSearchLightArray[loop].SearchLightSource;
                vecSearchLightSource = Multiply3x3(pLightSource->GetMatrix(), vecSearchLightSource);
                vecSearchLightSource += pLightSource->GetPosition();

                CHeli::SearchLightCone(
                    534 + loop, vecSearchLightSource, ScriptSearchLightArray[loop].SearchLightPointAt,
                    ScriptSearchLightArray[loop].Radius, 1.0f, ScriptSearchLightArray[loop].bClipIfColliding,
                    ScriptSearchLightArray[loop].bRenderGroundLight, &ScriptSearchLightArray[loop].vecEllipseCentre,
                    &ScriptSearchLightArray[loop].vecEllipseForward, &ScriptSearchLightArray[loop].vecEllipseSide, true,
                    ScriptSearchLightArray[loop].SourceRadius, 0.0f, 0.0f, 1.0f);
            }
        }
    }
}

void CScriptState::ScriptConnectLodsFunction(Int32 ObjectId1, Int32 ObjectId2)
{
    CObject *pObj, *pSecondObj;

    pObj = CPools::GetObjectPool().GetAt(ObjectId1);
    pSecondObj = CPools::GetObjectPool().GetAt(ObjectId2);

    pObj->SetLod(pSecondObj);
    pSecondObj->AddLodChild();
    CWorld::Remove(pSecondObj);
    pSecondObj->SetupBigBuilding();
    CWorld::Add(pSecondObj);
}
