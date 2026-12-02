// Partial: declarations are added as decompiled units need them.
#pragma once

#include <rwcore.h>

// RsGlobal.ps on PC. Android's has fullScreen and lastMousePos only: PC's has two more members before them, the first
// the window CMenuManager::CentreMousePointer hands to ClientToScreen
typedef struct
{
    void *m_field0;  // 0x0: the window (HWND)
    void *m_field4;  // 0x4
    RwBool fullScreen;  // 0x8
    RwV2d lastMousePos;  // 0xc
    void *m_field14;  // 0x14
    void *m_field18;  // 0x18: the IDirectInput8
    void *m_field1c;  // 0x1c: the mouse's IDirectInputDevice8
    void *m_field20;  // 0x20: the first pad's
    void *m_field24;  // 0x24: the second pad's
} psGlobalType;

#define PSGLOBAL(var) (((psGlobalType *)(RsGlobal.ps))->var)

// osw.cpp's, which psInitialize points RsGlobal.ps at
extern psGlobalType PsGlobal;

struct JoyStruct
{
    RwUInt32 wDeviceID;  // 0x0
    bool bJoyAttachedToPort;  // 0x4
    bool bZAxisPresent;  // 0x5
    bool bZRotPresent;  // 0x6
    RwUInt32 wVendorID;  // 0x8
    RwUInt32 wProductID;  // 0xc
};

class CJoySticks
{
public:
    JoyStruct JoyStickNum[2];
    CJoySticks();
    // its body is osw.cpp's, where libGTASA defines it (osw.cpp:315)
    void ClearJoyInfo(int JoyNumber);
};

// osw.cpp's
extern CJoySticks AllValidWinJoys;
