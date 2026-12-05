# scriptrpc.cpp audit (sa-mp net/scriptrpc.cpp vs source/Network/scriptrpc.cpp)

Handlers are one static function per rpc in our file (same names minus Scr prefix variations), registered via s_ScriptRPCs.

| sa-mp function | ours | status | note |
|---|---|---|---|
| ObjectReadMaterials | ReadObjectMaterial | fixed (master) | zeroed buffers, empty text skipped, model>20000 only on create |
| ScrCreateObject | ScrCreateObject | match | |
| ScrSetObjectMaterial | ScrSetObjectMaterial | match | no >20000 clamp, as sa-mp |
| ScrAttachObjectToPlayer | ScrAttachObjectToPlayer | match | opcode 0x69b equivalent |
| ScrSetPlayerAttachedObject | ScrSetPlayerAttachedObject | match | |
| ScrSetCustomModelVirtualWorld | ScrSetCustomModelVirtualWorld | mismatch-left | todo pragma added, custom models absent |
| ScrSetPlayerName | ScrSetPlayerName | fixed (master) | local name always taken |
| ScrSetPlayerDrunkLevel | ScrSetPlayerDrunkLevel | match | |
| ScrSetPlayerArmedWeapon | ScrSetPlayerArmedWeapon | fixed (master) | range 0..46 |
| ScrAttachCameraToObject / ScrInterpolateCamera | same | fixed (master) | spectateProcessed set |
| ClickTextDraw | ScrClickTextDraw | fixed (master) | disables object selection/edit |
| ScrStopObjectCameraCollision, ScrRemoveBuildingForPlayer | same | match | |
| ScrPlayCrimeReport | same | mismatch-left | police scanner todo |
| ScrPlayerOpcode052C / 03FD | DrunkVisuals / DrunkHandling | match / mismatch-left | handling has todo |
| ScrIgnoreRpc125, ScrReadAndDiscardRpc64 | ScrUnknown125, ScrDestroyWeaponPickupEx | match | |
| ScrSetSpawnInfo, ScrSetPlayerTeam, ScrSetPlayerSkin | same | match | skin: non-DL layout only |
| ScrSetPlayerFightingStyle | same | mismatch-left | ours validates style ids |
| ScrSetPlayerAmmo, ScrApplyAnimation, ScrClearAnimations | same | match | |
| ScrMoveVehicleComponent, ScrSetVehicleTires | same | match | |
| ScrSetPlayerWidescreen | same | fixed | added "Widescreen = %i" debug line |
| Object pos/rot/destroy/stop | same | match | |
| ScrMoveObject | same | fixed (master) | origin ignored, edit check |
| Actor handlers (5) | same | match | |
| Map icon set/remove | ScrSetMapIcon / ScrDisableMapIcon | match | |
| ScrCreateExplosion | same | mismatch-left | opcode 0x948 vs AddExplosion radius arg unverified |
| ScrShowPlayerNametagForPlayer | ScrShowNameTag | match | |
| Vehicle pos/zangle/params/interior/health/trailers/velocity/plate | same | match | |
| Spectate handlers | same | match | |
| ScrPutPlayerInVehicle / ScrRemovePlayerFromVehicle | same | match | via tasks |
| ScrDisplayGametext | ScrDisplayGameText | mismatch-left | ours clears prints first; unverified against sa-mp wrapper |
| ScrSetPlayerShopName | same | mismatch-left | ours caps name at 8 chars |
| ScrSetPlayerColor | same | match | |
| ScrDeathMessage | same | fixed (master) | victim 0xffff ignored |
| ScrInitMenu | same | fixed (master) | id check, read before pool change |
| Show/HideMenu, TextDraw show/hide/setstring | same | match | |
| ScrPlaySound, PlayAudioStream, StopAudioStream | same | fixed (master) | spatial flag read as byte |
| Camera position/lookat/behind | same | match | |
| SetPlayerPosition(+FindZ), Velocity, WorldBounds, FacingAngle | same | match | velocity in vehicle handled by vehicle branch |
| Stunt bonus, ForceClassSelection, weapons, gang zones, collisions, gravity, wanted, health, armor, interior, money, special action, controllable | same | match | |
| RegisterScriptRPCs / UnRegisterScriptRPCs | same | match | |
