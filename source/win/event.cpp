#pragma hdrstop
// the game's "Create Precompiled Header" file: /Yc with no name makes the precompiled header (the forced include) at
// the pragma above and compiles the rest of this file without it, which gives its .bss the original's order
// (tools/build.py's PCH_CREATOR, docs/decompiling.md#linking-with-link-70)
#include "../skeleton/skeleton.h"
#include "../Core/Pad.h"
#include "../Core/controllerconfig.h"
#include "../Core/Camera.h"
// not in Android's: the original's file works out Camera.h's and then handlingMgr.h's constants at startup (855e40-855ee0,
// #383). Reading Camera.h (for TheCamera) gives it MIN_HORIZONTAL_ACCEL, and the exe has no other slot for it between
// WeaponInfo.cpp's initialisers and these; protCheck.cpp, next in link order, reads neither header, as in Android's
#include "../Vehicles/handlingMgr.h"
#include "../FrontEnd/Frontend.h"

// Android's (event.cpp:6); nothing on PC reads it
RwInt32 LastFiveKeyPresses[5];

// PC's, not in Android's event.cpp: a key goes into CPad::TempKeyState, and with pad one mapped to pad two the letter
// keys drive pad two's PCTempKeyState. Not static, as KeyboardHandler calls them with the standard convention.
RsEventStatus HandleKeyDown(RsKeyStatus *pKeyStatus)
{
    CPad *pad0 = CPad::GetPad(0);
    CPad *pad1 = CPad::GetPad(1);
    RwInt32 c = pKeyStatus->keyCharCode;

    if (c != rsNULL)
    {
        switch (c)
        {
        case rsESC:
            CPad::TempKeyState.kESC = 255;
            break;
        case rsINS:
            CPad::TempKeyState.kINS = 255;
            break;
        case rsDEL:
            CPad::TempKeyState.kDEL = 255;
            break;
        case rsHOME:
            CPad::TempKeyState.kHOME = 255;
            break;
        case rsEND:
            CPad::TempKeyState.kEND = 255;
            break;
        case rsPGUP:
            CPad::TempKeyState.kPGUP = 255;
            break;
        case rsPGDN:
            CPad::TempKeyState.kPGDN = 255;
            break;
        case rsUP:
            CPad::TempKeyState.kUP = 255;
            break;
        case rsDOWN:
            CPad::TempKeyState.kDOWN = 255;
            break;
        case rsLEFT:
            CPad::TempKeyState.kLEFT = 255;
            break;
        case rsRIGHT:
            CPad::TempKeyState.kRIGHT = 255;
            break;
        case rsNUMLOCK:
            CPad::TempKeyState.kNUMPAD_NUMLOCK = 255;
            break;
        case rsNUMPAD_DOT:
            CPad::TempKeyState.kNUMPAD_DOT = 255;
            break;
        case rsNUMPAD_ONE:
            CPad::TempKeyState.kNUMPAD_ONE = 255;
            break;
        case rsNUMPAD_TWO:
            CPad::TempKeyState.kNUMPAD_TWO = 255;
            break;
        case rsNUMPAD_THREE:
            CPad::TempKeyState.kNUMPAD_THREE = 255;
            break;
        case rsNUMPAD_FOUR:
            CPad::TempKeyState.kNUMPAD_FOUR = 255;
            break;
        case rsNUMPAD_FIVE:
            CPad::TempKeyState.kNUMPAD_FIVE = 255;
            break;
        case rsNUMPAD_SIX:
            CPad::TempKeyState.kNUMPAD_SIX = 255;
            break;
        case rsNUMPAD_SEVEN:
            CPad::TempKeyState.kNUMPAD_SEVEN = 255;
            break;
        case rsNUMPAD_EIGHT:
            CPad::TempKeyState.kNUMPAD_EIGHT = 255;
            break;
        case rsNUMPAD_NINE:
            CPad::TempKeyState.kNUMPAD_NINE = 255;
            break;
        case rsNUMPAD_ZERO:
            CPad::TempKeyState.kNUMPAD_ZERO = 255;
            break;
        case rsNUMPAD_FRW_SLASH:
            CPad::TempKeyState.kNUMPAD_DIVIDE = 255;
            break;
        case rsNUMPAD_STAR:
            CPad::TempKeyState.kNUMPAD_TIMES = 255;
            break;
        case rsNUMPAD_MINUS:
            CPad::TempKeyState.kNUMPAD_MINUS = 255;
            break;
        case rsNUMPAD_ENTER:
            CPad::TempKeyState.kNUMPAD_ENTER = 255;
            break;
        case rsNUMPAD_PLUS_SIGN:
            CPad::TempKeyState.kNUMPAD_PLUS = 255;
            break;
        case rsENTER:
            CPad::TempKeyState.kENTER = 255;
            break;
        case rsSCROLL_LOCK:
            CPad::TempKeyState.kSCROLL_LOCK = 255;
            break;
        case rsPAUSE_BREAK:
            CPad::TempKeyState.kPAUSE_BREAK = 255;
            break;
        case rsBACKSP:
            CPad::TempKeyState.kBACKSP = 255;
            break;
        case rsTAB:
            CPad::TempKeyState.kTAB = 255;
            break;
        case rsCAPSLK:
            CPad::TempKeyState.kCAPSLK = 255;
            break;
        case rsLSHIFT:
            CPad::TempKeyState.kLSHIFT = 255;
            break;
        case rsSHIFT:
            CPad::TempKeyState.k98_SHIFT = 255;
            break;
        case rsRSHIFT:
            CPad::TempKeyState.kRSHIFT = 255;
            break;
        case rsLCTRL:
            CPad::TempKeyState.kLCTRL = 255;
            break;
        case rsRCTRL:
            CPad::TempKeyState.kRCTRL = 255;
            break;
        case rsLALT:
            CPad::TempKeyState.kLALT = 255;
            break;
        case rsRALT:
            CPad::TempKeyState.kRALT = 255;
            break;
        case rsLEFT_WINDOW_KEY:
            CPad::TempKeyState.kLEFT_WINDOW_KEY = 255;
            break;
        case rsRIGHT_WINDOW_KEY:
            CPad::TempKeyState.kRIGHT_WINDOW_KEY = 255;
            break;
        case rsRIGHT_CLICK_MENU:
            CPad::TempKeyState.kWINDOW_RIGHT_CLICK_KEY = 255;
            break;
        case rsF1:
        case rsF2:
        case rsF3:
        case rsF4:
        case rsF5:
        case rsF6:
        case rsF7:
        case rsF8:
        case rsF9:
        case rsF10:
        case rsF11:
        case rsF12:
            CPad::TempKeyState.kFunc[c - rsF1] = 255;
            break;
        default:
            if (c < 255)
                CPad::TempKeyState.kAscii[c] = 255;
            break;
        }

        if (CPad::m_bMapPadOneToPadTwo)
        {
            if (c == 'D')
            {
                pad1->PCTempKeyState.LeftStickX = PAD_STICK_MAX;
                return rsEVENTPROCESSED;
            }
            if (c == 'A')
            {
                pad1->PCTempKeyState.LeftStickX = -PAD_STICK_MAX;
                return rsEVENTPROCESSED;
            }
            if (c == 'W')
            {
                pad1->PCTempKeyState.LeftStickY = PAD_STICK_MAX;
                return rsEVENTPROCESSED;
            }
            if (c == 'S')
            {
                pad1->PCTempKeyState.LeftStickY = -PAD_STICK_MAX;
                return rsEVENTPROCESSED;
            }
            if (c == 'J')
            {
                pad1->PCTempKeyState.RightStickX = PAD_STICK_MAX;
                return rsEVENTPROCESSED;
            }
            if (c == 'G')
            {
                pad1->PCTempKeyState.RightStickX = -PAD_STICK_MAX;
                return rsEVENTPROCESSED;
            }
            if (c == 'Y')
            {
                pad1->PCTempKeyState.RightStickY = PAD_STICK_MAX;
                return rsEVENTPROCESSED;
            }
            if (c == 'H')
            {
                pad1->PCTempKeyState.RightStickY = -PAD_STICK_MAX;
                return rsEVENTPROCESSED;
            }
            if (c == 'Z')
            {
                pad1->PCTempKeyState.LeftShoulder1 = 255;
                return rsEVENTPROCESSED;
            }
            if (c == 'X')
            {
                pad1->PCTempKeyState.LeftShoulder2 = 255;
                return rsEVENTPROCESSED;
            }
            if (c == 'C')
            {
                pad1->PCTempKeyState.RightShoulder1 = 255;
                return rsEVENTPROCESSED;
            }
            if (c == 'V')
            {
                pad1->PCTempKeyState.RightShoulder2 = 255;
                return rsEVENTPROCESSED;
            }
            if (c == 'O')
            {
                pad1->PCTempKeyState.DPadUp = 255;
                return rsEVENTPROCESSED;
            }
            if (c == 'L')
            {
                pad1->PCTempKeyState.DPadDown = 255;
                return rsEVENTPROCESSED;
            }
            if (c == 'K')
            {
                pad1->PCTempKeyState.DPadLeft = 255;
                return rsEVENTPROCESSED;
            }
            if (c == ';')
            {
                pad1->PCTempKeyState.DPadRight = 255;
                return rsEVENTPROCESSED;
            }
            if (c == 'B')
            {
                pad1->PCTempKeyState.Start = 255;
                return rsEVENTPROCESSED;
            }
            if (c == 'N')
            {
                pad1->PCTempKeyState.Select = 255;
                return rsEVENTPROCESSED;
            }
            if (c == 'M')
            {
                pad1->PCTempKeyState.ButtonSquare = 255;
                return rsEVENTPROCESSED;
            }
            if (c == ',')
            {
                pad1->PCTempKeyState.ButtonTriangle = 255;
                return rsEVENTPROCESSED;
            }
            if (c == '.')
            {
                pad1->PCTempKeyState.ButtonCross = 255;
                return rsEVENTPROCESSED;
            }
            if (c == '/')
            {
                pad1->PCTempKeyState.ButtonCircle = 255;
                return rsEVENTPROCESSED;
            }
            if (c == rsRSHIFT)
            {
                pad1->PCTempKeyState.ShockButtonL = 255;
                return rsEVENTPROCESSED;
            }
            if (c == rsRCTRL)
            {
                pad1->PCTempKeyState.ShockButtonR = 255;
                return rsEVENTPROCESSED;
            }
        }
    }

    return rsEVENTPROCESSED;
}

