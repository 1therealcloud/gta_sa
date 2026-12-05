# pools audit (sa-mp net/*pool.cpp, playerinfo.cpp)

Ours are a structural rewrite (names, layouts, engine-native calls instead of the sa-mp game wrappers); status judged on observable behaviour.

| sa-mp function | ours | status | note |
|---|---|---|---|
| CActorPool ctor/dtor/UpdateLargestId/Delete | actorpool.cpp:33-90 | match | |
| CActorPool::Create | CActorPool::New actorpool.cpp:48 | mismatch-left | no custom model (>20000) path, no "not deleted" debug msg, health/invuln via engine |
| CActorPool::Get/Find | GetAt/FindIDFromGtaPtr actorpool.cpp:94 | match | |
| CActorPool::FindInRay | - | missing | no actor ray pick |
| CGangZonePool ctor/dtor/Create/Delete/Start/StopFlashing | gangzonepool.cpp | match | flash kept as flag + alt color, same result |
| CGangZonePool::Draw | gangzonepool.cpp:77 | match | phase from tick/500 instead of toggled tick; rect order min x, max y, max x, min y same |
| CLabelPool ctor/dtor/Delete | labelpool.cpp | match | |
| CLabelPool::Create | CLabelPool::New labelpool.cpp:27 | mismatch-left | no ChatPrepareMessage text processing, no color rotate (check RPC), no 400 byte buffer |
| CLabelPool::Draw | labelpool.cpp:62 | mismatch-left | attached labels use ped position instead of head bone + distance factor / vehicle matrix transform; draw distance test is vs camera not local player; skips local player id; shadow always true |
| CMenuPool ctor/Create/Delete/Show/Hide/dtor | menupool.cpp | match | engine menu created on show |
| CMenuPool::GetTextPointer | menupool.cpp:128 | match | |
| CMenuPool::Process | menupool.cpp:172 | fixed | RPCs were RELIABLE_SEQUENCED, now RELIABLE; input source is engine accept/exit instead of keypad edge, no pendingClose delay (mismatch-left) |
| CObjectPool ctor/dtor/Delete/Find/GetId/Get | objectpool.cpp | match | camera detach on delete not done (mismatch-left) |
| CObjectPool::Create | CNetObjectPool::New objectpool.cpp:51 | mismatch-left | no custom model/time entries, no model fallback 18631 |
| CObjectPool::Process | objectpool.cpp:305 | mismatch-left | movement/attach done in pool, sa-mp does per-object Process(seconds) |
| CObjectPool::Draw/DrawLast | - | missing | engine renders objects; no drawLast sorted pass |
| CObjectPool::ConstructMaterials/ShutdownMaterials | objectmaterial.cpp | mismatch-left | not audited in depth |
| CObjectPool::TestCollisionShapes | - | missing | |
| CObjectPool::FindInRay | gui/objectedit.cpp:90 | mismatch-left | separate implementation |
| CObjectPool::GetCount | - | missing | unused |
| CPickupPool ctor/dtor/Delete/GetIndex | pickuppool.cpp | match | |
| CPickupPool::Create | New pickuppool.cpp:30 | match | also loads model first |
| CPickupPool::DeleteWeapon | DestroyDropped | match | |
| CPickupPool::SendNotification | pickuppool.cpp:99 | fixed | normal pickup RPC now RELIABLE_ORDERED; guards differ (timer only) |
| CPickupPool::Process | pickuppool.cpp:131 | mismatch-left | sa-mp polls collected for type 14 and weapon pickups every frame; ours uses engine hook for normal pickups |
| CPlayerPool ctor/dtor/Create/Delete/UpdateLargestId/GetCount/GetName/SetName/GetScore/GetPing/GetLocal* | playerpool.cpp | match | Create replaces existing, sa-mp leaks |
| CPlayerPool::Process | playerpool.cpp:51 | mismatch-left | no SEH wrapper, no Remove() on fault |
| CPlayerPool::Deactivate | DeactivateAll | match | |
| CPlayerPool::Find | FindRemotePlayerIDFromPed | match | also local ped |
| CPlayerPool::FindInRay / ForceCollision / RestoreCollision | - | missing | |
| CPlayerPool::ProcessPlayerPosesAndAccessories / FindAccessory | pedattachments.cpp | mismatch-left | handled in pedattachments, not pool |
| CPlayerInfo ctor/dtor | CNetPlayerInfo playerpool.cpp:8 | match | |
| CTextDrawPool ctor/dtor/Delete/Create | textdrawpool.cpp | match | |
| CTextDrawPool::Draw | textdrawpool.cpp:57 | mismatch-left | sa-mp skips drawing while scoreboard is shown |
| CTextDrawPool::PrepareModelPreviews / OnLostDevice | - | missing | |
| CVehiclePool ctor/dtor/Delete/UpdateLargestId/Get/DoesExist | vehiclepool.cpp | match | |
| CVehiclePool::Create | Create/New vehiclepool.cpp:112 | mismatch-left | colors/mods/paintjob extra, interior always set, trains handled; queue full has no message |
| CVehiclePool::Process | vehiclepool.cpp:530 | mismatch-left | wasted vehicles skip processing; markers/colour handled differently; unoccupied sync rate/limit (100ms, 3) match |
| CVehiclePool::SendDestroyNotification | vehiclepool.cpp:329 | match | |
| CVehiclePool::AssignSpecialParams | vehiclepool.cpp:354 | match | |
| CVehiclePool::ChangeInterior | LinkToInterior | match | |
| CVehiclePool::FindNearestToLocalPlayer | FindNearestToLocalPlayerPed vehiclepool.cpp:340 | fixed | now skips inactive vehicles |
| CVehiclePool::Find | FindIDFromGtaPtr | match | sa-mp loop starts at 1 (bug), ours at 0 |
| CVehiclePool::GetRef | - | missing | |
| CVehiclePool::FindInRay / TestCollisionShapes | - | missing | |
| CVehiclePool::ConstructLicensePlates / ShutdownLicensePlates | SetNumberPlate vehiclepool.cpp:402 | mismatch-left | plate created at set time, no device-reset rebuild |
