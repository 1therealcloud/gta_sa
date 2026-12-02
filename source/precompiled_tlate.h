// The game's fourth precompiled header: precompiled.h's headers with Timer.h after tag.h (user, 2026-11-29, #3751,
// standing approval for precompiled-header list changes measured better and listed with evidence). build.py makes it
// with /Yc of PCH_UNIT, as it does the empty and maths ones, and compiles build.TLATE_PCH_UNITS with /FI and /Yu of it
// instead of precompiled.h: their callers of CTimer's inlines then wait on them as the original's do, and their copies
// come out in its order, with the same bytes and .bss (pcg, #3751 7260702574; docs/journal/2026-11-29-*-pcl-*). Its
// name is ours (the original's is unknown). Keep the rest of the list as precompiled.h's.
#ifdef __cplusplus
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
#include "Game/Core/Timer.h"
#include "Game/Control/entryexits.h"
#include "Game/Renderer/Streaming.h"
#include "Game/Control/shopping.h"
#include "Game/Collision/ColStore.h"
#include "Game/Control/stuntjump.h"
#include "Game/FrontEnd/loadingscreen.h"
#endif