RsEventStatus HandleKeyUp(RsKeyStatus *pKeyStatus)
{
    CPad *pad0 = CPad::GetPad(0);
    CPad *pad1 = CPad::GetPad(1);
    RwInt32 c = pKeyStatus->keyCharCode;

    if (c != rsNULL)
    {
        switch (c)
        {
        case rsESC:
            CPad::TempKeyState.kESC = 0;
            break;
        case rsINS:
            CPad::TempKeyState.kINS = 0;
            break;
        case rsDEL:
            CPad::TempKeyState.kDEL = 0;
            break;
        case rsHOME:
            CPad::TempKeyState.kHOME = 0;
            break;
        case rsEND:
            CPad::TempKeyState.kEND = 0;
            break;
        case rsPGUP:
            CPad::TempKeyState.kPGUP = 0;
            break;
        case rsPGDN:
            CPad::TempKeyState.kPGDN = 0;
            break;
        case rsUP:
            CPad::TempKeyState.kUP = 0;
            break;
        case rsDOWN:
            CPad::TempKeyState.kDOWN = 0;
            break;
        case rsLEFT:
            CPad::TempKeyState.kLEFT = 0;
            break;
        case rsRIGHT:
            CPad::TempKeyState.kRIGHT = 0;
            break;
        case rsNUMLOCK:
            CPad::TempKeyState.kNUMPAD_NUMLOCK = 0;
            break;
        case rsNUMPAD_DOT:
            CPad::TempKeyState.kNUMPAD_DOT = 0;
            break;
        case rsNUMPAD_ONE:
            CPad::TempKeyState.kNUMPAD_ONE = 0;
            break;
        case rsNUMPAD_TWO:
            CPad::TempKeyState.kNUMPAD_TWO = 0;
            break;
        case rsNUMPAD_THREE:
            CPad::TempKeyState.kNUMPAD_THREE = 0;
            break;
        case rsNUMPAD_FOUR:
            CPad::TempKeyState.kNUMPAD_FOUR = 0;
            break;
        case rsNUMPAD_FIVE:
            CPad::TempKeyState.kNUMPAD_FIVE = 0;
            break;
        case rsNUMPAD_SIX:
            CPad::TempKeyState.kNUMPAD_SIX = 0;
            break;
        case rsNUMPAD_SEVEN:
            CPad::TempKeyState.kNUMPAD_SEVEN = 0;
            break;
        case rsNUMPAD_EIGHT:
            CPad::TempKeyState.kNUMPAD_EIGHT = 0;
            break;
        case rsNUMPAD_NINE:
            CPad::TempKeyState.kNUMPAD_NINE = 0;
            break;
        case rsNUMPAD_ZERO:
            CPad::TempKeyState.kNUMPAD_ZERO = 0;
            break;
        case rsNUMPAD_FRW_SLASH:
            CPad::TempKeyState.kNUMPAD_DIVIDE = 0;
            break;
        case rsNUMPAD_STAR:
            CPad::TempKeyState.kNUMPAD_TIMES = 0;
            break;
        case rsNUMPAD_MINUS:
            CPad::TempKeyState.kNUMPAD_MINUS = 0;
            break;
        case rsNUMPAD_ENTER:
            CPad::TempKeyState.kNUMPAD_ENTER = 0;
            break;
        case rsNUMPAD_PLUS_SIGN:
            CPad::TempKeyState.kNUMPAD_PLUS = 0;
            break;
        case rsENTER:
            CPad::TempKeyState.kENTER = 0;
            break;
        case rsSCROLL_LOCK:
            CPad::TempKeyState.kSCROLL_LOCK = 0;
            break;
        case rsPAUSE_BREAK:
            CPad::TempKeyState.kPAUSE_BREAK = 0;
            break;
        case rsBACKSP:
            CPad::TempKeyState.kBACKSP = 0;
            break;
        case rsTAB:
            CPad::TempKeyState.kTAB = 0;
            break;
        case rsCAPSLK:
            CPad::TempKeyState.kCAPSLK = 0;
            break;
        case rsLSHIFT:
            CPad::TempKeyState.kLSHIFT = 0;
            break;
        case rsSHIFT:
            CPad::TempKeyState.k98_SHIFT = 0;
            break;
        case rsRSHIFT:
            CPad::TempKeyState.kRSHIFT = 0;
            break;
        case rsLCTRL:
            CPad::TempKeyState.kLCTRL = 0;
            break;
        case rsRCTRL:
            CPad::TempKeyState.kRCTRL = 0;
            break;
        case rsLALT:
            CPad::TempKeyState.kLALT = 0;
            break;
        case rsRALT:
            CPad::TempKeyState.kRALT = 0;
            break;
        case rsLEFT_WINDOW_KEY:
            CPad::TempKeyState.kLEFT_WINDOW_KEY = 0;
            break;
        case rsRIGHT_WINDOW_KEY:
            CPad::TempKeyState.kRIGHT_WINDOW_KEY = 0;
            break;
        case rsRIGHT_CLICK_MENU:
            CPad::TempKeyState.kWINDOW_RIGHT_CLICK_KEY = 0;
            break;
        case rsF1:
        case rsF2:
        case rsF3:
        case rsF4:
        case rsF5:
        case rsF6:
        case rsF7:
        case rsF8:
        case rsF9:
        case rsF10:
        case rsF11:
        case rsF12:
            CPad::TempKeyState.kFunc[c - rsF1] = 0;
            break;
        default:
            if (c < 255)
                CPad::TempKeyState.kAscii[c] = 0;
            break;
        }

        if (CPad::m_bMapPadOneToPadTwo)
        {
            if (c == 'D')
            {
                pad1->PCTempKeyState.LeftStickX = 0;
                return rsEVENTPROCESSED;
            }
            if (c == 'A')
            {
                pad1->PCTempKeyState.LeftStickX = 0;
                return rsEVENTPROCESSED;
            }
            if (c == 'W')
            {
                pad1->PCTempKeyState.LeftStickY = 0;
                return rsEVENTPROCESSED;
            }
            if (c == 'S')
            {
                pad1->PCTempKeyState.LeftStickY = 0;
                return rsEVENTPROCESSED;
            }
            if (c == 'J')
            {
                pad1->PCTempKeyState.RightStickX = 0;
                return rsEVENTPROCESSED;
            }
            if (c == 'G')
            {
                pad1->PCTempKeyState.RightStickX = 0;
                return rsEVENTPROCESSED;
            }
            if (c == 'Y')
            {
                pad1->PCTempKeyState.RightStickY = 0;
                return rsEVENTPROCESSED;
            }
            if (c == 'H')
            {
                pad1->PCTempKeyState.RightStickY = 0;
                return rsEVENTPROCESSED;
            }
            if (c == 'Z')
            {
                pad1->PCTempKeyState.LeftShoulder1 = 0;
                return rsEVENTPROCESSED;
            }
            if (c == 'X')
            {
                pad1->PCTempKeyState.LeftShoulder2 = 0;
                return rsEVENTPROCESSED;
            }
            if (c == 'C')
            {
                pad1->PCTempKeyState.RightShoulder1 = 0;
                return rsEVENTPROCESSED;
            }
            if (c == 'V')
            {
                pad1->PCTempKeyState.RightShoulder2 = 0;
                return rsEVENTPROCESSED;
            }
            if (c == 'O')
            {
                pad1->PCTempKeyState.DPadUp = 0;
                return rsEVENTPROCESSED;
            }
            if (c == 'L')
            {
                pad1->PCTempKeyState.DPadDown = 0;
                return rsEVENTPROCESSED;
            }
            if (c == 'K')
            {
                pad1->PCTempKeyState.DPadLeft = 0;
                return rsEVENTPROCESSED;
            }
            if (c == ';')
            {
                pad1->PCTempKeyState.DPadRight = 0;
                return rsEVENTPROCESSED;
            }
            if (c == 'B')
            {
                pad1->PCTempKeyState.Start = 0;
                return rsEVENTPROCESSED;
            }
            if (c == 'N')
            {
                pad1->PCTempKeyState.Select = 0;
                return rsEVENTPROCESSED;
            }
            if (c == 'M')
            {
                pad1->PCTempKeyState.ButtonSquare = 0;
                return rsEVENTPROCESSED;
            }
            if (c == ',')
            {
                pad1->PCTempKeyState.ButtonTriangle = 0;
                return rsEVENTPROCESSED;
            }
            if (c == '.')
            {
                pad1->PCTempKeyState.ButtonCross = 0;
                return rsEVENTPROCESSED;
            }
            if (c == '/')
            {
                pad1->PCTempKeyState.ButtonCircle = 0;
                return rsEVENTPROCESSED;
            }
            if (c == rsRSHIFT)
            {
                pad1->PCTempKeyState.ShockButtonL = 0;
                return rsEVENTPROCESSED;
            }
            if (c == rsRCTRL)
            {
                pad1->PCTempKeyState.ShockButtonR = 0;
                return rsEVENTPROCESSED;
            }
        }
    }

    return rsEVENTPROCESSED;
}

