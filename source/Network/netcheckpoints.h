#pragma once

#include "../Maths/Vector.h"

// SetPlayerCheckpoint / SetPlayerRaceCheckpoint state, drawn every frame
void NetCheckpointsSetNormal(const CVector &vecPos, float fSize);
void NetCheckpointsDisableNormal();
void NetCheckpointsSetRace(unsigned char byteType, const CVector &vecPos, const CVector &vecNext, float fSize);
void NetCheckpointsDisableRace();

void NetCheckpointsProcess();
void NetCheckpointsReset();
