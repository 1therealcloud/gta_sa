// A precompiled header of Building.cpp's own (#4475): precompiled.h's headers, then Placeable.h and Pools.h, which
// Building.cpp otherwise reads itself (Placeable.h through Building.h -> Entity.h). build.py makes it with /Yc of
// PCH_UNIT, as it does the empty one, and compiles build.BUILDING_PCH_UNITS with /FI and /Yu of it. A precompiled
// inline's copy comes out where the unit's own IL passes the inline's offset in the .pch
// (docs/symptoms/2026-11-25-1428-*): the original's Building.obj has LOCALE.H's ___dummy (403de0, which the unit's
// <ios> brings, see Building.cpp) ahead of CPools::GetBuildingPool (403df0) and CBuilding() (403e00). Pools.h read by the
// unit puts GetBuildingPool ahead of ___dummy; precompiled after the main list alone it's still short of ___dummy's
// offset (53284 against 58325); with Placeable.h ahead of it, which the unit then doesn't read, it comes after (60200
// against 51409) and before CBuilding(). The order is a search's (one-unit compiles), not a known original list. Same
// bytes and .bss. Its name is ours (the original's is unknown).
#ifdef __cplusplus
#include "Game/Core/Timer.h"
#include "Game/Core/Clock.h"
#include "Game/Core/FileMgr.h"
#include "Game/Renderer/Draw.h"
#include "Game/Maths/matrix.h"
#include "Game/Renderer/color.h"
#include "Game/Maths/Quaternion.h"
#include "Game/RwStuff/TxdStore.h"
#include "Game/Animation/AnimManager.h"
#include "Game/Core/Renderer.h"
#include "Game/Animation/CutsceneMgr.h"
#include "Game/Renderer/specialfx.h"
#include "Game/Renderer/pointlights.h"
#include "Game/Renderer/weather.h"
#include "Game/Pipes/PC_PlantsMgr.h"
#include "Game/Pipes/MBR/CustomCarEnvMapPipeline.h"
#include "Game/Control/tag.h"
#include "Game/Control/entryexits.h"
#include "Game/Renderer/Streaming.h"
#include "Game/Control/shopping.h"
#include "Game/Collision/ColStore.h"
#include "Game/Control/stuntjump.h"
#include "Game/FrontEnd/loadingscreen.h"
#include "Game/Core/Placeable.h"
#include "Game/Core/Pools.h"
#endif
