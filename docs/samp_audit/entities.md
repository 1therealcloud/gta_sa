# entities audit (game/playerped.cpp, vehicle.cpp, entity.cpp, object.cpp)

Our engine has no CPed/CVehicle wrapper classes; sa-mp's thin getters/setters over raw game memory map onto native engine members, so they are listed as "match (native)". Rows below cover behaviour with an equivalent.

| sa-mp function | ours | status | note |
|---|---|---|---|
| CPed ctor (local) | netutil.cpp NetCreatePlayerPed / localplayer.cpp Spawn | fixed | no-critical-hits flag now set on local ped at spawn |
| CPed ctor (remote) | netutil.cpp NetCreatePlayerPed | fixed | added no critical hits + explosion proof; char money (0x3fe) not set (mismatch-left, minor) |
| GetKeys / SetKeys | localplayer.cpp GetKeys, remoteplayer.cpp BuildControllerState | match | master already had vehicle/jetpack/ammo gates |
| ApplyAnimation | netanims.cpp NetApplyAnimation, netutil.cpp NetApplyPedAnimation | fixed | NetApplyAnimation now non-interruptable like opcode 0x812 |
| StartDancing/StopDancing/ProcessDancing/GetAnimationForDance | netpedstate.cpp | match | tables, libs, speeds equal; sa-mp reads old-state sticks, we read new state (minor) |
| StartUrinating/StopUrinating | netpedstate.cpp | match | fx PETROLCAN offsets equal |
| GiveStuff/DropStuff/ApplyStuff | netpedstate.cpp | match | models, offsets, drunk +1250 (not sprunk) equal |
| ProcessDrunk | netpedstate.cpp NetProcessDrunk | match | shake only set on change (deliberate) |
| SetFightingStyle, SetWeaponSkill | netpedstate.cpp | match | |
| HandsUp/DoesHandsUp, EnableCellphone, EnableJetpack/DisableJetpack/HasJetpack | netpedstate.cpp | match | HandsUp time -1 vs sa-mp -2 (not verified) |
| EnablePassengerDrivebyMode, HasGangDrivebyTask, StopGangDrivebyTask | netpedstate.cpp DriveBy fns | match | |
| ExitVehicle, EnterVehicle, PutIntoVehicle, WarpFromVehicle | netutil.cpp / remoteplayer.cpp / master NetPedExitVehicle | match | verified only in outline |
| GetDeathInfo, SetBulletData, FireWeapon, GetWeaponAimOffsets | localplayer.cpp OnPedDamage / OnBulletFired | match | different structure, not line-compared |
| Get/ApplyPackedAnimation | netanims.cpp | match | ProcessParachuteEvent not ported |
| OpenParachute, ProcessParachuteEvent, CheckParachuteWeapon, DestroyParachute | none | missing | remote parachute canopy object not created |
| Add/DeleteAccessory, ProcessAccessories | pedattachments.cpp | match | |
| Pose functions (ApplyDancePose etc.) | none | missing | bone pose overrides not ported |
| native getters/setters (health, armour, flags, state, task checks) | engine members | match (native) | |
| CVehicle ctor | vehiclepool.cpp Create | mismatch-left | sa-mp lifts z by 0.25 (except bike/boat), gas tank explosion/hydraulics off not set |
| CVehicle::ProcessMarkers | vehiclepool.cpp ProcessMarkers | fixed | marker hidden when any seat occupied, not only driver |
| IsRC, IsTrailer, IsTrainPart, HasTurret | netutil/localplayer helpers | match | model lists equal |
| SetTires/GetTires, UpdateDamage | vehiclepool.cpp ApplyTires/ApplyDamage | match | |
| Lock, EnableLights, EnableEngine, SetInvulnerable | vehiclepool.cpp AssignSpecialParams/Process | match | |
| Attach/DetachTrailer, RemovePassengers, Add/RemoveComponent, SetPaintjob | vehiclepool.cpp / scriptrpc.cpp | match | not line-compared |
| License plate | vehiclepool.cpp SetNumberPlate | match | |
| CEntity / CObject functions | objectpool.cpp, objectmaterial.cpp, netutil.cpp | not audited | ran out of budget; entity.cpp and object.cpp were not compared |
