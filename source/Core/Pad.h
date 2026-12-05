// Partial: declarations are added as decompiled units need them.
#pragma once

#include "dma.h"
#include <rwcore.h>

// CPad::Phase's values, the PS2 pad's set-up steps
enum
{
    PAD_PHASE_START,
    PAD_PHASE_GET_INFO,
    PAD_PHASE_LOCK_ANALOGUE_BUTTON,
    PAD_PHASE_LOCK_ANALOGUE_BUTTON_CHECK,
    PAD_PHASE_LOCK_ANALOGUE_BUTTON_2ND_PASS,
    PAD_PHASE_LOCK_ANALOGUE_BUTTON_CHECK_2ND_PASS,
    PAD_PHASE_FIND_DUALSHOCK_2,
    PAD_PHASE_SET_PRESSURE_SENSITIVE,
    PAD_PHASE_SET_PRESSURE_SENSITIVE_CHECK,
    PAD_PHASE_SET_VIBRATION,
    PAD_PHASE_GET_FINAL_STATE,
    PAD_PHASE_END,
};

// a stick's full deflection: its values run from -128 to 128, and the code scales it into -1..1 by dividing by the
// float
#define PAD_STICK_MAX 128
#define PAD_STICK_RANGE 128.0f
// what a pressed button reads (CControllerState's buttons run from 0 to 255)
#define PAD_BUTTON_DOWN 255
// a DirectInput button's byte has its high bit set while the button is down (DIJOYSTATE2/DIMOUSESTATE2's rgbButtons)
#define PAD_DI_BUTTON_DOWN 0x80
// CKeyboardState's F1-F12 and its ascii keys
#define PAD_NUM_FUNCTION_KEYS 12
#define PAD_NUM_ASCII_KEYS 256
// CPad's SteeringLeftRightBuffer (the drunk driving delay's frames) and its horn history (field_111)
#define PAD_DRUNK_BUFFER_SIZE 10
#define PAD_HORN_HISTORY_SIZE 5
// the shakes' range from the camera, and the train's shake: its duration and the frequency it adds at the range's edge
#define PAD_SHAKE_MAX_DIST 70.0f
#define PAD_TRAIN_SHAKE_DURATION 100
#define PAD_TRAIN_SHAKE_MIN_FREQ 30.0f
// GetAnaloguePadUp/Down/Left/Right: the stick counts as pushed past this, once it was back within the release value
#define PAD_ANALOGUE_PAD_PRESS 15
#define PAD_ANALOGUE_PAD_RELEASE 5
// the sniper look's dead zone: the stick's range past it is stretched back over PAD_STICK_RANGE
#define PAD_SNIPER_DEAD_ZONE 35.0f
#define PAD_SNIPER_STICK_SCALE (PAD_STICK_RANGE / (PAD_STICK_RANGE - PAD_SNIPER_DEAD_ZONE))

// GetMeleeAttack's and MeleeAttackJustDown's results: the button that is (or was just) pressed (cross, square and
// triangle only when bAllAttacks is set)
#define PAD_MELEE_ATTACK_NONE 0
#define PAD_MELEE_ATTACK_CIRCLE 1
#define PAD_MELEE_ATTACK_CROSS 2
#define PAD_MELEE_ATTACK_SQUARE 3
#define PAD_MELEE_ATTACK_TRIANGLE 4

// DisablePlayerControls' bits: who has taken the player's controls away, each set and cleared by its
// DisableControls*/EnableControls* pair below
#define DISABLE_CONTROLS_CAMERA 0x1
#define DISABLE_CONTROLS_GARAGES 0x4
#define DISABLE_CONTROLS_PED_CODE 0x8
#define DISABLE_CONTROLS_SCRIPT 0x20
#define DISABLE_CONTROLS_PHONES 0x40
#define DISABLE_CONTROLS_CUTSCENES 0x80
#define DISABLE_CONTROLS_SHORT_CUT 0x100

