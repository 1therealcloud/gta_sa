#pragma once

#include "netgame.h"

class CObject;
class CMatrix;

// SetPlayerAttachedObject: up to 10 objects per player, placed on a ped bone every frame (sa-mp's ped accessories)

#define MAX_PLAYER_ATTACHED_OBJECTS 10

#pragma pack(push, 1)
// wire layout of one attached object (0.3.7, 52 bytes)
struct NET_ATTACHED_OBJECT
{
    int32_t iModel;
    int32_t iBone;  // 1..18
    CVector vecOffset;
    CVector vecRot;  // degrees
    CVector vecScale;
    uint32_t dwMaterialColor1;  // argb, 0 is none
    uint32_t dwMaterialColor2;
};
#pragma pack(pop)
NET_WIRE_SIZE(NET_ATTACHED_OBJECT, 52);
NET_WIRE_OFFSET(NET_ATTACHED_OBJECT, iModel, 0);
NET_WIRE_OFFSET(NET_ATTACHED_OBJECT, iBone, 4);
NET_WIRE_OFFSET(NET_ATTACHED_OBJECT, vecOffset, 8);
NET_WIRE_OFFSET(NET_ATTACHED_OBJECT, vecRot, 20);
NET_WIRE_OFFSET(NET_ATTACHED_OBJECT, vecScale, 32);
NET_WIRE_OFFSET(NET_ATTACHED_OBJECT, dwMaterialColor1, 44);
NET_WIRE_OFFSET(NET_ATTACHED_OBJECT, dwMaterialColor2, 48);

void NetPlayerAttachObject(WORD wPlayerID, int iIndex, const NET_ATTACHED_OBJECT *pInfo);
void NetPlayerRemoveAttachedObject(WORD wPlayerID, int iIndex);
void NetPlayerRemoveAllAttachedObjects(WORD wPlayerID);
void NetRemoveAllAttachedObjects();
// every frame, after the peds are animated
void NetProcessAttachedObjects();
// local player's slot for the object editor, the info is live and moves the object next frame
NET_ATTACHED_OBJECT *NetGetLocalAttachedObject(int iIndex, CObject **ppObject, CMatrix *pBoneMatrix);
