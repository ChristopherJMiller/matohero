# Roadmap

**End goal:** build the game from source for other platforms, starting with Linux via clang.

The path: a matching decompilation against the shipped PC exe (MSVC 7.1 SP1), testable
in-game early through a hook DLL, then a second compiler (clang on Windows, Chris's choice of
2026-12-23: one compiler for Windows and Linux, MSVC-style `__asm { }` accepted, LLVM shared with
the Rust plugin SDK; docs/clang.md), then a portable platform layer for Linux.

## Milestones

| | Milestone | Done when |
|---|---|---|
| M0 | Toolchain and harness | build + reccmp loop works ✅ |
| M1 | Groundwork | PS2 symbols mapped onto the PC exe, names in Ghidra, CRT excluded from scoring, progress page, hook DLL running decompiled code in-game |
| M2 | Nu2 engine core | `nu2api` modules (nucore, numath, nufile, …) matched |
| M3 | Game code | game-side objects matched (charsys, gui, gamelib, …) |
| M4 | Standalone exe | the recompiled exe runs the game without the original |
| M5 | Second compiler | same source builds with clang (clang-cl, i686-pc-windows-msvc, CMake + Ninja; docs/clang.md) for Windows and runs |
| M6 | Linux | platform layer (D3D9, DirectInput, DirectSound, Bink, Win32) replaced; clang build runs natively (plan: [linux.md](linux.md), 2026-12-23, decisions pending) |

After M4: plugins and a Rust plugin SDK, designed in [plugins.md](plugins.md) (2026-12-23, decisions pending).

## Working rules (each loop iteration)

1. Read this file and `docs/progress.md`; take the first unchecked task in the queue
   (or the next file in the current milestone). Keep it to one focused unit of work.
2. Build and compare before committing: `tools/build.py && tools/reccmp reccmp --target BIONICLE
   --json build/report.json`, then `tools/regress.py <previous report> build/report.json`.
   Nothing that matched 100% may regress, and no other function may drop either.
   After reverting a source experiment, rebuild before comparing or generating progress
   (a stale `build/` once showed 5 phantom regressions). The same goes after
   `tools/hook.py`: `tools/progress.py` run right after a hook build counted 7 fewer
   matches.
   The hook test is the gameplay smoke test in `docs/running.md`. The level must render
   (the screenshot at 120 s scores about 0.2, not about 0). A unit's new functions should
   show calls in `run/game/bhhook-trace.txt` where they're reachable by then.
3. Commit with a descriptive message and push `main` to origin as you go (Chris, 2026-11-29).
   Never force-push or rewrite pushed history; push only `main`, not worker branches. On the
   devbox VM (since 2026-12-15) commits are GPG-signed: if signing fails, ask Chris to run
   `gpg-unlock`; never bypass it.
4. Update the queue below (check off, add follow-ups), run `tools/progress.py` to
   refresh `docs/progress.md`, and update docs for anything learned.
5. If blocked on something only Chris can provide or decide, add it to **Needs from
   Chris** and move on to another task.
6. Ask before: large downloads, deleting anything outside `build/`/scratch, license
   changes, publishing anything.
7. **Delegation (since 2026-11-18).** A Sonnet worker subagent does the first pass on a
   unit. Its brief gives the addresses, PS2 names and types, sources (saga,
   crashwoc-decomp-ps2) and `docs/matching.md`, plus a fixed budget for near-misses. It
   builds and compares but doesn't run the game or edit docs or the roadmap. Claude
   reviews the diff, then takes over near-misses that come down to register allocation or
   judgment calls, and runs the hook test, the commit on `main` and docs. Workers run in
   parallel, each in its own workspace (`tools/workspace.py create`) and committing only
   on its own `worker/<name>` branch; Claude merges them through staging
   (`tools/workspace.py merge`, which checks duplicates, build and regressions). See
   [parallel.md](parallel.md) for what workers may do, the stub convention (new stubs in
   `src/stubs/<address>.c`) and limits (6–8 workers on this machine). The rnc pilot got the
   plain function exact but used its own local names and a `volatile` workaround. Briefs
   now require PS2 locals and rule out constructs that aren't in the original.
   Review each hand-back's whole file list (`git diff --stat staging HEAD`), not only the
   source diff: a worker once force-added `build/scratch/notes.md` (build/ is ignored), it was
   merged and pushed with `RenderCapsule`, and every workspace made from it failed to create
   (2026-12-05).

## Queue

**Long-haul round (2026-12-03/04).** One worker per function for about 2 hours. Results:
- Counted: `GameSystem::Process` (77.3% to 98.6%, reccmp effective).
- Exact: `edppDrawCursor` and `edpartDrawCursor`, the last two large stubs (10 KB). Each was
  done in under 45 minutes from the disassembly and the PS2 locals; brief in
  `build/scratch/briefs/newfn.md`.
- Raised:
  - `FPSPlayer::ProcessMove` 86.4% to 86.9%;
  - `WeaponManager::ProcessBullets` 59.4% to 63.5%;
  - `Profile::CalcGameCompletion` 55.7% to 79.4%;
  - `AIMoveToDestination` 86.9% to 91.2%, `CollideWithContextMovement` 97.9% to 99.7%,
    `FPSPlayer::ProcessDeath` 78.7% to 79.4%;
  - `WeaponManager::FireBullet` 58.8% to 66.8%, frame matched, with a logic fix (the Erratic
    block's no-target Z axis is `-RayDir`);
  - `TargetManager::FindBestTarget` 58.3% to 70.6%, frame matched, with a logic fix (the
    indirect-look cut is `Look2DY <= 0`). Both notes: `build/scratch/notes.{FireBullet,FindBestTarget}.md`.
- Structural passes in the 50-80% band yield more than near-miss passes, +6 to +32 points each:
  - `DrawDebugDraw` 67.5% to 99.9%, counted by offsetmatch (6.4 KB). A worker's marker global
    at the original's padding was dropped: offsetmatch counts the loop bound one past `Lines`.
  - `FPSPlayer::Initialise` 75.8% to 88.0% (the start-position ladder's default arm last, so
    the copy sites stop cross-jumping);
  - `TerrainCharacter::Move` 47.6% to 56.7% (pointer locals, block-scoped temporaries);
  - `LoadingScreenLoop_New` 82.1% to 84.6%, with a logic fix: the pending lego count per frame
    is `FRAMETIME * LegoSpeed`;
  - `Profile::CalcGamePendingCompletion` 76.5% to 82.8%. Its Piraka loop is kept rolled, which
    is not the original's shape, with a source note on when to switch;
  - `WeaponManager::ProcessBullets` pass 2: 63.5% to 63.6%. The slot order is the blocker;
    `build/scratch/WeaponManager.ProcessBullets.negz2.cpp` has the original's frame.
  Notes for each are in `build/scratch/notes.*.md`.
- dfequiv gained MSVC jump tables, SSE 16-byte moves and known call-argument windows
  (`worker/tool-dfx`).
  - A Fable audit found the jump tables, SSE and the `rep stos` change sound. It found one
    lost observation behind the narrower windows, which is fixed.
  - The narrower windows lost `xCreaturePerm`, so `check()` now falls back to the 64-byte
    windows. Each mode is sound on its own.
  - Over all 1245 partial functions: none lost, 9 proven gained, 6 of them `same_code`
    (`FaceInfo::Process`, `NuTexAnimEnvProc`, `Creature::BrutakaProcess`,
    `GUI_DrawSilverCanChris`, `rtlCalcLights`, `RefreshUI`). All six were hand-checked. Three
    were already counted (`BrutakaProcess` and `rtlCalcLights` as reccmp effective matches,
    `GUI_DrawSilverCanChris` by offsetmatch), so the count rose by three: 6017 to 6020
    functions, 61.49% to 61.70% of bytes, with the long-haul gains.
  - The audit's synthetic false-PROVEN cases (`build/scratch/dfequiv-audit-synth.py`) should
    become a selftest.
  - Not modelled: the rest of the inlined `VuVec::Magnitude` SSE sequence (`mulps`, `shufps`,
    `addss`, `movhlps`, `sqrtss`, `movss`). It is all 10 of the "SSE" stops.
- Round 2 (2026-12-04), larger and lower-scoring functions, one Sonnet worker each:
  - counted: `EffectsEdDrawTimeline` (79.4% to 99.86%) and `ANI_SimpleAni3PlayerV4Joint`
    (53.7% to 98.9%);
  - raised by 15 to 54 points: `edgraCalculatePage` 68.6% to 98.7% (logic fix: the
    scatter-height constants), `Action_RoodakaMove` 82.9% to 96.7%, `GUI_DrawRadar` 38.6% to
    92.2%, `FindBestSplineKVal` 59.5% to 92.0%, `HitTargetElectric` 59.2% to 91.5%,
    `charbaseSetAnim` 42.7% to 87.7%, `MapRoomStuff::Process` 69.3% to 85.4%,
    `IntersectBoxBox` 60.8% to 76.7%, `FindAbilityTrigger` 57.9% to 74.7%;
  - raised by 3 to 19 points: `cropToCircle2` 58.3% to 71.3%, `HitTarget` 53.4% to 67.2%,
    `UpdatePartEmits` 68.4% to 79.0%, `AISysCharacterTestPathCnx` 61.5% to 64.8%,
    `SplineEditor::Process` 30.5% to 49.2% (logic fixes: after a terrain snap only the cursor
    gets the spline height, and the probe keeps `pos.w`).
  - Smoke: 18/18 twice with the new ones hooked; `charbaseSetAnim` 140324 calls, `HitTarget`
    3097.
  - Notes: `build/scratch/notes.<function>.md`.
- **Float association is behaviour (2026-12-04).** MSVC regroups an unparenthesised float
  chain, and a different grouping can round differently. A long-haul pass's permute moves
  re-bracketed two of `IntersectBoxBox`'s sums (kept at the original's grouping, 76.7% instead
  of 78.1%). An `fgroup` audit of this round's 31 functions found one older case:
  `CalcGamePendingCompletion`'s `(float)P * 0.2f + 1.2f + GameCompletion`, which our build
  computed as `(P*0.2 + GC) + 1.2`. Parenthesised as C's order, it now matches (four sums
  DIFFERENT to SAME, 82.8% to 83.0%). The worker brief now requires fgroup on the final state,
  including the unpaired sums' shapes.
  - **Next: a behaviour-fidelity sweep,** `fgroup --all` over every uncounted float function,
    listing DIFFERENT sums whose original grouping is C's left-to-right order of our source
    (fixable with parentheses, as above). Check each against the score and the other sums;
    keep only fixes that leave no sum going SAME to DIFFERENT.
- Round 2, second half: `KdTerrain::SqrDistanceFromPoint` 36.7% to exact (logic fix: each terrain
  quad's second triangle is (ci, di, bi)), `CapsuleGeom::RayCast` 42.6% to 98.0%, `rtlGetFogSet`
  39.9% to 98.2%, `NuDatFileLoadBuffer` 35.2% to 66.0%, `NuPCShaderLookup` 23.3% to 61.3%. The
  lowest-scoring untried functions gave the most: two logic fixes and three functions past 98% in
  under 2 hours each.
- **Tail-merge bisimulation (`dfequiv` product graph), merged 2026-12-04.** The Fable audit said
  merge as is: 104 synthetic pairs; 34000 oracle-fuzzed pairs, with none of the 11617 that behave
  differently PROVEN; mutation fuzz of the gains; selftests and scans reproduced. 25 functions
  gained, none lost. Counting, decided strictly (the audit's fallback): `same_code` as before, plus
  `same_code_layout`, the same whole-function code up to block layout and branch sense, on its own
  line of the progress page. Merged or duplicated tails (`AIScriptOpenFile`,
  `eduicbProcessGreyPick`, `AISysGetPathPos`, and `Action_RequestAnim`'s shared jcc) change the
  code size, so they stay in the "equivalent" line.
  - Follow-ups: the proof's verdicts depend on scan order (hash-cons ids order the learning
    pass's terms), so `Profile::IsPirakaPending` can flip; only ever towards UNPROVEN. Make the
    learning order canonical. The audit's harness (`build/scratch/audit-bisim/`: synthetic cases,
    oracle fuzzers) and the earlier one should become selftests.
- Round 3: `GetManifoldTriangleEllipse` 47.8% to exact; `CollideAbilityTrigger` 62.8% to 95.5% and
  `GlobalCharacterRender` 61.8% to 95.6% (both reccmp effective; the latter stops reading a float
  past each position, the former sends a NaN distance where the original does); `ProcessFaceOn3D`
  56.1% to 84.3%, `FindAbilityTrigger` 74.7% to 79.5%, `edrtlDrawLight` 38.9% to 71.4%,
  `GenBezierPoints` 37.6% to 46.4%, `ClipPolyToPlanes` 30.8% to 38.9%.
- **Float-association sweep, merged.** fgroup over the 1024 uncounted functions: 774 paired sums,
  189 DIFFERENT in 51 functions; 16 functions fixed (the matrix products, GScnCalcBounds, which made
  `ReEvalLevelOfDetail` and `ReadObjSet` exact, the joints, the GJK and triangle support code). The
  review caught two errors: a "fix" judged by masked shape that changed nothing
  (`GenSplineAlreadyClosed`, now the original's `(z*z + x*x) + y*y` at a 3-point cost, allowed
  through `BH_ALLOW_DROP`) and a sum parenthesised into C's order that had matched before
  (`HingeJoint`'s `R1.z`).
  - Leads left (build/scratch/fgsweep/triage.md): `FindNearestRTL` and `rtlApplySetScaleLoop`
    (rtl.c), `ConvexMesh::GetMinMax` and `SupportPoint`, `OriginInTetrahedron`,
    `BoxGeom::UpdateMinMax`, `RigidMass::IntegrateVelocity`, `NuCameraClipTestExtentsAxisAligned`,
    `Camera::CalcPlayerCamera`, `FullReflect`, `NuRndrSetSpecularLight`,
    `NuVecMtxTransformArrayPC`, `GetManifoldBoxBox`, `DynoScene::SolveConstraints`, and the
    call sites of the inline `Dot`.
- Round 4: `AIPathCnxControlSysUpdate` 46.2% to exact (all block layout) and `CalculateIntersection`
  46.7% to exact; `CalculateRightIntersection` 51.1% to 89.7%, `CShopRoom::Render` 27.5% to 56.8%,
  `Action_SetHealth` 47.4% to 52.0% (register allocation left). None changed behaviour.
- **Float sweep 2, merged** (fgroup v2: every sum of the function judged, 169 DIFFERENT in 52
  functions): support.cpp and terrchar.cpp (23 of 24 sums), engine and game (18 of 21 functions),
  DynoSDK (17 functions, 59 of 65 sums), rtl.c, and three NaN arms in `NuRndrSetSpecularLight`.
  All behaviour fixes; lower scores kept for the grouping in eight functions. Smoke 36 PASS with the
  spline and terrain functions hooked (`TerrainCharacter::Move` called 18,899 times).
  Left: `OriginInTetrahedron`, `SupportPoint`'s unrolled copies and `rtlGetFogSet` (the
  original's own copies differ), `DynoTri::SqrDistance`'s Q temporaries, `NuPartSetRepeatBox`,
  `GetManifoldCapsuleCapsule` (a probable fgroup slot-map error). Triage in
  `build/scratch/fgroup-v2/triage-*.md`.
- Round 5: `NuDisplayListDrawRenderScene` exact and `DisplayListPrintItems` 63.4% to 89.5% (the id
  test as `item->id - 1 == 0` gives the original's register convention); radarmap
  `drawSegment3D` 89.6% to 98.8%, `drawSegment` 94.3% to 98.4%, `BGLoadMapSegment` 98.2% to 99.4%;
  `AddPart` 92.0% to 92.2%. `tools/regparam.py --scan` down to 26 rows (alignment padding).
- **`tools/nanarm.py`, merged:** 60 compares in 24 uncounted functions send NaN to the other arm
  (0 in the exact functions). A sweep over 21 of them is running (`worker/nansweep`); the two
  in gameaiscript.cpp (`Action_StrafeAttack2`, `Action_MoveToLocator`) wait for its worker.
- Round 6: the NaN-arm sweep (21 functions; nanarm 54 DIFFERENT to 6, those 6 a pairing artifact
  of `Island::Sweep`'s exchanged registers), the last three gameaiscript.cpp NaN arms,
  `Action_StaticSniperAttack` exact with a logic fix (the vector to the opponent flattened in y, not
  w), `Action_SpinAround` 85.8% to 99.2%, `FaceResidentManager::LookAt` counted. Lower scores kept
  for the original's NaN arm: `BroadPhase::AABBCastColliders2D`, `VFX_UpdateSystems`,
  `ClosestPointsLineLine`, `FPSPlayer::ProcessContextMovement` (a layout search for the same jump
  sets is a lead).
- **Last-mile audit (Fable) of the 70 uncounted functions at 97% or more:** no behaviour
  difference; 7 were already counted, `LookAt` now is, 52 are scheduling or register walls
  (table in the merge's report; notes in `build/scratch/lastmile/`). Proposals:
  - five dfequiv rules (the /GS cookie idiom, blocks before an argument's address is taken,
    stores that can't reach an argument cell, sizes for functions Ghidra missed, commutative
    crosswise learning): **merged after a second Fable audit**, which broke two of them with
    crafted pairs (an imitated cookie idiom; a pre-argument state whose chain runs into the
    block taking `&arg`), fixed both and turned the probes into selftests. +10 counted (one of
    the 11 was already). Audit leads: verdicts depend on run order (`RadarMap::BGLoadMapSegment`,
    `NewStatusBoss3D::Render` proven in a full run only; completeness, not soundness); two equal
    address constants are accepted without `field_ok`; a stricter argument-store rule (no frame
    address taken at all) would keep only `InitShootableInit`; `--selftest`'s independence test
    calls every swap with a push dependent, so a correct PROVEN shows as CHECK;
  - offsetmatch: judge two differing fields of one instruction separately
    (`SceneManager::Initialise`); a static guard sharing its address with an array end
    (`BuildWaterTable`, a counting-rule judgement);
  - dfequiv: a pointer argument can't point into the callee's frame
    (`CollideWithContextMovement`, 2091 bytes; not small).
- Leads: `Island::Sweep`'s GeomA/GeomB store order (the original stores GeomA first);
  `DynoTri::SphereCast`'s unpaired capsule compares (0x5a2609); `RayCastCapsule`'s `Disc`
  (the original compares with a float constant: a float `Disc`?); `DynoScene::OldSphereCast`
  (the original advances one pointer in place).
- [x] **Smoke coverage as a real measure.** The trace counted only calls entering through the
  original's entry point, so hooking a hot caller hid its callees (1278 to 1252) and the boot
  step's level marker (it then pressed Return in the level until its timeout, 5.5 minutes per
  run, which also flooded `DownloadManager::BGPostRequest`). `hook.py --trace` now routes the
  DLL's own call sites, tail jumps and function pointers through the counters (a Fable worker;
  checked by a full re-decode). Main's smoke at 22:40 passed on its first run, 633 s, coverage
  2772 (every function of the earlier traces included); the minimum is re-based to 2700. The
  retry's run timeout now scales with its waits.
- **Batch passes over untried small functions, one file per worker:** gameaiscript.cpp (22):
  `Action_ProcessBoss` exact, three raised; GuiMaker.cpp (11): `FindWindow`,
  `CloseAllWindowsImmediately`, `RegisterPakFile` exact. Left: SetQuery (jump threading),
  `GUIWindow::Animate` (a faddp cross-jumped into a shared tail), the small actions' epilogue order.
  levelmgr.cpp (8): `RenderAbilityTrigger` and `FindCharDefAreas` exact; player.cpp and
  creature.cpp (11): `Creature::UpdateTargVel` exact. Lead: `FPSPlayer::FPSPlayer` and
  `~FPSPlayer` (93.6%, 67.5%) need Creature as a real member at 0x10 in player.h (the original's
  unwind states around the Creature constructor and destructor).
  edui.c, nurndr.c, nufile.c, debris.c, nuspecial.c (19): `NuFileEndBlkRead` exact; the rest
  allocation, a hoisted constant, register-passed static callees, ICF `NuMtxCopy`.
  gameai.cpp, gamesys.cpp, support.cpp, GuiGame.cpp, pickup.cpp (23): `GenSplineAlreadyClosed`,
  `AIPathCnxControllerSetOnRange`, `GameSystem::CanPause`, `cbEdTintCol` exact. 115 small
  functions in 71 files are still untried (2026-12-04).
  nu3d and nucore (26): `NuPCVertexSize`, `ShaderConditionPrecedence`,
  `ShaderRegisterComponents` exact; DynoSDK (22): `DynoScene::AddBody`,
  `CapsuleGeom::GetInertiaTensor`, `RenderBox`, `RenderSphere` exact, `AddAgent` and `AddJoint`
  raised. src/game remainder (20): `PlasmaMgr::IsPlasmaCutscene`, `Profile::IsPirakaPending`,
  `CutSceneManager::ScenePresent` exact. 9 batch passes so far (2026-12-04): 22 exact of 162
  tried (14%). gameapi and nu2api rest (33): `GUIWindowAddText`, `GUIWindowAddButton`,
  `GUIWindowAddList` exact, `WavReader::SeekTime` counted (reccmp effective). All ten passes:
  25 exact of 195 (13%); every small function had a pass. Lead: `EffectsManager::~EffectsManager` (0x42f240) is a scalar deleting
  destructor (`call 0x402980; mov eax,esi; ret 4`); its annotation looks wrong.
- Round 3, structural passes on larger 45-65% functions, one worker each (plan:
  `build/scratch/round3-plan.md`, notes in `build/scratch/r3/`), first four merged (2026-12-05):
  `charbaseUpdateInst` 53.4% to 80.5% (frame exact), `GUI_DrawTextTicker` 53.2% to 61.5% (three
  behaviour fixes: two NaN arms at 0x463c25 and 0x463cc7, and the lower-case fallback taking the
  unlowered wide letter at 0x4641bd), `ManageAICreatures` 63.3% to 69.4%,
  `SpineResidentManager::ProcessLink` 48.4% to 57.1%. None exact. The smoke run called
  `ManageAICreatures` and `charbaseUpdateInst`; `ProcessLink` and the ticker aren't on its route.
  Leads: `charbaseUpdateInst`'s slot order (`terr_sy`, `anm`, `terr_r`) and cae[1]'s ratescale in
  esi; the ticker's `timerD` before `barProgress` (the original's order, lower until the slot rule
  is known).
- Round 3, second set (2026-12-05): `BoxGeom::SupportFeature` 46.0% to 96.2%, counted (dfequiv
  proven; a dot-product grouping fix: `VuVec::Dot` compiles to the original's (y + z) + x),
  `EffectsEdProcessTimeline` 56.9% to 74.5% (frame matched), `VFX_UpdateSystems` 44.7% to 75.8% (a
  failsafe fix: the counter compared before its increment, 0x4d01d6), `Creature::NewDefaultMove`
  64.9% to 69.2% (a NaN fix at 0x40e33d), `SplineEditor::Process` 49.2% to 49.9%. Leads:
  `SplineEditor::Process`'s whole-struct `knot->cp[i] = cps[i]` copy once the frame (the PS2's
  `VuVec tpos`) is found (`build/scratch/r3/edspline.full.cpp`); `VFX_UpdateSystems`' four
  unreferenced dwords; DynoSDK functions written with the VuVec operators (SupportFeature's lesson).
- Round 3, third set (2026-12-05): `GetManifoldTriangleBox` 12.0% to 75.2% (fixes from the
  original: the min/max of three as its `<` and `>` compares, the edge test entering on NaN,
  `TriF.Normal` no longer written, sums in its groupings), `VFX_Render` 40.9% to 56.8% (the
  blend clamp sends NaN to 1.0 and each rotation lerp is rounded to float, as the original),
  `GetManifoldBoxBox` 34.8% to 50.3% (frame matched; the contact constructor expanded in place),
  `RenderCapsule` 18.4% to 35.6% (rewritten from the PS2's VuVec locals). Leads: BoxBox's quad
  block (178 bytes: the original rewrites UpF's slot before `QuadB[1]`), `VFX_Render`'s blend
  temps once its two low dwords are found, `RenderCapsule`'s Height copies (0x40 of frame).
- Round 3, fourth set (DynoSDK, 2026-12-05): **`Island::Sweep` 51.6% to effective** (`VU_MAGNITUDE`,
  the original's single-precision SSE, a behaviour fix; GeomA stored before GeomB; `qsort` at
  0x5b5db0 added to `src/library.h`), `ClipFeatures` 40.5% to 67.5% (plane offset grouping fix),
  `GjkSimplex::ComputeDeterminants` 47.0% to 55.4% (a DetCache grouping fix),
  `HingeJoint::AddConstraints` 52.3% to 54.25% (a row's grouping fix; the worker's LeverB.z change
  was a dead store, not taken). Leads: `ClipFeatures`' ebx/edi rotation, then its i/j plane walker
  (`build/scratch/r3/ClipFeatures.cc.v1.cpp` drops the `Contacts` constructor call as the original);
  `ComputeDeterminants`' double loop allocation (i in ebp, j in edx); `HingeJoint`'s W1/W2 slots
  shared with R2 (0x10 of frame).
  Smoke PASS (826 s, coverage 2767) with the five hooked, but none is called: the route steps the
  physics scene (`DynoScene::Evolve` 7,725 calls, 87 bodies added) without island sweeps, contacts or
  joints, so the DynoSDK contact code (these five, `BoxGeom::SupportFeature`,
  `GetManifoldTriangleBox`) is checked by reccmp, fgroup, nanarm and asm review only. A lead: a
  smoke route through physics debris or a breakable object would reach it.
- Round 3, fifth set (DynoSDK): **`DynoTri::SphereCast` 48.3% to effective** (a NaN plane distance
  returns false, as the original's `test ah,1` at 0x5a2364; it ran 391,499 times in the smoke),
  `GetManifoldCapsuleCapsule` 60.5% to 93.5% (PS2 locals, then permute), `KdTerrain::RayCast` 53.5% to
  77.7% (vertex pointers in the original's load order; 99,695 calls in the smoke),
  `ConvexMesh::SupportFeature` 36.9% to 58.2% (the inline `+=` translation), `AABBCastColliders2D`
  44.85% to 81.0% (the step direction as one compare: a NaN Delta decrements, as the original).
  Smoke PASS (621 s, coverage 2768). Leads: `RayCast`'s quad flag reloads (the original rereads the
  flag byte and word per corner), `ConvexMesh::SupportFeature`'s unrolled max-normal loop (mixed
  groupings from one source), `CapsuleCapsule`'s normalise through st(1).
- Round 3, sixth set (game code): `AISysCharacterTestPathCnx` 64.8% to 75.3% (a logic fix: the
  inside-node tail tests `cosd - r2` as the original at 0x4e22bd, ours `xzdist - r2`; review caught
  the worker's `p1` pointer used after `node1 = node2`), `TerrainCharacter::Move` 56.82% to 56.98%.
  Smoke PASS (651 s, coverage 2771): `AISysCharacterTestPathCnx` called 1,202,522 times,
  `AABBCastColliders2D` 80,580, `TerrainCharacter::Move` 10,437. No change kept:
  `TargetManager::FindBestTarget` (70.6%; ~20 points are slot placement by the slot-blind diff,
  `build/scratch/r3/blind.py`), `WeaponManager::ProcessBullets` (64.06%; `VuVec NegZ = -*Mz;` gives
  the original's 0x3d4 frame but scores 61% while `C` sits after `key`). Big functions (900+
  instructions) stall on slot layout; the round's gains came from 200-650 instruction functions at
  35-65%. Leads: `TerrainCharacter::Move`'s fourth scalar slot (notes, slot maps),
  `FindBestTarget`'s `Time`/`Time2` with `VU_MAGNITUDE` as a base.
- Round 3, seventh set: `RadarMap::cropToCircle2` 71.25% to 72.45% (an uninitialized-read fix:
  the top zero stores are `radar1.z` and `radar2.z` as the original at 0x594228; ours zeroed
  `seg1.z`, dead, and never `radar2.z`, which the intersection and scale read; left: slot order
  only), `PickupManager::Find` 67.4% to 81.2% (the halo identity matrix field by field, NuStrLen
  once, pointer-walk mask loops, a shared requirement tail). Smoke PASS (661 s, coverage 2768):
  `Find` called once (level load); `cropToCircle2` 0 times (the radar crop is off the smoke
  route). `ShaderCompilerBase::Configure` 61.1% to 87.1% (two read fixes: the VTF normal UV set
  is the byte at +0xae, ours read +0xa8; the specular UV set a byte at +0xaa, ours a short),
  `ClipPolyToPlanes` 38.9% to 62.9% (the hit arm's pointer bump and edge before the divide).
  Smoke PASS (626 s, coverage 2769): `Configure` called 82 times; `ClipPolyToPlanes` 0 (the
  contact builders are off the smoke route).
- Round 3, eighth set: `AIScriptProcess` 51.7% to 57.2% (a logic fix: the finished reference
  script's pop is an `if`, one per frame, as the original at 0x4d8c9d falling to 0x4d8ca7; ours
  looped, its jumps back read wrongly as the pop's), `LevelManager::FindShootable` 59.2% to 80.0%
  (the PS2's `Counts[3][2]` zeroed by the PS2's loop, which keeps the original's two dead stores;
  the worker's unused address-of pointer gave the same code and was replaced),
  `CutSceneManager::LoadCutScenes` 44.4% to 56.1% (frame exact; array members tested in the
  name-compare condition as the original's `lea; test`). Smoke PASS (797 s, coverage 2770):
  `AIScriptProcess` called 20,598 times, `LoadCutScenes` 3, `FindShootable` 1.
- Round 3, ninth set: `LevelManager::ProcessShootable` 65.4% to 87.1% (the PS2's block shape: a
  `grow` flag, the growth block first; read from the PS2 disassembly), `NuShaderObjectKeyGenerate3`
  33.2% to 50.6% (stage-0 bit tests as int inlines narrowed with `(char)`),
  `TerrainCharacter::ProcessBegin` 63.6% to 66.7% (Dir before Start). Lead, not merged:
  `Crc16`/`Crc16Reverse` are their own compiland by address (after shaderSemantics', before
  shader_dictionary's); moving them makes KeyGenerate3 reread `*key` after the call as the
  original, but raw falls 50.58% to 50.14% until its tail is solved
  (`build/scratch/r3/crc16-move.patch`). Smoke PASS (724 s, coverage 2771): `ProcessBegin` called
  15,384 times, `ProcessShootable` 7,867, `KeyGenerate3` 1,335.
- `Action_GoToLocator` 62.9% to 84.9% (member addresses spelled out where the original keeps
  them only as temporaries; `if (n != 0) for`; the wait time as an if/else).
- The 95% game batch: `AddDynamicSplineCreature` and `CreateCheckpointMenu` exact (a cross product
  through a temporary; a global cleared before the memset), `SplashDamage` 99.4%, `xEndCreature`
  99.2%; nine unchanged. Smoke PASS with these and `Action_GoToLocator` hooked (631 s, coverage
  2769): `xEndCreature` called 64 times; the other four are off the smoke route.
- The engine 95% batch: none of 11 moved (scheduling, register choice, slots; notes.batch95b.md).
- Retry b: `RayCastCapsule` exact (`(float)Disc < 0.0f` gives the original's `fcom dword`).
- Retry a: `Action_SetAttackStatus` exact with a logic fix (the original's `jne` from `cmp nparams,1`
  lands on a shared `test eax,eax`, so no parameters means attacking on; ours had it off),
  `TriggerShootable` exact. 6085/6819 (89.24%), 63.97% of bytes. Smoke PASS (618 s, coverage
  2768): `RayCastCapsule` called 119,705 times; the three action and shootable functions are off
  the route.
- Retry c: `TerrainCharacter::SetRadius` effective (`Body` read into a local ahead of the float
  work), `ProcessLocatorLOS` 96.0% to 98.0%. Batch e: none of 20 moved; three are proven but in
  other instruction forms. Retry d: `eduicbRenderTextPick` 99.71% (`iw = w; if (iw <= h * 10)`;
  counted through offsetmatch: one past the textrow array). Batch 80: `CompoundGeom::Clone` 90.9%.
  Smoke PASS with these hooked (627 s, coverage 2772): `SetRadius` called 16,961 times, the two LOS
  functions 8,663; `Clone` and the editor callback are off the route. 6087/6819 (89.27%), 64.06% of
  bytes. Batch f: `PlayMusic` 95.8%, nothing counted.
- Strategy audit (Fable, read-only; scan in build/scratch/r3/audit/): stop generic retry batches
  (round 3 counted 7 of 117; the last three 0 of 49; about 60% of blockers are scheduling, register,
  slot or zero-register classes with no source lever). Next, ranked: (1) dfequiv coverage: SSE
  (`VU_MAGNITUDE` inlines, 55 functions, 71 KB) and `fs:` SEH operands (24, 20.5 KB), a Sonnet
  implementation under mutation tests, then a Fable audit before it counts; 120 uncounted functions
  already have the original's instruction multiset. (2) The epilogue study, extended to arms laid out
  after `ret`. (3) An integer-form study (11 proven functions: unfolded loads, `test byte`, `inc mem`,
  `lea` against `inc`/`add`). (4) Long single-function passes on big near-misses for bytes
  (`AISysGetPathPos` 5271 B proven, `CollideWithContextMovement` 2091 B, `PCRndrDrawItemSkin`,
  `GameSystem::InterpretPad`, `AIMoveToDestination`). Also a first-pass batch on the ~45 untried
  functions at 60%+. Fixed: progress.py listed same-code proofs again as "other instruction forms".
- The GAMEACT epilogue study: `Action_SetPushable`, `SetUndead`, `SetMovementMode` exact (each
  condition its own nested `if`, each block ending in `return 1`, `if (!init) return 1;` innermost);
  the follow-up on 13 more moved only `SetCreatureState` (98.8%): out-of-line arms after `ret` did
  not respond to any condition or arm form. The integer-form study: `Creature::IsInvulnerable`
  (`return cond ? 1 : 0;` keeps `mov r,[m]; test r,imm`) and `KdTerrain::GetQuadsInAABB` exact.
  `AISysGetPathPos`: no change (the shared tail is compiler cross-jumping of three arms with
  different radii, not one source test). Smoke PASS (629 s, coverage 2771): `PlayMusic` called 4
  times, the other five off the route. 6093/6819 (89.35%), 64.17% of bytes.
- `VuMtxRotateZ` exact by parentheses alone (`(m20 * sinx) + m->_21 * cosx`: in a function whose
  float locals spill, the parentheses also move the stack slots); debris.c's static copy written
  the same, so the four Debris callers count through offsetmatch's folded-callee rule. Smoke PASS
  (630 s, coverage 2771; `DebrisOrientation`, `DebrisEmitterOrientation` called 687 times).
  6097/6819 (89.41%), 64.19% of bytes.
- `CreatureData::AppDataAlloc` exact (the PS2's `memset(appdata, 0, 8)` after the bump). A scan
  of the PS2's 868 `jal memset` sites against 822 uncounted functions: `charvfxFixup` and
  `charsfxFixup` exact (`memset(it, 0, sizeof(it))`); 14 leads left in files busy at the time
  (build/scratch/r3/notes.memset.md). The big near-misses: no change (notes.bignear.md).
- The folded-callee scan (810 uncounted functions through offsetmatch's check with call pairs
  forced equal): 11 blocked by call pairs alone, 10 of them CRT callers; the one source pair
  (`VuMtxSetRotY`, the original keeps w self-copies MSVC deletes) not merged (notes.fold.md).
- CRT markers: about 130 LIBRARY/GLOBAL markers in `src/library.h` (each a whole-extent instruction
  match against our linked copy, named as the PDB names our side): `sprintf`, `vsprintf`, `srand`,
  `rand`, `exit`, `_exit`, `sscanf`, `fopen`, `_except_handler3`, `strchr` and about 85 library
  routines exact (exact 5664 to 5758). The old `strrchr` marker sat on the CRT's `strchr`: BUG FIX,
  `LoadLevel` cuts the sky dome path at the first slash as the original (ours cut at the last).
  `___from_strstr_to_strchr` left unmarked (it split `strchr`'s entry, a regression the merge gate
  refuses), so `strstr` stays 98.5%. Smoke PASS (627 s, coverage 2775; `LoadLevel`,
  `AppDataAlloc` 109 calls). 6102/6819 (89.49%), 64.22% of bytes.
- The x87 parentheses batch: `Condition_MovingBeyondOpponent`, `FindBestSplineKVal3d` exact;
  `OriginInTetrahedron` 98.4% (LOGIC FIX: six dot products grouped as the original);
  `eduicbProcessTexturePick` 99.6%; eight unchanged (notes.parens.md).
- The memset leads' second pass: none of the 14 is a lead (inlined helpers' memsets, already in
  our source, or initialisers the x86 writes the same; notes.memset2.md). Smoke of the
  parentheses merges PASS (651 s, coverage 2774). 6106/6819 (89.54%), 64.39% of bytes.
- A fresh float-grouping sweep (838 uncounted functions): 1725 sums SAME, 27 DIFFERENT, 252
  UNKNOWN; `NuPartSetRepeatBox` ROUNDING FIX (MSVC re-associated `m * c.x * size.x`; float locals
  keep the written grouping), the rest unrolled copies or tool artefacts (notes.fgsweep.md).
- Wrong-data scans (operand, field-displacement, substitution, width scans; 108 leads, about 80
  checked): two BUG FIXES, wrong-field stores: `Action_CreateCreatures` set the spawn locator in
  `ai.respawn_locator` (the original: `ai.locator`), `VFX_Process` a cutscene key's rate in the
  instance's `gframe` (notes.fields.md).
- NaN-arm sweep (838 functions): 2181 compares SAME; NaN FIXES in `SmartTextEx` and
  `DebrisProcessControlChunks`; `eduicbProcessGradPick`'s lowers its score (Needs from Chris).
- Unpaired float sums (199 in seven functions, 190 SAME): ROUNDING FIXES in `MeshGeom::GetMinMax`
  (26% to 32%) and `TerrainCharacter::Move`; two more lower their scores (Needs from Chris).
- Smoke of the field, NaN and rounding fixes PASS (627 s, coverage 2777; `VFX_Process` 8056 calls,
  `DebrisProcessControlChunks` 21516, `SmartTextEx` 710). 6106/6819 (89.54%), 64.39% of bytes.
- Call-set triage (42 functions calling a different set of functions): no behaviour bug (tail
  merges, inlining, linker folds, /GS and conversion forms, one tool artefact); `UpdateAiJump` and
  `LoadCutScenes` raised by one shared call after choosing the argument (notes.calls.md). Smoke
  PASS (631 s, coverage 2778; `MeshGeom::GetMinMax` 417223 calls, `TerrainCharacter::Move` 17038).
- The dfequiv SSE/fs: extension (24 newly proven, 22 same code): a Fable audit found no false PROVEN
  among them and asked for three fixes first (SSE add/mul not commutative: with two NaNs SSE returns
  the first operand's; no xmm read after a call without a write; `fs:[0]` only), plus hardening.
  Side finding: 0x599a90 `DynoScene::CreateBox`, 0x599bd0 `CreateSphere`, 0x4b18d0
  `WeaponManager::WeaponManager`, 0x58da60 `ShaderManagerHLSLPc::ShaderManagerHLSLPc`, counted exact
  by reccmp, have unwind funclets that differ from the original's (reccmp does not compare them).
- Unwind funclets made the original's in nine reccmp-exact functions (WeaponManager::WeaponManager,
  ShaderManagerHLSLPc::ShaderManagerHLSLPc, CreateBox/CreateSphere/CreateEllipseY, Agent::UpdateManifold,
  Platform::Platform, CreatureManager::NewCreature): the delete each new-expression pairs with (notes.ehfun.md).
  Follow-up: other Dyno functions still using `new (0) T` (not 100%, funclets unchecked).
- Function-local statics: reccmp e91a51bf pairs them only for global C functions (23 of 55);
  tools/reccmp_fixes.py pairs all 54 annotated ones exactly (each verified: the same users on both sides),
  installed by tools/reccmp and every Compare builder. ApplyFog exact, GetPointOfInterest 80.41%.
  Smoke of both PASS (653 s, coverage 2778).
- dfequiv SSE/fs:/EH merged after the audit's fixes (284 -> 308 non-exact proven, none lost). Counted
  6106 -> 6111, 64.39% -> 64.75% of bytes: `WaterArc::Process` (4163 B, with the static pairing fix),
  `ToyResidentManager::HoldWeaponTwoHands`, `DynoScene::DynoScene`, `SphereGeom::Clone`,
  `CompoundGeom::Clone`; the other 17 same-code proofs were already counted. Smoke PASS (648 s, 2776).
- Prover refusal triage (40 largest uncounted 90%+): one real order bug fixed
  (`PuzzleSegmentInProgress`: the flag cleared before `PlaySfxById`), the rest form
  (notes.refuse.md). `AISysGetPathPos` (5.3 KB) proven equivalent, not same code: the inlined
  interpolation's load order and a duplicated loop-condition block.
- The merged prover over every reccmp-exact function: 3278 of 3858 proven; no unwind-code difference
  left after the nine fixed. The refusals are form or prover limits (a pooled empty-string tail in 22,
  slot order, ICF folds, STL try blocks): notes.exactscan.md, with two prover follow-ups.
- Structural passes (notes.struct4.md): `DynoScene::SolveConstraints` 75.26% -> 76.98% with two
  rounding fixes (Body1 RelVel and InertiaMul's x summed as the original), `GetManifoldTriangleBox`
  75.24% -> 75.64%; `FPSPlayer::Terrain` and `NuPartDrawBatch` unchanged. Known rounding difference left:
  `NuPartDrawBatch` pos.y, where MSVC factors `dt` out of `gs*dt*dt*g + my*dt` in every source form found
  (named locals are spilled and the sum regrouped).
- The five functions whose source uses `new (0)` have unwind funclets that differ (SceneManager::Initialise,
  CreateShape, LoadFromDynoBlock2, RigidHelper::CreateObject; ClipFeatures has an extra guarded static).
- Four of them fixed (plain `new T` through the DYNO_EARLY_NEW opt-in; each funclet's delete frees to the
  original's Memory_Pools slot, all 11 pairs checked). ClipFeatures stays open: the PS2 declares
  `static VuVec Contacts[50]` like `Planes[20]`, yet the original constructs only Planes with an unwind
  state; a worker's made-up single-object type was dropped. Smoke PASS (638 s, coverage 2780).
- Structural passes on 14 unstudied functions (notes.struct5.md, notes.struct6.md in build/scratch/r3):
  `GUI_StatusMaskIcon` 75.0% to 99.0%, counted (reccmp effective; the original's five ifs for a hand-unrolled
  loop): 6111 to 6112 functions, 64.81% of bytes. `GenDebIndexSpheroid` 82.9% to 99.2%; eight more raised 3 to
  21 points. Four logic fixes:
  - `CollideTerrSegmentCache` stored the int 2 into the float debug timer (the original stores 2.0f);
  - `Action_JumpAttack`'s debug position is copied as three words (ours went through the FPU);
  - `RenderEllipse`'s latitude-ring line uses `s0`/`h0` (an earlier pass's `s1`/`y1` was wrong, by the
    original's frame slots; docs/log.md corrected);
  - `FindPointsOfInterest` copies the special's position as 12 bytes (ours copied 16 into the padding).
  One worker gain was cut back: `ApplyContactImpulse`'s flat sum grouped `a.z` otherwise (fgroup), now the
  original's grouping at 89.6% instead of 90.1%. The task template (build/scratch/briefs/task-structural.md)
  now requires fgroup before committing a float change. Smoke PASS (629 s, coverage 2777;
  `CollideTerrSegmentCache` 11728 calls). Second set's smoke PASS (674 s, coverage 2778):
  `GenDebIndexSpheroid` and `ApplyContactImpulse` counted (reccmp effective), 6112 to 6114 functions, 64.90% of
  bytes. `ApplyContactImpulse` is effective only in the original's grouping, which the worker's 90.1% form lacked.
- Second looks at six larger studied functions (notes.struct8.md): `PlaySfxByIdEx` 59.7% to 70.6%,
  `NuAnimBuffEvaluate_3` 51.4% to 55.2%; the other four are register choice (`charbaseInit` in the original's
  case order scores 40.7%, diff saved). Second looks yield less than first passes.
- The unstudied pool is nearly used up: 21 functions of 150 B or more in the 15-97% band; 498 studied functions
  (432 KB) remain in the 40-93% band.
- The last unstudied functions (notes.struct7.md): `EdDrawCircle` 46.5% to exact, `FindBestSplineIndxForwards`
  83.3% to 94.2% (reccmp effective); both counted, 6114 to 6116 functions, 64.93% of bytes. A rounding fix in
  `ClipQuadToBoxFace` (15.3% to 26.1%): the original rounds each `Delta*lamda` product to float before the add
  (0x5a6bfe), ours kept it on the FPU stack. A worker's "fix" to `NuSoundSetSampleTable` was not one (the final
  count is the same; the loop calls nothing).
- Permuter batch r3-perm, first 56 functions: 16 gains merged through tools/permbatch.py (`HitTarget` 67.4% to
  80.2%, `charbaseSetAnim` 87.7% to 92.4%). Two held variants were rejected by fgroup; of the un-held ones,
  `FireBullet`'s reorder-sum turned two SAME sums DIFFERENT and `charbaseUpdateInst` lost six traceable sums, so
  both were left out. Un-held gains now get the same fgroup before/after check.
- Smoke PASS (626 s, coverage 2788) with the 23 changed functions hooked; `AISysCharacterTestPathCnx` 2287399
  calls, `charbaseSetAnim` 141596, `HitTarget` 3398.
- Near misses (notes.near1.md): of 13 uncounted 93%+ functions with no round 3 notes, one raised
  (`ShaderCompilerDictionary::Expand` 94.8%), none counted. `MidSpecialMove` and `GenerateDynamicEllipse` are
  PROVEN but not same_code (scheduling).
- dfequiv over the 297 uncounted 85%+ functions (build/scratch/r3/dfequiv-scan85-r3.txt): 23 PROVEN, none
  same_code (5 same_code_paired). Only three refuse on a data address the two builds name differently (the
  matrix pool at pool-0x40 in `NuRndrGScnObjClipFlag`, `BitCountTable[36]` in `NuTexCreate`, timeGetTime's IAT
  slot in `UpdateVoices`), so an alias-pairing extension is not worth a unit yet. The largest buckets are still
  control-flow shape (25), a register at a block edge (13) and effect counts (11).
- Near misses of 1 KB or more at 95%+ (notes.near2/3/4.md), 19 functions in three sets: three exact,
  `TargetManager::SplashDamage` (a local declared in its block, so the other takes its slot) and
  `RadarMap::drawSegment`/`drawSegment3D` (the offset coordinates written inline, so the temporaries take the
  original's slots): 6116 to 6119 functions, **65.21% of bytes**. `GlobalCharacterRender` 95.6% to 98.5%. Smoke
  PASS (628 s, coverage 2777). `rtlGetFogSet` keeps a rounding difference the source cannot set: MSVC unrolls its
  32-iteration loop 8 times and picks each copy's sum grouping (the original's copy 1 is z,x,y, the rest x,y,z).
  The other 15 are scheduling, register or slot residue; the two levers are now in the task template.
- Set C and D (notes.near4/5.md): `GlobalCharacterRender` 95.6% to 98.5%, `EvaluateCondition` 91.6% to 93.4%,
  `GetManifoldBoxSphere` 92.1% to 93.3% with a behaviour fix (ours copied `D.w` into `s`; the original never
  writes `s.w`). **Rejected:** `ConvexMesh::EllipseCast` and `MeshGeom::EllipseCast` reached reccmp effective
  (91.4% to 99.3%) only through a pointer local re-pointed from `HitPoint` to `HitNormal` to share a register.
  The PS2 has no such local (its `Hit` is a bool), and the change without it scores 91.4%. Lead: a vector
  helper taking the destination by pointer (the PS2's inlined `_VUVEC *pv1`) may give the same register.
- Permuter, second apply: seven gains (`KdTerrain::RayCast` 77.7% to 79.4%); fgroup unchanged on every applied
  function, three held variants rejected. permbatch re-applies gains rejected by hand (`charbaseUpdateInst`,
  `FireBullet`): restore them after each apply until it has an exclusion list.
- Smoke PASS (664 s, coverage 2783) with sets C/D and the second apply hooked: `PCShaderSetMaterialParameters`
  3144517 calls, `EvaluateCondition` 72790, `KdTerrain::RayCast` 58514. `GetManifoldBoxSphere`,
  `ClipFeatures`, `FindBestSplineKVal` and `GlobalCharacterRender` are not called by a boot to the menu.
- The prover's 21 "branch condition differs" refusals, read one by one (notes.branchcond.md): one type error,
  `HasNoVariantAndFlag` and `HasVertexSkinAlt` return `bool` (the original's `Configure` tests only `al` after
  each call; ours were `int`). `HasNoVariantAndFlag` 63.6% to 70.6%, `Configure` 87.1% to 87.4%. `ProcessPush`
  compares the FPU value where ours compares the float-rounded copy (a difference only at the bottom of the
  float range; NaN takes the same branch); the original's form scores lower, so it is noted, not changed. The
  other 19 are the same test in another form, store order, or data addresses the prover cannot pair. A scan of
  every call site (boolscan.py, boolscan-rev.py) finds no other `bool`/`int` return mismatch either way.
  Smoke PASS (630 s, coverage 2779): `Configure` 82 calls, `HasVertexSkinAlt` 44, `HasNoVariantAndFlag` 24.
- Set E (notes.near6.md): no gains; all seven stall on scheduling, slot or tool-limit residue, no behaviour
  difference. Set F (r3-near7: nine 90-95% functions of 900 B or more) is running.
- Set F (r3-near7, nine 90-95% functions of 900 B or more): `FPSPlayer::ProcessContextMovement` 90.2% to 95.8%
  (the PS2's `FabsDot = NuFabs(Dot)` for an int pun, `ForcedVelocity` for three casts; the worker's 98.2%
  effective form needed a `VuVec *Move` pointer the PS2 does not have, so it was dropped),
  `NuDisplayListRndrSpecial` 90.6% to 94.9%, `NuLgtLaserDraw` 91.3% to 91.8%, `GenericDamage` 91.4% to 91.7%; fgroup
  SAME on all four. The refusals that looked like behaviour (a masked store, 140 blocks against 139) were slot
  and tail-merge differences. Small set 1 (notes.small1.md, twenty 71-80% functions under 800 B):
  `ShaderManagerHLSLPc::CreateShader` exact, the rest unmoved. Smoke PASS (627 s, coverage 2780); 6120
  functions, 65.22% of bytes.
- **The variant search changed behaviour in three functions (found 2026-12-05).** Small set 1 found that
  `ReadSplineSet` advances its union pointer before storing each point (every spline point one slot late, y
  taken from the next point, one point written past the buffer): permuter batch db8a4a38 (2026-11-29) had
  moved the advances above the stores. tools/permmoves.py's swap check compared only the stored lvalue's
  text. A scan of the whole history for dependent statement pairs a commit flipped
  (build/scratch/r3/reorder/scan.py, triage.py) found two more, both from the permuter:
  `Creature::NewDefaultMove` copies `r` into `Target2` before setting `r.x`/`r.z` (this morning's apply,
  b8f5d911; my fgroup review of it checked sums, not order) and `eduicbRenderCheck` copies `pts[2]` to
  `pts[4]` before computing it (33f0970c). All three are checked against the original's code. An
  independent audit (Fable, build/scratch/r3/reorder/audit-permmoves.md) found ten more definite holes in
  other moves; all are fixed or the move is off (9c408256, 107 tests). The re-check of applied variants
  against them found nothing else: the stricter scan's 5 new pairs are independent, no flipped product has a
  `++`/`--` neighbour and the vector `operator*` overloads give the same values, no edit sits under a
  brace-less parent, the 3 cached reads have the local's type, the 32 ternary functions have arms of one
  type, fgroup over the 64 functions with sum moves shows only the two known artefacts, and a clean build's
  C4700 warnings are the three hand-written originals plus `pts`. The fixes lower all three scores (no
  honest variant recovers them: build/scratch/r3/reorder/fixperm.log), so they wait under Needs from Chris.
- Small set 2 (notes.small2.md, twenty 62-71% functions): `PickupManager::RenderStaticLegoBlock` exact (NUVEC4
  struct copies), `VuMtxAt::SetIdentityAt` 70.8% to 87.0% and dfequiv same_code (`VuVec::Set` on row 3),
  `ToyResidentManager::InitialiseOnce` 68.8% to 97.7% (the PS2's `Slot` loop), `AddLocatorGroup` 69.7% to 70.7%; one
  behaviour bug (Initialize, Needs from Chris). MSVC picks a commutative product's operand order itself (MtxMul3:
  swapped sources compile byte-identical).
- Small set 3 (notes.small3.md, twenty 59-67% functions): `FindNearestBreak` 65.2% to 83.2%,
  `FindWindowIncChildren` 59.5% to 68.3%; none counts, no behaviour difference. The three small sets gave 3 counted
  functions of 60 (1, 2, 0): the small 59-80% pool is now mostly register, slot and zero-register residue. A
  one-slot frame difference recurs (DrawSphere_Now, NuRndrSphereEx, GenerateTargetMtx, GUI_DrawMaskCan,
  NuLgtLaserDraw) and moved for no source variant or permuter search tried. Smoke PASS (636 s, coverage
  2777; FindWindowIncChildren 4435 calls, FindNearestBreak not reached).
- Slot research (notes.slotfam.md, the five one-slot functions): `NuLgtLaserDraw` 91.8% to 93.6% (block-scope
  `col` per colour arm); the other four did not move (GUI_DrawMaskCan's frames hold the same objects grouped
  differently; DrawSphere_Now's spilled sin and NuRndrSphereEx's tie not reproduced; GenerateTargetMtx is a pointer
  choice, not a slot). It found `tools/slots.py` naming slots 4 bytes high per argument after a stdcall or thiscall
  call; fixed (depth at ret wrong on 21 of 80 random functions before, 8 after). Smoke PASS (637 s, coverage
  2777; NuLgtLaserDraw 14949 calls).
- Big set 7 (notes.big7.md, thirteen 1.5-4.7 KB functions at 79-90%): no gain, no behaviour difference; the
  residue is register pairing, slot sharing across scopes, loop-head padding and constant registers. By hand after:
  `RegisterShootableSingle` 86.95% to 87.11% (its three counters are file statics; smoke PASS 633 s, 4 calls). Structural passes on the
  untouched big 79-90% functions now yield little; the remaining big uncounted bytes are mostly in functions
  with several earlier passes.
- Low set 1 (notes.low1.md, eighteen 0-57% functions with little earlier attention): six exact
  (`GjkSimplex::AddVertex`, `SetCurrentProgressPos`, `NuBuildGammaTable`, `PCInitUnknown5c5060`, `DbgFileLine`,
  `DbgFileLine2`), `GetTrisInAABB` 54.7% to 89.1%, `SqrDistance` 92.3% to 97.5%; two behaviour fixes
  (`GetTrisInAABB`'s bucket compares in the original's operand order: NaN arms; `DrawLinearSpline`'s line
  direction). The lever: a callee the original had not compiled yet when it compiled the caller (it reloads ecx
  before the call) is declared `inline`. The worker had moved `AddVertex` to GjkSimplex.cpp instead; the
  original's layout puts it in GjkConvex.obj, so it went back there with its callees inline (still exact).
  Follow-ups: the printers 0x5c5080/0x5c5110 (new stubs); the self-assignment lead (VuMtxSetRotateX/Y2 keep
  `m->_13 = m->_13` as an int load/store); the D3DXVECTOR4 copy (an optimized stencil function constructing one
  inline). The sign is mechanical (after a call, ours reads ecx/edx before writing it and the original does
  not): build/scratch/r3/ecxscan/live.py found 4 functions; `ClosestPointsLineLine` 63.0% to 73.1% (`Clamp01`
  inline); the TargetManager pair is the header-static `NuMtxCopy` (not tried: it touches every caller). Smoke
  PASS (636 s, coverage 2780; GetTrisInAABB 61466, SetCurrentProgressPos and operator!= 9096, NuBuildGammaTable
  837 calls); 6122 to 6124 counted (the four past 0x5b4a34 are outside progress's range).
- Low set 2 (notes.low2.md, sixteen 31-61% functions and set 1's follow-ups): five exact (`DynoScene::AddJoint`,
  `ToyResidentManager::RemapAnim`, `NuErrorPrint`, `NuWarningPrint`, with their two box helpers
  `NuErrorBox`/`NuWarningBox` new); no behaviour difference. Levers: an int local chosen by a flat else-if chain
  and added once; a flat chain over a pointer pair for the original's block order. Untouched: CheckFeetInWater,
  EdDrawSphere, UpdatePermCreature, NuVecMtxTransformArrayPC, VuVecSplinePoint.
- Low set 3 (notes.low3.md, nineteen 32-66% functions): `AddFiniteShotDebrisEffect2` exact, `FogPalCalc` 52% to
  84%, `NuMtxMulR` 63% to 69%; no behaviour difference. The low band's yield is falling (1 exact of 19, after 6 and
  5); what is left there is register and frame residue.
- Mid set 1 (notes.mid1.md, sixteen 67-79% functions, most 0.8-1.3 KB): `Action_JumpToGoalPos` and the second
  `Action_SetLocator` exact, `DayNightStuff::CheckSplines` 75% to 79%; no behaviour difference. Both CheckSplines
  are blocked on a frame layout declaration order does not move. Untried: ProcessCreatureLOS, ShootableDamage,
  WeaponJointFunc, NuRndrSetSpecularLight, edrtlDrawLight, and 21 more of the 38 untouched 66-80% functions.
- Mid set 2 (notes.mid2.md, twenty 66-80% functions): none exact; `DrawBezierSpline` 79% to 87%,
  `ProcessCreatureLOS` 69% to 73%; no behaviour difference. Leads for a later pass: PCShaderSetMaterialParameters
  (the LOD bias float local plus the colour-unpack register), GetShieldMtx (a hidden struct temp before the shared
  tail), fnParseBegin (jump table arm order).
- High set 2 (notes.high2.md, twenty 87-95% functions): `GUIMaker::DrawBox` (colour) an effective match, `clipPortal`
  93% to 94%; no behaviour difference. Lead: the four `*_TauntOpponent` (the original's store order is known; one
  register load blocks it).
- High set 1 (notes.high1.md, twenty 80-87% functions): `ToyResidentManager::RootMotion` exact (a declared
  bitfield), `NuGHGCreateTextures` 80% to 98%, three more raised; no behaviour difference. The common blocker in
  this band is eax/ecx/edx role swaps with otherwise identical code.
- Raw-offset set: the raw `*(T *)((char *)p + 0x..)` field accesses in nineteen uncounted functions now use the
  declared fields (PS2 names; .text byte-identical, no score change). Left: DAT_0064dc44's front end offsets and
  Creature's unnamed 0xcc-0x158 pad.
- High set 3 (notes.high3.md): `PCRndrDrawItemSimple` and `PCRndrDrawItem` exact, `PCRndrDrawItemInstanced` 77% to
  95%, `PCRndrDrawItemMorph` 93% to 96% (a call-times-load product's operand order); no behaviour difference. The
  TauntOpponent four are down to one register load before a call. CalculateRightIntersection's dead store of `t`
  looks like an old stand-in: review.
- Operand-swap set: 106 call-and-load operand swaps in 36 uncounted functions moved nothing; the lever needs a
  loaded base pointer live across a real call (build/scratch/r3/opswap-sweep1.txt).
- dfequiv normalisations (branch `worker/r3-dfnorm`, parked, not merged): narrow loads against the low part of a
  wider load, branch predicates (`test x,x` = `cmp x,0`; `jle K` = `jl K+1`; setcc-then-test), and read-only
  numbers by content, with selftest mutants (none PROVEN; positive controls unchanged). Over the 296-function scan
  PROVEN went 29 to 32 (UpdateAttack, RemoveCreature, Action_CreateSplineCreatures), none same_code, so the count
  would not move: rules 1 and 2 only fire where the instruction forms differ, which same_code rejects anyway.
  Rule 3 could reach same_code and needs a Fable audit before any merge; no current function needs it (the three
  example addresses were import cells and an EH stub). The four annotated globals that did not pair are correct:
  each constant is a neighbouring array's folded index or end pointer (negative / past-the-end anchors, refused
  on purpose). Scans: build/scratch/r3/dfnorm/.
- High set 4 (notes.high4.md, twenty-two 85-96% functions): `FPSPlayer::ProcessAutoLook` 88% to 94% (block-scoped
  locals share the original's slots); nothing counted. Behaviour lead: `do_Pad_flymode_camera`'s `mdv.y` products
  group differently from the original's (editor fly camera; rounding only).
- Big set 8 (notes.big8.md, five untouched 1.5-3.8 KB functions): `ShaderCompilerDictionary::EmitAttribute` 86% to
  reccmp effective, `GetManifoldBoxEllipse` 83% to 98.5% with a behaviour fix (the original links the new contact
  in even when the pool allocation returns NULL), `Action_MoveToLocator` 84% to 93%.
- Register-role research (notes.regrole.md): six exact (the four `*_TauntOpponent`, `SetLocatorInFov`,
  `LevelEditor::WriteStream`) from three causes: one call per arm (cross-jumped, shared argument load hoisted), a PS2
  pointer local, and the PS2's inline accessors over private fields (an accessor's `this` dies at the load).
  WriteStream also gained the original's `stream.Close()` (fh = 0; a behaviour difference). Seven not moved.
  Follow-up: scan for other ternary/local call arguments the original cross-jumps, and for plain field reads of
  classes whose PS2 declaration makes the field private behind an accessor.
- Big set 9 (notes.big9.md, seven untouched 1 KB functions): `LevelManager::RenderShootable` 84% to 99.65% (a PS2
  local caching a field; increment order); six not moved (leads: ProcessFaceOn3D's unmerged arms,
  LaunchDynLegoBlock's inlined NewDynLegoBlock).
- Access set (notes.access.md): `xCreatureRemap` exact (one call per arm). PS2 Profile/RigidMass inline accessors
  were byte-identical in 17 functions; parked (signatures and bodies inferred: the PS2 dump lists inline members
  without parameters; diff in build/scratch/r3/access-accessors-full.diff). Decide later whether naming-only
  accessors with inferred signatures are wanted.
- PS2-locals set (notes.ps2loc.md): 0 of 32 from a scan for PS2 pointer locals (by type) our source lacks; the
  scan is mostly noise (other names, overloads, inlined helpers). Cleanups found: `OldSphereCast`'s `N` local (not
  the PS2's, steers nothing), `NuRndrGScnObjClipFlag`'s raw `mb` view of the shader description's bytes 0x44-0x46.
- Increment-order sweep (notes.incord.md): 501 sites, ten functions raised by 0.01 to 2.6 points, none exact.
- Untouched sets A (engine, r3-unta) and B (game, r3-untb): the last 17 uncounted 30-95% functions of 300+ bytes
  that no notes or log entry mention (build/scratch/r3/untouched.txt; edui.c's two left out).
- Untouched set B (notes.untb.md): `cbEdGameChangeLevel`, `GUI_AI_PRINT`, `GUI_GetKeyName` exact; `DrawLaser` 68%
  to 99%, `MoveToRandomNode` 85% to 94%; Boss3D::Process, cbEdCutscenePick, FPSPlayer::Jump not moved.
- Untouched set A (notes.unta.md): `BoxGeom::RayCast` 59% to 95.5% (a NaN fix), `GUIWindow::Draw` 93% to 98%,
  `LevelEditor::Load` 72% to 73% (a behaviour fix: ReadData gets the load pointer; the MemoryBuffer default
  constructor zeroes Allocated/Remaining, as the original's stores show); six not moved.
- Or-split sweep (build/scratch/r3/orsplit/): per-arm calls for `if (A || B) f();` at 18 sites, nothing raised
  (14 lower, 11 identical). Not a generic lever: only where the original shows two call sites.
- Long passes (notes.lh-ptarget.md, notes.lh-skin.md): `FPSPlayer::ProcessTarget` stays 98.84% (a self-compare
  no source form reproduces); `PCRndrDrawItemSkin` 96.0% to 96.1%. **Volatile audit started (r3-volaudit,
  Fable):** six counted functions depend on a `volatile` (two float locals, two inertia-tensor pointers, the
  background loader's thread-shared pointer), and ProcessTarget keeps a volatile read; classify each as original
  or stand-in, find honest forms, and decide how the count records the rest.
- **Volatile audit done (Fable, build/scratch/r3/volaudit.md):** 15 counted functions depended on a `volatile`;
  every stand-in in a counted function now has an honest form and stays exact (the inertia tensors through the
  PS2's `VuMtx::Zero`/row `operator[]`, `SetTrans`/`SetPosition`, `fnCharAttribWeaponMuzzleFade`,
  `charbaseGetEntryAnims`, `WavReader::Open`); `InitLevelObj` exact with the global declared volatile. Kept as
  original: the background loader's pointee, the loading stage, the critical-section counter. Probable, to be
  listed as assumed: `InitLevelObj`, `fnCharAttribBegin`, `TargetManager::RegisterTarget`. One reviewed drop
  allowed: `GetManifoldTerrainBox` 92.42% to 91.67%, still counted (any new VuMtx member flips two loads).
  Follow-up done (r3-honesty): the stand-ins in four uncounted functions removed (their honest scores:
  `ProcessTarget` 87.3%, `DebrisDraw` 81.8%, `MemWatchStop` 50.0%; allowed drops, none counted); tools/dupcheck.py
  fails on any `volatile` outside tools/volatile-allow.txt (each global with its evidence; `--selftest`);
  tools/progress.py lists the three assumed functions from tools/assumed.csv on their own line (an `exclude`
  kind takes a function out of the count). Leads the stand-ins hid: ProcessTarget's original spills
  NextTargetId and re-reads CurrentTargetId after the UseTargetId store; DebrisDraw stores `which` back to its
  parameter slot when it is 4; MemWatchStop loads the counter before MemoryWatchCurrent.
- Permuter batch (r3-perm, 449 functions, 3 minutes each) finished: 21 raised (+0.06 to +12.9 points), none to
  exact (results: build/scratch/r3/perm/). Being applied by hand to the current source with each move's meaning
  checked (r3-permapply): 16 merged (+0.4 to +12.9 points; `DynoScene::AddAgent` 77.4% to 90.3%,
  `RigidMass::ApplyContactImpulse` 89.6% to 93.4%); `AddAgent` counts (reccmp effective; 6150), smoke PASS; `WeaponManager::FireBullet` rejected (its
  gain regrouped a float sum away from the original's grouping).
- **Strategy audit 2 (Fable, read-only, 2026-12-06; data and scripts in build/scratch/r3/audit2/; its report
  file was not written, the harness refused it).** What paid since the first audit: functions nobody had looked
  at, and specific causes backed by the PS2 dump (register roles 6/13, proven-forms E 3/16, epilogues 3/16,
  untouched A/B 3/17). What did not: sets chosen by score or size (big sets 0/24, near-miss retries 0/35, PS2
  pointer locals 0/32, permuter 1/449, the sweeps). Ranked next: (1) 18 functions no report-based list shows (16
  without a reccmp entry, 2 bound wrongly; 15 identical in our exe: STL string/logic_error instantiations,
  Thing::~Thing, a sized operator delete, the GUIInteraction copy constructor, three pieces of
  basic_string::_Copy cut short by the map's `$L` catch labels in progress.py's sizing), +14 to +17: done
  (r3-unlisted), +18 (6171/6820 on the worker's count; exact 5796 to 5817; ClassEditor's constructor written,
  so theClassEditor is now built at start-up as in the original; `_Xlen` 95.7%, its throw info typed
  differently on the two sides). Its smoke failed (433 hooked calls, 8 of 82 shaders): the hook DLL's trace
  buffer (char line[160]) overflowed on the new std:: names at the first write; fixed (241f965f), smoke r3set60
  PASS, 6175 (90.54%); (2) locals the PS2 does not list: 110 uncounted functions declare more locals than the PS2's list,
  30 at 93%+ (extralocals_more.out), +2 to +5 (group 1, the 11 at 97%+: done, r3-xlocals1, see below; group 2,
  the 18 at 93-97%: done, r3-xlocals2, AddColourPick exact, RoodakaMove 97.8%, edrtlDrawRTLInfo 94.8%, the rest
  the same score with the PS2's locals; +1, so the 26 below 93% are not worth a third group; **corrected 2026-12-15:** round 2 of r3-ps2flow made four functions at 77-86% exact by removing such locals); (3) prover-guided: of 127 partials
  with the original's instruction multiset, 8 refuse on a load moved across stores or calls (possibly behaviour)
  and 8 on commuted operands, +1 to +3: done (r3-loadord), none moved, no behaviour difference; the prover's
  linear-form learning gap is r3-lincross. Follow-up (cleanup): EdToolList, CSListHeader (guimaker.h) and
  CSListHeaderBaseEditor are three copies of the PS2's template CSListHeader<T> (EdToolList : CSListHeader<EdTool>). Tool coverage nearly exhausted (no unsupported feature blocks more than a handful; renaming slots of
  address-taken locals is unsound). Stop: big low-scoring functions, generic near-miss retries, more permuter
  time, a third proven-forms pass. For Chris, optional: six proven functions differ only in tail merging
  (7,575 B, `AISysGetPathPos` 5,271 B); the 2026-12-04 choice not to count them stands unless you want them on
  their own line.
- dfequiv LIN_CROSS (r3-lincross): the prover pairs a linear form's common terms before proposing a constant
  pair, as COMM_CROSS does for binary operators. Scan of 1131 partials: 323 to 328 PROVEN, none lost; one new
  count (`Sidorak_AttackOpponent`, 6156 on the worker's tally). Fable audit: merge with changes (sound; every
  learned pair in the five proofs confirmed as the same variable; 2500+ targeted mutants, the 13 PROVEN ones
  equivalent); merged with its two required changes (the docstring argument; `--selftest-lincross`: 16
  synthetic cases, 2478 mutants of the five functions, 0 PROVEN).
  Found on the way (not caused by it): verdicts depend on check order (`NODES` is process-global, operands sort
  by node id), so a scan diff holds for one order only; `RadarMap::BGLoadMapSegment` (0x596a30) counts through
  a proof found in progress.py's order and is UNPROVEN alone (incomplete, not unsound). Follow-up tool task: r3-dforder
  (measure, make verdicts order-independent with no counted function lost, then a Fable audit): written
  (e04227f on worker/r3-dforder: content-hash node ids, program-order effect matching, VER_CROSS, learnable()
  probes; 0 order-dependent verdicts, +0x530af0 counted). **Fable audit 2026-12-15: merge with changes; merged**
  with its `--selftest-dforder` (learnable() traces, 16 synthetic cases under eight id orders, 334 mutants, 16-bit
  ids). Sound: proposals only; 212,677 probes leave no trace; 4152 mutants on the new paths, the 80 PROVEN all
  equivalent; 14-bit ids give the same verdicts. "Nothing lost" holds among the partials: six functions counted by
  other rules lose their proof (0x410630, 0x411e90, 0x412db0, 0x415300, 0x416180: sums of six byte loads, the probe
  stops at three terms, `<= 3` at dfequiv.py's lin probe; 0x46da70: a frame-slot pair learned first). Follow-up:
  raise the bound to 8 after a re-scan of the partials (recovers the five).
- Call-count scan (build/scratch/r3/callcount/scan.py; the register-role research's follow-up): 32 partials at
  80%+ call some paired callee a different number of times than the original; 16 uncounted. 14 given to
  r3-callcount: done, one behaviour fix (LegoPickupScreen::Process: the facing test sends NaN to the pickup arm,
  as the original), GUIImage::Load 81.4% to 87.6% (the update call in both arms), PickupManager::Process 91.25%
  (one shared destroy call); nothing counted. Half the scan's hits were folding names or extent artefacts.
  Its open question, the unrotated call loop of xRefScript/xDeriveFromScript, was answered by r3-loopshape:
  the PS2's `while (!finished && NuFParGetWord(fp))`; both 100% (exact 5818 -> 5820). A scan of the other 18
  partials with a `while (call)` loop found no more of the pattern.
- PS2 control flow as ground truth (r3-ps2flow): workers took locals and types from the PS2 dump but
  rarely read its code; GCC keeps loop headers, conditions, arm order and early exits close to the source.
  Scan: uncounted 60%+ functions whose call order differs between the original and ours; then rewrite the best
  to the PS2 disassembly's control flow (the PC original stays the judge). Batch 1 merged (2026-12-15, from the
  pushed branch): `NuHGobjEvalAnim2Root` exact, `LegoPickupScreen::Process` 86.05% to 86.72%; the rowlett WIP
  (ProcessContextMovement's outer arms swapped) dropped it 80.8% to 57.1% and was discarded. Batch 2 (the scan,
  build/scratch/ps2flow/scan.py, regenerated: 30 functions, 24 with a PS2 counterpart; four Sonnet workers, brief
  build/scratch/briefs/ps2flow.md): 7 of 24 raised, none exact, no behaviour change. `LoadLevel` 84.3% to 93.8%,
  `charbaseEvalInst` 71.4% to 94.4%, `ClosestPointsLineLine` 73.1% to 83.3%, `ClipFeatures` 67.7% to 75.6%,
  `Action_StrafeAttack2` 77.1% to 84.9%, `eduicbRenderTexturePick` 86.9% to 91.6%, `EllipseGeom::RayCast` 78.8% to
  80.8%. Lessons in docs/matching.md ("PS2 control flow as ground truth"). The 17 unmoved are register roles,
  slot order, ICF-folded callees (`NuMtxCopy`, `~GUIStyle`) and `inc [m]` stores; the original's own layout
  lowered four of them. `NuDatFileLoadBuffer` needs nufile.c's emission order (an out-of-line `NuDatFileSeek`).
  Round 2 (2026-12-15): the same method on 28 PS2-backed functions no pass log names
  (build/scratch/ps2flow/untouched2.tsv; workers r2ai, r2gui, r2api, r2eng): **8 exact**, the best yield since the
  round 3 audits (`Action_SetParam`, `SelectNextRTL`, `NuSpecialFindMulti`, `NuSpecialFindMultiWC`,
  `GUI_DrawBoughtHint`, `Action_GetBoomerangTarget`, `Sidorak_TauntOpponent`, and `AiLocatorGroupSys::AddLocatorGroup`
  through a shared inline); raised: `xLevel` 74% to 92%, `AiLocatorGroupSys::Reset` 52% to 78%, `GUI_DrawHealthIcon`
  58% to 63%. No behaviour change (each diff checked; `GUI_DrawHealthIcon`'s NaN arms by hand, as nanarm cannot pair
  its unannotated `PrevHealth` global: annotate it). Most of the exact ones came from the PS2's *local list*:
  locals it lacks removed, zero-initialisations where the PS2 stores `$zero`, swapped roles, one shared tail
  (docs/matching.md). Next: an extra-locals pass below 93% (build/scratch/ps2flow/xlocals.py), which the strategy
  audit judged not worth a third group; round 2 says otherwise.
  Round 3 (2026-12-15): that pass, on 37 functions at 66-93% whose source declares locals the PS2's entry lacks
  (xlocals.py, its declaration parser fixed: it had split `mult = 1.0f;` into a type and a name; workers r3lev,
  r3gui, r3ai, r3api): **3 exact** (`MoveAlongSpline`, `GenSplineGetPoint`, `GUI_GetLevelToUnlock`) and two more
  counted as effective (`Creature::UpdateWeapon` 86% to 96%, `Action_PlayMusic` 90% to 98%); raised:
  `LevelManager::ResetPuzzle` 66% to 82%, `Creature::ResetDynamicCreature` 69% to 79%, `WithinConnection` 72% to
  84%, `TextDecode` +1. 6187 to 6192. No behaviour change (each diff checked: `WithinConnection`'s shared tail sets
  `result`/`d` on every path into it, fgroup 5 SAME, nanarm 24 SAME). Half round 2's yield: most extras were live in
  the original or PC-only code, and renames to the PS2's names alone change nothing (docs/matching.md, round 3).
  The untouched PS2-backed pool is spent (the 13 that no doc names were worked in rounds 1 and 2, unmoved); about
  118 xlocals candidates remain (60-93%, at most five extras): round 4 takes the next 40 of them.
  Round 4 (2026-12-15): 42 more of them (workers r4dyno, r4game, r4sup, r4ed): **none counted**, seven raised:
  `ToyResidentManager::RenderCharInst` 83% to 92% (a float selector local hid that the original sets the
  destination in each arm), `ConvexMesh::Initialise` 72% to 77%, `BoxGeom::SupportPoint` 71.5% to 75.6%,
  `GetManifoldSphereEllipse` 84.5% to 86.5%, `SimpleTerrCast` 86.7% to 88.7%, `DrawBezierLine` 69% to 71%. Most
  extras (about 40 of 60 tested) were live in the original: removing them cost 2 to 30 points. Smoke PASS 552 s.
  The pass is spent: yield fell from 8 counted (round 2) to 5 to 0. A NuMtxCopy `ecx`-reload lead (two
  workers) is per-function allocator choice in 2 of 145 call sites, not order or callee knowledge
  (build/scratch/mtxreload.py). Next: the eight functions no doc names, and strategy audit 3 (Fable,
  build/scratch/audit3/).
- **Strategy audit 3 (Fable, read-only, 2026-12-15; build/scratch/audit3/report.md and its data).** The
  source-level pool is nearly spent; what is left is mostly in the prover and one counting rule. Pool of 628:
  412 genuinely different, 107 reorder plus up to 4 instructions, 61 pure reorder; 125 differ only in
  registers, slots and order; 74 in frame size. Ranked: (1) dfequiv alias rule for pointers that predate the
  frame's escape (31 blocked by today's one-flag-per-function `escape`; +4 to +8 counted, upper bound +12): r6alias,
  then a Fable audit; (2) count commuted x87 memory operands as the same code (5 now, 14 more after (1)): Needs
  from Chris; (3) nine uncounted functions with a counted near-twin original (EdRenderControlText 53.6% against
  eduicbRenderSel, 0.975 similar): r6twin; (4) unfolded float loads (13 + 5): r6float; (5) the matrix-multiply
  family (seven byte-identical originals, ours three bodies at 67-86%) and four sibling pairs 10+ points apart;
  (6) one-branch and zero-register lists. Stop: further extra-locals rounds, sets by score or size, near-miss
  retries, permuter, matrix sum-order variants, layout rewrites against the score, hunting systematic causes
  for per-function residues (NuMtxCopy reload, `inc [m]`, kept stores). No header, signedness, file or option
  cause found.
- **Round 5 (2026-12-15, r5fresh): the eight functions no doc named.** `cbExcludeID` and `cbAssocID` (the light
  editor's mirrored ID toggles) 15.7% to exact, a **behaviour fix**: the original clears the other mask after the
  `if (highlight)`, on both paths (its `je` lands on the `and`), ours only when the item was toggled on. Six
  unmoved; `Geom`'s scalar deleting destructor is exact with an inline `~Geom`, but `~Geom` then leaves 0x5aeff0
  and three destructors drop (not taken; open how the original does both); `GUIMaker::~GUIMaker`'s
  `GUIWindowList` retype (98.3%) still costs the constructor 0.5.
- **Round 6 (2026-12-15): audit 3's source levers.** Twins (r6twin): `Action_SetTargetable` 72.5% to exact (the
  counted twin `Action_SetLockable`'s if/else nesting), `EdRenderControlText` 53.6% to 99.2%, effective (the twin
  `eduicbRenderSel`'s shift spelling `x << 4`: it gives x and y the original's registers); seven unmoved.
  Families (r6fam): the matrix-multiply family's low copies take the 86.4% body (`VuMtxMul` in creature.cpp and
  pickup.cpp 67-69% to 86.4%, cutscn.cpp's `MulMtx` 70.4% to 80.0% with seven rows bracketed, as the x/y/z body
  regrouped a sum there; fgroup 12 of 12 SAME), `LevelEditor::DrawButtonText` 62.9% to 69.6%; the vfx pair is
  unmoved (gameapi builds with `/Op`, which spills float locals). Unfolded float loads (r6float): nothing; the
  class is the factor-kept form docs/matching.md lists as unsolved. 6192 to 6196. The alias rule (r6alias) is
  in progress.
- **Round 7 (2026-12-15): audit 3's small leads.** Zero registers (r7zero): `NuDatOpenEx` 98.6% to exact
  (`start_lsn = 0` in each arm, as the PS2's three `sw $zero`: one shared zero register), `FPSPlayer::ProcessMasks`
  96.6% to 99.8%, counted by offsetmatch (the original's dead counter wrap at the loop head, in the PS2 as
  slti/addiu/movz and in the original as `cmp edx,7; jl; sub edx,7` its back edge skips; the rest is a
  `table[i - 1]` address). Six unmoved. One-branch targets and pairs (r7branch): none; every "extra call" was MSVC
  tail-merging two call sites in the original, blocked in ours by a register reload on one path, so a symptom
  of allocation, and `GenSplineSort`'s three extra branches go with the PS2's `NameB` local, which then loses
  on induction-variable bases (33-39%). 6196 to 6198. Audit 3's source levers are done; what is left is the
  alias rule (r6alias) and the commuted-operands question.
- **dfequiv pre-escape alias rule (r6alias, audit 3 item 1), merged 2026-12-15.** A pointer whose value predates
  any escape of a frame address (constants, entry registers and arguments, integer loads and call results made
  before the escape, pure arithmetic on those) no longer aliases plain locals, per side and per block (escaped is
  a MAY fact, pre-escape a MUST fact, over back edges). Off for fs:, EH stubs, ebp without a writer, unknown
  depth; `--no-preesc` turns it off. Pool of 628: 28 to 51 PROVEN, none lost. Fable audit: merge with required
  changes (build/scratch/audit3-preesc/report.md): esp's 16-bit sub-register `sp` was not an escape, so seven
  hand-built mutants laundering `sp` through memory or the stack came out PROVEN (one on main too; no real
  function has an `sp` operand); fixed, with the cases in `--selftest-preesc`. It hand-checked every alias
  decision the rule changed in the newly counted functions, and an independent taint oracle agreed with the
  implementation on 1826 function pairs. 6200 to 6208: the 7 predicted plus cutscn.cpp's `MulMtx` (0x41d750),
  whose round 6 body now proves as the same code. Also fixed: `--selftest-lincross` printed FAILED: 13 because
  its known-equivalent exclusions were our absolute addresses, stale after relinks (now offsets from our
  function start; OK again, 2478 mutants, 0 PROVEN).
- **Round 8 (2026-12-15): float fidelity and the little-touched list.** An fgroup sweep of all 758 uncounted
  functions: 206 with paired sums, DIFFERENT sums in only 9 (18 sums; the first sweep had 189 in 51). Of the 9,
  three are fgroup reading a compare's operand order as a difference (identical sum trees, nanarm SAME:
  `WeaponJointFunc`, `NuPartSetRepeatBox`, `GetManifoldTriangleBox`), one is where a negation sits
  (`FullReflect`, signed zero only), and three are unrolled loops whose original groups the same expression
  differently per copy (`rtlGetFogSet` 8x, `FindBestSplineKVal` 3x, `ConvexMesh::SupportPoint` 4x), so no one
  source form fixes them. Fixed: `DynoTri::SqrDistance`'s `Q.y` (free); its `Q.z` costs 10.4 points (Needs from
  Chris). Little-touched (r8misc): `edgraInstanceDestroy` 96.4% to exact, a **behaviour fix** (the original
  re-initialises the clumps only after removing a unit, ours on every path), `GUI_PulseFlameHands` 75.5% to
  exact (one call per arm, as the PS2). Unmoved: `GUIImage::Load` (the bitfield merge comes only with the PS2's
  signed `int clamped : 1`, which stores 3: not taken), `Creature::Creature`, `PCSoundSampleWorker`,
  `Action_VisorakSpawnRandomNormal`, `EllipseGeom::SupportPoint`, `BoxGeom::SphereCast`, `IntersectBoxBox`.
  `vector::_Xlen` (0x5934b0) differs only in reccmp typing our `__TI3?AVlength_error@std@@` as a function.
- **Round 9 (2026-12-15): a behaviour-bug hunt in the least-mentioned functions** (audit 3's attention data:
  docs, git, log and findings mentions at most 1-2). Twenty functions read block by block against the original:
  no behaviour difference in any. Exact: `SoundQueue::Run` 67.0% (an inline `WavReader::Close()` holding the
  destructor's body, so one register serves the test, the call and the store; the buffer size computed before
  `SeekTime`, as the original), `GameSystem::LoadLoadingScreen1` 47.6% (the PS2's one-element `char *Table[1]`
  for `&FileName`: MSVC puts it in the parameter's slot). `GUI_WordWrap` +0.7. The rest is allocation and
  scheduling. `fnCharAttribEndCharacter` (12 bytes, 0%): the original calls `NuFParPopCom` where ours tail-jumps;
  cause not found. 6208 to 6210. The bug rate in little-touched functions was 3 in 13 before this round and 0
  in 20 here.
- **Round 10 (2026-12-15): the next twenty least-mentioned.** One **behaviour fix**: `GUI_DrawGoldModeBar` 67.1%
  to 76.5%: the bar's level starts at 0.0 (the PS2's `mov.s $f4,$f21` in a delay slot; the original pushes 0.0
  before the param test) and the arm for a param other than 1 or 2 leaves it, so that bar's texture spans
  `u + 0.0 * icon->w` (the original's stale 0.0 on the x87 stack) where ours used the gold level. Exact:
  `GUIMaker::PreScanStringW` and `PreScanString` (the PS2's locals: `*wch` re-read, no cached char),
  `GameSystem::SetupRoomVisList` (the PS2 type `char *PortalRoomList[1]` and its one-iteration loop; all 22
  users index `[0]`), `FaceInfo::stateDead` (the tail in each case, as the PS2); `GameAI::GetAllSplinePaths`
  81.9% to 98.4%, counted (`strlen`, `break` to the shared return). 6210 to 6215. Leads: the D3DXVECTOR4
  four-float constructor's optimised original copy comes from nurndrstencil.cpp's object;
  `LoadLoadingMasks`' original copies `Pntr` to a local after the cookie.
- **Round 11 (2026-12-15): twenty-eight more of the least-mentioned (three workers).** Three **behaviour fixes**,
  each checked in the original's code: `GUIMaker::ProcessInput` 68.3% to 99.3%, counted (accept, cancel and info
  are an else-if chain: a pressed accept jumps past the cancel and info tests to the shared `Set` call; ours
  updated all three every frame), `GUI_QuitLevel` 83.4% to exact (its first quit path calls
  `ChangeLevel("FrontEnd_Hub", 0)`, where ours passed 2), `SoundVoiceManagerPC::LoadSample` (score unchanged:
  the `.rad` header's sample rate, length and format are words 1-3, the original never reads word 0; ours read
  words 0-2). `GUI_DrawTempNeedle` +0.7, a rounding fix (the half width added last, as the original; fgroup did
  not pair the sum). `cbEdCutscenePick` 61.9% to exact (one shared attach after the if/else, as the PS2). The
  seven AI-script functions: allocation only. 6215 to 6218. Bug rate in rounds 9-11: 4 in 68 functions.
- **Round 12 (2026-12-15): twenty-nine more of the least-mentioned (four workers).** No behaviour bug in the
  29; eight count. Exact: `fnCharAttribWeaponFireDelay` and its twin `fnCharAttribWeaponHeat` (the PS2's `ValB`
  local for a `a == 0 ? b : a` ternary), `CheckAIMessage` (the PS2's find-or-claim flow), `FPSPlayer::ProcessWeapons`
  (a flag set in both arms, then tested), `CShopRoom::Buy` (a tail call per arm), `edpartThingsInstanceMenu` and its
  sibling `edpartWorldInstanceMenu` (the PS2's `present` flag). `InitBossHearts` 97.7%, effective (the PS2's store
  order). `eduicbProcessSlider` 51.7% to 84.1%: its `dynascale * granularity` float temp checked against the
  original's `fstp dword` spill and multiply order. `edpartSetSoundID` and its twin loop `for (j = 0; i < 4; j++)`:
  the original's own bug (the `i < 4` test hoisted out of the inner loop), kept. 6218 to 6226.
  Its first smoke run missed the shop door (no `CShopRoom` calls, coverage 2773, "04-shop" 0.415 where every earlier
  round gave 0.288): three workers were building (load average about 7) and the timed walk drifted. A rerun with
  one worker idle passed on the usual route (0.288, coverage 2807). **Run the smoke test with the workers idle**, or
  check the scene means against the last run's: a moved "03-shop-door" mean is the walk drifting, not the code.
- **Round 13 (2026-12-15): twenty-six more of the least-mentioned (three workers): the band is spent.** No behaviour
  bug and nothing counted in DynoSDK (9), engine file, heap and shader code (8) or game creature, level and camera
  code (9). Raised: `Camera::UpdatePlayerCamera` 88.3% to 91.5% (no pointer locals the PS2 lacks: the original
  re-reads the timer field per test), `Creature::CheckFeetInWater` 42.7% to 46.6% (one slot for the scaled hit
  vector and `hitPos`). Rounds 9-13: 4 behaviour bugs and 20 counted in 123 functions, none in the last 55.
- **Round 14 (2026-12-15): twenty-two functions whose callee sequence differs from the original's (three workers;
  `build/scratch/briefs/calldiff.md`, list from `build/scratch/calldiff/scandiff.py`).** None is a missing or extra
  call. The causes: cross-jumped or shared call tails (`LoadCutScenes`, `PickupManager::Find`, `AIScriptProcess`,
  the ticker's status cases), linker-folded copies the scan names differently (`BoxesOverlap`, `NormaliseRow`,
  `GetNumObjects`, the debris rotations, `NuMtxCopy` at 0x414140, which reccmp labels `~DownloadManager`), per-site
  inlining (`RemapLevelName`, `WavReader::GetSize`, `AppendOperand`), and scanner misses (our `__security_check_cookie`
  calls; an original longer than the scan's window: `NuShaderObjectKeyGenerate3` is fully unrolled). Gains:
  `GUI_MemCardText` 53.9% to exact (the original's slot pointer, a tail call per arm), `LegoPickupScreen::Process`
  86.7% to 96.2% (the PS2's `Close` flag gives the original's one shared `PickupCounter` call),
  `Creature::UpdateTerrChar` 80.3% to 95.0% (a `&RenderMtx` pointer as the original's edi). 6226 to 6227.
- **Round 15 (2026-12-15): forty-one near misses at 95-99% (four workers, `build/scratch/briefs/near.md`) and three
  integrator fixes.** No behaviour bug. Three count: `RadarManager::AddBlipInternal` exact (the PS2's placement-new
  shape: `new (mem) RadarBlip` with an inline ctor clearing the links, the body under `if (blip != NULL)`),
  `CreatureManager::RemoveCreature` exact (`__inline` on `SetAttackStatus`'s definition: the original inlines the
  same-file call, and MSVC still emits the out-of-line copy the other files call), `BuildWaterTable` (offsetmatch:
  `= {0}`/`= NULL` keep `water_table` and `water_table_mtl` in the object's `.bss` in the original's order, so its
  loops' end bound no longer lands on the static guard). Raised: `Action_VisorakAttackLong` 96.9% (the PS2's
  reference locals). The rest of the band is allocation, scheduling, canonicalised operand order and documented
  blockers; a scan found no other game function held back only by data layout
  (`build/scratch/layout/layoutonly.py`). 6227 to 6230.
- **Round 16 (2026-12-15): twenty-seven structural passes on 50-80% functions with PS2 code (four workers,
  `build/scratch/briefs/structural.md`), behaviour first.** One **behaviour fix**: `CreatureMsgCont::Process` 68.1%
  to exact. Its sticky flags accumulate (`bStickyState1 |= bState1`), as the original's bitfield or-merge at
  0x41aa2e and the PS2's `or`; ours overwrote them each frame, so the messages that need "condition 1 met at some
  point and condition 2 now" could fail to fire. Also exact: `GUIMaker::FindWindowIncChildren` (FindChild's body
  inlined once through a `__forceinline` copy). Raised by 13 to 36 points: `RegisterShootable` 51.5% to 88.0%, `CollideWithContextCamera`
  59.6% to 88.7% (the PS2's `KDelta`, kept on the x87 stack as the original), `Creature::ProcessBegin` 64.4% to
  77.2% (a vector `+=` per component), `EdRegistary::RegisterBaseTypes` 66.7% to 81.7% (the linker-folded
  survivor `SerialiseInt` registered). 6230 to 6232.
- **Round 17 (2026-12-15): a behaviour audit of the eighteen largest uncounted functions with PS2 code (1600 to
  6000 bytes, four workers, `build/scratch/briefs/large.md`), every block read against the original.** Three
  behaviour fixes. `FPSPlayer::Terrain` lost the toy's z root motion: the variant search 1e4c2c71 had moved the z
  add below `RootMove = V000`, read through a pointer to the zeroed vector (the original adds x, y, z at
  0x48ffd0, then zeroes); reccmp had scored the wrong order 0.2 higher. `DynoScene::SolveConstraints` summed both
  `Denom`s in another grouping (rounding; now the original's at 0x598152 and 0x59836d, 77.0% to 81.7%).
  `ManageAICreatures` sent a NaN distance to the other arm of the off-screen respawn test (0x41ccb8). No
  difference in the other fifteen (ProcessBullets, FireBullet, WaterArc::Render, TerrainCharacter::Move and
  ProcessBegin, CalcGameCompletion, ProcessLink, FindAbilityTrigger, UpdatePermCreatures, SortRoomInfo,
  cropToCircle2, AISysCharacterTestPathCnx, AIScriptCheckReferenceScripts, VFX_UpdateSystems 75.8% to 84.4%,
  MeshGeom::GetMinMax 32.1% to 50.3%). The Terrain case is a statement pair the 2026-12-05 reorder scan missed
  (the read went through a pointer local, from before the permmoves fix 9c408256). The rebuilt scan,
  `tools/reorderscan.py` (pointer locals, references, whole-struct writes, casts, unions, calls), flags all four
  known cases; over the 964 commits it flagged 919 pairs, of which 76 strong ones are still in the source. Triage
  against the original found nothing new: the four known cases are the only real ones (Terrain fixed; the three
  from 2026-12-05 still wait under Needs from Chris, diffs now in build/scratch/reorder/). Count unchanged at 6232.
- **Round 18 (2026-12-15): the last thirteen 50-80% functions with PS2 code (three workers, structural.md).**
  One behaviour fix: `TerrainCharacter::DebugSimpleTerrCast` stored each cast's hit normal into the character's
  `HitNormal` (+0x180), a line copied from its sibling `SimpleTerrCast`; the original's body never touches +0x180
  (nor the PS2's). The fix alone cost 9 points (74.4% to 65.2%); a permute run on the fixed source found 76.2%,
  above the old score, so it merged. Shape gains: `eduicbProcessTextPick` 70.5% to 95.7% (a ternary on the
  compare, `c ? y > 5 : y > 3`, not on the limit, which compiles to sbb/and/add and moves the whole allocation),
  `NuHGobjRndrMtxDwa` 76.6% to 84.5% (the shadow loop's own counter `j`), `Camera::CalcPlayerCamera` 75.8% to 78.2%.
  No difference in the other nine. Count unchanged at 6232. With this round the PS2-paired 50-80% band has been
  read through today (73 of 78; the other five are below 50% or were done earlier).
- **Round 19 (2026-12-15): behaviour audits of 58 functions without PS2 code (three workers, `audit.md`) and the
  held fixes retried with permute (one worker, `held.md`).** Five behaviour fixes, all checked against the
  original's code. `CompoundGeom::GetInertiaTensor` did not symmetrise each child's rotated tensor before the
  parallel-axis step (0x5ab7b6; 78.6% to 91.0%). The animation key-6 curve (`V4_JOINT_KEY6`) multiplied in another
  order (rounding; `ANI_SimpleAni3PlayerV4Joint` to exact, its `_Blend` twin too). `NuVecMtxTransformArrayPC`'s
  tail stored `dst[0]` last (differs for an in-place transform). `eduicbProcessGradPick`'s NaN arms (held since
  2026-12-05; permute recovered the score). Shape: `BallJoint::AddConstraints` 72.5% to 92.8% (counted, effective;
  `C` stepped per row as the PS2), `NuPortalWhichRoom` 63.5% to 94.4%. A claimed HingeJoint bug was refuted in
  review: the original drops a store whose slot is overwritten (`PlaneSpace`) before any read. Calibration: the
  game audit passed `Creature::NewDefaultMove`, whose known order bug is still held; audit.md now asks for an
  explicit read-before-write check per local. The other five held fixes did not recover with permute (2000 to
  4000 variants each). 6232 to 6233.
- **Round 20 (2026-12-15): the two lost rounding fixes, and audits of 57 more functions (four workers).** Five
  behaviour fixes, none lowering a score. `Creature::ChooseOpponent` tested the cutscene camera's panning flag
  (+0x2f8) inverted: the original sets an opponent when not panning (`jne` past the block at 0x40cfb7)
  (89.7% to 93.4%). `SplineEditor::Process` returned where the original jumps to a shared tail that still runs the
  auto-generate test (0x52d1f0). Rounding: `PCStencilEllipsoid`'s six dot products and `pz`, and
  `PCRndrDrawItemFaceOn`'s third vertex, where MSVC had shared `u + r` with the fifth (both held since
  2026-12-05; recovered, 69.0% to 76.9% for FaceOn); `NuPartDrawBatch`'s debris height, where MSVC had factored
  `dt` out of the sum. Shape: `PickupManager::Render` 85.9% to 92.8%, `FrontEnd::Process` 81.3% to 86.1%. About 22
  of the 35 game functions at 80-90% had only a token-level pass (carried to round 21). Count unchanged at 6233.
- **Round 21 (2026-12-15): unpaired float sums, the 80-90% band, near misses (four workers).** Two behaviour fixes and
  one exact. `NuSoundPlayStereoV` ended its argument list at a NULL token, where the original's jump table sends
  tokens 0 and 1 to the loop tail and reads the next one (found by comparing the switch tables; today's callers
  pass NULL then END, so no current output changes). `NuDisplayListUpdateSpecial`'s y and z extent rows were
  grouped `(z + y) + x` against the original's `(x + z) + y` (79.3% to 80.6%). Every one of the 61 functions with
  sums fgroup cannot pair was triaged: that was the only rounding difference (about 60 entries are commutations,
  about 170 the tool's limits). `CreatureSet::Update` exact through the PS2's inline `GetNumCreatures`;
  `NuPSFileOpen` 81.5% to 84.0%. No difference in the other 25 engine and 20 game functions at 80-90% (two game
  ones not reached) or the 28 near misses reached. 6233 to 6234.
- **Round 22 (2026-12-15): a switch-table scan, the x87-kept scale factor, near misses, the 60-80% band (four
  workers).** `tools/switchscan.py` (an audit aid) pairs 178 of the original's 179 switch jump tables with ours and
  compares which case values share an arm or fall to the default: it shows round 21's NuSoundPlayStereoV bug on
  the pre-fix build and no other difference (RadarManager::AddBlip's explicit `colour = 0` arms are the default's
  value). An inline row-scale helper taking the factor by value keeps it on the x87 stack as the original does:
  three NewStatus renders effective (94.1% to 97.6% and 98.8%, 97.1% to 98.8%); CreatureManager::ProcessPush (one
  use of its factor) is still open. `ShaderCompilerDictionary::EvaluateCondition` effective (93.4% to 99.8%),
  `ButtonWall::Process` 95.0% to 96.5% through the PS2's `ZOffset`, `GUIList::Render` 93.2% to 94.0%. No behaviour
  difference in the 35 near misses or the 30 of 38 functions at 60-80% read by hand (every compare and paired sum
  SAME). 6234 to 6238.
- **Round 23 (2026-12-15): the nearest misses, the PS2's locals, leftovers (four workers).** Three behaviour fixes,
  all found from where a branch lands. `cbPtlSelGSort` rewrote the sort and its generator pointer when the sort
  chosen was already in use; the original's `je` goes to the epilogue (0x5112a4). `cbPtlGSortMenu`'s null test
  in the original lands on the attach block (0x5196ed), so the menu is attached whatever eduiMenuCreate returns.
  `PCRndrBloom` kept stage 1's factor for stages 2 and 3 through an `f = f` arm, where the original sends them to
  `f = 1.0` (0x55b19c). The first two went exact, the third 64.8% to 65.7%. A scan of the PS2's locals and callees
  against ours (317 functions, 694 leads, mostly inlined vector helpers and compiled-out debug calls) paid once:
  `CreatureManager::Reset` exact with the inline `CreatureMsgCont::Reset` storing in the PS2's order. The
  by-value scale helper keeps the factor only when it is a product; ProcessPush (a difference) is parked.
  `Creature::GenericDamage` 91.7% to 92.3%. 6238 to 6240.
- **Round 24 (2026-12-15): a branch-target scan, the 30-60% band, the PS2's inline members, nearest misses part 2
  (four workers).** `tools/branchscan.py` (an audit aid) aligns each uncounted function with the original and
  lists conditional jumps that land at different aligned places. Run on the pre-fix source, it flags round 23's
  two fixes. It found one new behaviour bug, also found by hand in the nearest-miss set. `cbPtlColMenu`
  attached and placed the colour menu even when `eduiMenuCreate` returned null. The original's null test
  (0x51241e) jumps to the epilogue, past the attach call. It is now exact. This is the reverse of round 23's
  `cbPtlGSortMenu`. About 25 other leads were the same behaviour: jump threading, shared epilogues and dead
  stores. Other gains:
  - `CutSceneManager::CheckProxies`, from effective to exact, through the PS2's `FindCharacterFromAIName` as a
    file-static inline.
  - `edrtlDrawCursor`, 31.1% to 35.6%: each axis line is now its own block, with the inlined RndrDebugLine
    locals.
  - `charbaseRenderInst`, 95.3% to 96.9%.
  - `FPSPlayer::InitRadius` and `Profile::GetLockItem`/`GetLocked`, now inline members.

  No behaviour difference in the other 22 functions read at 30-60% or the other 18 near misses. Permute found
  nothing on 17 functions at 95-99%. 6240 to 6241.
- **Round 25 (2026-12-15): branch-target leads below 90%, near misses at 90-95%, an 85-90% audit (four
  workers).** Two behaviour fixes, both from branchscan leads where the original's target jumps over a whole block:
  - `DebFree` searched `ParticleChunkToRender` for the key's first chunk even when the key had none. A stale pointer
    could then rewrite another entry's debris info, matrix and position. In the original, the null-count `je` at
    0x4e9ca1 skips both loops. It went from 84.2% to effective.
  - `SoundQueue::FillBuffer` cleared the queue's state after every full read. The original clears it only when a
    failed or short read stopped the buffer (`je` at 0x573946). It went from 66.2% to 71.0%.

  Every other lead (at score 6 and up, in 125 functions) was benign. The worker lists of benign patterns are now in
  branchscan's docstring. No behaviour difference was found in the 51 functions at 90-95% or the roughly 25 of 40
  at 85-90% that were read closely. Every shape attempt at 85-95% lowered the score: the residue there is register,
  slot and scheduling. 6241 to 6242.
- **Round 26 (2026-12-15): audits at 80-85%, 70-80% and below 70%, round 25's leftovers (four workers).** Two
  behaviour fixes, both in rtl.c:
  - `edrtlRender` set the far clip only when the near clip was not at the cursor. In the original, both arms rejoin
    at the store (0x4f37eb). It is now exact.
  - `edrtlCalculateBurnout`'s flare clamps compare as the original's do. Once past the step, the original takes the
    target flare at once (`je` at 0x4f2320, `jnp` at 0x4f234e). This mirrors the threshold clamps above it and is
    an inversion in the original's own source; ours stepped toward the target. It was found from a weak nanarm
    "DIFFERENT?" pair.

  No behaviour difference in the 38 functions at 80-90% (checked by tool scans rather than read branch by branch),
  the 14 read by hand at 70-80%, the 20 read below 70%, or the weak branch leads in 22 functions.
  `RadarMap::cropToCircle2`, `FindNextBreak` and `FindBestSplineKVal` were traced in full; the last one's
  regrouping is in an unrolled copy that MSVC generates. Small shape gains: `PuzzleSegmentCompleted` (85.7% to
  87.5%), `NuPartSetRepeatBox` and `ProcessShootable`.

  Rejected: deriving `GUIActionList`/`GUIQueryList` from `GUIWindowList` (`~GUIMaker` 98.3%). The PS2's types
  derive both from `GUINamedList`. The original's `GUIWindowList::vftable` stores are its linker's ICF fold, which
  we turn off (`/OPT:NOICF`). A counting rule for vtables that fold to the same address would need a Fable audit.

  Not reached by hand: 23 of the 70-80% targets and 32 below 70%. 6242 to 6243.
- **Round 27 (2026-12-15): what nanarm could not judge, a join-store check, round 26's unreached audits (four
  workers).** Two behaviour fixes:
  - `ClosestPointsLineLine` had its parallel test inverted. The original returns 1 unless the lines are near
    parallel (`jp` at 0x5a43dd on greater or NaN). Ours returned 1 for parallel lines and computed the second
    contact pair for every other pair. The compare was one nanarm could not parse.
  - `UnlockRoomStuff::Process` cleared the menu-activate flag only inside the `InsideContext == 2` block. In the
    original, every path reaches the clear (`jne` at 0x436d36). Round 26 had passed this lead as benign.

  A sweep of all 574 uncounted functions judged every paired compare SAME. The 102 weak pairs, 91 unknowns and 106
  unparsed compares were then decoded by hand: no other difference.

  `tools/branchscan.py --join` (an audit aid, opt-in) lists stores or calls that the original reaches from two or
  more places, where ours has them on some paths only. It flags round 26's edrtlRender on the pre-fix source;
  59 leads, one real.

  Hand audits found no behaviour difference in the 14 large functions at 70-80% or 17 of the 32 small ones below
  70%. Shape gains: `DrawBezierLine` 70.9% to 93.0% (the out-of-line `VuVec::operator+`'s `this` is the control
  point), `PlaySfxByIdEx` 70.6% to 82.7% (the PS2 lists `float r` twice: two block scopes), `LoadScenes` 64.5% to
  84.4% (stand-in locals removed).

  Precision-only leads, not fixed:
  - GjkRayCast reloads `Tofi` as a float before its loop test.
  - charbaseUpdateInst keeps a field's running value on the x87 stack across a loop.
  - Joint::PlaneSpace's y-z arm.

  6243, unchanged.
- **Round 28 (2026-12-16): PS2 repeated local names, operator `this` operands, nanarm's gaps, round 27's
  leftovers (four workers).** No behaviour difference found. NuMtxMulH now counts: with each product's operands
  written in the original's load order, dfequiv proves it the same code reordered.
  - `tools/nanarm.py` (an audit aid) now:
    - checks a mirrored jump at its arms;
    - cuts ours at its first int3;
    - pairs the unparsed select compares that reccmp aligned;
    - reads `test cl, ah` when cl is known;
    - judges `twice` from a hoisted integer test.

    The pre-fix ClosestPointsLineLine comes out DIFFERENT (arms) at 0x5a43dd. Over the 574 uncounted functions,
    unparsed compares fell from 106 to 14, and none came out DIFFERENT.
  - Out-of-line VuVec operator calls (141 in the uncounted functions): no `operator-` call has its operands swapped,
    and there is no out-of-line `/` or Cross. DrawBezierLine 93.0% to 94.3%, ClipFeatures 75.6% to 77.2%.
  - PS2 local names listed more than once: 165 leads in 157 functions, 99 tried, 2 raised the score.
    PickupManager::Process 91.2% to 91.9% (five block-scoped `i`). A ProcessBullets change (64.5% to 67.4%) was
    rejected in review: one of its three `Result` blocks read the hit normal from a fresh, uninitialised RayResult.
  - The 12 functions round 27 only skimmed, read in full: no behaviour difference. ClosestPointOnTriangle's 10th
    `jp` lands on the same block in both. BoxGeom::SqrDistance 67.2% to 87.9%, CapsuleGeom::GetMinMax 63.3% to
    88.8%, DrawButtonText 69.6% to 79.4%, ClosestPointOnTriangle 67.5% to 73.9%.
  - Precision-only leads still open, with no source form found:
    - GjkRayCast's `Tofi` reload;
    - charbaseUpdateInst's loop-kept value (a float local stored after the loop lowered the score);
    - Joint::PlaneSpace's y-z arm.

  6244.
- **Round 29 (2026-12-16): dfequiv's different-forms functions, calls per arm, struct temps, round 28's loose
  ends (four workers).** No behaviour difference found.
  - `LevelManager::FindPuzzles` is exact. GenerateBioSpline is now written in each arm of the `"Closed"` test,
    where it was called once with a `? 1 : 0` argument. tools/callsets.py found no other callee whose call count
    differs in this way, and no callee that one side calls and the other does not, apart from inlined helpers.
  - dfequiv's 42 proven, different-forms functions: none turned. The written product operand order does not move
    the MtxMul family's `fld`/`fmul` order. About 20 were not reached; most have the same forms.
  - 15 single-use struct temps folded: none raised the score.
  - ProcessBullets keeps its one `Result`: the original passes one slot to every cast.
  - nanarm's 2 UNKNOWN (order) and 14 unparsed compares, decoded by hand: all the same.
  - eduiRenderGradBox 67.2% to 69.7%.
  - Lead: CalculateRightIntersection carries a commented dead store, `t = cnx3to2->xzdist`, which steers a register
    parameter. It is behaviour-neutral (t is overwritten before any read), but it is not the original's form unless
    the original has the store.

  6245.
- **Round 30 (2026-12-16): near misses no one had read by hand since round 19, with rounds 24-29's levers (four
  workers, 101 functions at 90-99%, about 65 reached).** Five exact:
  - NuFileAlign: the inlined NuMemFileWrite with no `left` local.
  - GUIWindow::Draw: `colprev = stylecol` before the flash, as the PS2's `style_col_prev` is.
  - CreateFogEdMenu: `(unsigned short)(x >> 16) & 0xff` for the third byte.
  - NuDisplayListRndrSpecial: the selection split on the table, so a test is emitted twice.
  - DebrisRenderToTarget: the original calls `NuTexTypeFlag(x, 0)` and `NuTexReserveEx(y)`, so one `add esp,
    0xc` cleans up both. The PC ReserveEx never reads its second parameter.

  SpecialObj::SpecialObj counts as effective: with a row pointer local, it is the original's code apart from the
  folded NuMtxCopy call. Raised: NuGHGFixup (typed records), ButtonWall::Process, Action_FollowSpline.

  No behaviour difference of ours found. Two questions for Chris (Needs from Chris):
  - DynoScene::RayCast's original reads `ClosestBody` uninitialised on its no-hit path. (Corrected 2026-12-22,
    equivalence phase e09: a misread. The original zeroes it at 0x598f5a, a store issued among a call's pushes,
    so its `[esp+0x28]`, four pushes down, is the slot `[esp+0x18]`. With the store after `Result.Tofi` RayCast is
    exact.)
  - CalculateRightIntersection keeps a dead store that is not in the original (a stand-in). Removing it costs the
    counted CalculateIntersection, 100% to 27.7%.

  Most of the residue left is a stack-slot permutation that declaration order does not move, register choice,
  load-modify-store forms or reccmp naming artifacts.

  6251.
- **Round 31 (2026-12-16): argument counts per call, and three more near-miss passes (four workers, about 80
  functions reached).** No count change and no behaviour difference.
  - Argument counts: 27.5k call sites compared on each side. Where the count can be read reliably (the pushes
    equal the cleanup), every callee takes the same count on both sides, apart from the documented
    register-convention helpers. DebrisRenderToTarget was a one-off.
  - Near-miss passes: round 30's 29 leftovers, round 24's and 25's 31, and the top 30 of the 85-90% band.
    Credits::Process went from 89.2% to 89.7% (campos set member by member in the original's order), and
    GenerateDynamicEllipse_ from 94.4% to 94.7% (a statement swap permute found).
  - What blocks them is mostly register and slot permutations; the original reloading `ai` where ours keeps it;
    MemoryBuffer's constructor store order, which three functions share (reordering it for one costs the
    others); and value folding (GenericDamage's final return).

  6251, unchanged.
- **Round 32 (2026-12-16): one long pass on each of four large near misses (four workers, about 2.5 hours
  each).** One behaviour difference fixed, a rounding difference in FPSPlayer::ProcessMove. No count change.
  - AIMoveToDestination went from 91.4% to 95.3%. Its tail now has the PS2's shape: the PS2's
    `used_intersection` reused as a flag in place of a goto, `goalr = X; return` written in each arm, and the
    node chain's arms all setting `node` before `dir`.
  - FPSPlayer::ProcessMove went from 87.0% to 91.2%.
    - The fix: the AngMomY product chain is parenthesised into the original's order. MSVC had regrouped the
      unparenthesised chain.
    - Shape changes: Scale in a block of its own, so later block-scope floats share its slot as in the
      original. The stand-in locals SideSum and SpeedSqr are folded into MaxTurn and f, the original's slots;
      each reuse comes after the old value's last read. One more product fix lowers the score and is held for
      Chris.
  - Help::ProcessHints (96.6%) and AISysGetPathPos (97.7%) did not move.
    - ProcessHints: writing any of its three remaining places the original's way swaps two registers across the
      whole function (82-84%). The three-way version is held in build/scratch/held/ProcessHints.diff.
    - AISysGetPathPos: only one inline site's tail merge, which runs the other way from the original's, stops
      dfequiv proving it same_code. No source lever was found in 71 variants and about 400 permute shuffles.
  - Builds stalled for about 25 minutes on tools/jobslot's 6 GB memory gate while one worker's permute run held
    4.6 GB.
  - Smoke passed, with coverage 2818.

  6251, unchanged.
- **Round 33 (2026-12-16): float product grouping, and three more long passes (four workers).** One behaviour
  difference fixed, and four functions raised. No count change.
  - **Product grouping.** MSVC 7.1 flattens an unparenthesised chain of `*` and `/` and multiplies it in x87
    rank order. A parenthesised subexpression is a unit and keeps its grouping. tools/fgroup.py's new
    `--products` flag judges each chain of three or more factors, including those under an `(int)` cast. It
    checked the 569 uncounted functions: 893 products paired, 3 DIFFERENT.
    - FPSPlayer::Jump is fixed, `(Sxz / Time) * DAT_006059e8` (88.4% to 89.0%).
    - NuWindUpdateArray's three fixes are held for Chris (they lower its score).
    - The third is ProcessMove's case, already held.
    - 587 products could not be paired, because the code around them differs too much. That is a coverage gap.
  - LoadingScreenLoop_NewStatus went from 87.9% to 99.5%.
    - The memset of NewStatWindow became a 15-trip loop of NULL stores, which MSVC unrolls into the original's
      separate stores.
    - The two backdrop draws became the PS2's RenderLoadingBackground, as a `static __inline` helper with its
      locals.
    - The zero stores now follow the PS2's order.
    - Left: one store the original sinks. dfequiv calls the exchange a conflict.
  - GenWeapon::ProcessFire went from 87.3% to 96.2%.
    - VuVecMagOut is defined before ProcessFire, as a static copy of player.cpp's, so MSVC sees which registers
      it preserves. The original's /OPT:ICF folded the copies; player.cpp's definition keeps the marker.
    - The PS2's `v0` pointer local.
    - The normalise written in each arm in place of a goto.
    - 1/Dist in a block-scope local.
  - AddVariableShotDebrisEffectTimed5 went from 91.2% to 93.1%. The NuVecAddScale scale is computed into a float
    local first, as the original's temp slot shows.
  - Smoke passed, with coverage 2817.

  6251, unchanged.
- **Round 34 (2026-12-16): a scan for registers kept across calls, LoadingScreen.cpp, and two long passes (four
  workers), plus an audit.** One more function counts, on an assumed declaration.
  - **LevelManager::RegisterShootableSingle went from 87.1% to 100% (effective).**
    - The long pass took it to 97.9%: the PS2's locals (RigidSys, and IRigidSys twice as two variables), no
      stand-in ICut or Pos, the room lookup as two arms MSVC tail-merges, and fields stored in the PS2's order
      (3.5 points).
    - What was left was two debug counters, the PS2's AMENDED and AMEND. The original increments each with an
      adjacent load/inc/store in an arm of its own, where a plain write-only counter is `inc [mem]` in the
      original too.
    - An independent Fable audit admitted both as probably volatile, on the standard of the existing probable
      entries. The function is listed in tools/assumed.csv.
  - **The kept-register scan** looked at 6456 calls in the 569 uncounted functions and found 2 real leads. Both
    callees are inline functions MSVC emits after their callers, so the lever does not reach them. Round 33's
    ProcessFire was a one-off.
  - **LoadingScreen.cpp and Action_EngageOpponent** did not move.
    - NewStatus's last zero store, like MainIntro's, is stored separately from the zero-fill loop's register.
      No source form gets both the position and the register.
    - EngageOpponent's residue is the original's entry zero register. Dead initialisers can't create it.
  - Smoke passed, with coverage 2818.

  6252.
- **Round 35 (2026-12-16): the unpaired float products, and three long passes (four workers).** No count change
  and no behaviour difference.
  - **Products.** tools/fgroup.py --products now carries the x87 stack through a forward jump. Over the
    uncounted functions, unparsed products fell from 1245 to 184 and paired ones rose from 894 to 1119. The 587
    left unpaired in round 33 were paired by a script and by hand, and all have the original's grouping. Only
    the two held cases differ.
    - Leads where a product is stored and reloaded on one side only (TerrainCharacter::Move, DynoTri::SqrDistance)
      do not change values in game. The game creates its D3D9 device without D3DCREATE_FPU_PRESERVE, so D3D runs
      the x87 at single precision there. A product's grouping still matters.
  - **Long passes:**
    - LevelManager::ProcessShootable went from 87.3% to 89.3%: the PS2's Delta local, used, gives the original's
      frame, and a ternary flag gives its shared branch.
    - FPSPlayer::Initialise went from 88.0% to 88.8%: two locals scoped to their block, so another block's local
      shares their slot.
    - MapRoomStuff::Process went from 85.4% to 85.9%: Dir scoped to its two blocks. The move regrouped a flat
      sum, which fgroup caught, and it is parenthesised back.
    - Three changes closer to the PS2 lower MapRoomStuff's score through diff alignment and are held.
  - Smoke passed, with coverage 2818.

  6252, unchanged.
- **Round 36 (2026-12-16): near misses with few real differences (four workers, 43 functions).**
  tools/difftriage.py listed 47 uncounted functions at 93-99.5% with six or fewer `other` pairs; 43 were worked
  with rounds 32-35's levers.
  - ShaderCompilerBase::CompileEffect is now exact (96.5%). A store before an if/else, written at the head of
    each arm instead, is hoisted back by MSVC to the original's place.
  - The other 42 did not move. What is left in them:
    - register and slot choice;
    - scheduling;
    - reccmp naming artefacts;
    - the static-callee register-parameter choice;
    - the documented unsolved forms: an `or`/`inc` read-modify-write on memory, and a value loaded into ecx,
      tested, then copied to eax for a push.
  - Three are proven equivalent but differ in instruction forms, so they are not counted.
  - Smoke passed, with coverage 2819.

  6253.
- **Round 37 (2026-12-16): functions at 50-75%, behaviour first, then structure (four workers, 19 functions).**
  The targets had PS2 ground truth and almost no notes.
  - No behaviour difference was found in any of the 19.
  - AISysProcess is now exact (70.4%):
    - a named int for the converted heading restores the original's argument read order;
    - two fields are read through the loop's pointer, as in the PS2.
  - NuAnimBuffEvaluate_3 rose from 55.2% to 88.6%:
    - a file-local `__forceinline` copy of NuMtxCopy's body at the two identity copies, which the original
      inlines while still calling NuMtxCopy for the orient copy;
    - the original's order of statements and of the frame.
  - ToyResidentManager::WeaponJointFunc rose from 71.4% to 85.9%. Its stand-in floats are members of the
    PS2's VuVec locals.
  - CutSceneManager::LoadCutScenes rose from 59.3% to 73.3%: `flag = 0; if (c) flag = 1;` in place of an
    if/else.
  - Two smaller gains: Action_StrafeAttack 62.5% -> 64.75% (stand-in copies of globals) and AIScriptProcess
    57.2% -> 59.6%.
  - Eleven are register and slot choice that no permute run moved.
  - Two side scans:
    - Sites where the original inlines NuMtxCopy and we call it, or the reverse: three are left.
    - Locals our source has that the PS2 lacks, kept to functions whose locals mostly match the PS2's: 96
      functions, which round 38 works.
  - Smoke passed, with coverage 2820.

  6254.
- **Round 38 (2026-12-16): stand-in locals (three workers, 17 functions), and 50-75% structure (one worker,
  five).** A scan (build/scratch/standin/scan.py) listed, for functions whose locals mostly match the PS2's,
  the locals our body has that the PS2 entry lacks: 96 functions.
  - Most of the listed extras turned out to be real:
    - hoisted pointers, which the original computes with `lea` before a loop and holds in a register;
    - the original's separate matrix slots;
    - PC-only code;
    - the PS2's locals under other names, now renamed by stdump slot and role.
    Removing a real one costs 1 to 50 points.
  - The real stand-ins were pure aliases and copies. Removing them gave the same code, verified by comparing
    the disassembly before and after.
  - Gains, none of them new matches:

    | Function | Before | After | Change |
    |---|---|---|---|
    | SpineResidentManager::ProcessLink | 57.1% | 65.0% | early return as `N < 2`; offset pointers before the inlined copies |
    | FPSPlayer::DropLegoPickups | 64.6% | 68.2% | the PS2's `pm1` pointer flips the x87 operand order |
    | LevelManager::PuzzleSegmentCompleted | 87.5% | 89.7% | |
    | LevelManager::FindShootable | 80.0% | 81.0% | a memset of the adjacent zero run |
    | TargetManager::HitTarget | 82.8% | 83.15% | |
    | PickupManager::Process | 91.9% | 92.1% | `1.0f / x` at each use in place of a hoisted reciprocal |
  - No behaviour differences.
  - Smoke passed, with coverage 2820.

  6254, unchanged.
- **Round 39 (2026-12-16): functions under 50% (three workers, 29 functions) and the stencil frame gap (one
  worker).**
  - Four new exact matches:
    - **xChAttribEndCharacter (0x4038b0), 0% -> exact.** This was the wrong function. It is the PS2's
      two-parameter config handler, and the original's ENDCHARACTER and END table entries point at it (read
      from the exe).
    - **GUI_MoveLvlSel, 42% -> exact.** The dead x87 accumulator loop accumulates into the static LvlSelPos, as
      in the PS2.
    - **rtlApplyModifiers, 40% -> exact.** The sums are written on the struct field, not through a pointer
      local.
    - **cbEffectRename, 47% -> exact.** It uses the CRT strlen.
  - Other gains:
    - **Joint::PlaneSpace, 43% -> 69%.** It now uses the original's arm order and `VuVec::Set` stores. The
      worker held it for spill rounding; it was applied under round 35's single-precision standard.
    - **PCStencilCylinder, 48% -> 54%.** The 0x194 frame gap is a 0x200-byte block of NUVEC4s holding the
      transform vectors, kept whole because its members are passed by address. Its type is unknown, and the
      source says so. PCStencilEllipsoid's version is held (it lowers that function).
    - Three smaller rises.
  - **One behaviour fix, found in review.** The stub Action_OverrideAnimation (0x55baa0) returned 0. The
    original's code there is `return 1`, which the Print and OverrideAnimation action entries point at. In our
    build, a 0 holds the script on that action every frame. Hooked runs were never affected.
  - Smoke passed, with coverage 2820.

  6258.
- **Round 40 (2026-12-16): functions at 50-65% not worked since round 36 (four workers, 42 functions).**
  - Six gains, each from one cause, and none changes behaviour:
    - **Creature::FindHiddenNode, 62% -> exact.** A node pointer walking the path (the PS2's `node` local), the
      `VuVec(float *)` constructor, and a plain `while` for the list shift.
    - **FollowAPIObject, 52% -> 98.7% (effective).** The gotos became else-if arms that each set the mode and
      target, which MSVC merges into the original's shared tail. One chain is re-read through `apiobj->ai`, as
      the original reloads it.
    - **LevelManager::CalcLevelProgress, 62% -> 94%.** The PS2's shape: `Spline + 1` in the test, and the
      increment only on success.
    - **Creature::RoodakaMoveAnim, 51% -> 69% (dfequiv: the same code).** It uses `VuVec::Set` and `Dot`.
    - **ShaderCompilerBase::ParseFile, 63% -> 86%.** The length became a local, where the parameter was
      reassigned. The worker set this aside as a line-number artefact; review found the first 0x6e bytes newly
      matching.
    - **eduicbProcessGradPick, 56% -> 84%.** The clamp stores the sum and then compares the bound against it.
  - EdDrawSphere's stand-in removal is held: it lowers the score, and it is not a behaviour fix.
  - The engine group's 13 functions are all register or slot choices, or documented dead ends.
  - Untouched frame slots the PS2 doesn't explain: 16 bytes in DrawSpline and in ProcessCreatureSFX, and 4 in
    GUI_WordWrap.
  - Smoke passed, with coverage 2820.

  6261.
- **Round 41 (2026-12-16): functions at 65-72% not in any worker list since round 32 (four workers, 42
  functions).**
  - **Three new exact matches:**
    - **NuRndrInitDefaults and NuRndrEndScene**, which share one inlined body. The memset's position among
      the scalar stores decides where the shared constant is loaded.
    - **NuGobjDestroyAll.** The inlined NuGobjDestroy reads `geom` before `faceon`.
  - **One held behaviour fix, recovered.** Creature::NewDefaultMove passed uninitialised x and z for its
    movement target: the permuter's order bug, held since 2026-12-05 because restoring the order cost 0.6
    points. Written as `Target2 = LocalMoveDir * Speed`, the fix *raises* the score from 69.7% to 72.9%. The
    original's code is the inline `VuVec::operator*`'s temp and copy (0x40e4ef-0x40e54d), so the form was the
    lever, never the order.
  - **Other gains**, none changing behaviour:
    - NuRndrSetSpecularLight, 67% -> 84%;
    - PCRndrBloom, 66% -> 79%: the original's entry stores show which locals have initialisers;
    - FPSPlayer::Render, 71% -> 73%: the PS2's HitFlash local;
    - RenderEllipse, 66% -> 72%: the PS2's `lp`/`lp2` loop variables;
    - PC_SHADER_MATERIAL_FILTER_VIEW::Initialize, +0.5. Its held `f & 0x10` fix stays held.
  - The small game functions (ten) are register roles only.
  - Smoke passed, with coverage 2822.

  6264.
- **Round 42 (2026-12-16): the held behaviour fixes (one worker, six functions) and functions at 72-80% not
  worked since round 32 (three workers, 35 functions).**
  - **A second held fix recovered.** DynoTri::SqrDistance's Q.z grouping now matches the original, and the
    score rises from 82.1% to 87.2%. The original computes Q with the inline VuVec operators
    (0x5a1e62-0x5a1f9d), so the source is now `VuVec Q = A + ab * v + ac * w`. MSVC evaluates the right operand
    first, which gives `ac*w + (ab*v + A)` in every component.
  - The other five stay held. Their best correct forms are all below today's scores; the details are under
    Needs from Chris.
  - **Other gains**, none changing behaviour:
    - BoxGeom::SupportPoint, 76% -> exact: two float temps plus a direct store of the third component.
    - MenuUpdateCardWarning, 74% -> 96.8% (effective): a switch whose cases break into a shared tail.
    - LevelEditor::Load, 73% -> 86%: the editor MemoryBuffer constructor zeroes MemPtr and MemEnd, the first two
      words, as the original's stores show.
    - NuGHGFixupGobj, 76% -> 83%.
    - GUI_DrawGoldModeBar, 77% -> 78%.
  - **Leads for later:**
    - RenderPuzzle's first loop is `while (puzz) { if (puzz == PuzzleRef) break; ..}`. That hunk becomes exact,
      but one register moves.
    - GUIText::Draw wants the PS2's locals (its frame is 4 bytes larger).
    - HingeJoint::ConnectBodies reads `this->Body1`/`Body2`. Code that looks closer scores lower.
  - Smoke passed, with coverage 2823.

  6266.
- **Round 43 (2026-12-16): leads from round 42 (one worker, seven functions) and functions at 80-85% not worked
  since round 32 (three workers, 36 functions).**
  - **Two new exact matches:**
    - **ToyResidentManager::LoadFixPirakaMaterialScene**, 82% -> exact. A stand-in `flags` local the PS2
      doesn't list was removed.
    - **FindNextBreak**, 83% -> exact. The later tests in the `||` chain re-read `txt[start]`, which stops MSVC
      jump-threading past them.
  - **Other gains**, none changing behaviour:
    - **GUIText::Draw, 75% -> 93%.** Three changes, all from the PS2:
      - `numlines` counted down, sharing one slot;
      - the terminator walker doubles as the result pointer;
      - a block-scoped named `ratio * 16` temp.
      The frame is now the original's 0x78.
    - FindNearestBreak, 83% -> 88%.
    - ConvexMesh::Render, +1.
  - **The engine group's twelve are unchanged:** loop rotation, a held register value, a count stored after the
    loop.
  - **RenderPuzzle and HingeJoint::ConnectBodies stay open.** RenderPuzzle's `while` form coalesces the wrong
    pair of values. HingeJoint's store order is not set by the source: all 24 orders were tried.
  - Smoke passed, with coverage 2823.

  6268.
- **Round 44 (2026-12-16): functions at 85-90% (four workers, 48 functions).** The matrix-multiply copies and
  build/scratch/commuted.txt's functions were left out: they differ only in product operand order, which awaits
  the counting-rule decision under "Needs from Chris".
  - **Six new exact matches:**
    - **NuRndrFlushPrims**, 85% -> exact. Both batch loops index `debris_batches[i]` at each use in place of a
      pointer-to-element local, which had biased MSVC's induction pointer onto the first field it touched. The
      `pc_effects[1].effect` read moved after the early return, as in the original.
    - **WeaponResidentManager::ProcessAnims**, 85% -> exact. It calls the PS2's MoveIdle, MoveConstract and
      SetAnim, which the PC inlines: they are now inline members, in place of stand-in locals.
    - **ToyResidentManager::ProcessCharInst**, 85% -> exact. Eight row-pointer stand-ins were removed, the two
      that stay are declared at first use, and the PS2's `DeltaAngY` float was added.
    - **FPSPlayer::ProcessHealthPulse**, 88% -> exact. Its three cutscene tests are the PS2's inlined
      CutSceneManager::CinematicInProgress, now a file-local `__forceinline` helper.
    - **GUI_GetNumHelpLines**, 87% -> exact (the PS2's `for` loop), and **Creature::NidhikiMoveAnim**,
      88% -> exact (one return).
  - **Three new effective matches:** PropertyTool::ProcessMenu (88%), SplineEditor::DrawBezierSpline (87%) and
    CapsuleGeom::GetMinMax (89%), all from PS2 locals and VuVec's own operators.
  - **Other gains:** Action_BohrokLaunch 85% -> 89% (`operator+=` of the temporary), RegisterShootable and
    CollideWithContextCamera +1 and +0.4 (two independent stores in the original's order).
  - **No behaviour differences** were found in the 48 functions, and nothing was held.
  - **LoadFixPirakaGoldMaterialScene went from exact to effective** without a source change: its `| 0x428000`
    shader-flags constant now equals Creature::DefaultAttack's address in our build, and reccmp names it so.
    It is still counted.
  - **Leads for later:** GetManifoldSphereEllipse (the original keeps RadSum on the x87 stack; the PS2 lists
    `Manifold` and `Depth`), BoxGeom::SqrDistance (`D` is the expression temp and `s` its copy),
    DrawLinearSpline (its Pt4 copies may gain through `VuVec::operator=`), MusicChangeAllowed (the PS2's inlined
    CinematicInProgress gives the original's layout but a 2-byte zero return where the original has 4).
  - Smoke passed, with coverage 2827.

  6277.
- **Round 45 (2026-12-16): functions at 90-95%, last read by hand in round 30 (four workers, 49 functions).**
  Same exclusions as round 44.
  - **Four new exact matches:**
    - **PicInPic::FindPipWindow**, 91% -> exact: the PS2's one `Window` local, set before the `Id` test, and the
      free-window search inline (GetFreeWindow's body).
    - **FPSPlayer::ProcessCharacters**, 91% -> exact: `SetupCharacterFromSlot(GetNextCharacterSlot())` written in
      each arm that takes the next slot, in place of one shared call after them.
    - **Action_HideFromPlayer**, 92% -> exact: a local the PS2 doesn't list removed, and an inner `return 0` that
      falls to the same final return.
    - **DownloadManager::Initialise**, 91% -> exact: the PS2's inlined FaceResidentManager::InitialiseOnce.
  - **Four new effective matches:** Creature::TargetDamage (one store's position), GUI_DrawHitZone (a local the
    PS2 doesn't list), GUI_DrawTempNeedle (one read's position) and LevelEditor::DrawInfoText (the row counted
    in eighths, as in the sibling DrawButtonText).
  - **No behaviour differences** were found in the 49 functions, and nothing was held.
  - **The engine group's thirteen are unchanged:** register choice, `inc mem`, loop rotation and jump-table arm
    placement.
  - **Leads for later:**
    - The inline Memory::Alloc keeps the pool head and the block in one register, where the original uses two.
      It affects RigidBody::SetSpecial, DynoScene::AddShape, CompoundGeom::Clone and AddAgent.
    - FPSPlayer::FPSPlayer needs Creature as a real base class (the PS2 declares `FPSPlayer : Thing, Creature`).
  - Smoke passed, with coverage 2829.

  6285.
- **Round 46 (2026-12-16): functions at 95-100% (three workers, 36 functions) and leads from rounds 44-45 (one
  worker, seven functions).** Same exclusions as round 44.
  - **A behaviour fix: PCRndrDrawItemInstanced** (95.1% -> 95.7%). The per-matrix alpha now goes to `v[3]`, the
    fourth float of the vector passed as ALPHAANIMUV. The original initialises that vector to 0, 0, 0, 1.0 and
    stores the alpha over the 1.0 (0x55a7fc). Ours wrote `v[0]`, so the alpha component stayed at 1.0.
  - **Three new exact matches:**
    - **LevelManager::FindEdgeCollision**, 95% -> exact. The PS2 lists `i` twice, so the last loop has its own
      block-scoped counter, and that sets the original's whole slot layout.
    - **NuGHGCreateTextures**, 98% -> exact. The texture table is indexed at each use, in place of a walking
      pointer and a saved start.
    - **DynoScene::AddAgent**, 90% -> exact (it already counted as effective). This is the PS2's single else-if
      chain over the two islands.
  - **Two new effective matches:** BoxGeom::SqrDistance (88%; the PS2's `s` and `D`) and
    CutSceneController::Process (97%; a store, then the same element read back).
  - **Other gains:** Action_FollowSpline 96% -> 99% (reference locals declared after the early tests) and
    GetManifoldSphereEllipse 86% -> 89% (the PS2's `Manifold` and `Depth`).
  - **The inline Memory::Alloc residue is a source-level dead end.** The original keeps the pool head in eax and
    the block in ecx. About fifteen forms of Alloc all compile to one register, or move the layout and lose
    more. It costs RigidBody::SetSpecial, DynoScene::AddShape, CompoundGeom::Clone, GetManifoldSphereEllipse and
    probably BoxGeom::Clone and SphereGeom::Clone.
  - **Leads for later:**
    - LevelManager::CollideAbilityTrigger: the PS2 lists `i` and `j` twice, and block scope was not tried.
    - SplineEditor::DrawLinearSpline (49%): the frame is 0x6c against 0x68, and the original recomputes
      `pnts[a]` after the EdDrawCircle call where ours keeps it in edi.
  - Smoke passed, with coverage 2832.

  6289.
- **Round 47 (2026-12-16): functions whose PS2 entry lists a local twice or a `this` of another class (three
  workers, 38 functions).** build/scratch/ps2scan.py found 141 uncounted functions with these signs. The
  targets were the 38 at 85% or more whose signs looked meaningful.
  - **The signs were mostly noise.** In most entries the repeated names belong to helpers the PS2 inlines and the
    PC calls out of line (CalcSplineAndIndx, TriggerLoadingPtl, charbaseGetEntryAnims, SelectNextFog), to inline
    vector operators, or to block locals our source already scopes. Scoping the repeated counters in
    edrtlDrawRTLInfo and AmbSfxMgr::Display changed nothing. The gains below came from the usual method.
  - **One new exact match: UpdateMenu**, 96% -> exact. Its last 24 field stores are in the PS2's order, which is
    the struct's field order. The original's x86 order had been recorded as a dead end.
  - **One new effective match: ToyResidentManager::RenderCharInst**, 92% -> 99%. It has one material call per
    arm, in place of a selector variable followed by one shared call.
  - **Other gains:**
    - Creature::GenericDamage, 92% -> 98%: `goto done` to one final return.
    - DebrisDrawCalculateClipBoxes, 94% -> 98%: the PS2's operand order in three sums, with the grouping kept.
    - edrtlProcFog, 88% -> 90%: the PS2's `result` local for a clamp.
    - ButtonWall::Process, 97% -> 98%: a flattened `if` whose else re-tests the complement.
    - eduiMenuProcess, 92% -> 93%: a local the PS2 doesn't list removed.
  - **No behaviour differences** were found, and nothing was held.
  - Smoke passed, with coverage 2833.

  6291.
- **Round 48 (2026-12-16): larger functions at 90-100% not in a worker's list in rounds 44-47 (four workers,
  46 functions, 432 B to 6.5 KB).** Before the round, Chris approved a plain `nix-collect-garbage`, which took
  /nix/store from 77% to 27%. The dev shell is rooted by direnv and survived.
  - **A behaviour fix: FPSPlayer::Process**, 93.5% -> exact.
    - The silver-canister and Zamor HUD windows open only when `LevelSetSlot[LevSlot] != 8`. The original
      compares with ebx = 8 (set at 0x4996a2, tested at 0x499765 and 0x49978d), and the PS2 compares with 8 too.
      Ours compared with 0.
    - The rest of the gap came from a local the PS2 doesn't list (`Avail`), which had taken the registers the
      original uses for its constants.
  - **Two more new exact matches:** RGBtoHSV (93%; the PS2's `delta` local in place of an overwritten `minv`)
    and EdClass::SerialiseObject (90%; a ternary for the fallback size).
  - **One new effective match:** DynoScene::LoadFromDynoBlock2 (94%; a for-scoped `i` in each loop, since the
    PS2 lists `i` twice).
  - **Other gains:** LoadLevel 94% -> 97% (a call per arm, no `GuiName` local), eduicbProcessTextPick 96% -> 98%
    (nested ifs in place of a compare ternary) and Creature::ChooseOpponent 93% -> 95%.
  - **Most of what is left in these functions is slot or register permutation.** Declaration order, block scope
    and statement order didn't move it. In Action_PlayCutscene the slots moved when the code read a different
    variable, which suggests use counts drive MSVC's slot order.
  - Smoke passed, with coverage 2835.

  6295.
- **Round 49 (2026-12-16): functions at 80-90% not in a worker's list since round 40, and larger gameapi
  functions (four workers, 48 functions, 176 B to 3.7 KB).**
  - **Three new exact matches:**
    - Action_Wait (81%): `c += 11` passed to both calls, and one shared zero store for `waittime`.
    - MenuDrawControlText (90.5%): the partial sums stored into x and y before the backdrop product is added.
    - VFX_SaveData (93%): a `__forceinline` field-order matrix copy, the PS2's inlined `VuMtx` assignment, in
      place of 16 hand-permuted stores.
  - **Other gains:**
    - Creature::RoodakaMove 83% -> 91%: `VuVec vSource = GetFootPos();` at its declaration, so the call writes
      the return slot, with a sibling local moved into the block where the PS2 lists it.
    - ToyResidentManager::WeaponJointFunc 86% -> 89%: the original's sum grouping and the PS2's row pointers.
    - PickupManager::LaunchDynLegoBlock 84% -> 88%.
    - GUIMaker::GUIMaker 91% -> 94%: a plain struct copy, dropping overrides that wrote the values it already
      held.
    - WithinConnection 84% -> 87%: the first arm's own compare tail.
    - eduicbProcessSlider 84% -> 86%.
  - **No behaviour differences.** One worker held VFX_UpdateSystems' float-rounded difference as a behaviour
    fix. It is value-neutral, since the game runs the x87 in single precision, and it is kept as a shape note
    (build/scratch/shape/), as is ProcessContextMovement's arm swap to the original's layout (80.8% -> 57.1%).
  - **The levelmgr.cpp group gained nothing.** In 2.5 hours it worked five functions: a biased walker, merged
    bitfield stores (all 120 store orders tried), and the arm swap above. Seven were not reached.
  - Smoke passed, with coverage 2835.

  6298.
- **Round 50 (2026-12-16): functions at 70-90% not in a worker's list since round 40 (four workers, 46
  functions, 64 B to 4.9 KB).**
  - **LevelManager::ResetPuzzle**, 82% -> effective.
    - Its second segment loop follows the `if (endSeg != NULL)` block instead of sitting inside it.
    - The rig walk is a `for` that loads `icut->irigids->irigids` before testing the count. That is the
      original's read order: ours skipped the load when the count was 0, and the loop runs exactly as before.
  - **Large gains with no behaviour difference:**
    - FPSPlayer::Terrain 73% -> 93%: a pointer local declared after the matrix copy, and one shared restore.
    - GUI_GetLevelInfo 78% -> 93%: indexing by the static the original reloads after each call.
    - Creature::ResetDynamicCreature 79% -> 93%: a zero run as a `memset`, and `VuVec X = v` at the
      declaration.
    - CollideTerrSegmentCache 81% -> 89%: one flag store placed before a copy, as in its sibling arm.
    - Creature::UpdateAiJump 72% -> 79%: `Nrm + Up` with the PS2's block-scoped `Up`, giving the original's
      frame.
    - FindContextMovement +2.9, PuzzleSegmentCompleted +1.7, FindBestSplineKVal (6 arguments) +1.3,
      SolveConstraints +0.5.
  - **LoadFixPirakaGoldMaterialScene went from effective to exact** when a coincidence ended: an immediate
    had equalled another function's address and was printed as its name.
  - **Three workers handed back after 10-16 minutes of a 2.5-hour budget, believing it spent.** Sent back, one
    found 28 more points (Terrain, UpdateAiJump) and the other two little or nothing. Round 51's prompts have
    workers check the clock.
  - **Locals the PS2 doesn't list were real temps here:** removing them (rtlApplySetScaleLoop's `dy`, `dz`;
    UpdatePartEmits' `rx`, `ry`, `rz`; FindBestSplineKVal's `AlongX`, `AlongZ`) lowered the score.
  - permute.py found nothing in any of the six levelmgr.cpp functions it ran on.
  - Smoke passed, with coverage 2836.

  6299.
- **Round 51 (2026-12-16): the last functions at 50-80% not in a worker's list since round 40 (four workers,
  40 functions, 240 B to 6 KB).**
  - **A behaviour fix: MeshGeom::Render**, 55% -> exact. It now passes the normal advanced in place by the
    triangle's midpoint, with `w = 1`, as the original and the PS2 do. Ours passed a separate tip vector whose
    `w` was never set.
  - **Large gains with no behaviour difference:**
    - AIPathNodeDistanceToPathNode 64% -> 97%: statement order.
    - Action_SetHealth 52% -> 85%, Action_FaceDirection 65% -> 83%, Action_StrafeAttack 65% -> 71%: the
      parameter-name pointer advanced in place at its call argument (`pC += 1 + NuStrLen(..)`). Sixteen more
      such sites remain in gameaiscript.cpp.
    - Action_GoToOrigin 56% -> 82%: a field path in place of a pointer stand-in, the PS2's `goalrange`, and
      one shared `return 0`.
    - GenWeapon::Render 61% -> 80%: three float stores in place of a chained int-cast copy.
    - NuPartSetRepeatBox 56% -> 73%, ContactJoint::AddConstraints 62% -> 69%, MeshGeom::GetMinMax 50% -> 54%,
      and three smaller ones.
  - **LoadFixPirakaMaterialScene went from exact to effective** with no change of its own: an immediate now
    equals a function's address in our build and is printed as its name. It stays counted.
  - **Every worker handed back at 25-28 minutes despite the clock rule**, which points to their context
    running out rather than misjudged time. Sent back, the game worker found 57 more points; the large-function
    worker found nothing.
  - /nix/store rose from 40% to 54% during the round.
  - Smoke passed, with coverage 2836.

  6300.
- **Round 52 (2026-12-16): functions below 50% not in a worker's list since round 40, and five that still pass
  `x + NuStrLen(..)` as an argument (three workers, 31 functions, 80 B to 2.2 KB).** Three new exact, no
  behaviour difference:
  - **New exact:**
    - Action_SetVezon 48% -> exact: an early return on the negated creature test, then the flag's initial
      store before the init test.
    - edrtlDrawCursor 36% -> exact: the PS2's vertex array with the debug-line helper inlined.
    - DynoScene::RemoveAgents 46% -> exact: the PS2's pair locals and an inlined Island helper for the
      unlink.
  - **Large gains:**
    - CharacterResidentManager::UpdatePermCreatures 32% -> 91%: the PS2's nested loops, with the request
      posting through a file-local inline copy of the member, since inlining the member itself lowered
      WeaponResidentManager::LoadAll from 98.5% to 80.3%.
    - clipRoomAgainstFrustrum_nodisplaylist 46% -> 85%: the PS2's instance pointer for the stores only.
    - Condition_CanReachPlayer 32% -> 67%: a stand-in local dropped and a redundant zero store the original
      makes.
    - Action_GoToLocator 85% -> 97% and Action_Idle 57% -> 72%: round 51's in-place pointer advance.
    - Four smaller: ShaderLexicalReader::Next, RenderCapsule, charbaseInit.
  - **19 of the 31 did not move.** What is left in them is register and slot choice, frame size, a common
    subexpression the original doesn't take, or an MSVC fold (`shr; test`, `setge; test`) no source form
    tried reproduces.
  - **The workers handed back at 27-47 minutes of 2.5 hours**, each with no lead left, so none was sent back.
  - One worker's last regress read a stale report; the orchestrator's rebuild and recount are what count.
  - Smoke passed, with coverage 2838.

  6303.
- **Round 53 (2026-12-16): a stand-in audit.** build/scratch/standins.py compares the locals each uncounted
  function declares with those its PS2 stdump entry lists. It flags 91 functions that declare more; three
  workers took the top 54 (65-99%).
  - **New count:** RayCastAABB 67% -> exact (four pointer locals the PS2 doesn't list), ConvexMesh::Initialise
    77% -> effective (a field read once before the loop, as the original holds it in a register).
  - **A behaviour fix: DynoTri::SqrDistance** (87% -> 91%). The squared length it returns is summed
    (z*z + y*y) + x*x, as the original does; ours summed (x*x + y*y) + z*z, which can round differently. MSVC
    reverses a source chain of additions, so the emitted order is the check, not the source.
  - **Other gains, no behaviour difference:**
    - PlaySfxByIdEx 83% -> 98%: one-expression distance, and a GLOBAL address for a function-local static.
    - eduicbProcessGradPick 84% -> 95%: ternary clamps, each arm ending on its own.
    - IntersectBoxBox 77% -> 84%, FPSPlayer::Terrain 93% -> 96%, TextDecode 78% -> 81%.
  - **The audit is a weak filter.** Most flagged locals are renames, inlined helpers' results, or copies the
    original keeps too. Removing ChooseOpponent's `known` costs 21 points: the original spills it. Stand-in
    removals were score-neutral in nine functions.
  - **Held for Chris:** AIPathNodeUpdatePos would count (effective) with a stand-in dropped, but its raw score
    falls from 95% to 73% (Needs from Chris).
  - **A lead:** NuSoundPlayStereoV's two initial sample stores are dropped as dead in ours. The original keeps
    them (0x573284, 0x573288), and with an empty tag list ours leaves one unwritten.
  - **/home/dev filled to 100% two minutes into the round**, taken by another project. The workers were
    stopped and resumed once space came back; nothing was lost.
  - Smoke passed, with coverage 2838.

  6305.
- **Round 54 (2026-12-16): round 53's levers searched for.** build/scratch/levers54.py finds pointer
  locals into a vector or matrix and vectors declared, then assigned from a call. Three workers took those
  31 functions and the rest of round 53's stand-in list (57 in all, 45-99%).
  - **New count:**
    - GUI_GetFlagIcon 72% -> exact: the icon stored into its table and read back from it.
    - FPSPlayer::Terrain, now counted (effective) after two small changes in rounds 53 and 54. The second
      replaced a "global" with the literal 0.99f: the original reads 0x5c878c, a constant-pool entry in
      .rdata, which had been annotated as a static variable.
    - AIPathNodeUpdatePos (effective), held in round 53 and merged on Chris's approval at a raw 72.8%.
  - **Other gains:** NewMenu 62% -> 75% (if/else-if clamps in place of a comma-expression bound) and
    AiLocatorGroupSys::Reset 78% -> 82% (the global tested before the local is set). No behaviour difference
    anywhere.
  - **The two levers rarely paid off a second time.** Pointer stand-ins were removed in eight more functions,
    almost all score-neutral. Moving a declaration to its assignment lowered as many scores as it raised.
  - **A lead for four functions:** each original keeps a dead 16-byte VuVec temporary (frame 0x10-0x20
    larger): DayNightStuff::CheckSplines and ::Process, AmbSfxMgr::CheckSplines, and ManageAICreatures'
    first `vPos`. No source form tried reproduces it.
  - Smoke passed, with coverage 2838.

  6308.
- **Round 55 (2026-12-16): float trees that differ between the sides, 16-byte frame differences, and three
  decisions from Chris.** tools/fgroup.py now judges a float return value (left in st0 at `ret`). Four workers
  took four sets:
  - functions where the two sides have different numbers of float trees (fgroup's unpaired or unparsed counts);
  - functions at 95% or more that fgroup could not judge;
  - functions whose frame is 0x10 smaller than the original's (tools/frames.py);
  - round 53-54 leads, plus frames 0x10 larger.
  - **New count, +22:**
    - **The commuted-operand rule (Chris's decision, Fable-audited): +16.** These are the matrix multiplies,
      ButtonWall::ProcessLinkUpWindow, DebrisWrapPosition, RigidMass::IntegrateVelocity and InertiaParallelAxis.
    - **DayNightStuff::CheckSplines, 79% -> exact: the original's dead 16-byte VuVec temporary.** It is a
      temporary built by a four-float constructor and copied, `Vec = VuVec(P.x, P.y, P.z, P.w)`. MSVC forwards
      x, y and z through the x87 and keeps only the int-copied w store. The same form raised
      DayNightStuff::Process and AmbSfxMgr::CheckSplines.
    - **MeshGeom::GetMinMax 54% -> 92.5% and NuDisplayListUpdateSpecial 81% -> 94.6%, both counted (proven the
      same code).** The abs() of the matrix elements that only the y and z row sums read are float locals: the
      original stores them outside the matrix block, which was the missing 0x10 of frame. The PS2 writes a whole
      FabsTransform here.
    - **NuSoundPlayStereoV 84% -> exact.** The tag loop works on the struct's fields, where a pair of mirror
      locals had let MSVC drop the early stores. Round 53 had called this a behaviour difference; the old build in
      fact wrote the same values on every path.
    - **PlaySfxByIdEx 98% -> exact:** two locals initialised to 0.0f, as the PS2's code does.
    - **FPSPlayer::ProcessContextMovement 96% -> 98% (effective):** the velocity read through the pointer the
      original computes once and passes to VuVecMagOut.
  - **Behaviour fixes merged at lower scores, on Chris's approval:**
    - ClosestPointOnTriangle (73.9% -> 73.6%): the returned squared distance is summed z-first, as the original
      does. fgroup's new return check found it.
    - The five held since rounds 3-32: ReadSplineSet, eduicbRenderCheck, PC_SHADER_MATERIAL_FILTER_VIEW::Initialize,
      FPSPlayer::ProcessMove and NuWindUpdateArray. See Decisions.
  - **Other gains:**
    - PCRndrBloom 79% -> 93%: three block-scoped arrays made function-scope, as the original keeps seven distinct
      arrays.
    - GetManifoldTriangleBox 76% -> 78%: the original's frame, with a stand-in VuVec replaced by an inline negate.
    - GUI_DrawGoldModeBar +1, GenSplineSort +2.6 (the PS2's NameB and swap order), MeshGeom::RayCast +0.7.
  - **No behaviour difference in the 35 float functions read to the loads.** Every unequal tree count was a
    spill, slot order, tail sharing, CSE, a compare written the other way round, or commuted operands.
  - **Workers handed back after 14-30 minutes** of a 2.5-hour budget, believing their levers spent. The two sent
    back both found small gains (+0.7 to +2.6) on a second pass.
  - Smoke passed, with coverage 2842.

  6330.
- **Round 56 (2026-12-17): round 55's levers searched for, the frame differences left, and an honest form for
  CalculateRightIntersection.** build/scratch/levers56.py found 69 uncounted functions with one of round 55's
  shapes: abs() into a matrix, an array declared in an inner block, a four-component field copy, or an original
  frame bigger than ours. Four workers took four sets:
  - abs() matrices and frames 0x8-0x24 larger;
  - inner-block arrays and four-component copies;
  - round 55's hard cases, with CalculateRightIntersection;
  - functions near counting whose frame is 4-8 bytes larger.
  - **New count, +4:**
    - **VuMtxSetRotY(1), VuMtxSetRotateX and VuMtxSetRotateY2, to exact.** Each original builds rows 1 and 2
      through an inlined helper that takes the row by value: it loads the row's w into a register before the
      stores and stores it back. In VuMtxSetRotY this shows as a 4-byte argument slot. A file-static inline
      `SetRow(r, x, y, z, w)` reproduces it, including the self-copy MSVC drops when written as `x = x`.
      EdEffectsEnter gained through the two it calls.
    - **ConvexMesh::GetMinMax 73% -> 92.5% (counted, proven the same code):** round 55's matrix lever. BoxGeom::
      UpdateMinMax took the same form, 63% -> 86%.
  - **CalculateRightIntersection: the dead store is gone (89.7% -> 91.8%; Chris's decision, see Decisions).**
    cnx3to2 is declared sixth rather than third: of two tied parameters, MSVC gives the later-declared the
    register, and the original passes cnx3to2 in ebx. The stack parameters keep their order, and the counted
    caller CalculateIntersection stays exact. The PS2 declares cnx3to2 third.
  - **Large gains, not yet counted:**
    - ProcessCreatureSFX 57% -> 96.5%, frame exact. The nearby-type search is written `t = -1; break;` with
      `if (t >= 0)` after the loop, the form of the function's first search. The CData lookup goes through the
      inline `GetCData(int)`.
    - TerrainCharacter::ProcessBegin 67% -> 90%, frame exact. Locals the PS2 keeps separate share slots in the
      PC original: Start merged into Delta, and AnyHit, two ToFi and the final Down moved into their blocks.
    - Action_StrafeAttack 71% -> 88%. A by-value return written straight into the local
      (`VuVec pos = f();`, then `pos.VuVec::VuVec(f())`), as the original passes the local's own address.
    - DrawSpline 59% -> 68%. C and D are built through an inlined copy of VuVecAddScale's body; its two R
      temporaries are the original's extra 0x20 of frame.
    - NuWindUpdateArray 85% -> 88%, with round 55's product fix kept (fgroup --products 30/30 SAME). The
      squared-length temporaries after the nearest-player search reuse closestdist2, which is reset for every
      object. The original's slot roles show this; the PS2 names the two locals separately.
    - NuVecMtxTransformArrayPC 65% -> 71%: the counters decrement in the loop condition, and the tail loop has
      its own counter.
    - Smaller: HingeJoint::AddConstraints +1.2 (the axis read through the pointer the original holds in ebx),
      ClipQuadToBoxFace +0.5, ProcessBullets +0.3.
  - **No behaviour difference found.**
  - **Levers that did not pay:**
    - The [C] lever applied nowhere: in all seven functions the array slots already matched the original's.
    - The four-float constructor lowered two copies whose originals show no dead temporary.
    - Most of the 4-8-byte frame differences are register spills that no source form moved (GUI_DrawMaskCan,
      GUIMaker::GUIMaker, GUI_DrawHealthIcon, GUI_WordWrap, ReadSplineSet).
  - **Workers again handed back early,** after 8-45 minutes. Sent back once each with specific forms, three of
    the four found more on the second pass: DrawSpline, ProcessCreatureSFX, and the two vfx_ed.c setters.
  - Smoke passed, with coverage 2843.

  6334.
- **Round 57 (2026-12-17): functions with no recorded pass.** These are 54 uncounted functions at 70% or more
  whose names no commit message mentions (47; seven more named only once). The proxy was a search over the
  whole git log. Each worker gave each function a full first pass, behaviour first. The four workers were split
  by file, so none shared one:
  - the level manager;
  - the player, pickups and creatures;
  - AI script actions, the GUI and the loading screen;
  - engine code.
  - **New count, +6:**
    - **MeshGeom::SphereCast, exact:** the triangle's two edges as one `VuVec E[2]`. Two named locals took the
      opposite slots in all 23 declaration orders.
    - **MeshGeom::EllipseCast and ConvexMesh::EllipseCast, exact:** one pointer local, first to the hit point
      and then to the normal, as the original holds a single `lea ebx` for both.
    - **ShaderCompilerDictionary::AddDefinition, 72% -> exact:** one tail local set in both arms, in place of
      two early returns that each stored.
    - **NuSpecialSetVisibility, exact:** the instance read through the pointer chain twice, as the original does,
      and the flags word read once into a local.
    - **LevelManager::CreateInstPuzzleByName (effective):** a flag cleared where the original clears it.
  - **Other gains:** ProcessCheckpoints 86.5% -> 98.4%, through a steering form. The store is written in both
    arms, and MSVC merges it into the original's single store and takes the original's registers. Also
    GenerateDynamicEllipse 97.9% -> 99.3% (the PS2's 3-iteration loop), LoadingScreenLoop_MainIntro 88% -> 93%
    (a global stored before a loop, as the original does), GetReflectionMtx +0.8, UpdateAnimState +0.7,
    PickupManager::Find +0.4, FindContextMovement +0.3.
  - **No behaviour difference in the 54.** The functions nobody had reviewed held no bugs. One apparent
    difference in fnAudioSample was data layout: our linker leaves 8 bytes between sfx_name and sfx_filename.
  - **Held:** VFX_Process in what is probably the original's case order (the jump table at 0x4d117c), 77.1%
    against 79.1%, with the key-pointer and type registers swapped. CreatureRoomStuff::Process in the
    original's store order, 82.8% against 83.7%. Both are in
    build/scratch/held/.
  - **What is left in most of the 54:** register or induction-variable choice, slot order, the documented
    Memory::Alloc residue, and two "bool helper kept as setcc" cases (UpdatePlatforms, HasNoVariantAndFlag).
  - **Workers handed back after 24-65 minutes.** The two sent back found one more small gain (Find +0.4).
  - Smoke passed, with coverage 2846.

  6340.
- **Round 58 (2026-12-17): functions with little recorded attention.** These are 60 uncounted functions at
  70% or more, named at most twice in the whole git log's commit messages and not touched in rounds 56-57 (97
  qualified; the top 15 by score in each area). The four workers were split by file, so none shared one:
  - the in-game GUI, GUI maker, loading screen and sound manager;
  - creatures, AI scripts and character code;
  - the built-in editors and real-time lighting tools;
  - engine code, with the level manager's shootables and the dynamic pickups.
  - **New count, +2:**
    - **EdDrawCube, 97.5% -> exact:** each corner assigned as `VuVec(x, y, z, 0.0f)`, the PS2's form. Its stdump
      lists no -Radius local, only the inlined constructor's temporaries per point. Each inlined call's
      parameters are separate values, so MSVC holds -Radius in three registers, as the original does. The
      worker's first form (three same-valued locals) was turned down as a stand-in.
    - **eduicbRenderGreyPick, 95.5% -> 98.0% (effective):** through its callee eduiRenderGradBar, 69.9% ->
      85.4%, written with the original's in-place shift of w and x << 4 at each use. eduicbRenderGradPick
      +0.7. eduicbRenderSelWithClipColour dropped 96.8% -> 94.0% (approved by Chris; see Decisions).
  - **Other gains:** SoundVoiceManagerPC::UpdateVoices 93.1% -> 94.7% (a local declared with its zero
    initialiser in its block), NewStatusAchievements::SubProcess +0.2 (two independent stores in the original's
    order).
  - **No behaviour difference in the 60.** In NuRndrBurstObjEnd the original rereads geom->mtl before the
    specular-matrix call where ours reads it early. Only stores through another pointer and calls lie between
    the two reads, so the value is the same.
  - **The kept-live scale stays unsolved** (docs/matching.md, the "Unsolved" bullet). All three functions that
    show it (ProcessPush, GenerateDynamicEllipse_, NewStatusAchievements::SubProcess) were in this round. Round
    22's ScaleRow3 helper did not reproduce it. A fourth use of the scale does, but the original has no such use.
  - **Held:** edppSaveEffects' per-arm name push (89.2% against 91.6%), SetCutscene without its `type` local
    (the PS2 lists only i and j; 63.2% against 82.5%), and a float temporary in NewStatusAchievements::SubProcess
    (94.1%, not in the PS2's locals). All three are in build/scratch/held/.
  - **What is left in most of the 60:** register choice, slot order, block layout and constant-register
    sharing. permute.py found nothing on about 30 of them.
  - **Workers handed back after 25-40 minutes** and after 5-22 minutes more when sent back. The pool of
    least-reviewed functions at 70%+ now yields little: 2 counted from 60.
  - Smoke passed, with coverage 2846.

  6342.
- **Round 59 (2026-12-17): low-score functions with little recorded attention.** These are 41 uncounted
  functions at 30-70%, named at most twice in the whole git log's commit messages (42 qualified;
  GameSystem::MemWatchStop is waiting on a decision). Most have no PS2 counterpart. The brief put each
  function's structural cause first (calls, frame, block outline, types, convention). The four workers were split
  by file, so none shared one:
  - game AI script actions, the debug sphere, cut-scene characters, creatures and the GUI word wrap;
  - physics, character data and game objects;
  - the built-in editors;
  - engine code: the shader compiler, the heap, memory blocks, hierarchical geometry, materials and Bink.
  - **New count, +2:**
    - **eduiRenderGradBox, 69.7% -> exact, with a behaviour fix.** After each row the original copies the
      row's bottom colours to the next row's top (0x4f7287-0x4f72a4). Ours never did, so every row restarted
      from the box's top colours.
    - **GjkConvex::TimeOfImpact, 66.7% -> exact:** -Direction passed straight to GjkRayCast, in place of the
      negated vector written back into the local.
  - **A second behaviour fix:** eduicbRenderColourPick (59.2% -> 83.0%) packed its swatch colours with red and
    blue swapped. The original packs HSVtoRGB's esi output first (0x4f931e; the PS2 too). Both fixes are in
    editor code, which the smoke route does not reach.
  - **Other gains:** NuGHGCreateBuffers 61.8% -> 93.4% (a walker pointer per loop), ParseExpression 56.2% ->
    69.5% (AppendOperand expanded at the push sites only, through a commented `__forceinline` copy, with the
    member no longer `__inline`), LoadLoadingMasks 47.1% -> 56.3% (the original's arm order), DrawSphere_Now
    +0.6.
  - **Leads:**
    - **FPSPlayer::~FPSPlayer:** the original's EH states (1 at entry, 0 before ~Creature at 0x49890a) make
      Creature a real subobject of FPSPlayer. Ours calls ~Creature() explicitly on a padded layout. This is a
      class-model change.
    - **SpecialInstance::~SpecialInstance:** the original null-checks `this` and stores only the base vtables:
      also a class-model question.
    - **SplitFreeBlock's register parameters:** the original takes block in ecx and used in eax, ours the
      reverse; NuHeapAllocAlignedNamed follows it. One body form moved the convention, so it can be steered
      from the body.
  - **What is left in most of the 41:** whole register roles swapped (DrawLinearSpline, GenBezierPoints,
    cbCreateBitFlagList, Action_SetRadarFriendly), zero registers the usual forms fold away, slot layouts of
    inlined temporaries, and the documented bit-test folds.
  - **Workers handed back after 30-45 minutes** and after 5-23 minutes more when sent back. The low band's
    untouched functions gave 2 counted and 2 behaviour fixes from 41, as against 2 and none from round 58's 60
    least-reviewed functions at 70%+.
  - Smoke passed, with coverage 2846.

  6352.
- **Round 60 (2026-12-17): low-score functions with earlier passes.** These are the 49 uncounted functions at
  30-70% named three or more times in commit messages (round 59 took those named at most twice). The brief was
  round 59's behaviour-first, structure-first pass, with each function's history read first. The four workers
  were split by file:
  - game code (16): weapons, splines, the FPS player, rooms, the shop, the HUD, day and night, the text ticker;
  - DynoSDK physics (12): support points, contact manifolds, clipping, joints, GJK;
  - AI scripts, the editors, cut-scene state animation, 3D text, the character system, VFX and debris (10);
  - engine code (11): stencil shadows, the shader lexer, lookup and keys, animation curves, the RNC unpacker.
  - **New count, +2:**
    - **ShaderLexicalReader::Next, 49.5% -> exact:** the digit-class test as a commented inline on the table
      entry, `((unsigned)v >> 1) & 1`, gives the original's `movsx; shr; test al, 1`.
    - **ConvexMesh::SupportPoint, 50.1% -> 95.0%,** counted as proven the same code: its inline vertex transform
      computes the three sums first and adds the translation row afterwards, on the x87 stack, as the original
      does; its unrolled dot-product loop now has the original's grouping.
  - **A smoke difference that was not the code.** One run loaded the level about 9 s sooner (137 s against
    146 s), never drew the loading screen's second image (GUI_GetTextureNow1) and missed the shop door. An
    earlier version of this entry blamed SupportPoint and the loading thread's x87 precision. That was wrong on
    two counts:
    - **The bisect never tested the merges.** tools/hook.py --install builds and hooks the main tree's source
      whatever tree smoke.py is started from (the game runs from the main tree), so every run that day tested
      main as it was checked out: round 59's code.
    - **The boot route only correlated with it.** Across those eleven runs, the route pressed Return twice at the
      title menu in the fast runs and three times in the slow ones. Round 63's run then took the fast path with
      three presses (189 ProcessBuildInfoStage calls against about 1800, no GUI_GetTextureNow1) while none of its
      changed functions was hooked: the load's pace varies from run to run, and code is not the cause.
    - The x87 rounding claim did not hold either. fgroup's new `--rounding` check (round 61) finds no rounding
      point in either SupportPoint form: both add the translation on the x87 stack. The old form's unrolled
      dot product was grouped unlike the original's in three sums; the new form has the original's grouping.
    - **The process error:** in rounds 58-60 the smoke test ran before main was fast-forwarded, so each round
      was pushed having been tested only as the previous round's code. docs/parallel.md has the right order
      (fast-forward main, then rebuild and smoke in the main tree). Round 60's code then passed on main (coverage
      2847), and every earlier round's code had passed one round later.
  - **Other gains:** FPSPlayer::DropLegoPickups 68.2% -> 92.7% (the PS2's while loops and a conditional
    expression in place of hand-written quotients and stand-in locals), DayNightStuff::Process 59.9% -> 78.1%
    (the PS2's for loops in place of a macro and do/while stand-ins), WaterArc::Render 68.3% -> 82.7%,
    EdDrawSphere 57.2% -> 75.6% (the PS2's reuse of its trig locals), StateAnimEvaluate 57.8% -> 69.4% (the
    forward loop wrapped in its own if), Joint::PlaneSpace 68.6% -> 75.0%, PCStencilCylinder 54.4% -> 58.6%
    (the ring corners in the frame block's slot where the original keeps them), WeaponManager::ProcessBullets
    64.9% -> 66.9% (frame 0x3d4, as in the original), GUI_DrawHealthIcon 62.6% -> 65.5%, ClipQuadToBoxFace
    32.8% -> 34.6%.
  - **No behaviour bug was found by reading.** For NuPPUnpack, NuPCShaderLookup, PCStencilEllipsoid and
    PCStencilCylinder, random inputs run through the original's bytes and ours under Wine (3000 to 300000 each)
    found no mismatch.
  - **Leads:**
    - **GUI_DrawTextTicker:** the original calls RemapLevelName out of line from it (0x463885), as
      GUI_GetLevelToUnlock does; only GUI_GetStatusUnlockedLevel expands it. Calling it there takes the frame
      from 0x30 over to 0x10 under, but the score falls to 57.8% until the original's other 16 bytes of locals
      are found. Held, with the work in progress.
    - **ConvexMesh::SupportFeature:** a reference to Normals[i] gives the original's two induction pointers
      (86.7%), but the original's unrolled body sums (x + z) + y and its tail loop (z + y) + x. Held.
    - **NuShaderObjectKeyGenerate3:** the original keeps repeated stores to k+0x19 in its unrolled loops, which
      MSVC deletes from ours.
    - **Frames:** RenderCapsule is 0x30 short of the original's (the PS2 lists Qb and Rb, which ours lacks);
      HingeJoint::AddConstraints is 0x10 over (W1 and W2 may share one VuVec); PCStencilEllipsoid and
      PCStencilCylinder lack blocks that only padding fills so far (held).
    - TerrainCharacter::Move's slot sharing (mindist2 with move, sum2 with Mag) and jump threading.
  - **Workers handed back after 26-52 minutes,** and after 2-31 minutes when sent back. A fresh worker on the
    text ticker and the two largest game functions ran 53 minutes.
  - Smoke passed on main with round 60's code, with coverage 2847.
  - **Count:** 6317 -> 6319 (of 6792).
- **Round 61 (2026-12-17): little-reviewed functions near counting.** These are the 109 uncounted functions at
  85% or more named at most twice in commit messages. The brief was round 60's behaviour-first,
  structure-first pass. The four workers were split by area:
  - the level manager and smaller game files (30);
  - the GUI, AI script actions, pickups, the FPS player and creatures (31);
  - the editors, the GUI library, AI and the runtime library (25);
  - engine code and the DynoSDK physics (23).
  - **New count, +7 (6317 -> 6324 of 6789; exact 5926 -> 5930):**
    - **CreatureManager::ProcessCreatureSFX, 96.5% -> exact:** the loop advances with
      `if (cr != NULL) cr = cr->next;` at the end of its body, as the original (0x41bbd5) and the PS2 (0x410ec4)
      do, in place of the for-increment.
    - **NewStatusLegoCount::Process, 95.1% -> exact:** one virtual Activate call whose argument is the condition
      (the original's `mov eax, 1; push eax` / `xor eax, eax; push eax`), with the shared tail inside the block.
    - **CRC_ProcessStringIgnoreCase, 85.7% -> exact:** the pointer steps before the character is read
      (`ptr++; c = ptr[-1];`), which keeps the original's re-read of `*ptr` at the loop head.
    - **edpartInstanceFlagsMenu, 97.7% -> exact:** the last toggle's id as `ix++ + 1` (`++ix` and `ix + 1`
      schedule differently).
    - **LevelManager::ProcessFaceOn3D, 85.4% -> 99.6% (effective):** the cutscene test through the inlined
      CutSceneManager check the PS2 lists (three inlined `this` locals), as the static __forceinline
      CinematicInProgress, with the camera arms nested under it in the original's block order.
    - **NuRndrStreamInit, 88.5% -> 98.1% (effective):** the buffer advance written from the aligned expression,
      as the original computes it.
    - **SoundManager::MusicChangeAllowed, 86.0% -> 94.6%,** proven the same code by dfequiv: the same inlined
      CinematicInProgress check.
  - **Other gains:** ShaderCompilerBase::Configure 87.4% -> 92.8% (the Stage0 helpers return int; the pass bit
    through a bool inline, `((unsigned)v >> 6) & 1`, as round 60's ShaderLexicalReader::Next),
    LevelManager::CollideAbilityTrigger 95.5% -> 97.2% (SceneManager::RayCast inlined without its hit-time
    write-back: the original stores nothing after the call at 0x4736c3), TerrainCharacter::SimpleTerrCast
    88.7% -> 92.0% (TempDir copy-initialised like TempPos), Action_RequestPirCutScene 97.5% -> 98.2%.
  - **No behaviour bug was found** in the 109. One form that scored higher on eduicbProcessGreyPick (96.3%) was
    rejected because it sends NaN to the other arm (nanarm).
  - **Leads:**
    - **FPSPlayer's class model:** the original's constructor stores Thing's vtable (0x49895e), calls
      Creature::Creature for the subobject at this+0x10, then stores FPSPlayer's vtable (0x498975) and sets an
      EH state (0x4989a5). Ours stores FPSPlayer's vtable first and has no EH state. With round 59's finding,
      this points to FPSPlayer deriving from Thing with a real Creature subobject.
    - **Held, structure matched but scoring lower:** Creature::UpdateAnimState's per-arm PushRaw calls (the
      original's merged tails; 89.7% -> 87.3%) and LaunchDynLegoBlock's if/else AUTOPICKUPTIME store
      (88.1% -> 83.3%), in build/scratch/held/r61b_*.
    - **x87 scalar lifetime:** in ProcessPush, GenerateDynamicEllipse_ and GUI_DrawBossHealthIcon the original
      keeps a scalar in st(1) until a later `fstp st(0)`, where ours consumes it with `fmul [mem]`; the PS2
      lists it as an inlined callee's local.
    - **Shared epilogues:** Condition_NearestPlayerToLocator's one return block (`fld [esp]` after the pops)
      against our three; eduicbProcessGreyPick's MAX arm (the original's select through eax with its own tail).
    - **CinematicInProgress now has copies in five files** (creature, frontend, player, soundmgr, levelmgr):
      gather them into cutscn.h, checking regress.
    - eduiDrawDisabled's register parameters (h, y, w in eax, edx, ecx) are still unreached.
  - **Workers ran out of context** after 32-53 minutes by printing whole reccmp reports and long disassembly;
    the brief now says to redirect outputs and read only the lines needed. Second passes went to fresh workers
    (r61a, r61b, r61c) or a send-back (r61d). Once, a resumed first worker and a fresh one ran in the same
    workspace (r61a): the first one's `git checkout src` removed two uncommitted edits, which the second redid
    and rebuilt before measuring.
  - Smoke passed on main with round 61's code (coverage 2851; the boot's three Returns); the changed functions
    that are hooked were called (ProcessFaceOn3D 1,396,401 times, ProcessCreatureSFX 26,195,
    CRC_ProcessStringIgnoreCase 2,529).
- **Round 62 (2026-12-17): structural leads, one cause per worker.** Chris chose the causes earlier rounds found
  but could not turn into source:
  - the x87 scalar kept in st(1) (5 functions);
  - exits, shared tails and arm layout (6);
  - inlined members written out by hand (the CinematicInProgress copies and a hunt for more);
  - frames in four low-scoring functions held since round 60.
  - **New count, +2 (6324 -> 6326 of 6789; exact 5930 -> 5932):**
    - **eduicbProcessGreyPick, 87.8% -> exact:** MAX and MIN take the expression itself, without a v local the
      PS2 does not list; the macro's two evaluations fold into one temporary and each arm gets its own return
      tail, as in the original (0x4f9055-0x4f906d). NaN takes the same arm as before.
    - **Condition_NearestPlayerToLocator, 91.7% -> exact:** the square-root guard as a ternary on the kept
      value, `nearest = (nearest == FLT_MAX) ? nearest : NuFsqrt(nearest);`, gives the single shared exit with
      the float loaded after the pops (0x4d369b).
  - **Other gains:** HingeJoint::AddConstraints 55.5% -> 71.0% (the two RigidMass reads just before the loop
    that stores them, as the original has them at 0x5ae085, which brings the frame to the original's 0x94; the
    axes computed whole and stored z, x, y; a dead local gone), FPSPlayer::ProcessAbilityTrigger 90.3% -> 91.8%
    (the facing dot product through the inline VuVec::Dot, which loads the trigger's row first).
  - **One CinematicInProgress:** the six copies (five files and creatureboss.h's BossCinematic) are one inline
    in cutscn.h, with CutCameraActive for pickup.cpp's camera test; nine more functions that wrote the test
    out use them. All 7087 report entries keep their scores to full precision.
  - **Not found:**
    - **The x87 scalar's lifetime.** A snippet harness built with the project's flags reproduces ours exactly.
      In it, no dead or unreachable use, by-value helper or named local keeps the scalar in st(1); only a real
      use in a later block does.
    - **SceneManager::RayCast's ray constants.** The original stores them after the argument pushes and
      loads Scene first. No inline form tried does that.
    - **GUI_WaitForKeyPress and Action_PlayCutscene's block order.** Every rewording of the same flow compiled
      identically.
  - **The PS2's inlined `this` is not proof for the PC:** in GUI_DrawHealthBar, Action_EngageOpponent and
    about 14 SceneManager::RayCast users the PC original calls the member out of line.
  - **Held as leads,** structure closer but score lower, in build/scratch/held/r62c_* and r62d_*:
    - CheckFeetInWater, FireBullet, PuzzleSegmentCompleted (an inline VuVec::operator=), ProcessContextMovement
      (the Area arm order);
    - ConvexMesh::SupportFeature (96 forms; the best has the unrolled copies' groupings but not the tail
      loop's);
    - RenderCapsule (the PS2's Qb and Rb, and a Height built without w);
    - GUI_DrawTextTicker (with RemapLevelName out of line, ours shares spill slots the original keeps apart).
  - Workers ran 18-42 minutes; three stopped on context after long experiments. No behaviour bug was found.
  - Smoke passed on main with round 62's code (coverage 2851; three Returns at the title menu).
- **Round 63 (2026-12-17): lever sweep.** Chris chose to search all 463 uncounted functions for the shapes rounds
  60-62 turned into exact matches, rather than work a score band. Four workers, each claiming a function before
  changing it (an atomic mkdir under the worktrees' .claims directory):
  - expression shapes;
  - call and loop shapes;
  - locals the PS2 does not list, in the 403 functions whose frame matches the original's;
  - the 57 functions whose frame differs.
  - **No new count (6326 of 6789).** Gains: eduicbProcessSlider 85.9% -> 94.7% (MAX and MIN on the expression
    instead of a stand-in), MeshGeom::RayCast 45.6% -> 63.4% (the miss test as an early exit; the hit normal's
    rotation in two statements per component, stored z, x, y), DynoScene::SolveConstraints 82.2% -> 84.2% (the
    InertiaMul inline computes three components and stores them z, x, y; the clamp's stand-in gone). Five more
    stand-in locals went with no change to any score.
  - **What the sweep showed:**
    - **The shapes were nearly used up.** The call and loop shapes found no candidate: the original's
      linked-list double test occurs in no uncounted function.
    - **The PS2's local list is a weak guide on the PC.** Of 14 removals of a local the PS2 lacks, 9 dropped
      sharply (float and pointer temporaries the original keeps across calls); only aliases and dead stores
      were neutral.
    - **The frame sweep found one lever** in 57 functions.
  - **Held,** each giving the original's test or order but shifting call-argument registers, in
    build/scratch/held/r63*:
    - Creature::UpdateAttack and GenericDamage (`if (bitfield)` gives the original's `test byte`);
    - NuPCShaderLookup (the tangent before the binormal);
    - PCSoundSampleWorker;
    - FrontEnd::Process (a plain for loop gives the original's loop head);
    - PuzzleSegmentCompleted (an inline VuVec copy).
  - **A loop-reload pattern:** the original reloads a global at the loop's back-edge target, entered by a jmp
    (FrontEnd::Process, NuRndrQueueGobjEx); ours loads it before the loop and again at the tail.
  - **Smoke passed on main** (coverage 2850). The smoke hooks only counted functions, so it ran none of round
    63's changes, all in uncounted functions. GUI_GetTextureNow1 was not called even with three Returns at the
    title menu, which corrects round 60's explanation (above).
- **Round 64 (2026-12-17): held-diff causes.** Chris chose to chase the causes behind held forms (forms that give
  the original's code in one place but score lower because something else moves), one cause per worker: scratch
  registers, callee-saved registers, a loop's global reload, block order.
  - **New count, +4 (6326 -> 6330 of 6789; exact 5932 -> 5936):**
    - **AmbSfxMgr::FindSplines, DayNightStuff::FindSplines (94.05%) and GUI_SetAA (71.70%) -> exact.** MSVC loads a
      tested pointer into ecx and copies it to eax (`mov eax,ecx`) when its common subexpression has three or more
      uses before the next call; these show two in code. A local assigned the pointer and never read supplies the
      third use and leaves no code. The PS2 lists no such local; Chris accepted the form, commented, where the
      original shows the ecx load and copy (Decisions, below).
    - **TextDecode 80.62% -> exact:** an `else { p++; continue; }` arm repeating the loop's shared tail was an extra
      use of p; without it txtout and p take the original's registers (the weighted-use rule).
  - **Rules found, no source form yet:**
    - **A loop's global is reloaded at the head** (the original's form) only when every path from the head to the
      back-edge has a call or a store through a pointer; otherwise MSVC promotes it to a preheader load and a
      tail reload. NuRndrQueueGobjEx stays promoted in every loop form. A guarded do-while gives the preheader
      form; a plain for or while gives the head load (held: FrontEnd::Process, LevelManager::RenderPuzzle).
    - **MSVC declines to inline an inline member at a site under five or more conditions** (an early return and
      each `&&` operand count): why PuzzleSegmentCompleted calls VuVec::operator= where the original copies.
    - **Block order is rebuilt from the flow graph:** rewordings of the same flow (flipped arms, goto, nested ifs,
      switch) compile identically. GUI_WaitForKeyPress's cold arm and Action_PlayCutscene's shared return copy
      are not explained; return merging in reproductions follows each path's saved registers.
    - **The weighted-use rule fails** where the original shares a register among variables with disjoint live
      ranges (SmartTextEx), and for the volatile eax/ecx pair (NuPCShaderLookup, where only a type changes it).
  - **Unsolved:** a call's arguments in swapped registers (Creature::UpdateAttack, GenericDamage: AnimSet in eax,
    the priority in ecx), PCSoundSampleWorker's third read of samples[i], LoadScenes' half use of `this`.
  - Workers ran 16-38 minutes; three were sent back once and found the dead-store use on the second pass.
  - **Smoke passed on main** with round 64's code (coverage 2853); the four new exact functions are hooked, and
    TextDecode (2870 calls) and DayNightStuff::FindSplines ran ours.
- **Round 65 (2026-12-17): a mixed round.** Chris chose four tasks: a sweep for round 64's rules, FPSPlayer's
  class model, and first passes over little-reviewed functions at 70-85% (two lists of 8, then a third of 6 when
  the sweep ran dry).
  - **New count, +9 (6330 -> 6339 of 6789; exact 5936 -> 5944):**
    - **FPSPlayer's class model:** FPSPlayer derives from Thing and Creature, as the PS2 declares; Creature's
      16-aligned TerrCharMem places the base at 0x10, so every offset is unchanged. The constructor and destructor
      (93.6%, 67.5%) became exact through the original's subobject construction and unwind states, and
      LevelManager::ProcessCheckpoints exact as a side effect (with ManageAICreatures, ProcessPointsOfInterest,
      PuzzleSegmentWaitingToStart and MapRoomStuff::Process raised). FPSPlayer's padded copies of Creature's
      fields became Creature's own: Pos is GetPos(), Flags2 a union over Creature's flag word, the terrain
      fields FPSPlayer reads an anonymous struct overlaid on TerrCharMem (reading them through TerrChar() changed
      code). FPSPlayer's other members are not explained by the layout.
    - **The heap's SetSize as two statements** (`size &= INUSE; size |= v;`, the original's two reads):
      SplitFreeBlock and NuHeapAllocAlignedNamed exact, NuHeapFree 80% -> 97.1% (effective).
    - **The PS2's locals:** AIParamToFloatEx (its `isnumber` flag, with the numeric return before the
      evaluator), NuDatFileLoadBufferLSN (its `offset`, read and never used on the PC, which stops a shared
      address), KdTerrain::CalcualteMinMax (VuVec::Set and operator[], the PS2's forms).
  - **The rules sweep found no candidate:** every ecx-copy site in the uncounted functions already matches or
    belongs to another target; removing a tail-repeating arm the original also has lowers the score. One held
    exception raises ANI_SimpleAni3PlayerV4Joint_Blend 64.8% -> 74.0% by removing an arm the original has, so it
    stays held (a form is a lever only where the original shows it).
  - **The 70-85% first passes found no behaviour bug** in 22 functions; most of what is left is register roles and
    slot order that neither use counts nor permute.py move (Action_SetBossHits, Action_FaceDirection: pure swaps).
  - Held: SpineResidentManager::DrawLinks (the original's store order moves the pointer bases),
    ShaderGenWriteVertexOutput (the byte-2 flag test), SfxBit (16-bit form), the Blend arm, FrontEnd::Process.
  - **Smoke passed on main** with round 65's code (coverage 2857): FPSPlayer's constructor ran ours and the level
    played on it; ProcessCheckpoints (15264 calls) and AIParamToFloatEx (21380) ran ours.
- **Round 66 (2026-12-17): a mixed round.** One worker on class models (the constructors and destructors left
  after FPSPlayer's), three on first passes over 21 of the least-reviewed uncounted functions in any band.
  - **New count, +6 (6339 -> 6345 of 6789; exact 5944 -> 5949):**
    - **Implicit destructors:** SpecialInstance::~SpecialInstance 60% -> exact and GUIMaker::~GUIMaker 91.5% ->
      93.1% (effective). Both originals null-check `this` and store only their bases' vtables, with no store of
      their own: the compiler-generated destructor. The empty declarations go and the markers become SYNTHETIC;
      every base declares a virtual destructor, so the vtables are unchanged.
    - **First passes, 5 of 21:** Profile::GetAllAchievements (each threshold test repeats its sum, as the
      original's register loads show), edptlcbDetailMenu (`(x & N) != 0` and the PS2's `dt`),
      Action_SetRadarFriendly (an early-return guard, the form of its exact sibling Action_SetVezon), NuFileExtFind
      (a match flag set at the break); LoadSourceLines 67.3% -> 78.5%, xAnimEntry and Condition_CanReachPlayer +1.
  - **No behaviour difference** in the 21 first passes; the rest is register roles, epilogue placement and slot
    order (Action_MoveToRandomNode, Action_SetInvulnerable, GjkConvex::Distance, ReadVertexBuffers,
    NuMemBlkCreateEx, Action_MoveAwayFromNode, KdTerrain::GetTrisNearVerticalLine, RenderMyTri).
  - **Class models left open:** Creature::Creature (an early load of a flag word with no other bit changed: a
    scheduling hoist, not a merged bitfield), Geom's scalar deleting destructor (an `__inline` ~Geom makes it
    exact but stops ~Geom being emitted, and nothing in the original's Geom.cpp names ~Geom; held),
    GUIMaker::GUIMaker (the original keeps its NUTEX apart from the GUIDisplay copy, 8 bytes of frame, which the
    PS2 overlaps).
  - Held: Geom's destructor pair, SplineEditor::DeletePoint (the original's `kx < numKnots` compare scores
    63.5% against 65.9%), SetCutscene (unchanged).
  - **Smoke passed on main** with round 66's code (coverage 2859): SpecialInstance's implicit destructor ran
    ours (8 calls) and NuFileExtFind (1832, mostly off the main thread).
- **Round 67 (2026-12-17/18): sibling-led first passes.** 28 little-reviewed uncounted functions, each listed with
  the exact functions in its file whose source is closest (token similarity), four workers; a fifth took the
  callers and functions the round's merges unblocked.
  - **New count, +7 (6345 -> 6352 of 6789; exact 5949 -> 5956): six newly counted exact functions and
    Action_BohrokLaunch (effective); eduicbRenderGreyPick, counted as effective before, is now exact.**
    - **eduiRenderGradBar exact, with three callers:** its exact sibling eduiRenderGradBox shifts every parameter
      in place at the top (`x <<= 4; ...`). Written that way, the register convention its callers pass (x, c0,
      c1 in edx, ecx, eax), which matching.md had left as out of reach after six argument orders, comes out;
      eduicbRenderSelWithClipColour, eduicbRenderGreyPick and eduicbRenderGradPick (after a read-order swap)
      became exact with it.
    - **NuFileSeek** (its sibling NuMemFileSeek's `break` and one return), **Action_SetHealth** (a store after
      the first block, the loop under `if (init)` alone), **NuPortalWhichRoom** (permute.py: a guarded
      do-while, found where the hand passes stopped).
  - **Raised:** Action_GoToOrigin 81.7% -> 95.7% (`c += NuStrLen("x") + 1` at the argument, the file's form),
    Action_BohrokLaunch 89.4% -> 97.4% (effective: counted), GUI_WordWrap +10,
    Creature::GetShieldMtx +9 (Align is the original's GetPos() temporary).
  - **Yield by worker:** the sibling method paid where the target and sibling share a whole idiom (a parameter
    prologue, a switch's exits, a length's roles): 10 of 32 functions gained, 7 newly counted. One worker found nothing
    in 7 (register roles in all; permute.py about 16,000 variants). The pointer-advance form applies nowhere else
    (the other ACT functions already have it).
  - **No behaviour difference** in any target. Not solved: Action_SetCreatureState (a tail-duplicated return),
    Action_RequestAnim (ours cross-jumps two `jne` tails), eduicbRenderColourPick (register roles),
    DisplayListPrintItems (an int flag copied to ebx before a byte test, like the ecx-copy shape; the dead-local
    exception covers only that shape, so not taken).
  - **Smoke passed on main** with round 67's code (coverage 2861): NuPortalWhichRoom ran ours 41515 times,
    NuFileSeek 141.
- **Round 68 (2026-12-18): callee-first chains.** Three workers took static helpers and their uncounted callers,
  helper first (a static's register convention, chosen by MSVC from its body, decides every caller's argument
  setup); a fourth took sibling-led first passes.
  - **New count, +1 (6352 -> 6353 of 6789; exact 5956 -> 5958):** all from the sibling-led worker.
    - **DAT_0063a7c0 holds 13 CHARACTERATTRIB entries, not 6:** 0x63a7c0 + 13 * 0x690 is 0x63fd10, the next
      global, and 13 is the "no character" slot the code tests. A loop's end bound `&DAT_0063a7c0[6]` had
      resolved to the next symbol in our link, and indices 6-12 ran past the array in a standalone build.
      WeaponResidentManager::LoadAll and FaceResidentManager::LoadAll exact (both counted before as
      effective), ProcessEvenWhenPaused effective.
    - EllipseGeom::RayCast 80.8% -> 85.3% (the original inlines VuVec::operator= at one of its two sites).
  - **The chains did not carry:** the convention scan's candidates mostly had the original's convention already
    (FindNearestRTL, FindNearestFog, RefreshUI, charbaseDrawCylinder, drawSquare, eduiAddGradPickCFG); their
    differences are local (temporary slots, store order). The real mismatches resisted: eduiDrawDisabled (the
    original passes w, y, h in ecx, edx, eax and item, x on the stack; 24 parameter orders, 65 shift forms, the
    PS2's types), MtxAdd (the original's third register parameter: noinline removed, placement, references,
    const, restrict), AIScriptCheckReferenceScripts (ai in ebx and processor in esi, unsaved).
  - **No behaviour difference** in any target, apart from the array's size. Held: FindBestSplineKVal (the
    original's unrolled copies group one dot product differently from each other).
  - **eduiDrawDisabled's parameters are not in the PS2's order** (ours `(item, x, w, h, y)`, the PS2
    `(item, x, y, w, h)`): a November worker reordered them for score (93.92% against 91.71%), and the order
    does not reproduce the original's register parameters either. A scan of all functions against the PS2
    found three other deviations: CalculateRightIntersection (approved in round 56), AIScriptLoadAll (exact: the
    PC callers push our order) and eduiAddGradPickCFG (both on the stack; the original's caller pushes our order).
  - **Smoke passed on main** with round 68's code (coverage 2862): ProcessEvenWhenPaused ran ours 29462 times,
    both LoadAll functions once.
- **Round 69 (2026-12-18): all open questions in parallel.** Chris asked for every open question at once, with
  Fable on the hardest: five Fable workers (argument registers, x87 forms, register choice, block layout, calls
  and frames) and two Sonnet (data layout with sibling passes, first passes). The session restarted mid-round;
  all seven were resumed from their transcripts with their work intact.
  - **New count, +17 (6353 -> 6370 of 6789; exact 5958 -> 5969).** Exact: eduiDrawDisabled, eduiItemRender,
    MtxAdd, AIScriptCheckReferenceScripts, Creature::UpdateAttack, CreatureManager::ProcessPush,
    AiLocatorGroupSys::Reset, FixDisplayListBuffers, xJumpAnim, BinkPlayerUpdate (and Creature::SetCharInst, already
    counted). Effective: AIScriptProcess, DisplayListPrintItems, CompoundGeom::GetInertiaTensor, NuMtlInit,
    NuMtlRenderSorted, SplineEditor::DeletePoint, JiggyManager::AddJiggy.
  - **Gains:** ANI_Ani3ExtractAllNodeCurves 61 -> 87, AddBlip(DynLegoBlock*) 71 -> 82, ConvexMesh::Render 78 -> 87,
    EllipseGeom::RayCast 85 -> 89, GenerateDynamicEllipse_ 95 -> 98, edrtlProcFog, GenericDamage, smaller ones.
  - **Open questions answered** (docs/matching.md, Round 69 bullet and the open-question entries): the kept-live
    scale, which parameters a static gets in registers, swapped call-argument registers, `inc [mem]`, mask before
    shift, the one-case byte switch, NuPPUnpack's dead store, NuMtlInit's zero register; NuMtlGetForcedVariant's
    cause found. Fable workers made every exact function of the round; the Sonnet workers gained 9 and 0.7 points.
  - **eduiDrawDisabled is in the PS2's parameter order again** and exact: the November reorder's stand-in local
    was the cause.
  - **Fixed to the PS2:** NUMTL's `context` is `char`; debug.cpp has the PS2's two camera scale statics.
  - **Held:** UpdateHitTargets (the original's store order, 56.4% -> 55.0%), BinkTexturesCreateTiled,
    NuMtlGetForcedVariant, NewStatusBoss3D::Process, GenerateDynamicEllipse_ (an artificial argument cast, 99.7%),
    DisplayListPrintItems' loop test.
  - **Smoke passed on main** with round 69's code (coverage 2880, up from 2862): NuMtlRenderSorted ran ours 3.2
    million times, BinkPlayerUpdate 24452, AIScriptProcess and AIScriptCheckReferenceScripts 17976 each,
    UpdateAttack 8489, NuMtlInit once.
- **Round 70 (2026-12-18): Fable on the uncounted functions.** Seven Fable workers, one per area: pickups,
  splines and the editor (r70g), the level manager (r70b), creatures and players (r70d), the GUI (r70f), the AI
  (r70c), the PC renderer (r70a), DynoSDK physics (r70e). All seven merged; none dropped a function.
  - **New count, +74 (6370 -> 6444 of 6789, 94.92%; reccmp exact 5969 -> 6021, 52 more).** By area: the AI
    18, all exact (MidSpecialMove, AIScriptOpenFile, Action_Idle, Action_MoveAwayFromNode,
    Action_ResetToCheckpoint, Action_FaceDirection, Action_GoToLocator, Action_MoveToRandomNode and ten more);
    DynoSDK 16, 8 exact (BoxGeom::RayCast and SphereCast, HingeJoint::ConnectBodies, LoadFromSpecialObjects,
    UpdatePlatforms, RenderMyTri, SupportPoint, GetManifoldBoxEllipse) and 8 effective (ClipQuadToBoxFace from
    35%, MeshGeom::RayCast from 63%, GetManifoldSphereCapsule from 56%, Joint::PlaneSpace, RigidBody::Reset and
    three more); the PC renderer 10, 9 exact (NuGScnUpdate, NuGHGCreateBuffers, ReadVertexBuffers,
    PCRndrDrawItemInstanced and Morph, ShaderParameterDefault, the shader filter view's Initialize,
    GetVertexFlags and HasNoVariantAndFlag) and NuGHGFixupGobj; the level manager 9, 8 exact (SortRoomInfo from
    40%, GetReflectionMtx/Pos, RegisterShootable, ResetShootable and more) and CollideAbilityTrigger; pickups,
    splines and the editor 9 (CalcFaceMtx, FindSplineMtx, FindSplineMtx_90, GenerateDynamicEllipse,
    edrtlBurnoutFileLoad, eduicbProcessGradPick exact; PickBlock, GenerateDynamicEllipse_, eduicbProcessSlider);
    creatures 6 (ResetDynamicCreature, FPSPlayer::Jump, RotateMasksTo exact; ProcessBegin, UpdateAnimState,
    DropLegoPickups); the GUI 6 (GUI_GetBoughtCheatText exact; ButtonWall::Process and Render,
    GUI_DrawGoldModeBar from 79%, GUI_DrawMaskIcons, GUIText::Draw). GUIList::Render (95.6%) is not counted.
  - **Gains:** ClipPolyToPlanes 63 -> 96, ClosestPointOnTriangle 74 -> 97, AddEdgeCollisionToTerrSeg 77 -> 99, FindShootable 81 -> 97, ShaderCompilerBase::Configure 93 -> 99,
    AIPathCnxControllerCreate 87 -> 96.5, NuGHGFixupGobj 83 -> 93.5, DropLegoPickups 92.7 -> 99.1.
  - **Rules found** (docs/matching.md, Round 70 bullet): where a return's epilogue lives (corrects round 64's
    note), a pointer set after a loop's entry test is the compiler's, the PS2's local list as the source shape,
    the `_VUVEC` aggregate copy, VuVec::Set and `+=` holding later stores back, the product after the join,
    inline accessors returning int, a static's parameter order steering its caller. The Fable workers made 52
    functions exact in one round, against 11 in round 69. The open `fst local; fstp
    member` question is answered (NuGScnUpdate).
  - **Behaviour fixes:** eduicbProcessSlider's snapped value is `(steps * dynascale) * granularity` as in the
    original (ours multiplied by the granularity first; reccmp had called it effective);
    EllipseGeom::SupportPoint returns the position's w, as the original does.
  - **Accepted at review as faithful structure:** three uninitialised locals in AI actions (the original reads a
    parameter's shared slot on the path that never assigns them; the stand-ins copied the same parameter),
    NuGHGFixupGobj's cursor copy of its parameter (the original stores the copy to its own slot, 0x545717),
    DynoScene::UpdatePlatforms' collision flag set and tested twice, CShopRoom::IsPirakaHint as an inline
    accessor (the original's code is the accessor's), ClosestPointOnLine moved into GeometryFuncs.cpp (its
    file by the original's layout).
  - **Held for Chris:** named locals the PS2 lacks (GenericDamage 98.88 -> 100, UpdateGlass 85.5 -> 100,
    GUI_GetHealthUpgradeText -> exact), GUI_GetLevelInfo's `char` loop variable (99.72), GUI_DrawBossHealthIcon's
    dead initialiser (99.51), ProcessBegin's pointer with no `lea` (+0.7), GUIMaker::Create's inline helper (88),
    two register-only locals (ParseFile, Expand). Held as rounding changes: NuVecMtxTransformArrayPC as a plain
    loop, ClipPolyToPlanes' `^` test, SupportFeature's reference, GUIWindow::Animate's `(double)` cast.
  - **reccmp artefact:** ToyResidentManager::LoadFixPirakaGoldMaterialScene reads 98.53% ("identical apart from
    unnamed addresses"): an `or edx, imm` whose constant now equals Creature::LimitTrajectory's address in our
    build. Its code is unchanged; it stays counted, and it hides one exact in reccmp's count.
  - **r70f re-ran tools/ps2dump by mistake,** regenerating orig/ps2proto/stdump; seven lines checked at their
    recorded line numbers are unchanged.
  - **The held forms Chris then accepted** (Decisions, after round 70) counted 5 more: 6444 -> 6449 (94.99%),
    reccmp exact 6021 -> 6024 (UpdateGlass, GenericDamage, GUI_GetHealthUpgradeText). Smoke passed again on
    main (coverage 2901); UpdateGlass and ProcessBegin ran 15225 times each.
  - **Smoke passed on main** with round 70's code (coverage 2900, up from 2880): 30 of the new functions ran,
    GUIText::Draw 99502 times, PCRndrDrawItemInstanced 59501, DynoScene::UpdatePlatforms and NuGScnUpdate
    about 25770 each, MeshGeom::RayCast 15381, MidSpecialMove and Creature::ProcessBegin 14448 each.
- **Round 71 (2026-12-18): a Sonnet sweep of round 70's rules.** Seven Sonnet workers, one per area, each with
  round 70's rules as a checklist (the sign in the original's code and the form it calls for) and its area's
  round 70 report. All seven merged; none dropped a function. They handed back after 14-36 minutes, two when
  their context filled, five when nothing more was moving.
  - **New count, +5 (6449 -> 6454 of 6789, 95.07%; reccmp exact 6024 -> 6028).** Exact: xPuzzleRepeat (62% ->
    exact, the shared statement after the if/else), LegoPickupScreen::Process (the kept-live scale through
    operator[]), edpartInstanceMenu (its global `static`, as the PS2 declares it), NuPSFileOpen (an
    uninitialised local, as in the original). Effective: NuRainProcess.
  - **Gains:** ProcessContextMovement 81 -> 95 (arms in the original's layout order), GenWeapon::Render 80 -> 92
    and CheckFeetInWater 49 -> 57 (`_VUVEC` copies), PickupManager::Slot30 91 -> 96 and Render 93 -> 97,
    WeaponJointFunc 89 -> 93 (VuVec::Set), GenLinearPoints 84 -> 88, MeshGeom::GetMinMax 92.5 -> 95.5 and
    ShaderCompilerBase::Configure 99.1 -> 99.8 (string annotations), CUT_FindCharacters, FillBuffer.
  - **Missing string annotations:** a literal with no `// STRING:` shows in reccmp as `push 0x5f....` against
    ours naming the string. A scan of every diff found one game function with it (GetMinMax) besides
    Configure; the other seven are C runtime library code.
  - **Reviewed at merge:** WeaponJointFunc's comment named a cause its build does not show (the JointMtx store
    still comes first in ours); corrected to what changed (the later products). Two held diffs are rejected,
    not asked: Action_VisorakSpawnRandomNormal's test order and LevelEditor::DrawButtonText's duplicated
    expression contradict the original's code.
  - **Open behaviour difference:** Action_RoodakaMove (97.83%) rounds `1.0f / t` to 32 bits through
    [esp+0x1c]; the original keeps it on the x87 stack (`fld st(0)`, 0x44541e, 0x445424). Eight rewrites found
    no form.
  - **Held for Chris:** PickupManager::Render and Slot30 with `short AngX[1]` (an array for a scalar the
    original keeps in a word slot: both to 100%), Creature::GenerateLegoParts with a value local for
    cdata->LegoMaskPickup (79 -> 85). Held, lower or not the original's structure: NuSoundSetSampleTable
    (drops the original's dead zero store), CutSceneController::SetCutscene, NuFileRead, RenderPuzzle,
    xCutscene, PuzzleSegmentCompleted, EllipseGeom::RayCast, AddPart, DebrisProcessControlChunks.
  - **What is left** is mostly register allocation and frame-slot order: about 20 functions where every
    declaration order compiles alike (slots follow use, not declaration), callee-saved zero or one registers
    the original keeps only in scratch registers, and block-local saves (`push ebx ... pop ebx`).
  - **Smoke passed on main** (coverage 2904): NuRainProcess ran 26973 times, LegoPickupScreen::Process 1085,
    NuPSFileOpen once.
  - **The held forms Chris then accepted** (Decisions, after round 71) counted 2 more: 6454 -> 6456 (95.10%),
    reccmp exact 6028 -> 6030 (PickupManager::Render and Slot30). Smoke passed again (coverage 2905);
    Render ran 26940 times.
- **Round 72 (2026-12-18): one Fable researcher on stack slots and callee-saved registers.** Chris approved a
  single Fable worker on the residue of most remaining near-misses: 28 functions where the frame slots are a
  permutation of the original's, or a variable or constant sits in another callee-saved register, and no
  source or declaration order moves it. 48 minutes; it stopped when its experiments filled its context.
  - **New count, +2 (6456 -> 6458 of 6789, 95.12%; reccmp exact 6030 unchanged):** AIPathNodeDistanceToPathNode
    (96.7% -> effective) and GUI_DrawMaskCan (98.0% -> 99.3%, effective).
  - **Rules** (docs/matching.md: the stack-slot, callee-saved and hoisted-constant entries, and the Round 72
    bullet): the slot count is taken before tail merging (source copies of a merged block each count), shared
    slots sort by their heaviest occupant, parameter homes are reused first, and an address-taken local keeps
    its own slot unless its callees are in the same file. Register weights measured (an arm about 0.58, nesting
    multiplies, a definition counts, a block-local life gets a block-local save), and when a constant takes a
    register (four or more integer stores of it with calls between; float zero stores don't count).
  - **AIPathNodeDistanceToPathNode:** the reduced-route range failure joins the `cnxix == 255` test, as the PS2
    does (its warning there is stripped on the PC). **GUI_DrawMaskCan:** the status icon queries take the PS2's
    `VARIPTR destination`, through the PS2's tempVp and tempVp2 locals.
  - **Tools:** tools/slotnames.py (names the slots slots.py prints, from a `/FA` listing) and tools/slotprobe.py
    (measures the count each of our locals sorts by). The experiments are kept in build/scratch/r72-experiments/.
  - **Open:** Action_PlayCutscene's icut and GUI_DrawRadar's rad (one more reference in the original than
    its code shows), Profile::SetRequirement's held ecx, SetCutscene's edi against ebp, Action_CreateCreatures'
    constant 1 in esi. Held: SetCutscene without its type local (the original's double evaluation, 63%).
  - **Lead:** 125 GUI query functions take `void *destination` where the PS2 has `VARIPTR destination`;
    GUI_DrawTextTicker (62.5%) passes `&tempBuff` to seven of them (round 73: no gain there, the PS2's
    ticker has no VARIPTR local).
  - **Smoke passed on main** (coverage 2906); AIPathNodeDistanceToPathNode ran 7576 times.
- **Equivalence phase (2026-12-22): every uncounted function's behaviour compared with the original's, path by
  path, and what differed fixed.** Chris's direction (Decisions, 2026-12-21): the uncounted functions need not match
  byte for byte, but the game must run equivalently, because the code will be modified later (plugin hooks). Opus
  workers, four units at a time plus one tool worker, 03:09-07:17 UTC (after Chris reset the store). E01-E18 took the
  127 functions with no verdict (50 small 80%+ functions from rounds 79-83, the wrap-up's 5 partial verdicts, the 72
  of lists F02, F03 and F06-F13); R01-R08 re-read the 79 functions with an earlier verdict that automated-search
  commits (variant search, permuter batches) had changed since; t01 built a differential tester; D01 re-checked
  three functions on its evidence. Follow-up units from Chris's answers, 15:08-20:46 UTC: a01, i01, t02, e19, c01,
  v01, e20, e21 and e22 (below); v01 and e20-e22 took the counted functions too. Method, checklist and every finding:
  build/scratch/briefs/behaviour.md (the lessons are in docs/matching.md, Behaviour equivalence); verdicts:
  build/scratch/equiv/verdicts-*.txt, all of them in build/scratch/wrapup/verdicts.txt; merge log:
  build/scratch/r83-agents.txt.
  - **206 functions, 209 verdict lines (the latest verdict per address counts): 168 same, 37 fixed, 1 differs.**
    (Corrected 2026-12-22 after a01, which fixed rtlGetFogSet and ClosestPointsLineLine: the first pass ended at 35
    fixed and 3 differing.) E01-E18's 127 and R01-R08's 79 do not overlap (the two FindBestSplineKVal entries are
    different overloads, 0x4a4510 and 0x4a3ca0); D01 re-checked three E functions, a01 two. E01-E18 with D01 and a01:
    102 same, 25 fixed, none differing; R01-R08: 66 same, 12 fixed, 1 differs. All 37 fixes are merged (35 in 22 of
    the 25 unit merges, where e01, e11 and r08 merged shape changes only and e04 and r05 had nothing to merge; a01's
    two in its own). 21 of them lowered the function's score and went in under Chris's behaviour-fix ruling
    (BH_ALLOW_DROP; a01's ClosestPointsLineLine, 84.2% -> 77.4%, among them); the other 16 rose (a01's
    rtlGetFogSet, 98.2% -> 99.4%, among them). Two of the wrap-up's five partial "same" verdicts were wrong
    (AIFollowPathAwayFromDestination, AISysCharacterTestPathCnx), and the re-checks found a difference in 12 of the
    79 functions whose earlier verdicts they re-read (none in R08's 9).
  - **Notable fixes, the gameplay and visible ones first:**
    - AIFollowPathAwayFromDestination (e12, 70.7% -> 95.2%): its goal-node arm was the `else` of
      `if (used_intersection)` instead of `if (NULL != ai->nextcnx)` (0x4e001d -> 0x4e0241, 0x4e0150 -> 0x4e0266):
      with no next connection ours kept a stale goal, and when CalculateIntersection returned 0 it overwrote the next
      node's goal with the goal node's position.
    - PCRndrDrawItemFaceOn (r04, 76.9% -> 85.7%): the sprite corners are built about face's translation row, the
      world position NuMtxCalcCheapFaceOn copies there (0x55a250-0x55a456), not about the rotated offset: every
      face-on sprite of an item away from the origin was drawn displaced.
    - GUI_DrawTextTicker (r01): ours re-tested `letter[0] == 0xa3` after choosing the cursor glyph, so a ticker
      character equal to the sentinel blinked as the cursor (0x463f4a, 0x464092, 0x46409a -> 0x463f50).
    - WeaponManager::ProcessBullets (r01, 66.9% -> 65.5%): an attached particle's matrix w (fxMtx.m[3][3]) was the
      unwritten w of a `drawpos + v` temporary where the original takes drawpos.w = NewPos.w (0x4b331c-0x4b3383);
      the detonation pull-back rounds y and z as the original (0x4b2d7f-0x4b2e2e).
    - edrtlDrawRTLInfo (e14, 94.8% -> 99.7%): `y += h` after the alternate-setting line (0x4f3253), so the editor's
      "**LOCKED**" no longer prints over it.
    - charbaseInit (r07, 48.4% -> 47.6%): the free list's last succ was cleared at the bound, `[maxchardefs - 1]`,
      where the original uses the loop counter n (0x4cbb70-0x4cbbb4): another address only when maxchardefs <= 0
      (the game passes 110).
    - CreatureManager::ManageAICreatures (r02, 74.9% -> 63.3%): a removed creature's respawn bookkeeping is guarded on
      aicreat, the pointer it reads, as the original (0x41c8b6); ours tested cinfo and read through a null aicreat
      when aisys->creatures is NULL (with AiIndex 0: unreachable today). Its spawned creature's AI fields are
      copied in the original's order (0x41cf3f-0x41cf67).
  - **The other fixes, by class** (examples and source forms in docs/matching.md):
    - Store and load order from the automated searches: a store through one pointer moved past a read through another
      that may alias it. Value-neutral unless the two overlap: CreatureRoomStuff::Process, ReadTexAnimSet and
      ReadTexAnimSet2, charbaseSetAnim, AddPart, AISysCharacterTestPathCnx, AddVariableShotDebrisEffectTimed5,
      Creature::Creature, LevelManager::FindContextMovement. GetManifoldTriangleBox lacked a store (BoxF.Radius = 0
      before ClipFeatures, 0x5b1d63), the same value today.
    - Rounding points (a value stored and reloaded where the original keeps it on the x87 stack, or the reverse):
      Action_RoodakaMove, PickupManager::Process, TargetManager::HitTarget, charbaseUpdateInst, VFX_UpdateSystems,
      WithinConnection, IndexLights, NuLgtLaserDraw, PCStencilCylinder, Creature::UpdateAiJump,
      Creature::NewDefaultMove, FPSPlayer::Render, FPSPlayer::ProcessMove and NuCameraBuildClipPlanes (D01,
      84.6% -> 89.3%: the original builds NearFarPlanes._30 from the dot product it stored with `fst [esp+8]` at
      0x538964, `fld [esp+8]; fadd farclip` at 0x5389a7-0x5389b1, while NearPlane.w and _31 use the x87 copy; the dot
      now written at each of its three uses, as the PS2's code has it). Neutral on the main thread except in
      exponent range; IndexLights runs on the loader thread, above single precision, where a quotient just under an
      integer could round up before its truncation.
    - Groupings: unbracketed sums and products MSVC regrouped (NuWindUpdateArray, DynoScene::SolveConstraints), and a
      sum grouped differently in each copy of an unrolled loop (FindBestSplineKVal, 92.3% -> 80.1%).
    - Signed zero: FullReflect's merged negation `-(a + b + c)` gave -0.0 where the original's fchs per term gives
      +0.0 on exact cancellation (89.7% -> 72.4%; Chris kept the trade on a NaN's sign bit, Decisions 2026-12-22).
  - **Left differing: 1** (3 at the first pass; corrected 2026-12-22 after a01, i01 and c01). Chris chose to apply
    the held fixes of the first two and to turn on identical-function folding for the third (Decisions, 2026-12-22),
    and a01 found exact forms for both: ClosestPointsLineLine (e09: one Clamp01 site inlined where the original
    calls it, 0x5a42ce-0x5a42d9, so the sign of a zero s differed when -(c/a) is negative and below half the
    smallest denormal) now calls Clamp01 there, with Clamp01 out of line and a file-local inline copy for the
    original's one inlined site (0x5a4245), 84.2% -> 77.4%; rtlGetFogSet (e14: two of MSVC's eight unrolled copies
    grouped the squared distance differently, d's last bit for fogs 0 and 5 mod 8) has the original's grouping in
    all eight copies (0x4ee2ee-0x4ee30a, 0x4ee591-0x4ee5aa: parentheses on each product term, the x term twice),
    98.2% -> 99.4%, where e14's held partial fix scored 80.7%. Left: VFX_Render (r05: it calls vfx_sys.c's static
    RotateX/Y where the original's linker folded them into debris.c's 0x4e35d0/0x4e36c0). Its source stays; with
    both links /OPT:ICF since i01 and c01 those copies fold into debris.c's, so its calls reach the original's
    addresses (in the hook DLL the hooked DebrisMtxRotateX/Y). (NuCameraBuildClipPlanes, e16's DIFFERS, was fixed by
    D01.)
  - **tools/difftest.py (t01, af165d51):** runs the original's code and ours under unicorn on the same random inputs
    (callees stubbed, single and extended x87 precision) and compares calls, non-stack stores and returns, by the
    original's addresses. Report-only. Validated on 150 exact functions (150 same), on pre-fix builds of the wrap-up's
    fixes (DIFFERS where random inputs reach them) and by mutation (20 of 21 caught). Survey of the 253 uncounted
    functions on d4dea09a: 230 same, 15 DIFFERS, 8 untestable (build/scratch/equiv/difftest-results.txt). Rerun of 20
    of its 23 non-same on main at af165d51: 13 DIFFERS, 1 same, 6 untestable; with `--exec` (counted and one-side-only
    callees run for real) 10, 5 and 5 (build/scratch/equiv/difftest-head.txt, -head-exec.txt). Every DIFFERS of the
    rerun is traced. Real: charbaseInit (fixed), NuCameraBuildClipPlanes (its lone signed-zero store at 0x5389b1 was
    the fDot rounding point, fixed; now same over 1000 inputs plain and with `--exec`, and 6000 more), VFX_Render and
    ClosestPointsLineLine (the differences above). Artifacts: ANI_SimpleAni3PlayerV4Joint_Blend (a table const in the
    original's .rdata, in our .data, filled at random), xAnimEntry (a raw indirect call through random memory),
    TerrainCharacter::Move and HingeJoint::AddConstraints (unread words of locals passed by pointer: the original
    never stores W2.z to LeverB's slot, and PlaneSpace overwrites all of P before reading it), HitTarget (same with
    `--exec`), BinkTexturesCreateTiled (MSVC sinks the pure static leaf BinkRoundSize past malloc and memset; the
    source from before the searches compiles the same way), NuAnimBuffEvaluate_3 and xAnimGroup (D01: a raw call's
    cdecl cleanup scheduled after a stack load or merged into a later call's, so the stub's own pop skews esp; a char
    argument pushed as a dword with stale upper bytes; both same with a scratch fix,
    build/scratch/equiv/difftest-d01-experiment.diff, tools/difftest.py unchanged), PCRndrDrawItemSkin (a random
    pointer, item+0x20, lands in the image range and each side reads its own image; the code up to that call is
    identical). Left untraced: only lines at extended precision (PCStencilEllipsoid; PickupManager::Process in the
    survey), both main-thread functions. (Corrected 2026-12-22: t02's resurvey and e19 traced PCStencilEllipsoid's to
    real differences, a rounding point and two w stores; below.) Its "same" is weak evidence (random inputs, stubbed
    callees); the read decides.
  - **Smoke passed twice with every uncounted function hooked as well** (3092 of 6642 hooked functions called, every
    screen): on 245d6f8c after e06, and on e75af59c after r06 (build/scratch/smoke-all-equiv1.log, -equiv2.log).
  - **Follow-up units (15:08-20:46 UTC), from Chris's answers (Decisions, 2026-12-22):**
    - **a01 (4596c3d5): the held fixes Chris approved.** rtlGetFogSet and ClosestPointsLineLine (above);
      BezierLinePos stores `*pos = pnts[5]` in the original's order y, x, w, z (0x52bb0b-0x52bb31, 98.3% -> 97.1%);
      charbaseSetAnim's blend_time == 0 exit clears state before hold_at_end, as the original's shared exit
      (0x4c8ac8, 0x4c8acf; 89.6% -> 89.4%); FogPal is declared with 257 entries, so FogPalCalc's FogPal[256] write
      (the original's too) lands in FogPal's own padding in our exe, while in the hook DLL FogPal binds to the exe's
      0x651988 and a hooked FogPalCalc writes the exe's glass_mtl (0x651d88), as the original. tools/globalcheck.py
      now lists glass_mtl inside FogPal, a third hit by design. What a01 left: ClosestPointsLineLine keeps its
      destination pointer in ecx across both Clamp01 calls (orig 0x5a43c2, 0x5a4443), where the original holds it in
      esi. It works because MSVC knows the same-file Clamp01 leaves ecx alone; a plugin hook on Clamp01 that uses ecx
      would break ours only (open, below).
    - **i01 (58717f00): the hook DLL links /OPT:ICF,** as the original was linked: identical copies fold into one
      body, so vfx_sys.c's VuMtxRotateX/Y reach the hooked DebrisMtxRotateX/Y (0x4e35d0/0x4e36c0) and the 24
      NuMtxCopy copies become one. Count unchanged (6539). Measured for the scored exe first: ICF there lost 178
      counted functions to naming and pairing artifacts of identical code (91 by 0.0f's constant sharing an address
      with L"", 70 callers of the folded NuPCEmptyFolded stub, 16 annotated functions whose kept copy is another
      object's, 1 by a vtable). MSVC 7.1's ICF folds read-only data too (vtables, constants); no code depends on
      pointer identity except charbaseIteratePOIData's `ChannelFn == handler`, which has no folded callback
      (docs/matching.md, "ICF in the hook DLL only"). Chris then chose ICF for both links (Decisions).
    - **t02 (c61cdeb8): difftest's artifacts fixed and a fresh survey.** Fixed: raw-call cdecl cleanup (found by
      walking to the ret), narrow arguments (masked to the PDB width), random pointers into an image (classed
      layout-dependent), dead out-parameter bytes (probed under `--exec`; plain, the softer "pointee differs"), pure
      leaf calls (compared as a multiset), thin coverage (marked), ICF-folded callees (mapped as one). New class,
      "relies on caller-saved reg across call": ours reads eax/ecx/edx after a call without writing it where the
      original does not, a plugin-hook fragility (ClosestPointsLineLine, TargetManager::HitTarget,
      HitTargetElectric). Revalidated: positive 159 of 160 same and 1 untestable, mutation 19 of 20 caught. Resurvey
      of the 253 uncounted (build/scratch/equiv/difftest-results2.txt; notes, difftest-t02-notes.txt): plain 235
      same, 4 DIFFERS, 4 pointee differs, 3 reliance, 7 untestable; `--exec` 231 same, 8 DIFFERS, 14 untestable. New
      code findings went to e19. Harness lines left unfixed: DebrisProcessControlChunks (a random out-of-range index
      into debris_chunk_control_stack, 0x4e6c1c), GUIMaker::Create under `--exec` (sprintf's stubbed _output leaves
      stale buffer bytes), ShaderCompilerParser::LoadSourceLines under `--exec` (the two CRTs' operator new).
    - **e19 (1ccb3fcd): t02's code findings.** PCStencilEllipsoid sets ay4.w and az4.w = 1 before their transforms,
      as the original (0x5573c7 before the call at 0x55740f, 0x55741b before 0x55747e): ours transformed two axes
      with whatever w the stack held, so ellipsoid stencil shadows were built from wrong axes (the original's two
      stores had been read as a dead a.w and a late ay4.w). It also rounds the corner z sums through memory as the
      original (0x55775c, 0x5577b1-0x5577bc, 0x557779-0x5577e1); 47.8% -> 48.7%. NuMtxPreTranslate sums each
      translation column (z + y) + x (0x56e482-0x56e4b0): a counted function, now exact (81.8% -> 100%).
      TargetManager::HitTarget and HitTargetElectric recompute the matrix address after NuMtxCopy as the original
      (0x4a669e, 0x4a6ec7) instead of relying on ecx surviving the call: the copy goes through the PS2's inline
      VuMtx::NonAlignedCopy (90.6% -> 90.9%, 91.5% -> 95.0%). RenderEllipse re-read the same (difftest's line is an
      artifact: a denormal argument whose bits fall in our image's range).
    - **c01 (b665b3da): the scored exe links /OPT:ICF,** with the counting tools fixed so the fold costs no counted
      function: reccmp_fixes names a folded float constant by its `__real@` symbol and pairs annotated functions
      whose code the linker folded into an identical copy (19 pairs); offsetmatch's pool-constant rule accepts any
      `__real@` name at the address; NuPCEmptyFolded has the original's /Od body; GUIMovie gains the original's
      Initialise/Unload (0x5af030, 0x4b4a00: its vtable 0x5d9210 differs from GUIStyle's in those two slots);
      hook.py names folded addresses by their defining object and hooks 0x414140 NuMtxCopy and 10 more (0x48e980
      VuVecLength among them). 6539/6789 -> 6542/6790: none lost; GUIMovie::Unload, NuPCEmptyFolded and
      DebrisDrawCalculateClipBoxes gained; 85 effective -> exact; reccmp exact 6088 -> 6218 (with e19's). An
      independent Fable audit: merge as is (its optional follow-ups are open, below). Details: docs/matching.md,
      "ICF in the scored exe".
    - **v01 (report only, 18:47 UTC): a behaviour sweep of the 614 effective counted functions**
      (build/scratch/equiv/effective-sweep.txt, on c61cdeb8): 458 clean, 7 with a value difference (list A:
      NuMtxPreTranslate, e19's, and 6 more), 21 order-only (list B: value-neutral unless two objects overlap or a
      hook makes a callee write), 128 harness or tool artifacts, none unclear. fgroup, nanarm and difftest (both
      modes) ran on all 614; dfequiv on the 272 counted through reccmp's effective flag alone (156 proven, the 116
      unproven read by hand); call arguments compared by operand kind (one swap, Action_SetIgnoreAntinodes).
      NuMtxPreTranslate counted because reccmp's effective check excused its reordered x87 instructions as
      relocations, so a regrouped sum passed. difftest showed only two of the six new ones, in 1 run of 400. Chris
      chose to fix list A (e20), restore list B's order (e21) and tighten the counting rule (c02).
    - **e20 (adfb0fdb): list A's six float sums grouped as the original's,** each a 1-ulp difference:
      VuVecDistSqr (0x4a346c-0x4a347a) 88.0% -> 100%, DebrisTransformPoint's three rows (0x533fd4-0x534043) 63.6% ->
      78.8%, PCStencilBuild's caster distance (0x557e59-0x557e98; it feeds the far and fade tests) 96.9% -> 98.7%,
      NuVecMtxTransformH's w, y and z (0x570248-0x5702b4) 84.2% -> 100%, RigidMass::GetTransform's z translation
      (0x5a110a-0x5a1121) 88.6% -> 90.0%, RayCastSphere's b (0x5af130-0x5af146; the hit test and both roots) 96.9%
      -> 100%. All still counted, three now exact; reccmp exact 6221.
    - **e21 (234802c7): list B's 21 order-only differences restored** (value-neutral today, observable to plugin
      hooks). 11 by the linkage of 13 globals, which the original's order gives away: 12 made file-local statics in
      10 functions, the PS2's LOCAL (BossHaloX/Y in Creature::UpdateHitTargets, 0x408fa8; CreatureHaloX/Y,
      default_mover_extra, UPDATEMENUTIME, TESTTESTTIME, WHATSPLINES, BarMoving, nurndr_bloom_mtl,
      DAT_0060526c, DAT_00652cb8), and CloseAllMenus external again, the PS2's GLOBAL (LevelSelected, 0x44d624).
      The rest are statement orders: CreateInstPuzzleByName clears MovedToRoot after FindNamedShootableInit and
      RegisterShootableSingle (0x47e4cb); Action_SetIgnoreAntinodes calls NuStrICmp("FALSE", params[0]) (0x4d7111);
      GameProgressList::InsertBefore and CSListHeader::Insert store before they read (0x47664d, 0x4b639d);
      NewStatusSilverCanisters::Init reads LevelTypeSlot before its store (0x482ae0); GUI_StatusCharIcon,
      AISysCharacterSetPathCnx, cbDeleteYes and cbDeleteNo; GUI_ToggleInvert stores the slider first (0x45b096),
      94.7% -> 89.5%. All 21 still counted, 16 now exact; reccmp exact 6237.
    - **e22 (d1a37b07): the original's order in the 17 counted functions the new counting check (c02) could not
      prove** (Chris's decision: restore them first). 8 restored, all now exact: GenWeapon::PoiTendril calls
      GetBulletDef before it pushes 0.2f (0x453d09), GUI_MotionBlurProcess loads MouseSens first (0x45805d),
      LevelManager::CollideAbilityTrigger stores ray.Length after the Scene loads (0x4736b6), GUIMaker::~GUIMaker
      stores the lists' vtables before EH state 2 (0x4b999b), EdRef::EdRef (0x503e04), EdClass::FindMember
      (0x50447a), edpartDebrisIndexMenu (0x50b7e8), PcCtlInitText (0x527051, 0x527070). 9 not reached, each
      value-neutral, differing in register assignment, push/pop order or scheduling only: ProcessFaceOn3D,
      FPSPlayer::ResetToCheckpoint, xDefinePOI, xDefineJoint, eduiItemSetText, NuHGobjEval, ReadAnimationLibrary,
      BoxGeom::SqrDistance, ClipQuadToBoxFace (the forms tried are in held notes). reccmp exact 6245.
    - **c02: the stricter counting check** (Decisions, 2026-12-22 and 2026-12-23; six rounds and four audits,
      merged on Chris's decision after the worker's own tests, fuzzers and measurement, with no further audit).
      tools/relocsafe.py counts a reccmp-effective function only when it proves it the same code under a pairing of
      the two listings' lines (docs/matching.md, reccmp limits, has the rules and the assumptions): branches in
      place, lines moved only within their basic block and past lines they are independent of (registers, EFLAGS,
      xmm, the x87 stack and status word, memory; a call reads and writes every register), x87 blocks run
      symbolically in both orders, and every register renaming consistent (a dataflow over the shared control
      flow, by register part); what it cannot prove counts only through dfequiv. The rounds:
      - Round 1 (9cf4a525): the dependence check on reccmp's relocations. 6542 -> 6525 on 234802c7. The first
        audit (of 09dd64e4): merge with seven named changes, among them constructed cases it accepted wrongly
        (an fild and an fld of one slot taken as one value, stores capstone doesn't report, a call reading esi,
        xmm registers, an indirect jump) and the register renamings reccmp excuses positionally unchecked.
      - Round 2 (25fb4936-2a6f99dd): the seven changes, with Chris's "Consistency check" (each renaming proved by
        a dataflow). 6542 -> 6498 on cbecc369: e22's 9 and 35 renamings it could not prove.
      - Round 3 (0994318c, 7329212a; Chris's "Refine, then re-audit"): what a ret and a call use modelled by
        convention, saves, values not names, partial registers, joins. 6515.
      - Round 4 (e341dea9, the re-audit's named changes): the original relies on custom conventions for globals
        too (`call RigidMass::Initialise | mov eax, ecx | ret`, 0x5a18b0), so every function's live-out takes
        what its callers read after it returns, in both images (a least fixpoint over the call graph). 6510.
      - Round 5 (437509b3, the fourth audit's A-E, on 7329212a): a callee's restoring pop is no write, a
        conditional jump reads EFLAGS, cmovcc/bsf/bsr/cmpxchg read their destination, a partial store into a
        saved slot, flags read after a call rejected. Chris's standing rule from here: the check is sound, and
        what stays unproven stops counting. (Not measured: the disk floor.)
      - Round 6 (2eac0948 and fad29a1c; the final audit's F1, F2, G, H, I and B4/B5, on e341dea9): only a
        switch's dispatch through a listed table goes to the table's labels; lines the walk from the entry can't
        reach (exception handlers, catch blocks) are checked from an entry with every register in place, and see
        an escaped frame; an address the image holds as a value is a function of its own in the call graph; an
        address-taken function's live-out has eax and edx (Chris's decision, 2026-12-23); constructors of
        template classes are recognised. Tests 85/85; the audits' fuzzers against the final code found no
        accepted pair that executes differently (fuzzC 80000 pairs, 4980 accepted; cgfuzz 30000 call graphs;
        fuzzA 20000 callees; x87mut 40000 --mix; intfuzz 40000).
      - **The cost: 6542 -> 6502 of 6790 on cbecc369** (95.76%; 1346961/1711780 bytes, 78.69%): of the 251
        reccmp-effective functions 48 are rejected and 10 of those counted through dfequiv. The 40: e22's 9 not
        reached (order: ProcessFaceOn3D, FPSPlayer::ResetToCheckpoint, xDefinePOI, xDefineJoint, eduiItemSetText,
        NuHGobjEval, ReadAnimationLibrary, BoxGeom::SqrDistance, ClipQuadToBoxFace); 23 renamings it can't prove
        (saves the frame walk can't see through a callee, `push ebx` for `push ebp`: GUI_ChangeControlDevice,
        AIPathNodeUpdatePos, edpartDoInput, AllocateVoice, edrtlDrawRTLInfo, edrtlDrawFogInfo; a callee that may
        read a renamed register: UpdateAnimState, Action_VisorakAttackShort, Action_PlaySfx; an indirect call's
        edx renamed: BinkTexturesSetStates; pushes paired crosswise: SetBodyAnim, GUIText::Draw,
        DisplayListPrintItems, GetManifoldEllipseEllipse, BinkTexturesDrawTiled, NuHeapFree, AppendBytes; a
        register the original's callers read after the call: MemWatchStop, NuLstCreateBuff, NuUTF8ToUnicode,
        NuSoundPlay3dPri; EmitAttribute, two zeros; DrawMenu, whose `jmp eax` may land on any line); and round 6's
        8, all from H: callbacks whose address the image holds and whose eax or edx at the ret differs from the
        original's (GUI_MemActiveSlot, GUI_ToggleWidescreen, GUI_ToggleInvert, fnGUIWindowAlign and
        fnGUIWindowVAlign, the two through offsetmatch's aligned rules, eduicbProcessSlider,
        GetManifoldTerrainBox, and DynoTri::SphereCast, whose edx its callers MeshGeom::SphereCast and
        ConvexMesh::EllipseCast, virtual and so address-taken, leave at their own rets).
        Round 5's changes and F1, F2 and G changed no count. progress.py takes 7.6 minutes with the check, 2.5
        without.
    - **Smoke passed on main** after i01 (smoke-icf2 on 58717f00, 3093 hooked), e19, c01 (6652 hooked, 3100 called),
      e21 and e22. smoke.py runs the install and the game from the main tree whatever tree it starts in, and its
      `--out` is relative to the main tree, so a worker branch is merged to (local) main before its smoke.
  - **6502 of 6790 (95.76%) under the stricter counting rule (c02, 2026-12-23); 6542 (96.35%) before it; reccmp exact
    6245.** progress.py on aed48218: `6502/6790 functions (95.76%), 1346961/1711780 bytes (78.69%)`; exact 6040; the
    40 no longer counted are the ones c02's check cannot prove the same code (listed above), none shown to differ. The
    final all-hooked smoke on that build passed (565 s, 3099 hooked functions called). Since h01 (Chris's decision,
    2026-12-23, "Align with the rule") tools/hook.py hooks only what progress.py counts (build/counted.json), so the
    38 of those 40 it hooked run as the original's code until proven: 6402 -> 6364 hooked, exact ones unchanged.
    (Corrected 2026-12-22: the first pass ended
    at 6539 of 6789 (96.32%, +6), 1366709/1711775 bytes (79.84%), reccmp exact 6088.) c01 added 3 to the count and 1
    to the total (progress.py on b665b3da: `6542/6790 functions (96.35%), 1367432/1711780 bytes (79.88%)`); e20-e22
    left the count unchanged and raised reccmp's exact count: 6218 after e19 and c01, 6221 after e20, 6237 after
    e21, 6245 after e22. The first pass: progress.py on bae55d20:
    `6539/6789 functions (96.32%), 1366709/1711775 bytes (79.84%)`. Newly counted: DynoScene::RayCast exact (the
    round-30 "uninitialised ClosestBody" was a misread, e09); Action_RoodakaMove and edrtlDrawRTLInfo effective;
    ReadTexAnimSet and ReadTexAnimSet2 at lower scores (95.7%), and NuCameraBuildClipPlanes at 89.3% (D01), proven the
    same code by dfequiv once their stores and its rounding point were the original's. Raised with no behaviour
    change: WaterArc::Render 82.7% -> 97.2%, NuRndrGScnObjClipFlag 93.4% -> 97.9%, HingeJoint::AddConstraints 71.0% ->
    75.1% (r08: C[4].J2a stored before C[4].c as the original, 0x5ae058-0x5ae07f; disjoint fields, nothing between).
  - **Held: 13 of the first pass's 17 diffs** (build/scratch/held/e*_ and r0*_; r08_HingeJoint_raise.diff is the
    committed one; corrected 2026-12-22: a01 applied e08, e09, e13 and e14): value-neutral forms that lower a score:
    store orders no source read can overlap (AIMoveToDestination, NewStatusSilverCanisters::SubProcess,
    NewStatusBoss3D::Process, EffectsEdProcessTimeline, PCStencilCylinder's ext read), MapRoomStuff::Process's copy
    before a call that writes nothing, ProcessHints without the store-back, PuzzleSegmentCompleted's inline copy,
    PickupManager::Find's MemSize local, GenerateCollSpline's reloads, TerrainCharacter::Move without the Move_ copy,
    CreateShape's reload of MeshGeoms after the allocation (r08, 76.98% -> 64.98%); NuRndrBurstObjEnd's reread (a
    reccmp alignment artifact, 61.7%). Applied by a01: BezierLinePos's and charbaseSetAnim's store orders, and
    ClosestPointsLineLine and rtlGetFogSet in full (not e14's partial fix). Added since: e19's two PCStencilEllipsoid
    frame-block shapes (bytes only, 47.2% and 47.0% against 48.7%; e19_PCStencilEllipsoid_block.diff) and e22's
    notes on its 9 functions not reached (e22_*.diff; e22_xDefinePOI covers xDefineJoint, and
    e22_CollideAbilityTrigger records the forms tried before e22 found its fix).
  - **Open** (corrected 2026-12-22: the three follow-up units open here at the first pass, a01, i01 and t02, are done,
    above):
    - A hook fragility: ClosestPointsLineLine keeps its destination pointer in ecx across both Clamp01 calls where the
      original holds it in esi (orig 0x5a43c2, 0x5a4443; ours 0x4ba9ed, 0x4baa6e; difftest's reliance class lists it).
    - A fidelity item for a later source pass: nuanimv3.c's CurveSetMask table `{2, 1, 8}` should be `static const`
      (the original's is in .rdata at 0x5e02dc, ours in .data at 0x60e794; nothing writes it; it caused a false
      difftest DIFFERS, r06). The other one listed here, the stale comment above CalcGameCompletion's mult in
      profile.cpp (r04), is fixed (comment only, the second docs pass).
    - The c01 audit's optional follow-ups: hook.py rebinds the dict `defined` to a bool near line 696 (rename it);
      progress.py swallows match_folded_aliases' over-fold and contested warnings (print them); report names can show
      a fold-mate (0x59eac0 EdShootableHelper for RigidHelper, 0x4b4a00 EditorObject::GetMtl), so hook.py's
      `--skip`/`--also` by name prefix can miss (addresses work); float_constant_nodes' docstring says 0x5fb8b8 for
      0x5fb8d8. DebrisDrawCalculateClipBoxes counts on reccmp's effective flag alone (dfequiv UNPROVEN on memory
      versioning; the audit judged it behaviour-neutral).
    - difftest: Side.norm maps a pure leaf's float argument whose bits fall in our image's address range (denormals
      of about 5.9e-39 to 1.3e-38) to an image entity on our side only (RenderEllipse, seed 91); and t02's three
      harness lines (above).
    - e22's 9 counted functions not reached (held notes).
    - For a later bytes pass: some re-check targets gain score with the original's store order restored
      (HingeJoint::AddConstraints +4.1, merged).
- **Equivalence baseline (2026-12-21, during round 83): the game runs with all of our code.** A headless smoke run
  with every uncounted function hooked as well (`smoke.py --also` with all 276 addresses, from main at round 83's
  base) PASSED every screen: 6643 functions hooked, 3093 called (2935 with counted code only); 275 of the 276
  uncounted were hooked, 158 of them ran (NuCameraClipTestExtents 16.3 million calls, PCRndrDrawItemSkin and
  PCShaderSetMaterialParameters 6.8 million each, AISysCharacterTestPathCnx 3.2 million). The 117 that did not run
  are the equivalence phase's first concern: the route never reaches them (lists in
  build/scratch/smoke-all-r83-*.txt).
- **Wrap-up checkpoint (2026-12-21, 22:00 UTC): every Sonnet list below 80% (S01-S16), F01 (Fable) and the
  80%+ lists F04-F05 done; launches paused while /nix/store is full (Chris will free it).**
  - **6533 of 6789 (96.23%, +2 since round 83's recount); reccmp exact 6086.** Newly counted: GenWeapon::ProcessFire
    99.5% and edppSaveEffects 99.9% (effective). Big rises that do not count yet: PCShaderSetMaterialParameters 99.5%,
    LoadInclude 96.2%, VuVecSplinePoint 93.7%, NuAnimBuffEvaluateX_3 91.6%, DrawSpline 88.5%, NuPartDrawBatch 86.5%.
  - **Behaviour:** 155 functions have a verdict (build/scratch/wrapup/verdicts.txt); 9 were fixed and none is left
    differing. Fixes: FPSPlayer::Render, SmartTextEx, DrawSpline, FindBestTarget, TerrainCharacter::Move and
    PCStencilEllipsoid (rounding points), ProcessLink and JumpAttack (fidelity, value-neutral), CalcGameCompletion and
    RenderCapsule (score drops Chris approved: behaviour over score).
  - **Smoke passed on main** (coverage 2948), and with every uncounted function hooked (252 of 253 hooked, 144 ran,
    coverage 3091): FindBestTarget ran 87379 times, Move 52780, FPSPlayer::Render 46346, CalcGameCompletion 3064.
  - **Accepted as plain source shapes (revertible):** NuPartDrawBatch's walked corner pointer; DrawButtonText's repeated
    `sh - h - 5` (9a7da19f).
  - **Held:** TriggerLoadingPtl as an inline (shape only, GoldCanisters -23; evidence LoadingScreen.cpp was /Ob2);
    the stencil scratch block with an unreferenced pad (Ellipsoid 61.3%; a new kind); DrawLinks' row pointer (82.0%,
    not in the PS2); JumpAttack's block-local pos; RoodakaMove's spline helper; Geom.cpp at /Ob2.
  - **Left:** the 80%+ lists F02, F03, F06-F13 (72 functions), then the equivalence phase (Opus): 50 small 80%+
    functions from rounds 79-83 with no verdict yet, 5 partial verdicts, and the 72 above
    (build/scratch/equiv/worklist.txt). build/scratch/equiv/ also holds s10's differential x86 interpreter.
- **Round 83 (2026-12-21): two Fable workers on the last small 80%+ functions, the /Ob2 research, and the wrap-up's
  first lists.** r83a (11 game functions, 87 minutes) and r83b (12 engine functions, 65 minutes); r83c (Sonnet) on
  /Ob2. The wrap-up (Chris, during the round) started alongside: Sonnet lists F04 and S01-S07, S10 so far.
  - **6531 of 6789 (96.20%, +21); reccmp exact 6070 -> 6086.** Round 83 counted 15 of 23. Exact:
    GUI_WaitForKeyPress, LevelManager::GetPointOfInterest, ClassEditor::FindNearbyObject, EllipseGeom::RayCast,
    GUIList::CreateDynamicEntries, NuRndrSetSpecularLight, NuMtlGetForcedVariant, NuFileLoadBuffer,
    NuSoundSetSampleTable, bgProcAbortAll. Counted without being exact: xCutscene 99.7% (the per-arm store applied
    by me, revertible), eduicbRenderTexturePick 99.7%, NuConfigWrite 99.6%, PCStencilPols 98.5%, DynDebris::Render
    98.4%. eduiMenuProcess became exact with edui.c at /Ob2 (Chris).
  - **The wrap-up's lists counted 6:** AmbSfxMgr::CheckSplines, DayNightStuff::Process,
    LevelManager::FindPointsOfInterest, CUT_FindCharacters exact; Creature::UpdateHitTargets 98.0% (from 56.4%) and
    Camera::CalcPlayerCamera 88.5% counted as effective. Two behaviour fixes (FPSPlayer::Render, SmartTextEx).
    81 behaviour verdicts so far (build/scratch/wrapup/verdicts.txt): 2 fixed, none left differing.
  - **Rounds 79-83 together:** ten Fable workers counted 60 of 119 targets. Sonnet's wrap-up lists count 0-2 each.
  - **Held for Chris:** Geom.cpp at /Ob2 (r83c: +1 counted, no loss); RoodakaMove's spline helper (94.2%, no PS2
    trace); drawSquare's natural vertex order; VFX_Process arm order (s01).
  - **Smoke passed on main** (coverage 2946). The first recount was taken while I fast-forwarded main mid-build and
    showed 42 functions gone; the clean rebuild showed none.
  - **/nix/store 7.1 GB free.**
- **Round 82 (2026-12-21): two Fable workers on the 90%+ band and a Sonnet sweep of folded-helper copies.** The next
  24 untouched functions under 1.2 KB, game code and engine (74 and 54 minutes); the sweep took 5 minutes.
  - **6510 of 6789 (95.89%, +14); reccmp exact 6063 -> 6070.** Exact: LevelManager::ProcessContextMovement, CalcLevelProgress and FindSplineGrowables,
    SoundVoiceManagerPC::UpdateVoices, SplineEditor::DrawBezierLine, RigidHelper::CreateObject, and LoadLevel
    (counted as assumed: LoadLevelProgress volatile, Chris's ruling after round 81). Counted without being exact:
    InitEffectMtls 99.7%, FindCheckpoints 99.5%, eduiMenuProcess 99.2%, GenWeapon::Render 99.0%, ProcessNodeLOS
    99.0%, UpdatePlayerCamera 98.2%, Action_PlayCutscene 97.7%. Raised: WeaponJointFunc 94.6%. 10 of 24 unchanged.
  - **Behaviour fixes:** eduiMenuProcess returns 0 after a callback ends the frame (it returned the callback's
    value); GjkConvex::GjkRayCast's loop test reads Tofi back from memory, as the original rounds it.
  - **The folded-copies sweep found nothing more:** every called copy compiles to the original's bytes; the rest
    are emitted but never called.
  - **Rounds 79-82 together:** eight Fable workers counted 45 of 96 targets.
  - **Left untouched under 1.2 KB:** 18 at 90%+ (two of them set aside: DynoScene::RayCast and
    CalculateRightIntersection), 16 at 80-90%, 33 at 70-80%; 53 more at 90%+ and 28 at 80-90% are larger.
  - **Held for Chris:** a per-file /Ob2 for edui.c (eduiMenuProcess exact by a proxy scorer; rtl.c would lose one).
  - **Smoke passed on main** (coverage 2935); UpdateVoices ran 27101 times, ProcessContextMovement and
    CalcLevelProgress 15916 each.
  - **/nix/store 7.3 GB free** (8.7 at the round's start).
- **Round 81 (2026-12-21): two Fable workers on the 90%+ band.** 24 untouched functions under 1.2 KB; 43 and 61
  minutes.
  - **6496 of 6789 (95.68%, +12); reccmp exact 6054 -> 6063.** Exact: ProcessInputs, FPSPlayer::PickupCounter,
    SpineResidentManager::RenderCharInst, AIPathCnxControllerCreate, GUIList::Render, charbaseRenderInst,
    eduiAddGradPickCFG, NuRndrQueueGobjEx, NuFileOpen. Counted without being exact: AddEdgeCollisionToTerrSeg and
    Creature::UpdateTerrChar (dfequiv proven once the local copies of folded helpers compile to the original's
    bytes), ClipPolyToPlanes (98.1%). 10 of 24 unchanged.
  - **Behaviour fix:** levelmgr.cpp's BoxesOverlap tested the boxes the wrong way round (the debug draw only).
  - **Rounds 79-81 together:** six Fable workers counted 32 of 72 targets; Sonnet rounds 71-78 counted 15 in all.
  - **Smoke passed on main** (coverage 2929); charbaseRenderInst ran 94500 times, ProcessInputs 28932.
  - **/nix/store 8.7 GB free** (devbox-gc deleted nothing; see the decision entry).
- **Round 80 (2026-12-21): two more Fable workers, structural rewrites at 80-90%.** The next 24 under 1.2 KB, game
  code and engine; 76 and 62 minutes.
  - **6484 of 6789 (95.51%, +9); reccmp exact 6046 -> 6054.** Exact: SetPalNtsc, Action_StrafeAttack2,
    AddTerrSegmentsFromSpline, TerrainCharacter::DebugSimpleTerrCast, WavReader::Read,
    charbaseDefineCharacterByName (and charbaseAllocInstByCharDef, counted before), NuHGobjRndrMtxDwa. Counted
    without being exact: do_Pad_flymode_camera (99.0%, a behaviour fix), ConvexMesh::Render (95.1%). Raised:
    FrontEnd::Process 95.2%, Action_StrafeAttack 96.6%, LevelEditor::Load 90.2%. 11 of 24 unchanged.
  - **Rounds 79-80 together:** four Fable workers counted 20 of 48 functions at 80-90%. Untouched in that band: 44 (13
    under 1.2 KB); at 70-80%: 61 (32 under 1.2 KB).
  - **Smoke passed on main** (coverage 2923); AddTerrSegmentsFromSpline ran 548380 times, NuHGobjRndrMtxDwa 93324.
  - **/nix/store is at 9 GB free** (14 GB at round 79's start; the workers' dirty-tree copies and Chris's own use).
- **Round 79 (2026-12-21): two Fable workers, structural rewrites at 80-90%.** 12 functions each under 1.1 KB, game
  code and engine; 45 and 63 minutes.
  - **6475 of 6789 (95.37%, +11); reccmp exact 6038 -> 6046.** Exact: GenerateBioSpline, UnlockRoomStuff::Process,
    CutSceneManager::LoadScenes, GUI_DrawHealthBar, NuRndrBurstObjAdd, GUIImage::Load, ShaderCompilerBase::ParseFile.
    Effective: Credits::Process, CollideTerrSegmentCache, CollideWithContextCamera, ResetPuzzleSegmentLocators.
    Raised: ReadTexAnimSet/2 (97%), NuFileRead (93%). 10 of 24 unchanged (residue in register choice or /Op).
  - **The yield against Sonnet's:** two Fable workers counted 11; Sonnet rounds 71-78 counted 0-5 each. The new
    rules (docs/matching.md, Round 79) come from reading the original's code and the PS2's inline lists.
  - **Smoke passed on main** (coverage 2921); NuRndrBurstObjAdd ran 1042457 times, UnlockRoomStuff 18020,
    CollideTerrSegmentCache 17524; Credits::Process and GUI_DrawHealthBar are hooked but not reached.
- **Round 78 (2026-12-21): one Sonnet worker, a mechanical stub-global sweep.** 187 globals in 35 files, 26 minutes.
  - **6464 of 6789 (95.21%, +1); reccmp exact 6036 -> 6038.** PlayLevel exact (main.cpp's 14 stub globals
    static; it counted before); the other 34 files unchanged. Before the sweep, with Chris's approval, the
    memory-watch counter DAT_0064e074 became a static in gamesys.cpp: MemWatchStart exact (counted before),
    MemWatchStop 50% -> 71% and counted (reccmp effective; void, so the return register is dead).
  - **Not statics:** shader_type_names (drops ShaderManagerFindSemanticByName), Memory_Pools (header inlines),
    DAT_00652450 (drops PadRecordInit, round 77).
  - **The near-misses checked with dfequiv:** of the 52 uncounted at 95%+, 4 proven equivalent with other
    instruction forms (AISysGetPathPos, ClosestPointOnTriangle, NuFadeObjDraw, DynoTri::SqrDistance: not counted
    by the rule), 48 unproven on real differences. Rounds 71-78 counted 5, 4, 3, 0, 1, 1, 0 and 1.
  - **Smoke passed on main** (coverage 2911); MemWatchStart ran 219 times, PlayLevel once.
- **Round 77 (2026-12-21): two Sonnet workers on stub globals.** The 42 globals defined in src/stubs that one
  file uses and uncounted functions read, split by file. 6 and 9 minutes.
  - **No new count (6463 of 6789, 95.20%); reccmp exact 6033 -> 6036:** Creature::~Creature,
    LevelManager::ProcessPuzzles and RegisterShootableSingle exact (counted before), Creature::Creature,
    PuzzleSegmentWaitingToStart and RegisterTargetDamage raised. Six globals moved (levelmgr.cpp, creature.cpp,
    target.cpp); the other files' statics changed nothing, and one (main.cpp's DAT_00652450) dropped
    PadRecordInit, so it stays a stub.
  - **Held for Chris:** DAT_0064e074 static in gamesys.cpp, MemWatchStart exact and MemWatchStop 50% -> 71%
    (the Needs from Chris item on its volatile declaration).
  - **Smoke passed on main** (coverage 2909); ProcessPuzzles ran 23702 times.
- **Round 76 (2026-12-21): three Sonnet workers on the top near-misses.** The 24 highest of the 50 uncounted
  functions at 95%+ that no round since 72 had targeted, eight each (engine and libraries, game code, physics
  GUI and AI), with rounds 72-75's toolkit (band76.md, L1-L8). 17-19 minutes each.
  - **New count, +1 (6462 -> 6463 of 6789, 95.20%; reccmp exact 6033):** GUIMaker::Render (97.3% -> 98.9%,
    effective: four display floats moved from src/stubs into GuiMaker.cpp as statics). Raised:
    edgraCalculatePage 98.7% -> 99.3% (an expression temporary for `d + 1.5f`).
  - **The other 22 are scheduling, layout or reccmp artefacts** with no source form (docs/matching.md, the
    Round 76 bullet).
  - **Lead:** 42 globals defined in src/stubs are used by one file whose functions are uncounted (a file-local
    static gives MSVC the original's aliasing knowledge, as for GUIMaker::Render).
  - **Smoke passed on main** (coverage 2910); GUIMaker::Render ran 22997 times.
- **Round 75 (2026-12-21): one Sonnet worker on two inline leads.** After the devbox was repaired (round 74's
  GC, below), a full rebuild reproduced round 74 exactly before the round started. 6 minutes, plus a short
  send-back.
  - **New count, +1 (6461 -> 6462 of 6789, 95.18%; reccmp exact 6032 -> 6033):** TerrainCharacter::SimpleTerrCast
    (98.8% -> exact: `TFlag = 0` before the DebugSimpleTerrCastOn test, where the original zeroes edi).
    PickupManager::Process 92.1% -> 94.1% (pickup.cpp includes scenemgr_spherecast.h).
  - **Not leads after all:** SphereCast's other overload sits in pickup.cpp's own range (an ordinary function);
    Func_405800 takes no address-taken local. Process's residue (OrigToFi and the VU_MAGNITUDE temporary in
    swapped slots) did not move.
  - **Smoke passed on main** (coverage 2909); SimpleTerrCast ran 78623 times.
- **2026-12-18 (after round 74): a store GC broke the devbox.** Chris approved collecting unrooted store
  paths; `nix-store --gc` deleted 12838 paths (29.9 GiB) including the running NixOS system's, whose
  top-level was not a valid path in this store ("skipping invalid root from /run/current-system"), and no
  shell could start until Chris repaired the VM. matohero's work was all pushed. Rule since: no store GC from
  this loop; workers are told never to run one.
- **Round 74 (2026-12-18): two Sonnet workers, an inline-body audit.** I scanned every uncounted function with
  tools/slots.py for round 73's sign (an address-taken local alone in its slot in ours, sharing one in the
  original) and gave the 18 hits to two workers: r74a game code (10), r74b engine and front end (8). 9-18
  minutes each, with one send-back.
  - **No new count (6461 of 6789, 95.17%; reccmp exact 6032).** Raised: TerrainCharacter::SimpleTerrCast
    92.0% -> 98.8% and DebugSimpleTerrCast 76.2% -> 81.7% (SceneManager::SphereCast's body in
    src/game/scenemgr_spherecast.h: its copy 0x4029d0 sits among camera.cpp's functions), CheckFeetInWater
    57.1% -> 59.1% (key and key2 in the PS2's block), PCRndrBloom 93.5% -> 94.1% (a chained store, on the
    send-back).
  - **Half the scan was a tool artefact:** tools/slots.py counted MSVC's `lea esp, [esp]` loop-head pad as a
    lea'd slot; five of r74b's eight hits and three of r74a's were pads. Fixed on main (the pad is skipped).
  - **Held, lower:** RoodakaMove with GameAI::GetAllSplinePaths in view (72.3%; weak evidence: the copy sits
    in its own file), StrafeAttack with `buf` block-scoped (85.4%).
  - **Next candidates:** two class members defined outside their class's file with uncounted callers,
    CutSceneManager::Func_405800 and SphereCast's other overload (docs/matching.md, the Round 74 bullet).
  - **Smoke passed on main** (coverage 2908); SphereCast ran 107141 times.
- **Round 73 (2026-12-18): three Sonnet workers apply round 72's rules.** Short lists (seven or eight functions
  each) so the workers could finish them: r73a stack slots (S1-S4), r73b callee-saved registers and constants
  (R1-R5), r73c the GUI, with GUI_DrawTextTicker's VARIPTR queries first. 14-35 minutes each; every target
  worked and reported with the rule checked.
  - **New count, +3 (6458 -> 6461 of 6789, 95.17%; reccmp exact 6030 -> 6032):** Action_EngageShootable and
    ShaderGenWriteVertexOutput (71.9%) exact, LevelManager::ProcessPointsOfInterest (96.9% -> 99.0%,
    effective). Raised: CreatureManager::ProcessNodeLOS 81.0% -> 94.6%, FPSPlayer::ProcessAutoLook 93.7% ->
    99.0%, ShaderCompilerParser::ParseDeclaration 89.4% -> 91.3%, PuzzleSegmentCompleted, and
    TerrainCharacter::ProcessBegin.
  - **SceneManager::RayCast's body is visible to its callers** (src/game/scenemgr_raycast.h): the original's
    0x405840 is a COMDAT, and ProcessAutoLook's address-taken Tofi shares a slot only with the callee's body
    in view (S4). Five files include the header; target.cpp, WeaponArc.cpp and WeaponManager.cpp don't, since
    there MSVC would inline calls the original makes (WaterArc::FindTargets would drop from exact).
  - **ShaderGenWriteVertexOutput:** `index = 0` after the early return (one register for it and the hoisted
    zero), the global flag's `|=` after each block's local stores, `(flags >> 16) & 1` for the byte test.
    **Action_EngageShootable:** `fof = 0` in two arms, and the two AI tuning floats `static`.
    **ParseDeclaration:** SetShowDefinitions (PC-only, still exact) takes int.
  - **r73c committed nothing:** the VARIPTR lead does not apply to GUI_DrawTextTicker (the PS2 lists no
    VARIPTR local there), and the six other GUI functions ended in causes with no source form. A second pass
    on the PS2's shared block offsets (GUIMaker::GUIMaker's tex and t, the ticker's arrays) did not change
    either frame.
  - **Held, lower:** GUI_DrawTextTicker's direct NuStrCpyW calls (58.6%, the original's tempBuff slot),
    CUT_FindCharacters, UpdatePermCreatures, ProcessDeath (build/scratch/held/r73*).
  - **Smoke passed on main** (coverage 2908); SceneManager::RayCast ran 112202 times, ShaderGenWriteVertexOutput
    3.
- Audit-led sets, first results: extra locals group 1 (r3-xlocals1, 11 at 97%+): six functions rewritten with
  the PS2's locals, `ToyResidentManager::InitialiseOnce` 97.7% to 99.4% (a store after the if, where the
  original's je lands), `CollideWithContextMovement` 99.69% to 99.85% (the global re-read where the original
  re-reads it), four the same code; smoke r3set57. Prover-guided leads (r3-loadord, 15): none moved; none of the
  "load moved across stores" cases is a behaviour difference. Its "commuted" refusals in `PickupCounter` and
  `GenDebIndexBounceXZ` are a dfequiv learning gap: inside a linear form the terms are sorted by node id, so an
  unrenamed data address sorts to another position and the table pair (0x605a54/0x60767c) is never proposed.
  r3-lincross extends the 2026-12-04 COMM_CROSS proposal rule to linear forms (proposals only; the frozen pass
  still requires equality), with scans and mutation tests; a Fable audit before it is merged.
- Proven-forms set F (r3-pformsf, 15 engine/gameapi functions): none turned (float load order, zero
  registers, shared float-return tails, `test byte [m]` folds; notes in build/scratch/r3/pformsf/). Set E
  (r3-pformse, 16 game functions): 3 turned to dfequiv same_code (`MakeLayerList`, `DebugSupport::Process`
  without the PS2-less `Result` local, `LevelManager::RenderSkydome` 79.5% to 97.6% with the PS2's V128 copy);
  all three count (6153, 90.23%), smoke PASS. The V128 lever (16-byte copies through four int moves) may apply elsewhere:
  `grep V128` in the PS2 functions (1802 uses) against our VuVec/NUVEC copies. Leads from sets C and D (r3-leads): none moved (EffectsEdProcessTimeline's
  short key changes the whole allocation; PCShaderSetMaterialParameters' rotation comes from a surviving copy of
  a call result, not the bias; VFX_Render's gap is the PS2's `key_offset`, unused in the code; patches
  build/scratch/r3/leads/). V128 sweep (r3-v128, 31 of the 157 uncounted functions whose PS2 entry has V128
  locals): no gain; those locals are inlined VuVec operators' temporaries, and the original's four-dword
  copies are already ours. V128 now declared once in VuVec.h; that alone took `GetManifoldTerrainBox` back to
  92.42% (it moves with VuVec.h's declarations, as when VuMtx gained members). A second Fable strategy audit (read-only,
  build/scratch/r3/audit2/) is ranking the next workstreams after six low-yield sets.
- Proven-forms sets E and F (r3-pformse, r3-pformsf): the 31 uncounted functions tools/dfequiv.py proves
  equivalent whose instruction forms differ (build/scratch/r3/proven-forms-files.txt); each one turned to
  dfequiv same_code counts. The last such study (11 functions, 2026-12-01) made 2 exact.
- Big sets C and D (r3-bigc, r3-bigd; 17 big functions with few notes, build/scratch/r3/bigleft.txt): four small
  gains, none counting: `ClipQuadToBoxFace` 26.1% to 32.4%, `charbaseInit` 44.9% to 46.4% (the token loop
  bottom-tested), `PCShaderSetMaterialParameters` 70.1% to 70.9%, `GetManifoldBoxBox` 50.3% to 50.8%. Low yield
  for about 5 worker-hours: big low-scoring functions here are mostly allocation and unrolling, not structure.
  Leads kept: `PCShaderSetMaterialParameters` passes its sampler bias -1.5f through a stack temp (with it the
  frame is exact and the first ~100 instructions match; the switch tails' registers are left, 56% so not kept);
  `eduicbProcessSlider` 77.9% needs a form that stops the `dynascale*granularity` CSE without rounding the
  intermediate (the two-statement split does; build/scratch/r3/bigd/slider_split_77.93.patch, not merged);
  not reached: `VFX_Render`, `NuPartDrawBatch` (frames 0x10 short), `EffectsEdProcessTimeline` (the key read
  as a word: a `short`?). Unsolved shapes: `NuShaderObjectKeyGenerate3`'s unrolled loop keeps dead stores
  (compiler-unrolled; hand unrolling is dead-store-eliminated), `FindBestSplineKVal`'s last loop unrolled 4x.
- Hidden structure behind the removed volatile stand-ins (r3-hidden): `ProcessTarget`'s reload of
  CurrentTargetId follows a store through an inlined helper's reference (98.8% with an `int &` helper), but
  the PS2 shows that helper's locals as `Creature *Cre; int TargetId;` with no reference, so the `int &` form
  is not merged. The PS2-shaped forms (a by-value `TargetGone(int TargetId)` with a `Cre` local, or four blocks
  with those locals) both stay at 87.33%, so `ProcessTarget` keeps the staging source. `DebrisDraw` (the original copies `which` into the
  drawflag slot and back) and `LoadingScreenLoop_New` (a kept first store to `Done`, as for an address-taken
  local the PS2 does not list) have no honest form found. `MemWatchStop`: Needs from Chris.
- The restarted batch hung for 35 minutes on its first function: the move fix's new `negate` pattern nested `\w+`
  in a repeat (exponential on a long name that fails to match). Linear again with a timing test (69ecd9af).
- Running: the permuter batch r3-perm, restarted from the start with the safe moves (the 306 results from
  the old moves are kept as permute-results.unsafe-moves.txt and are not applied).
- Round 3, change of course: the 50-80% functions rose without adding to the count (6080 since the
  fourth set), and six big ones are bound by frame layout. 28 uncounted functions at 95%+ had no
  hand pass; two batches of them (game code; engine and editor) are running.
- Running: an 80-95% batch with no hand pass yet (18), and three batches of uncounted 90-99%
  functions (20, 19, 20), file-disjoint. The candidate filter had used a stale counted list
  (build/scratch/counted-new.txt, 4 December); the main cycle now rewrites it each run.
- Leads: `edrtlDrawLight` as a call to a static inline copy of `RndrDebugLine` (the original's likely
  form); `ProcessFaceOn3D`'s third camera arm, merged into the second in ours.
  `CalculateRightIntersection` gets the original's register parameters (cnx3to2 in ebx) only through a
  commented dead store `t = cnx3to2->xzdist;`. The PS2 build reads cnx3to2 once and node1 three times,
  as ours does, so the original's real form is still to be found; `CalculateIntersection`'s exact
  match depends on that convention.
- Material for the next pass is in `build/scratch`:
  - `player.ProcessMove.dup.cpp`: the original's shape, slot numbering left;
  - `WeaponManager.ProcessBullets.negz.cpp` and `notes.ProcessBullets.md`: the original's frame,
    slot order left;
  - `notes.Profile.md` and `profile.CalcGamePendingCompletion.unrolled.cpp`.
- What's left:
  - Only 22 small Ghidra fragments (3 KB) have no source.
  - The 759 uncounted functions (645 KB) are all partial matches. 329 of them (290 KB) are at
    85% or more.
- dfequiv over those 329 (`build/scratch/dfequiv-scan85.txt`):
  - real differences: a store differs in 75, block count or shape in 76, a branch condition
    in 26;
  - gaps in the tool: a jump table in 23, an SSE `movaps` copy in 10, call-argument windows
    in 12. These are being added by a Fable worker (`worker/tool-dfx`), and a Fable audit is
    due before any of them count.
- Long-haul passes on 96-99% functions yield little: `Help::ProcessHints` no change (one
  edi/ebp colouring choice that every variant flips), `AISysGetPathPos` no change (operand order
  of a lerp at two of four inline sites, and the direction a shared tail is cross-jumped),
  `SetOverrides` 99.83% to 99.91% (one prologue load left). Notes in
  `build/scratch/notes.{ProcessHints,AISysGetPathPos,SetOverrides}.md`.
- **Next tool lever after `worker/tool-dfx` and its audit: equivalence modulo tail merging.**
  dfequiv pairs blocks by index, so any difference in cross-jumping or tail duplication is a
  "control-flow shape" or "block count" failure: 76 of the 329 functions, 88 KB, the largest
  bucket. A bisimulation search pairs (original block, our block) states on the fly, so one
  block may pair with several partners. It starts at the two entries, runs each side to its
  next branch, requires the same condition, and pairs the successors with their register and
  slot maps. That would handle a shared tail merged one way in the original and another way in
  ours (`AISysGetPathPos`'s site 4).
- Next long-haul targets: the 95%+ functions of 1.2 KB or more. There are 31 (about 70 KB).
  Each was tried once or twice in short slots, and the ones the tool can't prove need exact
  source. Candidates:
  - `AISysGetPathPos` 97.7%, `SetOverrides` 99.8%, `PCRndrDrawItemSkin` 96%;
  - `FPSPlayer::ProcessTarget` 98.8%, `SplineEditor::BezierLinePos` 98.3%;
  - `TriggerShootable` 97.5%, `CollideWithContextMovement` 97.9%, `NuRainProcess` 97.1%;
  - `Action_EngageShootable` 97.4%, `PreparingForSpecialMove` 95.1%.

**Big-function campaign (2026-12-03, Chris: "go for the big ones").** Bytes count only for
whole matched functions, and what is left is mostly big:
- 857 uncounted functions average 830 B, against 168 B for counted ones.
- Functions of 1 KB or more hold 456 KB of the 711 KB uncounted.
- Score-weighted, the bytes are about 90% decompiled; the gap is exactness.

The work list is the functions of at least 800 B at 90% or more, ranked by size times
closeness: 96 functions, 149 KB (`build/scratch/bigwin.tsv`).
- Each gets a dedicated single-function worker with about 75 minutes
  (`build/scratch/briefs/bigfn.md`), run in parallel, one worker per source file.
- Round 1: AISysGetPathPos (5.3 KB, 97.7%) with AIPathSysLoad, WaterArc::Process (4.2 KB,
  98.9%) with FindTargets, PCRndrDrawItemSkin (3.2 KB), SplineEditor::BezierLinePos (2.4 KB),
  LevelManager::TriggerShootable (2.1 KB).
- Next: Action_EngageShootable, CreateKeyMenu, ButtonWall::ProcessLinkUpWindow, NuDatOpenEx.
  Then the big 99%+ ones tried before in short slots (SetOverrides 3.7 KB, FileLoadSingleEffectType,
  CShopRoom::Initialise, ShaderGenWriteVertexShader), which get a deep pass.

**Smoke coverage (2026-12-03):** the scripted route (`tools/smoke.py`) passed all 18
checkpoints twice, but coverage was 1284 against the minimum of 1290. The likely cause is the
documented drift: about a dozen callers became hooked today, so their callees no longer enter
through the original. The trace is saved in `build/scratch/smoke-trace-2026-12-03.txt`. The
next drop should be diffed against it before the minimum is lowered.
The quick fixed-timing smoke test fails at loads above about 10, so use `tools/smoke.py` then.

**Plan from the third audit (2026-11-29 evening, Fable; data in the session scratchpad, audit3).**
The pace drop on the 29th (+10 functions from code in a day, against +93 on the 28th) came from
the method mix, not tool speed:
- **What happened:** ticks went to applying variant-search results one by one; the search
  completes about 1% of the functions it runs on, and only counted functions add bytes.
- **What remains:** 79% of the uncounted bytes differ in real instructions (loads, stores,
  reloads), not register or slot noise.
- **Now:**
  1. Sonnet hand passes are the main work again, on functions with a lead: the stack frame size
     differs (116), a `triage --signal` kind (148), or 1-2 instructions away (29 at 93%+).
  2. The search runs adaptively: it gives up after about 90 s with no gain, runs longer when it
     finds gains, and skips 93%+ and second passes. Its results are applied every 3-4 hours by
     `tools/permbatch.py`, with the fgroup check automated.
  3. `tools/explain.py` summarises each function's difference for worker briefs.
- **Next:**
  - ~~a one-function translation unit for the search's scoring~~ done 2026-11-29
    (`tools/tureduce.py`): the time went to header parsing, so a precompiled header prefix
    plus stripped bodies gives 5-15x; see docs/running.md;
  - scoring over the original's full length;
  - a dataflow-equivalence checker for the scheduling residue (proof only, no text rule):
    **done 2026-11-30** (`tools/dfequiv.py`). It works by symbolic block execution: register
    bijections per successor, one learned stack-slot bijection, and no float reassociation.
    - The Fable soundness audit found four false positives, all fixed: x87 call arguments, a
      leaked x87 return, an `fstp st(i)` strip bug, and MSVC's custom register conventions for
      static functions. Its verdict is "sound with fixes". It hand-checked 10 proofs; all were
      genuine.
    - `tools/progress.py` now reports the partial functions it proves as a separate,
      **uncounted** "equivalent" line: 51 functions, 21,942 bytes on 2026-11-30 (the audit's
      option (b)).
    - Counting them would need a second audit round with larger mutation runs, a game-level
      hook run of the proven set, and an object-extent model for slot renaming under an escaped
      frame address.
      - **Game-level run done 2026-11-30:** all 44 hooked into the game (`hook.py --also`).
        It booted, ran the menus and loaded a level with no faults and normal rendering. 15
        of the 44 ran (`NuMtxPreRotateY` 28054 calls, `NuGCutLocatorCalcMtx` 24312,
        `buildFrustrum` 5494).
      - **Second audit done 2026-12-03 (Fable). Counted from then on.**
        - Two decode and stack-model holes were found by mutants and fixed: a far call, and a
          local left below esp.
        - The rules were made stricter: a non-identity slot map under a frame-address escape
          is refused, and the argument window is at least 64 bytes.
        - None of the 1143 surviving mutants is a false positive in the data-flow logic; 653
          moves were sorted mechanically and 122 of them read.
        - It recommended counting the proven functions that are the same code.
        - `tools/progress.py` counts a PROVEN function as effective when
          `dfequiv.same_code` holds: both whole functions are decoded and the normalised
          instruction multisets are equal, apart from register and x87 copies. That is 37
          functions and 18,625 bytes, agreeing with the auditor's hand classification.
        - The 7 with different instruction forms stay on the uncounted "equivalent" line:
          `IsInvulnerable`, `AddJiggy`, `GUIMaker::Create`, `AIParamToFloatEx`,
          `NuRndrStreamInit`, `GetQuadsInAABB` and `GenerateDynamicEllipse`.
      - **Aligned frames (`and esp`), 2026-12-03:** implemented by Fable and audited by a
        second Fable agent.
        - The audit found a real hole, present in plain frames too: esp at a call was never
          compared between the sides, so a mutant shifting the stack around a call stayed
          PROVEN. It is fixed by `Prover.check_calls`, and a splice selftest covers it.
        - The scan after the fix kept the same set: the 144 baseline plus 39 aligned. No counted
          function depended on the hole.
        - Of the 35 aligned functions that are the same code, most were already counted by
          other rules (offsetmatch's ICF NuMtxCopy acceptance). The net gain is +4 functions,
          about 2 KB.
        - Follow-up from the audit: offsetmatch R2 accepts a different vtable whose slots have
          identical code, checking only our slot count. An annotated vtable pair is accepted
          without comparing contents. Our `GUIDisplay` vtable slot 0 is a different destructor
          from the original's. Check this.
    - The 51 are also a work list: many are one pointer local away from exact
      (`RigidMass::SetCentreOfMass` 50%: `add ecx, 0x40` then stores through ecx);
  - `NuInitBloom` is exact with an 8-byte padded `NUTEX` local: identify the original's
    larger texture-description type;
  - ~~R7 (`pop ecx; ret` against `add esp, 4; ret`, 3 functions)~~ **done 2026-11-30**
    (`tools/offsetmatch.py` `final_cleanup`). The original's `83 c4 04 c3` is read directly,
    right after the last shared call, and must end the function. ecx and the flags are dead
    at `ret`. It counts `NuVecDist`, `NuVecXZDist` and `NuPowFast` (+3 functions).
    Negative tests rejected: `add esp, 8`, no `ret`, `pop edx`, and a wrong function end.
- **Stopped:** searching 93%+, second search passes, hand polish of 95-98% reorder-only
  functions, judging held variants one at a time, and long roadmap rewrites every tick.
- **R8 done (2026-11-29):** `tools/offsetmatch.py` counts a differing call whose original
  target is an unmarked function with the same code as the callee ours reaches.
  - The target's extent is decoded: direct branches inside only, ending at a `ret`, at most
    0x400 bytes.
  - The two callees are compared with the existing `FoldedCallees.equal`. Inside such a
    callee, a `__real@` constant-pool read with equal bytes, both in `.rdata`, is accepted.
  - Today it covers `GUIButton::Update` (+1 function, +776 bytes; its `Press` copy at
    0x4b5210). No other function has an unsized call target.

**Next up (reset 2026-11-28, after an independent audit).** The loop works this list top to
bottom; each entry is one or more single-unit iterations. State: 5849/6819 functions (85.8%),
55.6% of bytes. The dated pass log (what was tried on each function, what moved it, what was
left) is in **docs/log.md**: search it for a function's name before working on it.

Measured yields on 2026-11-28 (per ~40-minute Sonnet worker pass): small functions (<800 B,
80-94%) 3 of 16 exact; detector-led passes (`tools/triage.py --signal`) 1-2 of 10; structural
rewrites of 50-85% functions about 1 of 6 (scores +10-40); polish by hand at 95-98%: 0 of 10.
The audit (2026-11-28) classified the 123 uncounted 95-100% functions: 21 differ only in
registers, slots or jump targets, 37 are pure reorderings (scheduling, block placement), 26
reorderings plus at most two instructions, 31 genuinely different instructions. Compiler build
and flags were checked (Rich headers: cl 13.10.6030 for the game's objects, as ours): no flag
lever.

1. ~~**Hygiene and bugs from the audit**~~ **done 2026-11-28:** `ShaderIncludeFile::Release`
   exact (`delete[]`, not `free`; a LIBRARY marker for `operator delete[]` 0x5b7abd), `FloorF`
   exact (the C `floor(double)`: a float argument picks the `float floor(float)` overload, so
   `floor((double)x)`), `vector::_Insert_n` exact (LIBRARY markers for its five STL callees,
   which now count too), the `SplineEditor`/`PropertyTool`/`RigidHelper` scalar deleting
   destructors counted (`~BaseEditor`, `~EdTool`, `~EdClassInterface` `__inline` in their
   headers, so the derived destructors compile to the base's code and fold). The
   `*_ProcessConstraction` `jp` (97-98%) took none of seven forms (early returns, returns per
   arm, arm swaps): unsteerable layout. With the counting rules: 5858 to 5869 functions (86.1%).
   Then a rewrite batch: `edrtlProcFog` 73% to 87%, `GUI_DrawHealthBar` 73% to 83%,
   `eduiMenuProcess` 72% to 77% (a logic fix: the step clamp is a `MAX`), `Action_PlayCutscene`
   unchanged (slot numbering, epilogue layout). Small 60-80% functions (the last 13 untried):
   `Action_HideFromPlayer` 65% to 92% (the node arm first; `path` and index locals),
   `GetManifoldSphereEllipse` 69% to 83% (the PS2's `SP` local); the rest x87 operand order,
   register picks, an un-identified extra local (`ClosestPointsLineLine`, frame 4 smaller in
   the original); `permute.py` helped on none.
2. ~~**Counting rules**~~ **done 2026-11-28** (tools/offsetmatch.py; Chris deferred the
   naming-only question, decided after the Fable audit): R1, a private static (both values in
   writable data, each referenced in its exe's code only inside the paired function, one to
   one, with the same initial contents); R2, a vtable equivalent by contents (every slot a
   matched pair or a folded callee with the same code, recursively), used instead of offsets for
   any .rdata value; R3, a function-relative table (an SEH scope table: dwords equal or shifted by
   the functions' address difference). `equivalent()` no longer takes .rdata values or vtable
   anchors off offset 0. Gained the audit's nine (`CalcPoiMtx`, `ProcessMagnet`,
   `KdTerrain::EllipseCast`/`BionicleCast` by R1; `GUIWindow` copy constructor,
   `CreateObject<GUIAction>`, `GuiDataBank`, `GUIQueryList::NewQuery` by R2; `CpuDetectFeatures`
   by R3), lost none: 5849 to 5858 functions. `offsetmatch.py --explain` lists the 87 negative
   and past-the-end acceptances; reviewed: all 43 past-the-end ones are loop-end compares, the
   negative ones indexed-table idioms (`table[i - 1]`) and same-object neighbours (`ApplyFog`'s
   fog globals before `DebugLegoTarget`).
3. ~~**Operand-name scan for bugs**~~ **done 2026-11-28:** every uncounted function at 80%+
   (466) scanned two ways (same-position pairs naming different data; and, the usable one, the
   per-function multiset of resolved addresses, original-only against ours-only, with
   same-value immediates dropped): no bug beyond `LoadAll`'s (already fixed); the rest are
   folded vtables, static guards, rdata constants at other addresses, loop end pointers, base
   pointer choices and scheduling. Scripts kept in build/scratch/opnames/ (`opscan2.py --min
   0.8`). **Correction (2026-12-05):** opscan2's window left out our .data/.bss, so it saw only
   constants on our side; `opnames/r3/opscan5.py` (both data ranges, ours mapped into the original's
   space) and `opscan6.py` (replacement blocks) reran 40-80% (107) and 80%+ (99): no wrong data
   (build/scratch/r3/notes.opscan.md).
4. **Small functions** (<800 B): quick passes, nearest first; the 70-99% pool was worked on
   2026-11-28 (log), so the next is 60-80%.
5. ~~**Frame-signal functions at 50-85%**~~ **done 2026-11-28** (the 13 untried):
   `AddFiniteShotDebrisEffect2` 60% to 62% (frame exact: the PS2's `timediff` its own local, apart
   from `cutoff`), `Action_FollowSpline3d` 78% to 79%; the rest's extra or missing slot not
   identified (`edpartThingsInstanceMenu`, `GetTrisInAABB`, `GUI_WordWrap`: one 4-byte spill;
   `charvfxFixup`/`charsfxFixup`: an `and esp, -8` alignment pad; `fnCharAttribWeapon*`: a
   stack-held `ValB`). A frame fix can lower the score when the copies differ
   (`ProcessNodeLOS`: `VuVec v; v = dv;` fixed the frame, cost 2 points).
6. **Variant search:** (2026-12-05: its moves are now checked for meaning, 9c408256 and
   tools/permmoves_test.py; do not apply results from before that commit.) `tools/permute.py` now scores a variant exactly as reccmp does
   (tools/permscore.py hand-links the variant's function at our exe's addresses and runs
   reccmp's own parser, fixups and matcher: 12 of 12 calibration functions agree to 4 decimals),
   handles class members, and has more moves (tools/permmoves.py) and a batch mode:
   `(ulimit -v 6000000; .venv/bin/python3 tools/permute.py --list FILE --minutes N)`, results
   in build/scratch/permute-results.txt, best bodies in build/scratch/permute-best/ (it never
   touches src; the baseline objects must be current: build first). Run it in its own
   workspace (merges rebuild main's objects). Its first test (six 98-99.7% functions, 25 min)
   found nothing; batch 1 (54 functions: the audit's 41 pure register/slot/jump functions and
   the 27 src/game residue ones, 3 minutes each) started 2026-11-28 in the `permbatch`
   workspace. Moves that change no instruction give no gradient (pure scheduling), so expect
   few hits. **First results (2026-11-28): the best yield of the afternoon.** From ~50
   functions searched: `instNuGCutSceneUpdate` (99.65%, 2.1 KB) and
   `Creature::MovePhysicsShadow` exact, `BezierLinePos`, `GjkRayCast`, `WaterArc::FindTargets`,
   `xEndCreature` and the four `*_TauntOpponent` raised (1-2 points each). Apply a batch's
   gains with `tools/permapply.py WORKSPACE --apply`, then build, reccmp and regress here
   (revert any that regress; the batch scored against its own tree). Batch mode skips
   functions with no source (compiler-generated destructors).
6b. **Near leads by instruction multiset (2026-11-28):** functions at 85-100% whose instruction
   sets (registers, slots and addresses normalised) differ by one to four instructions
   (build/scratch/near12.txt, near34.txt: 133). 29 with concrete leads worked: `DynoTri::RayCast`
   effective, `GjkRayCast` +1, none of the suspected bugs real; 40 showed only the reccmp extent
   artifact. The rest go to the variant search (batch 2 in `permbatch2`, 75 functions).
6c. **Low-band rewrites (2026-11-28, 30-60% functions no note named):** `FPSPlayer::ProcessMasks`
   41% to 97% (a `MaskCount` local read before the loop; the timer arms in the original's order;
   direct indexing, no element pointer), `DebugSimpleTerrCast` 57% to 66% (no `Push` local: an
   if/else of two calls; a worker's `short Depth` reverted to the PS2's `int`, -1.9),
   `RenderPuzzle` 58% to 67%, `HitTargetElectric` 44% to 57% (the box arm first),
   `ProcessFaceOn3D` 50% to 52%; `LoadCutScenes` unchanged (a zero held in ebp where the
   original keeps `bMemWatch`). 88 more 30-60% functions no note names remain (build/scratch/
   triage3060.txt). Engine: **`GUIMaker::DrawBox` (13 arguments) 59% to exact** (arguments as
   expressions; the closing calls written per branch; `for (i = 0, k = 4; k != 0; k--, i++)`),
   `NuGHGFixup` 34% to 91% (per-field copies, not a `memcpy`), `DynoScene::SolveConstraints` 37%
   to 73% (the bit-mask `fabs`; the clamp form; by-value scale helpers), `GUIText::Draw` 57% to
   71%; `rtlGetFogSet` (an index the compiler turns into a tracked pointer) and
   `ContactJoint::AddConstraints` (by-value vector slot numbering) unchanged. Smoke: `DrawBox`
   10476 and `GUIText::Draw` 6974 calls, the level renders. **Lead:** the original passes
   `(hgo, &tex, ptr, end)` to `NuGHGCreateTextures` and `NuGHGCreateBuffers`, which we declare
   with two parameters: **done**: they're cdecl with four parameters (the last two unused),
   `NuGHGFixup` 91% to 94%. Second engine batch: `edrtlDrawLight` 30% to 35% (no cached `rtl`:
   the original re-reads `curr_set->rtls[n]` after each call; the PS2's `NUVTX_TC1 p[2]`; left:
   an `and esp, -16` aligned frame of 0x74, as `edrtlDrawCursor`), `ConvexMesh::SupportFeature`
   36% to 40%; `AIPathNodeDistanceToPathNode`, `MeshGeom::Render` (frame +0x10) and
   `CalculateRightIntersection` (a register-parameter convention) unchanged. Third engine batch: **`PCShaderCreateD3DShaders` 51% to exact** (a `switch`
   with the whole compile call in each case: the compiler tail-merges the pushes),
   **`NuHGobjEvalDwaBlend2` 54% to exact** (the created array in a local), `GetTrisNearVerticalLine`
   42% to 59% (frame exact; lower-bound tests point-first), `ANI_SimpleAni3PlayerV4Joint` 37% to
   53% (`CurveSetFlag` unsigned: the original zero-extends it), `ParseExpression` 55% to 56%;
   `GetManifoldSphereCapsule` unchanged (the original keeps seven distinct vector slots, frame
   0x78, where ours shares them). Second game batch: `Creature::EvalAnimRoot` 48% to 92%, counted
   (stores through a pointer local so `CharInst` reloads after them). Found: the original's
   `ProcessCreatureSFX` loop skips the creature after a type match; ours checked every one:
   **reproduced** (traced from the disassembly: a duplicate type does `cr = cr->next; t = -1`,
   then the loop's own advance, so the next creature isn't looked at that frame), 32% to 57%;
   `Camera::CalcPlayerCamera` 55% to 75% (`Magnitude` expanded in place; float locals for the
   rotated sums: frame exact). Fourth batches: `FPSPlayer::ProcessCharacters` 32% to 91% (the PS2's branch
   skeleton: a `RequiredSlot = -1` sentinel and an `== -1` test), `MeshGeom::SphereCast` 48% to
   94% (the original's triangle index steps by one, `Indeces[i+2]`, `[i+1]`, `[i]`: a bug
   reproduced), `PCRndrDrawItemInstanced` 54% to 77% (a logic difference: the alpha test is
   `alphas != NULL`, not `offset != 0`), `AddPoiTrackingEffect` 58% to 78%, `FindHiddenNode`,
   `GetBoomerangTarget`, `GenSplineGetDirMtx`, `EdDrawSphere` raised. Variant-search batch 2:
   `Agent::AddConstraints` exact, `SetRadius` 87% to 97%, `fnAudioSample` 90% to 97%, five more
   raised. Smoke: `fnAudioSample` 629, `ProcessCharacters` 446, `SetRadius` 445 calls hooked. Fifth
   batches: `FindNearestBreak` 16% to 65%, `FogPalCalc` 9% to 49%, `GjkSimplex::ComputeDeterminants`
   30% to 43% (`Dot`'s operand order), `GetManifoldBoxEllipse` 25% to 37%, `AddBlip`,
   `GenBezierPoints`, `CreateShape`, `SupportPoint` raised. The untouched src/game pool at 5-60% is
   used up; ~14 engine functions remain. Variant search: batch 4 (75-85%) gave 8 gains in its
   first 41 (`NuDatFileRead` 85% to 96%); batch 3 (85-99.9%) none in its first 45: the near band
   is saturated for the search as well; batch 5 (60-75%, 193) started. Sixth engine batch:
   **`EndPointList::AddInterval` and `NuHGobjEvalDwa2` exact**, `DynoScene::UpdateIslands` 24% to
   99% effective (cursor locals over the lists), `GetInertiaTensor` 32% to 79%, `NuGHGFixupGobj`
   42% to 76%, `TimeOfImpact` 55% to 67%; `Platform::Platform` unchanged (the inlined pool `new`
   keeps its result in ecx where the original uses eax: the `Memory::Alloc` shape, as
   `CreateBox`/`CreateSphere`). **Variant search, later results:** `Creature::UpdateAiPad`,
   `SoundManager::SoundManager`, `EllipseGeom::EllipseGeom`, `InsideSpline` exact;
   `InterpretPad` 73% to 87%, `RegisterShootableSingle` 75% to 83%, `ProcessFire` 82% to 87%, ten
   more raised (5880 to 5884). The lower bands give the most: batch 5 (60-75%) found three exact
   in its first 19. Apply only where main's body still equals the batch's starting body (a later
   rewrite would otherwise be undone). A variant that split a declaration under a `// STRING:`
   marker made reccmp drop `Action_RoodakaMove`; permute.py now rejects such variants. Smoke:
   `InsideSpline` 15611, `InterpretPad` 3068, `CreatureRoomStuff::Process` 1245 calls hooked. Yield by
   band (gains per function searched, 2026-11-28 evening): 85-99.9% 2 in 103 (batch 3, stopped:
   saturated), 75-85% 15 in 102, 60-75% 14 in 54 (three exact), 45-60% 11 in 29. The lower bands
   give the search more to move; batch 8 (30-45%, 64) took batch 3's slot. Apply with
   `tools/permapply.py WORKSPACE --apply` (it skips functions changed here since the batch
   started), then build, reccmp, regress and check STRING markers. **2026-11-29:** overnight the search made 8
   functions exact and raised about 200 (5880 to 5888); by band, 60-75% gave 87 gains in 193,
   second passes much less (10 in 63 at 75%+). Hand passes on the functions it lifted to
   85-94%: `PCStencilBuild` effective (one shared `inactive:` block reached by `goto`), the
   `EllipseCast` twins 89% to 91% (a logic difference: the nearer-hit test is `<=`),
   `InterpretPad`'s debug-run flag reads `GameDebug.Enabled`, not `DisableRenderThings` (a logic
   fix), `xCutscene`, `FindNearbyObject`, `FindContextMovement` raised.
6d. **Second audit (2026-11-29, Fable):** the 930 unmatched (744 KB) are register allocation
   first (349 functions), stack-slot numbering second (210); scheduling-only (78, 49 KB) and the
   ret-tail family aren't reachable by source. **Counting done (2026-11-29, 5891 to 5910):**
   Ghidra-split fragments inside a counted function's compared range (+3); offsetmatch R4 (a
   jump to a byte-identical `ret` tail: the five `*_ProcessConstraction`, +5), R5 (a jump
   displacement shifted only by an earlier register's encoding length, +3), R6 (one consistent
   bijection of stack slots, depth-tracked, argument-area moves only where written before read:
   `GUI_GetLegoCount`, `UpdateTotalPtls`, `NuRndrSphereMtx`, +3; `FindNearestRTL` and
   `PickupCounter` rejected); five folded-empty stubs scoring 100% became FUNCTION markers (+5).
   **Slot tie-break research:** no steerable rule. `FindNearestRTL`'s ties are unnamed CSE
   temporaries; seven of eight unrolled copies match and one copy's slots are permuted, stable
   under operand order, declaration order, names and comparison form (an unstable sort over
   equal keys fits the shape). Acted on: (1) the 85-95% band was nearly
   unsearched (36/254): batches 13-14 ran it (done 2026-11-29: 39 raised of 218, three
   newly counted: `AddDebrisEffect`, `Creature::GetMoveDirection2D`, `edgraDoInput`); batch 15
   reruns 60-75% and batch 16 75-85% with the new moves (batch 15 done: 42 raised of 183, one
   exact counted via batch 16's run; `fnParseBegin` 61% to 74% from case order alone); (2) counting/measurement: Ghidra-split fragments
   inside matched functions, and three mechanical same-code rules (a jump to an identical `ret`
   tail, a displacement shifted only by an encoding length, a consistent stack-slot permutation),
   in review; (3) `/Oa`/`/Ow` on DynoSDK (the lowest scores, reload-dominated): both much worse
   (98 and 72 exact functions lost), so no flag lever there either.
   Done: nine new search moves (a cached read against a re-read, inlining a local,
   `continue` against nesting, an early return with a value, for/while, while/do, chained
   assignments, case order, sum brackets) and a ranking against the original's full Ghidra
   extent (the reported score stays reccmp's); a test on ten 85-95% functions found nothing
   (few sites at that band). `tools/permapply.py` flags variants using `cache-read`,
   `inline-local` or `bracket-sum` as REVIEW: read their diff before keeping (types and float
   rounding the text can't show). `bracket-sum` is now held back (not applied without
   `--allow-held`): MSVC picks a sum's grouping from context, and in `MtxMul4` and
   `ProcessLocatorLOS` the variant broke a grouping that already matched the original's.
   `FindBestSplineKVal` (old and new both differ from the original's) keeps its variant
   (docs/matching.md, Floating point). Second passes aren't worth slots. Big low-score functions (the
   audit's byte holders): `TerrainCharacter::Move` 42% to 48% (frame exact), `charbaseUpdateInst`
   44% to 51%, `ProcessBullets` 59% to 59.3%; `PCStencilCylinder`/`PCStencilEllipsoid` unchanged:
   both originals have a 432-byte block above the topmost referenced slot that no instruction
   touches (a local whose uses were optimised away; an unused local array adds no frame bytes
   in our build, so its source form is still unknown). Smoke: `charbaseUpdateInst` 3919,
   `TerrainCharacter::Move` 979 calls hooked. A 10-minute search per function on the
   nine search-lifted functions at 95-97.7% (up to 2173 variants each) found nothing: the near
   band's residue is beyond the current moves.
6e. **Float-grouping check (2026-11-29, follow-up to the held `bracket-sum` variants), tool done
   (`tools/fgroup.py`):** a tool
   that reads each float sum's term grouping from the x87 code (`fld`/`fmul` pairs are terms,
   `faddp` joins the two newest) for the original and our build, per statement, and lists
   the sums whose grouping differs. Uses:
   - judge the held variants (batch 15: `MtxMul3`, `MtxMul4`, `VuMtxMul`,
     `BallJoint::AddConstraints`, `ClosestPointsLineLine`, `PCRndrDrawItemFaceOn`,
     `ProcessLocatorLOS`; batch 16: `ClassEditor::FindNearestObject`);
   - flag sums a search move regrouped away from the original's;
   - point hand passes at sums to restructure (MSVC picks the grouping from context:
     docs/matching.md, Floating point).
   Verdicts on the nine held variants (build/scratch/held/verdicts.txt): 3 `ok` (`FindBestSplineKVal`,
   `ClosestPointsLineLine`, `ClassEditor::FindNearestObject`; no sum regressed), 5 `breaks`
   (`MtxMul4`, `MtxMul3`, `ProcessLocatorLOS`, `VuMtxMul`, `BallJoint::AddConstraints`: a sum
   that matched the original's grouping now differs), 1 `unchecked` (`PCRndrDrawItemFaceOn`: no
   sum could be paired). Only the `ok` ones are candidates to apply (`ClosestPointsLineLine`'s
   evidence is thin: most of its sums couldn't be parsed).
   Applied (2026-11-29): `ClassEditor::FindNearestObject` (84.9% to 86.8%; its two
   squared-distance sums now match), and the later `TriangleGeom::SupportPoint` (83.9% to 88.7%).
   Before that variant, none of `SupportPoint`'s five sums matched; after it, three sit in code
   identical to the original's. Still held: `ClosestPointsLineLine` (thin evidence) and
   `PCRndrDrawItemFaceOn` (unchecked). Rejected later: `CreatureManager::ProcessNodeLOS`
   (66.5% to 67.0%, but its line-188 compare sum went from SAME to DIFFERENT) and the
   `pickup.cpp` copy of `VuMtxMul` (0x489e00: three sums SAME to DIFFERENT, one the other way).
   Applied: the `creature.cpp` copy (0x405430, no change in grouping) and
   `VuVecWorldSpaceExtents` (none of its three sums matched before or after). Held as
   net-positive: `VuMtxMult` (0x4cc5b0, 65.1% to 71.4%: one sum SAME to DIFFERENT, three
   DIFFERENT to SAME). The strict rule rejects it; the variant is a hand-pass lead, to look for
   a form that keeps all four sums. Then: `NuMtxMul` applied (63.3% to 68.0%; matching sums 4 to
   5, none lost); `TerrainCharacter::ProcessBegin` rejected (its one matching sum lost). Held for thin evidence:
   `IntersectBoxBox` (60.8% to 68.6%: 1 of about 35 sums paired; operands sit in different
   registers on the two sides, so fgroup can't pair the rest). Rule refined: apply a held variant
   only if fgroup pairs at least half its sums and none goes SAME to DIFFERENT. Batch 15's
   last: `NuMtxMulR` rejected (one matching sum lost), `BoxGeom::UpdateMinMax` held (3 of 15
   paired). Also held for thin pairing: `NuDisplayListUpdateSpecial` (2 of 8),
   `TargetManager::HitTargetElectric` (1 of 7) and `Creature::FindHiddenNode` (0 of 3). No
   matching sum changed in any of the three. Rule for held variants: run `tools/fgroup.py` on the
   build before and after the variant; apply it only if no sum goes from SAME to DIFFERENT.
   Next uses: `fgroup --all` over the float-heavy 60-90% functions as a hand-pass detector. Many
   sums differ from the original's while their terms are the same: an operand order or a
   temporary MSVC groups differently, e.g. `SupportPoint`'s dot products. The original's are
   `(z + y) + x`, which a lone dot product compiles to.
7. **Not worth hand time:** polishing 95-98% functions whose residue is a kind listed in item
   8 or in docs/matching.md's "can't be steered" rules.

8. **Unsolved families** (details in matching.md and the log below): which `ret` a jump goes
   to (closed: MSVC 7.1 always picks the last); a parameter loaded early into a register; the
   deferred `add esp` / `pop ecx` tail; register rotations whose weight difference leaves no code
   (`fnAudioSample`, `FindCheckpoints`); which parameters of a `static` get registers
   (`MtxAdd`, `SplitFreeBlock`: parameter order doesn't steer it); the Dyno pool `new`
   (`Memory::Alloc`: the original keeps the free-list head and the result in eax; changing it
   costs `CreateBox`/`CreateSphere`/`CreateEllipseY`); dead self-copies and dead x87 loops the
   original keeps (`VuMtxSetRotY`, `VuMtxSetRotateX/Y2`, `GUI_MoveLvlSel`); a same-file callee's
   preserved registers (`DynoScene::AddBody`); members the layout can't have yet
   (`FPSPlayer::~FPSPlayer`/`FPSPlayer` need `Creature` as a real member,
   `SpecialInstance::~SpecialInstance` a class change).


### M1: Groundwork

- [x] **PS2 prototype ingestion.** `tools/extract_orig.py` pulls the ELF/MAP from the
      prototype `.rar`; `tools/ps2map.py` writes `orig/ps2proto/symbols.csv` (11,851
      functions in 560 objects, with C++ signatures). See `docs/ps2-prototype.md`.
- [x] **PS2 types.** ccc v2.1 packaged (`nix/ccc.nix`); `tools/ps2dump` writes types,
      functions (params/locals) and globals to `orig/ps2proto/stdump/`. `listman.c`
      renamed to the original identifiers, still 10/10.
- [x] **Name the PC exe from PS2 symbols.** `tools/ps2names.py` v1: 638/5,469 paired
      (309 by unique strings, the rest propagated through calls/object order, with
      sanity checks and a cluster filter).
- [x] **More naming coverage.** Global pairing + feature matching (strings, callees,
      callers, globals): 1,859/5,469 named (34%).
- [x] **Object regions.** `orig/ps2proto/pc_objects.csv`: 3,202/4,843 game+engine
      functions placed in an original source file; core-run filter cut propagated-pair
      isolation to ~2–3%.
- [x] **Names into Ghidra.** `tools/ghidra names` applies the PS2 mapping (namespaces,
      plate comments); `tools/reccmp ghidra-import` applies matched functions' names and
      signatures (struct members come through empty, and unions aren't supported).
- [x] **Library code out of the score.** `tools/progress.py` counts only code below
      the CRT (`0x5b4a34`), and since 2026-12-17 the engine block linked after it (`0x5c4fe0`-`0x5c51d8`);
      `WinMainCRTStartup` is in reccmp's report ignore list. Since 2026-12-17 reccmp's library entries
      (`// LIBRARY:` markers) are left out of both totals wherever they are.
- [x] **Progress page.** `tools/progress.py` regenerates `docs/progress.md`: functions
      and bytes matched, per original module, with a dated history.
- [x] **Run the original game under Wine.** `tools/rungame` (setup redoes the
      installer's Ogg2Wav music conversion; headless mode uses Xvfb + a Wine virtual
      desktop). Reaches the title screen in ~80 s with software rendering. See
      `docs/running.md`.
- [x] **Hook DLL.** `tools/hook.py --install` builds `xinput1_1.dll` (matched objects +
      generated glue binding everything else to original addresses); the game loads it
      and runs our code. Smoke test passes: 10 functions redirected, title screen reached.
- [x] **Hook trace mode.** `tools/hook.py --trace`: per-hook call counters in
      `run/game/bhhook-trace.txt`. Boot to title: `NuLstGetNext` ran 35,780 times.
- [x] **Re-layout `src/`.** `src/nu2api/{gamelib,nucore,…}`, `src/gameapi`, `src/game`;
      `tools/build.py` compiles each file from its original project root (PC `__FILE__`
      strings show the engine was one project per module directory).

M1 polish (after the hook DLL works):

- [ ] **Name the PC-only files.** The big gaps (`0x5717b0–0x57c8d0`, `0x5809e0–0x594060`,
      …) sit where PS2 has `nups2`/`*/ps2` code: they're the `pc\` renderer/platform
      files (`.\pc\nurndr.c`, `.\d3dCalls.cpp`, `.\pcapi.cpp`). Map them from PC
      assert strings and saga's PC-side names.
- [ ] **PS2 types into Ghidra.** Turn `orig/ps2proto/stdump/types.h` into a Ghidra data
      type archive (or apply it through a script) so decompiler output gets real struct
      members.

### M2: Nu2 engine core

One entry per original object, PC address range from `orig/ps2proto/pc_objects.csv`.
Order: self-contained math first, then core services. "saga" = opensagadev/saga has the
file. Each object: decompile → match → hook-test (`tools/hook.py --trace --install`,
headless boot to title) → commit.

- [x] **Hook objects that define globals.** `tools/coffpatch.py` unbinds annotated
      globals, stubs and mismatching functions in hook-build copies of objects (statics
      renamed per object), so any object with a matched function can run in-game.
      `nurand` + `listman`: 19 hooks, title screen reached.
- [x] `numath/nurand.c` (saga): 9/9 exact. Needed float constants in reccmp
      (`tools/floatconsts.py`, since the exe has no relocations).
- [x] `numath/nuvec.c` (saga): 24 functions, 18 exact + 4 effective; `NuVecRotateX/Z`
      (91%) and `NuVecDist`/`XZDist` (98%, `pop ecx` vs `add esp,4` cleanup) to revisit.
      Lesson: MSVC canonicalizes the order of `+` terms, but each product's operand order
      shows (`m0->_01 * v0->x` vs `v0->x * m0->_01`). Hook test: 39 functions in-game,
      `NuVecNorm` 93,840 calls during boot.
- [x] **Permuter.** `tools/permute.py <function> [--apply]`: product operand order,
      comparison direction, independent declaration order; batches of 40 variants per
      `cl` run (~1 s/variant). Recovers the known InvMtxRotate fix. Future dimensions:
      safe statement reordering, temporaries, if/else vs ?:.
- [x] `numath/nutrig.c` part 1 (saga): 11 functions, 10 exact (`NuTrigInit` identical but
      ~92% from a reccmp limitation, see `docs/matching.md`); `NuPowFast` 93% (`pop ecx`).
- [x] `numath/nutrig.c` part 2: `NuLog10`, `NuExp10` exact; `NuPow` identical code at 97%
      (reccmp's `array - 4` limitation). nutrig complete: 14 functions, all but
      `NuPowFast` (`pop ecx` question) identical. Hook test: title reached, tables built
      in-game through the exe's allocator.
- [x] `numath/numtx.c` (saga): 35 functions, 21 exact + 4 effective, generated from
      saga's text in PC order. Near misses: `RotateX/Z`, `PreRotateX/Y` (87–95%, x87
      `fxch` placement), `Inv` (93%), `InvRSS` (85%), `Mul/MulH/MulR` (56–63%), `InvH`
      (46%), `AlignZ` (63%). Hook test: 73 functions in-game, `NuMtxTranslate` 69k calls.
- [x] **Permuter v2.** Statement swaps, plateau-crossing random search with restarts,
      per-line flips, a positional tie-break in the score, exhaustion detection and a
      `--time` limit; scratch variants live under `build/`. Solves the known nuvec case in
      ~20 variants but found nothing for the numtx near-misses (~300 variants each), so
      their differences lie outside these moves.
- [x] `numath/nuquat.c`: 4/4 (3 exact, 1 effective). `NuMtxToQuat` (Shoemake) and
      `NuQuatSlerp` (older than saga's) written from the asm. Found the original
      `NuFdiv` (tests both operands for zero), which also lifted `NuMtxAlignZ` 63% → 94.5%.
- [x] `numath/nufloat.c`, `numath/nuplane.c` (saga): 8 functions, 7 exact + 1 effective
      (`NuPlnLine3`, denominator term order). `NuFabs` is a sign-bit mask through memory,
      not `fabs` (lifted `NuMtxAlignZ` to 96%, `NuMtxInvH` to 53%). Only three nuplane
      functions sit here in the PC exe. Permuter gained `--try` (score hand-written
      bodies) and `cl` batches now go through a response file (Wine crashed on long
      command lines, which had silently failed big batches). Hook test: 85 functions,
      title reached, `NuFloor` 284k calls.
- [x] PC-only numath around nufloat: `numath/pc/nuvu0_pc.c` (`NuFsqrt`, six `…VU0`
      tail-call thunks, `NuVec4MtxRotateVU0`, `NuMtxPreScaleUVU0`, `NuVecMtxTransform`)
      and `numath/nuvec4.c` (`NuVec4Scale`, `NuVec4MtxTransform`, `NuVec4MtxTransformH`):
      13/13 exact. Named by matching PC callers to PS2 callers. **numath is complete:**
      every function in `0x56e0e0–0x5717a0` is placed (98 matched functions overall); the
      near-misses are listed above. Hook test: 98 functions, title reached, `NuFsqrt`
      67k calls.
- [x] `nucore/nustring.c` part 1 (saga): the ASCII/UTF-16 helpers, 28 functions, 27
      exact; `NuSPrintfW` 97% until its callees are in. Found `/GS` (stack cookies) in
      the original flags and the MSVC rule that defers functions calling later-defined
      ones to the end of the object (`docs/matching.md`). Hook test: 126 functions,
      title reached, `NuStrICmp` 2.4M calls.
- [x] `nucore/nustring.c` part 2: the UTF-8/Unicode conversions, string-table accessors,
      and the path helpers (`NuStrFixExt[Platform]`, `NuStrGetPath/Ext/FilenameNoExt`):
      18 functions, 17 exact + 1 effective; `NuSPrintfW` now exact too. Found that the
      original builds with **`/Ob1`** (only `__inline` functions inline), now global, with
      `__inline` on the helpers that get inlined. Hook test: 143 functions, title reached.
- [x] `nucore/nulist.c`, `nutime.c`, `nuapi.c`, `nuptrblock.c` (saga) and
      `nucore/pc/nutime_pc.c` (QueryPerformanceCounter ticks): 16 functions, all exact,
      plus the `nuapi` global (`0x3607b60`, PS2 layout). Win32 imports compare by name,
      so platform code matches like anything else. Hook test: 159 functions, title
      reached, `NuTimeGetFrameTime` 373k calls.
- [x] `nucore/nurdpf.c` (saga): the float expression evaluator behind
      `NuFParGetFloatRDP` (`get_tok`, `prim`, `term`, `expr`, `NuRDPFVar`, `NuRDPF`,
      `0x56ca30–0x56cebe`): 6/6 exact on the first build, emission order as in the exe.
      Declarations in `nurdp.h`. Hook test: 241 functions, title reached, `NuRDPFVar`
      343 calls from the exe.
- [x] `nucore/nurdpi.c` (saga): the int evaluator behind `NuFParGetIntRDP`
      (`ishexnum`, `hexcodetoint`, `get_tok`, `prim`, `term`, `expr`, `NuRDPI`,
      `0x56d810–0x56e0de`): 7/7 exact. `NuRDPIVar` isn't in the PC exe. `get_tok`'s last
      4% was `curr_num *= 16` for saga's `<<= 4` (`docs/matching.md`); `tools/permute.py`
      now also takes a marker address, for statics whose names repeat across files.
      Hook test: 244 functions, title reached, `NuFParGetIntRDP` 725 calls.
- [x] Small nucore leftovers: `NuTimeGetTime` (`0x56c820`, `pc/nutime_pc.c`; ms from the
      tick counter via `_alldiv`), `NuVideoSetSwapMode` (`0x56c980`, new `nuvideo.c`,
      saga), and the PC critical sections (`0x56cec0`/`0x56cf00`/`0x56cf20`,
      `pc/nuthread.c`): 2 exact, the 3 critical sections identical but held at 90–93% by
      reccmp's `global - offset` limit (the table is indexed `[id - 1]`). The empty-function
      fold at `0x5af030` is `NuEmptyFolded` in `folded.h`/`pc/folded_pc.c` with the
      memory-card one. Hook test: 246 functions, title reached.
- [x] `nucore/nupad.c` part 1 (saga, BH-specific `NUPAD`): `NuPadOpen`, `CalcRamp`,
      `NuPadSetStatus`, `NuPadMapPortToPS2Port`, `NuPadGetFirstActivePad` (PC version:
      player 0's port if valid), `NuPadRead` (with the PC's d-pad ramps): 6/6 exact.
      Globals placed (16 scanned pads on PC). The PC platform layer's frame-pointer empty
      function `0x585070` is `NuPCEmptyFolded` (`folded.h`). Hook test: 252 functions,
      title reached and **input works through our `NuPadRead`** (keys now held in
      `rungame`; instant taps were missed).
- [x] `nucore/nupad.c` part 2: `NuPadProcessReadData` (`0x56bd90`, deadzones and
      normalised sticks) and `NuPadUpdatePads` (`0x56c130`, scanning and pad mapping):
      both exact; nupad complete (8/8). `0x56c3f0` renamed `NuPadReadMapped`: the real
      `NuPadRead` is the PC layer's wrapper at `0x57a540`. PC-layer stubs `NuPadReadPS`,
      `NuPadGetMaxDevicesPS` (`pc/nupad_pc_stubs.c`); `NuMcFolded` → `NuPCZeroFolded`.
      Found that reccmp drops markers on multi-line signatures. Hook test: 254
      functions, input works end to end through our pad code (title → menu → save
      prompt).
- [x] `nucore/nufilepak.c` (saga; `CalcChecksum`, `LoadKey` with inlined decryption,
      `Load`, `Condense`, `GetItem`, `GetItemInfo`, `SetItemRequired`), `nucore/nulang.c`
      (`NuLanguageGet`/`Set`), `NuAPIInit` (`0x56c670`) and the PC file helpers
      `NuFileRename`/`NuFileCreateDir` (`0x56b760`/`0x56b7e0`, `pc/nufile_pc.c`): 12/12
      exact. `0x565bf0` is the engine's byte-wise memmove, stubbed as `NuMemMove`
      (`numem.c`, our name). Hook test: 266 functions, paks loaded through our code
      (`NuFilePakGetItem` 448 calls), input works.
- [x] `NuFrameBegin` (`0x56c6a0`) / `NuFrameEnd` (`0x56c6c0`): both exact on the first
      build. PC's `NuFrameEnd` also pauses sound and sleeps while the window is inactive,
      pumping messages, and checks for a lost D3D device. New stubs: nu3d callees in
      `nu3d/nu3d_stubs.c` (PS2 names), the PC layer in `pc/pcapi_stubs.c` (names ours:
      `PCFrameLock`/`Unlock`, `PCSoundPause`/`Resume`, `PCProcessMessages`,
      `PCCheckDevice`, `pc_app_active`). Hook test: 268 functions, the frame loop runs
      through our code (3.5k frames to the save prompt).
- [x] `nucore/nufpar.c` (saga): all 24 PC functions exact (BH has one command stack,
      saga two). Stubs for the nufile callees, `NuFileExists` (`pc/nufile_pc.c`) and the
      expression evaluators `NuRDPI`/`NuRDPF`. Hook test: 183 functions, title reached,
      the game's script files parsed by our code (`NuFParGetWord` 138k calls).
- [x] `nucore/nufile.c` part 1: devices and paths (`NuFileUpCase`, `ReldirFix`,
      `GetDeviceFromPath`, current/sys/dll directories, `FormatName`), memory files
      (`Open`/`Addr`/`Write`), `NuFileWrite*`, `NuDatFileSeek`/`Set`/`Get`, plus the PC
      layer `pc/nufile_pc.c` (`host_device`, `DEV_FormatName`, `DEVHOST_Interrogate`,
      `NuFileExists`, `NuPSFileOpen/Close/Read/Write/LSeek` on CRT stdio): 29 functions,
      28 exact (`NuPSFileOpen` 81%). Hook DLL now routes stdio to the exe's CRT
      (`docs/running.md`). Hook test: 211 functions, title reached, file reads through
      `NuPSFileRead`.
- [x] `nucore/nufile.c` part 2a: `NuDatFileFindTree`, the extension lookups
      (`NuFileExtFind` static, `ExtConvert`, `ExtGetExt`, `ExtRemove`), `NuFileInitEx`,
      `NuFileOpenSize`, `NuMemFileClose/Pos/Seek`, `NuFilePos`, `NuFileSeek`: 12
      functions, 9 exact + `OpenSize` identical (reccmp `global - offset` limit);
      `ExtFind` 95%, `NuFileSeek` 85%. Memory-card names alias one folded stub
      (`NuMcFolded`). Hook test: 220 functions, title reached.
- [x] `nucore/nufile.c` part 2b: `AquireFileBuffer`, `NuFileEndBlkRead`, `Align`,
      `NuDatGetFileInfo`, `NuDatFileRead`, `NuDatFileOpen`, `NuFileOpen`, `Close`,
      `NuMemFileRead`, `NuFileSize`, `NuFileRead` and the five `NuFileRead<Type>`: 17
      functions, 8 exact; near-misses (block layout / shrink-wrapping): `Align` 99%,
      `DatFileOpen` 97%, `DatFileRead` 85%, `Close` 87%, `Open` 83%, `EndBlkRead` 82%,
      `Read` 81%, `GetFileInfo` 61%. Hook test: 228 functions, title reached.
- [x] `nucore/nufile.c` part 2c: the extension table (`NuFileExtAdd`, register-argument
      static, and `NuFileExtInit` with its 56 registrations, 98.6%),
      `NuDatFileLoadBufferLSN` (79%; a dead path on PC), `NuFileBeginBlkRead`,
      `NuDatOpen`, `NuFileLoad`, `NuFileLoadBuffer` (83%), `NuFileLoadBufferVP`: 9
      functions, 5 exact. `rnc.c` is `NuPPUnpack` `0x56d320` + `NuPPLoadBuffer` `0x56d6b0`
      (stubs). Hook test: 233 functions, title reached.
- [x] `nucore/nufile.c` part 2d: `NuDatOpenEx` (98.4%). `NuDatFileLoadBuffer` is
      written but lives in `nufile_pending.c` (27% there): in nufile.c it changes the
      compiler's inlining of `NuDatFileSeek` (see `docs/matching.md`). Hook test: 233
      functions, title reached.
- [ ] nufile near-miss pass (`GetFileInfo` 61%, `Read` 81%, `EndBlkRead` 82%, `Open`
      83%, `LoadBuffer` 83%, `Close` 87%, `DatFileRead` 85%, `FileSeek` 85%, `ExtFind`
      95%, `PSFileOpen` 81%, `DatFileLoadBuffer` 35%). Unblocked: the compile-order
      question is answered (see the tooling backlog). First round (no change, all
      reverted): `ExtFind` loop shapes (`goto next`, `for(;;)` with early return,
      combined condition, `do`/`while`): the original threads the inner loop's exit
      straight to `return si`, ours re-tests `*fext`; `ExtInit` statement order of the
      two zero stores (the original stores `ext_init_needed` as an immediate while `eax`
      is 0); `DatFileOpen` splitting `start = pos = …` (worse; one remaining diff is reccmp
      naming the end-of-`datfiles` address after different neighbours); `DatOpenEx` keeps
      0 in `ebx` around the LSN code, so that part probably has more source than ours.
- [x] `nucore/nustring.c` part 3: `NuStringTableLoadCSV` (`0x568ff0`, 1148 bytes) and
      `NuStringTableLoadTXT` (`0x569480`): both exact. `LoadCSV` inlines a copy of
      `NuAsciiToUnicode` that `NuSPrintfW` calls, so it uses a `static __inline` copy
      (`docs/matching.md`). Hook test: 235 functions, title reached, the game's CSV
      string tables loaded by our code.
- [x] `nucore/numem.c`: `NuMemSetExternal`, `NuMemAllocFn` (external buffer,
      discardable buffer, heap or `malloc`, with debug head/tail marks) and
      `NuMemFreeFn`: 3/3 exact, globals placed (`0x34b72f8–0x34b731c`, marks at
      `0x6171f8`). Heap calls stubbed (`nuheap_stubs.c`: `NuHeapFree` `0x56d210`,
      `NuHeapAllocAligned` `0x56d300`). The hook DLL now sends our `malloc`/`free` to the
      exe's CRT per object (DLL-wide crashed it, `docs/running.md`). Hook test: 271
      functions, every engine allocation through our code, input works.
- [x] `nucore/nuheap.c` (saga): `RemoveFromFreeList` (`0x56d080`), `SplitFreeBlock`
      (`0x56d0a0`, register-argument static), `NuHeapAllocAlignedNamed`, `NuHeapFree`,
      `NuHeapAllocAligned`: 2 exact; near-misses `Split` 63%, `AllocAlignedNamed` 66%
      (`eax`/`ecx` roles swapped throughout; loop shape, declaration order, parameter
      order and macro-vs-inline accessors don't change it), `Free` 80% (the original
      reloads `block->size` around `SetSize`). No `NuHeapCreate` on PC, so the engine
      heap is unused there. Hook test: 273 functions, input works.
- [x] `nucore/numemblk.c` (`NuMemBlkCreateEx`, `Size`, `Alloc`, `Free`; 3 exact,
      `CreateEx` 65%: the original decrements `cnt` in place for its chain loop) and the PC
      background loader `pc/bgproc_pc.c` (`bgPostRequest`, `bgThreadMain`, `bgProcInit`,
      `bgProcAbortAll`, `NuFrameEndBgLoadPS`; Win32 thread + event + critical section; 4
      exact, `AbortAll` 83%, `edi` saved at entry in the original). Found that the active
      request pointer is `volatile BGPROCINFO *` (double field loads). Added
      `tools/regress.py`, which also flags drops below 100% (the old check only compared
      exact sets). Hook test: 280 functions, our loader thread runs, input works.
- [x] The PC's C versions of PS2's `asmmem.s`, in `numem.c`: `NuMemMove` (`0x565bf0`,
      byte-wise memmove, our name; callers pass byte counts, so not `NuMemCopy128`) and
      `NuMemSet128` (`0x565c40`): 2/2 exact. Hook test: 282 functions, `NuMemMove` 31k
      calls, input works.
- [ ] Leftovers: `0x565930` is `NuBridgeLookupInstanceIndex` (PS2 `nubridge.o`, same
      loop over the scene's 0x50-byte instances; stubbed; on PC it follows glutils),
      `0x56b490` (initializes a critical section at
      `0x34c56f8` just before `fhandles`; its flag at `0x34c5790` lies inside
      `fhandles[64]`, though `NuPSFileOpen` scans 64 entries).

Tooling backlog (pick up when near-misses pile up):

- [x] **Model MSVC 7.1's compile order and inlining.** Solved for nufile: the
      "deferral" was the out-of-line copy of an `__inline` function in a recursive inline
      cycle being emitted at its first out-of-line call, which moves where MSVC cuts the
      cycle (`docs/matching.md`). `NuDatFileLoadBuffer` (35%, from 27%) now lives in
      `nufile.c` calling `NuFileSeek` as the original does; `nufile_pending.c` is gone.

- [x] **Count `global - offset` matches.** `tools/offsetmatch.py` checks every
      function below 100%: each differing instruction pair must have the same opcode and
      length and differ only in one 4-byte field whose two values are the same offset
      from the same annotated global (reccmp's variable matches, within 4 KB). The 6 such
      functions (`NuTrigInit`, `NuPow`, `NuFileOpenSize`, the 3 critical sections) now
      count as effective in `progress.py` and are hooked by `hook.py` (critical sections
      621k calls, `NuPow` 90k in the boot test, input works).
- [ ] **Permuter v3 ideas.** Inline-vs-local subexpression rewrites (what moved
      `InvRSS` and `NuPlnLine3`), `x * -y` ↔ `-(x * y)`, temporaries for repeated
      loads. `--try` covers hand-written variants meanwhile.
- [ ] **Re-run permuter v2 on the numtx near-misses.** Before the response-file fix,
      Wine crashed on some long `cl` command lines and those batches scored as
      "doesn't compile", so the earlier ~300-variant runs may have searched less than
      reported.

After that: `nu3d` (renderer-independent parts first), `gamelib`, then `gameapi`.

### nu3d

- [x] `nu3d/nuspecial.c` part 1: the accessors (`GetPos`, `GetDrawPos`, `GetMtx`,
      `SetMtx`, `GetName`, `ExistsFn`, `MtlMap`, `ForceMtl`, `GetVisibilityFn`,
      `GetDrawMtx`, `GetInstAnim`, `Compare`): 11 exact, `MtlMap` 67% (the original
      splits `nuspecial_draw_state |= 4` into load/`or`/store around another store;
      branch orders and statement orders tried). First nu3d types in `nu3d/nugscn.h`
      (PS2 layouts: `NUHSPECIAL`, `NUSPECIAL`, `NUSPECIALOBJECT`, `NUINSTANCE`,
      `NUINSTANIM`); `nurndr_gen` globals stubbed in `nu3d_stubs.c`. Hook test: 299
      functions, `NuSpecialGetDrawMtx` 63k calls, input works.
- [x] `nu3d/nuspecial.c` part 2, the finders: `NuSpecialFind`, `FindMulti`,
      `FindMultiWC` and their display-list helpers (statics, names ours): 4 exact
      (`Find` and 3 helpers), `FindMulti` 81% and `FindMultiWC` 77% (the original gives
      the loop counter `n` a register and keeps `cnt`/`sob` on the stack; ours swaps
      them; declaration order, init order and loop shapes don't change it). The PC
      `NUGSCN` has a display list at `0x1b4` (PS2: `0x1ac`) with its own special objects;
      `nugscn.h` places the fields used. `permute.py` now parses signatures with nested
      parentheses (`char (*WCName)[20]`). Hook test: 303 functions, `NuSpecialFind` 641
      calls, input works.
- [x] `nu3d/nuspecial.c` part 3: `DrawAt`, `SetCollision`, `GetCollision`,
      `GetInstanceix`, `NumMtls`, `GetMtl`, `GetBounds`, `GetRadius`, `SetDrawMtx`,
      `SetDrawPos`: 10/10 exact on the first build; `SetVisibility` 89% (the original
      tests `instance` and reloads it, yet keeps `edi` saved at entry as with a local).
      nuspecial is complete on PC: 31 functions, 27 exact. `nugscn.h` now has `NUGOBJ`,
      `NUGEOM`, `NUCLIPOBJECT` and the PS2 `NUDISPLAYSCENE`; `NuRndrGScnObj`,
      `NuDisplayListUpdateSpecial`, `NuDisplayListRndrSpecial` stubbed. Hook test: 313
      functions, `NuSpecialDrawAt` 104k calls, input works. (`0x53e350`, before
      `NuSpecialFind`, builds a perspective matrix: nurndr, not nuspecial.)
- [x] `nu3d/nucamera_gen.c` part 1: `Create`, `Destroy`, `SetVPortClipMtx`,
      `SetScissorClipMtx`, `Get`, the getters, `GetClipMtx`, `RayCast`,
      `TransformScreen(Clip)`, `ClipTestSphere`, `DistSqr`, `Unlock`, `Relock`, plus
      `NuVpGetCurrentViewport` (`nu3d/nuvport_gen.c`): 20/20 exact. `NuCameraGetMtx` is
      folded into `NuCameraGetCam` (a macro now); `NuCameraSet` moved to the renderer on
      PC (`0x53d640`, stubbed). Camera data follows the PS2 order (`vmtx` `0x6166d0` …
      `clip_planes` `0x616950`); zero-initialised data went to `.bss` (`prev_lock`
      `0x96ce18`, `num_cameras_allocated` `0x96ce24`). New `numath/nuvu0.h` declares the
      VU0 replacements. Hook test: 333 functions, `GetViewMtx` 500k calls, input works.
- [x] `nu3d/nucamera_gen.c` part 2: `SetEx` exact (98.8% until `zx = zy / aspect` moved
      up next to `zy`), `BuildClipPlanes` 63% (see below), plus `NuVpGetClippingMtx`/
      `NuVpGetScalingMtx` and the matrix copy at `0x414140` (a `static` header function,
      `NuMtxCopy` in `numtx.h`, ICF-folded with ~100 game call sites): 4 new exact.
      `FaceYDirStream` folds into the empty stub and `NuRndrSetViewMtx` into a new
      `return 0` group (`NuZeroFolded`, `0x4b44a0`); `NuVpUpdate`, `NuRndrSetSpecularLight`,
      `NuRndrStateUpdateCameraState`, `NuCameraSetProjectionMtx` stubbed. The projection
      tweak globals are `nuvport_gen`'s `vport_hrdump_*` (hi-res dump tiling). Hook test:
      337 functions, `SetEx` 21k calls, `NuMtxCopy` 106k, input works.
- [ ] `NuCameraBuildClipPlanes` (63%): the plane-building half matches apart from where
      the first `NuMtxMulH`'s pushes are scheduled; the near/far tail differs because the
      original gives `fDot` a stack home (`fst [esp+8]`, in `NearDistSqr`'s slot) and keeps
      `NearPlane.w` and `-_20` on the x87 stack, while ours keeps `fDot` there. Tried:
      declaration orders, reusing a live-across-calls local, the dot written out twice, an
      `__inline` dot helper, chained/duplicated copies; `fDot = _20*_30 + (_21*_31 +
      _22*_32)` gets the original's add grouping but scores lower.
- [x] `nu3d/nucamera_gen.c` part 3: `NuMtxCalcCheapFaceOn` and `NuMtxCalcDebrisFaceOn`
      (`0x53a030`/`0x53a0c0`, after `SetEx`; they use `vmtx` directly) exact;
      `NuCameraClipTestExtentsAxisAligned` (`0x5399b0`) 87%: the right sums and their
      grouping (saga's `C + (Z + (X + Y))` for the distances, plain `X + Y + Z (+ C)` for
      the radii), but the original evaluates the `x` product before `y` everywhere, which
      in our build only happens when `->y` is referenced earlier in the function (see
      matching.md), and the argument pushes are scheduled differently.
- [x] `nu3d/nucamera_gen.c` part 4: `NuCameraClipTestExtentsGeneric` (`0x538cf0`, 2451
      bytes) exact: the 8 box corners transformed by 8 calls, a frustum outcode loop
      (with `min_z`) and a scissor loop that MSVC unrolled. 98.4% until both "inside"
      exits shared one final `return 1`. nucamera_gen is done on PC apart from the
      `BuildClipPlanes` and `ClipTestExtentsAxisAligned` near-misses: 29 functions, 27
      exact.
- [x] `nu3d/nuvport_gen.c`: complete on PC, 12/12 exact (`SetSize`, `SetPosition2`,
      `GetPosition2`, `SetCurrent2`/`GetCurrent2` with `Size2` inlined, the getters,
      `Restore`, `SetScalingMtx`, the PC `NuVpUpdate` (clips the viewport to the render
      target and sets the hi-res dump scale/offset), `Init`). The PC layer's
      `d3dGetViewport`/`d3dSetViewport` (`0x581070`/`0x581540`) are stubbed; `NUVIEWPORT`
      starts like `D3DVIEWPORT9` (`NUPCVIEWPORT` here). `0x348f764`/`68` are
      `nurndr_pixel_width`/`height` (renamed from `PS2_REZ_W`/`H`). Hook test: 349
      functions, `NuVpUpdate` 23k calls, input works.
- [x] `nu3d/pc/nurndr.c` part 1 (`.\pc\nurndr.c`, `0x53aab0`–`0x53e3c8`, the PC renderer
      front end; it calls Direct3D only through the PC layer's `d3d*` wrappers, so no SDK
      is needed): `NuRndrShadowOnOff`, `NuRndrGScnObj` (on PC a clamp around
      `NuRndrGScnObjClipFlag`), `NuHGobjRndr` (static `mtx_array[256]`) and the PC
      `NuCameraSet`: 4/4 exact. Hook test: 353 functions, `NuRndrGScnObj` 922k calls,
      input works.
- [x] `pc/nurndr.c` part 2: `NuRndrShadowDirCol` (PS2 `curlight`/`curlightcol`/
      `curlightfade`/`curlightfadefar`), `NuSpecialDrawAtAlpha` (sets a global alpha,
      `0x617118`, name ours, around `NuSpecialDrawAt`) and `NuCameraSetProjectionMtx`
      (`0x53e350`, put in `pc/nucamera.c` after PS2 `ps2/nucamera.c`): 3/3 exact.
- [ ] `pc/nurndr.c` part 3: 17 of the 24 stubs exact (a Sonnet worker, 2026-11-19),
      `NuRndrInitPC` (`0x53b4c0`) newly placed and exact, `NuRndrShadowDirCol` made
      `__inline`. Near: `NuRndrInitDefaults` 67% (the original loads `0x2000` before its
      `rep stosd`), `NuRndrEndScene` 60% (it inlines `NuRndrInitDefaults`; ours won't),
      `NuRndrBurstObjAdd` 83%. Still stubs: `NuRndrSetSpecularLight` (`0x53b090`),
      `NuRndrGScnObjClipFlag` (`0x53b5a0`), `NuRndrItem` (`0x53c4b0`), `NuRndrBurstObjEnd`
      (`0x53c6b0`), `NuHGobjRndrMtxDwa` (`0x53cdc0`), `NuCameraClipTestExtents`
      (`0x53da80`). New stubs: `NuRndrStreamInit` (`0x556190`), `NuRndrResetStreams`
      (`0x53abf0`), `NuRndrSwapScreen` (`0x53ade0`), `NuRndrInitUnknown558e30`. Smoke
      test: the begin/end-scene functions run thousands of times a run.
      Earlier note (deferred: the rest leaned on unnamed PC-layer helpers and
      globals, e.g. `NuRndrClear` needs `0x558180`, `0x57c8a0`, `0x3513e34`, `0x34b6cdc`;
      revisit once the PC layer around `0x57b000`–`0x586000` is named; the wrappers name
      themselves through their error strings: `d3dClear` `0x580b50`, `d3dSetRenderTarget`
      `0x581270`, `d3dBeginScene` `0x580b10`, `d3dEndScene` `0x580e70`). Also:
      `NuRndrShadowDirCol` is apparently `__inline` (its body with `0x202020`, 4.0, 6.0
      is inlined into `0x53b4c0`). Names from callers and PS2 signatures:
      `NuRndrBeginScene(hRT)` `0x53acd0` (stores `hRT - 1`, calls PC-layer `0x57ba50`;
      `0x53aca0` is a variant), `NuRndrClear` `0x53ad10` (called by `MainRender3d` and the
      loading screens), `NuRndrCreateBlendShapeDeformerWeightsArray` `0x53af10` and
      `…DWAPointers` `0x53af60` (PC pools: the first indexes a 0x208-byte-element array
      by a byte count, the second tests the wrong counter, both apparently original
      bugs), `NuRndrInit` `0x53cda0` + `0x53b4c0`, the per-frame pool reset `0x53aab0`
      (also inlined into `NuRndrEndScene` `0x53d230`), `NuRndrFlush`? `0x53b590`
      (`jmp 0x542390`), `NuRndrEndSceneEx`? `0x53d2b0` (`jmp NuRndrEndScene`), the
      `NuHGobjRndrMtxDwa` helpers `0x53bf10`/`0x53c1e0`, burst-object functions
      `0x53b040`/`0x53c6b0`/`0x53ccb0` (callers `0x563a40`/`0x564aa0`), `NuRndrGobj`?
      `0x53da80` (2252 bytes, many callers) with `0x53d6c0`/`0x53d8b0`.
- [x] `nu3d/nuspline.c`: `NuSplineFind`, `NuSplineFindAllSub`, `NuSplineFindAllBeg`,
      3/3 exact (`sp++, n++` order, as in saga). PC `NUGSCN` has `numsplines`/`splines` at
      `0x28`/`0x2c` (PS2 has `splinedata` before them). Hook test: 359 functions,
      `NuSplineFind` 180 calls in the menus.
- [x] `nu3d/nuportal_gen.c` part 1: `NuPortalEnabled` (`0x53ef60`, swaps
      `portals_enabled`), `NuPortalInit` (frustum stack `fstackmem[9182]`; effective, the
      limit is `fstackmem + 0x23de`), `NuPortalNumRooms`, `clipTestSphere` (its two
      `return 0` exits share one block only with `if (!(dot < -r)) { … } return 0;`):
      3 exact + 1 effective. The PC scene embeds the PS2's `NUPORTALINFO` at `0x9c`;
      portal types in `nugscn.h`. `tools/offsetmatch.py` now also accepts an instruction
      whose reccmp texts differ in one hex immediate (a store of `global + offset` into
      another global), with a 64 KB window. Hook test: 362 functions,
      `clipTestSphere` 237k calls.
- [x] `nuportal_gen.c` part 2: `PointInRoom` (`0x53f600`, static, name ours; inlined on
      PS2) exact once its tail reads `if (test_sign <= 0) return 1; return 0;`;
      `NuPortalWhichRoom` 62%: the logic matches (including the original's overflow of
      `short room_list[2]` when a third room contains the point), but the original keeps
      `p->rooms` hoisted out of the loop in a stack slot (MSVC knows the static helper is
      read-only; in isolation it hoists, but in this loop our indexed `room_list` store
      plus the `break` stop it). Tried: spellings of the access, a cached local, `r++`,
      `__inline`, store and type variants, declaration orders, the permuter (0.601 →
      0.607). Hook test: 364 functions, `PointInRoom` 87k calls.
- [x] `nuportal_gen.c` part 3: `clipTestBox` (effective: the original evaluates `y`
      before `z` inside `x + (y + z) + w`, which no source order reproduces),
      `NuPortalRoomClipTestAll` and `NuPortalClipTest` exact (the latter needs two
      separate `if (…) return 1;`s to share one block), plus `NuFrustrumAllocate`
      (`__inline`) and `copyFrustrum` (`0x53efa0`, edx = source; the struct copy
      overwrites the new planes pointer, an original bug). `copyFrustrum` is a static with
      no caller yet, so it isn't emitted or checked until `roomRecursive` lands. Hook test:
      367 functions, `clipTestBox` 128k calls.
- [x] `nuportal_gen.c` part 4: `NuPortalVisibility` (effective; `cam_plane.w` multiplies
      with `world_campos` loaded first, which no spelling reproduced),
      `checkPortalVisibility` (static, gsc in eax and roomid in edx; MSVC unrolled its
      point loop 4x with a remainder loop), `drawInstanceSphere` (`0x53ffe0`, name ours;
      inlined on PS2) and `copyFrustrum` exact; `roomRecursive` 48% only because
      `drawPortal`, `buildFrustrum`, `clipPortal`, `createPortalFrustrum` and
      `drawViewFrustrum` are still plain stubs (wrong calling convention for the statics).
      The PS2's `ps2/nuportal_ps2.c` functions (`Initialise_PS`, `SetAllInstancesVisible`/
      `Hidden`, `FlagRoomInstancesAsVisible`, `clipRoomAgainstFrustrum`, `0x55b470`–
      `0x55b5a0`) and `NuRndrSphere` (`0x54f7a0`) are stubbed. PC `NUGSCN` gets `bounds`
      (`NUBOUNDS`) at `0x194`; `nuvec_one`/`nuvec_minus_one` are numath data at
      `0x617530`/`0x61753c`. Hook test: 371 functions, `NuPortalVisibility` 2.4k calls,
      `checkPortalVisibility` 38k.
- [x] `nuportal_gen.c` part 5: the remaining statics. Exact: `roomRecursive` (needed
      all the statics below as real statics, a `switch` on `clipPortal`'s result, and
      `if (left_room != roomid)`; the PS2's `pvis` local), `transposeClipPlanes`,
      `computePortalExtents` (`0x540280`), `clipExtents` (`0x540370`, output-first
      parameters), and the debug draws `drawPortal`, `drawViewFrustrum`,
      `drawClippedPortal` (`draw_portals` `0x337c8b0`, never set on PC). Near:
      `createPortalFrustrum` (effective), `buildFrustrum` 96% (written out without a loop,
      as the PS2's missing `i` shows; the rest is x87 operand order in two `w` sums, and
      the odd `f[1]` store order is the permuter's), `clipPortal` 93% (the original
      shares one `return 0` block and keeps `&max` in `esi`), `drawSquare` 84% (integer
      stores scheduled one slot apart; no field or statement order changes it).
      `NuRndrLineStrip2d` (`0x542e00`, PS2 name from its `drawSquare`) is stubbed;
      `NuRndrLine3dDbg` is folded into `NuEmptyFolded`. Hook test: 379 functions; the
      exe's `clipPortal` calls `clipExtents`/`drawClippedPortal` 7.9k times.
- [x] The portal code's platform half, `nu3d/pc/nuportal_pc.c` (PS2
      `ps2/nuportal_ps2.c`; it sits between `nudlist` and `nuhtml` on PC): `Initialise_PS`,
      `FlagRoomInstancesAsVisible`, `SetAllInstancesVisible`/`Hidden` (`memset` of the
      bit array, or each instance's `visitest`), `clipRoomAgainstFrustrum` (a `switch` on
      the sphere test) exact; `clipRoomAgainstFrustrum_nodisplaylist` (`0x55b3c0`) 46%
      (register roles of `i`/`gsc` swapped and a byte load of the flags; structural
      variants and the permuter exhausted). `PortalVisiFlags[625]` at `0x357d6c0`; PC
      `NUGSCN` gets the PS2's `NUVISIBILITY` at `0x1e0` (placed by `PortalVisiFlags` at
      `0x1fc`). Hook test: 384 functions; these run under the hooked
      `NuPortalVisibility` (1.9k calls).
- [x] `nu3d/nuqfnt.c` part 1: 20/20 exact on the first or second build: print-mode and
      coordinate-system stacks, `NuQFntSetCoordinateSystem`, `UnicodeToIndexFast` (binary
      search), `NuQFntEncodeUnicodeChar` (`__inline`: inlined into `NuQFntUTF8toQCode`,
      still emitted), `EncodeUnicodeString`, `UTF8toQCode`, `PrintLenW`/`U` (a `switch`
      with `'0'`…`'9'` cases), `Height`, `Baseline`, `Set`, `SetScale`, `SetColour`,
      `SetICGap` (name from saga), `SetSpaceWidth`, `PrintW`, `PrintU`. `VUFNT` has the
      PS2 layout; on PC `psdata` points to a 0x58-byte block (saga's `VUFNT_ANDROID`
      layout) that `abgr`/`scale_x`/`scale_y` point into. Globals: `.data` `0x611d78`–
      `0x611d8c` (the non-zero ones), `.bss` `0x968b18`–`0x968b38`, the mode stacks at
      `0x3607580`/`0x36075c0`. Hook test: 404 functions; the menu text goes through them
      (`NuQFntPrintW` 47k calls, `NuQFntEncodeUnicodeChar` 75k).
- [x] `nuqfnt.c` part 2: `NuQFntDestroy`, `NuQFntMoveRS` (`0x5379f0`, name from saga;
      ignores its stream), `NuQFntMove` and `NuQFntPrintEx` exact (4/4). `PrintEx` inlines
      `Move` and the print-mode push/pop, so those are `__inline`; its `switch` needs
      `case 0` and `default`; its inlined pop reads `NuQFntModeStack - 4`, which only
      matched once `NuQFntCSModeStack` was the common right before it (see
      matching.md). New `numtl.h` with the PC `NUMTL` fields seen so far (`attrib` at
      `0x40` with the PS2 bit layout, `diffuse` `0x54`, `alpha` `0x74`, short `tid`
      `0x78`, `sort_pri` `0x7a`) and `nutex.h`; `NuMtlDestroy` (`0x542720`) and
      `NuTexDestroy` (`0x54b9c0`) stubbed. Hook test: `NuQFntMove` 41k calls.
- [x] `nuqfnt.c` part 3, font loading, 4/4 exact: `NuQFntReadPS` (`0x5373a0`, name from
      saga: the font's material plus a 0x158-byte `NUSHADERMTLDESC` for
      `NuMtlSetShaderDescPS`, then `psdata`), `NuQFntRead` (`0x5374f0`, with
      `NuQFntReadBuffer` inlined; the linker dropped its own copy), `NuQFntLoadPtr`
      (`0x537a50`, falls back to "%s.qfn"; `RemapAddr` inlined) and `NuQFntInit`
      (`0x538200`; pc_names had guessed `NuQFntSet2d`). Fixes: a `tid` temporary before
      `NuQFntReadPS` (the call's stack cleanup is deferred over three calls), `int`
      padding in `NUSHADERMTLDESC` (char padding turned on /GS), `STRING` markers on
      split argument lines, `sprintf` in `library.h`, the `scale_x`, `scale_y`, `abgr`
      store order. `sysfont` (`0x611d90`, 18736 bytes, a pointer block with the built-in
      font) is a zero placeholder: its data has to come from the original exe for a
      standalone build. New stubs: `NuMtlCreate`, `NuMtlSetShaderDescPS`, `NuMtlUpdate`,
      `NuTexCreate`, `NuTexRead`. Hook test: the game's fonts load through
      `NuQFntLoadPtr` (2 calls) and `NuQFntInit`.
- [x] `nuqfnt.c` part 4: `NuQFntCreate` (`0x537650`, name from saga) exact. It builds a
      `VUFNT` from an old-style `NUFNT` (PS2 layout, now in `nuqfnt.h`) in the buffer: a
      header block, glyph rectangles in texels, the character map (its store is a `?:`),
      and a copy of the 0x214-byte `NUMTL`, so `numtl.h`'s `NUMTL` is padded to that size.
      The third argument packs the sort priority above the render plane. New stubs:
      `NuMtlSetRenderPlane` (`0x540f80`), `NuTexWidth`, `NuTexHeight`. `nuqfnt.c` is
      complete on PC except the glyph renderer (below).
- [x] `nu3d/nugscn_gen.c`: all five PC functions exact: `ReadInstAnimBlockDlist`
      (`0x5536a0`), `ReadInstanceIDs`, `ReadInstAnimBlock`, `NuGScnNumSpecials`,
      `NuGScnGetSpecial` (the PS2's video memory hooks, `SetForceScenePlayBack`,
      `NuGScnFixupTID` and `NuGScnMtlLayerMask` aren't in the PC exe). PC `NUGSCN` gets
      `instanimblock` `0x44`, `prev_eval_mtx` `0x48`, the short `ninstanims` at `0x50`
      (`0x44` on PS2), `numinstanceixs`/`instanceixs` `0x54`/`0x58`;
      `NuGScnBufferAllocAligned` (`0x548d70`) stubbed. Hook test: `NuGScnGetSpecial` 12k
      calls, `NuGScnNumSpecials` 4k, `ReadInstanceIDs` 4.
- [x] `nu3d/nudlist.c` part 1: `DisplayListBeforeFrame` (`0x553900`, static: ds in esi,
      force_reset in ebx), `NuDisplayListSwapBuffersBeginFrame`, `NuDisplayListExecute`
      and `NuDisplaySceneAddPS` (`0x55b8e0`, new `pc/nudlist_pc.c`) exact;
      `NuDisplaySceneAdd` and `DisplayListAddSortPri` (`0x553c90`, static, name ours;
      inlined on PS2) effective (one register). `NUDISPLAYLISTMANAGER` has the PS2 layout
      (`global_dlist_manager` `0x34928c0`); PC display list items are type/id bytes then
      `next`; `NUDISPLAYLIST` and `NUSORTPRI` as on PS2; PC `NUGSCN` gets
      `multirender_current` at `0x40`. Stubs: `RndrStateClear` (`0x5447c0`),
      `RndrStateResetSharedGlobalState` (`0x544c50`), `numtl_renderplane` (`0x348c884`).
      Hook test: `NuDisplayListSwapBuffersBeginFrame` 3.5k calls.
- [x] `nudlist.c` part 2, drawing and the HTML dump: `NuDisplayListDrawAll`,
      `DisplayListPrintItem` (all 26 item names, `STRING` markers from the original's
      table), `DisplayListExecutePS` (`0x55b700`, name ours: `NuDisplayListExecute` with
      the PC handler table `0x617020`, a placeholder here) exact;
      `NuDisplayListDrawRenderScene` (`0x555eb0`; pc_names said `CaptureSortPriority`, but
      it takes a render scene index) 69% and `DisplayListPrintItems` (`0x5554a0`, static,
      name ours; inlined in the PS2's `NuDisplaySceneDebug`) 63%: the static gets
      `item`/`fh` in registers where the original has `item`/`flags`; parameter orders,
      body variants and the permuter didn't change it. New `nuhtml.c`, 5/5 exact
      (`NuHtmlBegin`, `Write`, `Heading1`, `Banner`, `End`; the flush is an inlined
      `NuHtmlFlush` whose test is `(txt > flush) | force`). `DisplayListPrintItemPS` and
      `NuDisplayListDebugToFile` are folded empty functions on PC. Hook test:
      `NuDisplayListDrawAll` 2.9k calls draw every frame through our code.
- [x] `nudlist.c` part 3, the end of the frame: `NuDisplayListSwapBuffersEndFrame` and
      `DisplayListClipUpdate` (`0x554980`, static, ds in esi; two bits per clip object;
      exact after the permuter moved two assignments) exact,
      `DisplayListMaterialClipUpdate` (`0x555520`, static) effective.
      `DisplayListSwapBuffersPS` is a folded empty function; stubs for the no-argument
      statics `DisplayListLinkDynamicMtls` (`0x553e40`) and `DisplayListFixMaterials`
      (`0x5555e0`), and `_NuTimeBarSlotBegin`/`End` (`0x550250`/`0x550290`). Hook test:
      `NuDisplayListSwapBuffersEndFrame` 3.6k calls.
- [x] `nudlist.c` part 4, `pc/nudlist_pc.c` and the material list: `NuDisplayListInit`
      (`0x55b6c0`; PC links into its own `render_buffer` `0x3606ca0`),
      `NuDisplayListAddClut` (`0x55b720`: on PC also the folded `AddTexture`,
      `AddMicrocode` and `AddLightState`, aliased in `nudlist.h`),
      `NuDisplayListAddMaterialState`, `NuDisplayListLinkItem`/`LinkItems` (a local copy
      of `display_list_buffer` after the alignment: 18% → 100%),
      `DisplayListCreateRigidSkinTransformPS` (`0x55b830`) exact;
      `NuDisplayListCreateMtlDlist` (`0x553cf0`) 96% (where `add esp` lands among the
      last stores). `VARIPTR` gains the PS2's `mtx44`, `mtl` and `item` members;
      `DisplayListCreateDynMtlList` (`0x555880`) stubbed.
- [x] `nudlist.c` part 5: `DisplayListFixMaterials` (`0x5555e0`, static) and
      `NuDisplayListAddRenderScene` (`0x555bc0`) effective (block placement and local
      store scheduling; the permuter found nothing). `NURNDRSTATE` gets the PS2 layout;
      `RndrStateUpdate`/`RndrStateUpdateFx` are folded empty functions on PC;
      `DisplayListUpdateRenderState` (`0x544cb0`) and `RndrStateResetGlobalState`
      (`0x544bf0`) stubbed. Both run every frame in the hook test.
- [x] `nudlist.c` part 6, creation: `NuDisplayListCreate` (`0x5539f0`; the PC version
      only reads nitems, nmtls, nsort_pris and alloc_mtls; `dmtl->first = &firsts[i]`
      took it from 88% to 100%) and `DisplayListCreateDynMtlList` (`0x555880`, the 64
      dynamic material lists and the manager's material buffers; `items_per_mtl` 8,
      `dyn_geom_pos` 6) exact. `DisplayListCreatePS` is a folded empty function on PC.
      The game initialises through both in the hook test.
- [x] `nudlist.c` part 7: `DisplayListFindFirstMtls` (`0x553d90`, name ours: each sort
      priority's first material by `renderplane << 17 + sort_pri`) exact once it indexes
      `ds->sort_pris[i]` instead of keeping a pointer; `DisplayListCreateSkinTransformPS`
      (`0x55b860`) 43% (the original walks the index bytes with a pointer and derives
      the count by subtraction; index and pointer forms and the permuter didn't get
      there). PC `NUMTL` gets its first-short bitfields (`renderplane` at bits 4–11; no
      `sbexists`).
- [x] `nudlist.c` part 8: `DisplayListLinkDynamicMtls` (`0x553e40`, 1785 bytes, was
      stubbed) is an effective match. It drops released materials from the dynamic scene
      and links new ones, written as per-material `static __forceinline` helpers (PS2
      lists their locals in blocks of their own), with an `__inline` sort-list unlink and
      `DisplayListAddSortPri` now `__inline` (it's inlined here, called by
      `NuDisplaySceneAdd`). `pri->sys_next = NULL` made `DisplayListAddSortPri` exact
      (97% → 100%). Left over: base/index operand order in some `sort_pris[sp]` addresses
      (docs/matching.md, open questions). New: the `next_pos` static (`0x616ebc` = 7, the
      material list's link item), and `NUMTL.dlist_mtl` (`0x3c`). Hook test: save prompt
      reached; LinkDynamicMtls is called from the hooked EndFrame, so the trace doesn't
      count it.
- [x] `nudlist.c` part 9: `NuDisplayListUpdateSpecial` (`0x554610`, 875 bytes, was
      stubbed) at 79%. It refits a special object's box in its scene's bounds to its draw
      matrix: the centre goes through the matrix and the half-extents through its
      absolute rotation. Version-1 bounds store the centre (w = root of the extents' sum)
      and extents, version 0 the corners. Left over: the stack frame
      (docs/matching.md, open questions); not hooked until it matches.
      `NUDISPLAYSCENE.bounds` is now the PS2 `NUBOUNDS`, and
      `DisplayListUpdateSpecialTransformPS` folds into `NuEmptyFolded`.
- [x] `nudlist.c` part 10: `NuDisplayListRndrSpecial` (`0x554be0`, 1372 bytes, was
      stubbed) at 79% (rest in docs/matching.md, open questions; not hooked until it
      matches). It clip-tests a special object, picks its level of detail by camera
      distance or `nurndr_force_lod`, swaps in forced materials, and adds each material
      pass of each geometry to its dynamic list or the shadow light's list. The PS2's
      `NuDisplayListAddItem` is inlined on PC (a `static __inline` here), and
      `DisplayListCreateGeomTransformPS` is folded into `…RigidSkinTransformPS` (a
      cast-pointer macro keeps the PS2 arguments); the face-on creators fold into
      `NuZeroFolded`. New globals: the `nospecials` static (`0x3492e30`);
      `nuspecial_const_alpha_enabled`/`_alpha`/`_tint_enabled`/`_tint` and
      `nuspecial_clip_state` (`0x337a3b4`, `0x616ba0`, `0x337a3b8`, `0x616ba4`,
      `0x616bb0`, in `nuspecial.c` as on PS2); `NuRndr_shadowLight` (`0x348f748`),
      `nurndr_force_lod` (`0x348f750`), and `render_state` (`0x35e92c0`, a
      `NUGLOBALRNDRSTATE` that now has a PS2-sized placeholder body). PC `NUMTL` gains
      `next` (`0x30`), `special_id` (`0x9e`) and the field at `0x1b8` that decides
      whether a forced material stands in directly. `NUDYNAMICLIGHT` is placed up to its
      display list. Stubs: `WindShear` (`0x54fe40`), `NuCameraClipTestExtents`
      (`0x53da80`), `RndrStateSetConstAlphaTint` (`0x544e80`) and the PC-only
      forced-material variant lookup (`0x5425e0`, `NuMtlGetForcedVariant`, name ours).
      Hook test: save prompt reached, `NuSpecialDrawAt` 98k calls into the exe's copy.
- [x] `pc/nurndrstat.c` part 1 (new file, name ours; PS2 `nu3d/ps2/nurndrstat.c` plus
      the light setters of `nustream.c`): `RndrStateClear`, `NuRndrSetAmbientLight`,
      `NuRndrSetDirectionalLights`, `NuRndrStateUpdateCameraState`, `NuRndrFogMode`, the
      PC-only fog setter `NuRndrFogSet` (`0x544a10`, name ours),
      `RndrStateResetGlobalState`, `RndrStateResetSharedGlobalState`, the getter
      `RndrStateGetSharedGlobalState` (`0x544ca0`, name ours) and
      `RndrStateSetConstAlphaTint`: 10/10 exact (`0x5447c0`–`0x544e80`). `render_state`
      moves here, and `NUGLOBALRNDRSTATE` gets its PC layout: the PS2 one without the 8
      bytes that align `view`, which shifts everything after `camera_state` (`0x104`)
      down by 8. `RndrStateClear` and `RndrStateResetGlobalState` are `__inline` (inlined
      into the resets, still called from `nudlist.c`). New stub: the PC camera helper
      `0x533560` (`NuRndrUpdateCameraPlane`, name ours). Hook test: the light setters
      run 13k times each, the getter 574k.
- [x] `pc/nurndrstat.c` part 2, 5/5 exact; the file is now complete:
      - `DisplayListUpdateRenderState` (`0x544cb0`, was stubbed): links an item for each
        part whose id changed.
      - `RndrStateBuildLightState` (`0x544a60`): writes a 0xac-byte light block
        (`RNDRLIGHTSTATE`, layout ours); its 3-light loop is unrolled by the compiler.
      - `RndrStateBuildKonstState` (`0x544bb0`).
      - The PC-only specular matrix pair `NuRndrGetSpecularMtx` (`0x544ec0`) and
        `NuRndrSetSpecularMtx` (`0x544f90`) (names ours). They store the matrix with
        its rotation transposed and cache a copy scaled by the material's specular
        power.
      - The camera and fog builders are inlined. The camera one needs
        `__forceinline`; the fog one builds nothing on PC.
      - New `NUMTL` fields: `power` (`0x60`) and `context`/`fxid` (`0x9c`/`0x9d`).
      - Hook test: save prompt reached, `NuRndrGetSpecularMtx` 389k calls.
- [x] `nurndr_gen.c` part 1 (new file; PS2 `nu3d/nurndr_gen.c`): `WindShear`
      (`0x54fe40`, was stubbed) and the static `WindDirection` (`0x54fcc0`) are exact.
      The direction is a sum of sine and cosine waves over the frame count, read from
      `NuTrigTable`; the PC computes the cosine index as `0x4000 - (int)(x * -10430.378f)`.
      New globals: `global_windscale`/`global_windspeed` (`0x616d68`/`0x616d6c`, 1.0) and
      `global_frame_count` (`0x348f76c`).
- [x] `nurndr_gen.c` part 2: the render-pass and post-effect hooks, 6/6 exact:
      `NuRndIsReflectionGobj` (`0x54fc00`), `NuRndrStartShadowReceiveRender`/`End`
      (`0x54fc10`/`0x54fc20`), `NuDepthOfFieldEffect` (`0x54fc30`),
      `NuCameraMotionBlurEffect` (`0x54fc60`) and `NuDynamicLightingRenderShadows`
      (`0x54fcb0`). They were named through the PS2 globals they store:
      `NuRndr_ShadowScene` `0x348f744`, `global_GobjIsReflectedGeometry`/`IsShadowReceive`
      `0x348f774`/`0x348f778`, and the PS2-layout `NuRndr_cameraMotionBlur` `0x35bba80`
      and `NuRndr_depthOfField` `0x35bbb50`. The PC has no reflection-pass setters:
      nothing writes the reflection flag. Hook test: `NuRndIsReflectionGobj` 399k calls.
- [x] `nurndr_gen.c` part 3, the debug spheres (PS2 names).
      - `NuRndrSphere` (`0x54f7a0`, was stubbed) 81% and `NuRndrSphereEx` (`0x54f9d0`)
        63%. Both are eight latitude rings drawn with `NuRndrLine3dDbg`, which is folded
        empty on PC, so they draw nothing.
      - Angles written `lp * 0x1000`: with `lp << 12` MSVC masked and shifted instead of
        stepping counters by 0x1000 (54% → 81%).
      - Left: two float slots swapped (`ty`/`tr2`) and the argument scheduling of the
        inner calls. Declaration order changes nothing.
      - `NuRndrWireSphere` turned out to be the PS2's `NuRndrSphereMtx(mtx, col,
        NumSegments, mtl)` and is renamed.
- [x] `nutimebar.c` part 1 (new file; PS2 `nu3d/nutimebar.c`, PS2 names): 6/6 exact.
      - The static `CreateTimeBar` (`0x54fed0`, `buff` in `edx`): a set carved from
        `buff` or allocated with the original `__LINE__`s.
      - `NuTimeBarCreateSet` (`0x550190`), `NuTimeBarSlotReset` (`0x5501b0`),
        `_NuTimeBarSlotBegin`/`_NuTimeBarSlotEnd` (`0x550250`/`0x550290`, were
        stubbed), `NuTimeBarInit` (`0x550830`; the PS2's `NuTimeBarCreateSetEx` is
        inlined in it).
      - The unused `VARIPTR buffend` is a union passed by value: MSVC kept it on the
        stack. As a pointer it was dropped from the static's parameters
        (`docs/matching.md`).
      - Hook test: 539 functions redirected.
- [x] `nutimebar.c` part 2: `NuTimeBarSetRender` (`0x550310`, 1297 bytes, was stubbed),
      exact. It draws each slot's bar with `NuRndrRect2di`, the time in stacked digits
      above it, then the peak and the label below.
      - Globals: `NuTimeBar_EngineEnabled` (`0x348f7cc`, gates handle -1),
        `NuTimeBar_PeakReset` (`0x348f7d8`), `NuTimeBar_PeakResetTime` (`0x616ddc`, 30).
        The function static `tmppeak_reset` is at `0x616e40`.
      - Local names and types come from the PS2 `.mdebug`
        (`orig/ps2proto/stdump/functions.cpp`): `h` is `120 / PS2_VREZ_H`,
        `time_v` is the digit value, `microsecs` is the peak.
      - The pooled `"%d"` is annotated as `STRING 0x5c9204`.
      - `x << 4` instead of `x * 16` fixed the register allocation
        (`docs/matching.md`).
      - Hook test: 540 functions redirected.
- [x] `pc/numtl.c` part 1 (new file; PS2 `nu3d/ps2/numtl.c`), the end of the PC
      material file: the PC-only cache of material variants (copies of a forced material,
      one per vertex shader; names ours) and destruction.
      - 6 exact: `NuMtlVariantsInit` (`0x542490`), `NuMtlFindVariant` (`0x5424c0`),
        `NuMtlCreateVariants` (`0x542510`), `NuMtlGetVariant` (`0x542660`),
        `NuMtlDestroy` (`0x542720`, was stubbed; it destroys the variants too), and the
        static `MtlDestroy` (`0x5426b0`, the PS2's `NuMtlDestroy` body).
      - `NuMtlGetForcedVariant` (`0x5425e0`, was stubbed) at 83%.
      - PC `NUMTL` gains `snext`/`slast` (`0x28`/`0x2c`), the geometry references at
        `0x08`/`0x0c`/`0x10`, `unknown_1bc`/`unknown_210`; `rs` is now an `int` whose
        address the font code passes.
      - New stubs: `NuMtlRemove` (`0x540e60`), `NuMtlCountRelease` (`0x540d70`),
        `NuTexUnRef` (`0x54bad0`), `NuPCGeomRelease` (`0x558670`, `pc/nugobj.c`) and
        `NuPCShaderLookup` (`0x58b470`); the last three are named by me.
      - Hook test: init once, `NuMtlCreateVariants` 84 calls.
- [x] `pc/numtl.c` part 2: the material store and render plane lists.
      - 6 exact: `NuMtlCountRelease` (`0x540d70`, name ours), `NuMtlInsert`
        (`0x540dc0`), `NuMtlAdd` (`0x540f60`), `NuMtlAddEx` (`0x540f80`), `NuMtlCreate`
        (`0x5418b0`), `NuMtlUpdate` (`0x5418d0`).
      - `NuMtlRelease` (`0x540d80`) and `NuMtlRemove` (`0x540e60`) are identical apart
        from the address one past `smlist`.
      - `NuMtlCreateEx` (`0x5417d0`) at 97%: the end of the store, plus one register
        move's position.
      - The stub at `0x540f80` was misnamed `NuMtlSetRenderPlane`; the PS2 font code calls
        `NuMtlAddEx` there.
      - New globals: the 1800-entry `mtl_store` (`0x33a2be0`), the 24 render plane lists
        `smlist` (`0x337d330`), `numtl_renderplane`, the two counts and
        `mtl_allocmax`.
      - `NUMTL` gains `fb_mask` (`0xa0`) and the shader description region (`0xb8`,
        kept as ints: the struct's `double` would pad `NUMTL`), with `shader_flags`
        (`0x1b8`) and `shader` (`0x1bc`).
      - New stubs: the shader description setup `0x541680` and the shader rebuild
        `0x541740` (names ours).
      - Hook test: `NuMtlInsert` 1.3k calls, `NuMtlUpdate` 1.2k.
- [x] `pc/numtl.c` part 3, small functions, 8/8 exact:
      - `NuMtlRenderListAdd` (`0x540fc0`, name ours): appends an entry to the per-frame
        render lists, indexed by render plane and sort priority (`rlist_head`/`_tail`
        at `0x35f5040`/`0x35fb0a0`).
      - `NuMtlAnimateSetMask`/`SetSpeedScale` (`0x5414d0`/`0x5414e0`), `NuMtlDetachMtl`
        (`0x5414f0`), `NuMtlSetCurrentRenderPlane` (`0x541500`), `NuMtlSetShaderDescPS`
        (`0x5417a0`).
      - The Direct3D alpha state from a material's PS2 test bits: `NuMtlSetAlphaTest`
        (`0x541510`) and `NuMtlSetAlphaFail` (`0x5415b0`), names ours. They call
        `d3dSetRenderState` (`0x581230`), now stubbed.
      - Hook test: `NuMtlRenderListAdd` 1.04M calls, the alpha setters 21k and 54k.
- [x] `pc/numtl.c` part 4, setup:
      - `NuMtlCreateBuff` (`0x541f70`, effective) makes one material in a caller's
        buffer.
      - `NuMtlInit` (`0x542180`) at 59%.
      - The statics `NuMtlInit` touches: `smtime` `0x337ceb8`, `render_plane_order`
        `0x337d390` (right after `smlist`), `render_plane_ix` `0x33803c8`, `initialised`
        `0x348c888`, and four PC-only ints.
      - `NUMTL` gains the PS2's `K`/`L` (`0x7c`/`0x7e`).
      - `tools/offsetmatch.py` now also accepts an offset inside a global, up to one past
        its end, for loops over big arrays such as the 1800-material store.
      - Hook test: `NuMtlCreateBuff` 145 calls.
- [x] `pc/numtl.c` part 5: `NuMtlCreateDefault` (`0x542020`, was stubbed) exact.
      - It makes `numtl_defaultmtl3d` (`0x35e94a0`), `numtl_defaultmtl2d` (`0x35e94a8`)
        and a PC-only blended 2D material (`0x3601104`, `numtl_defaultmtl2dblend`, name
        ours).
      - It calls `NuMtlCreateEx(1, numtl_renderplane)` directly. Making `NuMtlCreate`
        `__inline` instead got it inlined into `NuMtlCreateVariants` too (100% → 86%).
      - The second block sets the 3D material's `K`/`L` again: a slip in the original.
- [x] `pc/numtl.c` part 6: the shader-description pair, 2/2 exact (names ours).
      - `NuMtlShaderDescInit` (`0x541680`): defaults, then texture flags, or the diffuse
        colour at the PS2's 128 = 1.0 scale.
      - `NuMtlShaderUpdate` (`0x541740`): rebuilds the PC shader under
        `PCFrameLock`/`Unlock`.
      - New stubs: `NuShaderMtlDescInit` (`0x544760`), `NuPCShaderRelease` (`0x58b980`),
        `NuPCShaderCreate` (`0x58ba70`).
      - Hook test: `NuMtlShaderDescInit` 299 calls.
- [x] `pc/numtl.c` part 7: the frame's render passes, 3/4 exact (names ours).
      - `NuMtlRender` (`0x542390`, from `NuRndrEndScene`; the PS2 builds a render list
        there with `NuMtlBuildRenderList`): sampler states for 8 stages, render planes
        0–15, then the PC's end-of-scene passes with fog off, and a reset of the lists
        and the 3000-entry pool count.
      - `NuMtlRenderItems` (`0x542320`): the items each material holds at offset 4 (the
        field the font code passes as its `RNDRSTREAM`), now `NURNDRITEM *rs`.
      - `NuMtlRenderSorted` (`0x541d00`) 95.5%: the sorted lists of a render plane, with
        the PC context passes and the alpha-fail second pass. The pass switch matched only
        as a merged value (`pass = ... : -1`, then `if (pass == 0)`/`== 1`).
      - `NuMtlRenderDebugText` (`0x541040`, static, register argument): a debug text queue
        for render plane 16 that nothing fills on PC; its print calls fold to
        `NuEmptyFolded`.
      - `NUMTL.context` is unsigned.
      - New stubs: `d3dGetRenderState` (`0x581030`), `d3dSetSamplerState` (`0x5812f0`),
        `NuRndrFogEnable` (`0x53aeb0`), `NuRndrItem` (`0x53c4b0`), `NuTexSetMtl`
        (`0x54bf70`), `NuMtlSetRenderStates` (`0x541a20`), plus six end-of-scene passes.
      - Hook test: reaches the save prompt (499 functions redirected).
- [x] `pc/numtl.c` part 8: queuing render items, 4/4 exact (names ours).
      - `NuMtlAddRndrItem` (`0x541900`, called by the PC renderer in `nurndr.c`): takes
        an entry from the 3000-entry pool (`0x35e94c0`, count `numtl_rlist_nfree`
        `0x616bc4`, a plain global: see `docs/matching.md`) into the render lists. It
        also keeps fxid `0x90` items in a 1000-entry fx list (`0x3601120`) when the PC
        flag `0x3513db0` is set, and has a debug capture list nothing turns on.
      - `NuMtlAddRndrItemEx` (`0x5419c0`): the same, after copying the material's bytes
        at `0x24`/`0x25` into the item.
      - `NuMtlAddFxItem` (`0x540f20`), `NuMtlSetCullOption` (`0x541670`, from
        `PlayLevel`).
      - `NURNDRITEM` gains the fields these touch; new stubs: `NuRndrFxItemsDisabled`
        (`0x558180`), `NuRndrItemDistance` (`0x59f230`, returns 0.0f).
      - Hook test: 503 functions redirected; reaches the save confirmation.
- [x] `pc/numtl.c` part 9: `NuMtlSetRenderStates` (`0x541a20`, 727 bytes, name ours)
      exact on the first build.
      - Blending from `attrib.alpha` as an if/else chain in the order 0, 1, 2, 3, 6, 5,
        4, 10, 13. Cases 2 and 4 are identical and share one block in the original.
      - Culling from `attrib.cull`; with `mtl_cull_option` on, it culls only while bit 3
        of `pc_render_flags` (`0x34b6cdc`) is set.
      - Z test from `attrib.zmode`, then three forced z states nothing turns on.
      - The alpha test values go to three globals nothing reads (`numtl_atst`, `_aref`,
        `_afail`). `attrib.afail` is the first bit pair of the second word.
      - New stubs: `NuRndrFogBlack`/`NuRndrFogRestore` (`0x53ae60`/`0x53ae80`).
      - Hook test: the title screen's additive glows draw correctly through it; reaches
        the save confirmation (504 functions redirected).
- [x] `pc/numtl.c` part 10: `NuMtlAnimate` (`0x5410b0`, 990 bytes) effective. The file is
      complete apart from the near misses `NuMtlRenderSorted` (95.5%), `NuMtlCreateEx`
      (97%), `NuMtlGetForcedVariant` (83%) and `NuMtlInit` (59%).
      - It scrolls or swings each material's UV offset: a shader description's four
        layers, now `layer_tid`/`layer_uv`/`anim.layer[]` in `NUSHADERMTLDESC`, or the
        PS2's `uanmmode`/`vanmmode`/`du`/`dv`/`su`/`sv` in `NUMTL` (bytes and floats at
        `0x7f`–`0x90`, results in `uoffset`/`voffset`).
      - Its sine and cosine are the `WindDirection` idiom at 65536 units a turn.
      - The only difference left is `&smlist[24]` naming the next global.
      - New stub `NuAnimPaused` (`0x548230`).
      - Hook test: 505 functions redirected; reaches the save confirmation.
- [x] `nudlist.c` leftovers, parked: the near misses `NuDisplayListUpdateSpecial` (79%),
      `NuDisplayListRndrSpecial` (79%), `DisplayListPrintItems` (63%) and
      `NuDisplayListDrawRenderScene` (69%) resisted another round. What was tried is in
      `docs/matching.md`, open questions. Come back with a new idea, not as a queue item.
      - Done: `DisplayListCreateSkinTransformPS` (`0x55b860`) 43% → exact by reading the
        index bytes as `((unsigned char *)skingeom)[mtxix + 8]` (`docs/matching.md`).
- [x] PC immediate-mode renderer part 1 (new `pc/nurndrq.c`; file and names ours; the
      object sits between `nutimebar.o` and `nuanimv3.o`): 9/9 exact.
      - Command adders: `NuRndrQueueMtx` (`0x550870`), `NuRndrQueueMtxIdentity`
        (`0x5508f0`), `NuRndrBegin2d` (`0x550950`), `NuRndrBegin3d` (`0x5509f0`).
      - Buffers: `NuRndrQueueCreateBuffers`/`ReleaseBuffers` (`0x550be0`/`0x550ca0`).
      - `NuRndrSetCoordMode` (`0x550d00`, `__inline`: `NuRndrQueueInit` has its mode-1
        case inlined), `NuRndrQueueReset` (`0x551290`, from `NuRndrBeginScene`),
      `NuRndrQueueInit` (`0x551330`, from `NuInitHardware`).
      - Layout:
        - two vertex streams (`nurndrq_vb[2]` at `0x616e60`): screen-space
          `NUVTX_TLTC1` and 3D `NUVTX_TLCTC1`, each with a pair of dynamic Direct3D
          buffers used on alternate frames;
        - a command arena reset each frame, with linked queues for 3D (head
          `0x348f7e8`) and screen space (head `0x348f858`);
        - full/skip flags at `0x348f868`–`0x348f86b`;
        - the coordinate mode stack at `0x348f7f8` with its scale and offset.
      - Matching: products are `stride * count`.
      - `0x550830` belongs to `nutimebar.c` (it clears the time bar slots).
      - New stub `d3dCreateVertexBuffer` (`0x580c90`); `NUVTX_TLCTC1` added.
      - Hook test: 515 functions redirected; the title and menus draw through it.
- [x] PC immediate-mode renderer part 2, drawing: 5/5 exact. The file is complete.
      - `NuRndrEnd2d` (`0x550ac0`): rectangle corner pairs to two triangles.
      - The queue walker `NuRndrQueueDrawList` (`0x550de0`): copies a stream into this
        frame's Direct3D buffer, then sets world matrices and draws each primitive
        (types from `nurndrq_d3dprim`, `0x616ea8`), drawing alpha-tested materials a
        second time for the failed pixels.
      - `NuRndrQueueDrawScreen`/`NuRndrQueueDraw` (`0x5510c0`/`0x5511d0`, were stubbed).
      - `NuCameraGetViewMtxPC` (`0x53d6a0`, `pc/nurndr.c`).
      - New stubs: `d3dSetStreamSource`, `d3dDrawPrimitive`, `d3dSetVertexShader`,
        `d3dSetPixelShader`, `d3dSetTexture`, `d3dSetTextureStageState`,
        `PCSetVertexDeclaration` (`0x57de30`); global `pc_render_inactive`
        (`0x34d7610`).
      - Hook test: 520 functions redirected; the title, its text and the menus all draw
        through it.
- [x] `nurndr2d.c` on PC part 1 (new `pc/nurndr2d.c`): 7/8 exact.
      - The vertex adders `NuRndrAddVtx2d`/`NuRndrAddVtx2dZ` (`0x542780`/`0x542840`):
        coordinate mode applied, room for a rectangle's expansion.
      - `NuRndrTriLines3d` (`0x542900`, name ours; DynoSDK debug drawing).
      - `NuRndrLine2di`, `NuRndrRect2di`, `NuRndrRectUV2di`, `NuRndrLineStrip2d` (was
        stubbed; the PC draws a white line list), all exact.
      - `NuRndrLineRect2di` (`0x542e90`) 97.8%: two float temporaries spill through
        another dead parameter slot than the original's (declaration orders don't move
        them).
      - The queue types move to `nurndr.h`, with the inline vertex helpers
        `NuRndrVtxCol2d`/`NuRndrVtxUV2d`/`NuRndrVtxCol3d`/`NuRndrEnd3d` (each tests the
        skip flag; the original inlines them everywhere).
      - `NURNDR_D3DCOLOUR` swaps the PS2's ABGR to ARGB as the sum `(r << 16) + b + g +
        a`, in that order.
      - `NUCOLOUR32` is `int` (PS2). New stub `NuRndrAddVtx3d` (`0x536d10`).
      - Hook test: 527 functions redirected; reaches the save confirmation.
- [x] `nurndr2d.c` part 2: 2D lists, and the 3D vertex adder; 2/4 exact.
      - `NuRndrGradRect2di` (`0x5430e0`, PS2 name): a four-colour triangle strip. Exact.
      - `NuRndrAddVtx3d` (`0x536d10`, name ours): exact. It's kept in `nuqfnt.c`, the
        object it sits at the start of.
      - `NuRndrLineStrip2di`/`NuRndrTriStrip2di` (`0x543530`/`0x543610`, PS2 names;
        the PC draws a line list and a triangle strip) are 62%. The original turns the
        point and UV indexing into pointers, recomputes the colour's byte each pass and
        keeps the count in the `cnt` slot; ours hoists the byte into a register.
        Pointer, index and down-counting forms all compiled the same.
- [x] The 3D lines, 2/2 exact (PS2 names): `NuRndrLine3d` (`0x5432f0`: two `NUVTX_TC1`
      with material and world matrix) and `NuRndr3dLine` (`0x543420`: a debug line in
      world space). New inline `NuRndrVtxUV3d`; `NUVTX_TC1` (PS2 layout) added.
- [x] The DynoSDK debug shapes (names ours).
      - `NuRndrWireBox` (`0x543a50`) exact: the min.z and max.z faces as a line strip,
        then the remaining edges as a line list.
      - `NuRndrSphereMtx` (`0x5436f0`) 94%: meridians as one strip, then each
        parallel as its own. The second loop reuses `sb`/`cb` for its latitude and
        sets `b = 0` before `NuRndrBegin3d`, which put `b` in memory as in the
        original. Three float slots (`i`'s counter, `sa`, `cb`) are still rotated;
        declaration order and loop direction don't move them.
      - The sphere's inlined vertex add is a `static __inline` copy in `nurndr2d.c`;
        `NuRndrAddVtx3d` itself is a plain function in `nuqfnt.c`.
- [x] `NuQFntPrintCharW` (`0x537bf0`, 1543 bytes, was stubbed) effective.
      - The glyph renderer. Screen-space rectangles, or two triangles per glyph at the
        font's matrix (mode bit 2). Mode bit 0 right-aligns digits in the width of '0'.
      - Written from the saga engine's version, mapped onto the PC queue.
      - New inline helpers `NuRndrPushCoordMode`/`NuRndrPopCoordMode` (stack of 16).
      - It needed `NuRndrAddVtx3d` as a plain function earlier in `nuqfnt.c`, so the
        x87 stack survives the calls (`docs/matching.md`).
      - The only difference left is `nurndr_coord_mode[sp - 1]` naming another global.
      - Hook test: 533 functions redirected; all the text on the title and menus draws
        through it.
- [x] `nuanim.c` part 1 (new file; PS2 `nu3d/nuanim.c`), 10/10 exact. The PC object
      starts at `0x546ee0`, earlier than the pairing said.
      - Functions: `buildBitCountTable` (`0x546ee0`), `NuAnimInit` (`0x546f60`, tail
        call to `NuAnimBuffInit`), `NuAnimData2FixPtrs` (`0x546f70`),
        `NuAnimDataCalcTime`/`NuAnimData2CalcTime` (`0x547080`/`0x547170`).
      - Also `NuPause`/`NuIsPaused` (`0x548220`/`0x548230`; the stub was
        `NuAnimPaused`), `NuAnimData2Fixup` (`0x548240`) and
        `NuAnimData2LoadBuffEx`/`LoadBuff` (`0x5482b0`/`0x548330`).
      - Versions are multi-character constants (`'ANI3'`–`'ANI5'`). In 'ANI4'/'ANI5'
        data the first word of `NUANIMDATA2` is the version and `pad` the frame count.
      - New stubs: `NuAnimBuffInit` (`0x552ef0`) and `ANI_FixUpAddrs` (`0x552660`), both
        in the `nuanimv3`/`Nuanimbuffer` gap.
      - Hook test: 550 functions redirected.
- [x] `nuanim.c` part 2: the curve evaluators, 4 exact and 1 at 95.8%.
      - `NuAnimCurveCalcVal2` (`0x5472c0`): mask bit count, then a Hermite between
        `NUANIMKEY`s or a held/snapped step.
      - `NuAnimCurve2CalcValEx` (`0x5473e0`, was stubbed): boolean, big, intermediate,
        time-scaled and small, and integer keys. The PS2 key types are now in
        `nuanim.h`.
      - `NuAnimCurve2SetApplyToJoint` (`0x547de0`) and `NuAnimCurveSetApplyToMatrix`
        (`0x547e20`, rotation/scale/translation, then mirrored in z).
      - `NuAnimCurve2SetApplyToMatrix` (`0x548010`) is at 95.8%: our build pops the
        arguments before storing the result (`docs/matching.md` open questions).
      - Hook test: 554 functions redirected.
- [x] `nuanim.c` part 3: `NuAnimCurve2SetApplyToJointTransLoc` (`0x547840`, 1430
      bytes, was stubbed) at 99.1%.
      - Rotation with the procedural offset's limits, the joint orientation, scale,
        inverse parent scale, translation and the locator offset.
      - `NUJOINTDATA` and `NUJOINTANIM` (PS2 layouts) are in `nuanim.h`.
      - Two source-shape fixes (`docs/matching.md`):
        - a block-scoped `inv_scale` gave the original's 0x30 frame (64% → 72%);
        - `?:` for the scale curves fixed their stores and the register allocation of
          the whole function (99%).
      - The rest is the "pop before store" open question at four call sites.
      - That finishes the `nuanim.o` functions the PC keeps: 14 exact and 2 at 95–99%.
- [x] `nuanimv3.c` part 1 (new file; PS2 `nu3d/nuanimv3.c`, the 'ANI3' animation player),
      4/4 exact.
      - `NuAnimNumNodes` (`0x551480`) and `NuAnimEndFrameOld` (`0x5514a0`; the PS2's
        identical `NuAnimEndFrame` is folded into it).
      - `CalcValue1648` (`0x5514d0`, 12-bit blends in 16-bit keys) and
        `ANI_FixUpAddrs` (`0x552660`, was stubbed).
      - The ANI3 types (`ANI3_ANIMHEADER`, `ANI3_SCALEMIN`) are in `nuanimv3.h`.
      - `nuanimv3.o` on the PC runs `0x551480–0x5526f5`. `Nuanimbuffer.o` starts at
        `0x552700`.
- [x] `nuanimv3.c` part 2: `ANI_Ani3ExtractAllNodeCurves` (`0x5516d0`, 984 bytes) at 61%.
      - It clamps and maps the frame and skips earlier nodes' keys. Then it decodes
        each curve: type 6 is an 8-bit value with 6-bit blends, 7 goes through
        `CalcValue1648`, 8 indexes the short array, and 16 and up are constants.
      - New globals: `ForcePlayEndFrame` (`0x348f888`) and `KeyStructSizes`
        (`0x5e02cc`).
      - Everything but register allocation matches (`docs/matching.md` open
        questions). The `static __inline` helper idea is untried.
- [ ] `nuanimv3.c` part 3: the two players at `0x551ab0` (1732 bytes) and `0x552180`
      (1238).
      - By PS2 order they are `ANI_SimpleAni3PlayerV4Joint` and the blended variant.
      - `Nuanimbuffer`'s `0x552940` calls them with (data, frame - 1, buffer, count,
        first).
- [x] `nuanimbuffer.c` part 1 (new file; PS2 `nu3d/Nuanimbuffer.c`), 7/7 exact.
      - Taken before `nuanimv3.c` part 3: the players share the type-6 decoder whose
        register allocation stalled `ANI_Ani3ExtractAllNodeCurves`.
      - `NuAnimBuffProceduralAnimation` (`0x552700`) and `findrange` (`0x5528f0`).
      - `NuAnimBuffAccumulate_3` (`0x552940`; the PC adds a `trans1` output).
      - `NuAnimBuffEvaluateCallback` (`0x5529f0`) and `NuAnimBuffInit` (`0x552ef0`,
        with `NuAnimBuffCreate` inlined).
      - `NuAnimCurveExtractAllNodeCurves_3` (`0x552f40`) and
        `NuAnimCurve2SetApplyToMatrix_3` (`0x552f80`).
      - Globals: `globalbuffer` (`0x3492890`) and the evaluate callback, data and
        joint (`0x3492894–9c`).
      - New headers: `nuanimbuffer.h` (`NUANIMBUFF`, `NUJOINT`) and `nuhgobj.h`
        (`NUHGOBJ`, PS2 layout; undecompiled pointer types are `void *`). The two
        players are stubbed in `nu3d_stubs.c`.
- [x] `nuanimbuffer.c` part 2: `NuAnimBuffEvaluate_3` (`0x553070`, 1448 bytes) at 32%.
      - It builds each joint's world matrix from the buffer, calls the root callback
        and the per-joint evaluate callback, and fills the joints beyond the
        animation with identity.
      - The function static `scale_array` is at `0x3491090`.
      - The original has an 8-aligned frame (`push ebp; mov ebp, esp; and esp, -8`)
        that ours doesn't get, so every stack offset differs (`docs/matching.md` open
        questions).
      - It calls `NuMtxCopy` (`0x414140`). We use a struct copy instead, because a
        second user of that header static broke reccmp's mapping of
        `NuCameraSetEx`'s call.
- [x] `nuanimbuffer.c` part 3a: `NuAnimData2CalcMatrix` (`0x553620`, exact): 'ANI4'/'ANI5'
      data through `NuAnimCurve2SetApplyToMatrix_3`, version 1 data through the node's
      curve set (`NuAnimDataCalcTime`, `NuAnimCurveSetApplyToMatrix`). Called by
      `NuGScnUpdate`. Hook test: 613 functions redirected.
- [x] `nuanimbuffer.c` part 3b: `NuAnimBuffEvaluateX_3` (`0x552a10`, 72.9%). As
      `Evaluate_3`, but joints listed in `xid` take an extra matrix from `xmtx`, every
      joint is translated (around its locator offset when `jointdata->flags & 8`), and
      the root callback gets `lptrans1`/`lptrans2` and the blend (the callback type's last
      parameter is now `float blend`).
      - Matched: `anim_buff = anim_buff2 == NULL ? globalbuffer : anim_buff2`, the
        `joint_ixs` byte compared in place (no index local), `Evaluate_3`'s setup
        order. The permuter added a declaration swap (69.5% → 72.9%).
      - What's left is register and stack-slot allocation (`ajoint` in `esi` and
        spilled in the original).
- [x] `pc/nutex.c` part 1 (new file), 7 exact and 3 effective.
      - `NuTexDestroy` (`0x54b9c0`), `NuTexReleaseD3D` (`0x54ba50`, name ours: destroy
        without uncounting), `NuTexUnRef` (`0x54bad0`).
      - `NuTexWidth`/`NuTexHeight` (`0x54baf0`/`0x54bb10`).
      - `NuTexReserveEx`/`NuTexUnReserveEx` (`0x54bc70`/`0x54bcc0`).
      - Effective: `NuTexGetSysTex`, `NuTexGetD3DTexture` and `NuTexSetStageTexture`
        (`0x54b9b0`/`0x54bb30`/`0x54bb40`, names ours). Their displacements fall
        before `tinfo` (`docs/matching.md`).
      - `nutex.h` now has `NUTEX`, `NUTEXTYPE` and the PC slot `NUSYSTEX` (0x3c bytes,
        3000 at `0x35bd260`).
      - Globals: `gs_botfree` (`0x35bd248`), the reserve stack and pointer
        (`0x348d110`/`0x348d54c`) and `nutex_alloc_cnt` (`0x348d534`).
      - New stub `d3dRelease` (`0x581870`, name ours). Nothing so far needed
        Direct3D headers.
      - Hook test: 575 functions redirected.
- [x] `pc/nutex.c` part 2: 3 exact, 2 effective and 2 near-matches (names ours unless
      PS2).
      - Exact: `NuTexReleaseForReset` (`0x54bd30`), `NuTexClose` (`0x54bd70`, by the
        PS2's role) and `NuTexLoadDefaults` (`0x54bf10`, the ref/cube/phong `.dds`
        files).
      - Effective: `NuTexLoadCubeDDS`/`NuTexLoadDDS` (`0x54bb70`/`0x54bbf0`; `/GS` from
        a folded `char ext[8]`).
      - `NuTexTypeFlag` (`0x54bce0`, 93%) and `NuTexCreateFromDDS` (`0x54be20`, 99%)
        differ only in how a jump-table relocation and an end-of-table pointer get
        named, which offsetmatch doesn't cover.
      - New globals: the default textures, `initialised`, `tpid`, the highest slot,
        the path buffer and two close-time values.
      - Stubs `PCGetTextureDesc` (`0x57ba10`, returns a `D3DSURFACE_DESC`) and the
        D3DX loaders `0x581630`/`0x5817a0`.
      - Hook test: 580 functions redirected.
- [x] `pc/nutex.c` part 3: `NuTexSetMtl` (`0x54bf70`, was stubbed) exact, `NuTexCreate`
      (`0x54b8b0`, was stubbed; now `NuTexCreateNative`) at 98.8%.
      - `NuTexSetMtl` sets the stage-0 Direct3D states for a material: texture or
        animated texture, colour/alpha ops, alpha mode 13's texture factor, U/V
        address. Its V test reuses `utc`, a bug kept from the original.
      - `NuTexCreate` differs only in the end-of-table pointer naming, as
        `NuTexCreateFromDDS` does.
      - `NUMTL` gains `anim_textures` (`0x70`). New stub
        `d3dCreateTextureFromMemory` (`0x581720`).
      - Hook test: 581 functions redirected.
- [x] Tooling: `tools/offsetmatch.py` now accepts offsets past a global's end and a
      function's own jump/data tables. It also tries every 4-byte window around the
      changed bytes.
      - `NuTexCreate`, `NuTexCreateFromDDS` and `NuTexTypeFlag` are now effective
        (16 → 19 functions; 39 effective in all) and hooked.
      - Hook test: 584 functions redirected.

- [x] `pc/nugscn.c` part 1. The range planned as "`pc/nutex.c` part 4" (`0x548520`–
      `0x54b6b0`) is the PC scene loader, not nutex. Seven functions, all exact:
      `NuGSceneProcessCrossFade`, `NuGScnSetPCParams` (`0x5487e0`, PC only, sets
      three never-read globals), `NuGScnReleasePC` (`0x548800`, releases the scene's
      Direct3D objects), `NuGScnRemove`, `NuGScnBufferAllocAligned`, `NuGScnLoad`
      and `NuGScnRead` (`0x54b3f0`: loads the `.nup` file if it starts with `NU20`).
      - `NUGSCN` gains the cross-fade fields (`0x10` past the PS2's), `texanims`
        (`0x90`), the binary blocks (`0x1b8`) and the PC object arrays (`0x1c4`–`0x1dc`).
      - New stubs: `NuGScnLoadFix` (`0x54ae90`), `NuTexAnimRemoveList` (`0x54f3b0`),
        `NuGobjDestroy` (`0x5586d0`).
      - Hook test: 591 functions redirected.
- [x] `pc/nugscn.c` part 2: the block reader `NuGScnLoadFix` (`0x54ae90`) is written
      (87.5%) as a switch over the blocks' four-character ids (`OBJ0`, `TST0`, `MS00`,
      `DISP`, `PORT`, ...), with the readers paired to PS2 names. Exact: the small
      readers `ReadBinaryNames` (`0x54a0f0`), `ReadBinaryBlock` (`0x54a190`),
      `ReadInstanceSet` (`0x54a1c0`), `ReadBounds` (`0x54a970`), and the PC fixups
      `FixGeomBuffers` (`0x54ad90`) and `FixGeomCallBuffers` (`0x549b30`); these turn
      vertex and index buffer ids into the scene's Direct3D buffers.
      - `FixDisplayListBuffers` (`0x549b90`) is at 74%: its one-case switch compiles to
        `cmp al, 0x82` where the original has `movzx eax, al; sub eax, 0x82` (see
        docs/matching.md).
      - `NuGScnLoadFix` was left with the inlined allocator's store order and the
        `ReadPrelightSet` placeholder; both fixed in part 3.
      - `NUGEOM` gains the PC buffer fields, `NUGSCN` the name table and the tree
        and terrain blocks (`0x21c` bytes in all), `NUMTL` two floats at `0x68`.
      - Hook test: 597 functions redirected.
- [x] `pc/nugscn.c` part 3: `NuGScnLoadFix` exact (the allocator reshaped, see
      docs/matching.md), with `ReadMaterialSet` (`0x549fc0`), `ReadAnimationLibraryANI3`
      (`0x54a5c0`), `ReadPrelightSet` (`0x54a9d0`, file in `esi`) and `ReadSpecialSet`
      (`0x54ab10`, rewrites the specials in place). `NUGSCN` gains the prelight info
      (`0x11c`) and the instance animation data (`0x4c`/`0x52`).
      - With `NuGScnLoadFix` hooked, the placeholder readers are bound to the exe's.
      - Hook test: 602 functions redirected.
- [x] `pc/nugscn.c` part 4: four more readers. `ReadPortalSet` (`0x54a7f0`) exact (it
      seeks past the portals as 24-byte records though a `NUPORTAL` is 0x20; kept);
      `ReadAnimationLibrary` (`0x54a650`) an effective match (one store scheduled
      later in the original), with a `FIXUP` macro for the file's self-relative
      pointers. `ReadTexAnimSet`/`ReadTexAnimSet2` (`0x54a230`/`0x54a400`) at 86%:
      the static loop counter `i` sits in `ecx` in the original, `esi` in ours, and
      the two name fixups are scheduled apart (statement orders, `tex` forms and the
      permuter didn't move it).
      - New `nu3d/nutexanim.h` (`NUTEXANIM`), stubs `NuTexAnimProgFind`,
        `NuTexAnimEnvCreate` and `NuTexAnimAddList`.
      - Hook test: 604 functions redirected.
- [x] `pc/nugscn.c` part 5: `ReadSplineSet` (`0x54abc0`, 67.5%) and
      `ReadVertexBuffers` (`0x5497c0`, 81%).
      - `ReadSplineSet` reads the points into space taken from the top of the buffer
        (a second inline allocator, `NuGScnBufferAllocTmp`, name ours) and inlines
        `FindSplinePtSize`, which looks names up with `strstr` (`0x5b5820`, now in
        `library.h`; the call had looked like `strcmp`). What's left is an `ebx`/`edi`
        swap between the file and the read pointer throughout; declaration orders,
        pointer steps, loop shapes and the permuter didn't move it.
      - `ReadVertexBuffers` (PC only) reads a 0x24-byte header, then creates, locks,
        fills and unlocks each Direct3D vertex and index buffer. Its stack slots come
        out in another order; declaration and statement orders don't change it. New
        stub `d3dCreateIndexBuffer` (`0x580ba0`).
- [x] `pc/nugscn.c` part 6: `ReadTextureSet` (`0x548e30`), `FixDisplayScene`
      (`0x549bd0`) and its helper `FixDisplayGeomCall` (`0x549a20`), all exact.
      - `ReadTextureSet` (PC only) creates each texture from the DDS files in the
        block (`d3dCreateTextureFromMemory`/`d3dCreateCubeTextureFromMemory`, stubs;
        the first's signature fixed to `(data, size, tex)`, with `NuTexCreate`'s
        names to match). The texture pointers are written over the descriptors; a
        cube texture takes six slots. Indexing `desc[i]` (not a walking pointer)
        matched: MSVC strength-reduces the loop but recomputes `desc + i` for the
        peeled last texture.
      - `FixDisplayScene` turns the display scene's offsets into pointers and walks
        its list (materials, geometry calls, face-on geometry). The item pointer's
        fixup needed a local (`next = tag->next; if (next) next += tag; tag->next =
        next;`, 98.7% → 100%).
      - `NUGSCN`'s PC texture fields are `ntextures`/`textures`; `NUGEOM` gains
        `mtl_id` and `pcflags`; new `NUFACEONGEOM`, `NUGEOMDLSET`.
      - Hook test: 607 functions redirected.
- [x] `pc/nugscn.c` part 7a: `ReEvalLevelOfDetail` (`0x548990`, static, gobj in `eax`)
      at 85.9%. It sets the first level of detail's centre and the radii from its box
      (the largest squared distance over the eight corners, from the origin and from
      the centre), then copies them down the `next_gobj` chain and accumulates the
      switch distances (`exdata.lod`, now a union as on PS2).
      - What worked: a square helper with a `result` local (the PS2 info lists two
        `result` locals), a `MAX` macro rather than an inline (the inline compiled
        the first comparison differently), and the squares in block-scoped locals per
        half (78.8% → 85.9%). What's left is which stack temporaries the squares and
        partial sums get.
      - The `ReadObjSet` placeholder calls it so it is emitted.
- [x] `pc/nugscn.c` part 7b: `ReadObjSet` (`0x549090`) at 86%. Every function of the
      PC scene loader is now written (no placeholders left in `pc/nugscn.c`).
      - It reads each gobj's geometry (0x98-byte PC `NUGEOM`s with primitive lists and
        the self-relative `vbset`) or face-on geometry, its box, and computes its
        bounds with the same code as `ReEvalLevelOfDetail`, now one `__forceinline`
        helper (`GScnCalcBounds`; `/Ob1` won't inline it as `__inline`). Then it
        chains gobjs flagged as levels of detail, grows the first one's box to cover
        the rest and calls `ReEvalLevelOfDetail`.
      - What's left is stack-slot assignment (the original shares slots between
        variables of different scopes; block-scoping the per-case locals changed
        nothing) and the bounds temporaries.
      - The PC `NUGOBJ` is 0x70 bytes (`unknown_6c`), `NUGEOMPRIM` 0x50,
        `NUFACEONGEOM` 0x1c.
- [x] `pc/nutex.c` part 4: `NuTexRead` (`0x54c2a0`, exact: `NuStrFixExt` to `.dds`,
      then `NuTexCreateFromDDS`), `NuTexRecreateRenderTargets` (`0x54b6b0`, name ours,
      exact: recreates and clears the render targets `NuTexReleaseForReset` released)
      and `NuTexCreateEx` (`0x54b760`, now `NuTexCreate`; 93%: the argument registers
      of one `PCCreateTexture` call differ).
      - The PC `NUTEX` reads an int at 0x0c (`mmcnt`) and has two shorts at 0x18 (the
        `NUSYSTEX` field there moved into it). New stubs: `PCGetSurfaceLevel`
        (`0x57b9d0`), `PCCreateTexture` (`0x57bda0`), `d3dSetRenderTarget`
        (`0x581270`), `d3dClear` (`0x580b50`).
      - Hook test: 609 functions redirected.
- [x] `NuGScnRndr3` (`0x54b4e0`, exact; the PS2's is a wrapper of `NuGScnRndr`):
      draws the scene's instances last to first, setting the camera's `cfarclip` from
      each draw distance (`* 0.0625`, capped at the camera's own when
      `nugscn_unknown_96ce28`), swaying by the wind, receiving shadows if flagged.
      - Three fixes: the shadow-receiver placeholder (`NuGScnShadowReceivers`,
        `0x5483f0`) had to move to `nu3d_stubs.c` (an empty function in the same file
        is optimized out of its callers); the clip test written as `clipdist <
        origclipdist || !flag` (`test ah, 5; jnp`, not `test ah, 1`); `n = i->objid`
        before clearing `onscreen`.
      - New stub `NuRndrShadowsEnabled` (`0x558140`), nurndr globals at `0x3513d58`,
        `0x3513d5c`, `0x3513d60`.
      - Hook test: 610 functions redirected.
- [x] `pc/nugscn.c` start (the file begins at `0x548350`, right after nuanim's
      `NuAnimData2LoadBuff`): `GScnGobjInView` (`0x548350`, name ours: the camera clip
      test of a gobj, at its origin offset if it has lower levels of detail) and
      `NuGScnShadowReceivers` (`0x5483f0`: sets `receives_shadows` on the visible
      instances the shadow light's camera sees), both exact on the first try.
      - New stub `NuRndrGetShadowCamera` (`0x558240`).
      - Hook test: 612 functions redirected.
- [x] `NuGScnUpdate` (`0x5485a0`, 89.8%): steps each visible instance animation (waiting
      for `tfirst`, repeating with `NuFloor`, clamping, playing backwards), re-evaluates
      its matrix when the time changed (`NuAnimData2CalcMatrix`, `0x553620`, new stub)
      and offsets it by the instance's position, then runs the cross-fade. What's left
      is how the stepped time is stored (`fst`/`fstp` in the original, an integer copy in
      ours) and which slot `NuFloor`'s argument goes through; reusing `dtime` for it
      fixed that but swapped two locals' slots (78%).
      - `pc/nugscn.c` is now complete: every function from `0x548350` to `0x54b6b0`
        has a marker: 34 functions, 25 exact, `ReadAnimationLibrary` effective, 8
        partial.
- [x] `nu3d/nutexanim.c` part 1 (new file; PS2 `nu3d/nutexanm.c`): the texture animation
      script assembler's 21 command callbacks (`pftaScriptMask` … `pftaXRef`, from the
      `nutexanimcomtab` table at `0x616cb0`, `0x54e0c0`–`0x54e842`) and three helpers
      that are inline on PS2 (`GetCondition` `0x54df30`, file in `esi`; `GetLabel`
      `0x54dfc0` and `GetXDefLabel` `0x54e040`, name in `ebx`). All 24 exact.
      - `NUTEXANIMPROG` (PS2 layout) in `nutexanim.h`; the parser globals (`parprog`,
        `labtab`, `xdeflabtab`, `nta_labels`).
      - `wait`/`rate` convert frames with `(float)((float)n / 60.0f) * 4096.0f`: without
        the outer cast MSVC folds the two constants into one.
      - Hook test: 637 functions redirected.
- [x] `nu3d/nutexanim.c` part 2: renamed to `nu3d/nutexanm.c` so `__FILE__` matches the
      original's `.\nutexanm.c`. Program list and environment: `NuTexAnimProgSysInit`
      (`0x54dc80`), `ProgFind` (`0x54dcd0`), `ProgInit` (`0x54dd00`), `ProgAssembleEnd`
      (`0x54dd70`), `EnvCreate` (`0x54de30`), `NuTexAnimXRef` (`0x54ecd0`, name ours),
      `SetSignals` (`0x54f330`), `AddList`/`RemoveList` (`0x54f360`/`0x54f3b0`),
      `SetMask` (`0x54f410`), `Process` (`0x54f420`). All 11 exact.
      - `NUTEXANIMENV` (PS2 layout, `0xec` bytes) and `NUTEXANIMLIST` in `nutexanim.h`;
        the list, signal and mask globals.
      - `NuTexAnimEnvProc` (`0x54ed70`) is now a stub in `nu3d_stubs.c`.
      - Hook test: 648 functions redirected.
- [x] `nu3d/nutexanm.c` part 3: the script interpreter. `NuTexAnimEnvProc` (`0x54ed70`,
      89.2%) and its condition test `CheckCondition` (`0x54ded0`, exact; inline on PS2,
      name ours, operands in `edx`/`ecx`/`eax`). Saga's `NuTexAnimEnvProc` gave the shape;
      the PS2 prototype gave the `done` loop and the final `pause_cnt` clamp.
      - Left in `EnvProc`: the four texture opcodes share one random-pause tail. The
        original keeps case 0's copy and the others jump to it; ours keeps case 3's.
        Case order, `goto`, and where `done = 1` goes don't move it. Case 3 also swaps
        `ebx`/`ebp` (pc copy vs range). The permuter (315 variants) found nothing.
      - `XRef` now uses the PS2 names of its inlined copy (`lid`, `ignore`, `rv`, `e`).
      - Hook test: 649 functions redirected.
- [x] `nu3d/nutexanm.c` part 4: `NuTexAnimProgParseFile` (`0x54e850`) and
      `NuTexAnimProgReadCFG` (`0x54e980`), both exact. `ReadScript` is inline in `ReadCFG`
      on PC and has no copy of its own. The `nutexanim_comtab` keep-alive is gone, and
      `nutexanim_usepakfile` (`0x616d60`, 1) and `nutexanim_onlyusepakfile` (`0x616d64`,
      unused on PC) are placed.
      - `nu3d/nutexanm.c` is complete: 39 functions, 38 exact, `EnvProc` 89.2%.
      - Hook test: 651 functions redirected (`ReadCFG` runs from `LoadStartFn`).
- [x] The two functions next to `nutexanm.o`. `0x54dbb0` is PC `NuLightInit` (from
      `NuInitHardware`): the PC slot of `nu3d/ps2/nulight.o` runs from `0x54c450` to
      `0x54dc75`. `0x54f480` (787 bytes) is PC-only debris support: only `DebrisDraw`
      calls it. It transforms the vectors at `0x616d70` by `global_camera`'s matrix and
      shares globals with `0x5335c0` (next to `debris_ps.o`). File still unknown; left
      for "Name the PC-only files".
- [x] `nu3d/pc/nulight.c` part 1 (new file, `nulight.h`): the small functions, all six
      exact. `NuWaterReset` (`0x54c450`, was a stub), `NuWaterReleaseForReset`
      (`0x54c470`, releases the water's screen copy in the device-reset sequence) and
      `NuWaterTimeScale` (`0x54c490`, half speed to `NuWaterSpeed`, which is now a stub
      at `0x58baf0`), all three names ours. Then `NuLightFogG` (`0x54c4b0`, 7 arguments
      on PC: fog mode and `NuRndrFogSet`), `NuLightMatInit` (`0x54c4e0`: only the two add
      materials of the PS2's) and `NuLightInit` (`0x54dbb0`: a free list of eight
      0x9c-byte light slots; the PS2 has no list).
      - Hook test: 657 functions redirected.
- [x] `nu3d/pc/nulight.c` part 2: `NuLgtLaserDraw` (`0x54d150`, 91.2%; PC `NuRndrFx` at
      `0x53b020` calls it, then `NuLgtArcLaserDraw`, then `0x53af90`). Written from the
      asm with saga-pc's `nulgtlaser.c` (GPL-3.0, a later engine) as the guide and the PS2
      local list for names. Globals placed: `NuLgtSeed` (12345), `NuLgtLaserData[64]`,
      `NuLgtLaserCnt`/`OldCnt`, `NuLgtArcMtl[4]`. New stubs: `NuScratchAlloc32`
      (`0x5807f0`), `NuScratchRelease` (`0x580890`).
      - Left: three stack slots (`a`, `step`, `lp`) and `n`/`aspect` are packed
        differently; the segment length's three squares come out in another order; and
        `&pnts[6]` takes `ebp` where the original keeps 1.0f there.
- [x] `nu3d/pc/nulight.c` part 3: `NuLgtArcLaserDraw` (`0x54c6c0`, 92.2%). It is one
      `NuRndrBegin2d` batch with `NuLgtArcMtl[0]` (the PS2 batches per material), each
      segment bent by `NU_SIN_LUT` along `lasdir` and clipped against a 640x480 screen
      with a 50-pixel margin. Places `NuLgtArcLaserData[16]` and `NuLgtArcLaserFrame`.
      New stubs: `NuRndrBeginSceneEx` (`0x53acd0`) and `NuRndrEndSceneEx` (`0x53d2b0`, a
      thunk), names as saga-pc's.
      - Left: x87 scheduling in the sine branch (`nlp * pnts[7]` hoisted above the
        table load), a few register and stack-slot choices, and loop-head alignment
        padding that depends on code size.
      - `nu3d/pc/nulight.c` is complete: 8 functions, 6 exact, the two laser draws 91–92%.
- [ ] `pc/nugscn.c` near-misses: `ReadSplineSet` 72.7%, `FixDisplayListBuffers` 74%,
      `ReadVertexBuffers` 81%, `ReEvalLevelOfDetail` 85.9%, `ReadObjSet` 86%,
      `ReadTexAnimSet`/`2` 86%. Shared theme: register and stack-slot choice.
      - 2026-10-16 pass: `ReadSplineSet` 67.5% → 72.7% by copying the points field by
        field, which put `ptr` in `edi` as in the original. The original still keeps
        `m` on the stack (its struct copy goes through two temporary pointer
        registers), and its `FindSplinePtSize` loop reloads `cfg->name`; `while`,
        `&&`-for and index forms don't reproduce either.
      - `FixDisplayListBuffers`: the original zero-extends the type and tests it with
        `sub eax, 0x82; jne`; ours compares the byte. `(int)`/`(unsigned)` casts, an int
        local, `default:` and extra empty cases change nothing (`type - 0x82` is worse).
      - `ReadTexAnimSet`: the original reuses `fh`'s `esi` for `tex` and keeps the
        static `i` in `ecx`; ours gives `i` `esi`. Pointer, `+ i` and relocation
        spellings and 371 permuter variants change nothing.
### gamelib

- [x] `gamelib/gcutscn.c` part 1 (new file, `gcutscn.h`; PS2 layouts for `NUGCUTSCENE`
      and `instNUGCUTSCENE`, whose bitfields the PC uses bit for bit): the instance
      accessors at `0x55d6e0`–`0x55d9de`. `NuGCutSceneSysPostBackgroundLoad`,
      `instNuGCutSceneIsFinished`/`TimeLeft`/`TotalTime`, `instCutSceneTimeElapsed`,
      `Pause`, `Enable`, `Disable`, `WaitAtEnd`, plus two helpers that are inline on
      PS2 (names as saga's): `instNuGCutSceneEndButNotSystems` and the static
      `instNuGCutSceneClipTest` (instance in `esi`). All 11 exact.
      - saga's `legoapi/cutscenes/cutscene.cpp` and `gcutscn.cpp` (a later engine) are
        the reference.
      - Globals placed: `background_cutscene_instances`, `active_cutscene_instances`,
        `set_cutscenecammtx`, `CutSceneCameraCTRL`. New `gamelib_stubs.c` holds game
        code the file calls: `SlowButSafeDiv` (`0x4b44b0`).
      - Hook test: 668 functions redirected.
- [x] `gamelib/gcutscn.c` part 2: the small functions in `0x55d9e0`–`0x55e4df`, all 7
      exact. `NuGCutSetCutAudioStream` (`NuGCutAudioStream` at `0x617140`, initially -1),
      the statics `instNuGCutSceneCalculateCentre` (instance in `eax`, matrix in `ebx`),
      `instNuCGutCamSysCreate`, `instNuGCutCamSysStart` and `NuGCutLocatorSysFixPtrs`,
      `FindLocatorFn` (`0x55e460`, static, name ours, over `locatorfns` at `0x34b6d6c`)
      and `FindMtlInHGObj`. Camera and locator system types are added to `gcutscn.h`.
      - Hook test: 675 functions redirected.
- [x] `gamelib/gcutscn.c` part 3: the locator functions. `NuGCutLocatorCalcMtx_3`
      (`0x55dfc0`) and `NuGCutLocatorIsVisble_3` (`0x55e2b0`) are exact;
      `NuGCutLocatorIsVisble` (`0x55e350`) is effective; `NuGCutLocatorCalcMtx`
      (`0x55e0c0`) is 97.2%: the original stores each curve result before popping the
      call's arguments, and ours pops first. Places `CurveFilterSFX`/`CurveFilterLOCATOR`
      (`0x617144`/`0x617148`).
      - Hook test: 678 functions redirected.
- [x] `gamelib/gcutscn.c` part 4: the two stream-buffer copies, with the rigid,
      character and trigger system types in `gcutscn.h`. `copyAnims` (`0x55dc40`, static
      on PS2 but called with stack arguments here) is exact. `NewCopyAnims` (`0x55d9e0`,
      name as saga's) is effective: in the character loop the original writes the
      address as `[chars + offset]` and ours as `[offset + chars]`. Loop counters,
      `(chars + i)->` and load order don't change it, and neither did 315 permuter
      variants.
      - Hook test: 680 functions redirected.
- [x] `gamelib/gcutscn.c` part 5: the locator system, `0x55e4e0`–`0x55e95f`, all 6
      exact. `FindTexAnimFromMtl`, `instGetLookAtLocatorInfo` and the statics
      `NuCGutLocatorSysCreateInst` (`buff` in `edx`; the PS2's unused `icutscene` is
      gone), `instNuGCutLocatorSysReset` (instance in `ebx`), `NuGCutLocatorSysFixUp` and
      `instNuGCutLocatorSysEnd` (`locatorsys` in `esi`; `current_frame` is gone).
      - Types from the PS2: `instNUGCUTLOCATOR(SYS)`, `instNUGCUTLOOKAT`,
        `instNUGCUTSFX`, `NUGCUTCHAR_EXTRA` and the locator flag enums.
      - Globals placed: `NuCutSceneGetHGObj` (`0x34b6d34`) and `NuCutSceneSFXFixUp`
        (`0x34b6d60`). The PC keeps the PS2's order for the callback pointers, so the
        others sit at `0x34b6d38`–`0x34b6d68`. New stubs for game code:
        `LookupDebrisEffectPageOnly` (`0x4e7cc0`) and `DebFreeInstantly` (`0x4ea0a0`).
      - Hook test: 686 functions redirected.
- [x] `gamelib/gcutscn.c` part 6: joint and rigid helpers in `0x55e960`–`0x55f01f`, all 4
      exact. `EvaluateJointOrientationMtx`, the statics `NuGCutRigidSysFixUp` (cutscene in
      `eax`) and `instNuCGutRigidSysCreate` (cutscene in `eax`, `buff` in `ecx`), and
      `NuGCutRigidCalcMtx_3`. The PC handle `NUHSPECIAL` keeps a scene special or a
      display-list special object, and the PS2 has only the first. Adds
      `instNUGCUTRIGID(SYS)` and the rigid flag enums.
      - Hook test: 690 functions redirected.
- [x] `gamelib/gcutscn.c` part 7: `instNuGCutDebrisLocatorUpdate` (`0x55ea30`, static:
      `locatorsys` in `ecx`, `locator` in `eax`, `ilocator` in `ebx`), exact. Names from the
      PS2 calls:
      - Game debris stubs (`gamelib/debris.c`): `AddFiniteShotDebrisEffect` (`0x4ebce0`),
        `AddDebrisEffect` (`0x4ea3f0`), `DebrisPopulateInstance` (`0x4ea7d0`),
        `AddVariableShotDebrisEffectTimed3` (`0x4e6800`), `DebrisEmitterPos`,
        `DebrisPosOrientationMtx`, `DebrisOrientationMtx` and `DebrisEmitterOrientationMtx`
        (`0x4e5570`/`0x4e55d0`/`0x4e5660`/`0x4e56c0`).
      - The debug stub `NuRndrAxisArrowsMtx` (`0x543f50`).
      - Globals: `debtab` (`0x6c6fc0`), `timeincrement` (`0x608c78`), `glyntestha`/
        `processdeb` (`0x34b6d78`/`0x34b6d7c`) and `nuvec_zero` (`0x34c60e0`, in `nuvec.c`).
      - Hook test: 691 functions redirected.
- [x] `gamelib/gcutscn.c` part 8: the rigid and character systems in
      `0x55f020`–`0x55f78f`. Exact (8):
      - `instNuGCutRigidSysReset` and `instNuGCutRigidSysStart` (`irigidsys` in `ebx`,
        `rigidsys` in `edi`).
      - `NuGCutCharSysFixPtrs` and `instNuCGutCharSysCreate` (cutscene in `eax`).
      - `instNuCGutCharSysDestroy`, `instNuGCutCharSysRender` and `instNuGCutCharSysStop`
        (instance in `eax`/`ebx`/`eax`). `Stop` drops the PS2's unused `current_frame`.
      - `instNuGCutCharSysEnd`.

      `NuGCutRigidCalcMtx` (`0x55f020`) is 96.7%, with the same store order after the call
      as `NuGCutLocatorCalcMtx`. Adds `instNUGCUTCHAR(SYS)` and the five character
      callback pointers (`0x34b6d38`–`0x34b6d54`).
      - Hook test: 699 functions redirected.
- [x] `gamelib/gcutscn.c` part 9: `0x55fec0`–`0x5601b5`, 12 of 13 exact.
      - Exact: the seven `NuSetCutScene...Fn` setters (in the middle of the file on PC),
        `NuGCutTriggerSysFixUp` (cutscene in `eax`), `instNuCGutTriggerSysCreate`
        (cutscene in `ecx`, `buff` in `eax`), `StateAnimFixPtrs` (`eax`/`edx`),
        `NuGCutSceneDestroy` and `NuGCutSceneFixUp`.
      - `StateAnimEvaluate` (`0x560020`) is about 50%: its registers differ. The original
        gives `newstate` `ebp`, which can't carry an argument, so the PC passes it on the
        stack; ours gives it `edi` and passes it there. Loop shapes, increment forms,
        a caller under register pressure and 306 permuter variants change nothing.
      - Adds the trigger instance types, a partial `NUTRIGGERSYS` and the
        find/destroy/reset-characters and SFX-update callback pointers.
      - Hook test: 711 functions redirected.
- [x] `gamelib/gcutscn.c` part 10: the character animation functions.
      `NuGCutCharAnimProcess_3` (`0x55f790`) is exact. On PC, `NuMtxGetScale` returns
      the vector by value. `NuGCutCharAnimProcess` (`0x55fa00`) is 98.6%, with the
      store order after the call left over, as in the other two `CalcMtx` functions.
      - Hook test: 712 functions redirected.
- [x] `gamelib/gcutscn.c` part 11: instance create and play, `0x5601c0`–`0x56069f`, all
      7 exact.
      - `instNuGCutSceneInit` (`0x5601c0`, static, name ours) is inline on PS2, where
        only its locals survive. It takes the instance in `esi`, cutscene in `edi`, name
        in `eax` and `buff` in `ebx`.
      - Also `instNuGCutSceneCreate`, `instNuGCutSceneStop`, `instNuGCutSceneStart` (with
        the PS2's static locator and trigger `Start` functions inlined),
        `instNuGCutScenePlay`, `instNuGCutSceneSetPos` and `instNuGCutSceneSetMtx`.
      - `instNuGCutSceneCalculateCentre` is now `static __inline`: inlined into `Init`,
        called from `SetPos`/`SetMtx`. `instNuGCutCharSysStop` gets the PS2's unused
        `current_frame` back.
      - Hook test: 719 functions redirected.
- [x] `gamelib/gcutscn.c` part 12: pointer fix-up and the trigger system. Exact (4):
      `NuGCutCamsSysFixPtrs` (all four arguments in registers), `NuGCutRigidSysFixPtrs`,
      `NuGCutTriggerSysFixPtrs` (the PC drops `RelocateFlag`) and `NuGCutSceneFixPtrs`
      (`0x5616b0`, name ours; inline on PS2 in `NuGCutSceneLoad`/`LoadAddr`).
      `StateAnimFixPtrs` is now `static __inline`. MSVC inlines it in two of the four
      calls and calls it in the others, as the original does.
      - `instNuGCutRigidSysEnd` (`0x5613f0`), `instNuGCutTriggerSysUpdate` (`0x561590`)
        and `instNuGCutTriggerSysReset` (`0x561620`) are only 40–50%. They call
        `StateAnimEvaluate`, and its `newstate` goes in `edi` instead of on the stack,
        which changes every call site. Fixing `StateAnimEvaluate` fixes all three.
        Parameter orders and ternary stores don't help.
      - Types: `instNUTRIGGER`/`instNUTRIGGERSYS` (partial).
      - Hook test: 723 functions redirected.
- [x] `gamelib/gcutscn.c` part 13: `instNuGCutSceneReset`, `instNuGCutSceneEnd`,
      `instNuGCutSceneEndFirstFrame`, `instNuGCutSceneJumpToEnd` and
      `instNuGCutSceneDestroy`, all 5 exact. `instNuGCutLocatorSysEnd` gets the PS2's unused
      `current_frame` back, so the per-branch calls merge as in the original. Store order
      matters: frame stores first, then the bitfields (as in `EndButNotSystems`).
      - Hook test: 728 functions redirected.
- [x] `gamelib/gcutscn.c` part 14: the locator update, both exact.
      - `instNuGCutLookAtLocatorUpdate` (`0x560e60`, static: `ilocator` in `ecx`,
        `locator` in `edx`; the PS2's unused `locatorsys` is gone) aims the eye
        materials' UV offsets and steps the blink texture animation. It needs
        `_chkstk` for its 0x4154-byte frame (now in `src/library.h`) and a masked-copy
        `fabs` (`GCutFabs`, name ours).
      - `instNuGCutLocatorUpdate` (`0x561d70`) needed prototypes for the callbacks
        (`NUGCUTLOC_UPDATEFN`, `NUCUTSCENESFXUPDATE`): with `()` the frame went out as a
        double.
      - New stub: `NuHGobjEvalAnim2` (`0x546eb0`, `NuHGobjEval.c`).
      - Hook test: 730 functions redirected.
- [x] `gamelib/gcutscn.c` part 15: the loaders, all 3 exact.
      - `NuGCutSceneRemapFocusIdToLocaterNum` (`0x55d650`, the first function of
        gcutscn.o on PC; the Bink file ends just before it).
      - `NuGCutSceneLoad` (`0x561750`) and `NuGCutSceneLoadAddr` (`0x5619a0`).
      - `NumCommonStreamingBuffers` (`0x617120`, 2).
      - Branch shapes: the original writes `FixPtrs(…, 0, 0)` / `FixPtrs(…, anim, 0)` as
        two calls, with the non-preload path first, so MSVC hoists the shared `push 0`.
        The three paths of the version-10 load end in one shared Remap call.
      - Hook test: 733 functions redirected.
- [x] `gamelib/gcutscn.c` part 16: `quitStreamingCutscene` (`0x5606a0`, static; first
      named `instNuGCutScenePrevChunk`, renamed in part 19) skips a streamed instance to
      its last chunk. It is exact.
      Places `cutscene_load_instance` (`0x34b6d28`).
      - `StateAnimEvaluate` now passes `newstate` on the stack as the original does, using
        plain `while` loops with `statechanged = 1` inside them and
        `if (statechanged == 0)` around the second loop. Its own match drops from 50% to
        41% (the loop rotation differs), but two callers became exact:
        `instNuGCutRigidSysEnd` and `instNuGCutTriggerSysReset`.
        `instNuGCutTriggerSysUpdate` is at 87% (argument register order at the call).
      - Hook test: 736 functions redirected.
- [x] `gamelib/gcutscn.c` part 17: `instNuGCutRigidSysUpdate` (`0x561e80`, scene
      specials) and `instNuGCutRigidSysRender` (`0x562010`, instanced rigids: alpha draw,
      post-render and collision callbacks), both exact. On PC they call
      `instNuGCutLocatorUpdate`; the PS2 inlines it. Places the
      `NuCutSceneRigidCollisionCheck`/`PostRender` pointers.
      - Hook test: 738 functions redirected.
- [x] `gamelib/gcutscn.c` part 18: `instNuGCutCamSysUpdate` (`0x5608a0`, static), the
      camera update: camera and focus switches, target blends (quaternion slerp toward a
      look-at), and depth of field from the second camera animation. It is an effective
      match; one load is placed one instruction early. Places `cutscenecammtx`,
      `cutscenecam_focusloc` and the `cutscenecam_*` depth-of-field globals,
      `CameraDOFHack` and `cutscenecamchange`.
      - Hook test: 739 functions redirected.
- [x] `gamelib/gcutscn.c` part 19: `instNuGCutSceneUpdate` (`0x562230`, static), the
      per-frame instance update: sound request, sound-stream wait, autostart, skipping,
      frame stepping (loop, oscillate, repeat, chain, and streaming the next chunk at
      either end), then the camera, trigger and rigid updates. 93.4%: the `gframe` add
      loads its operands the other way round, and one flag clear before
      `instNuGCutSceneStart` is a load/and/store where ours is an `and` to memory (so
      ours shares a tail the original doesn't). Places `do_cameras`, `do_rigids`,
      `cutscene_synchro_counter`, `cutscene_quit_prompt`, `cutscene_has_quit`,
      `cutscene_lock_player`, `termcutstream_hack` and `NuCutSceneRequestSFX`.
      - `0x5606a0` is PS2's `quitStreamingCutscene` (same calls, called from the same
        place, same `(icutscene, _FRAMETIME)` signature). It was `instNuGCutScenePrevChunk`.
      - The buffer swap both of them inline is `instNuGCutSceneSwapBuffers` (name as
        saga's; inline on PC and PS2).
      - Hook test: 739 functions redirected (the update itself isn't hooked yet).
- [x] `gamelib/gcutscn.c` part 20: the end of gcutscn on PC, `0x562aa0`–`0x562d7f`, all 4
      exact: `instNuGCutLocatorSysUpdate` (static), `NuGCutSceneSysUpdate`,
      `instNuGCutSceneRender` (static) and `NuGCutSceneSysRender`. Places `do_chars` and
      `do_locator`. The rest of the gap isn't cutscene code (next two entries).
      - Hook test: 743 functions redirected.
- [x] `gamelib/pc/saveload.c` (new, with `gamelib/saveload.h`): the PC save slots,
      `0x562d80`–`0x5631ef`, all 10 exact. It replaces PS2's `gamelib/ps2/saveload.o`
      (next to `gcutscn.o` in the PS2 link order) and keeps its API and globals:
      `saveloadInit` (called from the profile setup on both), `saveloadASLoad`, `ASSave`,
      `ASDelete`, `ASCallEachFrame`, `saveload_slotused`/`slotcode`/`status`/`autosave`/
      `slotid`/`savepresent`. The PC-only path helpers (`slotfolder`, `createslotfolder`,
      `fullslotname`, `fullcodename`, `saveload_getinfo`, inline `slotname`) are named as
      in saga's `gameframework/saveload.c`, a later version of the same file.
      - Slot n lives in `savegame_n\` under the save folder (`PCGetSaveFolder`,
        `0x57b6b0`, stubbed; name ours): `savegame.bin` holds the data, `code.bin` its
        4-byte code. `saveloadASDelete` removes `savegame.bin` from the current
        directory, not the slot folder (a bug in the original).
      - `remove` (`0x5b6afd`) added to `library.h`.
      - Hook test: 753 functions redirected.
- [x] `gamelib/pc/nuobject.c` part 1 (new, with `gamelib/nuobject.h`; PS2:
      `gamelib/ps2/nuobject.c`, fading scenery objects): `NuFadeObjInit` (`0x5631f0`) and
      `NuFadeObjAllocateGrp` (`0x5632b0`), both exact. PS2 types `NuFadeObjGType` and
      `FadeInfo`. Places `maxgroups`, `NuFadeObjGroup` and the four counters (PC has no
      `NuFadeObjGMax` store in `Init`). Identified by the PS2 code: same 0x3c-byte group
      table, same counter increments (Wave +0x1f5, Dir +0x85, Dir2 +0x179) in
      `NuFadeObjUpdateArray`.
      - The game's `DeletePlatinst` is the function the engine's `return 0` stubs were
        folded into (`0x4b44a0`, `NuZeroFolded`); it's now an alias in `folded.h`.
        `TerrainSetCur`/`TerrainGetCur` (`0x521b30`/`0x521b40`) stubbed.
      - Hook test: 755 functions redirected.
- [x] `gamelib/pc/nuobject.c` part 2: the rest of the file, `0x5632f0`–`0x563bdf`. Exact (5):
      `NuFadeObjGetAngleTerrainValues`, `NuFadeObjCreateMtx`, `NuFadeObjUpdateArray`,
      `NuFadeObjUpdate`, `NuFadeObjSetup`. `NuFadeObjDraw` is 96.4% (a byte test goes
      through `al`). The PC order differs from the PS2's, and the PC drops
      `NuFadeObjGMax`, the global lights hook and `NuFadeObjSet_SetLightsFn`;
      `NuFadeObjAllocData` and `FreeGrp` are inline here, and the PC's `CreateMtx` doesn't
      set material callbacks.
      - Folded on PC: the game's `NewPlatInst` (`return 0`, `0x4b44a0`), `PlatInstRotate`
        and the lit-material burst callback (empty, `0x5af030`); aliases in `folded.h`.
      - Stubs: `NewShadow` and `ShadNorm` (game), `NuRndrBurstObjBegin`/`Add`/`End`
        (`pc/nurndr`), `NuBridgeLookupInstanceIndex` (`0x565930`, see Leftovers).
      - Hook test: 760 functions redirected.
- [x] `gamelib/pc/nuwind.c` part 1 (new, with `gamelib/nuwind.h`; PS2:
      `gamelib/ps2/nuwind.c`, wind-blown scenery): `0x563be0`–`0x564c4f` except the update,
      all 7 exact: `NuWindInit`, `NuWindAllocateGrp`, `NuWindCreateMtx`, `NuWindUpdate`,
      `NuWindCallBack` (`0x564a20`, which Ghidra had missed), `NuWindDraw`, `NuWindSetup`.
      PS2 type `NuWindGType`. On PC nuwind follows nuobject (the PS2 has it before), and
      `NuWindDraw` saves and restores `nurndr_alpha`, which the callback sets.
      - Hook test: 767 functions redirected.
- [x] `gamelib/pc/nuwind.c` part 2: `NuWindUpdateArray` (`0x5640c0`, 2333 bytes), 86.0%.
      Wind from `NuWindWave`/`Dir`/`Dir2` through the sine table, then per object a sway,
      or (for a colliding group with a player near it) a push away from the nearest of 8
      players. The PC skips it while `NuIsPaused()` and reworks the PS2's push maths
      (bend from `1/wind * _33`, a 0.3 push gain clamped to 0.5, then 5% of the sway).
      `anyplrinrange` is never reset between groups, as on PS2. MSVC fully unrolls the
      nearest-player search.
      - What differs: `tx` and `dist2` swap stack slots, the original keeps `tz` on the
        x87 stack across the clamp, and some products are emitted with their factors in
        another order (the compiler reorders them; the source order doesn't matter). A
        500-variant permuter run found nothing.
- [x] `nufmv/pc/Bink/dsplay_bink.cpp` part 1 (new, the first C++ file; with
      `nufmv/nufmv.h` and our own `pc/Bink/bink.h`): the PC movie player, `0x55ba70`–
      `0x55d62f`. Exact (16): `NuFmvPlayV` and `NuFmvMtlRewind` (PS2 names), the player's
      open/update/lost-device/reset-device wrappers, the Bink surface-type table, the
      QueryPerformanceCounter sleep, the per-frame blit (`BinkCopyToBufferRect` into
      locked textures), the power-of-two size rounding and the texture-set dispatchers.
      `BinkPlayerUpdate` is 91.7% (the stack cleanup after one call isn't merged in the
      original). The PS2's `NUFMV_PLAYTOK` tokens are parsed as on PS2 (PC ignores the
      audio and subtitle ones).
      - `binkw32` imports: `tools/lib/binkw32.def` and `tools/implib.py` build
        `build/binkw32.lib` (lib.exe output with each import's name type switched to
        IMPORT_NAME, so `_BinkOpen@8` is imported by that name). `build.py` and
        `hook.py` link it; `hook.py` also now reads C++ unresolved symbols.
      - `_allmul`/`_aulldiv` added to `library.h`; stubs for the PC layer
        (`PCFmvBegin`/`End`, `PCGetDeviceIndex`, `d3dGetDevice`, `pc_d3d`) and
        `NuRndrBeginScene`/`EndScene`.
      - `0x55d630` is `NuGCutSceneSysInit` (gcutscn starts there, not at `0x55d650`);
        added to `gcutscn.c`, exact.
      - Hook test: 784 functions redirected; the intro movies play through the
        hooked `NuFmvPlayV`.
- [x] `nufmv/pc/Bink/dsplay_bink.cpp` part 2: the texture half, with our own
      `nu3d/d3d9_api.h` (the `IDirect3D9`, `IDirect3DDevice9` (all 119 methods),
      `IDirect3DTexture9` and `IDirect3DSurface9` interfaces as C++ classes, method order
      as in `d3d9.h`; no SDK needed). Exact (10): frame begin/end, `BinkCreateTexture`
      (dynamic, else managed, cleared), the tiled and single texture sets' lock, unlock,
      draw and free, and the single set's create. Effective (3): `BinkDrawQuad`,
      `BinkTexturesSetStates`, `BinkTexturesDrawTiled`. `BinkTexturesCreateTiled` is 58%:
      MSVC sinks the pure static `BinkRoundSize` calls and the pitch past `malloc` in ours
      but not in the original.
      - `BinkTexturesCreateSingle` keeps the original's bug: when the texture can't be
        made it frees the set, then writes `single = 1` through NULL.
      - Hook test: 797 functions redirected; the intro movies play through them.
- [x] `nufmv/pc/Bink/dsplay_bink.cpp` part 3: the player's remaining Direct3D
      functions, all 8 exact. `nufmv/nufmv_stubs.c` is gone.
      - The functions: `BinkPlayerRender` (`0x55bfd0`: the movie's render target, states,
        identity world/view and `D3DXMatrixOrthoLH` projection, scaled draw; widescreen
        movies 1.25 times taller), `NuFmvClose`, `BinkD3DInit` (the shared state and
        `BinkSetSoundSystem(BinkOpenDirectSound, dsound)`), `BinkFindFormats` (the
        first texture format the device takes from a 7-entry list, and the first with
        alpha), `BinkPlayerOpen` (a movie material gets an `NUTEX_RTT32` render
        target), `BinkPlayerClose` and the lost/reset device pair.
      - `bink_d3d`, `bink_volume` and `bink_dsound` aren't static: the original reloads
        them, or won't move stores past them (docs/matching.md).
      - Renames: `0x34b6ce8` is the game window (`pc_hwnd`, was `bink_dsound`).
        `0x572360` is `PCGetDirectSound` (was `PCGetDeviceIndex`). `d3dGetDevice`
        takes no argument. `0x54b760` is `NuTexCreate` (was `NuTexCreateEx`; every PC
        caller passes only the texture). `0x54b8b0` is `NuTexCreateNative`, the PS2's
        name for what the fonts call (was `NuTexCreate`).
      - The PC display object: `nucore/pcdisplay.h` (`PCDISPLAY`, C++; the D3D
        object, caps, screen size, a render target) with `pc_display` (`0x3513508`)
        and a stub for its back-buffer method (`0x583200`) in
        `nucore/pc/pcapi_cppstubs.cpp`.
      - D3DX: our own `nu3d/d3dx9_api.h` and `tools/lib/d3dx9_30.def`. `implib.py` takes
        `; NAMETYPE: UNDECORATE`, since d3dx9_30 exports undecorated names. The import
        thunk is in `library.h`. `hook.py` now hooks only our own objects, not library
        members.
      - `0x55baa0` (`return 1`) isn't this file's to claim. Identical-code folding made
        it one function that vtables across the game point at. Near this file it is
        only in the unreferenced data at `0x6170e8`.
      - Hook test: 805 functions redirected; Save Game screen as before.
- [x] `gamelib/pc/nurain.c` (new, with `nurain.h` and `debris.h`): `NuRainSetFall`
      (`0x565470`) exact, `NuRainProcess` (`0x564c50`) at 97.1%. These are the PS2's
      emitter without its renderer.
      - Rain is particles of the "DAVE_RAIN" debris effect. While `NuRainFall` is
        non-zero, up to 16 drops a frame start ahead of the camera. They spread by
        random angles and distances that widen as the camera looks down. A camera jump
        carries them along. When the fall returns to 0, the effect is shrunk and freed.
      - The PC frees it with `DebReAlloc(key, 0)` and a count check; the PS2 calls
        `DebFreeInstantly`.
      - Its absolute value goes through a `result` local (the PS2's `abs.s` inline
        has one), unlike `NuFabs` (docs/matching.md). What still differs is register
        allocation in the drop loop.
      - Data: `NuRainKey`/`testrain`/`NuRainOld` and the PS2 renderer's UV floats keep
        their PS2 values. Four more floats follow on PC (unused). `NuRainFall` sits in
        the file's `.bss`, the angle globals among the commons.
      - `gamelib/debris.h` collects the debris system's PS2 types (`debkeydatatype`,
        whose PC layout matches the PS2's 0x2f0 bytes; `uv1debdata`) and functions.
        `gcutscn.h` now includes it. New stubs: `DebAlloc`, `LookupDebrisEffectPage`,
        `DebReAlloc`, `DebReAlloc2`, `GenericDebinfoDmaTypeUpdate`. New globals:
        `debkeydata` (`0x6c6fc8`) and `globaltime` (`0x6c6f8c`, from
        `DebrisStartOffsetEx`'s panel/global time choice).
      - Hook test: 806 functions redirected; Save Game screen as before.
- [x] `gamelib/glutils.c` (new, with `glutils.h`): `CreateAlphaBlendTexture` (`0x5658a0`),
      exact. On PC it is all that's left of glutils (no `CreateSubtractiveTexture`).
      - Hook test: 807 functions redirected; Save Game screen as before.
- [x] `nu3d/NuHGobjEval.c` (new; joint matrices from the rest pose, procedural offsets,
      animations and blend-shape weights): all 9 of its PC functions, 5 exact.
      - Exact: `NuHGobjEvalX`, `NuHGobjEvalAnim2Root_3`, `NuHGobjEvalAnim2X_3`,
        `NuHGobjEvalAnim2X`, `NuHGobjEvalAnim2`.
      - Near: `NuHGobjEval` (`0x546150`) 95.6%, where the `LOCAL_T` copy is scheduled
        before the first `_ftol2` call in the original; `NuHGobjEvalAnim2Root`
        (`0x5464f0`) 72%, where the original puts the non-root
        `NuAnimCurve2SetApplyToJoint` block after the parent-copy block and jumps back,
        maybe a `goto`; `NuHGobjEvalDwaBlend2` (`0x546c00`) 54% and `NuHGobjEvalDwa2`
        (`0x546aa0`) 30%, which are shrink-wrapped in three push stages with `vtxanim`
        in `ebp` and `array_dwa` in `ebx`.
      - PC order: `Eval`, `EvalX`, `Anim2Root_3`, `Anim2Root`, `Anim2X_3`, `Anim2X`,
        `Dwa2`, `DwaBlend2`, `Anim2` (`0x546150`–`0x546eda`). The `_3` variants come
        before their callers. The PS2's NUANIMDATA (v1) and AnimBlend functions aren't
        on PC, and neither is `NuError`.
      - Both `Dwa` functions `memset` `(nlayers * 4 + 15) >> 4` bytes of the pointer
        array (the PS2 has `(nlayers + 3) >> 2`), so most of it isn't cleared. This is
        a bug in the original.
      - Global `ddmaxjoints` (`0x348c980`). `DEFORMERWEIGHTSARRAY` has the PS2 layout
        without its 16-byte DMA tag. New stubs:
        `NuRndrCreateBlendShapeDeformerWeightsArray` (`0x53af10`) and
        `NuRndrCreateBlendShapeDWAPointers` (`0x53af60`), the PC renderer's pools,
        both confirmed from the PS2 `jal` targets (see `pc/nurndr.c` part 3).
      - `0x5451b0`–`0x5460df` is not this file. By its calls it is the PC side of
        `nuhgobj` (render and `d3d` helpers).
      - First pass by a Sonnet worker. Reviewed: names and types as the PS2's.
      - Hook test: 813 functions redirected; Save Game screen as before. 0 calls to
        the new functions before the menus.
- [x] `nucore/rnc.c` (replaces `rnc_stubs.c`): `NuPPLoadBuffer` (`0x56d6b0`) exact,
      `NuPPUnpack` (`0x56d320`, 898 bytes) at 46.3%. On PC rnc.o is only these two:
      no `NuPPGetSize`, and the debug and error messages are compiled out.
      - Ported from crashwoc-decomp-ps2's matching `rnc.c` (GPL-3.0, credited in the
        README), with the PS2 prototype's `REG` union and register-named locals
        (`BITBUF`, `EXT`, `INPUT`, `OUTPUT`, `POS`, `LEN`, …).
      - `NuPPUnpack` matches the original's control flow and block layout. Register
        allocation differs throughout: the original has `OUTPUT` in `edi`, `POS` in
        `ebx` and `LEN` in `edx`, and swaps `BITBUF`/`EXT` nowhere. The original also
        keeps the work buffer and its 0 store (`lea eax, [esp+0x8e]; mov word ptr
        [eax], 0`). MSVC drops ours, along with the dead header push and chunk-end loop
        (docs/matching.md, open questions). It has byte-register idioms to try:
        `xor ecx, ecx; mov ch, bl` in the offset swap, and `and ebp, 0xff00; or` when
        the low byte of `POS` is replaced.
      - Hook test: 808 functions redirected; Save Game screen as before. Nothing loads
        an RNC-packed file before the menus, so `NuPPLoadBuffer` has 0 calls so far.

Notes for later units:

### M3: the game code (`src/game`, the PS2's `Bionicle.ps2` objects)

The game's own project (`__FILE__` strings `.\main.cpp`). **Flags: the `game` project's
defaults (no `/Op`)**: its int→float conversions are plain `fild` (`AddAnalogueStickToDpad`,
`RandomInt`), and constant divisions match without it.

- [ ] `game/support.cpp` (`0x4a1650`–`0x4a5ac0`, a Sonnet worker): 30 of 55 exact. Spline,
      vector, seek and timer helpers (`ProcessTimer` 46,366 calls in the smoke test,
      `NewSeekHalfLife`), the name/id tables, `InitPowNameTable`. `0x4a1650` is a static
      with register arguments (`InsideBox`, name ours). Near: `SafeCharBaseCloseCharDef`
      94%, `RandomInt`/`RandomFloat` 93%, `VuVecTween` 90%, the spline functions 30–87%.
      Left: `CalcFrameTimes` `0x4a2820` and `SetPalNtsc` `0x4a3000` (need ~55 float
      globals `0x69a850`–`0x69aac8`, BASE_*/LIVE_*/FRAMESCALE/FPS), `FindBestSplineKVal`
      `0x4a3ca0`, `0x4a4510`, `DrawSpline(COLLSPLINE)` `0x4a4ae0`, `0x4a4cf0`, `0x4a5aa0`.
      From `0x4a5ac0` it's SceneMgr.cpp.
- [ ] `game/gamesys.cpp` part 1 (`0x44b3a0`–`0x452840`, a Sonnet worker): 34 of 42 exact,
      `GameSystem`'s small members (`Render`, `PostRender`, `Effects`, the pause and quit
      handling, `AddAnalogueStickToDpad`, `GetParamInfo`, the memwatch helpers). The PC
      layout is the PS2's +4 (vptr) up to ~0x2a0, then shifted (see gamesys.h). Near:
      `AddLevelOnly` 91%, `MemWatchStart` 96%; far: `CanPause` 76%, `MemWatchStop` 70%,
      `SetupRoomVisList` 45%, `LoadLoadingScreen1`/`LoadLoadingMasks` 47–48%.
      Part 2 (another worker): 95 more exact, 129 of the object's 163 in all: the debug and
      edit menus and their callbacks (`EdGameChangesDesc` `0x6010c0` keeps the statics
      alive), `MonitorHardwareTRC`, `Process()` `0x450a80` (the PS2's `ControllerValid` is
      inlined there), the constructor `0x452480` (runs at static init; vtable `0x5cc8b8`
      as a GLOBAL with an explicit `vptr`). Near: `Reset` 99.4%, `ProfileMenu`/
      `cbEdTintModeMenu` 99.2%, several menus 90–97%; far: the level-select, checkpoint,
      fog and tint menus 37–87%. Left: `InterpretPad` `0x44be00` (3 KB) and
      `Process(gamepad_s *, nupad_s **, int)` `0x450ec0` (3.2 KB), both every frame: only
      exact versions should land. `ProcessTimer` takes one argument (`float &`). Several
      `Game` fields are separate placeholder globals for now (`0x64e1f8` is
      `Game+0x120`...): a `Game.field` operand doesn't match the original's bare address.

- [ ] `game/lev.cpp` (`0x467ad0`–`0x46dfb0`, a Sonnet worker): 224 of 230 exact. The level
      list helpers (`SetSceneLights`, `FindLevelByName`, both `ChangeLevel`s, tint and
      ambient lookups) and ~200 level-config parser callbacks (`x*`, non-static so they're
      emitted; their `cfgtab_*` tables are placeholder globals). Near: `xFMV`/`xPuzzle`
      (effective); far: `xCreaturePerm` 79%, `xShootableCollRadiusVec` 75%,
      `xPuzzleRepeat` 62%, `xEndDifficultyLevel` 35%. Left: `LoadLevel` `0x46d140`,
      `xLevel` `0x46c6b0`, `xCutscene` `0x46ba60`, `xSetDifficultyCreRemap` `0x46c2d0`,
      `xUpgrade*Lvl` `0x46d6b0`–`0x46d850`, and `0x46da70`–`0x46dfb0` (maybe not lev.cpp).
      orig/ps2proto/pc_names.csv misnames several callbacks here (`0x4697b0` is
      `xContextMove`): name them from the fields they write.
- [ ] `game/things.cpp` (`0x4ac0f0`–`0x4ad580`) and `terrchar.cpp` (`0x4a8e80`–`0x4aaa70`), a
      Sonnet worker: 26 exact. Things: the per-frame and level hooks (`ProcessThings`,
      `RenderThings`...); the allocators `AddOnceOnlyThings` `0x4ac0f0`,
      `AddLevelExtraThing` `0x4ac680`, `AddLevelOnlyThings` `0x4ace50` stay stubs until the
      ~19 Thing constructors exist (the PC vtable slot is the PS2's minus 1, plus a slot at
      0x30). TerrainCharacter: `Initialise`, `Activate`, `SetPos`, `Reset`,
      `UpdateWallNorms`, the constructor (`0x4aa990`; `0x4a9520` is `Render`), `ProcessEnd`;
      near: `SetPos(VuVec &, int)` 97.5%, `SetMtx` 95% (the folded `NuMtxCopy`); left:
      `ProcessBegin` `0x4a9b20` and the terrain casts (need the scene manager's casts).
      `FPSPlayer+0x12a4` is the current Toa (`Toa`: walking on fire or water, and the
      weapon-level index).

- [ ] `game/levelmgr.cpp` part 1 (from `0x46dff0`, a Sonnet worker): 47 of 83 exact. Owns
      `LevelManager` (levelmgr.h; PC layout: PS2 offsets to `GuiOffSplines` 0x994, then 0x10
      lower; size 0x2200): lights, day/night, checkpoints, context camera, cutscene trigger
      splines, level progress, puzzles, footprints, halos (`SetLights` 3,093 calls in the
      smoke test). `SHOOTABLEINIT` moved to shootable.h. Near (85–99%): `FindAutoPickup`,
      the `Render*` helpers, `ProcessCheckpoints`, `ProcessComplexShadows` (the original
      divides 25.0/4.0 at run time). Left (part 2): the shootables (SHOOTABLE's PC layout
      is shifted −8 somewhere before 0xd4), abilities, context movement and edge
      collision, `ProcessFaceOn3D` (stub), `BeginLevel`/`Initialise`, the constructor and
      destructor, the puzzle state machines, `DayNightStuff::CheckSplines`/`Process`.

- [ ] `game/profile.cpp` (`0x499f30`–`0x49ef90`, a Sonnet worker): 46 exact. Owns `Profile`
      and `TheProfile` (`0x652d38`; profile.h: PS2 offsets to 0x18b0, then +0x24: the PC's
      PREFERENCES is 0x2c, six memory-card slots). The getters/setters, pending unlocks,
      the save-state read/write functions (`GameToMemState`, `MemStateToGame`...).
      `GetLevelUnlocked` 39,084 calls in the smoke test. Ten placeholder globals that were
      really `TheProfile` fields are gone (callers use the fields; offsetmatch counts them
      identical). Near: `MemStateRead*` 95–98%, `ProcessHardware` 98.7%,
      `CalcCreatureDifficulty` 97%; far: `GetCollectedGoldCanisters` 13%,
      `ActionPendingBionicleLevel` 44% (MSVC unrolls the search 6×). Left:
      `UpdateBionicleUnlocksAchievments` `0x49bcb0`, `CalcGameCompletion` `0x49c940`,
      `CalcGamePendingCompletion` `0x49d680` (2–3.6 KB each), `DrawAutoSaveFunc`,
      `MemCardSlotDraw`, `0x49aa30`.
- [ ] `game/pickup.cpp` part 1 (`0x489db0`–`0x48ea70`, a Sonnet worker): 10 of ~43 exact.
      `PickupManager` (`ThePickupManager`, was `DAT_006529e8`), `DynDebris` (aligned, 0x70),
      the masks, unlock pickups. Near: `DynDebris::Render` 92% (folded `NuMtxCopy`),
      `ProcessMask` 50% (a dead boss-mask branch the original keeps). Left: `Find`,
      `Process`, `Render`, the dynamic ellipse and Lego functions, the Lego pickup screen,
      constructor and destructor; `DynDebris::Init` `0x48ce20` (stub).

- [ ] `game/frontend.cpp` part 1 (from `0x42f8d0`; `0x42f240`–`0x42f8c0` is effectsmgr.o; a
      Sonnet worker): 66 of 79 exact. The front end's rooms (MapRoomStuff,
      PlayGRoomStuff, BossRoomStuff, CreatureRoomStuff, UnlockRoomStuff), ButtonWall, the
      shop (CShopRoom's getters, the shop.cfg parser `0x434640`–`0x4349d0`),
      `FrontEnd::InitAI`/`Initialise`; frontend.h has `FrontEnd` (0x4060) and the rooms.
      Near: `MapRoomStuff::Initialise` 99.6%, `ProcessShelfMove` 99.7%, `ButtonWall::Load`
      98%; far: the zone functions 34–55% (the original walks the zone table from `Exit`),
      `UnlockRoomStuff::Exit` 38%. Left (part 2): `FrontEnd::Process` `0x439510`, the rooms'
      `Process` functions, ButtonWall's `Init`/`Process`/`Render`/`ProcessLinkUpWindow`/
      `Cleanup`, the shop's `Render`/`UpgradeToa`/`Buy`/..., `BeginLevel`, the constructor
      and destructor, `InitSlots` `0x432f50`, the zone table's callbacks.
      `ButtonWall::Init` `0x435650` and `CShopRoom::Initialise` `0x4375f0` are stubs.

- [ ] `game/LoadingScreen.cpp` part 1 (from `0x47f5b0`; `0x47f310`–`0x47f5ac` is levelmgr's; a
      Sonnet worker): 5 exact (`ProcessBuildInfoStage`, `ResetSparkleTimer`,
      `PlayStatusSfx`, `ProcessSparkleSfx`, `LoadingScreenLoop_NoBgLoad`), `InfoScreenLoop`
      96.6% (`Game.InsidePreLoop`). ~26 left, to about `0x484e28`
      (`LoadingScreenLoop_NewStatus` is 3 KB). Part 2 (another worker): 4 more exact
      (`LoadingScreenAck` `0x47f5a0`, `TriggerLoadingPtl`, the achievements wibble
      helpers); `NewStatusLevelBoss::Init` 93%, `NewStatusBoss3D::Init` 77%,
      `LoadingScreenLoop` 80%. Left: `LoadingScreenLoop_MainIntro`, the NewStatus screens'
      `Process`/`Render`/`SubProcess` functions, `DrawLoadingPiraka`,
      `LoadingScreenLoop_NewStatus`. Placeholders `0x64e660` (Game+0x588) and
      `0x64e1f8` (Game+0x120) sit inside `Game`: folding them into fields needs one change
      across gamesys/levelmgr/... (their users drop if done piecemeal).

- [ ] `game/player.cpp` part 1 (`0x48e950`–`0x499150`, a Sonnet worker): 8 exact (the
      character-slot getters, `ActivateLetterbox`, `GetGoldPrice`, `ZamorWindowActivate`,
      `ForceLookAtTarget`, `GetCurrentWeaponAttrib`), `IsHUDRequired` 71%. Owns
      `FPSPlayer` (player.h; PS2 names, PC = PS2 + 0x10 from `GoldModePrice` 0x1160 to the
      weapons; `Weapon[7]` at 0x17f0; vtable `0x5d5498`, size unknown). Renamed across
      src/game: `Toa` → `CurrentCharacterSlot`, `Health` → `PlayerHealth`, `Field1178` →
      `ActivateLevelCompleteFlagTimer`, `Pos1740` → `UseCamMtx.m[3]`. Left: from
      `ActivateHUD` `0x48ec30` on (`ProcessFreeLook`, `Terrain`, `ProcessTarget`,
      `ProcessMove`...), the gaps `0x48e950`–`0x48ea20`, the constructor/destructor
      (`0x498940`/`0x498890`; `DAT_00652cbc` is still a placeholder).
      Part 2 (another worker): 8 more exact (`AddRecoil`, `ProcessBossKill`, `SetHealth`,
      `PickupMask`, `TakeEdgeCollisionDamage`, `SetPlayerToFinalPosition`,
      `ResetToCheckpoint` `0x499040`); near: `AddTheMask` 97%, `ResetToMtx` 91%,
      `CanIFireYet` 85% (the original has a jump table), `ProcessRecoil` 59%,
      `UpdateTheMaskGivenChoice` 47%. Still left: `ActivateHUD`, `VortexJump`, the
      per-frame movement and camera functions, the constructor/destructor.

- [ ] `game/cutscn.cpp` part 1 (`0x41e4a0`–`0x420bc0`, a Sonnet worker): 33 exact. Owns
      `CutSceneManager` (cutscn.h; 0x10e0 bytes, PS2 − 0x60 from 0xa0) and
      `theCutSceneManager` (`0x648c50`, was `DAT_00648c50`), CutInfo, CutSceneInfo and the
      controller types: the finders, `Play` (the PS2's Trigger), `FadeIn`/`FadeOut`,
      `Skip`, the controllers, `xfnCutscene`. Near: `SetCutsceneWait` 95%, `LoadFunc` 90%,
      `CheckProxies` 83%; far: `ScenePresent`, `LoadCharacters`, `SetCutscene`,
      `LoadScenes` 31–66%. Left: `Process` `0x420c40`, `LoadLevelData`, `Initialise`,
      `LoadVFXCutscene`, `CutSceneController::Process`, `AddCutsceneInfo`, the
      constructor/destructor, the locator and character callbacks; `LoadCutScenes`
      `0x41f260` (stub).
- [ ] `game/levelmgr.cpp` part 2 (a Sonnet worker): 11 more exact (shootable lookup and
      shutdown, `ResetPuzzles`, `ProcessAnimRotate`, `GameProgressList::Clear`, `ExitLevel`,
      `Reset`). SHOOTABLE in shootable.h (`TargetInfo` is 0x58 on the PC, so SHOOTABLE is
      PS2 − 8 after it; still 0x130). `Thing`'s virtuals are inline now (derived
      constructors inline the base vptr store). Near: `CalcCanistersCollected` 97%,
      `FindFinalBossPositions` 89%; far: `AddProgressTask` ×3 51–66%, `SortProgressList`
      58%. Left: the shootable processing/registration/damage, abilities, context
      movement and edge collision, `ProcessFaceOn3D`, `CalcLevelProgress`, `BeginLevel`,
      constructor/destructor, the puzzle state machines, `DayNightStuff::Process`,
      `ProcessCustomFade` (per-frame, many unknown globals), `Initialise` and
      `ResetPuzzle` (stubs).

- [ ] `game/WeaponManager.cpp` part 1 (`0x4afb20`–`0x4b44a0`, a Sonnet worker): 46 exact. The
      bullet config (`GetBulletDef` 7,914 calls in the smoke test, `FindBulletType`, every
      `xBullet*` callback, the `cfgtab_*` tables), `DamageGetSourceFlags`,
      `DefineWeaponStuff`; `WeaponManager::BulletDefs[140]`/`NumBulletTypes` were
      placeholders. Two callbacks are ICF-folded with others (`xEndWeaponStuff` =
      `CShopRoom::End`, `xBulletBulletVfx` = `xStatus`): unannotated aliases. Near:
      `xBulletNewBeam` 94%, `GetFreeBullet` 92%. Left: the constructor, `Initialise`,
      destructor, `BulletComplexMove`, `RenderBullets`, `DrawWeaponEffect`,
      `BulletBrutakaSword`, `ProcessBullets`, `FireBullet`, the vtable functions.

- [ ] `game/download.cpp` part 1 (`0x423b20`–`0x42bab0`, a Sonnet worker): 13 exact. Owns
      `DownloadManager` (download.h; `Thing`, 0x4100 bytes; `TheDownloadManager` at
      `0x64ce84`, was the placeholder `Unk64ce84`/`DAT_0064ce84`) and its resident managers'
      layouts (Toy, Spine, Face, Weapon, Character). Exact: the background-load requests
      (`BGPostRequest` ×2, `BGLoading`, `BGDo`, `BGAck`...), `BeginLevel`, `ExitLevel`,
      `Render`, `ProcessEvenWhenPaused`, `Reset`. Near: the constructor 97% and destructor
      67% (only the vtable operand), `LoadLevelData` 96%, `Initialise` 91%. Left: the
      resident managers' own code (~90 functions, `0x423b20`–`0x42b6a0`).
- [ ] `game/main.cpp` part 1 (`0x486240`–`0x489be0`, a Sonnet worker): `SummonPauseMenu` exact,
      `InitLevelObj` effective, `ProcessInputs` 95% (calls `InterpretPad`, still a stub).
      Owns `jpad[2]` (`0x651e20`, was `gui_pad_651e20`) and `GamePad[2]` (`0x651da0`).
      Left: ~25 (`DrawObj`, `OpenCmdFile`, `SetOverrides`, `FogPalCalc`, `MainRender3d`,
      `MainRender2d`, `MainLevelLoop`, `PlayLevel`, `NuMain`...).

- [ ] `game/creaturemgr.cpp` part 1 (`0x419ad0`–`0x41d330`, a Sonnet worker): 11 exact. Owns
      `CreatureManager` (creaturemgr.h; `Thing`, 0x23a4 bytes; 32 glass materials, 48
      `__int64` LOS entries, `BossCreature` at 0x2398) and `theCreatureManager`
      (`0x648bf8`); creature.h has a partial `Creature` (PC flags at 0xf20/0xf24 = PS2
      + 0x10). Near: `RemoveCreature` 99.2%, `KamikazeeCreatures` 96.7%, `Reset` 92%.
      Left: `CreatureSwitch::GetState`, `CreatureSet::Update`,
      `CreatureMsgCont::Process`, `Initialise`, the constructor/destructor, the LOS and push
      processing, `ManageAICreatures`, `Process`, gaps `0x419ad0`–`0x419b60`.

- [ ] `game/target.cpp` part 1 (`0x4a5b30`–`0x4a8e80`, a Sonnet worker): 17 exact or
      effective. Owns `TargetManager` (target.h, vtable `0x5d8858`) and
      `TheTargetManager` (`0x69aad4`); `0x4a5b30`–`0x4a5d80` are TargetManager's, not
      SceneMgr's. `RegisterTarget` 1,780 calls and `Process` every frame in the smoke test.
      Near: `CollideContactDamageTargets` 98%, `ProcessTargetDamage` 97%, the destructor
      83% (vtable operand); far: `RegisterTargetDamage` 74%, `TargetMightBeTargetable`
      69%, `GenerateTargetMtx(VuVec *)` 64%. Left: `FindBestTarget` `0x4a7510` (3.6 KB),
      `HitTarget`, `HitTargetElectric`, `SplashDamage`, `Render` (stub). `0x4a5ac0` is
      unowned (stub `LevelManager::ShootableUsesSpecialObj`, name ours).

- [ ] `game/creature.cpp` part 1 (`0x404020`–`0x40fc50`, a Sonnet worker): 22 more exact.
      `CreatureAnimQueue`, `Creature`'s small members (`CreatePhysicsShadow`,
      `UpdateSFX`, `UpdateOnScreen`, `Constract`/`Deconstract`, `Kamikazee`, `IsFrozen`,
      the destructor), the `CreatureList` loops (`ProcessBegin`/`Ai`/`Move`, every frame
      in the smoke test); `0x405800` is the cutscene manager's `CinematicInProgress`
      (linked into creature.o). creature.h's `Creature` is much fuller (no vtable).
      Near: `MagnetiseToPoint` 98% (folded `NuMtxCopy`), `GetParam` 91%. Left: the
      constructor, `Creature::ProcessBegin`/`ProcessAi`/`ProcessMove` (stubs), animation
      state, damage, `Render`, the AI and movement code, the inline helpers
      `0x404020`–`0x405800`.

- [ ] `game/gameaiscript.cpp` part 1 (`0x43cb40`–`0x44b0d0`, a Sonnet worker): 38 exact, the
      game's AI script conditions (`0x43cbb0`–`0x43dbe0`). The PC registers them through
      tables in `.data` (conditions `0x600a08`: name, fn, init; actions `0x600c48`: name,
      fn); two keep-alive arrays hold the statics until part 2 writes the real tables.
      gameaiscript.cpp includes aisys.h and renames AIMESSAGE/AIAREA around the game
      headers (their forward declarations clash with aisys.h's typedefs). Near:
      `InContextMoveInit` 98%, `CreatureExists` 94%, `MovingBeyondOpponent` 91%,
      `GoToLevelPath` 98%, `AnimSet`/`SetShootableActive` 88%; far: `CanReachPlayer` 32%,
      `IsCutScenePlaying` 67%. Left: the actions from `0x43dca0` (`SetMessage` 1.1 KB
      and the rest), four conditions (`CSLocatorDist*`, `PercentComplete`,
      `EverPlayedOutro`), the tables.

- [ ] `game/pickup.cpp` part 2 (a Sonnet worker): 6 more exact (`AnyCounterActive`,
      `FindLegoPickupScreen`, `AddLegoCount`, `ForceFreeDynLego`, `ProcessMask`,
      `DestroyDynLegoBlock`), effective: `GenerateDynamicElipseOnStack` (folded `NuMtxCopy`),
      `GenerateDynamicEllipseCheckStack` (the original's ellipse arrays are adjacent),
      `Initialise`, the destructor (vtable operand). PickupManager's vtable is `0x5d5100`
      (slot 0 deleting destructor `0x48e950`; 1 and 2 the empty `0x48a030`; 3 `ExitLevel`
      `0x48a020`; 5 `Process` `0x48df50`; 9 `Render` `0x48bf50`; 12 `0x48c460`; 14 `Reset`
      `0x48ccc0`, 92%, register swap). Near: `PickBlock` 97% (a `.data` float written as a
      literal). Left: `DynDebris::Init` (stub), `Find`, the large ellipse functions, the
      Lego pickup screen, `Process`, `Render`, the constructor.
- [ ] `game/download.cpp` part 2 (`0x423b20`–`0x42b6a0`, a Sonnet worker): 26 more exact (the
      resident managers' small members, `ToyRootFn`, `Spine::LoadAll`, the simple toy
      moves), ~25 near (the loaders and `BgProc`s, 44–98%: functionally right). Toy moves
      call `TheDownloadManager->Toy` through the global, not `this`. `ProcessDebugStuff`
      starts at `0x427800` (objinfo says `0x427829`). Left: the Toa/Piraka material fixes
      (`0x425400`, `0x425670`, `0x425770`), `InitWeaponJoints`, the remaining toy moves and
      `toyAnmBegin*`, the render/draw/link functions, the POI handlers (`0x424520`,
      `0x425ba0`, `0x425bc0`, `0x425d70`), `0x423b20` (a matrix helper).
      `UpdatePermCreatures` (29%) wants `BGPostRequest(2, ...)` inlined.

- [ ] `game/frontend.cpp` part 2 (a Sonnet worker): 32 more exact. The zone table
      `FrontEndSplines` (`0x600738`, was an all-zero stub) with its 16 enter/exit
      callbacks, `BossRoomStuff::Process` and its loads, ButtonWall's loads, the shop's
      `UpgradeToa`/`Exit`/`ExitLevel`, `InitSlots`, `UnlockRoomStuff::Cleanup`,
      `FrontEnd::ExitLevel`; `BossNameList` `0x600448`. Near: `BeginLevel` 98%,
      `CShopRoom::Buy` 95%, the `InitTargetHolder`s 85–87%, `ButtonWall::Render` 79%,
      `FrontEnd::Process` 75%, `ButtonWall::Process` 74%, `UnlockRoomStuff::Process` 61%.
      Left: `MapRoomStuff::Process` `0x4305f0` (3.6 KB, stub), the shop's `Process`
      (stub)/`Render`/`Initialise` (stub)/link-up/pip/upgrades/`GetHintTextCost`,
      `ButtonWall::Init` (stub; needs BaseCamera's constructor) and
      `ProcessLinkUpWindow`, FrontEnd's constructor/destructor/vtable `0x5caed0`/
      `ProcessEvenWhenPaused`/`Render` (together), the room destructors, `0x439a10`.
      The source's `DumpCurrentScreen` is `0x432600` and `DumpCurrentModel` `0x432640`
      (pc-names.csv and Ghidra have them swapped).

- [ ] `game/gameaiscript.cpp` part 2 (a Sonnet worker): the real handler tables
      (`game_conditions` `0x600a08`, `game_actions` `0x600c48`; every name and function
      pointer checked against the original), the four leftover conditions
      (`CSLocatorDistInit`, `PercentComplete`, `EverPlayedOutro` exact; `CSLocatorDist`
      75%), `PlayerToShootable`, 47 of 125 actions (21 exact: the flag and parameter
      setters, `SetGravity`, `CapFallSpeed`, `RequiresHeight`, `AddLocatorGroup`,
      `DestroySelf`, `PlayDead`, the hit-target/collider setters...). Two table entries
      point at engine code (`Print` = `Action_OverrideAnimation` `0x55baa0`; `NumInArea`'s
      init = aiscript.c's `Condition_TriggerAreaInit`, now non-static). New headers
      gameai.h (`GameAI`, `AiLocatorGroupSys`) and scenemgr.h (`SceneManager`;
      terrchar.cpp still has a local one: fold it). Left: 78 actions (stubs, ~30 KB; the
      big ones `EngageOpponent`, `RoodakaMove`, `EngageShootable`, `FollowSpline`,
      `CreateCreatures`, `CreatureSet`, `MoveToLocator`, `SetMessage`).
- [ ] `game/creaturemgr.cpp` part 2 (a Sonnet worker): 9 more exact, `CreatureManager::Process`
      (every frame), `CreatureSwitch::GetState` (6,831 calls in the smoke test),
      `CreatureSet::CanRespawn`/`GetNumAlive`, `SetLOS`, `GetMsgCont`, `GetGlassMtl`,
      `GetCreById`. Near: the constructor 99% (vtable operand), `Initialise` 99% (a
      static, cdecl), `CreatureSet::Update` 91%, `~CreatureManager` 81%,
      `CreatureMsgCont::Process` 66% (xor-merge bitfield insert). Left (stubs):
      `ManageAICreatures` `0x41c5a0` (2.6 KB), `ProcessPush`, `ProcessCreatureLOS`/
      `NodeLOS`/`LocatorLOS` (need the ray-cast helpers `0x405690`, `0x405840`).
      Several FPSPlayer/LevelManager fields are raw offsets in creaturemgr.cpp.

- [ ] `game/cutscn.cpp` part 2 (a Sonnet worker): 10 more exact (`CSListRaw::RemoveNode`,
      the non-template unlink the node lists share; `CSListHdr<CutSfx>::FreeAll`,
      `CutInfo::Release`, `RemoveWeaponCSI`, `MemoryBuffer::MemAllocString`,
      `CUT_GetSFXID`, `FindProxy`...). cutscn.h's camera: `BaseCamera` at 0x10, its `NuCam`
      at 0x18. Near: `AddCutsceneInfo` 95%, `deathShockWave` 97%, `CreateCutSceneInfo` 93%,
      `CUT_ResetCharacters` 89%, `Process` 86% (registers, compares),
      `CutSceneController::Process` 78%, `Initialise` 80%, `LoadVFXCutscene` 80%,
      `LoadLevelData` 73%; far: `CUT_FindCharacters` 58%, `CreateSceneInfo`/
      `CreateCharacterInfo` 41–42%, `LoadCutScenes` 41%, `CreateCutInfo` 28%. Left: the
      constructor `0x421780`, `CUT_EvalCharacter`/`DrawCharacter`/`SFXUpdate` (stubs). The
      merge named `0x4a0a30` `SceneManager::AddShockWave` (the PS2's name-lookup
      overload; cutscn's "KillAllAI" call) and gave `AddTremor` the PS2's signature.

- [ ] `game/WeaponManager.cpp` part 2 (a Sonnet worker): 8 more exact, the manager's own
      members (`Initialise`, `ExitLevel`, `Reset`, `RemoveDependancies`, `Process`,
      `Render`, `PostRender`, every frame in the smoke test) and `RotateYStatic` `0x4afeb0`
      (an inline rotation emitted at a gap address). Constructor 99% and destructor 92%
      (vtable operand only). Near: `BulletBrutakaSword` 99% (folded `NuMtxCopy`),
      `RenderBullets` 97%, `DrawWeaponEffect` 95%, `RotateZStatic` 89%; far:
      `BulletComplexMove` 33% (frame 0x10 larger). Left: `ProcessBullets` `0x4b1d90`
      (stub), `FireBullet` `0x4b3640`; `WaterWeaponArc` (constructor stub `0x4afb20`, its
      virtuals unmarked in the stub file). scenemgr.h now also has `EffectsManager`
      (instance `DAT_0064d410`, scene pointer at +0x21c).

- [ ] `game/target.cpp` part 2 (a Sonnet worker): `VuVecLengthSqr` `0x4a5aa0` exact (a file
      static, argument in eax); `SplashDamage` 98.5% (a thiscall that reads
      `TheTargetManager`, not `this`); `HitTargetElectric` 41% and `HitTarget` 36% written
      (frames 0x20 off, registers). `HitTargetElectric`'s box path reads `LocalPos`/`LocalDir`
      uninitialised in the original too (checked: after the two `NuVecCross` calls at
      `0x4a6f36` it loads them straight from the stack; the PS2's VU inline transform is
      empty on the PC), a bug in the game we keep. Left: `FindBestTarget` `0x4a7510` (3.6 KB; helpers `0x493e60`,
      `0x4758e0`, `0x4738d0`), `Render` (stub), the near ones from part 1.

- [ ] `game/creature.cpp` part 2 (a Sonnet worker): 9 more exact (`VuVec::Normalise`
      `0x4055d0`, `ProcessHealthGraphic`, `UpdateApiObject`, `ProcessPlayer`, every frame in
      the smoke test; `AdjustTrajectory`, `RequestSpecialAnim`, `ProcessAi`, `ProcessMove`,
      `EvalAnimRootCallback`, `SetCharInst`). Near: `DefaultMoveMagnetism` 97% (folded
      `NuMtxCopy`), `UpdateAttack`/`GetDeathAnim`/`GetHitAnim` 88–89% (MSVC unrolls the
      anim loops 4x), `IsInvulnerable` 80%, `UpdateShield` 78%, `UpdateJump` 76%,
      `UpdateColliders` 75%; far: `GetFootPos` 69%, `GetMoveDirection2D` 53%, `GetFootMtx`
      32%, `ProcessBegin` 30% (a hidden-return call into a matrix row; unsolved).
      Identified but not added: the VuVec helpers `0x4055f0` (length²), `0x405660` (`*=`),
      `0x4056e0` (`+=`), `0x405710` (`-=`), `0x405790` (`VuMtx *=`), `0x4057b0` (transform),
      `0x405840` (the `DynoScene::RayCast` wrapper, 19 callers). Left: `GenericDamage`
      (stub), the constructor, `UpdateAnimState` and the other `Update*` (stubs),
      `Render`, the attacks, `0x404020`–`0x404860` (probably not creature.cpp's).

- [ ] `game/gameaiscript.cpp` part 3 (a Sonnet worker): 30 more actions written (there were
      54 action stubs, not 78): `VisorakSpawnPlayerNormal`, `VisorakWallMove` exact,
      `VisorakWebGlide` 99%, `PlayerFaceCreature` effective; `Defend` 96%,
      `MsgController`/`PrintToScreen` 95%, `OverrideAnim` 94%, `RestoreAnims`/`SetPath`
      92%, the rest 26–89% (functionally written). Left: 24 actions (stubs; the big ones
      `EngageOpponent`, `RoodakaMove`, `EngageShootable`, `FollowSpline`, `CreateCreatures`,
      `CreatureSet`, `MoveToLocator`, and `JumpAttack`, `ChargeAttack`, the Visorak/Bohrok
      attacks and launches, `StrafeAttack`(2), `SpinAround`, `CnxController`...);
      `FindDodgeLocation` `0x442410` (stub returning 0); the seven boss `Process` members
      (`0x410630`... stubs).
- [ ] `game/levelmgr.cpp` part 3 (a Sonnet worker): `ShootableSetManualDraw`,
      `ShootableManualDraw` exact; `Render`, `ProcessEvenWhenPaused`, `~LevelManager`
      identical under offsetmatch (hooked: `Render` 1,437 calls in the smoke test);
      `RenderContextMovement` 99%, `Process` 98%, `ResetShootable` 94%, `FindCheckpoints`
      92%, `FindPuzzles` 90%, `BeginLevel` 89%, `ShootableUpdateMtx` 77%, `RenderSkydome`
      75%, `RenderAbilityTrigger` 63%, `CalcLevelProgress` 61%. shootable.h's
      `EditorObject` has its real PC vtable. levelmgr.cpp reaches `Game` fields through
      `GAME_I`/`GAME_F` offset macros. Left (stubs): the shootable/puzzle/context/POI
      processing and rendering (`ProcessShootable` `0x47b7e0`, `ProcessPuzzles`,
      `ProcessContextMovement`, `RenderShootable`, `RenderPuzzle`, the halos...),
      `DayNightStuff`, `ProcessCustomFade`, `FindEdgeCollision`, `InitShootable`,
      `TriggerShootable`, `ProcessFaceOn3D`, `ResetPuzzle`, `Initialise`; `AmbSfxMgr`.

- [ ] `game/main.cpp` part 2 (a Sonnet worker): `InitSpecialMaterials`, `InitDebrisStuff`,
      `RenderPipWindow`, `MainLevelLoop` exact, `PlayLevel` effective (the smoke test starts
      the level through it; `DrawObj` 94%, 516 calls). Near: `PlayLevelFMV` 96%,
      `MainRender3d` 85% (registers). `OpenCmdFile` is written but unreferenced (a static:
      dropped until `SetOverrides` exists). `LevelFMV[3]` (`0x64ebcc`) was declared but
      never defined (lev.cpp); now a placeholder. `EdSystem` moved to edsubsys.h (edbase.h
      includes it). Left: `SetOverrides` (~70 string compares), `FogPalCalc` (its palette
      loop writes one past `FogPal[256]` `0x651988` in the original), `InitCharBase`,
      `ApplyFog`, `MainRenderFx`, `MainRender2d`, `ProcessScreenDump`, `NuMain`.
      Follow-up: its placeholders `0x64e24c`, `0x64e504`, `0x64e514`, `0x64e608`,
      `0x64ebcc`, `0x64ecc8` sit inside `Game`: fold them with the others.

- [ ] `game/player.cpp` part 3 (a Sonnet worker): `ActivateHUD`, `SetupMasksFromCheckpoint`,
      `GetNextCharacterSlot`/`GetPrevCharacterSlot` (gap functions) exact,
      `ResetToCheckpoint(char *, int)` effective (esi/edi swap). `0x4947d0` is the PS2's
      `CalcRanking(int level_no)` (85%). Near: `PickupCounter` 98%, `ProcessWeapons` 93%;
      far: `ProcessCheckpoints` 71%, `ProcessCharacters` 32% (the original puts most of a
      goto chain out of line). Left: the constructor/destructor (need `FPSPlayer`'s base
      and EH; `0x497a60`, `0x542720`), `VortexJump`, `ProcessRadiusChange`,
      `ProcessMegaJump`, the camera and movement functions, `0x48e9b0`; `0x48e950`–
      `0x48e980` look like inline vector helpers. Its placeholder `0x64e278` (the level
      ranking) is inside `Game`: fold it with the others.

- [ ] Near-miss pass 2026-11-25 (two Sonnet workers, the 95–99.9% list): 27 exact. Game
      code 20 (LevelManager's `RenderContextCamera`/`RenderCheckpoints`/
      `RenderCharDefAreas`, `ButtonWall::Load`, five actions, `RemoveTarget`,
      `NumTargetsWithinBounds`, `AddTheMask`, the profile's unlock readers, `AddOnceOnly`,
      `DayNightStuff::Render`, the resident managers' `ProcessEvenWhenPaused`...); engine 7
      (`DebrisProcessTriggers`, `MtxToQuat`, `AIScriptLoadAllPakFile`, `DebrisSetup2`,
      `WavReader::Open`, `edptlcbBounceMenu`, `AIRetreatFromDestination2`). Afterwards
      `CShopRoom::ProcessShelfMove(GAMEPAD *)` and `FindReflectionBoxes(Buffer,
      BufferEnd)` got their missing PS2 parameters (the original ends `ret 4`/`ret 8`) and
      are exact (`FindReflectionBoxes` also aligns `ReflectionAAMax` like `AAMin`).
      `DrawWeaponEffect` already had its three: its diff is x87 (`fstp s; fld t; fadd s`). The engine list was checked
      down to ~97.4% (`GUIMaker::DrawChar`); below that, unchecked.

- [ ] Near-miss pass 2, engine (a Sonnet worker, the 90–97.4% list): 9 exact
      (`fnGUILanguage`, `Action_FollowPath`, `Action_SetInterrupt`, `AIScriptLoadAll`: its
      parameter names were swapped and it read the wrong stack slots; `cbFogAdjNear`,
      `Action_FacePlayer`, `BallJoint::BallJoint`, `AICircle`, `Action_Circle`),
      `NuMtlCreateEx` effective, `GUIWindowOnEvent` 99%. ~50 of 150 covered; the diffs of
      ~60 more are in the worker's scratch (gone with the workspace); the ~40 below 95%
      were not inspected. Unsolved pattern in three: a curve call's result stored 0xc above
      the constant branch's slot (`NuGCutLocatorCalcMtx`, `NuGCutRigidCalcMtx`,
      `NuAnimCurve2SetApplyToMatrix`).
- [ ] Near-miss pass 2, game (a Sonnet worker, the 85–95% list): 9 exact
      (`xBulletNewBeam`, `MemStateWritePending`, `RandomInt`/`RandomFloat`: the original
      calls the CRT's `rand` `0x5b562a`, now a LIBRARY marker; `PirakaUnlockMenu`,
      `cbEdFogColour`, `Action_DamageCreature`, `GetHitAnim`...), effective:
      `GetDeathAnim`, `AddCutsceneInfo`, `LevelSetSelectedCompletion` (it calls
      `eduiItemToggleCreate`). ~20 of 70 examined; ~35 left (GAMEACT actions at 85–92%,
      creaturemgr, levelmgr's Find*/Process*).
- [ ] Near-miss pass 3, engine (a Sonnet worker, 85–96.5%, 177 functions): 15 exact
      (`DebrisPopulateInstance`, `AISysCharacterMovement`, `LevelEditor::LevelEditor`,
      `eduiGradPickRead`, `charbaseGetEntryAnims`, `AIScriptCopyConditions`,
      `AIScriptLoadPakFile`, `edrtlProcBurn`, the three `xActivate*POI`,
      `Action_NotifyStateChange`, `AIFormationFollow`, `NuFileClose`,
      `Action_FaceLocator`), 8 improved (`AISysProcessCharacter` 95%, `DynoTri::RayCast`
      95%, `RayCastTri` effective...). ~60 fixed by hand, ~25 given up (the pool-alloc
      inline in DynoScene/SphereGeom/RigidBody ~93%: the original keeps the free-list head
      in eax; `NuMtxInv`/`MtxInvertRigid` x87 tail), the large-diff rest not opened.
- [ ] Near-miss pass 3, game (a Sonnet worker, 103 functions at 85–99.9%): 15 exact
      (`KamikazeeCreatures`, `deathShockWave`, `CalcCreatureDifficulty`, `PickBlock`,
      `FindLevelProgress`, `LoadFunc`, `CUT_ResetCharacters`, `NewSeekHalfLife`,
      `VuVecTween`, `VuVecSplinePointSafe`, `SetCutsceneWait`, `FindActions`,
      `ProcessActions`, `cbEdMemWatch`, `Help::GenAbility`); three `.data` tunables found
      (`KAMIKAZEETIME` `0x5fa37c`, `LEGOBLOCKLIFT` `0x605834`, `ACTIONDAMAGE` `0x604ab8`).
      Unsolved: `inc [mem]` coming out as load/inc/store (`xJumpAnim`, `AddJiggy`).
- [ ] Near-miss pass 4, engine (a Sonnet worker, 319 functions at 80–99.9%): 6 exact (`xVel`,
      `AISysLoad`: missing STRING markers; `GUIWindow::Activate`, `EdInputContext::Update`,
      `GetManifoldTerrainEllipse`/`Sphere`: permuter), 6 improved (`GetManifoldTerrainConvex`
      99.6%...). Open: `AIScriptCopyState` 21% (the original takes `buff` in eax: a register
      argument a static parameter reorder doesn't move), the `NuAnimCurve2CalcValEx` result
      stored before `add esp` (five functions), `DebrisRenderToTarget`'s deferred `add esp`.
      The permuter queue stopped at `NewCast` (~12 of 86 left).
- [x] Fold the placeholder globals inside `Game` (a Sonnet worker, 2026-11-25): all 86 are
      `GameSystem` fields now (gamesys.h, every field offset-checked, `sizeof == 0xbd0`;
      the PC has the vptr first; anchors: `CurrentLevelFMV[3]` at 0xaf4 and the static
      `OldAnaloguePadData` right after the object at `0x64eca8`). The raw-offset macros
      (`GF`/`GFF`, `GAME_I`/`GAME_F`) are gone. 13 more exact. `DAT_0064e0xx` below
      `0x64e0d8` and `DAT_0064ecxx` from `0x64eca8` are other files' statics. Probable PS2
      names for fields still called `Field3c0`, `QuitFlag3c4`, `QuitFlag3c8`, `Field438`,
      `Field43c`, `TintStrength0`: `UsePaused`, `QuitGameOnLoad`, `WaitForGame`,
      `BusyLoading`, `InGameEngine`, `IntoLevelTime`. `TheProfile` had no placeholders
      inside it.

- [ ] `game/frontend.cpp` part 3 (a Sonnet worker): `ButtonWall::Init`,
      `FrontEnd::ProcessEvenWhenPaused`, `Render` (every frame in the smoke test), `Reset`
      (vtable slot 14), `operator*(float, VuVec &)` `0x439a10` exact; the shop:
      `CShopRoom::Process` 91%, `GetHintTextCost` 80%, `RenderPipWindow` 59%,
      `Initialise` 57%, `ProcessUpgrades` 54%, `Render` 26% (functionally complete).
      main.h's `BaseCamera` has its destructor, constructor (`0x403380`, camera.cpp's; a
      stub) and size 0x90. Left: FrontEnd's constructor `0x439910`, destructor `0x4371f0`
      and vtable `0x5caed0` (the constructor needs `PircsInfo` as a real `CutSceneInfo`),
      the room destructors, both `ProcessLinkUpWindow`s, `MapRoomStuff::Process`, the
      0x42f750 `MtxMul` helper (ecx/eax operands; ours is unmarked).

- [ ] `game/download.cpp` part 3 (a Sonnet worker): 21 more exact. The toy moves (`Recoil`,
      `Jump`, `JumpIdleToLand`, `Constract`, `Run`, `VortexJump`, `Hero`), `toyAnmBegin*`
      (`Idle`, `Run`, `Climb`, `Jump`, `Land`, `VortexJump`, `Hero`),
      `LoadFixToaMaterialScene`, six POI callbacks (`PoiToyBodyBitCallback` 5,746 calls in the
      smoke test). Effective: `LoadFixPirakaGoldMaterialScene`, `InitWeaponJoints` (literals
      reccmp names as addresses). Near: `toyMoveIdle` 88%, `LoadFixPirakaMaterialScene` 81%;
      far: `toyAnmBeginConstract` 66%, `RemapAnim` 36%, `UpdatePermCreatures` 32%. Left:
      `HoldWeaponTwoHands`, `WeaponJointFunc`, `DieExplode`, `ProcessDebugStuff` (stub),
      `DrawLinks`, `ProcessLink(s)`, `LookAt`, `DrawLaser`, `InitCharBaseToys` (needs the
      POI handlers `0x425ec0`, `0x425f60`, `0x425c60` footsteps, `0x429340`, `0x42ac20`),
      `0x423b20`.

- [ ] `game/GuiGame.cpp` part 1 (a Sonnet worker, below `0x460000`): 70 exact. GuiGame.o
      runs `0x454fe0`–`~0x464c60` (help.o's `Help::Initialise` follows;
      `0x454f60`–`0x455021` is GlobalAllocator's; `tools/objinfo.py GuiGame` mispairs it and
      Ghidra knows ~65 of its ~280 functions: boundaries by int3 padding). The registration
      code's push fn / push name pairs name ~265 callbacks. Done: the dialog text getters,
      the menu actions (`GUI_NewGame`, called by the smoke test's menu path, `GUI_LoadGame`,
      `GUI_ResumeGame`, `GUI_RestartLevel`...), `DrawPowerBar`, `PulseHeart`/
      `ProcessHeartPulse` (every frame), the status getters, the options getters/stores,
      the cheat toggles, the washer colours; `GUIMaker::GetTempTextBuffer` and the 9-argument
      `DrawBox` live here. Near/far (9): `GUI_MotionBlurProcess` 96%, the volume/adof
      `*Process` 60–66% (the original keeps its float temp in the dead argument slot),
      `GUI_GetCurrentInvert`/`Vibration`/`Widescreen` 13–43%, `GUI_SelectLanguage360` 69%,
      `GUI_GetFlagIcon` 72%. Left below `0x460000`: `InitGuiGame` `0x455080`, `0x4558c0`,
      `GUI_QuitLevel`, the lego counter and status icons `0x456490`–`0x456e50`,
      `DrawHealthIcon`, the HUD draw functions `0x457220`–`0x45a5d0`, the character and
      canister animations, `0x45b850`–, the unlock-room texts `0x45edc0`–`0x45f140`,
      `InitBossHearts` (stub `0x457180`), `0x458ca0` (stub).

- [x] `game/GenWeapon.cpp` (a Sonnet worker): all 43 functions, 26 more exact. GenWeapon.o
      runs `0x452620`–`0x454f2a` (objinfo's `0x452480` is the GameSystem constructor;
      `0x454f30`, 34 bytes setting `0x64ecc0`–`0x64ecd0`, is another file's). GenWeapon.h:
      `GenWeapon` (0x8e0, offset-checked), the full `weapattrib_s` (0x130; download.cpp's
      and gamesys.cpp's partial copies are gone), `WPNATTACKINFO`, the POI tracking effects.
      The smoke test runs `Process` (1,932 calls), `ProcessPoiTrackingEffects`, `Attack`.
      Effective: `Attack`, `PoiTendril`, `Process` (folded `NuMtxCopy`). Not exact: the
      constructor 79%, `MtxMul` `0x452620` 63% (register-argument static), `Render` 59%,
      `ProcessFire` 59%, `AddPoiTrackingEffect` 41%. `GenWeapon::CharInst` is never set on
      the PC (`Process` writes NULL). `DrawSpecialAlpha` `0x42b980` (a `jmp` thunk) is here.

- [ ] `game/GuiGame.cpp` part 2 (a Sonnet worker, `0x460000`–`0x464c60`; in GuiGame2.cpp for
      now: fold it into GuiGame.cpp once part 3 lands): 31 exact, among them both
      registration functions (`GUI_AddGameSpecificQueries` `0x462ab0`,
      `GUI_AddGameSpecificActions` `0x464360`; the smoke test's menus run through them)
      and the option/fade/credit/Piraka queries. Near: `GUI_GetToaStyle` 99.5%,
      `GetNewNumSilvCans`/`GoldCans` 98%, `GetHintCurrent` 96%; far (behave right):
      `GetKeyName`, the key queries 77%, `GetLevelInfo` 72%, `AI_PRINT` 66%, `MemCardText`,
      `GetShopHelp` 40%. Left: `GUI_DrawRadar` `0x461f30` (1.9 KB, stub),
      `GUI_DrawTextTicker` `0x463400` (3.9 KB, stub). It added 150 stubs for registered
      callbacks below `0x460000` (part 3's range): part 3's merge must delete each one it
      defines and point the tables at the real name. Check: gamesys.h's `SpinnerAngle`
      (0xcc) vs the new `SpinAngle` (0xd0) that `GUI_GetSpinnerAngle` advances; the Piraka
      unlock queries read `TheDownloadManager` +0x20 through a cast.

- [x] `game/creaturedata.cpp` (a Sonnet worker): 156 of 163 exact. creaturedata.o runs
      `0x416540`–`0x419ac2` (objinfo's start, `0x415e80`–`0x416510`, is boss `Process` code:
      `0x416180` is `Creature::VorahkProcess`); 15 POI callback thunks, `ReadCData`, the
      config parser callbacks and tables, `CreatureData`'s loaders, `AppDataParse`; the
      smoke test runs `xAttack*` (172 calls), `AppDataParse`, `GetID`. lev.h's
      `creaturedata_s` is complete (0x7a0, offset-checked; PC-only `IsFriendly` 0x2b0,
      `ChargeAttack` 0x730, `MoveFn` 0x760). Its three member-function tables are built by
      dynamic initialisers, as in the exe (pointer-to-member typedefs formed while
      `Creature` is incomplete: 16 bytes). Near: `xCollider` effective, `xEndCreature` 98%,
      `xJumpAnim` 97%, `xCreature` 85%, `AppDataAlloc` 67%, two callbacks 89% (callee folded
      into `0x49ef90`). tools/hook.py now maps unannotated functions in a stub file
      (`src/stubs/0xADDR.*`) to that address (folded aliases next to a STUB).

- [x] `game/help.cpp` and `game/jiggy.cpp` (a Sonnet worker): both complete, 15 exact.
      help.o `0x464c60`–`0x467180` (`Help`, vtable `0x5d26a8`, `TheHelp` `0x6509b8`, was a
      placeholder): `Initialise`, `Reset`, `Render` (every frame), the constructor exact;
      `GenAbility` 88% (an inlined VuVec copy: x/y through the x87, z/w as ints),
      `Process` 72%, `ProcessHints` 71% (6.5 KB, registers), the destructor 83% (vtable
      operand). jiggy.o `0x467180`–`0x467a3a` (`JiggyManager`, vtable `0x5d2a30`,
      `TheJiggyManager` `0x6509d4`): all exact but `AddJiggy` 89% and the destructor;
      `ExitLevel` is the exe-wide `this->Reset(); ret 8` at `0x48a020` (unannotated in
      jiggy.cpp). `0x48e960` `NormaliseRow` (static, 5 callers) is in jiggy.cpp.
      `0x467a40`/`0x467a70` write `Lev`/`CurrentLight`: lev.o's, unwritten.

- [ ] `game/LoadingScreen.cpp` part 3 (a Sonnet worker): 6 exact and 1 effective, the
      NewStatus screens: `NewStatusLevelBoss::Process`, the Gold/Silver canister and
      achievement `Init`/`Process`; near: `SilverCanisters::Render` 97%,
      `LegoCount::Process` 91%, the `SubProcess`es and `ProcessWibble` 66–83%,
      `Boss3D::Process` 72%, `GoldCanisters::Render` 71%, `Achievements::Render` 46%;
      `LoadingScreenLoop` 83%, `Boss3D::Init` 85%. LoadingScreen.cpp owns ~90 file globals
      (PS2-named; it took over guigame2's `TotalSilvCans`/`TotalGoldCans` placeholders as
      `NumSilverCanisters`/`NumGoldCanisters`). Left: `LoadingScreenLoop_MainIntro`
      `0x47faa0` (needs the LOADITEM table `0x604dec`), `NewStatusBoss3D::Render`,
      `DrawLoadingPiraka` (need charbase/CHARINST types), `LoadingScreenLoop_NewStatus`.
      gamesys.h's `pad_094` is the PS2's `LoadingScreenCurrentSlotA/B` (Game+0x94/0x98);
      `0x651928` is `LoadDebug`.

- [x] `game/camera.cpp` (a Sonnet worker): 9 of 16 exact, 2 effective. camera.o runs
      `0x402950`–`0x4038b0` (`0x402950` is `VuMtx::SetTrans`, `0x402980`–`0x4029a0` Thing's
      inline members, unmarked). camera.h: `BaseCamera : Thing` (0x90, vtable `0x5c7508`)
      and `Camera` (0x1f0, vtable `0x5c7578`); `CurrentCam` `0x63a2c8`, `GameCam`,
      `GameCam2` (main.cpp still calls the first two `DAT_0063a2c8`/`cc`: rename).
      `BaseCamera::Set` (7,655 calls in the smoke test), `SceneManager::SphereCast`
      `0x4029d0`, `WidescreenCode`, the constructors, `Reset` exact. Near: `Initialise`
      98%, `ProcessOnlyWhenPaused` 96% (folded `NuMtxCopy`), `UpdatePlayerCamera` 86%,
      `Process` 81%, `CalcPlayerCamera` 55%. things.h: `Thing`'s vtable `0x5c7498`, and
      `Thing::RemoveDependancies` returns 1 as the original's slot does (it returned 0;
      `RemoveDependanciesThings` ANDs the results).

- [ ] `game/GuiGame.cpp` part 3 (a Sonnet worker, below `0x460000`): 65 more exact
      (`InitGuiGame`, the HUD draw functions, the lego counter, the status icons, the
      character/canister animations, `PulseZamor`...; the worker stalled before its
      report, so the branch was merged as it stood). The merge reconciled part 2's 91
      placeholder stubs with the real functions (4 renamed in GuiGame2.cpp's tables; the
      three `GUI_GetRackColour*` are action-shaped, registered with a cast) and 20
      placeholder globals with GuiGame.cpp's and LoadingScreen.cpp's definitions;
      `GammaSlider`/`BrightSlider`/`ControlChanged`/`MemFlash`/`SilvTotal`/`GoldTotal`/
      `BarMoving` lost `static` (GuiGame2.cpp uses them), `BarState` is LoadingScreen's
      `LegoFinishedCounting` (0x651938); `Profile::FindMemCardSlot` `0x49aa30` moved into
      profile.cpp. Part 4 (a Sonnet worker) folded GuiGame2.cpp into GuiGame.cpp
      (`GUI_GetPirakaUnlock3dA/B/C` need `#pragma inline_depth(0)` in the merged file) and
      wrote 34 more callbacks (28 exact: the cheat/shop/level-price/options getters,
      `ChangeKey`, `DrawCurSelImage`, `LaserMenu`, `TintDeathDraw`...). Part 5 wrote 14 more
      (`StartButtonOnly`, `DrawZamorSphereStatus`, `AcceptControls` exact;
      `DrawMaskIcons`/`DrawZamorSphere` 99.4%, `DrawMaskBar` 98%, `DrawTempIcon`/
      `WaitForKeyPress` 95%, `DrawBossHealthIcon` 93%, `DrawTempNeedle` 80%,
      `DrawHealthBar` 73%, `DrawGoldModeBar` 66%, `DrawHealthIcon` 56%, `WordWrap` 54%);
      `0x6507d8` is `ControlTaken[23]` (the placeholder at `0x6507d9` was off by one). Part 6
      (a Sonnet worker): `ControlCodeHandler` (the tooltip prescan) and `ProcessStatusScr`
      (the status screen's unlock state machine) exact, six option getters/processes exact
      (`GUI_GetCurrentInvert`/`Vibration`/`Widescreen`, the SFX/music/ADOF `*Process`);
      `GUI_DrawRadar` 38% (frame layout), `StatusMaskIcon` 70%, `DrawTempNeedle` 91%.
      creature.h's `RadarManager` has `Blips`, `radarMap`; gamesys.h `AchievmentsUnlocked`
      0x1d4, `LevelsUnlocked` 0x2a4. Left (stubs): `DrawMaskCan` `0x459cc0`,
      `GUI_DrawTextTicker` `0x463400`.

- [ ] `game/creature.cpp` part 3 (a Sonnet worker): 15 more exact, the `Poi*` members
      (`PoiAttackSrc`, `PoiObject`, `PoiTarget`, `PoiCollider`, `PoiTurn`, `PoiAttack`...),
      `SetInvulnerability`, `NidhikiMove`, `UpdateHiddenNode`, `FootstepPoiCB`, and
      `SceneManager::RayCast` `0x405840` (the Dyno ray wrapper, 4,783 calls in the smoke
      test). The POI structs moved into creature.h. Partial: `NidhikiMoveAnim` 87%,
      `UpdateTargVel` 80%, `DefaultMoveAnim` 69%, `UpdateWeapon` 67%, `VuMtxMul` `0x405430`
      63% (register static: ecx/eax + stack), `UpdateHitTargets` 55%, `VuVecMtxTransform`
      `0x4057b0` 52%, `UpdateConstraction` 52%, `EvalAnimRoot`/`RoodakaMoveAnim` 48%,
      `UpdateGlass` 47%. Left: the boss `Process` members, `ChooseOpponent`,
      `GenericDamage`, `GetShieldMtx`, `UpdateAiJump`/`AiPad`/`TerrChar`/`AnimState`,
      `DefaultAttack`, `SweepAttack`, `NewDefaultMove`, `RoodakaMove`, the constructor,
      `Render`; `Creature::Target` is still a `char[0x60]` cast to `TargetInfo`.

- [x] `game/WeaponArc.cpp` (a Sonnet worker): written, 9 exact. WeaponArc.o runs
      `0x4ad8e0`–`0x4afea5` (`RotateYStatic` `0x4afeb0` and `RotateZStatic` are
      WeaponManager.o's; `0x4ad5f0`–`0x4ad8c0` is another file's). WeaponArc.h:
      `ArcTarget`, `ArcTargetList`, `WaterArc` (0x390), `WaterWeaponArc` (0x1d60, vtable
      `0x5d8c20`; no offset checks yet). `WaterWeaponArc::Process`/`Render` run every frame
      in the smoke test. Near: `WaterArc::Process` 98% (the order of a three-term squared
      sum), `FindTargets` 96%; far: `WaterArc::Render` 68% (one more copy in the position
      chain). VuVec.h's empty `VuVec()` has its out-of-line copy marked (`0x48b330`, the
      one the vector constructor iterator calls). `CALCPOW_0_01f`/`02f`/`04f` (`0x69a854`,
      `0x69a858`, `0x69a9d0`, the last a guess) are stubs: support.cpp's to define.

- [ ] `game/gameaiscript.cpp` part 4 (a Sonnet worker): 19 of the last 24 actions written,
      `RoodakaEngageOpponent` exact; `GetLocatorFromGroup` 92%, `FollowSpline` 84%,
      `MoveToLocator` 77%, the rest 25–75% (register allocation; functionally written).
      Left (stubs): `RoodakaMove` `0x445090`, `EngageShootable` `0x43ea50`,
      `EngageOpponent` `0x43e120`. Part 5 brought `FindDodgeLocation` `0x442410` in
      (89%, a static taking `cr` in eax) with `Action_Dodge` at 97% (it reads the
      creature's own AI packet, `CREATURE_AI(cr)->mover`/`pathinfo`, not `ai`'s), and wrote
      `CnxController` 98%, `CreateCreatures` 84%, `CreatureSet` 53%; aisys.h has
      `AIPATHCNXCONTROLLER`, gameai.h the real `AiLocatorGroup`. The `0x6009dc`–`0x600a04` floats are the
      file's .data tunables; `0x3612300 + 4n` reads are `NuTrigTable[n]`.

- [ ] `game/levelmgr.cpp` part 4 (a Sonnet worker): `ProcessPuzzleSfx`, `RenderPuzzleSfx`,
      `InitShootable` exact; `RenderHalo`, `RenderHaloColumn` effective (folded
      `NuMtxCopy`); `ProcessMagnet` 97% (a static-init guard flag `0x651830`),
      `ProcessPointsOfInterest` 91%, `ProcessPuzzles` 55%, `ProcessContextMovement` 36%
      (functionally right). lev.h: `PUZZLESEGMENT` starts with a real `TargetInfo`. New
      stubs: the 1.8–2.1 KB `PuzzleSegmentInProgress`/`Completed`/`WaitingToStart`
      (`0x47a9c0`, `0x47c5d0`, `0x47ccc0`). Left: `ProcessShootable`, `RenderShootable`,
      `RenderPuzzle`, `DayNightStuff`, `ProcessCustomFade`, `FindEdgeCollision`,
      `TriggerShootable`, `ProcessFaceOn3D`, `ResetPuzzle`, `Initialise`, the constructor,
      the part 3 near-misses.

- [ ] `game/player.cpp` part 4 (a Sonnet worker): 12 more exact (`VortexJump`,
      `ProcessRadiusChange`, `ProcessMegaJump`, `TintWindowActivate`, `ProcessLookLimits`,
      `ProcessCrouchAim`, `ProcessHealthBar`, `GetHealthNormalised`, `ProcessPrediction`,
      `ProcessCharInst` (every frame), `FreeWeaponsAndFace` `0x497a60` (name ours, the
      destructor's helper), `ProcessFreeLook` 99.7% (an unnamed `TheProfile` operand));
      `ResetCharacterSlots` `0x48e9b0` effective, `CalcCameraMtx` 97.5% (folded
      `NuMtxCopy`), `GetPredictedPosition` 52%. Left: `ProcessAutoLook`, `Terrain`,
      `ProcessTarget`, `ProcessMove`, `ProcessContextMovement`, `ProcessZoom(Drift)`,
      `ProcessHitZone`, `Jump`, `ProcessMasks`, `0x492e50` (mask reorder); the
      constructor/destructor need `FPSPlayer : Thing, Creature` (Creature at +0x10) for EH:
      player.h is flat; `0x48e950`/`0x48e960`/`0x48e980` are register-convention helpers.

- [ ] `game/WeaponManager.cpp` part 3 (a Sonnet worker): the last stubs replaced.
      `DamageTarget` `0x4b34f0` exact; `FireBullet` 56% and `ProcessBullets` 50% written
      (functionally; frames/registers differ), `BulletComplexMove` 33% to 79%. WeaponManager.h
      has `VuMtxAt : VuMtx` (the identity-plus-translation constructor, `0x419ad0`, kept out
      of VuVec.h: a constructor on `VuMtx` shifted the GetManifoldTerrain* matches). Raw
      offsets left: the player's `TargetInfo` (`DAT_00652cbc` +0x890), the firing creature's
      +0x10/+0x604/+0x6c0/+0x6d0/+0x710. New stub: `SceneManager::AddShockWave(int Id, ...)`
      `0x4a0810`.

- [ ] `game/frontend.cpp` part 4 (a Sonnet worker): FrontEnd's constructor `0x439910` (ran in
      the smoke test) and destructor `0x4371f0` exact, the deleting thunk `0x4388f0`
      byte-identical, vtable `0x5caed0` marked (35% only because the inherited Thing slots
      are unannotated); the room destructors (`~ButtonWall`, `~UnlockRoomStuff`,
      `~CShopRoom`) exact; `ButtonWall::ProcessLinkUpWindow` 97%,
      `CShopRoom::ProcessLinkUpWindow` 92%. main.h: `PIPWINDOWREQ`, `PicInPic`,
      `ThePicInPic` (`0x6055e8`; `RequestPipWindow` `0x489d20` is a stub). cutscn.h:
      `CSListHdr()`/`CutSceneInfo()` constructors with `if (this != NULL)`; `PircsInfo` is a
      real `CutSceneInfo`. Left: `MapRoomStuff::Process` `0x4305f0` (3.6 KB, stub), the
      `0x42f750` `MtxMul` helper, `CShopRoom::Process` 91%, `GetHintTextCost` 80%.

- [ ] `game/creaturemgr.cpp` part 3 (a Sonnet worker): every stub replaced. Exact:
      `NewCreature` `0x41ab60` (a PC-only allocator helper; ran in the smoke test),
      `AddDynamicCreature`, `SpawnList::Add` `0x41aa80`, `CreatureSounds::AttachSounds`
      (`NuMemMove`). Written: `ProcessPush` 84%, `ManageAICreatures` 61% (functionally
      complete), `AddDynamicSplineCreature` 61%, the three LOS functions 32–40% (the
      original's direction-vector temporaries; frame 0x84 vs 0x54). creature.h: a class
      `operator new` (from `CreatureList::memblk`, cleared), `PushVec : VuVec` (the
      out-of-line `-=` `0x405710`), named fields with checks. New stubs for the creature's
      constructor `0x40ee60`, `ResetDynamicCreature`, `CreatureList::Add`,
      `ApplyContactDamage`, `ManageAiState`, `ResetAICreature`. Left: the part 2
      near-misses; raw FPSPlayer/LevelManager offsets.

- [x] `game/effectsmgr.cpp` (a Sonnet worker): 28 exact, 2 effective. effectsmgr.o runs
      `0x42db00`–`0x42f745` (`0x42f750` `MtxMul` is frontend.o's, `0x42dad0` editor.o's).
      effectsmgr.h: `EffectsManager` (vtable `0x5ca160`, offset-checked), `SquiggleMgr`,
      `Squiggle`, `PlasmaMgr`, `Plasma`; `TheEffectsManager` replaces the `DAT_0064d410`
      placeholder everywhere. `Process`, `PostRender`, `ProcessEvenWhenPaused` run every frame
      in the smoke test. `LoadBulletCutscenes`/`LoadBulletNameCutscenes` were the two
      `AddtoWeaponVFXLoadList` overloads. Near: `SquiggleMgr::Add` 96%, `Squiggle::Process`
      93%, `InitEffectMtls` 87%, `PlasmaMgr::IsPlasmaCutscene` 84%, `PlasmaMgr::Process` 79%
      (alignment pad). `~EffectsManager` `0x42f240` needs an out-of-line `Thing::~Thing`
      (`0x402980`; `0x4a1530` has the same shape): things.h inlines it now.
- [x] `game/editor.cpp` (a Sonnet worker): editor.o `0x42b990`–`0x42daf6` written, ~27
      exact (the message/part/effect/cut-scene controls, `EdShootableHelper`,
      `InitEditorClasses` 4.5 KB, the `EditorObject`/`EdClassInterface`/`StaticPoolAllocator`
      vtable bodies, `MemoryManager::PoolAlloc`). New edobject.h (`EditorObject`, vtable
      `0x5c9b58`), edclassiface.h, edshootable.h (a light header: edbase.h's `CStack`
      clashes with guimaker.h's); `edShootableHelper` `0x64d400`, `GlobalMemory` `0x61a740`;
      LIBRARY markers for the eh vector constructor/destructor iterators. Partial:
      `EdShootable::EdShootable` 79%, `~SpecialInstance` 60%, `CreateObject<EdShootable>` 46%
      (the original null-checks `this` for a second base: unsolved).

- [ ] `game/debug.cpp` (a Sonnet worker): debug.o `0x421910`–`0x423b20` (`0x421500`–`0x4218b0`
      are cutscn.o's). 10 exact: `DebugSupport::Reset`/`Initialise`/`BeginLevel`/`Draw`,
      `DrawLine_Now`, the debug cameras (`DbugCamera2`, vtable `0x5c9528`). `GameDebug`
      (`0x64cdc8`) is a real `DebugSupport` now (debug.h, offset-checked; it moved out of
      gamesys.h), replacing the `DAT_0064cdd0`/`cdd4`/`ce34` placeholders with its fields.
      `Process` 86%, `DrawSphere_Now` 65%. Left: `DrawDebugDraw` `0x421ec0` (6.4 KB; a
      `// STUB` in debug.cpp, which keeps the static draw helpers emitted).

- [ ] `game/pickup.cpp` part 3 (a Sonnet worker): 6 more exact (`ExitLevel`, `LoadLevelData`,
      `LegoPickupScreen::Init`/`Render`, `ProcessLegoPickupScreen` (every frame),
      `GenerateDynamicEllipseEmitBitsWithLimit`); near: `GenerateDynamicEllipse` 98%, the
      constructor 96% (folded vector-iterator names), `DynDebris::Init` 96%,
      `LegoPickupScreen::Process` 86%, `Render` 79%, `Slot30` 62%, `CalcFaceMtx` 50%; the
      static helpers `0x489db0`/`0x489e00` 0%. Left: `Process` `0x48df50` (stub), `Find`,
      `GenerateDynamicEllipse_` `0x48d630`, `RenderMask`, `RenderStaticLegoBlock`, the launch
      functions `0x48d2a0`/`0x48c8f0`.
- [ ] `game/download.cpp` part 4 (a Sonnet worker): 12 more exact (`ToyFootstepPoiCB`, the
      wrist-link and spine-link POI callbacks, `PoiToyIdleCameraCB`, `SetIdleCamMtx`,
      `InitCharBaseToys`, `WeaponResidentManager::RenderCharInst`/`MoveFire`,
      `FaceResidentManager::ProcessCharInst`, `DownloadBGPostRequest`), `DirectLoadPiraka`
      effective; `SceneManager::GetTerrain` `0x49fc30` exact in a new scenemgr.cpp. Near:
      `MtxMul` `0x423b20` 88% (same code as GenWeapon's `0x452620`), `Toy::ProcessCharInst`
      85%, `MtxInvTransform` 81% (we tail-call `TidyMtx`), `ProcessAnims` 66%. Left:
      `HoldWeaponTwoHands`, `WeaponJointFunc`, `DieExplode`, `ProcessDebugStuff` (stub),
      `LookAt`, `DrawLaser`, `DrawLinks`, `ProcessLink(s)`, the Spine/Face/Toy
      `RenderCharInst`; the LookAt/DrawLaser statics `0x64ce88`–`0x64cec4` are mapped in
      the worker's report (not defined yet).

- [ ] `game/cutscn.cpp` part 3 (a Sonnet worker): the VFX cutscene callbacks the effects
      manager registers (`fnGetCutsceneInfo`/`Name`, `fnGetNumCutscenes`,
      `fnRequestCutscene`) and `CUT_SFXUpdate` exact, `CUT_EvalCharacter` effective;
      `CUT_DrawCharacter` 64% (frame 0x1a4 vs 0x1b4), its static `MulMtx` `0x41d750` 66%
      (ecx/eax register arguments; the sum order). `CutMtxArray` `0x648c80`. Left: the
      `CutSceneManager` constructor `0x421780`, the `0x4218b0` stub (`LoadWeaponCutscenes`,
      name unchecked), the near-misses from part 2.

- [ ] `game/target.cpp` part 3 (a Sonnet worker): every function now has code.
      `TargetMightBeTargetable` exact; `Render` `0x4a8a60` 67% (the original copies
      `*Target->Min` through two more temporaries), `FindBestTarget` `0x4a7510` 44%
      (functionally complete; stack offsets and scheduling), `HitTargetElectric` 44% (frame
      now 0x154 like the original), `HitTarget` 36%. New stubs (PS2 names):
      `FPSPlayer::RemoveTargetIdRef` `0x493e60`, `LevelManager::ShootableIsGeomMine`
      `0x4758e0`, `GetPointOfInterest` `0x4738d0`.

- [ ] `game/creature_*.cpp` (the boss creatures; creature.cpp part 4, a Sonnet worker): one
      file per boss as on the PS2 (brutaka, rahkshi, nidhiki, panrahk, lerahk, sidorak,
      vorahk) plus creatureboss.h/.cpp (`BossDamageMessage` `0x412230`: the PC folded the
      seven copies). 89 functions, ~47 exact or effective (37 new exact), the rest 45–98%
      (register allocation; the `__asm` magnitude gives the Process functions an ebp frame).
      The boss helpers start at `0x40fc70` (Brutaka's). The stubs at `0x4112e0` and
      `0x413d70` had the names swapped: `0x4112e0` is `RahkshiProcess`, `0x413d70`
      `LerahkProcess`. `CurrentBoss` `0x63fd18` (was `DAT_0063fd18`). Left: `RoodakaMove`
      `0x414200` (stub), `RoodakaMoveAnim` 48%. The matrix-helper unit made
      `VuVecMtxTransform` `0x4057b0` exact (the original's is non-static: stack arguments)
      but couldn't reach the sum order of the six register-argument helpers (`0x41d750`,
      `0x423b20`, `0x452620`, `0x489e00`, `0x489db0`, `0x405430`): a beam search over sum
      forms and term orders tops out at 95 of 111 tokens for `0x423b20`.

- [ ] `game/levelmgr.cpp` part 5 (a Sonnet worker): `ProcessCustomFade` exact,
      `ProcessFaceOn3D` 47% (the original keeps the argument in ebx, the player in eax);
      new AmbSounds.cpp: `AmbSfxMgr::Process`, `ProcessEvenWhenPaused`, `DetachSound`
      `0x4019f0` exact (`Display` `0x4010c0`, `CheckSplines` `0x4014a0` stubs). Left:
      `RenderPuzzle`, `ResetPuzzle`, `ProcessShootable`, `RenderShootable`,
      `TriggerShootable`, `Initialise`, `FindEdgeCollision`, `DayNightStuff`, the three
      PuzzleSegment functions, the constructor, the near-misses. `DAT_006509e8` is a
      `leveldata_s *`; LevelManager 0x21d8/0x21dc are `MagnetFadeVal`/`MagnetFadeMode`.

- [ ] `game/main.cpp` part 3 (a Sonnet worker): 7 more exact (`InitCharBase`, `cbPlayVideo`,
      `PlayFMV`, `LoadLevelFn`, `MainRenderFx`, `MainRender2d`, `ProcessScreenDump`);
      `ApplyFog` 92% (only function-static operands reccmp names `<OFFSET>`), `FogPalCalc`
      9% (semantics right, keeps the one-past-the-end write). gamesys.h: the motion-blur,
      DOF, rain and tint fields (`MotionBlurEnabled`/`ShutterSpeed` overlay `MouseLook`/
      `MouseSensitivity` as unions). Left: `SetOverrides`, `NuMain`, `MainRender3d` 85%,
      `0x4877f0`, `LoadTCRStrings` `0x487d50`, `LoadStartFn` `0x488020` (stub), the FMV
      wrappers `0x4885b0`–`0x488690`, `MainProcessFrame` `0x4886c0` (stub), `0x4897c0`, the
      PicInPic methods `0x489aa0`–`0x489be0`. main.cpp has a local one-method
      `class LevelEditor` (edcontrol.h's `MemoryBuffer`/`CStack` clash with the game's).
- [ ] `game/player.cpp` part 5 (a Sonnet worker): `ProcessZoomDrift`, `ProcessCheckpoints`,
      `CalcRanking` exact (the first two every frame); `RotateMasksTo` `0x492e50` 98% (name
      ours), `Jump` 87%, `ProcessMasks` 41%. Left: `ProcessAutoLook`, `Terrain`,
      `ProcessTarget`, `ProcessMove`, `ProcessContextMovement`, `ProcessZoom`,
      `ProcessHitZone` (stub `0x492490`), the constructor/destructor; `ProcessCharacters`
      31%, `GetPredictedPosition` 52%.

- [ ] `game/terrchar.cpp` part 2 (a Sonnet worker): `ProcessBegin` `0x4a9b20` (58%; it
      inlines `SceneManager::RayCast` as a `__forceinline` copy), `SimpleTerrCast` `0x4aaa70`
      63%, `DebugSimpleTerrCast` `0x4aa4c0` 57% written (stack layout/registers); terrchar.cpp's
      local `SceneManager` view is folded into scenemgr.h. Left: `Move` `0x4aaea0`; `SetPos`
      97.5% / `SetMtx` 95% (folded `NuMtxCopy` only).

- [ ] `game/gameai.cpp` (a Sonnet worker): gameai.o `0x439a60`–`0x43cb3b`; 37 of 51 exact
      (`GameAI`: vtable `0x5cb220`, size 0x1570, constructor, `LoadLevelData`, `Process`,
      `Display` (every frame in the smoke test), `Reset`, `RemapCreatureId`,
      `AssignSplinePath`, the AI callbacks; `AiLocatorGroupSys`/`AiLocatorGroup`; the path
      connection controller system), 11 partial (29–93%). Left (stubs):
      `GlobalCharacterRender` `0x43a560`, `MidSpecialMove` `0x43ac50`,
      `PreparingForSpecialMove` `0x43bd00` (statics in the original). `AIPathCnxControlSysReset`
      clears 0xb4 bytes at 0x18-byte list headers in the original (kept). The merge named
      Game+0x5a4/0x5a8 `DontUsePakFile`/`OnlyUsePakFile` (command-line switches both
      charbase and the AI system read; the workers had called them Char*/Ai*); `CmdLineLevel`
      Game+0x670.

- [ ] `game/LoadingScreen.cpp` part 4 (a Sonnet worker): `LoadingScreenLoop` 83% to effective
      (`DAT_006518d8` is volatile), `GoldCanisters::Render` 94%, `LoadingScreenLoop_MainIntro`
      `0x47faa0` 88% and `NewStatusBoss3D::Render` 56% written; `MtxMul` `0x47f420` 88% (the
      matrix-helper sum order again). The LOADITEM intro table (`CurrentLoadItem` `0x604dec`,
      `LoadOrder_PC` `0x605160`). `LoadMtx`'s empty constructor is an `/alternatename` alias
      of VuVec's (`0x48b330`, folded in the original; a body in the same file would drop the
      vector-constructor-iterator call). The merge pointed the intro's four cleared globals
      at GuiGame's `TooltipIcon*` (`0x65081c`–`0x650828`). Left: `DrawLoadingPiraka`
      `0x481880`, `LoadingScreenLoop_NewStatus` `0x4841e0`, the near-misses.
- [ ] `game/creature.cpp` part 5 (a Sonnet worker): 8 more exact (`CreatureList::Add`,
      `ApplyContactDamage`, `GetAimDirection`, `ManageAiState`, `HitTargetDamage`, the two
      damage callbacks, `ProcessShieldHit` (names ours for the unnamed four)); written:
      `ResetAICreature` 97%, `TargetDamage` 92%, `CanSeeOpponent` 86%, the constructor 75%,
      `GenericDamage` 74%, `UpdateTerrChar` 72%, `UpdateAiPad` 69%, `ResetDynamicCreature`
      65%, `ChooseOpponent` 62%, `FindHiddenNode` 53%, `CheckFeetInWater` 38%,
      `GetShieldMtx` 36%; `UpdateWeapon` 80% (`#pragma pointers_to_members(full_generality,
      multiple_inheritance)` before the first `struct Creature;`). aicreat.h: `AICREATURE`,
      `AILOCATOR`. Left: `UpdateAiJump`, `UpdateAnimState`, `DefaultAttack`, `SweepAttack`,
      `NewDefaultMove`, `Render` `0x40b210`, `GenerateLegoParts` `0x40d5e0` (stub), the
      near-misses, `0x404020`–`0x404860`.

- [ ] `game/pickup.cpp` part 4 (a Sonnet worker): `RenderMask` exact; written:
      `GenerateDynamicEllipse_` 94%, `PickBlock(LEGOSTATIC *)` `0x48c8f0` 91%,
      `LaunchDynLegoBlock` `0x48d2a0` 69%, `RenderStaticLegoBlock` 68%. `Reset` is 68% on a
      fresh build (the 92% noted for part 2 was stale). pickup.h: `ZamorTimer`,
      `ZamorScale[32]`/`ZamorOffset[32]` (placeholder names), `BossMaskSpecial`. Left: `Find`
      `0x48b570` (2.3 KB) and `Process` `0x48df50` (2.5 KB, raycasts), both stubs;
      `ProcessZamorSpheres` `0x48aea0`; the near-misses.

- [ ] `game/gameaiscript.cpp` part 6 (a Sonnet worker): no action stubs left. Written:
      `EngageShootable` 95%, `EngageOpponent` 81%, `RoodakaMove` 76% (frame 0x64 vs 0x54);
      `ScaleVec` `0x43cb60` exact (non-static: stack arguments), `IsCutScenePlaying` 67% to
      exact; `CnxController` 99%, `GetLocatorFromGroup` 94%. `FloorF` `0x43cb40` is the same
      code as the original but 83%: `0x5b5500` is the CRT's `floor` (now a LIBRARY marker),
      and reccmp ties that name to the C++ `floor(float)` overload our build also emits.
      Left: `CanReachPlayer` 32%, `FollowSpline` 84%, `CreateCreatures` 84%, `Dodge` 97%.

- [ ] `game/download.cpp` part 5 (a Sonnet worker): everything but `ProcessDebugStuff`
      (stub, a debug menu) has code. Exact: `SpineResidentManager::ProcessLinks`,
      `ExtraJointCB` `0x426490` and `WeaponJointCB` `0x429400` (names ours; Ghidra missed
      both; 3–4k calls in the smoke test), `VuVecMagOut` `0x48e980` (an out-of-line
      `Magnitude`); `DieExplode` 99.5%, Face `RenderCharInst` 92%; 32–82%: Toy
      `RenderCharInst`, `WeaponJointFunc`, `DrawLinks`, `LookAt`, Spine `RenderCharInst`,
      `DrawLaser`, `ProcessLink`, `HoldWeaponTwoHands`. Follow-up: charbase.h's `charinst_s`
      is 0x14 off before its 0x1e0 field (Toy `RenderCharInst` uses a raw cast).

- [ ] Game near-miss pass 4 (a Sonnet worker, 150 functions at 85–99.9%, the top ~60 worked):
      5 exact (`Brutaka_Hide`, `GUI_GetHintCurrent`, `GetCharacterGoalSpeed` (the two speed
      cases were swapped), `cbEdWeaponList`, `CanSeeOpponent`), `GUI_ToggleWidescreen`
      effective; 43 already effective. The six boss `*Process` functions (83–87%, an `ebp`
      frame) were then fixed by hand to 99.1–99.6%, five of them effective: the magnitude
      is an inline function holding the asm (`BossVecMagnitude`), and the cinematic test an
      inline function returning 1/0 (`BossCinematic`). Left in them: the `Difficulty` store
      scheduled after `CurrentBoss`'s. `Sidorak_ProcessConstraction`'s marker was on the
      previous function's jump table (`0x415060`; the code starts at `0x415070`): 88% to 98%,
      and `Sidorak_ProcessPreConstraction` exact. Open: the five `*_ProcessConstraction`s
      (89–98%) send the message test's `jp` to the last `ret` where the original's goes to
      the one after the `health < 1` block (an early `return`, `!=` with an early return and
      `health >= 1` first don't do it); the five `TauntOpponent`s (89%) are a register
      shuffle. Not reached: below ~85.7%.

- [ ] `game/creature.cpp` part 6 (a Sonnet worker): 9 more exact (`GetPredictedTargetPos`,
      `AdjustTargetPos`, `LimitTrajectory`, `JointLookAtCallback`, the four `CreatureList`
      loops (`Render`, `PostRender`, `PostFxRender`, `Display`),
      `SetTargetFlyingHeightAboveGround`); written: `SetTargetFlyingHeight` 74%,
      `UpdateAiJump` 67%, `Render` `0x40b210` 58%, `UpdateAnimState` 55%,
      `MovePhysicsShadow` 54%, `DefaultAttack`/`SweepAttack` 52%, `NewDefaultMove` 47%,
      `GenerateLegoParts` 28%. creature.h: `InvulnerableMtx` 0xe50 (the old `ShieldOffset`
      was its translation row), `TargetMtx` 0x8e0, jump/flying fields; aicreat.h: partial
      AIPATH structs. Globals: `EvalMtxBuffer[512]` `0x640610`, `BadJumpPos` `0x648610`.
      New stubs: `JointLookAt` `0x40a210` (2.6 KB), `Display` `0x40bd30` (debug overlay),
      `SetShadow` `0x40af80`, `PostRender` `0x40b990` (name a guess),
      `TerrainCharacter::Move` `0x4aaea0` (4.6 KB, terrchar.cpp). Left: those, the
      near-misses, `0x404020`–`0x404860`.

- [ ] `game/levelmgr.cpp` part 6 (a Sonnet worker): 6 more exact (`Initialise`, the
      constructor `0x47f310` (VTABLE `0x5d3a90`), `DayNightStuff::RenderTints`,
      `ShootableIsGeomMine`, `ResetShootable()` `0x478ff0`, `~LevelManager`);
      `ShootableUpdateMtx` 97% (folded `NuMtxCopy` only); written: `AmbSfxMgr::Display` 90%,
      `ResetShootable(SHOOTABLE *)` `0x478d00` 81% (the old marker at `0x475370` is
      `ShootableResetDrawPos`), `DayNightStuff::CheckSplines` 75%, `AmbSfxMgr::CheckSplines`
      71%, `GetPointOfInterest` 66%, `ResetPuzzle` 66%, `RenderShootable` 65%,
      `DayNightStuff::Process` 56%, `RenderPuzzle` 55%. Still stubs: `ProcessShootable`,
      `TriggerShootable`, `FindEdgeCollision`, the three `PuzzleSegment*` (2–3 KB each), and
      new ones in the object: `FindPuzzleCutscenes` `0x478640`, `FindContextMovement`
      `0x4772c0`, `FindShootable` `0x47e9f0`, `FindAbilityTrigger` `0x47a020`,
      `ResetPuzzleSegmentLocators` `0x478110`, `AmbSfxMgr::Init` `0x401a70` and `FindSplines`
      `0x4013a0`.

- [ ] `game/player.cpp` part 6 (a Sonnet worker): `SetupCharacterFromSlot`,
      `RemoveTargetIdRef` (163 bytes), `FaceInfo::beginIdle` `0x4946e0` and `InitOnce`
      `0x494760` exact, `InitCharacters` `0x494b20` effective; `ProcessHitZone` 77%,
      `Initialise` 73% (it runs at level start; the default smoke test hooks matched code
      only, so it first ran in the game with `hook.py --also` on 2026-11-26: the level loads). GenWeapon.h: the
      level-buffer `operator new(size, clear)`. Open: the name of `DAT_00652cb8` (the HUD
      material). Left: the constructor/destructor, `ProcessAutoLook`, `Terrain`,
      `ProcessTarget`, `ProcessMove`, `ProcessContextMovement`, `ProcessZoom`, the
      near-misses.

- [ ] Boss near-miss pass (a Sonnet worker): 6 exact (`Vorahk_ProcessStairs`,
      `Vorahk_MoveToLocator`, `Vorahk_ProcessPreConstraction` (a `switch` with a call per
      case), `BossDamageMessage`, `Lerahk_Wait`, `Nidhiki_ProcessPreConstraction`); the
      seven `*_AttackOpponent` from 50–70% to 91–94% (`VuVec facing(*row)`, a `VuVec *` to
      the opponent's position, the short-range block first; open: a hoisted zero in `edi` in
      the last block); `RoodakaMove` `0x414200` 82% in the new creature_roodaka.cpp (stack
      slots; the statics `0x6488c0`–`c8` are named by guess). Gave up: the five
      `*_TauntOpponent` (a register shuffle; permute exhausted), `PoiAttackMidPtCallback` and
      `SetShieldEffectCallback` 89% (the original calls an ICF-folded copy), `xCreature(1)`
      85%. Follow-up: move `RoodakaMoveAnim` `0x4141a0` (48%) from creature.cpp into
      creature_roodaka.cpp.

- [ ] `game/levelmgr.cpp` part 7 (a Sonnet worker): `AmbSfxMgr::Init` exact,
      `PuzzleSegmentInProgress` 99.6%, `AmbSfxMgr::FindSplines` 94%, `FindContextMovement`
      83%; 50–59%: `FindPuzzleCutscenes`, `FindShootable`, `PuzzleSegmentCompleted`,
      `FindAbilityTrigger`, `ResetPuzzleSegmentLocators` (a zero kept in `ebx` where the
      original uses immediates and `test`). Still stubs: `PuzzleSegmentWaitingToStart`,
      `ProcessShootable`, `TriggerShootable`, `FindEdgeCollision`; new stubs in the object:
      `RegisterShootableSingle` `0x47d770`, `RegisterShootable` `0x47e0e0`,
      `FindSplineGrowables` `0x47e6c0`, `CreateInstPuzzleByName` `0x47e240`,
      `IsGamePadAbility` `0x474a60`, `0x474b90` (name ours), `SpawnPuzzlePickups`
      `0x474940`; support.cpp's `GenerateCollSpline` `0x4a4cf0`. Follow-up: the PC
      PUZZLESEGMENT flag at bit 10 is read where the PS2 names say `NoPressButton` but ours
      calls it `NoLockCamera`: one PS2-derived bit name is probably off by one.

- [ ] The last GuiGame.cpp/LoadingScreen.cpp stubs (a Sonnet worker): `GUI_DrawMaskCan`
      `0x459cc0` 98% (frame 0x10 vs 0x14), `GUI_DrawTextTicker` `0x463400` 51% (3.9 KB, SEH,
      `GUIStyle Style[2]`; frame layout), `GUIStyle::operator=` `0x462730` (SYNTHETIC)
      exact. The stub at `0x484e60` was misnamed `GUI_ProcessStatusScr` (that one is
      `0x45b1f0`): it is the PS2's `LoadingScreenLoop_New(bgprocdofn *, int)`, renamed; the
      PC's is 5 KB (a 0x244 frame), inlining much more, and calls `0x47f840` or
      `LoadingScreenLoop_MainIntro`, `LoadingScreenLoop` and `LoadingScreenLoop_NewStatus`.
      Left: it, `DrawLoadingPiraka` `0x481880`, `LoadingScreenLoop_NewStatus` `0x4841e0`.

- [ ] `game/profile.cpp` part 2 and `game/readcfg.cpp` (a Sonnet worker): `DrawAutoSaveFunc`,
      `MemCardSlotDraw` exact; `UpdateBionicleUnlocksAchievments` 99.8% (the call into the
      folded `NuEmptyFolded` only), `ProcessHardware` and both `RadarManager::AddBlip`
      (`0x49f360`, `0x49f450`, in GuiGame.cpp) effective; `CalcGameCompletion` 40% (loop
      induction variables, frame 0x14 vs 0x10). New readcfg.cpp (`0x49f760`–`0x49fab0`): all
      8 exact (`CurrentDataPoolUsed`, `DataPoolNewLevel`, `readcfgAlloc` `0x49f790`,
      `readcfgStringAllocBuff`, `readcfgStringAlloc`, `ParseCFG` `0x49f8d0`, `0x49fa80`,
      `readcfgInclude`; 318 calls in the smoke test). Left: `CalcGamePendingCompletion`
      `0x49d680` (stub; needs the pickup list iterator `0x48b190` and per-level counters),
      `MemStateReadPending` 95%; the include table `cfgtab_Include` `0x605ba8` (placeholder)
      and its jmp thunks `0x49f860`–`0x49f8c0`, whose targets `0x46ba60`, `0x4053b0`,
      `0x41edb0` have no functions yet; `RadarManager::AddBlipInternal` `0x49f160` (stub).

- [ ] Game functions with no marker at all (found 2026-11-26): 31 call targets in
      `0x401000`–`0x4b8000` have no marker (an earlier scan said none: its `call` regex never
      matched llvm-objdump's AT&T `calll`; use `-M intel`), and the engine range has 327.
      Besides, 139 of Ghidra's functions there (68 KB, in
      ghidra/export/functions.csv) have none: they're reached only through vtables,
      function pointers or `jmp` thunks, so no stub was ever made for them. Some are mis-split
      tails of marked functions. By neighbouring file: player.cpp 28 (~25 KB: the FPSPlayer
      virtuals; player.cpp part 7 is on them), stubs/ 34, camera.cpp 10, levelmgr.cpp 9,
      creaturemgr.cpp 9, main.cpp 7 (`0x486810` 3.7 KB, `0x4897c0`, `0x487d50`),
      gameaiscript.cpp 6, readcfg.cpp 4 (the `cfgtab_Include` targets), GuiGame.cpp 4, and
      a few each elsewhere. Units after the stubs run out: one per file, identifying each
      function from the vtables and the PS2 list first.

- [ ] `game/creature.cpp` part 7 (a Sonnet worker): `JointLookAt`, `SetShadow` (1,807 calls in
      the smoke test), `PostRender` `0x40b990`, `Display`, `DbgPrint` `0x40bb90` exact: no
      creature.cpp stubs left. `RoodakaMoveAnim` moved to creature_roodaka.cpp (51%).
      gamesys.h: `CreatureDbg` 0x594. `0x404020`–`0x404860` isn't creature code: the
      charbase/toy attribute parsers (`0x404120`/`0x404260` fill the TOYATTRIB anim tables
      `0x63a2f8`/`0x63a550`), probably download.cpp's. `NuRndrShadowDirCol` `0x53ac50`
      fell to 95% "identical apart from unnamed addresses": its `and ecx, 0x7f7f7f` is a
      constant that our moved data layout now puts inside `_bufin`, so reccmp reads it as an
      address. Left: the near-misses (`GetFootMtx` 32%: the original passes `&Mtx->m[3]`
      straight as `GetFootPos`'s return slot).

- [ ] `game/LoadingScreen.cpp` part 5 (a Sonnet worker): no LoadingScreen stubs left.
      `LoadingScreenLoop_New` `0x484e60` 73% (run in the game with `hook.py --also` on
      2026-11-26: the level loads through it; the default smoke test runs matched code only),
      `LoadingScreenLoop_NewStatus` `0x4841e0` 60%, `DrawLoadingPiraka` `0x481880` 98% and
      `NewStatusBoss3D::Render` 56% to 98% (folded `CalcPoiMtx`/`NuMtxCopy` only),
      `NewStatusBoss3D::Init` exact. Globals named from the PS2's globals.cpp order (partly
      guessed); the `LoadScreens[10][6]` picture table `0x604bb0`. New stubs:
      `ShowUnlockMessage` `0x45d960` (name ours), `DAT_00652554`. `Game.InOptionsMenu`
      (Game+0xc8) is what the loops write: the name may be wrong for the PC. The original's
      `LoadScreens[0][0] + rnd` (a pointer offset, not an index) is kept.

- [ ] Unmarked game functions part 1 (camera/creaturemgr ranges, a Sonnet worker): 13 exact.
      New `game/charattrib.cpp` (PS2 charattrib.o; the `{name, fn}` tables at
      `0x5f9750`–`0x5f99d8`): `fnCharAttribCharacter` (46 calls), `Begin`, `HudType`,
      `ToyBody`, `PirakaBody`, `GetAttribInt`, `ParseCharCFG` `0x404020` (a static copy of
      `ParseCFG`) exact, `NumCutscenes` 85%. New `game/credits.cpp`: the `Credits`
      constructor, destructor, `Reset`, `BeginLevel` exact, `Process` 87%.
      `CreatureSounds::LoadSounds` `0x41d330` (15,886 calls) and
      `CreatureManager::ProcessOnPlayerDeath` exact, `ProcessCreatureSFX` 17%. Five of the 19
      were compiler-generated (`Thing::Thing`, the scalar deleting destructors of
      `BaseCamera`, `Camera`, `CreatureManager`, `Credits`): no marker. Left in
      charattrib.cpp: the other callbacks at `0x403a50`–`0x405370` (RadiusXZ, StandHeight,
      the Weapon* handlers; Ghidra has no functions there) and the Face/Spine/NewToyWeapon
      handlers at `0x404300`–`0x404c40`.

- [ ] `game/player.cpp` part 7 (a Sonnet worker, the unmarked functions): `FPSPlayer` derives
      from `Thing` (VTABLE `0x5d5498`; slot 5 `Process` `0x4995b0` is a stub, 17/18
      `CamInterest`/`GetNumCamInterest` inline `return 0`). Exact: `RemoveDependancies`,
      `PostFxRender` (1,540 calls), `ProcessEvenWhenPaused` `0x4936f0` (1,541),
      `FaceInfo::SetAnim` and four state callbacks; `FaceInfo::Process` 99%,
      `ManagePipWindow` 98%, `Reset` `0x498a40` 93% (folded `NuMtxCopy`); 55–89%: `Render`,
      the constructor `0x498940` and destructor `0x498890` (the Creature part is a
      placement-new at +0x10: matching them needs `FPSPlayer : Thing, Creature` and the
      aliased fields moved onto Creature's), `DropLegoPickups`, `OnDeath`,
      `ProcessHealthPulse`, `ProcessContextMovement`, `stateDead`/`stateHurt`. Identified,
      not written (all called from `Process`): `ProcessAutoLook` `0x48f940`, `Terrain`
      `0x48ff30`, `ProcessTarget` `0x490ae0`, `ProcessZoom` `0x491c40`, `ProcessMove`
      `0x494fb0`, `ProcessGoldMode` `0x496770`, `ProcessAbilityTrigger` `0x496b40`,
      `0x499150` (`ProcessDeath`?), and `Process` itself.

- [ ] `game/things.cpp` part 2 and `terrchar.cpp` part 3 (a Sonnet worker): the level-setup
      allocators `AddOnceOnlyThings`, `AddLevelExtraThing` `0x4ac680` (it had no marker) and
      `AddLevelOnlyThings` exact (`Thing::operator new(size, clear)` and its placement
      delete; `Credits` needed the placement delete too, or `new Credits` loses its EH
      states). `TerrainCharacter::Move` `0x4aaea0` written, 38% (frame 0xb4 vs 0xa4: the
      original reuses locals across sections); run in the game with `hook.py --also` (458
      calls, the level plays). New stubs: the `GameManager`, `SoundManager`,
      `CutSceneManager`, `SceneManager`, `RadarManager` constructors,
      `AddEdgeCollisionToTerrSeg` `0x476f90`, the 6-argument `FindBestSplineKVal` `0x4a3ca0`.
      `CutSceneManager` is 0x10c0 bytes (the allocator's size). `0x4055f0` is VuVec's
      squared `Magnitude` and `0x405660` `operator*=(float)`: neither has a marker yet.
- [x] `tools/hook.py --also A,B` (2026-11-26): the default smoke test hooks matched code
      only, so a written-but-mismatching function never ran in the game. `--also` hooks
      named mismatching functions anyway. First run: `TerrainCharacter::Move`,
      `FPSPlayer::Initialise`, `LoadingScreenLoop_New`, `Creature::Render`,
      `UpdateAnimState`, `NewDefaultMove`: the level loads and plays.
- [ ] Layout noise in the exact count: with no relocation table in either exe, reccmp
      names a constant in our build whenever it falls inside any of our symbols, and our
      data now covers `0x7f7f7f`–`0x800000` with the CRT's `_bufin`. `NuRandFloat`,
      `NuRandFloatSeeded`, `SetInvulnerability`, `GUIWindow::Activate`,
      `NuRndrShadowDirCol` and `LoadFixPirakaGoldMaterialScene` are exact apart from that
      (regress.py marks them "identical apart from unnamed addresses"). A fix would be in
      reccmp's address test (count a constant as an address only if the symbol it lands in
      is matched); not done without asking, since it changes how matches are counted.

- [ ] `game/charattrib.cpp` part 2 (a Sonnet worker): 48 more handlers exact (the float
      setters, HUD, Face/Spine/ToyWeapon blocks, the weapon handlers, `NumCutscenes`), and the
      tables are real definitions: `cfgtab_CharInclude[10]` `0x5f9750`,
      `cfgtab_CharAttrib[59]` `0x5f9810` (HudReticle*/CUTSCENE point at `NuEmptyFolded`).
      Near: `ToyBodyBegin`/`PirakaBodyBegin` 89% (`CurrentToyAttrib` stored after the pushes),
      `WeaponFireDelay`/`WeaponHeat` 64%, `WeaponMuzzleFade` 68%. player.h:
      `characterattrib_s::NewWeaponAttrib[3]` (0x2b0) is real; the toy/face/spine parts are
      still padding. New data stubs: `FaceAnimNames` `0x5f96d0`, `ToyWeapAnimList`
      `0x5f9230`.

- [ ] `game/player.cpp` part 8 (a Sonnet worker): `ProcessGoldMode` exact; `ProcessZoom` 95%
      (it calls our copy of jiggy.cpp's folded static `NormaliseRow` `0x48e960`: share it
      in a header), `ProcessAbilityTrigger` 87%, `ProcessDeath` `0x499150` 79%; all three run
      in the game with `hook.py --also` (419 calls each; the level plays). `FPSPlayer::Target`
      is a real `TargetInfo` (0x890). New stubs: `SoundManager::PlayGoldMusic` `0x4a0b00`,
      `LevelManager::CollideAbilityTrigger` `0x473230`. Left: `ProcessAutoLook` `0x48f940`,
      `Terrain` `0x48ff30`, `ProcessTarget` `0x490ae0`, `ProcessMove` `0x494fb0`, then
      `Process` `0x4995b0` (2.4 KB, 60 calls; Ghidra can't decompile it).

- [ ] Unmarked game functions part 3 (`0x499200` up, a Sonnet worker): all 46 data-pointer
      hits classified, 47 more exact. New files: radar.cpp (`RadarManager::Process` 448
      calls, `BeginLevel`, `ExitLevel`, the destructor, `RadarBlipList`), soundmgr.cpp
      (VTABLE `0x5d86b0`; `ProcessEvenWhenPaused` 1,700 calls), vfx_callbacks.cpp
      (`callback_list` `0x607860`: `fnShockwave`, `fnTremor`, `fnGetNumGameFuncs` exact,
      `fnFlashScreen` 96%, run with `--also`). SceneManager (VTABLE `0x5d56d0`): `Process`,
      `Render` (1,700 calls), `Reset`, `ExitLevel`, `LoadLevelData`, the `xMax*` handlers of
      the now-real `cfgtab_Global` (lev.cpp). readcfg.cpp: the seven `x*` include thunks
      (bare `jmp`s), `readcfgIncludeCtx`, `ParseCFGCtx`, the real `cfgtab_Include` (11
      entries). things.cpp: `edTiming*` and `edTimingDesc`. `0x4b1b70` was `ResetBullets`;
      `WeaponManager::Reset` is `0x4b4490`. Stubs left: `DefineLevel` `0x46ba60`,
      `SceneManager::Initialise`/`ProcessBodies`/`ProcessShockWaves`,
      `SoundManager::ProcessLevelMusic` `0x4a0dd0`, `RigidBodyPool::Reset`/`Clear`.

- [ ] Unmarked game functions part 2 (below `0x48e950`, a Sonnet worker): all 49 data-pointer
      hits classified (5 were string bytes, 14 scalar deleting destructors, 3 thunks), 29
      more exact. CreatureManager's virtuals (VTABLE `0x5c9210`; `Render`/`PostRender` 1,700
      calls), CutSceneManager's (VTABLE `0x5c93a8`; `PostRender`, `Reset`, the destructor,
      `xfnCutsceneList`, `CutList_com`; `ExitLevel` 95%), new GameMgr.cpp (VTABLE
      `0x5cc810`: the constructor, destructor, `ExitLevel`, `ResetGame`, the level lookups),
      DownloadManager's VTABLE marker `0x5c98a8`, lev.cpp's upgrade/far-plane/ambient
      handlers and its tables (`cfgtab_SceneLight`, `DifficultyLevel`, `LevelsAvail`,
      `UnlockBonus`, the upgrade tables) as real definitions; main.cpp's debug-menu callbacks
      (`DebugTimeBarToggle`, `TexViewProcess`, `TexViewDisplay`: names ours). Mismatching,
      run with `--also` (the level plays): `xGScene` 93%, `xCreatureRemap` 90%, `xCutscene`
      78% (54 calls); `xLevel` `0x46c6b0` 57% wasn't hooked (readcfg.cpp's thunk is also
      `xLevel`: `--also` by name can't tell them apart). Left: `cfgtab_Puzzle` and the main
      level table `0x604178` (placeholders), `DefineLevel` `0x46ba60` (stub).

- [ ] `game/main.cpp` part 4 (a Sonnet worker): 14 more exact: `main` `0x401ee0` (new
      biomain.cpp), `MainProcessFrame`, `StartGame` `0x489480` (Ghidra had merged it into
      `NuMain` because `NuMain` ends in `jmp StartGame`), `LoadStartFn`, `LoadTCRStrings`,
      `PlayAttract`/`PlayIntro`/`PlayTrailer`, and the PicInPic methods in a new
      picinpic.cpp (in main.cpp they cost `ProcessScreenDump` its match: the caller learns
      which registers they keep). Written: `SetOverrides` `0x486810` 95%, `NuMain` 93%,
      `PicInPic::FindPipWindow` 91%, `PadRecordInit` `0x4877f0` 47%; run at boot with
      `--also` (the exact `WinMain` calls our `main`, which runs our `NuMain` and
      `SetOverrides`: the game boots into the level). gamesys.h: two dozen more `Game` fields
      named from `SetOverrides`' options. New stubs: `InitHardware` `0x4025f0`,
      `GameSystem::Process` `0x450ec0`, `InitHardwareSFX` `0x4a1250`, `SetPalNtsc`
      `0x4a3000`, `InitGlobalAllocator` `0x454f30`, `tvProc` `0x525ea0`, the pak-file CFG
      reader `0x49f990`. Left: `MainRender3d` 85%.
- [x] offsetmatch.py's layout-noise check also accepts `(DATA)` (2026-11-26): a constant
      equal to the start of one of our symbols (`or eax, 0x808080` shown as `__pioinfo
      (DATA)`) is the same artifact as the `(OFFSET)` case, and as with that one the
      instruction bytes must be identical; only immediates, not memory operands. The main4
      merge had five such "regressions" (`GUI_GetTextureNow` and others).

- [ ] Scene, sound and radar managers part 2 (a Sonnet worker): 29 more exact. SceneManager:
      the constructor, `GetShockWaveId`, both `AddShockWave`s, `ProcessShockWaves`,
      `ProcessBodies`, `AddTremor` (the physics pool `PhysicsPool` `0x670020`, 0x2a800
      bytes); SoundManager: `ResetLevelMusic` (25 bytes), `MusicTempo`, the stream and
      cut-audio functions; `RadarManager`'s constructor and its map loaders `0x49ee40`/
      `0x49ee60` (names ours); lev.cpp's `DefineLevel` and the `xLights` thunk; the tables
      `cfgtab_Level` `0x604178` (48 entries, FMV after a null one), `cfgtab_FMV`,
      `cfgtab_Puzzle`. Written, run in the game with `--also` (the level plays):
      `AddBlipInternal` 86%, `SceneManager::Initialise` 79%, the SoundManager constructor
      83%, `MusicChangeAllowed` 86%, `MusicChangeRequired` 91%, `ProcessLevelMusic` 56%
      (0 and -1 kept in ebx/ebp). New stubs: `ShockWave::Process` `0x4a0090`,
      `SetCollisioGroups` `0x49fc40`, `AttachRigidBodyData` `0x49fcb0`, three terrain
      setters `0x528c30`–`0x528d40`. Left: `RigidBodyPool::Reset`/`Clear` (DynoSDK).

- [ ] `game/player.cpp` part 9 (a Sonnet worker): every FPSPlayer function now has code.
      `Process` `0x4995b0` 92%, `ProcessAutoLook` 83%, `ProcessTarget` 72%, `ProcessMove`
      58%, `Terrain` `0x48ff30` 51%. Run with `--also`: the first run tilted the view; a
      bisect (`--also` on subsets) found `Terrain`, which copied the whole saved terrain
      matrix back after `TerrainCharacter::Move` where the original restores only rows 0-2
      (row 3 is `Pos`, which `Move` had just updated). Fixed; all five hooked, the level
      plays as with the original's code. New stubs: `CollideWithContextCamera` `0x4717b0`,
      `GetClimbStrafeMtx` `0x472e50`. `NormaliseRow` stays copied in jiggy.cpp and
      player.cpp (a shared header copy cost `AddJiggy` 2%).

- [ ] `game/levelmgr.cpp` part 8 (a Sonnet worker): `SpawnPuzzlePickups`, `IsGamePadAbility`,
      `IsGamePadAbilityDB` `0x474b90`, `VuVecMagnitudeSqr` `0x4055f0` (VuVec's out-of-line
      `MagnitudeSqr`, here as a `__fastcall` free function) exact; written, run with `--also`
      (the level plays; `CollideAbilityTrigger` and `AddEdgeCollisionToTerrSeg` 508 calls):
      `CreateInstPuzzleByName` 98% (parked, see below), `FindSplineGrowables` 91%,
      `PuzzleSegmentWaitingToStart` 77%, `AddEdgeCollisionToTerrSeg` 69%, `ProcessShootable`
      64%, `CollideAbilityTrigger` 62%, `RegisterShootable` 48%. `CreateInstPuzzleByName` is
      parked behind `#if 0` with its stub back: defined in levelmgr.cpp it moved
      `FindShootable` from 58.7% to 58.2% (MSVC uses what it knows about a callee in the same
      compiland, wherever it's defined); it goes back in once it's exact (one bitfield clear
      left). Still stubs: `TriggerShootable`, `RegisterShootableSingle` (SEH, editor objects),
      `CollideWithContextMovement`, `FindEdgeCollision` (needs the register-argument helper
      `0x4701e0`).

- [ ] Unmarked game functions part 4 (called-but-unmarked, a Sonnet worker): exact:
      `ProcessZamorSpheres` `0x48aea0` (496 calls), `AddJiggy` `0x474280`, the 6-argument
      `SceneManager::SphereCast` `0x489f80`, `FindNearestNodeConnectionInFOV` `0x443bf0`,
      `VuMtx::operator*=` `0x405790`, `RadarManager::AddBlip(LEGOSTATIC *)` `0x49f4d0`;
      written, run with `--also` (the level plays): `GetClimbStrafeMtx` 99% (effective),
      `PlantPuzzle` 93%, `ShootableDamage` 69%, `EffectsMtxMul` `0x42f750` 61% (a copy of
      `VuMtxMul` with register arguments), `AddBlip(DynLegoBlock *)` 56%. The merge moved
      the LevelManager stand-in methods onto the class (levelmgr.h) and dropped the stubs
      for `0x474280` and `0x472e50`; still on derived stand-ins in their .cpp files:
      `RadarManagerBlips` (GuiGame.cpp), `SceneManagerCasts`/`PickupManagerZamor`
      (pickup.cpp), `VuMtxMulOps` (creature.cpp): fold them into the classes. Any new
      declaration in VuVec.h costs `GetManifoldTerrainBox` 1% (so `0x4055f0`/`0x405660`
      stay out of VuVec.h). pickup.h's `ZamorOffset` should be `[34]`.
- [x] offsetmatch.py's layout-noise check also accepts `(FUNCTION)` tags and an original-side
      placeholder (`<OFFSETn>`): `or edx, 0x428020` shown as `Creature::ProcessPlayer
      (FUNCTION)` against `<OFFSET9>` (`LoadFixPirakaMaterialScene`, the unmarked4 merge).
      Same rule as before: identical bytes, not a jump or call, an immediate operand.

- [ ] gamesys.cpp/support.cpp stubs (a Sonnet worker): all ten written, none exact yet; run
      with `--also`, the level plays (`InterpretPad` 3,338 calls, `CalcFrameTimes` 1,590,
      `GenerateCollSpline` 38). `CalcFrameTimes` 97% (two `add esp, 4` placements),
      `LoadLevel` `0x46d140` 84% (lev.cpp), `InterpretPad` 73%, `GameSystem::Process`
      `0x450ec0` 68% (frame 0x18 bigger), `DrawSpline(COLLSPLINE *)` 63%,
      `GenerateCollSpline` 64%, `SetPalNtsc` 55%, `FindBestSplineKVal3d` 54%, the two
      `FindBestSplineKVal` 31-35% (`and esp, -16` frames, 4x-unrolled loops). support.h:
      the full `COLLSPLINE`; gamesys.h: `IntoLevelTime` (+0x528, was `TintStrength0`),
      `OriginalGoldCanisterMask`; `DebugSupport::Process` returns int. Open: Game+0xc8/+0xcc
      (`InOptionsMenu`/`SpinnerAngle`) look swapped on the PC (`Process` compares an int at
      +0xcc); `Func_49fa80` returns int (readcfg.cpp declares it void).

- [ ] `game/pickup.cpp` part 5 (a Sonnet worker): no pickup stubs left. `PickupManager::Process`
      `0x48df50` 80% (456 calls with `--also`; the level plays) and `Find` `0x48b570` 66%
      written; `ProcessZamorSpheres` and the 6-argument `SceneManager::SphereCast` moved onto
      their classes (still exact); pickup.h's `ZamorOffset[34]`, `MaskStaticPickups`,
      `NumStaticMasks`. The integrator then moved the two `AddBlip` overloads of the
      `RadarManagerBlips` stand-in (GuiGame.cpp, copied into pickup.cpp) onto `RadarManager`.
      Left: the near-misses (`Reset` 68%: register choice only, `RenderStaticLegoBlock`,
      `LaunchDynLegoBlock`, `PickBlock(LEGOSTATIC *)`, `GenerateDynamicEllipse_`, ...).

- [ ] PC layer, called-but-unmarked part 1 (a Sonnet worker, 38 of 152 written): new
      pc/nushadermanager_gen.cpp (`pc_shader_manager` `0x3532c10`, `FindOrCreateShader`,
      `NuShaderManagerSetCurrent` (948k calls in the smoke test), `NuPCShaderCreate`/
      `Release`), pc/nushaderobject_pc.cpp (`NuShaderObjectCreate`, the Set* functions),
      pc/nushaderparam_pc.cpp (`PC_SHADER_HEADER`), pc/shader_buffer_allocator.cpp
      (`VirtualStackAllocator`, `ShaderCompilerBufferAllocator`; `AppendBytes`/`AppendText`
      effective); pc/nurndr.c's `NuRndrStreamSlotNew`/`Find`, `NuRndrFxUpdate`,
      `NuRndrFlush`. The shader layer `0x58b830`–`0x594060` is /O2 C++ in nu3d, and its
      callees sit in separate objects (same-file callees changed `NuShaderObjectCreate`).
      The merge replaced a new global at `0x36074b4` with `global_camera.mtx._31` (it was
      inside `global_camera`; it had cost NuWind*/NuRain* their matches). Left (sizes in
      bytes): the render group `0x5335c0` (265), `0x534570` (1790), `0x53bf10`–`0x53d8b0`
      (5 functions), `0x556120`–`0x55a8b0` (9, two over 1.8 KB); `BuildWaterTable`
      `0x58bb10`; `PCShaderUnpackColour` `0x58be90` (a register-argument static before
      `PCShaderSetMaterialParameters` `0x58c490`); the rest of the shader layer (managers
      and vtables `0x58d640`–`0x58dbc0`, key generators, the compiler `0x58e010`–`0x590e30`,
      the parser/lexer `0x5915a0`–`0x593e00`, STL helpers `0x592510`–`0x5935b0`).
- [x] `tools/globalcheck.py` (2026-11-26): lists annotated globals whose original address is
      inside another annotated global (by our PDB's type sizes), the mistake behind five
      lost matches on 2026-11-26 (`0x36074b4` in `global_camera`, `0x64cdd0` in `GameDebug`,
      `0x6c7710` in `theLevelEditor`, `0x3612a1c` in `NuTrigTable`, ...). Workers are told to
      run it (docs/parallel.md). The backlog of 122 hits went to 2 (a Sonnet worker): mostly
      arrays declared bigger than the original's (`ColliderBuffer[8]` (was 46: 64 hits),
      `HitTargetBuffer[10]`, `fhandles[32]` (the original's loops still run to 64),
      `pc_vertex_declarations[28]`, `pc_chain_textures/surfaces[8]`, `CutList_com[3]`,
      `PcInputPovBits[8]`, `cmdfile_buffer[1024]`, `DAT_00651d8c[16]`, the two GUI text
      buffers), and markers that were fields (`CData.AF_DONTDRAWGUN`, `FeatureA/B.Cp`). Left:
      `LoadingCam` at the end of `SilverCanistersGot` (the PDB size looks padded) and
      `nurndr_unk_36071c0` inside `nurndr_unk_3606ce0`'s last record (unclear). (2026-12-22,
      equivalence phase a01: a third hit by design, `glass_mtl` (`0x651d88`) inside `FogPal[257]`
      at offset 0x400: the extra entry keeps FogPalCalc's FogPal[256] write inside FogPal in our
      own link, Chris's decision; reccmp still names the original's address `glass_mtl`.) Shrinking
      `cmdfile_buffer` from 1032 to 1024 cost `ApplyFog` its offsetmatch "identical" (its
      statics shifted 8 bytes from their anchor): the 8 extra bytes had stood in for an
      undefined variable at `0x652438` (an `InitHardware` out-parameter), now defined.

- [ ] Remaining game stubs (a Sonnet worker): `SceneManager::SetCollisioGroups`,
      `AttachRigidBodyData` exact, `ShockWave::Process` 99.8% (a constant reccmp names);
      written, run with `--also` (the level plays): `PreparingForSpecialMove` 69%,
      `GlobalCharacterRender` 62%, `Profile::CalcGamePendingCompletion` 58% (3 calls). The
      merge replaced a new stub global `DAT_03612a1c` with `NuTrigTable[8647]`: the address
      is inside the sine table (it had cost `RadarMap::Draw` its match). creature.h:
      `SpecialMoveDist` 0xeac (name ours). Left: `MapRoomStuff::Process` `0x4305f0` (3.6 KB),
      `CharacterResidentManager::ProcessDebugStuff` `0x427800`.

- [ ] Game near-miss pass 5 (a Sonnet worker, 167 functions at 85-99.9%): 21 exact, most from
      one pattern in gameaiscript.cpp's actions (a `return 1;` also written inside the
      `if (ai ...)` block gives the original's shared epilogue: `SetLockable`,
      `SetPickupLocator`, `CanWalkOnWalls`, `AnimSet`, `RestoreAnims`, `OverrideAnim`,
      `GetLocatorFromGroup`, `SetShootableActive`; the reverse for `CnxController`,
      `MsgController`, `Dodge`), file-static globals (`GUI_GetNewNumSilvCans`/`GoldCans`,
      `BgLoadIdle`), missing STRING markers (`SetPlayerToa`, `GetAbilityType`), and a real
      logic fix in `Action_CutsceneController` (it calls `FindController` and adds 0.5f).
      Not reached: most of the 90-96% GUI/player/levelmgr/creature functions.

- [ ] Game stubs part 2 (a Sonnet worker): `GenerateEdgeCollSpline` `0x4701e0` exact (the
      register-argument helper: esi holder, edi/ebx patterns); written, run with `--also`
      (the level plays): `InitHardware` `0x4025f0` 99.6% (biomain.cpp; a CRT printf reccmp
      can't name; runs once at boot), `FindEdgeCollision` 95%, `TriggerShootable` 81%,
      `CollideWithContextCamera` 57% (507 calls). main.cpp: `tbhandle` (0x652438, the gap
      variable), `DVD`, `dll_path`, `sys_path`, `DefaultServerPath`. New stubs:
      `InputCreateCallback` `0x401f20` (the PC default pad/key bindings: ~60
      `AddInputRecord` calls), `DAT_00604a70` (the context camera's ray switch). Left:
      `CollideWithContextMovement`, `RegisterShootableSingle`, `MapRoomStuff::Process`.

- [ ] PC layer, called-but-unmarked part 2 (a Sonnet worker, 40 written, 31 exact): new
      nu3d/pc/nurndrshadow.c (shadow-map setup; `PCShadowViewInit` 98%,
      `NuRndrGetShadowCamera` 96%), nurndrstencil.cpp (stencil volumes, all exact),
      nugobj.c (`NuPCGeomRelease`, `NuGobjDestroy`), nushaderobjectbase.cpp
      (`BuildWaterTable` 95%, `NuWaterSpeed`), nushaderkey.cpp (`Crc16`/`Crc16Reverse`, 1,281
      calls), nuwin32/nvcpl.cpp (the NVIDIA control-panel query, all exact),
      gamelib/pc/debris_pc.c, charsys's charvfx/charptl/charsfx.cpp (tracking effects),
      gui/gamemenu/apisave.c (`ChecksumSaveData`); `RenderBufferSwap` (3,041 calls),
      `PCShaderUnpackColour`, `PCShaderSetMaterialParameters` 69%, apimenu.c's save/backup
      helpers. Left (bytes): the render group `0x534570` (1790, debris draw), `0x53bf10`–
      `0x53d8b0` (5; need NURNDRITEM/NUDYNAMICLIGHT), `0x556230` (4251), `0x558f50` (3232),
      the stencil-volume builder `0x557310`–`0x557dd0` (6), the item draw handlers
      `0x559c00`–`0x55ade0` (6); the shader layer's probe/create/filter-view/key
      generators and its compiler/parser/lexer `0x58d640`–`0x594060` (the Format* statics
      need their callers first); the DynoSDK editor cluster `0x59e280`–`0x59eb10`; class
      constructors/accessors needing their classes; gui/vfx `0x523380`–`0x52d6xx`,
      `0x531770`.

- [ ] Engine stubs part 1 (`0x4b8000`-`0x530000`, a Sonnet worker): 43 stubs removed, 33 more
      exact. New files: edtools/edmain.c (the editor's camera, menu and render), edsubsys.cpp
      (`EdSystem`), edlevel/edterr.cpp, edspecial.cpp (`SpecialObjectManager`, the
      `EdObjectNameControl` constructor: in its own .cpp so its base constructor isn't
      inlined), eddraw.cpp (`EdDrawLine`), charsys/cstbr.c (`tbrRelease`); the charsys POI
      callbacks and module setters (merged with part 2's tracking effects: one global per
      address, `numTrackingVFX`/`PLT`/`numLoopingSFX` non-static); apisave.c's
      `TriggerAutoSave`; `MenuCallSystemOptions` `0x526490` (name ours);
      `GenDebIndexBounceY` and `edrtlDrawLights` to exact (`edrtlDrawLight` takes `n` in
      eax). Written, run with `--also` (the level plays): the three charsys `*Fixup` (42-56%),
      `edmainProcess` 50%, `SaveSystemInitialiseEx` 96%, `loadsaveCallEachFrame` 93%,
      `SolveQuadratic` 87%; not run: the EdDraw* and edrtl draw functions (editor only).
      Left: `edrtlDrawRTLInfo` (the two DrawCursor functions exact 2026-12-04),
      `EffectsEdDrawTimeline`, `CastPart` `0x528e40`, `GetButtonIconString` (needs
      `0x526a20`/`0x526700`), the nuconfig parser group `0x5277b0`-`0x528c20` (write the file
      at once: register arguments), `SpecialInstance`'s constructor.

- [ ] PC layer part 3 (a Sonnet worker): exact: `PCStencilDirAngles` `0x557bc0`,
      `PCStencilRotate` `0x557c30`, `NuVecMtxTransformOutcodePC` `0x53d8b0` (inline SSE,
      976k calls); written, run with `--also` (the level renders as with the original's code):
      `PCRndrDrawItem` `0x559c00` 89% (388k calls), `PCRndrDrawItemSimple` 89%,
      `PCRndrDrawItemInstanced` 53% (new pc/nurndritem.cpp), `NuRndrQueueGobj` 90% (1,694),
      `NuRndrQueueGobjEx` 97%, `NuVecMtxTransformArrayPC` 50%, the stencil builder
      (`PCStencilEllipsoid` 42%, `PCStencilPols` 73%, `PCStencilSetup` 99%, `PCStencilBuild`
      39%, `NuRndrStencilShadows` 65%; nurndrstencil.h). numtl.h's NURNDRITEM and
      NURNDRITEMGEOM laid out; nugscn.h's NUGEOM/NUGEOMPRIM; d3dx9_api.h's ID3DXEffect
      methods. The item pools (`nurndr_items` `0x2bd9f18`, `nurndr_itemdata` `0x2cb9fe0`) are
      declared at one element: full-size declarations made reccmp read big immediates as
      offsets into them. Left (bytes): the morph draw `0x55a8b0` (836, read), `0x559f20`
      (1875), `0x55ade0` (1499), `0x53d300` (731), stubs `PCStencilCylinder` `0x556230`
      (4251) and `PCRndrDrawItemSkin` `0x558f50` (3232).

- [ ] Game stubs part 3 (a Sonnet worker, 17 of 24): exact: `CreatureManager::GotLOS`
      `0x4059e0` (430 calls), `GuiMemBuf::MemAllocCall`, the `CutSceneManager` constructor
      (cutscn.h: `CutCamera` is a real `BaseCamera` member at 0x10), new globalalloc.cpp
      (`InitGlobalAllocator`, `AllocMem16`), `RadarManager::AddBlip(SHOOTABLE *)`/
      `(ABILITYTRIGGER *)`, the condensed-CFG reader `0x49f990`,
      `ShootableUsesSpecialObj`, `ShowUnlockMessage`, `InitHardwareSFX` (the 326-entry
      music table `0x605c50`), `InputCreateCallback` `0x401f20` (the default bindings),
      `MapRoomStuff::BGLoadCallback` `0x42fb40`. Written, run with `--also` (the level
      plays): `BgLoadCutScene` 98% (effective), `MidSpecialMove` 98%,
      `CollideWithContextMovement` 87% (431 calls), `ProcessDebugStuff` 76% (1,541),
      `SetLocatorInFov` 66%, `MapRoomStuff::Process` 57% (431; only partly checked against
      the listing), `LoadWeaponCutscenes` 36%. Left: `RegisterShootableSingle` `0x47d770`,
      `DrawDebugDraw` `0x421ec0`, and the parked `CreateInstPuzzleByName`.

- [ ] Game near-miss pass 6 (a Sonnet worker, 122 functions, ~90 worked): 10 exact
      (`CutSceneManager::ExitLevel`, `SpineResidentManager::BgProc`, `Squiggle::Process`,
      `GlobalCharacterName`, `cbEdClimbWallMode`, `GUI_GetTotalLegoCount`,
      `GUI_GetStatusLegoCount`, the three `GUI_GetRackColour*` (an if/else of two calls,
      not a ternary argument)); raised: `CalcFrameTimes` 99%, `FaceResidentManager::
      RenderCharInst` 98%, `GUI_GetLegoCount` 90%; `PickupManager`'s constructor effective
      (`DynDebris`'s empty constructor aliased to VuVec's). Not reached: the tail at 85-88%
      (`InsideAutoPickup` down to `MainRender3d`).

- [ ] PC layer part 4 (a Sonnet worker): new shaderSemantics.cpp (`PC_SHADER_MATERIAL_FILTER_VIEW`:
      `HasVertexSkinAlt`, `HasDiffuse` exact (5,206 calls); `HasNoVariantAndFlag`,
      `HasLayer`, `Initialize`, `GetVertexFlags` 31-71%: they read the description's flag word
      as bitfields, so `NUSHADERMTLDESC::unknown_100` needs a bitfield struct);
      `PCShaderProbeHLSLConstants` 99% (one immediate reccmp names); written, run with
      `--also` (the level renders): `PCRndrDrawItemMorph` 93%, `PCRndrDrawItemFaceOn` 14%
      (71k calls), `PCRndrBloom` 57%, `NuRndrBloom` 49% (1,740), `PCShaderCreateD3DShaders`
      51% (82). Bloom globals `0x616fa0`-`0x617018`, `nurndr_bloom_mtl`/`rect`. Left: the key
      generators `0x58cd40` (1998) and stub `0x58d510`, the manager objects and vtables
      `0x58d640`-`0x58dbc0`, the compiler/parser/lexer from `0x58e0d0`.

- [ ] Engine stubs part 2 (`0x4b8000`-`0x530000`, a Sonnet worker): 72 exact. New
      gui/gamemenu/nuconfig.c (the nuconfig.txt parser/writer; `NuConfigWrite` 87%),
      apiinput.cpp (`GetButtonIconString`, `NuInputKeyName`, `NuInputPadBound`), edobject.cpp
      (`EditorObjectHelper`); apimenu.c's memory-card menu screens (the Enter/Exit, Draw_*
      and MenuDraw*/MenuUpdate* functions; `MenuUpdateSave` 304 calls at boot);
      `LevelEditor::SetCursorPos`; `SpecialInstance`'s constructor 96% (folded copy).
      edbase.h's `CSListLink` constructor tests `this != 0` (`EdShootable::EdShootable` to
      exact, `EdRef` 90%, `EdClass::Serialise` 81%). library.h: isalnum, ispunct, sscanf.
      Left: the language/string-table init `0x526ac0` (1494) and its thunk, the controls menu
      `0x5277c0` and its code `0x526760`-`0x527c80` (~5 KB), `SpecialObject` and an unknown
      class-interface's constructors (`0x5021e0`/`0x502210`, `0x502190`/`0x5024e0`),
      `UpdateSaveSlots` `0x525600` (1667), `0x502b60`, `0x4ff6b0`/`0x4ff790`, `0x525f70`,
      `0x528d60`, `0x52d610`-`0x52d6f0`, `CastPart`, `edrtlDrawRTLInfo`,
      `EffectsEdDrawTimeline`, the two cursor functions.

- [ ] Engine near-miss pass 1 (2026-11-26, a Sonnet worker, 182 functions, the top ~85 worked):
      5 exact (`GUIWindowOnEvent` (an `__inline` free-slot helper returning -1),
      `NuRndrGetShadowCamera` (a float copied through an int local), `SaveSystemInitialiseEx`
      (the `__FILE__` STRING marker at the top of the file), `MenuEnterSave`,
      `Action_BlockPath`), `FindNearestRTL` 99%. Open: a trailing call followed by
      `add esp, 4; ret` in the original but `pop ecx; ret` in ours (`NuVecDist`,
      `NuVecXZDist`, `NuPowFast`); `GjkFacet`'s swapped sum operands. Not reached: below ~91%.

- [ ] PC layer part 5 (a Sonnet worker): 48 exact across six new nu3d/pc files:
      nushadermanager.cpp (ShaderCompilerBase/ShaderCompilerHLSLPc/ShaderManagerHLSLPc with
      VTABLE `0x5ef764`/`0x5ef780`/`0x5ef800`; shadercompiler.h), shader_compiler.cpp,
      shader_hlsl.cpp (`Prepare`, `Configure`, `Build`), shader_dictionary.cpp,
      shader_parser.cpp, shader_lexical.cpp; `NuShaderObjectKeyGenerate4` exact,
      `Generate3` 14% (an `and esp, -8` frame the original lacks). The merge crashed the game
      at boot (a read of 0x5008 in `ParseFile` `0x58e330`): `ParseFile` was declared with its
      3rd and 4th parameters swapped, so our `LoadFile` passed `0x5000` where the original
      reads a pointer. reccmp had rated `LoadFile` "effective" (only the push order differed),
      so the hook ran it against the original `ParseFile`. Bisected with `--skip` in four runs;
      fixed (`LoadFile` exact now). Left: `Configure` `0x58e9f0` (2946), `ParseDeclaration`
      `0x592700` (2255), `ParseExpression` `0x592240`, `LoadInclude` `0x593840`,
      `CompileToBuffer` `0x591410` (stubs), the STL helpers `0x592510`-`0x5935b0`; the
      filter view's four flag readers (33-76%).

- [ ] Engine near-miss pass 2 (80-91.5%, a Sonnet worker): 8 exact (`NuVecRotateX`/`Z` (a
      product through a temp), `GetManifoldConvex`, `RigidMass::ApplyImpulseForce`,
      `MeshGeom::GetWorldTri`, `xActiveLayers` and its MaskOn/MaskOff twins), 4 effective
      (`NuMtxRotateZ`, `RigidMass::SetTransform`, `HingeJoint::HingeJoint`), 5 raised. Not
      reached: below ~86%.
- [ ] Engine stubs part 3 (a Sonnet worker): 38 exact. apiinput.cpp's controls menu
      (`MenuEnterControls`, `PcCtlBind`, `PcCtlReadPads`, `PcPadFirstInput`, `PcCtlPollKey`;
      names ours), apisave.c's `UpdateSaveSlots` (1,634 calls), new apivideo.c
      (`MenuApplyVideoMode`), edspecial.cpp's `SpecialObject` (constructors and 19 virtuals),
      `SceneObjectHelper`'s accessors, edlevel.cpp's menu/process functions, new partterr.cpp
      (`PartTerrInit` (was `EdTerrainSetScene`), `PartRayCast`). Written, run with `--also`:
      `CastPart` 92%, `PcCtlMouseKeyUsed` 90%, `MenuDrawControlText` 80%, `PcPadMask` 78%,
      `PcCtlClearDuplicates` 48%. Left: `SpecialObjectManager`'s base initialiser `0x502190`
      (edcontrol.h has its two bases the wrong way round), vfx_ed.c's register-argument statics
      `0x52d610`/`0x52d680`/`0x52d6f0` (need their callers), `0x502b60`, the controls draw
      `0x5273c0` and `0x527de0` on, the display options `0x526090`/`0x526360`, `0x526ac0`,
      `edrtlDrawRTLInfo`, `EffectsEdDrawTimeline`, the cursors.

- [ ] Finisher pass 2 over 95-99.9% (a Sonnet worker; ~25 of 78): `GjkFacet::getClosestPoint`
      exact, `computeClosest` effective (`VuVec::AddFwd`: the original's inlined `+` puts `x`
      first, the out-of-line `operator+` at `0x405740` `v.x` first; changing `operator+` itself
      broke `KdTerrain` callers), `ButtonWall::ProcessLinkUpWindow` 98.4%. Everything else in the
      band it looked at is in the unsolved families (Next up item 3).
- [ ] Loop-head pass 2 (a Sonnet worker; 6 candidates from a full-disassembly scan): five were
      shared tails, switch breaks laid out before the cases, or a far else block; one
      (`TerrainCharacter::Move`) already loops. Found a behaviour difference:
      `AIScriptProcess`'s reference-script pop repeats in the original (on branch
      `fix/aiscriptprocess-refscript-loop`, Next up item 1). A scan should also check that the
      back-jump's target dominates the jump.
- [ ] Mixed deep dive over ten smaller files (vfx_ed.c, nufile.c, lev.cpp, nugscn.c...; a
      Sonnet worker): nothing gained. Found: calling the `__inline` `NuDatFileSeek` directly
      in `NuDatFileLoadBuffer` (35% to 55%) changes how `NuFileSeek` inlines into the
      standalone `NuDatFileSeek` and eight other nufile.c functions (all dropped);
      `FixDisplayListBuffers`' one-case switch (`movzx; sub; jne`) needs a second real case;
      `SfxBit`'s 16-bit ops; `PlaySfxByIdEx` keeps dead initialiser stores.
- [ ] Loop-head pass (a Sonnet worker; 12 candidates from a scan of diffs where the original
      ends a loop with a backward `jmp` and ours with a conditional branch): exact:
      `CreatureManager::~CreatureManager`, `PickupManager::Reset` (also a `memset` for
      `EllipseStackActive`), `AIScriptProcessStateConditions`; effective:
      `CreatureManager::Reset` (both had been given up as "the unrotated `while (head)`").
      Raised: `EvaluateCondition` 88% to 90%, `charbaseUpdateInst`, `Action_MoveToLocator`.
      Four candidates had no loop at all (tail-merged returns also show a backward `jmp`), so a
      better scan checks that the `jmp`'s target is a test with a forward exit branch.
- [x] `DrawDebugDraw` `0x421ec0` written (a Sonnet worker), 66%: the debug-draw queue's
      record structs (`DEBCROSS`, `DEBLINE`, `DEBBOX`, `DEBSEGMENT`, `DEBSPHERE`, from the PS2
      types; cast per case, since a struct holding `VuVec` can't be a union member), the cases
      in jump-table order (1, 3, 2, 4, 5, 6, 7), `DrawRect_Now` and `DrawLineI` as `static
      __forceinline` helpers. Left: the frame (0x2b4 vs our 0x2c4) and slot offsets.
- [ ] nusound/part/edgra/apitext/edptl deep dive (a Sonnet worker; low yield): `SoundVoiceManagerPC::
      UpdateVoices` 55% to 80% (`voices[i].voice` read once into a local), `NuSoundPlayStereoV`
      81% to 83% (its jump table covers tokens 0-12: a NULL token ends the tag list, as in the
      original; ours ignored it). The rest: callee-saved register choice across nusound.cpp,
      the valid-byte test's register, out-of-line block placement (`TextDecode`,
      `edgraDoInput`), jump threading between repeated char tests (`FindNextBreak`).
      `tools/permute.py` can't compile nusound.cpp's members or its `extern "C"` functions.
- [ ] Shader compiler deep dive, shader_*.cpp/nushader*.cpp (a Sonnet worker): exact:
      `ProcessDirective` 35% (a `goto` to the loop head stops MSVC inverting the loop; the
      `#include` name is `operator delete`d, as `HeapCopy` used `operator new`), `EndIf`,
      `DefineMacro`, `AddDeclaration`, `UseDeclaration`, `UndefineMacro`,
      `SetShowDefinitions`, `EmitDeclarations` (node constructors: `ShaderNode(int k) : kind(k),
      next(0)` called first in each derived init list; the parser's `ArenaString` in
      `ArenaCopyString`'s form). Raised: `EmitAttribute` 63% to 86%,
      `ShaderRegisterComponents` 69% to 84% (not static), `LoadSourceLines` 38% to 64%,
      `LoadInclude`, `ParseDeclaration`, `Expand`. Run with `--also` (the level renders).
      Unsolved: the lexer's `table[c] >> 1 & 1` bit tests (ours folds to `test byte, 2`:
      `IsNumericToken`, `Next`), `NuShaderObjectKeyGenerate3` 14% (an ebp/aligned frame ours
      has and the original doesn't; four `k[0x19]` stores ours eliminates), `NuPCShaderLookup`
      23%.
- [ ] PC stencil/radar/debris deep dive (a Sonnet worker; none exact):
      `GenericDebinfoDmaTypeUpdate` 46% to 99.6% (debris_pc.c needs `#pragma optimize("p", on)`
      though nu2api builds without /Op; named spill temporaries), `NuPartDrawBatch` 19% to 57%,
      `PCStencilBuild` 39% to 79% (`pc_shadstore[i].field`, not `e++`), `PCStencilPols` 73% to
      90%, `RadarMap::drawSegment` 67% to 92%, `drawSegment3D` 71% to 90%,
      `PCStencilEllipsoid` 42% to 45%. Run with `--also`: the frames match a default run's to
      0.3-1.0% RMSE. The oversized stencil frames (`PCStencilCylinder` 0x2ac,
      `PCStencilEllipsoid` 0x274, each 0x194 more than used) come from one aggregate whose
      member address escapes to a call (MSVC keeps the whole aggregate); its member layout
      is still unknown.
- [ ] nu3d core deep dive, nuanimv3.c/nuhgobj.c/numtx.c/nuanimbuffer.c (a Sonnet worker):
      `NuGHGLoad` exact (a local `VARIPTR buf`, written back to `opbuff` at the end);
      `NuGHGFixupGobj` 34% to 42%, `NuAnimBuffEvaluate_3` 34% to 43% (an 8-aligned frame:
      `__declspec(align(8))` on a local; 3459 calls with `--also`, the level renders). Left:
      register rotations (`ANI_SimpleAni3PlayerV4Joint`, `ExtractAllNodeCurves`, `NuGHGFixup`,
      `NuAnimBuffEvaluateX_3`) and the `NuMtxMul` family's term order (context-dependent).
- [ ] gamemenu/help.cpp deep dive (a Sonnet worker): exact: `APIMenuDrawGameState` 44% (if/else
      colour blocks; one call per branch; `PULSE`), `PcPadMask` 78% (the field re-read per
      compare stops jump threading), `PcCtlMouseKeyUsed`. Raised: `UpdateMenu` 48% to 91%,
      `DrawMenuEntryEx` 59% to 90% (a ternary inside the scale expression),
      `MenuDrawControlText` 80% to 91%, `APIMenuDrawMemCardSlots` 60% to 83% (426 calls with
      `--also`), `NuConfigWrite` 87% to 91%. Unsolved: which constant MSVC hoists into a
      register (-1 vs 0: `Help::ProcessHints` 71%, `NewMenu`, `PcCtlClearDuplicates`), the
      `MenuUpdateFormatting`/`Saving`/`Loading` trio's out-of-line else block,
      `TextDecode`/`SmartTextEx`/`Text3DEx` registers.
- [ ] cutscn/gamesys/gameai deep dive (a Sonnet worker): exact: `CreateTintSelMenu` (two sprintf
      branches), `cbEdFogAlpha` (`hi = FogColour >> 16`); effective: `CheckProxies`
      (`p[-1].name` before `p--`). Raised: `AIPathCnxControllerCreate` 30% to 81% (the
      allocator as a macro assigning into the caller's variable), `SetCutscene` 55% to 81%,
      `PreparingForSpecialMove` 70% to 80% (signed `/ 8`, `% 8`; `AISpecialMoveSlack`
      `0x6009c8`), `GetAllSplinePaths` 70% to 82%, `MemWatchStop` 70% to 82%,
      `CutSceneManager::Initialise` 81% to 89% (eight STRING markers), `LoadLevelData`.
      Left: `LoadLoadingMasks` 47%, `SetupRoomVisList` 45%, `CanPause` 76%,
      `AIPathCnxControlSysUpdate` 46%, `GameSystem::Process` 68%, `InterpretPad` 73%.
- [ ] Triage-driven pass (`tools/difftriage.py --min 70 --other 4`, 69 candidates, ~35 looked
      at): `ArenaCopyString` exact (`n = strlen(s)`, `n + 1` at both uses), which lifted
      `ShaderCompilerDictionary::AddDefinition` 50% to 69%; `LevelManager::ProcessMagnet`
      effective (a static's guard flag). The rest were register, slot or load-timing
      differences; the triage's "other" count doesn't separate those from real ones well
      enough yet.
- [ ] Near-miss pass 5 over 90-97% (a Sonnet worker; ~40 of 155): exact: `NuMtxAlignZ` (860 B; a
      masked-copy fabs through declared locals), `CShopRoom::CanBuy` (`bool ok = ...; return
      ok;`). Given up: `Sidorak_AttackOpponent` 94%, `ProcessPush`/`GenerateDynamicEllipse`
      (a scale kept on the FPU stack), `NuMain` 93%, `VuMtxRotateZ` 69% (sin/cos slot order),
      `Action_SetPushable`/`SetUndead` 93%, `Action_RetreatFromOpponent`/`MoveAwayFrom*`
      91-93%, `GenSplineAlreadyClosed` 92%, `MakeLayerList` 90%,
      `GUIMaker::SetVirtualDisplaySize` 94%, `DebrisWrapPosition` 91%,
      `GUIWindow::ContainsRotRectPoint` 95%, `ShootableResetDrawPos` 94%. The debris
      orientation functions call vfx_sys.c's `VuMtxRotateZ` `0x4cc720` in the original (ours
      debris.c's own copy); a shared header static can't count (it reads `NuTrigTable`).
- [ ] profile.cpp/GuiGame.cpp deep dive (a Sonnet worker): exact: `Profile::GetLockItem` 49% to
      exact (values read at entry are initialised declarations; `Y <= 2`),
      `Profile::ActionPendingBionicleLevel` 43% to exact (its 48-byte `rep movsb` is a byte
      `for` loop, not memcpy; it had been given up), `GUI_AdjustRes` 71% to exact (no row
      pointer local), `GUI_SetShader` 80% to exact (two calls in an if/else, not a ternary
      argument). Raised: `Profile::NewGame` 88% to 96% (`memset` for the zeroed arrays),
      `GetCollectedGoldCanisters` 13% to 32%, `ActionPendingBionicle`, `SetRequirement`.
      Left: `GUI_GetChangeToaKey`/`GetConstKey`/`GetShootKey` (pushes after the call),
      `GUI_DrawTextTicker` (array slots), `CalcGameCompletion` (structural), `IsPirakaPending`.
- [ ] Finisher pass over 97-99.9% (a Sonnet worker; all 67 looked at): exact: `xConditions`
      (1257 B; `load_aiscript->scriptparams[ix].name` instead of byte-offset arithmetic; the
      char field compared after the store), `FPSPlayer::ProcessRecoil` (direct member names,
      not `float *` locals); effective: `GUIMaker::Process` (a `bank = m_DataBank + i` local;
      only the 0x800000 naming artifact left). Raised: `GUIWindow::Animate` 98%. Given up:
      the deferred `add esp` family (`CalcFrameTimes`, `NuAnimCurve2SetApplyToJointTransLoc`,
      `AISysCheckAntinode_Rectangle`, `NuGCutLocatorCalcMtx`, `NuGCutCharAnimProcess`); the
      five `*_ProcessConstraction` (~1 KB together: byte-identical except one `jp` retargeted
      to the first `ret` in the original, the last in ours); the early parameter load
      (`ShaderGenWriteHeader`/`WriteVertexShader` 99.8%, `FileLoadSingleEffectType`);
      `NuFileAlign`, `PickupCounter`, `GUIIcon::Draw`, `Squiggle::Init`, `FaceInfo::Process`,
      `EdRefRigid::GetMemberData`, `xEndCreature`, `SplashDamage`.
- [ ] vfx_sys.c/charbase.cpp deep dive (a Sonnet worker; low yield): `VFX_UpdateSystems` 30% to
      34%, `VFX_Process` 76% to 77%. Left: the original re-reads `VFXList[h].key` where ours
      hoists it (frame 0x204 vs 0x164), `charbaseUpdateInst` (one original local missing:
      frame 0x74 vs 0x6c), `charbaseInit` 40% (three register locals during token parsing),
      `VuMtxMult` (sum term order), register-only: `VFX_Process`, `charbaseEvalInst`,
      `charbaseRenderInst`, `AllocCharAnim`, `xNextAnim`, `charbaseDefineCharacterByName`.
      Deep dives are now yielding mostly raises, few exact: what's left in the large
      functions is mostly register and stack-slot allocation.
- [ ] PC render core deep dive, nurndr.c/nurndritem.cpp (a Sonnet worker; none exact):
      `PCRndrDrawItemFaceOn` 15% to 58% (vertices appended one at a time; `PCFACEONVERT`'s
      position a `NUVEC`), `NuRndrBloom` 51% to 72% (a ternary clamp kept on the FPU stack),
      `NuRndrEndScene` 60% to 76% (it inlines `NuRndrInitDefaults`' body),
      `NuRndrGScnObjClipFlag` 39% to 50% (the face-on item queued after the loop; branch
      order), `PCRndrDrawItemSkin` 72% to 77% (a plain loop MSVC unrolls itself;
      block-scoped locals). Run with `--also`: the level renders and the frames match a
      default run's to 0.5-0.6% RMSE (`PCRndrDrawItemSkin` 377,789 calls). Left:
      `item->unknown_20` cached in esi in ours (`PCRndrDrawItem` 90%, `Morph` 93%,
      `Instanced` 54%), `NuRndrBurstObjAdd`'s fld/fstp copy, the `0x2000` register order
      (`NuRndrInitDefaults`). Not reached: `PCRndrBloom`, `NuInitBloom`,
      `NuRndrSetSpecularLight`, `NuCameraClipTestExtents`, `NuHGobjRndrMtxDwa`.
- [ ] Editor UI deep dive, edui.c/edspline.cpp (a Sonnet worker; none exact):
      `eduicbRenderTexturePick` 36% to 83% (`tw`/`th` as two statements; one nested `MIN(MAX)`),
      `SplineEditor::BezierLineLength` 20% to 78% (the PS2's `VuVec pnts[6]`, an inline SSE
      `VU_MAGNITUDE` over a `const VuVec &` temp), `SelectPoint` 16% to 48%, `eduiItemSetText`
      67% to 82%, `BezierLinePos`, `eduicbRenderColourPick` (an RGB pack with `+`, not `|`),
      `eduiDrawDisabled`, `eduiItemRender`, `eduicbProcessTextPick` (structure). Unsolved:
      `eduiRenderGradBar`'s register arguments (x, c0, c1 in edx/ecx/eax in the original; ours
      picks w, c0, c1 in every one of 336 parameter orders), which caps `eduiRenderGradBar`,
      `eduiRenderGradBox`, `eduicbRenderColourPick`, `eduicbRenderSelWithClipColour`,
      `eduicbRenderGreyPick`. Likely the same colour fix: `eduiGradStageSetHSV`, stded.c:147.
- [ ] terrchar.cpp/creaturemgr.cpp deep dive (a Sonnet worker): exact: `VuVec::operator+=`
      `0x4056e0` and `operator*=` `0x405660` (out of line in the original, returning `this`:
      now `VuVec &`, defined after the class with their markers; `Move` calls them through
      member pointers), `PushVec::operator-=` `0x405710` (returns `*this`). Raised:
      `TerrainCharacter::SetRadius` 50% to 87%, `CreatureManager::ProcessPush` 84% to 92%,
      `AddTerrSegmentsFromSpline` 28% to 42%, `Move` 38% to 40% (783 calls with `--also`; the
      level renders), `ProcessLocatorLOS`. Left: `Move` (frame 0xb4 vs 0xa4),
      `ManageAICreatures` 61% (frame 0x174 vs 0x1a4), `ProcessCreatureSFX` 17% (0x20 more
      frame), `~CreatureManager`/`Reset` (the unrotated `while (head)`), `SimpleTerrCast`.
- [ ] Weapon code/target.cpp deep dive (a Sonnet worker; none exact): `GenWeapon::ProcessFire`
      59% to 80% (it calls the out-of-line `VuVecMagOut` `0x48e980`; branch order),
      `MtxMul(2)` `0x452620` 63% to 88% (the same code as download.cpp's `MtxMul` `0x423b20`,
      which scored better: its body copied), `AddPoiTrackingEffect` 41% to 58%,
      `TargetManager::Render` 66% to 75% (1266 calls with `--also`), `BulletComplexMove` 79%
      to 82%, `VuMtxAt::SetIdentityAt` 63% to 71%. Left: `ProcessBullets` 57%, `FireBullet`
      59%, `HitTarget` 36%, `HitTargetElectric` 44% (frames and registers),
      `GenerateTargetMtx` (a folded `NuMtxCopy`), `WaterArc::Render`.
- [ ] rtl.c/support.cpp deep dive (a Sonnet worker): exact: `rtlCmp` (`v |= (a == b) ? 0 : 1`
      for a float `!=`), `cbCancelLightProperties` (exact once its callee was). Raised:
      `SetPalNtsc` 55% to 88% (15 table globals assigned as `*(int *)&G = 0x...`),
      `GenSplineGetPoint` 30% to 81% (`GenSplineGetNumPoints(void *)` gained the original's
      NULL guard), `GenSplineAlreadyClosed` 58% to 92%, both `FindBestSplineKVal` (an inlined
      `Magnitude` over a real `VuVec` local), `FindBestSplinePoint`, `FindSplineMtx`,
      `rtlGetFogSet`, `edrtlDrawCursor`. Bug fixed: `FindBestSplinePoint` clamps
      `KVal = NumSegs - 0.00001f` (ours subtracted from KVal, not clamping). Run with `--also`
      (the level renders; `GenSplineGetPoint` 681 calls, `SetPalNtsc` at boot). Not reached:
      `VuVecSplinePoint`, `GenSplineSort`, `MoveAlongSpline`, `InsideSpline`, `DrawSpline`,
      most of rtl.c's light processing.
- [ ] DynoSDK deep dive (a Sonnet worker): exact: `GjkConvex::~GjkConvex`, `BoxGeom::~BoxGeom`
      (an abstract class's destructor is implicit in the original: `jmp Geom::~Geom`, no
      vptr store; `SYNTHETIC` marker), `GetManifoldTerrainConvex`, `RigidMass::RigidMass`
      (`SafeInverse`). Raised: `ClipFeatures` 11% to 31% (plain `new` per site, `new (0)` at
      the two the original inlines; its statics declared in their blocks),
      `BoxGeom::SqrDistance` 36% to 52%. Run with `--also` (the level renders). Unsolved: the
      original calls `VuVec::operator*` out of line at some sites and inlines it at others in
      the same function (`BoxGeom::SqrDistance`, `DynoTri::SqrDistance`,
      `GetManifoldBoxSphere`, `GetManifoldCapsuleCapsule`; a global `noinline` cost 36
      regressions); `Island::Sweep` calls the original's own CRT `qsort` `0x5b5db0`;
      `MtxAdd`'s all-register convention; the free-list head in eax vs ecx (`DynoScene`).
- [ ] GUI maker deep dive (a Sonnet worker; none exact): `GUIIcon::Draw` 33% to 99% (a signed
      colour modulate), `GUIMaker::Process` 84% to 99% (left: `[eax + edi]` vs our
      `[edi + eax]`, plus `0x800000` shown as `pc_vertex_declarations_by_flags[7868]`, which
      offsetmatch already ignores), `GUIList::Render` 73% to 93%, `GUIMaker::ProcessInput` 43%
      to 68% (a logic fix: six independent input tests, not a nested chain), `DrawBox`,
      `RegisterPakFile`, `CreateDynamicEntries` (an empty-bodied switch kept by dead
      assignments), `SetQuery`, `GUIText::Draw` (two switches). Run with `--also` (the level
      renders, menu input included).
      **Bug found by the smoke test: `fnParseBegin` `0x4c04c0` creates a window only for type
      7, but the original's jump table sends types 7-10 to the window block.** Ours leaves
      `pGUI` stale for 8-10 and links it (sometimes the parent itself) into the parent's
      `childList`, so `GUIWindow::FindChild` recursed until the stack overflowed (run with
      `--also fnParseBegin`). The fix (`case 7: case 8: case 9: case 10:`) renders the level,
      but lowers this mismatching function from 61.17% to 60.61% (the shared list append
      moves), so it waits on branch `fix/parsebegin-windows` for Chris's OK.
- [ ] aiscript.c deep dive (a Sonnet worker): exact: `AIScriptCopyState` 21% to exact (the
      original inlines `AIScriptAlloc` at its fixed-size sites: `AIScriptAllocInl`,
      `AIScriptStrDupInl2`; no explicit NULL guards), `AIScriptBuildDerivedScript` (it was
      shifted by CopyState), `AIScriptProcessorInit` 36% to exact (a `do/while` keeps the
      `_allshl` loop MSVC unrolls as a `for`), `AIScriptNextAction` (one `return 1` lets the
      bitfield `|= 1` stay a memory `or`), `AIScriptInitConditions` (its static callee made
      non-static). Raised: `AIScriptFindRefScripts` 68% to 93%, `xRefScript` 61% to 86%,
      `Action_MoveAwayFromNode` 52% to 68%. Run with `--also` (the level renders;
      `AIScriptProcess` 376 calls). Left: register choice for `processor`/`ai` vs
      `params`/`name` across the actions (`AIScriptProcess` 44%,
      `AIScriptCheckReferenceScripts` 36%, `Action_GoToOrigin`, `Action_Idle`,
      `Action_SetLocator`); `Action_GoToLocator`'s `r` should probably be two statements as
      in `GoToOrigin` (untested).
- [ ] download.cpp/pickup.cpp deep dive (a Sonnet worker): exact:
      `CharacterResidentManager::LoadLevelData` 46% to exact, `WeaponResidentManager::BgProc`
      44% to exact, `SetCharInst` 79% to exact (no local pointers where the original re-reads
      through the global each time). Raised: `toyAnmBeginConstract` 66% to 95% (its
      `vfx_poi` lives in the dead `type` parameter's slot; `memset` the iterator),
      `ProcessAnims` 66% to 85%, `DynDebris::Init` to 99.4% (effective by offsetmatch),
      `RootMotion` 52% to 58%, `RemapAnim`. Run with `--also` (the level renders;
      `RemapAnim` 386 calls). Unsolved: `VuVec` copies through an `operator=`-like sequence
      (`FaceResidentManager::LookAt`, `PickBlock`, `RenderStaticLegoBlock`), constants held
      in registers (`RemapAnim`), `MtxMul` `0x423b20` 88% (the sum term order isn't steered
      by the source), `SpineResidentManager::ProcessLink` 35% (a 0x10 larger frame).
- [ ] LoadingScreen.cpp/frontend.cpp deep dive (a Sonnet worker; only frontend.cpp changed):
      exact: `FrontEnd::InitZones` 34% to exact (a pointer walk, no index),
      `CShopRoom::UpdateShopContext` 72% to exact (returns `int`, one `return Field;`).
      Raised: `ProcessZones` 55% to 93%, `ButtonWall::Render` 79% to 93% (one call per
      branch), `CanBuy` 74% to 91%, `UnlockRoomStuff::Process` 61% to 86% (two `if`s, not
      `else if`), `ButtonWall::Process` 74% to 84% (an if chain, not a switch),
      `RenderPipWindow` 59% to 78%, `EffectsMtxMul` `0x42f750` 61% to 88% (it is
      frontend.cpp's static `MtxMul`, folded into effectsmgr's range; moved there). Run with
      `--also CShopRoom::,ButtonWall::,...` (the level renders; `CShopRoom::Process` 425
      calls) once hook.py kept `FindCutLocator` ours (see running.md). Left:
      `MapRoomStuff::Process` 57% and `FrontEnd::Process` (a block the original places
      first whatever the source order), `CShopRoom::Initialise` 57% (an aligned ebp frame),
      `ProcessUpgrades` 54%, `CShopRoom::Render` 26%, `NewStatusAchievements::Render` 46%,
      LoadingScreen.cpp's (register assignment).
- [ ] debris.c deep dive (a Sonnet worker; none exact): `DebrisDraw` 46% to 91% (it calls
      `NuMtxMulVU0`, not `NuMtxMulH`; a missing `"deb"` STRING marker; a `volatile` pass
      local), `DebrisProcessGeneration` 77% to 92% (bug fixed: out of instances, `nextemit`
      gets `+ 99999.0f` (`0x5dae34`), not `+ 0.04f`), `DebReAlloc2` 86% to 91%,
      `AddDebrisEffect`, `GenDebIndex` 95% to 97% and two siblings (the ghost loop's `i++`
      after the struct copy). Run with `--also` (the level renders). Unsolved: the
      GenDebIndex family's `(float)i` temp, which the original keeps in the dead `emittime`
      argument slot; `GenDebIndexRadial`'s key/deb registers; whether the compiler keeps a
      zero in a register (`DebrisDraw` vs `DebFree`, opposite ways).
- [ ] gameaiscript.cpp deep dive (a Sonnet worker): 10 exact (`Action_SetEvent` 16% to exact,
      `Shockwave`, `SetVelocity`, `SetCollision`, `SetRadarBlip`, `ResetCutscene`,
      `SpecialObject`, `OverrideRunSpeed`, `SetOnHitFrequency`, `GetSpline`), ~40 raised
      (`CreatureSet` 53% to 97%, `VisorakAttackShort` 48% to 85%, `JumpToGoalPos` 26% to 69%,
      `JumpAttack` 25% to 63%, `SetMinHealth` 41% to 76%, `HideFromPlayer` 38% to 65%...).
      Shared causes: the original advances the `NuStrIStr` result in place
      (`c += NuStrLen("x=")`, per site); `return 1;` at the end of the `if (ai)` block (per
      function); ~25 missing `// STRING:` markers (one literal differed: `StrafeAttack`
      searches `"times"`); block order. Logic bugs fixed: `SetMinHealth`'s `percent=` is a
      fraction of `MaxHealth`; `Shockwave` runs only on `init`; `CreatureSet` uses
      `NuStrRChr`; `JumpToGoalPos`/`JumpAttack` had the wrong body (the original builds and
      normalises a direction inline with `sqrtss`: a `VUVEC_LENGTH` asm macro). Run with
      `--also Action_` (every action, 5653 hooked): the level renders. Notes: `FloorF`
      `0x43cb40` differs only by the callee's name (src/library.h's `floor` entry is
      ambiguous); `"clockwise"` `0x5cc4c0` is its own literal in the original, pooled into
      `"anticlockwise"` in ours (`SpinAround`). Not reached: `FollowSpline3d`,
      `GetBoomerangTarget`, `SetVezon`, `CanReachPlayer`, `RoodakaMove`, `BohrokLaunch`.
- [ ] creature.cpp deep dive (a Sonnet worker; none exact): `Creature::Render` 58% to 89%,
      `UpdateAnimState` 55% to 88%, `GenerateLegoParts` 28% to 77%, `ProcessBegin` 30% to
      60%, `ChooseOpponent` 62% to 71%, `CheckFeetInWater`. Shared: the original inlines
      `NuMtxCopy` (16 unrolled moves) in some callers and calls it in others
      (`NuMtxCopyInline`; `UpdateTerrChar` and the constructor keep the call). Bug fixed:
      `GenerateLegoParts`' final-boss mask drop uses `FinalBossPositions[1]`. Unsolved: a
      by-value `VuVec` return assigned to a member is passed the member's address as the
      return slot in the original (`GetFootMtx` 32%, `ProcessBegin`, `UpdateTerrChar`);
      MSVC 7.1 always uses a temp for an assignment. `NewDefaultMove` 48% (registers).
- [ ] player.cpp deep dive (a Sonnet worker): exact: `FPSPlayer::GetPredictedPosition` 53% to
      exact (the original inlines `VuVec` `operator*`/`+` there: `static __forceinline`
      copies), `ResetToMtx` 91% to exact (no local sub-object pointer). Raised:
      `ProcessRecoil` 59% to 98% (`if (t == 1) {S} else if (t == 2) {S}`: duplicated bodies
      the compiler cross-jumps), `ProcessHealthPulse` 76% to 88%, `Terrain` 51% to 63%,
      `Render` 61% to 65% (a `GlowMode` switch: `Override` is set only for modes 1-3, as in
      the original), `ProcessContextMovement` (calls the out-of-line `VuVecMagOut` `0x48e980`,
      now defined in player.cpp), `OnDeath`, `stateHurt` (case order). Run with `--also`:
      the level renders, the per-frame ones ran 400-1230 times. Left: `ProcessMasks` 41%,
      `ProcessDeath`, `ProcessAutoLook`, `ProcessWeapons`, `RotateMasksTo`, `Jump`,
      `ProcessAbilityTrigger` (allocation), `Initialise` 76% (three copies of one block in
      the original), `IsHUDRequired`, the FPSPlayer constructor/destructor (need
      `FPSPlayer : Thing, Creature`).
- [ ] Float constants read from writable data, tree-wide (a Sonnet worker; new
      tools/floatdata.py lists the sites from a report): rare outside levelmgr.cpp. 10 globals
      added (`TURNPREDICTIONANGSCALE` `0x5fa520`, `NextCheckHalf` `0x5fa38c`,
      `ShopToaHeightPad` `0x600850`, gameai.cpp's `AIStuckTimeTol`/`AISpecialMoveDist`/
      `AISpecialMoveHeightTol` `0x6009b0`-`0x6009c4`, levelmgr.cpp's
      `AbilityTriggerNearSqr`/`HelpSqr` `0x604acc`/`0x604ad0`, debris_pc.c's two
      `0x611d60`/`0x611d70`), and `ai_moveradius` `0x608804` used for the `+ 0.1f`s in
      `Action_StrafeAttack2`/`Action_MoveToLocator`. Six functions raised a little
      (`UpdateAiPad` 69% to 73%), none exact. Found on the way: `CalcGameCompletion`'s Toa
      weight was one ulp off the original's 13/180 (fixed); `Action_JumpToGoalPos` `0x43f860`
      26%: the original's body uses SSE `sqrtss`, so our source may be another function's;
      `RayCastCapsule` compares a qword where the original reads a dword;
      `NuRndrBurstObjAdd`/`GUI_FlashWindow` copy floats through the FPU in the original.
- [ ] Mid-match pass 2 (a Sonnet worker; all 238 diffed, ~35 worked; the rest of the 60-85%
      small-function band looks like allocation/layout noise): exact: `Profile::GetRequirement`,
      `Profile::GetLocked` (a value read at entry is an initialised declaration; `Y <= 2` for
      `cmp 2; jg`); effective: `CharacterResidentManager::ProcessDebugStuff` (`i = 0` just
      before its loop). Raised: `Profile::NewGame` 75% to 88%, `GUI_GetNumHelpLines` 65% to
      85%, `ProcessWibble` 83% to 88%, `Profile::GetAllAchievements`, `PlasmaMgr::Process`.
      Not reproduced: `return 0` merged into the first occurrence in the original, the last in
      ours (`SoundQueue::GetStatus`, `FPSPlayer::IsHUDRequired`); `FixDisplayListBuffers`' one-case
      `switch`; `SfxBit`'s 16-bit `and ax`.
- [ ] 95-99.9% band, largest first (a Sonnet worker; all 106 diffed): 4 exact:
      `Profile::UpdateBionicleUnlocksAchievments` (1982 B; its callee `0x56ca20` is a real
      `NuOnlineAchievementAchieved`, a `jmp` to `NuEmptyFolded`, now in nuvideo.c),
      `NewCast` (1434 B), `NuFileExtInit`, `OpenCmdFile` (60% to exact: an inlined `strlen`).
      Raised: `SetOverrides` 95% to 99.5% (run with `--also` at boot), `ShaderGenWriteHeader`
      99.8%, `WaterArc::Process` 98.9% (`ray.Dot(ray)` for the squared sums), `NuDatOpenEx`
      98.6%. Effective: `GUIQueryList::NewQuery`, `PickupManager`'s constructor and
      destructor (the folded `DynDebris::~DynDebris`), `WeaponResidentManager::LoadAll`,
      `GUI_DrawMaskIcons`. Given up: `FileLoadSingleEffectType` 99.7%, `NuRainProcess` 97%,
      `CreateKeyMenu` 97% (a `float` local makes reccmp lose the function), `RefreshUI`,
      `CalcFrameTimes`, `FindNearestRTL`, `GuiDataBank::GuiDataBank` 99.7% (folded GUI list
      vtables), `SplashDamage`, the GenDebIndex family (a float temp sharing the int's slot),
      `VFX_LoadData`, `GUIMaker::DrawChar`, the five `*_ProcessConstraction`,
      `ButtonWall::ProcessLinkUpWindow`. Not reached: `NuRndrQueueGobjEx`, `buildFrustrum`,
      `NuGCutRigidCalcMtx`, `NuMtxAlignZ`, `SoundQueue::SoundQueue`, `GUIMaker::Render` and
      the rest of the list's small end.
- [ ] levelmgr.cpp deep dive (a Sonnet worker): no helper inlined in some callers and called
      in others (all 69 call lists compared). Shared cause: float constants the original
      reads from data globals (`5.0f` at `0x604af0`, `25.0f / 4.0f` from `0x604aa4`/
      `0x604aa0`, `v111`): 5 exact: `GetCheckpointMtx`, `RenderFootPrints`,
      `ProcessComplexShadows`, `ProcessFootPrints`, `InitSkydome`. Raised:
      `GetReflectionMtx` 24% to 65% (`MTX_COPY`, `Pos.x > Min.x && Pos.x < Max.x`, the bound
      arrays in locals; 391 calls with `--also`), `GetReflectionPos` 44% to 64%,
      `ProcessContextMovement`, `AddEdgeCollisionToTerrSeg` (parameter order sets a static's
      ecx/edx). Open: `AddProgressTask`'s inlined `GameProgress` constructor,
      `DayNightStuff::Process` (a hidden 16-byte temp), `SetCurrentProgressPos` (a same-file
      callee's register knowledge), copies from `DAT_00652cbc->Pos` (`add reg, 0x6e0` first).
- [ ] aisys.c deep dive (a Sonnet worker): the original inlines `WithinConnection` four times
      into `AISysGetPathPos` and calls it elsewhere: a second `static __forceinline` copy took
      `AISysGetPathPos` 7% to 78% (~4.9 KB). Exact: `ResetAIMessageSys`,
      `AIMoveDirectlyToDestination`. Raised: `WithinConnection` 43% to 69%,
      `AISysLoadPakFile` 60% to 66%, `AIWander` 66% to 71%, `GetNextConnection`,
      `CheckAIMessage`. Run with `--also` (the level renders; `AISysCharacterTestPathCnx` 1,216
      calls). Unsolved across the file: whether MSVC keeps the constant 0 in a register
      (`RowMoveTowards`, `AISysProcess` vs `RowMoveWander`, `AISysLoadPakFile`), and
      callee-saved register choice (`AIPacketSelectRoute`). Lead: `CalculateRightIntersection`
      takes 6 stack and 2 register arguments in the original; ours has 9 parameters, some in
      ebx/ebp: a signature to check. `RowMoveTowards` 21%: the original's frame has one more
      slot.
- [ ] Mid-match pass over small functions at 60-85% (a Sonnet worker; ~35 of 269): 11 exact:
      `ToyResidentManager::ProcessCharAnim`/`toyMoveHit`, `FPSPlayer::CanIFireYet` (case
      bodies in the original's layout order), `Creature::DefaultMoveAnim`,
      `Creature::UpdateJump`, `AIMoveInstruction`, `GUIMaker::CloneWindow`,
      `CharacterResidentManager::ProcessEvenWhenPaused`, `eduiItemTextPickSetFmt`/
      `eduiItemSliderSetFmt`, `Collider::SetMinMax`. `DynoScene::CreateBox`/`CreateSphere`/
      `CreateEllipseY` 40% to 70% (a tagged `__forceinline operator new(size_t, int)` behind
      `DYNO_INLINE_NEW`, defined before the marked one). Given up: the matrix-multiply family
      (`NuMtxMul`, `VuMtxMul`, `MtxMul*`, 61-68%: each statement's sum term order differs),
      `NuPCVertexSize` (a `case -1` jump table), `FPSPlayer::ProcessHealthPulse`,
      `ShaderConditionPrecedence`, `CShopRoom::CanBuy`, `LevelManager::InitSkydome`.
- [ ] Large functions (700+ bytes), two Sonnet passes; none reached exact, so the totals
      didn't move. 70-89% (~12 of 112 looked at): `xConditions` 80% to 98% (the `param=` test's
      order; `AIScriptStrDup` inlined via a second `static __forceinline` copy; `char` locals
      were `int`), `Creature::GenericDamage` 74% to 89% (`(~(unsigned char)Flags) & 1`),
      `FPSPlayer::ProcessTarget` 72% to 77%, `FPSPlayer::Initialise`, `PuzzleSegment
      WaitingToStart`, `PickupManager::Process`, `VFX_Process`, `Action_RoodakaMove` +2-3.
      40-70% (~14 of 131): `ProcessBullets` 50% to 57% (one out-of-line `operator-` result
      passed to both calls), `FindBestTarget` 44% to 50% (the look-mode block first),
      `FindAbilityTrigger` 51% to 58% (a 16-field inline matrix copy), `GjkSimplex::penDepth`,
      `NewDefaultMove`, `Action_GoToLocator`. Run with `--also` (the level renders; the
      per-frame ones ran ~420 times). What's left in both bands is mostly register and slot
      allocation: these passes yield less than the small-function ones.
      `PCStencilCylinder` bug fixed (its second branch passed an uninitialised vector to
      `NuVecCross`; the original's two branches are identical there).
      Not reproduced: `LoadLevel`'s and `FrontEnd::Process`'s blocks laid out after the join,
      `GUI_DrawTextTicker`'s two arrays in swapped slots, `PCStencilCylinder`'s frame.
- [ ] Low-match triage, small functions under 60% (a Sonnet worker; ~70 of 213 worked; the
      rest register noise or several changes deep): 6 exact: `FindSpecialRooms`,
      `CreateObject<EdShootable>`, `FrontEnd::ExitAllZones`, `UpdateTheMaskGivenChoice`,
      `ShaderCompilerParser::ClearIncludes`, `GUI_GetSelectedLevelName`. Raised: `MtxAdd`
      2% to 99% (parameter order `(Out, A, B)`), `VuMtxAt::SetIdentityAt` 8% to 63% (a method,
      not a constructor), `CutSceneManager::ScenePresent` 60% to 81% (a thiscall member;
      `LoadScenes` 33% to 60%), `VuVecDotXZNormFirst` to effective, `DebrisWrapPosition` 54%
      to 91%, `Action_SetInvulnerable` 57% to 76% (run with `--also`: 94 calls),
      `GameProgressList::InsertBefore` 31% to 65%, `GenSplineFind` 51% to 73%, `RenderPoint`
      24% to 53%. Open: `DynoScene::CreateBox`/`CreateSphere`/`CreateEllipseY` (the original
      inlines `RigidBody`'s `new` and constructor; a file-wide `__forceinline` broke
      `LoadTerrainFromGscene`/`LoadPlatforms`: needs a per-function form),
      `NuDatFileLoadBuffer` (calls `NuDatFileSeek` out of line, which is `__inline` in
      nufile.c), `Creature::GetFootMtx`, `Profile::ActionPendingBionicleLevel` (`rep movsb`).
- [ ] Near-miss pass 4 over 89-95% (a Sonnet worker; ~90 of 134 diffed, 89-93%): exact or
      effective: `Rahkshi_`/`Vorahk_`/`Lerahk_`/`Brutaka_`/`Nidhiki_AttackOpponent` (write
      `1 << AttackMode`, not `1 << (AttackMode & 31)`: closes the boss pass's open item),
      `Panrahk_AttackOpponent`, `Lerahk_ProcessConstraction` (`if (health < 1) {...} else
      {...}`), `EdRef::EdRef` (`Size` stored before `Flags |=`). `Vorahk_ProcessConstraction`
      97%. Effective: `NuMtxInv`, `MtxInvertRigid` (scheduling), the debris orientation and
      shot-effect functions (folded `VuMtxRotateZ`/`NuMtxCopy`), `DynDebris::Render`. Given up:
      the other `*_ProcessConstraction` at 97.5-98.3% (the skip-if-not-2 jump goes to the
      first `ret` in the original), `Sidorak_AttackOpponent` 94% (a duplicated epilogue),
      `FaceInfo::stateHurt` 89%, `Action_MoveAwayFromPlayer(2)` 91%, `Action_CircleOpponent`
      91%, `NuTexAnimEnvProc` 89%, `GUIMaker::FindWindow` 90%, `GUIMaker::DrawBox` 92%,
      `fnAudioSample` 90%, `DrawParts` 93%, `BinkPlayerUpdate` 92%.
- [ ] Last stubs (a Sonnet worker): `CreateInstPuzzleByName` `0x47e240` 98% in its own
      src/game/levelmgr_puzzle.cpp (levelmgr.cpp's functions kept their scores; left: one
      bitfield clear `and byte [edi+0x4d], 0xdf`), `EffectsEdProcessTimeline` `0x531770`
      written (34%; it calls C++ thiscall members from C through `__fastcall` declarations and
      `/alternatename`), `GenDebIndexRadial` 67% to 71%. Run with `--also`: the level renders.
      Left: `DrawDebugDraw` `0x421ec0` (6386, debug-only drawing).
- [ ] Shader generator done (a Sonnet worker): `ShaderGenCompile` exact, `WriteVertexShader`
      99.8% (only where the prologue loads `info`), `WriteVertexOutput` 70%. `PCRndrDrawItemSkin`
      `0x558f50` written (72%, in nurndritem.cpp): run with `--also` it drew every character
      (643,534 calls) and the frames match a default run's to 0.7-1.2% RMSE. nushader.h: the
      98 `PCSEM_*` parameter indices (the engine's table `0x636f60`); nugscn.h: `NUGEOMPRIM`'s
      `nbones`/`bones[17]`.
- [ ] Big stubs (a Sonnet worker): written, run with `--also` (the level renders):
      `RegisterShootableSingle` `0x47d770` 74% (in levelmgr.cpp, no neighbour shifted; 4
      calls), `PCStencilCylinder` `0x556230` 45% (the body matches; the original's frame is
      0x2ac with ~0x118 used, ours 0xb0), `RadarMap::cropToCircle2` `0x594210` 46%.
      `ShootableDamageFn` `0x47c590` exact. `SpecialObject` split into
      edlevel/edspecialobj.h; its two constructors lost `throw()` (the original's callers have
      EH states). Left: `DrawDebugDraw` `0x421ec0` (6386).
- [ ] Editor/vfx/debris leftovers (a Sonnet worker): the language tables (new
      gamemenu/apilang.c, generated from the exe: `PcLangText[2402]` `0x60c560`,
      `PcActionNames[312]` `0x60eb40`, ~1000 strings), `PcCtlInitText` `0x526ac0` 99%,
      `ConfigInitUnknown5277b0` exact. Written: `GenDebIndexImprovedRadial` 97%,
      `GenDebIndexRadialStar` 98%, `EdEffectsEnter` 91% (17 key-editing matrices
      `0x6cb450`-`0x6cb870`, names inferred), `EffectsEdDrawTimeline` 74%, `edrtlDrawRTLInfo`
      87%, `VuMtxMul` 68%, `VuMtxSetRotateX` 43% and `VuMtxSetRotateY2` 50% (the original's
      unchanged-column self-assignments, which MSVC deletes). Possible swap to check:
      `PcMouseKeyNames` `0x3546728` holds pad names and `PcPadKeyNames` `0x3546be8` mouse
      names. Left: `EffectsEdProcessTimeline` `0x531770` (2674), `GenDebIndexRadial` 67% (try
      Star's ramp-test form).
- [ ] Near-miss pass 3 over 88.8-99.9% (a Sonnet worker; all 252 diffed and triaged, ~40
      worked, mostly 91-98%): 7 exact: `CreateCutSceneInfo`, `CreateSceneInfo`,
      `CreateCharacterInfo`, `CreateCutInfo` (the four allocators: `MemPtr->intaddr +=
      sizeof(X)`; `CutInfo()` `__forceinline`), `SquiggleMgr::Add`, `loadsaveCallEachFrame`,
      `SoundManager::MusicChangeRequired`. Effective: `CpuDetectFeatures`, `GUIMaker::DrawChar`
      (an immediate `0x800000` named `NuSound3VolumeTable[52]`), `LevelManager::ProcessMagnet`
      (a static's guard flag), calls to folded `NuMtxCopy`/`CalcPoiMtx` copies
      (`NewStatusBoss3D::Render`, `DrawLoadingPiraka`, `DynDebris::Init`, `RigidBody::Reset`...),
      vftable/ICF names (`GUIWindow`'s copy constructor, `GuiDataBank::GuiDataBank`,
      `GUIQueryList::NewQuery`). `AIScriptCopyState` 21%: the original inlines `AIScriptAlloc`
      for its two fixed-size allocations (a rewrite; it shifts `AIScriptBuildDerivedScript`).
      Given up: `xEndCreature` 98%, `Squiggle::Init` 98%, `RigidMass::SetBoxInertia` 96%,
      `NuMtxPreRotateX`/`NuMtxRotateX`, `NuRndrLineRect2di` 98%, `CreateFogEdMenu` 97%,
      `edrtlBurnoutFileLoad` 96%, `Profile::MemStateReadPending` 95%, `CreatureManager::Reset`
      92%, `GUIMaker::SetVirtualDisplaySize` 94%, `RigidBody::SetTransform` 95%,
      `AmbSfxMgr`/`DayNightStuff::FindSplines` 94%, `ShootableResetDrawPos`,
      `NuSpecialSetVisibility`, `FaceInfo::Process`, `Action_GoToLevelPath`,
      `Action_RequestPirCutScene`, `NewStatusLegoCount::Process`, `GenerateDynamicEllipse`,
      `DebrisRenderToTarget`, `VFX_LoadData`, `ProcessInputs`, `CalcFrameTimes`,
      `GUI_DrawTempNeedle`, `BoxGeom::GetMinMax`, `cbPtlGSortMenu`,
      `eduicbRenderSelWithClipColour`. Not worked: most of the 89-92% tail.
- [ ] nu2api render part 5 (a Sonnet worker): `RndrDebugLine` `0x5332d0` exact (out of line,
      `__declspec(noinline)`; `RndrOSphere` now effective, `RndrOSquare` 93%). Written, run
      with `--also` (the level renders; `NuCameraClipTestExtents` 223,679 calls,
      `NuHGobjRndrMtxDwa` 3,321): `NuRndrBurstObjEnd` 92%, `NuCameraClipTestExtents` 86%,
      `NuHGobjRndrMtxDwa` 77%, `NuRndrFlushPrims` 77%, `ANI_SimpleAni3PlayerV4Joint_Blend` 46%,
      `NuRndrGScnObjClipFlag` 39%, `NuPartDrawBatch` 18% (frame 0xb4 vs our 0x8c).
      `NURNDR_STREAMREC` is the full 0x144 bytes; `pc_shadstore` 0x118 entries; `pcvu_one`
      `0x616b70` is really the far-clip splat (a union now).
- [ ] Small leftovers (a Sonnet worker): 37 exact: 11 classes' flag-less scalar deleting
      destructors (`SYNTHETIC`), `DynoMem<DynoScene/Platform>::operator delete`,
      `SpecialObjectManager` as a real `EdSubSystem` + `EdClassInterface` class (vtables
      `0x5dbffc`/`0x5dbfd4`, `0x6c7eac`), `EdObjectNameControl` (7), `SplineTool`/`CursorTool`
      (`theSplineTool` `0x968a64`, `theCursorTool` `0x968aa0`), `GenerateRigidObject`,
      `EdShootableHelper`'s constructor. Written: `CursorTool::Process` 78%, `EdDrawCube`
      98%, `CalcPoiMtx` 93% (the guard flag `0x64ccc0` can't be annotated), `GenDebIndex`
      95%, `GenDebIndexRadial` 67%, `GenDebIndexRadialRotor` 75%. Pieces of the function
      before (nothing to write): `0x40f551`, `0x492dca`, `0x427829`. Not emitted out of line in
      our build: `VuVec::operator*=`/`+=` `0x405660`/`0x4056e0`, `BoxGeom`'s constructor
      `0x59fe20`; `0x4bb7e0` is `GUIInteraction`'s generated copy constructor. Left:
      `GenDebIndexImprovedRadial` `0x4e4230` (862) and the star variant `0x4e45a0` (910),
      `0x419b20` (a sized `operator delete` on `CreatureList::memblk`, owner unknown), the
      language tables `0x526ac0` (1494; ~60 table globals), vfx_ed.c's `VuMtx` rotations
      `0x52d610`/`0x52d680`, `0x52d6f0`, `EdEffectsEnter` `0x532290`, `0x531770` (2674),
      `EffectsEdDrawTimeline` `0x52fba0` (2558), `edrtlDrawRTLInfo` `0x4f2c20` (1932).
- [ ] nu2api part 3 (a Sonnet worker): 34 exact. DynoEditor (new DynoSDK/Editor/DynoEditor.h):
      `EdRefRigid` (vtable `0x5f0db0`, `SetMemberData`), `DynoEditorInitialise` `0x59e5b0`,
      `Rigid`'s constructor/destructor and accessors, `RigidHelper` (scenemgr.h's
      `RigidBodyPool` renamed; `theRigidHelper` `0x3543174`, `theEditorObjectHelper`
      `0x6c7ee0`). The five `ShaderFormat*` helpers exact once `static` (eax destination).
      The shader generator (new shadergen.h, pc/shadergen.cpp, pc/shadergen_tables.cpp: 60
      tables `0x619e00`-`0x61a534`, 274 strings, generated from the exe): `ShaderGenGenerate`,
      `AppendSemantic` exact. Written, run with `--also` (the level renders):
      `ShaderCompilerBase::Configure` `0x58e9f0` 60% (frame layout; the inlined stage-0
      predicates want inline members with early returns), `ShaderParameterDefault` 97% (now a
      member), `WritePixelShader` 89%, `WriteVertexInput` 94%, `WriteHeader` 98%,
      `AdaptDescriptor` 97%, `RigidHelper::CreateObject` 61%, `EdRefRigid::GetMemberData` 99%.
      Left (stubs in src/stubs, kept out of shadergen.cpp so `Generate`'s calls survive):
      `ShaderGenWriteVertexOutput` `0x58a100` (1664), `WriteVertexShader` `0x58a780` (1685),
      `ShaderGenCompile` `0x58b290` (459).
- [ ] nu2api part 4 (a Sonnet worker): 5 exact: new gamelib/pc/debris_pc.c (`DebrisInitChunk`,
      `DebrisInitDmaDebType`, `NuPartDrawChunk`; debris.h's `PartHeader` is the PC's 0xa4c
      layout, not the PS2's 0x890), `NuRndrItem` `0x53c4b0` (449,448 calls in the smoke test),
      `NuRndrAxisArrowsMtx`. Written, run with `--also` (the level renders):
      `GenericDebinfoDmaTypeUpdate` 46%, `NuPartSetRepeatBox` 45%, `NuInitBloom` 77%,
      `NuRndrSetSpecularLight` 60%, `ANI_SimpleAni3PlayerV4Joint` 35% (didn't run in the test
      level). Left: `NuRndrFlushPrims` `0x5340b0` (1199), `NuPartDrawBatch` `0x534570` (1790,
      a 10-argument cdecl; new stub), `ANI_SimpleAni3PlayerV4Joint_Blend` `0x552180` (1238),
      `NuHGobjRndrMtxDwa` `0x53cdc0` (1124), `NuRndrBurstObjEnd` `0x53c6b0` (1530),
      `NuCameraClipTestExtents` `0x53da80` (2252), `NuRndrGScnObjClipFlag` `0x53b5a0` (2409),
      `0x531770` (2674), `PCRndrDrawItemSkin` (3232), `PCStencilCylinder` (4251).
- [ ] Near-miss pass 2 over 85-99.9% (lowest first, a Sonnet worker; 85-88.8% covered, about
      230 of 336 not reached, mostly 89-99.9%): 8 exact: `Condition_CanSeeOpponent`,
      `Action_AttachTo`, `GUI_ToggleVibration`, `Action_SetReturnToState`, `SolveQuadratic`,
      `WeaponResidentManager::Unload`/`InitialiseOnce`, `charbaseIteratePOIData`. Effective:
      six scalar deleting destructors at 90.91% (the base destructor folded),
      `WeaponResidentManager`/`FaceResidentManager::LoadAll` (a loop bound's name),
      `ButtonWall`/`CShopRoom::InitTargetHolder` (a folded `NuMtxCopy`). Given up:
      `Condition_NearestPlayerToLocator` 92%, `MusicChangeAllowed` 86%,
      `CRC_ProcessStringIgnoreCase` 86%, `AIScriptNextAction` 86% (a bitfield `|= 1`),
      `Action_RetreatFromOpponent` 92%, `ProcessComplexShadows`, `NuFileSeek`,
      `GUI_DrawGoldCanChris` 86%, `Credits::Process` 87%, `GUI_GetLegoCount` 90%,
      `FPSPlayer::PickupCounter` 98%, `InitBossHearts` 86%, `NuFileAlign` 99%,
      `DynoScene::UpdatePlatforms`, `NidhikiMoveAnim`.
- [ ] nu2api stubs part 1 (`0x530000`-`0x570000`, a Sonnet worker): 45 exact: new
      edtools/stded.c (the colour picker and its callbacks, sub-menus,
      `NuRndrUpdateCameraPlane`), gamelib/pc/debris_d3d.cpp, edlevel/edbase.cpp (`BaseEditor`,
      `EditorSettings`, VTABLE `0x5df470`), edlevel/edpropertytool.cpp (a real `EdTool`, a new
      `PropertyTool`), nurndr.c (`NuRndrClear`, `SwapScreen`, `ResetStreams` (16,603 calls in
      the smoke test), `SetEnvMapMtx`, `NuLgtRenderAll`, `NuBurnoutRender`), the shadow and
      stencil checks, `NuTexInit`, `NuSpecialClear`, `NuFileInitLock`. Written:
      `NuRndrStreamInit` `0x556190` 88% (run with `--also`: the level renders),
      `AddColourPick` 93%, `RndrOSphere`/`RndrOSquare` 97/91%, `PropertyTool::ProcessMenu`
      88%, its deleting destructor 91% (folded `~EdTool` in the original). Placeholders
      `src/stubs/0x3513de8.c`, `0x3513e08.c`, `0x34935b4.c`. Left (Ghidra sizes): `0x531770`
      (2674), `GenericDebinfoDmaTypeUpdate` `0x533720` (1897), `DebrisInitChunk` `0x533e90`
      (199) and `DebrisInitDmaDebType` `0x533f60` (97) (need debris.h's `PartHeader` at the
      PS2's 0x890 bytes), `NuRndrFlushPrims` `0x5340b0` (1199), the debris draw `0x534570`
      (1790), `NuPartDrawChunk` `0x534c80` (206), nu3d_stubs.c's `0x53b090` (816), `0x53b5a0`
      (2409), `0x53c4b0` (463), `0x53c6b0` (1530), `0x53cdc0` (1124), `0x53da80` (2252),
      `0x543f50` (773), `0x54f480` (787), `0x551ab0` (1732), `0x552180` (1238), `0x55ac00`
      (462), `PCStencilCylinder` `0x556230` (4251), `PCRndrDrawItemSkin` `0x558f50` (3232).
- [ ] Near-miss pass over 85-99.9% (a Sonnet worker; about 90 of 327 looked at, the top of the
      never-tried list): 7 exact: `WeaponManager`'s constructor and destructor (a missing
      VTABLE marker `0x5d8f40`), `edpartLoadPage` (the store goes to `0x6c8908`, now
      `edbits_part_general_page`), `ShaderLexicalSlice::HeapCopy`, `cbPtlSelGCode`,
      `edppPtlPlace`, `Action_SetCircleDirection`. `PickupManager`'s constructor/destructor
      97-99% (VTABLE `0x5d5100` added; left: the array destructor's `DynDebris::~DynDebris`
      push resolves to another folded copy than `0x48ce10`). Effective: `RefreshUI`,
      `AISysCheckAntinode_Rectangle`, `FileLoadSingleEffectType`. Given up:
      `Action_MoveAwayFromPlayer` and siblings (91-93%), `GUI_DrawVorticesCount` 92%,
      `eduicbProcessTexturePick` 95%, `charbaseAllocInstByCharDef` 87%, `GUI_DrawMaskIcons`
      99.4%, `Action_FaceOpponent` 86%, `IntegrateVelocity`/`IntegratePosition`.
- [ ] nu2api stubs part 2 (`0x570000` up, a Sonnet worker): 11 exact: `CompileToBuffer`
      `0x591410`, `NuShaderManagerInit`/`Setfv`, the inline `ShaderSourceNode` constructor and
      `SoundVoiceManagerPC::StopVoice` (markers on the in-class definitions), `RenderTri`,
      `RigidBodyPool::Clear` (really `RigidHelper::ClearAll`; new
      DynoSDK/Editor/DynoEditor.cpp), `NuRndrItemDistance`, `CpuDetectFeatures` `0x5840e0`
      99% (new nuwin32/cpuid.cpp: one `__asm` block and `__try/__except`). Written, run with
      `--also` (the level renders; the shader parser's functions ran 400-600 times):
      `ParseDeclaration` 68%, `LoadInclude` 65%, `ParseExpression` 55%, `NuPCShaderLookup`
      `0x58b470` 23% (new nushaderdecl.cpp; the 19440-entry declaration cache `0x351fc50`).
      library.h: `_strdup`, `_except_handler3`, `vector::_Insert_n`, two d3dx imports.
      `pc_gpu_table` is 269 entries (it overlapped the CPU vendor strings). Left: `Configure`
      `0x58e9f0` (2946), the shader generator `0x5898c0`-`0x58b290` (~5.4 KB; ~20 string
      tables at `0x619e00`-`0x61a524`), `RadarMap::cropToCircle2` (4117), DynoEditor's
      `EdRefRigid` (vtable `0x5f0db0`) with `DynoEditorInitialise`, `Rigid`'s constructor and
      destructor, `RigidHelper::CreateObject`, `RigidBodyPool::Reset` (scenemgr.h's
      `RigidBodyPool` is really `RigidHelper`), the STL instantiations `0x591940`-`0x593520`.

### M3: gameapi (game framework)

Done by parallel Sonnet workers in workspaces (`docs/parallel.md`). Each is reviewed and
merged through `tools/workspace.py merge`. Hook tests are batched per wave.

- [x] `gameapi/gamelib/audio.c` part 1 (`0x4c18a0`–`0x4c3e20`, the game's sound layer over
      NuSound): 28 exact, 5 near (`CRC_ProcessStringIgnoreCase` 86%, `SfxBit` 72%,
      `GetSfxIdN` 97%, `PlaySfxByIdEx` 54%, `InitSoundInfo` 97%, `fnAudioGroup` 93%).
      - **gameapi is built with `/Op`** (`tools/build.py`). The original's int→float
        conversions round-trip through memory (`fild; fstp [t]; fld [t]`), and it keeps
        `fdiv` by constants. `SetMusicVolume` matches only with `/Op`. edgra's 16
        functions score the same either way.
      - `fnAudioAudio` (`0x4c2210`) and `fnAudioSample` (`0x4c2230`, stubbed) are statics
        that `pc_objects.csv` doesn't list; they're in the `audioCom` parser table
        (`0x607fb8`). The PS2's `GroupBuffer_MakeGroup`/`AddToGroup` are inlined into
        `fnAudioGroup` (`static __inline`).
      - `NuSoundPlay` and `NuSoundPlayPri` are one function on PC (`0x572770`, ICF).
        `NuSoundFlushLoops` and `NuSoundCancelCheckStereo` fold to the empty function.
        New `nu2api/nusound3/nusound.h`.
      - Part 2: `0x4c2ef0` (a static with register arguments that plays a stereo stream
        from an offset), `MusicPreSeek`, `PlayMusic`, `PlayCutMusic` (`0x4c32d0`) and
        `0x4c34c0`/`0x4c37f0`/`0x4c3950` (probably PauseGameMusic/RestoreGameMusic,
        SwapMusic and SoundUpdate). `0x617a1c` is unplaced (PS2 `NUSOUND_STREAM_3`?).
- [x] `gameapi/edtools/edfile.c` (`0x532530`–`0x532b20`, the editor's buffered file I/O)
      and `edcam.c` (`0x4f62e0`–`0x4f6ca0`, the editor camera): 28 of 29 exact.
      `do_Pad_flymode_camera` is 86.9%: its frame slots are shifted by 4, and its
      multiply chains have their factors in a different order. `edcamGetEdCam` and
      `edcamGetPosPointer` are one ICF-folded function at `0x4f6ca0`. A second, independent
      confirmation of `/Op`: flymode went from 37% to 89%.
      - `0x580990` is `NuPs2ApplyDeadZone`: the PS2 edcam calls it. The naming pass had
        guessed `DeadZoneValue`; `docs/pc-names.csv` is fixed.
- [x] `gameapi/rtl/rtl.c` part 1 (real-time lighting: light sets, the light grid index,
      dynamic lights, burnout sets): `0x4ebd10`–`0x4ecbd0`, 9 exact. Near: `rtlDynamicAlloc`
      82%, `rtlResetEx` 80%, `IndexLights` 76% (MSVC rewrites `(int)x + 1` as
      `1 - (int)-x`). Four statics (`InsertLight`, `rtlAntiLight` (name ours),
      `rtlCalcLights`, `rtlNextLight` (name ours)) are written but are only emitted once
      their caller `rtlApplySetScaleLoop` (`0x4ecc20`) exists: part 2 starts there. The
      editor UI (`edrtl*`, `InitUI` `0x4f3b60`) is later in the range. Places `nuvec_x`/
      `nuvec_y` (`0x617548`/`0x617554`).
- [x] `gameapi/gamelib/edgra.c` part 1 (the grass/clump scenery editor's core,
      `0x51c5e0`–`0x520c40`): 14 exact (Setup, Start/StopPage, InitAllClumps,
      ClumpsReset, both Nearest searches, InstancePlace, Clump/InstanceCreate,
      Clump/InstanceDestroy, FileSave, SortVectorBuffer, LoadPage). Near: `ClumpPlace` 84%,
      `DoInput` 88%, `InstanceDestroy` 96%.
      - A fourth confirmation of `/Op`. The worker's tree predated it. Merged with `/Op`,
        the two Nearest searches went from 64–67% to 100%, and `ClumpPlace` from 65% to 84%.
      - The object is about 74 functions on PC (`0x51c5e0`–`0x5212a0`), not the 26 in
        `pc_objects.csv`. Part 2 is `edgraCalculatePage` (`0x51c690`, 2394 bytes),
        `DrawCursor` (1559 bytes) and the menu graph. The menu graph is reachable only
        through `edgraInitOptMenu` (`0x5209d0`, static) and `edgradesc`. Its statics have
        to be written together, since MSVC drops unreferenced ones, and it needs the
        `edui` constructors. `0x5212b0` (0x70 bytes) is unidentified. `NewTerrain.o`
        starts at `0x521320`.
      - The PS2's unsigned EdFile writers are folded into the signed ones on PC. They're
        `edfile.h` aliases (function-pointer casts that keep the caller's zero-extension).
        `0x6c8904` is a placeholder `edbits_editmode` (a guess from use).
- [x] `nu2api/nuwin32/d3dCalls.cpp` part 1 (the PC layer's Direct3D wrappers,
      `0x580a60`–`0x5818ff`): 51 of 52 exact, the first PC-only file. Each wrapper calls
      the device through its vtable and passes the result and its own name to the empty
      error check (`NuPCEmptyFolded(int, const char *)`). `PCDeviceCheckFormat` is
      68.5%: its `/Od` locals sit in a different order, and declaration order doesn't
      change that.
      - The `nuwin32` project is built `/Od /GF` (unoptimised, with pooled strings). Its
        wrappers are `extern "C"`: with C++ linkage, the C callers in `dsplay_bink.cpp`
        and `nutex.c` dropped.
      - All eleven D3DX imports are in `tools/lib/d3dx9_30.def`, and every D3DX import
        thunk is annotated in `library.h`.
      - Part 2 is `0x581900`–`0x5858c2`: the `PCDISPLAY` methods and `PCEFFECT`.
      - Open: `folded.h` declares its stubs without prototypes, which C++ can't call.
        d3dCalls declares what it needs itself. Make `folded.h` C++-safe (e.g. `(...)`
        under `__cplusplus`) before the next C++ PC file.
- [x] `gameapi/rtl/rtl.c` part 2 (`0x4ecc20`–`0x4ee250`): 8 exact (`rtlCalcShadow`,
      `rtlApplySetScale`, `rtlProcessLights`, `rtlAlloc`, `rtlFree`, `fogAlloc`,
      `fogFree`, plus part 1's statics `InsertLight`, `rtlAntiLight` and `rtlNextLight`
      (`static __inline`, inlined at 3 of its 5 calls as in the original) now emitted
      and exact). Near: `rtlProcessLight` 94%, `rtlApplySetScaleLoop` 87% (two stack
      slots swapped), `rtlCalcLights` 72%, `rtlApplyModifiers` 38% (same instructions,
      different callee-saved registers).
      - Part 3 is the editor side: `edrtlSaveUndo` (`0x4ede50`) and the undo/redo group
        (`0x4edf20`…), then `0x4ee2a0` onwards (`edrtl*`, `InitUI`, `cb*`). These need
        `edui` types. The worker's report lists the undo globals it inferred
        (`0x6c755c`–`0x6c7568`, `0x6c7454`, …) and the remaining `.data` near
        `0x608cf0`.
- [x] `gameapi/vfx/vfx_sys.c` part 1 (the VFX script system: cutscene requests, the
      17 `fnVFX*` script commands in the `VFX_com` table at `0x6082c0`, init/load, trigger,
      query): 39 exact, 14 near. 13 of the near ones are instruction-identical except for
      their call to the header-static `NuMtxCopy`. They count as effective since the
      `offsetmatch` fix for ICF-folded header statics, which lets any file call
      `NuMtxCopy`. `VFX_LoadData` 95% (`fp` in `edi`, not `esi`).
      - Part 2 (another worker, 2026-11-19): `VuVec::Magnitude` `0x401000` exact (SSE, as
        inline asm in `DynoSDK/VuVec.cpp`; 26 callers), `VFX_DrawDebug`, `VFX_GetByNum`
        `0x4ce4c0`. Not exact: `VFX_SaveData` 89%, `VFX_Process` 74%, `VuMtxRotateZ`
        69%, `VuMtxMult` 65%, `VFX_RotateMtxToFaceOn` 64%, `VFX_Render` 35%,
        `VFX_UpdateSystems` 30% (frame 0x164 vs 0x204). C calls the C++
        `VuVec::Magnitude` through `/alternatename`.
      - The object is `0x4cc5b0`–`0x4d1250`. The 17-function hole in `pc_objects.csv`
        (`0x4ccc24`–`0x4cd6e0`) is the script handlers. Part 2 covers:
        - `VFX_SaveData` (`0x4cee20`, 2 KB of formatted text)
        - `VFX_RotateMtxToFaceOn` (`0x4cf6a0`), which needs `0x401000`, an SSE `VuVec::Mag`
          with 26 callers
        - `0x4cf950`/`0x4d0300`/`0x4d0b10` (UpdateSystems/Render/Process?) with the
          static `VFX_DrawDebug`
        - the static matrix helpers `0x4cc5b0`/`0x4cc720`, which vfx_ed shares
        `0x4d11a0`–`0x4d1250` look like aiscript.
- [ ] `gameapi/vfx/vfx_ed.c` (`0x52d880`–`0x532525`, new; a Sonnet worker): about 75
      functions, most exact (the effects editor's menus, pickers, sliders, key editing,
      tooltips); Ghidra knows only ~15 of them. `VuMtxSetRotateY` `0x52d570` (before the
      object) is here too. Near: `cbEffectCreateKey` 99%, `CreateKeyMenu` 97%,
      `cbEffectsCreate`/`EdEffectsUpdateTestMtx` 89%, `cbEffectRename` 46%. Left:
      `EffectsEdDrawTimeline` `0x52fba0` (2.5 KB, stubbed), `EffectsEdProcessTimeline`
      `0x531770`, `EdEffectsEnter` `0x532290`, `EdEffectsProcess` `0x5321f0`, `0x52d6f0`.
- [x] `gameapi/ai/aisys/aisys.c` part 1 (`0x4d8f20`–`0x4db740`: setup, the 17 `InitFn_*`
      setters, interrupts, groups, antinode checks, paths): 31 exact. Near:
      `CreatureAntinodeInteraction` 98% and `CharacterSetPath` 98% (only `_allshl`/table
      relocations), `Antinode_Rectangle` 99.7%, `CreatureInteraction2D` 74%,
      `AISysProcess` 70%, `AIPathNodeDistanceToPathNode` 59% (register allocation).
      `AIPathSysLoad` (94% when checked) and the `__inline` `AISysBufferAlloc` are only
      emitted once their part-2 caller (`AISysLoad*`) exists. `AIAntinodeCullSingleFrame`
      is an unannotated `__inline` helper; part 2 annotates its own copy at `0x4e0870`.
      Part 2 starts at `0x4db790`.
- [ ] `gameapi/gamelib/debris.c` part 2, `rtl.c` and `edpart.c` leftovers (a Sonnet worker,
      2026-11-19): 8 exact. debris.o starts at `0x4e4a90`, not `0x4e4e20`: `CreateCopyMat`,
      `DebrisTrashableSetup`, `AddChunkToRenderStack` (`0x4e4d80`; Ghidra pairs it with
      `LinkDmaParticalSets`) exact, and `DebrisMtxRotateY`. Near: `DebrisSetup2` 98%,
      `DebrisMtxRotateX` 94%, `DebrisRenderToTarget` `0x4eb970` 93.5% (name ours), the
      four `AddVariableShotDebrisEffect*`/`Orientation` 90–92% (code identical: the original
      calls vfx_sys.c's `VuMtxRotateZ`, its ICF twin), `DebrisDraw` 46%.
      `edrtlCalculateBurnout` `0x4f2120` 70.5%; `edrtlDrawCursor`/`Light`/`RTLInfo`/
      `FogInfo` (`0x4f24e0`–`0x4f33b0`) still stubs. `DebMat` starts at `0x3556b40`.
- [ ] `gameapi/effects/objects/edpart.c` (`0x504b50`–`0x50d1f0`; a Sonnet worker finished
      it): 129 of 146 exact, 16 at 93–99.8% (mostly a loop-end or array-end address),
      `edpartDrawCursor` `0x504ff0` (4.7 KB) exact 2026-12-04. The editor's menus,
      save/load (`edpartLoadSingleType` runs at level load), `edpartDoInput`,
      `edpartProc`, the `EDREG edpartdesc` table `0x609158`. Far: the world and things
      instance menus 64–73% (0 and 1 in swapped registers). The emitter code indexes
      `part_emits[512]` against a 40-entry array (the debris editor's code reused).
- [x] `gameapi/gamelib/debris.c` part 1 (`0x4e4e20`–`0x4e7b10`): 31 exact. Replaces the
      engine's debris stubs and moves `debtab`/`debkeydata`/`globaltime`/`timeincrement`
      into the file. Near: `RemoveAnyChunkControls` 98% (an end-of-array address),
      `DebrisDrawCalculateClipBoxes` 77% (needs `NuMtxCopy`, see vfx). Part 2:
      `AddVariableShotDebrisEffectTimed5` (`0x4e5cd0`, 2.8 KB, stubbed),
      `DebrisProcessControlChunks` (`0x4e6bc0`, 2 KB; calls `SolveQuadratic` `0x4e37b0`
      and `LinkDmaParticalSets` `0x5809e0`), then `0x4e7b40`… to `0x4ebce0`.
- [x] `nuwin32/d3dCalls.cpp` part 2 (`0x581900`–`0x5858c2`): 57 exact, 9 near.
      - Covers the `PCDISPLAY` methods (constructor, `CreateOrResetDevice` at 2.7 KB,
        `InitializeFactory`/`Adapter`, the default targets, the frame timer), the quality
        level, shadow map and offscreen/extra targets, and `PCCreateEffects`. Also the
        `PCEFFECT` slots (`pc_effects[10]` at `0x35187b0`, 0x2f0 bytes each, with 79
        parameter handles) and the GPU vendor detection.
      - `pcdisplay.h` now has the layout up to 0x274.
      - Most near-misses are `/Od` local stack-slot order (`PCBuildResolutionList`,
        `PCFindDisplayMode`, `UpdateFrameTimer`, `PCDetectGpuVendor`), which declaration
        order doesn't control, or unused locals the original's frame keeps.
        `PCCreateEffects` (94%) needs the six embedded effect binaries (`0x5e35b0`…)
        defined as data. They're the only unresolved externals besides `WinMain`.
      - `CpuDetectFeatures` (`0x5840e0`) is the game's copy of Intel's cpuid sample
        (inline `cpuid`, `__try`/`__except`). It can't be written without `__asm`.
      - `tools/lib/d3d9.def` added (`Direct3DCreate9`).
- [x] `gameapi/gamelib/audio.c` part 2: `PlayAMusicOffset` (`0x4c2ef0`, a static with
      register arguments, name ours), `MusicPreSeek`, `PlayCutMusic`, `RestoreGameMusic`,
      `SwapMusic` and `SoundUpdate` exact. `InitSoundInfo` is now exact,
      `fnAudioGroup` 98.6%. `fnAudioSample` is at 88% (registers) and `PlayMusic` at 94%
      (tail store order). `NUSOUND_STREAM_3` (`0x617a14`–`1c` holds `_1`–`_3`) is
      placed as a stub global; the rest belong to `nusound.cpp`.
- [x] `gameapi/edtools/edui.c` part 1 (`0x4f6cb0`–`0x4f8880`, the editor UI: menus,
      items, gradient picker): 23 exact. Only 14 are scored so far: 10 callback statics
      and 4 `__inline` functions aren't emitted until part 2's item constructors
      reference them. Near: `RGBtoHSV` 93%, `eduiDrawDisabled` 92%,
      `eduicbRenderSelWithClipColour` 92%, `eduicbRenderTextPick` 84%,
      `eduicbRenderCheck` 79%, and `eduiRenderGradBar`/`Box` and `eduiItemSetText`/
      `TextPickSetFmt` about 65–70% (register-convention statics, call order).
      - `edui.h` has the PS2 `EDUIITEM` (0x44, with `EDUIITEM_*` subtypes) and
        `EDUIMENU` (0x3c) and the whole module's prototypes. edgra part 2 and rtl part 3
        were waiting for these. `eduiMenuAddItem` and `AddItemLast` are one ICF-folded
        function at `0x4f7380`.
      - Part 2 starts at `0x4f88d0`.
- [x] `nu3d/pc/nustream.c` (`0x544260`–`0x5447b9`, new): all three exact.
      `NuRndrTriStrip3dQueue` (`0x544260`, 1.2 KB, name ours) is a plain loop over the
      render queue's inline vertex helpers (`NuRndrAddVtx3dInline` moved into `nurndr.h`);
      `/O2` unrolls it by four.
- [x] `nusound3/pc/nusound.cpp` (the PC sound layer, `0x5717b0`–`0x5743b4`): 47 exact +
      1 effective of 66.
      - Covers the `SoundVoiceManagerPC` voices (0x30-byte slots), the NuSound API entry
        points, `WavReader` and the streaming `SoundQueue` thread. Samples are `.rad`;
        streams are RIFF `.wav`.
      - Built `/O2` (the project default). Uses the PlatformSDK's `dsound.h`, with
        `#pragma comment(lib)` for dsound/winmm.
      - Near: `UpdateVoices` 55%, `SeekTime` 56%, `GetStatus` 67%, `Run` 67%,
        `FillBuffer` 66%, and register allocation in `Init`/`AllocateVoice`/`LoadSample`.
      - Renamed callers: `nuapi.c` calls `NuSound3SuspendForFocus`/`ResumeAfterFocus`,
        and `dsplay_bink.cpp` calls `NuFmvStopSound`/`NuFmvGetSoundFactory`.
- [x] `gameapi/ai/aisys/aisys.c` part 2 (`0x4db790`–`0x4e2e90`, the whole rest of the
      object): 13 exact, 26 near. Part 1's `AIPathSysLoad` (94%) and
      `AISysBufferAlloc` (100%) are now emitted.
      - `0x4e0870` is `ResetAIMessageSys`, not `AIAntinodeCullSingleFrame`.
      - `AISysGetPathPos` (5.3 KB, 7%) is blocked on `WithinConnection` (43%), which it
        inlines three times. The `RowMove*` and `Calculate*Intersection` functions aren't
        examined yet.
- [x] `gameapi/gamelib/debris.c` part 2: 17 exact, 13 near. `DebrisSetup` became exact
      once its `DebrisSetup2` stub had a one-line signature.
      - Left: `DebrisSetup2` (`0x4e8a50`, 2 KB, stubbed), `DebrisDraw` (`0x4eaa20`) and
        `0x4eb970`. Also the users of the register-argument static
        `NuMtxRotateX/Y/Z` copies (`0x4e35d0`/`0x4e36c0`/`0x4cc720`):
        `DebrisOrientation`, `DebrisEmitterOrientation`, `0x4ea340`,
        `AddVariableShotDebrisEffect`.
      - Corrections: `0x4e4d80` is `AddChunkToRenderStack`; `0x5809e0` is
        `LinkDmaParticalSets`. `0x6c6fd8` is `forced_debris_thinning`, set by
        `DebrisSetForcedThinning`. `0x6c6fd4` is `debris_render_group`, which an edptl
        menu slider sets.
- [x] `gameapi/edtools/edui.c` part 2 (`0x4f88d0`–`0x4fc050`: item constructors, menu
      render/process, sliders, colour/grey/texture pickers): 22 exact, including part 1's
      callbacks now emitted.
      - Twelve gradient-picker functions aren't emitted until part 3 adds
        `eduicbProcessGradPick` (`0x4fc2d0`) and the GradPick `Create` functions.
      - `0x609ec4` is edmain's `ed_attr` (the PS2 `eduiAddTextPickEnt` loads it), not
        `edblack`; `edblack` is edbits' `0x6091f0`.
- [x] `gameapi/gamelib/edptl.c` part 1 (`0x50d250`–`0x512e47`, the particle editor):
      78 exact.
      - About 100 functions in that span, most of them small menu callbacks that
        `pc_objects.csv` leaves out. `edppDrawCursor` (`0x50dea0`, 5 KB) exact 2026-12-04.
      - Near: `cbPtlChangeY`/`Z`/`CutOn`/`CutOff` 49–75% (the original reuses the dead
        `item` argument slot for a temporary), `edptlcbDeleteOrphans` 63%,
        `cbPtlSelGSort` 66%, `edptlcbDetailMenu` 63%.
      - Part 2 starts at `edptlcbSetSoundID` (`0x512e50`).
- [x] `gameapi/edtools/edui.c` part 3: `eduiItemGradPickCreate` (`0x4fc450`) and
      `eduiItemGreyGradPickCreate` (`0x4fc4f0`) exact, `eduicbProcessGradPick`
      (`0x4fc2d0`) 44% (register assignment). The 12 gated part-2 functions are now
      emitted: 7 exact, `eduiAddGradPickCFG` 90% once the inline-only
      `eduiItemColourPickSetHSV` was inlined, and `RenderGradPick`/`ProcessGreyPick`/
      `RenderGreyPick` at 81–96%. **edui.o is complete on PC.** It ends at `0x4fc518`;
      `edcontrol.o` starts at `0x4fc5f0` (`pc_objects.csv`'s label on `0x4fc2d0` is
      wrong), and `0x4fc520`/`0x4fc550` sit between them.
- [x] `gameapi/gamelib/edbits.c` (`0x51bb40`–`0x51c5de`, editor helpers): 12/12 exact.
      - The functions: `RegisterSaveFormat`, `RegisterBaseScene`/`ThingsScene`/
        `BaseTerrain`, and the debug drawing (`DrawCube`, `DrawDiagonalCross`,
        `DrawCross`, `DrawOvalTilted`, `DrawCircleTilted`, `DrawTorus`, `DrawSphere`), whose
        lines go to the empty folded function on PC. Plus `edbitsLookupInstance`.
      - Places the save paths, `edblack`/`edgrey`/`eddarkred`/`edred`,
        `edbits_editor_enabled` and `object_switches`.
      - Name fixes: `0x51bfc0` is `DrawDiagonalCross`; `0x51c4d0` is `DrawSphere`.
      - Open: `edbits_part_general_page`/`part_level_page` (`0x6c8900`/`0x6c8908`?) and
        `edbits_editmode` (`0x6c8904`, by use).
- [x] `gameapi/gamelib/edgra.c` part 2 (to `0x5212b0`; NewTerrain starts at `0x521320`):
      45 exact. **edgra.o is done on PC.**
      - Covers `edgraDrawCursor` (effective), `Render`, `Init`, `Close`, `Enter`, `Proc`
        (`0x5212b0`), `InitOptMenu`, the file load/save callbacks, and the 31 menu
        callbacks in source order.
      - `edgradesc` (`0x609250`) is an `EDREG` ("Grass Editor").
      - Near: `edgraCalculatePage` 67% (registers, stack slots, and two struct-return
        temporaries in the original), `SetClumpFadeIn`/`Out` 82% (the dead `item` slot
        reused), `DoInput` 88%.
      - Merge fix: edgra had `0x51bfc0`/`0x51c0d0` the wrong way round; it now uses
        edbits' `DrawDiagonalCross`/`DrawCross`.
- [x] `gameapi/rtl/rtl.c` part 3 (the light editor: `0x4ede50`–`0x4f57a0`, the tail past
      the old range end included): 93 exact. **rtl.o is done on PC** apart from four
      stubbed draw routines: `edrtlDrawCursor` `0x4f24e0`, `edrtlDrawLight` `0x4f2620`
      (argument in `eax`), `edrtlDrawRTLInfo` `0x4f2c20` and `edrtlDrawFogInfo`
      `0x4f33b0`.
      - Covers undo/redo, the light/fog/burnout menus and callbacks, burnout
        load/save/place, nearest-light/fog selection, render, `InitUI`, `edrtlInit`/`Proc`.
      - Near: `rtlGetFogSet` 20% (strength-reduced `fogs[bestix]` offsets),
        `cbAssocID`/`ExcludeID` 16% (a hoisted constant), `rtlCmp` 67%,
        `SelectPrevRTL`/`Next` 59–79% (a 4× unroll with a `char` index), `ProcRTL`/`Fog`
        73–75%, `Render`/`DrawLights` 75% (until the draw stubs are real).
      - Copy-paste bugs in the original are kept: FindNearestFog uses the light-type
        hide flags; InitUI reuses the delete menu's width. `0x608cf0`/`f4` aren't edrtl
        globals; `edrtl_mode`/`fogmode` are `0x6c7518`/`0x6c751c`.

- [x] `gameapi/gamelib/edptl.c` part 2 (`0x512e50`–`0x51b520`): 99 more exact, 161 of 194
      in the file. **edptl.o is done on PC.** Salvaged 2026-11-19 from a worker stopped by
      the usage limit.
      - Covers the sound/texture/sort/orphan/quick-delete menus and their callbacks, page
        load/save/clear/restart, nearest-effect selection, `edppEnter`/`Proc`/`Render`.
      - Many near-misses at 98–99% (`edptlcbSetSoundID`, `edppStopPage`,
        `edppDetermineNearest`, …): a near-miss pass should take them together.
      - Merge fix: the worker had stubbed `edmain_defaultpos` at `0x36074b0`, which is
        `global_camera.mtx._30`: `edppEnter` copies the camera position when there's no
        character. The wrong label cost five unrelated functions 1–3 points each.
      - Still stubs: `edmainQueryLocVec` (`0x525e90`), `edcamGetPosAngSnap` (`0x4f6ba0`).
- [x] `gameapi/edlevel/edcontrol.cpp` (the level editor's typed controls, `0x4fc520`–
      `0x4fdfd0`): 45 exact. Salvaged from a stopped worker.
      - Near: `EdSpecialObjectControl::Process`/`EdSpecialObjectNameControl::Process`
        81–82%, `EdRenderControlText` 54%, `cbCreateBitFlagList` 50%,
        `EdInputContext::Update` 43%.
      - `EdControl::Process`/`Render` and `EdSpecialObjectNameControl::Render` are folded
        into other functions' code (`docs/matching.md`); left undefined they broke the hook
        DLL's link.
      - Next: `edlevel.cpp` (`LevelEditor`, `cbEdLevelDestroy` `0x4fe380`, `AddButtonText`,
        `AddInfoText`, `SpecialObjectManager`, `EdDrawSphere` `0x502f40` are stubs).
- [x] `nuwin32/pcapi.cpp` part 1 (`PC_INPUT_RUNTIME`, `0x5743c0`–`0x578880`): 44 exact.
      Salvaged from a stopped worker. Runs every frame in the smoke test (`ReadSample`
      265k calls). Near: `WriteConfigText` 99%, `BindPreferredConfig` 74%,
      `TranslateBindings` 70%, `SampleDevice` 62%. Part 2 from `0x578880` to `0x580a5f`.
      - 2026-11-19: all of part 1 exact apart from `WriteConfigText` (99%) once its locals
        were renamed for their `/Od` slot order (`tools/odrank.py`, docs/matching.md).
- [x] `nuwin32/pcapi.cpp` part 2 (`0x578880`–`0x580a5f`, 125 functions): complete, every
      function exact but `NuPCZeroFolded` (`0x57a600`, a folded `return 0`, stubbed on
      purpose). The file as a whole: 168 of 169. Done in order:
      `AssignBinding` and the `NuKeyboardOwner` class (constructor, destructor,
      `GetDirectInput`, `GetMouseCaps`, `SetMouseCooperative`, `PollMouse`,
      `RescanDevices`, `Shutdown`, `ScheduleRescan`, `HasDevice`, `PollKeyboard`), all exact,
      plus `PC_INPUT_RUNTIME`'s destructor (was `ClearInputRecordCount`) and its scalar
      deleting destructor.
      - Left in this stretch: `IsXInputProduct` (`0x578c40`, Microsoft's WMI sample: needs
        `wbemidl.h`, ole32/oleaut32 and the `__uuidof` GUIDs), `ConfigureJoystickRanges`
        (`0x579060`), `InputEnumDevices` (`0x579440`, stubbed), `NuKeyboardOwner::Setup`
        (`0x579850`, has a C++ EH frame for `new PC_INPUT_RUNTIME`: check `/GX`).
      - The C API from `0x57a120` to `0x57a6d0` (the `PcInput_*` wrappers, `NuPadRead`,
        `NuPadReadPS`, `NuPadGetMaxDevicesPS`), all 24 exact. `0x56c3d0` serves both
        `NuPadGetFirstActivePad()` and a PC pad-to-port function taking the pad (same body,
        folded): `PcInput_GetPadPort` calls it through a cast. The `PCFmvEnd` stub was
        `PcInput_ClearPolledFlags`.
      - `WindowProc`, `SetAccessibility`, `PcShutdown`, `PcRelaunchMediaCenter` exact.
        `pcapi.cpp` now includes `windows.h` (no change to anything else); the exe and hook
        DLL link ole32 and shell32; `exit` (`0x5b57d3`) is annotated.
      - The startup: `PcReadRegistryLanguage`, `SkipArgumentSpaces`,
        `ParseArgumentToken`, `ParsePlatformArguments`, `PcIsVistaOrLater`,
        `CreateGameWindow`, `WinMain`, all exact. The smoke test now boots through our
        `WinMain` and `CreateGameWindow` (whose window class points at our `WindowProc`).
      - Globals placed: `PcWindowClass` (`0x34d7430`, so `pc_config_table` is 24 entries,
        not 64), `win_message`, `PcArgc`/`PcArgv`, the module path, `PcInstanceWindow` in the
        shared `.shr` section, the window title and size, `pc_hinstance`.
      - `pcapi.cpp` is built against `_WIN32_WINNT 0x0501`; `VerSetConditionMask` is
        redeclared `dllimport` (the game's newer SDK has it so).
      - Stubs: `PcCheckGamePermissions` (`0x57ae60`, Game Explorer COM), `main`
        (`0x401ee0`, biomain), `CpuDetectFeatures` (`0x5840e0`), `PCShutdownPlatform`
        (`0x57c4f0`), `PCShutdownRender` (`0x57c800`).
      - `0x57b450`–`0x57bd70`: the config table accessors, `PCProcessMessages`, the user
        and save folders, the title/company setters, `PCFrameLock`/`Unlock`,
        `PCSetWorldIdentity`, `NudxTx_GetTextureSurface`/`GetTextureDesc` (their real names,
        from the error strings; `nutex.c` renamed), `PCBeginScene`, the display wrappers:
        20 exact. `d3d9_api.h` gains `D3DSURFACE_DESC`.
      - Left in that stretch: `PCLoadNuConfig` (`0x57b4e0`), `PCBuildUserFilePath`
        (`0x57b750`), `PCReleaseRenderResources`/`PCRecreateRenderResources`/
        `PCSetVideoMode` (`0x57ba90`–`0x57bd1f`), all stubbed.
      - `0x57bd80`–`0x57c8e2`: `PCReleaseComObject`, `NudxTx_CreateTexture` (was
        `PCCreateTexture`), `PCStoreVec3`, the screen size getters, `PCSetRenderTarget`,
        `PCResetDevice`, `PCPickClosestValue` (keeps its original bug: compares against the
        running pick, not 75), the back buffer and multisample wrappers: 11 exact.
        `d3d9_api.h`: `IDirect3DSurface9` through `GetDesc`, `D3DVIEWPORT9`.
      - The file's end, `0x5806b0`–`0x580a58`: the flag and counter helpers, the PS2
        scratchpad as a 16 KB stack (`NuScratchAlloc32`/`64`, `NuScratchRelease`),
        `NuPs2ReadPad`, `vpDmaTag_End`/`EndEx`, `NuPs2ApplyDeadZone`, `LinkDmaParticalSets`,
        plus `PCGetKeyFlag` (`0x57d670`; `NuKeyboardOwner`'s `+0x10` is `key_flags[16]`): 18
        exact. The PC's `NuPadRead` takes a second (unused) port argument.
      - `PCGetHwFeature`/`PCSetHwFeatureIfValid`/`PCSetHwFeature` exact: eleven hardware
        features, each an enabled flag and a supported one (index + 50 reads it).
        `PCSetHwFeature`'s case 2 sets feature 9's flags, in the original too.
        `PCSetVertexDeclaration` and `PCCheckDevice` exact.
      - Fixed: `PCDISPLAY::CreateOrResetDevice` (`0x582040`, 2.7 KB) had never been
        compared: a `STRING` marker above a wrapped call made reccmp's parser drop the
        function. Once compared: locals renamed for `/Od`, two switches' cases reordered,
        exact. `tools/dupcheck.py` now reports parser alerts.
      - `PCDetectHardwareFeatures` exact (`PCGPURECORD` and `PCGetGpuRecord` now in
        `d3dCalls.h`; `PCQueryNvidiaDriver` `0x5878c0` stubbed, its result's layout partly
        named). `WriteConfigText` exact (its `"w"` marker labelled `""`); in `d3dCalls.cpp`,
        `PCEFFECT::Begin` and `PCCreateExtraTargets` exact (unused locals). `tools/dupcheck.py`
        now checks `STRING` markers against the exe's text.
      - `PCInitGraphicsCaps` (`0x57d820`) exact: picks the shader model from the config
        and the caps, the Intel and NVIDIA special cases, the no-shaders message in seven
        languages (cp1252 literals as octal escapes), then the feature flags.
        `D3DADAPTER_IDENTIFIER9` and `D3DVS_VERSION`/`D3DPS_VERSION` now in `d3d9_api.h`;
        `PCGraphicsFatalDiagnostic` declared in `d3dCalls.h`. New stubs: `PCInitPlatform`
        (`0x57c490`), `PCCreateVertexDeclarations` (`0x57de70`), `PCWriteNuConfig`
        (`0x528c20`, a one-`jmp` wrapper of `0x528bc0`, which writes `nuconfig.txt`).
      - `PCInitPlatform` (`0x57c490`) exact. `PCDISPLAY` is 0x270 bytes: its old last field
        `warning_state` is the separate global `PCNativeWarningDebugState`
        (`PC_NATIVE_DEBUG_STATE`, 0x508 bytes up to `nu_keyboard_owner`; new
        `nudebug_pc.h`, after saga-pc). Stubs: `NuKeyboardOwner::Setup` (`0x579850`),
        `PC_NATIVE_DEBUG_STATE::Initialize` (`0x5859d0`), `PCInitUnknown5c5060`.
      - `PCCreateVertexDeclarations` (`0x57de70`, 9.3 KB, 26 vertex declarations) exact;
        `D3DVERTEXELEMENT9` and the `D3DDECL*` values in `d3d9_api.h`.
      - `nudebug_pc.cpp` (`0x5858d0`–`0x5878b2`, new, `/Od` like the rest of `nuwin32`):
        all 11 functions exact, `UpdateGeometry` (6.9 KB) included, after saga-pc's file.
        The vertices' position is a `D3DXVECTOR4` (now in `d3dx9_api.h`; its inline
        constructors annotated there); `_exit` and `raise` annotated as library code.
      - `PCDrawFullscreenQuad` (`0x57beb0`, draws the render texture over the screen every
        frame), `PCPresentFrame` (`0x57c3c0`, was `PCClear`), `PCShutdownPlatform`,
        `PCShutdownRender` exact. `PCStoreVec3` returns `NUVEC` by value (its callers copy
        twice); `PCDISPLAY::GetDepthSurface` is `GetRenderTexture`. Stub: the debris code's
        `DebrisReleaseD3DBuffers` (`0x5336d0`, name ours).
      - `NuInitHardware` (`0x57c8f0`, 3.2 KB, the engine's start-up and its token list)
        exact, locals named after the PS2's; `odrank.py --order` added for it.
        `NuRndrQueueInit` takes `(buff, buffend)`; `PCReturnTrue` is variadic (folded).
        New stubs: `NuFileInitLock` (`0x56b490`), `NuRndrInitDefaults` (`0x53aab0`),
        `NuRndrInitBuffers` (`0x53ab10`), `NuRndrInitEx` (`0x53cda0`), `NuTexInit`
        (`0x54c300`), `NuInitUnknown5587b0`, `NuInitUnknown55ac00`, `PCLoadNuConfig`
        (`0x57b4e0`), `NuShaderManagerInit` (`0x58b830`).
      - `PCLoadNuConfig` (`0x57b4e0`) and `PCBuildUserFilePath` (`0x57b750`) exact. The
        nuconfig.txt reader they call is game code next to `edsubsys`
        (`0x528370`–`0x528c20`, stubbed as `ConfigRead*`; also `PCWriteNuConfig`).
      - `PCReleaseRenderResources`, `PCRecreateRenderResources`, `PCSetVideoMode` exact
        (device reset). Stubs for the other modules' vertex buffer release/create:
        `NuRndr*VertexBuffer` (`0x53b3f0`/`0x53b3c0`), `NuDlist*VertexBuffer`
        (`0x558ce0`/`0x558cf0`), `DebrisCreateD3DBuffers` (`0x534050`). Not exercised by the
        smoke test (it never resets or shuts down).
      - `ConfigureJoystickRanges` (`0x579060`) and `InputEnumDevices` (`0x579440`) exact;
        `IsXInputProduct` (`0x578c40`) stubbed, `c_dfDIJoystick2` (`0x5eade4`) a placeholder
        global (the hook binds the exe's), `strlen` annotated. Not exercised: headless Wine
        has no joysticks.
      - `NuKeyboardOwner::Setup` (`0x579850`, DirectInput, the mouse and keyboard, the
        input runtime and the joystick scan; C++ EH frame for the `new`) exact; the smoke
        test's keys go through it. `tools/lib/dinput8.def` added; `IID_IDirectInput8A`,
        `GUID_SysMouse`, `GUID_SysKeyboard` defined (real values), `c_dfDIMouse` and
        `c_dfDIKeyboard` placeholders; the `DirectInput8Create` thunk annotated.
      - `PCSetGamma` (`0x57bdf0`, was `PCSaveScreenshot`; `NuBuildGammaTable` `0x5c4fe0`
        stubbed) and `PcCheckGamePermissions` (`0x57ae60`, Microsoft's Game Explorer
        sample; links oleaut32) exact.
      - `IsXInputDevice` (`0x578c40`, was `IsXInputProduct`): Microsoft's sample word for
        word, exact on the first build. `wcsstr` and `swscanf` annotated; the WbemLocator
        GUIDs defined and annotated; `tools/dupcheck.py` checks wide `STRING` literals too.
      - `PcInputKeyboardOverride` (`0x34d7334`, part 1's name) is the first key down in the
        last keyboard poll.
- [ ] `gameapi/gui/guimaker/GuiParser.cpp` (`0x4bdac0`–`0x4c0f10`, new; Sonnet workers,
      2026-11-19): about 90 functions, ~85 exact, with the command tables (`guiWindow_com`,
      `guiMaker_com` and the per-type ones) defined. Near: `GUIWindowOnEvent` 97%,
      `fnGUIWindowAlign`/`VAlign` ~85%, `fnGUILanguage`/`fnGUIEnd` 97%, `fnGUIDisplay` 82%,
      the three `GUIWindowAdd*` bolt-on creators 83%, `fnGUIWindowAction` 69%,
      `fnParseBegin` 60%. `guimaker.h` has the PC layouts (vptr first, then `MemPool`;
      `GUIWindow` +0xc after `flags`). The GUI classes' virtuals are stubbed from their
      vtables. `GuiParserKeepPlatformTag` is ours (keeps the static helper at `0x4bf0c0`
      from being dropped). The three `confile_*` BSS globals can't be laid out as the
      original. Next: `GuiMaker.o` (`0x4b44a0`, 155 functions) and `GuiActions.o`
      (`0x4c0f20`).
- [x] `gameapi/gui/guimaker/GuiActions.cpp` (`0x4c0f20`–`0x4c1896`, new; a Sonnet worker):
      all 34 exact (`GUI_KeyPressed` effective). The object ends at `0x4c1896`; from
      `0x4c18a0` (a CRC table and a string hash) is another file. Several actions use a
      window's `parent` as a `GUIList`/`GUIButton` (cast in the source, as the asm does);
      `guimaker.h` gained `GUIAction`/`GUIQuery` lists and more `GUIMaker` fields.
- [x] `gameapi/edlevel/edstream.cpp` (`0x534d80`–`0x535290`, new; a Sonnet worker): all 17
      exact. The stream virtuals are real now (no more placeholders in `edbase.h`); the
      game reads the level's editor data through them. `0x533e90`–`0x534c80` is PC debris
      code, not this file.
- [ ] `gameapi/edlevel/edclass.cpp` (`0x535290`–`0x536360`, new; same worker): 23 of 26
      exact or effective. Near: `FindNearestObject` 85%, `FindNearbyObject` 61%. `0x5352e0`
      (7 bytes, stores vtable `0x5df470`) unplaced. New `edclass.h`; the registry
      (`0x503990`–`0x504990`, `edregistary.cpp`) is stubbed.
- [ ] `gameapi/ai/aisys/aiscript.c` (`0x4d11a0`–`0x4d8f13`, new; a Sonnet worker): the
      whole object, 103 of 152 exact. The `.ai` script parser (`xState`, `xConditions`,
      `xActions`, macros, includes, pak loading), the condition and action tables with
      all handlers (defined through `COND`/`CONDINIT`/`ACT` signature macros), and the
      runtime (`AIScriptProcess`, state conditions, parameter evaluation).
      `xEndState` is folded into the `jmp NuFParPopCom` thunk `0x434670` (unannotated).
      - Near (94–99%): `AIScriptLoadAllPakFile`, `AIScriptLoadAll`,
        `AIScriptBuildDerivedScript`, `Action_FollowPath`/`SetInterrupt`/
        `SetIgnoreAntinodes`/`PathConnectionMaxLength`/`FacePlayer`/`Circle`/`BlockPath`.
      - 78–91%: `AIScriptCopyConditions`, `AIScriptNextAction`, `AIParamToFloatEx`,
        `Action_GoToNode`, `xDeriveFromScript`, `xConditions`, `xActions`,
        `Action_GoToNodeRandom`, `AIScriptProcessStateConditions`.
      - Far: `AIScriptProcess` 44%, `AIScriptProcessorInit`/`CheckReferenceScripts` 36%,
        `FollowAPIObject` 44%, `Action_GoToLocator` 45%, `Action_Idle` 47%,
        `xRefScript` 61%, `AIScriptCopyState` 21% (the inline alloc/strdup expands
        differently per call site, and depends on what else is in the file).
- [ ] `gameapi/charsys/charbase.cpp` part 1 (`0x4c5450`–`0x4cc810`, new; a Sonnet worker):
      91 exact or effective. C in a `.cpp`: no classes, no vtable; the `.chr` script
      parsers (`x*`, three `cfgtab` tables), loading, animation state and POI/joint
      lookups, the per-frame helpers (`charbaseRequestJoint` 14,756 calls a level).
      - Near: `charbaseGetEntryAnims` 91%, `xDefinePOI`/`xDefineJoint` 91%,
        `IteratePOIData` 87%, `AllocInstByCharDef` 87%, `xActivateFunction` 86%,
        `xActiveLayers` ×3 85%, `xAnimGroup` 82%, `DefineCharacterByName` 77%; far:
        `xNextAnim` 65%, `AllocCharAnim` 57%, `charbaseAnimBuffEvalCB` 53%, `xAnimEntry` 50%.
      - Part 2 (another worker) wrote the rest; `charbaseAnimBuffEvalCB` is exact now. Not
        exact: `xEndCharacter` 99.6%, `charbaseRenderInst` 93%, `charbaseDrawCylinder`
        `0x4cace0` 92% (16 line segments; name ours), `xActivatePOI`/`POIOnce`/`GlobalPOI`
        89–90% (block order), `charbaseEvalInst` 71%, `charbaseInit` 40% (jump table
        starts at 0 in the original), `charbaseUpdateInst` 39% (4 KB), `charbaseSetAnim`
        31% (2.1 KB). `charbaseKeepPart1()` is gone. The `CB_*` tag names for
        `charbaseInit` are ours except `CB_CHARMAXANIMFLAGS`.
      - The data is split: `.data` `0x608028`–`0x60805c`, `.bss` `0x6c1500`–`0x6c1f28` and
        `0x6c5f28`–`0x6c5f88`. `NuStrGetExt`/`Path`/`FilenameNoExt` take the
        destination's size as a third (unused) argument on the PC.
- [ ] `gameapi/effects/objects/part.c` (`0x4ff8e0`–`0x502190`, new; a Sonnet worker): 17
      of 21 exact. `0x4ff8e0`/`0x4ff920` are `ResetParts`/`InitParts` (PC `InitParts` takes
      `maxparts, VARIPTR *`); `0x4ffad0` `NewPartOrderedRotation`, `0x4ffb70`
      `PartTimeSlip`, `0x500aa0` `UpdatePartEmits`. From `0x502190` it's C++ vtable and
      constructor code of another file.
      - Near: `DrawParts` 92.6% (the original keeps 0x600 in a register), `UpdateParts`
        86.5% (frame 0xfc vs 0xf8), `AddPart` 74%, `UpdatePartEmits` 66% (the original keeps
        `i` and `setswitchptr` in stack slots).
- [ ] `gameapi/gui/guimaker/GuiMaker.cpp` part 1 (`0x4b44a0`–`0x4b8780`, plus the `Find*`
      lookups at `0x4b9010`–`0x4b9210` and `0x4bcfe0`/`0x4bd010`; a Sonnet worker): 88
      exact, 2 effective. The constructors, focus and window-stack code, pak files, string
      tables; `GUIWindow::FindChild`, `OnEvent`, `SetState`, `Process` and `Update` run
      thousands of times a level. `0x4b8500` is `GetDepthFromParent` (PS2; was `GetIndex`).
      - Near: `GUIButton::Draw` 98.4%, `LoadStrings` 98.4% (effective), `Activate` 97.7%,
        `GetDepthFromParent` 94.7%, `SetVirtualDisplaySize` 94.4%,
        `CreateObject<GUIInteraction>` 94.4% (vtable name only: `GUIInteraction`'s and
        `GUIWindowList`'s tables are folded at `0x5d9098`), `FindWindow` 89.6%,
        `SetLanguage` 86.5%, `PreScanString` 82.5%.
      - Far: `PreScanStringW` 69%, `CSListHeader::Insert` 65%, `FindWindowIncChildren` 60%,
        `SetQuery` 59%, `RegisterPakFile` 54%, `CloseAllWindowsImmediately` 31%.
      - Part 2 (another worker): 32 more exact: the `GUIList` selection and activation
        code, `GuiDataBank::Clear`/`Initialise`, `GUIMaker::Initialise`, `DestroyWindow`,
        `Backout`, `Load`/`UnloadDataSet`, `InitDataBanks`, `ActivateWindow`,
        `FlashScreen`, the pool `CreateObject<T>`s, three copy constructors (`SYNTHETIC`).
        `0x4b44b0` is `SlowButSafeDiv` (was a gamelib stub). Near: `GuiDataBank`'s
        constructor 99.6% and `NewQuery` 97.1% (vtable names only), `GUIWindow`'s copy
        constructor 99.3%, `Animate` 98% (`a * k + k` is factored to `(a + 1) * k`),
        `Draw` 92.8%, `Render` 87.8%, `Process`/`CloneWindow` 84%, `GUIButton::Update`
        84%; far: `GUIList::Render`/`Update`/`CreateDynamicEntries` 65–73%, `GUIText::Draw`
        48%, `ProcessInput` 43%, `GUIIcon::Draw` 33%.
      - Part 3 (another worker) wrote the rest: 19 more exact. `DrawText` (effective; the
        menus' text, 5,958 calls in the smoke test), `CreateObject<GUIMaker>`, the
        deleting destructor, `0x4b44f0` (`NuRndrVtxCol2d`'s out-of-line copy, as
        `GuiVtxColour2d`), the GUI classes' vptr-only destructors and vtables. Near:
        `DrawChar` 97.4%, `Render` 96%, `ContainsRotRectPoint` 95%, `DrawBox` (6 args)
        92%, `GUIMaker::GUIMaker` 86.7%, `GUIImage::Load` 86%, `Create` 81.6%,
        `~GUIMaker` 81%; far: `DrawBox` (13 args) 42.7% (frame 8 bytes smaller).
      - Left: naming the placeholder globals (`gui_*_<addr>` and the `0x607bb0`–`0x607c3c`,
        `0x6a7348`–`0x6a7b8c` ones) and the data before `font_com`; `GUIInteraction`'s copy
        constructor `0x4bb7e0` stays unmarked (`SYNTHETIC` binds the name to the default
        constructor).
- [ ] `gameapi/gui/gamemenu/apitext.c` (`0x4c3e50`–`0x4c544c`) and `apimenu.c`
      (`0x521d90`–`0x524f57`), new; a Sonnet worker: 16 of 31 exact (with
      `SmartTextSetWidescreen` `0x4c5430`, added later) (`MenuInitialise`,
      `DrawMenu` effective). `0x4c53e0` is `SetGameFont` (the PS2 name), not
      `SmartTextSetWidescreen`. `NewMenu` keeps the PS2's three arguments (`level` unused).
      - Near: `MenuText3DEx` 96%, `MenuSmartTextEx` 92%, `MenuEnterSave` 91%,
        `FindNextBreak` 83%.
      - Far (register and slot choice): `SmartTextEx` 66%, `APIMenuDrawMemCardSlots` 60%,
        `NewMenu`/`DrawMenuEntryEx` 59%, `Text3DEx` 57%, `UpdateMenu` 48%,
        `APIMenuDrawGameState` 44%, `TextDecode` 35%, `FindNearestBreak` 16%.
      - The save and memory-card state is placeholder globals (`apisave_<addr>`) until
        `apisave.c` is done.
- [ ] `gameapi/edlevel/edregistary.cpp` (`0x503880`–`0x504b42`, new; a Sonnet worker): 25
      of 33 exact (`FindMember` effective): the type serialisers, `EdRef`'s attribute and
      member access, `EdRegistary`'s class and type tables, `Serialise`. The level's
      editor data goes through it at load. `0x503820` is edobject's; from `0x504e10`
      another file. Near: `SerialiseObject` (2 args) 88%, `RegisterBaseTypes` and
      `CopyObject` 67%, `SerialiseObjects` 58%, `EdClass::Serialise` 57%,
      `SerialiseObject` (4 args) 56%, `EdRef::EdRef` 50% (the original null-checks the
      list-link base).
- [ ] `gameapi/edlevel/edspline.cpp` (`0x529310`–`0x52d2f0`, new; a Sonnet worker): 32 of 47
      exact or effective. `SplineEditor : BaseEditor` (vtable `0x5df510`) is real now, and
      `theSplineEditor` (`0x6cb2c8`) with it. Near: `SmoothKnot`/`DrawSplines` 98% and the
      constructor 92% (effective), `GenLinearPoints` 84%, `SelectSpline`/`Serialise` 79%.
      Far: `DeletePoint` 64%, `DrawBezierLine` 53%, `DrawLinearSpline` 49%,
      `DrawBezierSpline` 30%, `GenBezierPoints` 27%, `Process` 22%, `BezierLineLength` 20%,
      `BezierLinePos` 17%, `SelectPoint` 16% (VuVec operators inlined in some functions and
      called in others). `0x5292d0`/`0x5292f0` are `BaseEditor`'s `GetName` and deleting
      destructor (unplaced, like `0x5352e0`); `BaseEditor`'s `Initialise`/`Write*`/
      `ReadBuffer` are stubs (`0x5364f0`–`0x536600`). `0x52d6f0` is a folded matrix multiply,
      `0x52d860` `cbEdLevelDestroyOnSelect` (stub).
- [ ] `gameapi/edlevel/edlevel.cpp` (`0x4fe320`–`0x4ff61a`, new; a Sonnet worker): 21 of 27
      exact. Near: `DrawInfoText` 78%, `DrawButtonText` 63%, `EdFileInputStream`'s
      deleting destructor 91% (ICF), `WriteStream`, `LevelEditor::LevelEditor` 95%, `Load`
      69%. New `edbase.h` (the stream, settings and editor base classes; the stream
      virtuals are `edstream.cpp`'s now).
- [ ] `gameapi/DynoSDK` (Sonnet worker): `RigidBody.cpp` (the object starts at
      `0x59b2b0`; `0x59a930`–`0x59b280` is DynoScene/Island code), `Material.cpp`,
      `SphereGeom.cpp` (`0x59ebc0`–`0x59f1d0`), `BoxGeom.cpp` (`0x59f240`–`0x5a06ef`),
      `Toolkit/Memory.cpp`: 34 exact. `Geoms/Geom.cpp` has `SetBody`/`SqrDistance` and the
      folded base virtuals (from the `Geom` and `GjkConvex` vtables, `0x5f11b8`/
      `0x5f0f98`). Left: BoxGeom's `UpdateMinMax`, `SqrDistance`, `RayCast`, `SphereCast`,
      `SupportPoint`, `SupportFeature`; `~BoxGeom` (`0x59fe10`, 50%, unannotated);
      `DynoScene.cpp`. The inline pool allocator leaves pointers in other registers
      (`SetSpecial`, both `Clone`s).
- [ ] `gameapi/DynoSDK`, the rest (a Sonnet worker): 29 more exact. Engine: the end-point
      list (`MovePoint` 177,480 calls in the smoke test), BroadPhase's constructor and
      collider removal, `Collider`, `Island::Evolve`/`MergeIsland`/`SweptAgentComp`;
      joints: BallJoint's and HingeJoint's (real classes now, vtables `0x5f11a0`/`0x5f11ac`)
      `GetLamdas`/`ConnectBodies`, ContactJoint; `Agent::GetConstraints`; SpecialObj;
      `RenderBox`. Near: `AddCollider` 90%, BallJoint's constructor 96%, `RayCastSphere`
      97%, `RayCastTri` 91%. Far (30–77%): `AABBCastColliders2D`, `Island::Sweep`/`Render`,
      the joints' `AddConstraints`, `Agent::UpdateManifold`/`AddConstraints`,
      `Joint::PlaneSpace`, the debug draws. Left: `Editor/DynoEditor.cpp` (28 functions;
      needs the EditorObject/EdRef/EdMember hierarchies and three vtables), `RenderTri`
      `0x5ae590` (a thunk, stub).
- [ ] `gameapi/DynoSDK/Geoms`, the remaining files (a Sonnet worker): 35 more exact or
      effective. EllipseGeom, CapsuleGeom, CompoundGeom, ConvexMesh, MeshGeom and
      TriangleGeom have real layouts and vtables now (`0x5f10a8`, `0x5f1048`, `0x5f1100`,
      `0x5f1148`, `0x5f1200`, `0x5f0f38`; Geom `0x5f11b8`).
      - Exact: most of CompoundGeom (constructor, both `AddChild`s, scene and group
        functions, `RayCast`, `SqrDistance`), CapsuleGeom's constructor/support/render/
        `Clone`, EllipseGeom's `GetMinMax`/`Render`/`SphereCast`/`SupportFeature`, Geom's
        base functions, `BoxGeom`'s deleting destructor, `TriangleGeom::SupportFeature`/
        `Render`, `ConvexMesh::Clone`.
      - Far, to check before they're hooked: `DynoTri::SqrDistance` 20% and `SphereCast`
        18% (logic partly inferred), ConvexMesh 21–53%, MeshGeom's casts 33–49%,
        BoxGeom's `SupportFeature` 12.5%, `CompoundGeom::GetInertiaTensor` 32%.
        `MeshGeom::GetMinMax` leaves out the original's min>max debug printf.
      - Two copies of a static helper in two objects make reccmp drop both, so the callers
        of `MtxMul3`/`MtxInvertRigid` live in RigidMass.cpp (`CompoundGeom::
        GetInertiaTensor`, `MtxAdd`). `Memory::Free` divides signed (`~CompoundGeom`).
- [ ] `gameapi/DynoSDK/Contact` (new; a Sonnet worker): all 16 manifold builders and their
      helpers written, one file each; 9 exact (`ContactPoint2`'s constructor, `Clamp01`,
      the three mesh wrappers, `SphereSphere`, `ConvexConvex`, `VuVec::operator*`/`+`).
      Near (87–98%): `ClosestPointOnLine` (effective), `EllipseEllipse`, the terrain ones,
      `GetManifoldConvex`, `TriangleSphere`. Far (9–69%): `SphereEllipse`,
      `SphereCapsule`, `BoxSphere`, `TriangleEllipse`, the box-box clipping, `BoxEllipse`,
      `CapsuleCapsule`, `TriangleBox`, `ClosestPointOnTriangle` `0x5b1ed0` (not
      `GetManifoldTriangleCapsule` as pc-names had it). To check when they're matched:
      `CapsuleCapsule`'s second point, `TriangleBox`'s face-normal sign, `ClipFeatures`'
      edge-edge branch. `ContactShapes.h` has field views of the ellipse and capsule geoms
      until Geoms gives them real classes.
- [ ] `gameapi/DynoSDK/Gjk` (`GjkConvex.cpp` `0x5a82f0`–`0x5a9a10`, `GjkSimplex.cpp` (EPA)
      `0x5b2620`–`0x5b3230`, `GjkFacet.cpp` `0x5b45f0`–`0x5b4980`; new; a Sonnet worker): 20
      exact, plus `VuVec`'s `operator=`, `operator-` ×2 (`0x41d8d0`, `0x401040`,
      `0x405610`). As on the PS2, `GjkConvex.cpp` holds the simplex functions
      (`ValidSet`, `ComputeVector`, `UpdateEdgeCache`, `ComputeDeterminants`).
      - Near (91–99%): `PopFacet`, `UpdateEdgeCache`, `SmallestAxis`, `SqrDistance`,
        `computeClosest`, `silhouette`, `getClosestPoint`, `OriginInTetrahedron`,
        `GjkRayCast`. Far: `Distance` 80%, `~GjkConvex` 67% and `TimeOfImpact` 54% (the
        original drops the destructor's vptr store), `penDepth` 55%, `ComputeDeterminants`
        30%, `AddVertex` 26%.
      - pc-names.csv's Gjk rows are corrected (no `Intersect` on the PC; `0x5a9100` is
        `Distance`, `0x5a9630` `GjkRayCast`, `0x5b2620` `GetSimplex`...).
- [ ] `gameapi/DynoSDK/Geoms/KdTerrain.cpp` (`0x59b8e0`–`0x59de80`) and
      `Engine/RigidMass.cpp` (`0x5a06f0`–`0x5a1940`), new; a Sonnet worker: 24 exact.
      - KdTerrain: `DynoTri::CalculateNormal` and both `Init`s (not `KdTerrain::GetNormal`
        and `CalcNormal` as the CSV has them), the filter mask and min/max, `Render`, the
        constructor and destructors. Near: the tri-list casts 87–91%; far: the tree's
        `SphereCast`/`EllipseCast`/`BionicleCast`, `GetTris*`/`GetQuadsInAABB`, `RayCast`
        20%, `SqrDistanceFromPoint` 16% (`0x59de80`, PS2 name). The PC `KdBucket` is two
        `VuVec`s with counts in their `w` words (stride 0x20).
      - RigidMass: all 27 written, 13 exact plus 3 effective; near: `MtxToQuat` 98%,
        `SetBoxInertia` 96%, `MtxInvertRigid` 93%, the integrators 87%. Helper names are
        ours (`MtxInvertRigid`, `QuatMulPure`, `VecAddScaled`, `QuatToMtx`, `MtxToQuat`).
        `0x5aafe0` is a 3x3 multiply (`MtxMul3`), not CompoundGeom's `TranslateTensor`;
        RigidMass.cpp annotates it (the linker folded the copies).
- [ ] `gameapi/DynoSDK/Engine/DynoScene.cpp` part 1 (`0x597290`–`0x59b280`, new; a Sonnet
      worker): 41 exact, including `Evolve`, `Reset`, `LoadFromGscene` and the `Island`
      list code (the level runs on them). New `DynoScene.h`, `Contact/Manifold.h`.
      - Near: `DynoScene::DynoScene` 94%, `AddShape` 93%, `RayCast` 91%, `SphereCast` 88%,
        `UpdatePlatforms` 87%, `OldRayCast` 78%; `AddBody`, `RemoveAgents`, `AddAgent`,
        `CreateBox`/`Sphere`/`EllipseY` 39–50% (register choice in the inline pool
        allocator).
      - Part 2 (another worker) wrote the rest: `EnableTerrainCollision`,
        `ProcessEncounters`, `LoadPlatforms` exact. Written, not exact (functionally
        right; unhooked until they match): `OldSphereCast` 72%, `LoadFromSpecialObjects`
        52%, `LoadFromDynoBlock2` 51%, `BionicleCast` 44%, `OldBionicleCast` 39%,
        `SolveConstraints` 32%, `AddJoint` 28%, `CreateShape` `0x599e50` 27%,
        `UpdateIslands` 24%. `0x597990`/`0x5991e0` are the PS2's `OldBionicleCast` and
        `BionicleCast` (not ellipse casts). `NUGSCN::DynoBlock2` is a `DynoSetData`
        (`Engine/DynoSetData.h`); the capsule, convex mesh, compound geoms and the joints
        are size-only placeholder headers. Several near-misses have a frame 16–64 bytes
        bigger than ours (dead `VuVec` locals the original kept slots for).
      - The pool's per-class `operator delete` copies (`0x597320`, `0x5989c0`...) are
        called from the unwind code of `new`; `operator new` is ICF-folded into one
        (`DynoMemBase`, `0x5995d0`).
- [ ] `nu3d/pc/nuhgobj.c` (`0x545010`–`0x546143`, new; a Sonnet worker): 7 of 13 exact.
      Near: `NuGHGLoad` 93%, `NuGHGBindLayers` 98.7% (effective), `NuGHGCreateTextures` 61%,
      `NuGHGCreateBuffers` 60%, `NuGHGFixupGobj` 34%, `NuGHGFixup` 34%. `nuhgobj.h` has the
      PC geometry structs and `NUHGOBJ`'s PC fields.
- [ ] `gameapi/radarmap/radarmap.cpp` (`0x594210`–`0x597290`): 12 of 13 functions, 10 exact.
      Started by a stopped worker; `Draw` (with its quadrant jump table), `CalcMapSegment`,
      `FixTC`/`FixTC2` finished here.
      - Near: `BGLoadMapSegment` 91% (register choice), `drawSegment3D` 71%, `drawSegment`
        67%.
      - Left: `cropToCircle2` (`0x594210`, 4.1 KB; stubbed, `Draw` calls it).
      - Not reached in the smoke test's first level apart from `Init`/`SetPosition`/
        `Process`.
- [x] `gameapi/gamelib/NewTerrain.cpp` (`0x521410`–`0x521d70`, what the PC kept of it): 10
      of 12 exact. **NewTerrain.o is done on PC** apart from two near-misses.
      - Covers the ray-cast result getters, `TerrainSetCur`/`GetCur` (stubs replaced),
        `NuShadow`, `NewShadowEx`, `NewShadow`, and `DynoRay::DynoRay` (a DynoSDK inline the
        linker kept here).
      - Near: `NewCast` 92.6% (store scheduling in the four hit blocks), `FullReflect` 90%
        (MSVC merges the per-term negations).
      - `0x521320` is `ai/aisys/aidraw.c`'s `AiRndrLine3dDbg` (exact), not NewTerrain.
      - `VuVec` is now shared (`DynoSDK/VuVec.h`), with the member-wise `operator=` that
        also lifted `EdInputContext::Update` to 95%.
      - Still stubs (DynoSDK): `VuVec::Magnitude` `0x401000`, `KdTerrain::SetFilterMask`/
        `GetFilterMask`/`GetTrisNearVerticalLine`, `DynoTri::RayCast`.
      - Hooked but not reached in the smoke test's first level.

## Needs from Chris

- **Resolved 2026-12-22: the equivalence phase's questions** (build/scratch/equiv/questions.txt). The
  NuCameraBuildClipPlanes rounding point was fixed by D01 (bae55d20); Chris answered the other six with the question
  tool, and two more points besides (Decisions, 2026-12-22). Six more, asked as the follow-up units reported (items
  10-15: folding in both links, the hook table, the counting rule and its check), are answered too (Decisions,
  2026-12-22, the follow-ups).
- **Resolved 2026-12-21: the memory-watch counter `DAT_0064e074`** (asked 2026-12-06 whether to declare it
  volatile). Chris approved making it a file-local static in gamesys.cpp instead (round 78): MemWatchStart exact,
  MemWatchStop 71% and counted.
- Note: `BH_ALLOW_DROP` (the merge gate's list of reviewed drops, read by tools/regress.py through
  tools/workspace.py merge) carries both same-behaviour honesty fixes and, since Chris's 2026-12-16 decision,
  behaviour fixes he approved at a lower score.
- **Resolved 2026-12-22 (equivalence phase, e09): it was a misread.** ~~An uninitialised read in the original
  (2026-12-16, round 30): should ours copy it? DynoScene::RayCast
  (0x598ef0, 96.1%) never zeroes `ClosestBody` in the original. The only store to its slot is inside the loop
  (0x598ff0), and the no-hit path reads it (0x59905c), so the original returns a stale stack value there.~~ Ours
  and the PS2 (`move $20,$zero` at 0x277744) zero it, and so does the original: its store at 0x598f5a sits among
  AABBCastColliders2D's pushes, so its `[esp+0x28]`, four pushes down, is the slot `[esp+0x18]`. With ours storing
  it after `Result.Tofi`, RayCast is exact (5fd725df); the held build/scratch/held/DynoScene_RayCast.diff is
  obsolete. The note that OldRayCast and SphereCast may have the same pattern rested on the misread.
- Whether to send reccmp's maintainers the function-local static fix (publishing): the draft is
  build/scratch/r3/lstatic/reccmp-pr-draft.md; until then tools/reccmp_fixes.py applies it locally.

- **DirectX SDK (April 2006)**, the release that shipped `d3dx9_30.dll`. The game uses
  `ID3DXEffect`/`ID3DXEffectPool`/`ID3DXFont`, whose method layouts changed after the
  Dec 2002 SDK in `~/Downloads`. Needed once renderer code is reached; archive.org has it.
- **Resolved 2026-12-15 (round 19, merged at no score cost after a permute run).** ~~A behaviour fix that lowers a
  score (2026-12-05).~~ `eduicbProcessGradPick` (an editor
  callback, `edui.c:2485`, `2496`) sends NaN to the other arm from the original at both of its
  range tests. Written `!(lo > v)` and `!(hi < v)`, both match the original's NaN arms (nanarm
  SAME), but the function's score falls 56.07% to 53.28% (our layout already differs there, and
  the fix adds a `jmp`). The merge gate refuses any loss, and committing past it was blocked, so
  the fix is not merged (diff: `build/scratch/r3/gradpick-nan.diff`). Should behaviour fixes to
  uncounted functions be allowed to lower their score (for example with an explicit accept list
  in `tools/workspace.py merge`)? Until then they wait. Two rounding fixes wait on the same
  question (resolved in round 20: both recreated and merged at a higher score): `PCStencilEllipsoid` 44.81% to 42.73% (three dots grouped (z + x) + y as the original;
  `build/scratch/r3/ellipsoid-rounding.diff`) and `PCRndrDrawItemFaceOn` 68.99% to 57.68% (the third
  vertex (rot + u) + r; `build/scratch/r3/faceon-rounding.diff`). Related, smaller: `strstr` (98.5%) differs
  only by its `jmp` into the middle of `strchr` (the CRT's own tail sharing); a counting rule for a
  jump to the same offset inside a matched function would count it.

## Decisions

- **2026-12-17 (after round 59), asked with the question tool:**
  - **Library code leaves the count.** progress.py had excluded library code by address only, so 33 entries
    with `// LIBRARY:` markers below the CRT were in the totals and 32 counted: 16 linker-made import thunks
    (D3DX, Direct3D, DirectSound, DirectInput, XInput) and 17 standard-library entries (`std::basic_string`,
    `std::vector`, `std::logic_error`, `std::fill`, `std::copy_backward`). They now leave both totals, with
    the three Ghidra fragments inside `std::basic_string::_Copy`: 6352/6828 to 6317/6792 (2126 bytes out of
    the total, 2021 out of the matched). progress.py prints what it leaves out and warns on a library entry
    that is neither an import thunk nor `std::` code. A Fable audit found it sound; its fixes are in (the
    fragments file, the report line, wording, a note under the history table). Open, for a later decision:
    the D3DX SDK header's inline `D3DXVECTOR4` constructors (`0x585960`, counted; `0x558e40`) and the
    compiler-generated `` `vector constructor iterator' `` (`0x401090`, counted) carry no library marker
    but are the same kind of code. Fragments of an uncounted library entry would stay in the total; there
    are none today.
  - **The static initialisers stay out.** The about 52 compiler-generated static initialisers and atexit
    destructors past the EH funclets are generated, not written: not annotated, not counted.
- **2026-12-17 (after round 60), asked with the question tool:**
  - **The SDK header and compiler-helper entries are library code too.** The library audit found three
    entries of the kind just excluded, without library markers: the D3DX SDK header's inline D3DXVECTOR4
    constructors (`0x585960`, counted; `0x558e40`, 13%) and the compiler-generated `` `vector constructor
    iterator' `` (`0x401090`, counted). They are now `// LIBRARY:` markers, named by symbol: a library marker
    takes a name line, and one placed on a function body drops the entry from reccmp's report. 6319/6792 to
    6317/6789. progress.py lists them as approved, so its warning for an unexpected library entry skips them.
  - **Round 61 audits the loading thread.** It finds the functions the background loading thread
    (bgproc_pc.c) can reach, lists the changes earlier rounds accepted there as rounding only, and checks
    each against the original. This was asked on the premise that round 60's smoke difference came from
    rounding on that thread. That premise was wrong (Round 60, above). The tooling was built anyway:
    - **The hook trace now counts calls made off the main thread** (bhhook-offmain.txt; smoke.py copies it as
      offmain.txt).
    - **fgroup's `--rounding` check.**
    - **Result:** on the smoke route, 1393 hooked functions run off the main thread, mostly parsing, strings,
      file reads and the shader compiler. Their 219 paired float sums and 23 products all have the original's
      grouping and rounding points. The six functions with sums fgroup can't pair are exact (five) or proven
      the same code (UpdateTotalPtls).
    - dfequiv models a float store as rounding (an `fst` node, and a versioned load on reload), so its proofs
      do not hide a rounding point.
    - **Asked again with the corrected premise,** Chris chose the little-reviewed functions at 85% or more for
      round 61 (Round 61, above).
- **2026-12-22 (end of the equivalence phase), asked with the question tool, Chris answered the phase's questions**
  (build/scratch/equiv/questions.txt). Follow-up units a01, i01 and t02 were launched at 15:08 UTC.
  - **Loads around a call that writes no memory are the same behaviour** (SetCutscene's NuStrIStr,
    MapRoomStuff::Process's NuSpecialGetDrawMtx and InsideSpline). They are recorded as places where a hook that
    makes the callee write would expose a difference; the held diffs (r71c/r72a SetCutscene,
    e02_MapRoomStuff_Process) stay held.
  - **The value-neutral store-order fixes merged at a small score cost stay** (CreatureRoomStuff::Process,
    ReadTexAnimSet, ReadTexAnimSet2): the original's store order is the safer base for hooks.
  - **FullReflect keeps the trade:** `((-a) - b) - c`, signed zero right, a NaN's sign bit wrong (a51b4d51).
  - **Our link turns on identical-function folding**, so a hook on an original helper's address (0x4e35d0, 0x4e36c0,
    the folded NuMtxCopy at 0x414140) also sees our callers (unit i01). It measures the effect on the count first;
    any change to the counting tools still needs Chris's approval and an independent audit. (Done: i01 for the hook
    DLL, 58717f00; the scored exe followed, the next entry.)
  - **FogPal is padded,** so FogPalCalc's FogPal[256] write lands in our own padding and not in the next global
    (unit a01; done, 4596c3d5: `int FogPal[257]`).
  - **The two held shape-only store-order diffs are applied**, on the same ground as the second point:
    e13_BezierLinePos and e08_charbaseSetAnim (unit a01; done, 4596c3d5). e02_MapRoomStuff_Process falls under the
    first point and stays held.
  - **Not on the list:** the two remaining edge-case differences get their held fixes (unit a01):
    ClosestPointsLineLine in full (84.19% -> 77.35%, with an extra out-of-line helper) and rtlGetFogSet in
    part (copy 5 of the two differing copies, 98.24% -> 80.65%). (Done, 4596c3d5: ClosestPointsLineLine as held;
    rtlGetFogSet in full instead, all eight copies grouped as the original's at 99.41%.)
  - **Next for the tester:** fix difftest's artifacts (raw-call cleanup, narrow arguments, pointers into the image,
    dead out-parameter data, pure-leaf call order, thin coverage, mapping ICF-folded callees), then run a fresh
    survey (unit t02; done, c61cdeb8, with a new class for reliance on a caller-saved register across a call).
- **2026-12-22 and 2026-12-23, Chris's decisions on unit c02 (the counting check) as its rounds and audits
  reported:**
  - **"Consistency check"** (2026-12-22, after the first audit): the register renamings reccmp excuses
    positionally are proved, each a consistent renaming by a dataflow over the shared control flow. Made in
    round 2; it cost 35 renamings no one had shown to differ.
  - **"Refine, then re-audit"** (2026-12-22, after round 2's 6542 -> 6498): narrow the over-strict rules
    soundly (what a ret and a call use modelled by convention, saves, values not names, partial registers,
    joins), remeasure, and have the same auditor review again. Made in rounds 3 and 4 (6515, then 6510).
  - **The standing rule** (2026-12-22): the check must be sound, and whatever stays unproven stops counting.
  - **An address-taken function's ret live-out always includes eax and edx** (2026-12-23, from the final
    audit): a pointer to it may be called as returning a value. Made in round 6; it cost 8 callbacks.
  - **The check merges after the worker's own tests, fuzzers and measurement, with no further audit**
    (2026-12-23).
- **2026-12-22 (the follow-ups, 15:49-20:29 UTC), asked with the question tool as the units reported**
  (build/scratch/equiv/questions.txt, items 10-15):
  - **Identical-function folding in both links** (asked after i01 measured that ICF in the scored exe would cost 178
    counted functions, all naming and pairing artifacts of identical code): yes, with the counting tools fixed so
    folding costs no counted function (reccmp's pairing of folded annotated functions, offsetmatch's aliased
    constants, the folded stub) and an independent audit before merge; i01's DLL-only change first. Done: c01
    (b665b3da), 6539/6789 -> 6542/6790 with none lost; the Fable audit said merge as is.
  - **The hook table also hooks the original's folded targets** (offsetmatch's "folded" entries, such as 0x414140
    NuMtxCopy), so a plugin hooking one sees our callers: yes. Done in c01: hook.py hooks 0x414140 and 10 more.
  - **reccmp's effective check is tightened** (asked after v01's sweep of the 614 effective functions found that it
    excuses reordered x87 instructions as relocations, which let NuMtxPreTranslate's regrouped sums count): yes,
    with an independent audit before merge (unit c02; done after six rounds and four audits, above).
  - **The original's order is restored in the 21 counted functions that differ in order only** (v01's list B); any
    that would stop counting is held and reported (unit e21). The 6 counted functions with a value difference (list
    A) are fixed as behaviour fixes (unit e20). Done: e20 (adfb0fdb) and e21 (234802c7); all 27 still counted, 19
    now exact.
  - **The new check runs in full,** after the original's order is restored in the 17 counted functions it cannot
    prove (unit e22), and merges after its audit. Done: e22 (d1a37b07) restored 8, all now exact, and left notes on
    9 it could not reach; the check is pending.
  - **After the check's audit:** the register renamings it excuses get a consistency check (each one bijection, the
    moves replayed), what it cannot prove goes to dfequiv, and it is audited again; the audit's other changes are
    made too (they cost nothing). Made in c02.
- **2026-12-21 (during round 83), asked with the question tool after r83c's /Ob2 research, Chris applied /Ob2 to
  edui.c only:** the original is /Ob1 in every project (it calls functions /Ob2 would inline: nusound3 11 sites,
  game 14, nu3d 11, nufmv 6, gui 3, ai 3, rtl 1), but edui.c's eduiMenuDetach is a plain function inlined into six
  callers and called with ecx kept live in the seventh. tools/build.py's FILE_FLAGS carries it; eduiMenuProcess is
  exact. Geom.cpp also fits /Ob2 on one empty destructor: held (build/scratch/held/r83c_Ob2_edui_Geom.diff).
- **2026-12-21 (during round 83), Chris set the wrap-up's direction:** get as far as possible on matching the
  remaining functions, then aim for what each function is trying to do, so the game runs equivalently: the code may
  be modified afterwards (plugin hooks), so behaviour matters more than the last bytes. Models: "more sonnet than
  fable for now and then opus for behavioural equivalency work" (this replaces his first pick, Fable at 80%+ and
  Sonnet below). Every uncounted function not in round 83 is in a list (build/scratch/wrapup/: 13 at 80%+, 16 below);
  each worker gives every target a behaviour verdict (same / fixed / differs) before working the bytes.
- **2026-12-21 (wrap-up), asked with the question tool after /nix/store filled:** behaviour fixes may lower a
  score. A change that makes ours do what the original does is applied even if that function's score drops, and noted
  in the docs; shape-only changes that drop a score stay held (TriggerLoadingPtl as an inline, GoldCanisters -23).
  Applied at once: Profile::CalcGameCompletion's cheats multiplier rounded to a float (79.4% -> 76.0%; the form drops
  the original's NumCheats > 0 guard, so the division also runs for NumCheats <= 0, an unused inf) and RenderCapsule's
  zero x/z really added (37.9% -> 36.7%). Both revertible (ecbe7232).
  - **The store:** about 7 GB of paths that were not the wrap-up's (ansible, playwright, azure-cli, gcc, go, argocd,
    talosctl) were registered at 21:06 UTC and the overlay reached 0 free. Chris asked me to free it; devbox-gc's dry
    run listed 19246 dead VM-only paths (30.8 GB; no dev-shell or system closure among them), but the run freed
    nothing: every 200-path batch held a dead .drv whose dead referrers were in another batch ("still alive"). The VM's
    refusal of a direct nix-store --delete was not worked around. Builds still run (the saved profile writes nothing to
    the store); workers stop at their 5 GB check.
- **2026-12-21 (after round 82), asked with the question tool, Chris chose two Fable workers on the next 24 small
  functions at 80%+ and research before any /Ob2 change** (round 83: r83c measures /Ob2 per project, no commits).
  Then he asked to wrap the project up, dispatching workers as needed to cover every remaining gap. From round 83
  the workers run tools through a saved dev-shell profile (`nix develop
  /home/dev/Repos/matohero-worktrees/.devshell-profile`), which adds nothing to /nix/store: a bare `nix develop`
  in an edited worktree copied the tree each time (about 0.7 GB per Fable worker).
- **2026-12-21 (after round 81), asked with the question tool, Chris approved LoadLevel's volatile as assumed**
  (LoadLevelProgress in tools/volatile-allow.txt, LoadLevel in tools/assumed.csv, the DAT_00652528 precedent) and
  chose two Fable workers on the next 24 at 90%+ plus one Sonnet worker sweeping the unannotated copies of helpers
  the original's linker folded (round 82).
- **2026-12-21 (after round 80), asked with the question tool, Chris chose two Fable workers on the 90%+ band**
  (round 81: 24 untouched functions under 1.2 KB, with rounds 79-80's rules). On the store (9 GB free) he approved
  deleting only our tree copies; the VM blocks `nix-store --delete`, so he approved one `devbox-gc` run, which
  deleted nothing (every batch refused: paths Nix keeps alive through keep-derivations). He then asked for
  `nix-collect-garbage -d`, which the VM also refuses (it can delete host paths on the overlay), and chose to
  launch the round at 9 GB with the workers' 5 GB stop.
- **2026-12-21 (after round 79), asked with the question tool, Chris chose two more Fable workers of the same
  shape** (round 80): the next 24 functions at 80-90% under 1.2 KB, with round 79's rules in the brief.
- **2026-12-21 (after round 78), asked with the question tool, Chris chose a small Fable round** (two workers,
  structural rewrites at 80-90%; round 79 only). During it he said "Proceed with your own reviews as needed" and
  "And merge as you go": the orchestrator reviewed and merged each worker as it handed back, and applied
  GUI_DrawHealthBar's vector temporary (a named value local) itself.
- **2026-12-21 (after round 77), asked with the question tool, Chris approved the memory-watch counter as a
  file-local static** (MemWatchStart exact, MemWatchStop 71%; in place of the volatile declaration asked about
  since 2026-12-06) and chose a mechanical sweep of the other stub globals by one Sonnet worker (round 78).
- **2026-12-21 (after round 76), asked with the question tool, Chris chose a Sonnet audit of stub globals**
  (round 77): two workers on the globals in src/stubs that one file uses, made file-local statics where the
  original's code shows it.
- **2026-12-21 (after round 75), asked with the question tool, Chris chose three Sonnet workers on the top
  near-misses** (round 76): eight each from the 95-100% band, with rounds 72-75's full toolkit.
- **2026-12-18 (after round 74), asked with the question tool, Chris chose one Sonnet worker on the two inline
  leads** (round 75) and approved one collection of unrooted store paths (it broke the VM: see Round 75's
  entry). 2026-12-21, Chris: "Continue your loop".
- **2026-12-18 (after round 73), asked with the question tool, Chris chose an inline-body audit with
  Sonnet** (round 74): two workers on the functions a scan flags for an address-taken local that has its own
  slot in ours and shares one in the original, applying round 73's RayCast fix where the callee was an inline.
- **2026-12-18 (after round 72), asked with the question tool, Chris chose to apply round 72's rules with
  Sonnet:** three workers with short lists, two on the slot and register near-misses with the new tools, one
  on the GUI functions where an uncounted caller needs the PS2's VARIPTR destination (round 73).
- **2026-12-18 (after round 71), asked with the question tool, Chris accepted two more kinds of form**, each
  with no behaviour change and commented at the source: a one-element array for a scalar the original keeps in
  a narrow stack slot (`short AngX[1]`: PickupManager::Render and Slot30 exact), and a value local for a field
  the original loads once and tests before use (Creature::GenerateLegoParts). Round 72: one Fable researcher
  on how MSVC 7.1 chooses stack slots and callee-saved registers, the residue of most remaining functions.
- **2026-12-18 (after round 70), asked with the question tool, Chris accepted four more kinds of form**, each
  with no behaviour change and commented at the source: named value locals the PS2 does not list (a call
  result or argument: GenericDamage, UpdateGlass, GUI_GetHealthUpgradeText, each exact), a `char` loop
  variable where the PS2 has int (GUI_GetLevelInfo), a dead initialiser that only changes MSVC's folding
  (GUI_DrawBossHealthIcon), a pointer local where the original shows no `lea` (Creature::ProcessBegin). Not
  accepted: locals that only swap scratch registers (ParseFile, Expand stay held), and never a rounding change.
  Round 71: Sonnet workers sweep round 70's rules over the uncounted functions.
- **2026-12-18 (during round 70), Chris: launch all seven Fable workers despite low disk** (another session
  freed /home/dev). After the round, Chris asked for care with Fable from here on: from round 71 workers run
  on Sonnet by default, and a Fable worker is asked for first.
- **2026-12-18 (after round 68), Chris: round 69 works every open question in parallel, with Fable on the
  hardest; Nix garbage collection approved (23.9 GiB freed).** Asked with the question tool during round 69,
  Chris accepted four forms that the original's code needs but its binary does not show directly, each with no
  behaviour change: an if/else whose arms are the same call (BinkPlayerUpdate), a file-local `__forceinline`
  increment through `int &` (xJumpAnim, AddJiggy), a second loop counter with `n = 0` set early (NuMtlInit,
  PC-only code), and a switch case whose value leaves no trace (FixDisplayListBuffers, `case 0x8f` a guess).
  Round 70: Fable workers on the uncounted functions.
- **2026-12-18 (after round 67), asked with the question tool: round 68 is callee-first chains**, with a
  sibling-led worker; **the dead-local exception stays narrow** (not extended to an int flag copied to a second
  register before a byte test, DisplayListPrintItems).
- **2026-12-17 (after round 66), asked with the question tool: round 67 is sibling-led first passes** (the
  least-reviewed uncounted functions that have a close exact sibling in the same file).
- **2026-12-17 (after round 65), asked with the question tool: round 66 is a mixed round again** (the
  remaining class-model constructors and destructors, first passes over the least-reviewed uncounted functions).
- **2026-12-17 (after round 64), asked with the question tool: round 65 is a mixed round** (a rules sweep,
  FPSPlayer's class model with approval to change it, little-reviewed 70-85% first passes).
- **2026-12-17 (round 64), asked with the question tool: a never-read local is accepted where the original shows
  the ecx load and copy.** It stands in for a use that left no code (round 64, above), carries a comment at each
  store, and is not to be used for other register or slot choices without asking.
- **2026-12-17 (after round 63), asked with the question tool: round 64 chases the held-diff causes,** rather than
  FPSPlayer's class model or the little-reviewed 70-85% band.
- **2026-12-17 (after round 62), asked with the question tool: round 63 is a lever sweep** over all the
  uncounted functions, rather than FPSPlayer's class model or the little-reviewed 70-85% band (Round 63, above).
- **2026-12-17 (after round 61), asked with the question tool: round 62 takes the structural leads** (the x87
  scalar lifetime, exits and tails, inlined members, the held frames) rather than FPSPlayer's class model or
  the little-reviewed 70-85% band (Round 62, above).
- **2026-12-17 (after round 58), asked with the question tool: the engine code linked after the CRT is
  counted.** `nugamma.c` and `nudbgprint.c` sit at `0x5c4fe0`-`0x5c51d8`, between the CRT's last function
  (`__strdup`) and the `RtlUnwind` import thunk; all eight functions there were already exact. progress.py's
  `LATE_ENGINE` region adds them: 6342 to 6350 (+475 bytes in both totals). A Fable audit checked the
  boundaries against the original's bytes, the sizes of the two functions Ghidra missed (112 bytes each), the
  sizing loop and the totals (sound; its wording fixes are in). Left open: the eight show as `(unplaced)` in
  the module table (tools/ps2names.py skips addresses past `0x5b4a34`), and tools/dfequiv.py does not size
  missed functions in that block (an undercount only if one of them falls below 100%). About 52
  compiler-generated static initialisers and atexit destructors past the funclets (`~0x5c66f0`-`0x5c6d24`)
  are not annotated or counted; counting them would be a separate decision.
- **2026-12-17 (round 58), asked with the question tool: eduiRenderGradBar's rewrite is merged with one
  drop.** eduicbRenderSelWithClipColour goes 96.83% -> 94.02% (uncounted either way; its residue is GradBar's
  register convention). In exchange eduicbRenderGreyPick becomes an effective match (+1 counted), GradBar goes
  69.9% -> 85.4% and eduicbRenderGradPick +0.7. The values computed are unchanged. Merged with
  `BH_ALLOW_DROP=0x4f7be0`.
- **2026-12-17 (round 56), asked with the question tool: CalculateRightIntersection's parameter reorder is
  merged.** The dead store `t = cnx3to2->xzdist` is removed. To keep cnx3to2 in ebx, as the original passes it,
  cnx3to2 is declared sixth rather than in the PS2's third place. MSVC gives the later-declared of two tied
  parameters the register. The binary cannot tell the two orders apart: the register parameter leaves the stack
  order unchanged. The function went 89.7% -> 91.8%, and its counted caller CalculateIntersection stays exact.
  This replaces the round 55 decision to keep the stand-in.
- **2026-12-16 (round 55), asked with the question tool:**
  - **Count commuted x87 memory operands: yes.** A function dfequiv proves equivalent, whose instructions differ
    only by the two memory operands of a commutative fadd/fmul being exchanged (`fld [R]; fmul [R+IMM]` against
    `fld [R+IMM]; fmul [R]`), is the same code (strategy audit 3, section 2b). It is implemented in
    tools/dfequiv.py (`residue_same`, `--selftest-commuted`) and audited by Fable. The audit found it sound; its
    two tightenings are applied (operand shapes compared with their widths, and the residue balanced within each
    block pair). This added 16 functions.
  - **The held behaviour fixes are merged at lower scores**, as ClosestPointOnTriangle was the same day:
    - ReadSplineSet: spline points were shifted by one, and one was written past the buffer.
    - eduicbRenderCheck: the check mark was drawn from a stale point.
    - PC_SHADER_MATERIAL_FILTER_VIEW::Initialize: f & 0x10, not stage != 0.
    - FPSPlayer::ProcessMove and NuWindUpdateArray: product groupings.

    They go through the merge gate by naming their addresses in `BH_ALLOW_DROP`. None was counted.
  - **CalculateRightIntersection keeps its stand-in for now.** Its dead store `t = cnx3to2->xzdist` is what
    makes MSVC pass cnx3to2 in ebx, as the original does, and so keeps its counted caller CalculateIntersection
    exact. Removing it costs both (89.7% -> 38.3%, 100% -> 27.7%). A later round is to look for an honest form
    that gives the same register parameter. The evidence is in build/scratch/held/CalculateRightIntersection.diff.
- **2026-12-16: AIPathNodeUpdatePos merged at a lower raw score.** Chris approved it (asked with the question
  tool). With the stand-in dropped the function counts as an effective match, though its raw similarity
  falls from 94.68% to 72.80%, which tools/regress.py flags. The staging commit was made with
  tools/workspace.py's own helpers once regress showed that drop and nothing else; naming the address in
  `BH_ALLOW_DROP` (read by tools/regress.py, which workspace.py merge runs) is the simpler way, as round 55 did.
  The same day Chris approved one plain nix-collect-garbage after round 54, and asked that the loop keep
  running while /home/dev fills, with workers stopping below 5 GB free.
- 2026-09-30: GPL-3.0, so code can be ported from opensagadev/saga.
- 2026-09-30: hook-DLL approach for in-game testing before the decomp is complete.
- 2026-09-30: commits stay local (no remote yet). **Superseded 2026-11-29:** Chris asked to commit
  and push as we go (skip signing); `main` is pushed to origin (github.com/ChristopherJMiller/matohero).
- 2026-09-30: identifiers (functions, struct fields, params, locals) follow the PS2
  prototype's debug info; saga and others are code sources, not naming sources.
- **Naming-only residue (2026-11-28):** Chris deferred it ("i defer to you"). Decided after an
  independent (Fable) audit: count it under the three mechanical rules in "Next up" item 2
  (private statics, vtables by contents, function-relative tables), not by name; the
  scalar deleting destructors, `_Insert_n`, `FloorF`, `ShaderIncludeFile::Release` and the
  `Debris*` callers are not naming-only (source or annotation fixes), and
  `WeaponResidentManager::LoadAll` was a real bug (fixed).
- **2026-11-29:** Chris approved deleting the accidental save (`savegame_0`, deleted) and running
  the unhooked original for the smoke route's reference screenshots as needed
  (`tools/smoke.py --original --update-ref`, build/smoke-ref/).
- **2026-12-15: moved to the devbox VM** (rowlett retired 2026-12-12). Rebuilt from the README: the No-DRM ISO
  and the PS2 prototype (`tools/extract_orig.py`, all SHA-1s ok), VS2003 + SP1 from archive.org
  (`tools/setup_msvc.py`, cl 13.10.6030), Ghidra import/export/names, smoke references from the original
  (18/18). The rebuilt tree reproduces staging's 6177 exactly. `build/scratch/` (notes, briefs, diffs cited
  above, e.g. the behaviour-fix diffs under Needs from Chris) did not carry over; only pushed branches did.
  Game runs stay headless (Xvfb: `tools/smoke.py`, `tools/rungame --headless`), never on the desktop session
  (Chris).
