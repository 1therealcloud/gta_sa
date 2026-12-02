// A precompiled header of ControllerConfig.cpp's own (#4405): precompiled.h's headers, then AnimBlendAssociation.h,
// which ControllerConfig.cpp doesn't read itself. build.py makes it with /Yc of PCH_UNIT, as it does the empty one, and
// compiles build.CONTROLLERCONFIG_PCH_UNITS with /FI and /Yu of it. GetControllerSettingTextKeyBoard (52fe10) keeps its
// bytes only while its key symbols' numbers are in a narrow window mod 64 (docs/symptoms/2026-11-14-1955-*). Ped.h
// brought AnimBlendAssociation.h's symbols in ahead of them until it stopped including the header, as Android's and
// libGTASA's DWARF Ped.h don't (#4405); the precompiled header gives the unit those symbols back without a line in its
// text. Same bytes and .bss. Its name is ours (the original's is unknown).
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
#include "Game/Animation/AnimBlendAssociation.h"
#endif
