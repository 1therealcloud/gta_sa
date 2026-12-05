# patches.cpp raw-address audit (ghidra, USgta_sa.exe 1.0 US)

Method: each patched address was resolved to its containing engine function with ghidra (get_function_info, get_pseudocode, get_disassembly, get_xrefs_to), then compared with our reconstruction. Our engine has no scm interpreter, car generators, replay, plants or gang wars, so a patch that disables one of those is n.a. "FUN_xxxx" means ghidra has no name and the function was not identified with certainty (status unverified, not counted as ok).

Status: ok = effect reproduced natively, fixed = fixed in this pass, missing = not reproduced (todo pragma exists), n.a. = engine part does not exist in our port, unverified = site not identified.

| patch | address | engine function | our location | status |
|---|---|---|---|---|
| nop call 0x4d5d00 in CGame::Process | 0x53bf28 | FUN_004d5d00 (flag guarded, calls 0x5b1720) | not called in CGame::Process (Core/Game.cpp:244) | ok (purpose unidentified) |
| nop CTheCarGenerators::Process | 0x53c06a | FUN_006f3f40 (500 generators of 0x80 bytes) | none in the engine | n.a. |
| nop CReplay::Process | 0x53c090 | FUN_00460500 | none in the engine | n.a. |
| nop sun/moon corona registration | 0x53c136 | FUN_006fc5a0 (CCoronas::DoSunAndMoon, only caller is CGame::Process) | Renderer/Coronas.cpp:866 exists, never called | ok |
| nop CPlantMgr::Update | 0x53c159 | FUN_005dcfa0 (only caller is CGame::Process) | no plant manager | n.a. |
| nop CCarCtrl::GenerateRandomCars | 0x53c1c1 | FUN_004341c0 (also runs train/plane updates) | not called in CGame::Process, Vehicles/train.cpp:861 todo | n.a. |
| nop tail of GenerateRandomCars | 0x434272 | FUN_004341c0 | as above | n.a. |
| nop 2nd call of a 3 call function in CGame::Process | 0x5720a5 | FUN_005720a0 | unidentified | unverified |
| VehicleStruct pool 50 -> 127 | 0x5b8fe4 | CVehicleModelInfo::SetupCommonData (FUN_005b8f00) | ModelInfo/VehicleModelInfo.h:134 NUM_VEHICLE_STRUCTURES 127 | ok |
| ret: CStreaming::DeleteRwObjectsAfterDeath | 0x4090a0 | FUN_004090a0 (vtable+0x20 DeleteRwObject over all 120x120 sectors) | Control/gamelogic.cpp:272, call omitted | ok |
| ret: CHud::SetHelpMessage | 0x588be0 | FUN_00588be0 (33 callers) | no SetHelpMessage in FrontEnd/hud.cpp | ok |
| nop in CHud::Draw | 0x58fbe9 | FUN_0058fae0 (CHud::Draw) | FrontEnd/hud.cpp:984 | unverified |
| nop 30 bytes in CHud::Draw | 0x58fc2e | FUN_0058fae0 | FrontEnd/hud.cpp:984 | unverified |
| wanted stars forced to 0 (ebp = 0) | 0x58db5f | FUN_0058d9a0 (CHud::DrawWanted) | Core/Wanted.h (sa-mp sets the stars itself) | ok |
| nop call | 0x575b0e | FUN_00575130 | unidentified | unverified |
| CPools::Initialise: single 300000, double 210000, entry info 50000, ped 240, vehicle 710, buildings 20000, objects 3100, dummies 16000, colmodel 0x7eff, task 261, event 257, ped intelligence 240 | 0x550f46 0x550f82 0x550fba 0x550ff2 0x551024 0x55105f 0x551097 0x5510cf 0x551106 0x551140 0x551178 0x551283 | FUN_00550f10 (CPools::Initialise), checked against the push immediates | Core/Pools.h:31-47 | ok |
| col file pool 20000 | 0x54f3a1 | CColStore pool | Collision/ColStore.h:25 NUM_COL_SLOTS | ok |
| model info arrays (records 20000, ped infos 20000) | 0x4c63f2 .. 0x4c6a2e, 0x4c67ad | CModelInfo arrays | ModelInfo/ModelInfo.h:32-43 | ok |
| scan list / sector arrays relocated | g_gameScanDirect*, g_gameScanOperand*, 0x564dc7, 0x40936a, memset 0xb7d0b8 | CWorld sector arrays (120x120) | static arrays, nothing to relocate | n.a. |
| colour table copy | 0x44b1c1 0x4c8390 0x4c8399 0x4c83a3 0x5817cc 0x582176 0x6a6ffa | vehicle colour table readers | ModelInfo/VehicleModelInfo.cpp own table | n.a. |
| nop | 0x4df7e2 | FUN_004df210 | unidentified | unverified |
| nop 8 bytes | 0x440833 | FUN_004404a0 | unidentified | unverified |
| nop 10 bytes | 0x53ea08 | FUN_0053e920 (CGame::Idle render part) | Core/Main.cpp render path | unverified |
| byte 0x32 -> 0x50 | 0x71162c | FUN_007113b0 (im2d overlay quad) | not located in Renderer/PostEffects.cpp | unverified |
| nop 27 bytes | 0x609c08 | FUN_006098f0 (ped code) | unidentified | unverified |
| nop 18 bytes, remote vehicle branch | 0x56e0fa | FUN_0056e0d0 (FindPlayerVehicle) | Core/player.cpp:305, remote vehicle is never set | n.a. |
| nop 2 bytes | 0x6bc9eb | vehicle code, no ghidra function | unidentified | unverified |
| mov al,0 instead of vtable+0x24 call | 0x4bc6c1 | FUN_004bc600 | unidentified | unverified |
| mov al,1 | 0x44ac75 | FUN_0044aa50 | unidentified | unverified |
| ret at start | 0x5b47b0 | FUN_005b47b0 | unidentified | unverified |
| nop 19 bytes | 0x5e63a6 | CPed::RemoveWeaponWhenEnteringVehicle (0x5e6370) | Network/localplayer.cpp:1800 todo | missing |
| nop 12 bytes | 0x621aea | FUN_00621960 (player aim task) | unidentified | unverified |
| nop 11 bytes | 0x62d331 | task code, no ghidra function | unidentified | unverified |
| nop 27 bytes | 0x741fff | FUN_00741fdd (weapon fire code) | Network/localplayer.cpp:1998 todo (bullet sync) | missing |
| nop 5 bytes | 0x704e8a | FUN_007046e0 | unidentified | unverified |
| nop 5 bytes | 0x441482 | FUN_00441440 (load scene around a point) | Network/localplayer.cpp:1180 todo (RefreshRenderer) | missing |
| je/jne flip | 0x60d64e | FUN_0060d5b0 | unidentified | unverified |
| nop 11 bytes | 0x542485 | FUN_00542450 (destructor, vtable 0x863ba0) | unidentified | unverified |
| xor eax,eax thunk | 0x612710 | thunk_FUN_004018c3 (16 callers) | unidentified | unverified |
| nop 5 bytes | 0x613ba7 | FUN_00613a00 | unidentified | unverified |
| nop 6 bytes | 0x609a4e | FUN_006098f0 | unidentified | unverified |
| train jump stub (mov eax,0x6f8f89; jmp eax) | 0x6f8cf8 | CTrain code | Vehicles/train.cpp:861 todo | missing |
| pad null check | 0x540040 | FUN_00540040 (pad getter, mode 0x10a, disabled 0x10e) | Core/Pad.cpp | ok (pad never null) |
| nop 5 bytes | 0x56e5ad | FUN_0056e580 (CPlayerInfo::KillPlayer, last call) | Core/player.cpp | unverified |
| nop 5 bytes | 0x609cb4 | FUN_00609c89 (tail of ped function) | unidentified | unverified |
| nops 8, 19, 25 bytes | 0x60f289 0x60f29d 0x60f2c4 | ped code, no ghidra function | unidentified | unverified |
| nop 5 bytes | 0x6b18f1 | FUN_006b1880 (CAutomobile::ProcessControl) | Vehicles/Automobile.cpp | unverified |
| nop 5 bytes | 0x6b9298 | FUN_006b9250 (CAutomobile::PreRender) | Vehicles/Automobile.cpp | unverified |
| nop 5 bytes | 0x6f1793 0x6f86b6 | vehicle code, no ghidra function | unidentified | unverified |
| jmp short | 0x47c477 | script opcode area | no scm | n.a. |
| jmp short | 0x53a984 | FUN_0053a570 | unidentified | unverified |
| nop 6 bytes | 0x63adc8 | FUN_0063ad77 (task ctor registering an entity reference) | unidentified | unverified |
| nop 5 bytes | 0x593d7c | FUN_00593bf0 (ped creation, ped type 2/3 call) | unidentified | unverified |
| xor eax,eax | 0x5e1e70 | FUN_005e1b10 (CPed::UpdatePosition) | Peds/Ped.cpp | unverified |
| ret block 0x77 bytes | 0x6a8500 | no ghidra function | unidentified | unverified |
| mouse never exclusive (sbb -> xor, always 6) | 0x7469af 0x7469ff | FUN_007469a0 (DirectInput mouse SetCooperativeLevel) | win/osw.cpp:2257 | ok |
| time step operand -> constant 2.0f | 0x61e0c2 | FUN_0061e0c0 (CTaskSimpleUseGun::ControlGunMove, step 0.07 * time step) | Task/TaskAttack.cpp ControlGunMove | fixed |
| distance 100.0 -> 10000.0 | 0x454cc9 | FUN_00454c70 (car generator player distance check) | no car generators | n.a. |
| nop 5 bytes | 0x5952a6 | FUN_00595290 | unidentified | unverified |
| nop 6 bytes each | 0x6884c4 0x688200 | FUN_006883d7 / FUN_00687f30 (CTaskSimpleDuck area) | Task/TaskSecondary.cpp | unverified |
| nop 15 + 175 bytes | 0x570535 0x570546 | FUN_0056f8d0 (CPlayerInfo::Process death/arrest handling) | Core/player.cpp, Control/gamelogic.cpp | unverified |
| nop 17 bytes | 0x5e7847 | ped code, no ghidra function | unidentified | unverified |
| jump table entries -> 0x6d17d5 | 0x6d1874 | switch table | unidentified | unverified |
| nop 9 bytes x3 | 0x64db49 0x64bc9f 0x64b872 | FUN_0064b950 / FUN_0064b5d8 (task code) | unidentified | unverified |
| early ret of a 7 arg function | 0x5e7d62 | FUN_005e7cc2 (CPed::AttachPedToEntity tail) | unidentified | unverified |
| operand 0xffffffff | 0x6348f6 0x634de2 | FUN_006348f0 (ped anim 0x14a) | unidentified | unverified |
| byte 3 x15 | 0x71a223 .. 0x71a5d5 | FUN_0071a220 | unidentified | unverified |
| bullet bounds 3000 -> 20000 | 0x7361b2 0x7361cb 0x7361e0 0x7361f5 | FUN_007360d0 (CBulletInfo::Update) | Weapons/BulletInfo.cpp:78 | ok |
| nop 5 bytes | 0x524582 | FUN_00522d4c | unidentified | unverified |
| byte 1 | 0x712025 | FUN_00711ef0 | unidentified | unverified |
| nop 10 bytes | 0x4c3a5b | FUN_004c3876 | unidentified | unverified |
| hospital restart store nop | 0x460773 | FUN_00460730 (CRestart::AddHospitalRestartPoint) | Control/restart.cpp:25 | ok |
| opcode table entries | 0x47bf54 0x47bf88 | script opcode switch | no scm | n.a. |
| vehicle damage filter jmp | 0x6d7c90 | thunk to InflictDamage (5 callers) | Vehicles/Vehicle.cpp:1416 NetHook_BlockVehicleDamage | ok |
| shot hooks (8 call sites) | 0x742495 0x7424ec 0x742548 0x740721 0x740b69 0x736247 0x7424cb 0x73ac4b | CWeapon fire / CBulletInfo callers of CWorld::ProcessLineOfSight | Network/localplayer.cpp:1998 todo | missing |
| manual vehicle control nops | 0x6e1ba0 .. 0x6e1dbc | FUN_006e1a60 (vehicle pad to control inputs) | Core/World.cpp:1501 ProcessEntityControl | ok |
| UnFuck only, no write | 0x858b90 0x859520 0xc17044 0x541df5 | | | n.a. |

## Summary

- fixed: 1 (ControlGunMove used the frame time step, sa-mp pins it to 2.0).
- ok: pool limits, vehicle structure pool, col slots, model info capacities, bullet bounds, DeleteRwObjectsAfterDeath, SetHelpMessage, wanted display, mouse exclusivity, hospital restart, vehicle damage, manual vehicle control, sun/moon call removal.
- missing (todo pragma already in source): RemoveWeaponWhenEnteringVehicle, bullet and shot hooks, train movement, RefreshRenderer.
- n.a.: car generators, replay, plants, GenerateRandomCars, car generator distance, scm opcode tables, array relocations.
- unverified: about 45 sites inside ped, vehicle and task functions that ghidra shows without names; identifying them needs per-call decompilation.
