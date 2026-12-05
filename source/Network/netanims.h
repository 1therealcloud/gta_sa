#pragma once

// sa-mp's packed animation ids (1-based index into its anim name table)

#include <windows.h>

class CPed;

#define NET_NUM_ANIMATIONS 1812

// 1-based id of "LIB:NAME", 0xffff when unknown
WORD NetFindAnimation(const char *szLibrary, const char *szName);
// "LIB:NAME" for a 1-based id, null when out of range
const char *NetGetAnimationName(short sIndex);
// low word anim id, bits 16-23 blend delta, bits 24-31 loop/lockx/locky/freeze/time direction
DWORD NetGetPackedAnimation(CPed *pPed);
void NetApplyPackedAnimation(CPed *pPed, DWORD dwPacked);
// as sa-mp's CPed::ApplyAnimation (COMMAND_TASK_PLAY_ANIM), loads the anim block synchronously
void NetApplyAnimation(CPed *pPed, const char *szLibrary, const char *szName, float fDelta, bool bLoop, bool bLockX,
                       bool bLockY, bool bFreeze, int iTime);
