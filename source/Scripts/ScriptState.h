// what is left of CTheScripts without the scm interpreter: hud/text state, searchlights, the card stack and the
// helpers the engine, the native brains and the network code use
#pragma once

#include <rwcore.h>
#include <string.h>

#include "../Renderer/color.h"

#include "../Core/dma.h"
#include "../Maths/Vector.h"
#include "../Core/Debug.h"

class CEntity;
class CObject;
class CPed;
class CSprite2d;
class CVehicle;

#define SCRIPT_TEXT_LABEL_LENGTH 8
#define NUM_INTRO_TEXT_LINES 96
#define NUM_INTRO_RECTANGLES 128
#define NUM_SCRIPT_SPRITES 128
#define NUM_CARDS_IN_STACK 312  // six decks of 52
#define NUM_CARDS_IN_DECK 52
#define NUM_SCRIPT_SEARCHLIGHTS 8

// a script thing's handle: its array index in the low 16 bits and its slot's reference count above
#define SCRIPT_THING_INDEX_MASK 0xffff
#define SCRIPT_THING_REFERENCE_SHIFT 16
#define SCRIPT_THING_MAX_REFERENCE 0xfffe

// a z coordinate at or below this asks for the ground's
#define SCRIPT_FIND_GROUND_Z (-100.0f)

#define UPSIDEDOWN_CAR_MAX_UP_Z 0.3f

// intro text line defaults: scale, and the per-frame reset's wrap and centre size on the 640-wide screen
#define INTRO_TEXT_X_SCALE 0.48f
#define INTRO_TEXT_Y_SCALE 1.12f
#define INTRO_TEXT_WRAP_X 182.0f
#define INTRO_TEXT_CENTRE_SIZE DEFAULT_SCREEN_WIDTH

#define SCRIPT_STAND_STILL_FOREVER 999999  // a stand still time that never runs out
#define SCRIPT_MAX_ENTITIES_FOUND 16
#define SCRIPT_LOOK_AT_FOREVER 0x7fffffff

// script_searchlight_struct::SearchLightState's top bit: set while the light moves
#define SEARCHLIGHT_STATE_ACTIVE 0x80

// the vehicle mod slots
enum
{
    VEHICLE_UPGRADE_BONNET,
    VEHICLE_UPGRADE_BONNET_LEFT_RIGHT,
    VEHICLE_UPGRADE_SPOILER,
    VEHICLE_UPGRADE_WING,
    VEHICLE_UPGRADE_FRONT_BULLBAR,
    VEHICLE_UPGRADE_REAR_BULLBAR,
    VEHICLE_UPGRADE_FRONT_LIGHTS,
    VEHICLE_UPGRADE_ROOF,
    VEHICLE_UPGRADE_NITRO,
    VEHICLE_UPGRADE_HYDRAULICS,
    VEHICLE_UPGRADE_STEREO,
    VEHICLE_REPLACEMENT_CHASSIS,
    VEHICLE_REPLACEMENT_WHEEL,
    VEHICLE_REPLACEMENT_EXHAUST,
    VEHICLE_REPLACEMENT_FRONT_BUMPER,
    VEHICLE_REPLACEMENT_REAR_BUMPER,
    VEHICLE_REPLACEMENT_MISC,
};

enum EScriptCrossHair
{
    SCRIPT_CROSSHAIR_OFF,
    SCRIPT_CROSSHAIR_NORMAL,
    SCRIPT_CROSSHAIR_CAMERA,
};

class CUpsideDownCarCheck
{
public:
    Bool8 IsCarUpsideDown(const CVehicle *pVehicleToCheck);
};

