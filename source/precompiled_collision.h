// A precompiled header of Collision.cpp's own (#4475): the maths header's headers with Draw.h and Timer.h ahead of them
// and Vector2D.h after matrix.h, then <new>; Collision.cpp otherwise reads Draw.h, Timer.h (through Camera.h) and <new>
// itself. build.py makes it with /Yc of PCH_UNIT, as it does the empty one, and compiles build.COLLISION_PCH_UNITS with
// /FI and /Yu of it. A precompiled inline's copy comes out where the unit's own IL passes the inline's offset in the
// .pch (docs/symptoms/2026-11-25-1428-*), and a unit inline that calls a precompiled one at a later offset waits for it
// (pch5): the original's Collision.obj has CColLine() (4119c0, which calls CVector()) between CMaths::Sqr (4119b0) and
// CVector's operator/ (4119d0), and CMatrix's operator*= (411a80) ahead of CCollisionData's accessors (411af0). This
// order gives CColLine() its place (unit offset 14062, between CVector()'s 12416 and operator/'s 15986) and keeps
// CMatrix's copies ahead of ColModel.h's (operator*= 20597, GetNoOfSpheres 21273). The order is a search's (one-unit
// compiles), not a known original list. Same bytes and .bss. Its name is ours (the original's is unknown).
#ifdef __cplusplus
#include "Game/Renderer/Draw.h"
#include "Game/Core/Timer.h"
#include "Game/Maths/Maths.h"
#include "Game/Maths/Vector.h"
#include "Game/Maths/matrix.h"
#include "Game/Maths/Vector2D.h"
#include <new>
#endif