// PC's: not in Android's event.cpp
static RsEventStatus KeyboardHandler(RsEvent event, void *param)
{
    switch (event)
    {
    case rsKEYDOWN:
        return HandleKeyDown((RsKeyStatus *)param);

    case rsKEYUP:
        return HandleKeyUp((RsKeyStatus *)param);

    default:
        return rsEVENTNOTPROCESSED;
    }
}

// Android's HandlePadDown. PC's reads one row of button states, sends a button straight to the controller state
// unless the menu is up or pad one is mapped to pad two, and uses 0 for PadID when it isn't mapped. The flag is
// tested twice, once for PadID and once for UsingDebugPad: cl threads the second test, which lays the `PadID = 0`
// arm out after the loop's first call and jumps back from it, as the original does (one if/else for both doesn't).
static RsEventStatus HandlePadButtonDown(RwInt32 *pPadID)
{
    bool UsingDebugPad = false;
    RwInt32 PadID;
    eJOY_BUTTONS JoyButtonPressed;
    RwInt32 ButtonNum;

    PadID = *pPadID;
    CPad::GetPad(PadID);

    if (CPad::m_bMapPadOneToPadTwo)
        PadID = 1;
    else
        PadID = 0;

    if (CPad::m_bMapPadOneToPadTwo)
        UsingDebugPad = true;

    ControlsManager.UpdateJoyButtonState(PadID);

    for (ButtonNum = 0; ButtonNum < 16; ButtonNum++)
    {
        JoyButtonPressed = NO_JOYBUTTONS;
        if (ControlsManager.m_arrJoyButtonState[ButtonNum] == true)
            JoyButtonPressed = (eJOY_BUTTONS)(ButtonNum + 1);

        if (!FrontEndMenuManager.m_field5c && !UsingDebugPad)
            ControlsManager.AffectControllerStateOn_ButtonDown(JoyButtonPressed, JOY_STICK);
        else
            ControlsManager.UpdateJoyInConfigMenus_ButtonDown(JoyButtonPressed, PadID);
    }

    return rsEVENTPROCESSED;
}

