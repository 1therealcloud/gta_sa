# remoteplayer audit (sa-mp net/remoteplayer.cpp vs source/Network/remoteplayer.cpp)

Constants checked against sa-mp globals (0.1 unoccupied step, 0.5 trailer step, 0.05 speed threshold, 6/3 teleport, 8/0.5/2.0 incar, 0.1/0.06/0.025 corrections, 0.02 turn clamp, 10 train, +-100 surf, 300 bullet, 0.75 slerp): all match.
Onfoot smoothing and quaternion convention verified as already fixed.

| sa-mp function | our function | status | note |
|---|---|---|---|
| UpdateUnoccupied | StoreUnoccupiedSyncData (remoteplayer.cpp:~690) | mismatch-left | smoothing/teleport logic matches; owner table (vehiclepool+0x8e34) and m_dwRemoteUnoccupiedSync not set, #pragma todo added |
| UpdateTrailer | StoreTrailerSyncData | match | |
| UpdateBullet | StoreBulletSyncData | mismatch-left | checks/targets match; fires CWeapon::Fire directly (with lag compensation) instead of SetBulletData+FireWeapon |
| Process (onfoot) | Process | match | per-packet block gated by m_byteUpdateFromNetwork; collision/special actions per packet not per frame; sniper aim state 12 from keys not set explicitly |
| Process (incar) | Process + ApplyVehicleExtras | mismatch-left | DestroyParachute, RC ped removal, ProcessVehicleHorn not done; stale (3s) key zeroing also applied in vehicle |
| Process (passenger) | Process | match | |
| Process (other states) | Process | mismatch-left | no zero speed/keys fallback |
| ProcessHead | NetPedProcessHead call in Process | match | |
| SetMarkerState | HideGlobalMarker | match | |
| SetMarkerPosition | ShowGlobalMarker | mismatch-left | markerEnabled not set when ped exists |
| HasSurfingTarget | GetSurfingEntity | match | |
| ProcessSpecialAction | ProcessSpecialActions | mismatch-left | duck clear-tasks branch and CheckParachuteWeapon missing |
| UpdateOnfootSpeedAndPosition | UpdateOnFootTargetPosition | match | |
| UpdateIncarSpeedAndPosition | UpdateInCarTargetPosition | match | |
| UpdateOnfootRotation | UpdateOnFootRotation | match | |
| UpdateIncarRotation | UpdateVehicleRotation | match | |
| UpdateTrain | UpdateTrainDriverMatrixAndSpeed | match | train speed range-checked +-100 |
| SetOnfootTarget / SetIncarTarget | UpdateOnFootPositionAndSpeed / UpdateInCarMatrixAndSpeed | match | |
| Spawn | Spawn | fixed | reportedHealth=100 added; custom model and isNpc ped creation not ported |
| OnEnterVehicle | PutInCurrentVehicle / HandleVehicleEntryExit | match | engine tasks instead of PutIntoVehicle |
| UpdateOnfoot | StoreSyncData | fixed | negative animation id zeroed, specialAction stored; exit-vehicle handled in Process via timer instead of leave-car-task check |
| UpdateIncar | StoreInCarSyncData | fixed | specialAction reset to 0 |
| UpdatePassenger | StorePassengerSyncData | fixed | specialAction reset to 0 |
| UpdateAim | StoreAimSyncData + ApplyControlState | match | |
| OnExitVehicle | NetRemovePedFromVehicle in Process | match | |
| Chat | Say | match | |
| ctor / dtor | CRemotePlayer / ~CRemotePlayer | match | |
| ResetData | ResetAllSyncAttributes | mismatch-left | does not hide global marker |
| Remove | Remove | fixed | nametag shown flag reset |
| Kill | HandleDeath | match | |
| SetColor | SetPlayerColor | match | |
| GetDistanceToLocalPlayer | GetDistanceFromLocalPlayer | match | |
| EnterVehicle | EnterVehicle | fixed | ignore when already in a vehicle |
| ExitVehicle | ExitVehicle | match | |
| ChangeState (car jacked) | PutInCurrentVehicle | mismatch-left | not gated on 17->19 transition |
| ApplySurfingMatrix | ApplySurfingMatrix | match | |
| IsActive | none (state checks inline) | match | |
| GetColorAsARGB | GetPlayerColorAsARGB | match | |
| GetStatus | IsPaused | mismatch-left | different design, no status field |
