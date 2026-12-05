# netgame.cpp / netrpc.cpp audit

| sa-mp function | ours | status | note |
|---|---|---|---|
| CNetGame ctor | Network/netgame.cpp:179 | fixed | clock now hidden (CHud::m_ClockState=0, was a todo); defaults match (60.0 tag dist, 0.008 gravity, hour 12, weather 1) |
| Process | netgame.cpp:272 | mismatch-left | no LoadAnimationsAndModels, no custom-model wait branch (dl client only) |
| NetGenerateAuthKey / digest / hex | netgame.cpp:100 | match | table and code bytes baked in; camera set moved to Packet_AuthKey |
| NetGenerateGpci | netgame.cpp:115 | match | ref does factor-1 only when no netgame (never at join) |
| Packet_AuthKey | netgame.cpp:409 | match | state range 1..6 same |
| Packet_ConnectionSucceeded | netgame.cpp:434 | mismatch-left | gpci seed is user dir, not string at 0xc9236c; join rpc layout matches |
| Packet_ConnectionLost | netgame.cpp:475 | match | audio stop happens in ShutdownForGameModeRestart |
| Packet_DisconnectionNotification | netgame.cpp:488 | match | |
| UpdateNetwork | netgame.cpp:331 | match | |
| ReadQuaternion / ReadVelocity | NetReadNormQuat/NetReadVector netgame.cpp:909 | match | constants 1/65535, 1/32767.5, 1e-5 same |
| Packet_Onfoot/Incar/Unoccupied/Trailer/Bullet/Aim/Passenger/MarkersSync | netgame.cpp:511-695 | match | field order and struct sizes same |
| ShutdownForRestart | ShutdownForGameModeRestart netgame.cpp:759 | mismatch-left | ours resets whole settings struct (ref resets selected fields); player colour table reset not mirrored |
| ProcessPools | ProcessGameStuff netgame.cpp:290 | mismatch-left | no SEH wrappers; enter/exit-disabled shopping-subsection reset missing |
| ProcessCustomModelWait | - | missing | dl custom models not ported (todo exists in netrpc) |
| InitializeGameLogic | defaults in SetDefaultSettings | match | world bounds 20000; manual vehicle control not patched |
| ResetMapIcons / CreateMapIcon / RemoveMapIcon | netgame.cpp:840-887 | match | |
| Destroy / InitializePools / Reset*Pool | ~CNetGame, InitPools, Reset* | match | |
| Connect / SpawnScreen | netgame.cpp:730,742 | match | |
| ToggleNameTagStatus / UpdatePlayersInfo | netgame.cpp:898,888 | match | |
| ScrInitGame | netrpc.cpp:51 | fixed | removed bHoldTime=lanmode (ref never touches hold-time there) |
| ScrGamemodeRestart | netrpc.cpp:127 | match | |
| ScrWorldPlayerAdd | netrpc.cpp:132 | match | custom model (dl) field not read |
| ScrWorldVehicleAdd / Remove | netrpc.cpp:179,208 | match | mods/colours applied in CNetVehiclePool::New |
| ScmEvent (GameProcessIncomingEvent) | netrpc.cpp:252 | fixed | event 4 now links local passenger and remote driver vehicle to interior (was a pool call) |
| ClientCheck + checksum | netrpc.cpp:340 | mismatch-left | 0x45 hashes own module (todo) |
| RequestClass / RequestSpawn / ConnectionRejected | netrpc.cpp | match | |
| EnterVehicle / ExitVehicle | netrpc.cpp | fixed | dropped stale todo, 200.0 matches |
| Chat, WorldPlayerDeath/Remove, UpdateScoresPingsIPs | netrpc.cpp | match | |
| EnterEditObject, CancelEdit, EditObject, EditAttachedObject, UpdateCameraTarget | netrpc.cpp | match | |
| ScrCreateActor / DestroyActor | netrpc.cpp | match | ref also accepts r5 layout; ours r5 only |
| DamageVehicle, SetVehicleParamsEx, SetPlayerSkillLevel | netrpc.cpp | match | |
| 3DTextLabel create/destroy, ChatBubble, ShowDialog, ClientMessage | netrpc.cpp | match | ShowDialog: ours hides on negative id (extra) |
| ServerJoin / ServerQuit | netrpc.cpp | match | |
| SrvNetStats, checkpoints, pickups, time/weather/clock/timer RPCs | netrpc.cpp | match | |
| ScrCustomModel* (4 rpcs) | - | missing | #pragma todo already present |
| Register/UnRegisterRPCs | netrpc.cpp:1000 | match | dl rpcs excluded |
