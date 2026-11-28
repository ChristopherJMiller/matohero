# Roadmap

**End goal:** build the game from source for other platforms, starting with Linux via GCC.

The path: a matching decompilation against the shipped PC exe (MSVC 7.1 SP1), testable
in-game early through a hook DLL, then a second compiler (MinGW-GCC on Windows), then a
portable platform layer for Linux.

## Milestones

| | Milestone | Done when |
|---|---|---|
| M0 | Toolchain and harness | build + reccmp loop works ✅ |
| M1 | Groundwork | PS2 symbols mapped onto the PC exe, names in Ghidra, CRT excluded from scoring, progress page, hook DLL running decompiled code in-game |
| M2 | Nu2 engine core | `nu2api` modules (nucore, numath, nufile, …) matched |
| M3 | Game code | game-side objects matched (charsys, gui, gamelib, …) |
| M4 | Standalone exe | the recompiled exe runs the game without the original |
| M5 | Second compiler | same source builds with MinGW-GCC for Windows and runs |
| M6 | Linux | platform layer (D3D9, DirectInput, DirectSound, Bink, Win32) replaced; GCC build runs natively |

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
3. Commit locally with a descriptive message. Never push, never rewrite pushed history.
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

## Queue

**Next up (set 2026-11-27).** The loop works this list top to bottom. It replaces "first
unchecked task" while the list has entries. Each entry is still one or more single-unit
iterations, and the detailed entries below get updated as usual.

The naming pass and the writing pass are done: every function has source (the last,
`DrawDebugDraw`, on 2026-11-27), and the game plays with the default hook set. What's left is
matching written code. As of the end of 2026-11-27: 5751/6818 functions (84.4%), 52.9% of
bytes (from 5641 and 50.97% that morning); the unmatched bytes are mostly in functions below
70%, and per-file deep dives have covered the 35 largest files (entries below).