struct intro_text_line
{
    float ScriptTextXScale;
    float ScriptTextYScale;
    CRGBA ScriptTextColor;
    Bool8 ScriptTextJustify;
    Bool8 ScriptTextCentre;
    Bool8 ScriptTextBackgrnd;
    Bool8 ScriptTextBackgrndOnlyText;
    float ScriptTextWrapX;
    float ScriptTextCentreSize;
    CRGBA ScriptTextBackgrndColor;
    Bool8 ScriptTextProportional;
    CRGBA ScriptTextDropShadowColour;
    Int8 ScriptTextDropShadow;
    Int8 ScriptTextEdge;
    Bool8 ScriptTextBeforeFade;
    Bool8 ScriptTextRightJustify;
    UInt8 Pad;
    Int32 ScriptTextFontStyle;
    float ScriptTextAtX;
    float ScriptTextAtY;
    Char ScriptTextLabel[SCRIPT_TEXT_LABEL_LENGTH];
    Int32 NumberToInsert1;
    Int32 NumberToInsert2;
};

enum EScriptWindowType
{
    WINDOW_NONE,
    WINDOW_HEADER_AND_TEXT,
    WINDOW_HEADER_NO_TEXT,
    WINDOW_SOLID_COLOUR,
    WINDOW_SPRITE_NO_ROTATION,
    WINDOW_SPRITE_WITH_ROTATION,
};

struct intro_script_rectangle
{
    EScriptWindowType eWindowType;
    Bool8 ScriptRectBeforeFade;
    Int16 ScriptSpriteIndex;
    float ScriptRectMinX;
    float ScriptRectMinY;
    float ScriptRectMaxX;
    float ScriptRectMaxY;
    float ScriptRectRotation;
    CRGBA ScriptRectColour;
    char pTitle[10];
    char pMessage[10];
    int32 nAlignment;
    int32 nSwirl;
};

// SearchLightState's low bits
enum
{
    SEARCHLIGHT_STATIONARY,
    SEARCHLIGHT_MOVING_TOWARDS_POINT1,
    SEARCHLIGHT_MOVING_TOWARDS_POINT2,
    SEARCHLIGHT_MOVING_TOWARDS_TARGET_ENTITY,
    SEARCHLIGHT_MOVING_TOWARDS_POINT1_TO_STOP,
};

struct script_searchlight_struct
{
    Bool8 bUsed;
    Bool8 bClipIfColliding;
    Bool8 bRenderGroundLight;
    UInt8 SearchLightState;
    UInt16 ReferenceIndex;
    CVector SearchLightSource;
    CVector SearchLightPointAt;
    float Radius;
    float SourceRadius;
    CVector SearchLightPoint1;
    CVector SearchLightPoint2;
    float MoveSpeed;
    CEntity *pSearchLightSourceEntity;
    CEntity *pSearchLightTargetEntity;
    CObject *pSearchLightBase;
    CObject *pSearchLightHousing;
    CObject *pSearchLightBulb;
    CVector vecEllipseCentre;
    CVector vecEllipseForward;
    CVector vecEllipseSide;
};

// GetNewUniqueScriptThingIndex's and GetActualScriptThingIndex's ArrayToUse
#define SCRIPT_THING_SEARCHLIGHT 2
#define SCRIPT_THING_FIRE 5  // gFireManager.m_Fires
#define SCRIPT_THING_2D_EFFECT 6  // CScripted2dEffects (attractors)
#define SCRIPT_THING_DECISION_MAKER 7  // CDecisionMakerTypes
#define SCRIPT_THING_PED_GROUP 8  // CPedGroups

