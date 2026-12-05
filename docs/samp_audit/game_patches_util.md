# game_patches_util audit (game.cpp, patches.cpp, util.cpp)

Scope note: patches.cpp holds about 110 raw address patches and relocations, util.cpp is mostly thin wrappers over RenderWare and pool calls. Our engine is a source reconstruction without addresses, so these were mapped by known engine behaviour and the engine's "sa-mp" markers, not byte by byte. Rows marked "unverified" were not checked against a disassembly.

| sa-mp function | ours | status | note |
|---|---|---|---|
| CGame::SetRequiredVehicleModels | source/Network/netutil.cpp NetSetRequiredVehicleModels | fixed | sa-mp releases every loaded 400..611 model first; ours only released its own kept set. now releases all loaded |
| GameInitializeVersionPatches: streaming memory by RAM (0x5b8e6a) | source/Core/FileLoader.cpp (ms_memoryAvailable), netutil.cpp NetGetStreamingBudget | fixed | engine hardcoded 50MB; now 1GB/512MB/256MB/128MB/96MB by physical RAM, same thresholds |
| GameInitializeVersionPatches: pool 20000 (0x731f60), atomic/ped infos | ModelInfo.h NUM_ATOMIC/PED_MODEL_INFOS, ColStore.h NUM_COL_SLOTS | match | capacities already 20000 |
| GameIncreasePoolLimits, relocate model records/flags/ped models/scan list | ModelInfo.h, ColStore.h, Pools | match (unverified per site) | per-pool numbers (300000, 210000, 50000, 16000) not individually checked |
| GameApplyInGamePatches (about 100 nop/ret patches) | markers: gamelogic.cpp (no DeleteRwObjectsAfterDeath), Camera.cpp (no idle camera), restart.cpp (hospital restart), FileLoader.cpp (no ipl pickups), EventHandler.cpp (no gun reaction), Events.cpp (damage to server), loadingscreen.cpp (todo pragmas), Frontend.cpp (anti pause) | unverified | roughly 15 patches have an identifiable engine counterpart; the rest (nop sites near 0x53c0xx, 0x5e63a6, 0x741fff, ret block 0x6a8500, 0x570546 etc.) not mapped without a disassembly |
| GameInstallVehicleDamageFilter / ShotHooks / ManualVehicleControl | Events.cpp, localplayer.cpp, World.cpp vehicle pad | unverified | shot hooks absent by design (lagcompmode 0 comment in localplayer.cpp) |
| GameInstallEventOpcodes | none | missing | script opcode hooks not needed natively |
| CGame::SetCursorMode / ProcessInputEnabling / mouse pointer patches | Network/gui/guibase.cpp GuiSetCursorMode | match | modes 0..4 map to pad disable flags, 10 frame delay kept |
| CGame::DisplayGameText | netutil.cpp NetShowGameText | match | |
| CGame::EnableHUD | hud code (master) | match | |
| CGame::SetFrameLimiter / ProcessFrameLimiter / UpdateKeyCycle / Sleep | gui/clientconfig.cpp ClientSetFrameLimiter | mismatch-left | no per-frame timescale sampling (0xb7cb5c/58, patch value 1546f0) or sleep logic reproduced |
| CGame::SetMaxStats, SetWorldWeather, SetWorldTime, LetTimeGo, EnableClock, SetTimer | netrpc.cpp SetWorldWeather, RPC handlers | match (unverified) | |
| CGame::CreatePickup, ReleaseModel, RequestModel, LoadRequestedModels, IsModelAvailable | netutil.cpp NetLoadModel, pickuppool.cpp | match (unverified) | NetLoadModel bound is below 20000, sa-mp checks inclusive 20000 |
| CGame::DisableAutoAiming | netrpc.cpp:84 comment | missing | no lock-on search in this build |
| CGame::DisableEnterExits | netrpc.cpp bDisableEnterExits | unverified | |
| CGame::DisableTrainTraffic | localplayer.cpp:1061 | missing | already has #pragma todo |
| CGame::CreatePed, RemovePed, CountUsedPlayerSlots | netutil.cpp NetAllocGameSlot / NetCreatePlayerPed / NetDestroyPlayerPed | match | slots 2..209 |
| CGame::SetCheckpoint, SetRacingCheckpoint, ProcessCheckpoints | netcheckpoints.cpp | match (unverified) | |
| CGame::CreateMarker, DrawGangZone | NetHook_DrawRadarAreas, gangzonepool.cpp | match (unverified) | |
| CGame::ApplyPreviewAnimation | model preview / netanims | unverified | |
| GameFrameNodeNameHook (23 char limit) | NodeNamePlugin.cpp | mismatch-left | no length abort |
| GameDataReadHook / custom stream read | none | missing | custom model streams not ported here |
| model query helpers (GetModelInfo, IsPedModel, collision, flags) | CModelInfo accessors | match | typed accessors replace raw reads |
| GameTestEntityLineSphere, GameCameraSphereQuery | engine collision calls | unverified | |
| util.cpp: GameRw* wrappers, matrix/quaternion helpers, pool getters | engine RwStuff, Pools, netutil.cpp NetQuat* | match | direct engine calls replace wrappers |
| util.cpp: PlayerColors | playerpool colour storage | match | |
| util.cpp: texture dictionary helpers | engine TxdStore | match | |