1. **Decided by Chris (2026-11-27):** the three correctness fixes that lowered a score are merged
   (`fnParseBegin` 61.2% to 60.6%, `AIScriptProcess` 43.65% to 43.40%,
   `GetManifoldCapsuleCapsule` 11.7% to 9.8%), and `DrawDebugDraw`'s record structs are padded
   to the original's offsets (66.4% to 67.1%). All three render the level hooked with `--also`
   (one early run stayed on the main menu; two reruns, `fnParseBegin` alone and the three
   together, reached the level, so the scripted keys missed once; a static comparison found
   our `fnParseBegin` behaviourally identical to the original's, its 60.6% is block placement). Chris left the rest to judgement ("if it assists the speed and quality
   of the project, go for it"):
   - Done: linker-folded call targets now count (`tools/offsetmatch.py`'s `FoldedCallees`): a
     call whose original target the linker folded (/OPT:ICF) counts as identical when our
     callee decodes to the same code over the original's extent, addresses explained the
     existing way (a matched function pair, or the same offset from an annotated global, now
     including vtables). 124 to 134 effective: seven deleting destructors, `NewQuery`, two
     `CreateObject<...>`, two `Creature` callbacks; hooked by default, the level renders.
     Not rescued (their callees differ beyond addresses): the `Debris*` callers of
     `VuMtxRotateZ`, `BoxesOverlapTC`, `GetNumObjects`, `NormaliseRow`, `VuMtxSetRotY`,
     `BulletBrutakaSword`'s `NuMtxCopy` copy.
2. **What still yields** (2026-11-27's passes, in the log below, made ~110 functions exact):
   - Finisher passes by band, with the list sorted by fewest `other` differences first
     (`tools/difftriage.py`, whose `slot` count was fixed that day): 4-7 exact per pass of ~30
     functions from 95% down to 55%, 2 per pass at 40-45%. Each band has had one pass reaching
     about half its list: the unreached halves (the larger, harder ones) remain.
   - Compare with the PS2 prototype first (orig/ps2proto/stdump/functions.cpp): its locals and
     their block scopes decide invented vs real locals, element pointers, copies, loops; three
     logic bugs came from comparing shapes.
   - `tools/callsets.py` (functions calling a different set of functions than the original):
     mostly tail merging or one-sided inlining, occasionally a wrong callee.
   - `tools/warnscan.py` (new 2026-11-28: compiles every source into scratch and lists C4700,
     a local read before any assignment; `--all` adds unreachable code, missing returns and
     no-effect operators): its first run found `ProcessShootable`'s unset `Pos` (fixed) and four
     more, all checked: `LoadingScreenLoop_New`'s `WindowsClosed` was a bug (the original's init
     block zeroes it; fixed, 72.70% to 72.21%); `SetForceShieldInvisible`'s `unset`,
     `GUI_ProcessStatusScr`'s `NewUnlock` and `GUI_DrawVorticesCount`'s `col` (it shares
     `barsize`'s slot) are the original's own unset reads; the C4805 in `GUI_DrawGoldModeBar`
     compiles as the original's. The three left are expected: a new C4700 is a lead. Rerun it
     after each batch of merges.
   - **Finishers and pattern passes (2026-11-28, four workers):** engine finisher: `UpdateParts`,
     `DebReAlloc2` effective (one `||` condition sharing the flags load; loop counters from the
     for-init), `NuLgtArcLaserDraw` raised. src/game finisher: `CutSceneManager::Process`,
     `Creature::Render` exact, `CShopRoom::Process` 91% to 99% (**logic fix**: case 7 fell
     through into case 6), `GenericDamage`, `toyMoveIdle`, `CollideWithContextMovement` raised;
     `IsShopComplete` is a `ShopRoom` member (`lea ecx, [eax+0x10]`). opdiff pass:
     `Action_GoToLocator` raised; **logic fix** by the integrator: `GUIImage::clamped` is an
     unsigned bit-field (the original reads it `and 2; shl 7`); signed, a set flag stored 3 into
     the material's 2-bit `utc`/`vtc` instead of 1 (`GUIImage::Load` 86% to 81%: kept for
     correctness; 112 calls hooked, frame identical). Open from these: `a * b + c * d` operand
     order (`CShopRoom::Process`, `ProcessAbilityTrigger`), a bool helper kept as `setcc` in a
     register (`UpdatePlatforms`, `GetVertexFlags`), `FullReflect`'s three `fchs`.
   - **Second finisher batch (2026-11-28):** no new matches, eight raised: `DebrisProcessGeneration`
     92% to 99.2% (**logic fix**: `timeoff` and the birth offset are separate variables),
     `PickupManager::Process` 83% to 91% (**logic fix**: the bounce normal starts at the hit
     normal and switches to v010 above FLOORNORMALY; ours had it reversed; 430 calls hooked),
     `ButtonWall::Process` 84% to 93%, `CShopRoom::Initialise` 82% to 88%, `AIScriptOpenFile` 72%
     to 96%, `EdClass::Serialise` 81% to 87%, `edppSaveEffects`, `NuCameraClipTestExtents`.
     What stops the biggest near ones: x87 operand order of sums and products (`WaterArc::Process`,
     `HoldWeaponTwoHands`, `instNuGCutSceneUpdate`, `ProcessLinkUpWindow`: the research gave a
     partial rule, docs/matching.md, raising `NuWindUpdateArray` and `CShopRoom::Process` 99.4%;
     applying it to 25 swap sites moved nothing: for locals all referenced earlier the slot
     layout decides, and the `MtxMul` family's first line stayed 88.8% over 48 variants), a
     scalar kept on the x87 stack across a vector scale (`GenerateDynamicEllipse_`,
     `ProcessPush`), parameter-load scheduling (`ShaderGenWrite*`), slot ties. The triage's
     `args` tags were all tail merges or arm pairing (none real) and `op:` tags rarely led to a
     fix: size and closeness are the better guide.
   - **Structural rewrites (2026-11-28):** `AISysGetPathPos` 78% to 97.7% (5.3 KB: read
     `pathinfo->path` where the original does, which fixed the register assignment too; the
     inlined `WithinConnection`'s statement orders; a `maxz` local; left: a lerp's operand order
     and one tail-merge direction), `GjkSimplex::penDepth` 58% to 80% (the PS2's `Temp` with
     `SubFwd` initialisers; frame still 0x10 short), `FPSPlayer::ProcessMove` 58% to 78% (frame
     matched: block-scoped address-taken locals; a call per arm), `MapRoomStuff::Process` 58% to
     69%, `CalcGamePendingCompletion` (**logic fix**: the else arm overwrote the
     `use_current_level` parameter it later reads), `FindDodgeLocation` exact (in-place
     construction), `Action_StrafeAttack2` raised. Not moved: `LoadingScreenLoop_New` (4 slots
     short), `EffectsEdDrawTimeline`, `NuRndrGScnObjClipFlag`, `edgraCalculatePage`. The new
     smoke route ran `ProcessMove` 3556 times, `MapRoomStuff::Process` 3738, `FindBestTarget`
     14224: PASS. Second rewrite batch: `FPSPlayer::ProcessTarget` 79% to 85% (the PS2's
     `NextTargetId` initialised from the field first; no invented copy), `GameSystem::Process` 68%
     to 76% (`CopyStringAt` `__inline`, inlined in the two mask loops, out of line elsewhere),
     `GUI_DrawTextTicker` raised; `FPSPlayer::Initialise` (a 5 hoisted into edi before the 1.0f),
     `LoadingScreenLoop_NewStatus`, `GameSystem::InterpretPad` unchanged. Naming-only residue
     seen: the `GUIStyle[2]` vector constructor pushes the original's folded
     `GUINamed::~GUINamed` (identical implicit destructors merged by the linker), like the folded
     vtables and static guards (counting them is a question for Chris). Third and fourth batches: `AISysLoadPakFile` 66% to
     98% (pointer locals across the name searches; version tests with the read arm first),
     `ShaderCompilerParser::ParseDeclaration` 70% to 89% (a do-while on the state sentinel;
     `kind = 4; continue;` not a goto), `AIMoveToDestination` 69% to 83%,
     `DebrisProcessControlChunks` 71% to 81% (one shared Add call site through a label),
     `SmartTextEx` 66% to 72%, `Action_RoodakaMove` 77% to 83% (frame matched; the
     `0.010000001f` literal), `ManageAICreatures` raised. Unchanged: `AISysCharacterTestPathCnx`
     (entry register map), `ProcessShootable`, `FindAbilityTrigger` (a strength-reduction bias),
     `RegisterShootableSingle`, `PickupManager::Find` (spill-slot order). Smoke (quick route):
     `SmartTextEx` 755 calls, `ProcessTarget` 454. Fifth and sixth batches: `LevelManager::TriggerShootable` 81%
     to 97% (a `SubFwd` initialiser; a copy-constructed `partvec`; a message read split from its
     use), `edrtlProcRTL` 75% to 93% (the place-light block first; the clamp through the PS2's
     `result`; stores the original's shared tail skips, removed), `PreparingForSpecialMove` 83% to
     93% (one trailing `return 0`; the PS2's `jump_range` local), `PCRndrDrawItemFaceOn` 58% to
     67% (scalar positions by chained assignment), `AIFollowPathAwayFromDestination` 59% to 67%
     (**logic fix**: equal distances give dir 0, the original's strict `<`), `GenWeapon::ProcessFire`
     80% to 82%. Unchanged: `FindBestSplineKVal`, `TerrainCharacter::ProcessBegin` (a frame-matching
     scope lost points), `PuzzleSegmentWaitingToStart`, `NuPartDrawBatch`,
     `PCShaderSetMaterialParameters` (an unneeded `mov ecx, eax` copy in two arms shifts every
     later temp register), `ShaderGenWriteVertexOutput` (hoisted-constant ranks). Seventh batch:
     `ClosestPointOnTriangle` 64% to 67% (`&&` region tests with the body first),
     `RowMoveTowards` 56% to 58%. Naming-only residue measured: 10 functions (3.4 KB) differ
     only in symbol operands (3 folded vtables, 4 static guards, 3 scalar deleting destructors
     calling a folded destructor): the counting question for Chris is that small. **Polish pass
     over the rewritten 89-99% functions:** `AISysLoadPakFile` exact (a one-case `switch` on
     `activate_type`: `movzx; dec; jne`, where an `if` gives `cmp byte, 1`), `CShopRoom::Process`
     effective (99.6%: its only differences are three calls to the folded `NuMtxCopy(10)`; the
     explicit dot-product terms fixed the rest), `PreparingForSpecialMove` 93% to 95% (the PS2's
     `dx`/`dz` are `dp.x`/`dp.z`; the last arm `break`s into the shared tail), `TriggerShootable`
     97%. Left at the unsteerable kinds: `DebrisProcessGeneration` (earlier-referenced locals'
     operand order), `AISysGetPathPos` (a lerp's product order; a tail-merge host), `edrtlProcRTL`
     (register picks), `ParseDeclaration` (slot order). Rewrite then polish is the pipeline that
     converts. Eighth batch: `NewStatusSilverCanisters::SubProcess` 82% to 90% (a
     struct dword copy `*(VuVecData *)&adjusted_pos = SILVCANPTLPOSE`; a rolled do-while),
     `PuzzleSegmentCompleted` 77% to 85%, `Action_MoveToLocator` 78% to 84% (**logic fix**: the
     final block clears `ContextMove`/`ContextStage` (+0xd9c/+0xda0), not `CPad.attacks`; the
     stuck time is read through the creature), `FPSPlayer::Terrain` 63% to 71% (three `VuVec` row
     assignments, not an `int[12]` struct). **Logic fix by the integrator:** `Creature::Creature`'s
     ability-target arm sets `Critter` (bit 17: the original's `or eax, 0x20080`), not
     `NoLineSightReq` (bit 15); the layout is verified by the exact `Creature::ProcessMove`
     (`ForceWeaponReflect`, bit 18) and `xShootableContactDamage` (`ContactDamage`, bit 20), and
     `Help::ProcessHints` reads `Critter` off the ability target (smoke: `Creature::Creature`
     hooked, the level renders). Ninth batch: `APIMenuDrawMemCardSlots` 83% to 98% (the flash
     colours as an if/else, not set-then-override), `NuDisplayListRndrSpecial` 79% to 90% (the
     wind test read through `special->special_obj`, a memory compare), `RowMoveWander` 55% to 75%
     (frame exact: the inline `AIRowStep` takes the caller's `dp`), `RowMoveTowards` 58% to 66%,
     `Text3DEx` raised; `PlaySfxByIdEx` (the original keeps two overwritten entry stores) and
     `eduicbRenderColourPick` unchanged. A scan of `or`/`and`/`test` immediates present on one side only
     (after the `Critter` find) gave 23 candidates in 10 functions; audited: no other wrong-field
     bug and no layout doubt (the `gamepad_s`, `charanimstate_s`, NUMTL attrib and shader-desc
     bit positions all agree); the rest were arm orders, register-vs-memory forms of one test and
     merged masks (`InterpretPad`'s two clears against our one union). Tenth batch: **`Creature::SweepAttack` 57% to 98.4% effective**
     (`FirePos` through a `__forceinline` transform helper returning its local; `v1`/`v2`
     computed whole, then `y = 0`; no `Left = Dir` copy before the crosses; the unread
     `v1.w = 1.0f` store between the norms fixes every slot), `xLevel` 57% to 73% (insert arm
     first; `RemapName` as if/else), `FPSPlayer::ProcessAutoLook` 83% to 88% (an inline dot
     helper, `(x*x + y*y) + z*z`), `NewStatusGoldCanisters::SubProcess` 68% to 78%,
     `FindShootable` raised (its kept "dead" stores are elements of the PS2's `int Counts[3][2]`,
     which MSVC drops for constant indices in our build); `WaterArc::Render` unchanged (slot
     numbering). `Creature::DefaultAttack` (52%), the twin, is not shaped like it: dropping
     `Left = Dir` gave 38% and the transform helper 44% (both reverted). Eleventh batch (engine): `Action_GoToLocator` 49% to 54% (the name
     chain main arm first; `r` in two statements; `if (r*r > dist)` main arm first),
     `RadarMap::cropToCircle2` 46% to 50% (`NearCoord`'s third test is `a > b`, through 16 call
     sites; the `RDR_INSERT` shift as `for (k = n; k > from; k--)`; left: frame 8 bytes larger,
     float-temp slot sharing), `ANI_SimpleAni3PlayerV4Joint_Blend` 46% to 49% (the `TriXYZ` loop
     kept rolled: a do-while and a non-const `CurveSetMask`; its sibling rose too),
     `eduicbProcessTextPick` 67% to 71%; `HingeJoint::AddConstraints` (the original computes
     the world points in place and inlines an x87 axis transform: needs the `W1`/`W2`/`Bz`
     locals restructured) and `KdTerrain::RayCast` (parameter registers) unchanged. None of the
     five changed functions is reached by the boot route (0 calls hooked). Second polish pass (ten functions at 82-98%): none converted; raised
     `TriggerShootable` 97.0% to 97.5% (`int flags = NuRandInt();` before the call),
     `SilverCanisters::SubProcess` 90.1% to 91.5%, `NuDisplayListRndrSpecial` 89.5% to 90.6%
     (`outcode` stored once at the merge), `ParseDeclaration` 88.7% to 89.4% (the show flag is
     the low byte of `array_size`'s slot: the callee takes a `char`), `ProcessTarget` 85.4% to
     86.5%. Left: `APIMenuDrawMemCardSlots` 98.2% (an else block laid out of line),
     `PreparingForSpecialMove` 95.1% (a `jne; jmp` against `je; jmp` form one byte longer, five
     source forms identical; dot-product operand order), `Action_MoveToLocator` (an
     `AI_CREATURE(ai)` stack local fixes the final block but moves the zero register: 84% to
     66%; diff kept in the polish2 notes), `PuzzleSegmentCompleted` (the original inlines a
     `VuVec` assignment ours calls out of line; forcing it moves the whole allocation). Twelfth batch (src/game): **`Action_SetMessage` 77% to exact** (the
     `PickPiraka` test's mode chain first, as `if (!PickPiraka)`; two `switch`es; `c +=
     NuStrLen(..) + 1`), `Creature::DefaultAttack` 52% to 95% (the twin's two fixes only together:
     the frame drops a vector; `Up` scaled in place; `Dir.w` inside the `Vezon` block),
     **`Action_SpinAround` logic fix** (the else arm stored the turn fraction `dt / data5` back
     as the remaining time; the original stores `data5 - dt`: `mov eax, [esp+0x18]; fdiv
     [ecx+0x74]; mov [ecx+0x74], eax`), `CollideTerrSegmentCache` raised; `EngageOpponent` and
     `CreateCreatures` (constant-hoist weight) unchanged. **Signal leads (src/game, from
     `tools/triage.py --signal`):** `Camera::Process` 81% to 97% effective (the idle lerp through
     a `Delta` vector), `FaceResidentManager::LookAt` 80% to 98% (`?:` arguments as an if/else
     of calls; pointer locals), `LevelManager::ResetShootable` 81% to 97% (bit-field stores in
     the original's order merge; a `(bool)` argument); seven unchanged. **Small near functions
     (16 engine, 80-94%):** `charsfxAdd`, `RenderASTName`, `edgraClumpPlace` exact; the rest
     register, operand-order or folded-callee residue. Smoke: `Camera::Process`,
     `CollideTerrSegmentCache`, `ProcessTarget` hooked (386 calls each), the level renders. **Signal leads
     (engine):** **`KdTerrain::SphereCast` 87% to exact** (`MinTofi` first; a normal pointer; a
     named `r = ray.Radius` kept on the x87 stack; `rr = -(r * r)` before the stores),
     `edrtlDrawRTLInfo` 87% to 94% (a `char` walk index: `RTL::next_id` is a `char`),
     `GUIMaker::GUIMaker` 87% to 91% (the display copied, then fields overridden),
     `NuCameraClipTestExtents` 87% to 90% (globals in an `&` chain load last-first; `? 2 : 1`);
     `FullReflect`, `UpdatePlatforms`, `RenderTexturePick`, `Timed5` unchanged (smoke:
     `NuCameraClipTestExtents` 849043 calls hooked, the level renders). **Counting fragility
     found:** `GUIQueryList::NewQuery` (97%) dropped out of offsetmatch's set on that merge
     (exact +1, effective -1, total unchanged): its only difference is a call to the
     original's folded `CreateObject<..>`, and offsetmatch paired the folded vtable that callee
     stores (0x5d91f0) with our `GUIQuery` vtable only because both sat 0x68 before
     `GUIMaker`'s vtable; our .rdata shifted. A coincidence-prone part of the "same offset from
     an annotated global" rule (negative offsets); with the naming-only question, under audit. **Small near functions (21 engine):** `eduicbProcessColourPick` and
     `ShaderCompilerDictionary::EmitProgram` (75% to exact: true arms first; a `type_name`
     local before the first call) exact; the rest a hoisted parameter load (`ShaderGenWrite*`,
     99.1-99.8%), scheduling, layout, library callee names (`vector::_Insert_n`), and the
     naming-only classes (`CreateObject<GUIAction>`'s folded vtable; three scalar deleting
     destructors calling the folded `EdClassInterface::~EdClassInterface`). **Small near functions (27 src/game,
     70-98%):** none moved; all compiler-choice residue (the three `*_ProcessConstraction` at
     97.5-98.3%: a `jp` into the then-arm's `ret` against the final one, tail-merge layout; the
     four `*_TauntOpponent` at 89%: register picks; `Action_FollowSpline` 96%: a hoisted
     `processor` and a shared return slot). Their list is kept (build/scratch/permute-queue-game.txt)
     as the first queue for the variant search once tools/permute.py scores like reccmp.
   - `tools/triage.py` (new 2026-11-28): the work queue. Every unmatched function at 50%+, big and
     close first, tagged with the cheap detectors' signals (frame size, one-sided instruction
     kinds from `tools/opdiff.py`, argument mismatches and permutations from `tools/pushdiff.py`).
     First run: 820 functions (594 KB), 156 with a signal (193 KB). Untagged ones are likely
     register, slot-tie or scheduling residue: check with `tools/slots.py` before spending time.
     Take units from it by file group so workers don't collide.
   - `tools/frames.py` (new 2026-11-28: functions whose prologue frame differs in size from the
     original's, ranked by unmatched bytes): 166 functions holding 99.6 KB; deltas of ±0x10 (48:
     a missing or extra 16-byte temporary or PS2 vector local) and ±4 (59: a scalar). A frame
     pass over its top entries is the next lever for the large functions. First pass
     (2026-11-28): gameapi/nu2api (~20 of 106 worked): frames matched in
     `GetManifoldTriangleBox`, `GetManifoldBoxBox`, `DynoTri::SphereCast`, nine raised
     (`Island::Sweep` 30% to 44%, `IntersectBoxBox` 31% to 45%, `GetManifoldBoxSphere` 35% to
     52%, `DynoTri::SqrDistance` 27% to 43%); **logic fix** in `ClipFeatures` (the two-point
     contact offset scales `Normal`, as the original's `mov ecx, edi`, not the negated copy);
     `NegFwd` and `FabsBits` are file statics that could move into VuVec.h. src/game (~50 of 60
     looked at): `xShootableCollRadiusVec` exact, `Creature::GetFootMtx` 32% to 93% (a by-value
     return built in place: `((VuVec *)&Mtx->m[3][0])->VuVec::VuVec(GetFootPos());`, also
     `ProcessBegin`, `UpdateTerrChar`), `CShopRoom::Initialise` 58% to 82%,
     `Action_VisorakAttackLong` 67% to 88%. Left: the ~85 gameapi/nu2api entries below the
     DynoSDK ones, and dead-looking locals the original keeps (`FindShootable`). An array-size audit of
     src/game (418 functions against the PS2's local arrays) found one real case:
     `PickupManager::Render` and its PC copy `Slot30` take the PS2's `Flash[7]` (not `Flash[4]`:
     the count reserves slots though only `& 3` indexes it); the other 39 differences were
     PC-only buffers (wide strings), inlined arguments (`GUI_DrawRadar`'s `uv[2][2]`) or an
     unrelated PS2 version (`LoadingScreenLoop_New`). Second gameapi/nu2api frame pass (~25 more):
     `NuMtxInvH` exact (the result-local fabs: `float r; *(int *)&r = *(int *)&f & 0x7fffffff;`,
     like `FabsBits`, `FabsInl`, `EdCamFabs`: four file-local copies that could share a header),
     `ConvexMesh::Render` 27% to 49% (`A += ScaleBack(N, r)`), `DrawBezierLine` 54% to 67% (the
     PS2's `pnts[6]`), `KdTerrain::SqrDistanceFromPoint` (two `DynoTri` slots); most others are
     register or spill differences, and `ClipQuadToBoxFace`, `RenderCapsule`,
     `GetManifoldTriangleEllipse` need rewrites from the PS2 shape, not frame fixes. Second src/game frame
     pass (~14): `SpineResidentManager::ProcessLink` 35% to 42% and `DayNightStuff::Process`
     (frames matched: a by-value `SubFwd`, and a `PosCopy` by-value return copying w through an
     integer register). frames.py now counts saved registers: a frame 4 bytes bigger with one
     register fewer saved isn't a difference (`GenWeapon::Render`); 139 functions left.
   - **The permuter doesn't reach the near band (2026-11-28):** `tools/permute.py` on 11 of the
     90-100% functions outside src/game (~3,400 variants, ~70 min) found no gain in any. Their
     residual diffs are stack/temp slot numbering (`fstp [esp+0x14]` against `[esp+0x1c]`), the
     scheduling of `lea`/`push` before calls, and where `add esp` lands: none are permuter moves,
     and its own similarity (0.66-0.91 at reccmp's 99%) weights those slots heavily. Don't rerun
     it on this band. **Correction (same day):** the slot-rule research found the slot tables of
     ten of those eleven identical to the original's: their residue is scheduling (`add esp`
     placement, `lea`/`push` order), not slots. It refined the slot rule (docs/matching.md) and
     left `tools/slots.py` (per-slot reference tables, original against ours) as a triage
     filter; a scan of 403 near-misses outside src/game found 136 with any slot difference and
     only one pure permutation (`NuRndrSphereMtx`). A follow-up on call stack cleanup (same day) wrote
     down its rules (docs/matching.md) but moved nothing: the near band's remaining scheduling
     (x87 filling around a deferred `add esp`, `lea`/`push` order after a call) has no
     source-level lever found. The near band (95-100%) is therefore mostly out of reach by hand;
     the larger lever now is structural fixes in the 50-90% bands (memsets, zero hoists, PS2
     locals and by-value temporaries).
   - **Big-function rewrites (2026-11-28):** `Help::ProcessHints` 74% to 84% (one hint flag as
     the original's edi; `ToolTips[13]` stored inside its block, not at the shared `Clear:`;
     zero stores written as the known-zero flag; arm orders); left: the flag in ebp in the
     second half. `Profile::CalcGameCompletion` 40% (`Game.LevelsAvailable` hoisted into ebx
     spills the row pointer: the original reloads it per iteration) and
     `CalcGamePendingCompletion` 58% (a zero hoisted at entry; the original hoists only in the
     else arm) unchanged. Zero-register hoisting also blocks `ProcessShootable`,
     `FindPuzzleCutscenes`, `PuzzleSegmentCompleted`, `AddProgressTask` x3, `CUT_FindCharacters`. Zero-hoist pass
     (same day): `FindPuzzleCutscenes`, `AddProgressTask` x3, `SortProgressList` exact (runs of
     zero stores the original writes through one local `xor` are `memset`s; field-by-field
     stores tipped a function-wide zero register, or were folded as dead), `PuzzleSegmentCompleted`
     52% to 77%, `CalcGamePendingCompletion` 58% to 71% (`slot - slot / 6 * 6` for the original's
     single magic divide; `(a | b | (c != 0)) == 0`); left: `ProcessShootable` (frame and a 2/0
     register swap), `CUT_FindCharacters`, `ProcessHints`' second half. Memset pass over 37
     scan hits (functions where the original zeroes a dword run through one `xor`ed register):
     `cbPtlSelGSort` 66% to 98%, `AddPart` 74% to 91%, `CutSceneController::Process` 78% to 90%,
     `LoadingScreenLoop_NewStatus` 60% to 83%; most others were register or layout differences.
   - `tools/pushdiff.py` (new 2026-11-28: calls whose constant or string arguments differ from
     the original's, comparing each callee's argument lists as a set; `--zero` adds a literal 0
     against a register): its first run listed 11 candidates in 9 functions (`Action_RoodakaMove`
     `"lighthouse_jump"`/5.0, `Action_StrafeAttack` `"spline="`, `edpartSoundsMenu` 250/300
     swapped, `edptlcbDetailMenu`, `EdRenderControlText`, `GameSystem::Process`'s sprintf,
     `EdGameChangesCreate`, `PickupManager::Render` 2500/10000, `EmitAttribute`), and 25 original
     strings that only lacked a `// STRING:` marker (added: five functions raised). Audited the
     same day: **logic fixes** in `edpartSoundsMenu` (width and height swapped: exact),
     `edptlcbDetailMenu` (toggle groups 1, 2, 3, not 1, 1, 1), `PickupManager::Render` (2500.0f,
     not 10000.0f) and `Action_StrafeAttack` (the original searches `"spline="` in the "times"
     slot, a slip of its own: reproduced); the rest were arm orders, tail merges and one
     `// STRING:` marker naming the wrong copy (`"clockwise"` at 0x5cc4c0, not the tail of
     `"anticlockwise"`). Left: 3 calls, all tail merges or pairing. The `--zero` list's
     "ours 0 / orig register" entries checked so far were hoisted zeros; "orig 0 / ours
     register" ones are unaudited.
     **Counting gap found:** reccmp's "effective match" accepts relocated instructions, so a call
     with swapped constant arguments (`edpartSoundsMenu`'s `push 250; push 300`) counted as
     matched before its fix. A scan of all 194 reccmp-effective entries finds no other permuted
     constant arguments (register arguments can't be checked this way). pushdiff lists such
     calls, effective or not. **Decided by Chris (2026-11-28):** progress.py no longer counts a
     reccmp effective match with permuted constant arguments (`pushdiff.permuted_arguments`).
   - File deep dives into the files no pass had covered: DynoSDK (`DynoScene`, `KdTerrain`,
     `BoxGeom`, `ConvexMesh`: `DynoScene::SphereCast` exact, three raised; the Dyno pool `new`
     blocks most) and `WeaponManager`/`nurndrstencil`/`radarmap` (`GetFreeBullet`,
     `DrawWeaponEffect` exact; `PCStencilCylinder`'s frame is 0x200 short, a missing array).
   - Second passes over the functions the docs didn't name: 85-100% (35) made seven exact and
     one effective (the three `GUI_Get*Key` had the wrong array sizes; `LevelCharacterGlobalID`,
     `LevelCharacterTypeID`, `EmitVertexInput`, `Action_SetForceShieldInvisible`, whose
     uninitialised `cr` the original really reads); 65-85% (60) made three exact
     (`Profile::UpdateState`, `GetCheckpointInitialMasks`, `VuVecRotate`).
   - Frame-size differences (`sub esp, N` against the original's; 184 near-misses, a scan in
     the log's method): 14 of the top 60 worked, two effective (`Action_VisorakLaunch`,
     `Creature::UpdateConstraction`), seven raised; the size pointed at the cause in 9 of 14
     (a by-value `VuVec` temporary, a pointer cached across a call, a register-pressure spill);
     a logic fix: `Action_NidhikiGroundedState`'s threshold is `NuTrigTable[12288]`, ours had
     `[4096]`. Pass 2 (14 more of 60): five raised (`Action_CreateSplineCreatures` 77% to 96%,
     `RenderShootable` 65% to 83%), the frame matching in four. Pass 3 (~22 of 60): `SelectPoint`,
     `Agent::RenderManifold` exact, six raised (`VuVecWorldSpaceExtents` 40% to 66%); the
     frame pointed at the cause in 4 of 22 here, fewer than in the first passes. Pass 4 (the
     last 34): `MeshGeom::CalculateExtents` effective, five raised; a logic fix in
     `RenderEllipse` (its second ring line uses `s1`/`y1`); `MeshGeom::GetMinMax` lacks the
     PS2's `if (max[i] < min[i])` assert-and-print block (`FUN_005c5180(file, line)` returning a
     printer, `FUN_005c50f0`), which needs the assert mechanism modelled.
   - 35-40% band (19): `Collider::GetMinMax`, `Island::Render`, `Action_DamageSelf` exact (a
     logic fix: it passed `&ai->processor`, the original its `processor` argument; all 73 other
     `&ai->processor` sites were then checked and are right: `processor` is `AIPACKET`'s first
     member, so the original pushes the same register twice), `EdTerrShadow` effective,
     seven raised (`Creature::GetShieldMtx` 36% to 72%).
   - By-value vector hops (`fstp [t]; mov r, [t]; mov [dst], r` per component in the original,
     22 functions, mostly DynoSDK): `DynoScene::OldBionicleCast` exact, nine raised
     (`BionicleCast` 44% to 63%, the `EllipseCast` pair 44% to 68% with a logic fix: the scratch
     point is `TempResult.HitPoint`, not `.EPoint`); the hop count pointed at a by-value site in
     9 of 10. Passes 2-3 (23 more): `KdTerrain::SphereCast` effective, thirteen raised
     (`DynoScene::LoadFromDynoBlock2` 51% to 77%: its joint types are a `switch`;
     `ClosestPointOnTriangle` 27% to 64%: `ab`/`ac` are vectors; `ApplyContactImpulse` 56% to
     72%). `SubFwd`/`ScaleFwd`/`ScaleBack` now live once in `DynoSDK/VuVec.h` (the 22 identical
     file-local copies removed; no score moved); `NegOf`, `AddInto`, `SubRaised` stay local.
   - Signature scan (each non-exact function's `ret N` against the original's): only one
     mismatch left, `0x42f240`, annotated `EffectsManager::~EffectsManager` (0%) but in the
     original a vtable-only function `push esi; mov esi, ecx; call 0x402980; mov eax, esi; pop
     esi; ret 4`: a scalar deleting destructor whose `operator delete` is empty, calling a base
     destructor at 0x402980 (unnamed, stores vtable 0x5c7498). A lead for a small unit.
   - 15-30% band (26): `LevelManager::OrganisePuzzleList` (the PS2's shape, 20% to exact),
     `ConvexMesh::GetPosition` (the PS2's signature: `void GetPosition(VuVec &Pos)`, `ret 4`),
     `TriangleGeom::Initialise` exact; seven raised (`ConvexMesh::GetMinMax` 25% to 70%).
     A second hop pass raised `HingeJoint::AddConstraints` 46% to 47%.
   - 30-35% band (28): `Profile::GetCollectedGoldCanisters` exact, `ConvexMesh::CalculateExtents`
     effective, seven raised (`TextDecode` 35% to 76%, `RayCastAABB` 31% to 60% with a logic fix:
     a NaN direction takes the slab branch, as the original's `AbsF(d) < 1e-5f` test does);
     `LevelManager::RenderFaceOns3D` keeps its aligned frame through one dead store to the PS2's
     `VuMtx Mtx` local (a fake-match form).
   - Second deep dives with these lessons: levelmgr.cpp (60, ~25 reached): `RenderFaceOns3D`,
     `ProcessFaceOns3D`, `FindFaceOns3D` exact, `ProcessPuzzles` 55% to 99.4% (the PS2's unused
     `VuVec origin` gives the aligned frame), three raised; open leads: `ProcessShootable` (a
     zero hoisted into edi), `ResetPuzzleSegmentLocators` (an esi/edi rank swap),
     `RegisterShootable` (a 4-byte-larger frame). `RenderFaceOns3D` still needs its dead store
     to `Mtx` (without it 46%). creature.cpp (34, ~20 reached): `SetTargetFlyingHeight`,
     `UpdateShield` exact, five raised (`UpdateAiPad` 73% to 96%, `GetMoveDirection2D` 71% to
     89%); by-value `GetFootPos`/`GetPos` returns into members remain the shared blocker.
     player.cpp (27, ~13 reached): `FaceInfo::stateHurt` exact, `ProcessZoom` 95% to 99.4%
     (its last difference is `NormaliseRow`: both player.cpp and jiggy.cpp carry the 0x48e960
     marker; the original's copy lies in player.cpp's range: **moved there with Chris's
     approval on 2026-11-28**, `ProcessZoom` exact; jiggy.cpp's calls now reach its unmarked
     copy, which regress counts as a folded-callee naming artifact),
     `DropLegoPickups` 57% to 63%; `ProcessHealthPulse`, `ProcessWeapons`, `IsHUDRequired`,
     `OnDeath` differ in where a shared tail is laid out.
     gameaiscript.cpp (55, the top ~30 reached): `Action_SetBossCreature`,
     `Condition_CSLocatorDist`, `Action_CreateVisual`, `Action_SetMinHealth` exact,
     `SetCreatureState` 82% to 97.6%, `Action_RequestAnim`'s `"wait"` search fixed (a logic
     bug: it searched for the mangled literal `"processor->action_data1"`); left: `return 1;`
     placement against pushes hoisted over the first test (`SetPushable`, `SetUndead`,
     `SetMovementMode`, `DestroyShootable`, `RenameShootableIfTriggered`), register swaps.
     charbase.cpp (12): `xActivateFunction` exact, `charbaseAllocInstByCharDef` effective; four
     functions share one blocker, the name store `X->name = (short)(charbaseStringAlloc(n) -
     cd->text_base)` into a global other than `cur_char_def` (the original subtracts in ax and
     loads the global into ecx; ours the reverse): one form would move `xAnimGroup`, `xNextAnim`,
     `xAnimEntry`, `charbaseDefineCharacterByName`.
     levelmgr.cpp's lower half (third pass): `SortProgressList` 58% to 90% (written through a
     `GameProgressList *List` pointer, as the original's inline list methods take `this`),
     `SortRoomInfo` 33% to 40%; the five leads above unsolved (zero-register hoisting decides
     seven functions here; the inlined `GameProgress` constructor's zero stores, which the
     original keeps and ours drops, block `AddProgressTask` x3). **Logic fix:**
     `ProcessShootable`'s wobble loop read an uninitialised `NUVEC *Pos`; the original calls
     `Obj->GetPosition()` (vtable +0x3c) first (64.1% to 64.7%). A C4700 scan of every source
     (below) found four more uninitialised reads to check.
     edspline.cpp (11): `SelectSpline` exact, `BezierLinePos` 25% to 97% (the PS2's `pnts[6]`;
     each lerp `VuVec sd; VuVec sc = ScaleFwd(1.0f - t, A); sd = ScaleFwd(t, B); pnts[n] =
     sc.AddFwd(sd);`), `DrawBezierSpline` 30% to 79% (one `a ^= 1` toggle, previous `pnts[a ^
     1]`), three raised; left: `DrawBezierLine`'s last three sums are out-of-line
     `VuVec::operator+` calls in the original (ours inlines them), `Process` register ranks.
     LoadingScreen.cpp (13, the top 7 reached): `NewStatusAchievements::ProcessWibble` exact,
     `SubProcess` 82% to 88%; `LoadingScreenLoop_New`'s frame is 0x10 short (the PS2's
     `FadeInTimer`, `FadeOutTimer`, `DoneCounter`, `LoadingIcon`); not reached: `MainIntro`,
     both canisters' `SubProcess`, `Boss3D::Process`, `LoadingScreenLoop_NewStatus`,
     `NewStatusAchievements::Render`.
     download.cpp (22, ~18 reached): `HoldWeaponTwoHands` 38% to 99% (the PS2's four
     `WEAPONJOINTSTUFF *` locals; **logic fix**: the loop's `-Scale` is the pre-loop forearm
     length, computed once by the original's single `fchs`, while ours used the updated
     `Scale`), `DrawLaser` 37% to 68%, `RootMotion` 58% to 75%, two raised; left: `RemapAnim`'s
     unfolded `mov eax, N; add edx, eax` adds, `ProcessLink`'s frame (the PS2's `TempMtx2`),
     `WeaponResidentManager::LoadAll` (name-only: the stub's array is short).
     frontend.cpp (19): `UnlockRoomStuff::Exit`, `CShopRoom::ProcessUpgrades` exact;
     **logic fix** in `FrontEnd::Process` (75% to 78%): five reads used same-named `FrontEnd`
     fields where the original reads `MapRoom`'s (`NewLevelSelectWindowA/B`, `MapRoom.Active`,
     `ChosenLevelIndx`, `LevelSelected`); other frontend.cpp functions may share it (check that
     each `this + room + k` offset lands in the room's struct). Left: `CShopRoom::Render` (27%,
     an edi/ebx rank swap), `CShopRoom::Initialise` (the identity copy keeps all 16 words).
     GuiGame.cpp (34, ~20 reached): `GUI_GetShopHelp` exact (a nested `switch (param)` in each
     context case: the tell is `sub eax, 0; je; dec eax; jne`), `GUI_MemCardText` 40% to 52%
     (case order from the jump table); `GUI_MoveLvlSel`: the original keeps a dead parent walk
     (`yy += (int)p->y`, then `fstp st(0)`) that MSVC deletes from ours; a `static float yy`
     keeps it (42% to 83%) but adds a store and a global the original lacks, so it was not
     kept. Left: the `TempText(theGuiMaker)` queries' esi/edi swap (`MemCardText`, `AI_PRINT`).
     terrchar.cpp/target.cpp (15, 7 reached): `HitTarget` 36% to 48% (the box arm first; the
     PS2's `PQ`), `ProcessBegin` 58% to 63%, `FindBestTarget` 53% to 57% (the flags word read
     at each test), `SetRadius` raised; the shared blocker is a frame 0x10-0x20 short of the
     PS2's `VuVec` locals (`FindBestTarget`'s `TempRel`, `ProcessBegin`, `Move`).
     support.cpp (21, ~16 reached): `FindBestSplinePoint` exact (with a **logic fix**: the original
     returns 1, ours returned whatever `VuVecSplinePointSafe` left in eax), `MoveAlongSpline` 80%
     to 89%, `VuVecWorldSpaceExtents` 66% to 82%, `GenerateBioSpline` 80% to 89% (the PS2's
     `ForceOpen`), `GenerateCollSpline` raised; left: a 16-byte `VuVec` copy through a separate
     destination register (`GenSplineGetPoint`, `FindSplineMtx`, `FindSplineMtx_90`).
     KdTerrain.cpp (12): both `EllipseCast` and both `BionicleCast` to 98-99%, `RayCast` 20% to
     48% (the PS2's `NuStack<T,256>` locals: the frame now matches), `GetQuadsInAABB` 51% to 79%,
     three raised. DynoScene.cpp unchanged: the Dyno pool `new` (7+), `UpdatePlatforms`'s kept
     `setg al; test al, al`.
     profile.cpp/creaturemgr.cpp/pickup.cpp (33, ~13 reached by a worker: no gains; left: FPU
     scheduling around a live factor (`ProcessPush`), return-tail placement (`IsPirakaPending`),
     register ranks). Its one lead was a **logic fix**: `DynDebris::~DynDebris` (0x48ce10) is
     `jmp Remove` in the original, a tail call (`~DynDebris() { Remove(); }`); ours was empty and
     the header called 0x48ce10 padding. Defined with its marker: it and both `PickupManager`
     constructor and destructor exact (+3).
     rtl.c/aiscript.c (38, ~15 reached): `Action_PathConnectionObstacle` exact (**logic fix**: `open`
     and `dir` are separate locals; ours stored the open flag in the slot whose address goes to
     `AIPAthFindPathCnx`), `AIScriptCheckReferenceScripts` 36% to 43% (**logic fix**: its
     `AIScriptProcessorInit` passes `aicondition->nextstate` last, not NULL; 875 calls hooked),
     `Action_GoToNode(Random)` 83-85% to 88-89%, `Action_Idle` 50% to 55%; left: unrotated
     `while (NuFParGetWord(fp))` loops with direct `or [mem]` bit-field writes (`xRefScript`,
     `xDeriveFromScript`: no form found).
     vfx_sys.c/vfx_ed.c (18): `VFX_RotateMtxToFaceOn` 78% to 99.3% (its last difference is the
     folded `NuMtxCopy` call), `VFX_Render` 35% to 39%, two raised; `reccmp --verbose` on
     0x531770 prints `VuMtxSetRotateZ` (an inline static with its own symbol): read the
     report's `diff` field instead.
     nurndr.c/nurndrstencil.cpp/radarmap.cpp/debug.cpp (23, ~15 reached): `NuRndrBloom`
     effective (the `!= 0` arm first; `!(fa < 1.0f)`; the material global stored after both
     arms), `NuRndrGScnObjClipFlag` 50% to 60% (the inlined fill-state helper reads the
     material through a pointer; `NuRndrBurstObjEnd` keeps a by-value copy of the helper);
     left: slot order of float temporaries (`drawSegment`, `NuHGobjRndrMtxDwa`: a 25-variant
     search over declaration orders found nothing), constant scheduling (`NuRndrEndScene`,
     `NuRndrInitDefaults`), frames missing an aggregate (`PCStencilCylinder`, `PCStencilEllipsoid`).
     WeaponManager/BoxGeom/ContactBoxBox/ContactTriangleBox (16 large): `BoxGeom::SupportFeature`
     12% to 44% (**logic fix**: the face arg-max starts at -FLT_MAX, as the original's
     0x5f0f28, not 1/12, which left `Face`/`Normal` unset when no axis passed), `SqrDistance`
     52% to 67% (the original calls `VuVec::operator*` out of line in the three subtract arms
     only: ours forces that with a member-pointer call, a compiler-steering stand-in until the
     original's form is known), `RayCast` 48% to 56%, `UpdateMinMax`, `IntersectBoxBox`,
     `GetManifoldBoxBox` raised; the big ones (`FireBullet` 0x10, `ClipQuadToBoxFace` 0x60,
     `GetManifoldBoxBox` 0x40) are blocked by frame size; `FireBullet`'s detonate matrix is the
     identity-with-translation written inline (redo once the frame matches).
     Near-miss sweep (117 at 95-99.99%, ~65 examined): `fnCharAttribWeaponMuzzleFade` exact;
     the rest are known causes (parameter loaded early, deferred `add esp`, slot order,
     scheduling, register ranks, name-only): the near band is mostly exhausted by hand.
     aisys.c (21): `AISysGetCharacterPathPos`, `AIWander`
     exact, `AIMoveToDestination` raised; the rest are register ranks, block layout with an
     early pop (`AISysProcessCharacter`, `CheckAIMessage`) and slot order.
   - Second pass over 45-65% (25 unnamed): `GUI_GetCreditLine`, `GUI_PredefControls` exact,
     eight raised (`CreateCheckpointMenu` 57% to 96%, `AISysGetCharacterPathPos` 65% to 96%);
     two compare fixes in `Action_JumpAttack` (`LevelTime < charge_time`, `LevelTime >
     quit_time`, as the original).
   - Near-misses with at most 6 real differences that no pass has named: 32 worked, 1 exact
     (`Condition_DidContactDamage`), a logic fix (`fnGUIWindowVAlign` read `ah[0]` for the
     bottom/centre arms, the original `ah[1]`); the rest are the families in item 3.
3. **Unsolved families** (details in matching.md and the log below): which `ret` a jump goes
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

4. ~~`DrawDebugDraw`~~ done 2026-11-27 (66%): every function now has source. The 10 stubs
   left are 0-7-byte folded empty functions whose code already matches (`NuEmptyFolded`,
   `NuZeroFolded`, `GUIMaker::ResetBuffer`, `Geom::RayCast`...).


### 2026-11-27 passes (log)

The running notes from the day's research units and passes, kept for reference:

- **Families and passes:** which
   `ret` a conditional jump is retargeted to (the five boss `*_ProcessConstraction`, ~1 KB;
   `SoundQueue::GetStatus`, `FPSPlayer::IsHUDRequired`; **closed 2026-11-27**: a research
   unit tried 30+ source forms and I tried nine optimisation-flag sets on its minimal
   reproduction (`/O1`, `/O2`, `/Ox`, `/Os`, `/Og`-style, `/Op`, `/Oy-`): MSVC 7.1 sends the
   jump to the last `ret` every time, and 84 functions in our build do the same; only a
   tail call ending the else flips it. Don't spend more passes on it); a parameter loaded
   early into a register (researched 2026-11-27, unresolved: MSVC sinks a register
   parameter's load to its first use unless the function has a `/GS` cookie or uses the
   parameter before the first call; the original `ShaderGenWriteHeader`/`WriteVertexShader`
   load both parameters in the prologue with no cookie; 30+ source forms didn't move ours.
   `FileLoadSingleEffectType` has a cookie but ours still loads `version` late. The
   `*_TauntOpponent`s are a different thing: `CurrentBoss->CharInst` is loaded before the
   pushes in the original, which our minimal tests only give when the value has a second
   use before the call); which constant (0 or -1) MSVC hoists into a register (researched
   2026-11-27: a weighted count of immediate uses decides it, see matching.md;
   `NuRndrStencilShadows` made exact; applied to ten more by a second unit: `ProcessHints`
   71% to 74%, `AISysLoadPakFile` 66% to 66.9%, the rest unchanged: `DebFree`'s zero range
   comes from a store that must stay, `SoundQueue::FillBuffer`'s from `WavReader::GetSize`
   inlined at four of five sites, `GUI_StatusMaskIcon` hoists a different constant per region);
   deferred `add esp` placement (researched 2026-11-27, unresolved: a widened (`movsx`)
   argument inside a joining if/else arm makes MSVC pop before an esp-relative `fstp`
   (`NuGCut*`, `NuAnimCurve2*`); a mid-function flush (`GUI_GetLevelToUnlock`,
   `BinkPlayerUpdate`) only came from a test of the call's result; `NuVecDist`/`NuPowFast`
   end `add esp, 4` where MSVC emits `pop ecx` unless an int return is live;
   `AISysCheckAntinode_Rectangle`, `CalcFrameTimes`, `ProcessInputs` not reached); float sum term order (MSVC
   canonicalises flat sums: only the tree shape steers it); a rotation of the same variables
   among ebx/esi/edi/ebp (researched 2026-11-27: a rule found, see matching.md: registers go
   esi, edi, ebx, ebp to variables ranked by weighted use count; it predicts `fnAudioSample`'s
   rotation exactly, but where the original's instructions are the same and only the
   registers differ, the original's extra weight comes from a use that leaves no code, which
   no source form tried so far recreates: `fnAudioSample`, `FindCheckpoints`. Applied to 60
   near-misses: `Action_FaceOpponent` (given up three times) exact by moving `i = 0` into
   the `if` arm; `EdClass::SerialiseObject`, `GUIMaker::SetLanguage`, `rtlResetEx` exact,
   `RadarMap::BGLoadMapSegment` 91% to 98%; only ~1 in 6 of difftriage's "reg" diffs are
   callee-saved rotations. Pass 2, on 17 of 45 rotation-dominated functions (the list in
   build/scratch/rot.tsv's method: pairs differing only by one callee-saved register for
   another): `Action_SidorakHide`, `EdClass::CopyObject`, `EndPointList::RemoveInterval` (a
   logic bug) exact, `Action_BohrokFlyingAttack` effective, seven raised. Pass 3 (two lists
   of 26): 3a made `eduicbRenderSlider`/`SliderInt` exact (`y += h` in place) and raised
   `ShaderCompilerBase::CompileEffect` 68% to 93%; in 5 of its 16 the swapped variables' uses
   are identical, so the original's extra weight leaves no code; `NewDefaultMove`,
   `ProcessHints`, `AISysGetPathPos` (big structural diffs) not reached. 3b made
   `fnGUIWindowAction`, `Action_SetRespawnLocator`, `ShaderCompilerDictionary::EmitDeclarations`,
   `BroadPhase::Overlap` exact and raised seven (`CShopRoom::RenderPipWindow` 78% to 98.7%;
   `Action_PathConnectionObstacle` 77% to 92% by a logic fix); left: `GUI_MemCardText`,
   `AddDynamicSplineCreature`, `SmartTextEx`, `edpartWorldInstanceMenu`, and
   `FindPointsOfInterest`, which the rule alone doesn't explain). A related scan for
   `lea R, [base+N]` then `[R+M]` in the original where ours writes `[base+N+M]` (a pointer
   local the original had) gave 35 candidates: 4 of 18 examined were real
   (`SpineResidentManager::RenderCharInst` 54% to 95.6%, `PickupManager::Slot30` 62% to 80%,
   `ProcessBullets`, `TerrainCharacter::Move`), one a wrong-member bug
   (`FPSPlayer::ProcessTarget` read `TargetMtx` for `PreZoomCameraMtx`), most false hits
   (struct copies, call arguments, register ranking). Register pass 4 (31): `Action_ResetPuzzle`,
   `Action_SetGlass` exact, `AddDynamicSplineCreature` 61% to 99% and four more raised; the
   rotation lists are now worked through (the rule explained about 1 in 3; the rest are hidden
   weight, a hoisted constant against a hot variable, or structural). Finisher pass 3 (the
   95-99.9% band with today's rules, ~20 of 60): `SoundQueue::SoundQueue` exact,
   `CShopRoom::RenderPipWindow` effective (only the folded `NuMtxCopy` left), two raised; the
   rest of the band is blocked by the known families (a retargeted `ret`, a deferred `add esp`,
   the early parameter load, an `fild` temporary's slot: `GenDebIndex*`, 3.5 KB in four
   functions, put it in `i`'s own slot and restore it), plus statement scheduling.
   Inlining scan (helpers in our exe with no original address that annotated functions call,
   26): `SceneObjectHelper`'s constructor/destructor exact (`throw()` blocked inlining their
   members), `AIRow*` `__forceinline` (`RowMoveTowards` 21% to 51%, `RowMoveWander` 33% to
   55%); most others are linker folds (item 1's proposal). Slot research: `GenDebIndex`,
   `GenDebIndexRadial`, `GenDebIndexRadialRotor` exact, `ImprovedRadial`/`RadialStar` 99%+ by
   `(float)(i + 1)` then `i++`; `PickupCounter`'s slot and `GenDebIndexBounceXZ`'s
   `fstp`/`lea`/`push` order unsolved. `tools/difftriage.py` fixed (it had never counted a
   slot-only pair: register renaming ran first); finisher pass 4 on its new "at most 3 real
   differences" list (47): `EdRefRigid::GetMemberData`, `GUIWindow::~GUIWindow` exact,
   `GUIMaker::~GUIMaker` 85% to 92%; the rest are linker/vtable folds (item 1's proposal), the
   known families, or register/slot choices. Slot pass (40 slot-heavy functions, ~20
   reached): `EdSpecialObjectControl::Process`, `EdSpecialObjectNameControl::Process` effective,
   `PCRndrDrawItemSkin` 77% to 93%, `UpdateParts` 87% to 97%, `BezierLineLength` 78% to 92%,
   `UpdateTargVel` 80% to 87%: every gain came from the set of locals and temporaries (a
   missing `VuVec` temporary, a merged or extra local), none from declaration order.
   Call-target check (diff pairs where the two sides call different named functions, 15): two
   bugs fixed (`Action_ProcessBoss` sent Lerahk/Kurahk to `LerahkProcess` and Turahk/Guurahk to
   `RahkshiProcess`, swapped against the original's jump table; `DynoTri::SphereCast` cast the
   first region's sphere at `Verts[0]`, the original at `Verts[1]`, 18% to 30%), one on a
   branch (item 1), the rest pairing artifacts with identical call sequences.
   Slot pass 2 (40, ~15 reached; the PS2 locals first): `Action_ChargeAttack` 64% to 92%,
   `Creature::ChooseOpponent` 71% to 87%, `PreparingForSpecialMove`, `FPSPlayer::Render`,
   `PCRndrBloom` raised; the PS2's block scopes pointed at the cause in 4 of 5.
   `tools/callsets.py` (new: near-misses whose set of called functions differs from the
   original's): of ~25 leads triaged none was a logic bug; nearly all are tail merging
   (cross-jumping) in one build and not the other; four raised (`ShaderGenWritePixelShader`,
   `toyMoveIdle`, `GUI_GetLevelInfo`, `GUI_GetZamorCount`). A real wrong-callee lead:
   `NuDatFileLoadBuffer` calls `NuFileSeek` where the original calls `NuDatFileSeek`
   (0x566460), but `NuDatFileSeek` is `__inline` in nufile.c and switching to it reshuffles
   that file's code (three functions fall); it needs an out-of-line `NuDatFileSeek` first.
   Slot-order research (minimal reproductions): a spilled or address-taken local's slot is
   by size class, then by its first read or address-take in code order (not declaration
   order, use count, loop weight or last use; a store alone doesn't count; floats read both
   by `fld` and by `mov; push` break it). It predicts `UpdateTotalPtls`'s order but no rewrite
   moved it; `permute.py` found nothing on `NuRndrSphereMtx` (401 variants).
   90-95% band (134 functions, two lists by file): list 2 made `DrawParts` effective (93%;
   only the folded `NuMtxCopy` call left) and raised two; new family: the original keeps a
   loaded pointer in a second register (`mov ecx, [p]; test ecx, ecx; je; mov eax, ecx`) where
   ours folds every local/nested-`if` form (`Action_MoveAwayFromOpponent`,
   `Action_MoveAwayFromPlayer`/`2`, `Action_RetreatFromOpponent`, `AmbSfxMgr::FindSplines`,
   `DayNightStuff::FindSplines`); `Memory::Alloc` (Memory.h) is load-bearing for
   `CreateBox`/`CreateSphere`/`CreateEllipseY`, and the pool-`new` register choice in
   `AddShape`/`SetSpecial`/the `DynoScene` constructor (pool in eax, copy in ecx) is unsolved.
   Research made four of those six exact (`Action_MoveAwayFromOpponent`, `MoveAwayFromPlayer`,
   `MoveAwayFromPlayer2`, `RetreatFromOpponent`: the full chain at each use, no pointer local;
   the PS2 locals have none); the two `FindSplines` stay open (a whole-value push copied the
   same way, cause unknown). List 1 made `NuMain` (its callee `PadRecordInit` takes its
   argument in edi; now effective) and `rtlProcessLight` exact and raised six
   (`Action_CreateVisual` 90% to 98.6%: no `= NULL` initialisers, as the original; a script
   without `vfx=`/`creature=` then reads garbage there, in the original too; a comment marks it;
   that comment first sat between the `FUNCTION` marker and the function, which dropped the
   function from the report unnoticed: `regress.py` now flags a function leaving the report,
   and `workspace.py`'s merge check now sees dupcheck's parser alerts).
   Invented locals (locals our source declares that the PS2 function doesn't, from
   orig/ps2proto/stdump; 261 near-misses, 130 in two lists): list 1 made
   `WeaponManager::RenderBullets`, `Action_CircleOpponent`, `BackupMenuNoFn` exact and renamed
   locals to the PS2's in ten functions; removing a pointer alias helps, removing a value
   temporary usually hurts (13 of 24 removals fell: the original kept those values). List 2
   raised three (`cbPtlColMenu` 92% to 96%, `FaceResidentManager::RenderCharInst`, `SetOverrides`)
   and renamed locals to the PS2's in fifteen; 18 of 30 removals fell. The stdump's list of
   locals is a naming source, not proof a local is invented: an int-to-float temporary feeding
   several stores, a pointer reloaded around calls, a second stack buffer are often real.
   Pointer-alias pass (111 near-misses with pointer locals the stdump lacks, ~30 reached):
   `Action_CirclePlayer` (the chain at each use), `Action_NidhikiFlyingAttack` (the return
   arms) exact, four raised; of 19 pointer removals 4 helped, 6 were neutral, 9 hurt
   (`cr = AI_CREATURE(ai)`, `Check = &CheckpointData[i]`, `Min`/`Max` field pointers are real).
   Float-compare forms (15 functions whose diff pairs different `test ah` masks or `fcomp`
   operand orders): 13 raised (`Action_VisorakAttackShort` effective, `Action_EngageShootable`
   95% to 97%, `Creature::UpdateConstraction` 78% to 86%); `FPSPlayer::ProcessHitZone`'s three
   tests became `<= 1.0f`, as the original's `test ah, 0x41; jp` has (ours had `<`).
   85-90% band (70 functions, ~15 reached): `Action_SetHitTargetHealth`, `Action_WaitForMessage`
   exact, `DynoScene::SphereCast` effective (a logic fix: ours tested the terrain's `GroupMask`,
   the original doesn't), seven raised (`BossRoomStuff::LoadTempStuff` 85% to 93%); the four
   `MtxMul` copies (88.8%) still sum (0,0), (0,2), (2,0) in another term order: hooked with
   `--also` they shift ~58 pixels by sub-pixel rounding, no visible change.
   Tail-merge research (minimal reproductions): MSVC cross-jumps arms when their identical
   tail is 21 bytes or more, and only when the arms reach the same return value; it runs after
   register allocation; a `goto` forces a merge. `GUI_GetZamorCount` exact,
   `AIPathNodeUpdatePos` 83% to 95%, `GUI_ToggleInvert` 70% to 95%; `xRefScript`,
   `LegoPickupScreen::Process`, `FPSPlayer::Initialise` (its three copies are scheduled
   differently) unchanged; `GUI_GetLevelInfo`, `VFX_UpdateSystems`, `charbaseEvalInst`,
   `GUI_DrawTextTicker`, `DynoScene::AddAgent`, `instNuGCutSceneUpdate`,
   `AISysProcessCharacter`, `xDeriveFromScript` not yet tried with the rule.
   80-85% band (70, ~30 reached): `fnGUIDisplay`, `MtxInvTransform` and its caller
   `PoiWristLink` (not `static`: the original passes stack arguments), `SetVoiceLoopInfo` exact;
   the rest are the known families (which `ret`, `pop ecx`, register rotations with hidden weight,
   temporaries in dead parameter slots). The tail-merge rule on the call-set list: 1 of 8 was a
   tail merge (`instNuGCutSceneUpdate` 93% to 99.7%), the rest inlining (`Action_Wait` 74% to
   81%: `Func_405800` inlined), a common-head merge (`charbaseEvalInst`), or arm duplication.
   Calling-convention check (40 functions a scan flagged as `static` vs not): 1 real
   (`FindCutLocator` exact, not `static`); 34 agreed already; `MtxAdd` (99%), `SplitFreeBlock`,
   `AIScriptCheckReferenceScripts` take a different subset of arguments in registers than ours,
   which parameter order doesn't steer (unsolved).
   75-80% band (70, ~30 reached): seven exact (`Action_ForcePlayerOpponent`,
   `Condition_IsSetAlive`, `GUI_FlashWindow`, `cbPtlChangeCutOff`/`On`, `Action_SetCruiseHeight`,
   `cbEdTintColourMenu`), eight raised; 0x591960 is `ShaderIncludeFile::Release` (it was typed as
   the allocator's; 78% to 92%). The dead-`item`-slot float temporary of the slider callbacks is
   solved by `float *val = (float *)&item;` (`cbPtlChangeCutOff`/`On`); the `edgracbSetClumpFade*`
   pair has the same shape, untried with it.
   70-75% band (68, ~30 reached): six exact (`cbEdWeaponSelect`, `Creature::UpdateColliders`,
   `AiLocatorGroupSys::GetLocatorGroupId`, `VuVecWorldSpaceExtents`, `GUI_DrawCannister`,
   `edptlChangeRepeatBox`); the rest are the known families, plus the Dyno pool `new`
   (`CreateBox`/`CreateSphere`/`CreateEllipseY` ~70%: the original keeps the free-list head and
   the result both in eax). Editor slider/pick callbacks (16): `cbPtlChangeY`/`Z` (a slider
   pointer initialised at the top), `cbEdFogColourMenu` (signed shifts) exact; the `edgra`
   `SetClumpFadeIn`/`Out` 82% to 97% (the `float *` form); `eduicbProcessTexturePick` lacked the
   original's `+ 0.5` rounding (fixed, 95% to 98%). 65-70% band (70, ~25 reached): four exact
   (`GUI_SelectLanguage360`, `ShaderExprNode::AppendOperand`, `Condition_PlayerRangeY`,
   `GUI_CycleElect`), four raised (`fnCharAttribWeaponMuzzleFade` 68% to 95% with a
   `volatile float`, a fake-match form; `CutSceneManager::LoadCharacters` 66% to 86%);
   `FPSPlayer::~FPSPlayer` needs `Creature` as a real member subobject (an unwind state), a layout
   change. 60-65% band (70, ~30 reached): five exact (`RenderLine`, `NuRndrLineStrip2di`,
   `NuRndrTriStrip2di`, `NuDatGetFileInfo`, `AIPacketSelectRoute`), three effective
   (`GameProgressList::InsertBefore`, `CSListHeader::Insert`, `edptlcbDeleteOrphans`), three
   raised; `SpecialInstance::~SpecialInstance` needs a class change (no vtable store, a null
   test); `RigidHelper::CreateObject` needs a per-site pool `new` (changing `Memory::Alloc`
   costs `CreateBox`/`CreateSphere`/`CreateEllipseY`). 55-60% band (66, ~25 reached): five exact
   (`GenerateBioSpline`, `EdRegistary::SerialiseObjects`, `AllocCharAnim`, `EdDrawCross`,
   `SelectPrevRTL`), five raised (`EdClass::SerialiseObject` 56% to 90%); `SerialiseObjects`'s read
   loop creates each object through `Classes[ClassId]` (the file's class) as the original does,
   where ours used `RealClass` (the PS2 name suggests the latter was intended: a behaviour to
   watch in level loading). 50-55% band (54, ~27 reached): four exact (`GenSplineFindAllBeg`,
   `FindASTExact`, `ConvexMesh::ComputeNormals`, `RenderPoint`: the PS2's locals), five raised
   (`FPSPlayer::FPSPlayer` 55% to 94% with an explicit `Creature` constructor call; the rest needs
   `Creature` as a real member; `MovePhysicsShadow` 54% to 95%, which hooked shifts ~106 pixels
   by float order). 45-50% band (33): `Action_SetPosition`, `LevelCompletionMenu` exact (a logic
   fix: it attached a submenu even when none was made), the `ConvexMesh` constructors and
   `RigidMass::GetTransform` effective; `DynoScene::AddBody` needs its callee
   `Island::AddBody` in another file (MSVC uses what a same-file callee preserves). 40-45% band
   (41, ~20 reached): `VuVec::VuVec(float *)`, `charptlFixup` exact, two raised; yield is falling
   at this level (2 exact in 20); `GUI_MoveLvlSel` keeps a dead x87 accumulator loop
   (`yy += (int)p->y`, result discarded) that ours optimises out.
Smoke test (done 2026-11-18): the hook test now plays into the first level
(`docs/running.md`, gameplay smoke test). On its first run it found that the hooked build
drew a blank level. `hook.py` had silently left 26 of 521 annotated globals bound to the
DLL's own copies: multi-dimensional arrays, function pointers, function-scope statics, and
`GLOBAL` + `STRING` marker pairs. Fixed, with a guard that stops the build if any can't be
bound.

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
      the CRT (`0x5b4a34`); `WinMainCRTStartup` is in reccmp's report ignore list.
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
      `nurndr_unk_36071c0` inside `nurndr_unk_3606ce0`'s last record (unclear). Shrinking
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
      Left: `edpartDrawCursor` (~4.7 KB), `edppDrawCursor` (~5.5 KB), `edrtlDrawRTLInfo`,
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
      `edpartDrawCursor` `0x504ff0` (4.7 KB) still a stub. The editor's menus,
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
        `pc_objects.csv` leaves out. `edppDrawCursor` (`0x50dea0`, 5 KB) is stubbed.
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

- **DirectX SDK (April 2006)**, the release that shipped `d3dx9_30.dll`. The game uses
  `ID3DXEffect`/`ID3DXEffectPool`/`ID3DXFont`, whose method layouts changed after the
  Dec 2002 SDK in `~/Downloads`. Needed once renderer code is reached; archive.org has it.

## Decisions

- 2026-09-30: GPL-3.0, so code can be ported from opensagadev/saga.
- 2026-09-30: hook-DLL approach for in-game testing before the decomp is complete.
- 2026-09-30: commits stay local (no remote yet).
- 2026-09-30: identifiers (functions, struct fields, params, locals) follow the PS2
  prototype's debug info; saga and others are code sources, not naming sources.
