// A precompiled header for handy.cpp and Timer.cpp (#4397, #4373): precompiled.h's headers up to TxdStore.h without
// matrix.h (the only one of them that brings Vector.h), then handy.h. build.py makes it with /Yc of PCH_UNIT, as it
// does the empty one, and compiles build.HANDY_PCH_UNITS with /FI and /Yu of it. A precompiled inline's copy comes out
// where the unit's own IL passes the inline's offset in the .pch, and a unit function that calls a precompiled inline
// at a later offset waits for it (docs/symptoms/2026-11-25-1428-*). handy.cpp parses Vector.h itself, so
// cbsCalcMeanBSphereCenterCB's CVector callees come below its IL, and GETANIMHIERARCHYFROMATOMIC's record (in handy.h,
// at libGTASA's place) falls between cbsCalcMeanBSphereCenterCB's and GetSkinHierarchy's, where the original's copy is
// (734a10). With Vector.h anywhere in this header cbsCalcMeanBSphereCenterCB waits; handy.h after color.h or
// Streaming.h gives 1 out, after Quaternion.h, TxdStore.h or tag.h 0 (frm). Timer.cpp's CTimer::UpdateVariables, which
// calls CMaths::Min as the DWARF has it, comes out in place under it as the original's (5618d0); under a prefix of
// precompiled.h's from matrix.h on, Min's record is past the function's and it waits to the end of the unit (frm).
// Timer.h stays precompiled, which Timer.obj's .bss needs. The order is a search's (one-unit compiles), not a known
// original list. Same bytes and .bss. Its name is ours (the original's is unknown).
#ifdef __cplusplus
#include "Game/Core/Timer.h"
#include "Game/Core/Clock.h"
#include "Game/Core/FileMgr.h"
#include "Game/Renderer/Draw.h"
#include "Game/Renderer/color.h"
#include "Game/Maths/Quaternion.h"
#include "Game/RwStuff/TxdStore.h"
#include "Game/RwStuff/handy.h"
#endif
