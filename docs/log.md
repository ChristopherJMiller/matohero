# Pass log

The dated record of the matching passes: what each pass tried on each function, what moved it
and what was left (moved here from docs/roadmap.md on 2026-11-28, verbatim; new batches are
appended at the end of "Queue history"). Search it for a function's name before working on
it. The current queue is in docs/roadmap.md ("Next up"); the lessons are in docs/matching.md.

## Queue history (2026-11-27 to 2026-11-28)

The "Next up" entries as they stood when moved; item 2's sub-entries are the batches of
2026-11-28 (structural rewrites, polish passes, signal leads, small near functions).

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
     `RenderEllipse` (its second ring line uses `s1`/`y1`; wrong, corrected in round 3: the
     latitude-ring line uses `s0`/`h0`, by the original's frame slots); `MeshGeom::GetMinMax` lacks the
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
4. ~~`DrawDebugDraw`~~ done 2026-11-27 (66%): every function now has source. The 10 stubs
   left are 0-7-byte folded empty functions whose code already matches (`NuEmptyFolded`,
   `NuZeroFolded`, `GUIMaker::ResetBuffer`, `Geom::RayCast`...).



## 2026-11-27 passes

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
