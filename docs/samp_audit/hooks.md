# hooks.cpp audit (sa-mp game/hooks.cpp)

Depth note: hooks were mapped and the high-traffic ones compared (damage, enter/exit, siren, vehicle damage, bullets); the rest are mapped by behaviour only.

| sa-mp function | our function | status | note |
|---|---|---|---|
| GameInstallFastloadHooks | CLoadingScreen (FrontEnd/loadingscreen.cpp), win/osw.cpp | match | engine has no splash fade / fastload state; title-only loading screen |
| GameHookValidateCustomModelIndex / GameInstallModelInfoHook | ModelInfo arrays sized 20000 (ModelInfo.h) | match | negative index guard not needed (engine tables) |
| GameHookGetPreviewPedBuffer | none | missing | model preview ped buffer, textdraw model previews not ported here |
| GameHookGuard* (envmap, suspension, ped pos in car, skinned anim, colmodel, 2dfx, anim cache, wheel frame, fall out, assoc init, door index, open door, shot creator, copy anim id) | engine null checks (partly) | mismatch-left | crash guards for the native exe, not individually verified |
| GameHookAddPedAnimation / BlendPedAnimation | NetHook_PedAnimationQueued (netanims.cpp) | match | |
| GameHookProcessPedControl | NetHook_PlayerPedProcessControlBegin/End | match | |
| GameHookProcessRemoteVehicleControl | NetHook_VehicleProcessControlBegin/End | match | |
| GameHookPreservePedTransform | none | missing | actor ped transform preserve |
| GameHookApplyRemoteWeaponSkills | NetHook_PedWeaponSkillStat | match | |
| GameHookProcessRemoteGunTask | NetHook_PlayerPedProcessControl* | match | |
| GameHookNotifyVehicleEnter | NetHook_LocalPlayerEnterVehicle | match | master already has cuffed check; todo on carry/pedtype exists |
| GameHookNotifyVehicleExit | NetHook_LocalPlayerExitVehicle | mismatch-left | train exit warp (+2.5 x/y) not done |
| GameHookNotifyPedDamage / GameNotifyPedDamage | CLocalPlayer::OnPedDamage | match | fixed on master |
| GameShouldBlockVehicleDamage / FilterVehicleDamage | NetHook_BlockVehicleDamage | match | resolves attacker via driver instead of remote vehicle id |
| GameHookOverrideVehicleSiren | NetHook_VehicleHasSiren | fixed | was missing, bSiren was stored but unused; hooked at the 3 UsesSiren sites |
| GameHookNotifyPickupCollected | NetHook_PickupCollected | match | |
| GameHookDrawGangZones | NetHook_DrawRadarAreas, NetDrawGangZones | match | |
| GameHookResolveMultiplayerMenuText | NetHook_MenuText | match | |
| GameHookApplyCustomObjectMaterials | NetHook_ObjectRenderBegin/End | match | |
| GameHookUpdateAttachedObjectRotation, Render(Late)MultiplayerObjects, FilterObjectRenderList | objectpool.cpp | not verified | |
| GameHookUpdateSurfingAttachment | CLocalPlayer::ApplySurfingPhysics | match | |
| GameHookTestMultiplayerCollisionShapes, FilterCollisionTest, Filter*Collision | none found | missing | /vehicle-vehicle collision filter in net mode not ported |
| GameHookDrawScaledRadar/Crosshair | NetHook_HudScaleFixBegin/End | match | |
| GameHookAdjustFontScale | none | mismatch-left | |
| GameHookTranslateRadarColor | not checked | mismatch-left | |
| GameHookDisableCheatProcessing | not checked | mismatch-left | |
| GameHookSetLocalCameraFlags, UpdateCameraOwner | netutil.cpp (SetToOwner) | match | |
| GameHookProcessShotLineOfSight*, GameRecordBulletHit | NetHook_BulletFired | mismatch-left | lag comp mode handling on master |
| ClientRenderStateHook (fog) | not checked | mismatch-left | |
| GameHookDeferGameShutdown | not checked | mismatch-left | |
| GameHookGetContextPlayerSpeed | not checked | mismatch-left | |
| GameHookHandleVehicleTowLink | not checked | mismatch-left | |
| GameHookHandleVehicleHorn | not checked | mismatch-left | |
| GameHookOverrideVehicleAudioState | not checked | mismatch-left | |
| GameHookPreserveTrainSpeedOnDerailment | train.cpp (manual train control) | match | |
| GameHookDisableSniperCameraShake | Camera.cpp | match | |