class CScriptState
{
public:
    static intro_text_line IntroTextLines[NUM_INTRO_TEXT_LINES];
    static UInt16 NumberOfIntroTextLinesThisFrame;
    static UInt8 UseTextCommands;
    static Bool8 bUseMessageFormatting;
    static UInt16 MessageCentre;
    static UInt16 MessageWidth;
    static intro_script_rectangle IntroRectangles[NUM_INTRO_RECTANGLES];
    static UInt16 NumberOfIntroRectanglesThisFrame;
    static CSprite2d ScriptSprites[NUM_SCRIPT_SPRITES];
    static UInt32 LastMissionPassedTime;
    static const Bool8 DbgFlag;
    static Bool8 bPlayerIsOffTheMap;
    static UInt8 RadarZoomValue;
    static bool8 RadarShowBlipOnAllLevels;
    static bool8 HideAllFrontEndMapBlips;
    static Bool8 bDisplayHud;
    static float fCameraHeadingWhenPlayerIsAttached;
    static float fCameraHeadingStepWhenPlayerIsAttached;
    static Bool8 bEnableCraneRaise;
    static Bool8 bEnableCraneLower;
    static Bool8 bEnableCraneRelease;
    static EScriptCrossHair bDrawCrossHair;
    static Bool8 bAddNextMessageToPreviousBriefs;
    static Bool8 bDrawOddJobTitleBeforeFade;
    static Bool8 bDrawSubtitlesBeforeFade;
    static Bool8 bMiniGameInProgress;
    // was main.scm's global 709 (0xa4a474), which sa-mp writes to toggle stunt bonuses
    static Int32 bStuntBonusEnabled;
    static Int16 CardStack[NUM_CARDS_IN_STACK];
    static Int16 CardStackPosition;
    static script_searchlight_struct ScriptSearchLightArray[NUM_SCRIPT_SEARCHLIGHTS];
    static UInt16 NumberOfScriptSearchLights;

    static void Init();
    static void Process();
    static void Shutdown() { RemoveScriptTextureDictionary(); }
    static void RemoveScriptTextureDictionary();
    static void DrawScriptSpritesAndRectangles(Bool8 bBeforeFade);

    // no missions in multiplayer
    static bool8 IsPlayerOnAMission() { return FALSE; }

    static void ClearSpaceForMissionEntity(const CVector &Coors, CEntity *pEnt);
    static void HighlightImportantArea(u_native AreaID, float X1, float Y1, float X2, float Y2, float CentreZ);
    static Bool8 IsPedStopped(CPed *pPedToCheck);
    static void RemoveThisPed(CPed *pPed);
    static void CleanUpThisPed(CPed *pPed);
    static void CleanUpThisVehicle(CVehicle *pVehicle);
    static void CleanUpThisObject(CObject *pObj);
    static int32 GetNewUniqueScriptThingIndex(int32 ArrayIndex, UInt8 ArrayToUse);
    static int32 GetActualScriptThingIndex(int32 Index, UInt8 ArrayToUse);

    static int32 AddScriptSearchLight(float NewSourceX, float NewSourceY, float NewSourceZ, CEntity *pSourceEntity,
                                      float NewPointAtX, float NewPointAtY, float NewPointAtZ, float NewRadius,
                                      float NewSourceRadius);
    static void RemoveScriptSearchLight(int32 ScriptSearchLightIndex);
    static Bool8 IsPointWithinSearchLight(CVector &Position, Int32 ActualSearchlightIndex);
    static Bool8 IsEntityWithinSearchLight(int32 ScriptSearchLightIndex, CEntity *pEntityToCheck);
    static Bool8 IsEntityWithinAnySearchLight(CEntity *pEntityToCheck, Int32 *pSearchLightIndex);
    static void MoveSearchLightBetweenTwoPoints(int32 ScriptSearchLightIndex, float X1, float Y1, float Z1, float X2,
                                                float Y2, float Z2, float Speed);
    static void MoveSearchLightToEntity(int32 ScriptSearchLightIndex, CEntity *pNewSearchLightTargetEntity,
                                        float Speed);
    static void MoveSearchLightToPointAndStop(int32 ScriptSearchLightIndex, float X1, float Y1, float Z1, float Speed);
    static void ProcessAllSearchLights();
    static void RenderAllSearchLights();
    static UInt16 GetNumberOfSearchLights() { return NumberOfScriptSearchLights; }
    static void AttachSearchlightToSearchlightObject(int32 ScriptSearchLightIndex, CObject *pBaseObject,
                                                     CObject *pHousingObject, CObject *pBulbObject, float OffsetX,
                                                     float OffsetY, float OffsetZ);

    static void ScriptConnectLodsFunction(Int32 ObjectId1, Int32 ObjectId2);
};
