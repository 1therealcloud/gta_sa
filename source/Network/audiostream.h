#pragma once

// sa-mp's internet audio streams (PlayAudioStreamForPlayer), played through bass

#include "../Maths/Vector.h"

void NetAudioStreamPlay(const char *szURL, const CVector &vecPos, float fRadius, bool bUsePos);
// also called on disconnect and gmx
void NetAudioStreamStop();
// per frame, feeds the worker the radio volume and distance
void NetAudioStreamProcess();
// /audiomsg, the "Audio stream: url" chat line
void NetAudioStreamToggleMessages();
