// A precompiled header of TaskGoTo.cpp's own (#4416): precompiled.h's headers, then pathfind.h, which TaskGoTo.cpp
// otherwise reads itself through TaskGoTo.h, after TaskBasic.h's Ped.h. build.py makes it with /Yc of PCH_UNIT, as it
// does the empty one, and compiles build.TASKGOTO_PCH_UNITS with /FI and /Yu of it. A precompiled inline's copy comes
// out where the unit's own IL passes the inline's offset in the .pch (docs/symptoms/2026-11-25-1428-*): the original's
// TaskGoTo.obj has CPathNode::GetCoors(CVector &) const (667310) between CVector2D::operator= (6672f0, precompiled) and
// CPed::GetDesireadHeading (667380, Ped.h, read by the unit), where only a pathfind.h past the main list puts it
// (incB: its offset is then between the two; read by the unit, it comes after TaskBasic.h's Ped.h). pathfind.h doesn't
// reach Camera.h or handlingMgr.h, so the unit's _$E initialisers are the same (rule E1). Same bytes and .bss. Its name
// is ours (the original's is unknown).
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
#include "Game/Control/pathfind.h"
#endif
