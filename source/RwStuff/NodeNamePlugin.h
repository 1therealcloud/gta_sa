// NodeNamePlugin.cpp's frame node name plugin
#pragma once

#include <rwcore.h>

RwBool NodeNamePluginAttach();
void SetFrameNodeName(RwFrame *pFrame, const char *pName);
const char *GetFrameNodeName(RwFrame *pFrame);
