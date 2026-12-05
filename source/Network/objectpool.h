#pragma once

#include "netgame.h"
#include "../Objects/ObjectData.h"

class CObject;
class CEntity;

#define MAX_OBJECT_MATERIALS 16

// one material override of an object (SetObjectMaterial / SetObjectMaterialText)
struct NetObjectMaterial
{
    BYTE byteType; // 0 none, 1 texture, 2 text
    int iModel;
    char szTxd[64];
    char szTexture[64];
    DWORD dwColor;
    // text materials
    char *szText;
    BYTE byteMaterialSize;
    char szFont[64];
    BYTE byteFontSize;
    BYTE byteBold;
    DWORD dwFontColor;
    DWORD dwBackgroundColor;
    BYTE byteAlignment;
    // engine side: the txd texture (ref held, with its txd slot) or the rendered text texture
    RwTexture *pTexture;
    int iTxdSlot;
};

// sa-mp side state for one networked object (what sa-mp's CObject wrapper held)
struct NetObject
{
    CObject *pObject;
    int iModel;
    float fDrawDistance;
    bool bNoCameraCol;
    // per-object copy of the model's object info, camera avoidance off for SetObjectNoCameraCol
    CObjectInfo ObjectInfo;
    // MoveObject, as sa-mp's CObject motion state
    bool bIsMoving;
    bool bRotationEnabled;
    CVector vecTarget;
    CVector vecTargetRot;  // last euler rotation set (sa-mp's eulerRotation), degrees
    NetQuaternion quatStart;
    NetQuaternion quatTarget;
    CVector vecTargetEuler;
    CVector vecEulerDelta;
    float fMoveSpeed;
    DWORD dwMoveStartTick;
    float fMoveDistance;
    // attachments (CreateObject)
    WORD wAttachedVehicleID;
    WORD wAttachedObjectID;
    CVector vecAttachOffset;
    CVector vecAttachRot;
    bool bSyncRotation;
    NetObjectMaterial Materials[MAX_OBJECT_MATERIALS];
};

class CNetObjectPool
{
public:
    CNetObjectPool();
    ~CNetObjectPool();

    void Process();

    bool New(WORD wObjectID, int iModel, CVector vecPos, CVector vecRot, float fDrawDistance);
    bool Delete(WORD wObjectID);

    CObject *GetAt(WORD wObjectID) { return wObjectID < MAX_OBJECTS && m_bObjectSlotState[wObjectID] ? m_Objects[wObjectID].pObject : nullptr; }
    NetObject *GetNetObject(WORD wObjectID) { return wObjectID < MAX_OBJECTS && m_bObjectSlotState[wObjectID] ? &m_Objects[wObjectID] : nullptr; }
    bool GetSlotState(WORD wObjectID) { return wObjectID < MAX_OBJECTS && m_bObjectSlotState[wObjectID]; }
    WORD FindIDFromGtaPtr(CEntity *pGtaObject);
    int GetLastObjectId() { return m_iLastObjectId; }

    void SetPosition(WORD wObjectID, CVector vecPos);
    void SetRotation(WORD wObjectID, CVector vecRot);
    void MoveObject(WORD wObjectID, CVector vecTarget, float fSpeed, CVector vecTargetRot);
    void StopObject(WORD wObjectID);
    void AttachToVehicle(WORD wObjectID, WORD wVehicleID, CVector vecOffset, CVector vecRot);
    void AttachToObject(WORD wObjectID, WORD wParentID, CVector vecOffset, CVector vecRot, bool bSyncRotation);
    void SetMaterial(WORD wObjectID, BYTE byteIndex, int iModel, const char *szTxd, const char *szTexture, DWORD dwColor);
    void SetMaterialText(WORD wObjectID, BYTE byteIndex, BYTE byteMaterialSize, const char *szFont, BYTE byteFontSize, BYTE byteBold, DWORD dwFontColor, DWORD dwBackgroundColor, BYTE byteAlignment, const char *szText);
    void SetNoCameraCol(WORD wObjectID);

private:
    void UpdateLastObjectId();
    void ProcessMovement(NetObject *pNetObject, float fElapsed);
    void ProcessAttachment(NetObject *pNetObject);

    NetObject m_Objects[MAX_OBJECTS];
    bool m_bObjectSlotState[MAX_OBJECTS];
    int m_iLastObjectId;
    DWORD m_dwLastProcessTick;
};
