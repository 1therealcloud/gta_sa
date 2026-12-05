#pragma once

// SetObjectMaterial / SetObjectMaterialText applied through the engine: txd store textures, material colours and
// CFont text rendered into a camera texture raster, swapped into the object's materials around its render

class CObject;
struct NetObject;
struct NetObjectMaterial;

// loads the texture / marks the text for rendering, after the material fields are written
void NetObjectMaterialApply(NetObject *pNetObject, NetObjectMaterial *pMaterial);
// frees what the material holds, before it is overwritten or the object deleted
void NetObjectMaterialRelease(NetObject *pNetObject, NetObjectMaterial *pMaterial);
// renders the text materials of streamed in objects, before the main camera update
void NetObjectMaterialsPreRender();
void NetObjectMaterialsShutdown();
