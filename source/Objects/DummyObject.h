// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/Dummy.h"

class CObject;

class CDummyObject : public CDummy
{
public:
    CDummyObject();
    CDummyObject(CObject *pObject);
    virtual ~CDummyObject();
    CObject *CreateObject();
    void UpdateFromObject(CObject *pObject);
};
