# localplayer.cpp audit (sa-mp net/localplayer.cpp vs source/Network/localplayer.cpp)

| sa-mp function | ours | status | note |
|---|---|---|---|
| GetSpecialAction | GetSpecialAction | match | same order and values; ours also reads bUsingMobilePhone |
| SendOnfootData | SendOnFootFullSyncData | match | quat stabilise, surf fields, anim latch |
| SendIncarData | SendInCarFullSyncData | match | trailer, hydra/train/bike extra, siren, gear, aim on turret or 1000ms |
| NeedsToSendOnfootData | inline in Process | match | |
| SendAimData | SendAimSyncData | match | cam mode read from Cams[0] instead of per-player cam mode |
| SendTrailerData | SendTrailerData | match | |
| SendPassengerData | SendPassengerFullSyncData | match | |
| WastedNotification | SendWastedNotification | match | |
| SendStats | SendStatsUpdate | match | |
| SendUnoccupiedData | SendUnoccupiedData | mismatch-left | does not record local id as syncer or set local sync flag (todo present) |
| ProcessUnoccupiedSync | ProcessUnoccupiedSync | mismatch-left | logic matches; clearing local/remote flags is a todo |
| ClearSurfingState / SetSurfingEntity | ClearSurfing | match | |
| PrepareForClassSelection_Outcome | HandleClassSelectionOutcome | match | |
| SetSpawnInfo | SetSpawnInfo | match | no custom model field in our wire struct |
| SetSpecialAction | ApplySpecialAction | match | |
| Spawn | Spawn | mismatch-left | RefreshRenderer todo, no DisableTrainTraffic, no custom models, sets health 100 |
| ToggleSpectating | ToggleSpectating | match | |
| SpectateVehicle / SpectatePlayer | same | match | |
| SetColor / GetColorAsARGB | SetPlayerColor / GetPlayerColorAsARGB | match | |
| ResetData | ResetData | mismatch-left | ours also resets active/wasted/spectating/team and last weapon table |
| ctor | ctor | match | |
| HasDataChanged | HasDataChanged | match | |
| ProcessSurfing | ProcessSurfing | mismatch-left | simplified: no model/distance check, no contact state, no fall/leave-car bail out |
| ApplySurfingPhysics | ApplySurfingPhysics | mismatch-left | no jump-task check, no turn speed |
| SendSpawnRequest / RequestSpawn | RequestSpawn | match | |
| RequestClass | RequestClass | match | |
| SendInteriorChange | SendInteriorChange | match | |
| Chat | Say | match | |
| NextClass / PrevClass | SelectNextClass / SelectPrevClass | match | |
| EnterVehicle | SendEnterVehicleNotification | match | |
| ExitVehicle | SendExitVehicleNotification | match | |
| SendTakeDamage / SendGiveDamage | same | match | 0.33 scale applied by OnPedDamage |
| SendActorDamage | SendGiveActorDamage | match | |
| SendBullet | OnBulletFired / SendBulletSyncData | fixed | sniper early-out only without entity; unknown-entity offset conversion still differs, hook todo present |
| GetInCarSendRate / GetOnFootSendRate | GetOptimum*SendRate | match | |
| ProcessHead | NetPedProcessHead in Process | mismatch-left | not compared here |
| ProcessWorldBoundaries | ProcessOnFootWorldBounds | fixed | skipped inside interiors |
| ProcessVehicleWorldBoundaries | ProcessVehicleWorldBounds | fixed | skipped inside interiors |
| PrepareForClassSelection | HandleClassSelection | match | extra vehicle removal |
| ProcessVehicleDamage | SendVehicleDamage | match | |
| ProcessPassengerEntry | ProcessPassengerEntry | mismatch-left | key mapping (dpad up) unverified vs internal keys +0x10/+0x40 |
| GetAimedPlayer / GetAimedActor | in UpdateWeapons | match | |
| ProcessClassSelection | ProcessClassSelection | match | |
| UpdateWeapons | UpdateWeapons | match | |
| ProcessSpectating | ProcessSpectating | match | |
| GetCameraTarget | UpdateCameraTarget | mismatch-left | single ray instead of 3 rays + FindInRay (todo present) |
| UpdateCameraTarget | UpdateCameraTarget | match | |
| DrawCameraTargetLabels | - | missing | debug command only |
| Process | Process | fixed | onfoot aim rate (lagcomp 2 firing rate else 100), passenger driveby reset in driver/spectate, passenger branch no longer sets current vehicle; RC ped remove/kill, death cleanup, RemoveWeaponWhenEnteringVehicle remain todo |
