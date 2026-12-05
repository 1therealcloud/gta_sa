# source/Network todos

| todo | status | why |
|---|---|---|
| gui.cpp hud set every frame (scoreboard, F5, F10, drunk > 5000, chat mode) | done | GuiEnableHud mirrors CGame::EnableHUD |
| textdrawselection hud hidden while selecting | done | same hud switch as sa-mp |
| vehiclepool train driver ped not deleted | done | driver removed via CPopulation::RemovePed |
| netgame map click needs byte 0xba8298 clear | done | raw read of the same byte as sa-mp |
| netgame EnableClock hud clock | done already | no longer present on master |
| localplayer train traffic opcode 06d7 | skipped | owned by the parallel localplayer audit |
| audiostream StartRadio(-1) each frame | skipped | would index station -1 in our radio manager |
| cmdprocs logurls | skipped | needs dl custom model rpcs |
| gui.cpp F8 screenshot | skipped | screenshots out of scope |
| netrpc client check hashing own module | skipped | no samp.dll image exists |
| netrpc dl custom model rpcs | skipped | needs dl/custom models |
| objectpool Move surfing and z turn speed | skipped | needs engine surfing internals, not small |
| objectpool model 0 blanktex | skipped | texture not shipped |
| labelpool sa-mp label draw rewrite | skipped | larger rework, left as is |
| scriptrpc drunk vehicle handling | skipped | needs CPlayerPedData steering, not mapped |
| scriptrpc police scanner | skipped | audio entity not reconstructed |
| scriptrpc custom model virtual world | skipped | needs custom models |
