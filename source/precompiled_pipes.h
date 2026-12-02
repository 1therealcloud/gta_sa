// A precompiled header of CustomBuildingDNPipeline.cpp's own: precompiled.h's headers with CustomPipelinesCommon.h
// right before CustomCarEnvMapPipeline.h (#4475). build.py makes it with /Yc of PCH_UNIT, as it does the empty one, and
// compiles build.PIPES_PCH_UNITS with /FI and /Yu of it. A precompiled inline's copy comes out where the unit's own IL
// passes the inline's offset in the .pch (docs/symptoms/2026-11-25-1428-*). Here CustomPipelinesCommon.h's records
// sit between CompressedFloat.h's (reached through AnimManager.h's AnimBlendKeyFrame.h) and CustomCarEnvMapPipeline.h's.
// So CBMATFX_GET_PASS_CFG and CBMATFX_SET_PASS_CFG (5d5e20, 5d5e30) come after CompressTranslationFloat8 and
// DecompressTranslationFloat8 (5d5df0, 5d5e00), and ahead of CustomEnvMapPipeMaterialData's accessors
// (5d5e40-5d5f60), as the original's run has them. When the unit parsed the header itself, the two came first
// (cen13, #4475). Same bytes and .bss. Its name is ours (the original's is unknown).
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
#include "Game/Pipes/MBR/CustomPipelinesCommon.h"
#include "Game/Pipes/MBR/CustomCarEnvMapPipeline.h"
#include "Game/Control/tag.h"
#include "Game/Control/entryexits.h"
#include "Game/Renderer/Streaming.h"
#include "Game/Control/shopping.h"
#include "Game/Collision/ColStore.h"
#include "Game/Control/stuntjump.h"
#include "Game/FrontEnd/loadingscreen.h"
#endif