// Android's HandlePadUp, with PC's tests as in HandlePadButtonDown (the flag tested twice), and none of it during a
// fixed or fly-by camera.
static RsEventStatus HandlePadButtonUp(RwInt32 *pPadID)
{
    bool UsingDebugPad = false;
    bool InCutScene = false;
    RwInt32 PadID;
    eJOY_BUTTONS JoyButtonReleased;
    RwInt32 ButtonNum;

    PadID = *pPadID;
    CPad::GetPad(PadID);

    if (CPad::m_bMapPadOneToPadTwo)
        PadID = 1;
    else
        PadID = 0;

    if (CPad::m_bMapPadOneToPadTwo)
        UsingDebugPad = true;

    if (TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_FLYBY ||
        TheCamera.Cams[TheCamera.ActiveCam].Mode == CCam::MODE_FIXED)
        InCutScene = true;

    ControlsManager.UpdateJoyButtonState(PadID);

    for (ButtonNum = 1; ButtonNum < 16; ButtonNum++)
    {
        JoyButtonReleased = NO_JOYBUTTONS;
        if (ControlsManager.m_arrJoyButtonState[ButtonNum] == false)
            JoyButtonReleased = (eJOY_BUTTONS)(ButtonNum + 1);

        if (!FrontEndMenuManager.m_field5c && !UsingDebugPad && !InCutScene)
            ControlsManager.AffectControllerStateOn_ButtonUp(JoyButtonReleased, JOY_STICK);
        else
            ControlsManager.UpdateJoyInConfigMenus_ButtonUp(JoyButtonReleased, PadID);
    }

    return rsEVENTPROCESSED;
}

static RsEventStatus PadHandler(RsEvent event, void *param)
{
    switch (event)
    {
    case rsPADBUTTONDOWN:
    {
        return HandlePadButtonDown((RwInt32 *)param);
    }

    case rsPADBUTTONUP:
    {
        return HandlePadButtonUp((RwInt32 *)param);
    }

    default:
    {
        return rsEVENTNOTPROCESSED;
    }
    }
}

RwBool AttachInputDevices()
{
    RsInputDeviceAttach(rsKEYBOARD, KeyboardHandler);
    RsInputDeviceAttach(rsPAD, PadHandler);

    return TRUE;
}