class CPed;
class CPlayerPed;

class CMouseControllerState
{
public:
    bool8 m_bLeftButton;
    bool8 m_bRightButton;
    bool8 m_bMiddleButton;
    bool8 m_bWheelMovedUp;
    bool8 m_bWheelMovedDown;
    bool8 m_bMsFirstXButton;
    bool8 m_bMsSecondXButton;
    float m_fWheelMoved;
    RwV2d m_AmountMoved;
    CMouseControllerState();
    void Clear();
    bool8 CheckForInput();
};

// MousePointerStateHelper is at 0xba6744: code reads and writes m_bUpAndDownInverted directly
class CMousePointerStateHelper
{
public:
    bool m_bLeftAndRightInverted;
    bool m_bUpAndDownInverted;
    uint8 _pad2[2];  // 0x2: UpdateMouse reads all four bytes
    CMousePointerStateHelper() { Init(); }
    void Init() {}
    CMouseControllerState GetMouseSetUp();
    bool GetLeftAndRightInverted() { return m_bLeftAndRightInverted; }
    bool GetUpAndDownInverted() { return m_bUpAndDownInverted; }
    void SetUpAndDownInverted(bool InvertedOrNot) { m_bUpAndDownInverted = InvertedOrNot; }
};

extern CMousePointerStateHelper MousePointerStateHelper;

class CControllerState
{
public:
    int16 LeftStickX;
    int16 LeftStickY;
    int16 RightStickX;
    int16 RightStickY;
    int16 LeftShoulder1;
    int16 LeftShoulder2;
    int16 RightShoulder1;
    int16 RightShoulder2;
    int16 DPadUp;
    int16 DPadDown;
    int16 DPadLeft;
    int16 DPadRight;
    int16 Start;
    int16 Select;
    int16 ButtonSquare;
    int16 ButtonTriangle;
    int16 ButtonCross;  // 0x20
    int16 ButtonCircle;
    int16 ShockButtonL;
    int16 ShockButtonR;
    int16 m_bChatIndicated;
    int16 m_bPedWalk;
    int16 m_bVehicleMouseLook;
    int16 m_bRadioTrackSkip;
    void Clear();
    bool8 CheckForInput();
};

class CKeyboardState
{
public:
    int16 kFunc[PAD_NUM_FUNCTION_KEYS];
    int16 kAscii[PAD_NUM_ASCII_KEYS];  // 0x18
    int16 kESC;
    int16 kINS;
    int16 kDEL;
    int16 kHOME;
    int16 kEND;
    int16 kPGUP;
    int16 kPGDN;
    int16 kUP;
    int16 kDOWN;
    int16 kLEFT;
    int16 kRIGHT;
    int16 kSCROLL_LOCK;
    int16 kPAUSE_BREAK;
    int16 kNUMPAD_NUMLOCK;
    int16 kNUMPAD_DIVIDE;
    int16 kNUMPAD_TIMES;
    int16 kNUMPAD_MINUS;
    int16 kNUMPAD_PLUS;
    int16 kNUMPAD_ENTER;  // 0x23c
    int16 kNUMPAD_DOT;
    int16 kNUMPAD_ONE;
    int16 kNUMPAD_TWO;
    int16 kNUMPAD_THREE;
    int16 kNUMPAD_FOUR;
    int16 kNUMPAD_FIVE;
    int16 kNUMPAD_SIX;
    int16 kNUMPAD_SEVEN;
    int16 kNUMPAD_EIGHT;
    int16 kNUMPAD_NINE;
    int16 kNUMPAD_ZERO;
    int16 kBACKSP;
    int16 kTAB;
    int16 kCAPSLK;
    int16 kENTER;  // 0x25a
    int16 kLSHIFT;
    int16 kRSHIFT;
    int16 k98_SHIFT;
    int16 kLCTRL;
    int16 kRCTRL;
    int16 kLALT;
    int16 kRALT;
    int16 kLEFT_WINDOW_KEY;
    int16 kRIGHT_WINDOW_KEY;
    int16 kWINDOW_RIGHT_CLICK_KEY;
    void Clear();
};

