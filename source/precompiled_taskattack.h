// A precompiled header of TaskAttack.cpp's own (#4475): precompiled.h's headers, then ColModel.h, Placeable.h and
// <vector>, which TaskAttack.cpp otherwise reads itself through PedGroup.h -> PedAttractor.h -> Entity.h. build.py makes
// it with /Yc of PCH_UNIT, as it does the empty one, and compiles build.TASKATTACK_PCH_UNITS with /FI and /Yu of it. A
// precompiled inline's copy comes out where the unit's own IL passes the inline's offset in the .pch
// (docs/symptoms/2026-11-25-1428-*): the original's TaskAttack.obj has CBoundingBox::SetBoundOffset (61c1a0) between
// CWeaponInfo::GetReloadAnim (61c180) and CTaskSimpleFight::GetAttackRange (61c1c0), WeaponInfo.h's and TaskAttack.h's
// copies, where only a precompiled ColModel.h with this much .pch ahead of it, and this much less of the unit's own IL
// ahead of WeaponInfo.h, puts it (pchR: ColModel.h's offset 53402, between the unit's 51866 and 57488). The order is a
// search's (one-unit compiles), not a known original list. Same bytes and .bss. Its name is ours (the original's is
// unknown).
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
#include "Game/Collision/ColModel.h"
#include "Game/Core/Placeable.h"
#include <vector>
#endif
