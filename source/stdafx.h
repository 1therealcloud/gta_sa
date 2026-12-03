#pragma once

// #pragma todo("text") | fixme("text")
#define _STR(x) #x
#define STR(x) _STR(x)
// "file(line) : " format, so vs makes it clickable in output
#define FILE_LINE __FILE__ "(" STR(__LINE__) ") : "

// usage: #pragma todo("text")
#define todo(msg)  message(FILE_LINE "TODO: " msg)
#define fixme(msg) message(FILE_LINE "FIXME: " msg)

// Ensure OutputDebugString() is disabled on release builds
#ifndef _DEBUG

#undef OutputDebugString
#define OutputDebugString(a) ((void)0)

#undef OutputDebugStringA
#define OutputDebugStringA(a) ((void)0)

#undef OutputDebugStringW
#define OutputDebugStringW(a) ((void)0)

#endif

#include "Core/Timer.h"
#include "Core/Clock.h"
#include "Core/FileMgr.h"
#include "Renderer/Draw.h"
#include "Maths/matrix.h"
#include "Renderer/color.h"
#include "Maths/Quaternion.h"
#include "RwStuff/TxdStore.h"
#include "Animation/AnimManager.h"
#include "Core/Renderer.h"
#include "Animation/CutsceneMgr.h"
#include "Renderer/specialfx.h"
#include "Renderer/pointlights.h"
#include "Renderer/weather.h"
#include "Pipes/PC_PlantsMgr.h"
#include "Pipes/MBR/CustomCarEnvMapPipeline.h"
#include "Control/tag.h"
#include "Control/entryexits.h"
#include "Renderer/Streaming.h"
#include "Control/shopping.h"
#include "Collision/ColStore.h"
#include "Control/stuntjump.h"
#include "FrontEnd/loadingscreen.h"
