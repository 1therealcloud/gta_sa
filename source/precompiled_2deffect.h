// A precompiled header of 2dEffect.cpp's own (#4399): precompiled.h's headers, then handy.h, which 2dEffect.cpp
// otherwise reads itself (through 2DEffect.h). build.py makes it with /Yc of PCH_UNIT, as it does the empty one, and
// compiles build.EFFECT2D_PCH_UNITS with /FI and /Yu of it. With 2dEffect.cpp in libGTASA's definition order (its
// DWARF's lines, which are Android's 2dEffect.cpp's too) and CEffectUserList() in class, the original's 2dEffect.obj is
// pass 1 and then one round of the bodies that wait: CEffectUserList() (6fa6d0), Init, CScriptedEffectPair(),
// CScriptedEffectPairs(), AddScripted2DEffect, GetEffectPairs, RpGeometry2dEffectDestructor and PluginAttach, in that
// order. The first six wait on Flush and GetIndex, defined after them. RpGeometry2dEffectDestructor waits only when
// handy.h is precompiled: C2dEffect::Shutdown's DESTROYATOMIC is then a precompiled inline, and PluginAttach, which
// names the destructor, waits on it. Read by the unit, handy.h leaves both in pass 1. handy.h in precompiled.h
// itself moves Stats.cpp's and PedGroup.cpp's code (55a780, 5f8180), so it's this unit's alone. Same bytes and .bss.
// Its name is ours (the original's is unknown).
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
#include "Game/RwStuff/handy.h"
#endif