class CPad
{
public:
    CControllerState NewState;  // 0x00
    CControllerState OldState;  // 0x30
    int16 SteeringLeftRightBuffer[PAD_DRUNK_BUFFER_SIZE];  // 0x60
    Int32 DrunkDrivingBufferUsed;  // 0x74
    CControllerState PCTempKeyState;  // 0x78
    CControllerState PCTempJoyState;  // 0xa8
    CControllerState PCTempMouseState;  // 0xd8
    UInt8 Phase;  // 0x108
    UInt16 Mode;  // 0x10a
    Int16 ShakeDur;  // 0x10c
    UInt16 DisablePlayerControls;  // 0x10e
    UInt8 ShakeFreq;  // 0x110
    UInt8 field_111[PAD_HORN_HISTORY_SIZE];  // 0x111: whether the horn was on, a frame each
    UInt8 field_116;  // 0x116: where in it this frame goes
    UInt8 JustOutOfFrontEnd;  // 0x117
    Bool8 bApplyBrakes;  // 0x118
    Bool8 bDisablePlayerEnterCar;  // 0x119
    Bool8 bDisablePlayerDuck;  // 0x11a
    Bool8 bDisablePlayerFireWeapon;  // 0x11b
    Bool8 bDisablePlayerFireWeaponWithL1;  // 0x11c
    Bool8 bDisablePlayerCycleWeapon;  // 0x11d
    Bool8 bDisablePlayerJump;  // 0x11e
    Bool8 bDisablePlayerDisplayVitalStats;  // 0x11f
    UInt32 LastTimeTouched;  // 0x120
    int32 AverageWeapon;  // 0x124
    int32 AverageEntries;  // 0x128
    UInt32 NoShakeBeforeThis;  // 0x12c
    UInt8 NoShakeFreq;  // 0x130
    static CKeyboardState NewKeyState;
    static CKeyboardState OldKeyState;
    static CKeyboardState TempKeyState;
    static CMouseControllerState PCTempMouseControllerState;
    static CMouseControllerState NewMouseControllerState;
    static CMouseControllerState OldMouseControllerState;
    static bool8 m_bMapPadOneToPadTwo;
    static bool8 m_bDebugCamPCOn;
    static void ClearKeyBoardHistory();
    // reads both Enter keys from the keyboard state
    bool8 GetReturnJustDown()
    {
        return (NewKeyState.kNUMPAD_ENTER && !OldKeyState.kNUMPAD_ENTER) ||
               (NewKeyState.kENTER && !OldKeyState.kENTER);
    }
    // reads the keyboard state
    bool GetFunctionKeyJustDown(int FunctionKeyNumOneLess)
    {
        return NewKeyState.kFunc[FunctionKeyNumOneLess] && !OldKeyState.kFunc[FunctionKeyNumOneLess];
    }
    // read the keyboard state
    bool GetAltJustDown()
    {
        return (NewKeyState.kLALT && !OldKeyState.kLALT) || (NewKeyState.kRALT && !OldKeyState.kRALT);
    }
    bool GetTabJustDown() { return NewKeyState.kTAB && !OldKeyState.kTAB; }
    // reads the keyboard state
    bool GetKeyJustDown(char key) { return NewKeyState.kAscii[(uint8)key] && !OldKeyState.kAscii[(uint8)key]; }
    CPad();
    ~CPad() {}
    static void Initialise();
    static CPad *GetPad(int32 nPadNumber);
    static void UpdatePads();
    static void StopPadsShaking();
    static char *EditString(char *pString, Int32 MaxStringLength);
    Int16 GetAnalogueLeftRight();
    Int16 GetAnalogueUpDown();
    static void SetMapPadOneToPadTwo(bool OnOrOff)
    {
        m_bMapPadOneToPadTwo = OnOrOff;
    }
    static void SetDebugCamPC(bool OnOrOff)
    {
        m_bDebugCamPCOn = OnOrOff;
    }
    bool RightStickJustMoved() { return NewState.RightStickY && !OldState.RightStickY; }
    static bool GetMapPadOneToPadTwo() { return m_bMapPadOneToPadTwo; }
    void StopShaking(Int16 PadNum);
    // Phase has reached PAD_PHASE_END; nothing calls it
    bool IsPhaseEnded();
    void SetDrunkInputDelay(Int32 FrameDelay);
    void StartShake(Int16 Duration, UInt8 Frequency, UInt32 DelayAfterThisOne);
    void StartShake_Distance(Int16 Duration, UInt8 Frequency, float X, float Y, float Z);
    void ProcessPCSpecificStuff();
    int16 GetLeftStickX() { return NewState.LeftStickX; }
    int16 GetLeftStickY() { return NewState.LeftStickY; }
    int16 GetRightStickX() { return NewState.RightStickX; }
    int16 GetRightStickY() { return NewState.RightStickY; }
    int16 GetLeftShoulder1() { return NewState.LeftShoulder1; }
    int16 GetLeftShoulder2() { return NewState.LeftShoulder2; }
    int16 GetRightShoulder1() { return NewState.RightShoulder1; }
    int16 GetRightShoulder2() { return NewState.RightShoulder2; }
    int32 GetDPadUp() { return NewState.DPadUp; }
    int32 GetDPadDown() { return NewState.DPadDown; }
    int32 GetDPadLeft() { return NewState.DPadLeft; }
    int32 GetDPadRight() { return NewState.DPadRight; }
    int32 GetStart() { return NewState.Start; }
    int32 GetSelect() { return NewState.Select; }
    int32 GetButtonSquare() { return NewState.ButtonSquare; }
    int32 GetButtonTriangle() { return NewState.ButtonTriangle; }
    int32 GetButtonCross() { return NewState.ButtonCross; }
    int32 GetButtonCircle() { return NewState.ButtonCircle; }
    int32 GetShockButtonL() { return NewState.ShockButtonL; }
    int32 GetShockButtonR() { return NewState.ShockButtonR; }
    bool LeftShoulder1Down()
    {
        if (NewState.LeftShoulder1)
            return true;
        return false;
    }
    bool LeftShoulder1JustDown() { return NewState.LeftShoulder1 && !OldState.LeftShoulder1; }
    bool LeftShoulder1JustUp();
    bool LeftShoulder2JustDown() { return NewState.LeftShoulder2 && !OldState.LeftShoulder2; }
    bool LeftShoulder2JustUp() { return !NewState.LeftShoulder2 && OldState.LeftShoulder2; }
    bool RightShoulder1JustDown() { return NewState.RightShoulder1 && !OldState.RightShoulder1; }
    bool RightShoulder2JustDown() { return !!(NewState.RightShoulder2 && !OldState.RightShoulder2); }
    bool RightShoulder2JustUp() { return !NewState.RightShoulder2 && OldState.RightShoulder2; }
    bool DPadUpJustDown() { return NewState.DPadUp && !OldState.DPadUp; }
    bool DPadUpJustUp() { return !NewState.DPadUp && OldState.DPadUp; }
    bool DPadDownJustDown() { return NewState.DPadDown && !OldState.DPadDown; }
    bool DPadDownJustUp() { return !NewState.DPadDown && OldState.DPadDown; }
    bool DPadLeftJustDown() { return NewState.DPadLeft && !OldState.DPadLeft; }
    bool DPadRightJustDown() { return NewState.DPadRight && !OldState.DPadRight; }
    bool SelectJustDown() { return NewState.Select && !OldState.Select; }
    bool ButtonSquareJustDown() { return NewState.ButtonSquare && !OldState.ButtonSquare; }
    bool ButtonTriangleJustDown() { return NewState.ButtonTriangle && !OldState.ButtonTriangle; }
    bool ButtonCrossJustDown() { return NewState.ButtonCross && !OldState.ButtonCross; }
    bool ButtonCircleJustDown() { return NewState.ButtonCircle && !OldState.ButtonCircle; }
    bool ShockButtonLJustDown() { return NewState.ShockButtonL && !OldState.ShockButtonL; }
    bool ShockButtonLJustUp();
    bool GetPedWalk() { return NewState.m_bPedWalk ? true : false; }
    bool PedWalkJustDown();
    bool GetRadioTrackSkip();
    bool RadioTrackSkipJustDown();
    bool GetVehicleMouseLook() { return NewState.m_bVehicleMouseLook ? true : false; }
    bool VehicleMouseLookJustDown();
    UInt32 GetButtonJustDown();
    UInt32 GetButtonJustUp();
    void ClearMouseHistory();
    bool8 GetConversationYes();
    bool8 GetConversationNo();
    bool8 GetGroupControlForward();
    bool8 GetGroupControlBack();
    bool ConversationYesJustDown();
    bool ConversationNoJustDown();
    bool GroupControlForwardJustDown();
    bool GroupControlBackJustDown();
    // take the ped and return the stick
    Int16 AimWeaponLeftRight(CPed *pPed);
    Int16 AimWeaponUpDown(CPed *pPed);
    Int16 LookAroundLeftRight();
    Int16 LookAroundUpDown();
    int16 GetSteeringLeftRight();
    int16 GetSteeringUpDown();
    Int16 GetCarGunLeftRight();
    Int16 GetCarGunUpDown();
    int16 GetPedWalkLeftRight();
    int16 GetPedWalkUpDown();
    bool GetLookLeft();
    bool GetLookRight();
    Int16 GetLookLeftRight();
    bool GetLookBehindForCar();
    Bool8 GetLookBehindForPed();
    Bool8 GetHorn();
    bool HornJustDown();
    Bool8 GetHydraulicJump();
    Int16 GetCarGunFired();
    Int16 CarGunJustDown();
    Int16 GetHandBrake();
    Int16 GetBrake();
    Bool8 GetExitVehicle();
    bool ExitVehicleJustDown();
    Int8 GetMeleeAttack(bool bAllAttacks = false);
    // what it does isn't known yet
    Int8 MeleeAttackJustDown(bool bAllAttacks = false);
    Bool8 GetStoppie();
    static bool8 bInvertLook4Pad;
    CControllerState ReconcileTwoControllersInput(const CControllerState &From1rstController,
                                                  const CControllerState &From2ndController);
    void StartShake_Train(float X, float Y);
    void Update(Int16 PadNum);
    void Clear(bool bOkToClearTheDisableFlag, bool bReinit);
    UInt32 InputHowLongAgo();
    void SetInputOccured();
    // the stick a ped walks with in first person, or 0 if he's attached to something
    // (CTaskSimplePlayerOnFoot::PlayerControlZeldaWeapon); for SniperModeLookLeftRight
    Int16 SniperModeMoveLeftRight(CPed *pPed);
    // the same for SniperModeLookUpDown
    Int16 SniperModeMoveUpDown(CPed *pPed);
    bool ShockButtonRJustDown() { return NewState.ShockButtonR && !OldState.ShockButtonR; }
    bool ShockButtonRJustUp();
    bool ChatIndicatedJustUp();
    bool ChatIndicatedJustDown();
    void UpdateMouse();
    Int32 GetWeapon(CPlayerPed *pPed);
    void ResetAverageWeapon();
    // AverageWeapon over AverageEntries; nothing calls it
    Int32 GetAverageWeapon();
    bool WeaponJustDown(CPlayerPed *pPed);
    Int16 GetAccelerate();
    bool GetAccelerateJustDown();
    bool CycleCameraModeUpJustDown();
    bool CycleCameraModeDownJustDown();
    bool CycleCameraModeJustDown();
    bool NextStationJustUp();
    bool LastStationJustUp();
    bool UserTrackSkipButtonJustPressed() { return NewState.m_bRadioTrackSkip && !OldState.m_bRadioTrackSkip; }
    bool CycleWeaponLeftJustDown();
    bool CycleWeaponRightJustDown();
    Bool8 GetTarget();
    bool TargetJustDown();
    Bool8 GetDuck();
    bool DuckJustDown();
    Bool8 GetJump();
    bool JumpJustDown();
    Bool8 GetSprint();
    bool SprintJustDown();
    bool ShiftTargetLeftJustDown();
    bool ShiftTargetRightJustDown();
    bool GetAnaloguePadLeftJustUp();
    bool GetAnaloguePadRightJustUp();
    bool CollectPickupJustDown();
    Bool8 GetForceCameraBehindPlayer();
    Bool8 SniperZoomIn();
    Bool8 SniperZoomOut();
    Int16 SniperModeLookLeftRight(CPed *pPed);
    Int16 SniperModeLookUpDown(CPed *pPed);
    static bool8 bSniperAllowMovement;
    static bool8 bSniperAimWithRightStick;
    bool GetAnaloguePadUp();
    bool GetAnaloguePadDown();
    bool GetAnaloguePadLeft();
    bool GetAnaloguePadRight();
    // reads the keyboard state
    bool GetEscapeJustDown()
    {
        if (NewKeyState.kESC && !OldKeyState.kESC)
            return true;
        return false;
    }
    // read the keyboard state
    bool8 GetReturnJustUp()
    {
        return (!NewKeyState.kNUMPAD_ENTER && OldKeyState.kNUMPAD_ENTER) || (!NewKeyState.kENTER && OldKeyState.kENTER);
    }
    bool GetBackspaceJustDown()
    {
        if (NewKeyState.kBACKSP && !OldKeyState.kBACKSP)
            return true;
        return false;
    }
    bool GetUpArrowJustDown() { return NewKeyState.kUP && !OldKeyState.kUP; }
    bool GetDownArrowJustDown() { return NewKeyState.kDOWN && !OldKeyState.kDOWN; }
    bool GetLeftArrowJustDown() { return NewKeyState.kLEFT && !OldKeyState.kLEFT; }
    bool GetRightArrowJustDown() { return NewKeyState.kRIGHT && !OldKeyState.kRIGHT; }
    bool GetLeftArrowJustUp();
    bool GetRightArrowJustUp();
    // Frontend_PC.cpp, its only user, defines it
    bool GetLeftArrow();
    static void FixPadsAfterSave();
    static RwInt32 *EditCodesForControls(RwInt32 *pRwKeyCode, Int32 MaxCodeLength);
    bool DPadLeftDown() { return NewState.DPadLeft ? true : false; }
    bool DPadRightDown() { return NewState.DPadRight ? true : false; }
    bool ButtonCrossJustUp() { return !NewState.ButtonCross && OldState.ButtonCross; }
    bool8 GetLeftMouseButtonOn() { return NewMouseControllerState.m_bLeftButton; }
    bool8 GetRightMouseButtonOn() { return NewMouseControllerState.m_bRightButton; }
    bool8 GetFirstXButtonMouseButtonOn();
    bool8 GetSecondXButtonMouseButtonOn();
    bool8 GetMsWheelBackward() { return NewMouseControllerState.m_bWheelMovedDown; }
    bool8 GetMsWheelForward() { return NewMouseControllerState.m_bWheelMovedUp; }
    float GetAmountWheelMoved() { return NewMouseControllerState.m_fWheelMoved; }
    bool8 GetLeftMouseButtonJustDown()
    {
        return NewMouseControllerState.m_bLeftButton && !OldMouseControllerState.m_bLeftButton;
    }
    bool8 GetLeftMouseButtonJustUp()
    {
        return !NewMouseControllerState.m_bLeftButton && OldMouseControllerState.m_bLeftButton;
    }
    bool8 GetRightMouseButtonJustDown()
    {
        return NewMouseControllerState.m_bRightButton && !OldMouseControllerState.m_bRightButton;
    }
    bool8 GetMiddleMouseButtonJustDown()
    {
        return NewMouseControllerState.m_bMiddleButton && !OldMouseControllerState.m_bMiddleButton;
    }
    bool8 GetMouseWheelForwardJustDown()
    {
        return NewMouseControllerState.m_bWheelMovedUp && !OldMouseControllerState.m_bWheelMovedUp;
    }
    bool8 GetMouseWheelBackwardJustDown()
    {
        return NewMouseControllerState.m_bWheelMovedDown && !OldMouseControllerState.m_bWheelMovedDown;
    }
    bool8 GetFirstXButtonMouseButtonJustDown()
    {
        return NewMouseControllerState.m_bMsFirstXButton && !OldMouseControllerState.m_bMsFirstXButton;
    }
    bool8 GetSecondXButtonMouseButtonJustDown()
    {
        return NewMouseControllerState.m_bMsSecondXButton && !OldMouseControllerState.m_bMsSecondXButton;
    }
    RwV2d GetAmountMouseMoved() { return NewMouseControllerState.m_AmountMoved; }
    bool IsDisabled() { return DisablePlayerControls != 0 ? true : false; }
    void DisableControlsCamera() { DisablePlayerControls |= DISABLE_CONTROLS_CAMERA; }
    void EnableControlsCamera() { DisablePlayerControls &= ~DISABLE_CONTROLS_CAMERA; }
    void DisableControlsCranes();
    void EnableControlsCranes();
    void DisableControlsGarages() { DisablePlayerControls |= DISABLE_CONTROLS_GARAGES; }
    void EnableControlsGarages() { DisablePlayerControls &= ~DISABLE_CONTROLS_GARAGES; }
    void DisableControlsPedCode() { DisablePlayerControls |= DISABLE_CONTROLS_PED_CODE; }
    void EnableControlsPedCode() { DisablePlayerControls &= ~DISABLE_CONTROLS_PED_CODE; }
    void DisableControlsFadeOut();
    void EnableControlsFadeOut();
    void DisableControlsCutscenes() { DisablePlayerControls |= DISABLE_CONTROLS_CUTSCENES; }
    void EnableControlsCutscenes() { DisablePlayerControls &= ~DISABLE_CONTROLS_CUTSCENES; }
    void DisableControlsPhones() { DisablePlayerControls |= DISABLE_CONTROLS_PHONES; }
    void EnableControlsPhones() { DisablePlayerControls &= ~DISABLE_CONTROLS_PHONES; }
    void DisableControlsShortCut() { DisablePlayerControls |= DISABLE_CONTROLS_SHORT_CUT; }
    void EnableControlsShortCut() { DisablePlayerControls &= ~DISABLE_CONTROLS_SHORT_CUT; }
    void DisableControlsScript() { DisablePlayerControls |= DISABLE_CONTROLS_SCRIPT; }
    void EnableControlsScript() { DisablePlayerControls &= ~DISABLE_CONTROLS_SCRIPT; }
};

extern CPad Pads[];

// sa-mp: what its SetCursorMode patches out of the pad update
extern bool gbPadKeyboardDisabled;      // UpdatePads' AffectPadFromKeyBoard call (0x541df5)
extern bool gbPadMouseDisabled;         // UpdateMouse's device read (0x53f417)
extern bool gbPadMousePointersDisabled; // UpdateMouse's movement and wheel stores (0x53f47a)

// Pad.cpp's debug key test, which the renderers call
void LittleTest();
