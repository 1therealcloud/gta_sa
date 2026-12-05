# hooks.cpp audit against the exe (ghidra)

Engine function names come from the known SA 1.0 US layout, with the containing function bounds confirmed in ghidra (project has no symbols, all FUN_xxxxxxxx); 0x6098f0 (CPed::SetMoveAnim) and 0x732f30 were decompiled to check the hook point. No raw address reads/writes were added. Several rows are identified by function range and behaviour only, not by line-by-line decompilation.

| hook | address | engine function | ours | status |
|---|---|---|---|---|
| AddPedAnimation | 0x4d3aa0 | CAnimManager::AddAnimation | AnimManager.cpp:177 NetHook_PedAnimationQueued | ok |
| BlendPedAnimation | 0x4d4610 | CAnimManager::BlendAnimation | AnimManager.cpp:343 | ok |
| ProcessPedControl | vtbl 0x86d190 | CPlayerPed::ProcessControl | PlayerPed.cpp:296 NetHook_PlayerPedProcessControlBegin/End | ok |
| PreservePedTransform | vtbl 0x86c0d0 | ped process (actor peds) | none | missing (actor ped transform preserve) |
| ProcessRemoteGunTask | vtbl 0x86d744 | ped ProcessControl weapon path | PlayerPed.cpp:296 | ok |
| ApplyRemoteWeaponSkills | 0x7330a2 (in 0x732f30) | calls CPed::GetWeaponSkill 0x5e3b60 | Ped.cpp:3227 NetHook_PedWeaponSkillStat inside GetWeaponSkill | ok (covers every caller) |
| GuardPhysicalProcessCollision | vtbl 0x86d194 | CPed::ProcessEntityCollision guard | none | n.a. crash guard |
| UpdateSurfingAttachment | 0x5689fd | CPhysical::ProcessControl | CLocalPlayer::ApplySurfingPhysics | ok |
| PostProcessRemotePeds | 0x53ea03 | Idle, after ped processing | CPlayerPool::ProcessPlayerPosesAndAccessories from the net frame | ok |
| ProcessRemoteVehicleControl | 10 vtbl slots 0x871xxx/0x872xxx | CVehicle subclasses ProcessControl | World.cpp:1504 NetHook_VehicleProcessControlBegin/End | ok |
| HandleVehicleHorn | 0x501b1d, 0x501b42, 0x501fc2, 0x502067, 0x5021ae | CAEVehicleAudioEntity horn code (0x501ab0, 0x501e10) | none | missing (todo) |
| DrawGangZones | 0x5869bf, 0x5759e4 | CRadar map draw (0x586b00, 0x575130) | Radar.cpp:1798, Frontend.cpp:1577 | ok |
| MarkRemotePedState | 0x609a4e | CPed::SetMoveAnim (0x6098f0) | none | missing (remote ped move state write, covered by NetPed state only in part) |
| NotifyPickupCollected | 0x4579c6 | CPickup::Update (0x457410) | pickups.cpp:630 | ok |
| SetLocalCameraFlags | 0x73c252 | camera helper (0x73c1f0) | none | missing |
| DisableSniperCameraShake | 0x73ace2 | camera helper (0x73aac0) | none | missing (todo) |
| PreserveTrainSpeedOnDerailment | 0x6f8cf8 | CTrain::ProcessControl derail | none | missing (todo) |
| NotifyVehicleEnter | 0x6402f0 | enter-vehicle task helper | player.cpp:1171 NetHook_LocalPlayerEnterVehicle | ok (carry/ped type todo exists) |
| NotifyVehicleExit | 0x63b8c0 | car get-out task | player.cpp:1109 | ok (train exit warp not done) |
| DisableCheatProcessing | 0x438576 | CCheat::DoCheats (0x438480) | none | missing (todo) |
| TranslateRadarColor | 0x584770 | CRadar::GetRadarTraceColour | Radar.cpp:1050 NetHook_RadarTraceColour | ok |
| DeferGameShutdown | 0x53c900 | game loop exit (0x53c900) | Game.cpp:524 NetGameShutdown | n.a. |
| NotifyPedDamage | 0x4b5ac0 | CEventDamage::ComputeDamageResponse | Events.cpp:1060 | ok |
| GuardAnimationDecompression | 0x4d41c0 | animation uncompress | none | n.a. crash guard |
| GetPreviewPedBuffer | 0x4e7427 | ped model preview (0x4e71e0) | none | missing (textdraw model preview) |
| GuardMissingRenderMaterial, FilterRenderStateType | 0x738f3a, 0x738877 | RW render state helpers | none | n.a. crash guards |
| ResolveMultiplayerMenuText | 0x6a0050 | CText::Get | text.cpp:609 NetHook_MenuText | ok |
| Allocate/PreserveCachedRenderBuffer, CaptureRenderEsi, PatchRenderCallback | 0x6fded6, 0x7fb020, 0x6d0e7e, vtbl 0x866f7c | render buffer helpers | none | n.a. (support for sa-mp's own object render) |
| ApplyCustomObjectMaterials | vtbl 0x866fa8 | CObject::Render | Object.cpp:675 NetHook_ObjectRenderBegin/End | ok |
| GetContextPlayerSpeed | 0x586c0a | CRadar draw, camera position query | none | missing (todo, passenger camera position) |
| LoadObjectInstance | 0x538090 | CFileLoader instance load | IplStore.cpp:263.. NetHook_IplEntityAdding | ok |
| AdjustFontScale | 0x718599 | CFont helper (0x718580) | none | missing (todo) |
| RenderCustomObjects | vtbl 0x866f80, 0x8585e8 | object render slots | objectpool.cpp | not verified |
| RenderMultiplayerObjects / Late | 0x53dfdd, 0x53e019 | CRenderer (0x53df40) | objectpool.cpp | not verified |
| HandleVehicleTowLink | vtbl 0x871218, 0x871778, 0x8718d0, 0x871a40, 0x871be0 | CVehicle tow link process (0x6a4400) | none | missing (todo) |
| UpdateAttachedObjectRotation | 0x5648d3 | CPhysical attach (0x5647f0) | objectpool.cpp | not verified |
| FilterObjectRenderList | 0x5534b0 | 11-byte render stub | none | n.a. |
| GuardNullVehicleArgument | 0x5342f9 | wrapper around 0x6ff350 | none | n.a. crash guard |
| ResolvePedPlayerContext | 0x4b35a0 | damage context query | none | n.a. (sa-mp crash-ped flag) |
| TestMultiplayerCollisionShapes, FilterCollisionTest, FilterCameraIgnoredObject | 0x41b02e, 0x41af80, 0x41ab78 | CCollision shape tests (0x41b000, 0x41ac40, 0x41ab20) | none | missing (todo) |
| FilterAutomobile/Bike/Boat/PhysicalEntityCollision | vtbl 0x871178.., 0x8713b8.., 0x871830, 0x8721f8 | ProcessEntityCollision (0x6ace70, 0x546d00) | NetHook_BlockVehicleCollision (vehiclepool.cpp), called in CAutomobile, CBike, CPhysical::ProcessEntityCollision | fixed (m_bDisableVehicleCollisions was stored but never used) |
| OverrideVehicleSiren | 0x6e0954, 0x6b2bcb, 0x4f77da | CVehicle::UsesSiren callers | Automobile.cpp:3406, Vehicle.cpp:6140, AEVehicleAudioEntity.cpp:1510 | ok |
| OverrideVehicleAudioState | vtbl 0x872a74 | CAEVehicleAudioEntity (0x505a00 caller) | none | missing |
| OverrideVerticalLineCollisionFlags | 0x5674e0 | wrapper into 0x407c37 | none | n.a. |
| Guard* (env map 0x5d9a6e, suspension lines 0x6b18b0, ped pos in car 0x5df949, skinned anim 0x4d1750 and 0x4d2c62, col vertical line 0x417bf8, 2dfx 0x73485d, anim cache 0x4d464e, wheel frame 0x4c7dad, fall out task 0x648ee0, assoc init 0x4cef08, door index 0x6e3d10, open door 0x646026, shot creator 0x739fa0, anim id 0x4ce130) | | crash guards for sa-mp's modified exe | none | n.a. |
| Fastload | 0x590ae4, 0x590d9f | splash / loading screen skips | CLoadingScreen | ok |
| remote ped restore | 0x5e92f4, 0x6884c4, 0x688200 | ped process restore | PlayerPed.cpp:296 | ok |
| Fog render override | n/a | render | none | missing |
