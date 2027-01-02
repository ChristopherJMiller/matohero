# Matching notes (MSVC 7.1 SP1)

Patterns learned while matching. Check these first when a function is close but not
exact; `tools/permute.py` automates some of them.

## Floating point (x87)

- **`x*c + x*c` folds into one multiply by `2c`; the original's `fmul c; fadd st, st` is
  `x = x * c; x = x + x - 1.0f;`** (`TargetManager::Render`, 75.5% to 91.8%, with
  `VuVec t; t = *p; A = t;` hop copies, 2026-11-30).

- **When Ghidra prints the same float tail in each branch of an if/else, duplicate it per arm
  in the source.** MSVC otherwise merges our single tail. Write a ratio back into an existing
  local when the original's `fstp` goes to that local's slot (`dist = scale / dist;`), and
  copy a member to a local before comparing it (`scale = ai->mover; if (scale == 0.0f ...)`)
  when the original copies it to a stack temp (`AISysProcessCharacter`, 94.65% to exact,
  2026-11-30).

- **A float `do { } while` nested inside `if (x > c)` keeps x in st0 (`fstp st(0)`). A plain
  `while (x > c) { ... }` followed by a separate `if (n > 0)` gives the original's inverted
  test, reload and `fcom` loop-back** (`PlasmaMgr::Process`, 80.3% to exact, 2026-11-29).

- **`x /= m` after `inv = 1.0f / m` can compile to `x * inv`** (MSVC reuses the reciprocal,
  which rounds differently). A local copy of the member plus `x = x / m` keeps the original's
  real `fdiv` (`GetManifoldSphereEllipse`, 2026-11-29).

- **Source operand order doesn't set a commutative float add's operand order, or a dot
  product's grouping.**
  - In the inlined `GScnCalcBounds`, swapping all three centre adds left `ReadObjSet` and
    `ReEvalLevelOfDetail` byte-identical.
  - In `PCStencilPols`, all 8 operand orders of a 3-term dot product kept `(y + z) + x`. The
    original's `(x + y) + z` loads x before the preceding call's `add esp`, so the grouping
    follows where the first `fld` lands against the call cleanup.
  - A chained `ltime = dtime = X` compiles like two statements. It doesn't reach the
    original's `fst local; fstp member` (`NuGScnUpdate`). Answered in round 70: the original
    is `ltime += dt * tfactor; dtime = ltime;` (NuGScnUpdate exact).
  - The engine's "reorder + at most 4 instructions" functions (2026-11-29, 14 tried, 0 raised)
    were register roles, caching against reloading, and scheduling, with no source lead.

- **In a min/max update, `if (!(max > d))` and `if (!(min < d))` compile to `je` and `test ah, 5;
  jnp`; `max <= d` and `min >= d` give `jp` and `test ah, 1; jne`.** The two forms differ only
  for NaN, and the original's flag test shows which one it used
  (`ConvexMesh::Initialise`, 64% to 72%, 2026-11-29).

- **MSVC 7.1 picks a float sum's grouping itself, so check the grouping in the compiled
  code, not the source.**
  - **Alone, every source form compiles the same.** With the project's flags,
    `a0*b0 + a1*b1 + a2*b2`, two reorderings of it and `a0*b0 + (a1*b1 + a2*b2)` all compile
    to `(a2*b2 + a1*b1) + a0*b0`; `MtxMul4`'s line compiles the same flat or bracketed.
  - **Inside a function, the surrounding code changes its choice.** In `MtxMul4`, removing one
    line's brackets and moving it regrouped it. A line nobody touched (`FindBestSplineKVal`'s
    `AlongZ`) has a grouping that differs from the original's. Read the grouping off the code:
    each `fld`/`fmul` pair is a term, and each `faddp` joins the two newest.
    `tools/fgroup.py 0xADDR [...]` does this for you: it rebuilds every sum of both builds' whole
    function (not only reccmp's diff window) and gives each a verdict (`--all` lists the SAME ones
    too; `--fresh` after a rebuild).
    - `unchanged`: the sum sits in a stretch both builds share. `text`: its operands read the same
      on both sides. `mapped`: they don't (another stack slot or register), and the tool matched
      them from the code around the sums: the address of a local passed to the same call, the slot
      that receives the same value, a pointer computed the same way. It prints the operand pairs
      it used; `(offset)` marks a slot matched only by its distance from a matched one.
    - `unpaired` means UNKNOWN: the code doesn't say which operand is which. Don't settle it by
      masking the operands: `GenSplineAlreadyClosed`'s three orders all read
      `(a*a + b*b) + c*c` masked, and only one is the original's. The line's `by shape alone`
      note is the old tool's guess, not a verdict.
    - `tools/fgroup.py --batch ADDRS.txt [--detail OUT.txt]` judges many functions on one reccmp
      load, one summary line each; `tools/fgroup.py --selftest` runs its tests.
    - **`tools/nanarm.py 0xADDR [...]` checks the NaN arm of every float compare the same way.**
      It runs on fgroup's load and operand pairing. For each `fcom*`/`ftst` it finds the
      `fnstsw ax; test ah, K; jcc` that consumes it (also `and ah`/`cmp ah`, `sahf`, a consumer
      several instructions later) and works out which of less, equal, greater take the same way
      as NaN. That set does not depend on the block layout, so it is compared between the two
      builds; a compare with its operands reversed has less and greater exchanged first.
      `DIFFERENT NaN only` is a `<` against a `!(>=)`: write the form the original's jump shows.
      `DIFFERENT test differs` means equal changes arm too (`<` against `<=`). `SAME?` and
      `DIFFERENT?` are weak pairs (operands matched only with registers and stack offsets
      blanked): check them by hand. `twice`, `setcc` and `stored` consumers are listed, not
      judged. `--batch ADDRS.txt --ranked OUT.txt` gives one line per function and the
      functions with DIFFERENT compares, most first; `--selftest` runs its tests.
  - **The variant search's `bracket-sum` gains (2026-11-29) came from instruction
    scheduling.** The score rose 0.5 to 7 points in each case.
    - In `MtxMul4` and `ProcessLocatorLOS`, the old build already had the original's
      grouping and the variant broke it. Both were reverted; `MtxMul3` (same pattern,
      unchecked) too.
    - In `FindBestSplineKVal`'s `KVal`, the old and new groupings both differ from the
      original's (`(dy*SDy + dx*SDx) + dz*SDz`). That variant was kept.
    - `tools/permapply.py` now holds `bracket-sum` variants back. Apply one with
      `--allow-held` only after checking that no changed sum was already grouped as in the
      original.
  - **Any move can regroup a sum, not just `bracket-sum`.** A non-matching float function
    isn't bit-exact with the original anyway: only an exact match guarantees the same
    rounding.

- **A cast can stop constant folding.** `(float)n / 60.0f * 4096.0f` came out as one
  multiply by 68.27; the original has `fmul [1/60]` then `fmul [4096]`. Writing
  `(float)((float)n / 60.0f) * 4096.0f` keeps them apart (`pftaWait`, 79% → 100%).
- **MSVC 7.1's preprocessor substitutes a macro parameter inside a number suffix:** with
  a parameter named `f`, `60.0f` in the body became `60.0fcnt` ("bad suffix on number").
  Don't name macro parameters `f`, `l` or `u`.

- **`fld x; fld st(0); fmul st, st(1); fstp [tmp]; fstp st(0)` is an inlined helper with
  a result local** (`float result; result = f * f; return result;`): the parameter
  stays on the stack while the result goes to a temporary. A plain `return f * f;`
  inlines into the surrounding expression instead. `ReEvalLevelOfDetail`'s max was a
  macro: `fstp [tmp]; fcom [tmp]; test ah, 0x41; je; fstp st(0); fld [tmp]` for
  `r = r > v ? r : v`, where an inline function compiled its first use differently.

- **`x = a * b / c` can come out as `a / c * b`.**
  - In `ANI_Ani3ExtractAllNodeCurves`, `b` is `(float)(NumFrames - 1)`, converted once
    and kept in memory for a later compare. With `a * b / c`, MSVC divided first
    (`fdivrp`, then `fmul [b]`).
  - The original multiplies first. Two statements (`x = a * b; x /= c;`) give that
    order.

- **`return expr;` vs `val = expr; return val;` shows at the end.** With x87 leftovers
  under the result, the direct return compiles to `fstp st(1)`; going through a local
  gives `fxch st(1); fstp st(0)`. `NuAnimCurveCalcVal2` needed the direct return, and
  the same Hermite in `NuAnimCurve2CalcValEx`'s big-key case needed the local.
- **A float comparison computes its left operand first.** `NuAnimCurveCalcVal2`'s
  nearer-key test computes `time - key->time` before `next - time`. So it is written
  `atime->time - key->time > key[1].time - atime->time`; the `<` form with the operands
  swapped computed them the other way round.

- **Sums are canonicalized; products aren't.** The order of `a + b + c` terms in the
  source makes no difference, but each product's operand order shows up in the code:
  `m0->_01 * v0->x` and `v0->x * m0->_01` compile differently (nuvec matrix functions,
  sometimes mixed within one expression). The permuter flips products.
- **…except when MSVC canonicalizes them itself.** For a product of two memory
  operands off the same pointer (`T->_22 * T->_10`), flipping the source changes
  nothing; the compiler picks the order. What does change it is expression structure:
  the inline nested-determinant form of `NuMtxInvRSS` got closer than precomputed
  cofactor locals (70% → 85%), presumably because canonical order follows where a
  subexpression first appears.
- **…but grouping shows.** A four-term sum compiles the same for any term order, but
  parentheses change the evaluation order: `NuVec4MtxTransformH`'s `w, z, y, x` order
  came from `a + b + (c + d)` (83% → 100%). Several groupings give the same code.
- **…but not for `__int64`.** `now + (MAX - base)` was reassociated into
  `now - base + MAX`; the original's order came from updating in place,
  `now.QuadPart += MAX - base` (`NuTimeGetTicksPS`).
- **Parentheses stop reassociation.** `dy * 512.0f / dx` became `dy / dx * -512` with a
  negated table index; `(dy * 512.0f) / dx` matched (`fxyd` in nutrig).
- **…and constant folding.** `fov * 0.5f * 10430.378f` (or `fov / 2.0f * …`) compiles to
  one `fmul` by 5215.19; the original's two `fmul`s came from
  `(fov * 0.5f) * 10430.378f` (`NuCameraSetVPortClipMtx`).
- **Two variables with the same value: write the expression twice, not `a = b = x`.** In
  `RadarMap::Draw` the original keeps `segWidth` and `segHeight` in separate slots, filled
  from one temporary (`fstp tmp; mov eax, tmp; mov [a], eax; mov [b], eax`). That's MSVC's
  common-subexpression temporary for two identical expressions. A chained assignment (or
  `b = a`) lets copy propagation merge the variables into one slot. The same holds for the
  switch's `oneX`/`twoX` pairs (45% → 85%).
- **Small constant loops are unrolled completely.** `for (i = 0, ang = 0; i < 8; i++, ang +=
  0x2000)` filling `circlePoints` from `NU_SIN_LUT`/`NU_COS_LUT` came out as 16 straight-line
  constant-address loads, as in the original; the PS2 kept the loop.
- **`if (x) { A } else { B }` puts A first.** A `je` over the first block means the source
  tested `if (mode_3d)` with the 3D calls first. Ghidra shows it inverted.
- **A flat float sum gets reordered; a bracketed one doesn't.** Every order of
  `dv.x * dv.x + dv.y * dv.y + dv.z * dv.z` compiled to the same z, y, x sequence under
  `/Op`, where `AiRndrLine3dDbg` has z, x, y: only `dv.y * dv.y + (dv.z * dv.z + dv.x *
  dv.x)` matched (the bracket first, in its order). Without `/Op` it was 57%. Same idea in
  `FullReflect`: `-(N->x * L->x) + -(N->z * L->z) + -(N->y * L->y)` gets the order, though
  MSVC still merges the negations (90%).
- **`VuVec` assignment is a member-wise `operator=`.** The PS2's `VuVec` has user
  `operator=`s; ours (`x = v.x; y = v.y; z = v.z; w = v.w`) took `DynoRay::DynoRay` from 67%
  to 100%, `NuShadow` 74 → 100% and `EdInputContext::Update` 43 → 95%. The default copy
  schedules the stores differently. The `w` store into a local whose `w` is never read
  is dropped, so `norm = tri->Normal` copies three words.
- **A float `?:` returns through a temporary; `if`/`return` doesn't.** `return a ? x : 0.0f`
  stores the result to `[esp]` and reloads it; two `return`s each `fld` directly
  (`NewRayCastGetEmbedDist`). Which operand is loaded first follows the comparison as
  written: `0.0f > Tofi ? 0.0f : Tofi` loads `0.0` (`NewRayCastGetTOFI`, a `MAX`).
- **Virtual functions the linker folded still need a definition.** A vtable slot can point
  at another function's code: `EdControl::Process` is the exe-wide `ret 4` at `0x5292e0`,
  `EdControl::Render` the shared empty function at `0x5af030`, and
  `EdSpecialObjectNameControl::Render` is `EdSpecialObjectControl::Render` (same body, same
  member offsets). Read the slots from the vtable in `.rdata` and the PS2 sizes to tell.
  Define each one, unannotated, with a comment naming where it went: our vtables reference
  them, and without them the exe links with unresolved externals and the hook DLL doesn't
  link at all ("no original address for …").
- **A `static` function in a header is ICF-folded across the whole exe.** `NuCameraSetEx`
  calls a 64-byte matrix copy at `0x414140` with `src` in `eax` and `dst` in `ecx`; the
  same function serves ~100 call sites in game code. MSVC gives static functions register
  arguments, and a struct assignment would have been an inline `rep movsd`, so the source
  has an element-by-element copy as a `static` function in a shared header (`NuMtxCopy` in
  `numtx.h`, name ours). The marker sits in the header.
- **A local `__declspec(align(16))` matrix gives `push ebp; mov ebp, esp; and esp, -16`.**
  `NuCameraBuildClipPlanes` keeps its plane matrices in the PS2's `_VUMTX` (now a 16-byte
  aligned union in `numath/nuvu0.h`).
- **x87 operand order of sums and products (experiments 2026-11-28, build/scratch/x87order-research/):
  a sum or product is flattened (grouping and parentheses don't matter; corrected for products in round 33:
  only an unparenthesised chain of `*` and `/` is flattened, and a parenthesised subexpression keeps its
  grouping, see the Round 33 bullet); a computed value stays
  in st0; of the loads, the highest-ranked is `fld`ed and the rest become memory operands in
  descending rank. Rank, with nothing referenced yet: globals and locals in one expression,
  the last source operand first (`ga + gb` gives `fld gb; fadd ga`; `a + b + c` loads c, b, a);
  fields through one pointer, the higher offset first (source order does nothing); fields
  through two pointers, the earlier parameter's pointer first; address-taken stack locals, the
  lower address first (declaration order does nothing); stack parameters, in parameter order;
  across kinds, a global before a parameter before a field. An operand referenced earlier in
  the function (in a branch or loop too; the first reference counts, a removed dead store
  doesn't) becomes the memory operand; when both were, rank decides again. A named local
  holding a computed value is that value: products and sums of products order by creation,
  newest first. Reused deltas (`(x - c) * (x - c) + ...`) load in reverse source order and their
  squares sum in source order: named `dz, dy, dx` computed in that order and summed
  `dx*dx + dy*dy + dz*dz` give the original's loads z, y, x** (`NuWindUpdateArray`). A `.Dot()`'s
  receiver flips y and z one way and x the other, so no `Dot` form reaches every mixed order
  (`CShopRoom::Process`); a stack-local vector's components can't be reordered without an
  artificial earlier read (`WaterArc::Process`: left).
- **Several "return 1" exits share one tail only if the source has one.** With
  `if (!(or)) return 1; … if (or2) return 2; return 1;` MSVC gave the early exit its own
  epilogue and turned the end into `setne al; inc eax`; the original's
  `mov eax, 2; jnz end; mov eax, 1` came from nesting the second half in
  `if (or) { … if (!and2 && or2) return 2; } return 1;` (`NuCameraClipTestExtentsGeneric`).
- **MSVC unrolls some constant-count loops.** Of two 8-iteration outcode loops in one
  function, the one with a store through a pointer (`*min_z`) stayed a loop; the other
  was fully unrolled (the PS2 build has both as loops). The first unrolled iteration
  turned `oc[0] |= 0x20` into a plain store, since `oc` had just been zeroed.
- **A struct copy keeps stores that field assignments lose.** `NuVpUpdate` fills a local
  viewport, overwrites its first four fields later, and passes it on; the original keeps
  all six initial stores, which only `vp = *(NUPCVIEWPORT *)&vpCurrent;` reproduced
  (field-by-field assignments were dead-store-eliminated, 40% → 89%).
- **`_ftol2` doesn't clobber memory.** Globals loaded before a run of `(int)` conversions
  stay in callee-saved registers and are reused after them; which ones depends on the
  order of the later assignments (`h, w, x, y` in `NuVpUpdate`, found by permuting them).
- **MSVC knows when a static callee is read-only.** A load like `p->rooms` in a loop that
  calls a static function which only reads memory gets hoisted out of the loop (into a
  spill slot if registers are short), and later uses reuse it. In `NuPortalWhichRoom` our
  build stopped hoisting once the loop also had an indexed store into a local array and a
  `break`; the original hoists anyway (unsolved).
- **A register copy before a store suggests a chained assignment.** `mov eax, edx; mov
  [cam_plane], eax` … `mov [near_clip_plane], edx` came from
  `cam_plane.x = near_clip_plane.x = m._20;` (written the other way round, the stores
  swap; `NuPortalVisibility`, 82% → effective).
- **MSVC unrolls variable-count inner loops 4x** with a remainder loop when the body is
  small (`checkPortalVisibility`'s per-point plane test); the source is a plain loop.
- **Repeated constant stores are grouped.** A float constant stored more than once goes
  into a register, and all its stores are emitted together where its group starts;
  single stores stay `mov [mem], imm32` in source order. Which register a constant gets
  shows where its first use was: in `NuCameraCreate`, zero in `ecx` (loaded before
  `1.0f` in `eax`) and zero stores interleaved with the immediates meant a zero store
  came before the `scale` stores in the source. Variants were compiled as hundreds of
  functions in one file (one `cl` run) and ranked by their store sequences.
- **A local vs. the same expression inline changes term order**, even when the asm
  evaluates it at the same point. `NuPlnLine3` with `dot = …; dist = … / dot;` was 76%;
  inlining the dot product into the division made it an effective match (96%).
- **A call result kept on the x87 stack and popped later (`fstp st(0)`) was a local.**
  `fld 1.0; fdiv st, st(1)` … `fstp st(0)` is `d1 = NuVecMag(&v1); … 1.0f / d1`;
  `1.0f / NuVecMag(&v1)` gives `fdivr [1.0]` (`NuInfiniteLineToPointDistSqrEx`).
- **`fxch; fdiv st, st(1); fxch; fstp st(0)` at the end is a store before the return.**
  `v /= sign; return v;` gives it; `return v / sign;` gives `fdivp` (`NuAToF`).
- **…including inside `MIN`/`MAX`.** `MIN(x + r, 1.0f)` compares the sum against memory
  (`fcom [1.0]`); the original's `fld [1.0]; fcomp st(1)` was `MIN(1.0f, x + r)`
  (`NuPadRead`'s d-pad ramps, 90% → 100%).
- **Comparison operand order is visible too.** `pow_x[n] == x` loads `x` first, and
  `x == pow_x[n]` loads `pow_x[n]` first (`NuPow`). The permuter flips these.
- **Early returns keep their own epilogue.** `if (a) return 0; if (b) return 0;`
  compiles to two returns; `if (a || b) return 0;` shares one (`NuFParInterpretWord`).
  Likewise `if (x) {…return…} else { return 0; }` vs. a leading `if (!x) return 0;`
  decides where the zero return lands (`NuFParGetInt`).
- **Registers pushed before an early `return 0` mean the source had no early return.**
  MSVC shrink-wraps early returns (they leave before the pushes); the original's
  functions often push first and jump to one shared `xor eax, eax` tail, which comes from
  wrapping the body in `if (ok) { … }` and returning 0 at the end (`NuDatFileOpen` 69% →
  97%). Two failure cases sharing one cleanup statement can be a single condition:
  `if (f == -1 || (ix = Find(…)) < 0) datfiles[f].used = 0;`.
- **A condition evaluated twice is a macro.** `NuDatFileRead` computes a clamp with
  `sets/dec/and`, then re-tests the sign in the other branch: `MIN(size, MAX(0, rem))`
  with function-like macros expanding their arguments twice.
- **Branch order follows the `if`.** `test ah, 1; jne` comes from
  `if (x >= 0.0f) {…} else {…}`, while `if (x < 0.0f)` gives `test ah, 5; jp`
  (`NuASin`).
- The float-to-int helper the original calls at `0x5b4d0c` is `_ftol2` (Ghidra's
  function ID calls it `__ftol`). It's named for reccmp in `src/library.h`.
- `sin`/`log`/`exp` compile to inline x87 (`fsin`, `fyl2x`, `f2xm1`…) under `/Oi`,
  which `/O2` implies.
- **`fstp qword [esp]; call; fild` in our code is a missing prototype.** With
  `nufloat.h` not included, `NuFabs(x)` became an implicit `int NuFabs()`: the float went
  out as a `double` and the result came back as an `int` (`NuDisplayListUpdateSpecial`,
  30% until the include was added).
- **A vector op is one statement per component and step.** `NuDisplayListUpdateSpecial`
  computes the half-extents and centre of a box. The original does all three
  subtractions (or additions) first, then the three scales, keeping some components on
  the x87 stack. That came from `e.x = max.x - min.x; …; e.x *= 0.5f; …`, i.e. the PS2's
  VU0 sub/scale pair written out (56% → 79%). `(max.x - min.x) * 0.5f` per component
  interleaved them.

- **gameapi is built with `/Op`.** Its int→float conversions go through memory
  (`mov [t], ecx; fild [t]; fstp [t]; fld [t]`), and it keeps `fdiv` by constants. Without
  `/Op`, MSVC uses a plain `fild; fmul` and turns the division into a reciprocal multiply
  (audio.c's `SetMusicVolume`, `PlayMusic`). The engine (`nu2api`) isn't built with it.

- **Under `/Od`, local variables' stack slots follow their names, not their declarations.**
  Slots are handed out in the compiler's symbol-table order: a hash table of 16 buckets,
  walked bucket by bucket; within a bucket the latest-declared name comes first. Which
  bucket a name hashes to is fixed, so `i` < `active` < `record` < `which` < `axisIndex`
  (all different buckets) in every function, while `tmp`, `step` and `idx` share one and
  follow declaration order backwards. `this` gets the last slot. `tools/odrank.py names...`
  prints an order; `tools/odrank.py --fit 0xADDR --apply` reads our slots from the
  object's CodeView records, pairs them with the original's through reccmp's diff, and
  renames locals (as few as it can) and reorders the leading declarations to match.
  `AssignBinding` 68% → 100%, `BindPreferredConfig` 74% → 100%, `TranslateBindings` 70% →
  96% and `SampleDevice` 62% → 97% that way. The names can read oddly; the function's
  comment says so. Part 1's odd names (`z`, `my`, `btn`, `l`, `g`) came from trial runs.
- **The `/Od` files are built `/Ob0` too.** `/Ob1` from the common flags survives `/Od`,
  and MSVC then inlines the compiler-generated scalar deleting destructor at a `delete`;
  the original calls it (`NuKeyboardOwner::Shutdown`, then the destructor itself at
  `0x579f20` matched as `SYNTHETIC`). No other `nuwin32` function changed.
- **Unoptimised code keeps dead stores.** `PollKeyboard` sets a local to 0 that nothing
  reads, and calls whose results it ignores still return into nothing while others are
  stored to `result`: keep each as written.
- **saga-pc's layouts are a later game's.** Its `NuKeyboardOwner` matches Bionicle's only
  through `+0x1c`; from `+0x20` Bionicle has keyboard, `IDirectInput8`, mouse, mouse axes,
  buttons, cooperative mode. Check a borrowed layout against Bionicle's own code.
- **`T arr[N] = {0};` is `mov [arr], 0; rep stosd; stosw` and pushes `edi`; declare it in
  the block that uses it.** `PcCheckGamePermissions` declares its path buffer, BSTR and
  message strings in the blocks that use them: block locals go below the function's, and
  within a block the hash rule orders them (`odrank.ranks` on just the block's names;
  `--fit`'s whole-function model mis-renames them).
- **Callee-saved registers go esi, edi, ebx, ebp, in that order, to the variables ranked by
  weighted use count, heaviest first; declaration order, parameter vs local and pointer vs int
  don't matter.** A use counts 1 in straight-line code (push, compare, base address, store
  alike), 0.5 inside an `if`/`else` arm, about 2 anywhere in a loop (nesting doesn't multiply
  it; corrected in round 72, below: it does); dead uses don't count; a variable used once gets no callee-saved register; ties go to
  the first use in emitted order (call arguments push right to left). A strength-reduced loop
  pointer counts in every loop that uses it. To move a variable's register, add, remove or
  move (into/out of a loop or `if`) a real use of it or its rivals (`fnAudioSample`'s f/p
  rotation is one use apart; unsolved because the original's extra use leaves no code).
  **Measured in round 72** (build/scratch/r72-experiments/r10.py and others): a use in an `if` or `else` arm
  weighs about 0.58, not 0.5; in an `if` inside an `if` about 0.33-0.4; in a `for` body 1.0-1.17; in an `if`
  in a loop 1.33-1.5; in a loop in a loop 2.7-3.3, so nesting does multiply. A computed local's definition
  counts as one use; a stack parameter's load does not. A local whose whole life is inside one `if` arm is not
  discounted and gets a block-local save (`push reg ... pop reg` inside the block): a block-local save in the
  original marks a value live only in that block and across a call there. Live-range length does not matter
  in straight-line code. No single formula fits the arm and block-local tables yet.
- **Applying the register rule: a loop index initialised at entry (`int i = 0;`) can outrank a
  parameter; moving `i = 0` into the `if` arm that holds the loop halves that use's weight**
  (`Action_FaceOpponent` 86% to exact). A value updated in place (`Column = id / 1000; ...;
  Column -= 500;`) keeps the temporary's register; a fresh expression takes a new one and
  rotates the rest (`RadarMap::BGLoadMapSegment` 91% to 98%).
- **Of the locals our source has and the PS2 doesn't, drop only pointer aliases (`oai`, `pMtx`):
  dropping a value temporary (`mask`, `sx`/`sy`, `State`, `invVol`, `Row1`) lowered the score 13
  times in 24, because the original kept that value too; renaming a local to the PS2's name
  never changes the code.** `pMtx = &a; goto draw;` before a shared call is a pointer alias:
  call in each arm instead (`WeaponManager::RenderBullets` 97% to exact).
- **Call stack cleanup (experiments 2026-11-28, build/scratch/callsched-research/): consecutive
  cdecl calls with no control-flow edge between them share one deferred `add esp`. Register
  arithmetic, constant or pointer stores, loads of other slots, an int result passed on, and a
  float result's `fstp` don't flush it; a conditional branch (it lands after the condition's
  load, before `test`/`jcc`), the end of an if/else arm (each arm pops before the join) and a
  loop back edge do. `f(g(x))` flushes the inner call's cleanup at once; a local holding `g(x)`
  merges it. `pop ecx` replaces `add esp, 4` only for a 4-byte cleanup after a call with a void
  or float result in the last block in layout (8 bytes is always `add esp, 8`; an int or
  pointer result always `add esp, 4`). `return g(a, b)` passing the caller's own parameters in
  order is `jmp g`.** Not steerable from source: where x87 code fills around a deferred `add esp`
  (`fcomp` before or after it: `AISysCheckAntinode_Rectangle`; `CalcFrameTimes`' every-8th
  displacement), and `lea`/`push` order after a call (`GenDebIndexRadialStar` showed both
  orders for one source shape). `NuVecDist`, `NuVecXZDist`, `NuPowFast` end `call; add esp, 4;
  ret` in the original against our `pop ecx; ret`. That is a real codegen difference, and the
  diff hides it: reccmp reads the original only over our length (confirmed 2026-11-29 by
  disassembly; see reccmp limits).
- **A loop on a field the original keeps in st0 (one `fstp` at a shared tail) works on the field
  directly; a `float t = field; ..; field = t;` copy round-trips through memory and breaks the
  tail merge** (`charbaseUpdateInst` 44% to 49%). **A compare hoisted above a branch (`fld a; fcomp
  b` before `cmp word, -1; je`) needs the identical form in both arms** (same). **A `je` over the
  first block with the far block falling into a shared tail is `if (x != 0) {A} else {B}`**
  (`TerrainCharacter::Move` +3.2). **Scale into locals first and by the clamp after when the
  original does (`ax = dv.x*s` .. then `ax*push`), not `x*s*push` in one expression** (same:
  frame exact). **`const VuVec &r = (a.*pAdd)(b)` uses the return buffer in place; `VuVec r =`
  copies it again** (same). **A frame hundreds of bytes short with an unreferenced block above
  the original's topmost slot is a local whose uses were optimised away; an unused local array
  adds no frame bytes in our build** (`PCStencilCylinder`, `PCStencilEllipsoid`: 432 bytes).
- **Slot ties between equal-ranked temporaries are not steerable:** in `FindNearestRTL` the tied
  slots are unnamed CSE temporaries of an unrolled loop; one of eight copies is permuted, stable
  under operand order, declaration order, names (none: they're temporaries) and comparison form;
  named locals to force the order cost frame size (99% to 76%). Treat a permutation-only
  near-miss of this kind as residue (the counting rule R6 accepts it when the code is otherwise
  identical and the permutation is one consistent bijection).
- **When both arms call the same function and the original has two calls, write two calls; a
  merged call through locals (`HaloOff`/`HaloIdx`) costs points** (`PickupManager::Render` +3).
  **`d = *(VuVec *)&m[3]; d.x -= p.x; ..` copies through integer registers; `d.x = m[3][0] - p.x;
  ..; d.w = m[3][3];` loads the floats directly** (`GUI_DrawHealthBar` +1.4). **`fcom; test ah,
  0x41; je` with the value kept is `if (!(x > 0))`; `if (x <= 0)` gives `jp`** (`Action_RoodakaMove`).
  **Local declaration order doesn't set stack slot order; only what is live across calls does**
  (`Creature::RoodakaMove`, `BulletComplexMove`, `MeshGeom::SphereCast`: 24 orders identical).
- **One shared `x = 0; continue;` block that two tests jump to is `goto label;` from the first
  test, with the label inside the second test's block** (`PCStencilBuild` to effective).
  **`a.AddFwd(b)` against `b.AddFwd(a)` decides which operand the x87 add loads first**
  (`EllipseCast` +1.4). **A linked-list append the original does as `tail = x; if (head == 0)
  head = x; count++` (the `inc [mem]` form) puts the tail store first** (`xCutscene`). **A size
  expression used twice (a pointer bump and a `memset`) is one local in the original**
  (`FindContextMovement`). **Check a debug-flag field's offset in the diff, not its name**
  (`InterpretPad` read `+0x6c` where the original reads `GameDebug.Enabled` at `+8`).
  **A smoke-route wait must count a function whose caller is still unhooked: once its caller
  matches, a callee is called inside our DLL and the trace never rises** (`ProcessShelfMove`).
- **An index the original keeps in a register across uses is incremented once and reused
  (`MaxIndex++; .. i <= MaxIndex; j = MaxIndex + 1`), not recomputed as `MaxIndex + 1`,
  `MaxIndex + 2`** (`EndPointList::AddInterval` to exact). **A loop over a list local uses a
  separate cursor (`A = Agents; while (A) { NextA = A->Next; ..; A = NextA; }`)** (`UpdateIslands`
  24% to 99%). **A pointer local held across calls takes a callee-saved register; writing the
  indexing out at each use lets the compiler spill the CSE'd pointer as the original does**
  (`CompoundGeom::GetInertiaTensor` 32% to 79%). **A `float val` assigned in both arms and stored
  once after the if/else shares the store; per-arm stores duplicate it** (`NuHGobjEvalDwa2`).
  **`v = -v` through the inlined `operator-()` leaves an extra temporary; `v = VuVec(-v.x, -v.y,
  -v.z)` removes them** (`GjkConvex::TimeOfImpact` +12). **Scope a scripted text replacement to
  the function's slice of the file** (a worker's replace hit another function).
- **Locals live across a call are assigned before it in source order to get callee-saved
  registers** (`FindNearestBreak` 16% to 65%: `before = start; after = start;` before
  `NuStrLen`). **A lerp the original strength-reduces into separate accumulators is written
  `n*(256-lp) + f*lp`, not `(n<<8) - lp*n + lp*f` (folded into one delta)** (`FogPalCalc` 9% to
  49%). **Switch case order in the source sets where merged identical case blocks land: try
  reversing the case lists when only layout differs** (`RadarManager::AddBlip` +7).
- **`a.Dot(b)` loads the argument `b` first: where the original's first `fld` addresses the edge
  vector, write `Simplex[a].Dot(Edge)`** (`GjkSimplex::ComputeDeterminants`: 20 calls flipped,
  +13). **A hoisted `M = &obj->Transform->m[0][0]` local changes the slots; read it at each use
  if the original reloads it** (`GetManifoldBoxEllipse` +7). **`r = x > z ? x : z` gives `test ah,
  0x41; jne`; `r = z; if (z < x) r = x;` gives `test ah, 5; jp`** (`CreateShape`).
- **Read the PS2's branch skeleton, not just its locals: a sentinel (`RequiredSlot = -1`) tested
  later lets the PC compiler thread constants into the original's layout** (`ProcessCharacters`
  32% to 91%). **Check the original's index arithmetic before assuming a stride: an `inc ebx`
  counter used as `[ebx*2+4]` is `Indeces[i+2]`, not `i*3+2`** (`MeshGeom::SphereCast`, the
  original's bug reproduced). **A pointer local into a table of structs (`fx = &pc_effects[i]`)
  makes the original's `add eax, table; mov ecx, [eax]` form; repeating the indexing folds it**
  (`PCRndrDrawItemInstanced` +19). **A value assigned only inside a loop and tested after it,
  where the original's zero-iteration path returns directly, wants an initial value**
  (`GetBoomerangTarget`).
- **A frame two vectors smaller with a few spilled floats means the original's temporaries are
  float locals, not `VuVec`s** (`Camera::CalcPlayerCamera`: `rx`, `ry` read back by later
  statements; frame 0x48 to 0x28). **A `movaps`/`sqrtss` sequence where ours calls
  `VuVec::Magnitude` is the method expanded in place: `VU_MAGNITUDE(v, fMag)`** (same, +16).
- **A `dec eax; je` chain whose cases each push their own constants is a `switch` with the whole
  call written in each case; the compiler tail-merges the shared pushes. A `?:` for the arguments
  gives `setne` arithmetic** (`PCShaderCreateD3DShaders` to exact). **STRING markers need one
  literal per line with the marker directly above; a marker before a `switch` containing the
  literal drops the function from the report** (same). **`a[i] = Create(); if (a[i]) a[i]->f[j]
  = ..` strength-reduces `&a[i]` (frame +4): write `p = Create(); a[i] = p; if (p) p->f[j] = ..`**
  (`NuHGobjEvalDwaBlend2` to exact). **Signedness comes from the original's code: `movzx` where
  ours has `movsx` means the original declared it unsigned** (`ANI_SimpleAni3PlayerV4Joint`'s
  `CurveSetFlag`; not "the PS2's char is unsigned": MIPS gcc's plain char is signed).
  **`fld P; fcomp bound; test ah, 1; jne` is `P >= bound`; `test ah, 0x41; jp` is `P <= bound`**
  (`GetTrisNearVerticalLine`). **Member-array stores through a function-level pointer local make
  MSVC reload `this->field` after them, as the original does** (`Creature::EvalAnimRoot` 48% to 92%).
- **A callee the original calls with more cdecl arguments than it reads is declared with them all
  (unused parameters): the caller's pushes match** (`NuGHGCreateTextures`/`Buffers`; `NuGHGFixup`
  +2.7). **Three x87 results stored z, x, y are three float locals stored in that order; direct
  `Out.x = ..` stores reload the matrix after each (aliasing)** (`ConvexMesh::SupportFeature`).
  **Stores of one register 0x24 apart are a `NUVTX_TC1 p[2]` local's fields** (`edrtlDrawLight`).
- **A comparison's operand order can matter even for integers: `2 <= v->version` is what makes
  `instNuGCutSceneUpdate` exact (`v->version >= 2` gives 99.65%).** So test before normalising a
  variant search's flips; most are ties it kept (`NULL == p` and `!(0 < n)` in `levelmgr.cpp`
  went back to `p == NULL` and `n <= 0` at no cost).
- **A shared tail written through locals (`nx = pts[0]; ..; AddVtx2d(nx, ny); End2d();`) adds
  references that move those locals' slots and registers: write the closing calls in each branch
  and let the compiler merge them** (`GUIMaker::DrawBox` to exact). **An argument the original
  computes into a call temporary is an expression in the call, not stored back into a local**
  (same). **A `rep movs` signal can be a `memcpy` the original does field by field** (`NuGHGFixup`
  34% to 91%). **A clamp compiled `fcom [hi]; ..; fld st0 / fld hi` is `t = x > hi ? hi : x;
  if (t < lo) x = lo; else if (x > hi) x = hi;`** (`SolveConstraints`). **Two arms ending in the
  same conversion and update merge into a `do { if/else if/else break; .. } while (0)` with one
  update, freeing a callee-saved register** (`GUIText::Draw`).
- **A global the original reads into a register right before a loop is a source local**
  (`ProcessMasks`: `Max = MaskCount;`, 41% to 97% with the arm fixes). **`[ecx + 0x1f0c]` with a
  full offset where ours folds part into the `lea` means no element-pointer local: index the
  array directly** (same). **A local the PS2 lacks (`Push = c ? a : a + k; f(Push)`) is an
  if/else of two calls sharing the call tail** (`DebugSimpleTerrCast`). **Don't change a
  local's type from the PS2's to steer codegen** (a `short Depth` for an `int` gained 1.9;
  reverted).
- **Field reads at a different offset through another register are often the original holding
  `&obj.field` in a callee-saved register (the pointer is also a call argument): `const T *p =
  &obj.field;` and read through it** (`DynoTri::RayCast`, to effective: `[ebx+4]` against our
  `[edi+0x14]`, not another vertex). **A `push 0` on our side only may be one push the original
  hoists above a branch and shares between calls, not an extra argument** (`CShopRoom::Buy`).
- **`call <OFFSETnn>` to 0x414140 is the ICF-folded header-static `NuMtxCopy`, not an unannotated
  callee** (`HoldWeaponTwoHands`, `ButtonWall::Render`; since 2026-12-22 our exe folds the copies too and
  reccmp names the call `NuMtxCopy`). **A static the original calls with its
  arguments in eax/ecx/edx (a custom convention MSVC 7.1 uses only under whole-program
  optimisation) can't be matched** (`MtxAdd`). **A 1-bit field the original tests by loading
  its whole dword (`mov ecx, [+0xf20]; test cl, cl; jns`) against our byte load took no source
  form** (`CreatureManager::RemoveCreature`). **`tools/permute.py` finds sum-order and
  declaration-order wins hand passes miss** (`GjkRayCast` +1, `BezierLinePos` +1.2).
- **A trailing `ret`/`pop` that reccmp shows on our side only is usually not a code difference:
  reccmp reads the original over our function's size, so when ours is shorter the original's
  last instruction is cut off** (`Agent::AddConstraints`: ours 0x5e bytes, the original 0x60, its
  `ret 4` at 0x5a9c5d dropped from the diff). Of the 2026-11-28 near list, 40 functions showed
  this; the real lead is the other instruction (usually a register move the original has).
- **A PS2 local the source reuses for two values is two locals in the original; splitting them
  frees a slot for an inlined helper's temporary** (`AddFiniteShotDebrisEffect2`: frame exact).
  **`VuVec v = dv;` makes a hidden temporary plus the copy; `VuVec v; v = dv;` doesn't**
  (`ProcessNodeLOS`, frame -0x10). **When one arm of an if/else-if ends in an early return, try
  the other arm first** (`Action_HideFromPlayer`: `if (node != NULL) {..} else ..`, 65% to 84%).
- **A C math call on a float picks this CRT's `float floor(float)` overload; the original's
  `_floor` needs `floor((double)x)`** (`FloorF` to exact). **An unannotated callee shows as
  `<OFFSET>`: decode the original's call target and add a LIBRARY marker with our name**
  (`vector::_Insert_n`'s STL callees, `operator delete[]`: three functions exact). **A scalar
  deleting destructor that calls the base destructor directly in the original: define the empty
  base destructor `__inline` in its header (with its marker), visible to every object**
  (`SplineEditor`, `PropertyTool`, `RigidHelper`). **`fld 1.0; fcomp [x]; test ah, 0x41; jne
  keep; store 1.0` is `MAX(1.0f, x)`: check the jump polarity before writing MIN**
  (`eduiMenuProcess`, a logic fix). **Early returns shrink-wrap the callee-saved pushes; a
  nested `if (pad)` or `goto done` pushes everything up front** (same, +4.5). **Extra stores in
  an arm whose `je` jumps back into a shared tail are ours alone** (`edrtlProcFog`).
- **Check an end-of-table bound by arithmetic: base + field offset + n * stride** (the
  character table: `0x63a7c0 + 6 * 0x690`, `+ 0x260` for a field pointer; `LoadAll` looped 7
  times). **For data-reference audits, compare the per-function multiset of resolved addresses
  (original-only against ours-only), not same-position pairs: reordering swamps the pairs**
  (the operand-name scan, 2026-11-28). **reccmp's `X+off` against another name with the same
  encoded value is the same reference: check the bytes** (`fnAudioSample`'s `sfx_filename-0x40`).
- **A table entry the original loads early into a callee-saved register with its own frame slot
  is a named local assigned just before the first call that uses it** (`EmitProgram`: `const
  char *type_name = shader_type_names[n->type];`, 75% to exact). **Write if/else with the
  original's fall-through arm as the true arm; `!cond` swaps the layout** (same). **A clamp
  the original computes in the temp slot is one expression: `s = MIN(1.0f, a * b * c + s)`; a
  local for the sum adds a store** (`eduicbProcessColourPick` to exact).
- **A float the original keeps on the x87 stack and pops later (`fld st(0); fmul st(1); ..;
  fstp st(0)`) is a named local (`float r = ray.Radius;`); compute `rr = -(r * r)` before
  unrelated stores to keep the `fchs`** (`KdTerrain::SphereCast` to exact). **A loop index read
  from a `char` field needs its own `char` local for byte compares** (`edrtlDrawRTLInfo` +8).
  **Globals in an `&`/`|` chain load last operand first** (`NuCameraClipTestExtents`).
  **`return c ? 2 : 1;` gives `setne; inc`; `(c != 0) + 1` gives `neg; sbb; neg`** (same).
  **A by-value push of a local built from constants folds to immediates; `t = member; t.x =
  ..;` keeps the member loads** (`GUIMaker::GUIMaker` +4).
- **A `?:` call argument the original compiles as duplicated pushes per arm is an if/else of two
  calls** (`FaceResidentManager::LookAt` 80% to 93%). **A `dec eax; je` chain is a `switch`**
  (`Action_SetMessage`). **A long block the original lays out first may be the `else` of the
  test: write `if (!flag) {that block} else {..}`** (same, +10). **`c += NuStrLen(s) + 1; f(c)`
  gives `lea esi, [esi+eax+1]`; `c += len; f(c + 1)` gives add, inc** (same, to exact).
  **A lerp the original computes as deltas first is `Delta = b - a; Delta *= t; r = Delta + a`**
  (`Camera::Process` 81% to 97%). **Two bit-field stores merge into one `and/shl/or` only in the
  original's order** (`ResetShootable`). **An `int` argument built in `dl` and widened is
  `(bool)(expr)`** (same). **A twin's fixes may work only together: test combinations**
  (`DefaultAttack`: each alone lost, both gained 14). **Small functions convert best: 3 of 16
  at 80-94% went exact in one quick pass** (`charsfxAdd`: the element pointer taken after the
  stores; `RenderASTName`: a member pointer local; `edgraClumpPlace`: `a + (b - c)`).
  **A float the original saves with `fst` and stores back with an integer `mov` is a real local:
  check the stored value is the saved one** (`Action_SpinAround`'s logic fix).
- **A value stored once at an if/else merge point is `if (g == -1) x = f(); else x = g;`; `x = g;
  if (x == -1) x = f();` stores in both arms** (`NuDisplayListRndrSpecial` +1.1). **A call the
  original makes before an outer call's constant pushes is in a local first** (`TriggerShootable`:
  `int flags = NuRandInt();`). **`VuVec t; t = *p;` loads floats where `VuVec t = *p;` copies
  dwords** (`ProcessTarget` +1.2). **A byte store then a dword reload of one slot, passed to a
  `char` parameter, is `*(char *)&intlocal = 1; f(intlocal);`** (`ParseDeclaration`).
- **A shift-up loop the original compiles as one pointer with `[eax-8]` is `for (k = n; k > from;
  k--) a[k] = a[k-1];`, not a two-pointer do-while** (`cropToCircle2`). **An inner loop MSVC
  unrolled that the original keeps: `t = 0; do {..; t++;} while (t < 3);` and a non-const mask
  array** (`ANI_SimpleAni3PlayerV4Joint_Blend`). **`movzx; cmp eax, 0x10` on a `u16` element
  needs an `unsigned int` local; `*p++ < 16` compares 16-bit** (same). **A helper's comparison
  operand order carries to every call site** (`NearCoord`: `a > b`, +3 points).
  **`if (a < 0) a = 0;` gives `test ah, 5; jp`; `if (a >= 0) return; a = 0;` gives `test ah, 1`**
  (`Action_GoToLocator`'s timer).
- **An unread store (`v1.w = 1.0f` between two norm calls) can be what gives the original's whole
  slot layout** (`Creature::SweepAttack` 77% to 98.4% effective). **A PS2 inlined helper's result
  assigned to a local is two hops: a `__forceinline` helper returning its local** (`SweepAttack`'s
  `FirePos`). **Compute all three components, then zero `y`, when the original does** (`v1`/`v2`).
  **A twin isn't proof: test each shape on it** (`DefaultAttack` lost 14 points from the same
  `Left = Dir` removal). **`(x*x + y*y) + z*z` through an inline dot helper loads x, y, z; a flat
  or `x + (y+z)` sum loads x, z, y** (`ProcessAutoLook`).
- **Before reading a differing `or`/`and`/`test` immediate as a wrong field, count the immediates
  over the whole function per side: arm-reordered tests, a register form against a memory form,
  and two clears merged into one mask are the same bits** (`Action_GoToLocator`, `InterpretPad`).
  **A wider clear mask than the original's means an extra clear statement: drop the redundant one**
  (`charbaseSetAnim`: `hold_at_end = 0` cleared twice).
- **A colour block the original writes `if (flag) {A} else {B}` isn't "set B, then override with A"**
  (`APIMenuDrawMemCardSlots` 83% to 98%). **An inline helper's own local vector costs a frame slot:
  pass the caller's vector when the original reuses one** (`AIRowStep`, `RowMoveWander` frame
  exact). **A field the original tests as a memory compare but also passes as an argument: read
  the test through another path (`special->special_obj->f`) so it isn't CSE'd into a register**
  (`NuDisplayListRndrSpecial` 80% to 88%).
- **Check a bit-field store's immediate against the original (`or eax, 0x20080`): a different bit
  is a different field, a logic bug** (`Creature::Creature`: `Critter`, not `NoLineSightReq`).
  **Verify store targets by offset, not by name** (`Action_MoveToLocator`: +0xda0 is
  `ContextStage`, not `CPad.attacks`). **`*(VuVecData *)&local = global;` (a dword struct copy)
  stops the compiler forwarding later reads to the global** (`SilverCanisters::SubProcess` +5.7).
  **Twelve inline moves restoring three matrix rows are three `VuVec` assignments; an `int[12]`
  struct gives `rep movsd`** (`FPSPlayer::Terrain` +8). **A five-pass loop the original keeps
  rolled with `jl` is `i = 0; do {..; i++;} while (i < 5);`.** **`x % n` the original compiles
  `xor edx, edx; div` is unsigned.**
- **A byte-field test the original compiles `movzx eax, byte [..]; dec eax; jne` is a one-case
  `switch (x) { case 1: ..; break; }`; `if (x == 1)` gives `cmp byte, 1`** (`AISysLoadPakFile`
  98% to exact). **A PS2 local pair the original keeps in a scratch vector's slots is that
  vector's fields** (`PreparingForSpecialMove`'s `dx`/`dz` = `dp.x`/`dp.z`). **An x87 mix across
  a `Dot` can be spelled term by term (`a.z*b.z + a.y*b.y + b.x*a.x`): a product's operand order
  does flip the load when the operands aren't earlier-referenced locals** (`CShopRoom::Process`).
- **A region test compiled `jp`/`jne`/`jp` is `if (v <= 0 && a >= 0 && b <= 0) {body} else ..`, body
  first; the `||` of the negations gives `je`/`jnp`** (`ClosestPointOnTriangle` 64% to 67%).
  **Two arms storing the same field are a ternary when the original has one shared store**
  (`RowMoveTowards`).
- **A float compare the original tests `test ah, 5; jp` is a strict `<` with equality in the else
  arm: check what our `>` does on equality** (`AIFollowPathAwayFromDestination`, a logic fix).
  **A clamp whose else arm copies the variable onto itself goes through a named result:
  `r = a > b ? a : b; x = r;`** (`edrtlProcRTL`). **Stores in an early-return arm the original
  doesn't make, because its `je` jumps back into an earlier shared tail, are ours alone: drop
  them** (`edrtlProcRTL`, a logic fix). **A position the original keeps in scalar slots and on
  the x87 stack is float locals filled by chained assignment `p0x = t.x = expr;`, not a vector
  copy** (`PCRndrDrawItemFaceOn` 58% to 67%). **`goto fail` to a trailing `return 0` puts the
  first `return 0` epilogue early; nest the checks so the single `return 0` is last**
  (`PreparingForSpecialMove`). **A PS2 local ours merged into another (`jump_range` beside `r`)
  is separate** (same, 87% to 93%).
- **A search loop that stores `&arr[j]` after a call keeps a pointer local across the call**
  (`AISysLoadPakFile` 66% to 81%); **`cmp ver, N; jle default` is `if (version > N) {read}
  else {defaults}`, read arm first** (same, to 98%). **`do { .. } while (state != SENTINEL)` with
  `state = c ? 12 : SENTINEL` gives `neg; sbb; and; add` and constant-state `continue`s fold to
  direct jumps; a `goto` to a reset label pushed an arm out of line where `kind = 4; continue;`
  didn't** (`ParseDeclaration` 70% to 89%). **One fewer call to an inline helper than ours: two
  arms share one call site (a label before it, a `goto` from the other arm)**
  (`DebrisProcessControlChunks` 71% to 81%). **A reference local bound to a field computes its
  address at the declaration: declare it after the early returns** (`Action_RoodakaMove`). **A
  float literal one ulp off the original's is a different literal (`0.010000001f`)** (same).
  **`vMax = VuVec(r, r, r)` goes through a temporary and a copy, `vMax.Set(r, r, r)` doesn't:
  pick the one the original shows** (`ManageAICreatures`).
- **A local copy of a field the PS2 doesn't list is usually the PS2's own local initialised from the
  field: write that first** (`FPSPlayer::ProcessTarget` 79% to 85%: `NextTargetId =
  CurrentTargetId;`). **A helper the PS2 shows as inlined locals in one place and the PC also
  calls out of line is one `__inline` function** (`CopyStringAt` in `GameSystem::Process`, 68% to
  76%). **An object array constructed at its declaration puts the `eh vector constructor` call
  there: scalar stores the original makes before it come before the declaration**
  (`GUI_DrawTextTicker`).
- **Read a field where the original reads it (`mov ecx, [edi]` with edi = `pathinfo`), not a
  parameter copy holding the same value: it changes the register assignment, not just a load**
  (`AISysGetPathPos` 78% to 92%, then 97.7% with statement orders). **An address-taken scalar the
  PS2 declares in a block belongs in that block: at function level it costs a slot**
  (`FPSPlayer::ProcessMove` frame +0x10 to 0, 58% to 63%). **Arms ending `Flag = expr; Win = X;`
  get tail-merged; the original's unmerged arms assign the flag before the window**
  (`MapRoomStuff::Process` 59% to 67%). **A PS2 `Temp` the original writes through a call and
  copies four words from is real; with `SubFwd` initialisers for the deltas the frame and the
  code both line up** (`GjkSimplex::penDepth` 58% to 80%: either change alone lost).
- **A by-value `VuVec` return the original builds straight into its destination (`lea reg, [dest];
  push reg; call`, no copy after) is `dest.VuVec::VuVec(f());`; `dest = f();` makes a temporary
  and copies it** (`FindDodgeLocation` 92% to exact, `pos[0]`; `Action_StrafeAttack2` 60% to
  63%; `Creature::GetFootMtx`). **Check the original at each site first: where it copies from a
  temporary, the in-place form loses** (`GjkSimplex::penDepth` 58% to 44%, `Action_FollowSpline`,
  `RoodakaMove`).
- **`Name = c ? a : b; f(dst, Name)` merges the arms into one register; the original's
  `push a; push dst; jmp; push b; push dst; call` is `f(dst, a)` in each arm**
  (`ButtonWall::Process` 84% to 93%). **A variable assigned twice may be two variables in the
  original: a separate one zeroed at entry and read back from the stack** (`DebrisProcessGeneration`
  `timeoff`/`birthoff`, a logic fix; `edppSaveEffects`' `numinst`). **A pointer select
  (`lea edi, [Hit]`, then `mov edi, v010` when `y > F`) shows which arm is the default: an inverted
  one is a logic bug** (`PickupManager::Process`). **`fp = NULL; if (c) {.. return ..; fp = f();}
  return fp;` keeps NULL in a callee-saved register for the push and the return**
  (`AIScriptOpenFile` 72% to 96%). **An address-taken scalar used in one block can be block-local,
  sharing a sibling's slot** (`EdClass::Serialise`).
- **Check every switch case's end against the original's `jmp`: a missing `break` falls into the
  next case** (`CShopRoom::Process` case 7, a logic fix). **A signed 1-bit field reads -1:
  where the original reads a flag with `and`/`shl` (no `sar`), the field is unsigned**
  (`GUIImage::clamped`, a logic fix). **`v *= 3; v += w;` keeps the three products on the x87
  stack before the adds; `v * 2.0f` gives `fadd st, st`** (`Creature::Render` exact). **A value
  only passed along through a local (`fov = DAT; .. = fov`) adds a spill: write the expression
  into each arm; `(float)(x * 0.75f) + x` stops the multiply-add folding**
  (`CutSceneManager::Process` exact). **`(x & 0x80) != 0` gives `test cl, cl; js`; `(char)x < 0`
  gives `jl`** (`GenericDamage`). **A `lea ecx, [reg+N]` before a call means the callee is a
  member of an embedded object** (`IsShopComplete`). **One `||` condition with the later test
  repeated on the else arm, not a `goto` to a shared test** (`UpdateParts` effective). **A
  loop counter taken from the for-init, not a copy made before an early return**
  (`DebReAlloc2` effective).
- **A `NUVEC`/`NUHSPECIAL` cleared field by field, or through a zeroed local then copied, is
  `memset(&obj.field, 0, sizeof obj.field)`; a zero run split by a call is a `memset` of the first
  part plus a separate store** (`cbPtlSelGSort` 66% to 98%, `AddPart` 74% to 91%,
  `CutSceneController::Process` 78% to 90%). **`tools/opdiff.py` lists functions where a
  distinctive instruction (`idiv`, `rep movs`, `setcc`, `movsx`/`movzx`, `fchs`, `sbb`) appears
  on one side only: each is a source-pattern lead.**
- **A run of zero stores the original writes through one freshly `xor`ed register (`xor ecx, ecx;
  mov [p], ecx; mov [p+4], ecx; ...`) is a `memset(p, 0, N)`; field-by-field `= 0`/`= NULL`
  stores tip the weighted count and hoist a zero for the whole function, and an inlined
  constructor's field stores get folded as dead** (`FindPuzzleCutscenes` 59%, `AddProgressTask` x3
  51-75%, `SortProgressList` 90%: all exact; two stores in an arm can tip it:
  `PuzzleSegmentCompleted`). **`x / 6` and `x % 6` together give `idiv`; the original's single
  magic divide with the remainder from the quotient is `x - x / 6 * 6`**
  (`CalcGamePendingCompletion`).
- **A zero (or other constant) hoisted into a callee-saved register that the original doesn't hoist:
  find which stores tip its weighted count. A constant store on a path where a live variable is
  known to hold that constant can be written as that variable (`ToolTips[18] = HintActive;` where
  `HintActive` is 0), which the original's register reuse shows; a store moved to a shared label
  adds weight to every path through it (keep it in its own block). Bisect by inserting
  `return;` after labels** (`Help::ProcessHints` 74% to 84%). **Two flags the original keeps in one
  register are one variable** (same function, +2).
  **When a constant gets a callee-saved register (round 72):** four or more integer stores of the same constant
  with calls between them (0, 1, 3 and 1000 alike; dword, short, byte and pointer stores; a byte store forces
  ebx); stores inside their own `if` count in full, the same store in both arms twice; a compare with a non-zero
  constant and `x += 1` count. Not counted: float `0.0f` stores (although the instruction is the same `mov
  [mem], 0`), `push 0`, `return 0`/`1`, compares with zero. With no call between the stores a scratch register
  serves. Where ours hoists zero and the original does not, look for an int field of ours the original stores
  as a float, or store copies the original has once.
  **Applied in round 73 (ShaderGenWriteVertexOutput 71.9% to exact):** a variable initialised to 0 at its
  declaration and a hoisted zero can take two registers (edx and ebx) where the original has one; declaring it
  without an initialiser and assigning 0 where the original's code first sets it (after an early return) makes
  one register both, which frees the other for the next constant (3 in edx). Look for where the original's
  `xor reg, reg` for the variable sits. A global's `|=` compiles to `or [g], reg` when it is the last store of
  its block; the original's `mov eax, [g]; or eax, k; ...local stores...; mov [g], eax` means the `|=` comes
  after the local stores in the source. Seen but not steered: CUT_FindCharacters hoists zero with the same
  four zero stores the original has (without `proxys[n].c = NULL` no zero is hoisted, so the count rule is not
  the whole cause); PcCtlClearDuplicates' original keeps a zero local live in edx where ours folds it to the
  constant; two loop-invariant loads tied in weight take registers in the creation order of the compiler's
  inline-operator temporaries, which declaration order does not move (GlobalCharacterRender).
- **A position copied with `fld`/`fstp` for x, y, z but an integer register for w, with a store past
  the local, is a by-value `VuVec` return (a forceinline copy helper), not `Vec = Pos`**
  (`DayNightStuff::Process`'s frame). **One extra by-value level costs 0x10: aim at the exact
  target frame** (`CreatureManager::ProcessCreatureLOS` overshot with two levels).
- **A fabs that stores its argument to a dead parameter slot and its result to a slot of its own
  is the result-local form (`float r; *(int *)&r = *(int *)&f & 0x7fffffff; return r;`), not the
  in-place mask** (`NuMtxInvH` 52% to exact). **`A = A + N * r` in vector code is `A +=
  ScaleBack(N, r);`: one by-value temporary added in place** (`ConvexMesh::Render` 27% to 49%).
  **Two same-named PS2 locals in separate blocks get separate slots: declare the second in its
  own block** (`KdTerrain::SqrDistanceFromPoint`'s frame).
- **A frame too small by 0x10s in vector code: the original computes each `a - b`, `a + b`, `-a`,
  `s * v` as a by-value temporary; write them as `VuVec T = SubFwd(a, b);` (declared with the
  initialiser: one hop, against two for an assignment) and keep the PS2's separate locals
  (`ap`, `bp`, `cp`)** (`GetManifoldBoxBox` frame 0x1a4 to 0x1e4, 22% to 30%;
  `DynoTri::SqrDistance` 27% to 43%). **The PS2's inline fabs is `*(int *)&r = *(int *)&f &
  0x7fffffff` through a result local** (`IntersectBoxBox` 31% to 45%). **A by-value return the
  original builds straight into a matrix row (no frame) is
  `((VuVec *)&Mtx->m[3][0])->VuVec::VuVec(f());`; placement new adds a null check**
  (`Creature::GetFootMtx` 32% to 93%). **A one-use masked flag in a local costs a frame slot:
  test the expression where it's used** (`Action_VisorakAttackLong` 67% to 88%). **Check local
  array sizes against the PS2's list** (`Action_StrafeAttack`: `buf[5]`, not `buf[20]`).
- **An arg-max loop starts at -FLT_MAX with `if (x > Max)`, not at a threshold** (`BoxGeom::SupportFeature`,
  a logic fix: read the constant the original loads at entry). **MSVC flips the operands of the
  y and z lanes of a by-value `a + b` relative to x: to get all three lanes in one order, write
  y and z swapped in a helper** (`BoxGeom::UpdateMinMax`, `AddPosRadius`). **`Val = GetAttribFloat(fp);
  if (Val <= 0.0f) Val = 0.001f;` (the PS2's inlined `fnGetFloat`, the value clamped in place)
  gives the original's loads** (`fnCharAttribWeaponMuzzleFade` exact; an earlier `volatile float`
  form was a stand-in, replaced 2026-12-06: build/scratch/r3/volaudit.md).
- **`tools/pushdiff.py` hits: first check the arm order (the first `je`) and tail merges, which
  move a call's constants between arms; two differing constants in one call are usually swapped
  arguments** (`edpartSoundsMenu` w/h, exact; `Action_RoodakaMove`, `DynoScene::LoadFromSpecialObjects`
  were arm orders). **A `push 0` against the original's `push reg` is a hoisted zero when that
  register is compared with or stored as 0 elsewhere.** **A `// STRING:` marker can name the
  wrong copy (a suffix of a longer string): dump the original's bytes** (`Action_SpinAround`).
  **Reproduce the original's own slips** (`Action_StrafeAttack`'s `"spline="`).
- **Compare each call's pushed arguments with the original's: a `push 0` where the original
  pushes a field load is a logic bug** (`AIScriptCheckReferenceScripts`: `aicondition->nextstate`).
  **Of two int locals, the one whose address goes to a call is the one the original passes:
  check which slot takes each constant store** (`Action_PathConnectionObstacle`: `open` and
  `dir`, 92% to exact). **A 4-float copy written `*(_VUVEC *)p = *(_VUVEC *)q;` keeps the
  original's pointer registers and earlier zero stores; per-field copies let them fold**
  (`VFX_RotateMtxToFaceOn` 78% to 99.3%).
- **A destructor (or any member) the original pushes by a fixed address that reccmp leaves
  unnamed: disassemble that address before calling it compiler-generated. A lone `jmp f` is a
  member whose whole body is a tail call `f()`** (`DynDebris::~DynDebris` 0x48ce10 = `Remove()`;
  marking it made `PickupManager`'s constructor and destructor exact, and fixed a destructor that
  did nothing).
- **Read the original's epilogue past the diff's end: `mov eax, 1; ret` after the last call means
  `return 1;`, not a pass-through of the callee's eax** (`FindBestSplinePoint` 98.4% to exact, a
  logic fix). **The PS2's `NuStack<T,N>` locals (`{ T Stack[N]; T *StackTop; }`) push with a
  store then an increment in two statements, which keeps the top pointer in memory; `*top++ =
  v` caches it** (`KdTerrain::RayCast` 20% to 48%, the frame then matches). **A leaf-or-interior
  kd walk is `if (axis != 3) {interior} else {leaf}`** (`GetQuadsInAABB` 51% to 79%). **`bool b
  = (Flags & BIT) != 0;` gives `shr eax, 4; and al, 1` and a byte local**
  (`KdTerrain::BionicleCast` 87% to 99%). **A local holding `n - 1` of a field the original
  re-reads at each use is invented** (`MoveAlongSpline` 80% to 89%). **A function-local
  `static` array takes a `// GLOBAL:` marker on the line above; its guard flag can't be
  named** (`KdTerrain::EllipseCast`'s `TriList`).
- **A `je` over the first arm tells which test the source wrote first: `if (p->RadiusVec != NULL)
  {box} else {sphere}`** (`HitTarget` 36% to 48%). **A PS2 vector local gets a slot only if its
  address escapes (`PQ = Stop - Start; VuVecLengthSqr(&PQ)`)** (`HitTarget`'s frame). **A flags
  word the original reloads at every test is read at each test, not cached in a local**
  (`FindBestTarget`). **`z = x` copying the first member back shares its register; `z = _Radius`
  does not** (`SetRadius`).
- **`sub eax, 0; je; dec eax; jne` inside a switch case is a nested `switch (param)`, and the
  original's case blocks sit in code order (the jump table's targets sorted by address), not
  numeric order: reorder the source cases** (`GUI_GetShopHelp` 41% to exact; `GUI_MemCardText`
  0,1,2,3,7,4,5,6).
- **The PS2's inlined `X *this` locals (three `ButtonWall *this` in `UnlockRoomStuff::Exit`) are a
  static inline helper taking the object, not its fields** (`UnlockRoomStuff::Exit` 38% to
  exact). **A `char` copy of a member the loop steps costs a register: step the member in
  place** (`CShopRoom::ProcessUpgrades` 54% to exact). **An offset from `this` that lands inside
  a sub-object (a room struct) means the source names that sub-object's member, even where the
  outer class has a same-named field: a logic bug otherwise** (`FrontEnd::Process`).
- **A negated value stored once before a loop (`fld x; fchs; fstp [t]`) while the loop writes `x`
  means the loop uses the pre-loop value: our `-x` inside the loop was a logic bug**
  (`HoldWeaponTwoHands`). **Repeated `Array[idx][k]` element reads compile to reloads where the
  original holds element pointers: use the PS2's named element pointers** (`HoldWeaponTwoHands`
  38% to 99%, four `WEAPONJOINTSTUFF *`). **Scratch scalars the PS2 doesn't list (`fAbs`,
  `fDiff`) are an inline helper's result local** (`FabsInl`, same function). **Inline `mov [m +
  0x30..0x3c]` where ours calls `VuMtx::SetTrans` wants the forceinline copy defined before its
  first user** (`DrawLaser` 37% to 68%).
- **An edge-case arm under `if (j == 0)` or `if (i == 6)` still indexes with the variable
  (`GridMtx[i][j + 1] - GridMtx[i][j]`), not a literal: the compiler propagates the equality
  into the hoisted row base** (`NewStatusAchievements::ProcessWibble` 92% to exact). **A
  two-valued float argument the original pushes as an immediate in each arm is two calls, not a
  `target = c ? 0.0f : 1.0f` local** (`NewStatusAchievements::SubProcess` 82% to 88%).
- **A lerp `A * (1 - t) + B * t` in a by-value `VuVec` function is `VuVec sd; VuVec sc =
  ScaleFwd(1.0f - t, A); sd = ScaleFwd(t, B); pnts[n] = sc.AddFwd(sd);`: nesting
  `X.AddFwd(ScaleFwd(..))` evaluates the right operand first, and the declaration order sets
  the two slots** (`BezierLinePos` 25% to 97%, with the PS2's `pnts[6]`). **A previous/current
  pair over two buffers is one toggle, `a ^= 1;` at the loop top and `pnts[a ^ 1]` for the
  previous** (`DrawBezierSpline` 30% to 79%). **A list unlink/insert matches through a pointer
  to the list (`GameProgressList *List = &CriticalProgressList`), as the original's inline list
  methods take `this`, with each `if (x != NULL) {..} else {head/tail = ..}` non-null first**
  (`SortProgressList` 58% to 90%). **An unused `VuVec` local can give the aligned prologue but
  never adds frame bytes** (`ProcessPuzzles` against `CollideWithContextCamera`).
- **A virtual call's result read through `[eax+k]` right after `call [vtable+N]` where ours
  reads a pointer local nothing sets is a missing call: compiler warning C4700 finds these**
  (`ProcessShootable`: `Pos = Obj->GetPosition()`, slot 0x3c; `tools/warnscan.py`).
- **`(cr = AI_CREATURE(ai)) != NULL` in an `&&` chain puts `cr` straight in its callee-saved
  register; the original's temporary-register form is `AI_CREATURE(ai) != NULL` in the test and
  `cr = AI_CREATURE(ai);` first in the block** (`Condition_CSLocatorDist`, `Action_SetMinHealth`,
  `Action_CreateVisual` to exact; five other sites unchanged). **A local stored into the dead
  `init` parameter's slot was assigned inside `if (init)`, not initialised at its declaration**
  (`Action_SetCreatureState` 82% to 97.6%). **A zeroing loop the original writes as `xor ecx;
  lea edx; mov [edx+k], ecx` is a `memset`** (`charbaseAllocInstByCharDef`). **A `>` the
  original tests with `test ah, 0x41; jp` where ours has `je` is `!(a <= b)`** (same function).
  **Two statements around a bit-field clear can trade which byte register it uses: try both
  orders** (`xActivateFunction` to exact). **A string literal that reads like source text
  (`"processor->action_data1"`) is an editing accident: compare it with the original's pool
  entry** (`Action_RequestAnim`: `"wait"`); a pooled string keeps its `// STRING:` marker in
  one file only.
- **A PS2 local listed twice (`Anim`, `Slot` twice) is a duplicated block, one per switch case,
  each with its own local and guarded call** (`FaceInfo::stateHurt` 89% to exact). **A header or
  shared static's `// FUNCTION:` marker belongs only in the file whose address range holds the
  original's copy** (`NormaliseRow`, 0x48e960, in player.cpp, not jiggy.cpp).
- **A parameter the original loads onto the x87 stack at entry is a local copy `float h = Param;`
  used throughout** (`SetTargetFlyingHeight` 74% to exact). **A call whose pushes sit in both
  arms with one shared call is the call written in each arm, not a pointer local chosen per
  arm** (`UpdateShield` 78% to exact). **A constant return kept in a register (`xor ecx, ecx`
  early, `mov eax, ecx` at the end) is a variable assigned per arm** (`GetMoveDirection2D` 71% to
  89%). **A divide in each arm of a `?:` gives the original's `fdiv` pair** (`UpdateAiPad`).
  **`if (memberptr != 0) (this->*fn)(...); else Default(...);` tests the pointer word**
  (`UpdateWeapon`). **`not cl` is `(unsigned char)~(unsigned char)x`** (`GenericDamage`).
- **A do-while behind an `if` over a per-room count pair is `Face = &Arr[Counts[r]]; for (i =
  Counts[r]; i < Counts[r + 1]; i++, Face++)`** (`RenderFaceOns3D` 41% and `ProcessFaceOns3D` 88%
  to exact). **The PS2's walking `Obj` pointer is real: `Obj = TempArray;` and `Obj++` in the
  `for` header** (`FindFaceOns3D` 54% to exact). **An unused PS2 `VuVec` local can alone give
  the original's `and esp, -16` frame** (`ProcessPuzzles` 55% to 99.4%); an unused `VuMtx` in
  `RenderFaceOns3D` needs one dead store. **Locals the PS2 doesn't list (`Area`, `Init`) cost
  points: write the field chain** (`ProcessContextMovement` 39% to 49%).
- **A cold arm laid out last behind a `je` over the main flow is `if (p != NULL) { main; return; }`
  followed by the arm, not an early-return `if (p == NULL)`** (`AIWander` 71% to exact). **A
  single deferred `add esp` where ours cleans up per call: put the inner call's result in a local
  (`ang2 = NuAtan2D(x, z); NuAngSub(ang2, ang1)`)** (`AIWander`; it made
  `AIFollowPathAwayFromDestination` worse, so measure). **A clear repeated in a shared early-exit
  tail (`and ecx, 0xfffe`) means the source repeats the store in that block**
  (`AISysGetCharacterPathPos` exact).
- **A frame too small by exactly the PS2's named vector locals means those locals are real: add
  them** (`VuVecSplinePoint`'s five `VuVec`s, 28% to 49%). **The PS2's `i, j` over a vector is an
  axis loop, not three unrolled lines** (`MeshGeom::CalculateExtents` 36% to effective, as
  `ConvexMesh::CalculateExtents`). **A `.\Geoms\X.cpp` string with a call to `FUN(file, line)`
  whose result is called at once is the PS2's assert-and-print macro** (`MeshGeom::GetMinMax`).
- **`dec eax; je; dec eax; je; dec eax; jne` on a loaded int is a `switch` with cases 1, 2, 3**
  (`DynoScene::LoadFromDynoBlock2` 51% to 77%). **Float locals that later code uses as vectors
  were vectors: `VuVec ab = SubFwd(B, A);`** (`ClosestPointOnTriangle` 27% to 64%). **A
  field-by-field negated vector passed by pointer is a `NegOf` initialiser; `fadd [eax+0x50]; add
  eax, 0x50; fstp [eax]` into a field is `AddInto(&Body->NetForce, ScaleFwd(L, B))`**
  (`DynoScene`). **Making a vector an initialiser can lower the score where the original keeps a
  named temporary copy: measure each** (`AABBCastColliders2D`, `Island::Sweep`, `ClipFeatures`).
- **A function at 20% with the wrong prologue can be a wrong signature: check the `ret N` and the
  PS2's prototype** (`ConvexMesh::GetPosition` returned a `VuVec`; the original takes
  `VuVec &Pos`, 21% to exact). **Rebuild a low function from the PS2 locals' roles: separate
  walker and anchor variables, `while (p->Prev) p = p->Prev;`** (`OrganisePuzzleList` 20% to
  exact). **`VuVec *N = &FaceNorm;` takes the member's address early and frees `this` from a
  callee-saved register** (`TriangleGeom::Initialise` exact). **Dead per-iteration accumulators
  (zero stores to a stack slot before a loop) are real original code** (`ConvexMesh::Render`'s
  `Mid`). **An extra call the original makes (callsets) can be one test per branch where ours
  merged them** (`CShopRoom::Render`).
- **A by-value helper result is an initialiser (`VuVec X = SubFwd(B, A);`); assigning it to an
  existing variable adds a second copy** (`RenderMyTri` 40% to 56%). **Chained inlined ops are
  named intermediates, one hop level each: `Sc = ScaleFwd(r, N); P = Sc.AddFwd(O);`**
  (`DynoScene::OldBionicleCast` 39% to exact). **A product the original loads vector-first
  (`v.x * s`) needs `ScaleBack(v, s)`, not `ScaleFwd`** (`ClipPolyToPlanes`). **A pointer kept in
  a register across a block (`lea ebx, [esi+0x20]`) is `VuVec *N = &Result.HitNormal; *N =
  ...`** (`OldBionicleCast`). **`if (Mag > 0.0f) {normalise; return;} error` and `if (Mag <=
  0.0f) {error; return;} normalise` differ: try both.** **`Indeces[t * 3 + k]` is a separate `i
  += 3` induction variable** (`MeshGeom::EllipseCast`).
- **A single combined PS2 local (`slot = X + Y * 10`) is one local, not an invented `X`/`Y` pair**
  (`Profile::GetCollectedGoldCanisters` 32% to exact). **PS2 locals `i, j` over a vector are a
  3-iteration axis loop over `((float *)&v)[j]`, which MSVC unrolls** (`ConvexMesh::CalculateExtents`
  32% to effective). **A tail written in both branches also fixes block layout when one branch's
  pushes sit after the shared call** (`TextDecode` 35% to 76%). **`test ah, 5; jp` after `fcomp
  [1e-5]` falling into the parallel case is `if (AbsF(d) < 1e-5f)` first; NaN goes to the else**
  (`RayCastAABB`). Fake-match form, used once: an aligned frame (`and esp, -16`) with no live
  aligned data comes from an aligned PS2 local with one dead store (`LevelManager::RenderFaceOns3D`).
- **A PS2 loop variable ours lacks (`k`) means our unrolled copies got a temporary each: roll
  them back into the loop** (`SelectPoint` 48% to exact, frame 0x94 to 0x54); **`v.Set(a, 0, b)`
  costs a stack temporary where field stores don't** (same). **A per-component hop `fstp [t];
  mov eax, [t]; mov [dst], eax` is an inlined value-returning helper (`VuVec r; r.x = ..; return
  r;`): a file-local `static __forceinline` helper reproduces it; the same code in the body folds
  into registers** (`Agent::RenderManifold` 39% to exact). **The PS2's `absmtx`/`FabsTransform`
  matrix of abs values is a real local** (`VuVecWorldSpaceExtents` 40% to 66%). **A difference
  the PS2 computes once (`BminusA`) is one local, not a repeated expression**
  (`ClosestPointsLineLine` 41% to 63%).
- **A call pushing the register that holds a parameter is passed that parameter, not a
  similar field** (`processor`, not `&ai->processor`: `Action_DamageSelf` 37% to exact, a logic
  fix). **A constant-count loop over `lo[i]`/`hi[i]` pointers with the index loads in locals
  unrolls exactly** (`Collider::GetMinMax` exact); **declare the pointers and `int i` before an
  outer loop to keep an inner loop rolled** (`Island::Render` exact). **A `VuVec` whose `w` the
  original never stores is built by field assignments, not the `(x, y, z)` constructor**
  (`Island::Render`). **A tail shared by jumping into the middle of the first branch: write the
  tail in both branches** (`Creature::GetShieldMtx` 36% to 72%). **A function-static array's
  init guard sits at its declaration: place the `static` where the original's guard is**
  (`KdTerrain::EllipseCast`). **A change that raises a function can drop a caller that inlines
  it: run regress.py after reshaping loops** (`rtlApplyModifiers` vs `rtlProcessLight`).
- **`VuVec t; t = b; a = t;` (declare, assign, assign) gives the original's `fld x; fld y; fstp;
  z, w through memory` hop for a `VuVec` copy; `VuVec t = b;` gives plain dword moves**
  (`CollideTerrSegmentCache` 70% to 80%). **Block-scoped groups the original doesn't share:
  move the whole group (`RTLDATA`, `VuMtx`, `trans`) into each block** (`RenderShootable` 65% to
  83%; moving only the `VuVec` fell to 45%). **A byte local pushed as a dword is an
  `unsigned char` passed through a matching function type** (`Action_CreateSplineCreatures` 77%
  to 96%). **`f(x, 1)` / `f(x, 0)` in if/else arms merge into `push 1 / jmp / push 0`; `f(x,
  cond)` gives `sete`** (`GUI_PredefControls` exact). **A second loop continuing a first's ids
  over another range has its own counter** (`CreateCheckpointMenu` 57% to 96%). **Compute an
  argument into a local before the call when the original does** (`AISysGetCharacterPathPos`
  65% to 96%). **Index `arr[i].field` rather than `g = &arr[i]` when the original's induction
  pointer sits on a later field** (`ProcessGUIOffSplines` 61% to 86%).
- **`VuVec x = f();` at the declaration passes `&x` as the hidden return slot; `x = f();` goes
  through a temporary (+0x10)** (`Action_FollowSpline3d`, `Action_VisorakAttackLong`); the
  converse also occurs (`Action_FollowSpline`). **An unnamed `VuVec(float *)` temporary in an
  expression gets its own slots; naming it as a block local (`VuVec locpos(p);`, the PS2's
  name) removed 0x10** (`Action_VisorakLaunch` 80% to effective). **A destination computed
  before a call and kept in a register: `VuVec *p = ...; *p = F();`**
  (`Creature::UpdateConstraction` 86% to effective). **`x = x - y` on a `VuVec` is the inlined
  `operator-` with a temporary and a copy back; per-component subtraction isn't**
  (`Action_FollowSpline` 85% to 96%). **`Creature *opp = NULL;` at the declaration costs
  registers; assign it after the early return** (`Action_NidhikiGroundedState`).
  **`&ai->apiobj->pos` is `apiobj+0x14`; `AI_CREATURE(ai)->ApiPos` goes through `objptr`.**
- **A frame 4 bytes too big with an array shifted 4 bytes means wrong array sizes**
  (`NUWCHAR sep[6]; NUWCHAR key[64]`, not `[4]`/`[68]`: the three `GUI_Get*Key` exact). **An
  uninitialised local the original reads (a stack slot loaded on the failure path): `Creature
  *unset; ... else cr = unset;`** (`Action_SetForceShieldInvisible` exact; it keeps the
  original's bug, with a comment). Don't stand in another parameter for it: the loads merge
  (`Action_ResetToCheckpoint`). **Two identical `return expr;` blocks the original merged are one
  `if (a || b) return expr;`** (`LevelCharacterTypeID` exact); **several returns of one constant
  are one trailing `return` with the tests nested** (`LevelCharacterGlobalID` exact); **an early
  `return 0` in a loop can be `break` plus a flag test, to share the `return 0` tail**
  (`Profile::UpdateState` exact). **A three-term sum in the wrong order can need two statements:
  `y = a*b + c*d; y = y + e*f;`** (`VuVecRotate` exact). **`c += len + 1; f(c)` folds the dead
  store; `c += len; f(c + 1)` doesn't** (`Action_CreatureSet` to effective).
- **A hooked run that stops on the menu once may be the scripted keys missing: rerun before
  hunting a bug** (`--also fnParseBegin`: stuck once, fine twice; a static comparison of the
  instruction streams, normalised and sorted, had shown it behaviourally identical).
- **`for (...; i++, b++)` emits the increments in the header's order** (`GetFreeBullet` 92% to
  exact). **Write `stepsize = ...;` before `t = 0.0f;` where the original stores `t` after the
  first load of the other expression** (`DrawWeaponEffect` 95% to exact). **The PS2's
  `MyExtents` local is `VuVec MyExtents(e.x, e.y, e.z)`, not `GetExtents(e)`** (`BoxGeom::Clone`
  76% to 84%). **`tools/permute.py` is worth a few minutes on a 60-100-line float function
  (`RadarMap::drawSegment` 92% to 94%); on 3000-byte ones pass `--time 120`.**
- **Separate `fld; ret` tails for a float function's 1.0/0.0 returns: `return a > b ? 1.0f : 0.0f;`
  inside the `if`, with the outer `return 0.0f;`** (`Condition_DidContactDamage` exact). **A
  callee-saved push after the NULL check: write `if (ai == NULL) return 1;` on its own line**
  (`Action_SetAttackStatus` 91% to 98%). **A neighbouring float offset in an `fld [reg+N]`
  (0xd8 vs 0xd4) is a wrong field, not register noise** (`fnGUIWindowVAlign`: `ah[1]`).
- **`fld z; fld y; mov ecx, x` (a mixed x87 and integer copy) comes from three locals read in
  reverse order before the stores** (`VuVec::VuVec(float *)` 40% to exact). **`memset(it, 0,
  sizeof it)` instead of separate zero stores keeps MSVC from hoisting 0 into a callee-saved
  register** (`charptlFixup` 42% to exact). **A backward jump into a shared `if (sel) pick = sel;
  return 1;` tail: write the tail at the end of each arm of an if/else-if chain, long arm last;
  MSVC merges the copies backwards** (`eduicbProcessGradPick` 44% to 54%).
- **`p->Creature::Creature(args)` (an explicit constructor call) has no null check; placement
  `new` always adds one** (`FPSPlayer::FPSPlayer` 55% to 94%). **The PS2 stdump's named locals
  give the shape: `Rad` meant `Min = P - Rad; Max = P + Rad;` through the inline operators**
  (`RenderPoint` exact); **`Spline` meant a walking pointer stepped in the `for`**
  (`for (...; i++, Spline++)`: `GenSplineFindAllBeg` exact); **`e0`/`e1` meant `VuVec` copies
  made right after each edge** (`ConvexMesh::ComputeNormals` exact). **A virtual call the
  original makes where ours is direct: `((Base *)this)->Method()`** (the `ConvexMesh`
  constructors 49% to effective). **Read several source fields into locals in the original's
  load order before storing** (same). **`A + (B + C)` can be the grouping a flat sum needs:
  script the six** (`RigidMass::GetTransform` 47% to effective). **MSVC knows which registers a
  same-file callee preserves; the original, with the callee elsewhere, doesn't**
  (`DynoScene::AddBody`, unsolved without moving `Island::AddBody`).
- **A register-noise diff can hide a different object: check which object the original's pointer
  comes from** (`EdRegistary::SerialiseObjects` 58% to exact: `Classes[ClassId].Iface`, not
  `RealClass->Iface`). **A result local before a store keeps an index from being computed ahead
  of the call** (`short an = f(...); cd->anims[n].x = an;`: `AllocCharAnim` exact). **Write only
  the fields that change between repeated calls** (`p0.y = p1.y = pos.y;` once: `EdDrawCross`
  exact). **Call a method into a local before the other arguments are pushed**
  (`void *member = Ref->GetMemberObject(Object);`: `EdClass::SerialiseObject` 56% to 90%).
  **`NUVEC *p = &x; *p = *(NUVEC *)&(a + b);` copies through a register where field copies went
  through the x87** (`Action_VisorakLaunch`).
- **Three field stores can be a struct assignment: `Vtx[0].pnt = *(NUVEC *)&A;`** (`RenderLine` 60%
  to exact). **`pts[i*2]`, `pts[i*2+1]` with the original's induction variables and count-down
  loop needs a named `int j = i * 2;`** (`NuRndrLineStrip2di`/`TriStrip2di` 62% to exact). **An
  arm with its own `push ebx` and epilogue has its own copy of the tail and `return`**
  (`NuDatGetFileInfo` exact). **Load the value an inlined branch needs first (`prev =
  at->prev;`) to swap which parameter takes which register** (`CSListHeader::Insert`,
  `GameProgressList::InsertBefore` 65% to effective). **`if ((a & b) != 0) { x = a & b; }` leaves
  the `and`'s flags for the branch; `if ((x = a & b) != 0)` adds a `test`**
  (`AIPacketSelectRoute` exact). **Initialise a constant where the original's hoist starts
  (`parent = NULL;` before the loop)** (`edptlcbDeleteOrphans` 63% to effective).
- **`--x != 0` on a local gives `dec eax; je`; `x != 1` gives `cmp eax, 1`**
  (`GUI_SelectLanguage360` exact). **A block laid out last behind a `je` over the rest means the
  source tests the other way round** (`if (left != NULL) {...} left = ...`:
  `ShaderExprNode::AppendOperand` exact). **A masked fabs through a register is
  `float result; *(int *)&result = *(int *)&dy & 0x7fffffff;`** (`Condition_PlayerRangeY` exact).
  **A wrapping counter is `if (g <= 2) g = g + 1; else g = 0;`, not a ternary**
  (`GUI_CycleElect` exact). **Two calls with arguments pushed in each arm, not argument locals,
  keep the original's two call sites** (`CutSceneManager::LoadCharacters` 66% to 86%).
  **`movsx; and ecx, 0xff` is `(short)(x & 0xff)`** (`AddProgressTask`). A `volatile float` local
  that keeps a value in a stack slot is a stand-in, not used (see the volatile audit below).
- **In a callback with no other locals, a slider pointer initialised at the top
  (`EDUIITEM_SLIDER *sl = (EDUIITEM_SLIDER *)item;`) makes the `item` slot reusable for the
  `(float)(int)` temporaries; the cast at each use doesn't** (`cbPtlChangeY`/`Z` 49%/62% to exact).
  **A uint-to-float fixup (`jge`; `fadd [2^32]`) in ours where the original has none: cast the
  field to `(int)` before the shifts** (`cbEdFogColourMenu` 61% to exact). **`fadd qword [0.5]`
  is `+ 0.5` (a double)** (`eduicbProcessTexturePick`). **`MAX(0.0f, v)` can match where an
  if/else with `0.0f` stores doesn't** (`eduicbProcessColourPick` 93% to 98%; not in
  `eduicbProcessGreyPick`).
- **A local copy of a parameter (`which = (int)param`) blocks reuse of its dead slot; writing the
  parameter at every use frees it** (`GUI_DrawCannister` 72% to exact). The converse when a global
  is tested first: a copy at the top (`EDUIITEM *it = item;`) lets an inlined helper's temporary
  reuse the slot (`edptlChangeRepeatBox` 72% to exact, with a float local `v = it->actval` for its
  two stores). **Test an array element in the loop and take its address in the body:
  `for (i = 0; Defs[i].names != NULL; i++) { def = &Defs[i]; ... }`** (`GetLocatorGroupId`,
  `if (Colliders[i].Active) { c = &Colliders[i]; ...}`: `UpdateColliders`, both exact).
  **`Range = lmax - lmin;` then `Range.x *= 0.5f` per axis subtracts all before scaling**
  (`VuVecWorldSpaceExtents` 70% to exact).
- **A float temporary in a dead parameter's slot with no frame (`(menu, item, buttons)` slider
  callbacks): `float *val = (float *)&item; *val = ((EDUIITEM_SLIDER *)item)->actval;`**
  (`cbPtlChangeCutOff`/`On` 75% to exact). **A bit-field compared in a condition gives byte ops;
  read it into an `int` local first for `movzx eax; and eax, 3`** (`Condition_IsSetAlive` exact).
  **`fld [1.0]; fst [g]; fstp [p]` in one arm is a shared result local: `v = ...` or `v = 1.0f`,
  then `p = g = v`** (`GUI_FlashWindow` exact). **`(col >> 8) & 0xff` through an `int col` local
  gives `sar` and a direct `fild`; the unsigned field gives `movzx` and the unsigned fixup**
  (`cbEdTintColourMenu` exact). **When the original calls the inner call before pushing the
  outer call's constants, assign the inner result first, into a dead parameter rather than a
  new local** (`param = PcInput_GetPadPort(0);`: `GUI_GetChangeToaKey` 77% to 89%). **`lea ecx,
  [esi+4]` before a tail jump to a destructor means the object is `{ptr; member}`**
  (0x591960 is `ShaderIncludeFile::Release`).
- **Parameter order doesn't change which parameters MSVC puts in registers for a `static`
  function** (`SplitFreeBlock`, `AIScriptCheckReferenceScripts`: every order gave the same code;
  `MtxAdd`'s original has all three in registers, ours one on the stack). To tell a `static` from
  a non-static original, compare the callers' pushes and `add esp, N`, not the callee's first
  instructions (`FindCutLocator`: ours took `icut` in ebx, the original's callers push it).
- **MSVC also merges common heads: identical first statements of both arms are hoisted before
  the branch** (`charbaseEvalInst`: ours two `NuAnimBuffAccumulate_3` calls, the original three).
  **Running an arm's shared statements in a different order keeps its own tail**
  (`played_first_frame = 1` before `cframe += dt`: `instNuGCutSceneUpdate` 93% to 99.7%). **A
  tiny "ours only" callee usually means the original inlined it: write its body in place**
  (`Func_405800`: `Action_Wait` 74% to 81%).
- **A helper the original calls with stack arguments must not be `static`: a `static` one gets
  register arguments from MSVC, its callers rotate their registers to suit, and its last call
  becomes a tail `jmp`** (`MtxInvTransform` and its caller `PoiWristLink` 81% to exact; like
  `ScaleVec`). **`float v[2]` passed to `Tokenize` gives the original's separate temporaries
  where two address-taken floats shared a slot** (`fnGUIDisplay` exact). **Copy a global into a
  local where the original loads it, so the load lands between the right stores**
  (`SoundVoiceManagerPC::SetVoiceLoopInfo` exact).
- **Tail merging (cross-jumping), from minimal reproductions: MSVC 7.1 merges arms whose identical
  run from the first identical instruction to the `ret` is 21 bytes or more (`call` 5,
  `add esp, N` 3, `xor eax, eax` 2, `ret` 1, `mov [g], imm32` 10, `mov byte [g], imm` 7); 18-20
  bytes stay duplicated. Arms with `return K;` merge only when the path after the chain returns
  the same K (a different final return keeps an epilogue, and a /GS cookie check, per arm). It
  runs after register allocation: tails differing in one register never merge. A `goto` to a
  label on the shared tail forces a merge.** (`GUI_GetZamorCount` exact; writing a shared
  statement in each arm kept `AIPathNodeUpdatePos`'s tails apart, 83% to 95%.) `while`,
  `for (;;) { if (!x) break; }`, `do {} while` and `continue` all duplicate the loop test; only a
  `goto` ending every arm keeps the head (`xRefScript`).
- **`equal ? a == b : a != b` compiles differently from explicit arms; the arms matched**
  (`if (equal) { if (a == b) return 1; return 0; } ...`: `Action_WaitForMessage` exact). **A
  member the original reloads after each store into a sibling array means the stores were a
  loop (the PS2's `j`); hand-unrolled, MSVC caches the member** (`BossRoomStuff::LoadTempStuff`
  85% to 93%). **A function ending `return flag` with the body nested under the first guard is
  the PS2's result-local pattern** (`can_dodge`: `FindDodgeLocation`). **A local missing from
  the stdump (`max`) means the expression is written twice: two `fdiv`s, not a reciprocal**
  (`Action_SetHitTargetHealth` exact). **Compare against the PS2 for logic: an extra
  `movzx/and/test` was a mask test the original lacks** (`DynoScene::SphereCast`).
- **x87 compares: write the operand the original loads first on the left** (`fld x; fcomp [mem]`
  is `x < mem`, never `mem > x`: `Action_EngageShootable`, `Action_VisorakAttackShort` 85% to
  effective). **`test ah, 5; jnp` over a return is `if (!(a < b)) return 0;`; `jp` is taken when
  NOT less** (`Action_GoToNode`). **`test ah, 0x41; jnp` can need `!(x <= 0.0f)` for `x > 0.0f`**
  (`CutSceneManager::Process`). **A value clamped on the x87 stack (`fld 1.0; fcomp st(1)`) is a
  ternary with the expression written twice, `v = 1.0f < e ? 1.0f : e`, not an assign-then-if**
  (`CutSceneManager::Process`). A difference in the mask can be a real `<` vs `<=`
  (`FPSPlayer::ProcessHitZone`).
- **Which pointer locals are real: one assigned from a macro or call result
  (`cr = AI_CREATURE(ai)`: `Action_NidhikiFlyingAttack` 89% to 59% without it), an element
  pointer (`Check = &CheckpointData[i]`: `ProcessCheckpoints` 86% to 57%), field pointers used
  for several reads (`Min`/`Max`: the `InitTargetHolder`s). The alias to drop reads a sibling's
  field chain for a whole call (`pai = aisys->player->ai`: `Action_CirclePlayer` 88% to exact).**
  **Swapped `mov eax, 1`/`xor eax, eax` return arms: invert the test and swap the returns**
  (`if (timer < -data5) return 1; return 0;`: `Action_NidhikiFlyingAttack` exact). **Re-read a
  value through the cached pointer, not the global, so the load is reused**
  (`gmem->MemPtr->intaddr`: `CutSceneManager::Initialise` 89% to 92%).
- **Locals the stdump doesn't list are often real anyway: an int-to-float temporary feeding
  several stores fixes the x87 order (`Scale = (float)DamageVal`: `SplashDamage`; `xOff`/`yOff`:
  `GUI_DrawMaskIcons` 99% to 63% without them), a table pointer reloaded around calls
  (`RigidBody::Reset`'s `sp`), a second stack buffer (`AmbSfxMgr::Display`'s `Text2`). Test each
  removal.** What does go: a float temporary used only as call arguments (`tval = a / 255.0f`:
  `cbPtlColMenu` 92% to 96%), a pointer that only selects between two matrices (assign in each
  branch: `FaceResidentManager::RenderCharInst`), hand-written byte-copy loops (`strcpy`:
  `SetOverrides`).
- **Keep `// FUNCTION:` directly above its function: a comment line in between makes reccmp drop
  the function from the report** (`Action_CreateVisual`; dupcheck reports it as a parser alert
  on the next marker).
- **`mov ecx, [p]; test ecx, ecx; je; mov eax, ecx` is a common subexpression with no local: write
  the full chain at each use (`if (ai->opponent != NULL) f(&ai->opponent->ai->x, ...)`); a
  pointer local (`oai = ai->opponent->ai`) folds into the load register and the copy goes**
  (`Action_MoveAwayFromOpponent`, `MoveAwayFromPlayer`/`2`, `RetreatFromOpponent` 91-93% to
  exact). **A pointer local the PS2 stdump doesn't list is probably not in the original: check
  the stdump's locals before keeping one.**
- **A register rotation at a call can come from the callee's register convention: a static
  taking its pointer in edi (`PadRecordInit`) fixed `NuMain`'s esi/edi swap once matched**
  (`NuMain` 93% to exact). **A constant live across a call is hoisted into a register; storing it
  after the call stops that** (`rtlProcessLight`: `timer = 0.0f` after the `NuRandFloat` line,
  exact). **A local the original never initialises (no store, the register preloaded from a
  parameter) has no initialiser in the source** (`Action_CreateVisual` 90% to 98.6%). **Call a
  shared callee in each arm rather than through a local set in each arm** (`DebReAlloc2` 91%
  to 97%). **`len + 1 > cap` gives `cmp edx, ecx; jle`** (`CompileEffect`). **A ternary string
  argument becomes an if/else with both calls in each arm** (`ShaderGenWriteVertexInput` 94% to
  99%).
- **The constant-hoist rule on bit-field pairs: `on_screen = 1; been_on_screen = 1; continue;`
  written in each arm of an if/else-if counts twice and hoists `0x600` into a register; one
  shared store after the arms doesn't** (`DrawParts` 93% to effective). **`test ah, 5; jnp` is
  `!(len < Tolerance)`; `len >= Tolerance` gives `test ah, 1; jne`** (`BezierLineLength`).
  **`AIPACKET **oaip = &ai->opponent->ai;` before an if/else gives the original's single field
  address computation** (`Action_CircleOpponent` 91% to 93%).
- **Stack slots (/O2; refined 2026-11-28 by experiments, build/scratch/slotrule-research/):
  address-taken locals, spilled locals and compiler temporaries (the `fild`/`fistp` temp, float
  locals) are numbered in one pass from the lowest address up, sorted by (1) size class
  ascending (1, 2, 3, 4, 8, 12, 16, 24 bytes: the class beats everything), (2) memory references
  in the final code descending (loads, stores and `lea` all count, after CSE and register
  forwarding: a float loaded once into a register and used twice counts once; loop depth
  doesn't weight it), (3) last reference ascending, in source order (before hoisting and
  scheduling). Declaration order and the first read don't matter (the old "first read" rule
  was the tie-break misread). An only-address-taken local counts its `lea`. The "fld plus
  pushed dword" case is just this count. Exceptions not explained: `UpdateTotalPtls` (the
  original orders as if loop-weighted) and `NuRndrSphereMtx` (a pure two-slot swap).**
  **Before calling a near-miss "slot numbering", run `tools/slots.py 0xADDR`:** identical slot
  tables mean the `[esp+N]` differences come from scheduling (`add esp` after a call, a
  `lea`/`push` landing before or after a store), not slots; for all but one of the 11
  near-misses the permuter couldn't move, that was the case.
  **Refined in round 72 (experiments: build/scratch/r72-experiments/; tools/slotprobe.py measures the count
  each of our locals sorts by, tools/slotnames.py names the slots from a `/FA` listing):** (S1) the count is
  taken after CSE but before tail merging: N source copies of a block that the final code merges count N times
  (AIPathNodeDistanceToPathNode: one pdist failure block fewer gives the original's order; a local lower in the
  original than its code's references justify means its source had more copies of a block, often a stripped
  warning path that joins another test, visible in the PS2). `inc [mem]` and `x += ..` count 2. Dead
  initialisers, overwritten stores and uses under `if (0)` count nothing; loops and arms do not weight it.
  (S2) Slot sharing is a second pass: locals sorted by count descending (ties by last reference) each take the
  newest open slot whose occupants' lifetimes are disjoint, else open the next slot up; a shared slot sorts by
  its heaviest occupant, so slots.py's `n=` for a shared slot is a sum, and different sums on the two sides
  mean different sharing. (S3) Parameter homes are reused first: the heaviest spilled locals take the homes of
  parameters that are referenced and dead by then, in parameter order (Action_PlayCutscene's icut/rate swap).
  (S4) A function-scope address-taken local gets a slot of its own unless every function its address reaches
  is defined in the same file and does not let the pointer escape; then it shares like any spilled local. A
  frame 4 bytes off with an address-taken local alone on one side is the sign: check the callee's file and the
  PS2's parameter type (GUI_DrawMaskCan: the callees take the PS2's `VARIPTR destination` by value, frame 0x14).
  **Applied in round 73:** (S4) "defined in the same file" means the body is visible in the caller's
  translation unit: a callee the original has as a COMDAT (an inline definition) counts, so a caller in another
  file that shares an address-taken local's slot had the inline body in view (FPSPlayer::ProcessAutoLook's
  `Tofi`, passed to SceneManager::RayCast at 0x405840: 93.7% to 99.0%; ProcessNodeLOS 81.0% to 94.6% with it).
  Where only some files' functions match with the body in view, put it in a header that only those files
  include (src/game/scenemgr_raycast.h; VuMtx::SetTrans in camera.cpp is the same pattern): included
  everywhere, MSVC inlines it at sites the original calls (WaterArc::FindTargets fell from exact). A body in the
  same file is not always enough: rtlApplySetScaleLoop's `bucket_ix` stays alone with rtlNextLight exact
  above it in the same file, as plain, `static` or `/Ob2` (open). (S1) A `char` parameter lets MSVC fold a
  byte stored to a local into the argument (`push 1`), losing the dword read back from the slot; where the
  original pushes that read, the callee takes `int` (ParseDeclaration's array_size, SetShowDefinitions).
  (S2) Two separate stores of the same value in one slot's events are two source stores: `if (A && B) x = 0;
  else if (C) x = 0;`, not `if ((A && B) || C)`; it changes which local the heavier shared slot goes to
  (Action_EngageShootable, exact). Seen but not steered: the original reloads a float local after `lp = nlp`
  in a loop test where ours forwards `nlp` (NuLgtArcLaserDraw, one reference each way; BezierLineLength's tail);
  block scopes did not make MSVC share GUI_DrawTextTicker's `wCharBuff[20]` with the inlined RemapLevelName's
  `temp[64]`, which the PS2 shares and the original's 48-byte-smaller frame needs; GUIMaker::GUIMaker's `tex`
  and `t` share 0x0(sp) on the PS2 but not on the PC, whose frame has an unreferenced 8 bytes more than ours.
  tools/slots.py reads past a short function's end (NuRndrLineRect2di shows a neighbour's table) and invents
  slots where pushes move esp inside a switch arm (GUI_DrawTextTicker's eight `buffer` leas at 0x56c).
  **Applied in round 74 (the S4 sign scanned over every uncounted function):** a second inline body,
  SceneManager::SphereCast's YScale overload (0x4029d0, among camera.cpp's functions, not SceneMgr's), in a
  header camera.cpp and terrchar.cpp include (src/game/scenemgr_spherecast.h): SimpleTerrCast 92.0% to 98.8%.
  The evidence that a callee was an inline is its out-of-line copy's address among another file's functions
  (RayCast among VuVec's header inlines, SphereCast in camera.cpp's run); a copy among its own class's
  functions is no evidence (GameAI::GetAllSplinePaths 0x439ca0: its body in view gives RoodakaMove the
  original's slot sharing but costs registers, 91.3% to 72.3%, held). Block scope is the other lever: an
  address-taken local declared in the block that passes its address can share a slot even when the callee is
  out of view (CheckFeetInWater's key and key2, as the PS2 lists them with the inlined cast's locals;
  StrafeAttack's `buf` for sprintf matches the original's table but swaps esi and edi, held); a block-scoped
  local whose callee can let it escape still keeps its own slot (RoodakaMove's pCentre). Not S4: a lone
  slot that is a compiler temporary for `x + 1` the original stores back into x's own slot
  (CalcLevelProgress, with its callee CalcSplineAndIndx in the same file); an inline operator called through
  a pointer to member, which escapes (ProcessBullets: a direct call is inlined where the original calls it).
  **tools/slots.py counted MSVC's loop-head pad `lea esp, [esp]` as a lea'd slot** until round 74; five of the
  engine list's eight hits were pads (fixed: the pad is skipped).
  **Applied in round 75:** check every overload a caller uses: PickupManager::Process calls both SphereCast
  overloads in one conditional, and needed the YScale one's header (92.1% to 94.1%), not the overload the lead
  named (0x489f80 sits in pickup.cpp's own range: an ordinary function). Its last residue is OrigToFi and the
  VU_MAGNITUDE pointer temporary in swapped slots (not steered). A zero initialiser's position is a lever of
  its own: SimpleTerrCast's last 1.2% was `TFlag = 0` placed before an early-return test, where the original
  zeroes edi (0x4aaad0), which also moved a loop-head pad (exact).
- **A call-set difference where one side repeats the same call is tail merging (cross-jumping) in
  one build and not the other, not missing code.** Reordering two statements before a shared
  tail can stop or force the merge (`toyMoveIdle` 88% to 93%); a `goto` into the shared tail of
  an if/else-if chain gives the original's merged tail (`ShaderGenWritePixelShader` 89% to 93%).
  **`for (j = 0; j < 16; j++) x[i][j]` over an `[N][4]` array is a 4x4 nest in the original**
  (`GUI_GetLevelInfo`). **A three-way compare is `if (a > b) .. else if (a < b) .. else ..`**
  (`GUI_GetZamorCount` 75% to 85%).
- **Follow the PS2 locals' block scopes: a `VuVec` the PS2 declares in two sibling blocks is two
  block-local declarations; one function-level variable costs a temporary slot for every
  inlined `operator*`/`operator+` result** (`Action_ChargeAttack` frame 0x54 to the original's
  0x34, 64% to 92%; `FPSPlayer::Render`'s debug-draw vectors; `PCRndrBloom`'s pre-loop arrays).
  **Declare then assign (`VuVec pos; pos = a * s + b;`): an initialising declaration builds in
  place and loses the original's return-buffer copy.** **`mov [esp+N], ecx; mov [esp+N+4], edx`
  after loading a 64-bit member is a local copy of it** (`unsigned __int64 known =
  m_KnowsAbout;`: `Creature::ChooseOpponent` 71% to 87%).
- **A call-target mismatch in a verbose diff is usually a pairing artifact: list both sides'
  `call` sequences in order first** (12 of 15 checked were identical sequences). Fewer call
  sites in ours with the same targets means ours cross-jumped identical tails (a switch's
  `Get; Cpy; break` cases, `if` chains ending in the same call) where the original didn't
  (`GUI_DrawTextTicker`, `DynoScene::AddAgent`). **`new T(...)` for a Dyno pool class calls
  `DynoMemBase::operator new` out of line; `Memory::Alloc` plus a placement new doesn't**
  (`GetManifoldCapsuleCapsule`).
- **In /O2 code a stack-slot difference comes from the set of locals and temporaries, not their
  order or names** (declaration reorders moved nothing in seven functions; the `odrank` model is
  /Od only). **A frame 0x10 short is often a missing `VuVec` temporary: a by-value `dv = a - pos`
  (the inlined `operator-`) where ours subtracted per component**, and a PS2 local ours merged
  with another (`pos` beside `v`) is a real local (`EdSpecialObjectControl::Process` 81% to
  effective). **An address-taken scalar declared in the block that uses it shares a slot with
  the function's temporaries** (`int key` beside `NUMTX orient`: `UpdateParts` 87% to 97%).
  **Walk a locked buffer through the lock's out-variable itself, not a copy**
  (`data = (NUVEC *)data + 1`: `PCRndrDrawItemSkin` 77% to 93%). **`l1 += F(...); return l1;`
  where the original reuses `l1`'s slot for the sum** (`SplineEditor::BezierLineLength` 78% to
  92%). **Scale a vector in place rather than through a second local**
  (`Creature::UpdateTargVel` 80% to 87%).
- **A bit test compiled `and ecx, 0x10; shr ecx, 4` is `(*(char *)p & 0x10) != 0`; a bit-field
  or `(x & 0x10) >> 4` gives `shr; and 1`** (`EdRefRigid::GetMemberData` exact). **A derived class
  with no members of its own gets its own vtable only with a user-declared `virtual ~X() {}`;
  without it constructors store the base's vtable** (`GUIWindowList`: `GUIWindow::~GUIWindow`
  exact, `GUIMaker::~GUIMaker` 85% to 92%).
- **A local holding a loaded value stored several times (`HANDLE ev = notify_event;`, then four
  `positions[i].hEventNotify = ev`) loads it once into a register** (`SoundQueue::SoundQueue`
  96% to exact). **A chain `a.pos = a.start = x;` stores `start` first** (`NuDatFileOpen`).
  **`slot = idx < 6 ? idx : 6;` gives `cmp eax, 6; mov esi, eax; jl`; the `>= 6` form compares
  the copy** (`FaceResidentManager::RenderCharInst`). **reccmp's verbose diff stops at the
  first big misalignment: when jump targets differ by a constant, disassemble both sides to
  find the missing block** (`NuDatFileOpen`'s separate `datfiles[-1].used = 0` tail).
- **A dead test (`nparams < 1 ||` where `!on` already covers it, `nparams > 0 &&` where
  `Name != NULL` implies it) adds weight to its variable; dropping it swapped the registers**
  (`Action_SetGlass`, `Action_ResetPuzzle` exact). **A `static` helper returning a struct that
  ours calls and the original inlines needs `static __inline`** (`CrossVec`:
  `AddDynamicSplineCreature` 61% to 99%). **`z = (int)(a * 16.0f / b); z++` becomes
  `1 - (int)(a * -16.0f / b)`; a float temporary first (`t = a * 16.0f / b; z = (int)t; z++`)
  gives `inc eax`** (`IndexLights`). **A switch table starting at 0 (`cmp eax, N; ja`, no
  `lea ecx, [eax-1]`) has an explicit `case 0:`** (`charbaseInit`). **A 1-bit `!b` compiled as
  `-1 - bit` is `1 - b`** (`Action_SetGlass`).
- **MSVC reuses a dead parameter's stack slot for locals and temporaries only if the parameter is
  read in the entry block; a first test of a global defeats it, a local copy of the parameter at
  the top restores it** (`AISCRIPTPROCESS *proc = processor;`: `Action_PlayMusic` 57% to 63%).
  A plain local then lands in the slot by itself (`char *to;`: `Action_RenameShootableIfTriggered`,
  where a reference-cast fake had been used). **A float spill can't share the slot of the
  variable its `fild` reads; `(float)(i + 1)` with `i++` after it makes the operand a temporary
  whose slot the spill reuses** (`GenDebIndex`, `GenDebIndexRadial`, `GenDebIndexRadialRotor`
  exact). **`RegisterBaseTypes` naming `SerialiseInt` for Short/Float/Enum is the linker
  folding identical functions, not source.**
- **`static __inline` can be over budget where the original inlined: `static __forceinline`**
  (`AIRowStep`/`AIRowSetTurn`/`AIGroupReverse`: `RowMoveTowards` 21% to 51%). **`throw()` on a
  constructor/destructor stops its members' constructors/destructors inlining under `/EHsc`**
  (`SceneObjectHelper` constructor 43% and destructor 20% to exact). **A helper in our exe with
  no original address is usually a linker fold, not an inline: check the original's call target
  first** (`BoxesOverlapTC` vs `BoxesOverlap`; a deleting destructor stuck at 91% calls the
  base's folded destructor). **Where the original calls `VuVecMagOut` (0x48e980), call it**
  (`GUI_DrawHealthBar`; `NewStatusSilverCanisters::SubProcess` inlines it).
- **An element pointer into a loop-indexed table (`VuMtx *Spine = &Parent->Toy.SpineJointsMtx[JIndx];`)
  lets MSVC strength-reduce the table as the original does** (`SpineResidentManager::RenderCharInst`
  54% to 95.6%). Where the original loads an element once and reloads after a call, use the
  pointer for the `if` and first read only (`unsigned short *rc = &StaticRoomCounts[j];`, the
  loop bound still `StaticRoomCounts[j + 1]`: `PickupManager::Slot30` 62% to 80%). A pointer
  local where the original has none costs a register and lowers the score: re-measure each.
- **The same call with a different `lea` offset (0x15b0 vs 0x15f0) is a wrong member, a logic bug**
  (`FPSPlayer::ProcessTarget` read `TargetMtx` where the original reads `PreZoomCameraMtx`).
- **More register-rule fixes:** a `switch` that is an if/else-if chain in the original moves the
  callee-saved registers, since the selector copy competes (`ShaderCompilerDictionary::Expand`
  65% to 87%); a search loop whose exhausted path returns at once has its body inside the loop,
  `for (i = 0; i < 3; i++) { if (x[i]) continue; ...; break; }` (`fnGUIWindowAction` exact);
  `value = p->v ? p->v : "";` leaves the pointer ranked above `value`
  (`ShaderCompilerDictionary::EmitDeclarations` exact); where the original reloads through
  `lea esi, &Points`, write `PointList[Axis].Points[i]` in full instead of a reference local
  (`BroadPhase::Overlap` exact); write the field (`PendingSelection[2]`) instead of its cached
  local where the original reads it (`CShopRoom::RenderPipWindow` 78% to 98.7%).
- **A byte read of a stack slot that is never written, yet not folded to 0, means an aggregate whose
  other member's address is taken** (`int st[2]`, `&st[1]` passed: `Action_PathConnectionObstacle`,
  where ours had stored the parsed flag; 77% to 92%). **`dot > fovdp` gives `fcom [mem]`;
  `fovdp < dot` gives `fld; fcomp st(1)`** (`SetLocatorInFov`).
- **A value updated in place (`y += h;` once the old value is dead) hands its weight to the new
  variable's rivals** (`eduicbRenderSlider`/`SliderInt` 90%/70% to exact). **When the original
  reaches a member object's fields through a register holding its address (`lea edi, [esi+0x210]`,
  then `[edi+0x794]`), write `Obj *d = &obj;` and use `d->`; `obj.field` folds into
  `this+offset`** (`ShaderCompilerBase::CompileEffect` 68% to 93%). **`(float)(1.0f / t) *
  FRAMETIME` keeps `fld 1.0; fdiv; fmul` where `1.0f / t * FRAMETIME` becomes `FRAMETIME / t`**
  (`Creature::UpdateGlass`).
- **A reference local of a field (`unsigned char &mode = processor->action_data1;`) weighs like a
  pointer variable and leaves no code: writing the field at each use gives its weight back to
  the real variables** (`Action_BohrokFlyingAttack` 62% to 99%, `Action_SidorakHide` exact; it
  hurt `Action_Defend` and `Action_EngageShootable`, so try it per function).
- **A register rotation can hide a logic bug**: the original decremented an address-taken
  parameter in place before passing its address (`MaxIndex--; Range(&MaxIndex)`), ours passed
  a copy (`EndPointList::RemoveInterval` 69% to exact). **When the original keeps the first
  call's result in a callee-saved register across the second, give both results locals**
  (`From = ..; To = ..; f(To, From)`: `EdClass::CopyObject` exact). **A flag stored as a byte
  must be `char`; an `int` moves its rivals' registers** (`Action_DestroyShootable` 67% to
  89%). **`if (ret >= 0) {...; return ret;} return -1;` instead of `else ret = -1;`**
  (`GUIMaker::PreScanString` 83% to 93%). **A global passed to an inlined `__forceinline`
  call keeps its own parameter copy in a register; a local copy is propagated away**
  (`NuGobjDestroyAll` 48% to 71%).
- **A value loaded into ecx, tested, then copied to its callee-saved home is a ternary `x = a > 0
  ? a : b`** (`EdClass::SerialiseObject` exact). **`int ok;` assigned `ok = 0;` later gives
  `xor eax, eax; setne al`; `bool` or `int ok = 0;` don't** (`GUIMaker::SetLanguage` exact).
  **`memset` on a three-float struct shares one zero register; three field stores give three**
  (`rtlResetEx` exact; not universal: `rtlCalcLights` got worse).
- **MSVC hoists a constant (0, -1, a mask) into a register when its weighted count of immediate
  uses reaches about 2 (about 4 if it must live across a call): dword/word stores and
  non-zero compares count, more in loops and shared tails, less inside `if`s; byte stores and
  `push imm` don't count but use the register once it exists; zero compares count only in a
  loop. It then competes with the variables for callee-saved registers. Locals, `const`,
  `register` copies of the constant are all propagated away, so steer it by the number and
  place of uses: repeating a tail store inside the branch (`...; x = 0; return; } x = 0;`)
  removed an unwanted zero register** (`NuRndrStencilShadows` 65% to exact).
- **The original can keep a different constant in one register per region of a function
  (320.0f, then 7, then 5 in ebp: `GUI_StatusMaskIcon`); an early `pop esi; ret` before the
  other pushes only appears when no hoisted constant is live at entry (`RowMoveTowards`).
  Removing a long-lived local that competes for the callee-saved registers is the first thing
  to try** (`Help::ProcessHints`: `ToolTips[52]` stored inside its block, 71% to 74%).
- **A function ending `call; ret` uses `pop ecx` for the 4-byte cleanup unless an integer return
  value is live, then `add esp, 4`** (the matched originals with `add esp, 4` tails all return
  ints or pointers; `NuVecDist`/`NuPowFast` are unexplained exceptions).
- **A widened (`movsx`/`movzx`) argument inside an if/else arm that joins the next statement makes
  MSVC pop the arguments before an esp-relative `fstp` of the call's float result; a `char`
  parameter, a constant, an `int` flag or no join keep store-then-pop** (`NuGCutLocatorCalcMtx`,
  unsolved there).
- **A function with a `/GS` cookie (a used `char` array) loads every register parameter in the
  prologue; without one, MSVC sinks the load to the parameter's first use** (the exact
  `NuFParGetOptionalFloat`). Check for `xor eax, esp` before chasing an "early load"; copy
  locals, `register`, `const`, dead locals and block wrappers don't move it
  (`ShaderGenWriteHeader`).
- `llvm-objdump` stops decoding msvctest objects at their `.lf` symbol: disassemble the
  `.text` section with capstone instead.
- **A conditional jump to a shared `ret` goes to the LAST `ret` copy for every source form and
  every optimisation flag set tried** (30+ forms, nine flag sets; the five boss
  `*_ProcessConstraction`, `SoundQueue::GetStatus`); only a tail call ending the last block
  flips it. Where the original jumps to the first `ret`, leave it.
- **The original's inlined `VuVec` `+` can put the operands the other way round from the
  out-of-line operator: a separate `__forceinline` member (`AddFwd`, `x + v.x`) for those
  sites** (`GjkFacet::getClosestPoint` exact).
- **A chained store `A.y = B.y = v` gives `fld; fst; fstp`; separate stores reload**
  (`DrawDebugDraw` 22% to 67%).
- **An uninverted loop head that every back-edge jumps to means the source had a real `goto`
  to a label before the loop; a bare `for(;;)`/`while` gets inverted, its test duplicated
  into a shared tail** (`ShaderCompilerParser::ProcessDirective` 35% to exact,
  `LoadSourceLines` 38% to 64%). The working form is `L: x = head; while (x != NULL) { ...;
  goto L; }`: the `goto` must end a `while`/`for(;;)` body; `L: if (x) { ...; goto L; }` is
  inverted again (`CreatureManager::~CreatureManager`, `PickupManager::Reset`,
  `AIScriptProcessStateConditions` exact). A backward `jmp` to a block ending in `ret` is
  tail merging, not a loop: don't chase it with a `goto` (`WithinConnection` dropped 69% to
  59%).
- **Base fields stored before the payload: the derived class's init list calls a base
  constructor that sets them; body assignments store them after** (`ShaderNodeDefine`: 7
  parser functions exact).
- **A local array zeroed with one store then `rep stosd` is `int a[N] = {0}`, not `memset`**
  (`EmitAttribute`). **A caller's `movsx eax, ax` after a call means the callee returns
  `short`** (`Crc16Reverse`).
- **A nu2api file can still need `#pragma optimize("p", on)` around a float-heavy function
  whose original spills every float assignment (`fstp [x]; fld [x]`)** (`GenericDebinfoDma
  TypeUpdate` 46% to 99.6%, `NuPartDrawBatch`).
- **Bitfield equality is `a->attrib.f != b->attrib.f`, not word casts** (`NuPartDrawBatch`).
- **A colour block `r = F1; ...; if (flash) {r = F0; ...}` hoists the common loads; the original's
  `if (flash) {F0} else {F1}` doesn't** (`APIMenuDrawGameState` 44% to exact).
- **A local copy compared against several constants gets jump-threaded; reading the field in
  each compare gives the original's fall-through** (`PcPadMask` 78% to exact).
- **`n = strlen(s)` with `n + 1` at each use, not `n = strlen(s) + 1`** (`ArenaCopyString`: `inc`
  vs `lea`). **Signed `x / 8`, `x % 8` give the `cdq; and 7` and `and 0x80000007; jns` forms;
  `>>`/`&` the short ones** (`PreparingForSpecialMove`).
- **`tools/difftriage.py` classifies each near-miss's remaining differences from the report
  (register renames, stack-slot shifts, other)**: functions with one or two "other" pairs are
  the ones a single fix can finish. Many such are known artifacts (folded base destructors in
  deleting destructors, folded templates and vtables), so check the roadmap first.
- **A bool return compiled as `xor ecx, ecx; setge cl; mov al, cl` wants `bool ok = <cmp>;
  return ok;` for the original's single `setge al`** (`CShopRoom::CanBuy` 91% to exact).
- **`rep movsb` with a constant count is a byte `for` loop copying a char array; constant-size
  `memcpy` gives `movsd`** (`Profile::ActionPendingBionicleLevel` 43% to exact).
- **Zero stores through eax right after `xor eax, eax` are a `memset` expansion; through a zero
  register like ebx they're plain stores or a loop** (`Profile::NewGame`).
- **`[edi+edx]` vs our `[edx+edi]`: index a typed array member (`p->scriptparams[ix].name`) or
  take a `bank = m_DataBank + i` local, not byte-offset arithmetic** (`xConditions` exact,
  `GUIMaker::Process` effective).
- **Clamping through `float *` locals blocks the original's interleaved loads; write the member
  names directly** (`FPSPlayer::ProcessRecoil` 97.6% to exact).
- **A loop body repeated 4 times plus a remainder loop is MSVC's own unroll: write the plain
  loop** (`PCRndrDrawItemSkin`). **A float clamp written as one ternary stays on the FPU
  stack; an if-chain stores a local** (`NuRndrBloom`).
- **Runs of six stores per sprite come from an append-one-vertex helper (`arr[n].pos = v; ...;
  n++`), one induction pointer per field** (`PCRndrDrawItemFaceOn` 15% to 58%).
- **`th = tw = x;` shares one slot; two statements `tw = x; th = x;` give the original's CSE
  temp copied into both** (`eduicbRenderTexturePick` 36% to 83%). An RGB pack written with `+`
  rather than `|` gives the original's `add 0x8000` form (`eduicbRenderColourPick`).
- **One function-level `VuVec a` reused with `a.Set(...)` keeps the frame small; per-block
  `VuVec` locals multiply it and trigger unrolling** (`SelectPoint` 16% to 48%).
- **Out-of-line `VuVec` operators the original calls return `this` (`mov eax, ecx`): declare
  them returning `VuVec &`, define them outside the class with their markers (an in-class
  definition gets no report entry), and call through a member pointer where the original
  calls** (`VuVec::operator+=`/`*=`, `PushVec::operator-=`; `TerrainCharacter::Move`).
- **`fcomp; test ah, 5; jnp` is a reject-form `if (!(a < b || ...))`, not `a >= b`**
  (`AddTerrSegmentsFromSpline`).
- **Writing members through `VuVec *p = &member;` makes the compiler re-read them as the
  original does** (`TerrainCharacter::SetRadius` 50% to 87%).
- **Two functions with identical original code can have differently written sources: copy
  the better-scoring body** (`MtxMul` `0x452620` 63% to 88% from download.cpp's copy).
- **A float `!=` stored into an int: `v |= (a == b) ? 0 : 1;`** (`rtlCmp` exact). **`x == 0 ?
  1.0f : 1/x` laid out divide-first is `x != 0 ? 1/x : 1.0f`** (`SetPalNtsc`).
- **A float global assigned a constant with `mov [g], imm` (no FPU): `*(int *)&G = 0x...;`**
  (`SetPalNtsc`, 15 table globals, 55% to 88%).
- **An inline helper's NULL guard is part of every caller it inlines into** (`GenSplineGet
  NumPoints(void *)`: `GenSplineGetPoint` 30% to 81%).
- **An abstract class's destructor is implicit in the original (`jmp Base::~Base`, no vptr
  store): delete the declared empty one and mark the generated one `SYNTHETIC`**
  (`GjkConvex::~GjkConvex`, `BoxGeom::~BoxGeom`; `__declspec(novtable)` also removes the
  constructor's vptr store).
- **A function-static array whose guard and constructor sit inside a branch in the original
  is declared inside that branch** (`ClipFeatures`' `Planes`).
- **An empty `switch` is deleted; the original kept one whose cases assign a dead local**
  (`GUIList::CreateDynamicEntries`). **`/ 127` on `(c >> 24) & 0xff` is signed: `(int)`
  shifts** (`GUIIcon::Draw` 33% to 99%).
- **Read a switch's jump table before deciding cases are no-ops**: `fnParseBegin`'s table
  sends types 7-10 to one block; ours made 8-10 empty, a logic bug the smoke test found.
- **A static helper that gets register arguments in our build where the original's callers
  push them: make it non-static** (`AIScriptFindRefScripts` 68% to 93%; it also made
  `AIScriptInitConditions` exact).
- **A constant-trip `for` containing a 64-bit `2 << i` is unrolled; `do {...} while (i < 4)`
  keeps the loop and its `_allshl` calls** (`AIScriptProcessorInit` 36% to exact).
- **`a*b + c + d` the original computes as `c + d` first needs two statements: `r = c + d;
  r = a*b + r;`** (`Action_GoToOrigin`).
- **A function that re-reads a member or global in every statement has no local for it**:
  write the full expression each time (a macro helps); a local pointer spreads the diff over
  the whole function (`CharacterResidentManager::LoadLevelData` 46% and
  `WeaponResidentManager::BgProc` 44% to exact).
- **A local the original keeps in a dead parameter's stack slot is `(T *)&param`**: it fixes
  the frame size (`toyAnmBeginConstract`'s `vfx_poi` in `type`, 66% to 95%).
- **`cond ? NULL : "str"` as an argument, where the original pushes in two branches, is two
  calls in an if/else** (`WeaponResidentManager::BgProc`).
- **A call whose first argument depends on a branch: write the call in each branch**; the
  compiler cross-jumps the common tail as the original does (`ButtonWall::Render` 79% to 93%).
- **A byte field returned with `movzx eax, [field]` reloaded at the end: the function
  returns `int`, with one `return Field;`** (`CShopRoom::UpdateShopContext` 72% to exact).
- **A shared address in another object's range can be this file's static, folded by the
  linker: move it into the caller's file with that address's marker** (`EffectsMtxMul`
  `0x42f750`, frontend.cpp's `MtxMul`). **`cmp 3 / cmp 1 / cmp 2` is an if chain, not a
  switch** (`ButtonWall::Process`).
- **Read an odd constant's value from the exe before assuming it**: a float in .rdata next
  to a string can be a real constant (`DebrisProcessGeneration`'s `+ 99999.0f` at
  `0x5dae34`; ours had `+ 0.04f`, a behaviour bug).
- **A local stored, then reloaded around a compare, is not evidence for `volatile`** (the PS2's
  `DebrisDraw` keeps `drawflag` in a register and has no `pass`; the volatile audit removed both);
  a zero register the original stores from comes from a chained `a = b = 0;`.
- **`c += NuStrLen("x="); f(c);` where the original adds in place (`add esi, eax; push esi`);
  `f(c + NuStrLen("x="))` gives `add eax, esi`** (`Action_SetEvent` 16% to exact; per site).
- **A raw `push 0x5cxxxx` on the original's side is a string literal without a `// STRING:`
  marker: read it from the exe** (it can differ from ours: `StrafeAttack` searches `"times"`).
- **A function that first tests the `init` argument with nothing loaded before has its whole
  body under `if (init)`** (`Action_Shockwave`: ours ran every frame).
- **`float pct = f(); (int)(pct * (float)x)` gives `fild; fmul st(1)`; inline it gives
  `fimul`** (`Action_SetMinHealth`).
- **`int c = NuRandInt(); draw(..., c, ...)` calls before the constant pushes, as the
  original does; `draw(..., NuRandInt(), ...)` pushes first** (`Creature::Render`).
- **Copy a `NUVEC` member into a `VuVec` local as `*(NUVEC *)&p = member;`** (one register
  pointer, three moves), not three float assignments (`Creature::Render`).
- **`if (a || b) {S}` vs the original's second compare jumping back into S: write
  `if (a) {S} else if (b) {S}` with S duplicated; MSVC cross-jumps the copies**
  (`FPSPlayer::ProcessRecoil` 59% to 98%, `ProcessHealthPulse`).
- **A local pointer to a sub-object is CSE'd into a register where the original addresses
  `[reg + const]`: use the accessor each time** (`FPSPlayer::ResetToMtx` 91% to exact).
- **A struct of `VuVec` members copies through `operator=` calls; an `int[N]` struct of the
  same size copies inline** (`FPSPlayer::Terrain`'s `TerrRot`).
- **A float literal must round to the original's bits**: check the constant's hex in the
  exe (`0.07222222f` is `0x3d93e93e`, the original's 13/180 is `0x3d93e93f`:
  `0.072222225f`). reccmp compares float constants by value name, so a one-ulp difference
  doesn't show in the score (`Profile::CalcGameCompletion`).
- **`tools/floatdata.py` lists hunks where the original reads a float from data and ours a
  constant**; a float right after a named 4-byte global is its own global, not a field
  (`NextCheckHalf` after `SetDbgY`). `mag / (A < B ? A : B)` with no local gives the
  original's choice between two `fdiv [mem]` (`Creature::UpdateAiPad`).
- **A loop counter in a stack slot in ours but a register in the original: move `i = 0` to
  just before the loop** (`CharacterResidentManager::ProcessDebugStuff`, 76% to effective).
- **A value loaded at function entry, before the first branch, is an initialised
  declaration** (`int n = Game.LevelsAvailable->NumLevelsAvail;`, `Profile::GetLocked`).
- **`TheProfile.X()` from inside a `Profile` member loads `ecx` from the global; plain `X()`
  passes `this`**: match what the original loads (`Profile::GetAllAchievements`).
- **A float constant the original loads from memory (`fmul dword ptr [<OFFSET>]` where ours
  has an immediate) is a data global: annotate it (value from the exe) and use it**
  (`RenderFootPrints` `0x604af0`, `ProcessComplexShadows`: 5 levelmgr functions exact).
- **A call to `<OFFSET>` that looks empty can be a real `jmp` thunk to the folded empty
  function: write it as a tail call in a file other than the empty function's**
  (`NuOnlineAchievementAchieved` `0x56ca20`; `Profile::UpdateBionicleUnlocksAchievments`
  exact).
- **`mov [x], 0` beside stores of a zeroed `eax`: that store came before the `memset`**
  (`NuFileExtInit`). **Three adjacent stores in doubt: try all six orders** (`NewCast`).
- **Two locals sharing a slot in ours but not the original: assign the later one before the
  earlier one's last use** (`SetOverrides`: `last_argc = argc` before `argv = ptr`).
- **An unsolved three-term squared sum: try the inline `v.Dot(v)`** (`WaterArc::Process`).
- **Switch case bodies are laid out in source order: read the order from the jump table's
  targets and write the cases that way** (`ToyResidentManager::ProcessCharAnim`,
  `toyMoveHit`: 83% to exact). Identical bodies written separately keep the jump table;
  stacked labels collapse it into compares (`FPSPlayer::CanIFireYet`).
- **When the original calls the second operand's function first (`NuStrLen(fmt)` before
  `NuStrLen(cur)`), put that call in a local first** (`eduiItemTextPickSetFmt`).
- **`memset(&hdr, 0, sizeof hdr)` on a two-pointer header gives the original's two dword
  stores** (`ResetAIMessageSys` 64% to exact). **`dist = f(); rng = p->goal; if (rng * rng >
  dist)`** matches where `f() < p->goal * p->goal` gives `fcompp` (`AIMoveDirectlyTo
  Destination`).
- **`cmp N; jl` is `x >= N`, not `x > N - 1`** (`AISysLoadPakFile`'s version tests).
- **A per-function inline `operator new`: a tagged overload `operator new(size_t, int)`
  `__forceinline`, defined before the marked one, used as `new (0) T(...)` behind a per-file
  `#define`** (`DynoScene::CreateBox` 39% to 69%).
- **A helper the original inlines in one caller but calls elsewhere: add a second `static
  __forceinline` copy for that caller** (`AIScriptStrDupInl` in `xConditions`, 80% to 98%).
- **A byte load and `not cl; and ecx, 1` on a parameter means the source narrowed it:
  `(~(unsigned char)Flags) & 1`** (`Creature::GenericDamage` 74% to 89%).
- **One out-of-line operator result passed to two calls: take its address once**
  (`NUVEC *p = (NUVEC *)&(v->*Neg)();`); a reference or value local copies it and `-*v`
  inlines it (`WeaponManager::ProcessBullets`).
- **Separate pushes before the same call in each branch are separate call sites**, not shared
  argument locals, which spill (`FPSPlayer::ProcessTarget`, `NewSeekHalfLife`).
- **Two branches that are instruction-identical in the original are identical in the
  source**: compare them (`objdump` both, `diff`) before writing the second one differently
  (`PCStencilCylinder`, where ours used an uninitialised vector).
- **A "constructor" that doesn't return `this` in `eax` is a plain method**
  (`VuMtxAt::SetIdentityAt` 8% to 63%). **A callee called with `mov ecx, this` and stack
  arguments is a member of the caller's class**, whatever its name (`ScenePresent`).
- **A static with register arguments may take only some in registers: try the parameter
  orders** (`MtxAdd`, 2% to 99% as `(Out, A, B)`).
- **`goto done` to a shared tail merges more than the original; nested ifs ending in the
  common statement match** (`GUI_GetSelectedLevelName` 59% to exact).
- **Clearing a vector without an EH frame is `v.~vector()`; `swap` with a named empty local
  adds one** (`ShaderCompilerParser::ClearIncludes`).
- **`VuVec a = *p;` (copy-construct) schedules the copy like the original's struct copy;
  `a = *p;` goes through our `operator=`** (`VuVecDotXZNormFirst` 48% to 94%).
- **`#pragma optimize("p", on)` reproduces int-to-float rounding through a float temp in
  nu2api/gamelib too** (`DebrisWrapPosition` 54% to 91%).
- **`1 << (x & 31)` emits an extra `and ecx, 0x1f`: write `1 << x`** (five bosses'
  `*_AttackOpponent`, 91-92% to exact; the mask also moved a store).
- **Keep a C file's file-local globals `static`**: un-static'ing vfx_ed.c's `editing_key` and
  `timeline_zoom` to share them made MSVC reload them after every call, and 13 callbacks fell
  (`cbEffectPasteKey` 100% to 56%).
- **Calling a C++ thiscall member from C: `T __fastcall f(this, int unused, ...)` plus
  `#pragma comment(linker, "/alternatename:@f@N=?mangled")`** (`EffectsEdProcessTimeline`
  calling `VuMtxMulOps::MulAssign`); costs one `xor edx, edx` per call.
- **The first block after a `jcc` is the `if` body: write the then/else in the original's
  block order** (`ShaderGenWriteVertexShader` 71% to 95%, `RegisterShootableSingle`,
  `PcCtlInitText`). Joins reached by `jmp` are the compiler's tail merging, not gotos.
- **MSVC merges identical call tails across branches: write the natural duplicated calls**
  (`NuStrCat(buf, "a")` in both arms); a shared `line` temp loses the merge (`WriteVertexShader`).
- **A constructor declared `throw()` drops the caller's EH state around `new (...) T(...)`**:
  if the original's caller has an SEH frame, the constructor wasn't `throw()`
  (`SpecialObject`, `RegisterShootableSingle`).
- **`v = 0; if (a < b) v = 1;` gives `xor; test; jp; mov reg, 1`; `v = (a < b)` gives a
  `jmp`** (`cropToCircle2`).
- **A frame much larger than the locals it touches is an aggregate (a struct or array) one of
  whose member addresses escapes to a call: MSVC keeps the whole aggregate, while a dead
  array on its own is dropped** (`PCStencilCylinder` 0x2ac, `PCStencilEllipsoid` 0x274, each
  0x194 more than used; the member layout is still unknown).
- **A frame much larger than the locals it touches can't be reproduced with a dead array**:
  MSVC drops it (`PCStencilCylinder`: 0x2ac reserved, ~0x118 used). Nor can a self-assignment
  (`m->_13 = m->_13`, `VuMtxSetRotateX`). Note these and move on.
- **Identical store tails in `case` arms merge only when they are the last statements of
  each arm, in the same order** (`PcCtlInitText` 94% to 99%).
- **Don't cache a field in a local when the original reloads it** (`item->unknown_28` in
  `PCRndrDrawItemSkin`, +10%); declaration order of pointer locals doesn't move register
  allocation (10 orders tried).
- **A bump allocator's `MemPtr->intaddr += sizeof(X)` gives the original's `mov ecx, esi; add
  ecx, N`; `s8 = (char *)obj + N` gives `lea`** (`CreateCutSceneInfo` and its three siblings,
  41-93% to exact). Constructors inlined behind `lea; cmp; je` this-checks are
  `if (obj != NULL) { new (obj) T; p = obj; }` (`CreateCutInfo` 27% to exact).
- **A `do/while` over an `int &` counter gives `lea eax, [ecx+1]`; the original's `inc ecx;
  mov eax, ecx` is a plain `for`** (`SquiggleMgr::Add`).
- **When the loop-skip branch jumps straight to `ret` past a store after the loop, the store
  is inside the guard: `if (n > 0) { do {...} while (...); store; }`**
  (`loadsaveCallEachFrame`).
- **A trailing `return 0` shared with an early-out is `if (ok) { return expr; } return 0;`**;
  `if (!ok) return 0;` first duplicates the epilogue (`SoundManager::MusicChangeRequired`).
- **A block the original inlines in several functions wants a `static __forceinline` helper**;
  plain `__inline` stayed a call (`NuRndrBurstObjEnd` 19% to 92%). Not everywhere: the same
  helper in `NuRndrQueueGobj` made it worse, so keep each caller's own shape.
- **An empty-bodied virtual destructor that only resets base vtables is the implicit one**:
  leave it undeclared and mark it `// SYNTHETIC:` `Class::~Class` (`SpecialObjectManager`
  `0x502190`, 40% to exact).
- **A class with two polymorphic bases compiles the secondary base's overrides with `this`
  already adjusted**, so `[ecx+0x10]` field offsets come out right without thunks
  (`SpecialObjectManager::GetNumObjects`).
- **A 16-byte-aligned vector type (`_VUVEC`) for local positions fixes a 0x10 frame-size
  gap** (`RndrDebugLine`, 72% to exact). `*(__int64 *)oc = 0` for a zeroed `char oc[8]` stops
  the first `|=` folding into a `mov` (`NuCameraClipTestExtents`).
- **A function-local `static` with a guard flag needs its type at file scope**; a struct
  declared inside the function gives "debug data out of sync" (`CalcPoiMtx`).
- **`a = b - c` on `VuVec` into a local gives the original's temporary plus copy**; field
  stores or `VuVec(x, y, z)` don't (`EdObjectNameControl::Process` 63% to 99%).
- **C code reading a C++ global: `#pragma comment(linker, "/alternatename:_x=?x@@3HA")`**
  (nurndr.c's `cpu_sse`); hook.py resolves the alias to the global's address.
- **An empty stub in the same .cpp as its caller is inlined away, and the caller's call
  disappears** (`ShaderGenGenerate` 44% to exact once its callees' stubs moved to src/stubs).
- **A `static` helper used only in its own .cpp gets a register convention (here `eax` for
  the destination)**: making the five `ShaderFormat*` helpers `static` made all five exact.
- **When the original stores results into a parameter's stack slot, reuse the parameter as
  the temporary** (`SolveQuadratic`: `a = -(b / (a + a))`, 87% to exact).
- **Displacements 4 bytes past the fields, off `this + i*size`, mean `Array[i].field` written
  each time; a local `p = &Array[i]` folds the offset into the pointer**
  (`WeaponResidentManager::Unload`).
- **Source case order follows the jump table's target addresses** (`NuRndrItem`: case 5
  before 4). **Walking pointers in a small constant loop stopped MSVC unrolling it**
  (`NuPartSetRepeatBox`).
- **A /GS frame that copies pointer parameters into the frame needs a used local array**; an
  unused one gives the cookie but not the copies (`DebrisInitChunk`).
- **`return f() ? 1.0f : 0.0f;` gives the original's two `fld; ret` tails where an if/else
  shares one** (`Condition_CanSeeOpponent`).
- `tools/permute.py --try` can't score functions `find_function` resolves wrongly (the
  `ACT`/`GAMEACT` macro functions, `Credits::Process`: every variant -1.0); test those with a
  build. Keep `--try` batches to a few dozen in a big file (720 in GuiGame.cpp ran 20+ min).
- **A class with a vtable needs its `// VTABLE:` marker, or its constructor and destructor
  stay at 94-99%** (`WeaponManager` `0x5d8f40`, `PickupManager` `0x5d5100`): the vtable store
  shows as `<OFFSET>`.
- **`new char[n]` calls `operator new[]`; an original calling scalar `operator new` wants
  `(char *)operator new(n)`** (`ShaderLexicalSlice::HeapCopy`).
- **A `?:` min/max gave the original's registers where an `if` clamp didn't**
  (`cbTriggerSubMenu`, `AddColourPick`).
- **A store to an unannotated address next to a named global shows as `<OFFSET>`: annotate
  the variable at that exact address rather than reusing the neighbour**
  (`edpartLoadPage`, `edbits_part_general_page` `0x6c8908`).
- **An in-class inline member or constructor the exe emitted out of line matches with the
  `// FUNCTION:` marker directly above the in-class definition** (`SoundVoiceManagerPC::
  StopVoice`, `ShaderSourceNode::ShaderSourceNode`): the quick fix for many "called, no
  marker" entries.
- **`cpuid`/`pushfd` sample code reproduces exactly as one `__asm {}` block with labels
  written from the listing** (`CpuDetectFeatures`; `shr edi, 1`, not `shr edi`).
- **A product feeding a sum can be forced first through a temp**: `t = v0->z * c; v->z = y * s
  + t;` (`NuVecRotateX`/`Z` 91% to exact); a flat dot product written in the opposite source
  order can give the original's term order (`GetManifoldConvex`).
- **An index used three times (`a[i*3]`, `a[i*3+1]`, `a[i*3+2]`) wants a local `int i3`**
  (`MeshGeom::GetWorldTri`).
- **A hand-unrolled loop with a `break` is `do { if (!*p) break; ...; p++; } while (0);` with
  the body repeated**; a nested `for` doesn't unroll (`PcCtlMouseKeyUsed` 39% to 90%).
- **"Effective" can hide a swapped argument order**: reccmp calls a function effective when
  only its instruction order differs, and a permuted push sequence is just that. Our
  `ShaderCompilerBase::LoadFile` pushed `ParseFile`'s 3rd and 4th arguments the other way
  round from the original (our `ParseFile` was declared with them swapped). In our build it
  was consistent; hooked against the original `ParseFile`, it crashed the game at boot.
  When a call's pushes differ in order, check the callee's parameter order before calling
  the caller effective. (progress.py no longer counts these, tools/pushdiff.py; nor, since
  2026-12-22, any other moved line that passes a dependence, or register renamed
  inconsistently: tools/relocsafe.py, under reccmp limits.)
- **A float copied through an early-loaded GPR (`mov esi, [g]` ... `mov [dst], esi`) is a
  punned int local**; a float local gives `fld`/`fstp` (`NuRndrGetShadowCamera`).
- **A consistent 4-byte field-offset shift at every use is the neighbouring field**
  (`FindNearestRTL`: `.fr`, not `.r`).
- **An `__FILE__` passed by a macro needs its `// STRING:` marker at the top of the file**; one
  inside the body made the function vanish from reccmp (`SaveSystemInitialiseEx`).
- **An inlined `strlen` (`lea edi, [eax+1]; L: mov cl, [eax]; inc eax; test cl, cl; jne L;
  sub eax, edi`) is the CRT intrinsic under /O2**, not `NuStrLen` (`NuConfigWrite`).
- **Three stores of byte constants to int globals come out in a rotated order**: try the
  source permutations (`MenuEnterSave`: r, g, b gave the original's b, r, g).
- **A dead `char text[16]` local is what gives an otherwise empty function its `push ecx`
  and cookie check**; `char[4]` is optimised away (`MenuDrawInsertCard`).
- **A global defined in a .cpp and used from C needs `extern "C" { // GLOBAL ...; int x; }`**
  around the definition; `extern "C" int x;` alone only declares it (`pc_intel_extreme_graphics`).
- **`shr N; test bl, 1` chains are bitfield reads**, not `x & mask` (the filter view's flags).
- **A 1-bit field toggled with `^= 1`** gives the original's `not; xor; and; xor`
  (`cbEdClimbWallMode`); `x = !bitfield` can be `0xffffffff - bits` (`Squiggle::Process`).
- **A register copy after a null test (`test reg; je; mov ebp, reg`) is a second pointer
  assigned inside the `if`** (`CutSceneManager::ExitLevel`).
- **`if (p != NULL) { ...; return p->x; } return NULL;` gives one shared `xor eax, eax; ret`
  tail**; `if (p == NULL) return NULL;` first doesn't (`GlobalCharacterName`).
- **A constant argument pushed after an inner call means the inner call was its own
  statement**: `size = NuFileLoadBuffer(...); NuMemFileOpen(mem, size, 0)` (`0x49f990`).
- **`mov ecx, [global]; mov [member], ecx` is a float memory-to-memory copy**: assign the
  global straight to the member; a local in between gives `fld`/`fstp`
  (`ProcessDebugStuff`).
- **`(float)unsigned` shows as `fild; test; jge; fadd [2^32]`** (`ProcessDebugStuff`).
- **A flat sum of three products compiles to one of three fixed term orders, whatever the
  source order**: only the bracketing changes it (`NuVecMtxTransformArrayPC`).
- **A hand-aligned `char buf[N]` triggers the /GS cookie; `int buf[N/4]` doesn't**
  (`PCStencilPols`).
- **Declare huge pools at one element**: a full-size array makes reccmp read large
  immediates as offsets into it (dozens of false "only constants" drops; `nurndr_items`).
- **`new T` with an out-of-line constructor gets an SEH frame under /EHsc; declaring the
  constructor `throw()` removes it** (`SpecialObjectManager::CreateObject` 77% to 98%).
- **A `__declspec(align(16))` local matrix reproduces `and esp, -16`** (`charvfxPoiCB`), and
  `__declspec(align(8)) int it[2]` an `and esp, -8` iterator (`charvfxFixup`).
- **Calling a function folded into `NuEmptyFolded` with float arguments from C needs a
  prototyped function-pointer cast** (an unprototyped call promotes floats to double).
- **In C (/Ob1), a non-static function inlines into its neighbours only when defined
  `__inline`, and then still keeps its out-of-line copy** (`PCShadowViewInit` 3% to exact).
- **Making a helper `static` can give it register arguments the original's cdecl helper
  didn't have** (`MenuSaveMemory` from `BackupMenuNoFn`); and a `static` global can be kept
  in a register where the original re-reads a plain global (`charvfxAddTrackingEffect`).
- **`tools/odrank.py --fit <addr> --apply`** finds /Od local names that give the original's
  stack slots (`NvCplQuery` 83% to exact).
- **Two calls differing only in a constant argument share a tail in the original**: write
  an if/else of two calls, not `f(c ? 0xff00 : 0xffff)` (which gives neg/sbb/and):
  `CollideWithContextCamera`.
- **A `return 1;` also written at the end of the `if (...)` block, before the final
  `return 1;`, gives the original's shared epilogue**; without it the early exits get their
  own `mov eax, 1; ret` and the pushes move (`Action_SetPickupLocator` 85% to exact, and 7
  more GAMEACT actions). Sometimes the opposite: drop an inner return (`CnxController`).
- **A local initialised at its declaration puts the `xor reg, reg` (and the pushes) before
  the `init` test**; assign it inside `if (init)` (`Action_SetVulnerability`).
- **A load the original does above a store to `this->field` needs the global file-`static`**
  (MSVC can then prove no alias): `BgLoadIdle`, `GUI_GetNewNumSilvCans`.
- **Shrinking an oversized array can expose an undefined neighbour**: `cmdfile_buffer[1032]`
  had been standing in for the word at `0x652438`; at the right size, `ApplyFog`'s statics
  shifted and lost offsetmatch's "identical". Define the gap variable (by address) instead
  of padding an array. Check `tools/progress.py`'s total as well as regress: a lost
  "identical" doesn't show in regress.
- **Check the PS2 `globals.cpp`/`types.h` size first when globalcheck flags an array**
  (`ColliderBuffer[8]`, `HitTargetBuffer[10]`); a loop bound in the original isn't proof of
  the size (`NuPSFileOpen` loops 64 over `fhandles[32]`).
- **A `thiscall` function ending in `mov eax, ecx` returns `this`**
  (`VirtualStackAllocator::Init` 12% to exact).
- **Stack-argument helpers with no `this` (`mov eax, [esp+4]`; plain `ret`) are `static`
  members** (`PC_SHADER_HEADER::Reset`).
- **`NuMtxCopy(dst, &numtx_identity)` gives 16 dword moves through a register;
  `*dst = *(VuMtx *)&numtx_identity` gives `rep movsd`** (`PickupManager::Find`).
- **A "more faithful" rewrite can lose**: calling `NuStrLen` once into a temp, as the
  original does, took `Find` from 66% to 53% (register pressure). Compare scores before
  keeping it.
- **An address inside an existing object is a field, not a new global**: `0x64cdd0` is
  `GameDebug.DisableRenderThings`, `0x6c7710` `theLevelEditor.Scene`; separate globals
  there gave 8 false "unnamed address" drops (`LoadLevel`).
- **Two stores of one float constant: `a = b = C`** gives the original's `fld; fst` with the
  later store sunk past the join (`SetPalNtsc`).
- **A callee defined anywhere in the same file changes its callers' code**, not only when it
  comes first: with `CreateInstPuzzleByName` (98%) defined in levelmgr.cpp, `FindShootable`
  lost 0.5% (`#if 0` on the callee restored it exactly). A not-yet-exact callee can cost its
  callers in the same compiland; the original's callers were built against the original
  callee.
- **A struct copy can be partial in the original**: count the dword moves before writing
  `a = b` (12 moves after a 16-dword save is rows 0-2 of a matrix only). `FPSPlayer::Terrain`
  restored all four rows and reset the position `Move` had just computed: wrong in the
  game, not just in the score.
- **Caching a repeatedly dereferenced global in a local** (`Avail = Game.LevelsAvailable`):
  `FPSPlayer::Process` 75% to 92%.
- **An inlined list `AddTail` plus constructor stores `next = prev = NULL` after the memset,
  then `next = NULL; prev = tail` again**: write both (`SceneManager::AddShockWave` exact).
- **A member defined `__inline` in the .cpp before its inlined use gives both the out-of-line
  copy and the inlined one** (`MusicTempo`; `MusicChangeRequired` 44% to 91%).
- **A function in the same file as its caller leaks which registers it keeps**: the caller
  stops reloading `ecx` around the call. The original's PicInPic methods were a separate
  object (`ProcessScreenDump` 100% to 97% until they moved to picinpic.cpp).
- **A last call to a `__declspec(noreturn)` function, with no `return` after it, is a bare
  `jmp`** (`NuMain`'s `jmp StartGame`); `return f()` isn't. A `jmp` into code that starts
  with pushes is a separate function Ghidra may have merged.
- **Scanning llvm-objdump output for calls: use `-M intel`**; AT&T prints `calll`, and a
  `call\s+0x` pattern silently matches nothing.
- **A pointer scan over .data finds string bytes too** ("ILE\0", wide "FF"): read the bytes
  before calling an address a jump-table target (`0x454c49`, `0x460046`).
- **A helper the PS2 inlines can be a real function on the PC, yet the original still expands
  it inline in some branches**: match each branch to what the listing does
  (`GameManager::ExitLevel`).
- **A static wrapper that only passes its arguments on is a bare `jmp`**, still its own
  16-byte-aligned function in the original: mark it (readcfg's `xLevel` and friends).
- **A stub global at an address inside an existing global** (`0x36074a0`, a row of
  `global_camera`) turns 25 unrelated functions into "unnamed address" noise: check the
  enclosing global first.
- **Switch case bodies are emitted in source order**: the jump table's target order gives the
  original's case order (6, 1, 2, 0 in `ProcessAbilityTrigger`: 73% to 84%).
- **An inlined member whose parameter lives in a stack slot** (`SetHealth` with a float) is a
  `static __inline` helper taking the object and a by-value float (`ProcessGoldMode`: 87% to
  exact).
- **A file-`static` global whose address is never taken lets MSVC move loads above stores to
  it**; making it non-static restored the original's order (`fnCharAttribFace` 98% to exact).
- **`p->Arr[i].f` with `Arr` a real member folds the array offset into each field access**
  (`esi+0x2b0+off`); a `(char *)p + 0x2b0` cast gives `lea esi, [ecx+edx+0x2b0]` instead
  (`fnCharAttribNumCutscenes` 85% to exact).
- **An `inline` member definition keeps its out-of-line copy exact and inlines into later
  callers** (`FPSPlayer::GetCharacterFromSlot`; `FaceInfo::Process` 64% to 99%).
- **A two-case `switch` gives `sub 0; je; dec; jne`** where an if/else chain doesn't
  (`FaceInfo` states: 56% to exact).
- **A scalar deleting destructor with no flag test (`call dtor; mov eax, esi; ret 4`) is
  compiler-generated**: its code comes out right by itself, and a
  ``// SYNTHETIC: BIONICLE 0x... // Class::`scalar deleting destructor'`` marker makes reccmp
  count it (11 exact this way: `Credits`, `CreatureManager`, `BaseCamera`, `LevelManager`...).
- **reccmp rejects a comment between a `// GLOBAL:` marker and its declaration**
  (`NO_SUITABLE_NAME`): put the comment above the marker.
- **`for (i = 3; i != 0; i--, w++)` with a stepping pointer stays a loop** where
  `for (i = 0; i < 3; i++)` is unrolled (`fnCharAttribBegin`).
- **A `for` with constant bounds is unrolled; `i = 0; do { ... i += 5; } while (i < 20);`
  stays rolled** as in the original (`NewStatusBoss3D::Render` 56% to 86%).
- **`a * b` on two globals loads `b` first**: for `fld FRAMETIME; fmul K` write
  `K * FRAMETIME` (`DrawLoadingPiraka`).
- **A nested call's result fed into arithmetic (`f(g(x)) - 6`) differs from the same through a
  local** (`sub eax, 6` in edx vs `add eax, -6`): `NewStatusBoss3D::Init` 85% to exact.
- **`tools/msvctest.py` on a few-line variant file** settles an expression-shape question in a
  minute, without a full build.
- **`VuVec v = F();` as a declaration passes `&v` as the hidden return slot; `v = F();` goes
  through a temporary** (+0x10 frame: `SetShadow`).
- **Small scalars fill the alignment holes beside 16-byte vector locals**, so their
  declaration order sets the frame (`JointLookAt`).
- **An immediate that happens to be an address in our build** (`and ecx, 0x7f7f7f` inside
  `_bufin`) shows as an `(OFFSET)` operand and costs the exact match; it moves with our data
  layout, not the code (`NuRndrShadowDirCol`).
- **A loop pointer starting at an unexpected member came from a local copy of the first array
  element used**: index the field directly, with no local (`UpdateBionicleUnlocksAchievments`
  35% to 60%).
- **A `test esi, esi` kept after arithmetic on a static array means an inlined allocator that
  can return NULL** (`readcfgStringAlloc` inlining `readcfgAlloc(size, 1)`; to exact).
- **`if (a == 10) {timer}` then `if (a == 10 || a == 11) {...}` gives the original's jump
  threading, which one `||` test doesn't** (`GUI_DrawMaskCan`).
- **Big local arrays' initialisers run after an early return only when declared after it**;
  `char s[1024] = {' '}` stores a byte, `= " "` a word (`GUI_DrawTextTicker`).
- **Ghidra's `FUN_` called with `mov ecx, [global]` inside a method means the source used the
  global object, not `this`** (`PuzzleSegmentCompleted`, `FindPuzzleCutscenes`).
- **Fields set through one base register (`mov edx, [esi+0xb30]`) mean a local pointer to the
  member struct** (`Init = &...; Init->...`: `FindShootable`).
- **`VuVec x(*p);` mid-function copies four dwords through a pointer register; `x = *p` goes
  through the member-wise `operator=`** (`Rahkshi_AttackOpponent` 78% to 87%).
- **`sub eax, 0; je; sub eax, 2; je` chains with a `push "str"; jmp` per case are a `switch`
  calling directly in each case**, not an if chain setting a name
  (`Vorahk_ProcessPreConstraction`, `Vorahk_ProcessStairs`: to exact).
- **`push ebx; call NuFloatRand` is `NuFloatRand(NULL)`, a different function from
  `NuRandFloat()`** (`Sidorak_AttackOpponent`).
- **A float constant loaded twice from one address is a named static**: as literals MSVC
  factors `r * 30 + 30` into `(r + 1) * 30` (`FaceInfo::beginIdle`, +20%).
- **`a * 1.5258789e-05f * 360.0f` folds into one multiply**; the original's two came from
  `((float)a * 1.5258789e-05f) * 360.0f` (`ProcessHitZone`).
- **`cond ? "a" : "b"` needs one `// STRING:` per literal**: write it as an if/else into a
  `char *` (two markers stacked on one statement fail) (`FPSPlayer::Initialise`).
- **A stack temporary between `fstp` and an int copy (`fstp [tmp]; mov ecx, [tmp]; mov
  [dst], ecx`) is a VuVec built by its inline constructor**: `Data->TargetMin = VuVec(x, y,
  z)` (`ShootableUpdateMtx` 77% to 97%).
- **An empty method the linker folded into `NuEmptyFolded`** (`lea ecx, [esi+0x60]; call
  0x5af030`): declare it only and alias it with `#pragma comment(linker,
  "/alternatename:?DebugDraw@TargetInfo@@QAEXXZ=_NuEmptyFolded")` (`ResetShootable`).
- **A function-local static of a type with a constructor gets a guard flag**; the original's
  had none, so use a POD holder (`GetPointOfInterest`'s `TempPoi`).
- **A loop unrolled four times that breaks on an invariant flag** is `do { if (!Active)
  break; B(0) ... } while (0);` written out (MSVC doesn't unroll the `for`):
  `DayNightStuff::Process` 40% to 56%.
- **Two block-scope locals share a stack slot only in sibling blocks**, never when one block
  encloses the other: `DefaultAttack`'s `v` temporary needs its own `{}` beside the block
  holding `Up` and `Left`.
- **The same inline written at two sites can come out once inlined and once called**, as in
  the original: `Dir = -*(VuVec *)row` in both branches (`LimitTrajectory` exact).
- **Inline `__asm` written straight into a function that also uses its arguments gives it an
  `ebp` frame**; the original's `esp` frame came from an inline function holding the asm
  (`float BossVecMagnitude(VuVec *v)`; `mov eax, v` becomes `mov eax, offset g` for a
  static): the six boss `*Process` functions, 84–87% to 99%.
- **An early-return test laid out inline (`jne ret_block` ... `je skip`, the return block in
  the middle)** came from an inline function returning 1/0 (`if (...) return 1; return 0;`)
  instead of the bare `||` condition (`BossCinematic`, the same six functions).
- **A marker can sit on the previous function's jump table**: when the original's first
  bytes at a marker read as code addresses just below it, the function starts after the
  table (`Sidorak_ProcessConstraction` `0x415060` to `0x415070`, 88% to 98%; it also made
  the previous function exact).
- **`g++` comes out as `inc [g]` when nothing else is stored after it**; the original's
  load/inc/store came from `Timer = -1.0f; SubPhase++;` (the other store first):
  `Brutaka_Hide` 94% to exact.
- **Look-alike functions can use swapped fields** (`WALKSPEED` 0x18 / `RUNSPEED` 0x1c): read
  the offsets in the diff before changing the logic (`GetCharacterGoalSpeed`).
- **`memset(&x, 0, sizeof x)` keeps zero stores that field-by-field zeroing loses** to
  dead-store elimination when fields are assigned after (`DieExplode` 36% to 58%).
- **Ghidra's function list misses small real functions** (`0x426490`, `0x429400`): check the
  gaps between marked functions before calling a unit done.
- **Ghidra's x87 compares can flip the relation**: `(a < b) != (a == b)` is `a <= b`, and
  `(a < b) == (a == b)` is `a > b`; read the `test ah` mask and jump in the listing
  (`Action_EngageOpponent`).
- **`int i = 0;` at the declaration vs `i = 0;` before the loop moves the counter's register**
  either way: try both (`Action_EngageShootable` 77% to 85%).
- **An empty constructor the original's linker folded into another one**: declare it only, and
  alias it with `#pragma comment(linker, "/alternatename:??0X@@QAE@XZ=??0VuVec@@QAE@XZ")`;
  a body in the same file lets the compiler drop the vector-constructor-iterator call, and a
  body in a separate file has no original address for the hook (`LoadMtx`).
- **A global the original never caches across a wait loop on another thread is `volatile`**
  (`DAT_006518d8`, the loading stage: never held in a register over 35 references, `mov ebx, 5;
  cmp [g], ebx` in the wait loop): `LoadingScreenLoop` 83% to 98%; every extern must say volatile
  too. `mov eax, [g]; inc eax; mov [g], eax` alone is not evidence: it is the original's usual
  `g++` (160 sites over 105 globals against 49 `inc [g]`).
- **`#pragma pointers_to_members(full_generality, multiple_inheritance)` before the class's
  first declaration** gives the original's `this += adj` member-pointer calls
  (`Creature::UpdateWeapon` 67% to 80%).
- **`if (vol != Pref)` stores the float to a dead argument slot and reloads it; `if (Pref !=
  vol)` keeps it on the FPU stack**: put the local's side first (`GUI_SFXVolProcess`).
- **`x->p->f = Call()` loads `p` after the call; `T *b = x->p; b->f = Call();` before it**
  (`GUI_GetCurrentInvert`).
- **windows.h turns `GUIMaker::FindWindow` into `FindWindowA`**: `#undef FindWindow` in files
  that include pcdisplay.h.
- **`if (g && g->n == 0) g = NULL; return g;`** avoids the `neg; sbb; and` select that
  `return g->n ? g : NULL` gives (`AiLocatorGroupSys::GetLocatorGroup` 33% to exact).
- **Where `i = 0` sits decides whether the zero register is reused for float-zero stores**:
  set it just before the loop to keep immediate stores (`AssignRandomLocator` 65% to exact).
- **`fucompp` of a value against itself, then `jp`, is an `x == x` NaN guard** around the body
  (`TerrainCharacter::ProcessBegin` on `Mtx.m[3][0]`).
- **A diff that ends in `+pop ecx; +ret` (or `+ret 8`) after the original's last line** is
  reccmp cutting the original's range short, not a source problem (`NuVecDist`, `NuPowFast`).
- **Run the permuter on every near-miss whose diff is only register or slot shuffling**: it
  found a one-statement move or a comparison flip that reading missed (`GUIWindow::Activate`,
  `EdInputContext::Update`); sibling functions often take the same fix
  (`GetManifoldTerrainEllipse`/`Sphere`).
- **Named bitfield tests load the flags word once into a register**; a cast-and-mask gives
  `test byte ptr [m], k` (`FPSPlayer::ProcessCheckpoints` 71% to exact).
- **A tail the original duplicates in each switch case** is a full `return` in each case; a
  shared tail after `break` gets one copy and jumps (`CalcRanking` 85% to exact).
- **A thiscall through a pointer the original never null-checks still needs the member
  declaration**: `((GUIMaker *)p)->DataSetLoaded(1)` gives `mov ecx, p`; a C declaration
  passes it in eax (`LoadLevelFn`).
- **`x = g * FRAMETIME + x` gives `fld g; fmul FT`; `x += FRAMETIME * g` the reverse**
  (`LevelManager::ProcessCustomFade`).
- **A call's argument that is itself a call (`Move(AIPathFindLocator(...), 5.0f, 1)`) gets
  its constant pushes hoisted**: a local for the inner result restores the original order
  (`Brutaka_ProcessConstraction` 45% to 97%).
- **A sum of `char`s loads in reverse source order** (`[1] + [5] + ... + [21]` loads `[21]`
  first; `BrutakaProcess`).
- **`reccmp --verbose` in a pipe can hang** (wineserver inherits it): redirect to a file.
- **`x * c + x * c - 1.0f` gives `fmul; fadd st, st; fsub`**; `x * c * 2.0f` folds into another
  constant (`TargetManager::Render`).
- **Check a helper's argument convention before its arithmetic**: a "static" helper whose
  original takes stack arguments (`[ebp+8]` return pointer) is non-static; dropping `static`
  made `VuVecMtxTransform` exact (52% to 100%).
- **Product operand order isn't the source's**: swapping `a * b` changed nothing in 8 of 8
  trials; the term's position and the sum's form decide it (`MtxMul` `0x423b20`).
- **Five matrix helpers with register arguments (`0x41d750`, `0x423b20`, `0x452620`,
  `0x489e00`, `0x405430`) all miss on the order of the sum terms**: temporaries
  `x = ..; y = ..; z = ..; r = x + y + z;` got `0x423b20` to 88%; no form is exact yet.
- **A jump-table case that points at the default block is left out of the source**; keep
  `default` separate from an identical case (`ToyFootstepPoiCB` 89% to exact).
- **`if (!a) return 0; if (!b) return 0; ... return 1;`** gives a shared early-return tail;
  nested ifs put it at the end (`DirectLoadPiraka`).
- **A static helper with no non-static caller yet is dropped**: a `// STUB` caller in the same
  file keeps it emitted until the real caller exists (`DrawLine_Now` via `DrawDebugDraw`).
- **A member that reads a global instance's fields compiles to absolute addresses through the
  global, `[esi+N]` through `this`**: write `GameDebug.X` where the original has absolutes
  (`DebugSupport::Draw`).
- **`int x; if (c) x = 1; else x = 0; f(x);` gives two call sites** (`mov eax, 1; push eax;
  call` / `xor eax, eax; push eax; call`); a ternary argument merges them (`EffectsManager::Slot30`).
- **Several literals in one call each need their own `// STRING:` line**: put each argument on
  its own line with the marker directly above it (`EffectsManager::EffectsManager`).
- **A local `VARIPTR &ptr = *Buf.MemPtr` keeps the pointer in a register**; using the global
  reloads it each time (`InitEditorClasses`).
- **`fild`/`fld`/`fsub` of a `.data` address is a mutable tunable**: define the global with its
  exe value and a GLOBAL marker (`KAMIKAZEETIME`, `LEGOBLOCKLIFT`, `ACTIONDAMAGE`).
- **A single-case `switch` gives `dec reg; jne`; `if (x == 1)` gives `cmp [m], 1`**
  (`LevelManager::ProcessActions`).
- **`fadd 4294967296.0` after a conversion means our operand is unsigned where the original's
  was int**: cast `(float)(int)(...)` (`cbEdMemWatch`).
- **Any new member in VuVec.h, even a declaration, shifts the Dyno contact files' matches**
  (`GetManifoldTerrainBox` 92.1% to 91.3%): use a subclass or a local type (`PushVec`).
- **An accessor the original expands in one caller only**: a local `static __forceinline`
  copy there, not `inline` on the shared definition (`ManageAICreatures`' set accessors).
- **A flag-less scalar deleting thunk (`call dtor; mov eax, esi; ret 4`)** comes from an empty
  `static void operator delete(void *)` on the class (`FrontEnd`, `0x4388f0`).
- **Inlined cleanup touching several sub-objects wants a local pointer per sub-object**
  (`Map = &MapRoom; Boss = &BossRoom;`): `FrontEnd::~FrontEnd` 84% to exact.
- **An inlined member destructor with an out-of-line copy** is `__inline X::~X()` in the .cpp,
  defined before the caller that inlines it (`~CShopRoom` into `~FrontEnd`).
- **Don't add a constructor to a widely used math type for one caller**: a `VuMtx` constructor
  shifted `GetManifoldTerrainBox`/`Convex`; a derived `VuMtxAt` with its own constructor in
  the using header didn't (`FireBullet`).
- **`Dir * t + Pos` into a local is two temporaries in the original**: `TempDir = Dir * t;
  TempPos = TempDir + Pos; Out = TempPos;` (`FireBullet`, `ProcessBullets`).
- **A float local used once gets forwarded into the call; used twice it keeps its slot**
  (`GUI_DrawBossHealthIcon`: named `barsize`/`barHeight` 93%, inline 87%).
- **An x87 sum's operand order can follow where an operand was first computed**:
  `uv[1][0] = uv[0][0] + icon->w` (the stored uv) matched, `icon->u + icon->w` didn't
  (`GUI_DrawZamorSphere`).
- **A float literal the original reads from .data (`2.0f` at `0x605a2c`)** is an initialised
  static: a literal `2.0f * x` folds to `x + x` (`FPSPlayer::CalcCameraMtx`).
- **Re-read a member instead of copying it into a local** when the original keeps a register
  copy (`mov dl, [m]; mov cl, dl`): `ProcessFreeLook` 92% to 99.7%.
- **Check whose structure a field is read from**: `Action_Dodge` reads `mover`/`pathinfo`
  from the creature's own AI packet (`CREATURE_AI(cr)`), not the `ai` parameter (45% to 84%).
- **A function-local `static` initialised mid-function puts its guard code there**: declare it
  in a nested block after the code that precedes it (`LevelManager::ProcessMagnet`).
- **Two locals with disjoint lifetimes that the original overlays**: put each in its own
  nested block (`ProcessPointsOfInterest`, frame 0x44 to 0x34).
- **`test; je; push eax; jmp; push str; call`** is `if (x) id = f(x); else id = f("str");`; the
  ternary `f(x ? x : "str")` gives `mov eax, str` (`InitShootable`).
- **A static called once, defined before its caller, gets its first argument in eax**
  (Ghidra's `in_EAX`); a forward declaration or external linkage gives the stack
  (`FindDodgeLocation`). Making it real can shift the caller's registers.
- **Reads at `0x3612300 + 4n` are `NuTrigTable[n]`**: check there before adding a global for an
  address below `0x3700000`.
- **A stack cookie (`push ecx` plus the cookie check) with no buffer in sight** means a dead
  buffer local the original declared: declare it (`NUWCHAR x[16]`; `GUI_GetCheatText` 69% to
  exact).
- **Folding two .cpp files into one changes inlining**: a getter that was a call starts
  inlining; wrap the callers in `#pragma inline_depth(0)` (`GUI_GetPirakaUnlock3dA`).
- **`switch (v + 1)` with cases 2..4 gives `inc eax; sub eax, 2`**; `switch (v)` with 1..3 gives
  `dec eax` (`GUI_GetShaderVersion`).
- **A loop MSVC unrolls 4x that the original doesn't**: a `short` counter and no separate
  `if (n > 0)` guard give the original's single count-down loop (`WaterArc::Process` 27% to 59%).
- **Force the out-of-line call of an inline method at one site** through a member-function
  pointer: `VuVec (VuVec::*p)(const VuVec &) const = &VuVec::operator-; r = (a.*p)(b);`
  (`WaterArc::FindTargets` 89% to 96%).
- **A three-term squared sum compiles in the same order whatever the source order**
  (`WaterArc::Process`, unsolved).
- **A 3-float copy `*(NUVEC *)&dst = *(NUVEC *)&src->_30`** gives the original's pointer-based
  loads and stores; per-component assignment doesn't (`Creature::PoiAttackSrc`).
- **When only three dwords of a local are stored, the local may itself be a `NUVEC`, not a
  `VuVec`:** `NUVEC P; P = *(NUVEC *)((char *)this + 0x2c0); F((VuVec *)&P, ...)`. With a
  `VuVec P` the cast copy gave the pointer loads but kept the 16-byte local's frame position;
  the `NUVEC` local moved it to the original's (`FPSPlayer::Render` 66.3% to 70.6%, 2026-11-30).
- **`VuVec v = a - b;` at a declaration uses NRVO and a call; `v = a - b;` inlines
  `operator-`** with a stack temporary (`PoiObject`, `UpdateTargVel`): try both.
- **A small helper the original inlines but also emits out of line** (`IsFrozen` inside
  `UpdateTargVel`): a local `__inline` copy fixes the block layout (47% to 80%); writing the
  body by hand doesn't.
- **`__inline` on a base constructor defined in the .cpp** makes the derived constructor inline
  it and keeps an out-of-line copy (`Camera::Camera` 60% to exact).
- **A derived destructor that is just `jmp ~Base`** has no explicit declaration: the implicit
  one drops the vptr store (`Camera::~Camera`).
- **`if (a == this)` and `if (this == a)` compile with opposite `cmp` operand order**
  (`~BaseCamera` 82% to exact).
- **A global the PS2 declares non-static must be non-static here**: a `static` one lets MSVC
  prove no aliasing and turn a store loop into `rep stosd` (`NewStatusSilverCanisters::Init`).
- **An unused `VuVec` local makes MSVC align the frame** (`and esp, -16`): the PS2's `V128`
  temps show up that way (`NewStatusGoldCanisters::Init`).
- **Locals in disjoint blocks share frame space; the same locals at function level don't**
  (`Help::Initialise`: a block-scoped `Splines[16]` and `Name[64]`, 0x40 smaller frame).
- **`a * 16384.0f + 16384.0f` folds to `(a + 1) * 16384`**; `(a * 16384.0f) + 16384.0f`
  keeps `fmul; fadd` (`JiggyManager::Process`).
- **A function's zero-initialised statics go to .bss and unreferenced ones are dropped**, so
  the PC's .bss order isn't the PS2's; initialised ones stay in .data in PS2 order
  (`Help::ProcessHints`).
- **A pointer-to-member of a class that is incomplete where the typedef is formed is 16 bytes**
  and tables of them get dynamic initialisers: form the typedef and table before the header
  that completes the class (creaturedata.cpp's attack/move tables).
- **A `static` function with one caller can get register arguments**: a class member gets plain
  cdecl (`CreatureData::ReadPoiAttackList`).
- **`if (id >= 0) return a[id]; return 0;`** gives the original's `jl` to the zero path;
  `if (id < 0) return 0;` reverses it (inlined `GetCData`).
- **`Y = id / 6; X = id - Y * 6;` gives the original's magic multiply and subtract**; `id % 6`
  uses one `idiv` for both (`GUI_GetLevelInfo` 49% to 72%).
- **A switch whose cases each repeat an expression** matches only if the source repeats it
  per case, not hoisted after the switch (`GUI_GetToaStyle` 16% to 99.5%).
- **An inlined getter that loads its object once**: a `__forceinline` helper taking the object
  (`TempText(theGuiMaker)`), not the member call (`GUI_GetNewNumSilvCans` 33% to 98%).
- **A `VuMtx` copy written as four `*(VuVec *)&dst.m[k] = *(VuVec *)&src.m[k]`** gives the
  original's 16 unrolled moves; one `VuMtx` assignment gives `rep movsd` (`GenWeapon::Reset`).
- **A static with two or more register arguments called from several places gets the
  `eax`/`ecx` convention** with the destination on the stack (`MtxMul` `0x452620`).
- **An ICF-folded function in a table can't be matched through an alias**: put the shared
  function itself in the table (`InitCharBaseWeapons`: `xPoiSnapBeam`, `NuEmptyFolded`).
- **x87 compares, negated forms**: `test ah, 5; jnp` is `!(x < y)` (for `>=`), `test ah, 0x41;
  je` is `!(x > y)` (for `<=`); a plain `<=` gives `test ah, 0x41; jp` (`RayCastTri`,
  `DebrisPopulateInstance`).
- **`call f; test; jge` then a loop of `call f; test; jl`** is `r = f(); while (r < 0) { r =
  f(); }`; `while (f() < 0) {}` gives one call (`NuFileClose`).
- **A shared `return x;` with the early-out as an extra epilogue** is the body wrapped in
  `if (x != NULL) { ... }`, not an early `return NULL` (`AIScriptLoadPakFile`).
- **A float conditional's temporary is a stack slot**: `mov [esp], imm32; fld [esp]` in one
  branch and `fstp [esp]; fld [esp]` in the other is `x = (c ? f() : 1.0f) - x;`
  (`charbaseGetEntryAnims`; an earlier `volatile float` local was a stand-in).
- **A list header's inlined constructor starting `lea eax, [esi+N]; cmp eax, ebp; je`** needs
  `if (this != NULL)` in that constructor (`CSListHeaderBaseEditor`;
  `LevelEditor::LevelEditor` 95% to exact).
- **A call the original didn't inline**: wrap the caller in `#pragma inline_depth(0)` ...
  `#pragma inline_depth()` (`GUI_GetStatusLevel`).
- **An inlined member that also has an out-of-line copy**: declare it plain in the class and
  define it `__inline` in the .cpp (`GUIMaker::GetTempTextBuffer`, `RemapLevelName`).
- **`#pragma optimize("p", on)` (/Op) in a game file reproduces a float spill-and-reload
  compare** (`GUI_MotionBlurProcess` 78% to 96%).
- **Loose-looking globals in `0x652d38`–`0x6546f0` are `TheProfile` fields**; placeholders
  there break the profile's other users (`PleaseNewGame` `0x65467c`...).
- **A call to a raw address (`call <OFFSET1>`) into the CRT needs that function's
  `// LIBRARY:` marker in src/library.h** (`rand` `0x5b562a`: `RandomInt` 94% to exact).
- **A frame bigger by a few bytes with nothing else different is a bigger `char buf[]`**
  (`PirakaUnlockMenu` 0x1c to 0x20, `LevelSetSelectedCompletion` 0x18 to 0x40).
- **`for (i = 0; i <= 5; i++)` gives `cmp 5; jle`; `i < 6` gives `cmp 6; jl`**
  (`LoadFixToaMaterialScene`).
- **A switch on a `char` gives `movsx`; on `(unsigned char)` `movzx`** (`CShopRoom::Process`,
  52% to 90% with that and the original's case order).
- **`if (a <= b)` and `if (!(a > b))` compile to different x87 compares** (`cbFogAdjNear`).
- **A chain of flag tests in the original's order**: `if (x & 8) {A} else if (x & 0x10) {B}
  else if (x & 0x20) {C} else return 0;` (`Action_Circle` 95% to exact).
- **Check parameter order against the stack slots**: `AIScriptLoadAll`'s names were swapped
  (it dereferences the third argument and passes the second on): 97% to exact, and a bug.
- **A field store a constructor body repeats from its base constructor** shows up twice in
  ours: drop it from the body (`BallJoint::BallJoint`).
- **`GameSystem`'s PC offset = PS2 offset + a per-region delta**: up to 0xc0 +0 to +4,
  0xcc–0x370 +4, 0x378–0x3cc +8, 0x3dc–0x4fc +0x10, 0x518–0x5d0 +0x1c, from 0x5d8 +0x20
  (`GoldRegenSpeed` 0x380 = PS2 0x378). Anchor each name with a PC use before trusting it.
- **Folding a placeholder into a field can change load order**: index with the field
  directly instead of through a local copy (`ProcessQuitting`:
  `BonusStage[Game.LastLevelPlayed]`, 94% back to exact).
- **A loop's pointer step goes in the for-increment** (`for (...; i++, p++)`): in the body it
  is emitted before `inc i` (five functions in the 2026-11-25 near-miss pass:
  `RenderContextCamera`, `RenderCheckpoints`, `ButtonWall::Load`...).
- **`x = c + NuStrLen("lit")` with `c` dead after gives `add eax, esi`**; the original's
  `add esi, eax` is `c += NuStrLen("lit")` (`Action_BossHit`, `Action_MsgController`...).
- **A pointer local with an initializer is hoisted above an earlier compare**: declare it
  bare and assign it in each branch (`Profile::MemStateReadCharacterUnlocks`).
- **`Z + (X + Y)` gives the leaf order Y, X, Z**; `X + Y + Z` gave Z, X, Y (`MtxToQuat`).
- **A dead store at function entry before an assigning call** stays as plain source when it
  precedes a call (`file = NULL;` in `WavReader::Open`; an earlier volatile cast changed nothing).
- **A signed char `> -1` compiles to `cmp al, 0xff; jle`; `>= 0` to `test al, al; jl`**
  (`CalcRanking`).
- **A switch's cases are laid out in source order** (the jump table is by value): copy the
  original's case order (`PickupCounter`: 0, 1, 4, 3, 2, 5).
- **Constants chosen by `if`/`else` with a call in each branch give `push 2; jmp; push 3;
  call`**; a ternary argument gives `neg; sbb; add` (`PlayLevel`).
- **`c = NuStrIStr(...); if (c != NULL) {...} else {...}`, the found branch first**:
  `MsgController` 66% to 95%, `Defend` 67% to 92%.
- **Chained zeroing `x = y = z = 0` stores the last one first** (descending); separate
  statements store in order (`ShootableManualDraw`).
- **`NuStrIStr(...) ? 1 : 0` as an argument gives `neg; sbb; neg`, as `!= NULL` and `== NULL ? 0
  : 1` do.** The original's branchy `push 1`/`push 0` is the whole call written in each arm:
  `if (NuStrIStr(...)) x = f(.., 1, ..); else x = f(.., 0, ..);`. MSVC merges the two call tails
  (`FindPuzzles` exact, round 29; the six forms tried before kept one call).
- **New inline methods in a shared header can shift other functions' inlining** (VuVec.h:
  `GetManifoldTerrainConvex` 95.2% to 94.4% from unused additions): put new inlines in the
  .cpp that uses them.
- **Bitfield stores through a typed member (`((TargetInfo *)p)->bit = ...`) share one load of
  the flags word**; through a raw `unsigned *` they reload it (`Creature::ProcessMove` 84% to
  exact).
- **While a placeholder GLOBAL marks an address inside `Game`, keep using the placeholder**:
  reccmp names the original's operand after it, so the field form mismatches
  (`Game.ViewTargetCollision` for `DAT_0064e240` took `cbEdViewShootableCollision` from
  exact to 50%). Folding placeholders into fields has to remove the placeholder and switch
  every user in one change.
- **A debug block the original keeps out of line inside a loop**: set a flag and test it
  after (`if (!Blocked) {...} else if (debug) {...}`) instead of `if (c) { debug; continue; }`
  (`SplashDamage` 92% to 98.5%).
- **`x = a - b;` with `VuVec::operator-` copies through a temporary**; `VuVec x = a - b;`
  initialised at its declaration doesn't (`DrawWeaponEffect` 78% to 95%). Likewise
  `d *= s; Out = d + pos;` for `Out = pos + d * s` (`BulletBrutakaSword` 80% to 99%).
- **A class with an inline `operator new` whose constructor is a stub** still needs every
  virtual defined somewhere, or the vtable the constructor emits doesn't link
  (`WaterWeaponArc`).
- **One out-of-line function the original shares across a template's instantiations** (a
  list unlink): a non-template function plus an inline template wrapper that casts to it;
  a marker on a template member finds no match (`CSListRaw::RemoveNode`).
- **`x * 0.75f + x` folds to `x * 1.75f`** unless the original's statement order puts a store
  between the two reads (`CutSceneManager::Process`, the widescreen fov).
- **A function-local `static VuMtx` with a guard flag** needs a holder type with an empty
  constructor; a POD static gets no guard (`CalcPoiMtx`).
- **Declare locals in the PS2 listing's order and reuse its variables** (stdump's locals):
  `ResetHitTarget`, `SetHitTargetEnabled` and `SetColliderEnabled` went from 35–60% to exact.
- **A `// STRING:` marker between `}` and `} else if` inside a function makes reccmp drop the
  function** ("Failed to find a match"; `Action_SetMovementMode`): keep markers on
  statements.
- **An inlined member constructor that starts `lea eax, [edi+8]; cmp eax, ebx; je`** comes
  from `if (this != NULL) { ... }` in that constructor's body (`CreatureList()` in
  `CreatureManager::CreatureManager`, 80% to 99%).
- **An array member's unrolled zero stores are its element constructor inlined**: define the
  element constructor in the header (`CreatureSwitch`, `CreatureSet` calling `Reset`).
- **A loop that compares a pointer against the next global's address needs the neighbouring
  globals defined in address order**, unused ones included (`CreatureManager::Initialise`).
- **`dec eax; je; dec eax; jne` is a `switch` with cases 1 and 2**; `if`/`else if` compiles
  differently (`ButtonWall::RemoveStuff`).
- **`(int)(f * 1024.0f) + x` gives `fmul -1024; sub`**: convert into a local first
  (`int Size = (int)(SizeK * 1024.0f);`; `FrontEnd::InitSlots` 36% to exact).
- **Several writes through a global object pointer want a local pointer to the member**
  (`Boss = &TheFrontEnd->BossRoom;`); direct writes reload the global each time
  (`BossRoomOnEnter` 34% to exact).
- **`mov ecx, [0x64ce84]; add ecx, 0x10` before a member call is the global, not `this`**: write
  `TheDownloadManager->Toy.SetBodyAnim(...)` even inside a Toy member (`toyMoveJumpIdle`).
- **A thiscall that ends `call f; ret 4` takes a stack argument** even if unused; without the
  parameter MSVC tail-jumps instead (`ToyResidentManager::ProcessCharAnim`).
- **A pointer-walking loop that ends with a signed `jl`**: `(int)p < (int)end`
  (`PickupManager::Initialise`).
- **An array destructor pointer at `int3` padding** (`~PickupManager`'s `DynDebris` array):
  the element destructor is empty and folded away; it gets no marker.
- **`if (x != 0) { return (float)f(x); } return 0.0f;` and the reverse early return compile
  differently**: six of the `NumInSet*`/`IsSet*` conditions match only the first form.
- **A header that typedefs a name another header forward-declares as a struct** (aisys.h's
  `AIMESSAGE`): `#define AIMESSAGE AIMESSAGE_s` around the game headers' includes avoids
  the compiler crash (gameaiscript.cpp).
- **A PS2 file's `.data` statics keep their order on the PC** (orig/ps2proto/stdump/globals.cpp
  names them): float tunables are mutable initialised globals, not literals (creature.cpp's
  `KAMDAMTIME`...).
- **MSVC moves the shared body of `if (A || B) {X} else if ...` to the end of the function**;
  the original kept it inline (`Creature::GetParam`, unsolved).
- **`mov eax, [g]; inc eax; mov [g], eax` for a write-only `g++` with the register dead and no
  other use in the function can mean `g` is `volatile`**, where a plain global gives `inc [g]`
  (`RegisterTarget`'s `DAT_0069aacc`, the PS2's `jojojo` breakpoint anchor; `NumPirakaEarth`).
  Probable, not proven: these functions are listed as counted on an assumed declaration
  (tools/assumed.csv). The discriminator is that the three instructions are adjacent, in an arm of
  their own. A plain write-only counter in an arm is `inc [mem]` in the original too (0x490ee7 and
  seven more, round 34's audit). A global with other uses in the function, or one in a scheduled
  entry block (RegisterShootableSingle's TESTCOUNT), gives a spread-out load/inc/store from plain
  source. RegisterShootableSingle's AMENDED and AMEND were admitted in round 34. The extern and the
  definition must agree (the decorated name differs).
- **Shrink-wrapped early returns**: declare the pointers a function sets up after its
  `if (x == NULL) { f(); return; }`, or MSVC saves registers up front (`GenerateTargetMtx`).
- **`fild dword ptr [const]` means the original's int operand was a variable**: a literal
  `20 + f` folds to a float constant (`KamikazeeCreatures`).
- **An `__int64 &= ~(1 << id)` done in memory (`and [ecx], eax; and [ecx+4], edx`) needs the
  mask in an `int` local first** (`CreatureManager::RemoveCreature`).
- **A dead first store to a global (`g = 10; g = 20;`) is folded**; the original kept it. The
  global (stored only in that function) is declared `volatile` (probable, listed in
  tools/assumed.csv; `InitLevelObj` exact); a volatile cast on one store is a stand-in.
- **A constructor or destructor tops out at the vtable operand** (reccmp names it on one
  side only): `DownloadManager`'s 97% and 67% are otherwise identical.
- **`deg * (1/360) * 65536` as two `fmul`s needs the literal reciprocal**:
  `(f * 0.0027777778f) * 65536.0f`; `1.0f / 360.0f` is folded (`xBulletElectricStreamParticle`).
- **A config table can point at functions the exe folded with others**: define them as
  unannotated aliases (`xEndWeaponStuff`, which is `CShopRoom::End`).
- **A switch whose cases each call one function with a different literal**: write the call
  in every case; MSVC tail-merges the calls, as in the original (`TriggerLoadingPtl`).
- **`a >= 0` gives `test reg, reg; jl`, `a > -1` gives `cmp reg, -1; jle`**
  (`CalcWibbleFriendsForce`).
- **A derived class's constructor or destructor inlines its base's vptr store only if the
  base's virtuals are defined inline** (`Thing`, in things.h).
- **Stores to a struct written in field order are scheduled in pairs as the original's**;
  writing them in the original's output order pairs them differently
  (`SetPreseekCutscene` 20% → 100%).
- **Check a layout at compile time with `(int)offsetof(...)`**: a plain `offsetof` is
  `size_t`, so a negative-size check array wraps and passes (a 0x10 shift in FPSPlayer went
  unnoticed for a build).
- **A `.data` float static has its initial value in the exe** (`GoldPrice` 650.0f at
  `0x6059a4`): read the bytes and initialise the definition.
- **A placeholder global inside a known object splits it for reccmp**: the original's
  accesses past it show as raw addresses, so functions using the object's later fields
  drop (and in our build the placeholder is separate memory). Use the object's field
  (`TheProfile.NumCheats` for `0x653280`; the frontend merge's ten placeholders).
- **A switch over small ints gives `sub eax, 0; je; dec eax; je` ladders**; an if/else-if
  chain of `==` doesn't (`CShopRoom::GetToaLevel`).
- **Forward-declaring `struct X;` where another header has `typedef struct x_s X;` crashes
  MSVC 7.1 (C1001)**: include the header or use the `_s` tag (`NEWUNLOCK`, `NUGCUTSCENE`).
- **`a / 10` and `a % 10` of one value share one `idiv`**; the original's two magic
  multiplies are `a / 10` and `a - a / 10 * 10` (`AddPickupsUnlocked` 49% → 100%).
- **A member that doesn't use `this`, called without `mov ecx`, is a `static __stdcall`
  member**; a file static gets a register convention (`Profile::SetLocked`).
- **MSVC 7.1 ignores `__declspec(align(16))` members for the enclosing struct's size**: add
  the PS2's tail padding explicitly (`MapRoomStuff`).
- **A copied 4-float constant (`mov [..], [0x604b30]`) is a non-const, non-static global
  array**; a `static const` one folds into immediates (`ProcessComplexShadows`).
- **Read a field's offset from the compiler**: `char (*x)[offsetof(T, f) + 1] = 1;` fails
  with the array size in the error.
- **A free function's return type is part of its decorated name**: a local declaration
  with the wrong return type gives an unresolved external, not a warning
  (`RemoveDependanciesThings`).
- **A `static` global pointer is cached in a register across stores; a non-static one is
  reloaded**: match the original's reloads (`xContextMove` 62% → 100%), but a pointer
  used across calls must stay non-static (`Lev`).
- **Straight-line parser callbacks (GetWord/GetInt/GetFloat, then a store through a global
  struct pointer) translate mechanically from the asm**: a throwaway script did ~75 of
  lev.cpp's exactly on the first try.
- **Statics reachable only through a table are emitted once an extern refers to the
  table**: keep the editor registration (`EdGameChangesDesc`) defined, and every menu
  callback gets emitted and scored.
- **`Game.ExitGame(0)` gives `mov ecx, offset Game`; `ExitGame(0)` from a member gives
  `mov ecx, esi`**: write the call the way the original loads `this`.
- **A CRT function needs a `// LIBRARY:` marker in src/library.h** before calls to it
  match (`srand`, `GameSystem::Reset` 98.1% → 99.4%).
- **Stores through a `float *` aliasing a struct's floats force reloads of its int
  members** where the original reloads (`BallJoint::GetLamdas` 25% → 100%).
- **A scratch container the original never constructs needs a no-init constructor**: the
  default one adds a zeroing store (`BroadPhase::RemoveCollider`'s `ColliderList`).
- **The game project (`src/game`) needs no `/Op`**: plain `fild` conversions
  (`AddAnalogueStickToDpad`, `RandomInt`).
- **A frame with `and esp, -16` and no visible `VuVec` means an aligned `VuVec` local
  existed**: add one (`VuVecMtxZDist` 34% → 100%, `VuVecDotRel` 19% → 100%).
- **Static `VuVec` constants are `.data` on the PC**: aggregate-initialised aligned structs,
  not constructors (`v000`...).
- **A field of a global object (`Game.GenFlags`) doesn't match the original's bare address**
  unless reccmp knows the field: keep such fields as placeholder globals until then
  (`ProcessQuitting`).
- **Two copies of one `static` helper in two objects make reccmp drop both** (its marker's
  line maps to two functions): keep every caller in the file with the marker (`MtxMul3`,
  `MtxInvertRigid`).
- **An inlined `Memory::Free(p, n * 4)` needs signed division** (`cdq; sar`): unsigned gives
  a shift (`~CompoundGeom` 79% → 100%).
- **A `static` global that's never address-taken is cached across calls**: the original's
  reloads after each call mean it wasn't `static` (`edpartVarEmitMenu` 95% → 100%).
- **`#pragma inline_depth(0)` before a function** keeps an `__inline` helper out of line
  in it while it stays inlined elsewhere (`edpartDestroy` in `edpartDoInput`).
- **`char buf[16] = {0}` stores 1+4+4+4+2+1 bytes; `memset(buf, 0, 16)` stores four dwords**
  (and brings the /GS cookie the original has, `edpartSaveEffects`).
- **A constant that falls inside one of our globals shows as that global's name** in our
  build (no relocations on either side): `and eax, 0x700000` became
  `part_emits[19].sounds (OFFSET)`. tools/offsetmatch.py counts such pairs as identical.
- **MSVC 7.1 never inlines a function containing `__asm`**: where the original has the SSE
  `Magnitude` expanded in place, use a macro (`VU_MAGNITUDE`, `GetManifoldSphereSphere`).
- **`new T` with an out-of-line constructor gets an SEH frame under /EHsc**; an inline
  `__declspec(noinline)` constructor in the header drops it (`ContactPoint2`).
- **Only one in-class `// FUNCTION` marker per header works**: reccmp finds a function's
  end by a column-0 `}`. Define further inline members out of the class as `inline T
  C::f() {` at column 0 (`VuVec::operator-`).
- **`VuVec x = a;` (copy-construct) and `VuVec x; x = a;` compile differently**
  (`GjkRayCast` 62% → 91%); and in `x = a - b`, `b` is evaluated first.
- **A bit-trick `fabs`** (`*(int *)&r = *(int *)&f & 0x7fffffff`) gives the original's
  `and 0x7fffffff` on a local copy (`SmallestAxis`).
- **A function-local `static` with an initialiser gets its guard where it's declared**:
  declare it where the original's init code sits (`penDepth`'s `sin_60`).
- **A frame without `and esp, -16` means the locals aren't `VuVec`s** (plain 4-float
  structs); an unused `VuVec`-aligned local is what gives a small function the aligned
  frame (`DrawLinearSpline`; `ShuffleKnots`).
- **A loop bound read into a local lets MSVC unroll the loop by four**; reading the member
  each iteration doesn't (`ReverseSpline`).
- **Two files with a `static` of the same name confuse reccmp's symbol names**: rename
  one (`edpart_entry_position`), or the other file's functions drop (`edppEnter` 100% →
  93%).
- **A call whose argument the original pushes after the inner call** needs the inner
  call's result in a variable first (`p = NuSpecialGetName(&spec); NuStrNCmp(name, p,
  16)`, `edpartLookupObjectInScene`).
- **x87 compare patterns**: `test ah, 5; jp` is `<`, `test ah, 0x41; jp` is `<=`,
  `test ah, 0x41; jne` is `>`, `test ah, 1; jne` is `>=`, with the operand loaded first on
  the left. Ghidra's `a < b != (a == b)` is `a <= b` (`KdTerrain`).
- **`static` helpers can get a register calling convention**; make them `__inline` (not
  `static`) where the original's copies are cdecl (`QuatToMtx`, `GetTransform` 21% → 47%).
- **`memcpy` of a 64-byte struct gives `mov ecx, 0x10; rep movsd`**; a struct assignment
  unrolls to dword moves (`KdTerrain` casts' `DynoTri` copies).
- **`if (Flags & 0x80000000)` gives `test; js`**, `Flags < 0` gives `jl`
  (`EdClass::FindTypeRef` 42% → 100%).
- **N types registered with the same serialiser need N identical functions** (the linker
  folds them); sharing one changes the caller's registers (`RegisterBaseTypes`).
- **C can call a C++ member through `/alternatename`**:
  `#pragma comment(linker, "/alternatename:@VuVecMagnitude@4=?Magnitude@VuVec@@QAEMXZ")`
  and a `__fastcall` prototype (`this` in ecx) (`VFX_RotateMtxToFaceOn`).
- **SSE code is inline asm**: `__asm { mov eax, this; movaps ...; sqrtss; movss result,
  xmm0 }` is exact where the intrinsics gave 39% (`VuVec::Magnitude`).
- **`(flags & 4) > 0` gives `test; setg`**, `!= 0` gives `and; shr` (`CreateKeyMenu`).
- **Sibling block-scope locals share stack slots**: a function-level array plus an
  inner-block local cost 8 bytes of frame where two inner blocks matched the original
  (`charbaseRenderInst` 72% → 92%).
- **A float local assigned in several branches is spilled to memory**; a separate
  `x += ...;` in each branch, which MSVC tail-merges into one `fadd; fstp`, keeps it on the
  FPU stack as the original does (`charbaseUpdateInst`).
- **`gp++, n++` and `n++, gp++` order the spill slots differently** (`xEndCharacter`).
- **A function-pointer typedef needs the real parameters for the original's tail call**:
  `return GetNamedAPIObjectFn(aisys, arg);` gives `mov [esp+8], ecx; jmp eax`
  (`Condition_IAmInit` 55% → 100%).
- **`for (i = 0; i != 4; i++)` stays rolled** where `i < 4` was unrolled
  (`AIScriptProcessorInit`).
- **An early `return 1;` on the guard** gives the shared epilogue; nesting the body in
  `if (...) { }` duplicates the `pop`/`ret` tails (`Action_NoTerrain` 82% → 100%).
- **`__inline` expansion of a small helper can change with functions added later in the
  same file**: a function exact on its own dropped to 21% (`AIScriptCopyState`).
- **A header `static __inline` the original also emitted out of line can't carry the
  marker in the header** (reccmp doesn't find it): add a `static __declspec(noinline)`
  copy in the .cpp with the marker and call it where the original calls
  (`GuiVtxColour2d`, `0x4b44f0`, for `NuRndrVtxCol2d`).
- **Assigning to dead parameters instead of new locals** keeps the original's slots
  (`GUIMaker::DrawText` 80% → 100%).
- **A free template function must be non-static**, or MSVC passes its arguments in
  registers; call it as `::CreateObject<T>(...)` where a member template of that name
  would win (`CreateObject<GUIMaker>`).
- **Consecutive bitfield stores to one word are merged** into one `and`/`or` pair: ten
  assignments in `GUIMaker::GUIMaker` are its `and 0xfbba07f0; or 0x3820000`.
- **Float constants must round to the original's bits**: `182.04445f`, not `182.04444f`
  (`GUIWindow::ContainsRotRectPoint`).
- **An unreferenced `static` function isn't emitted**, so reccmp says "Failed to find
  function symbol": until its caller is decompiled, call it from a keepalive function
  (`charbaseKeepPart1`, not original) rather than dropping `static`.
- **A reverse scan written `n = cnt; while (n != 0) { n--; ... }`** gives the original's
  `dec` before use; `for (n = cnt - 1; n >= 0; n--)` doesn't (`FindPOIDataHandler`).
- **A float returned through a stack temp** (`mov [esp], imm; fld [esp]`) is one local
  assigned in each branch and a single `return`; separate `return 1.0f;`s load the
  constant directly (`GetFVal`).
- **A call to an empty function in the same file is deleted, even with noinline**: keep the
  callee in another file (a stub) when the original calls it (`GUIMaker::LoadDataSet` →
  `DataSetLoaded`, the folded `ret 4`).
- **A `SYNTHETIC` copy constructor is named `Class::Class`, with no parameters**; when the
  default constructor is emitted too, the name binds to it (`GUIInteraction`'s copy
  constructor stays unmarked).
- **Repeating `global->x` instead of caching the pointer in a local** gives the original's
  reloads after each call (`GUIButton::Update` 58% → 84%).
- **A PS2 name can belong to a function the tree already has under another address's
  name**: grep the stubs for the address before defining it (`0x4b44b0` is
  `SlowButSafeDiv`; `tools/regress.py` caught the duplicate).
- **A store kept inside a loop needs a non-static global**: with `static`, MSVC sinks the
  store out of the loop (`ResetParts`'s `i_part`).
- **Uninitialised globals are communal, so their order in the exe isn't source order**:
  when `cmp reg, offset` operands look swapped, the two names are swapped
  (`part_page_on`/`part_page_used`, `InitParts`).
- **Each block's own `NUMTX`/`NUVEC` locals get their own slots** (MSVC 7.1 doesn't share
  them between blocks): declaring them per block took `UpdateParts` 39% → 86%.
- **`s.x = s.y = s.z = v;` stores z, then y, then x.**
- **An inline method whose argument is provably non-null loses its `if (p)` test**, so the
  original's inlined copies differ from its out-of-line call (`DynoScene::AddJoint`:
  `JointList.AddHead(J)` inlined in two cases, `Island::AddJoint(J)` called in the others).
- **Re-reading a member at each use instead of caching it in a local** reproduces the
  original's reloads (`DynoScene::EnableTerrainCollision`, exact).
- **Ghidra's names for calls with constant arguments can be wrong**: check the callee's
  address (`LoadFromSpecialObjects`' "CreateBox(5, 1, 1.5)" is `CreateEllipseY`).
- **A second base whose constructor tests `this` for null** (`GuiListLink() { if (this !=
  NULL) {...} }`) gives `lea ecx, [eax+8]; cmp ecx, 0; je` after the first base's stores;
  making it a member instead loses the first base's vptr store (`GUIFont::GUIFont`).
- **Overloaded virtuals take vtable slots in reverse declaration order**: declare
  `GetName()` before `GetName(char *, int)` to put the latter first (`GUINamed`; also the
  stream classes' `SerialiseString`).
- **A helper the original both inlines and emits out of line needs two copies**: the
  out-of-line member with the marker, and a `__forceinline` twin for the inlining callers
  (`GUIWindow::GetDepthInline` in `GUIButton::Draw`). An `__inline` body in the header
  inlined into other files too (`fnGUIListDynamic` 100% → 58%).
- **Identical vtables are ICF-folded**: only one of the classes can carry the `// VTABLE:`
  marker, and the other's constructors then differ by the vtable's name only
  (`GUIInteraction`/`GUIWindowList`, `0x5d9098`). Corrected 2026-12-22: our exe links `/OPT:ICF`
  now and folds those tables as the original does, so the constructors match; a table ours folds
  that the original keeps apart is a real difference in its slots (`GUIMovie`, "ICF in the scored exe").
- **A `// FUNCTION:` marker needs the signature on one line after it**: reccmp reads that
  line, and a wrapped signature drops the function from the report ("Failed to find a
  match"; `Text3DEx`).
- **The constant in a compare picks its form**: `c <= 0x7f` gives `cmp 0x7f; ja`, `c < 0x80`
  gives `cmp 0x80; jb` (`FindNextBreak`). `x = 0; if (f() == 0) x = 1;` and
  `x = (f() == 0);` compile differently, too.
- **Arguments computed into locals before a call** (`sx = scalex * 0.015f + x;`) where the
  original evaluates them ahead of the pushes: `MenuSmartTextEx` 47% → 92%.
- **A table indexed `c - '0'`** shows an address 0x30 below its start: the compiler folds
  the `- 0x30` into the displacement (`Text3DEx`'s colour presets).
- **A template's method that the exe calls for two types is one ICF-folded copy**: cast
  one container so both calls use the same instantiation (`DynoScene::RemoveBody`'s
  `((LinkedList<Island> *)&InstanceList)->Remove(...)`). A pool `operator new` taking the
  size folds into one; keep it in a non-template base (`DynoMemBase`, `0x5995d0`).
- **An inline function inlined in one caller and called in another** (same file): mark it
  `__declspec(noinline)` through a macro the calling file defines (`DYNO_CTOR_ATTR`,
  `CreateBox` calling `BoxGeom::BoxGeom`).
- **`setg al; test al, al; jne` is a bool-returning inline helper's result tested**, where a
  direct comparison gives `jg` (`DynoScene::UpdatePlatforms`).
- **A global loaded into a register before the first call was copied to a local**
  (`TypeId = EdType_VuVec;`): `DrawObjectSphere` 64% → 100%.
- **All arguments loaded into registers before the pushes means nested `__inline`
  calls** (`ClassObject::GetAttributeData` → `EdMember::` → `EdRef::GetAttributeData`,
  71% → 100%).
- **A derived constructor's stores in the wrong order: give the base a constructor with
  the same arguments** (`EdInputStream(mem, temp) : EdStream(mem, temp)`, 67% → 100%).
- **A small stack template (array, then index) folds index constants as the original**
  where a plain array and an index member don't; its `Push` takes the element by value
  (`EdFileInputStream::BeginBlock`/`EndBlock`).
- **A switch whose cases each end in the same call with a constant** (`push imm; jmp
  common`) writes the call in every case; a shared variable gives `mov eax, imm`
  (`GUI_SetLanguage`).
- **`*p = (a == 1 || a == 0);`** gives a `mov eax, 1; mov [ecx], eax` /
  `xor eax, eax; mov [ecx], eax` pair; an if/else with constant stores gives
  `mov [ecx], 1` (`GUI_GetParentState`).
- **`i = 0;` as the first statement, then `for (; i < n; i++)`** puts the counter's `xor`
  before the first test and swaps `esi`/`edi` against `for (i = 0; …)`
  (`GUI_GiveDeathSentence`).
- **The hook DLL binds `// VTABLE:` tables to the exe's.** Our code constructs objects
  (inline constructors store the vtable); through our own table they'd reach placeholder
  virtuals (`LevelEditor::ReadStream` crashed on `EdFileInputStream`'s `return 0` stream
  functions). Annotate the vtable of any class our code constructs. reccmp's vftable rows
  are data: `hook.py` no longer hooks them like functions.
- **Vector deleting destructors are weak aliases.** MSVC emits `??_E` as a weak external
  for `??_G` when a class has no `operator delete[]`; the map lists both at one address.
  `hook.py` follows the alias (it once left `??_E` unresolved and the DLL unlinkable).
- **Check an object's real extent before starting.** `objinfo`'s regions can include
  neighbours: `RigidBody.o` starts at its first method (`0x59b2b0`), not `0x59a930`;
  `edlevel.cpp` at `0x4fe320`. Look at what the first functions call and are called by.
- **Template instantiations take `// TEMPLATE:`** with the instantiated name on the next
  comment line (`// MemoryPoolAllocator::CreateObject<GUIText>`); `FUNCTION` on an
  explicit instantiation matches nothing.
- **Unreferenced statics are dropped, data too.** Keep a static helper alive with a
  non-static caller until its real caller is decompiled (`GuiParserKeepPlatformTag`);
  globals between two statics can't be kept for layout.
- **A static called from one place gets a register convention** (`NuHGobjDestroyLoaded`
  takes its argument in `eax`); originals that were cdecl must not be static
  (`NuGHGCheckHeader`).
- **`switch (x) { case 1: …; default: … }` is `dec eax; je`; `if (x != 1)` is `cmp eax,
  1`** (`NuHGobjDestroy`, 96% → 100%).
- **`a <= b` on floats gives `jp`; `!(a > b)` gives the original's `test ah, 0x41; je`**
  (`SphereGeom::SphereCast`). Zero-fill stores MSVC would drop as dead stay when
  the later stores take another access path: `I.Zero(); I[0].x = ...;` (the PS2's inline
  `VuMtx::Zero` and row `operator[]`; `BoxGeom::GetInertiaTensor`; `I.m[0][0] = ...` drops them).
  A volatile pointer was a stand-in.
- **File-scope globals the original reloads before every store are not `static`**
  (`edLevelInit`, 32% → 100%); a `static` one is cached in a register.
- **Placement `new` brings in `<new>`'s inline placement operators.** Library markers then
  need full signatures (`operator delete(void *)`), or reccmp binds the plain name to the
  placement one and calls elsewhere stop matching.
- **A huge global array swallows unrelated constants in reccmp.** Any immediate that
  falls inside a declared global's address range is shown as an offset into it: declared at
  its real 31 MB, `nurndr_dwa_pool` turned `NuRndrShadowDirCol`'s `0x7f7f7f` into a
  pointer (100% → 94.7%), and its own `bss_seg` didn't help. Declare it with one element
  (the hook binds the exe's copy); a standalone relink would need the real size.
- **A global pointer bumped after an if/else join**: `ap = g; *ap = v;` in each branch and
  one `g = ap + 1;` after, not `*g++ = v` in each (`NuRndrBurstObjAdd`, 75% → 83%).
- **A loop that runs up to another global's address** is a do-while with a signed
  `(int)p < (int)&end` test; a `for` or a pointer compare gives `jae`/`jb` and a hoisted
  test (`NuRndrInitPC`).
- **`GLOBAL` needs a named element type.** An array of an anonymous struct wasn't bound
  by reccmp; a typedef'd struct was (`NuRndrInitPC`).
- **`__FILE__` literals can't take a `STRING` marker through a macro.** Write the
  allocation out, `NuMemAllocFn(size, ".\\pc\\nurndr.c", line)`, with the marker above it
  (`NuRndrInitBuffers`).
- **COM calls through a member pointer load it twice before the vtable.**
  `dinput->CreateDevice(...)` inside a method gives `mov ecx, [this+0x24]; mov eax,
  [this+0x24]; mov ecx, [ecx]; push eax; call [ecx+0xc]`, not the local-pointer order
  (vtable, then `this`); the same C++ virtual call produces both (`NuKeyboardOwner::Setup`).
- **`FIELD_OFFSET(T, arr[n])` isn't a constant at `/Od`; `FIELD_OFFSET(T, field)` is.**
  `ConfigureJoystickRanges` sets each DIJOYSTATE2 axis by offset: plain fields compile
  to immediates, the sliders `rglVSlider[0]`/`[1]` to `xor reg, reg; add reg, 0xc8` and
  `mov reg, 4; add reg, 0xc8`. Declare the real struct and use the same macro per field
  (our `extended_axes[k]` array gave the runtime form everywhere, 42%).
- **`if (failed) break;` and `if (ok) { … }` differ.** `if (hr < 0) break;` before a loop
  compiles to `jge`/`jmp`; the original's single `jl` past the loop is `if (hr >= 0) {
  for … }` (`InputEnumDevices`, 98% → 100%).
- **`a = b = c = k` loads back what it stored; constant stores in reverse order are three
  statements.** `PCLoadNuConfig` stores 10 to `[6]`, `[5]`, `[4]` as immediates; the chained
  assignment gave `mov edx, [4]; mov [5], edx; …`.
- **Big `/Od` functions with many locals: get the layout from the asm, then `odrank --fit
  --order`.** `NuInitHardware` (3.2 KB) has 60 locals. Its default-value stores list most
  slots in declaration order, and the PS2 version's switch (decoded from the MIPS jump
  table, with stdump's stack offsets) names each token's local. When diff pairing gives
  duplicate slots, pass the exact order (`--order a,b,…`, top of the frame first). To
  replace odrank's fallback names (`p`, `myGame_name`) with readable ones, restore the
  intended names first (so any change counts as a rename), then `--vocab` systematic
  variants (`company_set`, `windowed_val`). 60% → 100%.
- **Ghidra drops dead stores; read the asm for every case.** `NuInitHardware`'s token
  0x1a reads four values into one junk local, and token 0x13 stores a third value Ghidra
  left out; each store is a slot the source declared.
- **A folded `return 1` called both with and without arguments is variadic.**
  `PCReturnTrue` (`0x57ba80`) is `NuInitHardware`'s DirectX check (caption, text) and two
  of the renderer's getters at once: `int PCReturnTrue(...)` compiles the same and serves
  both.
- **A struct copied twice after a call was returned by value.** `quad[k].pos =
  PCStoreVec3(x, y, z)` at `/Od` copies from the hidden return slot into a temporary, then
  into the destination; our `NUVEC *PCStoreVec3(NUVEC *out, ...)` (the same ABI, so the
  function itself was exact) copies once. Returning `NUVEC` by value keeps the callee exact
  and gives callers the double copy (`PCDrawFullscreenQuad`).
- **Arrays declared where they're used: fit names with their declaration order fixed.**
  `PCCreateVertexDeclarations` declares 26 initialized `D3DVERTEXELEMENT9` arrays, each just
  before its call, so declarations can't be reordered and `odrank --fit` (which reorders
  them, and pairs diff lines, which for arrays gives element offsets) doesn't apply. The
  model still holds: slots follow the name's hash bucket, and within a bucket the later
  declaration comes first. Take the original base of each array from its `lea`, then search
  names (`odrank.buckets` over many `prefix<N>` candidates in one call) for a chain whose
  buckets ascend down the frame and, within a bucket, whose declarations descend. A single
  prefix with letter suffixes barely moves the hash; it took ten prefixes. 18% → 100%.
- **`/Od` `test; jne L; jmp end; L:` is an early `return`.** `if (!initialised) { return; }`
  gives it (`PC_NATIVE_DEBUG_STATE::Shutdown`); `if (initialised) { … }` gives `test; je end`.
- **Inline constructors from SDK headers get markers in the header.** `D3DXVECTOR4`'s
  constructors are inline, so every object using one compiles a COMDAT copy and the
  linker keeps the first: the exe's empty one (`0x585960`) is nudebug_pc's, its 4-float
  one (`0x558e40`) an optimized file's (13% against our `/Od` copy, kept so calls to it
  compare by name). A class member of such a type gives the containing struct a
  compiler-generated constructor (`SYNTHETIC`, e.g. `PC_NATIVE_DEBUG_VERTEX`), and an
  array of them a call to `` `vector constructor iterator' `` (`SYNTHETIC` at `0x401090`).
- **Big repetitive `/Od` functions: write the repetition as macros.** `UpdateGeometry`
  (6.9 KB, 54 vertices) re-evaluates `left + 5` and the like at every corner and gives each
  `D3DXVECTOR4(...)` temporary its own stack slot; a two-level macro (corner, rectangle)
  reproduces that exactly. An inline helper wouldn't (`/Ob0`).
- **A `STRING` address can be annotated only once in the tree.** `"%s"` and `"Arial"`
  already had markers in other files; the second marker is a dupcheck error, so leave
  shared literals unmarked.
- **A bigger `/Od` frame than the locals need means unused locals.** `/Od` gives every
  declared local a slot, used or not: `PCCreateExtraTargets` opens with `sub esp, 8` and
  touches no slot (two unused ints), and `PCEFFECT::Begin` has a slot at `[ebp - 4]` nothing
  reads. Declare them, then pick names so the slots fall in the original's order
  (`odrank.ranks([...])` shows where a name lands; an unused one can be named freely).
- **Non-ASCII string literals: octal escapes.** MSVC reads the source as cp1252 bytes, so
  `"n\351cessaire"` gives the exe's `0xe9`; `\x` escapes run on into following hex
  letters (`\xe9c`). reccmp's parser decodes the literal with `ast.literal_eval`, so the
  marker's text is the decoded string (`PCInitGraphicsCaps`' seven languages).
- **A `/GS` buffer's place among the scalars is its name's.** `PCInitGraphicsCaps` has
  `config`, `hr`, the cookie, then the adapter identifier; named `identifier` it ranked
  before `hr` (cookie and `hr` moved), named `adapter` after. `odrank.ranks` with ints
  predicts it.
- **`tools/dupcheck.py` checks `STRING` markers against the exe.** A marker on a line with
  two literals names the first, so `PCBuildUserFilePath(buf, "", 0, "w")` labelled `""` as
  0x5e2614 (`"w"`) and kept `WriteConfigText` at 98.8%. Put the literal on its own line.
- **A `STRING` marker above a line without a string literal drops the whole function** it
  sits in from the comparison: reccmp's parser raises NO_SUITABLE_NAME and loses the
  enclosing `FUNCTION` marker, with only an alert nobody sees. `PCDISPLAY::CreateOrResetDevice`
  (2.7 KB) was never compared because a call wrapped its literal onto the next line; once
  compared it went 73% → 100%. `tools/dupcheck.py` now reports parser alerts as errors.
- **A `STRING` marker names the first string literal on the next line**, and every
  marker stacked above that line gets the same one (reccmp's parser). For a second literal
  on a line, break the line and put its marker right above it (`CreateGameWindow`'s
  `"Error!"`).
- **The PC layer carries Microsoft's DirectX SDK samples verbatim**, local names
  included: `SetAccessibility` is "Disabling Shortcut Keys in Games"
  (`AllowAccessibilityShortcutKeys`), exact with the sample's `sk`/`tk`/`fk`/`skOff`/…
  under `/Od`'s name-ordered slots. Expect the same of `IsXInputProduct` (the "XInput and
  DirectInput" sample's `IsXInputDevice`).
- **`/GS` buffers sit 8 bytes below the cookie's slot in these `/Od` functions** (a
  `char[MAX_PATH]` takes 0x10c, a 0xdc-byte struct 0xe4); our compiler does the same, so
  no padding needs writing.
- **DirectInput calls are COM virtual calls.** `device->Poll()` on an interface with
  `__stdcall` virtuals loads the vtable before pushing `this`; a hand-made table of function
  pointers called as `device->methods->poll(device)` pushes first (`SampleDevice`).
  `NuKeyboardDevice` declares `IDirectInputDevice8`'s methods in slot order.
- **A product whose second operand is a call: the source has the call on the right.**
  `32768.0f / ramp_seconds * NuTimeGetFrameTime()` spills the quotient, calls, then
  `fmul`s the spill; with the call on the left there's no spill (`TranslateBindings`).
- **`/Od` after `/O2` also turns off `/GF`.** String literals then go to writable data,
  unnamed, and every function that passes one drops to ~94% in reccmp. The PC layer's
  unoptimised files need `/Od /GF`. `#pragma optimize("", off)` isn't the same as the
  project flag either; use the flag.
- **C++ functions that C code calls must be `extern "C"`.** With C++ linkage, the C
  callers' code changed (`d3dGetDevice`: `NuFmvClose` 92%, `NuTexLoadDDS` and others).

## Integers and control flow

- **`lea r, [a+b+1]`'s operand order follows where the sum is stored:** `c += NuStrLen(s) + 1;`
  then `f(c)` gave `edi+eax`, and `x = c + NuStrLen(s) + 1;` gave `eax+edi`. Try both for a
  pointer plus length plus one (`Action_PlayCutscene`, 76% to 94%).

- **An arm the original moves out of line (a `jne` to a block that does `Blocked = 2` and
  rejoins the loop increment) is the else of `if (x == 0) { main path } else { ...; continue; }`,**
  not `if (x != 0) { ...; continue; }` with the main path after it
  (`WeaponResidentManager::ProcessEvenWhenPaused`, 78% to 98%, 2026-11-30).
- **A doubled head test before an inline loop body (`test; je end; cmp reg, [..]; je end`) points
  to `for (; p != NULL; p = p->Next) { if (p == Ref) break; ... }`;** jump offsets can still lower
  the score until the rest matches (`LevelManager::RenderPuzzle`).

- **Where the original has one inline `return false` block right after several checks, write
  separate `if (x) return false;` statements.** An `||` chain, with or without an else, puts the
  block at the function's end (`BroadPhase::AddCollider`, 90.2% to 99.2% effective,
  2026-11-30).
- **A clamp whose first arm uses setcc and second branches (`jl; mov ecx, eax`) is
  `if (size >= MAX0(bytes)) { if (bytes < 0) goto none; size = bytes; }`;** two ternaries give
  setcc for both arms (`NuDatFileRead`, 96.4% to exact).

- **A flag the original materialises early (`xor ecx, ecx; sete cl; mov edi, ecx`) and reuses
  later as a call argument is a named int local initialised there:** `int Full = LostMask == 0;`
  (`FPSPlayer::OnDeath`, 79% to exact with a `slot` local, 2026-11-30).
- **A shared `return 0` the original reaches from mid-function, with its own epilogue copies
  elsewhere, is `goto zero; ... zero: return 0;`** (`CShopRoom::GetHintTextCost`, 80% to exact).
- **Several `return 0/1` arms sharing an epilogue: return 1 in the arms that succeed and fall
  through to one `return 0`** (`Action_RequestAnim`, 89.7% to 99.5%). A constant argument pushed
  after a nested call's arguments, with one cleanup at the end, means the nested call went
  into a local first.
- **A call shared by two arms (per-arm pushes, then a `jmp` to a common `call`) is one call per
  arm, each reading its own field**, not a local set in each arm and one call after
  (`CutSceneManager::LoadVFXCutscene`, 79.6% to exact, with a logic fix: the original calls
  through the `theCutSceneManager` singleton, not `this`).
- **Two identical inlined blocks with separate stack slots in the original are two
  block-scoped locals** (`NewStatusGoldCanisters::SubProcess`, 79.7% to 93.1%).

- **Ghidra prints a `param == 0` arm first whatever the source order; the assembly's
  fall-through arm is the source's first.** Moving `Action_GoToOrigin`'s `!init` arm first on
  Ghidra's word dropped it from 56% to 38% (2026-11-30).
- **Unsolved: `(r<<1)&0xff | (g<<9)&0xff00 | ...` kept as three separate `and` masks in the
  original; MSVC folds ours to `(x&0x7f)<<1`** (`Text3DEx`). Int casts don't stop it.

- **An if/else that stores into the same place in both arms was a ternary into a named local
  plus one store after the join:** `Creature *first = P ? P + 0x10 : NULL; arr[0] = first;`.
  The if/else form gets folded into `xor`, and `arr[0] = c ? a : b` duplicates the store
  (`Creature::ChooseOpponent`, 2026-11-30).
- **An `unsigned char` count tested with `test dl, dl; jbe` is `x > 0`, not `x != 0`.** A
  `do { sprintf(.., i + 1); ...; i++; }` loop beats `i++` first; that swap alone was worth 10
  points (`CShopRoom::Initialise`, 88% to 99%).
- **Two one-bit fields compared with `xor edi, eax; je` are a plain int `(A ^ B)`.** The
  `(unsigned short)` cast form is only for the 16-bit-load case
  (`LevelManager::ProcessGUIOffSplines`, 86% to exact).

- **A small member-array clear that comes out as `lea ecx; mov [ecx]`, or with the `rep stosd`
  setup reordered, was a `for` loop in the original, not `memset`** (`Profile::NewGame`, 95.6%
  to exact, 2026-11-30).
- **`if (a && n > 0) { for (i = 0; i < n; ...) }` loads n early; drop the redundant `n > 0` when
  the original's loop test is the only one.** A countdown `for (i = n; i > 0; i--)` after an
  `n > 0` guard loses its test; `i >= 1` keeps `cmp i, 1`; choose by the original's test
  (`Action_CreateSplineCreatures`, 95.9% to 97.5%).
- **Not used: `volatile` on a local to stop constant folding** (`toyMoveIdle` +1.9). It isn't
  original source; rejected like the dummy-parameter constructor.

- **When two arms both `return Closest` and MSVC hoists the load above the `jne`, merge the
  returns: `Ret = Closest; goto done; ... done: return Ret;`.** Brace the last block if it
  declares a local the goto would skip (`DynoScene::BionicleCast`, 97.9% to exact,
  2026-11-29).
- **A byte clamp `if (x > K) x = K;` can store at a different point from
  `x = x > K ? K : x;`;** try the ternary when only the store position differs
  (`DrawMenuEntryEx`, 96.6% to 97.9%).

- **A branch arm the original lays out last, behind a far `jne` (`xor eax, eax; jmp back`), came
  from `b = (A && B) ? 1 : 0;` plus a separate `if (b && ...)`.** An if/else setting 1 and 0
  puts the arm inline (`CutSceneController::Process`, 90.3% to 97.5%, 2026-11-29).
- **`memset(p, 0, 12); p[3] = NULL;` is `memset(p, 0, 16)`** when the original's fourth store
  goes through the memset's address register.
- **A three-dword copy through a pointer is a `NUVEC` struct assignment
  (`*(NUVEC *)&dv = target_pos;`):** field copies scored 92%, the struct copy 98%
  (`Action_ChargeAttack`).

- **Lazy callee-saved pushes (`push esi`, then `push ebp`... after each early guard) come from
  `return`s on those guards, not a shared `goto end`** (`AIPathCnxControllerCreate`, 82% to
  86%). The original's cascaded epilogue stubs at the end aren't reproduced yet.

- **`Call(Member = Global, ...)`, an assignment as a call argument, makes MSVC store the
  member early and reload the global.** Where the original loads once and stores after
  `mov ecx, this` just before the call, write `T *x = Global; Member = x; Call(x, ...);`.
  Storing after the call was worse (`CutSceneManager::Initialise`, 91.5% to exact,
  2026-11-29).

- **Several early-return arms ending in the same constant store (`x = 1; return;`) let MSVC
  cache the constant in a register (`mov ecx, 1`).** One if/else-if chain with a single shared
  `x = 1; return;` tail removes it (`FPSPlayer::ProcessContextMovement`, 87.1% to 90.2%,
  2026-11-29).
- **`mov ecx, [p]; mov [loopvar], ecx` after a pointer's first use means a second pointer
  local:** `pLoop = pMtl;` for the loop, not the first pointer reused
  (`EffectsManager::InitEffectMtls`, 90.9% to 92.3%).
- **A nested `else if (ctx == 2 && ...)` inside `if (ctx == 2)` gets its repeated compare folded
  away.** Where the original keeps a second `cmp ecx, 2` and a `jmp` over it, it isn't nested
  that way (`UnlockRoomStuff::Process`, unsolved).

- **One call per branch arm when the original has per-arm pushes and one shared `call`.**
  The compiler cross-jumps the calls into the original's shape. A merged local or
  `f(a ? b : c, x)` doesn't (`NuRndrQueueGobj`, 90.8% to exact, 2026-11-29;
  `NuRndrQueueGobjEx` and `NuRndrGScnObjClipFlag` may share the shape).
- **A search loop with a preloaded next pointer:**
  `if (head) do { next = p->next; if (hit) { ...; goto found; } p = next; } while (next);`.
  The plain `for (p = head; p; p = p->next)` doesn't give that layout. A null default written
  as `x = p ? p : &def;` lays out differently from `if (!x) x = &def;`: check each one
  (`Agent::UpdateManifold`, 72.9% to 86.4%).
- **Merging separate `if (...) return x;` tests into one `||` can move the shared return to
  the function's end** (`FindNearestBreak`, -0.7). Check where the original puts it first.
- **For a two-array loop, parallel pointers for both arrays together** (+0.5% on
  `NuConfigWrite`). Either pointer alone was worse.

- **A search loop `while (w) { if (w == f) break; w = w->parent; } if (!w) return;` adds a
  test/je after the loop.** Write the found case as `goto found;` and let the loop fall out
  into `return;`: the not-found exit then goes straight to the epilogue as in the original.
  With a null check before the loop, use `do { ... } while (w != NULL);`
  (`GUIList::Update` 94.3% to exact, `GUIButton::Update` 96.9% to 99.6%, 2026-11-29).
- **The same call in both arms of an if/else, with its argument hoisted into a local
  (`NuQFntSet(); cc = X;` in each arm, then `NuQFntSetColour(cc)`), makes MSVC clean up the
  stack after each arm's first call.** Calling `NuQFntSetColour(..., X)` in each arm defers one
  `add esp` and tail-merges as the original does (`eduicbRenderTextPick`, 94.8% to 98.3%).
- **`x*c*t + x` gets factored into `(c*t + 1)*x` (`fadd 1.0; fmul`); `x - x*c*t` likewise.** A
  temp for the first product (`a = x*c; x = a*t + x;`) keeps the original's order
  (`Camera::UpdatePlayerCamera`, 86.2% to 88.3%).

- **A call argument `s->bit ? A : B` that ours computes into a spilled temp before the earlier
  pushes, where the original tests the bit between pushes:** write
  `if (s->bit) f(..., A, ...); else f(..., B, ...);` (`eduicbRenderTextPick`, 83.7% to 94.8%).
- **To stop a CSE the original doesn't do** (two identical float-to-int expressions, two
  `_ftol2` calls there and one here), compute `(float)w` into a float local and use it in one
  copy (`eduicbRenderTexturePick`, 83.8% to 86.9%). A key-pointer local before a `switch` got
  `VFX_Process`'s `movsx`/`add` order right but moved its register allocation and lost 26
  points.

- **An `else if (A || B) { body }` whose body we place at the function's end, but the original
  keeps inline: split it into `else if (A) { body } else if (B) { body }`.** The body is
  duplicated, with no size cost (`Creature::GetParam`, 91.4% to exact, 2026-11-29).
- **`if (X) { ...; return X; } ...; return X;` makes MSVC fold the known-zero fall-through
  return into `xor eax, eax`.** When the original's last return has none, write
  `if (X != 0) { ... } else { ... } return X;` (`DebugSupport::Process`, 85.8% to 87.9%).
- **Local declaration order doesn't move stack-slot numbering** (`FPSPlayer::ProcessAutoLook`,
  `TargetManager::RegisterTargetDamage`: four orders each, identical scores).

- **Drop an empty-range guard that the loop and its follow-up check already cover.**
  `GetNextConnection` went from 84% to exact (2026-11-29) in three steps:
  - `if (n == 0) return NULL;` before `for (i = 0; i < n; ...)` followed by
    `if (nearest == FLT_MAX) return NULL;` costs an extra test/je pair; dropping the guard took
    84% to 94.7%;
  - `return NULL;` where the value is already NULL, written `goto done;`, jumps to the shared
    far return as the original does (to 97.7%);
  - two adjacent assignments swapped (`nearest = dist; nearestix = ...;`) gave the last
    load order.
  `tools/explain.py`'s ours-only `test`/`je` pointed at the guard.
- **Don't hoist `NuFabs` calls into float locals** (`DebrisDrawCalculateClipBoxes`: 94% to 53%).

- **Two one-bit fields of different widths compared as `movzx dx, dl; xor edx, ebx; test dx,
  dx`** is `(unsigned short)((unsigned short)a ^ b)`, the same result as `a != b` for 0/1 values
  (`LevelManager::ProcessNoRadarSplines`, 78.8% to exact, 2026-11-29).
- **`x ? 1 : 0` as a call argument compiles to `neg`/`sbb` here.** None of six forms with one call
  gave the original's branchy `push 1`/`push 0` (`LevelManager::FindPuzzles`). One form, an `int
  closed` local, made the function disappear from the report. The call written in each arm does
  (round 29: exact).

- `dec edi; test edi, edi; jle` is `if (--n <= 0)`; `n < 1` gives `cmp edi, 1; jl`
  (`NuStrNCpy`).
- **`x *= 16` and `x <<= 4` both compile to `shl`, but allocate registers differently.**
  `curr_num <<= 4; curr_num += hexcodetoint(…);` shifted in `edx` and copied to `ebx`
  for the call; `*= 16` shifts in `ebx` directly, as the original does (nurdpi
  `get_tok`, 96% → 100%). Try the arithmetic spelling when a shift's register is off.
  It works the other way too: `NuTimeBarSetRender` passes `x << 4` to four prints, and
  with `x * 16` MSVC kept `x` in `ebx` and moved `n + 1` to `esi`. The original
  spills `x` and keeps `n + 1` in `ebx` (87% → 99%). Declaration order and block-scoped
  copies of `x`/`y` made no difference there.
- **`a * 16 - b * 2` folds; shifts don't.** MSVC turned `PS2_VREZ_H * 16 -
  (int)h * 2` into `lea ecx, [eax*8]; sub; shl 1`. The original's
  `shl esi, 4; shl eax, 1; sub` needed `(PS2_VREZ_H << 4) - ((int)h << 1)`.
- **`xor`/`and` pairs are written with `^`.** Button edges compiled as `c = new ^ old;
  released = c & old; pressed = c & new` came from `(new ^ old) & old` and
  `(new ^ old) & new`; `new & ~old` gives `not`/`and` (`NuPadProcessReadData`). The two
  stores came out in the opposite order to the statements.
- **Copy, repoint, then call.** `NuHGobjEvalX` copies the joint's matrix and hands the
  copy to the root callback. It matched only as `temp = *T; T = &temp; rootfn(T, …)`.
  Calling `rootfn(&temp, …)` and setting `T` afterwards allocates differently.
- **A size computed from `sizeof` is unsigned, so `>> 4` is `shr`.** The `Dwa`
  functions' `(nlayers * sizeof(DEFORMERWEIGHTSARRAY *) + 15) >> 4` gives `lea; shr`.
  With `* 4` the expression is `int` and compiles to `sar`.
- **Index an array of structs directly rather than through a pointer local.**
  `NuHGobjEval` reads `janim[i].joint_id` and stores `&janim[i]`. A pointer local made
  MSVC hoist `num_joint_ixs` out of the loop and change the register layout.
- **`sub eax, 0; je X; dec eax; jne X` is a `case 0:` whose body differs from the
  default's.** A `case 0: break;` is merged away. A body that ends differently keeps the
  label: `return;` in a function body, `continue;` in a loop (`EdFileFillBuffer` and
  `EdFileClose`, 77–79% → 100%).
- **A non-static global is reloaded after an inline `memcpy`.** MSVC assumes the copy may
  alias it. A `static` stays in a register. `EdFileRead` needed the PS2's non-static
  `edfile_buffer_pointer` (75% → 100%).
- **A shift loop written `m != n` isn't unrolled; `m > n` was unrolled 4x**
  (`InsertLight`).
- **Subtracting a byte count from a typed pointer: cast through `unsigned int`.**
  `p = (T *)((unsigned int)p - size);` gives load/sub/store and keeps the register plan.
  `(char *)p - size` gave a `sub [mem], reg` and other registers
  (`edgraSortVectorBuffer`, 65% → 100%).
- **One failure return at the end comes from an `if` around the success path.**
  `if (EdFileOpen(…)) { …; return pageid; } return -1;` matches. An early
  `if (!open) return -1;` puts an epilogue inline (`edgraLoadPage`).
- **A switch with one real case compiles to `dec eax; je`.** `switch (x) { case A: …;
  default: … }` gives that form; `if (x == A)` gives `cmp; je` (`InsertLight`, 79% →
  100%).
- **A jump table needs the other cases to do something.** MSVC drops empty
  `case X: break;` labels and emits a compare chain for a sparse switch. The original's
  9-entry table came back only when those cases were `return;` (`rtlProcessLight`,
  29% → 88%).
- **The order of nested clamp macros shows in the branch layout.** `MIN(1, MAX(0, x))`
  and `MAX(0, MIN(1, x))` differ, so the test order shows which was written.
- **An `__inline` helper with one result variable keeps the result in `eax`.** Several
  `return`s let MSVC send each value straight into the caller's register; one `next`
  variable gives the original's shared `mov edi, eax` join (`rtlNextLight`).
- **A loop condition with `&&` shares its exit; a `break` duplicates the epilogue**
  (`fogFree`, 91% → 100%).
- **Small helpers inline only if declared `__inline` (`/Ob1`).** The original inlines
  `AddChunkControlToStack` and its kin at some call sites and keeps standalone copies.
  With `__inline`, MSVC decides per call site as the original did
  (`DebFreeChunksInstantly`, 43% → 100%).
- **Separate early returns and an `||` chain lay out differently.** Three
  `if (x == NULL) return NULL;` statements keep each bail-out in place; one `||`
  condition moves the shared tail to the end (`VFX_GetCutsceneName` and siblings).
- **A function that's only reachable through a table, or only inlined, isn't emitted.**
  A static called only through a function table, and an `__inline` function with only
  inlined callers, don't appear in the object until their table or a real caller exists.
  reccmp then lists them as missing. To check one early, add a temporary caller and
  remove it before committing.
- **The store order inside a grouped initialisation matters.** `CreateAIGroup` needed
  an induction pointer for some fields and `groups[i].field` for others, in the
  original's order (85% → 100%). `permute.py --try` with hand-written variants finds
  such things quickly.
- **A failure return at the end: wrap the success path.**
  `if (i) { …; return &i->i; } return NULL;` gives the original's early `xor eax, eax`;
  `rv = NULL; …; return rv;` doesn't (edui's constructors, edptl).
- **Flags set inside an `if` aren't the same as a boolean expression.** Zero-initialised
  locals set inside `if (pad->paddata_db & m) { x = 1; … }` match; `x = (db & m) != 0`
  doesn't.
- **`if (a == 2) … else if (a == 3) …` becomes a switch** (`sub eax, 2; je; dec eax; je`).
- **A dead parameter's stack slot gets reused for a temporary in the original** (edptl's
  slider callbacks, debris' `&stack[index]`). Ours allocates a new slot, and we haven't
  found a source form that reuses it.
- **String literals pool across files (`/GF`).** Annotate a shared literal with
  `// STRING:` once, in one file, on its own line directly above the statement.

- **A retry loop with a duplicated first test is an `if` around a `while`.**
  `NuPPLoadBuffer` retries each seek with the test written twice: once to enter the retry
  loop, once at its bottom. `do { while (seek() < 0) {} r = read(); } while (r < 0);`
  tests once and puts the back edge elsewhere. `do { if (seek() < 0) { while (seek() < 0)
  {} } r = read(); } while (r < 0);` matches. The PS2 version has debug messages in the
  retry bodies; they're compiled out on PC.
- **A block placed far from its condition can be a `goto`.** In `NuPadUpdatePads` the
  "found a pad" assignments sit after the rest of the loop body, reached by a `je` out of
  the inner search loop; `break` puts them right after it, a `goto found;` to a label at
  the end of the outer loop body (after a `continue;`) matches (57% → 100% with the
  next point).
- `cmp eax, edi` with the loop counter in `eax` was `i == mapping.port`, not
  `mapping.port == i`: equality operands keep the source order too.
- `dec edx; js` after `ihandle--` is `ihandle >= 0` (or `< 0`); `ihandle > -1` gives
  `cmp eax, -1; jle` (`NuFilePakGetItemInfo`).
- **Splitting a pointer computation into two assignments changes register allocation.**
  `item = GetItems(hdr); item = &item[ihandle];` matched where
  `item = &GetItems(hdr)[ihandle];` (same code, other registers) was 52%
  (`NuFilePakGetItemInfo`, `NuFilePakSetItemRequired`).
- Stores to a local struct follow the source order: `SECURITY_ATTRIBUTES` filled
  `bInheritHandle` first in the original (`NuFileCreateDir`).
- **Statement order moves register choices even between independent statements.**
  `NuMemAllocFn` computes the tail pointer once (`tail = …`) before copying the head mark;
  writing it after the head copy, or inline twice, gave other registers (87% → 100%).
  `NuMemFreeFn`'s `totalloc -= size` came after the `succ`/`prev = NULL` stores.
- `test edx, edx; jbe` on a pointer is a relational test, `if (ptr > NULL)`; `ptr != NULL`
  gives `je` (`NuMemBlkAlloc`).
- **A struct field read twice in a row (`cmp [eax], 0` then `mov edx, [eax]`) and a
  bitfield set as load/`or`/store means a `volatile` pointee.** The background loader's
  `volatile BGPROCINFO *bg_active` took `bgThreadMain` and `NuFrameEndBgLoadPS` from
  74–84% to exact.
- **`*d++ = *s++` vs separate statements.** `NuMemMove`'s copy loops matched as
  `*d = *s; d++; s++;` (and `d--; s--; *d = *s;` backwards); the combined forms put the
  pointers in other registers (48% → 100%).
- A byte parameter loaded with `movzx` was `unsigned char`; plain `char`/`int` gave
  `mov al, [esp+8]` (`NuMemSet128`'s fill value).
- **`if (a) return x; else if (b) return y; else return NULL;` vs separate `if`s.** The
  chained form put the second test in its own block that falls back on the zeroed
  register for `NULL` (`NuSpecialGetPos` 67% → 100%); separate `if`s merged the two
  returns and added a `xor eax, eax`.
- **Pointer increments before the counter.** `for (...; sp++, n++)` matched where
  `n++, sp++` left only an `inc` in the wrong place (the nuspecial finders).
- **A test that picks an argument may be two calls.** `NuStrICmpWC(name, x, wc ? *wc :
  NULL)` compiled to one call with a select; the original has two call sites, from
  `if (wc) { if (Cmp(name, x, *wc)) continue; } else if (Cmp(name, x, NULL)) continue;`
  (`FindMultiWCObj` 43% → 100%).
- **Repeating a cleanup tail per path matters.** `NuSpecialFind`'s "not found" stores
  appear twice in the original, once for the early exit and once after the loop; one
  shared tail after `if (scene && name) {...}` merged them (64% → 100%).
- Compare against the constant the asm shows: `cmp eax, 0x8000; jl` is
  `if (a >= 0x8000)`, not `if (a > 0x7fff)` (`NuAngAdd`).
- `test eax, eax; jns` on a float's bits is `if (*(unsigned int *)&f & 0x80000000)`;
  `*(int *)&f < 0` gives `jge` (`NuFsign`).
- MSVC reuses a dead parameter's stack slot for temporaries (`NuEquiv` stores `f1 - f2`
  over `f1`), so a write to `[esp+4]` isn't necessarily an assignment to the parameter.
- Branchless selects come from `?:`, and the asm's `setl`/`setge` shows which way it
  was written: `v >= 128 ? 128 : 1` vs `v < 128 ? 1 : 128` (`NuPower2`).
- `if/else` assignments of floats compile to integer moves; `?:` doesn't
  (`NuVecMax`/`Min`).
- **A `char` array anywhere in a local turns on the /GS cookie.** `NuQFntReadPS` gained
  `__security_cookie` code because a placeholder struct (`NUSHADERMTLDESC`) padded its
  unknown fields with `unsigned char` arrays; with `int` arrays it matched. Pad
  placeholder structs with `int`s unless the asm shows a cookie.
- **`add [mem], reg` is a read-modify-write through a pointer.** `NuQFntLoadPtr` rebases
  two pointers in place; `fv->chars = (VUCHAR *)((char *)fv->chars + (int)fv)` compiled
  to load/add/store, the PS2's inline `RemapAddr` (`*(int *)vptr += (int)vto -
  (int)vfrom`) to the single `add`.
- **A call nested in an argument list vs a temporary.** `NuQFntReadPS(rv,
  NuTexCreate(header[1]), …)` loaded the other arguments before `NuTexCreate` and popped
  its argument right away; `tid = NuTexCreate(header[1]);` first gave the original's
  deferred stack cleanup over three calls (`NuQFntInit` 68% → 100%).
- **`return n++` in two branches shares one tail; `n++; return n - 1;` keeps two.**
  `NuDisplayListAddRenderScene` ends both branches with `inc`/store/`dec`/epilogue;
  `return dlm->nrender_scenes++;` in each merged them into one `mov`/`inc` tail.
- **A global pointer read once, then used through a register, was copied to a local.**
  `NuDisplayListLinkItem` loads `display_list_buffer` once after aligning through it and
  keeps it in `eax` across byte stores that could alias it; writing
  `display_list_buffer->item->…` reloaded the global for every access (18%), a local
  `buff = display_list_buffer;` after the alignment matched.
- **A local pointer to a global struct (`dlm = &global_dlist_manager`) is not just
  style.** The PS2 locals of `NuDisplayListSwapBuffersBeginFrame` include `dlm`;
  writing `dlm->dlists[j]` made MSVC walk the array with a pointer and a separate
  counter as the original does, where `global_dlist_manager.dlists[j]` indexed it
  (79% → 100%). When the PS2 lists such a pointer, use it.
- **`|` between a test and a flag survives inlining; `||` folds.** `NuHtmlEnd` inlines
  `NuHtmlFlush(1)` and still computes `txt > flush` (`cmp`/`sbb`/`neg`/`or 1`) before an
  always-taken branch; with `txt > flush || force` our build dropped the test (29% →
  100% with `(txt > flush) | force`).
- **Toggling a 1-bit field.** `bf = !bf`, `bf ^= 1`, `bf = bf ^ 1` and `bf = bf == 0`
  all give the original's `not`/`xor`/`and`/`xor` insert; `bf = ~bf` extracts the bit
  first (`shr`/`shl`).
- **A store common to both branches can be written in both.** `NuGScnGetSpecial` stores
  `spec->scene` after loading and testing `display_list`; one `spec->scene = gsc;` before
  the `if` stored it first (43%), the same statement at the top of each branch matched.
- **`a = b->f = call()` keeps the result in a register for the rest of the function.**
  `ReadInstAnimBlockDlist` indexes the block it just read through a register while
  storing into other structs; reading `gscene->instanimblock` again reloaded it after
  every store, `instanim = gscene->instanimblock = NuMemFileAddr(fh)` matched (the
  opposite chain order and a separate statement were 85%, the original 100%).
- **A pointer temporary inside an unrolled loop gives a second induction variable.**
  `clipPortal`'s 4× unrolled dot loop reads `x` through one pointer and `y`/`z` through
  another; `p = &portal->points[i]; … p->x …` reproduced that, `portal->points[i].x`
  didn't (48% → 92%).
- **`dec eax; je` / `sub eax, 3; jne` on a call's result is a `switch`, and MSVC lays the
  case bodies out in reverse source order.** `roomRecursive`'s outer switch puts
  `default`, then `case 2`, then `case 1` after the dispatch; its inner `if (clip == 1)
  … else if (clip == 4)` had to be `switch (clip) { case 1: … case 4: … }`.
  A field compared to 1 works the same way: `NuGScnRemove`'s `dec eax; jne` is
  `switch (scn->owns_gobjs) { case 1: … }` (`== 1` gave `cmp eax, 1`).
- **Where a switch's case bodies land follows the case order, but not simply.** In
  `NuGScnLoadFix` (28 sparse cases, a compare tree) the bodies sit after the tree group
  that reaches them. Starting the switch with the `TST0` case put its body (shared with
  `TST2`) one group too late; any other position fixed it (79% → 83%). The two-int
  `TAND`/`TAXD` body only landed right with that case written last (→ 87.5%). Splitting
  a two-label case into two identical bodies compiles the same as sharing one.
  `tools/permute.py --try` with generated variants (one case block moved to each
  position) finds this quickly.
- **The arm placed first is the `?:`'s first arm.** In the locator functions the
  original tests a curve's key type and falls through to the constant
  (`curveflags[i] == 0 ? curves[i].data.constant : NuAnimCurve2CalcValEx(..)`); written
  the other way round, the call came first (32.5% → effective, 71% → 97%).
- **Two calls in an `if`/`else` can be cross-jumped into one.** The original
  `instNuGCutSceneClipTest` pushes the same two leading arguments, then branches to
  push either `&icutscene->mtx` or `&numtx_identity` (with the next argument pushed in
  both arms), and then joins at one `call`. That came from
  `if (has_mtx) { if (!Clip(.., &mtx, ..)) ..; } else if (!Clip(.., &numtx_identity,
  ..)) ..;`, with the shared tails merged. A `?:` inside one call's arguments computes
  the pointer before any pushes (70% → 100%).
- **A static whose address is taken loses its register arguments.** Keeping an unused
  static alive through a function pointer gave it a normal `cdecl` frame. A plain
  wrapper that calls it directly keeps the custom convention (the instance in `esi`, as
  in the original) until its real caller is decompiled.
- **A direct jump table means one body per case value.** With shared labels (`case 0:
  case 1: ix += 2; break;`) MSVC builds a byte index table plus a short dword table. The
  original `NuTexAnimProgAssembleEnd` has a plain dword table with one entry per value
  and identical tails that jump into the middle of other cases (case 2's `ix += 4` into
  case 0xb's). That comes from writing every value as its own body, even identical ones:
  cross-jumping merges them after the table is built. Then the order: case 0xb right
  after case 3 put its body first (15% → 100%).
- **A `done` flag set before the loop.** `NuTexAnimEnvProc` tests `pause_cnt > 0` with a
  `jg` straight to the code after its `while (!done)` loop. `done = 0; if (e->pause_cnt >
  0) done = 1;` gives that: MSVC threads the constant. `done = e->pause_cnt > 0;` gives
  `setg` and a test. Cases that set `done = 1; break;` jump out of the loop the same way.
- **Double-evaluating `MIN`/`MAX` macros: spell the operand inline when the original
  reloads it.** `EnvProc`'s `texadj` matched as one expression,
  `MIN(code[pc + 3], MAX(code[pc + 2], code[pc + 1] + e->tex_ix))`. A local for the inner
  sum changed which arm of the `MIN` falls through (78% → 82%). `texadjr` has a `NuRand`
  call inside, so it needs the local, and its range had to be its own statement before
  the call (`r = hi - lo + 1; r = NuRand(NULL) % r + lo;`) to sit in a callee-saved
  register (82% → 89%).
- **`f = f + 1` vs `f++` on a field.** `f++;` is `inc dword ptr [mem]` and the next
  test reloads it; `f = f + 1;` loads, increments and stores, then tests the register.
  `NuGSceneProcessCrossFade` has both forms, one on each branch.
- **`a[i]` vs a walking pointer: look past the loop.** MSVC strength-reduces `desc[i]`
  in a loop into a pointer it steps, so the loop alone can't tell the forms apart. In
  `ReadTextureSet` the code after the loop recomputed `desc + i*0x14` from the base,
  which only the indexed form does (67% → 100%).
- **`p = p ? p + base : NULL` adds an `xor` on the NULL path; a local doesn't.**
  `next = tag->next; if (next != NULL) next += base; tag->next = next;` keeps the loaded
  zero (`FixDisplayScene`, 98.7% → 100%).
- **`xor reg, reg; mov reg16, [mem]` on the first of two short loads.** `next_room =
  left; if (next_room == roomid) next_room = right;` folded the address and loaded with a
  bare `mov si`; `if (left != roomid) next_room = left; else next_room = right;` gave the
  original's `xor`/`mov` pair (`roomRecursive` 96% → 100%).
- **A PS2 local list without a loop counter means no loop.** `buildFrustrum`'s four
  transform-and-`w` steps are written out (PS2 has no `i`); as a loop MSVC kept it rolled,
  since it calls a function (54% → 94%).
  - The reverse case: a call-free loop with a constant count does get unrolled.
    `buildBitCountTable`'s `for (j = 0; j < 8; j++) if ((i >> j) & 1) t[i]++;` comes
    out as eight `test al, 1 << j` steps, and the loop form matched.
- **A value kept in a callee-saved register across a call means the source used a
  local.** `NuAnimData2Fixup` returns `*animhdr` after calling `ANI_FixUpAddrs`
  without reloading it. Writing `(*animhdr)` throughout reloaded it (37%); a local
  `hdr = *animhdr` matched, even though the PS2 lists only `Version`. The PS2 also
  keeps the value in `s0`.
  - A load the asm places before the first test is an assignment before it:
    `Version = hdr->version;` came before the `'ANI5'` check.
- **An early `return` vs a body inside `if (p != NULL)`.** `NuAnimData2FixPtrs`
  shares its final `mov eax, esi` epilogue between the NULL case and the loop end.
  `if (animdata == NULL) return animdata;` gave the NULL case its own exit (87%);
  wrapping the rest in `if (animdata != NULL) { … } return animdata;` matched.
- **`and ecx, 0xffff8000; test cx, cx` is `short & (short)0x8000`.** `NuTexSetMtl` tests
  bit 15 of the material's `short tid` that way. `(unsigned short)tid & 0x8000` gave
  `test ah, ah; jns`, and `tid & 0x8000` without a cast differed too.
- **Cross-jumping needs the shared call written in both branches.**
  - `NuTexSetMtl`'s `if (lighting == 2) { A; B; } else { B; A; }` is followed by a
    call C. In the original the merged tail starts at the second branch's last call
    and runs through C, with one `add esp, 0x24`.
  - With C after the `if`, the deferred pop split at the join (`add esp, 0x18` +
    `0xc`). Writing C at the end of both branches matched.
- **A `/GS` cookie in a tiny frame means a `char` array of 5+ bytes that was optimized
  out.**
  - `NuTexLoadDDS` has 8 bytes of frame (a pointer and the cookie) and writes `d`,
    `d`, `s` as constants.
  - In tests, `char a[4]`, `void *a[1]` and an initialized `char ext[] = ".dds"` get
    no cookie; `char a[5]` does.
  - What matched: `char ext[8]; strcpy(ext, "dds");` then copying `ext[0..2]` into
    the path. The array folds away but the cookie stays (54% → 91%; the rest is
    `dds_path-3` addresses).
- **A switch whose listed cases share one body becomes range compares, not a table.**
  - `NuTexTypeFlag` returns `0x40000` for types 0–19 and 23, otherwise 0. The
    original uses a two-level jump table (byte index + 2 targets).
  - Listing just the `0x40000` cases gave `cmp`/`jle` chains. Also listing the three
    types that return 0 (`case 20: case 21: case 22: return 0;`) produced the
    table.
- **A search loop's "found" block at the end of the function is a `goto`.**
  - `NuTexCreateFromDDS` keeps its loop counter and the chosen slot apart (`mov ebx,
    ecx` in the found block, `mov ebx, 3000` when the loop runs out). The found block
    sits after the function's returns.
  - What matched:
    `for (...) if (free) goto found; id = 3000; goto alloc; found: ...; id = i; alloc:`.
  - `break` put the found code inline after the loop. `id = i` on the exhausted path
    let MSVC merge the two variables (72% → 99%).
- **The early-out branch goes where the `if` puts it.**
  - `NuTexWidth`, `NuTexHeight` and `NuTexUnRef` test `dec eax; js` to a `xor eax,
    eax; ret` at the end of the function. That's
    `if (id >= 0) return ...; return 0;`.
  - `if (id < 0) return 0;` first put the zero return in the middle (63–75% → 100%).
- **Bump a global through itself.** `NuTexReserveEx` matched as `gs_botfree = (gs_botfree
  + 31) & ~31; addr = gs_botfree; gs_botfree += blocks;`. With a local `addr = ...;
  gs_botfree = addr + blocks;`, or a precomputed `blocks`, the registers came out
  differently (53% → 100%).
- **`tbl[id - 1]` with a 1-based id shows up as a neighbouring symbol.**
  - `tinfo[tid - 1].field` folds into `tid * 0x3c + (tinfo - 0x3c + field)`. The
    original's displacement falls on whatever global precedes the table (`gs_botfree`
    at `tinfo - 0x18`); ours names `tinfo-0x18`.
  - `tools/offsetmatch.py` counts these as effective (`NuTexGetSysTex`,
    `NuTexGetD3DTexture`, `NuTexSetStageTexture`).
- **A loop pointer that addresses fields at negative offsets came from `p[i].field`.**
  - `NuAnimBuffProceduralAnimation` walks `janim` with `edi = &janim[i].joint_id`
    (the first field the loop reads) and finds `rx` at `[edi - 0x30]`.
  - `for (...; i++, janim++)` with `janim->` kept `edi` on the struct base. Indexing
    `janim[i].` matched, together with the next point (68% → 100%).
- **`p = a != NULL ? a : b;` stores a spilled local once; `p = a; if (p == NULL) p = b;`
  stores it twice.** Where `p` stays in a register both forms compile alike
  (`NuAnimBuffAccumulate_3` uses the `if`).
- **`return` inside a search loop vs `break`.** `findrange` pushes `edi` before its
  first loop test even though only the loop uses it. That came from
  `if (...) return s - 1;` inside the loop plus a second `return s - 1;` after it.
  `break`, `while (a && b)` and `goto` forms push it after the test (92–96%).
  A tail call that appears twice (`jmp [NuThreadEnableThreadSwap]` at the loop exit and
  after the found block) is the same thing: `NuTexAnimRemoveList` calls it and returns
  inside the loop, and again after it (87% → 100%).
- **16-bit arithmetic (`or dx, bx; shr dx, 4; movzx edx, dx`) is a `(unsigned short)` cast.**
  - `CalcValue1648` unpacks the same 12-bit blend from three nibbles twice. Case 2 does
    it in 32-bit registers; case 3 in 16-bit ones, ending with `movzx edx, dx`.
    Casting the case-3 expression to `unsigned short` matched (85% → 100%), and MSVC
    folded `& 0xf000` into `and ebx, 0xf00f`.
  - The same case multiplies two integers as floats (`fild a; fimul b`); `a * b`
    gave `imul`, `(float)a * b` matched.
- **Assign a field, then read it back into the local.**
  - `ANI_FixUpAddrs` relocates `hdr->animdata` and works through a local copy.
    `hdr->animdata = hdr->animdata + Offset; animdata = hdr->animdata;` reuses the
    stored register (`mov eax, esi`) as the original does.
  - Computing into the local first and then storing it (`animdata = …;
    hdr->animdata = animdata;`) gave other registers (65% → 100%).
- **A 12-byte frame gap can be a `NUVEC` that is mostly kept on the FPU.**
  `NuLgtLaserDraw`'s frame was 12 bytes short until `rx`/`ry` became `norm2.x`/`norm2.y`
  (a local the PS2 lists). The original stores only `norm2.y` and keeps `.x` on the x87
  stack, but the struct still takes its 12 bytes, and everything around it shifted into
  place (82.7% → 88.3%).
- **An array keeps all its elements in the frame even when only some are used.**
  `NuLgtArcLaserDraw`'s frame was 8 bytes short with two `u0`/`u1` locals. The PS2's
  `float us[4]`, of which the PC uses only `us[2]` and `us[3]`, filled the gap
  (84.5% → 91.7%).
- **Index a global array instead of taking a pointer to the element.** The original walks
  `NuLgtLaserData[i].field` with a byte offset in `edi` (`[edi + NuLgtLaserData]`) and
  `i` on the stack. A pointer `l = &NuLgtLaserData[i]` gave biased addressing
  (`[edi - 4]`) and other registers (58.9% → 70.5%).
- **Two plain statements copy a float with integer moves; a chain goes through the FPU.**
  `vs[0] = mtl.V0; vs[1] = mtl.V0;` became `mov edx, [V0]; mov eax, edx` and two stores,
  as in the original. `vs[1] = vs[0] = mtl.V0;` gave `fld`/`fst`/`fstp`.
- **A buffer bump's spelling moves registers.** `NuTexAnimEnvCreate` kept `buff` and the
  zero constant in each other's registers until the bump read `buff` three times:
  `buff->intaddr = (buff->intaddr + 3) & ~3; rv = (NUTEXANIMENV *)buff->intaddr;
  buff->intaddr += sizeof(NUTEXANIMENV);`. The compiler still emits one load and one
  store. Its 1-bit `dynalloc` needed `if (buff != NULL) rv->dynalloc = 0; else
  rv->dynalloc = 1;` (`and`/`or` on two paths); `= buff == NULL` gives `sete`/`xor`.
  `instNuCGutCamSysCreate` needed the same align-in-place-then-read form (78.7% → 100%).
- **`xor edi, edi` before a call, then `mov eax, edi` on the failure return, is a
  result local set to NULL.** `NuTexAnimProgParseFile` matched as `rv = NULL; fp =
  NuFParOpen(fh); if (fp != NULL) { …; rv = p; } return rv;`. An early `return NULL`
  gives its own `xor eax, eax` epilogue.
- **Post-decrement in a store moves registers across the whole function.**
  `NuTexAnimProgReadCFG` keeps its first argument in `esi`, its pak handle in `ebp` and
  `end` in memory only once the non-pak branch starts `temp_start = end;
  *temp_start.s8-- = '\0'; fp = NuFParCreate(fname);` (81% → 100%). `temp_start.s8 =
  end.s8 - 1` after `*end.s8 = '\0'` put `end` in a register and swapped the others.
  The permuter found the first step (moving the `NuFParCreate` call up).
- **A fully unrolled init loop: statement order picks the constant registers.**
  `NuLightInit` links eight slots (`for (i = 0; i < 8; i++) { last = i - 1; next = i + 1;
  }`, then the last `next = -1`). MSVC unrolls it and keeps 0, 1 and -1 in registers. In
  the original, 0 gets a fresh `xor edx, edx` rather than reusing `eax` from the
  `memset`'s `rep stosd`. That needed two global stores moved in front of the `memset`
  (`nulight_unknown_348dc68 = 0; nulight_nfree = 8;`), and `last` stored before `next`
  in the loop (30% → 100%).
- **A guarded search loop with `i = 0` set first is a `do`/`while`.** `FindLocatorFn`
  zeroes its index before testing `locatorfns != NULL && locatorfns[0].name != NULL`,
  then loops with the name test at the bottom. A `for` over `locatorfns[i].name` tested
  the first name twice.
- **Pop the head through the global, not the local.** `NuTexAnimAddList` matched with
  `l = ntal_free; ntal_free = ntal_free->succ;` (the list head ends up in `ecx`);
  `ntal_free = l->succ` put it in `eax` (18% → 100%).
- **One field, compared signed in one function and unsigned in another.**
  `NUDISPLAYSCENE.nmtls` is `unsigned int` (PS2 type). `DisplayListBeforeFrame`'s
  `(nmtls + 7) / 128` and `DisplayListMaterialClipUpdate`'s `>> 3` need it unsigned, but
  `DisplayListLinkDynamicMtls` compares it to `int` counters with `jl`/`jle`, so it casts
  `(int)dlist->nmtls` at each use, as `MaterialClipUpdate` already does once.

- **A static function's register arguments can hang on a loop bound or an index type.**
  `instNuGCutCamSysUpdate` took `icutscene` in the wrong register until three unrelated
  spellings matched the original: `next_tgt_ix > 0` (not `!= 0`) as the backward loop's
  guard, the focus index widened into an `int` local before `if (locatornum >= 0)`,
  and an explicit `else lerp_out = 0;` branch. Each moved
  the whole function's allocation, so check the convention again after every change.

## Structure

- **Round 3 band sets (2026-12-05/06): what moved 30-96% functions.** Twenty functions per worker,
  ten to fifteen minutes each, chosen by score band with no earlier round 3 pass. The low band
  (32-66%) gave the most exact functions per set at first (6, 5, then 1); the 80-96% band gave
  one or two per set. Notes: `build/scratch/r3/notes.*.md`.
  - **Inline callees.** MSVC compiles a callee defined earlier in the same file first, knows which
    registers it leaves alone, and keeps a caller's value in ecx/edx across the call. Where the
    original reloads ecx (`mov ecx, reg` before each call) or keeps nothing there, the original
    had not compiled the callee yet: declare the callee `inline` (it is compiled after its
    callers and stays out of line). `SetCurrentProgressPos` 57% to exact (`VuVec::operator!=`),
    `GjkSimplex::AddVertex` 27% to exact (`UpdateEdgeCache`, `ComputeDeterminants`),
    `ClosestPointsLineLine` 63% to 73% (`Clamp01`, which the PS2 inlines). The original's
    address order is not its compile order. Never move the caller to another file instead: the
    original's layout says which object a function was compiled in. The sign is mechanical:
    after a direct call, ours reads ecx or edx before writing it (not `push ecx`, not a zeroing
    `xor`) where the original does not (`build/scratch/r3/ecxscan/live.py`).
  - **Loops.** A plain `while` stores members every pass; a hand-inverted `if (c) do {} while (c)`
    keeps them in registers until after the loop. Use whichever the original does (`AddVertex`:
    `while`).
  - **Else-if chains.** A constant the original adds in one tail per arm (`mov reg, N; add edx,
    reg`) is an int local chosen by a flat else-if chain of independent `A && B` tests, added
    once after it (`RemapAnim` 38% to exact; a macro adding in each arm folds the constant). A
    flat chain over a pointer pair (neither, same, only B, only A, both) gives the original's
    block order where nested early returns do not (`DynoScene::AddJoint` 55% to exact).
  - **Flag reloads.** Where the original jumps past a flag's reload (`jmp` over `mov al, [flag];
    test`), the init arm falls into the shared tail: the init block, then a separate
    `if (flag) {A} else {B}` (`Action_JumpToGoalPos` 78% to exact).
  - **Zero registers.** A zero store at the top of a function sets up a function-wide zero
    register; the original's store is inside the block that needs it
    (`AddFiniteShotDebrisEffect2` exact, with the PS2's two momentum helpers as `__inline`; C
    needs `__inline`). The other way round, a loop toggle's `= 0` moved before an earlier loop
    gave the original's ebx zero with `this` in a slot (`DrawBezierSpline` 79% to 87%).
  - **Small idioms.** `(flags & m) ? 2 : 1` gives `test; mov eax, 0; setne al; inc eax`;
    `1 + ((int)(flags & m) > 0)` gives `setg`, unsigned `> 0` gives neg/sbb. `x ? C : 0` gives
    setne/dec/and at full width; `(x != 0) - 1 & C` narrows to `dec cl`. `(unsigned char)(x >>
    16)` gives a high-word load with al/ah byte picks (`FogPalCalc` 52% to 84%). `short &
    (short)0x8000` gives `and 0xffff8000; test`, `& 0x8000` gives `test ah, ah`.
  - **Fields and locals.** A byte cast at a fixed offset (`*(unsigned char *)((char *)p + 0x90)
    & 0x80`) can be a bitfield the struct already declares (`ToyResidentManager::RootMotion` 80%
    to exact); naming a cast whose type is the field's type changes nothing (nineteen functions,
    `.text` byte-identical). A local holding `obj->arr[j]` can stop MSVC sharing the element
    address: index at each use (`NuGHGCreateTextures` 80% to 98%). A local the PS2 does not list
    that holds a parameter's transformed value is the parameter written in place
    (`GUIMaker::DrawBox`, the original stores into the parameter slots: 92% to an effective
    match). A PS2 local reused at two points can be two scoped locals. A temporary that is one
    block's value belongs in that block (`NuLgtLaserDraw` 91.8% to 93.6%, slot sharing).
  - **Call-and-load operands.** In an integer product of a call result and a memory load, the
    operand order decides whether MSVC keeps the load's base pointer in a saved register across
    the call (call first) or reloads it after the call (load first): `p->n * Size(p)`
    (`PCRndrDrawItemSimple`, `PCRndrDrawItem` exact, two siblings +3 and +18). It only matters
    where a loaded base pointer is live across a real call: 106 swaps at table, `Fabs`, rand and
    string-length sites moved nothing.
  - **Float sums are not source text.** MSVC 7.1 reassociates a three-term float sum itself
    (`NuMtxMulR`'s `A + B + C` compiled as `(B + C) + A`) and picks a commutative product's
    operand order: judge grouping with `tools/fgroup.py` on the compiled code, and do not chase
    operand-order-only differences (`MulMtx`, `MtxMul4`).
  - **Statics.** A global referenced by one function only, whose store the original moves below
    a load through a pointer, is a file or function static (`RegisterShootableSingle`'s three
    counters; levelmgr's three DAT counters).
  - **Reading scores.** A fix that reproduces one block can flip the callee-saved pairing
    function-wide and lower the total (`ProcessMove` 87.0% to 82.2%): check the whole function.
    A real layout fix can lower reccmp sharply when it pairs lines badly
    (`ProcessContextMovement` 81% to 49%), and a function shorter than the original can drop 30
    points on a correct change (`GetShieldMtx`): judge by the residue and the size, not the
    headline number. Loop-head alignment padding (outer vs inner loops) does not follow the
    loop form.
  - **Behaviour checks found real bugs.** A register-only diff hid `Initialize`'s `a` testing the
    stage where the original tests `f & 0x10`; `b->Min.y <= Max.y` and `Max.y >= b->Min.y` take
    different NaN arms under MSVC (`GetTrisInAABB`). Check each jcc against the register it
    tests and each float compare's operand order.
- **The volatile audit (2026-12-06, Fable; build/scratch/r3/volaudit.md).** `volatile` is original
  only for shared state: the background loader's `volatile BGPROCINFO *` pointee (fields re-read
  with nothing between), the loading stage another thread waits on, a counter re-read after its
  own store. Everything else that used it was a stand-in and now has an honest form (row
  accessors, `VuMtx::Zero`, the PS2's inlined helpers, a float conditional). The PS2 dump records
  no qualifiers at all (no `const`, no `volatile`), so it cannot settle one; a local's storage and
  the inlined helpers' locals are the usable evidence. tools/dupcheck.py now fails on a `volatile`
  outside the audited globals (tools/volatile-allow.txt).
- **Round 3, later sets (2026-12-06): register roles, call tails and frames.** From the register-role
  research, big sets 8-9, the access, increment-order, PS2-locals and untouched sets
  (build/scratch/r3/notes.{regrole,big8,big9,access,incord,ps2loc,unta,untb}.md).
  - **One call per arm.** `if (c) f(p->x, A); else f(p->x, B);` lets MSVC cross-jump the two calls
    into one tail and hoist the shared argument loads above the pushes; a ternary argument or a
    local set in an if/else loads them after (the four `*_TauntOpponent` exact). The same holds for
    `X = f(c ? A : B)` written as two stores (`xCreatureRemap` exact) and for an `if (a || (b && c))
    f();` written as `if (a) f(); else if (b && c) f();` (`GUI_GetKeyName` exact: separate vtable
    registers). Where the per-arm calls have other shapes it lost 5-12 points (`RenderSkydome`,
    `MapRoomStuff::Process`, `Help::Process`).
  - **Pointer locals.** A PS2 pointer local that caches a field (`AIPATHCNX *cnx = pathinfo->cnx`,
    `icut = Data->RebuildCutscene`) fixes index-load order, register roles and slot order where the
    original reloads a stack slot and ours re-reads the field (`SetLocatorInFov` exact,
    `RenderShootable` 84% to 99.65%). It must be used everywhere the original reuses it: a half-used
    local moved `MoveToLocator`'s zero register (66%, then 93% when used everywhere). A pointer to a
    member struct set just before its first use as a call argument (`VuVec *N = &R.Normal`) gave
    `BoxGeom::RayCast` +20. A scan by PS2 local type alone is mostly noise (0 of 32: other names,
    other overloads' and inlined helpers' locals), and reusing an in-scope pointer for another value
    can cost 35 points (`TargetManager::Render`).
  - **Accessors.** An inline accessor's `this` dies at the load, so MSVC reuses the register (`mov
    eax, [eax+0xc]`); a plain `p->field` keeps p live and takes a new register (`WriteStream` exact
    with `MemoryBuffer::GetRemaining`). Elsewhere the PS2's accessors were byte-identical (17
    functions), so this needs the accessor's result in the pointer's own register.
  - **Statement order.** Increment order at a loop's end can decide register rank (`j++` before the
    pointer advance: `RenderShootable` +10), but a corpus sweep of 501 independent end-of-block
    pairs raised only ten functions by 0.01-2.6 points. The order independent fields of a local are
    filled can be the whole difference (`DrawLaser`: the eyes' w first, 85% to 99%).
  - **Frames.** A frame 0x10 or more too big can be by-value temporaries with no slot to share: put
    the named vectors in an inner block (`BoxGeom::RayCast` 0x64 to 0x44); `VuVec D = f(..)` at the
    declaration avoids a second copy, and a frame 16 bytes short means a missing by-value local. A
    frame 4 bytes short with equal slot profiles can be an array one element larger (`wtext[10]`).
    `tools/slots.py ADDR -v`: locals the original shares between sibling blocks are declared in those
    blocks. Swapped slot addresses with equal profiles did not follow declaration order or names
    (`FPSPlayer::Jump`).
  - **Copies.** `VuVec O = a - b` (by-value `operator-`) gives the original's `fstp; mov; mov` copy,
    per-component stores do not. A struct copy then a one-field store (`*(VuVec *)&m[3][0] = v;
    m[3][3] = 1.0f;`) keeps the first w store, which per-field stores let MSVC drop.
  - **Tails and switches.** `continue` against `break` in a switch that ends a loop body decides which
    arm keeps the shared tail (`EmitAttribute` +9.6). MSVC merges two else-if arms with identical
    bodies; an original with unmerged arms (`ProcessFaceOn3D`) needs a real source difference.
  - **Behaviour found on the way.** An inlined pool `new` may run the linking stores on the NULL arm
    (`xor eax, eax; mov [eax], reg`: `GetManifoldBoxEllipse`, the original's behaviour). `!(o <= e)`
    and `o > e` differ for NaN (`BoxGeom::RayCast`). A parameter slot reused for a local is a hint to
    check what is stored there (`LevelEditor::Load` passed the wrong buffer pointer). A missing
    8-byte inline (`EdFileOutputStream::Close`) was a missing store.
  - **Tooling.** `tools/msvctest.py` compiles without /EHsc and prints no code; a failed compile leaves
    the old exe, so read the build log before a score. Never pipe reccmp or a build into grep or head:
    a Wine child can keep the pipe open and hang the pipeline (40 minutes once).
- **Round 3, audit-led sets (2026-12-06): what moved after strategy audit 2.** The unlisted functions,
  extra-locals groups 1-2, proven-forms sets E/F, big sets C/D, the permuter apply, the leads, prover-guided and
  call-count sets (build/scratch/r3/{audit2,perm,bigd,pformse,pformsf,leads,callcount}/).
  - **Functions no list shows.** 18 counted at once (6153 to 6171): code identical in our exe that no report
    entry named. A FUNCTION marker needs the PDB line record of its own function; under identical-code
    folding the surviving copy's lines belong to another, and reccmp says "Debug data out of sync". Name
    those with `// SYNTHETIC: BIONICLE ADDR SYMBOL` (or LIBRARY) and the decorated name on the next comment
    line; for a deleting destructor the `??_E` name is the one reccmp pairs (`??_G` shares its address). The
    map's `$L` catch labels are inside a function and must not end it when sizing (progress.py). A class
    laid out by hand (`void *vtable; next; prev;`) hid a missing constructor: deriving `ClassEditor` from
    its real base found that the original constructs `theClassEditor` at start-up.
  - **Locals the PS2 lists.** Many "extra" names are renames: compare with the PS2 entry before touching
    code. The dump lists function-scope locals first, then each block's in source order, so it says which
    block declares the inner of two same-named locals (`NewStatusGoldCanisters::SubProcess`: `for (int i
    ...)` in case 0). The count is weak evidence where the PS2 body is another implementation
    (`NuRndrLineRect2di`) or lists nothing; check the original's own slots. A named element pointer (`Char`,
    `mj`) carries the pointer-loop strength reduction (removing it cost 50%), and where one variable's weight
    holds the registers (`Help::ProcessHints`) removing or splitting any local swaps edi/ebp (14%+): test
    each removal alone. Removing a dead local can expose the real difference: `AddColourPick` went exact on
    a flipped compare (`L < y ? L : y`); `DebugSupport::Process` became the same code as `Paused |= cond;
    ... return Paused;`. Where a removal leaves a stray je/jne, read where the original's jump lands and
    what is still in the register there (`InitialiseOnce`: a store after the if, not inside it).
    `pC += NuStrLen(..) + 1` before the call, not `pC + NuStrLen(..) + 1` as the argument, gave the
    original's `lea [edx+eax+1]` operand order (`Action_RoodakaMove` +1.15).
  - **Calls and tails.** The original calls in each arm where ours has one merged tail when the arms
    leave different outgoing-argument areas (`add esp, 0x10` against `0xc`): MSVC can't merge tails whose
    esp differs, so the source has the statements in both arms (`GUIImage::Load` +6.3). Splitting `if (A ||
    B) f();` into per-arm calls helps only where the original has separate call sites (18 sites tried:
    none rose, 14 fell). An early `return` the original sends to the shared epilogue is `if (p != NULL)
    { ... } return count;` (`MakeLayerList`). A zero register (ebp) survives only while a NULL-initialised
    local is returned on an assigning arm; `return Call();` removes it. MSVC propagates FLT_MAX into
    per-arm returns, so a shared `fld [esp]` tail cannot come from early returns. MSVC rotates `while
    (call())` however it is spelled (for(;;) with break, goto); the original's unrotated GetWord loops
    (`xRefScript`) need another shape. A loop counter's `xor` after the original's `jle` is `if (n > 0) {
    init; do { } while (); }`. A switch in a loop that tests at the bottom is `do { switch (tok) { ...
    case 0: continue; } } while (tok != 0);`, keeping case 0 so the jump table starts at 0.
  - **Copies and temporaries.** A 16-byte copy through `add reg, imm` and four int moves is the PS2's
    V128 (`typedef long128 V128`; ours `struct V128 { int v[4]; }` in VuVec.h): `*(V128 *)&dst = *(V128
    *)&src;` (`RenderSkydome` 79.5% to 97.6%); it helps only where the original forms the address right
    before the four moves. `new (mem) T(...)` keeps an inlined constructor's dead store (`Next = 0`) that a
    hand-written init helper loses. A plain local copy of a call result is copy-propagated away. `s->val =
    MAX(a, b)` assigned directly gives the merged `mov eax, ...; mov [obj], eax` tail; through a temporary
    it does not. `x = a*b; ... x = x*a*b` reuses a*b as a CSE temporary; splitting the statement removes
    it but rounds the intermediate (a behaviour change). A compiler-unrolled loop keeps repeated stores to
    one element that hand unrolling loses to dead-store elimination.
  - **Order the source does not set.** The load order of a float product's operands (`a*b`, `b*a`,
    `Mass*(a*b)` gave identical code); `fld global; fmul mem` against `fld mem; fmul global` follows
    whether the global is a CSE candidate; `DynoRay` and `Extents` field stores; a self-compare (`mov ecx,
    eax; cmp eax, ecx`).
  - **Honesty.** A stand-in can hide a real structure: after removing one, read what the original does
    there (`ProcessTarget` spills NextTargetId and re-reads CurrentTargetId; `DebrisDraw` writes `which`
    back to its parameter slot). The PS2 dump prints inlined helpers' reference parameters (`NUVEC &vIn;`),
    so an inline helper with an `int &` the PS2 lacks is a stand-in. `extern const float` for the
    `AIFloat_` globals raised `Action_EngageOpponent` 85% to 94%, but the original loads both from .data
    there too (only in another order): folding them to immediates is a stand-in and a behaviour change.
  - **NaN.** `test cl, ah; jp` after fcomp with cl = 5 is `test ah, 5`: the fall-through is strictly less;
    NaN and equal go to the jump (`LegoPickupScreen::Process` locked on NaN; fixed).
  - **Tools.** dfequiv's "commuted" refusals can be its own learning gap: inside a linear form our
    unrenamed data address sorted to another position than the original's (`PickupCounter`; LIN_CROSS),
    and its verdicts depend on check order (node ids are process-global). `tools/permute.py ADDR --try
    FILE` scores one variant body in about 1 s; of 21 permuter gains, 16 survived re-application by hand
    (compare flips, arm swaps with a negated condition, first-pair term swaps, loop reshapes); a reorder
    past a sum's first pair regrouped a float sum (`FireBullet`, rejected). Review a reordered switch case
    by case, and every for-to-while rewrite for a continue that would skip the increment. A call-count
    scan must ignore identical-code-folding names (ours linked /OPT:NOICF then; /OPT:ICF since 2026-12-22) and functions whose extents
    differ. Smoke: the hook DLL's trace thread formatted names into a 160-byte buffer, and hooked
    std:: instantiations' names (150+ characters) overflowed it at the first trace write, five seconds into
    the boot (433 hooked calls, 8 of 82 shaders); a name bisect could not isolate it, since any remaining
    long name overflowed (fixed: line[600], %.512s). When a smoke dies at a fixed time whatever is skipped,
    suspect the harness. Bisect with `tools/smoke.py --no-retry --skip "std::,0x..."`, and compare the
    hooked sets of a passing and a failing trace first. Briefs must
    say "poll a result file": workers wrote `pgrep -f` wait loops that match themselves and never end.
  - **An unrotated call loop is a two-part condition (r3-loopshape).** Where the original calls a
    loop's condition function once at the top and every arm jumps back to it, while ours calls it
    twice (rotated), look for a flag test before the call: the PS2 disassembly (`llvm-objdump -d` of
    `orig/ps2proto/BION~213.ELF`) shows the real condition. xRefScript and xDeriveFromScript were
    `while (!finished && NuFParGetWord(fp))`, the PS2 loading `finished` before every call;
    `while (call)` rotates whatever the body, as do `for(;;)`/`do`/goto forms. With the right header
    the remaining difference was registers (fp in edi instead of esi), which the "}" arm's `break`
    settled in xRefScript; xDeriveFromScript matches in the PS2's exact else-if form. A worker's first
    match, an always-true `while (!finished) { if (!call) break; ...}`, was replaced by the PS2 form:
    check a steering shape against the PS2 before keeping it. `tools/msvctest.py` lists calls only; for
    its assembly run `llvm-objdump -dr` on the `.obj` it leaves in `build/msvctest/`.
- **PS2 control flow as ground truth (r3-ps2flow, 2026-12-06 and 12-15).** Workers took the PS2's locals
  and types but rarely read its code; GCC keeps loop headers, condition order, arm order, early exits and
  call order close to the source. Selected by a mechanical sign (the original calls nearly the same
  functions as ours in another order; `build/scratch/ps2flow/scan.py`), then rewritten to the PS2
  disassembly's shape with the PC original as judge. Batch 2: 7 of 24 functions raised, none exact.
  - **Separate ifs, not else-if.** A PS2 `bnez $x` that falls into a second `bne $x,1` is two separate
    `if (v == 0) {...} if (v == 1) {...}`, each with its own call if/else; MSVC then hoists the shared
    constant pushes and tail-merges the calls (`Action_StrafeAttack2` 77% to 85%; a shared trailing
    call after `else if` is 7 points lower). `NuHGobjEvalAnim2Root` (exact) and `LegoPickupScreen::Process`
    are the same lever.
  - **If/else with the PS2's locals instead of a goto.** `LoadLevel`'s Piraka block as the PS2's
    `if (A || B) Next = 12; else {...}` with `NextPirakaCharacter`/`LastPirakaCharacter`, then one guarded
    call, made MSVC park the cold arms after a later `jmp` as the original does (84% to 94%). The `goto`
    form with the same logic did not.
  - **Partial inlining.** MSVC may inline an `inline` helper at some call sites of one function and call
    it at others. `ClosestPointsLineLine`'s first arm is the original's inlined `Clamp01` (`fcom 1.0; jne;
    fld 1.0; fstp`); written as the call it gained 10 points (73% to 83%), while the second arm stays a
    real call. `EllipseGeom::RayCast` inlines `VuVec::operator=` for one result and calls it for the other.
    An open-coded clamp hides this: find which of the original's sites are the inlined ones.
  - **Pointer-array locals.** The PS2's `CHARANIMSTATE *cas[2] = {&cur_state, &next_state}` drives the
    original's load order and registers even though its address never reaches the stack; reads through
    `cas[k]->` and through `i->` compile differently, and the best mix is per statement
    (`charbaseEvalInst` 71% to 94%, with `anm[1] = NULL; anm[0] = NULL;` in the original's store order).
  - **Empty-constructor holder for a guarded static array.** A function-static array whose guard has no
    constructor loop in the original (`test byte [flag],N; or [flag],N` and nothing else) takes a holder
    type with an empty constructor (`ClipFeatures`' `Contacts`, as `PoiMtxHolder`/`TempPoi`): 74% to 76%,
    with the 2-2 arm first as the PS2's `bne` fall-through shows (68% to 74%).
  - **Temporaries the PS2 lacks.** `float inv = 1.0f / YScale` (RayCast) and `fw = (float)w`
    (`eduicbRenderTexturePick`, where the original reuses the argument slot) removed: +2 and +2.5 points.
    `(float)(int)(float)w` is a real round trip where the PS2 shows `cvt.w.s; cvt.s.w` and the PC
    `_ftol2; fild` (same value for any int).
  - **The original's layout can still lower the score.** Moving a case or arm to where the PS2 and the PC
    original both put it lowered `ProcessContextMovement` (81% to 58%), `VFX_Process`, `fnParseBegin` and
    `toyMoveIdle`: the rest of the function's register allocation then diverges. Judge the layout from the
    diff; keep the score's verdict.
  - **Read-modify-write to memory.** `Jiggy->NumBits++` (`AddJiggy`) and `i->loopcnt++`
    (`charbaseUpdateInst`) are `inc dword ptr [m]` in the original and load/inc/store in ours; answered in round 69: a field
    reached through a pointer or reference keeps `inc [m]` (an inline taking `int &`, accepted by Chris).
  - **Kept stores.** `LoadLevel`'s consecutive `LoadLevelProgress` stores (10 then 20; 90, a pointer store,
    then 100) are kept by the original and merged by ours; cause not found.
  - **Round 2 (2026-12-15): 8 exact of 28 untouched PS2-backed functions.** The same reading of the PS2,
    on functions no pass log named. Most exact matches came from the PS2's local list, not its branches:
    - *Locals the PS2 lacks.* A walking `char **p` with a precomputed `n` (`Action_SetParam` 83% to exact:
      `params[i]`, `params[i + 1]`), a copy `ix` of a field re-read in a chain walk (`SelectNextRTL` 79% to
      exact), a selector `anim` before one shared call (`Sidorak_TauntOpponent` 86% to exact: one call per arm
      as the other four TauntOpponents, but `Timer = -1` before `SubPhase++`), an inline helper's
      `group = &groups[n++]; return group;` (`return &groups[ngroups++];`: `AddLocatorGroup` 71% to exact,
      `Reset` 52% to 78%). The earlier extra-locals groups stopped at 93% as "register residue"; below that,
      the extra locals were the structure.
    - *Where a zero-initialised local is set.* `cnt = 0` moved from the top into the branch that uses it,
      where the PS2 stores `$zero` (`NuSpecialFindMulti` and `NuSpecialFindMultiWC` 77-81% to exact: it decides
      which locals get registers). `xLevel`'s `Status = 0` first of its block, as the PS2's `sw $zero` order
      (74% to 92%).
    - *Swapped roles.* Two lengths where one is a copy of the other (`move $21,$17`) and reset from it later:
      ours had the names the other way round (`GUI_DrawBoughtHint` 76% to exact, nothing else changed).
    - *One shared tail.* A store and `return` the PS2 makes once after an if/else, written in each arm, gave
      `ai` the weight to take `cr`'s register (`Action_GetBoomerangTarget` 60% to exact once written once).
    - *Float compare operands.* `A <= Prev` loads A first (`fld A; fcom [Prev]`), `Prev >= A` loads Prev: the
      same predicate, NaN included; follow the PS2's `c.ole` operand order (`GUI_DrawHealthIcon` +4).
    - Unmoved: register roles with identical code (`Action_SetRadarFriendly`, `Action_SetBossHits`), a spill
      homed in an enregistered parameter's slot (`NuSoundPlay3dLoopSfx`), loads hoisted above two stores
      (`edrtlRender`), a materialised bitfield bool (`GUI_GetBoughtCheatText`).
  - **Round 3 (2026-12-15): extra locals below 93%, 3 exact of 37 (2 more effective).** Functions whose source
    declares locals the PS2's entry lacks (build/scratch/ps2flow/xlocals.py). What moved:
    - *A copy of a parameter.* `MoveAlongSpline` 89% to exact: the PS2's `Accum = KVal`, written after
      `Fraction = KVal - (float)Segment`. The original's odd `mov eax,[arg]` ... `mov [arg],eax` self-copy is that
      local sharing the argument's slot; with the copy first it scored 83%.
    - *A re-test after an if/else.* `GUI_GetLevelToUnlock` 85% to exact: the PS2's second `if (LevelString)`
      after the if/else (`stringEntry` held across it) gives the original's mid-function flush of stack
      arguments, open in docs/log.md: the flush comes from the arms' join being tested again.
    - *Pointer temps.* `GenSplineGetPoint` 81% to exact (no `p` for `*(NUVEC *)Point = pts[Indx]`);
      `Creature::UpdateWeapon` 86% to 96% (the member-function-pointer call with `cdata->Attacks[i]` at each use,
      no `ad`/`fn`); `WithinConnection` +5 (`current_cnx->ix[0]`/`[1]` re-read, no `shared` copy).
    - *One shared compare tail.* `WithinConnection` +6: the original's arms jump into one `fcomp [result]; jne`
      with `r1*r1` or `r2*r2` on the x87 stack. Each arm sets the PS2's `result` and `d`, then one
      `if (d >= result) {...}` follows the if/else tree (`>=` keeps the NaN arm; `d` stays in st0, unspilled).
      (Corrected 2026-12-22, equivalence phase e12: it does not. MSVC stores a float local set in several arms and
      read after they join, so `d` was rounded before the compare where the original keeps the product on the x87
      stack, 0x4dbe20-0x4dbe2e. Each arm now compares its own product, 89.1% -> 80.9%, a behaviour fix.)
    - *A reference local.* `Action_PlayMusic` 90% to 98%: the PS2's `float &sfx_id = processor->action_data4`,
      live across the early `return 1`, gives the original's load of `processor` before the test.
    - *Block scope.* `LevelManager::ResetPuzzle` 66% to 82%: `i = 0` inside the nested block where the PS2 has
      `move $18,$zero` (the original reuses a zero register; +10), and a frame clamp as a block-scoped `int j`,
      not a function local or a ternary (its stack slot; +4).
    - *Typed rows.* `Creature::ResetDynamicCreature` 69% to 79%: the group row as a struct with AIROW's layout and
      struct copies (`row->p = ApiPos`, a six-int copy), where per-field `*(int *)(row + N)` stores did not
      give the original's `lea`-pointer copies.
    - *What does not apply.* Most extras were live in the original (removing them lowered the score: `icon`,
      `style`, `Dir`, `colour`, `d`, `cosdist`, `have`/`tw`/`kind`, `q`/`ql`, `GetNumHelpLines`' `n`) or PC-only code
      the PS2 lacks (`lang`, `english`/`ascii`); renames to the PS2's names change nothing. Where the PC original's
      shape differs from the PS2's (`CollideAbilityTriggerExit` shares one `NuStrIStr` call where the PS2 has
      three; the PC unrolls `CurOwner[0..5]`), the PC is the reference. MSVC canonicalises the operand order of
      simple sums and products: swapping `h + v` or `a * b` in the source never changed the code.
  - **Round 4 (2026-12-15): 42 more, none counted.** Two new forms: a float *selector* local
    (`TempF = 1.0f` / `expr` / `Dest`, then `Dest = blend(TempF)`) where the original sets `Dest` in each arm
    and the blend reads its stack slot (`RenderCharInst` 83% to 92%; the giveaway was our folded constant arm,
    an unpaired sum in fgroup); and the result built in the input's temporary (`V.x = px; ...; return
    V.AddFwd(...)`), whose `w` the original carries from that slot (`BoxGeom::SupportPoint` +4). A one-statement
    dot product written out, not `VuVec::Dot()`, where the original's operand order is specific
    (`ConvexMesh::Initialise` +5). An unused 64-byte local can be what gives the original its
    `and esp, -16` frame (`SplineEditor::DeletePoint`): check the prologue before removing one.
  - **Rounds 5-6 (2026-12-15): untouched functions and counted twins.** A tiny callback at 15% can be control
    flow, not types: a statement after the `je`'s landing point runs on both paths (`cbExcludeID`, `cbAssocID`
    exact, a behaviour fix). A counted function whose *original* is nearly the same instruction sequence is a
    source model (strategy audit 3's `twins.py`): a shift spelling (`x << 4`, `yoff + (y << 3)` against
    `x * 16`, `y * 8 + yoff`) swapped two parameters' registers (`EdRenderControlText` 53.6% to 99.2%); a flag
    set and cleared in a nested if/else under `nparams > 0`, with its own `else`, is the original's
    load/`and`-`or`/store through eax, where a combined `&&` gives `and [mem]` (`Action_SetTargetable` exact).
    Porting a sibling's body: run fgroup, as the same x/y/z body regroups different rows in different functions
    (cutscn.cpp's `MulMtx`). In gameapi (`/Op`) float locals spill, so they are no steering device there.
  - **Round 7 (2026-12-15).** A zero store the PS2 repeats in each arm (`sw $zero` three times) is written in
    each arm: MSVC then shares one zero register across them (`NuDatOpenEx` exact). A PS2 `slti`/`addiu -N`/`movz`
    on a loop counter is a wrap at the head of the body (`if (i >= 7) i -= 7`), dead but kept by both compilers:
    MSVC emits the entry test and threads the back edge past it (`ProcessMasks` 96.6% to 99.8%). An extra call in
    ours where the original has one is often MSVC tail-merging two call sites (each arm pushes its arguments,
    then `jmp` to one `call`): it needs the same register state after the call on every path, so a reload on
    one path blocks it, and the cause is allocation, not a missing statement (`PickupManager::Find`,
    `AIFollowPathAwayFromDestination`). Stack arrays the PS2 clears with memset are a plain loop on the PC, not
    `= {0}` (`ClassEditor::FindNearbyObject`).
  - **Round 8 (2026-12-15).** A float argument the PS2 picks by an if/else can be one full call per arm on the
    PC too, not a selected local (`GUI_PulseFlameHands` exact). A refresh call last in the function can belong
    inside the guarded block: if the original's early exits jump past it, move it there (`edgraInstanceDestroy`
    exact, a behaviour fix). Unrolled loops: MSVC can group one source sum differently in each unrolled copy,
    so a bracket that fixes one copy breaks another (fgroup counts move both ways); leave those. fgroup's
    DIFFERENT on a compare can be only the operand orientation with identical sum trees: check nanarm before
    treating it as grouping. The same bracket on neighbouring lanes can change the frame for one lane only
    (`DynoTri::SqrDistance`'s `Q.y` free, `Q.z` 0x10 more frame and 10 points): check the frame, not only fgroup.
  - **Round 9 (2026-12-15).** A one-element array of the parameter's type that the PS2 lists (`char *Table[1]`)
    and passes by address: write `Table[0] = param; f(Table)`, not `f(&param)`; MSVC reuses the parameter's
    slot and emits the original's self-copy `mov eax, [esp+4]; mov [esp+4], eax` (`LoadLoadingScreen1` 47.6% to
    exact). A member pointer the original loads once for a test, a call and a store, where ours reloads it, can
    be an inline helper holding a body the class has elsewhere (the destructor's `Close()`: `SoundQueue::Run`
    67% to 97%). A product the original computes before a call: compute it into a local before the call (97%
    to exact).
  - **Round 10 (2026-12-15).** Read the PS2 *types*, not only its flow: a member the PS2 declares as a
    one-element array (`char *PortalRoomList[1]`) with a one-iteration loop around its setup gives the original's
    reload after the indexed store (`SetupRoomVisList` exact). A cached `c = *p` the PS2 does not have: re-read
    `*p` at each use (`PreScanStringW` 71.6% to exact). A tail the PS2 repeats in each switch case: write it in
    each case (`FaceInfo::stateDead` exact). A hand-written length scan where the PS2 calls `strlen` is the
    `strlen` intrinsic (`lea edx, [eax+1]; ...; sub eax, edx`). A float the PS2 zeroes in a delay slot and one
    arm never assigns keeps 0.0 there: the original shows it as a stale value left on the x87 stack
    (`GUI_DrawGoldModeBar`, a behaviour fix).
  - **Round 11 (2026-12-15).** A PS2 `b` into a later shared `jal`, and an original arm that pushes its
    arguments and jumps to a shared call, is an else-if chain: the tests after the shared call are skipped on
    that path, which is behaviour, not layout (`GUIMaker::ProcessInput`). Check each constant argument of
    calls like `ChangeLevel` against the original (`GUI_QuitLevel`: 2 where the original passes 0). Check a
    file header's word indices against the `lea` of the read buffer (`LoadSample` read words 0-2, the original
    1-3). Sign-bit tests the original compiles to `test ah, ah`/`test cl, cl` come from `& 0x8000`/`& 0x80`, not
    char casts. fgroup can miss a regrouped sum inside an `(int)` cast: read the `fadd` order in the diff.
  - **Round 12 (2026-12-15).** A conditional value the PS2 builds in a local (`ValB = a; if (ValB == 0.0f) ValB
    = b;`) rather than a ternary: the ternary let MSVC keep the call result on the x87 stack
    (`fnCharAttribWeaponFireDelay`). A flag the PS2 sets in both arms and tests again, not a test nested in the
    first arm (`FPSPlayer::ProcessWeapons`). A find-or-claim result variable set at each success point and tested
    once (`CheckAIMessage`). A float product the original computes once and spills as a dword: no named local where
    the PS2 lists none, but check the spill is `fstp dword` (rounded to float, as a local would be) before dropping
    the local (`eduicbProcessSlider`). Several filter tests merged into one flag the PS2 sets in each
    (`edpartThingsInstanceMenu`). Stores in the PS2's store order (`InitBossHearts`).
  - **Round 13 (2026-12-15).** A pointer local the PS2 lacks (`Out = &Player->field; if (*Out < a && *Out >= b)`)
    lets MSVC CSE the second test; the original re-reads the field (`Camera::UpdatePlayerCamera`). Two named
    vectors the original keeps in one slot (a `NuVecScale` result, later overwritten by a copy) are one local:
    keeping both moves every later slot (`Creature::CheckFeetInWater`, frame size now the original's).
  - **Round 14 (2026-12-15).** A call the original shares between two arms (each pushes its arguments and jumps to
    one call) can come from a PS2 flag tested once after both arms set it (`LegoPickupScreen::Process`'s `Close`).
    A struct-element pointer the original computes once (`imul 0x34` once, then `edi`-relative) is a pointer local,
    and it changes which case arms MSVC merges (`GUI_MemCardText`). Before trusting a differing callee name, check
    the callee's address: a linker-folded static is the same call under another name.
  - **Round 15 (2026-12-15).** A same-file function the original inlines at one call site and keeps out of line
    for others: `__inline` on its definition (`CreatureManager::SetAttackStatus` in `RemoveCreature`, exact;
    `ShaderExprNode::AppendOperand`); MSVC still emits the out-of-line copy. Not always: `TidyMtx` lowered
    `FindSplineMtx_90`. The PS2's allocate-and-construct shape (`memset` under its own null test, then
    `new (mem) T` with an inline ctor, the body under `if (p != NULL)`) gives the original's spilled result and
    out-of-line null arm (`RadarManager::AddBlipInternal`). A loop's end bound (one past an array) names whatever
    follows the array in each build: uninitialised globals are commons in the linker's order, so give the array
    and its neighbour initialisers to keep them in source order (`BuildWaterTable`).
  - **Round 16 (2026-12-15).** A bitfield `|=` compiles to the xor-merge insert (`or; xor; and mask; xor`), a
    plain `=` to and/or: an xor-merge residue on a flag store means the original accumulates
    (`CreatureMsgCont::Process`, a behaviour fix). A function pointer the original registers is the linker-folded
    survivor when the bodies are identical (`RegisterBaseTypes`: `SerialiseInt` for Short/Float/Enum). A vector
    `+=` through an inline operator can make MSVC cache the destination's address in a callee-saved register and
    shift every register role; per-component adds avoid it (`Creature::ProcessBegin` +12.7). A recursive function
    the original inlines once in a caller needs a `__forceinline` copy of its body (`FindWindowIncChildren`).
    MSVC (without `/Op`) reassociates an unparenthesised float sum (`NuMtxMul`'s `A + B + C` compiled as
    `(B + C) + A`): read the grouping from the compiled code (fgroup), not the source.
  - **Round 17 (2026-12-15).** A score search that reorders statements must check aliasing through pointer
    locals too: `Root = &Toy.RootMove; ... Toy.RootMove = V000; Move->z = Root->z + Move->z;` reads the zeroed
    vector (`FPSPlayer::Terrain`; reccmp scored it 0.2 higher). Read the order of loads and stores to the same
    memory from the original. A PS2 function-level local reused across blocks (`time_passed` in
    `VFX_UpdateSystems`, +8.5) and an explicit matrix local filled by unrolled stores (`FabsTransform` in
    `MeshGeom::GetMinMax`, +18) move frames where block-local copies do not. For a NaN-only compare fix, try both
    operand orders of the negated compare: `!(rr > sum)` kept the score where `!(sum < rr)` lost 0.4. Declaration
    order did not move a single slot in cropToCircle2 (160 shuffles) or VFX_UpdateSystems.
    `tools/reorderscan.py` replaces the lost build/scratch/r3/reorder/scan.py and resolves pointer aliases.
  - **Round 18 (2026-12-15).** A ternary on the compare (`if (c ? y > 5 : y > 3)`) compiles to two `cmp` arms and one
    `jcc`; on the limit (`y > (c ? 5 : 3)`) to `neg/sbb/and/add`, which also moves the function's allocation
    (+25 on `eduicbProcessTextPick`); a ternary whose value is stored keeps the sbb form. Two sequential loops the
    original gives separate counter slots use separate counters (`NuHGobjRndrMtxDwa`, +6.6; the PS2's s0 cannot
    show it). `p = x->f` inside the condition after a first test delays the load as the original does. A permute run
    on a behaviour fix's source can recover its score cost (`DebugSimpleTerrCast`: 65.2% to 76.2%, above the old
    74.4%): run one before holding a fix as a diff. Copy-pasted siblings (`Debug*`) can carry stores the original
    lacks: compare the store sets.
  - **Round 19 (2026-12-15).** A missing store is a behaviour difference only if the slot is read before its next
    write (HingeJoint: the original drops `LeverB.z`, then `PlaneSpace` overwrites all of `LeverB`). By-eye audits
    miss order bugs (a whole-struct copy before its members are set): list each local's stores and loads in order
    on both sides. `x * k * d` without parentheses can compile as `(x * d) * k`; write the original's grouping
    explicitly and check with fgroup (`V4_JOINT_KEY6`). An index re-evaluated at each use (`rooms[room_list[1]]`)
    rather than hoisted into a pointer moved `NuPortalWhichRoom` 31 points. A Constraint writer that steps `C++`
    per row, as the PS2 does, took `BallJoint::AddConstraints` from 72.5% to 92.8%.
  - **Round 20 (2026-12-15).** MSVC (no `/Op`) factors a common multiplier out of a sum (`gs*dt*dt*g + my*dt` as
    `(gs*dt*g + my)*dt`: NuPartDrawBatch) and shares a sub-sum between statements (`rot + u + r` as
    `(u + r) + rot` to reuse `u + r`: PCRndrDrawItemFaceOn); explicit parentheses stop both, and fgroup lists the
    victims as unpaired, not DIFFERENT. After adding brackets re-check the statement order (FaceOn's fifth vertex
    in x, y, z order was worth 19 points). A whole-vector copy as `*(VuVecData *)` (a plain struct) gives the
    original's interleaved dword moves where `*(VuVec *)` gives field moves (+6.9). A float ternary keeps the value
    on the x87 stack where `d = x; if (c) d = ...` reloads it (+3.4). An early `return` against the original's
    `je` to a shared tail is a behaviour difference when the tail has a side effect.
  - **Round 21 (2026-12-15).** Compare switch jump tables entry by entry: which case values share a target and
    which go to the default is behaviour (NuSoundPlayStereoV's NULL token). MSVC drops empty `case` labels and
    `default: break`, rebasing the table at the lowest real case (`add reg, -2; cmp reg, 0xa`); a `goto` to a
    label at the loop tail keeps the 0-based table and the original's `cmp reg, 0xc`. A small member the PS2
    calls but our source computes inline through a local the PS2's local list lacks was inlined on PC: write it
    as an `__inline` member and call it (CreatureSet::GetNumCreatures, exact). `0.0f < x` and `x > 0.0f` give
    different instructions (`fld 0.0; fcomp x; test ah, 5` against `fcomp 0.0; test ah, 0x41`) with the same
    NaN behaviour. A change that shortens the function can lower reccmp's score though its region became exact
    (the tail comparison is truncated). Open: the original keeps a vector's scale factor on the x87 stack for
    every component (`fld c; fmul st(1); fstp c`, then `fstp st(0)`), where ours consumes it with `fmul [mem]`
    (ProcessPush, NewStatusAchievements::Render, NewStatusGoldCanisters::Render): solved for the matrix renders in
    round 22, still open for ProcessPush.
  - **Round 22 (2026-12-15).** A scale factor the original keeps on the x87 stack across three rows (`fld st(0)`
    per row, the last row consuming it, or `fld v; fmul st(1); fstp d` per component and `fstp st(0)` per row) is
    an inlined helper with a by-value float parameter, called once per row: `static __forceinline void
    ScaleRow3(float *d, float *v, float s)` in support.h. `s * v[i]` gives the first form, `v[i] * s` the second.
    Where the original pops the factor per row, pass the scale expression at each call, not a local. Written out by
    hand the same statements do not match, and a single call (one use of the factor) does not either. A constant
    zero the PS2 adds (`ZOffset`, at 0x34c2f8) makes MSVC fold `x += 0.0f` into the plain dword copy the original
    keeps, where `x = x` is dropped; the copy also keeps a later load after the store (ButtonWall::Process). Two
    values meeting at a join get their own local (`value = def != NULL ? def->value : text`) for the original's
    `mov esi, edi` arm (EvaluateCondition, 93.4% to 99.8%). `p->f -= t` through an accessor can match where a
    `float *` block does not (GUIList::Render). `tools/switchscan.py` compares switch partitions in both builds.
  - **Round 23 (2026-12-15).** Read the branch targets in a reccmp hunk before the registers: a `je` whose target
    differs while the code around it lines up means the two builds rejoin in different places, an exit that skips
    stores (cbPtlSelGSort) or a null test that lands on the block after it (cbPtlGSortMenu). An `f = f` arm, a
    value "kept" across a join, is a tell: read where each `jne` lands (PCRndrBloom's stages 2 and 3 went to
    `f = 1.0`). An inline member's body takes the PS2 callee's store order (CreatureMsgCont::Reset, exact for
    CreatureManager::Reset). A float call result that the original pops after `fild; fmul st(1)` is a local
    (GenericDamage). The by-value scale helper (Round 22) keeps the factor only when it is a product; a quotient
    or a difference is consumed in every form tried. MSVC does not inline a plain member the original seems to
    have inlined (Profile::SetRequirement). Use `orig/Bionicle.exe` by name: `orig/*.exe` also matches
    bionicle_win2k.exe, a different build.
  - **Round 24 (2026-12-15).** Lessons from this round:
    - **Branch targets.** `tools/branchscan.py --min 4 --ctx 6` lists the jumps whose targets land at different
      aligned places. When the code around such a jump lines up, resolve its target in llvm-objdump on the
      original. `cbPtlColMenu`'s null test landed on the epilogue, 51 bytes past the attach block ours ran. Most
      leads are the same behaviour: jump threading, a shared epilogue, a dead store.
    - **A cheap pre-pass.** Compare the call and branch counts and the multiset of non-address immediates
      between the two disassemblies, bounded at the last `ret`. A difference that is not a register or slot
      swap is a lead. Stack-slot swaps show up too.
    - **Repeated inlined helpers.** A helper inlined more than once wants one sibling block per call, each with
      the helper's locals. edrtlDrawCursor: `{ _VUVEC p1, p2; NUMTX *mtx = NULL; ... }` three times, as the
      PS2's three sets of p1/p2/vmtx show.
    - **The PS2's inline members.** The PS2's out-of-line copies of inline members (FindCharacterFromAIName,
      InitRadius, GetLockItem) are levers, but their store order is only a lead: GCC schedules stores, and the
      PS2 order lost in InitRecoil and CreatureSet::Reset.
    - **Header hazard.** A member declaration added to a class header can shift an unrelated function in
      another TU (cutscn.h moved one in frontend.cpp). A file-static inline does not.
    - **Inline `return 0`.** When the original places it before the epilogue (`mov eax, reg; jmp +2; xor eax,
      eax`), write `return rv;` inside the block and `return 0;` after it. `else rv = 0; return rv;` puts the
      `xor` after the `ret` (charbaseRenderInst).
    - **Permute.** At 95-99%, where the residue is store order or register choice, permute found nothing in 17
      functions.
  - **Round 25 (2026-12-15).** Lessons from this round:
    - **Branchscan below 90%.** One lead in a hundred was real. Both real ones had the original's target jump
      over a whole block that ours ran: a loop (DebFree) or a status re-test (FillBuffer). Read a lead first when
      the original's target skips a loop or a store block, whatever the function's score.
    - **A test after an if/else-if is not necessarily a common tail.** `if (hr >= 0) state = 0;` written after
      both failure arms also ran on the success path. The original's success path jumps past it, so it belongs
      inside each failure arm. MSVC still merges the two copies into one block, and the score rose.
    - **Inline copies shift jump displacements.** A `*(V128 *)` copy reproduces the original's inline 4-dword
      copy where `VuVec::operator=` is called (PuzzleSegmentCompleted 0x47c727). But the extra bytes shift every
      later jump displacement, and the score falls until the other length differences are matched as well.
    - **Leave store order with no read dependency.** The order of independent field stores in an initialiser
      loop (ReadTexAnimSet) is scheduling: matching the original's order cost 1.4 points.
    - **Separate copies of a tail call.** Swapping arms so that a tail call comes second lets MSVC merge the two
      calls into one (PickupManager::Process's PickBlock), where the original keeps two copies.
  - **Round 26 (2026-12-15).** Lessons from this round:
    - **Read every weak nanarm "DIFFERENT?" pair in both operand orders.** The original can hold an inversion in
      its own source. edrtlCalculateBurnout's flare clamps are the mirror of its threshold clamps (`fld
      target_flare; fcomp new_target`, then `je`/`jnp`), and ours had the sensible direction. Decode the x87 flags
      for each arm rather than trusting the direction that makes sense.
    - **A store both arms reach.** branchscan misses a store that the original reaches from both arms of an
      if/else, when ours has it in one arm only and the target bags are the same size (edrtlRender's far clip).
      When both arms of an if/else end in the same store in the original, check that ours has it after the join.
    - **`a > b` and `b < a` are the same test in C, NaN included.** `fld a; fcomp b; test ah, 0x41; jne skip` and
      `fld b; fcomp a; test ah, 5; jp skip` both skip the store on NaN. Only a negated comparison (`!(a <= b)`)
      changes the NaN arm. Writing the original's operand order is a shape lever, not a fix (NuPartSetRepeatBox).
    - **A fixed-trip loop over global arrays.** `for (i = 0; i < 7; i++)` is unrolled in full. `i = 0; do { ...;
      i++; } while (i < 7);` keeps the original's rolled loop with one strided counter.
    - **Pointer locals for inlined `operator+=` pairs.** Where the PS2 lists inlined `this` pointers, a local such
      as `VuVec *Mn = seg->X->Target.Min` reproduces the original's single load. Indexing through the member
      reloads it, because float stores may alias (PuzzleSegmentCompleted +1.9).
    - **Vtable names from the original's ICF fold are not hierarchy.** The original stores `GUIWindowList::vftable`
      for `GUIActionList` members because its linker folded identical vtables. We linked `/OPT:NOICF` then (`/OPT:ICF`
      since 2026-12-22, which folds ours the same way). Do not change
      base classes against the PS2's types to reproduce a fold.
    - **Unsigned 1-bit fields.** On an unsigned 1-bit field, `x > 0` compiles to `test; jbe` where `!= 0` gives
      `je`, with the same behaviour (ProcessShootable).
  - **Round 27 (2026-12-15).** Lessons from this round:
    - **Decode every compare nanarm leaves unparsed.** ClosestPointsLineLine's `fld |denom|; fcomp eps; test ah,
      0x41; jp` sends greater and NaN to `return 1`. Ours had the arms inverted (`<= eps` returned 1), and no tool
      had judged it. For a mirrored jump (jp against jnp), check that the arms are swapped: compare the code at the
      original's fall-through with the code at ours's jump target.
    - **Read a lead to the store it lands on.** UnlockRoomStuff's `jne` at 0x436d36 was passed in round 26 as "the
      same value reloaded". Its target was the shared `MenuActivate = 0` store, which ours ran on one path only.
      `tools/branchscan.py --join` now lists such stores.
    - **The `this` of an out-of-line operator sets the code.** `VuVec::operator+` (0x405740) computes `v.x + x`, so
      `a + b` passes `b` as `this`. Read which operand the original loads into `ecx` (DrawBezierLine 70.9% to 93.0%;
      the same values).
    - **A PS2 local listed twice is two block scopes.** `float r` twice in PlaySfxByIdEx's stdump means one `r` in
      each block. A single function-level `r` changed the frame (70.6% to 82.7%).
    - **Stand-in copies of locals.** A second flag always equal to the first, or a pointer and value pair passed
      straight to one call, are stand-ins. Removing them took LoadScenes from 64.5% to 84.4%.
    - **Inline helper registers.** Reordering an inline helper's parameters does not change which register holds
      which argument; the uses decide (GenSplineGetDirMtx).
  - **Round 28 (2026-12-16).** Lessons from this round:
    - **A ternary argument to a member-pointer call spills.** `(Axis[0].*Mul)(D.x < E.x ? D.x : E.x)` selects into
      a temp. The original has an if/else with one push and call per arm, which takes the same arm, NaN included
      (BoxGeom::SqrDistance 67.2% to 87.9%). Keep the member pointer, or the operator inlines.
    - **Pass an operator result straight on.** `Fa->Cp + Normal * Fa->Radius` pushes the `*` result's address. A
      named `Offset` temp adds a copy (ClipFeatures 75.6% to 77.2%).
    - **One frame block, one local.** Where the original's frame has one block for two of our locals, fold the
      second into the first. GetMinMax writes the abs back into `Axis` and the sum into `Rad`, with no `Delta`
      (63.3% to 88.8%).
    - **Scale at the use, not in an accumulator.** `yoff + y * 8` at the call and `y += dy` give the original's
      strength-reduced loop (DrawButtonText 69.6% to 79.4%).
    - **Product operand order is not always canonicalised.** NuMtxMulH had been "different instruction forms".
      Writing each product in the original's load order made dfequiv prove it the same code reordered, so it
      counts.
    - **Repeated PS2 names are mostly inlined helpers' locals.** Of 99 tried, 2 raised the score. Wrapping a
      repeated loop counter changes nothing; wrapping a repeated struct (RayResult) can help. A PS2 type that
      differs between entries marks an inlined callee.
    - **Before scoping a local, check what reads it after the block.** An automated wrap of ProcessBullets'
      `Result` passed regress, fgroup and nanarm, but its second block read a fresh, uninitialised struct. No
      tool sees a read of an uninitialised struct field.
  - **Round 29 (2026-12-16).** Lessons from this round:
    - **A constant `? 1 : 0` argument is a call per arm.** `f(.., g() ? 1 : 0, ..)` compiles to `neg; sbb; neg`.
      The original's `push 1` / `push 0` in two arms joining at one call is `if (g()) f(.., 1, ..); else f(..,
      0, ..);`: MSVC merges the call tails (FindPuzzles 89.9% to exact). The form is rare: one site fitted in the
      uncounted functions. Where the original selects a variable and shares one call (Creature::UpdateAnimState,
      Action_BohrokLaunch), the call per arm scores lower.
    - **Read the PC slot before scoping a PS2 repeated local.** ProcessBullets' three PS2 `Result` locals each sit
      beside a `DynoRay Ray`: two belong to the PS2's inlined SceneManager::RayCast. On PC RayCast is a call, and
      every cast passes the same `&Result` slot, so one function-level local is the original's form.
    - **dfequiv's "different instruction forms" mostly have no source lever.** Of 42, none turned. In 3-term
      product sums held in x/y/z temporaries (the MtxMul family) the written operand order does not move the
      `fld`/`fmul` order; inlining the temporaries regroups the sum to `a + (b + c)`, which dfequiv rejects. No
      lever either for a jump-threaded `jmp` against `je`, an unmerged early-return epilogue, `sub` against
      `add -7`, `lea` against `inc`, or `add esp, 4` against `pop ecx`.
    - **Struct temps the PS2 does not list are often real.** Folding 15 single-use VuVec temps: 8 gave identical
      code (temps feeding `__forceinline` SubFwd, AddFwd or ScaleFwd fold away anyway) and 7 scored lower,
      because the original has the temp. Folding pays only around out-of-line VuVec operators.
    - **Statement order before a float conversion moves allocation.** eduiRenderGradBox's four independent
      shifts in the order `w, fw, y, x, h` gained 2.5 points of 60 orders swept.
  - **Round 30 (2026-12-16).** Lessons from this round:
    - **A merged cleanup shows the call shape.** `push 0; push x; call f; push eax; call g; add esp, 0xc` means
      `g(f(x, 0))`. The 0 is f's second argument, not g's. MSVC merges two calls' cleanups only when the pushes
      fit the callees' declared arguments. Where our prototypes differ, call through a cast to the shape the
      pushes show, after checking that the callee does not read the dropped argument (DebrisRenderToTarget exact).
    - **A test emitted twice is a split source.** If the original has `if (A) { X } else if (B) { Y }` with Y's
      test compiled twice (one copy skipping a test already known), write the source split on the outer condition,
      with Y in each half (NuDisplayListRndrSpecial exact).
    - **Byte extraction from a 32-bit field's high half.** `(unsigned short)(x >> 16) & 0xff` gives the original's
      word load and `and eax, 0xff`. `(x >> 16) & 0xff` gives a byte load, and `(unsigned char)(x >> 16)` gives
      `movzx eax, al` (CreateFogEdMenu exact).
    - **A row pointer local survives a folded register-convention call.** `VuVec *row = (VuVec *)&M.m[0][0];` keeps
      ecx across the folded NuMtxCopy where `&M.m[0][0]` written inline is recomputed (SpecialObj, now effective).
    - **Write a PS2 local's early copy where the PS2 does.** GUIWindow::Draw's `colprev = stylecol` before the
      flash, overwritten in one arm, replaced an if/else that set it in both (exact).
    - **Declaration order does not move a pure stack-slot permutation** (ButtonWall::Render, BezierLineLength,
      PickupManager::Render, AIPathSysLoad, NuLgtArcLaserDraw).
    - **Some reccmp diffs are naming artifacts.** reccmp shows an immediate equal to one of our symbol addresses as
      that symbol (`or ecx, 0x800000` as `pc_stencil_vertices[13401].x`), and an array-end bound as a `DAT_`
      name. Read the bytes before chasing these.
    - **A stand-in can carry a counted caller.** A static callee's register parameters set how its caller passes
      them, so removing CalculateRightIntersection's dead store also costs CalculateIntersection (counted). Run
      regress on the whole build before calling a stand-in removal free. (Round 56 replaced that store with a
      parameter reorder, by Chris's decision: see the register-parameter rule below.)
  - **Round 31 (2026-12-16).** Lessons from this round:
    - **A mechanical argument-count scan finds little.** Counting pushes per call is dominated by false positives:
      prologue pushes, pushes before a ternary's jump, an outer call's arguments pushed ahead of an inner call, and
      register-convention helpers. Only sites whose pushes equal their cleanup are reliable, and on those every
      callee agreed. A merged `add esp, N` is not by itself a prototype difference. It also comes from a
      callee-cleaned folded helper (InertiaParallelAxis calling MtxMul3), or from the order the original evaluates
      the arguments in (SetAIMessage's NULL pushed after the nested GetAIMessage call).
    - **A shared inline constructor's store order binds all its callers.** MemoryBuffer's (lev.h) order suits
      xCreaturePerm and xGScene; xCutscene's order costs them 7.7 and 5.6 points.
    - **A bitfield's byte load is not its container type.** Declaring EDUIITEM_TEXTPICK's flags `unsigned char`
      broke eduiAddTextPickEnt (100% to 82%).
    - **Permute at 90-98% rarely helps.** One hit in 34 runs: a swap of two independent statements
      (GenerateDynamicEllipse_).
  - **Round 32 (2026-12-16).** Lessons from this round:
    - **MSVC regroups unparenthesised float product chains.** FPSPlayer::ProcessMove's `prev * Turn *
      TurnSpeedScale * MainTurnSpeed` compiled as `((prev * MainTurnSpeed) * TurnSpeedScale) * Turn`. The
      original multiplies left to right. Writing out the parentheses C already implies, `((prev * Turn) *
      TurnSpeedScale) * MainTurnSpeed`, gives the original's order. A product's rounding depends on its grouping,
      so this is a behaviour difference. fgroup checks only sums: check product order by reading the fld/fmul
      chain.
    - **A tail the PS2 writes in each arm predicts MSVC's register phase.** AIMoveToDestination's PS2 code stores
      `goalr` and returns in an else arm, where ours shared one join store. Writing the store in each arm fixed a
      register rotation in the blocks before it (+2 points). Such a rotation carries forward, so chase the first
      divergence and the later ones often fix themselves.
    - **A local the PS2 reuses as a flag is the original's shape, not a goto.** AIMoveToDestination reuses
      `used_intersection` to skip the left test once the right one wins. Each arm copies into `tgtp` and one
      store ends the function.
    - **Block-scope floats share the slot of a function-level float whose block has closed.** Putting
      ProcessMove's Scale in a `{}` of its own let SumAbs, absMoveSpeed, FabsMoveSpeed and `f` share its slot,
      as the original's one 32-reference slot does (+2 points). tools/slots.py's per-slot reference lists, on
      both sides, show which of our locals the original keeps as one.
    - **A stand-in local can fold into the PS2 local whose slot the original shares.** ProcessMove's SideSum and
      SpeedSqr went into MaxTurn and `f`. Check that every reuse comes after the old value's last read.
    - **Some register assignments sit on a knife edge.** In Help::ProcessHints, writing any of the three
      remaining places the original's way (two `= 0` stores and the PS2's tail) swaps edi and ebp across the
      whole function. Hold the faithful version until the colouring lever is found.
    - **No source lever found for a tail merge's direction.** AISysGetPathPos's fourth inline site merges two
      arms the other way from the original's. 71 permmoves variants and about 400 permute shuffles left it as it
      was.
    - **Run permute in one worker at a time.** A 4.6 GB permute run held MemAvailable at tools/jobslot's 6 GB
      gate and stalled every other worker's builds.
  - **Round 33 (2026-12-16).** Lessons from this round:
    - **Parentheses make a product a unit.** MSVC 7.1 flattens an unparenthesised chain of `*` and `/` and refolds
      it left to right in x87 rank order: a computed value first, then memory operands by rank, whatever the
      source order. Examples: `p * ga * gb * gc` gives `((p * gc) * gb) * ga`, and `a * b / c` gives
      `(b / c) * a`. A parenthesised subexpression keeps its grouping, so `((a * b) * c) * d` gives the original's
      left-to-right product. A named local holding a product is one factor. The same holds in an assignment, a
      call argument, an `(int)` cast and inside a sum. Test functions and output are in build/scratch/prod/.
      Sums with parentheses were not tested.
    - **`tools/fgroup.py --products`** judges every chain of three or more factors, `(int)` casts included. Run
      it on every function you change. An unpaired product is not judged, so read its fld/fmul chain by hand. A
      product fix can swap a function's register assignment (NuWindUpdateArray lost 3 to 4 points per line),
      so check the score after each one.
    - **A small global array the original zeroes with separate stores through a zero register** is a
      constant-trip `for` loop of `= NULL`, which MSVC unrolls; memset gives `rep stosd`
      (LoadingScreenLoop_NewStatus, with the stores also in the PS2's initialiser order).
    - **A PS2 helper that the PC inlines twice is a `static __inline` helper with the PS2's locals.** The call
      with constant arguments folds (RenderLoadingBackground's 0x80808080).
    - **A callee defined earlier in the same file gives MSVC its preserved registers.** ProcessFire keeps Target
      in edx across VuVecMagOut because the original's file defined it first. An `__inline` header definition
      does not work: its COMDAT is emitted after the caller. Where the original's /OPT:ICF folded the copies,
      give each caller's file its own static copy, and keep the marker on the copy in the file whose address
      range holds the exe's one copy. The unmarked copy costs a little score only through reccmp's
      "Name(2)" naming.
    - **A float argument the original passes through a temp slot** (`fstp [esp+N]; mov ecx, [esp+N]; push ecx`,
      where ours does `push ecx; fstp [esp]`) was computed in a statement of its own. A float local holding the
      value reproduces it (AddVariableShotDebrisEffectTimed5, +1.85). The PS2 stdump can't show such a local:
      GCC computes it straight into the argument register.
    - **A PS2 inline's pointer local is real** (ProcessFire's `v0` for the Dot inline). It keeps the pointer in
      a register across a later call.
  - **Round 34 (2026-12-16).** Lessons from this round:
    - **A local the PS2 lists twice is two variables on the PC**, with a slot each (RegisterShootableSingle's
      IRigidSys). One shared local gave the wrong slot and load order.
    - **A pointer the PS2 lists as a local is held in a register on the PC** (RigidSys). Where the PS2 lists
      no local (ICut, Pos), read the field at each use: a stand-in local adds a register copy.
    - **`if (A && !B) call(x); else if (B) call(y);`** gives the original's shared call tail, where selecting
      the pointer and calling once does not.
    - **A search loop that stores NULL after it, with a match jumping over that store,** is a `goto` past an
      explicit `p = NULL`, not a `break` (the original's `xor edi, edi` after the loop).
    - **Field store order follows the PS2 even for adjacent fields** (3.5 points in RegisterShootableSingle);
      where the PC original differs from the PS2 (Min before Max), follow the PC.
    - **The kept-register lever is rare.** A scan of 6456 calls found two real cases besides ProcessFire, and
      both callees are inline functions MSVC emits after their callers. A plain `static` copy of a C function
      with stack arguments becomes a register-argument function; only an `__asm` body (VuVecMagOut) keeps the
      stack convention. Such a scan is mostly noise: a `push ecx` that reserves a float slot, `lea ecx, [ecx]`
      padding, register helpers' results, and thunks inside a neighbour's extent.
    - **Dead initialisers do not create an entry zero register:** MSVC removes them first. The original's
      `xor edi, edi` after the prologue comes from two or more live zero stores at entry (EngageShootable).
    - **A zero-fill loop's last element is sometimes stored separately**, from the loop's own zero register
      (LoadingScreenLoop_NewStatus's [14], MainIntro's [20]). A shorter loop plus an explicit store gets the
      position but not the register.
  - **Round 35 (2026-12-16).** Lessons from this round:
    - **Run fgroup after any change to a local's scope**, not only after editing a sum. Moving MapRoomStuff's Dir
      into its blocks regrouped an unparenthesised dot product, `a*x + b*z + c*y`, to `((y + z) + x)`.
      Parenthesising it back, `(a*x + b*z) + c*y`, restored the original's grouping.
    - **A VuVec local the PS2 lists only gets a frame slot if it is used.** Using ProcessShootable's Delta for the
      wobble offset, with the same values, gave the original's frame (`sub esp, 0x44`).
    - **`flag = (a > b) ? 0 : 1` and `flag = !(a > b)` lay out differently.** The ternary gave ProcessShootable's
      shared test and the jump into the `je` after the IsFinished call. Both have the same NaN arm.
    - **Scope a local to its block when the original shares its slot** with another block's local
      (FPSPlayer::Initialise's Special and Parent, MapRoomStuff's Dir and DownloadInfo).
    - **The game's main thread runs the x87 at single precision.** Its D3D9 device is created without
      D3DCREATE_FPU_PRESERVE. A float kept on the x87 stack on one side and stored and reloaded on the other
      gives the same value there. A product or sum grouped differently still gives a different value.
      D3D does not set the other threads (the background loader in bgproc_pc.c, the sound workers), but the
      code they run has no rounding-point difference from the original (checked after round 60: the hook
      trace's offmain.txt and `fgroup.py --rounding`). (Corrected 2026-12-22, equivalence phase e14: that check
      judged only paired sums and products. IndexLights, on the loader thread, stored a quotient to a float local
      before its int conversion where the original truncates the x87 value, 0x4ec1d2-0x4ec1e7; above single
      precision that can change the cell count. Off the main thread every rounding point matters; the 46 uncounted
      functions seen there are listed in build/scratch/equiv/offmain-uncounted.txt.)
    - **`fgroup.py --products` follows the x87 stack through forward jumps** to code reached only by jumps that
      agree on its depth. A stored and reloaded product is counted again at each reload, so one function can
      show many unpaired copies of one chain; the product is judged once, at its store.
  - **Round 36 (2026-12-16).** Lessons from this round:
    - **A store before an if/else can be written at the head of each arm.** MSVC hoists the common store back,
      after the this-pointer move, where the original has it. The single store before the `if` came before that
      move. It also gave the original's zero register for a later compare (ShaderCompilerBase::CompileEffect,
      exact). This is the per-arm tail lever applied to heads.
    - **Few `other` pairs is not few causes.** Of 43 uncounted functions at 93-99.5% with six or fewer `other`
      pairs (tools/difftriage.py), one turned. The rest are register, slot and scheduling choices and reccmp
      naming artefacts, plus the documented unsolved forms.
    - **Which parameters of a static function get registers** depends on how its body uses them. Neither
      parameter order nor any of the 24 orders of eduiDrawDisabled's shifts reached the original's choice.
    - **Moving a function's exit `return` into its loop loses MSVC's loop rotation** (NuFileExtFind: 38-72%).
  - **Round 37 (2026-12-16).** Lessons from functions at 50-75%:
    - **Stand-in locals move everything at once.** A local the PS2 doesn't list, such as a float copy of a dot
      product the PS2 keeps in a VuVec member, or a local copy of a global, gets a slot or register of its own.
      Replaced with the PS2's form, they gave WeaponJointFunc +14.5 and StrafeAttack +2.25.
    - **MSVC pushes a plain memory argument before one that contains a call.** For
      `f((int)(g() * K), p->field)` it reads p->field first. A named int for the converted value restores the
      original's read order (AISysProcess, 70% -> exact).
    - **Fields read through the loop's pointer, as the PS2 does** (`group->alive`, not
      `aisys->groups[i].alive`), keep the original's separate compare.
    - **`flag = 0; if (c) flag = 1;`** in place of an if/else. The if/else made MSVC hoist a zero into a
      register for every NULL compare and `push 0` (LoadCutScenes +14).
    - **The original can inline a helper at some sites and call it at others.** A file-local `__forceinline`
      copy of the helper's body, used at the inlined sites only, reproduces that (NuMtxCopy in
      NuAnimBuffEvaluate_3, +21).
    - **A struct copy goes through a pointer** (`add edx,0x18`). Member-by-member assignment loads `[eax+0x18]`
      directly, as the original does.
    - **`field--; if (field != 0)`** where the original decrements a field and re-tests it. **A `switch`** where
      it has `sub eax,0; dec eax; dec eax`.
    - **Eleven of the 19 are pure register and slot choice**, which no permute run moved.
  - **Round 38 (2026-12-16).** Stand-in locals, swept by name against the PS2's stdump entries:
    - **Most locals the PS2 doesn't list are real.** In the original they show as:
      - a `lea` before a loop or a call, held in edi or ebx (WeaponManager, BulletComplexMove);
      - separate matrix slots (VFX_UpdateSystems);
      - PC-only code (GUI_DrawTextTicker's colour bytes).
      Removing them costs 1 to 50 points. Only pure aliases and copies came out for free, with the same code.
    - **Names can be swapped between our source and the PS2's.** Match by stdump slot and by which store a
      variable feeds: Find's PickupRadiusIndx was the PS2's BounceValIndx.
    - **`1.0f / x` written at each use beats a hoisted reciprocal local**, because MSVC hoists it itself
      (HitTarget +0.35, Process +0.14).
    - **The x87 operand order of a product with a global float** doesn't follow the source order. Reading the
      other operand through a pointer (`pm1->m[2][0] * Scale`) gives the original's `fld mem; fmul global`
      (DropLegoPickups +4.5).
    - **Write an early return as `N < 2`.** MSVC folds `!(1 < N)` into the guard of a following
      `for (i = 1; i < N; ...)`, but keeps `N < 2` as its own test.
    - **A memset of adjacent zero fields** gives the original's single `lea` and stores (FindShootable +0.95).
  - **Round 39 (2026-12-16).** Functions under 50%: each had one specific cause.
    - **Check that it is the right function first.** At 0x4038b0 our one-parameter handler tail-jumped. The
      original calls and pops, because the real function, `xChAttribEndCharacter(fp, data)`, has an unused second
      parameter. The original's command table, read from the exe, shows which entries point at an address.
    - **A sum through a pointer local** (`v->y += ..`) addresses `[edx+4]`. On the struct field
      (`rtl->dir.y += ..`) it gives the original's `[eax+0x10]`. This looked like register choice
      (rtlApplyModifiers, 40% -> exact).
    - **The CRT `strlen` intrinsic** (`lea r,[eax+1]; loop; sub eax,r`) with its result stored to a slot. A
      hand-written loop lets MSVC drop the store and the slot (cbEffectRename, exact).
    - **A dead x87 accumulator loop the original keeps is a global** that is overwritten afterwards. The PS2's
      `sw $zero` to the global before the loop is the tell (GUI_MoveLvlSel, exact). This resolves the open
      "dead x87 accumulator loop" item.
    - **`v.Set(x, y, z)` gives deferred x87 stores**, because its arguments are all evaluated before the stores
      (Joint::PlaneSpace +25). MSVC then forwards the stored values in registers where the original reloads
      them. At the game's single precision that is the same value, so it is not a reason to hold the change.
    - **A frame gap the original never touches can be a block whose used members are passed by address.**
      MSVC keeps such a block whole, while a dead array is dropped (PCStencilCylinder: a 0x200-byte block of
      NUVEC4s). This supersedes the notes above that called the gap irreproducible.
    - **A `// STRING:` annotation must stay on the line of its literal.** Moved, reccmp loses the function
      from the report.
    - **A stub's body runs in our build.** A stub at a folded address must return what the original's code
      there returns (Action_OverrideAnimation, `return 1`).
  - **Round 40 (2026-12-16).** Functions at 50-65%: six gains, each from one source shape.
    - **Gotos to a shared tail** (FollowAPIObject, 52% -> 98.7%). Written as `if / else if / else` arms that
      each set the same variables, with the tests in the same order, MSVC merges the identical tails as the
      original does.
    - **A chain re-read mid-expression.** The original reloads `apiobj->ai->...` inside one expression, though
      a local holds the same pointer. MSVC does not CSE a chain through a local, so writing the chain there
      reproduces the reload. This is valid only where nothing is stored in between.
    - **A clamp is `pos = sum; if (lo > pos) pos = lo;`** (eduicbProcessGradPick, 56% -> 84%). This gives the
      original's compare of the bound against the stored sum. `pos = lo; if (!(lo > v)) pos = v;` with a
      separate `v` cost 27 points. Both keep the sum when either side is NaN.
    - **A reassigned parameter the original never writes back** (ParseFile, 63% -> 86%). `if (length < 0)
      length = strlen(..)` stores to the parameter's slot. A local (`len = strlen(..)` or `len = length`)
      keeps it in a register, as the original does.
    - **A walking pointer and `VuVec(float *)`** (FindHiddenNode, exact). `node++` beside `i++` gives the
      original's `lea` pointer. The pointer constructor gives its x, z, y load order.
    - **The PS2's "increment on success" shape** (CalcLevelProgress, 62% -> 94%). `Spline + 1` in the test and
      `Spline++` only in the success arm, where we had a `Cur` copy and `++Spline` in the condition.
    - **A plain `while (k > j) {..; k--;}`** for a count-down shift, as the PS2 has it. The `if (k > j) do
      {..} while (k > j)` form differs. permute found this.
    - **Check a "same code, different score" claim from reccmp's own diff.** Take our address from the
      `@@ -0xORIG,N +0xOURS,M @@` header: a map-symbol lookup can find the wrong function.
    - **Declaration order of locals** moved neither slots nor registers in five functions.
  - **Round 41 (2026-12-16).** Functions at 65-72%.
    - **A held behaviour fix can be recovered by a different source form**, not by statement order.
      NewDefaultMove's `r.y; Target2 = r; r.x; r.z` (uninitialised x and z) became
      `Target2 = LocalMoveDir * Speed`. The original's code is the inline operator's temp at esp+0x40 and a
      four-word copy, and the score rose 69.7% -> 72.9% with the bug fixed.
    - **A memset among scalar global stores:** its source position decides where MSVC loads a shared constant
      and which register holds the zero. Try every position: three of nine were exact (NuRndrInitDefaults,
      and NuRndrEndScene with the same inlined body).
    - **An inlined helper's field reads follow the original's load order** (NuGobjDestroy: `geom` before
      `faceon`, exact).
    - **Entry stores show which locals have initialisers.** `mov [esp+x], 0` or `mov reg, 1` at entry is a
      declaration initialiser (PCRndrBloom's surfaces[], source and passes). A local with no entry store loses
      its initialiser, once you have checked it is assigned before every read.
    - **The PS2's int flag in place of a copied zero.** `Override = Body` with `Body = 0` const-folds to
      `xor eax,eax`. The PS2's HitFlash, set to 0 at the top and to 1 in the cases, keeps the original's slot
      (FPSPlayer::Render).
    - **The PS2's loop variables in place of invented induction pairs.** `lp` 0..7 and `lp2` from 0 by
      0x1000, with the offsets in the indices, where ours had Fold/Lat and Ang/Last (RenderEllipse). A
      repeated table operand the original holds in a register is a `float *` local.
    - **Commutative product operand order is not chosen by the source.** In MtxMul3, swapping both operands
      of a product gave a byte-identical build.
  - **Round 42 (2026-12-16).** Held behaviour fixes and functions at 72-80%.
    - **A hand-written scalar sum can hide the original's inline-operator shape.** Look for per-component
      `fstp [t]; mov; mov [slot]` temps and a copy whose w is left unset. Then write the vector expression.
      DynoTri::SqrDistance's held grouping fix went in this way, at +5.
    - **MSVC evaluates the right operand of `X + a*s + b*t` first**, so the right-hand product is scaled
      first. The original's order (ac*w, then ab*v) means the source was `A + ab*v + ac*w`. Scalars are computed
      in source order (v before w).
    - **Equal-ranked struct locals take slots in declaration order.** Declare first the one the original
      keeps lower (`VuVec ac; VuVec ab = ..; ac = ..;`).
    - **Two float temps plus a direct store of the third component** in place of a whole VuVec temp. A full
      struct temp adds 0x10 of frame (BoxGeom::SupportPoint, exact).
    - **A two-case dispatch is a `switch` with `break` into a shared tail.** The tell is `cmp 0; je; cmp 7;
      jne` with the case-0 body placed after the shared test (MenuUpdateCardWarning, 74% -> effective).
    - **Check which words an inline constructor's zero stores hit** against the later field stores
      (LevelEditor::Load: MemPtr and MemEnd, not Allocated and Remaining). An inlined `Initialise` that computes
      through the stored members makes MSVC reload them as the original does.
    - **A local pointer step placed before a store through another pointer** decides whether MSVC forwards the
      stored value or reloads it (NuGHGFixupGobj +7).
    - **Statement order decides whether two locals can share a slot.** Read one before storing the other and
      their lifetimes become disjoint (GUI_DrawGoldModeBar).
    - **reccmp's score does not always rise as the code gets closer** (HingeJoint::ConnectBodies: more
      instructions in place, 15-20 points lower). Judge by the diff's hunks as well as the score.
  - **Round 43 (2026-12-16).** Leads from round 42, and functions at 80-85%.
    - **A stand-in can cost a whole function** even when the residue looks like register choice.
      LoadFixPirakaMaterialScene's `flags` local, not in the PS2's list, cost 18 points. Without it the
      function is exact.
    - **An unthreaded `||` chain.** In the original the failing first test falls into the next one. Re-reading
      `txt[start]` in place of the cached `c` reproduces that, where MSVC otherwise jump-threads past the later
      tests. Which tests to re-read is found by trial (FindNextBreak exact, FindNearestBreak +4.7).
    - **A count the original reuses as the loop counter shares one slot.** `n` counted down with `n + 1 != 0`
      as the test, where a second `lines = n + 1` local costs 4 frame bytes (GUIText::Draw).
    - **A walker that doubles as the result pointer.** `for (end = cur;; end++) { if (!*end) { end = NULL;
      break; } if (match) { *end = 0; break; } }` replaces separate `p` and `end` locals (+8 points).
    - **A block-scoped named float temp** gives the original's single stored CSE (`k = ratio * 16`, read twice),
      and its slot is then free for sharing. Written inline, `ratio*16*x` compiles to `(x*ratio)*16`.
    - **Source order does not steer MSVC's scheduling of independent vector-component stores**
      (HingeJoint::ConnectBodies, all 24 orders of one vector's stores).
    - **An arm that duplicates the shared tail statement is cross-jumped** when written
      `if (!c) { ..; next } else { next }`. The original's order, `if (c == 0) { next } else { ..; next }`,
      keeps the else-arm's own copy (RenderPuzzle).
  - **Round 44 (2026-12-16).** Functions at 85-90%.
    - **A pointer-to-element local can bias the induction pointer.** With `batch = &arr[i]`, MSVC walked a
      pointer to the first field it touched (`[esi-0x78]`-style offsets). Writing `arr[i].field` at each use gave
      the original's base pointer (NuRndrFlushPrims +11, then exact). Try this first when offsets look biased.
    - **Inlined PS2 members.** A PS2 function that calls tiny members the PC has no symbol for (MoveIdle,
      MoveConstract, SetAnim) is often their inline expansion: declare them as members and define them `inline`
      (ProcessAnims exact). A stdump entry listing `this` of another class is an inlined helper of that class:
      write it as a file-local `__forceinline` function, since the same tests written as an `||` in place scored
      13 points lower (ProcessHealthPulse exact).
    - **Stand-in row pointers cost real points.** ProcessCharInst's eight `VuVec *` row locals hid the
      original's per-use `lea` forms (12 points). The two the original keeps in registers must be declared at
      first use: declared at the top, the function fell to 78%.
    - **A PS2 local that is written but never read still steers register allocation.** MSVC drops the dead
      stores, but the extra uses of their source keep it in a register (ProcessMenu: `MenuPad = *Input.Pad` and a
      `memset`, 88% -> 99%). Write such a local as the PS2 does before calling the allocation noise.
    - **VuVec's own operators place loads and stores as the original does:** `operator=` in place of four field
      copies moves a following `y += h` after all four stores (DrawBezierSpline +12); the three-float constructor
      reads its argument once into x87 registers where three field stores re-read memory (GetMinMax +9);
      `v += t * s` reads the product through eax where a named copy plus hand-written adds does not (BohrokLaunch +4).
    - **One return, the PS2's `for`.** NidhikiMoveAnim's `anim = 0xe` hoisted to a register needs a single
      `return anim` with each arm setting it. GUI_GetNumHelpLines's `for (i = 0; i < 7; i++)` with `i + 1` at the
      use and a `break` was exact, where a do-while with an `n = i + 1; i = n` copy pair was not.
    - **A constant equal to one of our addresses** is labelled as that symbol by reccmp, which turns exact into
      effective with no source change (LoadFixPirakaGoldMaterialScene's `0x428000`).
  - **Round 45 (2026-12-16).** Functions at 90-95%.
    - **Locals the PS2 doesn't list cost 5-8 points each** at this level too (`pai` in HideFromPlayer, `style`
      in GUI_DrawHitZone, FindPipWindow's call to a helper the PS2 inlines). Check the locals against the PS2
      first.
    - **A stdump entry listing `this` of another class with the caller's arguments** (`FaceResidentManager *this,
      Buffer, _Parent`) is an inlined member: an inline member makes MSVC evaluate the arguments before the store
      and keeps `this` in a register (DownloadManager::Initialise exact). This is round 44's ProcessAnims lever.
    - **A shared tail call after arms that reassign its argument:** writing `Setup(GetNext())` in each such arm
      moves `mov ecx, esi` ahead of the push as the original has it (ProcessCharacters exact).
    - **An inner `return 0` right before the function's final `return 0`** can go: MSVC then keeps separate
      tails, and jumps land on the last copy as in the original (HideFromPlayer exact).
    - **A loop row in the sibling function's units.** A pixel-space `y` stepped by `dy * 8` became a row counted
      in eighths (`y += dy`, used as `yoff + y * 8`), which gives the original's hoisted `dy << 3` (DrawInfoText
      +9). The positions are the same.
    - **A read's position among other reads decides x87 against integer copies:** `temp = ptr->Float` placed
      before two loads from the same object is copied through integer registers into its slot, as in the original
      (GUI_DrawTempNeedle +6).
    - **The operand order of a standalone float sum** changed the load order in one function (GUI_DrawHitZone) and
      nothing in its neighbour (GUI_DrawTempNeedle). Try it, but don't expect it.
  - **Round 46 (2026-12-16).** Functions at 95-100%, and leads.
    - **A PS2 local listed twice is a second block scope.** A loop counter scoped to the last loop of a big
      function set the original's whole slot layout (FindEdgeCollision, 95% -> exact).
    - **A walking pointer with a saved start, beside an index that moves in step,** may be plain `tex[i]` at each
      use in the original. The giveaway: the original reloads the table base from its slot after the loop
      (NuGHGCreateTextures exact).
    - **Arm order from the PS2's branches.** A nested `if (!A) { if (!B) .. else .. } else if (A == B) ..` became
      the PS2's flat chain (both null, equal, A null, B null, merge), with the same calls in every case
      (AddAgent exact). Read the PS2's `beq`/`bnez` targets for the order.
    - **A vector expression's temp can share the slot of a later plain local.** The PS2's `s` (built from the
      expression) and `D` (written by a call) explain the original's `fstp` into D's slot and a copy into `s`
      (BoxGeom::SqrDistance 88% -> 99%).
    - **A PS2 local named like a return value can be the inline allocation's block.** Its `= 0` position decides
      where `xor ecx, ecx` lands. Declared at the top, it holds a callee-saved register for the whole function
      (40%). A computed `Depth = RadSum - fMag` before an in-place negation keeps RadSum on the x87 stack
      (GetManifoldSphereEllipse +3).
    - **Reference locals to `processor->` fields declared inside the `if`,** after the early tests, move the
      original's `processor` load after the init test (Action_FollowSpline +1.6). `x -= a + b` schedules
      differently from `x = x - (a + b)` (+0.4).
    - **`A[j] = f(); cr = A[j];`** gives the store-then-copy order that `cr = f(); A[j] = cr;` does not
      (CutSceneController::Process +1.3).
    - **A wrong-element store into a small local vector** shows up as an `fstp` to a different slot in an
      otherwise matching diff. Check the slot against the `lea` that passes the vector on (PCRndrDrawItemInstanced:
      `v[3]`, not `v[0]`).
    - **Dead ends:** the inline Memory::Alloc's two-register form (about fifteen source forms); `<xmmintrin.h>`
      for VuVecMagOut (it builds in MSVC 7.1, but `_mm_cvtss_f32` is missing, and it doesn't reproduce the
      original).
  - **Round 47 (2026-12-16).** Functions with PS2 signs (a local listed twice, a `this` of another class).
    - **A repeated PS2 local is not always a lever.** Most repeats come from helpers the PS2 inlines and the PC
      calls, or from inline vector operators. Check whether the PC calls the helper before acting on the sign.
    - **Consecutive field stores in the PS2's order.** GCC keeps source order, so the PS2 shows the source order
      of a group of stores into one struct. MSVC reorders them, but its result depends on the source order. The
      PS2's (field) order made UpdateMenu exact where the original's x86 order had been a dead end.
    - **A call per arm can beat a selector variable.** `if (a) f(x); else if (b) f(y); else f(z);` let MSVC merge
      the tails into the original's shared call where `p = ..; f(p);` did not (RenderCharInst +7). This is the
      opposite of round 29's note: try both.
    - **`goto done` to one final return.** Several early `return V;` let MSVC fold the final return. When the
      original's exits all reach one reload of the slot, jump to a label before the one return
      (GenericDamage +5).
    - **A clamp through the PS2's `float result`** (`result = 1.0f > x ? 1.0f : x; x = result;`) reproduces the
      original's self copy in the keep arm. `r = lo > r ? lo : r` stored back gives a single shared store
      (edrtlProcFog +2.6).
    - **Operand order between a product and another product or sum does move code** (DebrisDrawCalculateClipBoxes
      +3.5, from the PS2's order); between two plain loads it does nothing.
    - **Flatten an `if` whose `else if` re-tests the complement of its first condition:**
      `if (a && b == 1 && w && !w->active) ..; else if (b != 1) ..` gives the original's jump from the failed
      test to the re-test (ButtonWall::Process +1.2).
    - **reccmp `--verbose ADDR` can print a neighbour's diff** (it did for 0x483570). Check the function name in
      the output.
  - **Round 48 (2026-12-16).** Larger functions at 90-100%.
    - **A local that caches a global's pointer** (`Avail = Game.LevelsAvailable`, not in the PS2's list) can take
      the registers the original uses for hoisted constants. Reading the global at each use, as the original
      does after each call, restored the whole allocation (FPSPlayer::Process exact, together with a behaviour
      fix). The same removal lowered other functions (HitTargetElectric's `mp` and `d`, ProcessAbilityTrigger's
      `Dir`): test each one.
    - **A PS2 temp in place of an overwritten local:** `delta = maxv - minv` after the early exit, in place of
      reusing `minv` for the difference, gives the original's copy into a second slot (RGBtoHSV exact).
    - **A fallback written as a ternary:** `Size = x->Size > 0 ? x->Size : T->Size` in place of an assignment
      followed by `if (Size <= 0) Size = T->Size;` changed which registers hold which locals
      (SerialiseObject exact).
    - **A compare inside a ternary condition** (`if (c ? a > 5 : a > 3)`) can be materialised with `setg`. Nested
      ifs jump to the shared store as the original does (eduicbProcessTextPick +1.9).
    - **A for-scoped `i` in each loop** (the PS2 lists `i` twice) moved an EH `new` temp's slot
      (LoadFromDynoBlock2, 94% -> effective). This is round 46's lever.
    - **Re-reading a member** in place of the local copied from it by the previous statement gave the original's
      load order (ChooseOpponent +1.6).
    - **MSVC canonicalises a shift's spelling:** `(y+w)<<3`, `(y+w)*8` and `(y<<3)+(w<<3)` all compile alike.
  - **Round 49 (2026-12-16).** Functions at 80-90%, and larger gameapi functions.
    - **Hand-permuted field copies that imitate the scheduler can be an inlined copy** written in plain field
      order (VFX_SaveData exact, with a `__forceinline` helper standing for the PS2's inlined `VuMtx`
      assignment). Try the helper before keeping a permuted order.
    - **A struct copy followed by overrides holding the values it already has:** drop the overrides
      (GUIMaker::GUIMaker +3.4).
    - **Partial sums stored first:** `x = a + b; x = c*d + x` gave the original's spilled temp, where
      `c*d + (a + b)` kept it on the x87 stack (MenuDrawControlText exact).
    - **A pointer advanced once** (`c += 11`) and passed to both calls, in place of `c + 11` at each call, and
      one `if (n > 0 && t != 0)` sharing the zero store (Action_Wait exact).
    - **`VuVec v = f();` at the declaration** lets the call write `v` as its return slot with no copy. That alone
      shifted the frame; moving a sibling local into the block where the PS2 lists it restored it
      (RoodakaMove +8.6).
    - **An inlined allocator** that keeps the raw allocation in its own pointer (`mem`) and assigns it to the
      result afterwards gives the original's holder register (LaunchDynLegoBlock +3.9).
    - **A row pointer kept across NuVecNorm** for the following `w = 1.0f` store (the PS2's `v0`, `v1`)
      (WeaponJointFunc).
    - **Test `g - 1` before decrementing a global** (`if (0 > g - 1) g = 0; else if (--g != 0 ...)`) gives the
      original's register decrement, with the store only in the non-negative arm (eduicbProcessSlider +1.7).
    - **An arm can need its own copy of the shared tail** where the original lays it out after that arm, and
      the PS2 tests in each arm (WithinConnection +3). A copy in every arm, or a goto, cost 8-11 points.
    - **`(float)(a - b)` in a compare doesn't round through memory in our compiler.** The original's
      `fstp; fld` pair means a float local, but the rounding changes no value in single precision.
    - **A closer structure can score far lower:** ProcessContextMovement's arms in the original's order, with
      only register choice left, scored 57% against 81%.
    - **A PS2 `MemSize`-style local isn't always kept by the original:** hoisting the repeated product dropped
      PickupManager::Find from 81% to 60%, because the original recomputes it.
  - **Round 50 (2026-12-16).** Functions at 70-90%.
    - **A loop the PS2 enters through a fresh test after an `if`** (`move s0,s5; beqz s0`) follows that `if`
      rather than sitting inside it. Inside, MSVC drops the original's re-test (ResetPuzzle +17.5).
    - **`if (n != 0) { p = ...; do {...} while (i < n); }` can be a `for (i = 0, p = ...; i < n; ...)`** that
      runs the initialiser before the test (ResetPuzzle). Check what the initialiser reads: the `for` form
      reads it even when the loop doesn't run.
    - **A walker stepped at the top of the body** is `p = base + 1` with the step at the bottom in the original
      (FindContextMovement +2.9).
    - **A pointer local declared after a whole-matrix copy** stays in a register across calls. Declared before
      it, MSVC rematerialises the address (FPSPlayer::Terrain +9.5).
    - **`if (x) {A; common} else {common}`** is `if (!x) A; common` in the original (Terrain +7).
    - **A run of zero stores through one pointer with its own zero register is a `memset`**
      (ResetDynamicCreature +6.4).
    - **`VuVec X = v;` at the declaration** keeps a full four-word copy the original makes, where `X = v;`
      after an earlier declaration let MSVC drop it (ResetDynamicCreature +7.4).
    - **A static the original reloads after each call in a loop:** index by the static, not a local copy of
      it (GUI_GetLevelInfo +15).
    - **An inline `operator+` with a block-local constant vector** (`Nrm + Up`) gives the original's
      temporaries and frame, where `VuVec(x, y + 1, z)` was elided (UpdateAiJump +7).
    - **A flag store placed as in the sibling arm** (`Hit |= 4` before the optional copy)
      (CollideTerrSegmentCache +7.5).
    - **A clamp copy `t = x; if (x > hi) t = hi;`** is `t = x > hi ? hi : x` in the original
      (SolveConstraints).
    - **Locals the PS2 doesn't list can be real temps in the original.** Test removing them; don't assume.
    - **An immediate equal to a function's address is printed as that function's name**, and the mismatch goes
      when code moves (LoadFixPirakaGoldMaterialScene effective -> exact with no change of its own).
  - **Round 51 (2026-12-16).** Functions at 50-80%.
    - **A parameter-name pointer advanced in place at its call argument** (`f(pC += 1 + NuStrLen("x"))` in place
      of `f(pC + 1 + NuStrLen("x"))`) keeps the pointer in a register with the offset folded in, as the
      original does (Action_SetHealth +33, FaceDirection +18, StrafeAttack +6). Valid only where the pointer is
      assigned afresh before its next read. Sixteen more such sites remain in gameaiscript.cpp.
    - **Statement order alone took AIPathNodeDistanceToPathNode from 64% to 97%:** initialisers in the
      original's order, an index store before its value store, a pointer set before a test that doesn't read
      it, and the tail as `if (p != NULL) *p = x; return x;`.
    - **A pointer stand-in for a field** (`v = &s->field; v->x = ...`) shifts register roles. Write the field
      path (Action_GoToOrigin +25.6).
    - **A chained int-cast copy** (`*(int*)&a = *(int*)&b = *(int*)&x`) can stand for separate float stores
      that re-read the source (GenWeapon::Render +18).
    - **A struct local copied only to be read** (`Pt = Point`) costs score: read through the original, and
      give an output parameter its own vector where the original has a separate slot (ContactJoint +7).
    - **A vector passed to a callee:** check whether the original passes a separate temp or advances an
      existing vector in place. The two can differ in `w` (MeshGeom::Render, a behaviour fix).
    - **An unsigned byte flag tested `> 0`** compiles to `test; jbe`, and `!= 0` to `test; je`. The jump shows
      which the original wrote.
  - **Round 52 (2026-12-16).** Functions below 50%.
    - **A guard chain around an `if (init)` block** (`if (a && b && (cr = X) != NULL) { if (init) ... }`) can be
      an early return on the negated chain followed by `if (init)`. The two forms give different spills: the
      early return puts `cr` in the dead parameter slot, as the original does (Action_SetVezon, to exact).
    - **A local's first store can sit before a branch that guards its only reads.** A `mov reg,imm` before the
      `je` is the sign (SetVezon's `is_vezon = 1`).
    - **A PS2 `this` of another class inside a function** (an inlined Island method in DynoScene::RemoveAgents)
      calls for a `static __forceinline` helper taking that class's pointer. A member function made the inner
      LinkedList::Remove an out-of-line call (RemoveAgents, to exact).
    - **A PS2 pointer local used for stores only.** The tests keep indexing the array, which gives the
      original's byte flag test (clipRoomAgainstFrustrum_nodisplaylist +40).
    - **Where the original expands a member at one call site only, use a file-local inline copy.** Inlining
      the member itself also inlines it into its other callers (UpdatePermCreatures +59; WeaponResidentManager::
      LoadAll would have dropped 18).
    - **A PS2 vertex array plus an inlined helper's locals** (`NUVTX_TC1 p[3]` and RndrDebugLine's p1/p2/vmtx)
      reproduce a debug-draw function exactly (edrtlDrawCursor).
    - **The original can store a zero that memset already wrote** (CanReachPlayer's `nextcheck` word store
      after `path`, +35 with a stand-in dropped).
    - **No source form found for two MSVC folds:** a digit test the original makes with `shr; test` (ours folds
      it to a mask) and a bitfield `>= n` materialised with `setge; test`.
  - **Round 53 (2026-12-16).** A stand-in audit (locals the PS2 stdump does not list).
    - **Pointer locals walking a vector or matrix** (`float *lo = &Min.x; lo[i]`) are stand-ins where the PS2
      lists none: index the object itself (RayCastAABB to exact; IntersectBoxBox +3). A temporary spilled
      into a dead parameter slot points at them.
    - **MSVC reverses a chain of float additions:** `a + b + c` can be emitted as `(c + b) + a`. Check the
      emitted loads against the original's, not the source (DynoTri::SqrDistance, a rounding fix; fgroup left
      that sum unparsed).
    - **`VuVec x; ... x = f();` builds a temporary and copies it;** `VuVec x = f();` does not (SqrDistance +3).
    - **A field read once into a local before a loop** can match an original that holds it in a register
      (ConvexMesh::Initialise, to effective).
    - **A function-local static the original addresses directly** needs its `// GLOBAL:` annotation
      (PlaySfxByIdEx +1.5 of its +16).
    - **A float clamp held in a CSE temp:** write each arm's clamp as a ternary and give each arm its own tail
      (eduicbProcessGradPick +12).
    - **A local the PS2 doesn't list is often real.** ChooseOpponent's copy of a 64-bit member (-21 if
      removed), FPSPlayer::Initialise's `Health` (the original compares it with itself in memory),
      NuRndrBurstObjAdd's three pointers.
    - **reccmp's effective match can come with a much lower raw score** (AIPathNodeUpdatePos 95% -> 73%,
      effective): tools/progress.py counts it, and tools/regress.py flags the drop.
  - **Round 54 (2026-12-16).** Round 53's levers searched for.
    - **A store followed by a read-back** (`T[i] = f(); *dst = T[i];`) can be what the original does where ours
      holds the value in a local (GUI_GetFlagIcon, to exact).
    - **A "global" read by one `fcomp` may be a constant-pool entry.** Check its section: in .rdata it is a
      literal (FPSPlayer::Terrain, `0.99f` at 0x5c878c, now counted).
    - **A comma-expression clamp** (`x < (b = lo) || (b = hi, x > b)`) costs about 12 points against
      `if (x < lo) x = lo; else if (x > hi) x = hi;` (NewMenu).
    - **Test the global before setting the local:** `if (G->f) { p = G; ...` where the original tests [G]
      directly and loads its address after the jump (AiLocatorGroupSys::Reset +3).
    - **Pointer stand-ins and late declarations are usually score-neutral** a second time round. They paid only
      where they changed the order of a store.
    - **A dead 16-byte VuVec temporary** (only its w or z stored; frame 0x10-0x20 larger) appears in four
      originals (DayNightStuff::CheckSplines and ::Process, AmbSfxMgr::CheckSplines, ManageAICreatures).
      Reproduced in round 55 (below).
  - **Round 55 (2026-12-16).** Float trees that differ between the sides, and 16-byte frame differences.
    - **The dead 16-byte VuVec temporary is a four-float constructor's temporary, copied:**
      `Vec = VuVec(P.x, P.y, P.z, P.w);`. MSVC forwards x, y and z through the x87 and keeps only the
      int-copied w store (DayNightStuff::CheckSplines, to exact; Process +3, AmbSfxMgr::CheckSplines +0.8).
      `VuVec(float *)` gives a z-only temporary. By-value helpers returning a VuVec keep the whole temporary and
      score far lower.
    - **A matrix block the original only partly uses:** where the original stores some elements of a local
      matrix (`FabsTransform`) in separate 4-byte slots outside the block, those elements are float locals.
      These are the elements read once, by a single sum. The rest stay in the matrix (MeshGeom::GetMinMax
      54% -> 92.5%, NuDisplayListUpdateSpecial 81% -> 94.6%, both now counted). The PS2 writes the whole
      matrix: this is a PC-only form, shown by the slots.
    - **Block-scoped arrays share slots with outer ones in our build;** the original keeps them distinct. Make
      them function-scope (PCRndrBloom 79% -> 93%, frame 0x14c -> 0x15c).
    - **A local that mirrors an output-struct field** (`sampleL` for `i.SSampleL`, copied in after a loop) lets
      MSVC drop the struct's early stores. Using the field as the loop variable keeps them (NuSoundPlayStereoV,
      to exact; the round 30 "store our MSVC drops as dead" entry is solved).
    - **A dead entry store can be a PS2 initialiser** that the stdump does not show. Read the PS2 prologue for
      `mtc1 $zero` / `mov.s` into locals our source leaves uninitialised (PlaySfxByIdEx, to exact).
    - **A register reused as a call argument and then as a base** (`lea edx,[base]; push edx; call; fmul
      [edx+4]`) is a pointer local (FPSPlayer::ProcessContextMovement, to effective).
    - **A stand-in VuVec that holds three sums before `Normal = -W`** forced a new spill slot (+0x10 of frame).
      An inline negate taking the three sums spills into the original's slot (GetManifoldTriangleBox +1.2).
    - **A float return value has a grouping too.** fgroup now judges the value left in st0 at `ret`
      (ClosestPointOnTriangle: summed x-first where the original sums z-first; a behaviour fix).
    - **`a > b` and `b < a` are the same test, but the left operand decides `fcom [mem]` against
      `fld; fcomp st(1)`.** Matching the original's form can still cost score through frame offsets elsewhere.
    - **Declaration order of locals moved nothing** in GetManifoldTriangleBox (9 of 720 orders) or NuRndrSphere
      (13 of 24).
    - **A value-neutral copy can be the original's:** `Origin = Local` right after `VuVec Local = Origin` (the
      original copies the result to Local and back, MeshGeom::RayCast +0.7), and `x = 0.0f` again where x already
      holds 0.0, as the original loads 0.0 afresh (GUI_DrawGoldModeBar +1).
  - **Round 56 (2026-12-17).** Round 55's levers searched for, and frame differences.
    - **A field loaded into a register before a row's stores and stored back unchanged** is an inlined helper
      taking the row by value: `static __forceinline void SetRow(float *r, float x, float y, float z, float w)`,
      called with the row's own w. It reproduces the self-copy MSVC drops when written as `x = x`, and in
      VuMtxSetRotY a 4-byte argument slot. Rows with no w store stay plain stores (VuMtxSetRotY(1),
      VuMtxSetRotateX, VuMtxSetRotateY2, all to exact). Keep such a helper above the marker's doc comment.
    - **An original frame 0x20 bigger, with two x87 spill slots, can be two inlined helper temporaries.**
      DrawSpline builds C and D through an inlined copy of VuVecAddScale's body, whose `VuVec R` holds the
      products (59% -> 68%). The component-wise form did not reproduce them. The build is /Ob1, so only
      functions marked inline are inlined.
    - **A by-value return written straight into a local:** where the original passes the local's own address as
      the return slot (`lea eax,[esp+N]; push eax; call`), declare it at the call (`VuVec pos = f();`), and
      for a later call use `pos.VuVec::VuVec(f())` rather than `pos = f()`, which copies through a temporary
      (Action_StrafeAttack 71% -> 88%). Check the call site first: GetPosition returns a pointer, and an
      operator- result's temporary is real.
    - **A search loop that ends `t = -1; break;`, tested with `if (t >= 0)`** reproduces the original's dead
      `test; jl` and its threaded match jump. Here it also changed the register allocation and gave the original's
      extra 0x10 of frame (ProcessCreatureSFX 57% -> 96.5%). A frame difference can come from control flow,
      not a missing local.
    - **An inline accessor with an int parameter** (`CData.GetCData(int id)`, NULL for a negative id) gives the
      original's `movsx; test; jl` where a hand-written `id >= 0 && table[id]` does not.
    - **Locals the PS2 keeps separate can share one PC slot:** merge them or give them block scope
      (TerrainCharacter::ProcessBegin: Start into Delta; AnyHit, ToFi and Down in their blocks; 67% -> 90%,
      frame exact). Several were needed together: one scope change moves the frame by a whole slot.
    - **A local dead after a loop can be the later temporary** (NuWindUpdateArray's closestdist2 after the
      nearest-player search, +1.7). The slot roles show it; check that it is reset before every search.
    - **Loop counters:** `while (--n != 0)`, with the pointer advances before it, gives the original's `dec;
      jne` with no test. A separate tail counter gives a register live across the whole function
      (NuVecMtxTransformArrayPC 65% -> 71%).
    - **The xor of two side tests** (`(a < E) ^ (b < E)`) gives the original's `xor; je` in place of `cmp`
      (ClipQuadToBoxFace +0.5).
    - **A pointer to a member held through a block** (`VuVec *Ha = &HingeAxisA;`, the original's `lea ebx`)
      helped for one body of HingeJoint::AddConstraints and lowered the score for the other: try each site.
    - **Making a frame exact can still lower the score** when the slot order shifts (ProcessBullets'
      drawpos and its Temp copies). Compare slot tables, not only frame sizes.
    - **Didn't pay:** function-scope arrays where the slots already match (seven functions), and the four-float
      constructor where the original shows no dead temporary (lower in both tries).
  - **Round 57 (2026-12-17).** First passes over functions with no recorded pass.
    - **Two named locals can take the opposite slots whatever their declaration order;** an array of them
      (`VuVec E[2]`) gives the original's order (MeshGeom::SphereCast, to exact; 23 orders tried first).
    - **One pointer local reassigned** (`VuVec *V = &a; ...; V = &b;`) gives the original's single register
      where one `lea ebx` serves two members in turn (MeshGeom::EllipseCast and ConvexMesh::EllipseCast, to
      exact).
    - **Two early returns that each store** can be one tail: set a local in both arms and store once
      (`v = value ? copy : NULL; def->value = v; def->show = show;`). It kept the first arm's value in eax
      and saved ebp only on the other path (ShaderCompilerDictionary::AddDefinition 72% -> exact).
    - **A pointer chain read twice where ours held a local** (`spec->special->instance`), and a flags word
      read once into a local and written back in each arm (`f = x->flags; x->flags = c ? f | m : f & ~m`)
      (NuSpecialSetVisibility, to exact). permute.py's arm-swap lead pointed at the flags word.
    - **A store written in both arms** of an if/else can give the original's registers even though MSVC
      merges the two into the single store the original has. ProcessCheckpoints went 86.5% -> 98.4% with
      `CurrentCheckpointAreaId = -1` in each arm; the original has one store after the test (0x4722b0). This is
      a steering form, not the original's source shape: say so in the commit.
    - **A loop the PS2 writes as a loop** (three iterations) unrolls into the original's straight code where
      the hand-unrolled form does not (GenerateDynamicEllipse 97.9% -> 99.3%).
    - **The order of a run of independent stores** moves the score a lot (FindContextMovement: 66% to 91%
      over 24 orders). Where the original's order shows in its code, use it.
    - **reccmp sizes the original's range from ours.** If ours is a few bytes shorter, the original's last
      instruction (a `ret 4`) falls outside the range and shows as an extra line on our side. This goes away
      once the bodies match; it is not a separate difference.
    - **A data symbol named differently in an `lea`** (`sfx_name[1019][0]` against `[1019][8]`) can be the same
      address expression (`sfx_filename - 0x40`) with a different gap between two arrays: check the instruction
      before it before calling it a behaviour difference (fnAudioSample).
  - **Round 58 (2026-12-17).** First passes over functions named at most twice in commit messages.
    - **Several registers holding the same value** (-Radius in ecx, esi and edi) can be an inlined constructor
      or helper called per element: its parameters are separate values. `Points[i] = VuVec(x, y, z, 0.0f)` made
      EdDrawCube exact. The PS2's stdump shows it: the callee's locals (fx, fy, fz, V128 temporaries) repeat per
      call. Don't add same-valued locals instead. The 3-argument VuVec constructor and `Set` write w = 1.0f:
      use the 4-argument form where w stays 0.0f.
    - **A value converted once into a float local can be converted at each use instead:** `(float)w` after an
      in-place `w <<= 4` gives the original's `shl [esp+N],4; fild [esp+N]`, and `x << 4` at each use its copy
      of x (eduiRenderGradBar 69.9% -> 85.4%, and its caller eduicbRenderGreyPick to effective).
    - **A local declared with its initialiser inside its block** (`LONG volume = 0;`) stores the zero where
      the original does, after an earlier push, where a function-scope local assigned in the block stores it
      first (UpdateVoices +1.6).
    - **A register parameter set by the callee's weighted uses** does not follow statement order, store order
      or signature order (eduiRenderGradBar: all six orders of x, c0 and c1 tried, with the callers changed to
      match).
    - **A bitfield test:** `if (bf)` gives `test byte [m], k`; `0 != bf` loads the whole dword (UpdateAttack).
      Here the shorter code shifted alignment and lowered the score until the register order is fixed.
    - **Didn't pay:** the PS2's duplicated tail arm (FindNearbyObject: the prologue's zero register changed),
      `for (; *p; p++)` for a loop-head reload (CRC_ProcessStringIgnoreCase), an `if (p) do {} while (p)` wrap
      where the original's null test already goes to the epilogue (rtlApplySetScaleLoop), and per-arm
      temporaries for a sum stored once after the arms (GUIWindow::Animate, 50.7%).
  - **Round 59 (2026-12-17).** First passes over low-score functions (30-70%).
    - **A row-by-row fill can carry state between rows.** In eduiRenderGradBox the original copies each row's
      bottom colours to the next row's top; ours never did. Read every store in the loop body before calling
      a low score scheduling.
    - **Packed colour channels follow the order the original reads its outputs.** Check which out-parameter
      the original loads first after the call (eduicbRenderColourPick: HSVtoRGB's esi output, our `bl`).
    - **An operator result passed straight to a call** (`f(VuVec(0, 0, 0), -v, t)`), in place of the negated
      vector written back into a local, made GjkConvex::TimeOfImpact exact.
    - **A member the original expands at some call sites and calls at others:** take `__inline` off the member
      (check that it stays exact) and give the expanding sites a commented `static __forceinline` copy. Writing
      the expanded call once per arm keeps MSVC's cross-jump; a shared `goto` label loses it (ParseExpression
      56% -> 69%). Splitting an `||` into two arms with the same body matched the original's two jump targets.
    - **Loops over different arrays get a walker pointer each** where the original keeps one per loop
      (NuGHGCreateBuffers 62% -> 93%).
    - **A destructor's EH state changes show its subobjects:** state 1 at entry and 0 before a base destructor
      means the base is a real subobject. An explicit `~Base()` call on a padded layout keeps state 0
      (FPSPlayer::~FPSPlayer).
    - **permute.py scores a reduced translation unit,** which can disagree with the full build (CheckFeetInWater:
      54.9% there, 48.5% built). Check a permute gain with a full build before applying it.
    - **Didn't pay:** non-folding zero forms (`x ^ x`, `x - x`, `x * 0`, a later reassignment) for a zero
      register the original keeps; every phrasing of `(b & 4) >> 2` gives `shr 2; and 1` where the original has
      `and 4; shr 2`; a bool local or bool-returning helper for a materialised `setge bl; test bl, bl`; the
      PS2's one-loop form where the PC original is unrolled (NuMtlInit).
  - **The wrap-up's later lists (2026-12-21).** Sonnet lists S08-S16, F05a/b and Fable F01: 2 more counted, 7 behaviour
    fixes (rounding points and fidelity), every other function read and the same.
    - **Stepwise vector chains:** where the PS2 lists V0..V3/Temp vectors and a float scale, the original stores each
      vector operation's result; one expression per component kept in x87 rounds differently (VuVecSplinePoint 52 -> 94,
      DrawSpline 68 -> 89 and a rounding fix, PCStencilEllipsoid's corners).
    - **`fst; fcompp` compares an unrounded value, `fstp [m]; fcomp [m]` a rounded one:** statement order and the PS2's
      function-level locals decide which, and it is a behaviour point (FindBestTarget's width test). A vector scaled
      in place through a memory vector gives x/y stores and reloads with z left on the x87 stack (Move's pushes).
    - **A walked pointer:** an `add [slot], SIZE` between consecutive calls is a pointer local stepped with `p++`
      (NuPartDrawBatch 57 -> 86); a reject arm with its own `add p, SIZE; jmp step` is `if (c) { p++; continue; }`.
    - **Switch arms are emitted in source order:** compare the arm order with the jump table first
      (PCShaderSetMaterialParameters 71 -> 99.5). A `mov ecx, eax; push ecx` after a helper that returns its out
      parameter means the source ignored the return value and passed the array.
    - **The register an intermediate lives in names a local:** `*it` held in ebp and returned as entry+4 (LoadInclude
      76 -> 96); a member read once into a callee-saved register (CUT_FindCharacters).
    - **A vector reused for two PS2 names changes x87 operand order** (GUI_DrawRadar's ZLook); the operand first used
      later is the one loaded.
    - **A PS2 inline whose locals the caller lists is expanded in place** with those locals (GenSplineSort 44 -> 75), or
      written as a file-local `__forceinline` helper (SplineEditor::Process 50 -> 65).
    - **MSVC unrolls a constant-count loop itself** (a 21-window scan by three, a 4-sound count with the first test
      folded to `mov ecx, 1`): a hand-unrolled source is not needed; but an unrolled `i < 4` loop drops overwritten
      constant-address stores that the original keeps (NuShaderObjectKeyGenerate3).
    - **Constant folding of a stored zero drops real adds** where the original keeps the zero in a copied temporary
      (RenderCapsule: a by-value inline setting x, y, z only restores them).
  - **Round 84 (2026-12-26).** Two Fable workers on 24 functions that counted as effective in round 82 and stopped
    when the counting check was made sound (2026-12-23; relocsafe's reason for each was the starting point): 13
    count again (11 exact, 2 effective and proven), exact 6282 -> 6293. One behaviour fix (VuVecSplinePoint
    multiplies V2 by TLocal * TLocal from its float slot, 0x4a3935-0x4a3939). Chris accepted one new form: a dead
    initialiser whose only effect is a commutative operand order the original shows (NuHeapFree's `prev = NULL`).
    Three check extensions they found (callee-saved registers at a direct call, a load hoisted over a branch,
    relocsafe's call-graph decoding) went to a separate unit, with an audit before anything counts.
    - **Commutative operand order follows first definition:** for an int add, `lea` or x87 add, MSVC puts the
      variable first defined later in the function first, whatever the operand order or declaration order in the
      source (edrtlDrawFogInfo, NuHeapFree, GUIText::Draw, NuLstCreateBuff). This explains round 70's "operand order
      is canonicalised": the lever is the PS2's initialisation order (y = 0x200 before NuQFntHeight).
    - **A float variable used earlier in the function is the memory operand of a product; a fresh one (an inline's
      parameter, a new local) is loaded first and forwarded.** `fstp [s]; fmul [s]` then `fld v.y; fmul [s]` is a
      function-level scale variable with an earlier use; `fst [s]; fmulp st(1)` then `fld [s]; fmul v.y` is the
      inline's parameter. It is also a rounding point (VuVecSplinePoint).
    - **A tail whose registers break its arm's pattern but equal the other arm's copy** is one statement after the
      if/else, copied before each ret (BinkTexturesSetStates). **The inverse:** where the PS2 repeats a tail per
      branch, write it per branch; MSVC merges the copies and the arms allocate as the original
      (eduicbProcessSlider). A common statement after an if/else whose arms return early, written in each arm,
      moves a callee-saved register (GUI_ChangeControlDevice).
    - **`xor; cmp; sete; movsx; mov [m], cx; push` on a toggle** is the PS2's if/else storing 1 or 0 with a read
      back, not a `== 0` expression (GUI_ToggleWidescreen, GUI_ToggleInvert). **`push Flags` after the compare,
      the looked-up value in the parameter's register:** the parameter reassigned (`Anim = table[Anim]`,
      SetBodyAnim). **A scratch swap in a void function's last statements** came from the loop form before them:
      `while (a && b)`, not `if (a) do { if (!b) break; } while (a)` (MemWatchStop).
    - **MSVC 7.1 inlines an `inline` member defined after its caller in the same file** (without the keyword,
      nothing under /Ob1); but an `inline` member called from other files breaks the port builds' link (clang
      emits no out-of-line copy), so it is not a lever for those.
    - **Not steered:** which callee-saved register holds which local across calls (ResetToCheckpoint,
      Action_VisorakAttackShort: 36 bodies and permute.py); NuSoundPlay3dPri's index register for valid_byte (the
      same sign in NuSoundPlayPri and NuSoundPlay3dLoopSfx, one lever for three); ClipQuadToBoxFace's store of the
      bumped count before the pointer load; NuHGobjEval's product started before the T copy.
  - **Round 83 and the wrap-up's first lists (2026-12-21).** Two Fable workers on the last 23 untouched functions at
    80%+ under 1.2 KB (15 counted: 10 exact, 5 effective); then the wrap-up (every uncounted function gets one more
    pass, each with a behaviour verdict first): 9 Sonnet lists so far (6 more counted, 2 behaviour fixes, 52 other
    functions read against the original and found the same).
    - **A VuVec copy's form decides registers function-wide:** the member-wise `operator=` and the aggregate
      `*(_VUVEC *)&a = *(_VUVEC *)&b` make different temporaries; the wrong one renamed two loop registers in
      LevelManager::GetPointOfInterest (75% against 98%; exact with the aggregate). NewDefaultMove gained 5 points
      the same way. When the original moves four dwords through one pointer and one scratch register, try the
      aggregate copy before any statement-order work. A vector copied to a temporary, changed in one field and
      written back field by field gives the original's register copies around the changed field.
    - **A matrix row read as `(*Mtx)[3][k]` folds into `[eax+0x34]`;** a `const VuVec &` parameter of an inline (or a
      reference or pointer local) gives the original's `lea reg, [eax+0x30]` and `[reg+4]`.
    - **Jump threading:** a flag set in an if/else and tested once after; an arm that returns directly on a second
      condition is laid out after the `ret` (GUI_WaitForKeyPress).
    - **Only a class-member inline recomputes `&local` after its call** (`lea` after the call, DynDebris::Render's
      VuMtx::NonAlignedCopy); a non-static free inline goes cdecl.
    - **Store order inside an inline chooses its constants' registers in every caller** that inlines it
      (DownloadManager::BGPostRequest and UpdatePermCreatures).
    - **A member read once and used across calls is a local** (CUT_FindCharacters: `cutchar->name` held in edi; no
      zero register hoisted); an address taken before the first store through it changes the store order.
    - **A min's operand order:** `cmp; jge` to the second arm means `PCMIN(first, second)` with the first compared
      (SoundQueue::FillBuffer).
    - **Use weights:** a throwaway use of a variable in a `permute.py --try` body quickly shows whether a register swap
      is a weight tie. xCutscene's tie was broken by the charinfo store written in both arms, which MSVC merges into
      the original's one store (round 81's tail-merge rule; applied as revertible).
    - **/Ob2 is per file:** every project is /Ob1 (each calls functions /Ob2 would inline); edui.c alone is built /Ob2
      (FILE_FLAGS in tools/build.py), which made eduiMenuProcess exact.
    - **Behaviour fixes:** FPSPlayer::Render (a GlowMode other than 1-3 sets HitFlash, 0x494314) and SmartTextEx (the
      wrapped line breaks after the width test, 0x4c4da4 and 0x4c4e67).
    - **Differential emulation:** build/scratch/equiv/ runs the original's bytes and ours in a small capstone
      interpreter on the same inputs; NuPPUnpack gave identical output on 2300 RNC streams (integer code, up to the
      first call).
    - **Tools:** reccmp fails with "Failed to find a match at address" when a statement is put between a `// STRING:`
      comment and its literal; an empty permute.py output means `flock -n` did not get the lock; slots.py's "ours"
      side can misread large frames (ProcessCreatureLOS, ManageAICreatures).
  - **Round 82 (2026-12-21).** Two Fable workers on the next 24 untouched functions at 90%+ (under 1.2 KB), and one
    Sonnet worker on the unannotated copies of helpers the original's linker folded: 13 of the 24 newly counted (6 exact,
    7 counted without being exact), LoadLevel counted as assumed, two behaviour fixes; the sweep found no copy that differs.
    - **Behaviour fixes:** eduiMenuProcess returned the callback's value where the original returns 0 (both exits,
      0x4fae6b and 0x4fae8a, join the final `xor eax, eax` at 0x4fb1c5; the PS2 clears v0 in both delay slots):
      **read where a `return rv` jump lands** before writing it. GjkConvex::GjkRayCast's loop test is `fld [ebx];
      fcomp` on Tofi just stored (0x5a9880): a `while` loop whose entry test folds, not a do/while, which compares
      the unrounded quotient left on the x87 stack (fgroup and nanarm don't see this; permute.py offers the
      do/while as a gain).
    - **A class-member inline is not jump-threaded where an in-function `if` or a `__forceinline` helper is:**
      `test eax, eax` straight after a new-expression's `xor eax, eax` arm means the null test sits in a member
      inline (RigidHelper::CreateObject: the PS2's `LinkedList<Rigid> Rigids` and its PushFront; the template now
      lives in Toolkit/ListNode.h).
    - **A loop the compiler strength-reduces allocates unlike the same loop reduced by hand:** where the PS2 lists
      operator[]'s this in a loop, write the index form (Camera::UpdatePlayerCamera, +5.8 points, and the argument
      scheduling 40 instructions later).
    - **Nested arms that set the same flag are jump-threaded into the original's layout;** the flattened `||` is not
      (ProcessContextMovement). **An explicit `else { return 1; }` gives that path its own return block** instead of
      sharing an inner copy (Action_PlayCutscene).
    - **Member first, then the local read back from it** (`CheckpointData = ...; Data = CheckpointData;`) swaps the
      this and parameter registers function-wide (FindCheckpoints). **Statements in index order, each from element
      [0],** let MSVC share the common mask (InitEffectMtls).
    - **A temporary spilled into an address-taken local's own slot with a self-copy** means the later `&var` uses
      are other variables: the PS2's local list (CalcLevelProgress's SubIndx, SplineIndx, NewIndx, NewIndx2).
    - **`inc [mem]` against load/inc/store is a whole-function threshold;** the counter's linkage is the lever,
      tested per counter (UpdateVoices: PCSoundOneShotVoiceCount static, PCSoundLoopVoiceCount external).
    - **The PS2 listing no local does not mean the PC source had none:** dropping TargetManager::Render's Target
      costs 36 points.
    - **Folded-helper copies (r82c):** every called copy now compiles to the original's bytes (NormaliseRow in
      jiggy.cpp, VuVecMagOut, 25 NuMtxCopy copies, VuMtxRotateY, DebrisMtxRotateZ, BoxesOverlap, VuMtxSetRotY);
      AbsCopy, AbsF, NuError, NuDebugMsg and Greater are emitted but never called (their callers inline them). Found
      by mapping each call slot of a matched caller to the original's target. vfx_sys.c's VuMtxRotateX follows the
      annotated DebrisMtxRotateX (0x4e35d0, 94.1%): fixing that one fixes both.
    - **Tools:** `permute.py ADDR --try FILE` (bodies separated by `----`) scores hand-written bodies at about 0.1 s
      each, for statement-order and structure grids. Pipe nothing out of `nix develop` (a fresh wineserver inherited
      a pipe and hung): redirect to a file.
    - **Not steered:** the inline Memory::Alloc's registers (RigidBody::SetSpecial, DynoScene::AddShape); 64-bit
      register pairs around `_allshl` (Creature::ChooseOpponent); scratch-register rotations (NuTexCreate,
      edrtlProcFog, SetVirtualDisplaySize); ShaderCompilerDictionary::Expand's tail-merge direction (held r79b
      accessor judged a refused scratch swap).
    - **Held for Chris:** eduiMenuProcess keeps `parent` in ecx across `call eduiMenuDetach`, which MSVC does only for
      a callee it compiled itself in that file, while six other edui.c functions expand eduiMenuDetach in place:
      both hold under /Ob2 with the `__inline` marks gone (edui.c 62 -> 63 exact by a proxy scorer; rtl.c 129 -> 128,
      vfx and edcam unchanged). A per-file flag in tools/build.py (build/scratch/held/r82b_edui_Ob2.diff).
  - **Round 81 (2026-12-21).** Two Fable workers on 24 untouched functions at 90%+ (under 1.2 KB) that Sonnet
    rounds had judged to be MSVC's own choices: 12 newly counted (9 exact, 3 proven or effective), one behaviour fix.
    - **A local copy of a function the original's linker folded must compile to the original's bytes;** dfequiv and
      offsetmatch then count its callers despite reccmp's `(2)` naming (we linked /OPT:NOICF then; since 2026-12-22
      /OPT:ICF folds the identical copies and reccmp names the call). levelmgr.cpp's
      BoxesOverlap had its first two parameters' roles swapped (a behaviour fix: the debug-draw overlap test in
      AddEdgeCollisionToTerrSeg was inverted; the original's one copy, 0x4a8e80, is `fld [ecx]; fcomp [edx]`), and
      creature.cpp's VuMtxSetRotY dropped the last column's reload and store-back (0x4053d0). A sweep of the other
      unannotated copies of folded statics against the original's bytes is worth doing.
    - **Any `return` inside the arms stops MSVC sharing the exit:** a cascaded epilogue entered at staggered pops
      with `mov eax, reg` is one `return x` last with every arm nested (AIPathCnxControllerCreate).
    - **The statement in each arm, which MSVC tail-merges:** `push reg` before a switch and `pop` after the join
      (eduiAddGradPickCFG, no goto); a `rep movsd` set up between `cmp` and `jne` (charbaseRenderInst, the struct
      copy in each arm); a global loaded at the loop head rather than the preheader and latch (NuRndrQueueGobjEx,
      per-arm calls with a path that makes none).
    - **Write through the member the PS2 names, not a local copy,** when the original merges only the store
      (GUIList::Render). **A pointer local to a sub-row moves a strength-reduced pointer's bias** to the last field
      (RenderCharInst).
    - **`test al, imm` after a dword load is two merged one-bit tests** (ProcessInputs); `static __inline` can stay
      a call where `__forceinline` inlines (PickupCounter).
    - **An else arm after the `ret` with a jump back** is a common test after the if/else that the arm threads past
      (NuFileOpen, with a forward goto).
    - **Not steered:** scenemgr.cpp's .bss order (declaration order, names, linkage, type); a register parameter
      loaded in the prologue ahead of calls before its first use (ShaderGenWritePixelShader: only a dead one-pass
      loop moves it, which the original shows no trace of, so it is not applied; three sibling writers have the
      same one-instruction residue); a test folded into `test byte ptr [mem]` only in blocks with no float store
      (NuFadeObjDraw).
    - **Held:** LoadLevel exact with `volatile float LoadLevelProgress` (a write-only global the original stores
      back to back, 13 immediate stores, never read: the allow-list's DAT_00652528 pattern; for Chris);
      ProcessLocatorLOS 98.5% with a file-local forced copy of SceneManager::RayCast (build/scratch/held/r81*).
  - **Round 80 (2026-12-21).** Two more Fable workers on the next 24 functions at 80-90% (under 1.2 KB): 9 newly
    counted (8 exact, plus charbaseAllocInstByCharDef exact as a side effect), 6 more raised, one behaviour fix.
    - **Linkage from the PS2's globals list, both ways:** a file-only global made static lets MSVC keep a
      zero-extended byte live across a store to it (NuHGobjRndrMtxDwa, `nurndr_unk_616a30`); globals the PS2 gives
      external linkage must stay external for the original's reloads (charbaseDefineCharacterByName,
      `charsys_terr_*`). One big table may be two adjacent PS2 globals (DebugSimpleTerrCast's Cols and
      NormalCols): scaled-index addressing in place of a walking pointer.
    - **References to `processor` fields in GAMEACT functions are declared after the entry null test,** where the
      original first loads processor: register swaps fixed in both StrafeAttack functions.
    - **An argument loaded before the first push of its call, or a member held in a callee-saved register across
      a call, is a named local** (NuHGobjRndrMtxDwa, WavReader::Read, FrontEnd::Process's name window).
    - **A rotated search loop with the not-found block before a merged found tail:**
      `for (i = 0;; i++) { if (i >= N) { not-found; break; } ... break; }` (FrontEnd::Process).
    - **A chain of global-to-global copies schedules exactly in the sources' initialisation order** (SetPalNtsc);
      MSVC emits the second of two adjacent parameter-derived stores first (charbaseDefineCharacterByName).
    - **Copy-construct (`VuVec T = *P;`) and declare-then-assign allocate registers differently**
      (DebugSimpleTerrCast).
    - **Behaviour fix:** do_Pad_flymode_camera (the editor's fly camera) had `pos += OldCamPos - NewCamPos`; the
      original adds NewCamPos and subtracts OldCamPos (0x4f64fa, 0x4f6506; the PS2 agrees). Found by reading which
      stack slot each call reads (tools/slots.py tables are a cheap check for swapped vector operands).
    - **Negative:** partial inlining under /Ob1 (ClosestPointsLineLine inlines Clamp01 at one of five sites in the
      original) and the inline Memory::Alloc's registers (BoxGeom::Clone) are not steered by source.
    - **Held:** CreatureRoomStuff::Process's store-order fix (lowers the score; the 92.4% variant reverses the
      original's compare operands, so it is not applied), clipRoomAgainstFrustrum_nodisplaylist's byte-load form
      (about 60%) (build/scratch/held/r80*).
  - **Round 79 (2026-12-21).** Two Fable workers rewrote 24 functions at 80-90% toward the original's shape
    (12 each, under 1.1 KB): 11 newly counted (7 exact, 4 effective), 3 more raised, no behaviour change.
    Rules found, each read from the original's code first:
    - **A PS2-listed inline means "write an inline", even for one expression.** A plain expression or a pointer
      local in its place changes a loop pointer's bias or a callee-saved register tie: CollideTerrSegmentCache's
      dots as inlines (88.6% to 99.4%), GenerateBioSpline's two-pointer normalise, CutSceneManager::LoadScenes'
      MemoryBuffer accessors, ShaderCompilerBase::ParseFile's buffer accessor, CollideWithContextCamera's
      SceneManager::RayCast.
    - **Explicit parentheses in a float sum inside an inline are kept;** an unparenthesised three-term sum is
      regrouped by context (CollideTerrSegmentCache: two helpers, one grouping each). reccmp called one regrouped
      variant "100% effective": run fgroup.
    - **The PS2's `static` on a file's globals:** with external linkage MSVC reloads a global pointer after a store
      through it, so `*p++ = v` needs pointer locals; static, it compiles as the PS2 writes it (NuRndrBurstObjAdd,
      eleven globals). Check stdump's globals before adding pointer locals.
    - **A bitfield copied into a bitfield** gives and/or when the source is unsigned and provably fits; the
      original's xor-merge insert is the PS2's signed `int x : 1` stored as `x != 0` (GUIImage::Load).
    - **One value tested twice from one register, the first arm jumping past the second test:**
      `if (v == K && a) {...} else if (v == K && b) {...}` (UnlockRoomStuff::Process).
    - **A second short epilogue reached only from the entry null tests:** the body nested under the test, with
      `return NULL` last (GenerateBioSpline).
    - **A parameter's stack slot reused for a local** with no frame: the parameter is read (a loop's init hoisted
      out of the for-header) before the local is first assigned (LoadScenes).
    - **A per-arm `dst` pointer then one copy:** the copy written in each arm, which MSVC tail-merges
      (ResetPuzzleSegmentLocators); **a second use of an index through another base** keeps the scaled index in
      its own register (ReadTexAnimSet); **a min as a ternary** gives `sub; lea` (NuFileRead).
    - **Four `fld`, four `fstp` to a vector, then subtraction from the stacked values:** a vector temporary
      assigned, copied and subtracted from (GUI_DrawHealthBar; a named value local, applied by the orchestrator's
      review, revertible: `git log --grep=GUI_DrawHealthBar`).
    - **Negative:** under /Op the negations in one expression merge into one `fchs` (FullReflect); a by-value
      VuVec parameter cannot compile (C2719); Creature::GetFootPos's member-wise return copy would need a
      user-defined VuVec copy constructor (not tried: it changes every by-value return).
    - **Held:** GetManifoldSphereEllipse's placement-new form (the original's three epilogues, 0.02 lower),
      LaunchDynLegoBlock's if/else forms (the original's arms, 5 lower), ShaderCompilerDictionary::Expand's
      condition accessor (not built) (build/scratch/held/r79*).
  - **Round 78 (2026-12-21).** One Sonnet worker swept the other 187 stub globals that one file uses, file by
    file (all of a file's at once, build, regress): only main.cpp's 14 moved anything (PlayLevel exact); the
    other 34 files, pcapi.cpp's 24 globals among them, changed nothing. Two can't be statics:
    `shader_type_names` (a one-element placeholder array indexed past its bound: static drops
    ShaderManagerFindSemanticByName to 97.9%) and `Memory_Pools` (Memory.h's inline functions use it). With
    Chris's approval (2026-12-21) the memory-watch counter DAT_0064e074 became a static in gamesys.cpp in place
    of the volatile declaration asked about since 2026-12-06: MemWatchStart exact, MemWatchStop 50% -> 71% and
    effective by reccmp (a void function; dfequiv's eax-at-ret difference is dead).
    - **dfequiv on the 52 uncounted at 95%+:** 4 proven (instruction forms differ, so not counted), 48 not:
      different values or store addresses, control-flow shape, effect order or count
      (build/scratch/dfequiv-top52-r78.txt).
  - **Round 77 (2026-12-21).** Two Sonnet workers made stub-defined globals file-local statics where one file
    uses them (round 76's GUIMaker::Render lever): Creature::~Creature, LevelManager::ProcessPuzzles and
    RegisterShootableSingle exact (they counted already), three more raised; no new count.
    - **It works where the original reloads or schedules the global around stores through pointers**
      (levelmgr.cpp, creature.cpp, target.cpp) and moved nothing in the loading screen, main loop, editor UI,
      GuiMaker's other globals, debris, the config menu, the front end, player.cpp, cutscn.cpp or
      WeaponManager.cpp: the users' residue is elsewhere.
    - **A static can drop a function that stores to the global:** DAT_00652450 static in main.cpp took
      PadRecordInit from 90.9% to 52.3% (left in its stub). A static nothing writes was not folded to its
      initialiser (DAT_006517c8, DAT_006076c8).
    - **GameSystem::MemWatchStart and MemWatchStop** (Needs from Chris since 2026-12-06: a volatile counter):
      DAT_0064e074 static in gamesys.cpp makes MemWatchStart exact and MemWatchStop 50.0% to 70.8%, with no
      drops (held: build/scratch/held/r77a_DAT_0064e074.diff).
  - **Round 76 (2026-12-21).** Three Sonnet workers on the top 24 near-misses at 95%+ with rounds 72-75's
    toolkit: GUIMaker::Render effective (97.3% to 98.9%), edgraCalculatePage 98.7% to 99.3%; 22 unchanged.
    - **A global defined in src/stubs is in another translation unit,** so MSVC cannot rule out that a store
      through a pointer changes it and won't hoist its load above that store. Where only one file uses it, a
      file-local `static` (with its GLOBAL marker and initialiser) gives the original's early loads
      (GUIMaker::Render: four display floats loaded before the first store through this, 0x4b9d11-0x4b9d22).
    - **A sum stored back to a variable makes it a plain variable** whose product loads the other operand
      first; the original's `(d + 1.5f) * x`, an expression temporary shared by two products, loads the sum
      first (edgraCalculatePage).
    - **A parameter's callee-saved register is loaded in the prologue only if the parameter is used before the
      first call;** otherwise at its first use. The four ShaderGen (buf, info) writers load info early in the
      original; no dead use, copy, const or register moved ours.
    - **Not steered (all scheduling, layout or artefacts):** a store two instructions late around call pushes
      (LoadingScreenLoop_NewStatus), memset's zero stores interleaved with fstp (xEndCreature), BoxesOverlap's
      ICF fold (unreproducible under /OPT:NOICF: a shared non-static body loses the static register-argument
      convention and drops three functions), scenemgr.cpp's .bss order (not source order), a dword load before
      `test al, imm` (ProcessInputs), by-value VuVec copies placed one instruction off (CapsuleGeom::RayCast,
      Action_FollowSpline), a CSE'd `1.0f / t` spilled (Action_RoodakaMove), commutative sums and address adds
      in canonical order (ShaderCompilerBase::Configure, AISysGetPathPos, ClosestPointOnTriangle), block order
      (NuFileOpen), a loop global promoted (NuRndrQueueGobjEx).
  - **Round 75 (2026-12-21).** One Sonnet worker on the inline leads round 74 left: SimpleTerrCast exact
    (a zero initialiser before the early return), PickupManager::Process 92.1% to 94.1% (the YScale
    SphereCast's header; Process calls both overloads). SphereCast's other overload (0x489f80) is an ordinary
    pickup.cpp function, and CutSceneManager::Func_405800 takes no address-taken local, so neither is an S4
    lead (FrontEnd::Process and GUI_DrawHealthBar's residue is block layout and register choice).
  - **Round 74 (2026-12-18).** Two Sonnet workers on the functions where an address-taken local has its own
    slot in ours and shares one in the original (a tools/slots.py scan over every uncounted function): no new
    count; SimpleTerrCast 92.0% to 98.8% (SceneManager::SphereCast's body in view), DebugSimpleTerrCast,
    CheckFeetInWater (block scope) and PCRndrBloom raised (the stack-slot entry's "Applied in round 74").
    - **A value the original computes once and stores to two members through a stack slot** is a chained
      assignment, `a = b = x + 1.0f;` (PCRndrBloom 93.5% to 94.1%); the slot copy itself (`fst [t]; mov edi,
      [t]`) did not appear with a chain or a float local.
    - **The scan's first list was half pads:** slots.py counted `lea esp, [esp]` as a lea'd slot (fixed).
    - **Candidates left** (members defined outside their class's file, with uncounted callers):
      CutSceneManager::Func_405800 (0x405800, in creature.cpp beside RayCast among VuVec's inlines; FrontEnd::
      Process 86%, GUI_DrawHealthBar 87%) and SceneManager::SphereCast's other overload (0x489f80, in
      pickup.cpp; PickupManager::Process 92%, Camera::CalcPlayerCamera 78%, BulletComplexMove 83%).
  - **Round 73 (2026-12-18).** Three Sonnet workers applied round 72's rules to near-misses, about eight
    functions each: Action_EngageShootable and ShaderGenWriteVertexOutput exact, ProcessPointsOfInterest
    effective, five more raised (the stack-slot entry's and the hoisted-constant entry's "Applied in round 73").
    - **A callee the original has as a COMDAT was an inline body its callers saw (S4):** SceneManager::RayCast
      in a header that only the matching files include (ProcessAutoLook 93.7% to 99.0%, ProcessNodeLOS 81.0% to
      94.6%).
    - **Two stores of the same value in one slot are two source stores** (`if .. x = 0; else if .. x = 0;`),
      which changes the slot sharing (Action_EngageShootable).
    - **A variable's zero assigned where the original first sets it, not at its declaration,** shares the
      hoisted zero's register (ShaderGenWriteVertexOutput).
    - **The VARIPTR lead does not apply to GUI_DrawTextTicker:** the PS2 lists no VARIPTR local there
      (`tempBuff` is a `NUWCHAR *`). Converting its seven callees keeps them exact but costs the ticker
      (62.5% to 61.7%). Its string-table cases call NuStrCpyW on NuStringTableGetByName directly
      (0x4636c4-0x4637bc), which gives tempBuff the original's slot but scores 58.6% (held:
      build/scratch/held/r73c_GUI_DrawTextTicker_direct.diff).
    - **Open:** rtlApplySetScaleLoop's bucket_ix (S4 with the callee in the same file, not shared);
      GUIMaker::GUIMaker's unreferenced 8 bytes; the ticker's wCharBuff and temp[64] not sharing;
      NuLgtArcLaserDraw's reloaded lp. Held lower: CUT_FindCharacters, UpdatePermCreatures, ProcessDeath
      (build/scratch/held/r73b_*.diff).
  - **Round 72 (2026-12-18).** One Fable researcher on where stack slots and callee-saved registers depart from
    the documented rules: four slot inputs (S1-S4, in the stack-slot entry), measured register weights (the
    callee-saved entry) and when a constant gets a register (the hoisted-constant entry).
    AIPathNodeDistanceToPathNode effective (S1), GUI_DrawMaskCan 98.0% to 99.3% (S4). Method: compile the one
    file with `/FA` (about 2 s) to read every local's frame offset, and grid source variants on the real
    function before any build. Open: the original's extra references in Action_PlayCutscene (icut) and
    GUI_DrawRadar (rad); what holds ecx in Profile::SetRequirement (a use of Requirement after UpdateState that
    leaves no code would give the block-local save); edi against ebp in CutSceneController::SetCutscene; why
    the original's constant 1 wins esi in Action_CreateCreatures; whether a non-inlined `__inline` callee gives
    its caller the no-escape knowledge (rtlApplySetScaleLoop). Lead: 125 GUI query functions in GuiGame.cpp take
    `void *destination` where the PS2 has `VARIPTR destination` (GUI_DrawTextTicker, 62.5%, passes `&tempBuff` to
    seven of them).
  - **Round 71 (2026-12-18).** A Sonnet sweep of round 70's rules. Rules found or extended:
    - **An unannotated string literal** shows as `push 0x5f....` in the original against ours naming the
      string; a call with two literals needs a `// STRING:` above each (ShaderCompilerBase::Configure,
      MeshGeom::GetMinMax).
    - **A global declared `static`** (as the PS2's stdump lists it) lets MSVC schedule its store after a
      later load, as the original does (edpartInstanceMenu exact). Making other file-private globals static
      without the PS2's word lowered scores (debris.c, part.c and others).
    - **The `_VUVEC` aggregate copy also shows as rotating registers or loads through the source pointer's
      own register** (GenWeapon::Render +12, CheckFeetInWater +9, GenLinearPoints +4). A variant scan over
      every VuVec assignment found only these; 16-byte copies of float or int fields score higher falsely.
    - **The shared statement after an if/else** also holds for a field copied from another field
      (xPuzzleRepeat exact). **if/else arms in the original's layout order** (ProcessContextMovement +14).
    - **VuVec::Set and `operator+=` change later code too:** Set's dead `w` store is dropped, but the
      products after it follow the original (WeaponJointFunc +3); `+=` on a matrix row holds a later store
      back (UpdatePlayerCamera).
    - **An uninitialised local also fits a switch with no default** whose missing case reads the parameter's
      slot (NuPSFileOpen exact).
    - **Parentheses that keep a float sum's grouping** can still move a load after an `fild`
      (NuRainProcess).
    - **A local the PS2 does not list** can keep a member in a callee-saved register where the original
      reloads it after stores (CUT_FindCharacters).
    - **Negative:** declaration order does not move frame slots (about 20 functions, up to 24 orders each);
      a callee-saved register holding zero or one where the original keeps it in a scratch register has no
      source lever found (CUT_FindCharacters, CreateCreatures, SetCutscene, ProcessDeath); block-local
      callee-saved saves (`push ebx ... pop ebx`) are unexplained (Profile::SetRequirement,
      CreatureRoomStuff::Process).
  - **Round 70 (2026-12-18).** Fable on the uncounted functions, seven areas. Rules found:
    - **A 12- or 16-byte copy through a copied pointer with one temp register is an aggregate assignment of
      `_VUVEC`,** not VuVec::operator= (which alternates registers): FindSplineMtx, FindSplineMtx_90, CalcFaceMtx
      exact.
    - **A PS2 out-of-line function can be a PC inline:** when the PS2 lists a callee's locals among the
      caller's, expand it (edrtlResetBurnset in edrtlBurnoutFileLoad, exact).
    - **VuVec::Set and `operator+=` hold later stores back;** written on the fields, MSVC hoists a following
      constant or flag store in front of the group (ResetDynamicCreature exact, ProcessBegin 77% to 98.5%).
      Field groups go in the PS2's store order. Conditional expressions for two colours put `this` back in
      ebx (AddEdgeCollisionToTerrSeg 77% to 99%).
    - **Where a return's epilogue lives:** MSVC keeps one shared `return X` block that conditional jumps
      target, and replaces every unconditional jump to it with a copy of the epilogue. A second copy in the
      original means one path falls out of its braces to the function's last statement. Write that value as
      the last statement and the conditional exits as nesting; a block ending `if (!c) return 0; return 1;`
      gives [ret 0][ret 1] in that order (Action_MoveToRandomNode, Action_GoToLocator exact). Return placement
      also decides where callee-saved registers are pushed (six AI actions exact).
    - **A pointer set after a loop's entry test is the compiler's own:** where the original has `jle`/`jbe`
      and then `mov reg, base`, write `base[i]`, not a walking pointer (NuGHGCreateBuffers, ReadVertexBuffers,
      PCRndrDrawItemInstanced exact). A plain `for` where the original tests `cmp [n], reg; jle` before the
      loop; `i = n; if (0 < i) do {} while (--i != 0);` where it tests the count twice.
    - **The PS2's local list is the source shape:** no reference or pointer locals it lacks, one vector per
      PS2 name rather than one reused (ContactJoint::AddConstraints +12), per-branch locals with repeated
      tails that MSVC merges (DynoScene::LoadFromSpecialObjects exact). Where the PS2 lists a pointer, naming
      it can change MSVC's float grouping: run fgroup before trusting the score (SupportFeature, held).
    - **A product after the join, not in each arm:** when the original duplicates a level and joins every arm
      at one `fmul`, constant arms included, write the multiply once after the if/else; in each arm MSVC folds
      the constants (GUI_DrawGoldModeBar 79% to 98%).
    - **One statement against two shows in store/reload pairs:** an arm with no `fstp; fld` of the variable
      between two operations is one expression (GUIText::Draw 93% to 98.6%, GUIList::Render).
    - **`fst local; fstp member` is `member += x; local = member;`.** `fstp slot; mov eax, slot; push eax`
      before a call means the float argument was assigned to a local first (NuGScnUpdate exact).
    - **`xor eax,eax; mov al; shr; and 1; test eax,eax` on a bitfield is an inlined accessor returning int**
      (GUI_GetBoughtCheatText exact). Two one-bit fields joined by `||` merge into one mask test; a two-bit
      field gives `setne` (HasNoVariantAndFlag exact). The filter view's tests are bool inlines
      `return stage != 0 ? false : (expr);` (Initialize, GetVertexFlags exact).
    - **A file-local static's parameter order decides its caller's argument evaluation,** even with the
      static's own code unchanged (ShaderParameterDefault exact).
    - **A local read from a parameter's stack slot on a path that never assigns it is uninitialised** in the
      source, not a stand-in copied from that parameter (three AI actions exact; C4700 as before).
    - **Loop headers place counters:** `for (j = 0, k = 0; ...; i++, k++)` gives the zero-store order and k's
      increment after i's (ButtonWall::Render 93% to 99.4%). `A[n] = ..; B[n] = ..; n++` stores through the old
      count. A file static stored before a load through `this` in the original is not `static`.
    - **Regions that each return their own value,** not an if/else chain to one tail (ClosestPointOnTriangle
      74% to 97%, DynoTri::SqrDistance). A condition's form (`^` against `!=`) can regroup float sums computed
      earlier in the same block.
    - **A function in its own file by the original's layout** changes its caller's register reuse
      (ClosestPointOnLine into GeometryFuncs.cpp; GetManifoldSphereCapsule 56% to 92%).
    - **reccmp artefact:** a layout shift can make an untouched exact function read "identical apart from
      unnamed addresses" when an immediate equals one of our function addresses (0x425670, `or edx, imm`).
    - **Negative:** operand order of float products and sums is canonicalised (8 permutations, 8 declaration
      orders identical); loop-head alignment is not steered by loop form; MSVC does not merge
      source-duplicated test tails into the earliest copy.
  - **Round 69 (2026-12-18).** All open questions in parallel, five on Fable. Rules found:
    - **The kept-live scale:** MSVC's default for the last of three scaled components is `fld z; fmul st(1);
      fstp; fstp st(0)`. Ours folded it to `fmul [mem]` because the function referenced the same field of the
      local directly earlier (a load or store anywhere textually before). References through a pointer (the
      PS2's `float &operator[]`, an inline's `this`) do not trigger the fold (ProcessPush exact).
    - **A parameter with one use gets no register:** remove locals the PS2 lacks and write the expression at
      each use before trying parameter orders (eduiDrawDisabled exact in the PS2's order).
    - **A static called straight from a function with a 16-byte-aligned frame gets at most two register
      parameters;** through an inlined function it gets three (MtxAdd, as the PS2 lists an inline there).
    - **A shared `goto` tail removes per-loop uses** of what it reads; written in each loop, MSVC still merges
      the copies (AIScriptCheckReferenceScripts 43% to exact).
    - **Swapped registers on a call's arguments can be an inlined wrapper:** the original expands
      CreatureAnimQueue::PushAnim and PushState in creature.cpp (three functions exact).
    - **`inc`/`or dword ptr [mem]` next to another access through the same base** is a field reached through a
      pointer or reference; direct field syntax is split into load/op/store (xJumpAnim exact).
    - **A split `add esp` between two calls** comes from a branch on the first call's result that MSVC folds
      after placing the cleanup; labels, loops, switches, comma operators and inline wrappers do not split it
      (BinkPlayerUpdate exact, with an if/else of the same call that Chris accepted).
    - **An arm after the epilogue with a jump back** is a tail merge keeping the first copy: each arm holds its
      tail, the first returning inside its `if` (edrtlProcFog).
    - **A switch whose index register overwrites a zeroed variable, with the out-of-range jump on an `xor`,**
      has `default: v = 0;`; with it ascending cases give the original's block order (AddBlip +11).
    - **A pointer local that only aliases a member or array element** (`VuMtx *T = Transform`, `def`) costs the
      original's reloads; the PS2 lists none (ConvexMesh::Render +9, AiLocatorGroupSys::Reset exact).
    - **A single-use local's computation sinks to its use, across calls;** an original that computes early has
      a second use (BinkTexturesCreateTiled, held).
    - **A field's declared type against the PS2's** (`char` for `unsigned char`) can be the whole residue.
    - **MSVC drops a caller's stores to an address-taken local** when the callee is in the same file and never
      reads through it (NuMtlGetForcedVariant: the original's caller was in another file).
    - **Our .bss order of statics depends on their names,** not declaration order; unreferenced initialised
      statics stay in .data (debug.cpp: two PS2 statics fill debug.obj's data block).
    - **Tools:** tools/msvctest.py snippets and `permute.py --try FILE` batches of hand-written bodies (about a
      second each) found most of these; compiling one file with the project's flags takes 5 s against 35 s for a
      build and reccmp. permute's random search found nothing this round.
  - **Round 68 (2026-12-18).** Callee-first chains.
    - **A stub array declared too short moves a loop's end bound to the next symbol:** the original's
      `cmp edi,0x63cf20` (`&DAT_0063a7c0[6]`) printed as `DAT_0063fd10` in ours. Check an array's size against
      the gap to the next global (0x63a7c0 + 13 * 0x690 = 0x63fd10). A diff line where the original has a plain
      address and ours a different symbol is the sign; a scan of all diffs found four more, in game code.
    - **A static's register convention is usually not what separates a caller:** of nine helpers whose entry
      register reads looked different, six had the original's convention once read instruction by instruction
      (a write of eax by `or eax,-1`, a `push ecx` that reserves a slot). Read the first instructions before
      briefing a chain.
    - **Which parameters a static gets in registers is not decided by parameter order, shift form, `const`,
      `__restrict`, `noinline`, references or definition placement** (eduiDrawDisabled, MtxAdd: open). With
      `(A, B, Out)` MSVC gave the last two registers; the original's three-register MtxAdd is not reached.
    - **An unrolled loop's copies can group the same sum differently from each other** in the original
      (FindBestSplineKVal: (y+x)+z in one copy, (y+z)+x in the others); no one source grouping gives them all.
    - **`pgrep -f NAME` in a wait loop matches the loop itself and never ends:** wait on a pid or an output file.
  - **Round 67 (2026-12-17/18).** Sibling-led first passes.
    - **An exact sibling in the same file is the best guide to a register convention or a prologue:**
      eduiRenderGradBar's x, c0 and c1 arrive in edx, ecx and eax, which six argument orders had not given; its
      sibling eduiRenderGradBox's in-place shifts of every parameter at the top (`x <<= 4; y <<= 3; ...`) did,
      and three callers went exact with it. Compare the target's original with the sibling's original where they
      do the same thing; the sibling's source form is then the lever.
    - **`case`s that `break` to one `return x->f` after the switch** load operands differently from a `return`
      in each case (NuFileSeek, from NuMemFileSeek).
    - **A pointer advanced at the argument** (`f(..., c += NuStrLen("x") + 1)`) where ours had
      `c + NuStrLen("x") + 1` moved the registers of a whole parameter loop (Action_GoToOrigin +14).
    - **An early return against if/else:** `if (c == 0) { ...; return 1; }` stays inline; the same flow as
      `if (c != 0) { rest } else { ...; return 1; }` puts the return block out of line, as the original does
      (Action_BohrokLaunch). A ternary call argument against two calls in the arms: the two calls give the
      original's shared pushes, a per-arm push and one call.
    - **A guard on a loop the loop's own test repeats** (`if (init && 0 < nparams) for (...; i < nparams; ...)`)
      moves the counter's store; the original has `if (init)` alone (Action_SetHealth exact).
    - **A loop entered through its guard as a do-while** gave NuPortalWhichRoom's spill slots (found by
      permute.py, after hand passes); the reduced unit permute.py builds can differ from the full build in
      statement order, so rewrite the find by hand and check it in a full build.
    - **A temporary the original keeps at a local's slot** may be that local reused (GetShieldMtx: Align holds
      GetPos() before Align is next written); a separate local grew the frame.
    - **A single-use float local's load is deferred to its use whatever the statement order;** an original that
      loads it early and ends with `fstp st(0)` gives it a second use (GUI_WordWrap: open).
  - **Round 66 (2026-12-17).** A mixed round.
    - **A destructor that null-checks `this` and stores only its bases' vtables, with no store of its own, is
      the compiler-generated one:** delete the empty `virtual ~X()` (and any definition) and mark the address
      `// SYNTHETIC`; it stays virtual through the bases (SpecialInstance exact, GUIMaker::~GUIMaker effective).
    - **An `__inline` out-of-class destructor is emitted standalone only if its translation unit names it**
      (an explicit `p->X::~X()`, a derived destructor); the scalar deleting destructor's own expansion does not
      count (Geom: open).
    - **`mov eax,[a]; mov ecx,[b]; add eax,ecx` where ours folds `add eax,[b]`:** the original repeats the sum in
      each test; a stored sum has one use and folds the memory operand (GetAllAchievements exact). A scan of the
      uncounted functions' diffs found the shape in three others only.
    - **`(x & 4) != 0` gives `and r,4; shr r,2`;** `(x & 4) >> 2` and `(x >> 2) & 1` both fold to `shr; and`
      (edptlcbDetailMenu exact; EdRefRigid::GetMemberData has the same form).
    - **Pushes after the guards, with early exits that skip the pops,** are an early-return guard and one
      trailing return; a guard nesting the body pushes at entry (Action_SetRadarFriendly exact, from its exact
      sibling SetVezon).
    - **A test after a loop that the loop's normal exits must skip:** a flag set at the `break`, or a variable
      set before the loop and read after it, lets MSVC thread those exits past the test (NuFileExtFind exact,
      LoadSourceLines +10); `goto` and an in-loop return lose the rotation.
    - **Operand order of an int or pointer compare follows the source** (`a != b` against `b != a`,
      `pos >= len` against `len <= pos`): CanReachPlayer +1.1, LoadSourceLines +0.9. permute.py's compare flip
      finds it.
    - **Explicit `return 0`s merge into the first-emitted epilogue; a return that falls out of the code gets
      its own copy** (msvctest skeletons; Action_MoveToRandomNode's layout not reproduced). Corrected in round
      70: see "Where a return's epilogue lives" in the Round 70 bullet (Action_MoveToRandomNode exact).
  - **Round 65 (2026-12-17).** A mixed round.
    - **A real base class gives the original's constructor and destructor:** FPSPlayer : Thing, Creature (the
      PS2's declaration) produced the subobject construction and unwind states with no extra source. Fields a
      padded layout had copied must become the base's own members, read directly: reading them through a
      pointer accessor (TerrChar(), GetPos()) stopped bitfield-store merging and reordered argument loads, so an
      overlay struct inside the base kept the direct form. A base placed second lands where its first aligned
      member puts it. Completing a class earlier changes member-function pointers formed against it: keep their
      representation with `#pragma pointers_to_members` (check the object compiles identically).
    - **`f = (f & MASK) | v` shares the load of f with an earlier read; the original's `f &= MASK; f |= v;`
      reloads it** (the heap's SetSize: three functions).
    - **A PS2 local the PC never reads can still be the original's source:** a dead read of
      `finfo[ix].foffset` stops MSVC sharing `&finfo[ix]` (NuDatFileLoadBufferLSN exact). Read the PS2's locals
      for dead ones too.
    - **`if (cond) return call(x);` before the fall-through code gives `call; add esp,4; ret`;** the same return
      as the function's last statement gave `pop ecx` (AIParamToFloatEx). gameapi builds with /Op, which
      tools/msvctest.py leaves out: add it when testing float returns there.
    - **Stores through VuVec's operator[] stop MSVC hoisting a member pointer out of a loop;** VuVec::Set changes
      which register holds 1.0f (KdTerrain::CalcualteMinMax exact).
    - **MSVC narrows `flags & MASK` to a byte test only for bytes 0 and 1:** the original's `test byte [p+0x22]`
      means `(flags >> 16) & 1`. A `__forceinline` helper inside `#pragma inline_depth(0)` stays a call.
    - **Register swaps with equal use counts** (Action_SetBossHits, Action_FaceDirection, NuAnimBuffEvaluateX_3)
      are not moved by declaration order or permute.py: the weighted-use rule does not decide them.
  - **Round 64 (2026-12-17).** Causes behind held forms.
    - **`mov ecx,[x]; test ecx,ecx; je; mov eax,ecx` means three or more uses of x's common subexpression before
      the next call** (two uses load into eax). Uses after a call don't count; `(void)p`, `p && p`, `p ? p : 0`,
      casts and an empty call fold away first. A dead store counts: `dead = p;` (never read) right after the
      test made AmbSfxMgr::FindSplines, DayNightStuff::FindSplines and GUI_SetAA exact. Chris accepted the form
      only where the original shows this pattern, with a comment at the store (docs/roadmap.md, Decisions).
    - **An arm that repeats the shared tail is an extra use of its variable:** `else { p++; continue; }` in a
      do-while whose tail does `p++` (TextDecode exact once removed).
    - **Loop-head reloads:** a global read in the loop condition stays at the head (entered by a jmp) only if every
      path to the back-edge has a call or a store through a pointer; with a kill-free path MSVC loads it in the
      preheader and reloads it at the tail. Stores to other named globals don't kill it. A guarded do-while
      gives the preheader form; a plain for or while gives the head load.
    - **Inlining is declined under five or more dominating conditions** (an early return and each `&&` operand
      count): an `inline` member called there stays a call (PuzzleSegmentCompleted's VuVec::operator=; four
      conditions inline in a model). `__forceinline` gets the copy but folds a reference argument into
      `[base+N]` where the original keeps the pointer.
    - **Block order follows the flow graph, not the source's wording**: flipped arms, goto, nested ifs, split
      `&&`, switch all compiled identically. A call written once per arm merges only if the arms' known argument
      values are identical (GUI_WaitForKeyPress' kind==7 arm pushed 7: 94.6% -> 85.3%). Which return copies merge
      follows each path's saved registers in reproductions.
    - **Where the weighted-use rule fails:** one register shared by variables with disjoint live ranges
      (SmartTextEx's esi), and the volatile pair eax/ecx (NuPCShaderLookup: only `short n` moved it, with a
      movsx). LoadScenes: a tie goes to the first use, and reading `info->...head` early swaps info and this.
  - **Round 63 (2026-12-17).** A sweep of all uncounted functions for rounds 60-62's shapes.
    - **MAX/MIN on the expression** again (eduicbProcessSlider 85.9% -> 94.7%): the second function where a
      stand-in local fed an evaluate-twice macro.
    - **Two statements per component** for a three-term sum the original groups (A + B) + C: a single
      expression was regrouped (A + C) + B for two of three components (MeshGeom::RayCast); check with fgroup.
    - **An inline that writes three floats through a reference** finishes each row separately; computing three
      locals and storing z, x, y gives the original's `fstp; fxch; fstp; fstp` (SolveConstraints' InertiaMul).
    - **Removing a local the PS2 lacks is safe only for aliases and dead stores:** 9 of 14 such removals dropped
      sharply, where the original keeps the value across calls or copies a struct through a temporary.
    - **A bitfield test as `if (bf)`** gives the original's `test byte [m], k` (UpdateAttack, GenericDamage) but
      shifted call-argument registers there; held.
    - **The original reloads a global at the loop's back-edge target** (entered by a jmp) where ours loads it
      before the loop and at the tail (FrontEnd::Process, NuRndrQueueGobjEx); a plain for loop fixes the head
      in FrontEnd::Process but costs the block order.
    - **llvm-objdump prints AT&T syntax unless given --x86-asm-syntax=intel:** patterns written for Intel syntax
      silently find nothing.
  - **Round 62 (2026-12-17).** Structural leads, one cause per worker.
    - **A macro on the expression, not on a local:** `cp->v = MAX(0.0f, cp->v - x);` gives the original's
      common-subexpression temporary and a select through eax with a return tail per arm; a local the PS2 does
      not list (`v`) was a stand-in (eduicbProcessGreyPick exact).
    - **A guard as a ternary on the kept value** gives a float return's single shared exit with the load after
      the pops: `x = (x == C) ? x : f(x);`, where `if (x != C) x = f(x);` gives an exit per path
      (Condition_NearestPlayerToLocator exact).
    - **Read a pointer where the original reads it:** a value read early and used after a long block takes a
      spill slot (HingeJoint::AddConstraints' RigidMass reads: frame 0x10 over until moved before the loop).
    - **Three components the original keeps on the x87 stack and stores z, x, y** are three locals computed
      first, then stored in that order.
    - **Unrolled loops:** MSVC reverses and flattens a sum's chain in the unrolled copies but keeps the source
      tree (commuting operands only) in the tail loop (ConvexMesh::SupportFeature).
    - **The PS2's inlined `this` is not proof for the PC:** check the original for a call to the member first
      (GUI_DrawHealthBar, Action_EngageOpponent, about 14 SceneManager::RayCast users).
    - **Slots in functions that push arguments:** subtract the pushes made at that point from esp offsets
      before comparing slots between the two executables.
    - **MSVC reuses a dead parameter's home slot** for a local (nearest2 in Condition_NearestPlayerToLocator,
      a local in Action_PlayCutscene's processor slot): not a stand-in.
  - **Round 61 (2026-12-17).** First passes at little-reviewed functions at 85% or more.
    - **An inlined member written out by hand:** where the PS2 lists an inlined `CutSceneManager *this` (or
      another member's `this` and locals), write the call through a static __forceinline copy of the member
      (CinematicInProgress, as creature.cpp has it; SceneManager::RayCast as InlineRayCastNoOut when the
      original stores nothing back). Nesting arms under the inline's result gave ProcessFaceOn3D the
      original's block order (85% -> 99.6%).
    - **A call whose argument is a condition:** `Activate(a == 0 && b != 0)` with the shared tail inside the
      block gives the original's two call sites with `mov eax, 1; push eax` / `xor eax, eax; push eax`; a local
      selector does not.
    - **Where a loop advances:** `if (p != NULL) p = p->next;` at the end of the body, where the original
      tests the pointer again before the step (ProcessCreatureSFX); `ptr++; c = ptr[-1];` keeps a loop-head
      re-read that `c = *ptr++` lets MSVC drop (CRC_ProcessStringIgnoreCase).
    - **The last use of a counter:** `ix + 1`, `++ix` and `ix++ + 1` schedule an argument differently; try all
      three.
    - **A bit test from a loaded value** needs a bool-returning inline, `((unsigned)v >> N) & 1`: the int and
      signed forms keep `test byte, mask` (Configure). Small predicate helpers returning int against bool
      changed the setcc pattern too.
    - **Copy-initialise a struct local where it is declared** when the original copies it through a register
      at entry (SimpleTerrCast's TempDir, like TempPos).
    - **MSVC cross-jumps identical arms:** merging two if-arms that compute the same thing into one test made
      MSVC share their tails (ProcessFaceOn3D 84.3%); keep the original's arm structure.
  - **Round 60 (2026-12-17).** Second looks at low-score functions (30-70%) with earlier passes.
    - **Smoke runs test the main tree.** tools/hook.py --install builds and hooks the main tree's source, whatever
      tree smoke.py is started from, so fast-forward main before the smoke test (docs/parallel.md). A bisect
      run from workspaces tested main every time and blamed an innocent change.
    - **The load's pace is not deterministic.** Some runs skip most of a loading stage (about 190
      ProcessBuildInfoStage calls against about 1800) and never draw the loading screen's second image
      (GUI_GetTextureNow1), so coverage drops by one. It happened with two Returns at the title menu in round 60
      and with three in round 63, when none of the round's changes was hooked. Before blaming code for a smoke
      difference, check whether the changed functions are in the trace at all (an unhooked function runs the
      original's code) and compare the load-stage counts.
    - **`fgroup.py --rounding`** reports a sum that has the same grouping on both sides but an intermediate
      rounded through memory on one side only. The hook trace's offmain.txt lists the functions called off the
      main thread.
    - **MSVC 7.1 unrolls small constant-trip `for` loops itself** (4, 8 and 10 trips here). Write the PS2's loop,
      not a macro or a do/while stand-in, which also hide a test the original repeats per piece
      (DayNightStuff::Process 60% -> 78%). `while (x >= 100) { x -= 100; n++; }` gives the original's
      reciprocal-multiply quotient loops where hand-written divisions don't (FPSPlayer::DropLegoPickups).
    - **`x = a > 15 ? 15 : a;` assigned once gives the register select** (`mov reg, 15; jg; mov reg, other`) that
      an if/else storing to an array element doesn't (DropLegoPickups 90% -> 93%).
    - **An inlined VuVec::operator= lets MSVC forward a constant store** (`look.w = 1.0f`) into the copy. A
      whole-row V128 copy reads the vector back, as the original does (WaterArc::Render 68% -> 83%).
    - **A loop entered through its own `if`, with the alternative as its `else if`,** gives the flag value the
      original knows at each exit (StateAnimEvaluate 58% -> 69%).
    - **The PS2's reuse of its trig locals** for a second line moved the induction variable to the original's
      (k + 0x6000; EdDrawSphere 57% -> 76%).
    - **Store an operator result straight into its destination and copy the temporary from it** where the
      original does (`Bullet->RayDir = -*Mz; Temp = Bullet->RayDir;`), and give a debug block the local the PS2
      lists for it (WeaponManager::ProcessBullets: frame 0x3d4, as in the original).
    - **A helper the original calls out of line in some functions and expands in others** brings its buffer into
      the expanding function's frame (GUI_DrawTextTicker: RemapLevelName's temp[64]). The round 59 lever fixes
      the call; the frame then shows what else is missing.
    - **reccmp's diff stops at our function's length,** so code at the end can look missing from ours when both
      have it (FireBullet's tail).
    - **Didn't pay:** flipping each product's operands alone (SupportPoint's last two fmuls); declaration orders
      for a register choice among locals with equal use counts (charbaseInit); a block sized to fill the
      original's frame (stencil shadows: padding, not done).
- **Big-function passes (2026-12-03): what moved 2-6 KB functions.** One long pass on a single
  function did better than ten-minute slots.
  - **Redundant flag resets.** A `Flag = 0;` the flow already guarantees (each block returns
    when the flag is set) costs an `xor` each. Those xors swap two long-lived locals between
    edi and ebp across the whole function. Dropping 27 of them took `Help::ProcessHints` from
    86.6% to 95.4%. Count the orig-only and ours-only `xor R, R` in explain.py.
  - **ICF-folded callbacks.** When the original's cross-jumped call tail starts later than
    ours (we merge deeper), a pushed operand differs: often a callback the linker folded into
    an identical one. Declare a second callee and alias it:
    `#pragma comment(linker, "/alternatename:_cbB=_cbA")`. The compiler then sees two callees
    and the linker gives them one address (`CreateKeyMenu` exact).
  - **Pointer locals.** A pointer to a member array pins stores of constants in source order
    (`float *sp = ShopMtx.m[3]; sp[0] = ...`; `CShopRoom::Initialise` exact). Ghidra's
    mid-function pfVarN locals are real pointer locals (`VuVec *Vel =
    &TerrChar()->Velocity;`).
  - **Matrix rows as int structs.** A 16-byte row copied through a plain 4-int struct gives the
    original's pointer-register copy. Being int-typed, it lets later float compares move above
    the stores (`FPSPlayer::ProcessTarget` 86.7% to 98.8% with a volatile read of a member, a
    stand-in the volatile audit removed). `*(int *)&f = *(int *)&g` is the original's int copy of a float.
  - **Bitfield stores.** They are emitted in source order, and merged masks depend on what lies
    between them. Read the order from the original's `(x ^ v) & mask ^ x` runs.
    `Temp = cond; Field = Temp;` locals moved register allocation towards the original
    (`GameSystem::InterpretPad` 87.6% to 91.6%).
  - **Missing initialisations.** Counting the original's zero-store runs against ours found
    locals our source never initialised. In `LoadingScreenLoop_New` that was a logic fix and
    an exact frame (73.2% to 82.1%). In NewStatus a missing flag reset and an alpha of 128, not
    255, were logic fixes.
  - **Inline accessors from the PS2 dump.** Getters such as `getSource`/`getTarget`/`getDist2`
    used at call sites give the original's by-value argument temporaries (a frame 0x10 short:
    `GjkSimplex::penDepth` 80.5% to 87.7%, frame exact).
  - **Loop top tests.** `if (p) { i = p; ... }` keeps a loop's top test where
    `i = p; if (i)` lets MSVC rotate it away (`eduiMenuRender` 96.1% to 99.65%).
  - **Fresh locals.** Give a reused float local's new value its own local
    (`GUIMaker::DrawChar` 97.4% to 99.6%).
  - **Comparisons.** `test ah, 0x41; jne` is `x > y`; `!(x <= y)` gives the jnp form and
    differs for NaN. Write the form the original's flag test shows, which sometimes fixes NaN
    handling too.
  - **Dead ends.**
    - Float operand order in a product or sum (MSVC canonicalises).
    - Slot numbering (it follows reference counts, not declaration order).
    - A compare of a value with a copy of itself (MSVC folds every source form tried;
      `ProcessTarget`'s last block).
    - `tools/permute.py` at 97%+.
    - Never put a helper between a `// FUNCTION` annotation and its function: the helper
      takes over the annotation.

- **Long-haul passes (2 hours on one function, 2026-12-03).** `GameSystem::Process` went from
  77.3% to 98.6% (reccmp effective), `FPSPlayer::ProcessMove` from 86.4% to 86.9%, and
  `WeaponManager::ProcessBullets` from 59.4% to 63.5%.
  - **A frame 4 or 8 bytes short can be one array element the original keeps in memory.**
    Taking the address of just that element (`int *p = &MaxMem[2]; *p = ...`) gives it a
    slot, while the other elements stay in registers. Ghidra shows it as the only stack local
    among register variables. This took `GameSystem::Process` from 86.9% to 94.0%.
  - **A frame 0x10 short can be a stage copy.** `Temp = -*Mz; RayDir = Temp;` through a local
    declared earlier makes one more 16-byte copy and temporary than `VuVec NegZ = -*Mz;` at
    the point of use (`ProcessBullets`).
  - **Matching the frame size isn't enough.** Slot order follows reference counts. Count the
    original's references per local before moving declarations. A dummy local that only fills
    the frame scored a little higher but kept the wrong layout.
  - **Judge structure with a slot-blind diff.** While slot numbering differs, the raw score can
    fall as the structure improves. Mask `[esp+N]` and, where a pair is swapped, swap ebx and
    edi in ours, then diff. Both workers wrote one; a copy is `build/scratch/norm-diff.py`.
  - **A hoisted read changes register weights.** In `ProcessMove`, hoisting
    `Bits = *((unsigned *)GPad + 0xf)` above a branch flipped GPad and two other webs between
    ebx and edi across the whole function. The original reads it after the `je`, so the read
    goes inside the condition: `(Bits = ...) & 8`. Interfering webs take opposite registers,
    so a swapped pair is one flip, not several.
  - **Early loads mean early reads.** An original that loads a member before a conditional
    (`mov ecx,[esi+0xe0]; mov edx,[ecx+0xcc]` ahead of an unrelated `cmp`) read it into a
    local in the source.
  - **A count-down loop over an incrementing pointer comes from a plain `for`.** Our guard plus
    `do`/`while` kept `i` counting up.
  - **Zero stores take the most recent zero register.** Placed after a `memset`, they reuse
    eax from the `rep stosd`.
  - **A value kept in a callee-saved register across a call is a local read once**
    (`int Count = MasksFound[i];`).
  - **A CSE'd pointer flips the SIB base and index.** Name it as a local (`la`) and the
    `[ebx+eax]` order matches.
  - **Two shared temps reproduce a max's load, cmp, mov shape.** `MaxA = a; MaxB = b; M = MaxA;
    if (MaxA <= MaxB) M = MaxB;`. Writing `M = a; if (M <= b)` loads `a` straight into M.
  - **`permute.py`'s bracket moves re-associate float sums.** They are not behaviour-safe:
    check any gain it reports before applying it.
  - **Line vertices are stored one vertex at a time.** For `NUVTX_TC1 p[2]` lines the original
    writes p[0]'s xyz, then p[0].diffuse, then p[1]'s xyz, then p[1].diffuse. Both diffuse
    stores last scored 72-91%; per-vertex order made `edppDrawCursor` and `edpartDrawCursor`
    exact. A diff offset off by exactly 0x24 (sizeof NUVTX_TC1) means the other vertex.
  - **Branch polarity.** Where the original jumps (`je`) over a block whose code sits after
    the other arm, the source has the `!= 0` arm first. Swapping three
    `if (copy_mode == 0) {A} else {B}` took `edpartDrawCursor` from 73.7% to 94.5%.
  - **No Ghidra function at the address.** A read-only headless script that runs
    `disassemble(addr); createFunction(addr, name)` before decompiling gives at least a
    skeleton.
  - **Strings shared between files get one `// STRING:` annotation.** A second copy fails
    dupcheck and the merge.
  - **Check for compiler unrolling before hand-unrolling.** MSVC 7.1 unrolls constant-trip
    loops itself (25 as 5x5). In `Profile::CalcGameCompletion` only the tail was unrolled by
    hand: a term then its check per element, each added with its own `faddp`.
  - **An inlined helper reads its globals at the top.** Declaring
    `numLevels = Game.LevelsAvailable->NumLevelsAvail` before the helper's tests gave the
    original's hoisted load and frame (55.7% to 75%).
  - **A row-pointer compare against row N's base is `Y <= N`.**
  - **A constant hoisted into a register needs two counted uses.** In
    `CalcGamePendingCompletion`, two dummy stores of 1 reproduced the original's `mov ebx,1;
    push ebx`, and one did not. The real two uses there are still unknown.
  - **Lost tail merges cost whole points.** If ours jumps to a shared epilogue where the
    original has its own epilogue with a store scheduled between the pops, the original's
    two tails differed. One lost merge shifts every later address through loop-head
    alignment padding. Giving the arm its own return and a pointer-local copy
    (`ip = &arr[i].p; tgt = *ip;`, the original's `lea; mov edx,ecx` shape) took
    `AIMoveToDestination` from 86.9% to 91.2%. Its many paired register differences were not a
    register flip: a diff that maps eax/ecx/edx to one name showed tail merges and store order.
  - **Locals per case block.** Slot order follows reference counts within each case when the
    original's cases had their own locals. Declaring the float locals inside each `case`
    took `LevelManager::CollideWithContextMovement` from 97.9% to 99.2%; a fresh local for a
    reused one's second purpose added 0.5.
  - **`static` globals can be reordered past stores.** MSVC may hoist a load of a `static`
    global that is never address-taken above a byte store; a non-static global may alias the
    store, so the load stays after it. `SetOverrides`' `DefaultLocalPath` was `static` in ours
    and plain in the original (99.83% to 99.91%).
  - **A flag kept in memory while 0/1/-1 sit in registers** (`FPSPlayer::ProcessDeath`): the
    original's flag shares a slot with an inline's parameter, so it may have been an inline's
    parameter or local. Pointer, reference, array and struct wrappers don't force a local into
    memory, and `volatile` or an inline wrapper around a constant-count loop stops the
    unrolling.
  - **`/FAs` settles frame questions.** Compiling the file with `/FAs` lists every local with
    its ebp offset and shows which block-scoped locals share slots
    (`build/scratch/cod-fas.py`). In `WeaponManager::FireBullet` it showed the 0x60-byte
    `RayResult` flush at the top of the frame and the extra 0x10 below it.
  - **A frame 0x10 long can be an FPU copy's temp.** A float-typed 16-byte copy compiles to
    `fld/fst` of x and int moves of y, z, w. With x live on the FPU across a loop edge, it
    needs a 16-byte temp. Copying through a 4-int struct at the loop edge
    (`*(IntVec4 *)&Pos = *(IntVec4 *)&HitPos`) removed it, and the frame matched
    (`FireBullet` 58.8% to 66.8%). Int-struct copies also change which webs get registers:
    there, HitTarget got ebx as in the original, but the zero register moved from edx to esi.
  - **Read `this` registers at member calls.** At the original's `mov ecx,ebx; call
    VuVec::operator-()` ebx held RayDir, while ours negated `Mtx.m[1]`, a logic bug that
    Ghidra's output hides.
  - **A PS2 local pair is two variables.** The prototype's `Best` and `Time` in
    `TargetManager::FindBestTarget` are separate: with one variable the min-search kept the
    minimum in memory, where the original keeps it on the x87 stack (58.3% to 61.5%).
  - **Block-scope per-loop float temporaries.** Declared at function scope, the `Fabs*` and
    `Dist2DY` set of two loops cost 0x10 of frame; inside the loop bodies MSVC shares their
    slots (frame matched, 61.5% to 63.7%).
  - **A block-local pointer gets the register.** With a function-scope `Target`, ours spilled
    it and gave ebx to the loop index. Declared in the for body, Target took ebx and `i` went
    to memory, as in the original (64.2% to 66.0%).
  - **Leave loop-invariant divisions to the compiler.** `1.0f / W` inside the loop is hoisted
    into the preheader after the loop guard. An explicit `Inv` local plus an
    `if (n > 0)` wrapper gave a second guard and another preheader.
  - **An unconditional statement at a merge stops jump threading.** A branch that sets
    `LookPriority = 0` and jumps into a later `if (LookPriority > 0)` was threaded in ours.
    The original reads `Look2DY = arr[i]` at the merge before the test, so nothing is
    threaded.
  - **A value used twice on the x87 stack needs a named temp.** `Half = 0.5f * LP` added to
    two sums is CSE'd; `0.5f * LP` written twice in different operand orders is not.
  - **x87 compare polarity.** `fcom; test ah,0x41; jnp` is `x <= y` (ours had `<`, a logic fix
    in `FindBestTarget` for `Look2DY` exactly 0); `test ah,0x41; jne` is `if (x > y)` or
    `if (!(x > y)) break`. `(Flags & 0x80) != 0` gives `test al,al; js`, and
    `(char)Flags < 0` gives `jl`.
  - **Read per-inline temporaries' types from their stride.** `DrawDebugDraw`'s inlined
    draw helpers leave runs of locals at a fixed spacing: 18 two-dimensional vectors 0xc
    apart (`NUVEC`), beside 16-byte camera cells (`VuVec`). One `VuVec` where the run is
    `NUVEC` cost 0x10 of frame, and one `NUVEC` inside the 16-byte run cost 0x10 the other
    way. Count the original's contiguous locals by their offset deltas.
  - **Brute-force a block's field-read order.** The scheduler moves loads, so Ghidra's order
    is a weak guide. Writing every order of a record's 3-5 reads as `permute.py --try`
    variants takes seconds (`DrawDebugDraw`, per record type). Re-run it after each
    structural change: the best order moved once a pointer local was hoisted.
  - **An expression used twice around a call can be a named local.** The original keeping
    `sar ebx,1` in ebx across a loop setup while the operands sit on the stack was
    `int Half = Ang >> 1;`, used in `Ay - Half` and `Step - Half + Ay`. That one local took
    `DrawDebugDraw` from 72.0% to 98.9%.
  - **Don't add marker globals for a loop bound one past an array.** reccmp names it after
    whatever follows the array in each build; `tools/offsetmatch.py` counts it (`Lines+0x60
    [past the end]`). A worker's `static int LinesEnd = 1` at the original's padding
    (0 there) got 100% from reccmp but was a made-up global, and was dropped.
  - **Read the whole diff for differing expressions, not only pushdiff's flags.**
    `LoadingScreenLoop_New` had a real logic bug pushdiff did not flag: ours passed
    `(int)LegoSpeed` where the original computes `fld FRAMETIME; fmul [LegoSpeed]` before
    `_ftol2`. Its one flagged argument (`push edi` against `push 1`) was a constant-1 web in
    edi, a naming artefact. Check a flagged register push for a constant web before calling it
    a bug.
  - **Match the compare constant, not just its meaning.** MSVC keeps `x <= -1` as `cmp -1;
    jle` and `x < 0` as `cmp 0; jl`.
  - **The order of two reads from one struct sets the load order.** Swapping two
    `Game.X->arr[i]` reads to the original's order gained a point
    (`LoadingScreenLoop_New`), through slot and register effects downstream.
  - **A constant 1 pinned in a callee-saved register.** MSVC value-numbers every later 1 onto
    the first `mov edi,1` of a `Done = AllClosed = 1` in a loop-heavy function, giving
    `push edi` and `mov edi,1; jmp` join fixes. No source form tried stopped it.
  - **Cross-jumping hides per-site schedules.** MSVC merges identical tails of 21 bytes or
    more. `FPSPlayer::Initialise`'s three matrix-copy sites became one in ours because ours
    hoisted `push 0; push &Mtx` above each `rep movsd`, so all three ended in the same 24
    bytes; the original's sites schedule the pushes differently and stay separate. The fix
    was the ladder's shape: an if/else with the shared default arm last, rather than gotos
    to a label mid-chain (76.4% to 80.8%). Loading the global into a local before its null
    test (`Level = G; if (Level)`) then gave the original's edi (+2).
  - **A 16-dword copy as unrolled movs is four row copies.** `*(VuVec *)M.m[i] = *(VuVec
    *)T.m[i]` per row matches the original's 16 movs; a whole-`VuMtx` assignment is
    `rep movsd` (`FPSPlayer::Initialise` 82.7% to 87.4%).
  - **`x ? "a" : "b"` as a call argument selects into a register.** The original's
    push-per-arm shape is one call per arm, with the arms in the order its `je` falls
    through.
  - **A float compare of a value against itself is an inlined clamp.** `fild [m]; fst [t];
    fld [t]; fcomp [t]; test ah,0x41; jne` before a store is `float h = (float)m; if (h >
    (float)m) h = (float)m;` with the second conversion CSE'd: the top of an inlined
    `SetHealth`, not a NaN guard.
  - **Ghidra's mid-function `pfVarN` are real pointer locals.** `TerrainCharacter::Move`
    addresses `TargetMove`, `Upwards` and `Velocity` through registers in the original; named
    pointer locals (`VuVec *tm = &TargetMove;`) re-taken at the top of each section took it
    from 45.5% to 51.8%. A pointer assigned only inside one branch is folded back to
    `[esi+disp]`; a separate pointer for a later section (`up2`) splits the web and frees
    the register, as the original's does.
  - **`const T &r = call()` copies the returned temporary; `T r = call();` doesn't.** The value
    form builds it in place in the call's return slot (`ClosestPoint`, +0.8).
  - **An address-taken function-scope float pins its own slot for the whole function.**
    Block-scoped, such floats overlay others by lifetime. A frame 0x10 long with a 12-byte
    hole between 16-byte groups meant two dword slot groups too many; scoping `Dot` and
    `UpVel` per block restored the frame. Count the original's dword slots against the
    `/FAs` equates printed before the PROC.
  - **Compare direction picks the `fcom` form.** `x > y` gives `fcom [y]; test ah,0x41; jne`;
    `y < x` gives `fld [y]; fcomp st(1); test ah,5; jp`.
  - **`add reg,0x30` then `[reg+4]`, `[reg+8]` is a pointer to a matrix row.**
    `float *p = &X->Mtx->m[3][0];` gives the original's shape; member offsets straight off
    the matrix pointer fold into `[reg+0x34]` (`ProcessBullets`, two sites).
  - **While the slot order is wrong, raw score and structure can move apart.**
    `ProcessBullets`' NegZ stage copy gives the original's frame and its two-stage copy, but
    the raw score falls from 63.5% to 60.7% while the slot-blind diff improves (306 to 288
    lines). Keep such variants (`build/scratch/WeaponManager.ProcessBullets.negz2.cpp`) for
    when the layout is solved. Strip trailing whitespace before a slot-blind diff, or
    source-line annotations inflate it.
  - **A PS2 `slti i,N` loop with N copies on the PC was unrolled by MSVC.** In
    `CalcGamePendingCompletion` the PS2 has a 7-trip loop; `for (i = 0; i < 7; i++)` with
    `&& i < 6` unrolls to the PC's 7 copies, folding the condition out of the last. `7 > i`,
    `i != 7`, `i <= 6` and `while` stay rolled. A rolled form can score higher while the
    shape is wrong (82.8% against 76.0% there, until the function-wide 0/1 registers are
    solved); say so in a source comment when keeping it.
  - **Stores to a parameter's home slot are the parameter.** The tail's 0/1 flag that the
    original stores at `[esp+param]` was `use_current_level` itself, not a new local.
  - **A conversion per arm.** `float cf = (float)Id;` in each arm of an if/else gives the
    original's per-arm `fild`; in the common code it gave one `fild` and a spill.
  - **A virtual call per arm.** When the original loads the vtable (`mov edx,[esi]`) inside
    each arm of a flag's branches, the source calls `Win->Activate(cond ? 1 : 0)` in each arm.
    Shared `Win`/`Flag` locals and one call after the join put the load after the join
    (`MapRoomStuff::Process` 77.3% to 79.3%). Likewise `if (x > -1) F(x, 0); else F(y, 0);`
    gives `push 0; jle; push x; jmp; push y`, where `F(x > -1 ? x : y, 0)` gives a
    conditional overwrite.
  - **`Cut = Inline();` when a 0 is stored before the last `je`.** `Cut = 0; if (Inline())
    Cut = 1;` stores it elsewhere. A forceinline function in place of a macro also moved the
    block layout (+3 points).
  - **Right grouping where MSVC won't reorder a sum.** The door dot needed
    `a + (b + c)` to give the original's z, y, x order; other sums are canonicalised, so try
    the parenthesised forms.
  - **A difference kept in a callee-saved register across a call is a named local** assigned
    where its last operand is read (`k = i - j;`, +3.2).
  - **Two block copies around calls:** take both source pointers into locals first, then copy
    (`cm = GetMtx(); dm = GetDrawMtx(); Cur = *cm; Draw = *dm;`, +1.2).
  - **Flag tests give the operand order and polarity.** `fcom` of the first-loaded value with
    `test ah,5; jp` over a return is `if (!(a < b)) return`; `test ah,0x41; jne` is
    `!(a > b)`; `test ah,1; jne` is `a >= b`. Write `!(d < *nearest)`, not `*nearest <= d`,
    where the original loads `d` first (`AISysCharacterTestPathCnx`, about ten sites). A call
    result compared against a product is stored first and the product computed after it:
    `result = Call(); if (!(r1*r1 >= result))`.
  - **Ghidra's `if` often shows the inverted condition.** Take the arm order from the
    original's fall-through: a `jp` to the second arm meant `if (z < r1) {A} else {B}`.
  - **A fully spilled int is not made by `volatile` or `&x`.** In `UpdatePartEmits` the
    original keeps `i` and `setswitchptr` wholly in memory; `volatile` adds reloads and a loop
    guard (46-50%), and `&x` through an inline is forwarded away, through a real call still
    enregistered. The `/FAs` sign of such a variable is its slot in the temporaries pass,
    before the 12-byte locals. The cause is still unknown.
  - **All orders of a small group at once.** `build/scratch/perm5.py` writes every order of 3-6
    adjacent independent stores as `permute.py --try` variants (`applyv.py` applies one); it
    gained 3-4 points on `UpdatePartEmits`' ADDPART stores. Take store order from the asm, not
    from Ghidra, which lists by address.
  - **A source temp the original lacks adds a store and reload.** `float r = NuRand...;` before
    its use; fold the call into the expression when the original keeps the result on the FPU.
  - **Slots first: one source variable per original slot.** In `edgraCalculatePage` about 170 of
    195 differing lines were `[esp+N]`. Matching the slots took it from 70% to 97.6% with
    no restructuring:
    - one variable where the original has one slot (case 1's `rand*size` and its sqrt result);
    - separate floats where it has separate slots (`r3`, `r4`);
    - no named local for a value the original keeps in a CSE temp. Case 1's `r` shared the
      count-down's slot, so it is written through `pos[j].w`.
    Make a per-slot reference table first. `tools/slots.py` reports nothing for `__chkstk`
    frames; `build/scratch/sl-chkstk.py` counts the pushes. A frame's `sub esp` is replaced by
    `mov eax,N; call __chkstk`.
  - **A struct copy against field stores picks the strength-reduced pointer's base.** The
    original's `[edi-4]` came from `pos[j].x = ..; .y = ..; .z = ..`; `*(NUVEC *)&pos[j] = ..`
    based the pointer on x (44% to 70%).
  - **A local assigned in the condition, `&& (num = X) > 0`,** gives the original's
    `mov ecx,eax` and its count-down loops. The score fell until the slots were right.
  - **`T *p = &arr[j];` first in a loop body orders the induction increments** (matrix before
    vector).
  - **Read the constant pool.** The PC build changed scatter constants from the PS2's (`1.25`,
    `0.25`, `1.2`, `1.7625`, and an angle scale of `-16384` for the PS2's `10430.378`). `fmul
    [addr]` operands that differ in the diff are worth reading as floats.
  - **A far-away struct copy can set the register rotation for the rest of a function.**
    In `Action_RoodakaMove` an eax/ecx/edx rotation that ran through the whole tail came from
    `pm = &ai->movep; pm->x = ..; pm->y = ..; pm->z = ..`. The original's `add edx,0xf0`,
    then `[edx]`, `[edx+4]`, `[edx+8]` with the loads interleaved, is `ai->movep = *(NUVEC
    *)&v`. That one copy took the function from 84.9% to 96.7%. A lead that only perturbs the
    rotation (a ternary scored 90.6% and added a null check) points at an earlier cause.
  - **No pointer local the PS2 lacks.** In `EffectsEdDrawTimeline` the original's `esi` was the
    compiler's common subexpression for `editing_vfx->key[editing_key]`. The PS2's locals have
    no `key`. Writing the expression out at every use, with no `key` local, took the blind diff
    from 26 lines to 1 and the score from 69.6% to 98.0%. Check the PS2 locals before adding a
    pointer local.
  - **Switch case order is code layout.** Put the cases in the original's code order; the jump
    table gives it (`EffectsEdDrawTimeline`: 0,1,4,5,2,3,6,7; blind diff 90 to 53). Check that
    no case falls through before moving one.
  - **An unrolled 16-dword copy is 16 `int` assignments through pointers;** a struct assignment
    gives `rep movsd`.
  - **A shared call argument assigned per arm** (`col = ..` in each arm, then one call) fixed a
    register choice that per-arm calls didn't.
  - **An unused local can change the code.** Dropping `EffectsEdDrawTimeline`'s now unused
    `VFX_KEY *key;` lowered it from 99.86% to 99.72%; it is kept with a comment.
  - **The raw score can fall while structure improves:** 79.4% to about 70% while the blind
    diff went from 90 to 26, because a size gap moves every jump. Judge by the blind diff until
    the end.
  - **MSVC canonicalises operand order** in `c + len + 1` and in `1/t` forms; rewrites of one
    expression compile identically, so don't spend variants on them.
  - **A frame short by several slots can come from one local reused for two roles.** In
    `FindAbilityTrigger` our `Num` held the aligned buffer address, a spline point count and the
    trigger-loop bound. It coalesced with the compiler's pointer temps, took their weight and
    sank to the bottom of the frame, where the original's `Num` (two references) sits at the
    top. Separate locals (`Aligned`, `NumPts`) gave the original's frame, 0x3ba4, and its whole
    slot layout at once (58% to 66%).
  - **Slot layout follows loop-weighted reference counts; declaration order has no effect.**
    The lowest address is the most referenced. Struct locals sit by weight too, so which
    holder serves which role moves the layout and the `lea`s. A `/FAs` compile of one file
    (about 11 s, `build/scratch/abtrig-frm.py`) lists every local and temp with its offset;
    map the original's slots with `listing = steady_slot - (frame + 12)`.
  - **Slot tables: `build/scratch/slt.py`.** A slot read while call arguments are pending is
    `off - pending`; the older `sl-chkstk.py` added the depth and mislabels those.
  - **`T *p = X; Member = p;` against `Member = X; p = Member;`.** The first keeps `p` in its slot,
    as the original does; the second makes later code reload the member (66% to 75%).
  - **A float the original reads from `.data` is a global, not an immediate.** `mov esi,[0x604ac8]`
    reads a 0.1f that only `FindAbilityTrigger` uses; it is a file static there.
  - **A strength-reduced pointer's bias depends on the shape of a block's copy,** not on the
    offsets used: `add ebx,0x78` against our `0x48` moved only with the word range of the
    `TargetMtx` copy. It is still unsolved; probe it with `build/scratch/abtrig-bias.sh`.
  - **A static `__inline` helper is inlined only within MSVC's budget.** In a big function some
    call sites silently stay calls: `cropToCircle2` was 195 bytes short with two `call
    NearCoord` of sixteen. Look for `call <helper>` in our listing and use `__forceinline`.
  - **Pass an inline helper's arguments directly.** A named local fed to several calls
    (`a = ..; NearCoord(a, x1)`) collapses their parameter temps into one slot and shifts the
    frame. `NearCoord(segment->coord[i].x, x1)` gives one temp per call, as the PS2's sixteen
    `a`/`b` pairs show (blind diff 784 to 199).
  - **A value selected for a jump-threaded `||` is two statements, not a ternary.**
    `if (w == 1) v = A; else if (w == -1) v = B;` before `if (w == 1 || w == -1) {..}` gives the
    original's `cmp; jne; mov; jmp; cmp; jne`; the ternary inside the arm gave a far `je`.
  - **Sibling block scopes share slots.** `float s, t` in the first loop's body share with a later
    loop's temps, and `NUVEC point` in the last loop shares with a `{ vertex2d mins, maxs; .. }`
    block above: together they gave the original's 0x88 frame.
  - **Blind diffs when frames differ.** Parameter offsets shift by the frame difference, so adjust
    them. reccmp's verbose diff elides identical regions, so disassemble both sides in full
    (`build/scratch/full-blind.py`, capstone).
  - **`permute.py --minutes 4` once the structure is right** added 11 points on a function of sixteen
    near-identical inlined tests (60.2% to 71.25%). Its moves (do-while with a guard, `for` with
    `continue`, `!(a > b)`, store order) need a behaviour review before they are kept.
  - **A member reloaded in a loop can take a register from the variable that should have it.**
    In `HitTarget`, `HitId->SubTargetOffsets[i].x` written about eleven times in a depth-2 loop
    outweighed `Start`. One element pointer per statement group (`{ VuVec *o =
    &HitId->SubTargetOffsets[i]; PA.x = o->x - Start.x; .. }`, then the same for `QA`) gave the
    original's per-group base reload and `add eax,esi`, and gave `Start` the original's edi.
  - **Store, negate in place, then multiply.** `fld; fchs; fstp` after the stores is
    `VecA.x = -VecA.x` as a statement; `rec * -(a - b)` folds the negation into the product.
  - **Vector temporaries the original keeps on the FPU are float locals:** `float px = Stop.x -
    Start.x; ..; PQSqr = pz*pz + py*py + px*px` gives `fld st(0); fmul st(1)`. A `VuVec` with an
    inline helper stores and reloads instead.
  - **A variable split can cost frame size.** A separate inner loop counter improved the registers
    but made `HitTarget`'s frame 0x10 larger. With one counter for both loops the frame was the
    original's and the score rose from 51% to 67%. Check `sub esp` after every split.
  - **Store order can regroup a float sum.** Storing `Rel` x, y, z instead of y, x, z regrouped four
    sphere-arm sums, which `tools/fgroup.py` reported DIFFERENT. Sums that don't pair at the start
    of a pass may pair later, so run fgroup on the final state too.
  - **Statement order inside a spilling macro can move the whole structure.** Putting
    `ANI_SimpleAni3PlayerV4Joint`'s `KEY6` reads in the original's order (`IBlend0`, `IValue0`,
    `IValue1`) took the blind diff from 139 lines to 47. Brute-force such a block's orders early.
  - **A dead parameter's slot can hold a new local.** The original kept the clamped joint count in
    the slot of the no-longer-used `Frame` argument and added it into the end pointer. A local
    `NJ = NumJoints; if (..) NJ = ..; END += NJ;` fixed the frame and every slot (35 lines to 12,
    98.86%).
  - **Zero-extension timing comes from the types.** `mov dx,[m]; movzx edx,dx; cmp edx,6` is an
    `unsigned short` local plus an `int` copy for the compare and index. An `unsigned int` alone
    gives `movzx edx,word ptr`, and an `unsigned short` alone gives `cmp dx,6`.
  - **Copy the PS2's pointer shape for a block of member stores.** The PS2 asm of
    `charbaseSetAnim` wrote its reset block through `cas = &i->next_state`. Our
    `i->next_state.*` had turned the flag test into a dword load CSE'd with the later
    read-modify-write. Through `cas` it became the original's `mov al,byte [..]; test al,1` and
    `and dword [..],-2` (42.7% to 87.65% with the other changes).
  - **A struct copy whose destination is reused gives `lea dst` and interleaved dword moves.**
    That happens with a second copy to the same member, or a compare through the same pointer.
    Field-wise stores never give it.
  - **`fstp [slot]; fld [slot]` between a division and a compare** is the quotient assigned to a
    float local, here `endframe = time / endframe; if (endframe < lock)`.
  - **Initialise a zero local where the PS2 does.** `next_blend_val = 0.0f` at the top of the
    function spilled a dead zero store at entry. Where the PS2's `mtc1 $zero` sits, after
    `entry = ..`, it matched (blind diff 110 to 68).
  - **A tail the original shares by `jmp`** may come out duplicated in ours. A `goto` into the first
    copy didn't fix it and made the score worse.
  - **Equal-ranked locals of one size take addresses in declaration order,** first declared
    lowest. Declaring `Min` before `Max` gave `HitTargetElectric` +7%. "Declaration order doesn't
    matter" holds only when the reference-count ranks differ.
  - **A slot's rank counts references before CSE folds them.** `NewToFi = ToFi;
    Call(NewToFi)` ranks `NewToFi` differently from `NewToFi = ToFi; Call(ToFi)`. The original's
    one load feeding both the store and the push came from reading `ToFi` at both uses (74% to
    89%).
  - **`fxch st(1); fcompp; test ah,5; jp` for `call() < a + b`** needs the call bound to a local
    first: `float d = Call(); if (d < a + b)`. Inline, MSVC commutes it to `a + b > Call()` (no
    fxch, `test ah,0x41; jne`). In `a + b > Call()` the sum is computed before the call and
    spilled, which adds a slot.
  - **An inline helper's result named in a local gets its own slot** (`Ans = AbsCopy(x); if (Ans >
    y)`); used inline, it shares the argument temp's slot.
  - **The order of in-place negations decides which component stays on the FPU.** The original
    stored `VecB.z` and kept `VecB.y` on the stack; negating x, y, z, not x, z, y, matched that
    and the slot ranking.
  - **A float sum's parentheses are behaviour; its operand order inside one `+` is not.** MSVC
    canonicalises an unparenthesised chain (every order of a flat `a+b+c+d` compiled the same in
    `IntersectBoxBox`), so explicit parentheses are what pin the shape, and a different shape can
    round differently. Keep only the grouping the original's asm computes, even when another scores
    higher: permute's 78.1% there re-bracketed two sums, and the original's grouping (76.7%) is
    what was kept. `tools/fgroup.py` leaves a sum `unpaired` when it can't tell which operand is
    which; read those from the disassembly, operand by operand (masked shapes mislead).
  - **Searching sum shapes mechanically:** enumerate the chain's trees (leaf orders times
    parenthesisations, 120 to 264 variants) into a `permute.py --try` file, about a minute
    (`build/scratch/boxbox-gen3.py`, `boxbox-gen5.py`). Filter the candidates to the original's
    association first.
  - **Inline-helper locals from separate calls share one slot** by lifetime colouring, and turn an
    int copy into an fld/fstp round trip. Function-level locals assigned together (overlapping
    lifetimes) give the original's distinct slots and int loads (`IntersectBoxBox`'s abs trio).
  - **A by-value temporary takes the slot of the next local declared after it:** `VuVec V =
    SubFwd(B, A);` declared before `VuVec T;` put the temporary in T's slot, as the original's first
    20 instructions.
  - **A flat run of early returns with one shared fail tail** (`if (!(x > 0)) return false;` ...
    `if (f < 0) return false;`) is what puts the `xor al,al` epilogue in the middle; nesting the
    success path moves it.
  - **A separate loop variable per loop** changes MSVC's induction-variable choice: the PS2 lists
    three `i` locals for `FindBestSplineKVal`, and giving the selection loop its own `j` produced
    the original's second induction variable and sum grouping (61% to 64%).
  - **A `VuVec *p = &Arr[i]` local, where the PS2 has one, reproduces the original's induction
    variables per array.** Points and SegDir behaved differently in `FindBestSplineKVal`: a pointer
    on SegDir for the KVal sum only, with `fDot` indexing directly, gave 92%; a pointer for both uses
    gave 50%.
  - **Partial vector temporaries:** float locals for x and y, with the struct kept only for the
    component the original spills (`AP.z`), reproduce "only z is spilled" and keep the frame size.
  - **MSVC regroups an unrolled loop's copies of one sum on its own:** the original's copies of
    `FindBestSplineKVal`'s sum are (y+x)+z, (y+x)+z, (y+z)+x, (y+z)+x. Write the source in the
    remainder loop's grouping; a copy that still differs is the compiler's choice, not the
    source's.
  - **A switch's case bodies in the original's layout order can be most of the score:**
    `GUI_DrawRadar` went from 38.6% to 70.5% with the cases reordered, plus an if/else for a
    choice so that `critical` is not live across it. Reorder only when every case ends in
    `break` or `return`.
  - **MSVC folds constant chains that the original computes step by step:** `1.0f/S*R` becomes
    `R/S`, and `(float)d * (1/65536.0f) * 360.0f` becomes one constant. A float local per step
    keeps the original's `fdiv`/`fmul`s, which is also what C's left-to-right order says.
    `(a*b)*c` with `b` loop-invariant gets `b*c` hoisted unless written as two statements.
  - **The PS2's local arrays for call arguments:** `GUI_DrawRadar`'s `float uv[2][2]`, filled before
    both DrawBox calls, restored 0x10 frame bytes and the original's stack copies (+11 points).
    Check the PS2 locals whenever arguments are stored to the stack and then pushed.
  - **The operand order of a commutative `fmul` between two memory operands** is MSVC's choice
    here; the source order changed nothing.
  - **A pointer to the element being written, under the PS2's name, can reshape distant code.**
    `SplineEditor::Process`'s `EdKnot *knot` turned two 3-trip loops into the original's
    pointer-walking count-down loops and removed a `mov [knotIx],0; mov reg,[knotIx]` reload in
    four unrelated blocks (28% to 49%). Look up the PS2's locals (`knot`, `j`, `hit`) before
    inventing one.
  - **`x += h` on a variable that is used later is a behaviour question, not a layout one.**
    Check what the original leaves in it: after a terrain snap, the original keeps `pos.y` at the
    terrain height and gives only the cursor `pos.y + splineHeight`, through a temporary.
  - **`v = src; v.y = 0` against `v.Set(x, 0, z)`:** the struct copy keeps `src.w`; `Set` writes
    w as 1.0. The original's stores show which one it is (here `pos.w` copied).
  - **Unparenthesised float chains in older code can be wrong too:** an `fgroup` audit found
    `CalcGamePendingCompletion`'s `(float)P * 0.2f + 1.2f + GameCompletion` compiled as
    `(P*0.2 + GC) + 1.2`. Writing C's own order explicitly, `(P*0.2f + 1.2f) + GC`, gave the
    original's grouping.
  - **A single `x = n` under `&&`/`||` gets `arr[x]` strength-reduced.** When `n` is the loop
    variable and `arr[x].f` is read in the loop, `if (a && (x == -1 || arr[n].f < arr[x].f)) x = n;`
    makes MSVC track `x*sizeof` in per-copy stack temporaries (`rtlGetFogSet`: frame 0x48 against
    0x28, an extra `ebp`, no `imul`; the "tracked pointer" listed as unsolved). Two arms, `if (x ==
    -1) x = n; else if (arr[n].f < arr[x].f) x = n;`, which MSVC cross-jumps, give the original's
    plain index and `imul` (20% to 98%). `x < 0` or a dead second arm brings the temporaries back.
  - **A stack slot loaded where a parameter's home is can be a real local spilled there:** the
    original's `fcomp [esp+0x38]` in `rtlGetFogSet` is the PS2's float `d`, the stored sum, in
    `set`'s slot. Its other x/y/r slots were MSVC's CSE temporaries, not `dx`/`dy`/`dz` locals.
    Check the PS2's locals before keeping per-axis temporaries.
  - **An unrolled loop's copies can differ in slots and sum grouping from copy to copy;** judge them
    with `fgroup`, and `build/scratch/fogset-pat.py` (with `fogset-fa.py`, `fogset-fs.sh`) classifies
    each copy's load order from /FAs output.
  - **An out-of-line `VuVec::Magnitude` call where the original is longer and has no call means
    the inline SSE macro:** `VU_MAGNITUDE` (Contact/ContactPoint.h) runs the same instructions in
    place, and fixed `CapsuleGeom::RayCast`'s frame and saved registers (42.6% to 60.9%).
  - **Vectors initialised at their use, in the original's order, with each difference in its own
    local:** reusing `C0 = C1 - C0` added a copy stage, and `Diff = C1 - C0` gave the original's
    slot shared by C0, Diff and Sum. Init and assign forms give the same code for the first
    statements but move later slots: try both per statement (`permute --try` over all 64 init or
    assign combinations of six statements took one run).
  - **A member pointer read once into a local** (`VuMtx *T = Transform`) keeps it in a register
    across statements, as the original keeps eax; through the member, inline copy temporaries
    take the register and it is reloaded.
  - **`return a > 0 && b < L;`** gives the original's int `mov eax,1` / `xor eax,eax` tail, where
    `if (..) return true; return false;` gives the byte forms.
  - **`dec reg; je; dec reg; jne` is a `switch` with cases 1 and 2;** a one-case `switch` also
    gives the dec form, where `if (x == 1)` gives `cmp` (`NuPCShaderLookup`).
  - **Ghidra's local types are hints worth trying:** `sVar3` as `short offset` raised
    `NuPCShaderLookup` 42% to 54%.
  - **A guarded do-while over an element pointer, with the count added before the loop,**
    reproduces the original's preheader (`lea esi,[el+ecx*8]; mov [slot],esi; add ecx,edi`); the
    spilled pointer can share a dead int's slot.
  - **Declaration order doesn't pick registers, statement order can:** permute's statement swap
    gave `NuPCShaderLookup`'s tangent and colour0 their registers where no declaration order did.
  - **The nufile inline cycle (NuFileSeek, NuMemFileSeek, NuDatFileSeek):** a top-level call to a
    cycle member is never inlined; a chain entered at NuFileSeek inlines DatSeek at depth 3; any
    direct reference to DatSeek or MemSeek from another function moves their out-of-line copies
    and regresses seven functions (docs/log.md:571); `#pragma inline_depth` acts only at the top
    of the file and flips the other callers. Writing a cycle member's body out by hand is the
    workable way to get the original's code where it inlined (`NuDatFileLoadBuffer`, 35% to 66%).
  - **At 30-40% with a very different frame, look for a logic bug first.** `KdTerrain::
    SqrDistanceFromPoint` (36.7%) built each quad's second triangle from the wrong vertices; with
    that and one copy form fixed it was exact in six builds. Read which array elements each
    `fld [base+reg]` loads before touching structure.
  - **A by-value helper's result declared at its use, `VuVec Min = SubFwd(P, Rad);`, costs one copy
    hop;** assigned to a pre-declared local it costs two.
  - **`fcom dword [m]; test ah,5; jp` is `if (new < old)` with the new value on the FPU**
    (`SqrDist < MinSqrDist`), not `old > new`.
  - **Copies of one struct mixing `fld/fstp` and `mov` per component** are the scheduler's choice
    under register pressure, not a source difference.
  - **An induction base that is off by a constant comes from the copy source.** MSVC's strength
    reduction bases the loop pointer on a whole-struct copy's source (source + 8). In
    `LevelManager::CollideAbilityTrigger` (62.8% to 95.5%) the original's esi was Trigger+0x38
    and ours +0x78; reading the position through a `VuVec *` local, the PS2's `LocalPos`, gave the
    original's base. Field-wise copies give no induction variable at all. `FindAbilityTrigger`'s
    0x48 against 0x78 is likely the same.
  - **Named per-term differences pin a squared distance's load order:** `dx = a.x - p.x; dy; dz;
    D = dx*dx + dy*dy + dz*dz` gave the original's x, y, z loads and (z*z + y*y) + x*x, where the
    inline chain loaded z first and summed (x*x + y*y) + z*z. Reversing the inline chain compiled
    the same, so MSVC canonicalises that form.
  - **`n++; arr[n-1] = v` strength-reduces a pointer and spills `n`;** `arr[n] = v; n++` does not.
  - **A named float for an inline result** (`FabsDist2DY = AbsCopy(Rel.y)`) stops its int temp
    coalescing with other temps; a value the original reads twice (`|x|`) needs its own local.
    A block-scoped float for one of a variable's two uses can share the slot the original shares.
  - **`<=` and `!(>)` differ on NaN, and the asm says which:** `fcomp c; test ah,0x41; jne skip` is
    `if (D > c) { ... }`, which sends NaN to the skip side; `if (D <= c) { take; }` compiles to `jnp`
    and sends NaN the other way. Pick the form whose jump the original has, as behaviour.
  - **Re-test separate loop variables after every other change:** a tie between two equally used
    slots flipped once the rest of the frame lined up (+4.5 points in one build).
  - **A flat early-return rewrite of nested logic can be right and still score 48%.**
    `GetManifoldTriangleEllipse` (47.8% to exact in about an hour) had the right behaviour as
    early returns; the original nests everything under one test (`jnp` past the whole body).
    Restructuring to the nesting gave +20 points before any detail.
  - **A two-hop copy needs a named local with a real use.** `VuVec AB = SubFwd(..)` used only by
    a plain copy collapses to one hop; for the original's r -> AB -> copy, declare the copy and
    assign `ABc = AB;` (operator=) right before the call that takes it. A copy made only for one
    call argument appears after the other arguments are computed, its last word stored after the
    pushes begin.
  - **Locals declared with initialisers inside a block can share a dead earlier local's slot;**
    declared at the function top and assigned in the block, they get their own, as the original's.
  - **A repeated textual reciprocal is CSE'd and its last use pops it** (`fmul [mem]`); a named
    `float Inv` keeps it one statement longer (`fld; fmul st(1); fstp; fstp st(0)`). The
    `fld 1.0; fdiv` sits where the source computes it.
  - **A register reused for a load after an allocation's null test means the load is inside the
    test:** split `new T(args)` into `operator new(sizeof)`, `if (Mem)`, the read, then placement
    new. A read written before the `new` is hoisted into a callee-saved register.
  - **A PS2 local block repeated per call site (`vmtx; p2; p1` twice) marks an inlined static helper.**
    In `edrtlDrawLight` (38.9% to 71.4%) it was `RndrDebugLine(NULL, p)` from stded.c. The original
    keeps the helper's vector copies as stores because the helper takes their address in a branch
    that `mtx == NULL` later removes; writing the body with `NUMTX *mtx = NULL;` and the dead
    `if (mtx)` transform kept them and fixed the frame (0x48 to 0x74). Plain copies are dropped.
  - **A VuVec assignment copies 16 bytes and reads past a 12-byte position;** the original's three
    dword moves are a NUVEC copy, `*(NUVEC *)&v = src`. In `GlobalCharacterRender` (61.8% to 95.6%)
    the lighter copy also lowered the creature pointer's use count so it spilled as the original's
    does, and every callee-saved register then matched. When a parameter is spilled in the original
    and not in ours, reduce its uses rather than reorder other locals.
  - **An unused PS2 local can be real:** `layerbits = X` written inside the call argument gave the
    original's `mov eax,-1; shr` where the inline constant gave `or edx,-1`.
  - **A call the original makes in a shared tail is one call statement per arm:** MSVC's cross-jump
    merges the common suffix (`ProcessFaceOn3D`, 56.1% to 84.3%). A narrowing result goes into a
    `short` local, the dependent read after the join.
  - **Identical source arms merge in ours where the original kept two copies:** the shortfall shows
    as size (867 against 980 bytes) and shifted addresses in every later hunk. Not solved without a
    made-up store; the two copies differ only in a register.
  - **A toggled buffer index can turn into pointer induction variables:** in `GenBezierPoints`
    (37.6% to 46.4%) `b ^= 1` before the call made MSVC strength-reduce `b*0x30` (extra slots, frame
    0x98); toggling at the end of the body with the buffers as `pnts[b ^ 1]` and `pnts[b]` avoided it.
    The original toggles early, so this is a workaround, not the original's form.
  - **The induction base also moves with the copy form:** `FindAbilityTrigger` got the original's
    base (+0x78) from a whole-struct `TargetMtx = Mtx`, not from field-wise copies (+0x48).
  - **Float sums, from the sweep of the 1024 uncounted functions** (189 DIFFERENT of 774 paired sums,
    16 functions fixed):
    - Explicit parentheses pin a sum; source term order inside an unparenthesised chain doesn't.
      Write the original's tree, read from its asm, and check with fgroup.
    - Fixing one sum can regroup others in the same function (`MulMtx`): iterate build and fgroup
      to a fixpoint.
    - Parenthesising C's order is not always right: in `HingeJoint` the unparenthesised `R1.z`
      already compiled to the original's grouping, and C's order broke it.
    - fgroup pairs sums by their actual operands, so a paired SAME is real. An unpaired sum needs
      its leaves named on both sides (frame offset to variable, base + offset to field). A masked
      shape cannot tell `(z*z + x*x) + y*y` from `(y*y + z*z) + x*x` (`GenSplineAlreadyClosed`).
    - A sum that disappears from fgroup's output after a fix is either in an unchanged stretch
      (identical to the original) or cut at the diff's edge; check which.
    - Matrix products can be fixed mechanically: map the original tree's `[reg+off]` leaves to the
      source terms by offset and rebuild each line (`build/scratch/fgsweep/mtxfix.py`).
    - Locals that look like scheduling hacks (`float x, y, z; R = x + y + z` in the `MtxMul` copies)
      can hold the rest of the function together; inlining them cost 32 points for two sums.
  - **A call whose result gets a field copied: through a temp.** `Call(m, ..)->x = m->x` lets MSVC
    keep `m` in a free callee-saved register across the call; the original reloads it after.
    `v = Call(m, ..); v->x = m->x;` gave the reload (`Creature::UpdateGlass`, 51.6% to 82.0%, +25
    points from this alone).
  - **Reading a branch's NaN arm from the test bits:** after `fcomp c; fnstsw; test ah,0x41`, `jne X`
    jumps on less, equal or NaN (so the fall-through is `a > c`), and `jp X` jumps on greater or NaN
    (so X is the else of `if (a <= c)`). `c < a` loads the constant first and tests `ah,5`; it is not
    the same code as `a > c`.
  - **A function at 46% can be all block layout** (`AIPathCnxControlSysUpdate`, 46.2% to exact, no
    logic change):
    - A chain whose null arms sit after the `ret` is `if (p != NULL) {..} else if (q != NULL) ..`;
      the `p == NULL` first form puts the next arm inline.
    - A `goto` target reached from a conditional is laid out right after it, so the test's polarity
      picks the inline block: `if (bit != 0) goto on; goto off;` and `if (bit == 0) goto off;` swap the
      on and off blocks.
    - Two copies of a clamp-and-convert in the original (each with its own `_ftol2`) are two source
      copies with no shared label; a shared `calc:` label lets MSVC merge the calls.
    - A Ghidra `joined_r0x...` label across two arms can be a compare MSVC duplicated into both
      predecessors, not a shared source block.
    - An `int on` flag with `if (on) {ON} else {OFF}` over the chain hoisted a mask and moved the
      chain: a trap here.
  - **Register parameters of a static function: the rule** (2026-12-04, from minimal reproductions
    under `build/scratch/rp/`; `tools/regparam.py ADDR` prints the original's and our register
    parameters and each caller's setup, `--scan` lists every function where they differ).
    The `--scan` rows are leads, not findings: after the padding fix 26 rows remain, and in the first round 46
    of 48 were analysis artifacts (a saved register whose pops the CFG missed, a misread callee
    propagated to its callers). Before acting, check that ours is `static` with register parameters
    in its `/FAs` header and that the original's prologue does not `push` the register. The real lead
    of that round: `DisplayListPrintItems`, where writing the id test in the original's shape
    (`item->id - 1 == 0`, movzx/dec/jne) gave the original's convention and made its caller
    `NuDisplayListDrawRenderScene` exact: a compare's shape, through its temporaries, can move a
    parameter's register.
    The convention is the callee's own register allocation at its entry, decided when the callee is
    compiled; the callers only follow (`CalculateIntersection` went 46.7% to 70.4% untouched once its
    callee's choice was right). It explains the scattered observations elsewhere in this file
    ("try the parameter orders" for `MtxAdd` and `clipExtents`, the `/GS` early loads, "only if the
    callee keeps it in eax/ecx/edx/ebx, not ebp", `instNuGCutCamSysUpdate`'s loop bound, a helper made
    `static`), which stay as evidence:
    - **A parameter the callee keeps in a callee-saved register arrives in that register** (`esi`,
      `edi`, `ebx`), and the callee then neither saves nor writes it. **Never `ebp`**: the parameter
      that lands in `ebp` is a stack parameter loaded in the prologue (`mov ebp, [esp+N]`).
    - **If the callee reuses that register for anything else** (a temporary after the parameter's
      last use is enough), it must save it, and the parameter arrives in a free scratch register and
      is copied in the prologue (`push ebx; mov ebx, eax`), or on the stack. So a late expression
      that borrows a register changes the convention.
    - **A parameter used only before the first call arrives in `eax`, `ecx` or `edx`**, where the
      expression temporaries of the entry block leave one free (four pointers summed in one
      expression got two; `fB`'s six got three).
    - **Callee-saved registers go out by weight, `esi`, `edi`, `ebx`, then `ebp`**, to parameters,
      locals and hoisted constants alike. The weight is the number of references as written, before
      CSE (the same field read twice counts twice, and so does a store to an address-taken local;
      unused locals and overwritten dead stores don't count). **A reference under a condition weighs
      half per branch it sits behind**, whatever the syntax (`&&` chain, nested `if`, early
      `return`), and nothing at all behind five or six (a use behind four branches still broke a
      tie, behind five it didn't). **A tie goes to the parameter declared later**; the order of use
      doesn't matter.
    - So when the original and ours swap two parameters between `ebx` and `ebp` (or a register and
      the stack), compare their weights: a real extra reference, one branch more or less in front of
      a use, or the declaration order of two tied parameters decides it. Take the declaration order
      from the PS2 prototype: MIPS passes the first eight arguments in `a0`-`a3` and `t0`-`t3` in
      declaration order, so `orig/ps2proto/stdump` records the source's order for register
      parameters too. Don't reorder a signature against it.
    - `CalculateRightIntersection`: `cnx3to2` (two references) and `node1` (`r`, `&p`, and `p.y`
      behind the five-condition chain) are tied; `node1` is declared later and takes `ebx`. The
      original has `cnx3to2` in `ebx`. Declaring `cnx3to2` after `node1` gives the original's
      convention with no extra reference and keeps the caller exact, but the PS2 prototype declares
      `cnx3to2` third (`a2`) and `node1` sixth (`t1`), so the original's source breaks the tie by
      weight instead: a use of `node1` behind one more branch, or a sixth condition in the chain,
      also flips it. The reordered candidate with `d = cnx3to2->xzdist;` read after `start3to2.x`
      put the 3-side stores in the original's order but scored 66.7% against 89.7% for the
      committed dead store of `t` (`build/scratch/rp/cri-candidate.patch`); the dead store stays
      until the original's weight difference is found.
      **Exception, round 56 (Chris's decision, 2026-12-17):** the reordered signature (cnx3to2 sixth)
      is merged in place of the dead store: 91.8%, the caller still exact, the 3-side stores in the
      original's order. It goes against the rule above and the PS2's a2. The weight difference in the
      original is still unfound; if it turns up, restore the PS2's order.
    - Not explained: `AIScriptCheckReferenceScripts` (the original gives `ebx` to `ai`, a register
      parameter; ours hoists the constant 1 into `ebx` and leaves `ai` on the stack; moving `ai` in
      the declaration changes nothing, so it is not a tie), and loop weights (not measured).
  - **Tail merging of two arms' last store:** where the original jumps from one arm into the other's
    final store, end both arms with the same statement (`CalculateIntersection`'s `ang3to2`).
  - **A pointer stepped beside an index: write it at its use** (`Mask = &Masks[Sel]`). MSVC
    strength-reduces it with one hoisted `Count*12` shared by the wrap-around add and subtract, as
    the original does. An explicit `Mask += Count` and `Mask -= Count` costs an `imul`
    (`CShopRoom::Render` 27.5% to 56.8%).
  - **PS2 locals that look redundant are real variables:** `selection` beside `Sel`
    (`Sel = selection - 3`, the original's `lea ebx,[eax-3]`) moved the callee-saved registers and
    added 18 points.
  - **`a >= b` gives `cmp a,b; jl`, `b <= a` gives `cmp b,a; jg`:** compare operand order is free
    for integers and scores.
  - **An `= 0` at the declaration of a local whose zero the compiler hoists changes which variable
    gets ebx** (`Action_SetHealth`). permute.py scores `volatile` bodies wrongly: confirm with a build.
  - **A static helper the original inlines at one call and calls at another is one `static __inline`
    function** (`BoxesOverlap` 0x4a8e80 in `AddTerrSegmentsFromSpline`, 41.7% to 84.1%): with /Ob1
    MSVC inlines it per call site and keeps the out-of-line copy. A `__forceinline` duplicate scores
    the same but is not the original's source. The inlined helper's pointer arguments are why the
    original computes `&SegMax[i]` and `&SegMin[i]` once and tests through them.
  - **A second pointer local for another use of the same array** (`q = &Points[i + 1]` beside
    `p = &Points[i]`) changes strength reduction: the induction variable's base follows each
    pointer's own elements (`FindBestSplineKVal3d`, 61% to 89%).
  - **Write the index store first in each arm** when every arm ends with `BestIndx = i` after its K
    store: otherwise MSVC merges the common store into a shared tail the original doesn't have.
  - **A flat squared sum over CSE'd loads squares the last-loaded value first:** `z*z + y*y + x*x`
    on `SegDir[i]` compiled as `(x*x + y*y) + z*z`. Named `x`, `y`, `z` float locals read first and
    then `sz*sz + sy*sy + sx*sx` gave the original's `(z*z + y*y) + x*x` (a behaviour fix in
    `FindBestSplineKVal3d`).
  - **A shared w copied as an int through one local** reproduces the original's single merged w store
    after two arms (`GenSplineGetDirMtx`); a float local goes through the x87 and scores lower.
  - **`LastSeg = p; p++; N++;`** gives the original's global counter loaded early and incremented
    late; the order of the increments decides it.
  - **Testing the negative case first** gave `Action_Idle`'s inline arm with its own epilogue
    (`jge` over it), where the positive-first form tail-merged the return.
  - **Float sweep 2 (support.cpp, terrchar.cpp; 23 of 24 sums fixed by parentheses alone):**
    - MSVC regroups an unparenthesised flat chain even when it is in C order
      (`TerrainCharacter::ProcessBegin`'s C-order chain compiled as `(z + y) + x`); writing the
      parentheses C already implies pins the tree.
    - A tree that left-grouping parentheses don't reach can often be written `a + (b + c)`: for the
      original's `(z + y) + x`, `x + (y + z)` is the same value (one `+`'s operands swapped) and MSVC
      keeps it, where `(z + y) + x` written out was regrouped back (`GenerateCollSpline`,
      `FindBestSplineKVal`'s AlongZ sum).
    - Sums in one statement interact: fixing one dot product in `A*AlongX - B*AlongZ` regrouped the
      other. Enumerate the forms per sum (6 orders times 2 bracketings) with a build-and-fgroup
      script, about 20 s a try, and re-check the whole function.
  - **Float sweep 2, engine and game (18 of 21 functions):**
    - The original's tree is sometimes C's left-to-right order (which MSVC regrouped in ours:
      `Camera::CalcPlayerCamera`, `CollideWithContextCamera`, `PCStencilPols`), sometimes C's order
      reversed (`NuCameraClipTestExtentsAxisAligned`). Write whichever tree the asm shows.
    - An inline `.Dot` can be regrouped differently at each call site in one function
      (`WaterArc::Process`); write the sums out and re-run fgroup for all sites together.
    - Products are trees too: `dp*dp*dp*dp` is `((dp*dp)*dp)*dp`, the original squares twice,
      `(dp*dp)*(dp*dp)`; `(w * 0.625f) * sizew` against MSVC's `(w*sizew)*0.625`.
    - The four `MtxMul` copies: `x + y + z` of local products stays regrouped whatever the
      declaration order; `x = ..; y = ..; R = (x + y) + <third product>` pins it (and changing R20
      regrouped R22, so re-check the whole function).
    - A DIFFERENT compare with a constant on one side is often only the compare's side (`a < b`
      against `b > a`); swap the written side.
  - **NaN arms hide next to sums.** `NuRndrSetSpecularLight` had three compares sending NaN to the
    other arm: `if (!(len <= FLT_MIN))` where the original's `test ah,0x41; jne` to the else arm is
    `if (len > FLT_MIN)`, and two sign tests where the original's `test ah,1; jne` to the minus
    arm is `if (S >= 0.0f) {plus} else {minus}`, plus arm first. Check every compare's jump, not
    only the sums.
  - **Unrolled copies:** before calling an odd copy MSVC's choice, check whether the original's
    copies agree among themselves. `FindNearestRTL`'s all group `(x + y) + z`, so explicit
    parentheses fixed our odd copy (at the cost of the original's z, y, x load order: the value
    first); `rtlGetFogSet`'s own copies differ, so no single source form fits (class B).
  - **Two terms in locals, the third in the accumulator:** `d = x diff; d = (d*d + dy*dy) + dz*dz;`
    gave `rtlApplySetScaleLoop` both the original's grouping and the x temporary in d's slot.
  - **Float sweep 2, DynoSDK (17 functions, 59 of 65 sums):**
    - A pin on one sum can regroup its siblings in a run of statements: `ConvexMesh::GetMinMax`
      needed all three `Rad` sums pinned (also `AddRotated`, `ConvexMesh::Render`, the `WorldFace`
      sums). Pin the whole trio and read fgroup's breakdown line.
    - For a 3-term sum whose first fix regroups a neighbour, try the six plain orders, then
      `a + (b + c)` forms: `HingeJoint::AddConstraints` took `y + (z + x)` for the original's
      `(x + z) + y`, where `(x + z) + y` written out regrouped `C[4]`.
    - A product with a reciprocal: `(-1 - R) * vn * (1 / den)` was regrouped to
      `(recip * a) * vn`; `k = (-1 - R) * vn; ... k * (1 / den)` gives the original's
      `recip * ((-1 - R) * vn)`, with k kept in a register in both builds (check for a spill).
    - A running total joined mid-chain needs every partial sum nested
      (`DynoScene::SolveConstraints`' `RelVel`); otherwise it is regrouped as `RelVel + (rest)`.
    - fgroup's slot map can pair unrelated slots: a `mapped` DIFFERENT whose trees are equal as text
      under register renaming is a mapping question (`GetManifoldCapsuleCapsule`, 0x5a48b8).
  - **NaN arms: `tools/nanarm.py`.** Over the 1024 uncounted functions it judged 2547 compares,
    60 DIFFERENT in 24 functions (52 NaN only, 8 `<` against `<=`); over the 5622 exact
    functions, 0 DIFFERENT. The commonest real difference: `!(a >= b)`, or an if/else written
    inverted, where the original has `a < b` (`test ah,1` against `test ah,5`). Its partition table
    (docstring) gives the C condition for each jump form.
  - **The NaN-arm sweep (21 functions, 2026-12-04).** Write the condition whose true-set is the
    arm's outcomes: after `test ah,5`, `jp` to an arm means `!(a < b)`; after `test ah,1`, `jne`
    means `!(a >= b)`; after `test ah,0x41`, `jne` means `!(a > b)` and `je` means `a > b` goes the
    other way. Keep the original's compare side: `0.0f > tt` for `tt < 0.0f` makes MSVC reverse the
    compare's operands, which fgroup then reports as DIFFERENT sums. A `?:` min or max decides which
    operand wins on EQ and NaN: for `jp` on EQ, GT, NaN write `a < b ? a : b`. Check every unrolled
    copy and the tail loop before calling a function class B (`Island::Sweep`'s six all agreed).
    When the two builds keep two pointers in exchanged registers, nanarm's text pairing reports
    reversed-operand DIFFERENTs: read those by hand. Four functions lost score for the original's
    arm (`VFX_UpdateSystems` 53.6% to 44.7%: the fade min evaluates the call first, as the original
    does at 0x4cfa97).
  - **Smoke coverage counts calls through the hooks.** When a caller is hooked (`--also`, or newly
    counted), its calls to our copies go direct, so its callees can leave the trace (1275 to 1273:
    11 callees out, 9 hooked callers in). Diff the traces' called sets before reading a coverage
    drop as a behaviour change.
  - **gameaiscript.cpp (`Action_StaticSniperAttack` exact, `Action_SpinAround` 99.2%):**
    `for (i = 0; ...)` against a hoisted `i = 0;` flips which parameter of a param loop gets `ebx`;
    `c += NuStrLen("k") + 1; Call(c)` against `Call(c + 1 + NuStrLen("k"))` changes the `lea`;
    a zero stored at a call argument's base + 4 is `.y` (count the pending pushes); `float &`
    aliases of member fields cost a frame temporary across a call; `mag = Call(); if (r*r > mag)`
    gives `fld; fld st0; fmul; fcomp st(2)`. A call whose result is an argument, written as its
    own statement first (`int colour = NuRandInt();`), is called before the constant pushes.
  - **Scheduling walls (SetPalNtsc, NuCameraClipTestExtentsAxisAligned, and 52 of the 70 functions
    at 97% or more in the last-mile audit):** copy-chain order and x-term-first loads that MSVC
    canonicalises; neither operand order nor association moves them. A block with two predecessors
    is placed after its later predecessor, and a `goto` into it doesn't keep it inline
    (`ParseExpression`). Ghidra can misplace stores of FPU-carried values (`fst` in an arm,
    `fstp` at the join): read the asm.
  - **Batch passes (small untried functions, one file per worker, 2026-12-04):** 4 of 33 exact
    (`Action_ProcessBoss`; `GUIMaker::FindWindow`, `CloseAllWindowsImmediately`,
    `RegisterPakFile`). What worked:
    - a pointer used several times, taken once in the `&&` chain (`(cr = AI_CREATURE(ai)) != NULL`);
    - `if (x == 9) return 1;` before a switch on an `unsigned short` gives the original's
      `cmp si,9` before the jump table; write the case bodies in the order of the original's
      jump-table targets;
    - `if (init) {...} else {...}` puts the init arm on the fall-through;
    - `NuStrLen(a) == NuStrLen(b)` calls `b` first: swap the operands to the original's call order;
    - a counter grown in the copy loops (`CloseList[count++]`, `count = 0` first) keeps the
      original's count slot; `count += n` after the loop doesn't;
    - an index expression written at each use instead of a local changes what is live across a
      call (`RegisterPakFile`'s `bank * 73 + n`);
    - a search loop whose hit jumps past `w = NULL` gives the original's `xor` after the loop
      (MSVC threads the jump when a second test follows, so `SetQuery` stays).
    Later passes (levelmgr.cpp: `RenderAbilityTrigger`, `FindCharDefAreas`; creature.cpp:
    `UpdateTargVel`):
    - a callee-saved register that only a guarded loop uses is pushed after the guard
      (shrink-wrapping); when the original pushes it in the prologue, set the variable before
      the guard (`i = 1; if (n > 0) {...}`);
    - calls through one folded empty-function alias can take different argument counts: the
      caller's `add esp,N` shows the real total;
    - `inc edi` before `add esi,K` is `for (...; i++, p++)`; `i++` in the body with
      `while (i - 1 < n)` gives `inc` then `lea r,[r-1]`;
    - a struct local the original builds in place (`v = A - B`, scaled, then `&v` passed) is
      declared at its point of use (`VuVec v = A - B;`); declared at the top, ours made a copy;
    - MSVC lays out `if (a || b || c) X else Y` and its inversions the same way, so an
      original's inline shared block can mean separate source arms (`ProcessHealthPulse`:
      per-arm copies 88% against 75% merged);
    - unwind-state stores in a constructor or destructor (`mov byte [esp+N],0/1`) mean a real
      member subobject with a destructor (FPSPlayer's Creature at 0x10): the cast-call form
      can't match them;
    - a one-byte jump-offset difference can be `mov eax,[abs]` (5 bytes) against the ecx form (6
      bytes): register choice only.
    More (`GenSplineAlreadyClosed`, `AIPathCnxControllerSetOnRange`, `CanPause`, `cbEdTintCol`,
    `NuFileEndBlkRead`):
    - several `return 0` exits the original lays out as one early block: split the first
      guard's last test into its own `if (x) return 0;` (a combined `||` puts the block last);
    - a wrapper inline that guards only the holder lets a NULL inner pointer fall into the
      inner function's own test (a `je` a few bytes off can be a different target);
    - a bound decremented in place (`dec ebx`) is `to--;` then `i <= to`;
    - `[edi+ebp+0x7c8]` wants the index in a local and `TABLE[i].field` at each use; a
      `T *t = &TABLE[i]` folds it into one register;
    - `mov edi,[g]; dec edi; mov [g],edi` with edi reused is `cnt = g - 1; g = cnt;`;
    - a local holding a constant is folded back into the constant.
    DynoSDK and nu3d passes (`DynoScene::AddBody`, `CapsuleGeom::GetInertiaTensor`, `RenderBox`,
    `RenderSphere`, `NuPCVertexSize`, `ShaderConditionPrecedence`, `ShaderRegisterComponents`):
    - a callee defined in the same file tells MSVC which registers it preserves, so the caller
      keeps a value in a scratch register across the call; when the original saves an extra
      callee-saved register there, `inline` on the callee's definition makes it opaque
      (`Island::AddBody`; it also raised `AddAgent` 47 to 77% and `AddJoint` 32 to 55%);
    - a local `VuMtx`/`VuVec` forces an ebp frame with `and esp,-16` (16-byte aligned); with an
      esp-only original frame, copy into a `NUMTX`;
    - a temp copy (`fstp [t]; mov eax,[t]; mov [Min],eax`) is a returned struct: use the inline
      operator (`Extents * -1.0f`), not component stores;
    - an `||` chain ending in `return N` puts the return block last; separate
      `if (...) return N;` tests give the original's inline block after the last test;
    - a switch's shared failure block after the first case: the first case `break`s to the
      common tail and the later cases return the value themselves;
    - jump-table cases are emitted in source order before the compare-tree cases; a case that
      shares a block with a compare-tree case goes into the table group when written alone at
      its position (MSVC cross-jumps the identical blocks);
    - swapping a float product's operands never changed the code (three functions).
    The last two passes (`IsPlasmaCutscene`, `IsPirakaPending`, `ScenePresent`,
    `GUIWindowAddText/Button/List`; `WavReader::SeekTime` effective):
    - a guard function whose original has two return-false blocks (the guard's, and the loop's
      end with esi popped) gets a `return false;` inside the guard block after the loop as well
      as the guard's own; one trailing return folds them;
    - return 0 laid out before a shared `mov eax,1` block: an early `if (g) return 0;`, then
      `if (a != b) { if (c == 0) return 0; } return 1;`;
    - a bank index read into a local (`bank = g->cur; g->m_DataBank[bank].Pool`) gives the
      original's `lea [idx+base+off]` with the owner in ecx; a reference accessor gave add/add;
    - a tail that stores once comes from one result local set in both arms;
    - `if (a && b) {...} else {...}` emits the else block after the fall-through arm;
    - dead ends: float product operand order (24 flipped products, byte-identical output); a
      self-assignment such as `m->_13 = m->_13`, dropped even through a local; four bit-field
      stores never gave the original's xor-insert form; a byte load that clobbers its own address
      register (ours `push ebx; mov bl,..; pop ebx`) is allocation.
    Round 3, larger functions at 45-65% (`ProcessLink` 48 to 57%, `ManageAICreatures` 63 to 69%,
    `GUI_DrawTextTicker` 53 to 61%, `charbaseUpdateInst` 53 to 81% with its frame exact):
    - the whole-function score is dominated by frame and slot offsets, so a block-correct change can
      score lower alone; build combinations of on/off edits (`build/scratch/r3/variants.py`, about 8 s
      a build) and keep the faithful form as the base when the raw score dips;
    - a guarded do-while on a float field, or one through `cnt`/`curtime` copies, spills the field
      every iteration; `while (s->realtime > end) { s->realtime -= end - 1.0f; s->loopcnt++; }` on the
      fields keeps it in st0 with one fstp at the shared tail and the counter in a register;
    - a float `c ? x : 1.0f` ternary uses the compiler's temp slot, where a user `axis` local takes
      its own (4 bytes of frame);
    - a named pointer for a repeated `&arr[i]` that the original spills across a call;
    - `vMin = -vMax` gives the PS2's VuVec temporary and its 4-dword copy (w copied unset);
    - two `VuVec vPos` in different scopes may share one slot in the original: declare one;
    - `VuVec(&nuvec.x)` reads z first, into its own local;
    - a set accessor read once inside the condition, `(rr = F()) > 0.0f`, for the original's single fld;
    - NUVEC struct assignment gives the original's lea and mov pairs (field copies give fld/fstp);
    - a packed colour whose bytes the original doesn't fold: `((unsigned char *)&c)[k]` reads into int
      temporaries (a `(c >> 16) & 0xff` chain folds to `& 0xffffff`);
    - two identical-looking arms in the diff, one reached by a backward je/jnp, are two source copies;
    - a compare's operand order follows `sum > w*k` against `w*k < sum`, with the same NaN arm;
    - the PS2 locals list (`tmp`, `actvel`) names a missing temp; slots.py shows `lea esp,[esp]`
      padding as a fake slot.
    Round 3, later sets (VFX, DynoSDK: `SupportFeature` 46 to 96% proven, `Island::Sweep` 52% to
    effective, `GetManifoldTriangleBox` 12 to 75%, `VFX_UpdateSystems` 45 to 76%):
    - MSVC reassociates a three-term float sum whatever the source order or parentheses (six orders,
      identical code); only a named partial (`p = a + b; r = p + c;`) holds a grouping, and a nearby
      edit can flip an unrelated sum: run fgroup after every edit. The inline `VuVec::Dot` compiles
      to (y + z) + x, the original's, where hand-written dot products regrouped;
    - vector arithmetic through the VuVec operators (`AddFwd`, unary `-`, in-place `+=`/`-=`) gives
      the original's 16-byte temporaries and 4-word copies; `VuVec X = -Y;` at the declaration gives
      a two-level temporary, `X = -Y;` three; an x87 value kept across three sums means in place;
    - look for calls the original doesn't make: the `ContactPoint2` constructor is expanded in place
      in the contact builders (BoxBox, ClipFeatures), and a CRT call left as the only diff may lack its
      `src/library.h` marker (`qsort` at 0x5b5db0 made `Island::Sweep` effective);
    - an SSE `mulps/shufps/addss/movhlps/addss/sqrtss` is `VU_MAGNITUDE`, and it is behaviour (single
      precision, (x*x + y*y) + z*z): a hand-written `sqrt()` differed in code and result;
    - no cached pointer locals where the original rereads (`Box->Transform`, `Extents`, the VFX key
      spelled out as `vfx_data->VFXList[h].key[idx]` in each read: +10 to +17 points), but keep the
      PS2's own pointer locals (`GjkA`, `GjkB`) and give a scalar the original loads before a pointer
      chain its own local (`float dt = Scene->dt;`);
    - store order steers registers for the whole following block (`Island::Sweep`'s GeomA before
      GeomB); a global register rotation can cost more than real structure gains, so judge a variant
      by the blind diff too;
    - a float spilled through fstp/fld is a `(float)` cast or a named float, and it is behaviour (the
      original rounds there); read min, max and clamps from the jump (`test ah,5; jp` after
      `fld a; fcomp b` is a < b; `test ah,0x41; jne` is a > b), not from Ghidra;
    - a store the original omits is often dead, not behaviour: `HingeJoint`'s LeverB.z is overwritten
      by `PlaneSpace` (by reference) before any read. Follow the next reads, through calls, first;
    - a global read once into locals steers allocation (`ki = editing_key; ek = (short)ki;`: 74.5
      against 69.7 for the other order); a PS2 `VuMtx` local stays 64 bytes when three rows are used;
    - a loop counter MSVC rebases to 0 stays put when the step is a named local shared by the lookup
      and the increment (`Next = Ang + 0x2000; ... Ang = Next;`);
    - `if (b++ > limit)` compares the old value: read which one the original compares.
    - early returns: `if (c) return true;` puts the epilogue inline; `if (conj) {arm} else return
      true;` or `else if ... else return false;` puts it after the tail, as the original
      (`DynoTri::SphereCast` to effective); a scalar's declaration point (`float toi` next to `P`)
      can flip a 92% raw function into an effective match;
    - `const VuVec &x = a - b;` bound to a call result reads the result slot directly; arms with
      `fld st(0); fstp [eax]` then a compare are `Result.Tofi = f(); return Result.Tofi <= L;`;
    - name the PS2's locals first and drop extra by-value copies (`GetManifoldCapsuleCapsule` +11,
      then permute 72 to 93%); a reference to a Transform row declared at the top hoists the pointer
      load, so declare it at first use; vertex pointers as named locals in the original's load order
      (`KdTerrain::RayCast` +19); a pointer to a sub-struct at loop scope (`float *Nrm =
      &R.Normal.x;`) gives `lea reg,[R+0x10]` plus `[eax+reg]` addressing;
    - a pointer local is valid only until its base changes: `p1 = &node1->p` used after
      `node1 = node2` read the old node where the original recomputes the address from the register
      (`AISysCharacterTestPathCnx`, caught in review). Check every pointer local against later
      reassignments of its base;
    - a compare feeding a stored flag and a conditional step is one compare (`if (d < 0) f = 1; else
      { f = 0; i--; }`); two compares (`d >= 0` for the step, `0 > d` for the flag) sent NaN the
      other way (`AABBCastColliders2D`);
    - Ghidra's reuse of one variable can hide a live value: the original's tail tested `cosd - r2`
      (ours `xzdist - r2`), and keeping `cosd` live also fixed the frame;
    - big functions (900+ instructions) stall on slot layout: the frame size can be exact while one
      scalar group lands in the vector area and shifts every later vector (`TerrainCharacter::Move`:
      ~800 of 1211 instructions differ by offset only). Start from the original's slot map (Ghidra's
      `local_k` against the frame top) and judge changes with a slot-blind diff
      (`build/scratch/r3/blind.py`: ~20 of `FindBestTarget`'s ~30 missing points are placement); an
      inline-asm `result` temp merges slots with unrelated flags, so write the asm result into the
      named local (`VU_MAGNITUDE`).
    - read the PS2's disassembly (llvm-objdump of `orig/ps2proto/BION~213.ELF`) for control-flow
      shape and for how it touches a local, not only the stdump's names: `ProcessShootable`'s
      `grow` flag with the growth block first (65% to 87%; the goto version laid the blocks out
      differently and lost the zero register); `FindShootable`'s dead `Counts[3][2]` stores come
      back through the PS2's own zeroing loop (a variable index keeps the array in memory; MSVC
      then drops only the zero stores of elements never read), not an unused `&Counts` pointer;
    - list every jump to a target before calling a block a loop: `AIScriptProcess`'s jumps back
      to the pop test were the first loop's break arms, so the pop is an `if` (one per frame),
      where ours had looped (a logic fix);
    - a "store order" difference can be a missing initialisation: `cropToCircle2` zeroed a field
      both arms set (dead) where the original zeroes `radar2.z`, which the intersection reads;
    - check each field read's displacement, not its name: `Configure` read the UV set at +0xa8
      and +0xaa (short) where the original reads bytes at +0xae and +0xaa;
    - inline predicates: the positive test first (`if (f->stage == 0) return x; return 0;`) or
      an `&&` chain leaves no result temporary, where `if (c) return 0;` first, a ternary or a
      local `r` keep a slot; an int inline narrowed with `(char)` at the call gives `and eax,1;
      cmp al,bl`; a bool inline on a flags word gives `shr; test al,1`; read the member
      (`filter->desc`) where the original reloads `[edi]`, not a cached local;
    - `lea eax,[reg+N]; test eax,eax; je` in a condition chain is a struct array member tested
      as a condition (always true, kept by MSVC 7.1); `lea reg,[esi+N]` then dword stores
      through it is a constant-size `memset` of a member struct; a `mov edx,[g+N]; mov
      [eax+N],edx` chain is a per-field copy (a struct assign gives `rep movsd`);
    - a field the original reads once and reloads from a spill across a call loop is a source
      local (`seg->BecomeShootableType` across `NuStrICmp`); a statement on the wrong side of a
      divide or a pointer bump (`VuVec *Dst = Out++;` before the divide in `ClipPolyToPlanes`)
      can be most of a gap that looks like register naming;
    - callees defined in the same file let MSVC forward values across the call; the original
      rereading after a call is a hint the callee is in another compiland (check the address
      layout: `Crc16` sits after shaderSemantics');
    - `for (i = 0; 4 > i; i++)` stays rolled where `i < 4` is unrolled.
    - an inlined `VuVec::operator*` is a body-local temp copied to the destination; a vector the
      original builds in a matrix row is a reference to the row (`VuVec &up = *(VuVec *)M.m[1];`);
      `a || b` with the body between the tests and the else after is `if (a) goto body; if (b) {
      body: ... } else ...` (`NewDefaultMove`);
    - a whole-struct copy (`knot->cp[i] = cps[i]`, w included) instead of field copies decides whether
      a loop counter stays in a register; a 12-byte hole next to a lone int can be a PS2-listed local
      the PC compiler keeps (`SplineEditor::Process`'s `VuVec tpos`).
    Dead ends: `mov eax,1` before `pop esi` in small actions; a bitfield read-modify-write through
    a register (`Action_SetTargetable`). An orig-only `faddp` at an arm's end can be cross-jumped
    into a shared tail in ours (`GUIWindow::Animate`: the same sum, not a miscompile).
  - **Hidden allocations shift every temporary.** MSVC hands out expression temporaries round
    robin (eax, ecx, edx). When every temporary of a hunk is exactly one register ahead in the
    original (`AddPart`, 0x5004c6-0x5005a7), the original has one extra allocation earlier (a dead
    struct-assignment value, a CSE'd address): look for it instead of chasing each temporary.
    A correct store order can lower the raw score while such a rotation is open; judge it with
    the blind diff.
  - **A chained assignment stores the inner target first** on the PC: `a = b = x` stores `b`, then
    `a` (`AddPart`'s `maxlifeleft` at 0x50058d before `lifeleft`). The PS2 build's order differed.
  - **A struct local the original doesn't have:** `RadarMap::drawSegment3D` 89.6% to 98.8% by
    splitting a `vertex2d` into scalars per region (`lx, ly` in the loop, `px, py` after it); a
    Ghidra expression recomputed twice (`(x - r)`) means no named local. Slots follow role and
    liveness, not names or declaration order. `build/scratch/radar-tools/fr.py` reads a function's
    frame from a /FAs compile in about 5 s, a quick filter for slot hypotheses.
  - **A pointer re-read after a store in one arm:** set a local at the end of each arm and use it in
    the shared tail (`BGLoadMapSegment`'s `m = Slot->Mtl`).
  - **Material for the next passes.**
    - `build/scratch/player.ProcessMove.dup.cpp` has the original's duplicated StrafeOn tails,
      with the register swap fixed. It is at 85.8%, with a slot-blind similarity of 0.97;
      what's left is slot numbering.
    - `build/scratch/WeaponManager.ProcessBullets.negz.cpp` has the original's frame. Its slot
      order is still wrong, as described in `build/scratch/notes.ProcessBullets.md`.

- **Round 3 focused studies (2026-12-04 to 12-05).** Generic batches counted 7 of 117; studies of
  one shape across many functions, and scans with the PS2 or the linker as the oracle, did better.
  - **Exits returning a constant.** MSVC 7.1 keeps the original's separate early `mov eax,1; ret`
    (the later exits sharing a partial pop chain) when each condition is its own nested `if`, each
    block ends in `return 1`, and `if (!init) return 1;` sits in the innermost block; `&&` chains or
    function-level guards merge every exit into one chain, a single return duplicates the epilogue
    (`Action_SetPushable`, `SetUndead`, `SetMovementMode` exact). An early `if (n <= 0) return 1;`
    inside the init block gets its own exit; before it, the exit merges (`SetCreatureState` 98.8%).
    Out-of-line arms after `ret` did not respond to any condition or arm form.
  - **Integer forms.** A bool test of a member as `return cond ? 1 : 0;` keeps `mov r,[m]; test
    r,imm` and the `mov eax,1; ret; xor eax,eax; ret` tail; if/return and a named local fold to
    `test [m],imm` (`Creature::IsInvulnerable` exact). A sum used twice, named at its first use,
    gives the original's registers (`KdTerrain::GetQuadsInAABB` exact). A `jne` from `cmp eax,1`
    onto a shared `test eax,eax` with eax still the count is `(n == 1 ? f() : n) == 0` (a logic fix
    in `Action_SetAttackStatus`: n == 0 takes the true arm). `x = a; if (x <= b) x = b;` gives `cmp;
    jg` over a `mov` where `MAX` gives the other polarity. A char-table class bit tested as `movsx;
    shr; test al,1`, and `test ah,8` on a bitfield through any local, still fold under every form.
  - **x87 forms.** In a function whose float locals spill, parentheses around one product of a sum
    move the stack slots as well as the operand order (`VuMtxRotateZ`: `(m20 * sinx) + m->_21 *
    cosx` exact where `a + b`, `(a) + (b)`, `a + (b)` were not): try the mixed forms. A product of an
    object with itself by value gives `fld st(0); fmul st(1)`; through a static inline taking two
    pointers each factor is loaded (`fld [m]; fmul [m+imm]`, `FindBestSplineKVal3d` exact).
    `((float)i) / x` gives `fld; fdivp` where `(float)i / x` fuses `fdivr [m]`. `(float)D < 0.0f`
    on a double gives `fcom dword [0.0f]` with no rounding store. Operand order of `+` and `*`
    matters in some expressions (a written-out dot: 3 of 16 orders exact) and not others: when every
    variant compiles the same, stop. Run `tools/fgroup.py` on dots written with `VuVec::Dot`: the
    original's mix term groupings (`OriginInTetrahedron`: six of eight differed, a logic fix).
  - **Locals and pointers.** A pointer local to a struct (`Init = S->Init`) stops MSVC holding a
    shared value in a register where the original rereads memory (`TriggerShootable` exact); named
    pointer locals for member addresses the original keeps as CSE temporaries cost a callee-saved
    register and reloads (`Action_GoToLocator` +13 spelled out). A global cleared before or after a
    memset moves the zero register (`CreateCheckpointMenu` exact). An indirect-call target in a
    local hoists its load (`SplashDamage`). MSVC 7.1 deletes `x = x` and copies through a local, so
    the original's surviving self-copies (`VuMtxSetRotY`'s w) come from a form it cannot prove is one
    lvalue; a conditional no-op store `test; mov [m],eax; je; mov [m],eax` is a self-assign in an `if`.
  - **memset from the PS2.** Where the PS2 calls `memset(p, 0, n)` for a small object the PC source
    clears field by field, write the memset: MSVC inlines it as zero-register stores through a copied
    pointer in the PS2's order (`CreatureData::AppDataAlloc`, `charvfxFixup`, `charsfxFixup` from
    56-71% to exact). Not a lead where the x86 keeps the object in registers (`rtlApplyModifiers`) or
    the memset is in an inlined helper. Scripts: build/scratch/r3/memscan/.
  - **Folded callees and library markers.** A static copy the original's linker folded counts its
    callers once it compiles to the original's code (`VuMtxRotateZ` exact: four Debris callers by
    offsetmatch). A scan forcing offsetmatch's call pairs equal (build/scratch/r3/fold/) found the rest
    are CRT callers: LIBRARY/GLOBAL markers in `src/library.h` named as the PDB names our side
    (reccmp's entity table: usually the map name minus one underscore; undecorated asm routines and
    statics keep theirs) made `sprintf`, `rand`, `exit`, `fopen` and about 90 more exact. Check an
    existing marker's bytes: `strrchr` sat on the CRT's `strchr` and hid `LoadLevel`'s path bug. A
    marker inside another routine's extent splits its entry (`___from_strstr_to_strchr`).
  - **Workflow.** A `// FUNCTION` marker must stay directly above its function: a helper inserted
    between them is matched in its place. Cut scanned bodies at FUNCTION/STUB markers only.
    `tools/msvctest.py` with llvm-objdump checks a shape on a stub, but a stub keeps floats in
    registers where the real function spills. Check dfequiv before polishing a 95-97% function
    whose diff is only order: it may already be proven.

  - **Bug scans over the uncounted functions (2026-12-05).** Each scan pairs one kind of operation
    between the two sides and reads only the disagreements:
    - *memset, second pass:* before calling a function "PS2 memset, ours none", check whether the
      memset follows NuMemAllocFn/AIScriptAlloc/a bump-and-align (an inlined helper's), whether the
      x86 already shows `rep stosd` or zero stores ours matches, and whether the regex missed it.
    - *Float groupings (tools/fgroup.py):* MSVC 7.1 can re-associate a product chain (`m * c.x *
      size.x` compiled as `(m*size.x)*c.x`); a float local for the struct member keeps the written
      association (NuPartSetRepeatBox). It regroups three-term sums itself (`y+x+z` as `(z+y)+x`)
      when a term sits in a register or is shared; reading the value through another path than the
      store just made (`Velocity.x` where `vel2 = &Velocity` was written) stops store forwarding and
      keeps the written grouping; `(float)(a + b) + c` forces `a + b` first. In a compiler-unrolled
      loop each copy's grouping is MSVC's choice. Token-diff the trees before chasing an operand
      order fgroup leaves unsorted.
    - *Wrong data:* single-field swaps hide in 85-99% functions with small diffs; a per-store scan for
      "same value, different displacement, both valid fields of the struct" found two; broad
      operand-multiset scans mostly return scheduling noise.
    - *NaN arms (tools/nanarm.py):* after `fcomp; fnstsw ax; test ah,0x41` the original's `jne` (LT,
      EQ, UN) is `if (a > b)` and its `jnp` (LT, EQ) is `if (!(a <= b))`. Its weak (aligned) pairs can
      flag reversed operands as DIFFERENT? when both sides agree.
    - *Call sets (tools/callsets.py):* 42 functions, no bug. Merging the original's single shared call
      through a local that picks the argument helps when the choice is a plain value (UpdateAiJump,
      LoadCutScenes) and hurts when the shared tail also fixes argument registers or constants. An
      "original only" callee that looks unrelated can be the next function reached through the size
      margin: check the `ret` offsets.
    - *Prover refusals:* of the 40 largest uncounted 90%+ functions one real difference, a store on
      the other side of a call (PuzzleSegmentInProgress); a global load moved across stores is
      scheduling, and "effect differs" with identical text on both sides is grouping or memory order.
      Swapping a float sum's source operands did not change MSVC's output in either test.
  - **Unwind funclets.** reccmp does not compare them, so a function can score 100% with the wrong
    delete. MSVC 7.1 pairs plain `new T` with the one-argument `operator delete(void*)`; `new (x) T`
    needs a matching placement delete, and its funclet pushes `x` after the pointer; with no matching
    delete no unwind state is emitted. A `static` delete that does work gets register arguments and a
    tail `jmp` in the funclet; an extern one (`inline __declspec(noinline)`) a cdecl call. The
    early-return pool allocation is a property of the call site's inlining: opt in per class and TU
    (`DYNO_EARLY_NEW`, DynoSDK/Toolkit/Memory.h).
  - **Function-local statics.** reccmp e91a51bf pairs a `// GLOBAL:` marker inside a function only when
    the parent is a global C function (the parent's decorated symbol is never a substring of the
    PDB's undecorated `var___Func` name); tools/reccmp_fixes.py pairs them exactly, and any new tool
    that builds a reccmp Compare must call `reccmp_fixes.install()` first.
  - **Structural and near-miss passes, later sets (2026-12-05).** 52 unstudied, second-look and
    near-miss functions: five exact, four reccmp effective, five logic or rounding fixes.
    - *Sums:* an explicitly left-nested sum `((((a+b)+c)+d)+e)+f` sets MSVC's x87 load order where a
      flat chain does not (SolveConstraints' RelVel); a two-term pair's order and a product's factor
      order are the compiler's. tools/msvctest.py with llvm-objdump tests a variant in about 2 s. A
      score gain that regroups a sum is a behaviour change: run `tools/fgroup.py --fresh` before
      keeping it (ApplyContactImpulse's 90.1% form grouped a.z otherwise; the original's grouping
      scores 89.6% and is the one reccmp calls effective). The same holds for permuter gains that
      are not held: a `reorder-sum` move turned two SAME sums DIFFERENT (FireBullet). A sum that loses
      its fgroup pair can be a tail-merged store (UpdatePartEmits: read the asm) or operands carried
      in registers across a loop.
    - *Rounding steps:* a by-value vector helper (`SubFwd`, `ScaleBack`, `AddFwd`) stores each step's
      result, so each product is rounded to float before the add, as the original's `fstp`/reload
      (ClipQuadToBoxFace); componentwise expressions keep the product on the FPU stack. It also
      copies the temporary whole, w word included (EdDrawCircle exact).
    - *Copies:* a getter's `NUVEC *` copied into a VuVec through a cast copies 16 bytes and writes the
      next word into the padding; `*(NUVEC *)&dst = *getter()` copies 12, as the original
      (FindPointsOfInterest). A debug position copied as three words needs `*(NUVEC *)&v = src`;
      `VuVec(x, y, z)` goes through the FPU, which is not bit-exact for NaN payloads. A returned VuVec
      that the original never copies (the destination pushed for the call) is the elided
      constructor `pos.VuVec::VuVec(f())`. A hex immediate such as 0x40000000 may be a float (2.0f:
      CollideTerrSegmentCache's debug timer was stored as the int 2).
    - *Shape:* a straight run of N similar ifs with the constant hoisted is a hand-unrolled loop
      (GUI_StatusMaskIcon +20 points); a value the original computes before a branch is written
      above the `if`; loop-invariant loads after the first loop test come from
      `if (c) { p = ...; while (c) ... }` (FindBestSplineIndxForwards +11, effective); a forward `jne`
      to the first arm's code means the source's first arm is the `!cond` arm; a 16-bit `cmp`
      against a byte field means the compare reads the field, not an int copy; a restore guarded
      like the save means the save sits in the guarded branch (PlaySfxByIdEx).
    - *Registers:* a whole-function register rotation often has one early cause: a call result
      passed straight into another call (NuASin into NuVecRotateZ gives `movsx ecx`; through an int
      local, the original's `movsx eax`: GenDebIndexSpheroid 83% to effective; RenderASTName into
      AddDefinition: the zero pushes follow the call only through a local). MSVC picks which globals
      to keep in registers across a loop by use counts (charbaseInit).
    - *Slots:* when one slot swap is the whole diff, declare the other local in the block that uses
      it (SplashDamage exact); when two float temporaries swap slots and tools/slots.py shows the same
      tables, write the subtraction inline instead of through named locals (RadarMap::drawSegment
      and drawSegment3D exact); a block-scoped `VuVec v1 = ...` moved v1 and v2 together
      (GlobalCharacterRender 95.6% to 98.5%). Declaration order of function-level locals never moved
      a slot in the cases tried; scope did.
    - *Stores:* for a small group of independent stores, try every order with a script (GUI_DrawHitZone
      +4.7, an order the asm reading missed); for a long group (24 stores) the original's order can
      score far lower than the near order (UpdateMenu 84% against 96%).
    - *What does not count:* a dfequiv PROVEN function counts only as same_code
      (`dfequiv.py --same-code`); 23 of the uncounted 85%+ functions are PROVEN but not same_code.
      Refusals on addresses the two builds name differently (an array end, a pool base minus a
      constant, an import slot) are tool limits: read the reccmp diff. An unrolled loop's per-copy
      sum grouping is MSVC's choice and cannot be set from one source expression (rtlGetFogSet).
      reccmp can score a closer-looking diff lower (the Rahkshi taunts): trust the number.
  - **A score gain can change behaviour (2026-12-05).** The variant search raised three functions
    by moving a store past a statement that touches the same storage: `ReadSplineSet` advanced its
    union pointer (`dptr.u8 += size`) before the stores through `dptr.f32[...]` (every spline point
    shifted, one written past the buffer), `Creature::NewDefaultMove` copied `r` into `Target2`
    before setting `r.x`/`r.z`, `eduicbRenderCheck` copied `pts[2]` before computing it. reccmp
    scored all three higher than the original's order. The swap check compared only the stored
    lvalue's text; an independent audit then found ten more definite holes (side effects, aliasing
    through pointers and non-local names, type changes in cached reads, float re-association,
    brace-less parents). tools/permmoves.py is fixed (107 tests in tools/permmoves_test.py;
    cache-read, inline-local and bracket-sum are off) and results from before 9c408256 are not
    applied. build/scratch/r3/reorder/scan.py lists statement pairs a commit flipped although they
    depend on each other; MSVC's C4700 (a clean build) caught the `pts` case too. A hand rewrite
    that reorders stores gets the same check: does either statement read or write what the other
    stores (a union member, a struct copied whole, an element read by index)?
  - **Set E/F and small set 1 (2026-12-05).** The PS2's local for an int pun of a float
    (`FabsDot = NuFabs(Dot)` for `*(int *)&Dot & 0x7fffffff`; ProcessContextMovement 90.2% to
    95.8%); a pointer local that only moves a `lea` is a stand-in (the same function at 98.2%
    with one). When one arm of three computes an argument inline and the others name a local, the
    evaluation order differs (NuDisplayListRndrSpecial +4.3). A byte-register op in the original
    (`not bl; and ebx,1`) wants the narrowing cast on the expression (`(unsigned char)~c & 1`:
    ShaderManagerHLSLPc::CreateShader exact). A per-arm string pushed into a shared call tail is
    one call per arm, not a `char *state` local (GenericDamage). A dfequiv refusal on a data base
    named differently in the two builds can hide that the only real difference is scheduling.
- **Last signal pass (hand-g33, 2026-12-03):**
  - An element address the original keeps in a callee-saved register across the first of two
    similar calls was computed before that call. Write the second call's pointer as a local
    before the first (`ConvexMesh::Render` 52.6% to 75.1%).
  - A global the original reloads at every use (`cur_char_def`) shouldn't get a local: ours
    held a register and a spill for it (`xAnimEntry` 50.6% to 55.7%).
  - Reordering a three-term float sum is a grouping change: keep it only if fgroup pairs the
    sums. `ConvexMesh::Render`'s normal rotation (+1 point) was dropped, with 4 sums unpaired.
  - Open:
    - a dead x87 accumulator loop the original keeps (`GUI_MoveLvlSel`; `double` and a dead
      `if` don't keep ours);
    - a dead store of an inlined `StrLen` result (`cbEffectRename`, frame 4 bigger);
    - `VFX_Render` and `ClipFeatures` lack 170-200 bytes of code: they need a dedicated
      pass.

- **op-signal pass (hand-g32, 2026-11-30):**
  - A matrix copy the original unrolls, followed by a call that overwrites row 3, is three row
    copies after that call (`SpineResidentManager::ProcessLink` +3 points). Drop the dead
    row-3 copy.
  - A `NUVEC4` row copy to a loop's matrix pointer scored worse than `rep movsd`
    (`NuAnimBuffEvaluate_3`), because MSVC emits a `lea` per row. Row copies help only where
    the base stays in one register.
  - `char` to `unsigned char` on a local removes a `movsx` and gets the byte spill, but in a
    big function it moved every register (`ANI_SimpleAni3PlayerV4Joint_Blend` 56.3% to
    46.8%).
  - MSVC folds `(unsigned)table[c] >> 1 & 1` into `test byte ptr [..], 2`. The original's
    `movsx; shr; test al, 1` (`ShaderLexicalReader::Next`) needs another form, not found.

- **Near misses (hand-g31, 2026-11-30):**
  - A float computed before an inlined pooled `Memory::Alloc` and passed to the constructor is a
    named local before the alloc, not an argument expression (`GetManifoldBoxSphere` 90.2% to
    92.1%: `float Radius = Sphere->Radius - Depth;`).
  - Which three parameters of a static function MSVC 7.1 puts in registers doesn't follow use
    counts: a parameter modified in place can lose to an unmodified one. `eduiRenderGradBar`
    (the original: x, c0, c1 in edx/ecx/eax) took none of a dozen body variants. Untried: the
    parameter order, the call sites' types.
  - `m += K`, `m = m + K` and `m = K + m` all give `fld K; fadd m` (`Render`'s QUESTIONOFF).
  - A block-local copy (`AIPATHCNX *c = ...`) reshuffled `RowMoveTowards`' registers
    (95.35% to 90.2%).

- **dfequiv's "effect differs" reasons find logic bugs** (2026-11-30). Run `tools/dfequiv.py`
  over the uncounted functions and read the UNPROVEN `effect differs` lines: each names one
  store or call whose value differs. Of 51 at 90%+, one was a real bug:
  - **`VFX_LoadData`:** ours set `VFXExtraSpecials` before moving and aligning `scratch`, so it
    pointed at the top of the region, not the zeroed block. The original assigns after, as the
    key loop above it does.
  - The others were slot or register timing, strength-reduced loop pointers, same-valued
    globals, an unmatched folded stub (`NuPCZeroFolded`), and a static callee's register
    convention (`eduiRenderGradBar`: the original passes x, c0 and c1 in edx/ecx/eax; ours
    passes only the colours in registers; the callee is 69.9%, so fix its body).
  - The 71 below 90% (bughunt-g30): no further bugs. 36 were diffed by hand; the rest were
    judged from the reason text as CRT or folded callees, slot timing, register roles,
    float grouping and /GS cookies.

- **Loops, copies and dead stores (hand-g28/g29, 2026-11-30):**
  - A frame 0x10 larger on a nested grid loop, with three extra stack counters in ours, came
    from indexing `Arr[0][i + j]` with `i += 7`. The original is `Arr[i][j]` in two `for`
    loops: `i` is strength-reduced to `i*7` (`cmp ebx, 0x31; add ebx, 7`).
    `NewStatusAchievements::Render` went from 49.6% to 91.6% on that alone, then to 94.1% with
    `for (...; j++, Indx++)`.
  - A `memcpy(dst, src, 0x30)` of a matrix, where the original has dword runs, is three
    `*(VuVec *)` row copies (`Creature::NewDefaultMove` +14 points).
  - MSVC drops an unused local array, and a store into a local array that is never read,
    even under /GS. `NuPPUnpack`'s `work[132]` (from the PS2) survives in the original
    through one such store. A `volatile` store gets the frame exact but costs registers (46.3%
    to 43.9%). Open.
  - A static helper MSVC sees as pure (`BinkRoundSize`) has its calls sunk to the first use.
    The original calls it before the `malloc` and keeps the results in stack slots. Open.
  - `PCStencilEllipsoid`'s 0x1d4-byte frame gap is never referenced in the original (its
    locals end near esp+0xe0). An unused array is dropped (C4101). Unexplained.
  - `EdDrawSphere` scored higher (47.4% to 56.3%) with `y1 + py` at the call, as Ghidra shows,
    though the original's asm adds before the loop. The callee is the empty debug stub, so
    this is a step, not the final shape.

- **Frame leads in DynoSDK and LOS code (hand-g26/g27, 2026-11-30):**
  - The BoxSphere lever (out-of-line `VuVec::operator*` through a member pointer) is not
    general. Check the operand order in the original's multiply. Scalar first (`fld s;
    fmul [vec]`) is `{ VuVec t = ScaleFwd(s, row); D -= t; }` with a named temporary per arm.
    `GetManifoldBoxEllipse` went from 42% to 81% this way (frame exact); the member-pointer
    form dropped it to 23%.
  - A vector copied whole and then one field set (`VuVec S = Ellipse->Position(); S.y = ...;`)
    is not the four fields built one by one.
  - Constructor arguments the original computes before the inlined pooled `new` are named
    locals before the `new` (`CreateShape` 56.7% to 66.0%).
  - A frame-0x10 on a LOS function was a missing inlined subtraction temporary: a
    `static __forceinline VuVec SubOffsY(a, b, off)` result, then a copy, with the first
    operand as an explicit local copy (`ProcessCreatureLOS` 43.9% to 66.3%, frame exact).
  - A VuVec can't be passed by value to an inline helper (C2719, `align(16)`); use a named
    local copy.
  - An "args" hit on `push 0` against our `push edi` is the zero-register hoist
    (`charvfxFixup`/`charsfxFixup`). An extra saved register can shift an 8-aligned local and
    change the frame size without any missing local.

- **Type and setcc signals (hand-g24, 2026-11-30):**
  - An `unsigned char` field compared `!= 0xff` and passed on gives `cmp al, 0xff; movzx`. A
    `(char)` cast gives `movsx` and passes a different value for 0x80-0xfe (a logic fix in
    `Action_StrafeAttack2`). Check the `action_*` field types in aisys.h before casting.
  - A byte field read once into an `int` local (`fl & 1`, `fl & 2`) gives the original's single
    `movzx` (`Action_GoToLocator`).
  - A guard `&& n > 0` before `for (i = 0; i < n; i++)` is extra code: drop it
    (`CollideAbilityTriggerExit`).
  - A `&processor->action_pos` pointer hoisted before `if (init)`, stored as
    `*facepos = *(NUVEC *)&(a + b)`, is VisorakLaunch's form (`Action_BohrokLaunch` 68.7% to
    84.7%).
  - Constant stores to a one-bit field in if/else arms give the original's `or`/`and` byte
    pair (a `?:` gives `sete`), but they shifted `xCutscene`'s register allocation
    (93.9% to 80%). Judge by the whole function's score.
  - Not fixable from source: `if (x) b = 1; else b = 0;` on a bool still folds to `setne`.
  - "args" hits in this batch were push-vs-mov of string literals and two loads of a spilled
    pointer, not wrong constants.

- **Struct-copy and type signals (hand-g25, 2026-11-30):**
  - A matrix the original copies as 16 unrolled dwords, where ours emits `rep movsd`, became
    four `_VUVEC` row copies through one source pointer (`EffectsEdDrawTimeline`). Indexing
    the source in each statement reloads it per row and scores worse.
  - A modulo the original computes with `cdq; idiv` against a `DWORD` member is
    `% (n * (int)member)`. Removing our cast alone leaves it unsigned (`SoundQueue::FillBuffer`,
    a logic fix).
  - A `rep stos` in ours against the original's separate stores from a zero register
    (`LoadingScreenLoop_NewStatus`'s memset) runs into the function-wide zero-register dead
    end: explicit stores dropped 83.7% to 60.3%.

- **Frame-size leads (hand-g22, 2026-11-30):**
  - A float the original keeps in memory across `x == 0.0f ? a : b`, where ours holds it on
    the x87 stack, came from the two parsed values being one `float vals[2]`
    (`fnCharAttribWeaponFireDelay`/`WeaponHeat` 69.5% to 81.3%, frame exact).
  - A frame 4 bytes short, with the original reading a base pointer back from a stack slot and
    indexing it (`lea eax, [ebx+ebx*4]`), is a saved base local and `p = &base[i]` after the
    loop (`NuGHGCreateTextures` 60.9% to 80.0%).
  - A nested call the original evaluates before the outer call's other pushes (`push 0; call;
    push 1; push ebx; push eax`, cleanups merged) is its result in a local first
    (`GUI_GetKeyName`).
  - A pushdiff "args" hit where the original pushes `ebp` (a function-wide zero register)
    against our constant 0 is not a logic difference (`GUI_GetLevelInfo`).

- **A global-derived pointer argument (`&DAT_00652cbc->Pos`) whose calls differ only in
  register choice and push order is a named local declared at the point of use:**
  `VuVec *Self = &DAT_00652cbc->Pos; if (InsideSpline(b, Self) == 0)`, with `A() && B() == 0`
  split into a nested `if` holding the local. Three proven-equivalent `LevelManager` functions
  went exact this way (`InsideAutoPickup`, `ProcessContextCamera`, `ProcessCharDefAreas`,
  86-89% to 100%, 2026-11-30).

- **Proven-equivalent functions under 90% (`tools/dfequiv.py`) are mostly scheduling MSVC picks
  itself; 0 of 9 moved in one pass** (2026-11-30, hand-g20).
  - A named local for a bitfield word still folds into `test [mem], imm` (`IsInvulnerable`).
  - Moving a bitfield assignment doesn't move its merged `or`/store (`InitTargetHolder`s).
  - `val = Call(); return val;` for a float call turns `pop ecx` into `add esp, 4` (+4 points
    on `AIParamToFloatEx`) but adds an `fstp`/`fld` round trip that dfequiv rejects: a higher
    score that is a worse match. Run dfequiv before keeping a change to a proven function.
  - A change to an inlined helper (`IsInvulnerable`) moves its callers: check them all.

- **A frame 8 bytes larger with the same slot profile (only numbering differs) can be a
  larger struct local:** `NuInitBloom` became exact with its `NUTEX` local padded by two ints
  (`struct { NUTEX t; int tail[2]; } bt; NUTEX &tex = bt.t;`). The real type is unknown; an
  unreferenced padding local (`float f[2]`) is eliminated and adds no frame (2026-11-30).
- **Write a function in its sibling's form:** `RowMoveTowards` in `RowMoveWander`'s flat
  shape (the same `distsq`/`gr`/`na`/`nb` locals, the turning block, then the shared
  `row_turning` and `AIRowStep` tail) went from 65.8% to 95.4%. A call's float result kept in
  a named local gives the original's `fstp [slot]; fld [slot]`.
- **A vector built in a temporary and then copied** (Ghidra: `local_40 = ...; local_30 =
  local_40`) is `VuVec X = ScaleFwd(..)` / `SubFwd(..)` at the declaration: the temporary's
  0x10 frame bytes come back (`GetManifoldBoxSphere` 76.7% to 86.0%). A decompiled
  `FUN_00405690(&tmp, s)` is the out-of-line `VuVec::operator*`: call it through
  `VuVec (VuVec::*Mul)(float) = &VuVec::operator*;`, one call per arm.
- **A `je` straight after a run of argument pushes, landing on a second `call` with the same
  pushes, is one call written in each arm** of the `if` that follows; the pushes are shared by
  cross-jumping (`EdGameChangesCreate` 88% to exact: the "Reset" item in both arms, not once
  before the `if`). The same sequence twice in the original (`movzx; fild; fstp tmp`) is the
  statement written per arm, not shared through a `do { } while (0)` (`GUIText::Draw`).
- **Which copy of a shared tail MSVC keeps is unsolved:** it keeps the later copy and jumps
  earlier arms into it; when the original keeps the earlier one, reordering the cases only
  moves the layout (`ShaderCompilerDictionary::EmitAttribute`'s FOG/POSITION tails, 86% to
  80.5% when swapped).

- **A float the original stores to its own slot and passes by address to a `float&`
  parameter (`mov [esp+X], edx`, later `lea` of that slot) means a local copy:**
  `float Tofi = fMag; RayCast(..., Tofi, ...)`. That fixed `CreatureManager::ProcessNodeLOS`'s
  frame (0xa4 to 0x84) and took it from 66.5% to 79.5% (2026-11-30). The copy also stops our
  source writing the hit distance into `fMag`, as the original does.

- **`VuVec v = dv;` (copy-initialisation) can go through an extra stack temp; `VuVec v; v = dv;`
  gives a direct copy.** Use it only where the original shows the direct copy: it raised
  `CreatureManager::ProcessLocatorLOS` from 69% to 96% (2026-11-30) but lowered
  `ProcessNodeLOS` and `WaterArc::Render`.
  - A `for` search loop whose original has an `if (0 < N)` guard with the base pointers
    loaded inside is `i = 0; if (0 < N) { ptrs; do { ... i++; } while (i < N); }`
    (`GetReflectionMtx`, 67% to 85%).
  - `push L"?" (WIDECHAR)` on a char-string call means the original passed a wide literal:
    `(char *)L"?"`.

- **A store between a test and a later load stops MSVC caching the test in a register:**
  `seg->X = -1;` before `locs = seg->...` gives the original's two `cmp [eax+0x58]` tests.
  - When the original's non-NULL string-match arm falls through after `test eax, eax; je`,
    write `if (NuStrIStr(..) != NULL) {..} else {..}`.
  - Two arms ending in the same copy to different destinations (`lea edx, [..]; jmp shared`)
    are a destination pointer local plus one copy after
    (`LevelManager::ResetPuzzleSegmentLocators`, 71.6% to 85.2%, 2026-11-30).
- **A source-level join of float arms is not the original's post-codegen cross-jump:** it
  spills the live float (`fst`), so keep float tails duplicated per arm
  (`Creature::GetShieldMtx`).

- **Unsolved: the original cross-jumps identical `call operator*; call operator+; 16-byte copy`
  tails across three arms (`ClosestPointOnTriangle`); ours repeats them per arm.** Also open:
  a parameter slot reused as a local (`NuFileRead` returns from `fh`'s slot) gives a 4-byte frame
  difference, but reusing `fh` as `bytes` alone lowered the score (2026-11-30, engine wave 15:
  0 of 6).

- **When the original copies a member struct through a register (`lea eax, [esi+0x940]`, loads
  off eax), declare the local where it's first set (`VuVec hitVec = LastHitVec();`), and assign
  the fields in the order the original loads them** (`FPSPlayer::ProcessHitZone`, 79.2% to 99.6%
  effective, 2026-11-30).

- **A 16-byte row copy through lea'd source and destination pointers is a `VuVecData` struct
  copy (`*(VuVecData *)&a = *(VuVecData *)&b`).** A `VuVec` assignment inlines to direct
  moves. Check each site: one of `PickupManager::Slot30`'s three copies wants the plain form
  (83.5% to 91%, 2026-11-30).

- **When the original reloads a member after a call that ours keeps in a register, drop the
  cached local and write every use as the member.** MSVC then keeps the value in a register
  until the first call and reloads it after, as the original does
  (`FaceResidentManager::LoadAll`, 91.7% to 99.0%, 2026-11-30). Changing only one use made it
  worse (54%): convert all of them.
- **The static matrix-multiply family (`MtxMul` in download.cpp, GenWeapon.cpp,
  LoadingScreen.cpp and `EffectsMtxMul`; 88.8%) has two sums MSVC groups differently.**
  Bracketing them regroups four others; bracketing all twelve makes fgroup say 12 of 12 SAME,
  but the score drops to 66%. The next idea is a different source shape (a per-element macro
  or inline helper), not reordering.

- **To tell a cached local from a re-read field, look for reloads after calls:** the first
  use after a null check is CSE'd either way. A reload after a call means the source wrote
  `ai->field`, not a local (`AIFollowPathAwayFromDestination`). A field read once and used in
  two tests right after is a local (`GUIList::CreateDynamicEntries`, 72.7% to 91.4% with
  `while` in place of `if` + `do`/`while`, 2026-11-30).
- **Gluing a multi-arm early-return function's shared tail with gotos can make the layout
  worse** (`WithinConnection`: 72% to 52%, reverted).

- **Two node pointers each adjusted by a separate `add +4` before being pushed means named
  locals:** `na = &nodes[i]; nb = &nodes[j]; f(&na->p, &nb->p)`. An inline `&nodes[i].p` folds
  into a `lea` (`RowMoveWander`, 84% to 98.8% with the compare operand order and a store
  order, 2026-11-30). A pointer `==` test's operand order sets which member loads first.
- **A failure path the original jumps into another arm's identical tail is a label on that
  tail plus `goto`** (`DebrisProcessControlChunks`, 81.3% to 83.8%).
- **A global tested once and then reused (`>= 0`, then `!= 0`) needs a local**, so its flags are
  reused (`GUIMaker::Render`, 95.5% to 97.3%).

- **Unsolved: a store our MSVC drops as dead that the original keeps.** `NuSoundPlayStereoV`
  stores `i.SSampleR`/`i.SSampleL` before its loop and again at the exit. Storing to the struct
  earlier, or making the field the loop variable, didn't bring it back (2026-11-30). The same
  wave (6 small engine functions, 0 raised) found nothing source-steerable in float product
  order (`NuMtxInvRSS`) or in `AddRotated`'s sum grouping (`RigidMass::IntegrateVelocity`).

- **When a score stalls at 97-99% on a jump to the return block, check each early exit's return
  value.** `Action_NidhikiGroundedState` returned 1 for a dead creature where the original
  returns 0 (89.4% to exact with the fix, 2026-11-30).
  - Its `-TC_ROW(...)` was read through `operator-`'s returned pointer:
    `const VuVec *n = &(-x);`, an MSVC extension the clang build replaces (docs/clang.md). A
    `const VuVec &n` reads the stack copy.
- **Answered in round 69 (the rule is in the Round 69 bullet): `fld z; fmul st(1); fstp; fstp st(0)` on the last of three scaled components,
  against our in-place `fmul [mem]`** (`CreatureManager::ProcessPush`,
  `PickupManager::GenerateDynamicEllipse_`, `NewStatusAchievements::SubProcess`). A named local,
  a block-scoped local and an inline in-place helper didn't change it. Round 58 (all three tried again):
  round 22's ScaleRow3 and ScaleRow3b out of place, in both operand orders and with the scale expression at
  the call; a 3-iteration loop; a one-component by-value helper; the VuVec operators; a 4-component helper.
  None changed it. A fourth use of the scale (`Impulse.w = Temp.w * s`) does give the original's explicit
  pop (GenerateDynamicEllipse_ 96.81%), but the original stores no w there. The opposite residue, ours keeping
  the value live where the original ends with `fmul [mem]`, is in GUI_DrawBossHealthIcon (barHeight); inlining
  barHeight at one or every use did not fix it.
  - Fixing one hunk can shift code size and drop the original's loop-head padding
    (`jmp; lea esp, [esp]`), lowering the score until the other size differences are fixed.

- **An out-of-line member call whose `this` register came from an earlier `lea` (`ecx =
  &R.Normal`) means a named pointer to that member, used for both the arithmetic and the
  call:** `VuVec *N = &R.Normal; ... N->operator*(t)`. `S.Field = Tmp = Call();` (a temp plus
  a chained store) copies a returned VuVec as the original does: x and y through float
  registers, z and w through memory (`SphereGeom::RayCast`, 82.5% to exact, 2026-11-30).
- **When the original builds a vector in one slot and copies it to another, declare the copy
  as the variable and leave the next call's output a bare local:**
  `VuVec m2 = Origin - C0; VuVec m;` (`RayCastCapsule`, 77% to 99.2%).
- **A function-static's position among the locals' initialisers decides whether its guard
  test comes before or after their stores** (`BuildWaterTable`, 94.5% to 97.3%).

- **Where the original re-reads a global (`mov eax, [global]`) that ours has in a local, pass
  the global itself;** where it keeps a global in a register across a call, it had a local.
  A pointer field reloaded before every store (`mov ecx, [ebp+0x28]`) means the original wrote
  `((T *)item->field)->x` per statement (`NuRndrGScnObjClipFlag`, 82.3% to 93.4% with the
  per-arm material calls of `NuRndrQueueGobj`, 2026-11-29).
- **Per-arm calls in place of a ternary argument have the signature
  `push const; je; push A; jmp join; push B; join: push esi; call`**
  (`ShaderGenWritePixelShader`, 92.9% to 97.1%).

- **Keep functions the original's linker folded (/OPT:ICF) as separate functions in the source.**
  Registering `SerialiseInt` in place of the folded `SerialiseShort`/`Float`/`Enumeration`
  raised `EdRegistary::RegisterBaseTypes` from 67% to 82%. The 18% left proves the original
  source had separate functions: with one function MSVC hoists its address into a register,
  which the original doesn't. Rejected (2026-11-29); `tools/offsetmatch.py`'s `FoldedCallees`
  handles the folded calls instead.
- **In a sibling of an already-exact function, copy its statement order exactly.**
  `DynoScene::BionicleCast` went from 64% to 98% (2026-11-29): `Geom *Closest = 0;` before
  `VuVec Extents(...)` was worth about 30 points, and the `Mag > 0` arm first about 4.
- **A shared failure tail across several `hit == 0` tests is nested `if (hit != 0) { ... }`
  blocks falling through to one `x = -1;`,** not early returns (`CastPart`: 92.4% to 99.3% with
  a logic fix). The fix: we overwrote the `time` parameter with a magnitude, and the original
  keeps the magnitude in its own local; its operand reads the parameter slot.
- **Two ACT functions with the same text (`Action_GoToNode`, `Action_GoToNodeRandom`) rise
  together:** check siblings for the same pattern.

- **When the original addresses a member struct through a register (`[edi+4]`...), give it a
  named pointer:** `VuVec *q = &Rotation; q->x = inv * q->x; ...`
  (`RigidMass::IntegratePosition`, 87% to 99.3% effective, 2026-11-29).
- **`OldRayCast`'s merged return carries over to its siblings** (`DynoScene::RayCast`: 90.7% to
  96.1%).
- **Ghidra hides struct-copy locals:** `EllipseGeom::RayCast` keeps local copies of
  `Origin`/`Normal`/`SpherePos` that Ghidra doesn't show. Removing them shrank it by 150 bytes
  and lost 47 points.

- **The `*_TauntOpponent` family (Rahkshi, Panrahk, Lerahk, Vorahk; 90.3%, 2026-11-29) has no
  logic bug.** Only Sidorak's had one. The original's hit-branch store order
  (`LastHitBy = 0` before `Invulnerable |= 1`) makes the top half match byte for byte, but the
  score falls (88.8%) while the tail's registers differ: `CharInst` in edx before `push 1`, and
  `CurrentBoss` reloaded into eax. Put the reorder back in all four once the tail matches.
  - Judge such a change by bytes matched, not only by the percentage.

- **A struct local initialised where it's declared (`VuVec Min = Ray.Origin;` at the point of
  use) schedules differently from declare-then-assign.** `DynoScene::OldRayCast` went from
  77.5% to exact (2026-11-29), 83.7% to 96.7% from this step alone. The rest:
  - a chained `a.f = b.f = x.f`, which gives `fld; fld st(0); fstp; fstp`;
  - a merged return: `Ret = TERRAIN; goto done;` in the hit arm, then `Ret = Closest; done:`.
- **`mov ecx, [Global + 0xNNN]` where ours reads `[reg]`:** inside a member of that same global,
  the original used the global by name (`SoundVoiceManager.factory`, not `this->factory`).
  `SoundVoiceManagerPC::Init` went from 79% to exact, with an `HRESULT hr = ...; if (hr < 0)`
  local for the original's `cmp eax, ebp` against its zero register.

- **The original's linker folded identical list classes, so it stores `GUIWindowList::vftable`
  for `GUIActionList` and `GUIQueryList` members too.** Retyping `GUIMaker`'s `actions` and
  `queries` as `GUIWindowList` lifts `GUIMaker::~GUIMaker` from 91.5% to 98.3%. It costs the
  constructor 0.5 points, because MSVC then CSEs the vtable address into a register. Not
  applied (no-loss rule); a candidate if the constructor's CSE can be avoided (2026-11-29).
- **A function-wide zero register (`xor esi, esi`, then `cmp x, esi`, `push esi`) against the
  original's immediates and `test` isn't steerable from source** (`DebFree`,
  `CursorTool::Process`, `DebrisDraw`).
- **Two adjacent global stores can come out in the opposite order to the source;** swap them
  when the original's order is the reverse of ours (`charbaseDefineCharacterByName`).

- **A loop making several calls on `&Arr[i].field` needs `p = &Arr[i]` in a local** to get the
  original's single element pointer with field offsets. Indexing `Arr[i]` per call re-reads
  the base and recomputes the index each time (`SplineEditor::Serialise`, 79% to exact,
  2026-11-29; the same pattern as `MemStateReadPending`).
- **A member float the original copies to a stack temp and later `fadd`s from was a float
  local updated in place:** `x = m->draw_x; x = v->x * s + x;` (`DrawMenuEntryEx`: 89.6% to
  96.6%; separate result locals gave 95.4%, the direct member expression 91.6%).
- **`r = r*16/r2; z = (int)r; z++;` and `z = (int)(r*16/r2); z++;` compile differently.** The
  second folds a `-16.0` the original doesn't have (`IndexLights`: 80% to 77%). Take the
  temp-or-not from the original's code.
- **An early-out `if (f > 1) { *t = 1; return 1; }` before the clamp gives the original's
  `fcom; test ah, 0x41; jne`, where `if (f <= 1) {...} else` gave `jp`**
  (`ClosestPointsLineLine`). `!(x >= 0)` and `x < 0` also compile differently (-8 points).

- **A struct local with one live field still has its whole slot in the original: write the
  struct copy.** `dir = *(NUVEC *)&m._20; NuAtan2(dir.x, dir.z)` gave `CUT_DrawCharacter` the
  original's frame. Assigning only the used fields lets the dead `dir.y` store go: 77% to 97%,
  then 99.75% with `face_anim` read before `joint_anim` as the original loads them
  (2026-11-29). `explain.py`'s frame signal and Ghidra's gap between two locals found it.
- **Order a branch's arms by the compare the original falls through on.**
  `CollideWithContextMovement` went from 89% to 97.9% (2026-11-29). The original's
  fall-through is the "!= 0" copy, with the "== 0" call after it, so the fix was
  `if (x != 0.0f) { copy; return 1; } call; return 1;`. The same held for `if (Dot2 > 0)
  {front} AddScale...` against `if (Dot2 <= 0) {...}`. A float compare's form also fixes its
  NaN arm, and the original's flag test shows which form it used.
- **`fld [1.0]; fcomp st(1)` is `1.0f < X`, and `fld X; fcomp [1.0]` is `X > 1.0f`;**
  `explain.py`'s float-sum note shows which side the constant sits on.
- **A residue class can improve while the score drops.** A register swap on every line costs
  more than a structural fix gains (`Action_EngageOpponent`), so judge by the diff.

- **Build a member vector in place with the `VuVec` operators rather than through a temp.**
  `DynoScene::OldSphereCast` went from 72% to 98.5% (2026-11-29). It used to build
  `VuVec d = a - b; Result.HitNormal = d;` and scale with component-wise `.x *= s`. The fix
  was `Result.HitNormal = a - b; Mag = Result.HitNormal.Magnitude();
  Result.HitNormal *= Inv; ... *= Depth;`: `operator*=` gives the original's
  `fld st(0); fmul [m]; fstp [m]`, and the change also undid a register swap of the two
  reference parameters.
  - The same pass found a logic bug: we read `Result.EPoint` (+0x40) where the original reads
    `HitPoint` (+0x10). When a region's score barely moves, check member offsets.
- **A `goto` to a shared tail can reproduce the original's tail merge and still lower the
  score**, because the stores schedule differently (`NuTexAnimEnvProc`: 89.2% to 87.1%,
  reverted).

- **A loop writing consecutive fields of `arr[i]` gets a strength-reduced pointer anchored at
  the first field it uses; a `T *p = &arr[i];` local moves the anchor.**
  `Profile::MemStateReadPending` went from 95.2% to exact with
  `p = &Pending[i]; p->Indx = ...; p->X = ...`, the form its sibling `MemStateWritePending`
  already used (2026-11-29). Try it when a loop's `lea R, [base + IMM]` differs and the stores
  match. The reverse holds for reads: hoisting `ptr->Name` into a local in the `FindSplines`
  loops dropped them from 94% to 58%.

- **A shared inline constructor's store order changes the scheduling of every caller.**
  `MemoryBuffer` computing `Remaining` first lifted `xGScene` from 93% to 98.8% (counted),
  `xCreaturePerm` from 88% to 96% and `xCutscene` from 92% to 94%. It cost
  `LoadWeaponCutscenes`, which now builds its buffer with the default constructor and
  `Initialise()` in declaration order; both are in the PS2 prototype's `MemoryBuffer`
  (2026-11-29). Try a shared inline's order before touching each caller, and check its other
  users.
- **The inlined pooled `new` comes in two shapes, chosen per call site (solved 2026-11-30).**
  - **The two shapes:** `Memory::Alloc` keeps the pool head and the block in separate
    registers (`RigidBody::SetSpecial`, `AddShape`, `CompoundGeom::Clone`, the contact code).
    `Memory::AllocEarly`, the same pop with an early return, leaves the block in eax.
  - **Selecting it:** write `new (0) T` (the `__forceinline operator new(size_t, int)`) at the
    sites whose original has block-in-eax. That made `DynoScene::CreateBox`, `CreateSphere`,
    `CreateEllipseY`, `Agent::UpdateManifold` and `Platform::Platform` exact.
  - **Per site, not per class:** `new CompoundGeom` has the old shape in `Clone` and the early
    one in `CreateShape`.
  - **Watch the destructors:** `new (0)` for a class whose scalar deleting destructor is
    emitted in the same file can push `Memory::Free` out of line (`SphereGeom`: 100% to 55%).
    Check the destructors in the regress output.
  - **Make `Memory::Free` `__forceinline`.** As a plain inline hint, the extra forced
    expansions that `new (0)` brings push it out of line in a deleting destructor emitted
    in the same file (100% to 55%).
  - **Site-by-site results (2026-11-30):**
    - Kept: `LoadFromDynoBlock2` (78% to 91%; its joints stay plain `operator new` calls).
    - Kept: `RigidHelper::CreateObject` (61% to 93.5%) and `CreateShape`'s Sphere, Capsule and
      Box (42% to 57%).
    - Wrong or neutral, so left plain: the Island, KdTerrain and Agent sites in `DynoScene`'s
      adds, and the Clone sites.
- **A pointer-stepped loop keeps stores to a local array that nothing reads; an indexed
  `arr[k].x = ...` loop lets MSVC drop them as dead and shrinks the frame**
  (`NuPartSetRepeatBox`: 52.6% to 18% indexed; 55.7% with the pointer loop ending on the other
  array's pointer, `c < &corners[8]`).
- **Frame size isn't the goal on its own.** Merging branch-scoped locals into function scope
  gave `BroadPhase::AABBCastColliders2D` the original's exact frame (0x884) while the score
  fell from 49.6% to 43%. More callee-saved registers on our side (4 against 2) means we cache
  values in registers that the original keeps in memory: a source-shape question, not a
  missing local. Most -0x10 to -0x40 frame gaps in game code look like by-value `VuVec`
  temporaries or locals MSVC dropped (2026-11-29 frame pass: 2 of 14 raised, none fixed).

- **`?:` vs `if`/`else` when storing a float through a pointer.**
  - `if (c) p->x = a; else p->x = f();` stores in each branch, the constant with
    integer moves.
  - `p->x = c ? a : f();` leaves either value on the x87 stack and stores it once
    after the join (`fld [a]; jmp` / `call` → `fstp [p->x]`).
  - In `NuAnimCurve2SetApplyToJointTransLoc` the scale curves use `?:` but the
    rotation and translation locals use `if`/`else`. Getting the scale part right
    also fixed the whole function's register allocation (72% → 99%).
- **A block-scoped struct local can share stack with spilled locals.** Declaring
  `NUVEC inv_scale` inside its `if` block let MSVC put it over `r`'s spill slots. The
  frame went from 0x3c to the original's 0x30.
  - The PS2 local list hints at this: `inv_scale` comes after the locals of inlined
    helpers, so it was declared in an inner block.
  - Scalars too: `instNuGCutDebrisLocatorUpdate` gives the finite-debris `key` the slot
    of `rate`, which is dead by then. Declaring `int key` inside that `if` block saved
    the 4 bytes (85% → exact). The PS2 lists `key` with the function's other locals.

- **Keep stubs in `*_stubs.c`, not in the file they belong to.** A trivial body is
  visible to the same file's callers even without inlining. With an empty
  `NuAnimCurve2SetApplyToJointTransLoc` in `nuanim.c` its wrapper dropped the call
  (0%), and a `return 0.0f` `CalcValEx` took its caller from 96% to 51%.

- **Only `__inline` functions are inlined (`/Ob1`).** The original was built with
  `/O2 /Ob1`, the setting VS .NET 2003's Release configs use (as far as I know), not
  `/O2`'s implied `/Ob2`. The proof is `NuSPrintfW`: it inlines `NuStrLenW` but
  calls `NuAsciiToUnicode`, and under `/Ob2` no source order or shape stopped
  `NuAsciiToUnicode` from being inlined. When the original inlines a helper,
  mark the helper `__inline` (it still gets an out-of-line copy if something calls it
  that way): `NuStrLen`, `NuStrLenW`, `NuStrRChr`, `NuToUpper`, `NuToLower`,
  `NuToUpperW`, `NuRandFloatSeeded`, `NuRandIntSeeded`, `NuVecSub`, `NuVecCross`,
  `NuVecMagSqr`, `NuVecMag`, `NuGetWChar`, `NuFParUnGetWord`, `NuFParClose`,
  `NuFParInit`, `NuFreeFPar` so far. Whether the compiler then inlines a given call
  is still its own choice (`NuStrNCmp` calls `NuStrLen`, `NuStrGetExt` inlines it).
- **A `static __inline` helper can be inlined at one call and called at another.**
  `instNuGCutSceneCalculateCentre(icutscene, mtx)` has an out-of-line copy (`eax`/`ebx`)
  that `instNuGCutSceneSetPos`/`SetMtx` call. `instNuGCutSceneInit` has the body
  inline, minus the matrix part, because it passes `NULL`. Marking the helper `__inline`
  matched all four functions.
- **A large caller can refuse a `static __inline` helper; use `__forceinline`.**
  `instNuGCutSceneSwapBuffers` stayed a call inside the 2 KB `instNuGCutSceneUpdate`
  until it was `__forceinline`. `quitStreamingCutscene` stays exact with the same helper.
- **A helper that returns a status: put the failure branch first.** With the swap
  helper inlined, `if (instNuGCutSceneSwapBuffers(icutscene) == 0) { fail } else { … }`
  reproduced the original block order: the `doublebuff` else-branch and the failure
  block placed after `copyAnims` (91.2% → 93.4%). `if (swap) { … } else { fail }`, and
  `||`, nested or result-variable forms of the helper, kept them inline.
- **A list walk whose head is loaded first: assign it before the other statements.**
  `NuGCutSceneSysUpdate` loads `active_cutscene_instances` into `esi` before bumping
  the synchro counter. `icutscene = active_cutscene_instances;` as the first statement
  (then `while`) gave that and the original's registers (77.6% → 100%); a `for` that
  starts the walk after the counter code doesn't.
- **A `/GS` cookie with no buffer on the stack: an unused local array.** Under `/GS`, any
  local array over 4 bytes gets the function a cookie, and an unreferenced one takes no
  stack space. `createslotfolder`, `saveloadASLoad`, `ASSave` and `saveload_getinfo`
  have cookies (`push ecx` or one extra stack word) and no array in use; an unused
  `char unused[256]` matched all four. Arrays of 4 bytes or less (`char[4]`, `int[1]`)
  don't trigger it.
- **`f(g(x), "const")`: the original calls `g` before pushing the constant.** MSVC
  pushes arguments right to left, so with the call nested it pushes `"rb"` first, then
  calls `fullslotname`. `path = fullslotname(slotid); fp = fopen(path, "rb");` calls
  first and also defers the call's stack cleanup into one `add esp` (65% → 100% in
  `saveloadASLoad`).
- **`for (…; lp++, data++)` increments the counter first.** `NuFadeObjInit` walks a
  group's `FadeInfo` array with a pointer and counts with `lp`; the original bumps `lp`
  before the pointer. `data++` as the loop body's last statement put the pointer first
  (effective → exact).
- **x87 sums: grouping matters, term order doesn't.** In `NuFadeObjUpdateArray` every
  order of `dx*dx + dy*dy + dz*dz` compiled the same; `dx*dx + (dy*dy + dz*dz)` gave
  the original's (96.4% → 100%).
- **`a = b = c = k` stores `c` first.** `NuFadeObjCreateMtx`'s min/max start values are
  stored z, y, x; `minx = miny = minz = 10000000.0f;` does that, and leaves the last
  max in a register as the original does.
- **Stores to a file's static globals can be sunk; the PS2 order may still be the
  source order.** `NuFadeObjSetup` writes `maxwindmats` between the read and the write
  of `buffer->intaddr`. Writing it first, as the PS2 does, gave that; writing it next
  to the `+=` made an `add [mem]`. MSVC knows a buffer pointer can't alias a static
  whose address is never taken. `NuFadeObjCreateMtx`'s group-field stores also matched
  in the PS2 order.
- **An empty stub in the same file is optimized away at its call sites.** With
  `NuWindUpdateArray` stubbed in `nuwind.c`, `NuWindUpdate` compiled to a bare `ret`.
  Keep stubs for functions that their own file calls in a separate stubs file.
- **A float constant one ulp off can be a folded product.** `NuWindCreateMtx` stores
  `0x3a23d70b`; `0.000625f` rounds to `0x3a23d70a`, but `0.025f * 0.025f` (the
  `movespeed` it sets just before, squared) folds to `0x3a23d70b`.
- **Register choice for parameter copies follows the order the fields are assigned.**
  `NuWindCreateMtx` loads `count` first because `grp->objcount = count;` comes first;
  in `NuWindDraw`, saving `_23` before `_33` gave the original's `eax`/`edx`. Each was
  97–98% until reordered; the permuter's moves didn't find either.
- **A jump table that starts at case 0: an explicit `continue` case.** `NuFmvPlayV`'s
  token switch indexes its table from 0 although tokens 0, 1, 3 and 9 do nothing. A
  `while` loop with `case NUFMV_PLAYTOK_NULL: break;` (or `default:`) gave a table from
  2 (`add ecx, -2`). A `for (; tokid != END; tokid = va_arg(...))` loop with
  `case NUFMV_PLAYTOK_NULL: continue;` keeps case 0 in the table, and `continue` still
  jumps to the same next-token fetch (65% → 100%).
- **`if (f() == 1) { g = 1; return 1; }` stores `eax`, not the constant.** `NuFmvOpen`
  stores the result after the compare; assigning it first (`g = f(); if (g == 1)`)
  stored it before. MSVC reuses the register it knows holds 1.
- **C++ files.** The PC movie player is C++ (`.cpp`, `/EHsc`). C headers are included
  inside `extern "C" { }`, and functions it calls from C stubs are declared
  `extern "C"` too. `va_arg` can't take a function-pointer type directly (`va_arg(args,
  void (*)(void))` is a syntax error under MSVC 7.1); use a typedef.
- **`xor eax, eax` before testing a fresh `malloc`: an early `return NULL`.** With
  `if (tex != NULL) { … } return tex;` the zero for the `memset` came after the test;
  `if (tex == NULL) return NULL;` hoists one `xor eax, eax` for both
  (`BinkTexturesCreateSingle`).
- **A loop-invariant computed before the loop test is a local.** `BinkCreateTexture`
  computes `bpp * width` before testing the row count; `memset(bits, 0, bpp * width)`
  inside the loop computed it after. A `rowbytes` local set before the loop matched.
- **A parameter copied onto itself is a separate local the compiler put in its slot.**
  `BinkTexturesDrawTiled` has `mov edx, [esp+0x28]; mov [esp+0x28], edx`: the original
  walks down the rows with its own `cy = y` rather than changing `y`.
- **The reverse of sinking: a global the original reloads, or won't move a store past,
  isn't static.** `BinkD3DInit` reloads `bink_d3d` after each store through it and
  keeps the `hwnd` store ahead of the `bink_dsound` one. `BinkPlayerOpen` reloads
  `player->bink` after storing `bink_volume`. With the three globals static, MSVC kept
  the pointers in registers and moved the store (71% and 84%). Non-static, both 100%.
- **A member pointer tested and then called through is a local.** `BinkPlayerClose` and
  `BinkPlayerLostDevice` load `bink_d3d->device` into the register that held `bink_d3d`
  (`mov eax, [eax+4]`) and call `SetTexture` on it. Written
  `bink_d3d->device->SetTexture(...)`, the device went to `ecx` and was moved back
  before the call. `device = bink_d3d->device;` first matched (86% and 80% → 100%).
- **Float locals' stack slots follow the order of first assignment more than
  declaration.** `BinkPlayerRender` sets `y = 0.5f` before computing the two scales.
  Setting it after them swapped the slots of `y` and `yscale` (96.7%). With it first,
  five of the six declaration orders matched.
- **Two absolute values: in memory, or through a `result`.** `NuFabs`
  (`*(int *)&f &= 0x7fffffff`) compiles to `and [esp+n], edx`. `NuRainProcess`
  instead loads the bits into a register, masks them and stores them back to the same
  slot. That is `float result; *(int *)&result = *(int *)&f & 0x7fffffff; return
  result;` (86% → 95.6%). The PS2's debug info shows a `result` local in each inlined
  copy, there an `abs.s`.
- **Two global `+=`s are stored in the reverse of source order.** `NuRainProcess`
  stores `NuRainTwist` and then `NuRainWob`; the source updates `NuRainWob` first.
- **Parentheses pick which pair of factors MSVC multiplies first.** Factor order inside
  one product doesn't matter, but `NuRainProcess` multiplies `(dist + 8) * dist` before
  the cosine term. `(cos * 0.25f + 0.75f) * ((dist + 8.0f) * dist)` gave that;
  `(dist + 8.0f) * dist * (...)` multiplied the cosine term in first.
- **D3DX calls go through an import thunk.** The D3DX headers don't declare
  `dllimport`, so `BinkPlayerRender` calls `D3DXMatrixOrthoLH` at a `jmp [import]`
  thunk (`0x587dce`); `library.h` names it for reccmp. `d3dx9_30.dll` exports
  undecorated names, so `tools/lib/d3dx9_30.def` has `; NAMETYPE: UNDECORATE` for
  `tools/implib.py`. `D3DXMatrixIdentity` is inline in the SDK (the zeros stored last to
  first, then the ones); our `nu3d/d3dx9_api.h` repeats it.
- **Keep the PS2's unused parameters; MSVC drops them itself.** `instNuGCutSceneStop`
  tests `inverted` and then calls `instNuGCutCharSysStop` the same way on both sides.
  On PS2 the two calls pass different frames, a parameter the PC function doesn't use.
  With the parameter restored, the `if`/`else` reproduces the leftover test, and the
  callee still takes only the instance.
- **One helper, inlined in one caller and called by another: a `static __inline` copy.**
  `NuStringTableLoadCSV` inlines `NuAsciiToUnicode`, but `NuSPrintfW` calls it; marking
  `NuAsciiToUnicode` `__inline` got it inlined into `NuSPrintfW` too (exact → regressed).
  A file-local `static __inline AsciiToUnicode` used only by `LoadCSV` matches both. The
  original probably had a macro or a private copy there.
- **Function order in an object.** `/O2` implies `/Gy`, so each function is its own
  COMDAT, emitted in source order, except that a function calling one defined *later* in
  the file (i.e. not compiled yet) is deferred to the end of the object, whether or not
  the call ends up inlined. In
  nustring the case-insensitive functions, which call `NuToUpper`/`NuToLower`, come
  last in the exe for that reason. reccmp doesn't care about order, but it explains
  layouts that look shuffled against the PS2 file, and a later-defined callee still
  inlines. A `static` function also gets a custom register calling convention.

- **Inline helpers have exact semantics.** BH's `NuFdiv(a, b)` returns 0 if *either*
  operand is 0 (two compares in `NuQuatSlerp`). With a constant numerator the extra
  test folds away, so `NuVecMtxTransformH` matched with the wrong definition. Getting
  it right lifted `NuMtxAlignZ` from 63% to 94.5%. Likewise `NuFabs` clears the sign
  bit through memory (`mov eax, [x]; and eax, 0x7fffffff; mov [x], eax; fld [x]`), not
  `fabs` (`NuEquiv`, `NuMtxAlignZ`).
- **Check saga's structure against the asm.** saga targets a later engine, which added
  things BH doesn't have: `NuMtxMul/MulH/MulR` branch on `m == m0 || m == m1`, while BH
  always builds into a local and copies (`sub esp, 0x40` … `rep movsd`); `NuMtxInvRSS`
  checks for a zero determinant, BH doesn't. Fixing structure first took these from
  14–38% to 55–70%.
- A wrapper that only calls another function with the same arguments compiles to a bare
  `jmp` (the PC `…VU0` thunks).
- **Inlining depends on what else is in the file: recursive `__inline` cycles.**
  `NuDatFileSeek` → `NuFileSeek` → `NuMemFileSeek` → `NuDatFileSeek` is a cycle of
  `__inline` functions, and MSVC has to stop inlining somewhere. An `__inline`
  function's out-of-line copy is emitted when something first calls it out of line, and
  where it lands decides where the cycle is cut. The original cuts at `NuDatFileSeek`'s
  own call to `NuFileSeek` (its copy is emitted in place and calls `NuFileSeek`). A first
  version of `NuDatFileLoadBuffer` that called `NuDatFileSeek` directly moved that copy to
  the end of the object, after `NuFileSeek`; it then inlined the whole chain, and every
  other caller's inlining changed (`NuDatFileSeek` 100% → 49%, `NuDatOpenEx` 98% → 62%).
  The original `NuDatFileLoadBuffer` seeks through `NuFileSeek` (its asm calls the
  inlined chain's `NuDatFileSeek`, not `NuDatFileSeek` directly from the source); written
  that way it sits in `nufile.c` without disturbing anything. Found by delta-debugging
  `nufile.c` down to the five functions that still showed the effect (compile, list
  emission order and remaining calls as `tools/msvctest.py` does, drop function blocks
  while the effect persists). When a new function makes matched neighbours regress, look
  for an `__inline` cycle and for which entry point the new code calls.
- **Keep stubs in a separate file anyway.** Under `/Ob1` they aren't inlined, but a
  caller compiled after a callee in the same file uses the callee's actual register
  usage: `NuDatFileSeek` (deferred behind the `NuFileSeek` stub) kept a pointer in `ecx`
  across the call because the stub didn't touch it (30% → 100% once the stubs moved to
  `nufile_stubs.c`).
- **Identical functions are folded (`/OPT:ICF`).** The PC's memory-card layer is a set of
  `return 0` functions, all folded into one copy at `0x57a600`; one stub stands for all of
  them. Likewise every empty `void` PS2 hardware hook (`NuPSFileInitDevices`,
  `NuVideoSetSwapModePS`, …) is one function at `0x5af030` with 247 callers.
  `nucore/folded.h` maps the original names onto unprototyped stubs (`pc/folded_pc.c`). An unreferenced `static` function is dropped entirely, so its
  marker can only go in once something calls it (`AquireFileBuffer`).
- **`add reg, 0x10; jne` loops over a static array are `for (p = array; p != NULL; p++)`.**
  The pointer never becomes NULL, so the loop only ends via a match; the compiler keeps
  the useless test (the extension table in nufile).
- **An `__inline` function with no caller in its own file isn't emitted.**
  `NuFileSeek` is `__inline` in the original (it's inlined into `NuFileEndBlkRead`), but
  marking it so before its inlining callers exist dropped it from the object and left
  other files' calls unresolved. Add the `__inline` together with those callers. Once
  it has callers, even only inlined ones, the out-of-line copy is emitted as well
  (`NuQFntEncodeUnicodeChar`, inlined into `NuQFntUTF8toQCode` and `NuQFntPrintLenU`).
  The PS2 debug info gives this away: inlined helpers' locals show up in the caller
  (`NuGScnLoad` lists `freeptr` and `rv` from `NuGScnBufferAllocAligned`, 42% → 100%
  with the `__inline`).
- **An inline helper's shape shows only in some callers.** `NuGScnBufferAllocAligned`
  matched out of line and in `NuGScnLoad` both as `rv = aligned; freeptr = rv + size;
  if (freeptr < end) { store; return rv; }`, but the callers that keep the result in
  another register (`NuGScnLoadFix`, `ReadMaterialSet`) copy it before the store:
  `freeptr = aligned; if (freeptr + size < end) { rv = freeptr; *p = freeptr + size; }
  else rv = NULL; return rv;`. Writing the helper out by hand in one caller and
  scoring forms with `permute.py --try` found it (both callers 100%).
- **A loop in an inlined helper isn't unrolled; the same loop written inline is.**
  `NuPSFileOpen`'s free-handle search became a 4× unrolled loop until moved into a
  `static __inline` helper (58% → 81%).
- **`static` functions get register arguments, and ours match.** `NuFileExtAdd` takes its
  string in `edi` and `AquireFileBuffer` its `FILEINFO *` in `edi`; writing them as plain
  `static` functions reproduced that without help.
- **Which parameters of a static get registers depends on their order.** `clipExtents`
  takes four of its six pointers in registers; declared `(mina, maxa, minc, maxc, min,
  max)`, MSVC put `maxa`…`min` in registers and `mina` on the stack, while the original
  has the four inputs in registers. Output-first, `(min, max, mina, maxa, minc, maxc)`,
  matched exactly. When a static's register set is off by one parameter, try another
  parameter order.
- **A static's register arguments only match once its callees are real statics too.**
  With a plain `cdecl` stub for `drawClippedPortal`, `clipPortal` allocated registers
  differently, and `clipExtents` (called from `clipPortal`) got another convention.
- **A folded empty function called with floats needs a prototype.** `NuRndrLine3dDbg`
  is ICF-folded into the unprototyped `NuEmptyFolded`; calling it directly would promote
  the floats to `double`. `folded.h` defines it as a call through a cast function
  pointer, which MSVC still emits as a direct `call`.
- **A global re-read after its own store is `volatile`.** `NuThreadCreateCriticalSection`
  compares the counter in memory, loads it, increments, stores, and loads it again for each
  use; a plain `static int` keeps it in `eax` (35% → identical).
- `__FILE__`/`__LINE__` call sites: pass the original line explicitly (`NuMemAllocAt`);
  `#line` breaks reccmp's line mapping.
- **A big loop body can be a forced-inline helper, and the stack layout shows it.**
  `DisplayListLinkDynamicMtls` written as one function got the right instructions but the
  wrong spill slots and registers (79%). The PS2 prototype lists a second block of locals
  that repeats `dlm` and `dlist`, a sign of inlined helpers. Splitting each loop body into a
  per-material `static __forceinline` helper with its own `dlm`/`dlist` locals fixed the slots
  (94%); a plain `__inline` helper is too big to be inlined. Smaller pieces followed the same
  way: the sort-list unlink as an `__inline` helper taking the `NUSORTPRI *` (80% → 91%), and
  `DisplayListAddSortPri` marked `__inline`, which LinkDynamicMtls inlines while
  `NuDisplaySceneAdd` still calls it.
- **Storing a constant can reuse a register known to hold it.** `DisplayListAddSortPri`'s
  `if (sort_list == NULL) { sort_list = pri; pri->sys_next = p; }` stored `p`'s copy
  of the list head; the original stores the tested register itself, and its inlined copy
  stores a zeroed `ebx`. That came from `pri->sys_next = NULL` (97% → exact, and the
  inlined copy matched as well).
- **A value kept across a call is a variable, not a repeated expression.** MSVC doesn't
  CSE a memory load across a call. `NuDisplayListRndrSpecial` keeps a geometry's pointer
  in `ebp` from before `DisplayListCreateGeomTransformPS` to the item after it, so the
  source has a local for it (`next`). Sharing that local with the `&geom` out-parameter
  forced it into memory and cost a stack slot (61% → 65%).
- **Default-then-override vs. `if`/`else` for a forced value.** `forced =
  nurndr_forced_mtl; if (table && id) forced = table[id];` lost the original's
  jump-threaded blocks, where each source gets its own compare. Nested `if (table) { if
  (id) forced = table[id]; else forced = nurndr_forced_mtl; } else forced =
  nurndr_forced_mtl;` got them (65% → 79%; `tools/permute.py --try` scored six forms in
  one run).
- **A store that stays above a copy through a pointer: the target isn't a static.**
  `NuRndrSetSpecularMtx` sets `specular_power = 1.0f` and then copies `*m` into a
  static matrix. With `specular_power` static, MSVC knew `*m` couldn't alias it and sank
  the store to the end of the function, whatever the source order. As a plain global,
  the store stays before the `rep movsd`, as in the original (effective → exact).
  The same holds for loads: `NuMtlAddRndrItemEx` reads the pool count again after two
  stores through the item pointer, so the count is a plain global (67% → exact).
- **A single-caller helper called with `push` isn't static.** MSVC gives a `static`
  helper register arguments (`mov edx, esi; call`). `RndrStateBuildLightState`'s caller
  pushes its argument, and so do the PS2's non-static functions of the same name;
  dropping `static` matched both builders and their caller at once.
- **`s.x = s.y = s.z = v` stores z, y, x.** `NuRndrGetSpecularMtx` fills its scale
  vector backwards. The chained assignment does that; three statements store x, y, z.
- **A search loop with a fallback index is a `goto` out of the loop.**
  `NuMtlCreateEx` scans its store for a free material, and the original sets the index
  to 1800 explicitly after a failed scan, with the found case placed at the end of the
  function. `for (…) if (free) { update max; goto init; }` then `ix = 1800; init:` got
  that layout (`break` out of the loop didn't).
- **MSVC unrolls a fixed loop over a small array.** `NuMtlRemove` checks all 24 render
  plane lists 6 at a time. Ours unrolled the same way; the remaining difference was
  `smlist[i] = smlist[i]->snext` (the original reads through the list entry) against
  `= mtl->snext` (33% → identical).
- **A clamp's constant shows how it was written.** `if (pri > 256)` compiles to `cmp
  ecx, 0x100; jle` and `if (pri >= 257)` to `cmp ecx, 0x101; jl`; `NuMtlRenderListAdd`
  has the second (65% → 76%; a `mtl` local for `item->mtl` made it exact).
- **A guard handled at the end of the function is an `else`.** `NuMtlSetAlphaTest`
  disables the alpha test for "always" in a block after the final `ret`. That came from
  `if (atst != 1) { … } else { disable; }`; an early `return` put it first (89% → exact).
- **Where a static lands isn't up to declaration order.** Ours split `numtl.c`'s
  uninitialised statics into several groups across `.bss`, with the order inside a group
  neither declaration order nor its reverse. A loop bound one past an array can name
  whatever follows it, as `smlist`'s end names `render_plane_order` in the original and
  `mtl_store` in ours. `tools/offsetmatch.py` counts that as identical (same offset from
  the same global), so there's no need to reproduce the layout.
- **A struct reached through a cast pointer local is a different access path.**
  `NuMtlShaderDescInit` writes the shader description inside `NUMTL`. A `desc = (NUSHADERMTLDESC *)mtl->desc` local
  put it in `edi` with offsets from there. The original addresses every field from `mtl`
  (`[esi+0xbc]`), so each access is written as `MTLDESC(mtl)->field` (38% → exact,
  together with the store order).
- **Two kinds of `fabs`: an in-place mask and a masked copy.** `NuFabs`
  (`*(int *)&f &= 0x7fffffff`) gives `mov eax, [x]; mov [p], eax; and eax, mask;
  mov [p], eax`. `instNuGCutLookAtLocatorUpdate` has `mov ecx, eax; and ecx, mask;
  mov [p], eax; mov [p], ecx`, with the value and the masked copy in two registers. That
  is `int i = *(int *)&f & 0x7fffffff; return *(float *)&i;`. The extra register moved
  every later temporary, and the function went from 92.6% to exact.
- **Unprototyped function pointers pass floats as doubles.** `void (*fn)()` called with a
  float pushes 8 bytes (`fstp qword ptr [esp]`). Give callbacks real prototypes as soon
  as the call site shows their arguments (`NUGCUTLOC_UPDATEFN`).
- **`push` before a branch: the same call on both sides.** `NuGCutSceneLoadAddr` pushes
  the last argument (`0`) before testing `preload`, then calls once with `eax` = 0 or the
  offset. `cond ? 0 : x` as the argument compiled branchless (`neg`/`sbb`/`and`).
  `if (cond) f(c, 0, 0); else f(c, x, 0);` matched: MSVC merged the two calls and hoisted
  the shared push.
- **Pops flushed before a call mean a shared tail.** In `NuGCutSceneLoad` the original
  pops the `NuStrLen`/`NuStrCpy` arguments before the last call. That call starts a
  block shared by three paths. Ending all three paths in one call in the source matched
  it (95% → exact).
- **Float field stores before bitfield updates.** In the gcutscn instance functions,
  the original loads the flag words first and stores `cframe`/`eval_frame` between the
  `and`/`or` and the bitfield's store. That comes from writing the float fields first and
  the bitfields after. With the bitfields first, MSVC uses `and [mem], imm` for a lone
  clear and nothing interleaves (`instNuGCutSceneReset`, `End`, `EndFirstFrame`,
  `JumpToEnd`: 78–92% → exact).
- **Short setters: try every statement order.** For stores to unrelated globals, MSVC
  keeps the source order but hoists loads and merges increments, so the asm order is
  only a hint. `RndrStateSetConstAlphaTint`'s six statements: the permuter's adjacent
  swaps reached 92%, and a `--try` file with all 720 orders found the exact one in
  2.5 minutes. It was the PS2 order (fields, then clear the cached state pointer, then
  `global_id++`, then the part's id++). That pattern then made the other setters of
  the file exact at once.
- **Load an argument into its variable first when the original loads it early.**
  `NuDisplayListCreateMtlDlist(mtl->dlist_mtl->mtl_item, …)` loaded `mtl_item` just before
  the push. The original loads it ahead of the buffer-offset arithmetic, which came from
  `item = mtl->dlist_mtl->mtl_item;` on its own line before the call (effective).
- **`and reg, c; test reg, reg` means the value came from two paths.** MSVC normally
  branches on the flags of the `and`. `NuMtlRenderSorted` (`0x541d00`) has `xor eax,
  eax; mov al, [ctx]; test al, al; jns default; and eax, 3; test eax, eax; jne` and then
  `cmp eax, 1`. Nested ifs on `context & 3` gave byte ops (`and cl, 3`), and a `switch`
  gave `sub eax, 0; je; dec eax`. What matched was a variable set on both branches:
  `pass = (flag && (ctx & 0x80)) ? ctx & 3 : -1` written as an if/else, then `if (pass
  == 0) … if (pass == 1) …`. Jump threading sends the `-1` path straight to the default
  code (88% → 95.5%).
- **Temporaries in exclusive branches: one variable per branch, as the PS2 named them.**
  `NuMtlAnimate` scrolls a UV offset through a float spilled across a `NuFloor` call. The
  original keeps the shader path's temporary in one stack slot and the PS2-style path's
  in the slot the layer loop's counter uses. One `t` for both, or `t`/`t2`, packed both
  into the first slot. `t` in the shader path and the PS2 locals `ou`/`ov` in the other
  got the original packing (97.3% → identical apart from an address).
  `tools/permute.py --try` scored every variant the same here (its in-process match
  doesn't follow the switch jump tables); reccmp per variant told them apart.
- **An index loop the original turned into a pointer: index the parameter itself.**
  `DisplayListCreateSkinTransformPS` walks a byte list at `skingeom + 8` with a pointer
  in `ebx` and recomputes the count each pass as `ebx + (-8 - skingeom)` (spilled), while
  `mtx` stays in a register. A `src = skingeom + 8` local indexed `src[mtxix]` compiled
  to `[ebx + eax + 8]` with a plain counter. Pointer loops gave a strength-reduced counter
  and one shared byte load. Narrow index types and a `break` inside the loop didn't
  help either. Writing `((unsigned char *)skingeom)[mtxix + 8]` in both places gave the
  original's code (43% → exact).
- **A value used on both sides of a call is a local in the source.** In
  `NuRndrQueueDrawList` the original computes a byte count once and uses it for the
  `Lock` call and for the `memcpy` after it. The expression reads a global, so MSVC
  can't carry it across the call unless the source stored it in a variable. A `size`
  local took the function from 85% to exact, register allocation included.
- **Float copies done with `mov` read their fields as ints.** `NuRndrEnd2d` copies vertex
  fields with integer moves; float-typed fields gave `fld`/`fstp` and a loop MSVC
  unrolled 4x. An all-`int` view of the vertex fixed both. Another detail: the original
  reloads the second corner's fields after each store. Separate pointer locals for the
  corners (`c0 = &v[0]`, `c1 = &v[1]`) gave those reloads; `v[1]` itself let MSVC keep
  the value. A `for (i = 0; i < n; i++)` counter got its separate down-counter
  (13.6% → exact).
- **x87 values that live across a call: the callee is a plain function defined earlier
  in the same file.** MSVC keeps floats on the x87 stack across a call only if the
  callee is a function it has already compiled in this file and knows doesn't touch the
  FPU (checked with `tools/msvctest.py`). An external function or a non-inlined
  `__inline` one makes it spill them to the stack. `NuQFntPrintCharW` keeps three
  glyph UVs on the FPU across its `NuRndrAddVtx3d` calls. With `NuRndrAddVtx3d` as a
  header `__inline` the frame was 12 bytes bigger (62% → 94%). Defining it as a plain
  function at the top of `nuqfnt.c` gave 98% (exact apart from one address). That's
  also where it sits in the binary, at the start of the font code.
  `NuRndrSphereMtx` (`nurndr2d.c`), which has the vertex add written out in its loops,
  gets that from its own `static __inline` copy (`NuRndrAddVtx3dInline`); the file's
  other 3D functions call the real one.
- **An unused parameter of a static function stays on the stack only if it's a struct or
  union.** MSVC dropped an unused `VARIPTR *buffend` from `CreateTimeBar`'s stack
  parameters (its callers then pushed one value fewer). The original pushes it, and the
  PS2 signature has `VARIPTR buffend` by value. Declaring it as the union, with callers
  passing a zeroed `VARIPTR` local, matched all three functions. A dead use like
  `if (buffend...) NuError(...)` didn't help: the use is optimised away before the
  parameter decision.
- **A test after the inner loop's guard is a load before the calls.**
  `NuMtlRenderItems` tests `mtl->rs`, calls two setup functions, then loops over the list
  without reloading it, and tests it again before the loop. `if (mtl->rs != NULL) {
  item = mtl->rs; calls; while (item) … }` kept that second test. Testing a local
  (`item = mtl->rs; if (item)`) let MSVC drop it (81% → exact).
- **A load between a compare and its branch comes from between two nested `if`s.**
  `copyAnims` loads `cutscene1->locators` between `cmp [locatorsys2], 0` and its `je`.
  `if (sys2 != NULL && sys2->locators != NULL) { sys1 = …;` put the load after both
  tests. Saga's shape, `if (sys2 != NULL) { sys1 = …; if (sys2->locators != NULL) {`,
  placed it and fixed the register allocation of the whole function too (58% → exact).
  `tools/permute.py --try` scored that variant 85%; reccmp said exact.
  `instNuGCutLocatorSysEnd` follows the same pattern. It reads `iLookAt->hgobj` right
  after the `CharInstNum` branch, which needs `if (CharInstNum) { hgobj = …; if (hgobj)`.
  A `hgobj` local is also needed so that MSVC keeps it across the stores to the material.
- **The same call with 1 or 0 is an `if`/`else`, not `x ? 1 : 0`.**
  `instNuGCutRigidSysReset` pushes `1` or `0` in two branches and joins at one `call`
  (MSVC merges the two calls). `NuSpecialSetVisibility(s, (flags & 1) ? 1 : 0)` gave
  `and eax, 1; push eax` instead. The PS2 has two calls.
- **Set a walk pointer before an unrelated block copy.** `EvaluateJointOrientationMtx`
  computes `Joints = &hgobj->joints[JointNum]` between loading the arguments and the
  `rep movsd` of the identity matrix, and walks parents with that pointer. With
  `*Mtx = numtx_identity;` first, MSVC rewrote the loop to carry the parent index and
  rebuilt the pointer at the top (40%). Moving the `Joints =` line above the copy
  matched it exactly.
- **Test the field you just stored, not its source.** `instNuCGutRigidSysCreate`
  copies `cutrigid->special.scene` into `icutrigid`, then tests the scene without
  reloading it. MSVC reuses the register only when the test reads the destination
  (`icutrigid->special.scene`). Reading the source makes it reload after the store,
  because the two may alias.
- **A sign test on a zero-extended byte means it went through an `int`.**
  `instGetLookAtLocatorInfo` does `movzx eax, byte [..]; test eax, eax; jl` before a
  bounds check. With `p[0] >= 0 && p[0] < n` MSVC dropped the test and compared bytes.
  Assigning the byte to the function's `int` loop counter first (`j = p[0]`) matched.
- **Subsystem pointers that survive a struct copy are locals.** `NewCopyAnims` keeps
  `cutscene->locators` in `eax` across each `rep movsd`. MSVC doesn't keep a field load
  across stores like that, so the source had `locatorsys = cutscene->locators`. Its
  trigger loop steps two pointers by 12. That comes from
  `trigger = triggersys->triggers; firsttrigger = first->triggersys->triggers` and then
  indexing `trigger[i]`. Both changes together: 7% → 96%.
- **A later loop's temporary in the dead parameter's stack slot is its own variable.**
  In `NewCopyAnims` the trigger loop spills its saved animation to the parameter's slot.
  The rigid loop's saved animation uses another slot. Reusing `stateanim` gave the rigid
  loop's slot; a separate `enableanim` gave the parameter's.

## Behaviour equivalence (2026-12-22)

The equivalence phase (docs/roadmap.md) asked of each uncounted function: given the same memory, arguments and
callee results, does ours make the same calls with the same arguments, write the same values to the same places
outside its frame, take the same branches and return the same value as the original? Register allocation, slot
numbering, instruction selection with the same result, block layout and the scheduling of independent work are
free. The method and checklist are in build/scratch/briefs/behaviour.md; the verdicts in
build/scratch/equiv/verdicts-*.txt. Later the same day v01 asked it of the 614 effective counted functions too
(build/scratch/equiv/effective-sweep.txt), and the order of a load, store or call, value-neutral today, was
restored where a plugin hook could observe it (Chris's decisions). What was found, by class, with the source form
that gives the original's behaviour:

- **Statement order from the automated searches.** Variant-search and permuter-batch commits reordered statements
  for score, and some moved a store through one pointer past a read through another that may alias it. MSVC does
  not move a store past a read that might alias it, so such an order comes from our source. Examples:
  `AddVariableShotDebrisEffectTimed5` (`dkey->toffy = pos->y; dkey->toffx = pos->x;`, where the original goes x,
  y, z, 0x4e65c2-0x4e65d6), `CreatureRoomStuff::Process` (two stores through the reloaded player pointer,
  0x432357, 0x432364), `Creature::Creature` (reads through `cdata` across stores through `this`,
  0x40ef6b-0x40ef86), `ReadTexAnimSet` (0x54a2f8-0x54a30b). The fix is the original's statement order. To find
  them, read each such commit's hunks in the function (`git show C -- FILE`); e10's events.py `--loads` lists the
  read-through-A, store-through-B pairs. They turned up in 3 of r02's 10 functions.
  - Store order is behaviour only where a source read could overlap the destination. When every source is in the
    function's own frame, or a global read before the stores (`BezierLinePos`: `*pos = pnts[5]`;
    `NewStatusBoss3D::Process`), no order is observable: "same", with the original's order held if it costs score.
    (2026-12-22, Chris's decisions: two such held orders were applied anyway, `BezierLinePos`'s y, x, w, z at
    0x52bb0b-0x52bb31 and `charbaseSetAnim`'s exit at 0x4c8ac8 (a01), and counted functions get the original's order
    too (e21, e22; next item); the others stay held.)
  - MSVC does interleave stores to known-disjoint offsets off one base: `AIMoveToDestination`'s
    `goalp = tgtp; goalr = 0;` comes out goalp.x, goalr, goalp.y, goalp.z (e11). Check the source before calling an
    order ours.
  - Loads kept across a call where the original reloads, or moved past one, with a callee that writes no memory
    (SetCutscene's NuStrIStr, MapRoomStuff::Process's NuSpecialGetDrawMtx): the same values today. Chris accepted
    them as the same behaviour (2026-12-22), recorded as places a hook that makes the callee write would expose.
- **Order in counted functions.** v01's sweep of the 614 effective counted functions found 21 whose loads, stores or
  arguments differ from the original's in order only, value-neutral unless two objects overlap or a hook makes a
  callee write; Chris had the original's order restored (e21, then e22 for 17 more the stricter counting check
  could not prove). What gives the original's order:
  - **A global's linkage.** MSVC moves a file-local static's loads and stores across accesses through a pointer (no
    pointer can reach it) but keeps an external global's in source order, so where the original's order differs from
    ours across a pointer access the global's linkage is wrong. The PS2's symbol table (LOCAL or GLOBAL) settles it.
    12 globals became file-local statics (`Creature::UpdateHitTargets` loads BossHaloX at 0x408fa8 before the store
    through the creature at 0x408fae; `UpdateConstraction`'s CreatureHaloX, `GenWeapon::Attack`'s TESTTESTTIME,
    `GUI_MoveToBar`'s BarMoving, `NuRndrBloom`'s nurndr_bloom_mtl, 0x53d3f5), and CloseAllMenus became external
    again (`LevelSelected` stores it first, 0x44d624). All of them counted as effective before.
  - **A comma inside a condition stores before the read:** `NewStatusSilverCanisters::Init` stored
    NumSilverCanisters = 5 before reading LevelTypeSlot; the PS2's if/else reads first (0x482ae0 before 0x482ae8).
  - **List inserts:** one if/else with the shared tail written once stores before it reads
    (`GameProgressList::InsertBefore`, 0x47664d before 0x47664f; `CSListHeader::Insert`, 0x4b639d).
  - **A vector `+=` through the inline operator keeps stores from hoisting:** `CreateInstPuzzleByName` clears
    MovedToRoot after FindNamedShootableInit and RegisterShootableSingle (0x47e4cb); with per-component translations
    the restored order stopped counting (97.6%), with `VuVec += vec` it is exact.
  - **Argument order:** `Action_SetIgnoreAntinodes` passed NuStrICmp's arguments the other way round (the original
    pushes params[0], then "FALSE", 0x4d7111-0x4d7119). Only `== 0` is tested; pushdiff compares only constants
    among constants, so it missed a constant swapped with a register.
  - **A nested call among a call's arguments:** MSVC pushes the outer call's constant arguments that follow it
    before it makes the inner call; the original calls first (`GenWeapon::PoiTendril`: GetBulletDef at 0x453d09
    before the push of 0.2f at 0x453d13; `EdClass::FindMember`, 0x50447a). A value local for the inner result gives
    the original's (a stand-in form accepted since round 70).
  - **An inlined member's `this` as a parameter** binds the global load at the call:
    `LevelManager::CollideAbilityTrigger` stores ray.MaxTime (0x47369f), loads SceneMgr->Scene (0x4736a6,
    0x4736ac), then stores ray.Length (0x4736b6) once the inline takes the PS2's `SceneManager *this` as an argument.
  - **Empty declared virtual destructors move a containing destructor's EH state store:** `GUIMaker::~GUIMaker`
    stores the three lists' vtables (0x4b9974, 0x4b997e, 0x4b9990) before EH state 2 (0x4b999b) once
    GUIActionList and GUIQueryList declare `virtual ~X() {}`, as GUIWindowList does; the PS2's symbol table lists
    all three destructors.
  - **`a != b` with `fucompp`:** the operand order decides which loads first (`GUI_MotionBlurProcess` loads
    MouseSens at 0x45805d before sens; equality, so NaN takes the same arm either way).
  - Left: 9 counted functions whose order e22 did not reach differ only in register assignment, push/pop order or
    loads and stores scheduled against frame locals nothing else reaches (`FPSPlayer::ResetToCheckpoint`'s
    callee-saved push order, 0x4990ae-0x4990be; `xDefinePOI`'s renaming, 0x4c7573-0x4c757d); the forms tried are in
    build/scratch/held/e22_*.diff.
- **Rounding points: a value stored and reloaded on one side and kept on the x87 stack on the other.**
  - A float local set in several arms and read after they join is stored (`WithinConnection`, 0x4dbe20-0x4dbe2e:
    the original's arms jump into one `fcomp` with the product on x87). Write the compare in each arm.
  - A float local between a quotient and an int conversion, `t = a * 16 / b; z = (int)t;`, stores and reloads t;
    the original truncates the x87 value (`IndexLights`, 0x4ec1d2-0x4ec1e7). Convert the expression.
  - `v.x = v.x * (1.0f / m); v.y = ...; v.z = ...` stores the shared reciprocal and reloads a rounded copy for y and
    z (`PickupManager::Process`, 0x48e1ea-0x48e219); `v *= 1.0f / m` keeps it on x87 (the PS2's extra `float s`
    marks the inline). `t = d; if (t == 0.0f) t = 1.0f;` spilled the CSE'd `1 / t` (`Action_RoodakaMove`,
    0x445415-0x445444); `t = d == 0.0f ? 1.0f : d;` kept it on x87. Look for `fld st(0)` after an fdiv in the
    original.
  - Locals copied from values just stored with `fst` (`dz = pnts[7].z`) were stored and reloaded
    (`NuLgtLaserDraw`, 0x54d656-0x54d666).
  - Vector forms decide which components round. `D.c = D.c * 3 + P.c` per component kept the products on x87 where
    the original rounds `D.z * 3` (`FPSPlayer::Render`, 0x49456e-0x494596): `D *= 3; D += P`, as components.
    `Rel.c = a.c - b.c + o.c` missed a rounding point (`Creature::UpdateAiJump`, 0x406ff4): the three differences
    first, then `Rel += o`. `VuVec B = X; B *= s;` kept x on x87 and rounded y and z as the original
    (`WeaponManager::ProcessBullets`, 0x4b2d7f-0x4b2e2e). `Creature::NewDefaultMove`: the three products first, then
    the adds (0x40e6a3, 0x40e6bd).
  - Statement order decides which floats stay on the x87 stack. A variant search put p.y first in some arms of
    `PCStencilCylinder`'s switch, and MSVC then homed p.y in memory in every arm (0x5565cd, 0x5566cd, 0x556922).
    The sign: the loop entry loads fewer x87 values than the original's. Count stack stores per switch arm.
  - A loop rewrite can add one: a permuter batch's `if (c) do {...} while (c)` for `while (c) {...}` made MSVC round
    a float field through a temporary every iteration where the original stores once after the loop
    (`charbaseUpdateInst`, 0x4c9d74-0x4c9daa, 0x4c9e16).
  - The other way round: `(float)(a - b)` compiles to no code, so where the original rounds such a value
    (`fstp [slot]; fld [slot]` before a compare) the source had a float local (`VFX_UpdateSystems`, 0x4cfc52-0x4cfc5d:
    the PS2's block-scoped `time_passed`). The original's `fld; fmul; fst e; fadd st, st(n)` and a later `fld e`
    come from `a = expr + x; e = expr; ... b = e + y;`; `e = expr; a = e + x;` rounds e first (`PCStencilCylinder`).
  - A value the original stores with `fst [esp+N]` right after computing it and reloads for one use, while nearby
    uses take the x87 copy, is a CSE'd temporary of an expression the source wrote several times
    (`NuCameraBuildClipPlanes`' camera dot: `fst [esp+8]` at 0x538964, reloaded for NearFarPlanes._30 at
    0x5389a7-0x5389b1, the x87 value for NearPlane.w and _31). Write the expression at each use, as the PS2's inlined
    helper does (its stdump lists three inlined fDot locals), not one named local: MSVC evaluates it once and gives
    the temporary the original's stack home (D01, 84.6% to 89.3%). A `__forceinline` helper for it left an
    out-of-line copy in this build (NuCameraClipDot in the map): don't use one there.
  - On the main thread (single precision) these differ only in exponent range; off it they can change a result
    (the 46 uncounted functions seen there: build/scratch/equiv/offmain-uncounted.txt).
- **Groupings.** MSVC regroups unparenthesised chains: `(a + b) * radius * _33` became `(a * _33) * radius`
  (`NuWindUpdateArray`, 0x5644e6-0x5644fa); a long sum with a running accumulator, `x = p1 + ... + p6 + x`, is not
  evaluated left to right (`DynoScene::SolveConstraints`, 0x598278-0x5982a6); moving float statements regrouped an
  unrelated sum (`TargetManager::HitTarget`). Parenthesise to the original's grouping and rerun fgroup after every
  statement move. A sum inside a loop MSVC unrolls is grouped differently in each copy, following which term
  coalesces into the destination's slot (`FindBestSplineKVal`, 0x4a45e6-0x4a480c; `rtlGetFogSet`, 0x4ee2ee): check
  every copy. Term swaps often compile alike in all orders and parentheses force one grouping on all copies; a
  `__forceinline` helper, where the PS2 lists an inline, gave FindBestSplineKVal's per-copy mix. No form gives
  rtlGetFogSet's. (Corrected 2026-12-22, a01: redundant parentheses on the product terms steer MSVC's per-copy
  regrouping. rtlGetFogSet has the original's mix in all eight copies, (dz2 + dx2) + dy2 in copy 0 at
  0x4ee2ee-0x4ee30a and (dx2 + dy2) + dz2 in the others, 0x4ee591-0x4ee5aa in copy 5, with each squared term
  parenthesised and the x term twice, 98.2% -> 99.4%. In a grid of term order and parentheses per term, term order
  never mattered; only the weights, x twice and y and z once, gave it.)
  - Counted functions can hold such a regrouping too: v01's sweep of the effective ones found seven 1-ulp
    differences (NuMtxPreTranslate's translation columns, 0x56e482-0x56e4b0; VuVecDistSqr, 0x4a346c-0x4a347a;
    DebrisTransformPoint, NuVecMtxTransformH, PCStencilBuild, RigidMass::GetTransform, RayCastSphere), fixed by e19
    and e20. difftest showed only two of the six new ones, each in 1 run of 400: run fgroup on counted functions
    too.
  - When parentheses give the grouping but reorder the loads and cost the count, try all six flat orders: MSVC
    groups a flat sum by its load order (`PCStencilBuild`'s d2 written in x, y, z order gives the original's
    (dx2 + dy2) + dz2 at 0x557e88-0x557e98, 98.7%; the bracketed form, 96.0%, stopped counting).
  - Bracketing one statement can regroup a neighbour: in `RigidMass::GetTransform` the z row bracketed made MSVC
    regroup y (85.7%, not counted); bracket every row (0x5a110a-0x5a1121, 90.0%).
- **Signed zero.** MSVC rewrites `-a + -b` as `-(a + b)` and `x + -y` as `x - y`, through casts and inline helpers.
  Where the original has an `fchs` per term (`FullReflect`, 0x521ae0, 0x521ae8, 0x521af2), `((-a) - b) - c` gives
  its value for every non-NaN input; the merged form gives -0.0 for +0.0 on exact cancellation. A helper the
  original calls and ours inlines can differ the same way, because the call rounds its argument
  (`ClosestPointsLineLine`'s Clamp01, 0x5a42ce-0x5a42d9; MSVC's choice of call site is not steered by source).
  (Corrected 2026-12-22, a01: it can be by the source's shape. Clamp01 is now a plain function, so every site calls
  it, and the original's one inlined site (0x5a4245) uses a file-local `static inline` copy, Clamp01In; MSVC also
  emits an unused out-of-line Clamp01In. 84.2% -> 77.4%, the original's behaviour.) A lone signed-zero difference
  can also be a missing rounding point: the original's store flushes a value inside x87 range but below float range
  to -0.0, and -0.0 + 0.0 gives +0.0, where ours adds the unrounded value and the store of the sum gives -0.0
  (`NuCameraBuildClipPlanes` at 0x5389b1, difftest's 13 of 1000 runs).
- **Unset w words.** VuVec operators leave w unset. An inlined `a + b` temporary leaves w unwritten in its own slot
  where the original builds it in a's slot (w = a.w): `a += b` reproduces that (`ProcessBullets`' fxMtx.m[3][3],
  0x4b331c-0x4b3383). Follow the original's integer copy of w back to its source slot. A slot permutation can change
  a w padding word too: harmless only if no callee reads w.
  - A constant store can be attributed to the wrong local in a slot-permuted frame. `PCStencilEllipsoid`'s original
    sets ay4.w = 1 and az4.w = 1 before their NuVec4MtxTransformH calls (0x5573c7 before 0x55740f, 0x55741b before
    0x55747e); the two stores had been read as a dead a.w and a late ay4.w, so ours transformed two axes with
    whatever w the stack held and built ellipsoid shadow volumes from wrong axes (e19; an earlier verdict called it
    residue). The signs: the original has more constant stores than ours puts to use, and difftest `--exec` reports
    "ours reads unset stack". For each pointer passed to a callee, check that every field it reads was written first.
- **Reliance on a caller-saved register across a call** (a plugin-hook fragility). Ours keeps a value in eax, ecx or
  edx across a call to a same-file callee MSVC compiled first and knows leaves the register alone, where the original
  recomputes it or holds it in a callee-saved register; a hook that replaces the callee and uses the register breaks
  ours only. `TargetManager::HitTarget` and `HitTargetElectric` kept the matrix address in ecx across the TU's static
  NuMtxCopy, where the original recomputes it after its call to the folded 0x414140 (0x4a669e, 0x4a6ec7): routing
  the copy through the PS2's inline VuMtx::NonAlignedCopy (its locals mIn and pm1 are in the PS2's lists) gives the
  original's recompute (e19, 90.6% -> 90.9%, 91.5% -> 95.0%). Open: `ClosestPointsLineLine` keeps its destination
  pointer in ecx across both Clamp01 calls, where the original uses esi (0x5a43c2, 0x5a4443). difftest's "relies on
  caller-saved reg across call" class finds them (t02).
- **Control flow.**
  - An `} else {` that closes a different `if` than its indentation shows ran a whole arm on the wrong condition
    (`AIFollowPathAwayFromDestination`, 0x4e001d -> 0x4e0241, 0x4e0150 -> 0x4e0266), a gameplay difference two
    earlier "same" verdicts missed. Trace every conditional jump to its target on both sides.
  - Re-testing the chosen value after an if/else that picks it (`if (letter[0] == 0xa3)`) merges paths the original
    keeps apart (`GUI_DrawTextTicker`, 0x463f4a, 0x464092, 0x46409a -> 0x463f50).
  - A loop counter's value after the loop replaced by the loop's bound (`arr[bound - 1]` for `arr[n - 1]`):
    different when the bound is <= 0 (`charbaseInit`, 0x4cbb70-0x4cbbb4).
  - A guard on the wrong pointer: `ManageAICreatures` tested cinfo where the original tests aicreat, the pointer the
    arm reads (0x41c8b6).
  - A dropped `y += h` after a print line (the original's lone `add esi, edi`, `edrtlDrawRTLInfo` 0x4f3253): check
    each print block's y update.
- **The wrong variable.** A callee copied an argument into an out-struct (NuMtxCalcCheapFaceOn puts pos into
  face._30) and the original read the copy; ours read a different, plausible source (rot, without the item's
  translation) and drew every face-on sprite displaced (`PCRndrDrawItemFaceOn`, 0x55a250-0x55a456). The sign: fgroup
  paired none of the function's sums and products. Check which local each `fld` reads by its frame offset.
- **A missing store into a stack struct passed by pointer:** `GetManifoldTriangleBox`'s `BoxF.Radius = 0` before
  ClipFeatures (0x5b1d63). fgroup, nanarm and difftest don't see it: compare the stores between the last call and the
  consuming call by hand.
- **Linker-folded call targets.** The original links with identical-function folding, so per-file static helpers
  resolve to one shared copy: `VFX_Render` calls debris.c's 0x4e35d0/0x4e36c0 where ours calls vfx_sys.c's own
  copies, and the folded NuMtxCopy at 0x414140 stands for many. Our /OPT:NOICF link gives the same values, but a hook
  on the original's address misses those calls. Chris chose to turn on folding for our link (2026-12-22, unit i01):
  done the same day, the hook DLL first (i01), then the scored exe (c01; "ICF in the scored exe").
- **The original's own oddities are the reference.** `FogPalCalc` writes FogPal[256], one past the array, as the
  original does; the global after it differs per link (glass_mtl at 0x651d88 in the original, glass_spec_mtl in
  ours): note it in the verdict. (2026-12-22, Chris's decision, a01: FogPal is now declared with 257 entries, so in
  our own exe the write lands in FogPal's padding; in the hook DLL FogPal binds to the exe's 0x651988, so a hooked
  FogPalCalc writes the exe's glass_mtl as the original does. tools/globalcheck.py lists glass_mtl inside FogPal.)
  A table const in the original's .rdata (nuanimv3.c's CurveSetMask, 0x5e02dc) is a `static const`; ours in .data
  reads the same but fooled difftest (still non-const: an open fidelity item, docs/roadmap.md).
- **A store issued among a call's pushes** is addressed relative to the pushes still outstanding:
  `DynoScene::RayCast`'s `[esp+0x28]` at 0x598f5a is ClosestBody's `[esp+0x18]`, the round-30 "uninitialised read"
  (docs/roadmap.md).
- **Levers found on the way** (score, not behaviour): an initialiser hoisted above the test whose block alone reads it
  (`RowMoveTowards`' fromnodeix before the nextcnx test, 0x4de581, 95.3% to 96.9%); globals only one function reads
  made file-local, so it loads them ahead of the record stores as the original (`NuRndrGScnObjClipFlag`, 93.4% to
  97.9%; e21 found the same linkage sign in 11 counted functions, "Order in counted functions"); a position copied
  into a matrix row as one four-word copy before `w = 1` (`WaterArc::Render`, 0x4adee7-0x4adeff, 82.7% to 97.2%).
  Restoring the original's store order raised some re-check targets (`HingeJoint::AddConstraints`: C[4].J2a before
  C[4].c, 0x5ae058-0x5ae07f, 71.0% to 75.1%): worth collecting for a later pass on the bytes.

Tool gaps, and what to do instead:

- **fgroup:** an UNKNOWN or unpaired entry is unchecked, not same. `--products` said 30/30 SAME on
  `NuWindUpdateArray` and listed the regrouped three-factor chain only as UNKNOWN-unpaired; plain fgroup said 19 SAME
  on `SolveConstraints` with the wrong sum among its unparsed ones; two-term sums go unpaired, and three-factor
  products can. `--products` counts only products of three or more factors, so "0 paired" in a function full of
  two-factor products is expected and checks none of them. `--rounding` judges only paired sums, so a rounding
  point inside an unparsed or unpaired entry shows as 0 ROUNDING-DIFFERENT (r02, r03), and it did not report
  PCStencilCylinder's homed p.y. Read every unparsed and unpaired store by hand (grep `fstp`/`fst` in the side.py
  dump). fgroup and nanarm also mis-pair when if/else arms join at one store (long UNKNOWN cascades), and fgroup
  calls `a - b` against `a + (-b)` DIFFERENT.
- **nanarm:** where the original's arms jump into one merged compare (WithinConnection, AISysGetPathPos), its
  entries stay UNKNOWN or unpaired: read those compares by hand.
- **dfequiv:** its per-block x87 expressions showed SolveConstraints' grouping, but it misreads push order
  (CalculateRightIntersection's "effect differs" at 0x4ddb61) and dead-register copies (RowMoveTowards' ecx), and
  reports UNPROVEN for one value kept in two registers against one and for some pairings after a store (e04). Its
  UNPROVEN point is often a real difference, sometimes a model gap.
- **side.py** (build/scratch/equiv/side.py, the whole function aligned): it reads the stream cache
  `tools/fgroup.py 0xADDR --fresh` writes, so rerun that after every rebuild (e18 was misled by a stale one). Its
  difflib alignment can pair the wrong instructions on long similar chains: read each column alone before concluding.
  It shows only our jump tables: decode the original's from its `jmp [reg*4+X]` operand.
- **callsets.py, pushdiff.py, branchscan.py** read build/report.json: rerun reccmp after each rebuild (e15).
  callsets.py needs build/offset_identical.json. branchscan decodes past the last `ret` into switch tables (spurious
  jp/jnp/jbe leads).
- **norm.py** (build/scratch/wrapup/norm.py) compares instruction multisets and is blind to order: use it only to
  tell a reccmp alignment artifact from a real score drop (`NuRndrBurstObjEnd`: 92% to 61%, normalised residue 5 to 1
  instruction).
- **difftest.py:** its DIFFERS lines include artifacts. (Corrected 2026-12-22, t02, c61cdeb8: the tool now handles
  the raw-call cleanup, narrow arguments, random pointers into an image (counted layout-dependent), dead out-parameter
  bytes (probed under `--exec`), pure leaf calls (compared as a multiset) and ICF-folded callees, and marks thin
  coverage. The list below is what t01's version reported; the cases it does not handle still apply, and the list
  helps read the first survey's lines.)
  - a stubbed callee against a helper the other side inlines (HitTarget: same with `--exec`), and a pure leaf call
    MSVC sinks past others (BinkTexturesCreateTiled's BinkRoundSize after malloc and memset);
  - an unset VuVec w; a layout-dependent random pointer; a random pointer that lands in the image's range, where each
    side reads its own image (PCRndrDrawItemSkin's item+0x20); a table const in the original's .rdata but in our
    .data (filled at random in ours only; ANI_SimpleAni3PlayerV4Joint_Blend);
  - raw indirect calls: through random memory, the stub's pop guessed from the push count (xAnimEntry); and a raw
    call whose cdecl `add esp` is scheduled after a stack load or merged into a later call's cleanup, so the stub pops
    the arguments itself and esp ends skewed (NuAnimBuffEvaluate_3); a char argument pushed as a dword with stale
    upper bytes the callee never reads (xAnimGroup, NuFParGetWord -> NuStrChr). D01's scratch fix for the last two is
    build/scratch/equiv/difftest-d01-experiment.diff (tools/difftest.py is unchanged; corrected 2026-12-22: t02
    fixed both in the tool);
  - stale contents of out-only parameters and dead slots in its "local differs" residues: check whether the callee
    writes before it reads, and whether the original ever stores the word (TerrainCharacter::Move;
    HingeJoint::AddConstraints, whose original never stores W2.z to LeverB's slot, while PlaneSpace overwrites all
    of P before reading it).
  - It numbers arguments from 0 and skips stack stores. Coverage can be thin: check the "compared" count (22 of 1000
    runs for UpdatePartEmits is no evidence). Extended-precision-only differences matter only off the main thread.
    Its "same" never replaces the read.
  - Since t02 its lines have three more classes (tools/difftest.py's docstring): "thin" (few compared runs: read the
    code); "pointee differs" (only a local handed to a stubbed callee by pointer differed: often dead bytes, but it
    can be real, as RenderCapsule's dropped zero adds were); "relies on caller-saved reg across call" (one side reads
    eax, ecx or edx after a stubbed call without writing it: a hook fragility, above). A stub that leaves ecx random
    is how ClosestPointsLineLine's reliance first showed, as a DIFFERS at 0x5a43c7 that `--exec` called same.
  - Artifacts left after t02: a random index out of a global array's range (DebrisProcessControlChunks'
    `&debris_chunk_control_stack[index]` at 0x4e6c1c); sprintf's stubbed `_output` leaving stale bytes in a stack
    buffer under `--exec` (GUIMaker::Create); the two CRTs' operator new run for real
    (ShaderCompilerParser::LoadSourceLines, ours calls __SEH_prolog4 first); and a pure leaf's float argument whose
    bits fall in our image's address range (denormals of about 5.9e-39 to 1.3e-38), which Side.norm maps to an image
    entity on our side only, so the stub's keyed random result differs (RenderEllipse, NuFsqrt, seed 91; e19).
    v01's sweep adds: a result that depends on a global's alignment (NuPortalInit's 16-byte-aligned fstackmem sits 0
    and 8 bytes past a boundary in the two links); a vtable the original's linker folded (CreateObject<GUIAction>
    stores GUIStyle's 0x5d91f0); a random global counter indexing past an array inside an exact callee
    (Profile::UpdateBionicleUnlocksAchievments under ProcessHardware); and fault order with wild pointers, which is
    how an order difference shows (GameProgressList::InsertBefore).
  - It misses most 1-ulp regroupings: of the six v01 found in counted functions, four were "same" in both modes.

New tools:

- **tools/difftest.py** (t01, af165d51) runs the original's code and ours under unicorn on the same random inputs and
  compares calls, non-stack stores and returns by the original's addresses, at single and extended x87 precision,
  with callees stubbed (`--exec` runs counted and one-side-only callees for real). Report-only. From the workspace
  root, after a build and a fresh report.json, in the dev shell, with a Python that has unicorn (a venv; the
  equivalence workers' is the main tree's build/scratch/equiv-venv):
  `PYTHON tools/difftest.py 0xADDR --all-diffs < /dev/null`.
  A DIFFERS line names the original's site: read it and say in the verdict whether it is real or a known artifact.
  The survey of the 253 uncounted functions is build/scratch/equiv/difftest-results.txt; t02's resurvey with the
  fixed tool is build/scratch/equiv/difftest-results2.txt (every non-same line marked known or NEW; notes in
  difftest-t02-notes.txt), and v01's sweep of the 614 effective counted functions is effective-sweep.txt.
- **Scratch helpers** (build/scratch/equiv/): side.py; jt.py SIDEFILE (only the jumps whose targets don't pair);
  jmpmap.py (every jump whose target lands on a different aligned instruction); emu.py and fuzz.py (s10's integer
  interpreter and its NuPPUnpack driver); e03-tools/ (varc.py: N variants of a marked block in one cl run; ordiff.py:
  an ordered side.py diff with registers and slots normalised; slotmap.py); e05-tools/ (x87sum.py, x87all.py:
  per-store expression walks; kv.py: N variants in one cl run; proxy.py: a quick score proxy); e10-tools/ (events.py:
  an ordered diff of calls, jcc and non-stack loads and stores; jumps.py); e17-tools/ (x87emu.py, a differential
  x87 emulator of both binaries at 24-bit rounding, and cyl_fuzz.py, its PCStencilCylinder driver); fogsum.py and
  fogslots.py (rtlGetFogSet's per-copy slot-to-axis maps). `tools/slots.py ADDR -v`, split into chains that each
  start at a write, proves a pure slot permutation when the two sides' chain sets agree (e13).

## reccmp limits

- **reccmp's effective flag excuses moved instructions without a dependence check, so it doesn't count
  by itself** (Chris's decision, 2026-12-22). `relocate_instructions` (reccmp/compare/asm/fixes.py)
  accepts a line deleted in one place and inserted with the same text in another when nothing it
  passes writes one of its general registers. A moved `faddp st(1)` names none, so a regrouped float
  sum passed (`NuMtxPreTranslate`, `VuVecDistSqr` and five more, v01's sweep), as did a load moved
  past a store through another pointer (`GameProgressList::InsertBefore`, `CSListHeader::Insert`).
  `tools/progress.py` now counts a reccmp-effective function only when `tools/relocsafe.py` proves
  it the same code under a pairing of the two listings' lines (unit c02, six rounds and four audits;
  Chris's standing rule of 2026-12-22: the check is sound, and what stays unproven stops counting):
  - **Control flow.** Branches and jump targets stay in place and land on paired lines. Only a
    switch's dispatch (`jmp dword ptr [reg*4 + TABLE]`, TABLE a jump table reccmp lists) goes to the
    table's labels; any other indirect jump (`jmp eax`, a tail call through a pointer) is unknown
    flow: no line may move, and every line is a possible entry with every register in place.
  - **Moves.** A line moves only within its basic block, and every two lines whose order differs are
    independent on both sides: registers (by 32-bit name), EFLAGS (a conditional jump reads them;
    two writes may pass each other only where the flags are rewritten before any read on every
    path), xmm and MXCSR, the x87 stack, status and control words; memory provably disjoint (same
    base and disjoint offsets, a frame slot against a static, a frame slot against a pointer before
    the frame's address can have been taken, a push's fresh slot, a read-only constant); a call reads
    and writes every register and the memory it may reach. A block whose only conflicts are on the
    x87 stack is run symbolically in both orders (no re-association; stores, stack and status word
    equal).
  - **Renamings.** Every line whose text differs is a verified compare or commutative swap, or the
    original's line with registers renamed consistently ("Consistency check", 2026-12-22): a forward
    dataflow over the shared control flow, by register part (al, ah and the upper half apart), proves
    each part read holds the original's value; a value must sit in the same register along every
    path into a join to be read after it; commutative operands and a scale-1 base and index match
    either way round. Lines the walk from the entry can't reach (SEH filters and handlers, catch
    blocks, continuations) are walked too, from each stretch's first line with every register in
    place; padding the same on both sides (int3, nop, `lea esp, [esp]`) is not.
  - **Calls and rets** ("Refine, then re-audit", 2026-12-22). A ret uses the registers our PDB's
    declaration returns in, eax for a constructor, eax and edx when the function's address is taken
    in either image (Chris's decision, 2026-12-23: a pointer may be called through a cast), what its
    callers read after it returns in both images (a least fixpoint over the call graph, a caller's
    own ret reading that caller's live-out: **the original relies on custom conventions for globals
    too**, `call RigidMass::Initialise | mov eax, ecx | ret` at 0x5a18b0), and the callee-saved
    registers, which each side must restore or else must agree. A call site belongs to the function
    whose code, decoded from its entry, has an instruction there; an address the image holds as a
    value (a pointer may reach it) or that is called is a function of its own, and a site in no known
    function's code makes every register live. A push that only saves a callee-saved register is no
    use of it, so `push ebx` for `push ebp` with the body renamed passes; a direct call uses what the
    callee reads and keeps what it preserves, from its code (a restoring pop is no write); an
    indirect call reads ecx and edx and keeps the callee-saved registers; flags a call leaves may
    not be read after it.
  - **What it assumes** (none of it checked; each is how MSVC's code behaves): C's object model for
    frames (nothing reaches a frame through a pointer it did not get from that frame's address; a
    callee reads and writes only its own stack arguments, never above them, where the caller's saved
    registers are); the saved-slot exemption is keyed on the slot's value (a slot holding a
    callee-saved register's entry value is read only by the pops that restore it, as no C object
    lives there); no red zone (nothing reads below esp); EFLAGS dead across a call and at a
    function's entry and ret; a function returns through its own return address with esp at its
    entry value (since unit rs9 only past code the check cannot read: a call through a pointer, an
    import; where a walk loses esp in code it reads, it gives no pop), and an ebp frame keeps ebp
    throughout; reccmp's listing gives the function's extent,
    and its code lies between its entry and the next known function's; a function called through a
    pointer has its address in the image as a value; code the runtime enters reads only ebp and esp
    before writing a register; a fault (divide error, access violation) is undefined behaviour, so
    stores aren't ordered against an instruction that may fault.
  - **Exact means the original's bytes** (unit rs6, 2026-12-31, after the audit aud13b). reccmp's own
    "exact" compares the two listings' texts, and capstone's text hides some prefixes (`f0 f3 31 c0`
    prints as `xor eax, eax`, `f3 f2 a5` as `a5`'s movsd), so `tools/progress.py` counts a
    reccmp-exact function as exact only where `relocsafe.same_bytes` finds every paired line's bytes
    the original's outside its displacement and immediate fields (the relocated ones), the same
    instruction size and field layout, up to the first jump-table line (`start + n`: data); otherwise
    it is partial unless dfequiv proves it. All 6298 exact functions pass (none changed). Since unit
    rs7 (after the audit aud14b) the compare skips a jump or data table's lines and goes on with the
    code after it, and checks reccmp's placeholders: reccmp names an address it has no name for
    `<OFFSETn>`, numbered by first use on each side, so two unnamed addresses print alike; each
    placeholder must stand for one address per side, the two the same value, or in .text the same
    offset from the functions' starts (a line of each listing), or in .rdata a memory operand with
    the same bytes at both addresses; anywhere else it is not known, and the function is partial.
    "Up to relocations" means reccmp's text substitution: neither image has a .reloc section, and an
    address counts as relocated where reccmp's text shows a name (the annotations' and the PDB's, so
    the names rest on the annotations) or a placeholder. All 6298 still pass (three `or reg, imm`
    constants reccmp took for .text addresses, the same value on both sides).
  - **Offset-identical means the original's bytes too** (unit rs8, 2026-12-31, unit rs7's open point
    5). `tools/offsetmatch.py`'s find (the header statics and R1-R8, which `tools/progress.py`
    counts) read the bytes of the lines whose texts differ only, and its aligned rules texts only,
    so a prefix capstone hides passed where the texts matched. It counts a function only where every
    pair of lines it compares (by index on the aligned route, else by the diff's equal and
    equal-length replaced blocks) is the same instruction up to relocations: the same bytes outside
    the displacement and immediate fields, with the placeholder rule above over the whole listing,
    where the texts are equal, and the same prefixes where they differ (listing_bytes_why;
    `OFFSETMATCH_NO_BYTES=1`: off). All 104 functions it found pass.
  - **Code is not written while it runs** (the maintainer's decision 168, 2026-12-31). Every check
    reads the image's bytes, so a function that patched its own code (a `ret 4` rewritten into
    `ret 8`) would make them wrong: accepted as an assumption, backed by a check. `tools/progress.py`
    refuses to count, and fails, where any executable section of either image is writable
    (IMAGE_SCN_MEM_WRITE); a write to code then faults, which the no-fault assumption rules out.
    Both images' .text is read and execute only; the one VirtualProtect caller in each is the C
    runtime's `__resetstkoflw`, which protects stack guard pages.
  - **A listing is well formed** (unit rs9, 2026-12-31, after the audit aud16b). Comparing each
    line's bytes is sound only where control enters every instruction at its start: a jne into a
    relocated immediate ran `c2 40 00` (ret 0x40) in the original and `c2 50 00` in ours, and a ja
    onto a jump table ran its entries, with texts reccmp finds equal. One check of a listing
    (`relocsafe.listing_why`), run on both whole listings by `same_bytes` (the exact count), by
    offsetmatch's byte check and by `relocsafe.check` (`RELOCSAFE_NO_LISTING_CHECK=1`: off there):
    every line decodes, from read-only code, to a kind offsetmatch's one dispatch models; no line's
    bytes overlap another's or a table entry's; every direct branch target inside the function and
    every jump table entry's target is a line's start; and no line falls into a table or into bytes
    no line shows before the listing's end, but alignment padding no flow of the listing enters
    (MSVC's `nop`, `mov edi, edi` or `lea ecx, [ecx]` before a table, which check() takes for code
    no control reaches too). It costs nothing.
  - **Code only from read-only executable sections** (unit rs9, decision 168's backing). Neither
    image is marked NX_COMPAT, so under Windows' default DEP .data could run, and code there could be
    written. Every walk and decoder of `tools/relocsafe.py` and `tools/offsetmatch.py`, and so
    progress.py's uses of them, reads an instruction only from a section that is executable and not
    writable (`offsetmatch.in_code`); elsewhere it is not known (relocsafe: unknown flow, which
    every walk refuses or takes for the worst). Both images' code is their .text; it costs nothing.
  A function it rejects counts only when `tools/dfequiv.py` proves it the same code, and is partial
  otherwise. `tools/relocsafe.py 0xADDR` names the dependence or the register (the original's address
  and what conflicts); `progress.py --list F` writes all of them to `F.relocsafe`. When one is a real
  difference, restore the original's order or registers in the source; when it's the check's precision
  (a frame slot against a pointer after the frame's address is taken, a renamed register live at a
  ret, a callee whose frame the walk can't follow), dfequiv is the route. Cost on cbecc369: 6542 -> 6502
  of 6790 (of 251 reccmp-effective functions 48 rejected, 10 of them counted through dfequiv): e22's 9
  order differences, 23 renamings it can't prove (saves through a callee, pushes paired crosswise, a
  register a callee or the original's callers may read) and 8 address-taken callbacks whose eax or edx
  differs at the ret (2026-12-23).
  **Round 7** (unit chk1, 2026-12-26: three extensions Chris approved after round 84; what they add
  counts only after a second, independent worker has audited them; the arguments in full are in
  tools/relocsafe.py's docstring):
  - **C. A call inside an instruction is no call.** The call graph finds `call rel32` at every byte
    offset, and a function's decoding stopped at every target as at another function's entry, also
    for bytes inside its own instructions: `mov dword ptr [ebp - 0x18], 0` is C7 45 E8 00 00 00 00,
    whose last five bytes read as `call $+5`, so NuInitHardware's code ended after 20 instructions and
    its call to NuMtlVariantsInit (0x57d583) was in no known function's (every register live after
    NuMtlVariantsInit and its callees). A target now stops the decoding only when a site that is not
    strictly inside one of the decoding's instructions or jump tables reaches it. Sound because real
    instructions don't overlap and the decoding follows the function's control flow from its entry
    (the assumption the call graph already makes to tell a false site from a real one); a target a
    real call or a pointer may reach still ends the function. The audit (aud1) found that the
    decoding was not only real code where it met a jump table, here and since round 6: a table was
    read for as long as its dwords were addresses near the jump, so its span could run past its end
    over the code after it, where a real call was then taken for table bytes (absorbed by C, or no
    call site at all for the round-6 call graph), and the extra entries were followed as the
    function's code. Each table now has the entries the code before its dispatch allows: on every
    path into the dispatch the index is checked (`cmp`, then `ja` not taken) or set (a constant, an
    `and` mask), through copies, a frame slot or a byte index table, with no call or other write in
    between; the table has the largest such bound. A table with no such bound leaves its function
    with no decoding (its call sites count as in no known function's code, every register live
    after them): three functions in each build. Stopping a table at its first entry outside the
    function, the other fix the audit offered, is not enough: the dword after a table can be an
    address inside the function by chance (the first four bytes of a `call` can be one). The second
    audit found the bounds iterated from above (a false entry's code could keep its own bound; now
    they grow from no entries) and barrier instructions such as `rdtsc` passed as writing nothing
    (now they end the search); a byte index table must be read-only. The bound is the largest index
    the code lets through, and the table is taken to be that long, which needs **P**, an assumption
    Chris accepted (2026-12-27): a switch's bounds check lets through no more indices than its table
    has. MSVC compiles a switch to a check against the case range and a table with one entry per
    value in it, and in both builds every bounded table (169 in the original, 166 in ours) ends
    where the layout shows (padding, an instruction or a function's entry, its byte index table or
    the next table); the one whose end it doesn't show is ours 0x5c9ce7, the C runtime's
    `_adj_fdiv`, whose table is in `.data`, and it is not counted. The test that shows a check
    looser than its table is reported as showing this assumption, not as a failure.
  - **B. A load hoisted above a branch.** `LevelManager::ProcessFaceOn3D`'s original loads
    `fld dword ptr [esp + 0x60]` before `test esi, esi; je`, and the je lands past the else arm's own
    copy of the load (0x4728b0); ours tests first, its je goes to that copy and its then arm loads.
    When the proof fails, each side is tried with such a load sunk below the branch: the load moved
    to just after the jump and the jump sent to its copy. That form computes the same when the load
    reads memory into registers or the x87 stack and does nothing else, no jump goes to it, the lines
    between it and the jump are independent of it and neither store nor call, the jump leaves its
    registers alone, and the line before the jump's target has the same text and falls through to the
    target: on either edge the load then runs once, with the same address and memory, so it gives the
    same value and state; a load that faults (through a pointer) faults on the same paths with the same
    memory. The usual proof then runs against that form. A store between (even provably elsewhere), a
    write of the load's address registers or of the x87 stack between, or an arm that begins with
    another load is refused. No new assumption.
  - **A. Callee-saved registers renamed across a direct call.** `FPSPlayer::ResetToCheckpoint(char *,
    int)` and `Action_VisorakAttackShort` hold their locals in other callee-saved registers than the
    original. The callee may read nothing renamed: its live-in comes from its code, through its own
    callees, and a push counts as no read only when the frame walk proves it a save (nothing but the
    restoring pop reads the slot), since a push of the entry value is also how a static with a custom
    convention passes its register argument on. The walk now proves saves it lost: a save popped
    before a join with a path that never pushed it (a shrink-wrapped push after an early out), a
    caller's saves across a callee that pops its arguments (`ret n`: the callee reads those n bytes),
    and pushes inside an aligned frame (`and esp, -16`: a second region below the entry frame, any
    access between the two taken as reaching anything; the two share the bytes below the entry
    frame, so, after the audit, no slot there stays known in one region while esp is in the other,
    and esp between the regions is lost). That proves `Action_VisorakAttackShort`.
    `FPSPlayer::ResetToCheckpoint` still fails: `FPSPlayer::ResetToMtx`'s callees save esi before an
    indirect call whose argument size nothing gives, which the rule takes as reading every slot above
    esp; proving it needs a new assumption (a callee never reads its caller's saved-register slots),
    left to Chris. No new assumption here.
  **Round 8** (unit chk2, 2026-12-28: the three questions round 85's workers raised about the check;
  what it adds counts only after a second, independent worker has audited it; the argument in full is
  in tools/relocsafe.py's docstring):
  - **B. A push whose value nothing reads.** `GetManifoldEllipseEllipse` holds its two materials in ecx
    and esi in the original and in edx and ecx in ours and pushes them in the same order. The pairing by
    text sees a reorder, but the line-by-line pairing proves those pushes renamed (and esi's prologue push
    a save); what stopped it is the push after the next, `push ecx; fstp dword ptr [esp]` at 0x5a4bbf,
    MSVC's way of making the slot of a float argument, which pushes the first material in the original and
    the second in ours. Such a push now reads no register when, on both sides, the next instruction (at
    the next byte, paired with the other's) is a plain store (`mov`, `movd`, or an x87 store: `fst`,
    `fstp`, `fist`, `fistp`, `fisttp`; no writemask) whose one access, by `decode()`, writes the four
    bytes at [esp], and it reads no memory: nothing can read the value pushed, so each side computes what
    `sub esp, 4` would. What the store writes and reads comes from `decode()`'s access list; that it
    writes the four bytes whole and on no condition comes from that list of mnemonics, as `decode()` gives
    a store that writes only on a condition (an AVX-512 writemask, `xsave`) the same one access (the audit
    aud2). A slot rewritten in part or elsewhere, read first, or rewritten later is refused, and so are
    pushes in another order and a callee-saved register's save made dead (its pop then restores another
    value, which the ret sees). An x87 store writes its slot whole only with the x87 exceptions masked:
    with overflow or underflow unmasked, `fstp` stores nothing and the fault comes only at the next x87
    instruction, which can be after the callee has read the slot (`ContactPoint2` stores it to the object
    first), and a double too small for a float is a defined C conversion. So B relies on the x87
    exceptions being masked, as round 5's exact clobber in the frame walk already did without saying so;
    that is now an assumption of the check, stated in `tools/relocsafe.py` with where it was checked
    (Chris's decision, 2026-12-29, in [decisions.md](decisions.md)).
  - **After the audit of B** (aud2, 2026-12-29: unsound in principle, nothing counted wrong). Besides the
    list of stores above, `decode()` changed, on what main has too but neither image contains:
    `xsave` and `xrstor` (all forms) are barriers, as `fxsave` is (capstone gives them a four-byte
    extent); an instruction that names a ymm, zmm or k register is a barrier (AVX code; the xmm
    registers are the only vector registers modelled); a masked store (`{k}`, `vmaskmov`) also reads
    its operand; a gather's or scatter's VSIB index makes an access anywhere, and so does `bt`, `bts`,
    `btr` or `btc` on memory with a register bit offset; the VEX compares write EFLAGS. And one hole
    that could matter: `decode()` listed a read-modify-write's write before its read, and the frame walk
    takes accesses in that order, so `add dword ptr [esp], 1` on a saved register's slot forgot the slot
    before its read was seen, and the push stayed a save (a test with two saves swapped returns `edi + 1`
    in one and `esi + 1` in the other, and was called safe). The read now comes first. The count does not
    move.
  - **After the second audit** (aud2, 2026-12-29; on main too, nothing counted affected). The frame walk
    placed those "anywhere" accesses at their operand when the base is esp: a callee's `bt dword ptr
    [esp + 4], eax`, which with eax = 32 reads the second word of a struct argument, gave it four bytes
    of arguments, so its caller's renamed push was taken for a save and called safe. Such an access now
    goes the way of an indexed one (Chris's choice): it reaches frame objects only, not the saved
    registers' slots or the return address, and the function's argument size is not known. The
    assumption that indexed frame accesses reach only frame objects now names bit-string operations
    with a register offset and VSIB accesses ([decisions.md](decisions.md)). In the images this reaches
    only the C runtime's `_strcspn` and `_strpbrk` (`bts` and `bt dword ptr [esp], eax` on their
    bitmap): their argument size becomes unknown, their saves are kept, and the count does not move.
    MXCSR: `vldmxcsr` is a barrier, as `ldmxcsr` is, and every SSE instruction writes MXCSR's sticky
    exception flags, which `stmxcsr` reads (two such writes commute), so `stmxcsr` no longer moves past
    an `addss`. Each kind of access anywhere or barrier is now also tested end to end, in a callee whose
    frame walk decides its caller's verdict (each of those called safe on main).
  - **After the final check** (aud2, 2026-12-29; on main too, nothing counted affected). `decode()` knew
    an SSE instruction only by an xmm operand, so a conversion from memory to a general register
    (`cvtss2si eax, dword ptr [esp + 8]`; `cvttss2si`, `cvtsd2si`, `cvttsd2si`, their VEX forms and EVEX
    `vcvtss2usi`) read no MXCSR and wrote no sticky flags, and `stmxcsr` moved past it. It now knows these
    conversions by mnemonic (capstone 5 puts most of them in no instruction group) and the other SSE and
    AVX instructions by capstone's groups. The only such conversion in either image, `cvtsd2si eax, xmm3`
    in the C runtime, names its xmm register, and a sweep of both images finds no other instruction the
    groups add: the count does not move.
  - **SSE code is a barrier** (Chris's decision, 2026-12-29, after the DLLs were checked: the SSE
    exceptions are not assumed masked, [decisions.md](decisions.md)). With one unmasked, an SSE
    instruction may trap, and two of them, or one and a store, in another order trap elsewhere or leave
    other sticky flags, so the commute rule above is gone and every instruction `decode()` knows as SSE or
    AVX keeps its place: the same text on both sides, every register in place, nothing moved past it. Two
    SSE instructions exchanged and an `addss` moved past a store are now rejected (both safe before); two
    stores exchanged beside SSE code, neither crossing it, stay safe. The evidence the maintainer weighed:
    neither image loads MXCSR; of the DLLs the game ships only the DirectX 9.0c redistributable's
    `d3d9.dll` does, in its software vertex pipeline, always with every exception masked and restoring the
    caller's value on return; the `d3d9.dll` later Windows load instead, the display driver and the system
    DLLs cannot be checked. The count does not move: 6539 with every SSE instruction a barrier, callees
    included, measured before the decision and again after it. `tools/dfequiv.py` (not changed here)
    models SSE arithmetic as pure values, so it does not order SSE instructions against each other or
    against the stores of their block (across a call it moves none: the xmm registers written since the
    last call are the call's arguments, one read after a call with no write since is unproven, and loads
    are versioned at calls); with an ordering marker per SSE instruction, ordered against every effect (a
    measurement, 3908 markers), its proofs and the count stay the same: none moves an SSE instruction.
  - **A. A call through a pointer (not built; Chris's decision, 2026-12-29: it stays unproven).**
    `DrawMenu` holds the MenuInfo index in edx (original) and ecx (ours) up to `call eax`. Three rules
    reject it, each alone: it ends in `jmp eax` (a tail call through a pointer), so every line counts as a
    possible target with every register in place (round 6); the call through `MenuInfo[i].drawfn` reads
    ecx and edx (round 3's convention); and three of its call sites are in no known function's code (a
    jump table with no proved bound in `LoadingScreenLoop_NewStatus`, and sites the decoding of two other
    loading-screen loops does not reach), so its live-out is every register. The first can be proved from
    the code (a jump reaches a line of its own function only where the image holds that line's address as
    a value, and none of DrawMenu's is held), though alone it proves none of the rejected functions, so it
    is not built; the second cannot: the live-ins of the address-taken functions, from their code,
    together hold every register (ecx for every virtual method's `this`), and which functions the table
    holds is set at run time (`MenuInitialise` copies a caller's table into it), so only the pointer's
    declared type says what the callee reads, a new assumption, which Chris declined: a call through a
    pointer keeps round 3's convention, and its declared type is not taken as an assumption. Measured with
    "a call through a pointer reads no register" over the 32 rejections: `GUIText::Draw` (a `GUIQUERYFN`,
    cdecl) and `BinkTexturesDrawTiled` (`IDirect3DDevice9::SetTexture`, a COM method: stdcall, `this` on
    the stack) would count, as their declared types allow; `DrawMenu` (`void (*drawfn)(MENU *)`) needs the
    other two fixes as well.
  - **C. dfequiv's "effect differs" (no change here; being built in round 9).** `tools/progress.py`
    already gives every partial function to dfequiv, reccmp-effective or not (130 of the 140 functions it
    proves are ones reccmp scores partial), so `CreatureManager::ProcessLocatorLOS` and
    `Action_FollowSpline` are checked today. In both, a store to a frame slot is exchanged with a load
    through a pointer that was itself loaded after the frame's address went to a callee
    (`Creature::GetFootPos(&footpos)` before `fsub dword ptr [eax + 8]`, eax a spline point;
    `DynoScene::RayCast(&ray, &hit)` in the loop's previous pass before `mov ecx, dword ptr [ecx + 8]`,
    ecx the scene manager). Under C's object model the callee may have kept the frame's address where that
    pointer is loaded from, so the load may read the slot and the two orders may differ: an alias the
    rules can't separate, not a gap in them. Separating it needs an analysis that the callees keep no copy
    of the address (from their code; RayCast is unlikely to pass) or the assumption that a callee keeps no
    pointer into its caller's frame. Chris's decision (2026-12-29): build the sound analysis, that the
    callees keep no copy of the frame's address, in dfequiv (round 9, unit esc1); the assumption is not
    taken. An upper bound, measured with a rule stronger than that assumption (no pointer not derived from
    esp aliases a frame slot) over the 247 partial functions not counted: 5 would count, these two,
    `BoxGeom::SqrDistance`, `BoxGeom::Clone` and `ClipQuadToBoxFace`.
  **Round 9** (unit esc1, 2026-12-29: "C, built". Round 8, unit chk2's, is above; its
  case C found that `tools/progress.py` already gives every partial function to dfequiv and that the
  store/load exchanges it fails on are aliases of a frame slot with a pointer loaded after the frame's
  address went to a callee. Chris chose an analysis from the callees' code over the assumption that a
  callee keeps no pointer into its caller's frame; what it adds counts only after a second,
  independent worker has audited it; the argument in full is in tools/dfequiv.py's docstring,
  "Callees that keep no copy of the frame's address"):
  - **C. Callees that keep no copy of the frame's address.** dfequiv's pre-escape rule took the
    creation of a frame address as its escape: every pointer loaded after `NuVecInvMtxRotate(&v, &d, m)`
    could point into the frame. Now each side is analysed on its own code: which frame bytes may hold
    a frame-derived value (data flow through every operation; a value read through a frame-derived
    address, and a store through one, count too), and at each call what reaches the
    callee (registers, its argument bytes, the x87 and xmm registers, the flags). A callee that gets
    nothing tainted needs no analysis; one that does is summarised from its own code, through its
    callees: what it returns in eax, ecx, edx or on the x87 stack, the argument bytes it leaves
    tainted, and the stores of a tainted value it makes into an argument's object at a known offset
    (the caller adds those bytes to the ones it tracks, or escapes when the object is not in its
    frame). Anything else is "may keep" and the frame escapes there, as before: a store to a global or
    through another pointer, a call through a pointer or an import, a jump table or code the decoding
    does not reach, a branch on a tainted value, recursion, fs:, a callee-saved register left tainted.
    A copy in the callee's own frame dies with it, but the cells below esp may then hold one (so may an
    argument pushed and popped): every lowering of esp makes them tainted until written, and while they
    may hold one, even a callee given nothing is analysed (and a call through a pointer escapes). A
    callee's analysis also checks that each ret is at its entry esp, that its depths agree on every
    edge, and takes its own arguments as reachable through pointers. Aligned frames keep their
    assumption on ebp for a callee that does not read it. As first built the rule had two assumptions
    it did not state, found by unit aud3's audit (tools/dfequiv_nocap_test.py): a callee given only
    ebp that the analysis could not follow, or that stored ebp, counted as keeping nothing; and
    "argx" took the caller's locals above the outgoing arguments as out of reach of a pointer into the
    frame (object extents). Both are gone (aud3's X0_control loses its proof, rightly: its callee reads
    a local through `&L2` while the local beside it holds `&L2`, and nothing in the code but the
    extents keeps that read off it); with the other holes
    it found fixed (a load or store through a frame-derived address, esp lowered other than by
    `sub`, a callee's ret, depths and own arguments, an argument cell overwritten after its push) no new assumption remains. Off: `--no-nocap` (or
    `DFEQUIV_NO_NOCAP=1`); tests: `--selftest-nocap N`. Count (progress.py on 44047adf's build, the rule
    off and on): 6538 -> 6539 of 6808, BoxGeom::SqrDistance gained, nothing lost. Cost: dfequiv over the 247 uncounted
    partials takes 146 s instead of 120 s, about 26 s on a progress.py run of 9 to 10 minutes.
    Of chk2's five, `BoxGeom::SqrDistance` is proven: `NuVecInvMtxRotate` (0x5703a0, ours 0x5a1000)
    reads its two frame arguments and writes the result; `VuVec::operator*(float)` (0x405690, ours
    0x41bc50) returns the result's address in eax and copies its own uninitialised w into it (a
    possibly tainted store into the caller's frame, tracked). So `[ebp + 0xc]`, the caller's output
    pointer, still holds what the caller passed, which by the object model points into no cell of this
    frame, and `fstp dword ptr [eax]` commutes with `mov ecx, dword ptr [esp + 0x18]`, the load of a
    local, the one exchange between the two builds. The other four stay unproven, each for a reason in
    its code. `Action_FollowSpline` (an aligned frame) hands its frame pointer to every callee in ebp;
    `AIParamToFloatEx` (0x4d28d0) calls `NuRDPFVar` (0x56ce50), which calls `get_tok` (0x56ca30), whose
    switch goes through a two-level table (a byte index, then the targets) that dfequiv's decoding does
    not follow: get_tok may then read every register, ebp included, so the ebp assumption does not
    apply (the pre-escape rule leaked there too), and it gets NuRDPFVar's own frame address (the parse
    context) besides, which the analysis takes as frame-derived like the caller's. `CreatureManager::ProcessLocatorLOS` hands `&ray, &hit` to
    `DynoScene::RayCast` (0x598ef0), which hands them on to `OldRayCast` (0x597410); its frame holds
    addresses of its own locals, so what `OldRayCast` reads through those pointers may be one of them as
    far as the code shows (the objects' extents are not in it), and it branches on what it reads.
    `ClipQuadToBoxFace` calls nothing, but stores vertices through pointers kept in its frame that may
    point into its own vertex buffer, where the cells holding pointers are, by the same lack of
    extents. `BoxGeom::Clone` registers an SEH frame (`mov fs:[0], esp`), which any callee can reach.
  - **Part 2: control dependence (`--implicit`, off; unit esc1b, after Chris's decision of 2026-12-29:
    "measure the sound fix first, fix after"; on by default since round 11, `--no-implicit` turns it off).** aud3's last counterexample, `B_branch_rebuild`, is on
    main too: no callee, the function rebuilds its frame address in eax bit by bit from branches on it,
    so eax is made of constants only and both rules take it for no frame address. Neither follows
    control dependence in the function being proved (a callee's analysis already refuses a branch on a
    frame-derived value). The fix, behind `--implicit` (or `DFEQUIV_IMPLICIT=1`), in both rules: a branch
    whose condition (a jcc's flags, a table jump's cell) is not clean, or for the 2026-12-15 rule not
    pre-escape once a frame address may exist, has a region, the blocks reachable from its successors
    before its immediate post-dominator; a block of a region leaves every register, flag, x87 and xmm
    value it changes not clean, and under the callee-capture rule any store in it taints its cell or
    escapes (a constant stored under the branch carries the bit) and any call escapes. The regions grow
    by iteration until they stop. inc/dec keep only CF and a shift by a count that may be 0 keeps the
    older flags, so the condition takes them along. Tests (`tools/dfequiv_nocap_test.py --implicit`):
    `B_branch_rebuild` and four more (a constant stored under the branch, a callee called under it,
    flags a shift by 0 left, CF across `dec`) are UNPROVEN with either rule; three controls still prove
    (a loop on a counter that is not frame-derived, which reloads the pointer; a loop on such a counter
    filling a local array, `[esp + 4 * ecx]`; the pointer loaded where the branches rejoin); `--mutants`
    takes each check out in turn (8/8 caught). Without the switch the five
    are XFAIL. Count (`progress.py --no-write --list`, the same build of 1fac2358's sources): the rule
    off 6538 of 6808 (main's list), the rule on 6539 (with aud3's fixes the same list as before them,
    BoxGeom::SqrDistance the one gain), the rule on with `--implicit` 6536, the rule off with it 6536
    too (the same list: main's less FindFinalBossPositions and PCStencilBuild). dfequiv's verdicts on
    all 809 non-exact entries agree: the switch off, every one as before aud3's fixes; on, three proofs
    lost, all three counted only through dfequiv:
    - `BoxGeom::SqrDistance` (0x59f4d0, the rule's one gain; other: a float compare). `fcomp dword ptr [esp + 0x2c]` at
      0x59f539 reads a local that NuVecInvMtxRotate wrote through the pointer it was given, which the
      load rule counts as possibly frame-derived (aud3 A), so `jne 0x59f5a4` at 0x59f545 is a branch
      on a frame-derived value; `VuVec::operator*(float)` is called under it (and under two more such
      branches), an escape, and `[ebp + 0xc]` loaded after it is no longer clean.
    - `LevelManager::FindFinalBossPositions` (0x4778c0; a value chosen by a branch, not on a pointer
      compare). Its first callee (0x4a24a0, given `&local`) may keep a copy (an escape, with or
      without the switch); `je 0x477909` at 0x4778ec tests its result, so it chooses eax = 1 or 0,
      `je 0x477a5e` at 0x477913 tests that, and the loop under it steps esi (`this + 0xa28`), which is
      then not clean: its loads (`fld [esi - 4]`) can't be kept apart from the stores to locals.
    - `PCStencilBuild` (0x557dd0; a loop counter, over a global array). After an escape (its callee
      0x557cf0 may keep a copy) every loaded value may be a frame address: `jl 0x557e2a` at 0x558077,
      the loop's back edge, compares the counter `[esp + 0x2c] + 1` with the global count
      `[0x3492e60]`, both loaded, so the whole loop is a region and esi (`0x35b48a7 + 0x68 k`) is not
      clean in it.
    None is a loop over a local array: a loop that stores through a pointer into the frame kept across
    its blocks escapes already (the store rule; the 2026-12-15 rule escaped at the lea), and one that
    indexes `[esp + 4 * i]` on a counter that is not frame-derived is no region. Two of the three lose
    their proof after an escape that is there without the switch: from it on every loaded value may be
    a frame address, so a branch on one is a branch on a frame-derived value. Cost: dfequiv over the
    809 entries 379 s -> 432 s (two runs side by side on a busy machine); progress.py 735 s -> 660 s
    (noise). The switch stays off: turning it on is Chris's call.
  **Round 10** (unit jt2, 2026-12-29: jump tables in the callees dfequiv analyses; on top of round 9, the
  argument in full in tools/dfequiv.py's docstring, "Jump tables in callees"):
  - **Before.** Every analysis of a callee (its live-ins, its `ret N`, its nocap summary, stack_pop's walk for
    an aligned frame) decoded it without its tables, so a callee with a switch was not analysed: all its
    registers observed, its pop unknown, "may keep" a copy, and stack_pop *assumed* the rets behind its
    table pop as the ones it saw. Measured over the 246 uncounted partials of round 9's list: 85 call a
    callee whose analysis stops at an indirect jump, 150 callees counting each side's on its own; the
    proof below decodes the tables of 105 of them. The other 45 are not tables a guard bounds: `memmove`
    (0x5b7780, ours 0x5b9300; reached from 45 and 43 of the 85, `and edx, 3 ; jmp [edx*4 + T]`) and its
    copy, `_output` (a jump out of its extent), tail jumps through a pointer (`NuLstFree`'s
    `jmp [0x6174d0]`, `CutSceneManager::FadeIn`'s `jmp [edx + 0x2c]`), import thunks, an index reloaded
    from memory after its guard (`PC_INPUT_RUNTIME::TranslateBindings`), a guard further back than
    find_table looks (`HSVtoRGB`).
  - **The rule.** A callee is decoded with find_table's guess (the one the two functions under proof get),
    then each table is proved on the callee's own code by the checks the paired proof has made since
    2026-12-04 (jt_prove, now shared): the jump reads `4*i + T` (two-level: through `B[i]`), i the entry
    value of a register of the jump's block, whose one predecessor ends in `ja` on `cmp x, K` (32 bits, K
    constant) with the register holding x, the block its fall-through, and K + 1 the decoded bound; T and
    B in .text/.rdata, every target inside the decoded region. One side: a callee's analyses are facts
    about its own executions, made in its own image (the original's callee is never paired with ours). A
    table not proved leaves the callee unanalysed, as before. All the analyses that walk a callee use the
    decoded targets or none does: the live-ins and the exact argument extent (their fixpoints over the
    table edges), callee_pop (the `ret N` of every ret block of the decoding, where om.callee_pop stops at
    the jump), stack_pop (the decoding's rets instead of the assumption), nocap (a table jump on a
    frame-derived index refused like a branch on one). entry_fate (the /GS cookie idiom) still stops at an
    indirect jump, which is its conservative answer. No new assumption. Off: `--no-callee-jt` (or
    `DFEQUIV_NO_CALLEE_JT=1`); tests: `--selftest-calleejt N` (a one-level and a two-level table proved;
    the negatives unanalysed, each decoded once the check it names is left out: no guard on one path, the
    guard on another register or value, `test` instead of `cmp`, a 16-bit guard, `jb` the wrong way, the
    index reloaded from memory, a writable table, a target outside the callee, the byte table read
    through another index, the guard two blocks back; caller pairs whose proof needs the code behind a
    callee's table; N real callees and their mutants).
  - **The stack** (built in at the integrator's request: the checks the nocap analysis makes since
    aud3's audit of round 9, and more, for every analysis of a callee decoded through tables): such a
    callee is analysed only if an exact walk of esp over its decoding (ebp followed for `mov ebp, esp`,
    `mov esp, ebp`, `leave`) finds every write of esp modelled, the depths agreeing at every join,
    each block's entry depth the one Func.depths gives (which the live-in analysis starts each block
    from), esp equal to the entry esp at every ret and tail jump (what the `ret N` read for its pop
    means), and every call whose pop is guessed on a path to a ret. It refuses 25 of the 105:
    9 aligned frames (`and esp`) and 16 whose depths differ at a join. In the two looked at, a call's
    pop is not known and Func.depths' guess of 0 is wrong: `NuRndrQueueDrawList` (0x550de0) calls a
    method through `call dword ptr [ecx + 0x30]` that pops its arguments (the depths are 40 and 64 at
    the join before its ret), 0x483b80 calls 0x483570, whose `ret N` no walk reads. So 80 of the 150
    callees are analysed now. The same guess of 0 sits in the analyses of a callee without a table: the
    nocap analysis now checks the depths and the rets (round 9, after aud3), args_exact had its own
    check, but observable_inputs (the live-ins) starts every block from Func.depths unchecked. Measured
    (the checks applied to every callee, not kept): about 400 callees fail them, and of the 446
    counted functions that are not exact, dfequiv's verdict changes for two only: `BoxGeom::SqrDistance`
    is lost (its callee `VuVec::operator*(float)` is an aligned frame, which the walk does not model and
    the nocap analysis handles itself) and 0x41d570, counted already, is gained (the two sides' callee
    windows differ; the fallback's are the same). So no counted proof rests on those depths today.
  - **Count** (progress.py, the rule off and on, on round 9's code with aud3's fixes merged, the stack
    checks in): 6539 of 6808 both ways, the lists identical (the relocsafe and fragment lists too): no
    function gained, none lost; the same before the fixes and the stack checks, and after esc1's
    IMPLICIT switch (off by default then; on since round 11) was merged. The measurement
    predicted it: decoding the 150 callees' tables by the guess alone, unproved, changes no verdict of
    the 246 and moves the first reason of two (`FPSPlayer::ProcessAbilityTrigger`, whose own table is
    not guarded by one predecessor, and `ShaderCompilerDictionary::EmitAttribute`, whose effects differ
    on a table of its own); both stay unproven for reasons in their own code.
  - **Action_FollowSpline** (0x443900) is still unproven, at the same exchange (block 18). get_tok
    (0x56ca30, ours 0x599270), whose two-level table stopped round 9's analysis, is analysed now, and
    what blocks it next is the nocap rule, not a table: get_tok gets NuRDPFVar's frame address (the
    parse context) in esi, and its first branch tests the byte at `[[esi + 8] + [esi + 0xc]]`, a value
    read through a frame-derived address, which the rule now takes as frame-derived (after aud3); and
    `Creature::GetFootPos` (0x4058d0, ours 0x425ec0) copies its result through its output pointer,
    which it reloads from its argument slot after its call to `NuVecMtxTransform` (handed addresses of
    its locals), so the rule takes the pointer as frame-derived, and a store through one escapes.
  - **relocsafe** (unchanged here, chk2's change being under audit) has the same gap: its callee_live_in
    and callee_must_write take every register as read, and none as written, at a callee's indirect jump.
    Measured (relocsafe unchanged, its walks fed the proved tables' targets from outside): none of the 33
    functions it rejects changes verdict or first reason, though the walks' answers do change for
    callees with tables (0x550de0's live-ins go from every register to ebx, esi, edi and ebp). So the
    gap blocks nothing today.
  **Round 11** (unit dfs1, 2026-12-29: what rounds 9 and 10 left open in tools/dfequiv.py, on top of both,
  worker/jt2 and worker/esc1 merged; each change is its own commit with tests that fail without it, and its
  argument in full is in dfequiv.py's docstring, under the name given):
  - **Count** (`progress.py --no-write --list` after each change, on one build; main has 6539 of 6808). The
    merge: 6540, main's list plus `BoxGeom::SqrDistance` (0x59f4d0), round 9's gain (IMPLICIT off then).
    1, IMPLICIT on: 6537, less `LevelManager::FindFinalBossPositions` (0x4778c0), `PCStencilBuild`
    (0x557dd0) and SqrDistance, esc1b's three (round 9, Part 2, gives each one's branch). 2, the stack
    checks on every callee: 6537, the lists identical (the relocsafe and fragment lists too), and so with
    `--no-callee-stack`. 3, the flags after a shift by 0: identical. 4, SSE ordering: identical. The
    entry-loop fix (below): identical. 5, ARGREADS: 6538, SqrDistance gained, nothing else moved. With the
    proposal order of 4 corrected (below): 6538, identical. 6, the flags (unit flg1, below): 6538, identical
    (the relocsafe and fragment lists too). 7, aud4b's audit and unit fx2's fixes (below): 6538 after each,
    identical. 8, unit fx3's follow-ups (below): 6531 after a guessed pop's loop in the function proved
    (seven lost), the lists unchanged by the two checks left off, 6528 after a callee's pop shown from its
    code (three more). Against main (6539): FindFinalBossPositions
    and PCStencilBuild lost (IMPLICIT), SqrDistance gained (round 9's rule, kept under IMPLICIT by
    ARGREADS); the relocsafe list differs on those three lines only, the fragment list not at all; and
    fx3's ten.
  - **1. IMPLICIT on** (Chris's decision after round 9; "Control dependence"). Control dependence is
    followed by default; `--no-implicit` or `DFEQUIV_NO_IMPLICIT=1` turn it off for audit comparisons
    (`--implicit` is gone). tools/dfequiv_nocap_test.py expects it on, and fails when dfequiv has it off;
    `--no-implicit` there expects the five control-dependence cases to fail, as on esc1's code.
  - **2. Stack depths of every callee** ("Stack depths of every callee"). Round 10's jt_stack_check now runs
    on every callee callee_func decodes, tables or not; a callee that fails it is unanalysed. Two things
    were added to the walk. Aligned frames are modelled (`and esp, -2^n` gives an aligned base; below it
    depths are exact; a join or a ret compares base and depth), so `VuVec::operator*(float)`, the aligned
    callee on which round 10's measurement lost SqrDistance, passes: 351 of the original's 543 aligned
    functions decode as callees. And a pop guessed 0 that a restore from ebp (`mov esp, ebp`, `leave`,
    `lea esp, [ebp+k]`) hides is refused: the restore sets esp from ebp, so jt2's reach check (a guess on
    a path to a ret) never saw the guess, though every depth between the call and the restore is off by
    the real pop (55 of the aligned functions as callees; callees with tables too). `--selftest-calleestack`:
    16 synthetic callees (each negative decoded once its check is left out), caller pairs (one PROVEN with
    `--no-callee-stack`, wrongly: its callee stores esi on the arm Func.depths does not take), the
    original's aligned functions by verdict.
  - **3. The flags after a shift by a count that may be 0** (esc1b's finding; "Flags after a shift"). x86
    leaves the flags of a shift by 0 as they were; the flags model took them as the shift's. A shift whose
    count may be 0 (cl, or an immediate 0) now has the older flags as a third operand of its flags node,
    in the equivalence model and so in NOCAP's data flow (setcc, adc after such a shift; Exec.flkeep,
    IMPLICIT's special case for branches, is gone), and the flags liveness takes such a shift (and rol,
    ror, rcl, rcr, shld, shrd, which Exec does not model) as keeping the flags live. Three cases in
    dfequiv_nocap_test.py, each PROVEN before: `cmp eax, K; shl ebx, cl; je` with K differing
    (F_shift0_flags), the same across a block boundary (F_shift0_flags_block: the liveness), `setne`
    after `test edx, bit; shl esi, cl` rebuilding the frame address (B_setcc_shift0); `--mutants` takes
    each part out. No count moved, as esc1b's scan predicted.
  - **4. SSE ordering** ("SSE ordering"; the SSE exceptions are not assumed masked, as Chris decided for
    relocsafe). dfequiv modelled SSE arithmetic as pure lane values, so within a block it accepted SSE
    instructions exchanged with each other or moved past a store, a call or a load; with an exception
    unmasked, the trap would then come at another point. Every modelled SSE instruction that may raise a
    SIMD floating-point exception now adds an effect, ordered against every other effect, and every later
    load of the block holds it in its version. Which may raise is read from each instruction's "SIMD
    Floating-Point Exceptions" in Intel's SDM: add, sub, mul, div, sqrt, min, max (ps and ss), the cmpXX
    compares, comiss, ucomiss, cvtsi2ss, cvtss2si, cvttss2si; rcp and rsqrt, the moves, shufps,
    unpcklps/unpckhps, movhlps/movlhps and the bit operations raise none and stay free. `--selftest-sse`:
    six ordering cases (addss and mulss exchanged; addss past a store and past a load; sqrtss, cmpltps,
    cvttss2si past a store), UNPROVEN, each PROVEN with the markers taken out; four controls PROVEN. No
    count moved (chk2's measurement with markers on stores and calls had found none; the loads are in
    here). `--exact-aligned` lost one exact function, `LegoPickupScreen::Process` (0x48a2d0): the markers'
    kids hold loads whose versions name every earlier store, and cmp_effects, trying the markers in its
    first pass, learned a wrong slot pair from their positional compare. It now proposes from the markers
    last, and not in the first pass (only which pair is proposed changes): 294 of 315 again.
  - **An entry block that a loop enters** (found here; a hole of the callee-capture rule since round 9).
    nc_argptr took the entry block's in(0, r), and its load of `[esp+4+k]`, as the argument's value; when
    a loop enters block 0 again they are the values of a later pass. A callee looping from its first
    instruction and stepping its pointer (`LP: mov [ecx], ecx; add ecx, 4; sub edx, 1; jne LP`) stored
    into cells its caller never tainted: given &L - 4 it stores &L into L, and the caller took L as clean
    (dfequiv_nocap_test.py's I_entry_loop: PROVEN before, though the two sides differ concretely). The
    entry values are now taken only when no edge enters block 0 (Exec.entry_once; for a tail-called
    target's writes and the test of ebp as the frame pointer handed down too). No count moved.
  - **5. A callee's reads through its arguments** (ARGREADS, on; `--no-argreads` or `DFEQUIV_NO_ARGREADS=1`
    turn it off; "A callee's reads through its arguments"). It wins SqrDistance back under IMPLICIT, by
    an analysis, no new assumption. In a callee's analysis a value loaded through a frame-derived address
    that is no cell of its own frame was never clean (aud3 A); so NuVecInvMtxRotate's results, computed
    from SqrDistance's locals, which it reads through its second argument, were not, and SqrDistance's
    branch at 0x59f545 on the local they went into (`fcomp [esp+0x2c]`) was one on a frame-derived value,
    with VuVec::operator* called under it. A load at an argument's entry value plus a constant reads one
    cell of the caller's frame; while nothing can have stored a frame-derived value there since the call,
    it holds one exactly when the caller's tc says that cell does. So the callee's analysis takes such a
    load as clean and records it, while it has stored nothing frame-derived into an argument's object and
    its own argument area is tainted only as its caller gave; the caller checks each read at the call (a
    plain cell of its frame at or above esp, outside tc; or, in a callee, a read through its own argument,
    passed up to its caller); a tail jump passes them on when the target's arguments are unchanged; and
    when a read fails the callee is analysed again without them. dfequiv_nocap_test.py: six
    counterexamples, one per check (the cell read holds &L; the pointer is below the caller's esp, where
    the callee pushed &L; a read after a write into another argument's object; a pointer to the callee's
    own argument cell, which it set to &L; a read after a write by a nested callee and by a tail-called
    one), each PROVEN once its check is taken out (`--mutants`: 18 of 18 caught); controls through a
    nested call and a tail jump, and X0_control (given up with argx in round 9), PROVEN with ARGREADS
    only. `--selftest-nocap`'s "K0: pointer = the call's ecx" (K0 returns L's value) is PROVEN with it.
  - **Found, not fixed.** (a) (Fixed in 6 below.) `sub esp, imm` in a frame that is not aligned leaves the
    flags model's flags as they were (Exec.i_sub sets them in an aligned frame only): `cmp eax, 0x1234;
    sub esp, 8; je` against `sub esp, 8; cmp eax, 0x1234; je` is PROVEN, though the first branches on the
    sub's ZF. Of the original's 1815 `sub esp, imm`, one has its flags read before they are written: the
    CPUID check at 0x5840e0 (`pushfd`), which is not counted through dfequiv. Setting the flags there
    makes them frame-derived for NOCAP, so every callee called right after a `sub esp` would be analysed
    (the rule hands it the flags) unless the rule first asks whether the callee reads its incoming flags:
    not measured. (b) In the function being proved, a block after a call whose pop is guessed still starts
    from Func.depths (the existing assumption of the index pairing; the hidden-guess refusal is for
    callees only).
  - **6. The flags after `sub esp`, and the flags a call or a division left** (unit flg1, on top of the
    above; "Flags after sub esp"). Found, not fixed (a) above is fixed: `sub esp, imm` sets fl(sub, esp,
    imm) in every frame, as `add esp, imm` and the aligned frame's `and esp` already did (of the other
    instructions Exec accepts that write esp, the moves, lea, xchg, push and pop write no flags, and the
    arithmetic ones, through alu, inc/dec, neg, the shifts and imul, already set them from esp's value).
    Those flags are frame-derived, and NOCAP's call rule handed them to every callee called before another
    instruction wrote the flags (368 direct calls and 31 through a pointer in the original), so with the
    fix alone such a callee is analysed, and is an escape where the analysis cannot follow it. The rule
    now hands the flags only to a callee that may read them, which flags_read decides from the callee's
    own code: a walk of the entry flags not yet defined along every path of its decoding (callee_func and
    its stack checks, so a ret is a return), with what each instruction reads and defines taken from the
    SDM (a flag the SDM leaves undefined counts as possibly kept; an instruction in no table reads them
    all; a nested call or a tail jump is asked the same). Of the 368 direct calls, 287 have a callee that
    reads none; the other 81 callees are not decoded or fail the stack checks, and are still given the
    flags, as are the 31 calls through a pointer. The sweep fixed three neighbours. A callee's tail jump
    gave its target the flags as clean. NOCAP took the flags a call or a division left as clean at the
    next call, tail jump and block exit, though the callee may leave the flags it was given (one that
    reads none of them) or make them from a frame-derived input (Exec.flt now says when they may be
    frame-derived). And inc/dec (which keep CF) and a shift by cl (which keeps every flag when cl is 0)
    after a call or a division took the block's entry flags as their older flags, in the equivalence model
    and in NOCAP alike, so `cmp eax, K; call f; inc ecx; jb` was PROVEN the same for two K though f (`ret
    4`) leaves the cmp's CF: their older flags are now a leaf no read may see (a jcc, setcc, adc or sbb
    that reads one of its flags, or flags a successor reads at a block exit, is UNPROVEN; `call f; dec
    ecx; jne` still proves), and the branch rule of a callee's analysis follows branch_cond, as IMPLICIT's
    does. Listed, not changed (decisions for the maintainer): the equivalence model compares no flags at a
    call, a tail jump or a ret (an implicit assumption: no callee reads the flags it is given, no caller
    those a callee leaves; relocsafe states it); the flags an instruction leaves undefined (imul's SF, ZF
    and PF, a shift's OF past a count of 1, AF after a logical operation) are a function of its operands
    in the flags nodes, where the SDM allows any value (flags_read takes the strict reading); an integer
    division's fault (#DE) is no effect, so a division whose results are dead may be missing on one side.
    **Count**: 6538 of 6808 on the final code, the list identical to dfs1's head (the relocsafe and
    fragment lists too); the same with the fix alone (Exec.i_sub, NOCAP handing `sub esp`'s flags to every
    callee), and with flags_read off (every callee taken as reading them): the naive fix would have cost
    nothing either, and flags_read buys no counted function today, only fewer escapes.
    dfequiv_nocap_test.py: ten cases, each PROVEN on dfs1's code but C_flags_callee and the two controls
    (F_sub_esp_flags, F_call_inc_cf, F_call_inc_cf_block, F_div_dec_cf, F_call_shift0, the control
    F0_call_dec_zf_control; C_flags_callee, C_flags_passthrough, C_flags_tail, and the control
    C0_flags_unread_control, UNPROVEN with the fix alone); 57/57 (`--no-implicit` 52/57, `--no-argreads`
    54/57, the same expected failures), `--mutants` 29/29. Every selftest `--help` lists, against dfs1's
    head, all exit 0, outputs identical but `--selftest-dforder`'s node and probe counters (20088 -> 20041
    nodes, 241230 -> 199232 learnable() calls; with the fix of `sub esp` alone 20096 nodes and the same
    calls; the verdicts the same: 0 PROVEN, the table injective, 0 disagreed). `tools/gate.py --same-exe
    --syntax64`: GATE PASS (exact 6298, .text and .data the same, the 64-bit count 39); tools/linkcheck.py
    and `tools/scan64.py --check` pass.
  - **Checks** (dfs1's code; after aud4a and nc2, see below). dfequiv_nocap_test.py 47/47 (`--no-implicit`
    42/47 with the five control-dependence cases expected to fail; `--no-argreads` 44/47, X0_control and the
    two R0 controls), `--mutants` 18/18.
    Every selftest `--help` lists, on the final code against the merged base (71a6c8e2, IMPLICIT on), all
    exit 0, outputs identical but where these changes say: `--selftest-sse` (the ten new cases),
    `--selftest-nocap 0` and `6` (SqrDistance's eight mutants PROVEN with the rule on again, as before
    IMPLICIT), `--exact 200` and `--exact-aligned` (more effects, the SSE markers; the same verdicts),
    `--selftest-calleestack` (new), `--selftest-dforder` (its probe counters, as in every run);
    `--selftest-lincross` identical too (its "FAILED: 3", three synthetic cases, is the base's). `tools/gate.py --same-exe --syntax64`: GATE PASS (exact 6298, .text and
    .data the same, the 64-bit count 39 as the baseline); tools/linkcheck.py and `tools/scan64.py --check`
    pass.
  - **aud4a's audit, and the fixes** (units aud4a and nc2, 2026-12-29; in dfequiv.py's docstring under
    "Callees that keep no copy of the frame's address", its bullet "The callee's own view of the frame", and
    "A callee's reads through its arguments"). aud4a audited the frame-address rules of rounds 9 and 11
    (NOCAP, IMPLICIT, entry_once, ARGREADS) on 8faada0e and found them unsound: two holes, seven synthetic
    counterexamples (each PROVEN with the rule on, UNPROVEN off, the two sides differing concretely), no
    verdict on this exe resting on them, as they need a caller passing the address of its outgoing argument
    cells or a callee reading its caller's locals through esp. (W) A callee's store of a frame-derived value
    through an argument's pointer was recorded only in its summary's writes, which the caller maps onto the
    cell the pointer reaches; where that pointer reaches the callee's own view of the frame, [esp0 + 4, ...)
    (its argument cells, the caller's locals), the callee read the cell back through esp as clean
    (W_ptr_own_arg, W_ptr_own_arg_ret, W_ptr_caller_local, W_ptr_nested; R_nested_own_view, ARGREADS's form:
    a nested callee's read of the cell passed nc_read_cell). (PA) Exec.version used Func.pre_args in a
    callee's analysis, which bypassed aud3's I fix in the blocks before an instruction taking an argument's
    address (I_own_arg_pre_args, I_own_arg_pre_args_nested). nc2 fixed both, each in its own commit: no
    pre_args in a callee's analysis; and `deep`, which was computed and part of the summaries' key but never
    consulted, is now the taint of the callee's view, an offset: after a write into an argument's object
    every cell from its first argument cell up is deep (not clean, and refused by ARGREADS's check), handed
    to a nested callee (analysed even when given nothing else) and to a tail-called target, and the caller
    refuses a write below its esp, which would land in the callee's own frame. nc2 found eight more ways to
    the same end, each PROVEN on 8faada0e: the pointer below the caller's esp (W_ptr_below_esp), a nested
    callee given nothing tainted (W_nested_unanalysed) and a tail-called target (W_tail_target) reading the
    cell, a rep movs from it with its count known and not (W_rep_source, W_rep_source_count), an indexed
    load (W_indexed_load), the overwrite of PA made by a rep stos (I_own_arg_pre_args_rep), and the one case
    for which the old flag was set: an aligned frame's tainted entry region, which a callee reads through
    esp at an offset the alignment decides (D_aligned_entry_region). The docstring points of the audit:
    NOCAP's "the caller tracks it" held for the caller, not the callee (W); ARGREADS's fallback is not
    --no-argreads's summary (F0_fallback_nested_control, sound); IMPLICIT does not ask whether an arm
    terminates (aud4a's H_hang_arm), no new hole, as the object model already takes a constant never to be a
    frame address (H0_const_ptr). aud4a's hand checks of the three functions this round moved: ARGREADS's
    argument holds for SqrDistance; FindFinalBossPositions and PCStencilBuild are the same code, lost to
    IMPLICIT and to an escape (main's count is right; aud4a names a refinement for each). **Count:** 6538
    before and after the two fixes, the counted, relocsafe and fragment lists identical (progress.py, 467 s
    on the base and 456 s on the final code). **Checks:** dfequiv_nocap_test.py 82/82 (aud4a's 24 cases,
    nc2's eleven: eight counterexamples and three controls; `--no-implicit` 73/82, the nine
    control-dependence cases expected to fail; `--no-argreads` 77/82, the five that need ARGREADS),
    `--mutants` 29/29 (nc2's eight: each check of W, and PA's, taken out lets its case be PROVEN; the meet's
    least offset is pinned by none, as a write is recognised in the entry block only). Every selftest
    `--help` lists (the eighteen runs of dfs1's checks above), on the final code against nc2's base (24a7a22f):
    all exit 0, outputs identical (`--selftest-lincross`'s "FAILED: 3" is the base's). `tools/gate.py
    --same-exe --syntax64`: GATE PASS (exact 6298, .text and .data the same, the 64-bit count 39 as the
    baseline); tools/linkcheck.py and `tools/scan64.py --check` pass.
  - **aud4a's re-check, and nc2's second round** (units aud4a and nc2, 2026-12-29; dfequiv.py's docstring, the
    sub-bullet "Aligned frames" of "The callee's own view of the frame", and "A callee's own esp"). aud4a's
    re-check of the W and PA fixes found them sound in plain frames and four counterexamples in aligned frames,
    each PROVEN before nc2's fixes too: an entry-esp cell below the pre-alignment esp lies in the aligned region
    or its padding, at a place the alignment decides, and the aligned clauses took every such cell to lie above
    A. nc2 fixed them in two commits. (AW) A callee's write at esp0 + o while esp = A + e is taken only when
    o + d >= max(0, e) (A_write_below_esp_aligned, A_write_below_esp_aligned_callee). (AS2) Where esp's frame
    base changes, tc's bytes get every name they may have on the new base: at `and esp` those below the old esp
    (A_stale_below_align and, ARGREADS's form, A_stale_below_align_read), at `mov esp, ebp` the aligned
    region's and the padding's below the pre-alignment esp; `and esp`'s padding is the alignment's width, not
    16 bytes. nc2's neighbours, each PROVEN on bdc1d4a7: a negative offset from an entry-region pointer
    (A_write_below_esp_aligned_offset), a stale push read back after the restore (A_stale_after_restore), `and
    esp, -64`'s 60 bytes of padding (A_padding_wide). A first version renamed the padding into the entry region
    at the restore too, which tainted an aligned callee's saved ebp and lost BoxGeom::SqrDistance
    (A0_restore_padding_control pins the fix). aud4a's shared assumption N_given_nothing_esp_ret (a callee given
    nothing returns `lea eax, [esp+0x14]`, its caller's &L: PROVEN under every rule) is checked by a new switch,
    OWN_ESP (--own-esp), off by default: own_esp_check reads the callee's code, and its callees', for an address
    built from its own esp above its argument cells, esp or its frame pointer read as a value or handed on, and
    calls or jumps through a pointer,
    and a callee that may is an escape for NOCAP's nc_call and for Func.find_escape. With it on, a cell a callee
    reads through esp is still taken for its argument (N_read_as_argument, an expected failure). **Count:**
    6538 on the base (bdc1d4a7) and on the final code, the counted, relocsafe and fragment lists identical
    (both as fx2's); with OWN_ESP on 6532, six lost to callees the check cannot read (two calls through a
    pointer, two callees calling through one, two chains into code Func cannot decode; the docstring names them),
    none to a callee that builds such an address, so it stays off for the maintainer to decide. **Checks:**
    dfequiv_nocap_test.py 112/119 (seven expected failures: the six OWN_ESP cases and N_read_as_argument),
    `--own-esp` 118/119, `--no-argreads` 107/119, `--no-implicit` 103/119, `--mutants` 51/51 (nc2's eleven
    new ones: AW's two, AS2's five, OWN_ESP's four, run with it on); each new counterexample is PROVEN
    without its fix (on bdc1d4a7, or with OWN_ESP off). dfequiv_audit_test.py 36/38 as on the base, with
    OWN_ESP on too. Every selftest `--help` lists (the eighteen runs above), on the final code against the base
    (bdc1d4a7): all exit 0, outputs identical (`--selftest-lincross`'s "FAILED: 3" is the base's). `tools/gate.py
    --same-exe --syntax64`: GATE PASS (exact 6298, .text and .data the same, the 64-bit count 39 as the
    baseline); tools/linkcheck.py and `tools/scan64.py --check` pass.
  - **aud4b's audit, and the fixes** (units aud4b and fx2, 2026-12-29; in dfequiv.py's docstring under "Proof
    discipline and assumptions", "Stack depths of every callee", "Flags after sub esp", "Flags at a call,
    a tail jump and a ret", "A division's fault" and "The direction flag"). aud4b audited dfs1's changes to the
    stack and flags model (the stack checks on every callee, the flags after a shift by 0, SSE ordering) and
    found them unsound: tools/dfequiv_audit_test.py, synthetic pairs run on a concrete interpreter (a
    counterexample must differ there and be UNPROVEN, a control agree and be PROVEN), ten counterexamples
    PROVEN on dfs1's code and on main's. (G) In the function proved a pop guessed 0 (a call through a pointer,
    a callee whose `ret N` is not found) is caught by the check at the ret only while esp carries it, and
    `mov esp, ebp`, `lea esp, [ebp + k]` or `xchg esp, ebp` set esp from a register computed before the call
    (five cases). (S) A callee's guess counted as checked when some path from the call reached a ret, though
    the execution may take another (S_reach_untaken_path). (F) inc/dec and a shift by 0 after a call or a
    division took the block's entry flags as their older flags (three cases, closed by flg1's flu leaf before
    the merge), and a callee may read the flags it is given (F_callee_reads_entry_cf). Also four checks of
    jt_stack_check that no selftest case needed (the K_* cases, which pass), and the SSE markers of maxss,
    minss, comiss and ucomiss pinned by no case. fx2 merged worker/flg1 and worker/aud4b and closed them,
    each in its own commit with its cases taken off XFAIL, each failing without its fix (`--mutants` takes
    each fix out). (G) After a guessed pop, Exec.guess_esp_check lets esp be written in the block only as
    itself plus a constant, or from an ebp copied from esp after the call; the neighbours `mov esp, ebx` and
    `add esp, ecx` (with ebx or ecx computed before the call) were PROVEN too and are refused. (S) The blocks
    reachable from a callee's guessed call must hold no cycle (guess_may_loop), so every execution from the
    call reaches a ret or a tail jump, where the depth is checked; this reads "a callee returns behind its
    call" as every call returning. In the function proved the same hole is open (S_proved_untaken_path, an
    expected failure): the same rule there costs seven counted functions (FrontEnd::ProcessZones
    0x432cb0, AIScriptFindRefScripts 0x4d2200, GenDebIndexImprovedRadial 0x4e4230, GenDebIndexRadialStar
    0x4e45a0, DebrisProcessGeneration 0x4eb150, APIMenuDrawMemCardSlots 0x523790, CompoundGeom::Clone
    0x5abb30), a decision for the maintainer. (F) Open, a decision for the maintainer: comparing the flags
    at every call and tail jump whose callee may read them (and refusing undefined ones there) costs 23
    counted functions (Creature::DefaultAttack, CutSceneManager::LoadLevelData,
    ButtonWall::ProcessLinkUpWindow, CShopRoom::ProcessLinkUpWindow, Action_MoveToLocator,
    GUI_DrawGoldModeBar, GUI_DrawVorticesCount, GUI_DrawMaskBounce, LevelManager::CollideWithContextCamera,
    PickupManager::PickBlock, FPSPlayer::Terrain, FaceInfo::Process, GUIIcon::Draw, PlayMusic,
    charbaseEvalInst, GenDebIndexImprovedRadial, GenDebIndexRadialStar, GenDebIndexBounceXZ,
    DebrisProcessGeneration, RefreshUI, ConvexMesh::Render and the two ConvexMesh constructors), and the
    flags at every ret 28 more (VuMtxMul, MulMtx, the MtxMul and VuMtxMul variants, BoxGeom::SqrDistance,
    the GetManifold* functions among them); the docstring gives four options. The undefined flags (aud4b's
    list): imul's SF, ZF, AF and PF, a shift's OF past a count of 1 and AF, shl's and shr's CF at or past the
    width and AF after a logical operation were functions of the operands in the flags nodes; a read of one
    is now refused, at a block's exit by the flags the successor reads (U_* cases). #DE: a division is an
    ordered effect (the SSE marker) unless the model shows it cannot fault (a constant divisor, edx 0 below it
    or cdq's); DE_* cases. DF: Exec models no write of DF and only rep movs/stos, compared against rep nodes
    only, so DF is the same on both sides and no string instruction meets other code; NOCAP's rep rule relies
    on the ABI's DF (an existing assumption); nothing changed. SSE: --selftest-sse gains maxss, minss, comiss
    and ucomiss moved past a store, each PROVEN with its mnemonic taken out of SSE_RAISES. Step 3: Func.depths
    did not follow `lea esp, [esp + k]`, `lea esp, [ebp + k]`, `mov esp, ebp` or `leave`, and fdepth compares
    it at block entries only, while find_escape reads it at every lea: after `lea esp, [esp + 0x20]` an lea of
    arg0 was a local's, and a callee writing through it was not ordered against a load of arg0 (D_lea_esp_depth,
    D_lea_esp_ebp_depth, PROVEN before). It now follows them (ebp's depth too) and makes the depth unknown after
    any other write of esp; two selftest callees where `mov esp, ebp` ends a block are decoded now, rightly.
    **Count** (progress.py, one build): the merges 6538, identical to nc2's and flg1's (the counted,
    relocsafe and fragment lists); after G, S, the undefined flags, #DE and Func.depths, each in turn, 6538,
    the three lists identical. **Checks:** dfequiv_audit_test.py 36/38 (the expected failures
    S_proved_untaken_path and F_callee_reads_entry_cf, the two open holes), `--mutants` 12/12;
    dfequiv_nocap_test.py 92/92 (`--no-argreads` 87/92, `--no-implicit` 83/92, the expected failures as
    on the merged base), `--mutants` 40/40. Every selftest `--help` lists, on the final code against the
    merged base (066346ea): all exit 0, outputs identical but where these changes say: `--exact 200`,
    `--exact-aligned` and `--selftest-aligned 3` (the division markers: more effects, the same verdicts),
    `--selftest-sse 3` (the four new cases), `--selftest-calleestack` and `--selftest-calleejt 4` (the
    callee where `mov esp, ebp` ends a block is decoded now; of calleejt's real callees 0x4cb720 is no
    longer decoded, a loop after a guessed call, so 0x4112e0 is the fourth); `--selftest-lincross`'s
    "FAILED: 3" is the base's. `tools/gate.py --same-exe --syntax64`: GATE PASS (exact 6298, .text and .data
    the same, the 64-bit count 39 as the baseline); tools/linkcheck.py and
    `tools/scan64.py --check` pass.
  - **Unit fx3's follow-ups** (2026-12-29; the maintainer's decisions on fx2's three open items, and aud4b's
    re-check of fx2's fixes; in dfequiv.py's docstring under "Proof discipline and assumptions", "A pop read
    from a callee", "A call that may not return" and "Flags at a call, a tail jump and a ret"; worker/aud4b's
    new cases merged). **1. A guessed pop in the function proved** (fx2's S_proved_untaken_path): the callees'
    rule (no cycle reachable from a guessed call, guess_may_loop) on both sides in Prover.run, the loss
    accepted: 6531, the seven fx2 named lost (0x432cb0, 0x4d2200, 0x4e4230, 0x4e45a0, 0x4eb150, 0x523790,
    0x5abb30), nothing else moved; a later unit is to win them back by a guessed pop as a symbol. **2. "A call
    returns behind itself", read narrowly** (if a call returns, it returns there; it may not): may_end
    refuses, after a guessed pop, anything on the way to the check that may end the execution (a call whose
    callee callee_returns does not show to return from its code: decoded, no cycle, its own calls the same to
    RET_DEPTH 6; a trap; a division; an SSE instruction that may raise), in the function proved and in every
    callee's analysis. Counterexamples first: S_proved_noreturn (a guessed call, a store through the misplaced
    cell, a call that never returns) and its tail, nested, pointer and division neighbours, S_reach_noreturn
    (a callee's; aud4b's S_nested_callee_loops is the same pair). Cost: 6529, two lost, charbaseEvalInst (a
    `call eax` after a guessed `call 0x553070`) and GenDebIndexBounceXZ (0x533720 after a guessed `call eax`:
    Ghidra's extent ends before its last ret, and it has a loop), so the check is off (`--guess-returns`,
    `DFEQUIV_GUESS_RETURNS=1`), for the maintainer. **3. Flags at a call, a tail jump and a ret**: the finer
    model ((a) the flags after a call its result, cfl, a kept flag the older one; (b) the flags given compared
    as far as the original's callee may read them, undefined ones refused; (c) `xor r, r` and `sub r, r` one
    node; the liveness of calls and tail jumps), behind `--flags-call` and `--flags-ret`, off: FLAGS_CALL 6507
    (24 lost, every one on AF: undefined after test, or, shr or a call, where a callee through a pointer or
    not decoded may read every flag), FLAGS_CALL+FLAGS_RET 6505 (also GUI_DrawMaskBounce, the kept masks of a
    callee only ours decodes, and WavReader::SeekTime, a division's flags at the ret); of fx2's 20 and 27 more
    (outside item 1) 5 and all 27 are kept, 9 are lost that fx2's measurement, taken before its own fix of the
    undefined flags at a block's exit, kept. The functions are listed in the docstring. **4. A pop read from a
    callee** (aud4b's G_chkstk_known_pop, on main too): `ret N` is a callee's pop only when its own code shows
    it (pop_shown: its decoding passes jt_stack_check, the same `ret N` at every ret, its tail-jump targets
    shown), behind callee_pop and stack_pop; otherwise the pop is guessed (plain frames) or unknown (aligned
    ones). Neighbours, PROVEN before: G_pop_more_than_ret (a callee popping its arguments before a plain
    `ret`, which stack_pop, the reading aud4b's simulated fix trusted, accepts), G_tail_to_chkstk,
    G_aligned_pop_more, and K_nested_chkstk_frame (a callee's depths after a nested __chkstk-like call). On by
    default (`--no-pop-shown` for comparisons): 6528, three lost (SetOverrides: printf calls __SEH_prolog,
    whose `sub esp, eax` leaves their pops guessed, and a loop follows; CutSceneController::Process: sprintf,
    whose `leave` follows a guessed call, and a join after a call through a pointer in CutSceneManager::Play's
    callees; CutSceneManager::LoadLevelData: an import's pop, `call [__imp_EnterCriticalSection]` on one path
    of NuThreadCriticalSectionBegin, down its callees), after a last decoding bound up to the next known
    function start won back five (GUIMaker::DrawBox, whose `je` reaches its epilogue at the end of Ghidra's
    extent); aud4b's simulated fix cost nothing but was not sound. Found, not fixed: a callee writing a
    callee-saved register (G_callee_sets_ebp, XFAIL: the stated assumption "callee-saved registers survive a
    call"; __SEH_prolog sets ebp). **Count** (progress.py, one build; the base 6538, identical to fx2's):
    after 1 6531; after 2 (off) and 3 (off), measured with 4 off (`--no-pop-shown`), the lists identical to
    1's; after 4 6528, the relocsafe and fragment lists identical. **Checks:** dfequiv_audit_test.py 89/92
    (the expected failures F_callee_reads_entry_cf and S_nested_callee_loops, each passing with its switch on,
    and G_callee_sets_ebp), `--mutants` 47/47; dfequiv_nocap_test.py 92/92 (`--no-argreads` 87/92,
    `--no-implicit` 83/92, as on the base), `--mutants` 40/40. Every selftest `--help` lists, on the final
    code against the base (016c0ea0; each difference put to its item by a run with `--no-pop-shown`): all exit
    0, outputs identical but where these changes say: `--exact 200` 183 to 172 proven (two by 1, a loop after
    a guessed pop; nine by 4, pops no longer shown), `--exact-aligned` 294 to 292 (4: three lost, an unknown
    pop live around a loop; GetManifoldConvex gained, the two sides' unknown pops one symbol, where the pops
    read gave our side a cell 0x10 lower), `--selftest-aligned 3` (the base's one unexpected PROVEN, a swap in
    0x4791d0, UNPROVEN now: 4), `--selftest-calleestack` (276 callees decoded, the base 351: 4),
    `--selftest-calleejt 4` (0x4112e0 no longer proved, 0x54df30 the fourth: 4), `--selftest-fs 3` and
    `--selftest-preesc 3` (other hosts picked: 4), `--selftest-dforder` (0x564c50 skipped, not PROVEN now: 1);
    `--selftest-lincross` identical (its "FAILED: 3" is the base's). `tools/gate.py --same-exe --syntax64`:
    GATE PASS (exact 6298, .text and .data the same, the 64-bit count 39 as the baseline); tools/linkcheck.py
    and `tools/scan64.py --check` pass.
  **Round 12** (unit wb1, 2026-12-29, on worker/nc2: the maintainer decided to win back, soundly and with no new
  assumption, the two functions IMPLICIT stopped counting, which unit aud4a had checked by hand to be the same code;
  each rule is its own commit with a switch, tests that fail without it, and its argument in full in dfequiv.py's
  docstring, under the name given):
  - **`LevelManager::FindFinalBossPositions` (0x4778c0): won back.** aud4a's first way, an IMPLICIT that taints
    only where a branch's outcomes merge, is not enough: with the outer region dropped the function stays
    UNPROVEN, because the second loop's exit (0x477a5c) tests a counter reloaded from the frame after the escape
    (a loop whose exit is frame-derived). So the escape had to go. Three callees given &local "kept" it: 0x4a24a0
    reloads its third argument after a call and stores through it in later blocks, 0x570740 loads through its
    second argument in its fourth block, 0x4a2070 tests its first against 0 and loads through it after the
    branch. Two analyses, both needed (with either off the function is UNPROVEN):
    - **ARGVALS** ("Argument values in a callee"; `--no-argvals`): a callee's argument values are followed across
      its blocks (a MUST fact per register) and through reloads of its own argument cells while no store may have
      written them. Every store into an argument's object (any value) goes into the summary, and the caller checks
      where it lands: above its esp, not over an argument cell the callee reloaded after such a store, through a
      pointer it knows (else "may keep"). A nested callee's writes of its own argument area come from its code (a
      new summary part), so the rule does not use the assumption that calls leave the incoming-argument cells alone.
      ARGREADS's reads may be in any block, with no frame-derived write into an argument's object on any path
      before them.
    - **NONNULL** ("Null tests of an argument"; `--no-nonnull`): `je`/`jne` on `test p, p` or `cmp p, 0`, p an
      argument's entry value, is no branch on a frame-derived value when the caller gives a plain frame address
      (the object model: a frame address is never 0, aud4a's H0_const_ptr); the caller checks it, a nested callee
      passes it up.
  - **A hole found and fixed (nc2's aligned rule).** `nc_write_target_ok` took a callee's write into any cell of
    an aligned frame's entry region while esp is in the aligned one, also below the esp the `and` started from,
    where the entry region and the aligned region overlap at an offset the alignment decides: an aligned frame
    that hands a callee `ebp - 0x24` and reads its local `[esp+8]` back took the callee's store of &L there as
    unseen (D_aligned_below_entry, PROVEN on worker/nc2, the two sides differing at one entry esp of four). Now
    such a target must lie at or above that esp, as the frame's own accesses must. Unit aud4a's re-check found the
    same hole on its own (A_write_below_esp_aligned and A_write_below_esp_aligned_callee, a target below the
    callee's esp), which this bound closes too, and unit nc2's second round (AW) fixed it with a bound that implies
    this one (also at or above esp): after the merge of worker/nc2 (faea3084) nc2's is the code, and
    D_aligned_below_entry is one more case for it.
  - **`PCStencilBuild` (0x557dd0): not won back in this unit.** Its chain of callees needs more than the frame
    shape: (1) the _ftol-like 0x5b4d0c / 0x5b8a40, `push ebp; mov ebp, esp; sub esp, 0x20; and esp, -16; ...;
    leave` (drafted, not committed: the shape is the MSVC one with the `sub` moved before the `and`, exactly, when
    the amount is a multiple of the alignment, plus `leave`); (2) 0x556230 / 0x585160 push the arguments of
    0x5715b0 / 0x5a18a0 before a branch, so their values are not known at the call (outgoing argument cells
    followed across blocks); (3) then 0x556230 / 0x585160 branch on a frame-derived value; (4) 0x557310 "falls off
    the end" in the decoder; (5) 0x557900 / 0x586830 align a local buffer by hand (`lea ebx, [esp+0x23]; and ebx,
    -16`) and store through it: a frame address at an offset known to within 16 bytes. None of them needs an
    assumption so far; each is a rule of its own with its tests.
  - **Count** (`progress.py --no-write --list`, on one build): the base, worker/nc2, 6538 of 6808 (the list
    identical to nc2's final one); ARGVALS and NONNULL: 6539, `FindFinalBossPositions` gained and nothing
    else moved (the relocsafe and fragment lists otherwise identical); the aligned-frame fix: 6539, the three
    lists identical. Against main (6539): `PCStencilBuild` lost (IMPLICIT), `BoxGeom::SqrDistance` gained
    (round 11's ARGREADS). After the merge of worker/nc2 at bdc1d4a7 (fx2's fixes): that base 6538, its lists
    identical to the old base's; the merge 6539, its three lists identical to those before the merge (the same
    one function gained). After the merge of worker/nc2 at faea3084 (nc2's second round, AW and AS2): that base
    6538, its three lists identical to bdc1d4a7's; the merge 6539, `FindFinalBossPositions` gained and the three
    lists otherwise identical.
  - **Checks:** on the base worker/nc2 at 09c0a4d0: dfequiv_nocap_test.py 106/106 (24 new cases: 5 controls that
    prove with the rule only, 19 counterexamples, each refused and PROVEN with its check taken out);
    `--no-argreads` 101/106 and `--no-implicit` 97/106 (the expected failures as before); `--no-argvals` 102/106
    and `--no-nonnull` 104/106 (the rules' own controls expected to fail); `--mutants` 50/50 (21 new: every check
    of ARGVALS and NONNULL, the meet's least `deep`, which no case pinned while a write was recognised in the entry
    block only, and the aligned bound; nc2's PA and dfs1's entry-loop mutants now run with ARGVALS off, which
    replaces the rules they pin in nc_argptr). The selftests `--help` lists (the eighteen runs, as units dfs1 and
    nc2 ran them) against that base: all exit 0, the outputs identical but for `--selftest-dforder`'s node and
    probe counters (the same 90 mutants, none PROVEN); `--selftest-lincross`'s "FAILED: 3" is the base's. After the
    merge of faea3084: the harness 134/135 (the one expected failure N_given_nothing_esp_ret, aud4a's open
    assumption), `--no-argreads` 129/135, `--no-implicit` 125/135, `--no-argvals` 130/135, `--no-nonnull` 132/135,
    `--mutants` 69/69 (worker/nc2 at faea3084 alone: 110/111); the selftests against worker/nc2 at faea3084: all
    exit 0, the eighteen outputs identical. `tools/gate.py --same-exe --syntax64`: GATE PASS before and after the
    merges (exact 6298, .text and .data the same, the 64-bit count 39); tools/linkcheck.py and `tools/scan64.py
    --check` pass.
  - **Integration (unit int1, 2026-12-29: worker/fx3 with worker/nc2, worker/wb1 and unit aud5b's tests merged, the
    maintainer's decisions on the stack and flags model applied, the holes the audits found with the switches on
    closed).** The merges took both sides' rules whole (fx3's S, pop_shown, GUESS_RETURNS and the flags model; nc2's
    AW, AS2 and OWN_ESP; wb1's ARGVALS and NONNULL; aud5b's cases); their conflicts were in the option lists, the
    docstring, the expected-failure sets and these notes only. By the maintainer's decisions: pop_shown stays on;
    GUESS_RETURNS (on as decided; asked again at its cost on this base, seven), FLAGS_CALL and FLAGS_RET (every
    flag but AF, with the stated assumption that no callee reads an AF it is given, and the scan of both images
    behind it: dfequiv.py's "AF across a call") and OWN_ESP on by default, each with a `--no-` switch for
    comparisons. GUI_DrawMaskBounce is kept: the original's GUIMaker::DrawBox shows its kept flags from its own
    code once decoded up to the next known function start, as pop_shown decodes. Unit aud5b's three holes, each
    PROVEN or shown to return with the switches on, are closed: may_end's rest of a block in its own order (a
    view's chain), a division's flags as a node of what made them (a callee's analysis observes the dividend), and
    ins_may_end as an allow-list (SSE2's double forms, `aam 0`, privileged instructions). Unit fx3's
    G_callee_sets_ebp ("Callee-saved registers and ecx after a call"): CALLEE_SAVED takes the four callee-saved
    registers as surviving a direct call only where tools/relocsafe.py's frame walk shows it, a register a callee
    may change being a call result with the caller's values it may come from; it costs 16 counted functions, all to
    the walk's precision (_ftol2's aligned frame in fourteen of the chains), so it is off. Its ecx part (a callee
    that leaves ecx as it got it: PROVEN with ecx 1 and 2, as a callee's ret observed no ecx) is CALL_ECX, on, at
    no cost.
  - **Count** (`progress.py --no-write --list`, on one build): worker/fx3 6528; the merges 6529
    (`FindFinalBossPositions` gained, wb1's; the relocsafe and fragment lists otherwise identical). With the
    decisions applied: 6517, twelve lost: `charbaseEvalInst` and `GenDebIndexBounceXZ` (GUESS_RETURNS, as
    measured before pop_shown); `MainRender3d`, `PlayMusic`, `RadarMap::BGLoadMapSegment` (GUESS_RETURNS after a
    pop pop_shown does not show); `RefreshUI`, `rtlDynamicAlloc`, `GUI_DrawGoldModeBar` (OWN_ESP, as measured);
    `CutSceneManager::LoadCharacters` and `FileLoadSingleEffectType` (OWN_ESP, as measured, and GUESS_RETURNS:
    either alone loses them); `WavReader::SeekTime` (FLAGS_RET, as measured); `Action_MoveToLocator` (FLAGS_CALL: a
    division's undefined flags given to sprintf, which is not decoded; unit fx3 saw AF there first). The relocsafe
    list differs only in SeekTime (counted through dfequiv before), the fragments are identical. CALLEE_SAVED on:
    6501 (16 lost, listed in dfequiv.py); CALL_ECX: 6517, the three lists identical. The three fixes of unit
    aud5b's holes: 6517, the three lists identical. GUESS_RETURNS is on, the maintainer's decision, while they are
    asked again at its cost here (seven).
  - **Checks:** dfequiv_nocap_test.py 145/147 (expected to fail: N_read_as_argument, on relocsafe's assumption, and
    N_callee_leaves_ebp, closed only with CALLEE_SAVED), `--no-argreads` 140/147, `--no-implicit` 136/147,
    `--no-argvals` 141/147, `--no-nonnull` 143/147, `--no-own-esp` 137/147, `--callee-saved` 146/147, `--mutants`
    74/74; dfequiv_audit_test.py 122/128 (expected to fail: G_callee_sets_ebp and the five CS cases CALLEE_SAVED
    closes), `--callee-saved` 128/128, `--no-flags-call --no-guess-returns` 120/128, `--no-call-ecx` 121/128,
    `--mutants` 67/67. The selftests `--help` lists against the merges' base (1b51dfa0): all exit 0, none with an
    unexpected result the base lacks (`--selftest-lincross`'s "FAILED: 3" and `--selftest-preesc 3`'s one are the
    base's); ten outputs identical; eight differ (`--selftest 4`, `-calleejt 4`, `-calleestack`, `-cookie 3`,
    `-dforder`, `-preesc 3`, `--exact 200`, `--exact-aligned`), each identical to the base's when run from the
    final code with the four switches the decisions turned on off (GUESS_RETURNS, FLAGS_CALL and FLAGS_RET,
    OWN_ESP, CALL_ECX): their samples prove fewer pairs with them on. The exact positive controls: `--exact 200`
    172 to 127 proven (GUESS_RETURNS alone 142, a loop after a call whose pop is guessed; the flags alone 157,
    undefined flags at a ret, which unit fx2's rule takes as no function of the operands, after an `imul` say),
    `--exact-aligned` 292 to 285; reccmp counts those functions exact, so the count does not move.
    `tools/gate.py --same-exe --syntax64`: GATE PASS (exact 6298, .text and .data the same, the 64-bit count 39);
    tools/linkcheck.py and `tools/scan64.py --check` pass.
  - **Unit fx4 (2026-12-29: unit aud5a's and aud5b's audits closed, on worker/int1 with worker/aud5a's cases
    merged).** Unit aud5a audited unit wb1's ARGVALS and NONNULL, unit nc2's AW, AS2 and OWN_ESP, and NOCAP's older
    parts, on worker/wb1 with worker/nc2 merged: unsound, nine counterexamples PROVEN whose two sides differ
    concretely, one of them with `--no-argvals` only (tools/dfequiv_nocap_test.py, AUD5A_OPEN, AUD5A_ARGVALS,
    AUD5A_NO_ARGVALS), and four checks no case pinned (now cases). Unit aud5b, auditing unit fx3's flags model, raised one more point: FLAGS_CALL takes a callee's flags
    as its result, though a callee that tools/relocsafe.py alone counts was never compared for its flags at a ret.
    Each fix is its own commit, each case failing without it (and passing with it):
    F1 (ARGVALS; V_call_above_entry, V_nested_local_above_entry): a call a callee makes with esp above its entry
    esp pushes its return address onto the callee's argument cells and puts the nested callee's frame there, in
    no summary part; refused (Exec.nc_call), and ARGVALS's "Why it is sound" names it. F2 (NOCAP;
    C_own_ret_overwrite, C_nested_ret_overwrite, and C_indexed_ret_overwrite, an indexed store): a callee's store
    that may write its return address cell, and a nested callee's store over it through an argument's pointer,
    are refused (Exec.nc_ret_hit); the stores through an argument's pointer (cw) are recorded and checked with
    --no-argvals too (C_ret_redirect_store). F3 (NOCAP; C_ret_redirect_rep): a rep string through an argument's
    pointer records its cw entry (of unknown length, or through another frame-derived pointer: refused), and one
    that may run over the return address cell is refused. NOCAP's docstring no longer says that every store
    through an argument's pointer is checked by the caller, nor that a ret at the entry esp is a return: that
    needs the return address cell unwritten, checked now for the callees NOCAP analyses, OWN_ESP's for the ones
    given nothing, and tools/relocsafe.py's assumption for the rest. F4 (OWN_ESP; N_ret_gadget, and
    N_aligned_ret_write, a write after `and esp`): own_esp_check refuses a write of the return address cell and a
    push or a call with esp above the entry esp; a write at an offset not known from the entry esp passes only
    where a lower bound on the depth (oe_min_depth: `and esp` lowers esp) shows it below the cell, which keeps the
    CRT's `fst [esp+0x18]` after `and esp` that cost aud5a's stricter version five (switch OE_RET). F5 (OWN_ESP;
    N_own_local_plus_const, N_own_arg_plus_const, and N_spill_plus_const, N_nested_given_plus_const,
    N_branch_rebuild_own, N_nested_own_plus_const, N_nested_store_arg, N_stale_below_esp): the lea check bounded
    where an address starts, not where it goes; a value flow (_oe_flow, oe_summary) follows every address a callee
    makes from its esp, and every one its callers hand down (in registers, argument cells and the dead cells below
    esp), through registers and frame cells to where it leaves the function: returned, stored outside the frame,
    given to a callee (checked with it given), written through, branched on (switch OE_FLOW). Its first
    measurement lost two functions to a bug (the dead cells' entry unpacked wrongly: an internal error), fixed with
    a case that reaches it.
    Aud5b's point, two ways, as ordered, the free one taken: tools/relocsafe.py now takes a ret as reading the
    flags (FLAGS_AT_RET; relocsafe_test.py's FL_ret_writers_swapped), so the flags at every ret of a function it
    counts are the same computation on both sides; and dfequiv's FLAGS_LEFT (F_left_flags_read,
    F_left_flags_branch, F_left_flags_block in tools/dfequiv_audit_test.py, which gained per-side callee code)
    refuses a read of the flags a callee left unless reccmp finds the callee exact or dfequiv proves it on its own
    (check(): FLAGS_PROVEN), a ret handing them on. Also: the caches _POPSHOWN, _RETURNS, _FLMASK and _FLKEPT
    (unit int1's find), and _STACKPOP, _RETDEPS, _FLREAD, _ANALYSED and _NOCAP at some sites, were not cleared where
    a new image is built; clear_image_caches clears them all.
    Measured (progress.py --no-write --list; build/scratch's p_*.txt): the merge 6517, int1's three lists; F1, F2
    and F3 6517, identical; F4 6518, gaining GUI_DrawGoldModeBar 0x458490 (one of the six OWN_ESP cost): F4 refuses
    our GUIMaker::DrawBox 0x53bd90 (`mov [esp+eax+0x18], ecx`, an indexed write no bound places), so its call is an
    escape, as the original's DrawBox, not decoded, already was, and both sides then take the pre-escape rule,
    which proves it; F5 with its follow-ups 6518, identical to F4 (its first measurement 6516: the bug above lost
    ToyResidentManager::RenderCharInst and RowMoveWander); relocsafe's rule 6518, identical; FLAGS_LEFT 6515 when
    it took exact callees only (ConvexMesh::Render and ConvexMesh's two constructors, whose callee
    ConvexMesh::Initialise relocsafe counts), 6517 with the callees proved on their own (ConvexMesh::Render: the
    flags a call through a pointer leaves, given to the next one, are never shown), so it is off. The final
    commit: 6518, the merge's lists and GUI_DrawGoldModeBar, the relocsafe and fragment lists identical.
    The maintainer's decisions of the day, written into dfequiv.py and [decisions.md](decisions.md): GUESS_RETURNS
    stays on at seven; the AF assumption restated (no code reads AF across a call, either way); GUESS_RETURNS'
    reliance on memory accesses not faulting between a guessed pop and its ret written under the no-fault
    assumption; CALLEE_SAVED off until relocsafe's frame walk is sharpened.
  - **Checks (unit fx4):** dfequiv_nocap_test.py 180/181 (expected to fail: N_read_as_argument, relocsafe's
    assumption), `--no-implicit` 171/181, `--no-argreads` 175/181, `--no-argvals` 175/181, `--no-nonnull` 178/181,
    `--no-own-esp` 158/181, `--no-oe-ret` 178/181, `--no-oe-flow` 171/181, `--callee-saved` 179/181, `--mutants`
    85/85; dfequiv_audit_test.py 127/133 (G_callee_sets_ebp and the five CS cases), `--callee-saved` 133/133,
    `--no-call-ecx` 126/133, `--no-flags-call --no-guess-returns` 125/133, `--mutants` 69/69; relocsafe_test.py
    161/161. The selftests `--help` lists, against the merge (24c48961): fifteen outputs identical, each exiting 0;
    `--selftest-lincross` ran past the lanes' limit (3000 s; the base's took 1784 s): clear_image_caches clears nine
    more caches at every new image, the main images' entries with them, so the selftests that build many images
    recompute every callee's analyses (`--selftest-aligned 3` 569 to 1012 s); run again with a longer limit its
    output is identical to the base's (FAILED: 3, the base's), in about 50 minutes, and about 30 with the old lists
    (keeping the long-lived images' entries would win the time back); two different: `--selftest-dforder` (its
    node and probe-step counts, 13269 to 13303 and 1718 to 1760, the value flow's extra analyses; the same
    verdicts) and `--selftest-preesc 3` (one (d) pair incomplete, not unsound: host 0x553620, "call result before
    the escape" with the rule on, refused by OE_FLOW and PROVEN without it).
    `tools/gate.py --same-exe --syntax64`: GATE PASS (exact 6298, .text and .data the same,
    the 64-bit count 39; .rdata differs only in the debug record's PDB path, the baseline having been built in
    the workspace's seed directory); tools/linkcheck.py and `tools/scan64.py --check` pass.
  - **Callee-saved registers: the walk made more precise (unit cs1, 2026-12-29, on worker/int1; the maintainer's
    decision: sharpen tools/relocsafe.py's frame walk where it stops CALLEE_SAVED, re-measure, and turn
    CALLEE_SAVED on if it then costs nothing).** For each of the 16, the callee that stopped the check was found
    (one whose FrameInfo.preserved lacks a register its caller keeps a value in, followed down to the walk that does
    not show it), and the walk sharpened, soundly and with no new assumption, each rule its own commit with
    relocsafe_test.py cases that fail without it (relocsafe.py's "Round 9"): M, movsx is no string instruction
    (decode()'s pattern matched it, so its operand was no frame access and a store moved past a movsx of its slot
    was safe: a hole in the counting check itself, found on the way, closed at no cost); S, the walk decodes SSE
    code (six callees gave up at it; the main check keeps it a barrier, by the maintainer's decision); F, an
    aligned frame that allocates before its `and esp` (_ftol2: `push ebp; mov ebp, esp; sub esp, 0x20; and esp,
    -16`), an access at or above the aligned origin placed in the entry frame, and an `and esp` with any
    power-of-two mask (`and esp, -8`); R, a string instruction's access through its own register; C, a
    caller-cleans direct callee whose arguments its walk cannot bound reads only what the `add esp, n` right after
    the call removes (the written assumption's own rule, which the walk took for indirect calls only); O, an
    indexed or string access, or an indexed lea, below the aligned origin reaches no argument (C's object model:
    every object at or above the origin is the entry frame's). In dfequiv, POP_INFERRED ("A pop read from a
    callee"): a function whose stack check fails only by one call whose pop is guessed shows its pop through the
    depth at its rets after the call (ret0's own argument: a callee returns behind its call), for pop_shown alone.
  - **Count** (`progress.py --no-write --list`, on one build): the base (worker/int1) 6517, CALLEE_SAVED on 6501.
    M, S, F, R, C: 6520, gaining GUI_DrawGoldCanChris, FPSPlayer::ResetToCheckpoint and AIPathNodeUpdatePos through
    relocsafe (each checked by hand with llvm-objdump: the registers renamed consistently, saves and restores in
    the same order, the callees that hold them now walked: _ftol2, GUIMaker::DrawBox, FPSPlayer::ResetToMtx);
    CALLEE_SAVED on 6514, ten of the 16 won back. `and esp, -8` and O: 6520, the lists identical; on 6515
    (RigidMass::ApplyContactImpulse). POP_INFERRED: 6521, gaining PlayMusic (checked by hand: globals at
    one offset, stores to disjoint globals reordered, an old value read into cx or ax before it is
    overwritten); on 6516, PlayMusic too. So with every rule: 6521, CALLEE_SAVED on 6516 (5 lost).
  - **What CALLEE_SAVED still costs, 5, and why** (so it stays off; dfequiv.py, "Callee-saved registers"):
    ToyResidentManager::RenderCharInst (0x553070's two `call ecx` in an aligned frame: their pops are unknown, and
    the walk's backward inference cannot see past `mov esp, ebp`; one has an esp-relative load between the call and
    its `add esp`), Action_SpinAround (a recursive cycle, 0x56ce00, 0x56cdb0, 0x56cd30, which the walk takes as
    keeping nothing; a fixpoint over it would not win it: its optimistic first step, tried, still loses esi, as
    0x56ca30's indexed byte store into a local buffer bounds no argument in a plain frame, where a struct argument
    indexed with a negative constant bias has its displacement below the return address too),
    LevelManager::CollideWithContextCamera (Geom::OverlapsAABB
    0x597290 and 0x597410: a method `call [eax + 0x10]`, its pop unknown in an aligned frame), FPSPlayer::Terrain
    (0x4a63f0's `call eax; add esp, 0x1c` in an aligned frame; 0x5a1070, whose `add esp, 8` comes two instructions
    after its call) and WaterArc::Process (__SEH_prolog4 and __SEH_epilog4 under 0x4b34f0, which the walk does not
    model; 0x4e5cd0, whose `add esp, 0xc` comes one instruction after `call [ebp + 0x180]`). The candidates, each a
    new assumption or more modelling, for the maintainer: a call through a pointer followed by `add esp, n` pops
    nothing; the cleanup read past instructions that do not touch esp (a wider reading of the written rule's
    "right after"); a fixpoint over recursive cycles; a model of __SEH_prolog4 and __SEH_epilog4. None of them
    alone wins any of the five.
  - **The two CRT functions.** NuSoundSetStereoStreamVolume (0x572a30, ours 0x5a3f30; PlayMusic's callee under
    GUESS_RETURNS) was not decoded: its call to SoundQueue::SetVolume (0x573f00, ours 0x5a3660) made its depths
    differ at a join, as that callee's pop was not shown: its COM call `push edx; push eax; call [ecx + 0x3c]`
    (stdcall, 8 bytes) was guessed 0, so esp at its `ret 4` was 8 below its entry esp. POP_INFERRED shows 4, and
    0x572a30 decodes (pop 0), and with it PlayMusic. sprintf (0x5b4c0e, ours 0x5b8491) is not decodable soundly: its
    `leave` follows the call to _output (0x5b85fe, ours 0x5bbc7d), whose pop is not shown. _output's table jump is
    guarded by `push 7; sar eax, 4; pop ecx; cmp eax, ecx` (find_table wants a constant compare; a patch that
    reads the pushed constant, and the biased frame `lea ebp, [esp - 0x1e0]` .. `add ebp, 0x1e0; leave`, got it
    past both), but three calls through the C runtime's float-formatting pointers in .data (`call [0x6390f0]`,
    set at run time) have pops its own `leave` hides from the check at the ret (jt_stack_check's hidden rule), and
    its helpers fail too (0x5c0b50 through __SEH_prolog4, 0x5b6964). So Action_MoveToLocator (FLAGS_CALL) and
    RadarMap::BGLoadMapSegment (GUESS_RETURNS) stay lost; decoding sprintf would need the first candidate above.
  - **Checks:** relocsafe_test.py 176/176 (one case showing an assumption, as before; 17 new: each positive
    case fails on the commit before its rule, each mutant rejected); dfequiv_audit_test.py 127/133 (the six
    expected failures as before; P_inferred_* new), `--callee-saved` 133/133, `--no-flags-call --no-guess-returns`
    125/133, `--no-call-ecx` 126/133, `--mutants` 68/68 (POP_INFERRED's stack check new); dfequiv_nocap_test.py
    145/147, `--no-argreads` 140/147, `--no-implicit` 136/147, `--no-argvals` 141/147, `--no-nonnull` 143/147,
    `--no-own-esp` 137/147, `--callee-saved` 146/147, `--mutants` 74/74, all as on the base. The selftests
    `--help` lists against the base's tools: all exit 0, none with an unexpected result the base lacks
    (`--selftest-lincross`'s "FAILED: 3" and `--selftest-preesc 3`'s one are the base's); thirteen outputs
    identical; five differ, each by callees POP_INFERRED now decodes: `--exact 200` 127 to 128 proven
    (Creature::CreatePhysicsShadow, its callee 0x599740's pop now shown), `--exact-aligned` 285 of 315 both (one
    reason changed), `--selftest-calleestack` (the original's aligned functions as callees: 270 to 273 decoded),
    `--selftest-cookie 3` (one sampled function's entry block now shown to hold no pointer to the arguments, so
    its moved read is PROVEN, as the rule allows) and `--selftest-dforder` (the probe's node count).
    `tools/gate.py --same-exe --syntax64`: GATE PASS (exact 6298, .text and .data the same, the 64-bit count 39);
    tools/linkcheck.py and `tools/scan64.py --check` pass.
  - **Unit mg1 (2026-12-30): fx4 and cs1 merged, CALLEE_SAVED on, the cache fix made cheaper.** The merge keeps both
    sides' code and cases: relocsafe.py has fx4's FLAGS_AT_RET beside cs1's round 9, dfequiv.py both sides' switches
    (OE_RET, OE_FLOW, FLAGS_LEFT; POP_INFERRED), the harnesses both sides' cases. Measured with `progress.py
    --no-write --list` (counts, relocsafe list and fragments, one build): the merge counts 6522, fx4's 6518 with
    cs1's four (GUI_DrawGoldCanChris, FPSPlayer::ResetToCheckpoint and AIPathNodeUpdatePos through relocsafe,
    PlayMusic through dfequiv), which is also cs1's 6521 with fx4's GUI_DrawGoldModeBar; the relocsafe list is
    cs1's, the fragments are unchanged.
  - **CALLEE_SAVED on** (the maintainer's decision of 2026-12-30, [decisions.md](decisions.md)): 6517, the five
    accepted (ToyResidentManager::RenderCharInst, Action_SpinAround, LevelManager::CollideWithContextCamera,
    FPSPlayer::Terrain, WaterArc::Process) and no other lost, the relocsafe and fragment lists unchanged (cs1's 6516
    with it on, and GUI_DrawGoldModeBar). `--no-callee-saved` or `DFEQUIV_NO_CALLEE_SAVED=1` turn it off for
    comparisons, both harnesses take `--no-callee-saved` (their CS cases then expected failures), and
    `--callee-saved` stays for older command lines. dfequiv.py's "Assumptions kept" now takes the callee-saved
    registers as surviving a call only where the check cannot read the callee: a call through a pointer (an import's
    among them; relocsafe's convention). A direct callee keeps one only where its code shows it. The positive
    controls show the precision it costs on functions reccmp already counts as exact: `--exact 200` 128 to 123
    proven (AmbSfxMgr::Process, SceneManager::SphereCast, SceneManager::RayCast, Creature::UpdateConstraction,
    Creature::FootstepPoiCB), `--exact-aligned` 285 to 206 of 315. Most of the latter fail with "ebp is the frame
    pointer on one path only": in an aligned frame, ebp after a call to a callee whose walk does not show it
    restored is the call's result. Among those callees are charbaseRenderInst, AIParamToFloatEx (its callee 0x56ce50
    is in Action_SpinAround's recursive cycle), RandomInt (through rand and the C runtime's _getptd),
    DynoScene::RayCast, GUIMaker::FindWindow and RigidBody::SetTransform. With it on, the sampling selftests pick
    other functions (`--selftest 4`, `-aligned 3`, `-new 3`, `-fs 3`; with it off each output is fx4's, and
    `--exact-aligned`'s is cs1's). Found on the way: relocsafe's finfo, which saved_kept reads, depends on the order
    functions are walked in, through its placeholder for a function in a recursive cycle. Walking every function in
    ascending against descending order gives a different set for five functions of the original
    (ShaderCompilerParser::LoadSourceLines, ::Parse and ::ProcessDirective, the `basic_string(char const *)`
    constructor, atol) and two of ours (0x591690, 0x5ccdd7). So with CALLEE_SAVED on, a verdict on their callers may
    depend on what the process checked before ("Verdicts independent of the check order"). Their callers (two
    levels, fourteen functions) get the same verdicts after either order, all unproven, two with another reason. The
    fixpoint over recursive cycles, one of the follow-ups the decision names, removes it.
  - **The cache fix made cheaper.** fx4's clear_image_caches emptied every cache keyed by id(image) at each new
    image, the two exes' entries too, so the selftests that build many images recomputed every callee's analyses at
    each one. `pin_image` now holds Ctx's two images for the rest of the process: no other object can take their
    ids, and their bytes never change. clear_image_caches keeps their entries while the switches and the node table
    in force are those of the previous clear, and no `check()` ran under others since (`_mode_sig`). The selftests
    compare rules on and off, and `--selftest-dforder` proves on a second node table; its first run showed the need,
    as its node count moved; `jt_clear` resets the record too. Every other entry goes, as before, now in every id
    order's caches, and so do relocsafe's finfo entries but the pinned images': they held every image walked, each
    mutant's too, for the rest of the process. progress.py makes no new image, so its counts cannot move: 6517, the
    three lists unchanged. The selftests `--help` lists, against the same code with the full clear: seventeen
    outputs identical; `--selftest-lincross` with the full clear did not finish (the machine's out-of-memory guard
    stopped it after 3623 s), with pinning it took 2354 s, its output fx4's but for one baseline (below). Times,
    with CALLEE_SAVED off so that the outputs are fx4's: `--selftest-aligned 3` took 708 s against 1212 s with the
    full clear, the two run side by side on a loaded machine (fx4 measured 569 s before its fix and 1012 s after
    it). With it on, saved_kept walks the callees of each mutant's image afresh, which pinning cannot save (24.8 of
    61.6 s over 50 mutants of `--selftest-lincross`'s kind). Found on the way too: the two harnesses cleared four or
    six of the caches before each case, not all, so a case's image, which may take a dead case's id, could meet that
    case's entries for the same callee address. They call clear_image_caches now, with every verdict unchanged.
  - **Checks (unit mg1):** relocsafe_test.py 178/178 (one case showing an assumption, as before);
    dfequiv_audit_test.py 138/138, `--no-callee-saved` 132/138 (the six expected failures), `--no-call-ecx` 137/138,
    `--no-flags-call --no-guess-returns` 136/138, `--mutants` 70/70; dfequiv_nocap_test.py 179/181 (two expected
    failures), `--no-implicit` 170, `--no-argreads` 174, `--no-argvals` 174, `--no-nonnull` 177, `--no-own-esp` 158,
    `--no-oe-ret` 178, `--no-oe-flow` 171, `--no-callee-saved` 180, `--mutants` 85/85. The selftests against fx4's
    outputs: eight identical (`-nocap 0`, `-nocap 6`, `-calleejt 4`, `-splice 3`, `-commuted`, `-bisim 3`, `-preesc
    3`, `-sse 3`); `-calleestack`, `-cookie 3` and `--exact 200`'s CreatePhysicsShadow are cs1's (POP_INFERRED);
    `-dforder` has the same verdicts and other node counts; `-lincross` loses one baseline to CALLEE_SAVED:
    LevelManager::RenderShootable (0x4788b0, exact) proves with it off, not on, as the original's callee
    NuGCutRigidCalcMtx (0x55f020) is not shown keeping esi (its callee NuAnimCurve2CalcValEx shows nothing kept) and
    ours is. So it says "FAILED: 4" (fx4's three synthetic cases and this one) and runs 2417 mutants, not 2478, none
    PROVEN. The rest as above. `tools/gate.py --same-exe --syntax64`: GATE PASS (exact 6298, .text and .data the
    same, the 64-bit count 39); tools/linkcheck.py and `tools/scan64.py --check` pass.
  - **Unit fx5 (2026-12-30): unit aud6a's audit closed, its premise checked.** Unit aud6a audited unit fx4's F1-F5
    (worker/aud6a, e3fd5712): unsound, twelve counterexamples PROVEN whose two sides differ concretely (AUD6A_OPEN in
    tools/dfequiv_nocap_test.py), and the premise fx4 states, the function proved using the address of its callee's dead
    frame (AUD6A_ASSUMED). The maintainer decided to keep iterating on these rules until an audit comes back clean
    ([decisions.md](decisions.md)). Each fix closes its hole's family: the neighbours found are cases too, each PROVEN
    on worker/aud6a (FX5_FIXED), each with a control. Group 1 (F2 and F4, "its ret is a return"): OE_CHAIN
    (C/N_nested_arg_area_ret; neighbours two levels down, through a tail jump, a NOCAP callee given nothing, after an
    aligned base): the return address cells of a callee and of its callers go down to every nested callee and
    tail-called target whatever it is given, and a write through esp or the frame's ebp onto one is refused; OE_GUESS
    (N/C_guessed_pop_ret): a callee whose ret is checked as a return may make no call whose pop its callee's code does
    not show; one table of the writers' extents (N_fnsave_ret, N_maskmov_ret; N_fxsave_ret): fnsave 108 bytes, fxsave
    512, xsave not known, maskmovq's and maskmovdqu's implicit [edi] (capstone's other write sizes were probed and are
    right); only fs: and gs: are the TIB's (N_ss_prefix_ret, N_ss_esp_store: an ss: operand was skipped as one); enter's
    esp write, which capstone does not list, unmodelled (N_enter_ret). relocsafe's decode() was checked for the same
    instructions: barriers, or its own implicit-operand handling. Group 2 (_oe_flow, F5, no switch): every register
    written in any way loses its known constant (N_known_count_subreg); pop and leave read as a load does (N_pop_stale);
    the fs:/gs: cells are followed, given to callees and checked at the ret (N_seh_reload; N_seh_nested); implicit
    operands (oe_regs, OE_IMPLICIT) and every flag an instruction may write (oe_flags_may) (N_mul_flags; N_div_edx,
    N_sahf_flags, N_cmpxchg_flags, N_scasd_flags, N_shcl_flags, N_xlat_frame); a write of a part keeps the rest
    (N_lahf_partial, N_cwd_partial, N_mul8_edx, N_lods_partial); the count left and the pointers after a rep compare
    (N_scan_count); the difference rule only of two registers holding an address on every path (N_may_address_diff,
    whose control aud6a had made the same shape); every register back from a callee (N_callee_ebx: a nested callee's
    ebx). Group 3: a bit string, bt/bts/btr/btc with a register offset, is at an offset not known (N_bts_ret, F4); the
    direction flag is followed, and a string instruction on an address, a call, a ret or a tail jump while it is not
    known clear is refused (N_std_ret, N_std_call: a callee's stosd steps down onto its return address); while the
    fs:/gs: cells hold an address, a load there of a cell not stored is refused (N_teb_alias: fs:[0x18], the TIB's own
    linear address, reaches the SEH record by a flat load). The NOCAP versions of the group 2 neighbours were refused
    already (Exec follows the instructions as nodes). The premise: DEAD_FRAME (oe_dead_left, own_esp_dead) follows an
    address of its own frame or arguments that a callee given nothing returns or leaves in its argument cells into the
    function proved (not clean in nc_call, an escape point for Func.find_escape): N_dead_frame_plus_const,
    N_dead_frame_arg_plus_const and nc2's N_read_as_argument refused, nine controls unproven (DEAD_FRAME_COST: the
    function proved stores such an address in a global; as incompleteness only). Measured free, so on
    (`--no-dead-frame`, `DFEQUIV_NO_DEAD_FRAME=1`). Measured with `progress.py --no-write --list`: the base 6518 (fx4's
    lists); group 1 (7d9d4306) and group 2 (53f5c0fb) 6518, the lists, .relocsafe and .fragments identical; worker/mg1
    merged (9be8d9df) 6517, mg1's lists exactly (the difference from group 2 is mg1's: CALLEE_SAVED's five lost, cs1's
    four gained); DEAD_FRAME on, on that build, 6517, identical; group 3 with DEAD_FRAME on (2f1d4025), and the cycle
    rule's fix (8af5329b, below), 6517, identical: no fix and no switch of this unit costs or gains a counted function.
    Not closed, as before: the existing ARGREADS premise (a callee reads its caller's frame only in its arguments), and
    DF clear at the entry and after a call to code the check cannot read (the ABI). No concrete case for cmp's
    difference rule (one compare gives one bit; sub's is the rule).
  - **Checks (unit fx5):** dfequiv_nocap_test.py 262/272 (ten expected failures, all controls: DEAD_FRAME_COST's nine
    and CALLEE_SAVED's N0_aligned_write_control; no counterexample is expected to fail any more), `--no-implicit` 253,
    `--no-argreads` 257, `--no-argvals` 257, `--no-nonnull` 260, `--no-own-esp` 208, `--no-oe-ret` 256, `--no-oe-flow`
    233, `--no-oe-guess` 260, `--no-oe-chain` 254, `--no-callee-saved` 263, `--no-dead-frame` 268, `--mutants` 101/101
    (each run exits 0; `--no-oe-ret`'s N_aligned_ret_write and `--no-own-esp`'s N0_aligned_write_control show XPASS, as
    on worker/mg1: CALLEE_SAVED's bookkeeping); dfequiv_audit_test.py 138/138, `--mutants` 70/70; relocsafe_test.py
    178/178 (one case showing an assumption). The selftests against mg1's outputs (worker/mg1 is this branch's base for
    them): fifteen identical; `-nocap 0` and `-nocap 6` said "1 unexpected" at first, the guard K24 (a recursion)
    answered by the depth cap rather than the cycle rule, as OE_CHAIN's return address cells grow with each level of a
    recursion and nocap_callee's memo key never repeated: a summary being computed is now found without them
    (_NC_ACTIVE), and both are identical again (8af5329b, 6517, the lists identical); `-lincross` identical too
    ("FAILED: 4", fx4's three synthetic cases and mg1's RenderShootable; 2417 mutants, none PROVEN). `tools/gate.py
    --same-exe --syntax64`: GATE PASS (exact 6298, .text and .data the same, the 64-bit count 39); tools/linkcheck.py
    and `tools/scan64.py --check` pass.
  - **Unit rs1 (2026-12-30): unit aud6b's audit of round 9, its holes closed** (the maintainer's decision of
    2026-12-30, 156, [decisions.md](decisions.md)). Unit aud6b audited cs1's round 9 of `tools/relocsafe.py`,
    POP_INFERRED, int1's CALLEE_SAVED (as on) and fx4's FLAGS_AT_RET, adding tests only (its expected failures
    marked the holes). Each fix is its own commit, its cases fail without it, and its argument is in relocsafe.py's
    "Round 10" under the name given. Measured with `progress.py --no-write --list` against the merge of aud6b's tests
    (6517, mg1's three lists):
    - **H1: a frame address the walk stops following escapes.** frame_walk followed a plain copy of a frame address
      (`mov eax, esp`) but escaped nothing where it lost one, so a store through it afterwards was seen nowhere
      (AUD6_merge_lost_frame_ptr at a join, through CALLEE_SAVED dfequiv's CS_aud6_merge_lost_ptr). Closing it found
      five more places: a call that may leave the address in a register, a part of it written, a value computed
      from it by an instruction whose text does not name it, `loop`, and esp copied where the walk had lost it
      (CS_rs1_*). Each now escapes the address. Cost: none (6517, the three lists unchanged). A store through the lost
      address into a saved register's slot rests on C's object model for frames, as the saved-slot exemption already
      did (AUD6_merge_lost_frame_ptr_saved and CS_aud6_merge_lost_ptr, reported as ASSUMES).
    - **EB: an escaped frame address reaches the whole frame** (found while closing H1). An escape let a pointer
      reach only the slots at or above the address, which holds for a pointer to an object's first byte. A pointer
      into the middle of an object may be indexed back, which is legal C (RS1_escape_below: `int a[2]` allocated by
      `push eax; push ecx`, a store through &a[1] at [-1] into the slot `pop ecx` reads back, taken to keep ecx).
      Every escape now reaches the whole frame but the saved callee-saved registers' slots. The arguments are
      reached, as before, only through an argument's address. Cost: none (6516 with every commit, the three lists
      unchanged; `progress.py` took 557 s against the base's 638 s). `RELOCSAFE_ESCAPE_ABOVE=1` gives the rule
      before.
    - **H2: the direction flag at a call.** A `cld` could move past a call, or a `std` before one
      (AUD6_cld_past_call, AUD6_std_before_call). The written assumption that no callee reads the flags at its entry
      is false for DF, so DF is now a resource of its own, read by every call and by the string instructions. Cost:
      none (6517, the three lists unchanged).
    - **FR: a swapped compare's flags at a ret** (found on the way). flags_dead_after_jcc, which lets a verified
      `cmp a, b; jl` for `cmp b, a; jg` stand, took a ret for a rewrite of the flags. So FLAGS_AT_RET did not hold
      there (RS1_swapped_cmp_to_ret). With FLAGS_AT_RET a ret now reads them there too. Cost: one,
      MenuUpdateCardWarning (0x524ea0: `cmp ecx, [eax + 0x3c]; je` against `cmp [eax + 0x3c], ecx`, the
      fall-through a ret; dfequiv does not prove it either, as the flags read at the ret differ), so 6516. That is
      for the maintainer: FLAGS_AT_RET's cost was taken as none.
    - **FL: flags across a call, aligned with dfequiv** (aud6b's point 3). relocsafe took a call to write EFLAGS
      whole, and no callee to read the flags it is given, for every flag, while dfequiv's FLAGS_CALL assumes that
      for AF only. So FLAGS_AT_RET did not hold through `call G; ret` with G keeping the flags
      (AUD6_ret_flags_through_call). Now callee_flags reads both from the callee's code, with dfequiv's table. Cost:
      none on top of FR (6516, the three lists FR's: both rules only reject more, and MenuUpdateCardWarning is
      rejected with `RELOCSAFE_NO_FLAGS_CALL=1` too), so FLAGS_CALL is on.
    - **NEVER_ENDS** (dfequiv.py). `mov` and `set*` were allowed by mnemonic, so a segment load, a cr or dr move and
      setssbsy were shown to return (R_aud6_*). Now `mov` with a segment destination or a cr/dr operand is refused,
      and `set*` is allowed for the setcc suffixes only. No count effect.
    - **CY: callee facts the same in any order** (mg1's point 1). Before, walking every report function in ascending
      against descending order from empty caches (asking finfo, callee_live_in, callee_must_write and callee_flags of
      each) gave other facts for 13 of the original's functions and 14 of ours. Among them are mg1's five and two
      preserved sets. The others are callee_live_in's and callee_must_write's, through their own placeholders and
      their cut at three levels (NuConfigReadToken, NuPSFileRead, fread, `_Xran`, `_Xlen`, `__convertcp`, ...),
      which relocsafe's call_effects reads. Now scc finds each function's cycle of the call graph, and finfo and
      callee_flags walk a member with every call into its own cycle taken as unknown. finfo has no depth cut, and the
      other two are memoised by depth. After: no function differs in either exe, and no walk met a placeholder (60
      functions on a cycle in each exe; RS1_cycle_order is the case). The memo by depth made relocsafe slower
      (`relocsafe.py --all` 461 s against 299 s on a loaded machine), as the walks disassembled every instruction
      each time; they now share image_insn's decoding and cache capstone's facts (insn_fact): 223 s, the output
      identical. Cost: none (6516, the three lists FL's). `RELOCSAFE_ORDER_DEPENDENT=1` gives the rule before.
      A cut at the cycle in place of the depth cut instead (memo by function) took 317 s and lost
      BossRoomStuff::LoadTempStuff (0x431cd0: a callee's liveness through its cycle less precise), so it was not
      taken.
    - **Docs** (decision 156). The saved-slot cases and rule O rest on C's object model for frames; for O, no code
      reaches an argument from the aligned region by indexing across the unknown gap. POP_INFERRED and ret0 rest on
      the written "a function returns through its own return address, with esp at its entry value": aud6b's
      X_ret_copy, `push dword ptr [esp]; call ecx; ret` with a cdecl callee, is excluded by it.
  - **Checks (unit rs1):** relocsafe_test.py 202/202 (two cases showing an assumption; each new positive case fails
    on the commit before its rule, or with its switch off: `RELOCSAFE_NO_FLAGS_CALL=1` three expected failures,
    `RELOCSAFE_ORDER_DEPENDENT=1` and `RELOCSAFE_ESCAPE_ABOVE=1` one each); dfequiv_audit_test.py 149/149 (one case
    showing an assumption), `--no-callee-saved` 142/150 (eight expected failures), `--mutants` 70/70;
    dfequiv_nocap_test.py 179/181 (two expected failures), `--mutants` 85/85. The selftests `--help` lists against
    mg1's outputs: all exit 0, sixteen identical; `--exact-aligned` differs in one line,
    ShaderCompilerParser::ProcessDirective (one of the five whose facts depended on the order), still UNPROVEN, its
    callee-saved registers now call results of its callees in its cycle; `--selftest-lincross` (1952 s) is
    identical to mg1's ("FAILED: 4", as there). `tools/gate.py --same-exe
    --syntax64`: GATE PASS (exact 6298, .text and .data the same, the 64-bit count 39); tools/linkcheck.py and
    `tools/scan64.py --check` pass.
  - **Unit aud7a (2026-12-30): unit fx5's round audited.** Unit aud7a audited fx5's NOCAP and OWN_ESP fixes
    (worker/aud7a, f8737498), adding cases only: ten counterexamples PROVEN whose two sides differ concretely
    (AUD7A_OPEN in tools/dfequiv_nocap_test.py: fxrstor's and the x87 data pointer's launders, a partial store, a cell
    a caller allocated and left, sp's low bits, the TIB's address loaded before the SEH record, two of a callee's dead
    frame, the /GS cookie read back), two boundaries (AUD7A_ASSUMED: the TIB reached through another address than
    fs:[0x18], the stack's base from fs:[4]), seven pins of checks the harness had missed (AUD7A_PINS), and points:
    the kernel in a callee, "a frame address is never 0" for in-frame offsets only, the difference rule after `and
    esp`, checks without a case (OE_CHAIN's two stores one at a time, tib_store's displacement, popfd's dead drop).
  - **Unit fx6 (2026-12-30): aud7a's holes closed, its boundaries checked** (the maintainer's decision of 2026-12-30
    to iterate until an audit is clean; rs1's round merged first, 6516). Each fix closes its family: the neighbours
    are cases too, each PROVEN on worker/aud7a or a pin failing with its check taken out (FX6_FIXED; the commits of
    group 1 fail one by one without their fix). Group 1: the true extent of a read (OE_READ_SIZE; N_frstor_launder); a
    store of fewer than 4 bytes keeps the rest of its cell (N_stosb_partial); the hole, a caller's allocated and
    unwritten cells above its callee's entry esp, given down and read by loads, joins and string reads (N_hole_join,
    N_hole_string_move, N_hole_scan); every part of esp an address part in F4, a 16-bit push or pop refused (N_push16:
    `push word` taken as 4 bytes, a hole in the function proved itself); the x87 data pointer followed, its store
    refused while it may hold an address (N_fdp_from_caller, N_fdp_after_call, N_fdp_after_clear); the kernel, the
    traps and the I/O and privileged instructions refused in a callee (N_kernel_esp). Group 2: DEAD_STALE, an address
    a callee given nothing leaves in its dead frame taints the cells below its caller's esp and makes the call an
    escape point (N_cookie_dead too); COOKIE_FLOW, the /GS prologue's xor a function of esp; OE_TIBP, the TIB's linear
    address followed as a value through flat loads and stores, calls, joins and a callee's results (N_teb_from_callee,
    N_teb_given_down, N_teb_store, N_teb_join), fx5's refusal of a read of a TIB cell not stored gone with it;
    OE_FRAME0, "never 0" for an address inside a frame only, in _oe_flow and NONNULL (an aligned base's from esp at
    the call up, as LevelManager::FindFinalBossPositions needs; N_never0_out_of_frame, N_never0_cmp_out_of_frame,
    N_nonnull_out_of_frame, N_nonnull_aligned_out_of_frame), `test r, r`'s clause, dead before, live. Checked and
    left: the difference rule after `and esp` (no OE_ADD made from esp at an unknown depth reaches it: F4, the stack
    prover; N_diff_aligned refused). Removed: popfd's dead DF drop. Decision 157 (the ABI's DF clear at every call and
    ret, accepted) is written into dfequiv.py's lists; ARGREADS's premise is relocsafe's written assumption.
    TIB_STRICT (AUD7A_ASSUMED's sound check: N_teb_const_seh and N_teb_stack_base pass with it) is on, measured free
    (`--no-tib-strict` or DFEQUIV_NO_TIB_STRICT=1 turn it off; the others have `--no-dead-stale`, `--no-cookie-flow`
    and `--no-frame0`, in dfequiv.py and the harness). New pins: N_seh_left_proved (fx5's check of the fs: cells at a
    callee's ret), N_teb_store_half and N_teb_store_mixed; N_xlat_frame's callee clears its cell, as DEAD_STALE
    refused it too. Measured with `progress.py --no-write --list`: 6516 of 6808 after the merge (rs1's own number),
    after group 1 and on the final build, with TIB_STRICT on and off, the lists, .relocsafe and .fragments identical,
    nothing lost or gained (a first cut of OE_FRAME0 lost LevelManager::FindFinalBossPositions; NONNULL's in-frame
    test takes the aligned base since, and it is counted again).
  - **Checks (unit fx6):** tools/dfequiv_nocap_test.py 330/351, 21 expected failures, exit 0 in the default and every
    `--no-*` mode (17 runs), `--mutants` 101/101; unit aud7a's text mutants and unit fx6's (each check taken out
    alone, run with `python3 -B` and no `__pycache__`, so no stale .pyc): all caught but rd()'s model of a part of esp
    (not reached: F4 refuses such a use first), OE_FRAME0's upper bound on an aligned base (an offset past it is 0
    only on a stack above 2 GB) and, as unit aud7a found, _NC_ACTIVE (a refusal only) and oe_regs' mul/div (capstone
    lists them); the TIB checks TIB_STRICT refuses before are caught with `--no-tib-strict`.
    tools/dfequiv_audit_test.py 149/149 (`--mutants` 70/70), tools/relocsafe_test.py 202/202. The selftests
    `dfequiv.py --help` lists: all exit 0 and identical to rs1's outputs; `--selftest-lincross` (2189 s) identical to
    rs1's ("FAILED: 4", as there). `tools/gate.py --same-exe --syntax64`: GATE PASS (exact 6298, .text and .data the
    same, the 64-bit count 39); tools/linkcheck.py and `tools/scan64.py --check` pass.
  - **Unit rs2 (2026-12-30): unit aud8b's audit of round 10, its holes closed.** Unit aud8b audited rs1's round 10
    and the flags rules before it, adding tests only (A8B_* in relocsafe_test.py, CS_a8b_* in dfequiv_audit_test.py,
    expected failures marking the holes). Each fix is its own commit; each case and its family (RS2_*, CS_rs2_*)
    passes, and fails on the commit before its fix (or with its switch); the argument is in relocsafe.py's "Round
    10's audit" under the name given. Measured with `progress.py --no-write --list` on aud8b's tree (6516, rs1's
    three lists) and after each fix:
    - **EBM: one escape rule.** EB made the instruction walk's escape reach the whole frame, but _frame_merge kept
      its own escape at the offset, so a pointer from a join indexed back went unseen (A8B_merge_escape_below). Every
      place now escapes through _escaped. Cost: none (6516, the three lists unchanged).
    - **XE: registers read without the walk following them.** The walk took `xchg eax, esp` for a copy, so the old
      esp in eax escaped nowhere (A8B_xchg_esp, A8B_xchg_esp_nested; dfequiv's CS_a8b_xchg_esp_nested through
      CALLEE_SAVED, closed with it on). An xchg naming esp is no copy now. The family: a frame address in a register
      an instruction reads without naming it (cdq, xlatb, sahf, cmpxchg's accumulator, a rep prefix's or jecxz's
      ecx, cpuid, cmpxchg8b's four, its memory operand's base among them) escapes, and so does one left in a register
      at a ret at or above the entry esp, a pointer into the caller's frame (`mov eax, esp; ret`). xadd, cmpxchg with
      esp, bswap and xchg with memory were already caught (pinned by RS2_xe_*). The direct-store rule is unchanged
      (decision 156, read narrowly). Cost: none (6516, the three lists unchanged; neither exe has a cmpxchg8b).
    - **SUB16: a part of a framed register.** `mov dx, sp` was a copy of nothing (A8B_sub16_sp). A register is now
      framed by any of its names, and reading a part of one (a mov, a lea, a store of it) escapes the whole frame.
      Cost: none (6516, the three lists unchanged). SUB16 and XE now catch rs1's cases for H1's partial write,
      derived write and `loop` first, so those rules got pins of their own (CS_rs2_partial_write_lahf,
      CS_rs2_derived_write_mul_mem, CS_rs2_string_lods).
    - **FB: one definition of a flags read and kill.** flags_dead_after_jcc counted no barrier as a read (`lock adc`
      after a verified compare swap reads the other compare's CF: A8B_flags_lock_adc), and `into`, which reads OF
      and hands its handler every flag, counted for nothing (A8B_flags_into); flags_dead_after, FLAGS_AT_RET's
      checks, callee_flags and flags_read_after_call each had a table of their own. Now insn_status is the one
      definition, flag by flag: dfequiv's ins_flags, a call's callee_flags, a ret's FLAGS_AT_RET, and every flag
      for a trap (into, int3, hlt, ud2), an unknown flow or a table entry. flags_dead_from is the one walk, in which a
      partial writer kills only what it defines and a jump's target is followed (RS2_fb_* and RS2_fl_callee_int3: a
      daa reordered, a lock adc after a call, an int3 in a callee, an into's trap, a flags-dead sequence ending in a
      jcc). Cost: none (6516, the three lists unchanged).
    - **FA: strict flags** (`FLAGS_STRICT`; `RELOCSAFE_FLAGS_LAX=1` gives the rule before). status_written took a
      flag the manuals leave undefined for written ("compiled code never reads one"), an assumption the maintainer
      never accepted, so `lahf` or `pushfd` after a test, and, or or xor read an AF that differs between the sides
      after a verified swap or two flag writers exchanged (A8B_flags_af_*). Now an instruction defines only what
      ins_flags says (AF and each other undefined flag apart: the shifts' OF and AF, mul's and imul's SF, ZF, AF and
      PF, bsf's and bsr's), and where a check lets the sides compute a flag otherwise it must be dead: the flags a
      commutative operation leaves undefined after its operands exchanged (verify_pattern's mov-op swap, line_sem's
      commutative pair), and AF after x87_block_same's `test ah, M` (RS2_fa_*: safe before). Cost: none (6516, the
      three lists unchanged), so FLAGS_STRICT is on.
    - **Test hygiene.** The cases FLAGS_AT_RET decides are expected failures with `RELOCSAFE_NO_FLAGS_RET=1`
      (FL_ret_writers_swapped, AUD6_ret_flags_through_call, RS1_swapped_cmp_to_ret failed there, unmarked). Mutant
      runs delete `__pycache__` and run `python3 -B` (a same-size mutant written within a second ran a stale .pyc).
    - **Mutants.** 46 of rounds 10 and 12 (aud8b's ported to the new code, and new ones for each fix), each run on
      relocsafe_test.py and dfequiv_audit_test.py: all caught but four, each harmless: rs1's `loop` rule, which
      the implicit-read rule now precedes (it adds only "every argument" for a local's address counted down); two
      stricter probes (a base read taken for a value, leave's ebp); and a part read escaping at its offset instead of
      the whole frame, which differs only in the arguments reached. aud8b's own 30 on the new code: the ones whose
      code rs2 replaced are ported; the rest as aud8b found them (8, 9, 12, 13, 20, 21, 25 and 27 uncaught, harmless).
  - **Checks (unit rs2):** relocsafe_test.py 254/254 (two cases showing an assumption; each new positive case fails
    on the commit before its rule, or with its switch: `RELOCSAFE_FLAGS_LAX=1` eight expected failures,
    `RELOCSAFE_NO_FLAGS_RET=1` six, `RELOCSAFE_NO_FLAGS_CALL=1` seven, `RELOCSAFE_ESCAPE_ABOVE=1` and
    `RELOCSAFE_ORDER_DEPENDENT=1` two each); dfequiv_audit_test.py 151/151 (one case showing an assumption;
    CS_a8b_xchg_esp_nested passes), `--no-callee-saved` 143/152 (nine expected failures), `--mutants` 70/70;
    dfequiv_nocap_test.py 179/181 (two expected failures), `--mutants` 85/85. The selftests `--help` lists against
    rs1's outputs: all exit 0, every output identical, `--selftest-lincross` (1951 s) too ("FAILED: 4", as there).
    No table of tools/dfequiv.py was edited (relocsafe.py imports its ins_flags and FL_UNDEF). `tools/gate.py
    --same-exe --syntax64`: GATE PASS (exact 6298, .text and .data the same, the 64-bit count 39);
    tools/linkcheck.py and `tools/scan64.py --check` pass.
  - **Unit aud9b (2026-12-30): unit rs2's fixes audited.** Unit aud9b audited rs2's fixes and the loop rule, adding
    tests only: six expected failures in relocsafe_test.py (AUD9B_bcd_daa_reorder, AUD9B_bcd_daa_renamed,
    AUD9B_bcd_aam_walk, AUD9B_bcd_aam_live_in: capstone gives daa, das, aaa, aas, aam and aad no register, so
    decode() had them touch none; AUD9B_bound_kept: bound's register taken for written; AUD9B_zero_xor_af: a paired
    zero idiom's AF), a pin for rs1's loop rule (AUD9B_loop_pop_pin: its pop is needed, its escape redundant), a
    probe of the aam hole through dfequiv's CALLEE_SAVED (by hand), and a list of members never tested (arpl, lar,
    lsl, lzcnt, adox, rdpmc, the segment loads, insb and outsb, popcnt's phantom pop, `[si]`), the x87 swap's
    condition codes and XE's ret rule as resting on unenforced assumptions.
  - **Unit rs3 (2026-12-31): aud9b's holes closed, the family by construction.** Each fix is its own commit, each case
    fails on the commit before it; relocsafe.py's docstring, "Unit rs2's fixes' audit", has the argument. IT:
    decode() accepts only an instruction on one table (TABLE_ROWS), written from the SDM for every instruction either
    image uses (a linear sweep of both .text sections, and every instruction the checks and the frame walks decode:
    about a million), with each operand's access, the implicit registers by part, the implicit memory, flags, DF,
    x87 resources, flow and the prefixes it accepts; any other instruction, form or prefix is a barrier of unknown
    flow. Every disagreement with capstone's lists the sweep found is a test (U_table_capstone), the off-table
    instructions another (U_table_off), and the table's flags agree with dfequiv's ins_flags over the opcode maps
    (U_table_flags); aud9b's untested members are cases (RS3_arpl_kept, RS3_lar_kept, RS3_lsl_kept, RS3_lzcnt_kept,
    RS3_adox_reads, RS3_rdpmc_writes, RS3_lfs_segment, RS3_si_alias), and its dfequiv probe is
    dfequiv_audit_test.py's CS_rs3_aam_walk (an Emu step for aam). Off the table in the images is only data
    between functions. The table's frame walk first lost five counted functions (6511): leave's ebp write forgot
    the ebp the walk had restored (fixed: RS3_leave_keeps_ebp_control). ZI: a paired zero idiom needs AF dead after
    it (FLAGS_STRICT). XS: the x87 operand swap needs C0, C2 and C3 dead after it. DL (DEAD_LEFT): an address of a
    callee's dead frame (below esp after its ret: its own frame, its return address, the arguments a `ret N` pops)
    in a register at its ret is checked, not assumed (RS3_dead_left_passed, RS3_dead_left_callee_reads,
    RS3_dead_left_join, RS3_dead_left_ret_push, RS3_dead_left_wild): 29 of 14361 frame walks now fail on a read of
    one (in a first form, which took a call's every register for read, it cost four counted functions; one that
    took only addresses below the callee's entry esp for dead let RS3_dead_left_ret_push through). One a callee
    stores in memory, its argument cell too, still rests on C's object model (RS3_dead_left_arg_cell, ASSUMES). It
    costs dfequiv's `--exact-aligned` 11 of its 206 proofs (none counted): each calls `__security_check_cookie`,
    whose failure path calls `__SEH_prolog`, which returns with esp lowered and eax at a record in its caller's live
    frame; with esp after that ret unknown the rule takes it for dead. With every fix: 6516 of 6808, the counted,
    relocsafe and fragment lists identical to 2028f003's, no function gained. Kept as aud9b found it: rs1's loop
    rule (its pop needed, its escape redundant).
  - **Checks (unit rs3):** relocsafe_test.py 296/296 (3 cases showing an assumption), no FAIL or XPASS with any
    switch (RELOCSAFE_FLAGS_LAX 11 expected failures, RELOCSAFE_NO_FLAGS_RET 6, RELOCSAFE_NO_FLAGS_CALL 7,
    RELOCSAFE_ESCAPE_ABOVE 2, RELOCSAFE_ORDER_DEPENDENT 2, RELOCSAFE_NO_DEAD_LEFT 5);
    dfequiv_audit_test.py 153/153, `--no-callee-saved` 144/154 (10 expected failures), `--mutants` 70/70;
    dfequiv_nocap_test.py 330/351 (21 expected failures, its output as at 2028f003), `--mutants` 101/101. Mutants: unit
    aud9b's 29 and unit rs2's 46 (run before the threshold fix) caught as before, except those whose rule the table
    makes redundant (into and the traps off the table, the BCD instructions' registers on it, a lea into a part off
    it); unit rs3's 20 caught but three (one side's AF; leave's ebp never written; argument cells never marked,
    which only a function that popped its return address could need). The selftests `dfequiv.py --help` lists print what they printed after
    unit rs2, except `--exact-aligned` and `--selftest-dforder`'s collision count (DEAD_LEFT, above);
    `--selftest-lincross` was stopped after 30 minutes when the disk ran low, unfinished. `tools/gate.py --same-exe
    --syntax64`: GATE PASS (exact 6298, .text and .data the same, the 64-bit count 39); linkcheck and
    `scan64.py --check` pass.
  - **Unit aud11b (2026-12-31): unit rs3's fixes audited.** Unit aud11b audited rs3's table and DEAD_LEFT, adding
    tests only: eight expected failures in relocsafe_test.py, each with a control. The function checked's own escape
    analysis (Side._frame_escapes) still read the text: pushal stores esp unnamed (AUD11B_pushal_escape), `mov ax, sp`
    names a part of it (AUD11B_sp_part_escape). DEAD_LEFT's threshold at a wild exit missed the callee's return
    address slot (AUD11B_dead_left_wild_ret_slot); a direct callee whose own walk fails left no mark
    (AUD11B_dead_left_failed_walk), nor one whose walk fails on DEAD_LEFT's own read of its callee's mark
    (AUD11B_dead_left_two_levels); a frame address the walk drops on a derived write marked nothing
    (AUD11B_dead_left_derived). x87_block_same kept C0, C2 and C3 through fld and fstp, which the SDM leaves
    undefined (AUD11B_x87_undef_cc), and X87.step did not model fsin's C2 (AUD11B_x87_fsin_c2). Pins:
    AUD11B_xe_ret_rule_pin (unit rs2's ret rule) and AUD11B_dead_left_arg_push (DEAD_LEFT's argument cells).
  - **Unit rs4 (2026-12-31): aud11b's holes closed, each with its family.** relocsafe.py's docstring, "Unit rs3's
    fixes' audit", has the argument; each case fails on the commit before its fix.
    - **TE: the text readers on the table.** Side._frame_escapes reads decode()'s operands now (each explicit
      operand's register or address registers and its access, the implicit registers, and whether an implicit esp is
      read as a value, as pushal's is), so a part of a frame register read, pushal, and an instruction off the table
      (RS4_enter_escape) escape. Every other reader of capstone's operands or of operand text that decides what an
      instruction reads or writes moved to the table too (a call's operand registers, a destination register, an
      x87 load's address registers, a restoring pop); what stays on the text matches one exact form (frame_walk's
      esp arithmetic, a cleanup `add esp, n`, a ret's count, a derived `lea`, the two sides' text pairing), and a
      form it does not match takes the conservative path. Cost: none (6516, the three lists unchanged).
    - **DF: DEAD_LEFT's family.** The wild threshold is the caller's esp after the call (FrameInfo.dead_wild, by the
      callee's pop or the caller's inferred esp; where neither is known, a last strict pass takes the address for
      dead: AUD11B_dead_left_wild_ret_slot, RS4_dead_left_pending_strict). A use of a mark fails the walk only where
      it may reach memory (an access through it at any offset, a store or push of it, esp loaded from it, a barrier,
      a callee that may read it); a value read does not, so a callee that tests its callee's mark passes it on
      (AUD11B_dead_left_two_levels, RS4_dead_left_stored). A frame address the walk drops through arithmetic or at a
      join is FD, a frame address of unknown offset, and a callee's mark carried through arithmetic stays one; a ret
      marks both (AUD11B_dead_left_derived, RS4_dead_left_join_fd). A side whose own walk fails is rejected for a
      callee's mark only where the register may be read before a whole write after the call (mark_used_after:
      RS4_dead_left_failed_side_used; RS4_dead_left_failed_side_unused safe, rejected before). Three parts cost
      counted functions and are off, for the maintainer: a callee whose own walk fails, taken to leave a mark in
      every register it may write where its code reads esp as a value (`RELOCSAFE_DEAD_FAILED=1`; F3's precise form:
      AUD11B_dead_left_failed_walk is an expected failure without it): 58 counted functions (6458), all through a
      cascade: each failed callee met fails on DEAD_LEFT's own read of a mark, its scan takes every register it
      writes for marked, its restored esi, edi, ebx and ebp too (a failed walk shows none kept), and its caller's
      next use of one fails that caller's walk in turn; a mark or frame address in a register a callee neither
      preserves nor must write, kept after the call (`RELOCSAFE_DEAD_KEPT=1`, RS4_dead_left_call_fd): 21 counted
      functions (6495): callee_must_write knows only what a callee writes whole after its last pop, so a mark stays
      in ecx or edx across most calls, and a later callee whose live-in holds the register fails the walk, whose
      callers then lose its kept registers (MapRoomStuff::Initialise through sprintf, whose _output fails so); an
      indirect callee's eax, ecx and edx and a cycle member's registers (`RELOCSAFE_DEAD_UNREAD=1`,
      RS4_dead_unread_indirect, ASSUMES without it): 23 counted functions (6493): after an indirect call ecx and edx
      are marked, and a later direct callee whose live-in holds one (callee_live_in counts a push that saves it, and
      an indirect call inside, for reads) fails the walk; all three on, 84 (6432). An address a callee stores in
      memory, its argument cells by a `mov` too, rests on C's object model (decision 156): ASSUMES
      (RS3_dead_left_arg_cell). The docstring's claim "a direct callee outside a cycle" is corrected to what holds.
    - **XC: the x87 condition codes, strictly.** Each x87 row of the table has its effect on C0..C3 from the SDM:
      a compare's (fcom and the rest, ftst, fxam: from the operands compared), kept (fcomi and fucomi write EFLAGS),
      or else a function of the instruction, its operands and the word before (X87.step), which covers both what the
      SDM leaves undefined (fld, fmul, fstp and most others) and what it defines from the operands (fsin's C2,
      fprem's quotient bits). fnstsw, fnstcw, fldcw and fnop leave them undefined too,
      so they write the status word (RS4_x87_fnstcw_undef). AUD11B_x87_undef_cc and AUD11B_x87_fsin_c2 pass,
      T_fnstsw_cc is rejected now, and MSVC's `fcomp; fld; fnstsw ax; test ah, 1` (55 in each image) is the same
      computation on both sides (RS4_x87_msvc_idiom, safe). It first cost MeshGeom::RayCast (6515): an x87 block
      ending in the function's last ret looked for a reader past the end; a block ending in a ret or a call needs
      none, as the condition codes do not live past either (RS4_x87_block_ret). Cost: none.
    - **Tooling.** rmut9.py's mutants 2 and 13 got anchors that match; every mutant runner counts a run with no
      output as BROKEN, not as a mutant no test catches.
    With every fix on (the three DF parts above off): 6516 of 6808, the counted and fragment lists identical
    to the base's (c34b15e0), the relocsafe list too but for one reason: GetManifoldTerrainBox, rejected on both, now by
    DEAD_LEFT first. No function gained.
  - **Checks (unit rs4):** relocsafe_test.py 323/325 (two expected failures, the cases of the two DF parts that are
    off: AUD11B_dead_left_failed_walk, RS4_dead_left_call_fd; four cases showing an assumption), no FAIL or XPASS
    with any switch (RELOCSAFE_FLAGS_LAX 13 expected failures, RELOCSAFE_NO_FLAGS_RET 8, RELOCSAFE_NO_FLAGS_CALL 9,
    RELOCSAFE_ESCAPE_ABOVE 4, RELOCSAFE_ORDER_DEPENDENT 4, RELOCSAFE_NO_DEAD_LEFT 18, RELOCSAFE_DEAD_FAILED 1,
    RELOCSAFE_DEAD_KEPT 1, RELOCSAFE_DEAD_UNREAD 2 of 326); each new case fails on the code before its fix.
    dfequiv_audit_test.py 153/153, `--no-callee-saved` 144/154, `--mutants` 70/70; dfequiv_nocap_test.py 330/351,
    `--mutants` 101/101: each output as unit rs3's. Mutants: unit rs4's 22 caught but one, equivalent (pushal's
    implicit ebp: it reads esp as a value too); unit rs3's 20 caught but two, as rs3 found (one side's AF; leave's
    ebp), its five DL mutants ported to the new code; rmut9's 29 caught but seven, its 2 and 13 now caught (their
    anchors fixed); aud11b's 6 caught but two, as aud11b found; unit rs2's 46 as before, but two of the XE ret rule
    ("only above 0", "at or above +4"), equivalent while DEAD_LEFT is on (an address of the return address's slot
    left at a ret is dead after it, so dead_left takes it). The selftests `dfequiv.py --help` lists but lincross
    print what they printed after unit rs3, except `--exact-aligned`: 194 of its 315, 195 before
    (LevelManager::ProcessPuzzles: in ours, LevelManager::PuzzleSegmentWaitingToStart's walk fails now, as an FD
    mark a callee leaves in edx goes to a callee whose live-in holds edx, so dfequiv's CALLEE_SAVED takes nothing
    kept from it; an exact function). `tools/gate.py --same-exe --syntax64`: GATE PASS (exact 6298, .text and .data
    the same, the 64-bit count 39); linkcheck and `scan64.py --check` pass.
  - **Unit rs5 (2026-12-31): DEAD_LEFT's three parts on (decision 161).** The maintainer decided to pay their cost:
    DEAD_FAILED, DEAD_KEPT and DEAD_UNREAD are on by default, each with a switch that turns it off for comparisons
    (`RELOCSAFE_NO_DEAD_FAILED=1`, `RELOCSAFE_NO_DEAD_KEPT=1`, `RELOCSAFE_NO_DEAD_UNREAD=1`; the old switches that
    turned them on change nothing now). Their cases pass by default (AUD11B_dead_left_failed_walk,
    RS4_dead_left_call_fd, RS4_dead_unread_indirect, which showed an assumption before and is an expected failure
    under its off switch now) and are expected failures only under their switch. 6432 of 6808: the counted,
    relocsafe and fragment lists identical to rs4's measurement with the three on (84 functions fewer than 6516).
    Precise rules won back, each sound with no new assumption and its own switch (relocsafe.py "Unit rs5's precise
    rules"):
    - **LF: a failed callee's marks by a lenient walk** (`RELOCSAFE_NO_LENIENT_FAILED=1` for rs4's scan alone). Where
      a callee's walk failed on a use of a mark, it is walked again past a load through a mark (what it loads taken
      for a mark), any other use ending the walk with no answer unless it lies on a path that reaches no ret, which
      then ends there; the registers that may hold a mark or a dead-frame address at a ret are its answer, so a
      restored esi, edi, ebx or ebp is no mark. __security_check_cookie's failure path never returns (`call
      [ExitProcess]; int3`), so the cookie check leaves nothing (rs4's scan: every register, after every /GS
      function's call of it). 6435 (+3): EdTerrShadow, SplineEditor::SmoothKnot and KdTerrain::SphereCast, each
      checked by hand (the same code but for commutative x87 operands or an address's base and index exchanged).
    - **PK: what a callee overwrites, from its own walk** (`RELOCSAFE_NO_PRECISE_KEPT=1` for callee_must_write).
      DEAD_KEPT took a register out of what a callee must write at any pop, so a cleanup `pop ecx` after a call kept a
      caller's mark in ecx; now a pop takes it out only where the callee's walk shows it a restore. 6435 (+0): no
      function's verdict or reason changes (each it frees fails for another reason first).
    - **CD: a callee's result derived from a frame address it was given** (decision 163; `RELOCSAFE_NO_CALLEE_DERIVED=1`
      for comparisons). The walk dropped every register a callee does not preserve, so a callee handing back the frame
      address it was given (`return out;`) left an unmarked dead-frame address at its caller's ret
      (RS5_dead_left_callee_result; through memory, RS5_dead_left_callee_loaded). Now after a call given a frame
      address (in a register its callee may read, in its stack arguments, or any escaped before) every register the
      callee does not preserve holds FD. Its precise form, CL (`RELOCSAFE_NO_DERIVED_LENIENT=1`): a failed callee
      keeps the registers its lenient walk shows preserved (__security_check_cookie, given ecx at every /GS exit,
      preserves all on its returning path). 6432 (-3): EdTerrShadow, SplineEditor::SmoothKnot and
      KdTerrain::SphereCast, LF's three, through 0x59b8e0 (a cross product returns its out vector, on 0x59b8e0's
      frame, in eax; a later normalize after the escape) and 0x59c900, which stores ax while eax's upper half holds
      the mark; CL wins none of them.
    - **LV: a mark's check at a call by mark_live_in** (rule C; `RELOCSAFE_NO_PRECISE_LIVE=1` for callee_live_in),
      with decision 164's assumption that an import reads no register (`RELOCSAFE_NO_IMPORT_ASSUME=1` off). The check
      took callee_live_in, which reads every register past three levels and at a call back into a function it is
      computing; mark_live_in has no depth cut, solves a cycle of the call graph as a least fixpoint, and takes an
      import call (or a thunk's jump through the import table) for reading nothing. It is a subset of callee_live_in
      for every counted function (smaller for 251, edx for 176). 6432 (+0): only one rejected function's first reason
      changes; the functions DEAD_UNREAD costs still meet a callee that reads the register for another reason (a
      virtual call inside it, which reads ecx and edx by the convention; a failed walk's push of a saved register).
    - **PM: a mark per register part** (`RELOCSAFE_NO_PART_MARKS=1` for a mark per register). A register holding a
      callee's mark was marked whole, so after `mov ax, word ptr [esp + 0x14]` the mark left in eax's upper half made
      `mov word ptr [esi + 0x1c], ax` a store of a mark, which failed 0x59c900's walk (CD's loss above). Now a partial
      write of a value that holds no mark clears the parts it writes, and a store or a push reads a mark only where it
      reads a marked part; every other use (a value read of a marked part, an address, a callee's read, a ret) takes
      the whole register as before, and a join keeps the whole mark where the other path holds a frame address. 6433
      (+1): EdTerrShadow, checked by hand again (the same code but for one fmul's operands exchanged). SmoothKnot and
      SphereCast stay out: EdTerrShadow's call of NewShadow (0x521d70) is given its frame (ebp), and NewShadow
      preserves no register in the walk (below it 0x521b50 aligns its frame, `and esp, -0x10` and a 0x1914-byte
      __alloca_probe, and the walk proves none of its registers restored), so ebx and esi, which EdTerrShadow does not
      save, come back FD, which SnapTerrainHeight (0x529a30) meets; SphereCast meets 0x59bb90's store of al with eax a
      frame address of unknown offset from a callee given its frame. An experiment, LP, that gave a failed callee
      everywhere in the walk the registers its lenient walk shows preserved (__security_check_cookie's, so each /GS
      function's restores count) changed nothing: 6433, no reason changed.
  - **Unit aud13b's audit of units rs4's and rs5's changes (2026-12-31): unsound.** Nine counterexamples, committed
    as expected failures (AUD13B_*), each a pair the check called safe whose two sides differ when run (the audit's
    emulator) or, for the two prefix cases, by the SDM: F1, a frame address loaded back from memory, which the walk
    took for unknown, from a global (AUD13B_dead_left_self_loaded) or from its own pushed slot
    (AUD13B_dead_left_slot_reload); F2, an address of its caller's frame a callee makes from its own esp (`lea eax,
    [esp + 4]; ret`), which CD's "given" missed (AUD13B_dead_left_esp_given; through LF's lenient walk too,
    AUD13B_dead_left_esp_given_lenient, so failed_dead_regs's "each an over-approximation" did not hold); F3, a dead
    frame's contents read through a mark: a save push of ecx counted as a read of nothing while the caller of the
    callee that left the mark loads the saved value through it (AUD13B_dead_content_renamed); F4, a mark copied into
    xmm0 and back (AUD13B_dead_left_sse_mark); F5, a failed callee that pushes an address of a dead frame into its
    argument cell, refused only for a walked one (AUD13B_dead_left_failed_arg_cell); F6, prefixes capstone's text
    hides (`f3 f2 a5` and `f0 f2 a5` print as `a5`'s movsd) in a pair whose paired texts are all equal, which
    check_texts never compared (AUD13B_hidden_rep_moved, AUD13B_hidden_lock_moved). It also found that reccmp's
    exact compares text only (no counted function affected: a sweep of 760754 instructions found no prefix the
    table refuses), and two notes (LENIENT_LOADS's push never reached; framed_reg, a text reader TE's list did not
    name).
  - **Unit rs6 (2026-12-31): aud13b's holes closed, their families by construction** (relocsafe.py "Unit rs4's and
    rs5's fixes' audit"). Every part is on by default with a switch that turns it off; the nine cases pass, and are
    expected failures only under their part's switch; each new rule has a pin that fails without it.
    - **TD: one taint domain.** Every place a value lives is a cell of the frame walk: each general register's parts,
      each tracked stack slot, one summary cell for all other memory (a frame address of unknown offset once one
      escaped), the xmm registers (written whole or in part) and the x87 stack by position; what an instruction
      writes takes the join of what it reads, by the table's read and write sets. A load takes the taint of what it
      may read (F1: `RELOCSAFE_NO_TAINT_LOADS=1`), a copy through xmm (F4: `RELOCSAFE_NO_TAINT_SSE=1`) or the x87
      stack (`RELOCSAFE_NO_TAINT_X87=1`) carries it, and a value that may hold a mark stored anywhere fails the walk.
      A direct callee's reads and writes of the cells come from its code (callee_cell_reads, callee_cell_writes;
      `RELOCSAFE_NO_CELL_READS=1`: every cell); a callee whose code is not known follows the calling convention for
      the cells as for its general registers (CELL_CONVENTION, `RELOCSAFE_NO_CELL_CONVENTION=1`): it reads no xmm
      or x87 register and leaves the x87 stack empty but for st0. The flags and the x87 status word are cells too,
      off by default (`RELOCSAFE_TAINT_FLAGS=1`), for the maintainer's decision: they hold a comparison's outcome, as
      a branch does, and the walk follows no value rebuilt from branches; on, `add esp, 4` marks the flags, every
      ret leaves them, and a later reader of the flags (an indirect call, adc, sbb, setcc) fails: 21 counted
      functions (22 lost, one won; 12 on a value rebuilt from the flags stored or used as an address, 5 on a callee
      whose walk fails so and may leave one in its argument cells, 5 proven by dfequiv that lose a callee's facts).
    - **F2: an address of its caller's frame made from its own esp** (`RELOCSAFE_NO_ESP_GIVEN=1`): a register
      holding an sp value at or above the entry esp at a ret is the caller's own sp value after the call (or FD
      where its offset is not one at every exit); the lenient walk's answer and rs4's scan count it.
    - **F3: a dead frame's contents** (`RELOCSAFE_NO_MARK_READ_LIVE=1`): a function that may read through a mark
      reads eax, ecx and edx at its entry; a side that may leave a mark its callers can read through counts its and
      its callees' save pushes of eax, ecx and edx as reads (callee-saved registers keep the saved-slot exemption).
    - **F5: a failed callee's argument cells** (`RELOCSAFE_NO_FAILED_CELLS=1`): refused as a walked one's are, by its
      lenient walk where that succeeds, else where rs4's scan says it may leave a mark at all (its code not known
      included). The lenient walk now goes on past a call that may leave one in its argument cells (taking what it
      loads from those cells for a mark) and past a store or push of a mark (taking every later load from memory
      but a tracked slot for a mark), until these walk-wide flags settle, so the question no longer climbs the call
      graph from sprintf's helpers.
    - **F6** (`RELOCSAFE_NO_HIDDEN_PREFIX=1`): each paired line's prefix bytes and table row are compared even where
      the texts are equal; and the exact count's byte check above (unit rs6's bullet in the counting rules). No cost:
      6433, the lists unchanged; all 6298 exact functions have the original's bytes.
    - **Count: 6418 of 6808** (6433 before; 15 lost, none won; the relocsafe list's first reasons change for 90
      functions rejected on both). Each part's switch alone, against 6418: x87's taint wins 6 back
      (FPSPlayer::ProcessContextMovement, GenDebIndexSpheroid, KdTerrain::EllipseCast and BionicleCast,
      CompoundGeom::GetInertiaTensor, MeshGeom::RayCast: a float an indirect callee, or a callee given a frame
      address, may leave in st0, stored or passed on); F5's argument cells 5 (DownloadManager::DownloadManager,
      GUIMaker::DrawText, eduicbRenderSel, eduicbRenderTexturePick, EdRenderControlText: callees whose own walks fail
      where a mark reaches memory, the CRT's printf family below NuQFntPrintEx and SmartTextEx, and whose lenient
      walks give up on a store through a mark, so rs4's scan answers); x87 and F5 together 11 (EllipseCast and
      BionicleCast need either); x87 and loads together 10, the other four of the 15: EdTerrShadow,
      instNuGCutCamSysUpdate, and ButtonWall::ProcessLinkUpWindow and CShopRoom::ProcessLinkUpWindow, proven by
      dfequiv before, which lose CALLEE_SAVED's facts of their callee 0x4c92a0, whose walk fails with either on
      (`mov ax, word ptr [ebx + 2]` after an escape loads a possible frame address into the half of eax that holds
      no mark, which marks it whole by PM's rule; and a float result joined with the marks a callee given a frame
      address leaves in the x87 positions). Loads alone, SSE, F2 and F3: none. CELL_READS (a direct callee's cells
      from its code) wins 6 (Nidhiki_Summon, Sidorak_Hide, TerrainCharacter::SetRadius, SphereGeom::SphereCast,
      CompoundGeom::UpdateMinMax, and one dfequiv proves), CELL_CONVENTION 4 (GUIWindow::OnActivate and
      OnDeactivate, CompoundGeom::UpdateMinMax and GetMinMax: a virtual call after another, which left a mark in
      every cell, reads none of them by the convention). Directions for more: a frame address of unknown offset kept
      per register part (PM's whole mark above), and the x87 positions after a direct callee by its net depth and
      its writes by position.
    - **Checks (unit rs6):** relocsafe_test.py 395/396 (one expected failure, RS6_td_flags_carry, the flags being
      off; four cases showing an assumption), no FAIL or XPASS under any of its 28 switches; each new case fails on
      the code without its fix. dfequiv_audit_test.py 153/153, `--no-callee-saved` 144/154, `--mutants` 70/70;
      dfequiv_nocap_test.py 330/351, `--mutants` 101/101: each output as unit rs5's. Mutants: unit rs6's 32, all
      caught. The older runners' (rs5's 22, rs4's 22, rs3's 20, rmut9's 29, aud11b's 6, rs2's 46, aud13b's 17)
      verdicts are as before but where rs6's code moved an anchor (ported: each caught as before, or not caught as
      before) or TD makes the mutant equivalent: a load through a mark TD's loads mark too, a store of a mark TD's
      store rule refuses too (each caught with TD's loads, SSE and x87 off), and three that TD's store rule (a value
      derived from a frame address stored in memory is an escape, pushed one its slot's) covers with no switch to
      turn it off (rs1's H1, `push esp` while esp is lost; cmpxchg8b's implicit reads, rs2's and rmut9's). The
      selftests `dfequiv.py --help` lists but lincross print what they printed after unit rs5, except
      `--exact-aligned`, 150 of its 315 (158 before: eight exact functions whose callees' walks fail now, so
      CALLEE_SAVED takes nothing kept from them, "ebp is the frame pointer on one path only":
      LevelManager::CollideWithContextMovement and CalcLevelProgress, KdTerrain::SphereCast, GetManifoldEllipseMesh,
      GetManifoldSphereMesh, ConvexMesh::EllipseCast, MeshGeom::SphereCast and EllipseCast), and
      `--selftest-preesc`, whose sample of exact functions dfequiv proves changes with them (its one unexpected
      result the same as before). `tools/gate.py --same-exe --syntax64`: GATE PASS (exact 6298, .text and .data
      the same, the 64-bit count 39); linkcheck and `scan64.py --check` pass.
  - **Unit rs7 (2026-12-31): aud14b's holes closed; decisions 166 and 167** (relocsafe.py "Unit rs6's fixes' audit").
    The audit aud14b found three holes at the edges of TD's cells and two in the exact count's byte check; unit rs7
    closed them, their family by construction, and carried out the maintainer's decisions 166 (the flags as cells, on)
    and 167 (CELL_CONVENTION accepted). Every rule has a switch that turns it off and a pin that fails without it.
    - **IC: cells by instruction, from one place.** What an instruction reads and writes among the cells, implicit
      ones included, comes from insn_cells (its table row: the x87 code, the access codes, the flags masks), which
      the walk, every scan (callee_cell_reads, callee_cell_writes, callee_dead_regs, mark_used_after) and the
      convention take alike. The x87-state rows (fnsave, frstor, fnstenv, fldenv, fninit) read and write the x87
      state as a block now, in the scans as in the walk, which models them instead of refusing them
      (AUD14B_cells_fnsave_read); a register the stack no longer holds keeps its contents (stfree: a pop, ffree),
      which fnsave stores and frstor and fldenv load back.
    - **FP: the x87 data pointer is a cell** (fdp): every x87 memory operand leaves its address there, fnstenv and
      fnsave store it, frstor and fldenv load it, fninit clears it (AUD14B_dead_left_fdp); a frame address there
      escapes at a call that may read it, and rs4's scan takes where a function both leaves one there and may store
      it. FIP, FCS and FOP hold code addresses and the opcode, the same on both sides up to relocations.
    - **CC: the convention's caller half** (`RELOCSAFE_NO_CONVENTION_CALLER=1`): an indirect call empties st1..st7
      only where no position holds a mark at the call (AUD14B_cells_convention_below). Free.
    - **FD: the flags cells cleared where an instruction defines them** (`RELOCSAFE_NO_FLAGS_DEFINED=1`): the status
      flags are two cells, flags (CF, PF, ZF, SF, OF) and af; an instruction that defines every flag of a cell (the
      SDM's, as _insn_status gives it: a flag left undefined is not defined) writes it from what it reads alone (before,
      every write joined the old taint, and the cell never cleared once marked). af is read by no callee (the stated
      AF assumption of 2026-12-29, which the flags cell already used).
    - **EF: the flags and the status word expose at a ret** (`RELOCSAFE_NO_EXPOSE_FLAGS=1`): unit rs6's F3 took a
      mark there for one no caller reads through (a value rebuilt from their bits not followed, the assumption
      decision 166 gave up); now they expose as any cell. A frame's own `add esp, n` leaves the flags FD at its ret,
      so a renaming of eax, ecx or edx there is refused more often. Free: the same 6415, the counted list identical.
      EF only adds reads, so it can only refuse more: relocsafe_test.py runs a case expected refused, and seven
      controls of older rules EF would refuse, with it off for their own run (with it on, the earlier units' mutants
      of the rules those cases show went uncaught); its pins are the controls' copies.
    - **ZI** (`RELOCSAFE_NO_ZERO_CLEARS=1`): a zero idiom (`xor r, r`, `sub r, r`) clears a mark or a frame address.
      It wins no counted function; it gives dfequiv one more callee's facts (AlternateFlashGuiWindows: `call [edx +
      0x28]; xor eax, eax; test ecx, ecx; sete al; mov [esi], eax` stores 0 or 1, checked by hand), which proves one
      more exact function in `--exact-aligned`.
    - **CW: the control words and DF** are cells only with `RELOCSAFE_TAINT_CONTROL=1` (off; the Assumptions: every
      fldcw, fldenv and frstor in both images loads a saved word or the runtime's constant; ldmxcsr and fxrstor are on
      no row; DF is written by cld and std, constants, and popfd, a barrier the walk refuses).
    - **EB: the byte check** (the counting rules' "Exact means the original's bytes"): code after a table, and
      reccmp's placeholders checked to be one place. All 6298 exact functions pass.
    - **KN: bytes against capstone's names** (after unit fx11's finding in dfequiv): relocsafe's table takes a row by
      capstone's name, and capstone names a far call through memory (`ff /3`) `call` with a 4-byte operand, the near
      form's: refused now (transfer_why). offsetmatch's R4-R6 walks (Aligned, callee_pop), which tools/progress.py
      counts through offsetmatch.find, read capstone's names: offsetmatch.kind_why refuses a transfer whose bytes and
      name disagree (`bnd jmp`, `repz ret`, the 16-bit and far forms). Free: find gives the same 104 functions.
    - **Pins** for aud14b's two unpinned gaps (a frame address as an index, a string instruction through a frame
      address): neither was accepted.
    - **Count: 6415 of 6808** (6418 before: 3 lost, none won; the counted list a subset of the base's). The fixes
      alone (IC, FP, CC, EB, KN, ZI, the pins: 6418, the counted list identical to the base's; the relocsafe list's first
      reasons change for 22 functions rejected on both) cost nothing. Decision 166's flags cells cost 3 with FD:
      Sidorak_Hide (`call ProcessTimer` reads the x87 status word, whose sticky exception bits a callee may have
      marked: an x87 operation on a value that may be a mark marks them, and nothing clears them but fnclex and
      fninit), CompoundGeom::UpdateMinMax (its second virtual call reads the flags, which the first may leave marked:
      DEAD_UNREAD, FL_CALL) and BoxGeom::UpdateMinMax, proven by dfequiv before, which loses CALLEE_SAVED's facts of
      Collider::SetMinMax (its walk fails on the status word at `call 0x5afd10`). Without FD
      (`RELOCSAFE_NO_FLAGS_DEFINED=1`) the cost is 21, the list exactly unit rs6's flags-on list (6397): FD wins 18
      back (19, less instNuGCutCamSysUpdate, which dfequiv proves only without it: not counted in the base either).
      CW on (`RELOCSAFE_TAINT_CONTROL=1`) costs 3 more (6412: SphereGeom::SphereCast, CompoundGeom::GetMinMax,
      TerrainCharacter::SetRadius): each follows an indirect call that may leave a mark in the control word
      (DEAD_UNREAD), which every later x87 instruction reads; an assumption that such a callee leaves no mark in the
      control words would make it free, which is not decision 167's. Directions for more: the status word split into its condition codes (written whole by a compare)
      and its sticky bits, read by fnstsw only through the bits a `test ah, imm` keeps (bit-level taint), which would
      win Sidorak_Hide and BoxGeom::UpdateMinMax back; CompoundGeom::UpdateMinMax only with an assumption that an
      indirect callee reads no status flag (decision 167 covers the xmm and x87 registers only).
    - **Checks.** relocsafe_test.py: 461/462, 1 XFAIL (RS6_cells_convention: its indirect callee's flags, read with
      the flags cells on), 4 ASSUMES; no FAIL and no XPASS under any of the 35 switches. dfequiv_audit_test.py
      (153/153; `--no-callee-saved` 144/154; `--mutants` 70/70) and dfequiv_nocap_test.py (330/351; `--mutants`
      101/101) as unit rs6's. Every earlier mutant runner (rs5's, aud13b's, rs6's, aud14b's) catches what it caught;
      the mutants whose anchors unit rs7's code moved were ported to the new code and are caught; aud14b's two
      unpinned mutants are pinned (the index; the string instruction is equivalent with its pin); unit rs7's own
      mutants are all caught. dfequiv's selftests as unit rs6's, except `--exact-aligned`: 148 of 315 exact functions
      proven (150 before; with `RELOCSAFE_NO_TAINT_FLAGS=1` 151): ZI's callee facts win one, the flags cells' lose
      three (callee walks that fail on the status word or the flags); exact functions count anyway. The gate
      (`--same-exe --syntax64`) passes, exact 6298; linkcheck and `scan64.py --check` pass.
  - **Unit rs8 (2026-12-31): decisions 168-171; offsetmatch's lines byte-checked; the audit aud15a's family**
    (relocsafe.py "Unit rs7's decisions and the audit aud15a's family"). Every rule has a switch and a pin that fails
    without it.
    - **Decision 168, code not written while it runs:** `tools/progress.py` fails where an executable section of
      either image is writable (above). **169:** an indirect callee reads no status flag at its entry; it wins
      CompoundGeom::UpdateMinMax back (the swapped loads and adds of ecx and edx leave other flags before a direct
      call, which passes them through on one path, and a virtual call after it; checked by hand), and it was
      RS6_cells_convention's expected failure. **170:** the control words are cells (TAINT_CONTROL, on) and an
      indirect callee leaves no mark in them: free (unit rs7's 6412 was without the convention); rs7's assumption
      that they hold no frame address is gone. **171:** decision 167's x87 state is all of it.
    - **Offsetmatch's byte check** (unit rs7's open point 5; the counting rules' "Offset-identical means the
      original's bytes too"): all 104 functions pass.
    - **The audit aud15a's family.** A far return, xbegin, a system call, int n and into have no row of relocsafe's
      table: unknown flow, which every walk refuses (frame_walk and the lenient walk not ok; the scans every register
      and cell; CallGraph.body none), now each by a case. Holes closed: check() of the function itself took a line of
      unknown flow for one with no successor and no label, so a line moved across xbegin's fallback label passed
      (UNKNOWN_ANY); jump_table's cap (4096 entries) and code_calls' (40000 instructions) answered from a cut walk;
      the call graph's sites missed loop, jecxz, xbegin and the absolute far forms (ODD_SITES). offsetmatch's walks
      read capstone's names each by itself, so xbegin and the system calls fell through: they take each kind from
      om_kind now (refusing every transfer group's instruction it does not model); callee_pop answered from a walk
      its cap cut; R6's depth took `push dword ptr [esp]; ret 4` (which pops nothing) for a pop of 4: it reads a
      callee's pop only where no ret of it runs at a known depth other than 0 (callee_pop_balanced; past a call
      through a pointer the depth is not known and `ret N` is taken under relocsafe's assumption for that case).
      Measured on the way: requiring a known depth at every ret lost Action_PlayCutscene (R6), so it is not
      required; 27 functions of the two images still differ from callee_pop's reading (_chkstk, the SEH and EH
      prologs and epilogs, other CRT code, three aligned frames that save ebp again); the count does not change.
    - **aud14b's mutant #14**, which unit rs7 took for equivalent, is not: a string load through a frame address
      gives FD anyway (the instruction reads its pointer as a value), but loses a slot's DEAD; pinned
      (RS8_string_mark_lenient: a lenient walk's lodsd loading a mark its callee pushed into its argument cell, then a
      store through it).
    - **Count: 6416 of 6808** (6415 before; 0x5ab2a0 won by decision 169, none lost; the relocsafe list the same
      but for it). Not done: the status word's bits (C0..C3 apart from the sticky bits), which would win
      Sidorak_Hide and BoxGeom::UpdateMinMax back: both fail where a callee reads the status word by `fcomp; fnstsw
      ax; test ah, imm` after a callee left a mark in it; a sound rule needs the sticky bits apart from C0..C3 in
      every cell scan and the walk, and `al` dead after the fnstsw, more than this round's budget. dfequiv proves
      instNuGCutCamSysUpdate 0x5608a0 only without FD because FD makes its callees' facts unequal: the original's
      0x55e0c0 walks with no register preserved at one of its exits (0x55e295), ours' 0x559860 with ebp, ebx, esi and
      edi preserved at all three, so after the call the original's ebp is the callee's result and ours' the value
      before it; without FD both callees' walks fail (a mark in an argument cell), and both sides are taken alike.
    - **Checks.** relocsafe_test.py: 498/498, no XFAIL (RS6_cells_convention's is gone), 4 ASSUMES; no FAIL and
      no XPASS under any of the 38 switches, nor with `OFFSETMATCH_NO_BYTES=1`. dfequiv_audit_test.py (153/153;
      `--no-callee-saved` 144/154; `--mutants` 70/70) and dfequiv_nocap_test.py (330/351; `--mutants` 101/101), and
      dfequiv's selftests but lincross, all as unit rs7's, line for line. Every earlier mutant runner catches what it
      caught, but where unit rs8's code moved an anchor (unit rs4's mutant 21, the audit aud14b's 12 and 17, unit
      rs7's two KN mutants of offsetmatch) or turned a switch on (unit rs7's two TD-off mutants, now run with the
      control cells off too): those are ported to the new code and caught; aud14b's #14 is caught now. Unit rs8's own
      33 mutants are all caught. The gate (`--same-exe --syntax64`) passes, exact 6298; linkcheck and `scan64.py
      --check` pass.
  - **Unit rs9 (2026-12-31): the audit aud16b's families and aud16a's SEH case, each by one mechanism**
    (relocsafe.py "The audit aud16b's families and aud16a's SEH case"; offsetmatch.py "Unit rs9"). The audit aud16b
    found seven kinds in relocsafe.py and offsetmatch.py after units rs7 and rs8 (nine expected failures); the
    integrator added aud16a's SEH case (a callee that registers a handler at fs:[0], faults, and is resumed at code no
    walk follows). Each rule has a switch and a pin that fails without it; all nine expected failures pass.
    - **LW, one check of a listing** (above, "A listing is well formed"), for same_bytes, offsetmatch's byte check
      and check(): AUD16B_exact_jump_mid and AUD16B_exact_table_run. Measured on the way: without its padding
      exemption it refused 108 exact functions (54 counted after dfequiv), each alignment padding (`nop`, `mov edi,
      edi`, `lea ecx, [ecx]`) before a jump table that the check read as falling into it.
    - **SX, code only from read-only executable sections** (above): every walk and decoder of both tools.
    - **XJ, x87 effects that depend on a value:** every x87 row against the SDM; fptan and fsincos push only where
      |st0| < 2^63 (else C2 is set and the stack kept), so their effect is the join, not known; the other rows'
      alternatives already join to their effects (AUD16B_x87_fptan_range).
    - **BC, every cell in every comparison of two orders:** dependence's pairs take every cell insn_cells names (the
      data pointer and the freed registers were missing; on the original's code decode's names already cover the
      rest), and x87_block_same compares, besides the stores, the stack and fnstsw, each other cell at each line or
      call that reads it and at the block's end where it is read later: by the lines that wrote it, and the freed
      registers by the values the pops free (X87's run; the same pops may free other values). A call reads its
      callee's cells; a ret reads every cell but the freed registers (AUD16B_x87_fdp_order). Kept off for the
      maintainer: a ret reading the freed registers (`RELOCSAFE_RET_STFREE=1`) costs DynoTri::RayCast 0x5a1fd0,
      whose exchanged loads leave other values in the registers its fstp frees; does a caller read what a function
      leaves in the registers it freed (fnsave)?
    - **ES, esp from the bytes and the own-return-address assumption's scope** (the integrator's ruling,
      [decisions.md](decisions.md)): offsetmatch's _esp_step reads every part of esp and ebp and the size prefixes
      and refuses what it does not model (AUD16B_om_leave16, AUD16B_om_sp16); callee_pop_balanced walks sets of
      depths, so a ret is checked against every path's (AUD16B_pushed_ret_join and its _pop pin); frame_walk keeps
      the depths it lost past a call through a pointer and takes `ret N` there only where all are 0, and a direct
      callee with no pop gives none (AUD16B_sp16). Kept as before, for the maintainer: offsetmatch's caller of a
      callee whose walk meets a path it cannot follow (a switch table, a trap, its cap, a call into its own cycle)
      takes its depth as not known; `OFFSETMATCH_CALLEE_LOST=1` makes it lost, which costs Action_PlayCutscene
      0x440220 (R6: its callees' chain ends in get_tok(1)'s switch 0x56ca30, `jmp dword ptr [edx*4 + 0x56ccb4]`). A
      tail call through a pointer (`jmp dword ptr [eax + 0x28]`, CutSceneManager::FadeOut's) is a call through a
      pointer, the assumption's case (`OFFSETMATCH_TAIL_LOST=1`: not).
    - **SE, a store to fs:[0] refused** in every walk of both tools (any fs: write whose bytes may cover offset 0):
      relocsafe's decode gives it unknown flow, offsetmatch's callee_pop_balanced no pop. dfequiv's check of a C++ EH
      registration (a verified stub, no try blocks) is not mirrored: relocsafe's walk does not follow the values
      pushed. It costs nothing counted: relocsafe now refuses CapsuleGeom::Clone 0x5aa7f0, which dfequiv proves.
    - **Count: 6417 of 6808** (6416 before; none lost, the counted list a superset of the base's). Won:
      instNuGCutCamSysUpdate 0x5608a0, by dfequiv, the case unit rs8 described: with the scope, both copies of
      NuAnimCurve2CalcValEx (0x5473e0, ours 0x564030) give no pop past their recursive calls, so both copies of
      their caller NuGCutLocatorCalcMtx (0x55e0c0, ours 0x559860) give no pop and no register preserved, and the
      call's ebp is the callee's result on both sides alike (before, ours' kept all four and the original's none at
      one exit); checked by hand: the call sites are the same instructions. relocsafe now refuses CapsuleGeom::Clone
      0x5aa7f0 (SE), which dfequiv proves. With `OFFSETMATCH_CALLEE_LOST=1` 6416 (Action_PlayCutscene lost); with
      `RELOCSAFE_RET_STFREE=1` 6416 (DynoTri::RayCast lost; relocsafe then refuses eight more, which dfequiv proves).
    - **Checks.** `tools/relocsafe_test.py` 563 of 563, and with each `RELOCSAFE_*` and `OFFSETMATCH_*` switch no
      failure and no unexpected pass (50 runs); dfequiv_audit_test and dfequiv_nocap_test (by default,
      `--no-callee-saved`, `--mutants`) and every selftest dfequiv.py lists but lincross the same as unit rs8's, line
      for line, but `--exact-aligned`: the same 148 of 315 proven, four unproven functions giving another reason (their
      callee NuGCutLocatorCalcMtx's facts under the scope); every mutant runner of the earlier rounds catches what it
      caught, and unit rs9's 36 mutants are caught (four of them unit rs8's whose lines the rewrite of
      callee_pop_balanced and om_kind replaced; the cases whose rule ESP_SCOPE or the listing check would hide run
      with it off, so a mutant of the older rule still fails them); `tools/gate.py --same-exe --syntax64` passes.
  - **Unit rs10 (2026-12-31): the maintainer's decisions 173 and 174 on unit rs9's questions** (offsetmatch.py "Unit
    rs10"; relocsafe.py "The maintainer's decisions 173 and 174"). Decision 173: a readable callee that
    callee_pop_balanced's walk cannot follow (a switch table, a trap, its cap, a call into its own cycle) gives its
    callers no pop (`OFFSETMATCH_CALLEE_LOST` on, `OFFSETMATCH_NO_CALLEE_LOST=1` as before): 6417 to 6416,
    Action_PlayCutscene 0x440220 lost (R6). To win it back the walk follows a switch's dispatch where its guard
    dominates it, as jt_single proves a callee's: `cmp R, K` whose flags reach a `ja` falling through towards the
    dispatch, R unchanged between (only loads, pushes, pops and x87 moves that write no part of R pass: MSVC schedules
    them there, 0x5514d0, 0x5473e0), or the two-level form's byte table; the tables read from sections not written,
    every entry in the function's own code (from its entry to the table) in read-only code, and walked
    (`OFFSETMATCH_NO_TABLES=1`: off). It follows get_tok's table (0x56ca30, ten entries) and the others on
    Action_PlayCutscene's callees' paths, but wins nothing counted: the same callees reach
    `__security_check_cookie` 0x5b4c97, whose failure path ends in a trap (int3 after its call to exit the process),
    and the expression parser 0x56ce00 -> 0x56cdb0 -> 0x56cd30 is a cycle of calls, both no-pop cases of the
    decision (6416). RS10_jt_* (a bounded table followed, the two-level and scheduled forms, a table in .rdata;
    refused: a guard that does not dominate, a register or the flags changed between, a signed or taken-edge guard,
    another index, an entry below the function or past its table or outside code, a written table or byte table, a
    bound past the table, a byte past it, differing rets) and RS10_callee_lost_trap pin it. relocsafe's frame_walk
    needs no change: it follows a dispatch by jump_table (the Assumptions' P) and already gives no pop past a direct
    callee whose walk fails. Decision 174: at a ret, the caller reads no x87 register the function freed (only st0
    if it returns a float), the return side of decision 167's convention; `RELOCSAFE_RET_STFREE` stays off. The
    integrator's reading of rs9's other point: a tail jump through a pointer at the entry depth is code the check
    cannot read, inside the assumption's scope. Open, for the maintainer (measured with a scratch patch, not
    committed): a trap as the end of its path alone changes nothing; with a call into the walk's own cycle taken as
    the assumption's case too (an upper bound of a proof by induction over the cycle) Action_PlayCutscene is back and
    nothing else changes (6417). **Count: 6416 of 6808** (6417 before: Action_PlayCutscene; nothing else changed, the
    relocsafe and fragment lists the same). **Checks:** relocsafe_test.py 589 of 589, and no failure and no
    unexpected pass under any `RELOCSAFE_*` or `OFFSETMATCH_*` switch (52 runs); dfequiv_audit_test and
    dfequiv_nocap_test (by default, `--no-callee-saved`, `--mutants`) and every selftest but lincross the same as unit
    rs9's, line for line; every earlier mutant runner gives unit rs9's verdicts, and unit rs10's 25 mutants are caught
    but two equivalent ones (a segment write, which om_kind refuses as privileged first; the entries' section, which
    decode_detail checks again); `tools/gate.py --same-exe --syntax64` passes, exact 6298; linkcheck and `scan64.py
    --check` pass.
  - **The audit aud17b, and unit rs11's fixes (2027-01-01)** (relocsafe.py "The audit aud17b's holes"; offsetmatch.py
    "Unit rs11"). The audit aud17b read relocsafe.py and offsetmatch.py after units rs9 and rs10 and found seven holes,
    each an expected failure in relocsafe_test.py: a listing whose last jcc or fall leaves past its end
    (AUD17B_end_jcc_loop, AUD17B_exact_fall_past_end), padding a computed jump may land on (AUD17B_pad_computed_jump), a
    tail jump through the function's own return address read as a tail call (AUD17B_om_tail_ret_slot), ebp's depth kept
    across a callee that moves ebp (AUD17B_om_bp_callee, AUD17B_om_bp_lost_callee), and a reorder that changes the x87
    instruction pointer a callee's fnstenv stores (AUD17B_fip_order); and, taken under the assumption, a callee through
    a pointer whose caller pushes its return address again after the call (AUD17B_opaque_pushed_ret). Unit rs11 closed
    each family by one mechanism, the integrator's rulings: A, one rule for where control may go from a line (fall_to,
    Side.fall_idx, successors()), a fall past the last byte only onto a trap both sides hold; B, no padding exemption
    where a jump follows no table; C, a tail jump through a pointer only through an absolute `[X]`; D, ebp's depth
    forgotten past a direct callee whose frame walk does not show ebp preserved; E, a callee through a pointer pops no
    more than its caller pushed (intervals in frame_walk's mark and offsetmatch's depths; MSVC's `push esi; call [p];
    pop esi; ret N` keeps its pop); F, the x87 instruction pointer, segment and opcode a cell (fip), compared by place
    where read (fip_why); and aud17b's minor points (a registration through fs:[0x18], a table's bytes only from a
    section not written and outside the import table, no range for an image with no section list). On unit rs10's point,
    resting on decisions 160 and 175: a trap ends its path in callee_pop_balanced, and a call cycle's pops are proved by
    induction (_cycle_root). Every switch: `RELOCSAFE_NO_ESP_BOUND`, `OFFSETMATCH_NO_ESP_BOUND`,
    `RELOCSAFE_NO_FIP_CHECK`, `OFFSETMATCH_NO_TRAP_END`, `OFFSETMATCH_NO_CYCLE_INDUCTION`; `RELOCSAFE_RET_FIP=1` (a ret
    reads fip) is off, the maintainer's decision pending: a caller that reads them after a ret is taken not to exist
    (Assumptions); with the switch on, 17 counted functions are lost (6399; Creature::EvalAnimRoot, Rahkshi_, Lerahk_
    and Vorahk_AttackOpponent, GUI_DrawMaskBar, GUI_DrawGoldCanChris, xCutscene, LevelManager::ProcessFaceOn3D,
    RadarManager::AddBlip, TerrainCharacter::SetRadius, GUIWindow::OnActivate and OnDeactivate, SphereGeom::SphereCast,
    DynoTri::RayCast, GetManifoldEllipseEllipse, CompoundGeom::UpdateMinMax and the HingeJoint constructor), each a ret
    a callee's x87 code reaches, whose place the check does not compare. Measured after A to D, after E and the trap and
    cycle, after F and at the end: **6416 of 6808** each time, the counted and fragment lists the same as before, the
    relocsafe list differing only by fip in the cells a rejection names and the SEH barrier's new wording; so none was
    left behind a switch, and no function was gained to check by hand. Action_PlayCutscene 0x440220 is not won back:
    with the trap and the cycle proved, its callees' walks meet C's, D's and E's refusals (the virtual tail calls `jmp
    dword ptr [edx + 0x2c]` at 0x41e81d and 0x41e884; `__security_check_cookie` 0x5b4c97, whose frame walk fails on its
    SEH failure path, before `leave` in /GS functions with an ebp frame, 0x5b85fe among them; a loop of virtual calls in
    0x572cd0 whose intervals grow past DEPTHS); with the three undone in a scratch probe it pops 0 on both sides.
    **Checks:** relocsafe_test.py 653 of 653, and no failure and no unexpected pass under any `RELOCSAFE_*` or
    `OFFSETMATCH_*` switch (53 runs; aud17b's pins now follow their switches, and with `RELOCSAFE_RET_FIP=1` the ten
    cases whose rets that reading refuses are expected failures); dfequiv_audit_test and dfequiv_nocap_test (by default,
    `--no-callee-saved`, `--mutants`) and every selftest but lincross the same as unit rs10's, line for line; every
    earlier mutant runner gives unit rs10's verdicts but where unit rs11's rewrites moved a mutant's anchor (19 mutants
    of rmut_rs9, rmut_rs10, rmut_rs7 and rmut_aud17b, rmut_rs9's #11 and #33 the same, which a new runner makes again on
    the new code, 18: all caught) or a newer rule refused a case first (rmut_rs4's #2, rmut_rs8's #20, rmut_rs9's #29,
    rmut_rs10's #0: their cases now run with it off or take a form it does not refuse, and each is caught); unit rs11's
    24 mutants are caught; `tools/gate.py --same-exe --syntax64` passes, exact 6298; linkcheck and `scan64.py --check`
    pass.
  - **Decision 180, and unit rs12's place comparison (2027-01-01)** (relocsafe.py "Unit rs12"; decisions.md). The
    maintainer decided that a ret reads the x87 instruction pointer, segment and opcode (a caller's fnstenv after the
    call stores them): `RELOCSAFE_RET_FIP` on (`RELOCSAFE_NO_RET_FIP=1` for comparisons), rs11's assumption gone; it
    cost 17 (**6399**, rs11's list). Unit rs12 wins back what it soundly can by comparing the writer's place: fip_why
    takes a callee's x87 writer by callee_fip_places, the places that may reach the callee's rets (a writer's
    function, as reccmp pairs it by name, fn_pair and attach_functions; its offset there, inside the function's
    extent; its FOP bits), through nested callees (a path with no writer in a callee leaves what reached its call);
    not known for a call through a pointer, a cycle, an import, unknown flow, frstor or fldenv, or an unpaired
    function. The two sides agree only where both sets are equal and hold one place; a callee whose every path to a
    ret writes none keeps fip (`__security_check_cookie`, whose x87 code lies on its failure path, which ends in a
    trap). rs11's rule had a hole: a jump that leaves the function read no fip, so a tail callee's read at its entry,
    or a caller's after its ret, passed (RS12_fip_tail_reads, RS12_fip_tail_other); an exit jump now reads what its
    tail callee reads and, with RET_FIP, what its callee leaves (one place on both sides, or the value at the jump
    where it writes none), and one through a pointer refuses. Measured: the base 6416 (rs11's lists, line for line),
    the flip 6399 (the counted list the same as rs11's with `RELOCSAFE_RET_FIP=1`), the place comparison **6403 of
    6808**: Creature::EvalAnimRoot 0x409880 (NuVecLerp's one fstp, 0x41 bytes in on both sides), xCutscene 0x46db70
    (`__security_check_cookie`, `cmp; jne; ret`, its failure path `call [import]; int3`), DynoTri::RayCast 0x5a1fd0
    (VuVec::operator+'s fstp 0x34 bytes in, then a 16-byte copy with no x87 code) and GetManifoldEllipseEllipse
    0x5a4a60 (its own fstp 0x160 bytes in, VuVec::operator-'s one place), each checked by hand with llvm-objdump; the
    fragment list the same, the exit-jump rule costing nothing. Still lost (13): a join in a callee (`_ftol2`'s three
    exits, 0x29, 0x47 and 0x6f bytes in, the same code on both sides: Rahkshi_, Lerahk_ and Vorahk_AttackOpponent;
    HingeJoint::ConnectBodies's two: the HingeJoint constructor), a path with no writer as well (GUIMaker::DrawBox:
    GUI_DrawMaskBar, GUI_DrawGoldCanChris; NuSpecialSetDrawMtx: LevelManager::ProcessFaceOn3D;
    RadarManager::AddBlipInternal: RadarManager::AddBlip), or a call through a pointer (TerrainCharacter::SetRadius
    through RigidBody::UpdateTransforms, GUIWindow::OnActivate and OnDeactivate through GUIWindow::OnEvent,
    SphereGeom::SphereCast, CompoundGeom::UpdateMinMax). For the maintainer's decision, `RELOCSAFE_FIP_PATHS=1` (off):
    a paired callee takes the same path on both sides, so its places are compared as a set and a path with no writer
    leaves what reached the call; on, **6410** (+7: Rahkshi_, Lerahk_ and Vorahk_AttackOpponent through `_ftol2`, byte
    for byte the same on both sides but not counted, a library function; the HingeJoint constructor, GUI_DrawMaskBar,
    GUI_DrawGoldCanChris and RadarManager::AddBlip through exact callees), the fragment list the same
    (LevelManager::ProcessFaceOn3D stays lost: its pairings fail on a moved branch, and the one that sinks its fld
    meets a place not known). Action_PlayCutscene's three blockers (C', D', E') are left: the one function needs all
    three, and the widening (E') must keep the intervals of pushes apart from those of calls through a pointer, or a
    loop that pushes would pass. **Checks:** relocsafe_test.py 690 of 690, and no failure and no unexpected pass under
    any `RELOCSAFE_*` or `OFFSETMATCH_*` switch (54 runs; the cases of other rules whose rets a callee's x87 code,
    reordered x87 lines or a line of unknown effect reach, or whose jump leaves to code not known, run with RET_FIP
    off, so their own rules stay pinned); dfequiv_audit_test and dfequiv_nocap_test (by default, `--no-callee-saved`,
    `--mutants`) and every selftest but lincross the same as unit rs11's, line for line; every earlier mutant runner
    gives unit rs11's verdicts, but rmut_port's #1 now caught (RS5_lenient_noret_args, a new pin); the 30 mutants of
    the earlier runners whose anchors had moved, ported to the current code (31, one split in two): 28 caught, and
    three not: rmut_rs2's #3 (the loop's escape, redundant, as the test file says), rmut_aud13b's #7 (a partial
    write's rule inside a callee, which F5's lenient walk masks by default) and rmut_rs5's #9 (no form found puts a
    frame address in an argument slot without escaping it first); unit rs12's 22 mutants (py/rmut_rs12.py: the place
    comparison, the exit jumps, the ret's read, FIP_PATHS) 20 caught, the two left equivalent (a callee's jump to an
    import, which the walk's end of a path through a pointer refuses too; an original exit jump paired with no line,
    which a one-to-one pairing never leaves); `tools/gate.py --same-exe --syntax64` passes, exact 6298; linkcheck and
    `scan64.py --check` pass.
  - **The audit aud18b, and unit rs13's fixes (2027-01-01)** (relocsafe.py "The audit aud18b's holes"; offsetmatch.py
    "Unit rs13"; decisions.md). The audit aud18b read relocsafe.py and offsetmatch.py after units rs11 and rs12 and
    found four holes, each an expected failure in relocsafe_test.py: a call cycle's answer resting on a hypothesis its
    owner's walk never checked, so that it depended on which function was asked first (AUD18B_om_cycle_unconfirmed); a
    walk in progress leaving an opaque mark a caller took for code not read, and the root's stale mark never cleared
    (AUD18B_om_cycle_opaque); a trap that read no fip, though its handler is handed it (AUD18B_fip_trap,
    AUD18B_fip_callee_trap; under the assumption, a register renaming across a trap, AUD18B_trap_reg_rename); and a tail
    jump through a writable static that holds a copy of the return address (AUD18B_om_tail_global_ret_slot). Unit rs13
    closed each by construction, on the integrator's rulings. The cycles: a whole strongly connected component of the
    call graph at once (Tarjan's algorithm over each function's direct callees, _cpb_callees, whose walk goes on past
    every call); one hypothesis per member, every member walked under them; the answers kept only where every member
    confirms its own, else every member none; nothing recorded before the component's answers (RS13_om_cycle_orders
    asks every order of three cycles; RS13_om_rounds_spent and RS13_om_rounds_one_refuted pin the failure's cleanup,
    RS13_om_self_cycle a function that calls itself). The trap: its row in insn_cells reads every cell (every register
    and flag, the x87 state with fip and the registers it freed, xmm, the control words: decision 172's view of the
    handler), and fip_why, block_cells_why, callee_cell_reads and check_texts's liveness take it from there
    (RS13_trap_cells, RS13_trap_callee_cells, RS13_trap_stfree, RS13_trap_reg_swap; AUD18B_trap_reg_rename now a passing
    refusal). `jmp dword ptr [X]`: a tail call only where X..X+4 lies in a section not written (RS13_om_tail_data;
    _tail_pointer's segment test dropped as the prefix test implies it, which RS13_om_tail_gs pins alone). aud18b's
    notes: rs12's FIP_PATHS text rewritten after decision 184 (the set comparison, stricter than the decision needs,
    kept, and what it adds said); `_callee_keeps_ebp` reads `preserved` alone (empty where the walk failed);
    block_cells_why's fip read at a ret kept and said so (it never decides with FIP_CHECK on, and is the one check with
    `RELOCSAFE_NO_FIP_CHECK=1`); rs12's mutant #21 pinned by a direct call of fip_why (RS13_fip_exit_unpaired), #9
    equivalent (image_succ gives a jump to an import no successor). Measured on the base, after the cycles, after the
    trap, after all four and on the final code: **6410 of 6808** each time, the counted, fragment and relocsafe lists
    the same as the base's line for line (the trap's read changes no rejection's wording); no function gained, none left
    behind a switch. **Checks:** relocsafe_test.py 727 of 727, and no failure and no unexpected pass under any
    `RELOCSAFE_*` or `OFFSETMATCH_*` switch (55 runs); dfequiv_audit_test and dfequiv_nocap_test (by default,
    `--no-callee-saved`, `--mutants`) and every selftest but lincross the same as unit rs12's, line for line; every
    earlier mutant runner gives the base's verdicts (rmut_rs4's #2, rmut_rs11's #15, rmut_rs12's #0 and #17 to #20 and
    aud18b's #8 to #13 already caught there, against unit rs12's runs), but rmut_rs12's #21, now caught, and the 18
    mutants whose code unit rs13 rewrote (aud18b's #0, #1, #2, #4, #5, #6, rmut_rs11's #4, #5, #6, #17, #18, rmut_rs9's
    #14, rmut_rs10's #22, #23, #24, rmut_port11's #3 and #4, rmut_port12's #28): 15 ported to the new code
    (py/rmut_port13.py), 14 caught and one equivalent (a member whose rets differ taking the largest: its walk gives no
    pop, so the confirmation refuses), the other three on code removed (the cycle's root, the segment test, `fi.ok`);
    unit rs13's 19 mutants (py/rmut_rs13.py) 16 caught, three equivalent (a call outside the shape answered from the
    cache: the walks under hypotheses reach the calls the shape walk reached; the opaque mark's discard: each function
    is answered once; rs12's #9); `tools/gate.py --same-exe --syntax64` passes, exact 6298; linkcheck and `scan64.py
    --check` pass.
  - **The audit aud19b, and unit rs14's fixes (2027-01-01)** (relocsafe.py "Unit rs14"; offsetmatch.py
    callee_pop_balanced's scope notes; decisions.md). The audit aud19b read relocsafe.py and offsetmatch.py after unit
    rs13 and found, each an expected failure in relocsafe_test.py: a readable callee that writes its own return
    address's slot (`add dword ptr [esp], 3; ret`, directly or through a copy of esp), which both pop walks gave a pop
    and which a pair that only moved lines around its call passed (AUD19B_*_ret_slot_write, _copy, _ret_slot_skip*); a
    call through the return address's value taken for a call of a function inside E's bound (AUD19B_*_call_ret_slot*);
    a callee's trap that read no register (AUD19B_*_trap_reg_rename); and the written assumption that the x87
    condition codes do not live across a call or ret (AUD19B_trap_fsw, _ret_fsw, _callee_fsw). Unit rs14 closed each
    by construction, on the integrator's rulings. A and B: both walks track the return address as a value in its slot,
    through esp and every copy (frame_walk's RA and RAD, its RA_SLOT mark where esp is lost past a call through a
    pointer; offsetmatch's _ra_step and _ra_join); a ret where the slot may hold another value, a transfer through the
    value, or a store of it a walk does not follow makes the return not known (no pop); ret_known asks every member of
    a call cycle, and offsetmatch's walk where the frame walk fails, read a switch table past its end (0x5473e0's
    first table, the audit's false positive, now bounded by its guard) or has a ret where it lost esp in code it reads
    (a direct callee whose pop it does not have: `call H; ret` with H `pushfd; popfd; ret 4` returns through its
    caller's argument; RS14_rs_ret_esp_lost, RS14_rs_ret_esp_ambiguous; unit rs14 found this hole in its own first
    rule, with the mark RA_BELOW, which the call that set it dropped, removed; this rule is `RELOCSAFE_RET_ESP=1`, off
    for its cost, below); check_texts refuses a pair that calls a callee whose return is not known, before its early
    return (RS14_ret_*, RS14_om_*, RS14_rs_*; the write back `pop ecx; ...; push ecx; ret` and a read that only copies
    the value stay allowed). C: callee_live_in and _live_graph take every register at a trap (is_trap the one source;
    RS14_live_trap). The status word: a trap and a ret read it (RET_FSW), a direct callee reads it where its code does
    and passes it through where its code does not write it (X87's call_sw), after a callee the check cannot read it is
    that callee's result; x87_block_same's end check asks whether it is read after the block (RS14_callee_fsw_*,
    RS14_block_end_compare). The notes: the walks' caches keyed by the image object (not id(image)); E's text and
    rs13's note on a walk's rets corrected. Measured (progress.py --no-write --list) on the base, after C and the
    status word, and on the final code (both switches below off): **6410 of 6808** each time, the counted and fragment
    lists the same as the base's. relocsafe refuses 14 more (163), each counted by dfequiv (49): aud19b's ten, whose
    ret reads the status word the two orders leave (Creature::UpdateHitTargets, VuVecDotXZNormFirst, VuVecSplinePoint,
    VuMtxRotateX, DebrisTransformPoint, NuMtxAlignY, NuVecCross, NuPlnLine3, RigidMass::SetTransform,
    RigidMass::GetTransform), three through the same read in the fld pattern's check (GUI_GetNewAchievementAlpha,
    GUI_GetNewCanisterAlpha, GUI_GetNewGoldCanisterAlpha) and NuLineLineIntersect through a direct callee that reads
    it. dfequiv compares no x87 status word at a ret (its ret: the registers, the x87 stack, the flags, esp), so these
    count on its proof without it (for the maintainer). A and B cost nothing but two rules, each behind a switch, off.
    The rule for a direct callee that neither walk follows (finfo fails, offsetmatch's walk gives no pop),
    `RELOCSAFE_RET_UNREAD=1`: on, it costs xCutscene 0x46db70 (6409) and moves CutSceneManager::AddCutsceneInfo to
    dfequiv, both through __security_check_cookie, whose failure path tail-jumps into a function that calls
    __SEH_prolog; off, such a callee is taken to return through its own return address, as code the check cannot read
    is, unless offsetmatch's walk finds its return address written, moved or transferred through. The rule for a ret
    at an esp lost in code read (`RELOCSAFE_RET_ESP=1`) costs the same function by the same path: _exit's stub
    0x5b57e4 rets at an esp lost past doexit 0x5b5710, which calls __SEH_prolog, so neither walk has its pop; the mark
    ESP_UNREAD (a ret past callees neither walk follows taken as before, RET_UNREAD's case: RS14_rs_ret_esp_unread, an
    ASSUMES case) does not cover it, doexit's own walk succeeding; off, such a ret is taken home where the slot holds
    the return address, rs14's first rule (measured: 6409 on, 6410 off). **Checks:** relocsafe_test.py 793 of 799 (the
    six expected failures are the switches' holes: RELOCSAFE_RET_UNREAD's, RS14_ret_unknown_trap and _jmp_ptr, and
    RELOCSAFE_RET_ESP's, RS14_rs_ret_esp_lost, _ambiguous, _unread_and and the control _om, which pass with them on),
    and no failure and no unexpected pass under any `RELOCSAFE_*` or `OFFSETMATCH_*` switch (60 runs); each new case
    fails on the code without its fix, its controls holding; dfequiv_audit_test and dfequiv_nocap_test (by default,
    `--no-callee-saved`, `--mutants`) and every selftest but lincross the same as unit rs13's, line for line; every
    earlier mutant runner gives unit rs13's verdicts but for mutants the new rules mask or whose code they rewrote:
    rmut_rs11's #7 and #9 and rmut_aud17b's #16 (E's bound, whose cases the return address's tracking now refuses too:
    past a call through a pointer `push dword ptr [esp]` may write the slot) and rmut9's #26 (FA: the ret's read of
    the status word refuses RS2_fa_x87_test_ah_pushfd too), caught again by pins that run those cases without the new
    rules (RS14_pin_*, RS2_fa_x87_test_ah_pushfd with RET_FSW off); rmut_rs3's #11, rmut_rs10's #2, rmut_rs5's #20 and
    rmut_port13's #9 ported to the new code and caught; rmut_rs4's #20 on code the ruling removed (a ret ending the
    condition codes). Unit rs14's own 47 mutants (py/rmut_rs14.py, RELOCSAFE_RET_ESP=1 for its own): 41 caught, 6 not,
    each explained: equivalent, a trap that reads every register taken for a ret by callee_overwrites, a callee's
    status word always passed through (its result keeps its input), a jump through the return address allowed (such a
    jump has no successor: the walk fails), returns_home ignoring _RA_WHY (a why gives no pop) and RET_ESP's wild
    exits taken home (a wild write is itself a lost esp); and RET_ESP's fallback taken over ra_bad, which
    offsetmatch's walk refuses too by default (caught with OFFSETMATCH_ESP_ASSUMED=1, RS14_rs_caller_home);
    `tools/gate.py --same-exe --syntax64` passes, exact 6298; linkcheck and `scan64.py --check` pass.
  - **The audit aud20b, and unit rs15's fixes (2027-01-01)** (relocsafe.py "Unit rs15"; offsetmatch.py "Unit rs15";
    decisions.md). The audit aud20b read relocsafe.py and offsetmatch.py after unit rs14 and decision 188 and found 8
    kinds of hole, 25 expected failures in relocsafe_test.py (AUD20B_*, each with a control): a string instruction
    through a register holding a copy of esp, over the return address's slot (S); offsetmatch's stores that capstone
    marks as reads (cmpxchg, cmpxchg8b, the rotates to memory, setcc, the SSE stores) and its segment-prefixed stores
    (W); a copy of a part of a register taken for the whole's (P); ebx, esi, edi and ebp taken as kept across any direct
    callee (K); offsetmatch's verdict replacing the frame walk's own finding (T); the return address rebuilt through the
    flags and called (F); x87_block_same's and block_cells_why's end checks reading the line after a jump that ends the
    block, not its target (X, since unit rs4); and es: and cs: overrides taken for frame objects only (E). Most came
    from the two walks each having its own partial idea of what an instruction reads and writes, so unit rs15 closed
    them by construction, on the integrator's rulings: one table (decode()'s rows, the SDM's reading) that both walks
    read for every instruction (offsetmatch.table_insn: its `_ra_step`, and its pop walk's row-less refusal and esp and
    ebp steps; an instruction with no row refuses in both walks), and one placing function, relocsafe.place(), for every
    memory access of both (base, index, displacement, size; es:, ds:, ss:, cs: flat, gs: refused, fs: the TIB as
    decision 162 has it; a register holding a copy of esp or a frame address; a string instruction through its own
    register, a repeated one from its start up, ecx elements where the walk knows the count, DF clear by decision 157
    where no std or popfd of the walked code may set it; a part of a register no copy of the whole). T: offsetmatch's
    verdict settles only what the frame walk could not judge (an exit where it lost esp; a node past a table's end that
    offsetmatch's guarded walk never reaches), never what it found (ra_bad, an exit not home). F: the return address is
    followed through the flags, taint cells since decision 166 (both walks: RA_FLAGS; `_ra_step`'s docstring corrected).
    K: offsetmatch keeps a direct callee's callee-saved registers only where that callee's own walk shows them
    preserved; a call through a pointer and an import keep the convention. X: dead_after starts at the successors of its
    line (successors(), the one answer to "what may run next"). The audit's notes: `_acc_ra`, the saved-slot exemption
    and `_ra_step` now say what the code does. Unit rs15's own findings on the way: checking the table against the SDM
    for every instruction either image's code contains (a scan of both images: 505948 and 504551 instructions, 373
    forms, all on a row but the SEH registration `mov fs:[0], eax`, refused by design) found leave's load of [ebp]
    missing from its row (`push dword ptr [esp]; mov ebp, esp; leave; call ebp` was home in both walks, the base too:
    RS15_leave_ra); K's question to the frame walk reentered offsetmatch's pop walk on the same image, whose nested
    Tarjan answered a component's members alone (guards: a question from inside a component's walk gets no answer, and K
    asks only a callee already answered: RS15_om_reentry); `mov esp, ebp` crashed the rewritten `_ra_step` on the first
    measure (fixed). The switch matrix (ruling 6): RS14_rs_ret_esp_unread_and and RS5_live_import_thunk now expect
    decision 188's defaults, with the other cases whose verdicts depend on a switch. Measured (progress.py --no-write
    --list) on the base and after each structural step (S/E/X, the table and the placing in offsetmatch, T, the row-less
    refusal and the guards, leave's row, the pop walk's esp and ebp steps from the row): **6409 of 6808** each time, the
    counted, fragment and relocsafe lists identical to the base's (relocsafe does not prove 165; dfequiv counts 50 of
    them). **Checks:** relocsafe_test.py 998 of 998 (146 new RS15_* cases, 99 of them one per row kind of the table,
    _RS15_ROWS; the 25 AUD20B cases off the expected failures, each failing on the code without its fix), and no failure
    and no unexpected pass under any `RELOCSAFE_*` or `OFFSETMATCH_*` switch (64 runs); dfequiv_audit_test and
    dfequiv_nocap_test (by default, `--no-callee-saved`, `--mutants`) and every selftest but lincross the same as unit
    rs14's, line for line; every earlier mutant runner (26) gives unit rs14's verdicts but for mutants on code unit rs15
    rewrote (rmut_aud14b's #14, the same as rmut_rs8's #27, rmut_rs2's #33, rmut_rs9's #9: ported and caught) and those
    the table's refusals now mask (rmut_port11's #7 and #8, rmut_rs9's #10, rmut_rs13's #10: caught by pins that run
    their cases with the refusals off, RS15_pin_*_rows_off), and rmut_rs13's #3 caught (unit rs14's run: no output);
    aud20b's runner (33 mutants): 22 caught, 3 equivalent (#15, RA_SLOT over a push with esp lost: reached only with the
    mark at or below the entry, or past a callee that leaves the ret not home; #21 and #24, the status word's: no x87
    line crosses a call, and a ret reads it first), 8 on code the table and place() replaced, ported and caught;
    rmut_rs14 (47): 26 caught, 10 as unit rs14 and the audit explained them, 11 ported and caught; unit rs15's own 56
    (rmut_rs15.py: the new code and the ports): 49 caught, 4 equivalent (ECX_COUNT past a call: the call rule drops it;
    gs: flat: decode's catch-all refuses it; a part's copy in offsetmatch: a key no rule reads; the row's part write of
    esp: capstone names it too), 3 with no case found (pushfd's slot value, K asking a member of the walk's own cycle,
    the `mov esp, ebp` crash); `tools/gate.py --same-exe --syntax64` passes, exact 6298; linkcheck and `scan64.py
    --check` pass.
  - **Unit aud9a (2026-12-30): unit fx6's round audited.** Unit aud9a audited fx6's NOCAP and OWN_ESP fixes
    (worker/aud9a, f7804cc4), adding cases only: sixteen counterexamples PROVEN whose two sides differ concretely
    (AUD9A_OPEN in tools/dfequiv_nocap_test.py), one more with TIB_STRICT off (AUD9A_NO_STRICT) and a pin of
    OE_FRAME0's upper bound on an aligned base. Most were an instruction whose effects the value flow modelled in
    part: lfs and lgs making fs: flat, a 0x67 prefix on stosd, maskmovdqu and fxsave writing fewer bytes than taken,
    xlatb's implicit read of the TIB. The rest were the flow's own bookkeeping: offsets not taken mod 2^32, OE_UP and
    OE_TIBP decaying a level up, the fs: cells after a partial store or one with a base register, the cells below esp
    kept across a call, a nested callee's store into its argument cell, the /GS epilogue's rule (not monotone), the
    string branch's and load_at's reads. Its points: OE_KERNEL accepted many privileged instructions (unit fx6's
    text said they were refused), and a fault in a callee hands the SEH handlers its esp, as `int 0x2e` does.
  - **Unit fx7 (2026-12-31): aud9a's holes closed, a callee's instructions on one table.** The orders made the
    round's main fix structural. OE_TABLE: in a callee the value flow reads (OWN_ESP's F4 and _oe_flow, NOCAP's
    callee analysis) every instruction must be on OE_FORMS, one explicit table of mnemonics and operand forms whose
    every effect the flow models (each register and memory operand read and written, explicit and implicit, at its
    true size), with its prefix rules. Any other instruction, form or prefix is refused, so an effect the flow does
    not model is a refusal, not a hole. The table holds the 441 forms the counted functions' callees use. The flow's
    own checks stay, pinned with the table off: OE_KERNEL holds what aud9a found accepted, every segment load and
    every control or debug register is refused, F4 refuses 0x67 and 0x66 on a stack operation, call, ret or jump,
    xlatb's load is followed, and the partial writers are weak stores. FAULT_ESP: a callee whose division (#DE) or
    SSE arithmetic may fault is refused (SSE exceptions are not assumed masked; the privileged faults are the
    table's). COOKIE_EXACT, aud9a's option b: the /GS epilogue gives the secret back only where its register must
    hold exactly the prologue's value, so the rule no longer rests on what the check function does on a mismatch.
    The rest of AUD9A_OPEN: offsets mod 2^32; OE_UP and OE_TIBP keep their kind a level up; the fs: cells on the
    TIB's 4-byte fields; a call makes the cells below the caller's esp stale and applies its callee's writes to its
    argument cells (oe_summary's fifth); the string branch's and load_at's reads from the TIB and from esp at an
    offset not known. Three more holes on the merge, found on the way: N_may_join_store (a store through a pointer
    that holds a frame address on one path only; a value set has no "no address" element, so the join dropped the
    clean path: such a store now stores no address and writes weakly), N_arg_byte_tail (the argument writes of a
    callee reached by a tail jump) and N_unknown_offset_byte (a clean store at a depth not known onto a cell holding
    an address). Measured with `progress.py --no-write --list`: 6516 of 6808 after the merge, after the table and the
    first fixes (2021e995) and with every fix (98119fe2), the lists, .relocsafe and .fragments identical to rs2's:
    every fix free, so all are on (`--no-oe-table`, `--no-fault-esp`, `--no-cookie-exact`, or DFEQUIV_NO_OE_TABLE,
    DFEQUIV_NO_FAULT_ESP, DFEQUIV_NO_COOKIE_EXACT, turn them off for comparisons), and no new assumption about
    faults was asked for (decisions.md). Unit aud10a's audit showed that FAULT_ESP's argument did rest on one more,
    no #DB and no #AC, which the maintainer accepted (decision 160), and that it missed one fault, the #GP of an SSE
    operand that must be aligned (unit fx8, below). The argument is in dfequiv.py's "A callee's own esp", unit fx7.
  - **Checks (unit fx7):** tools/dfequiv_nocap_test.py 356/410, 54 expected failures (the controls the table
    costs, OE_TABLE_COST, and FAULT_ESP's, among them), exit 0 in the default and every `--no-*` mode and
    combination run (22 runs), `--mutants` 100/100; its refusal pins (FX7_REFUSE: 16-bit transfers, privileged
    instructions, a division that may fault, which no concrete pair can show) pass with the table and without. Text
    mutants, each check taken out alone, run with `python3 -B` and no `__pycache__`, in the default mode and again
    with `--no-oe-table` where the table refuses first: unit fx7's own 29 all caught but three, each with a reason
    (the kill of COOKIE_EXACT's mark at a call's result registers, which cookie_xors makes unreachable; the table's
    prefix rules, which F4's 0x66 check shadows and the refusal pins catch with it out; NOCAP's explicit refusal of
    oe_kernel's instructions, which Exec refuses itself); unit fx6's 63 (its texts re-pointed at the code as it
    stands) all but rd()'s model of a part of esp (unreached, as fx6 found) and _oe_flow's oe_kernel check (F4's
    refuses first); unit aud7a's 22 all but _NC_ACTIVE and oe_regs' mul/div (as unit aud7a found) and the nested
    store into a caller's frame, which the argument writes (argw) now carry up so the caller refuses at its ret.
    tools/dfequiv_audit_test.py 151/151 (`--mutants` 70/70, `--no-callee-saved` 143/152), tools/relocsafe_test.py
    254/254. The selftests `dfequiv.py --help` lists against rs2's outputs: all exit 0, sixteen identical;
    `--selftest-cookie 3` differs in its third group (exact functions with synthetic argument reads at the entry):
    one moved read is now under "a pointer to the arguments may exist" (UNPROVEN, as expected there) where it was
    under "no pointer" (PROVEN), as FAULT_ESP refuses a callee of its function; with `DFEQUIV_NO_FAULT_ESP=1` the
    output is rs2's. `--selftest-lincross` was stopped unfinished, /home/dev having fallen under the units' 5 GB
    floor (filled by other projects). `tools/gate.py --same-exe --syntax64`: GATE PASS (exact 6298, .text and .data the same, the
    64-bit count 39); tools/linkcheck.py and `tools/scan64.py --check` pass.
  - **Unit aud10a (2026-12-31): unit fx7's round audited.** Unit aud10a audited fx7's table and fixes
    (worker/aud10a), adding cases only: four counterexamples PROVEN whose two sides differ concretely (AUD10A_OPEN in
    tools/dfequiv_nocap_test.py), from two root causes, and three refusal pins (AUD10A_REFUSE). The TIB's self pointer
    across a call (N_tib_self_stale, N_tib_self_stale_store, N_tib_self_given): a load of fs:[0x18] is the TIB's
    address on every path while the function has not stored there, but a callee's clean store there did not come
    back to its caller, nor a caller's clean store down to its callee. A frame pointer across a direct call
    (N_ebp_callee_ret): Func.depths kept ebp's depth across every call, so F4's check of a write over the return
    address through ebp took the depth a callee that moved ebp had broken, and the flow, which knew, left that cell
    to F4; a variant with `leave` or `mov esp, ebp` after such a callee was named, not built. AUD10A_REFUSE: movaps,
    andps and the rest of the legacy SSE forms with a 16-byte memory operand raise #GP when it is not aligned, which
    FAULT_ESP did not take. Its points on the arguments: the table is not applied to the function proved (Exec and
    preesc_guard read it) and saved_kept reads callees through relocsafe's walk; the x87 masks concern callers only;
    callee_wrote's branch for an argument write at an offset not known (its argw_none mutant) looked unreachable;
    "no handler is entered at a point other than a call" needs no #DB and no #AC (decision 160).
  - **Unit fx8 (2026-12-31): aud10a's holes closed as families.** CALL_EBP: ebp's depth survives a direct call only
    where saved_kept shows the callee keeps ebp, in Func.depths and in jt_stack_check (a pop is no longer shown through
    such a restore); the value flow checks its own return address cell too, and refuses esp restored from ebp (`leave`,
    `mov esp, ebp`, `lea esp, [ebp+k]`) where its model of ebp is not the frame pointer at the depth the stack depths
    take (aud10a's variant, built as N_ebp_callee_leave and N_ebp_callee_mov_esp: refused on the base by saved_kept's
    check of a callee that sets ebp, holes with CALLEE_SAVED off, now closed there too). The other places that keep a
    register across a call were checked: oe_min_depth and F4 take ebp's depth from Func.depths, Exec's registers are
    CALLEE_SAVED's, the flow takes all from the callee's summary. TIB_GIVEN: a caller hands its callee every fs: cell it
    knows, clean ones too; a callee's summary gives back every fs: cell its exits may leave (oe_summary's sixth
    element), taken at the call or tail jump; a tail jump's exit is checked as a ret's; a callee of the function proved,
    whose caller follows no fs: cell, may leave no store at fs:[0x18] or at a displacement not known. New cases:
    N_tib_clean_given and N_tib_clean_tail (a clean fs:[0] a callee or its tail-called target leaves holding the stack's
    base), N_tib_self_stale_tail, N_tib_tail_leaves, N_tib_self_sibling (a callee of the function proved leaves
    fs:[0x18] for the next one). The other state the flow keeps outside the frame across a call (registers, constants,
    must and cookie marks, cells below and above esp, flags, DF, x87 and xmm) was checked for the same gap; none.
    FAULT_ALIGN: a legacy SSE instruction with a 16-byte memory operand but the unaligned moves, fxsave, fxrstor and
    xsave's kin may fault (oe_align_fault), so FAULT_ESP refuses such a callee; END_ALIGN: such an instruction may end
    the execution (ins_may_end; NEVER_ENDS had listed the moves under the no-fault assumption). Decision 160 is written
    into dfequiv's assumptions and FAULT_ESP's argument; aud10a's corrections to the arguments are in its docstring,
    with callee_wrote's None branch shown unreachable with OE_RET and the stack checks on. Measured with `progress.py
    --no-write --list`: 6516 of 6808 on the base (aud10a's 081836ee), after CALL_EBP and the flow's checks (1b244c92),
    with every fix (771fb036) and after the pins and a precision fix in tib_left (4afa17cd: an OE_UP that comes back
    from a callee's summary is what the field held), the lists, .relocsafe and .fragments identical to the base's and to
    unit fx7's: every fix free, so all are on and no decision was needed. Switches for comparisons: `--no-call-ebp`,
    `--no-tib-given`, `--no-fault-align`, `--no-end-align` (DFEQUIV_NO_CALL_EBP, DFEQUIV_NO_TIB_GIVEN,
    DFEQUIV_NO_FAULT_ALIGN, DFEQUIV_NO_END_ALIGN).
  - **Checks (unit fx8):** tools/dfequiv_nocap_test.py 407/465, 58 expected failures, exit 0 in the default and every
    `--no-*` mode and combination run (35 runs, unit fx8's four switches and their pairs among them; the expected XPASS
    of unit fx7's runs only), `--mutants` 101/101 (one added: ebp's depth kept across every call); its refusal pins pass
    with the table and without, P_saved_kept_ebp among them (saved_kept, which CALL_EBP reads, shows nine ways of
    writing ebp, a 16-bit, conditional or exchanging one among them, and keeps a restored one). Text mutants, each check
    taken out alone, run with `python3 -B` and no `__pycache__` in the mode where it is the only guard: unit fx8's own
    19 all caught (two only after pins were added for them: N_tib_absent_join, the summary's join of a field one exit
    did not store, and N_tib_clean_tail_own, the clean cells handed to a tail-called target, the only guard with
    DEAD_FRAME off); unit fx7's 29 all but the three unit fx7 named (cookie_kill_reg, table_prefix, nc_kernel), its
    tib_base caught with `--no-tib-given` (TIB_GIVEN's refusal of a callee that stores at a displacement not known
    refuses N_tib_unknown_self first); unit fx6's 63 (re-pointed where unit fx8 changed the lines: the flow's return
    address check, the fs: cells' exit check and hand-down) all but sp_parts and kernel, as unit fx7 found, three of
    them caught only with `--no-oe-table --no-tib-given`; unit aud7a's 22 all but nc_active, mul_edx and nested_store,
    as unit fx7 found; unit aud10a's 10 all but argw_none (unreachable: dfequiv.py's docstring), tib_must_cond caught
    with `--no-tib-given`, tail_exits re-pointed (the exits carry the fs: cells now). tools/dfequiv_audit_test.py
    151/151 (`--mutants` 70/70, `--no-callee-saved` 143/152), tools/relocsafe_test.py 254/254. The selftests `dfequiv.py
    --help` lists against unit fx7's outputs: all exit 0, fifteen identical; `--selftest-calleestack` decodes 248
    callees where it decoded 273 (the 25: `mov esp, ebp` after a call to a callee saved_kept does not show keeping ebp,
    CALL_EBP) and `--exact-aligned` names one more callee's pop not shown in CreatureManager::Process's UNPROVEN, both
    with `DFEQUIV_NO_CALL_EBP=1` identical to unit fx7's. `--selftest-lincross` (2256 s, alone) identical to unit rs2's
    ("FAILED: 4", as there). `tools/gate.py --same-exe --syntax64`: GATE PASS (exact 6298, .text and .data the same, the
    64-bit count 39); tools/linkcheck.py and `tools/scan64.py --check` pass.
  - **Unit aud12a (2026-12-31): unit fx8's round audited.** Unit aud12a audited CALL_EBP, TIB_GIVEN, FAULT_ALIGN and
    END_ALIGN (worker/aud12a, off e05203fd), adding cases only: eight counterexamples PROVEN whose two sides differ
    concretely (AUD12A_OPEN in tools/dfequiv_nocap_test.py) from two root causes, three boundaries for the maintainer
    (AUD12A_ASSUMED) and two pins (AUD12A_EBP). The TIB's self pointer changed by a flat store (N_tib_self_flat,
    N_tib_self_flat_reg, N_tib_self_flat_callee, N_tib_self_flat_load, N_tib_self_flat_sibling): the flow's must at
    fs:[0x18] holds while no fs: store reached the field, but the field is ordinary memory, which a store through a
    clean pointer reaches in the function proved, the callee or a sibling; TIB_GIVEN follows fs: stores only. An
    address of the callers' frames left at fs:[0] (N_tib_up_left, N_tib_rec_left, N_tib_overlap_left): tib_left takes
    any OE_UP there for the record the callee found ("OE_UP at fs:[0] at its ret is the record it found restored"), a
    kind, not the value, so a callee may leave fs:[4] or fs:[0] minus a constant, the function proved's &L, which
    NOCAP's Exec reads back as clean. AUD12A_ASSUMED: the stack's base read through a flat pointer not made from fs:
    (N_teb_flat_base, N_teb_flat_base_load in a callee, where flat_tib gives only the cells the flow stored;
    A_teb_flat_base_self in the function proved, on the base too); the first root's five reach the TIB the same way.
    Checked and refused: CALL_EBP through a tail jump and a nested call (pinned), saved_kept on a writer or a wrong
    restore on one path, cycles and an indirect jump (not kept), an own esp in a global read back, an address carried
    through st0 or xmm0, a flat store over a callee's own record at fs:[0], an fs: store overlapping fs:[0x18], the
    cookie global, DF, gs:; FAULT_ALIGN against the SDM for every SSE form on the table (with the table on, nothing
    else on it faults but div, idiv and the SSE arithmetic, which oe_may_fault takes, and the x87 forms, masked).
    Its points on the arguments: Func.depths stops following ebp once esp's depth is not known (after `and esp`), so
    ebp's depth goes stale past a write or a call CALL_EBP drops (jt_stack_check refuses every restore from it, so no
    path using it returns); saved_kept takes every exit at any depth, which rests on "a function returns through its
    own return address" (the stack prover refuses such a callee where the flow reads it); oe_unmap_at's branch for a
    call at a depth not known is unreachable with the stack checks on, as argw's None (its mutants missed); "no x87 or
    xmm register holds an address" is the flow's refusal of fld and movss of a cell holding one, FDP apart; off the
    table oe_may_fault misses cvtps2pi with a memory source and ldmxcsr's #GP. Mutants: unit fx8's 19 caught; unit
    fx7's tib_at_mixed is missed with `--no-oe-table --no-tib-strict` (unit fx8's run caught it through a control,
    before 4afa17cd's tib_left precision fix): no case pins it.
  - **Unit fx9 (2026-12-31): aud12a's holes closed as families.** TIB_EXACT (the second root, fs: operands only): the
    value each 4-byte TIB field held at a function's entry is an element of its own (oe_fs), and only that element
    passes tib_left where a callee did not store, so a callee may leave a field only as it found it, not another
    address of the same kind. It closes N_tib_up_left, N_tib_rec_left and N_tib_overlap_left and the rest of the family
    unit fx9 found, each PROVEN on the base with its sides differing: N_tib_base_left (the stack's base left at fs:[0]),
    N_tib_base_left_tibp (the same through the TIB's address) and, with TIB_GIVEN off, N_tib_unknown_up_left (a store at
    a displacement not known). The other places where a kind stood for one value were checked (unit fx8's rule for an
    OE_UP a callee's summary brings back, fs:[0x18]'s value, must, the difference rule, COOKIE_EXACT's marks): no other.
    TIB_SELF (the first root, the orders' cheap fix): a load of fs:[0x18] is no longer a must, so a store through the
    address read there is weak, as a flat store the flow cannot place may have changed the self pointer. It closes the
    five N_tib_self_flat* and refuses unit aud10a's and unit fx8's stale self pointer cases with TIB_GIVEN off too. Off
    the table, the neighbours: a weak store through the TIB's address or at an fs: operand was a strong one
    (N_tib_maskmov_keeps, pin P_tib_weak_seg), an fs: or gs: segment on an implicit operand was taken as flat
    (N_tib_lods_fs, N_tib_maskmov_fs: refused now, as xlatb's is), and oe_may_fault missed the SSE faults with no xmm
    register operand (cvtps2pi and its kin, ldmxcsr, fxrstor's MXCSR) and ymm operands (OE_FAULT_NOXMM, pin
    P_may_fault). The maintainer's decision 162 (code reaches the TIB only through fs: operands and the self pointer
    read from fs:[0x18]) is in dfequiv's assumptions; the harness reports AUD12A_ASSUMED and N_teb_const_seh (with
    `--no-tib-self` the five flat stores too) as ASSUMES. TIB_STRICT's flat_tib is not needed under it and is kept: with
    it taken out the count is the same (6516, the lists identical). aud12a's points: tib_at's mix is pinned
    (P_tib_mixed_read); oe_unmap_at's branch for a depth not known is unreachable (such a call is refused while anything
    holds an address, so the callee's fs: cells come back with OE_UP's and the TIB's tags only) and pinned directly
    (P_unmap_at_unknown); FAULT_ALIGN's fxsave got a pin (P_fxsave_align), its fxrstor case being refused by
    OE_FAULT_NOXMM first; unit fx8's "no x87 or xmm register holds an address" now says what the flow does (it refuses
    any instruction it does not follow, fld and movss among them, that reads a register or a cell holding an address;
    FDP is followed on its own). Measured with `progress.py --no-write --list`: 6516 of 6808 on the base (aud12a's
    c94c48a8) and with every fix (the code of 8b9eb4f8), the lists, .relocsafe and .fragments identical: every fix
    free, so all are on (`--no-tib-exact`, `--no-tib-self`, DFEQUIV_NO_TIB_EXACT, DFEQUIV_NO_TIB_SELF for comparisons).
    Their cost in the harness: TIB_EXACT_COST (two controls whose callee leaves a field holding another field's value
    or a byte stored over it) and TIB_SELF_COST (ten controls whose callee stores a clean value at fs:[0] through the
    TIB's address, a weak store now).
  - **Checks (unit fx9):** tools/dfequiv_nocap_test.py 430/503, 73 expected failures, 3 ASSUMES (decision 162's),
    exit 0 in the default and every `--no-*` mode and combination run (42 runs, unit fx9's two switches and their pairs
    among them; the expected XPASS of unit fx7's runs only), `--mutants` 101/101; on the base 419/488. Text mutants,
    each check taken out alone, run with `python3 -B` and no `__pycache__` in the mode where it is the only guard: unit
    fx9's 18 all caught (P_tib_weak_seg added for the weak flag at an fs: operand, the one first missed); unit fx8's 19
    all caught, give_clean_call and give_clean_tail with `--no-tib-exact` too, apply_tail and top_self with
    `--no-tib-self` (TIB_EXACT and TIB_SELF refuse their cases first), align_any through P_fxsave_align (fxrstor's case
    is OE_FAULT_NOXMM's now); unit aud12a's: tib_left_up caught with `--no-tib-exact` (its rule is TIB_EXACT's off),
    unmap_at_none and unmap_at_any caught (P_unmap_at_unknown), flow_edep_none caught with `--no-callee-saved` as there;
    unit fx7's 29 all but cookie_kill_reg and table_prefix, as before (tib_base caught in the default mode now, tib_must
    with `--no-tib-self`, re-pointed); unit fx6's 63 all but sp_parts and kernel, as unit fx8 found (tibp_store
    re-pointed; tib_ret_absent with `--no-tib-exact`; the `--no-tib-strict` ones with `--no-oe-table --no-tib-given`,
    tib_ret_absent_ns with `--no-tib-exact` and tibp_store_mixed_ns with `--no-tib-self` too); unit aud7a's 22 all but
    nc_active, mul_edx and nested_store, as before (its tib_given, unit fx6's text, as unit fx6's); unit aud10a's 10 all
    but argw_none (unreachable) and tib_must_cond, as unit aud12a found (fault_* re-pointed at OE_FAULT_NOXMM's lines;
    tib_must_cond_ng caught with `--no-tib-self --no-tib-given`). tools/dfequiv_audit_test.py 151/151 (`--mutants`
    70/70, `--no-callee-saved` 143/152), tools/relocsafe_test.py 254/254, as unit fx8's. The selftests `dfequiv.py
    --help` lists but `--selftest-lincross`: all 17 exit 0, their outputs identical to unit fx8's. `tools/gate.py
    --same-exe --syntax64`: GATE PASS (exact 6298, .text and .data the same, the 64-bit count 39); tools/linkcheck.py
    and `tools/scan64.py --check` pass.
  - **Unit aud13a (2026-12-31): unit fx9's round audited.** Unit aud13a audited TIB_EXACT, d6350165's normalisations,
    the TIB's cells reached unseen, OE_FAULT_NOXMM and TIB_SELF (worker/aud13a, off 76aa1cc2), adding cases only: three
    counterexamples PROVEN whose two sides differ concretely, from one root (AUD13A_OPEN in
    tools/dfequiv_nocap_test.py), four open refusal pins from a second (AUD13A_REFUSE) and a pin (AUD13A_PINS). A rep
    string read through an address of the callers' frames: _oe_flow's seen() gives the kinds of the callee's own cells,
    the stale, the hole, the fs: cells through the TIB's address and the pointer's elements at OE_ANY, but no OE_UP,
    which load_at gives a load through such an address (TIB_STRICT's "its callers' cells"). Since TIB_EXACT a load of
    fs:[0] is oe_fs(0), at no OE_ANY, so `rep movsd` from the caller's SEH record copies the next record's address as
    clean, and a callee leaves it minus a constant, the function proved's &L, at fs:[0] (N_tib_up_rep, a CASE_MEM record
    chain in the Emu); through an index the element is at OE_ADD, which d6350165's oe_kind keeps (N_tib_up_add_rep:
    refused with fe7c32b8's oe_kind, so that normalisation told a case apart, though the root is seen()); returned in
    eax, with no fs: store, the copy is PROVEN only with TIB_EXACT (N_tib_up_rep_ret: refused with `--no-tib-exact`,
    fe7c32b8's own); oe_fs's docstring ("an OE_UP element at OE_ADD reads and is checked as at OE_ANY") does not hold
    for seen(). All three read a cell of the callers' frames through the SEH chain, as TIB_STRICT models it; the same
    read with a mov is refused (N_tib_up_load, the pin: no case pinned load_at's OE_UP, its load_up mutant was missed).
    A LOCK prefix before a REP prefix is not in capstone's prefix list (it keeps the last prefix of each group), so
    oe_form's prefixes, OE_FORMS's check and oe_may_fault see `lock rep movsd` as `rep movsd`, and `f0 f3` before addss,
    fld, jmp, call or lea as the bare instruction: the CPU raises #UD (R_lock_rep_movsd, R_lock_rep_stosb,
    R_lock_rep_mov, R_lock_repne_xor; dfequiv's whole proof reads such an instruction as capstone does). Checked and
    found sound: each TIB field the table reads, through a callee, a tail jump, a store in part, a weak one, one at a
    displacement not known and one through the self pointer (an exact element is the entry value, which a later change
    of the field does not touch; a store at a displacement not known makes every field's read a kind); d6350165's other
    two (diff_ok takes must registers, which hold no OE_UP or TIB element; the join with oe_tib_absent(None)); weak and
    strong stores (several targets, a pointer not in must, a rep with a count not known, TIB_SELF's); the fault list on
    the table against the SDM; known constants across calls and writes. Its points on the arguments: a stale value read
    whole is exact only while DEAD_STALE refuses every callee whose dead frame may hold a value (stale is never
    cleared): with `--no-dead-stale` a stale copy of fs:[0] that a callee overwrites in part reads back whole (two such
    pairs PROVEN, not added); off the table oe_may_fault misses AVX-512's vcvtss2usi, vcvttss2usi, vcvtsd2usi and
    vcvttsd2usi with a memory source, and fldcw, fldenv and frstor may unmask x87 exceptions (the docstring's "fldcw is
    off the table" holds with the table on only); a callee reading a cell of its callers' frames through its own esp
    above its arguments is PROVEN (the stack-arguments assumption, under which the SEH-chain read could be read too).
    Mutants, each check taken out alone, run with `python3 -B` and no `__pycache__` in the modes unit fx9 used: unit
    fx9's 17 all caught (mutate9.py holds 17; round 12's note says 18); unit fx8's and aud12a's, unit fx7's 29, unit
    fx6's 63, unit aud7a's 22 and unit aud10a's 10 with the same results as unit fx9's runs; unit aud13a's five:
    kind_fs_keep (oe_kind keeping a field's element) caught by P_tib_mixed_read, load_up (load_at's OE_UP) by
    N_tib_up_load only, and absent_w, left_any_tag and tib_at_none_exact missed, each equivalent (wr() and the ALU rule
    make a narrow read a kind anyway, no oe_fs element has a tag below OE_UP_TAG, tib_at's loop marks a None cell mixed
    itself). The harness in its 42 modes: all exit 0, the default 435/515 with 80 expected failures and 3 ASSUMES,
    `--mutants` 101/101, XPASS only unit fx7's three.
  - **Unit fx10 (2026-12-31): aud13a's holes closed as families.** One reader of cells: _oe_flow's seen() is now
    load_at's read of the bytes a string instruction reads (a rep's count times its unit, every byte upwards for a count
    not known) plus flat_tib, so a rep read through an address of the callers' frames gives OE_UP as a load does; it
    closes N_tib_up_rep, N_tib_up_add_rep and N_tib_up_rep_ret (AUD13A_CLOSED). A pop at a depth not known is load_at's
    read at an offset not known too (it missed the hole); leave, the other loads, store's partial cells, the join and
    the hand-down already shared load_at or its primitives (oe_gap, oe_absent); N_hole_rep_count pins a rep's count
    (refused before too, PROVEN if the read takes one unit's bytes). oe_fs's docstring now says what holds, and that a
    read of the callers' frames through the SEH chain is outside "a callee reads and writes only its own stack
    arguments", as one through the callee's own esp above its arguments is, while TIB_STRICT's rule checks it free.
    Prefixes from the bytes: capstone keeps one prefix of each group and drops one it takes for no part of the
    instruction, so Func (the main proof and every callee analysis) refuses an instruction with a legacy prefix whose
    removal leaves the decoding the same, two prefixes of a group, or a LOCK on an instruction that does not take it
    (dfequiv's prefix_hidden), and OE_FORMS's check, op16, oe_tib_prefix, xlatb's and F4's 16-bit checks read the bytes
    (raw_prefixes). The main proof had proved `lock rep xor eax, eax; ret` the same as `xor eax, eax; ret` (the CPU
    raises #UD) and a REP on xor or mov (reserved) the same as none; and, with the prefix shown but read by no handler,
    `67 mov eax, [bx + si]` the same as `mov eax, [ebx + esi]` and `fs: rep movsd` the same as `rep movsd`: Exec refuses
    0x67 and any prefix but the rep on a rep string instruction now. Refused too, at no cost, though they change nothing
    on the CPUs or the SDM calls them unpredictable: two segment prefixes, `66 66`, `66 90` (P_prefix_main: each pair
    PROVEN on the base, UNPROVEN now). aud13a's four LOCK pins pass (refused). Off the table, oe_may_fault takes every
    VEX-, EVEX- or XOP-encoded instruction (AVX-512's vcvt(t)ss2usi and vcvt(t)sd2usi with a memory source among them)
    and fldcw, fldenv and frstor, which may unmask an x87 exception (OE_UNMASK; P_may_fault_vex). STALE_ANY: stale and
    the hole are sets of values with no place, so the bytes no cell covers read at an offset not known (oe_absent,
    oe_span); aud13a's two pairs (N_stale_mix_left, a stale copy of fs:[0] a callee overwrites in part, left at fs:[0];
    N_stale_mix_esp, an own address so, stored through) and a third (N_stale_mix_join, the copy read at a join,
    oe_absent's) are refused with `--no-dead-stale` now, where they were PROVEN, and the dependence on DEAD_STALE is
    gone. Measured with `progress.py --no-write --list`: 6516 of 6808 on the base (a73ba7a0) and with every fix, the
    lists, .relocsafe and .fragments identical: every fix free, so all are on (`--no-stale-any` for dfequiv.py and the
    harness, DFEQUIV_NO_STALE_ANY, for comparisons). Their cost in the harness: the pairs' controls (FX10_STALE_COST,
    refused by DEAD_STALE as well), with `--no-dead-frame` N0_stale_below_control and N0_pop_stale_control (each reads
    back a value kept below its esp across a call, which MSVC's code does not), and off the table N0_frstor_control
    (frstor may unmask); with `--no-oe-table --no-oe-flow` N_frstor_launder and N_tib_maskmov_fs are refused now (by
    OE_UNMASK, and by prefix_hidden: the fs: on maskmovdqu is not in capstone's decoding). The last reader of capstone's
    prefix list, F4's 16-bit checks in _own_esp_check, reads the bytes too (no change: with Func refusing every hidden
    or repeated prefix the two agree). Pins of the new code: N_hole_rep_count (a rep's count), N_stale_mix_join
    (oe_absent's STALE_ANY), N_push16_imm (op16: capstone decodes N_push16's `66 6a 01` as `push 1`, so prefix_hidden
    refuses it first), P_prefix_hidden's reasons and entry_fate. Checks: the harness in its 45 modes (aud13a's 42,
    `--no-stale-any` and two with it), all exit 0, the default 452/528 with 76 expected failures and 3 ASSUMES,
    `--mutants` 101/101, XPASS only unit fx7's three; each commit's state in the modes its switches touch, and the code
    before each fix against its cases (each fails there). Mutants, `python3 -B` and no `__pycache__`: unit fx10's 27
    (each check taken out alone, or a reader put back on capstone's list) 19 caught; not caught, each argued: a reader
    put back on capstone's list (op16, xlatb's, with the table off), as Func refuses every prefix the list would miss
    first; the LOCK rule (capstone 5.0.7 decodes no LOCK it refuses: 22 forms tried); flat_tib in a string read
    (decision 162's assumption and TIB_SELF; kept, free); the 0x67 check on a string instruction with the table off
    (F4's refuses it first; unit fx7's addr16_f4 is the converse, caught with `--no-oe-flow`); a pop at a depth not
    known (no callee the depth walk accepts reaches one); stale_span_def (DEAD_STALE refuses first; with
    `--no-dead-stale` caught). The earlier units' runners, re-anchored where fx10 rewrote a line (unit fx6's
    hole_absent, op16, pop_load; string_hole and string_stale on oe_span, as seen() is load_at's; unit fx7's movs_seen;
    unit fx9's fault_noxmm; unit aud10a's fault_idiv, fault_idiv_nt and fault_aam_nt), give unit aud13a's results but
    for five: table_prefix caught now (P_prefix_table), and four now refused first by another check, each caught with
    that one off: addr16_f4 (above), maskmov_prefix and fault_ymm (prefix_hidden, oe_vex: equivalent), read_size with
    the table off (OE_UNMASK refuses frstor; caught with `--no-fault-esp`). The selftests dfequiv.py lists but lincross,
    the same as unit fx9's outputs; dfequiv_audit_test (151/151, `--mutants` 70/70, `--no-callee-saved` 143/152) and
    relocsafe_test (254/254) as unit fx9's; `gate.py --same-exe --syntax64` GATE PASS (exact 6298), linkcheck and
    `scan64.py --check` pass.
  - **Unit aud14a (2026-12-31): unit fx10's round audited.** Unit aud14a audited unit fx10's one reader of cells, the
    prefixes from the bytes, oe_may_fault's VEX, EVEX, XOP and OE_UNMASK, STALE_ANY and F4's 16-bit checks
    (worker/aud14a, off a5d7e37c), adding cases only: seven counterexamples of the main proof PROVEN whose two sides
    differ concretely, from two roots (AUD14A_OPEN in tools/dfequiv_nocap_test.py), one of OWN_ESP's flow with the table
    off (AUD14A_TABLE_OFF) and a pin (AUD14A_PINS). Both roots are of unit fx10's family, an instruction read as
    capstone names it where its bytes say more. An operand-size prefix on a near transfer makes it 16-bit (the SDM,
    CALL, JMP, Jcc: EIP = tempEIP AND 0xFFFF, and a call pushes IP, 2 bytes): capstone gives `66 e8 rel16` the rel16
    target untruncated, removing the 0x66 changes the size, so prefix_hidden passes it, and i_call, the prover's branch
    targets, Func.find_table and jt_prove read no 0x66; `66 e8`, `66 e9`, `66 0f 84` and `jmp word ptr [eax*4 + T]` (the
    table's dwords taken for the targets) are proved the same as their 32-bit forms, where the CPU runs into the null
    page (M_call16, M_jmp16, M_jcc16, M_jtab16; dfequiv's "0x66 on a near branch or ret" holds for the rel8 forms and
    ret only; a callee's is refused by OE_FORMS, form `i`, and with the table off by F4). A prefix that renames a
    branch, `bnd jmp` (f2 eb), `bnd je` (f2 74), `notrack jmp` (3e eb), plain branches on a CPU without MPX and CET, is
    no branch to Func's decoding (m.startswith("j")), om.callee_pop's walk and stack_pop_read's, so pop_shown and
    callee_pop take a callee's fall-through `ret 4` where the CPU reaches `ret 8` (G_bnd_jmp_pop, G_bnd_jcc_pop,
    G_notrack_jmp_pop; jt_stack_check refuses `bnd ret`, `repz ret`, `bnd call` and `notrack call` as esp writes, not a
    renamed jump), and with `--no-oe-table` OWN_ESP's flow takes K26's `bnd jmp` for "anything else" (F4 has no check of
    it) and the callee returns its caller's &L unseen (N_bnd_jmp_flow). A sketch tried in a scratch copy only
    (prefix_hidden refusing a mnemonic whose first word is bnd or notrack, a rep word on a non-string instruction, and
    0x66 on a call, jmp, jcc, ret, loop or jecxz) refuses all seven and changes no other case; its count cost is not
    measured. Unit fx10's three open points: a pop at a depth not known is reached (an aligned callee with a frame
    pointer, `and esp, -16; lea esp, [ebp+8]; pop eax`, passes the depth walk, N_hole_pop_unknown), but its pop_dnone
    mutant (the hole left out) is equivalent for another reason: the hole given at every call and tail jump is made from
    stale (stale | hole_v) and stale only grows; pop_dnone_empty (that pop reading nothing) is caught by the pin only.
    The flow's 0x67 check on a string instruction is dead code while F4's stands: _oe_flow's only caller runs it after
    F4's loop, whose 0x67 check runs on every instruction first (str67 equivalent; F4's addr16_f4 is caught only with
    OE_FLOW off, where the flow's copy is gone). flat_tib in seen() rests on decision 162, as unit fx10 says. Its other
    points: entry_fate's walk reads `bnd ret` and `bnd jmp` as no ret and no jump (OWN_ESP's table refuses such a
    callee; prefix_hidden's fix would cover it); the callee analyses outside OE_FORMS follow a 16-bit branch's
    untruncated target (both sides fault there alike); relocsafe's LOCK barrier reads capstone's ins.prefix, which is
    empty for `f0 f3 0f c1 00` (capstone decodes the atomic `lock xrelease xadd` as a plain xadd: prefix_hidden refuses
    it, two of a group; relocsafe sees no LOCK); reccmp 0.1.7 compares capstone's mnemonic and op_str with names in
    place of addresses, so a hidden prefix, or `66 e8` to a named function, is invisible to it and a reccmp-exact
    function is counted with no byte check (no `_emit` in the tree). Checked and found sound: Exec's handler set (16-bit
    mul, div and imul refused, cbw, cwd, pushf and pushaw unhandled), segment prefixes but fs: refused in the function
    proved, `cd 03` refused, shift counts masked or not folded, every reader of cells in _oe_flow through load_at or its
    primitives, the LOCK rule (capstone 5.0.7 decodes none of 17 non-lockable LOCK forms tried). The Emu now runs a
    16-bit direct transfer, faults on a fetch from the null page, takes a bnd or notrack branch as a plain one, and runs
    ja, jbe and a jmp through a register or memory. Checks: the harness in its 45 modes, all exit 0, the default 462/545
    with 83 expected failures and 3 ASSUMES, `--mutants` 101/101, XPASS only unit fx7's three; the new cases alone in 44
    modes, all exit 0. Mutants, `python3 -B` and no `__pycache__`: unit fx10's 27 give its 19, the same eight missed;
    unit aud14a's pop_dnone_empty caught by N_hole_pop_unknown only (missed on unit fx10's harness); the earlier units'
    runners give unit fx10's results (unit fx9's 15/17, unit aud10a's 9/12, unit aud12a's 18/24, unit aud13a's 3/6, unit
    fx7's 27/29, unit aud7a's 12/22, unit fx6's 45/63) but for unit fx6's op16, caught now by N_push16_imm (unit fx10's
    run of it came before that pin); unit fx7's F4 runner 27/29 (cookie_kill_reg unreachable, as unit fx7 found;
    addr16_f4 above).
    Unit fx11 (2026-12-31) closed both roots and their family, an instruction read as capstone names it where its bytes
    say more, by construction. One classifier, ikind, reads from the opcode bytes after the legacy prefixes
    (raw_prefixes) whether an instruction is a ret, a far transfer, a call, a jump, a jcc, jecxz, a loop, a string
    instruction, I/O or a stack operation, and every place that decided one of these from capstone's mnemonic text asks
    it: Func's decoding (its far-transfer check too), find_table's `ja`, build_blocks, Func.depths, frame_hi, liveness,
    find_escape, cookie_xors, Exec.step, the callee analyses (jt_stack_check, guessed_calls, ins_may_end and END_TRAPS'
    far transfers, never_ends, pop_inferred, callee_pop_read, stack_pop_decoded, stack_pop_read, entry_fate, args_exact,
    observable_inputs, guess_esp_check, the EH-stub scan), OWN_ESP's (oe_kernel, oe_form_why, oe_min_depth, _oe_flow,
    F4, whose 16-bit check now takes every transfer and stack operation by kind), the flags walks (ins_flags,
    flags_live_in, flags_live_mask, flags_walk, flags_kept) and the counting rules' shapes (shape_norm, pair_shapes,
    layout_shapes); only the selftests' generators still read names, to choose what to mutate. prefix_hidden refuses
    (kind_why) an instruction whose bytes and name disagree: a prefix capstone reads into the name (`bnd jmp`, `bnd je`,
    `notrack jmp`, `repz ret`, `bnd call`, `rep insb`), a far call named `call` (ff /3), a jcc, loop or string
    instruction named other than its opcode and prefixes make it; and every transfer with 0x66 or 0x67, and an indirect
    call or jump through a memory operand not of 4 bytes. So the tables still read by name (OE_FORMS, NEVER_ENDS,
    END_TRAPS, Exec's handlers) see only names of their bytes' kind. offsetmatch's callee_pop walk, which read `bnd jmp`
    as no branch, is replaced in dfequiv by callee_pop_walk, the same walk with the kinds from the bytes, decoding
    through decode_checked (prefix_hidden's answer with each instruction; offsetmatch's own use of its walk is
    unchanged), and stack_pop_read decodes through it too. All seven AUD14A_OPEN cases and N_bnd_jmp_flow are refused in
    every mode (AUD14A_CLOSED, AUD14A_CLOSED_TABLE_OFF; each fails on the code before its commit), with four pins
    (fx11_pins: the kinds and prefix_hidden's answer on 61 encodings, the closed cases' reasons, the walks and
    entry_fate on renamed branches, kind_why's rules each alone). aud14a's other points: the docstring's "0x66 on a near
    branch or ret" now says the rel8 forms and ret; unit fx10's "no harness shape reaches a pop at a depth not known" is
    corrected; the flow's 0x67 check is kept as a backup and marked dead while F4's stands; a reccmp-exact function
    rests on unit rs6's byte check in progress.py, as the docstring now says. Measured (progress.py --no-write --list):
    6516 of 6808 on the base (aud14a's d45e8c8d) and with the fix, the lists, .relocsafe and .fragments identical: free,
    so on with no switch. Checks: the harness in its 45 modes, all exit 0, the default 473/549 with 76 expected failures
    and 3 ASSUMES, every mode seven expected failures fewer than unit aud14a's (eight with `--no-oe-table`), the XPASS
    the same, `--mutants` 101/101; dfequiv_audit_test.py 151/151 and `--mutants` 70/70, relocsafe_test.py 254/254; the
    17 selftests `--help` lists but lincross, each output as unit fx10's. Mutants, `python3 -B` and no `__pycache__`:
    unit fx11's 24 give 21, the three missed equivalent (oe_form_why's own kind_why, with the table on and off, a
    backup: Func refuses first; Func's branch test put back on names, equivalent while kind_why refuses a name its bytes
    do not bear out); unit fx10's and the earlier units' runners give unit aud14a's results but for unit fx7's f4_op16
    (F4's 16-bit check left out, with `--no-oe-table`), equivalent now: R_call16, which caught it, is refused when its
    callee is decoded, before F4 (unit fx7's runner and its F4 copy 26/29).
  - **Unit aud15a (2026-12-31): unit fx11's round audited.** Unit aud15a audited unit fx11's kinds from the bytes
    (ikind, kind_why in prefix_hidden, callee_pop_walk, decode_checked; worker/aud15a, off b8ece2cf), adding cases only:
    two counterexamples of the main proof PROVEN whose two sides differ concretely, of one root (AUD15A_OPEN in
    tools/dfequiv_nocap_test.py), one of OWN_ESP's flow with the table off (AUD15A_TABLE_OFF), an open pin of the walks
    (P_far_walks), five passing pins (AUD15A_PINS) and one case of an assumption not stated (AUD15A_ASSUMED). The root:
    a callee's transfer that no walk follows, though ikind names the first by its bytes. Func's decoding ends a path at
    a near ret or a branch (BRANCH_KINDS) only and refuses a far call or jump, so a far return, `retf` (cb, ca; ikind
    'retf') or `iretd` ('iret'), is a 'fall' block into the bytes behind it, and capstone lists no write of esp for it,
    so jt_stack_check takes it for no stack operation; callee_pop_walk and stack_pop_read stop at a near ret only too.
    On the CPU a far return to the same privilege level pops EIP and CS, 8 bytes (iretd 12): K27R stores its code
    segment's selector in its argument cell and runs `retf` over a `ret 8` that pop_shown and callee_pop_walk read, a
    pop of 4 for its caller, so its caller's [esp] after the call (the original) and [ebp-8] (ours) are one cell in the
    model and two on the CPU (G_retf_pop). `xbegin rel32` (c7 f8), RTM's branch to its fallback when the transaction
    aborts, is of no kind (ikind 'other'; capstone groups it a relative jump, relocsafe takes it for a jcc), so Func's
    decoding and the walks go on behind it and read a callee's `xbegin L; ret 4; L: ret 8` as a pop of 4 (G_xbegin_pop):
    on a CPU with RTM a transaction that does not commit aborts and runs on at the fallback, at once where the microcode
    forces every transaction to abort (Intel's TSX_CTRL RTM_DISABLE), and without RTM xbegin is #UD; with
    `--no-oe-table` OWN_ESP's flow takes it for "anything else" too (N_xbegin_flow; OE_FORMS refuses it, and OE_KERNEL a
    far return, with the table on). Both pre-date unit fx11 (Func and offsetmatch's walk tested `m == "ret"` and
    `m.startswith(("j", "loop"))`): unit fx11's argument shows that every name is its bytes' kind, not that each walk
    handles each kind; the far returns are named and fall through, and xbegin is no kind. A fix would end a path at (or
    refuse) every far kind in Func's decoding, callee_pop_walk, stack_pop_read and entry_fate, and make xbegin a kind
    refused there (or a branch to its fallback); P_far_walks checks every walk on the three callees and entry_fate
    behind a retf and an xbegin. Points: entry_fate takes edx for written behind a retf or an xbegin, where the CPU
    keeps it (the /GS cookie's liveness; no pair: NOCAP taints the cookie's value first); the pop walks take every
    END_TRAPS instruction for one that falls through, which a system call need not (Linux's compat `sysenter` returns to
    the vDSO's landing pad, which pops three registers and returns), and no stated assumption covers a callee's system
    call; callee_pop_walk's and stack_pop_read's caps (400 and 30000 instructions) answer from a walk cut short with
    nothing left to do (`je LONG; ret 4; LONG: 500 nops; ret 8` gives 4), and lcall and ljmp fall through there:
    POP_SHOWN covers all three (pop_shown's Func decodes both paths and refuses a far call or jump), so they are open
    only with `--no-pop-shown`; a callee's `mov ecx, cs` reaches Exec.rd_reg's KeyError from call_inputs (an internal
    error, not Unproven); the far-jump refusal in Func is a backup by default (CALLEE_SAVED's relocsafe walk refuses a
    callee with ljmp) and the only guard with `--no-callee-saved` (G_ljmp_pop). An assumption no docstring states, an
    expected failure until the maintainer accepts it or has it checked (AUD15A_ASSUMED, G_selfmod_pop): no code is
    written while it runs. A callee that patches its own `ret 4` to `ret 8` before it runs it is read from the image's
    bytes as a pop of 4; in both images .text is not writable, so the write faults there, and src/ calls no
    VirtualProtect, but "memory accesses don't fault", read as written, lets the write be done. Checked and found sound:
    ikind against capstone 5.0.7 over every one-byte, 0f, 0f 38 and 0f 3a opcode with each /r form, register and memory,
    alone and under each legacy prefix (1657 decodings flagged): every accepted instruction's name is its bytes' kind,
    and no other accepted one is a transfer or stack operation but xbegin and the traps; VEX, EVEX and XOP hold none;
    c4, c5, 62 and 8f /0 decode as les, lds, bound and pop where the CPU does; no length of a decoding that does not
    fault differs from the CPU's but SSE4a's extrq and insertq (capstone's is AMD's; Intel raises #UD) and ud0 and ud1
    (always #UD); one prefix of each group leaves no accepted form near 16 bytes; 0x40-0x4f are inc and dec in 32-bit
    code; the flags walks take retf and xbegin for unknown (every flag read), so flags_read refuses a callee with one;
    the walk's cache is cleared with the others and depends on no switch nor id order; a 16-bit pushf, popf, pusha or
    popa is refused (jt_stack_check: esp in capstone's writes; Exec has no handler), `66 c9` hidden.
  - **Unit fx12 (2026-12-31): unit aud15a's root closed by construction.** The kinds were right, but a walk that
    tested for some kinds took any other for an instruction of no kind (unit fx11's argument showed that every name is
    its bytes' kind, as its paragraph now says, not that every walk handles every kind). tools/dfequiv.py lists every
    kind ikind gives (IKINDS; xbegin, c7 f8, and 'trap' are kinds now, and ikind raises on a kind not listed), and every
    walk that decides by kind has a dispatch (kind_table: 37 of them, Func's decoding, build_blocks, the pop walks,
    entry_fate, args_exact, jt_stack_check, Func.depths, liveness, the flags walks, Exec.step, guess_esp_check, the
    EH-stub scan, OWN_ESP's flow and F4, the counting rules' shapes, ...) naming each kind once with no default, an
    action its body takes or REFUSE; a table that leaves a kind out fails at import, so a new kind is a decision in
    every walk, and a kind a walk refuses never reaches its body. What this shows: each walk names how it takes each
    kind; that a body does what its table names is read, not checked. The kinds no walk follows, FAR_FLOW (a far
    transfer, xbegin and a trap: int3, int n, into, int1, hlt, ud0-2, syscall, sysenter, sysexit, sysret, bound), are
    refused by Func's decoding (G_retf_pop, G_xbegin_pop, N_xbegin_flow refused in every mode: AUD15A_CLOSED,
    AUD15A_CLOSED_TABLE_OFF) and by the walks outside it themselves (callee_pop_walk and stack_pop_read give no pop,
    entry_fate "read": P_far_walks closed). aud15a's other points: the two pop walks are one (pop_walk), which follows
    esp's depth as jt_stack_check does, each path on its own, and wants it 0 at every ret with no pop guessed on it, so
    `push dword ptr [esp]; ret 4` is refused in the walks themselves, not only by POP_SHOWN (after a guess the depth
    is the guessed pops' sum under decision 156's assumption, pop_inferred's argument: 0 or more; a first version
    wanting 0 there lost PlayMusic through 0x573f00's `call [ecx + 0x3c]; ret 4`); a walk cut short refuses
    (POP_WALK_CAP, 30000 visits for both; `je LONG; ret 4; LONG: 500 nops; ret 8` was read as 4), and stack_pop_read
    refuses an
    indirect jump it stepped over unless the decoding with its tables proved answers; a system call is a trap, refused
    (no assumption covered it as falling through); Exec refuses a register it has no value of (`mov ecx, cs` in a
    callee gave a KeyError out of call_inputs). The maintainer's decision 168 (no code is written while it runs,
    backed by tools/progress.py's check that .text is not writable in either image) is written into dfequiv.py's
    "Proof discipline and assumptions", and G_selfmod_pop is reported ASSUMES. Pins (fx12_pins, each failing on the
    code before its commit): P_kind_dispatch (the tables, an opcode sweep of ikind, an AST check that every function
    reading a kind asks a table, each FAR_FLOW kind refused), P_walk_cut, P_walk_depth, P_walk_trap, P_rd_seg.
    Measured (`progress.py --no-write --list`): 6516 of 6808 before and after, the lists identical (relocsafe's and the
    fragments' too), so every fix is on with no switch and no decision was asked for.
  - **Unit aud16a (2026-12-31): the audit of unit fx12's round** found two roots and one point. Handlers: a handler
    the code installs at fs:[0] may resume it where no walk read (G_de_seh_pop: a callee's own handler resumes it at a
    `ret 8` its pop walk read as 4; G_de_seh_self: the function proved's handler, behind its ret, after its own #DE;
    G_seh_call_resume: the same after a callee's #DE, `__try { f(); } __except (1)`; P_seh_walks: every walk outside
    Func's decoding passed over the registration), and a handler outside the code read is handed a CONTEXT the two
    sides need not agree on (G_de_ctx_dead: ebx, dead in the function proved, 7 on one side and 8 on the other at a
    division by 0; N_de_handler_esp: NOCAP's pair, the handler keeps the frame's address). Code outside a read-only
    executable section: G_data_selfmod_pop puts G_selfmod_pop's callee in .data (neither image is NX_COMPAT, so a
    writable section executes, beyond decision 168's backing check). The point: Func.depths and oe_min_depth took a
    16-bit push for 4 bytes.
  - **Unit fx13 (2026-12-31): aud16a's roots closed.** SEH_HANDLER (the integrator's ruling, no new assumption): one
    predicate, seh_why, asked by Func's decoding and, through seh_gate, by every walk that reads a callee on its own
    (pop_walk, entry_fate, saved_kept) and at every direct call (Exec.i_call, pop_walk_esp, jt_stack_check), refuses a
    store to fs:[0] that is not the registration of a verified C++ EH stub with no try blocks (`mov eax, FuncInfo; jmp
    ___CxxFrameHandler` by name, a VC7.1 FuncInfo with no try blocks or IP map, it and its unwind map not writable) or a
    restore (SEH_RESTORE: the chain's value or a registered record's next read back, and no write of a registered
    record), following the TIB's and the chain's addresses through arithmetic, joins, memory and calls, and esp after a
    call whose pop is not shown from the end (decision 156, as POP_INFERRED: the restore after a virtual call in the
    ConvexMesh constructors); a store over any byte of fs:[0], to the self pointer fs:[0x18] or with esp computed from
    the TIB's address is refused. FAULT_CTX (decision 172): at every point that may fault the CONTEXT (the eight
    registers, the flags, the x87 and xmm state) is part of the point's marker, the point reads every register and flag
    in the liveness (a division its block shows cannot fault excepted, fault_point), and the frame escapes there
    (find_escape, NOCAP); an aligned SSE access not shown aligned is such a marker, so no store moves past it
    (`--selftest-new`'s three sse controls that move a store past `movaps xmm0, [ecx+0x20]` are refused with it, proved
    without). CODE_RO: every walk and decoder refuses code outside a section that is executable and not writable, .bss
    included (relocsafe.py and offsetmatch.py: unit rs9). Func.depths and oe_min_depth refuse a 16-bit push or pop.
    aud16a's six cases are refused (each an expected failure with its switch off: `--no-seh-handler`, `--no-fault-ctx`,
    `--no-code-ro`), P_seh_walks closed; new pins P_seh_rules (seh_why's rules, one callee each), P_seh_stub (a
    registration of a stub accepted, a record whose next is not the chain, a handler not `___CxxFrameHandler`'s, a
    FuncInfo with try blocks refused), P_seh_gates, P_ctx_points, P_code_ro, P_push16_depths, P_seh_real (the two exes:
    the five C++ EH functions accepted on both sides, CpuDetectFeatures and a FuncInfo with try blocks refused); the
    earlier units' TIB controls, whose callees set fs:[0] to esp or a register, are refused by SEH_HANDLER in every mode
    (SEH_TIB_CONTROLS). Measured (`progress.py --no-write --list`, 6516 of 6808 before): SEH_HANDLER, SEH_RESTORE,
    CODE_RO and the 16-bit refusal free (CpuDetectFeatures, `_except_handler3`, refused as it was by pushfd;
    ButtonWall::InitTargetHolder, DynoScene::DynoScene, SphereGeom::Clone and the two ConvexMesh constructors, the only
    functions dfequiv proves that register a frame, still proved; a first version without esp from the end lost the two
    ConvexMesh ones), so on with no switch but the comparisons'. FAULT_CTX costs two, on by default as decision 172
    says, the choice the maintainer's (decisions.md): CreatureManager::ProcessNodeLOS (0x419ed0: AF undefined after
    `test ah, 5` at the `movaps xmm0, [eax]` at 0x41a063, an alignment #GP, and the SSE arithmetic after it) and
    NuTexAnimEnvProc (0x54ed70: at the `idiv` in block 54 the divisor is in ebx on one side and ebp on the other, so the
    CONTEXT differs); with it off 6516, the lists identical. Outside the count (the selftests against unit fx12's
    outputs, the same with the three switches off): `--exact 200` proves 122 of 197 exact functions (131 before),
    `--exact-aligned` 189 of 302 (196). SEH_HANDLER's 13: eleven reach, directly or through callees, the C runtime's own
    SEH frames, `_except_handler3` registered through `__SEH_prolog` (report_failure among them, behind
    `__security_check_cookie`'s failure path, which jumps back before its entry: seh_gate, the decoding from the entry
    does not reach it), so a callee's pop is not shown (and so `--selftest-cookie`'s one non-exact /GS function proved,
    CutSceneManager::AddCutsceneInfo, which reccmp counts as effective); two are SEH_RESTORE's
    (SpecialObjectManager::Initialise and GjkConvex::TimeOfImpact align their frame with `and esp, -16`, restore the
    chain after a call whose pop is not shown, and leave by `mov esp, ebp`, so esp is shown neither way). FAULT_CTX's
    three (Creature::HitTargetDamage, FaceResidentManager::DrawLaser, Condition_PlayerToShootable): a flag undefined at
    a point that may fault. The synthetic controls of `--selftest-fs` that store a constant at fs:[0] are refused by
    SEH_HANDLER by construction, and those of `--selftest-sse` and `--selftest-new` that exchange two aligned loads or
    move a store past one by FAULT_CTX (each such load may #GP). Open, for the maintainer: the check makes what a
    handler outside the code read sees the same, not what it does when it resumes the code with a CONTEXT it changed
    (G_de_resume_ctx, PROVEN, differs: FX13_OPEN).
  - **Unit aud17a's audit of fx13's round (2026-12-31) and unit fx14's fixes (2027-01-01).** aud17a found fifteen holes
    in four families (tools/dfequiv_nocap_test.py's AUD17A_OPEN): SEH (nine: the chain's value in a global, handed to a
    callee, a TIB address two calls deep, from code outside the code read, through x87 memory; a registered record
    written by a callee or through a register exchange, freed and overwritten by a call's return address; a callee's
    callee leaving a registration installed), capstone's access read as effects (two: fistp's memory operand shown as
    read, xlatb's reads missing), what a fault point reads (two: a callee changing the divisor between the constant and
    the division; a callee's fault handing its caller's flags) and the x87 status (two: a callee's fnstsw reading the
    caller's dead compare; a handler reading FloatSave.StatusWord). The integrator's rulings (docs/decisions.md):
    "outside the code read" is code the check cannot read (a call or a tail jump through a pointer, an import), so a
    direct callee's callee is a hole; FPSTAT built, on by default if it costs, each loss listed. fx14's fixes, each case
    an expected failure with its switch off: EFFECTS (one function, ins_eff, gives every walk an instruction's effects
    from dfequiv's own tables; an instruction with no row is refused; seventeen readers of capstone's access migrated,
    P_fx14_access pins that no other reads it); the SEH value class followed everywhere (seh_why takes only the chain's
    load and store as fs: forms, so no TIB address is ever read; the chain's value followed into memory, calls, frame
    cells and derived values, what fs:[0] holds, a freed record, a call's return-address push, seh_rtib at every level);
    FAULT_CTX's scan ends at any write, a call's included; FPSTAT (Exec's x87 status history, carried across edges,
    compared at a call whose callee may read it, at a fault's marker, in fnstsw's result and at the ret). Three holes
    close only behind switches that are off by default: G_tib_indirect (SEH_OUTSIDE), G_seh_callee_callee (SEH_DEEP),
    G_de_flags_callee (FAULT_DEEP). Found on the way: fault_point's block map (fx13's div_safe scan) was cached on the
    Func and read by the product graph's views (copies of it with other blocks): a stale block, an IndexError, or
    another block's instructions scanned; keyed by the blocks now. Measured (`progress.py --no-write --list`, 6514 of
    6808 before): EFFECTS, the SEH class, FAULT_CTX's scan: 6517, free, three gained by the liveness fix (Func.liveness
    took `xor al, al` for a write of the whole eax, so the register's upper bytes were dead symbols that differed at the
    ret: 0x58e9f0, 0x5a63f0, 0x5aa370); with FPSTAT 6473: forty-four lost, twelve by its calls, edges and fault points
    (6505 with `--no-fpstat-ret`) and thirty-two by its ret half, listed below; SEH_DEEP three more (0x54a230, 0x54a400,
    0x58e9f0: each reaches the C runtime's 0x5b8f6c, whose SEH check refuses it), FAULT_DEEP four (0x458a70, 0x4c3540,
    0x54a230, 0x54a400: the flags a callee that may fault reads, AF included, undefined at the call), SEH_OUTSIDE
    fifteen (6458: what a call through a pointer returns handed to a callee, in the function or in a callee, whose
    refusal may leave a pop guessed, 0x4238e0, 0x498de0, 0x4c3540, 0x524b00, 0x524d90, 0x532290, 0x54a230, 0x54a400,
    0x58e9f0, 0x59b620; a callee's tail jump through a pointer, 0x5473e0's, 0x547840, 0x548010, 0x55e0c0, 0x55f020,
    0x55fa00). The five C++ EH frames (0x432390, 0x599620, 0x59f180, 0x5acec0, 0x5acf70) stay proved. FPSTAT's losses,
    by point: the two sides' x87 histories differ at the ret, or at an edge into a block that reaches one (the ret half:
    their instructions in another order, or one side's extra ones): 0x405430, 0x4141a0, 0x41d750, 0x423b20, 0x42f750,
    0x452620, 0x47f420, 0x489e00, 0x4aff70, 0x4cc5b0, 0x52d6f0, 0x5335c0, 0x53fd30, 0x554610, 0x56e640, 0x56e700,
    0x56e860, 0x56ebb0, 0x56ed30, 0x56ef70, 0x56f280, 0x59f260, 0x5a0c00, 0x5a0d70, 0x5aa190, 0x5aae60, 0x5aafe0,
    0x5ab540, 0x5abd80, 0x5ac5a0, 0x5ad2d0, 0x5ad6c0; they differ at an edge into a block where a callee that may read
    the status is called or a point may fault: 0x407840, 0x40d0c0, 0x4365c0, 0x4778c0, 0x557900, 0x59fe50, 0x5a4460,
    0x5b0360; eax holds fnstsw's whole status word at an edge into a block that reads eax: 0x5a1610, 0x5a63f0; a frame
    store whose cell the proof pairs otherwise once the histories are unified (proved without FPSTAT): 0x402c50,
    0x5399b0. Outside the count the selftests' differences from fx13's round come from these changes (and the samples
    they change). `--exact 200` proves 131 of 200 (fx13's round 123), `--exact-aligned` 200 of 315 (199): fx13's
    seh_rtib answered every register for a callee its SEH check refused, so the /GS cookie check (0x5b4c97, whose tail
    jump to `__report_gsfailure` reaches `__SEH_prolog`) was refused at every call; fx14's answers the registers
    seh_why's walk found, so only SEH_DEEP refuses it (with `--seh-deep`, 116 of 200), and `--exact-aligned` loses
    0x4a51e0 to FPSTAT's fnstsw rule. `--selftest-preesc` has fewer hosts (seventeen of its twenty-three functions are
    FPSTAT's losses), and `--selftest-fs` refuses some of its synthetic controls that store the chain's value through a
    register (the value class followed into memory).
  - **The maintainer's decisions 176 to 179 and unit fx15's canonical x87 status (2027-01-01).** The decisions
    (docs/decisions.md): FPSTAT on in full with no assumption about the x87 status, then a canonical status model to win
    back what it soundly can (176); SEH_DEEP on (177); "code outside the code read returns no address of the TIB or of
    the SEH chain" accepted, SEH_OUTSIDE off and G_tib_indirect reported ASSUMES (178); FAULT_DEEP on (179). Measured
    (`progress.py --no-write --list`): fx14's final code 6473 (its list); with the decisions 6459, fourteen lost, more
    than fx14's three and four, measured on an earlier state: SEH_DEEP alone refuses six (0x521d90, 0x521e70, 0x522cf0
    through 0x4c5340 or 0x4c45b0; 0x54a230, 0x54a400 through 0x567b60; 0x58e9f0 through the /GS check 0x5b4c97; each
    reaches `__SEH_prolog`, 0x5b8f6c), FAULT_DEEP alone thirteen (all of them but 0x58e9f0: the flags undefined where a
    callee that may fault is called, or handed to it), five both. The model (dfequiv's "The x87 status"): the x87 state
    as the values of its fields over a base (the caller's, a block's entry symbol, what a call left), one node, equal
    whatever the order of the instructions: C0, C2, C3 a compare's result or, where an instruction leaves them undefined
    (the SDM), a function of the instruction and the whole state before it; C1, FOP (ModR/M included) and FIP the last
    instruction's; FDP its memory operand's address; the sticky exception flags a set of atoms, what each instruction
    may raise on its operands' values (x87 exceptions masked, as the runtime sets the control word); TOP; the popped
    registers' contents. With it 6460: one won back, 0x5b0360 (two products swapped before a faddp; the compare after
    them sets C0..C3 again, so the two states agree; checked by hand), none lost. Two holes of fx14's history found and
    closed (dfequiv's FPSTAT_MASK, FPSTAT_FOP): mask_calls masked the status handed to a callee with the flags the
    callee does not read, so it was compared only through the ret (every X_fs_* case proved with `--no-fpstat-ret
    --no-fpstat-mask`); FOP was the mnemonic (X_fs_fop: `fstp dword [eax]` against `fstp dword [eax + 0]`, proved by
    fx14's code). The 43 still lost: 34 where an instruction leaves C0, C2, C3 undefined after two states that differ
    (their instructions in another order; won back, 6494, with the assumption "no code reads an x87 condition code (C0,
    C2, C3) an instruction left undefined", FPSTAT_UNDEF, `--fpstat-undef`, off, the maintainer's decision: 0x402c50,
    0x405430, 0x41d750, 0x423b20, 0x42f750, 0x452620, 0x47f420, 0x489e00, 0x4cc5b0, 0x52d6f0, 0x5335c0, 0x5399b0,
    0x53fd30, 0x554610, 0x557900, 0x56e640, 0x56e700, 0x56ebb0, 0x56ed30, 0x56ef70, 0x56f280, 0x59f260, 0x59fe50,
    0x5a0c00, 0x5a1610, 0x5a4460, 0x5aa190, 0x5aae60, 0x5aafe0, 0x5ab540, 0x5abd80, 0x5ac5a0, 0x5ad2d0, 0x5ad6c0); nine
    not by it: 0x407840, 0x40d0c0 (SEH_DEEP refuses them too), 0x4365c0 (FAULT_DEEP too), 0x4141a0, 0x4778c0 (the last
    instruction's operand and FDP differ: loads or a vector's stores in another order), 0x4aff70, 0x56e860, 0x5a0d70 (a
    popped register's contents differ at the ret or an edge, what fnsave stores), 0x5a63f0 (fnstsw's whole status word
    read beyond the compare's bits). In the harness the Emu computes the x87 status as the SDM has it (Emu.x87):
    FX15_CASES, a pair per field (C0..C3, the sticky flags, TOP, the tag word, a popped register's value, FOP, FDP, a
    call), each refused where two orders leave different states and proved where they leave the same (fx14's history
    refused every such control). fx14's two XPASS controls with `--no-seh-restore` were sets: both refused by
    SEH_RESTORE's half only (FX14_SEH_RESTORE_COST). Outside the count, against fx14's outputs: `--exact 200` proves
    113 of 200 (131: fifteen refused by SEH_DEEP, three by FAULT_DEEP), `--exact-aligned` 167 of 315 (200: 21 and 12),
    none by the model; the other selftests as fx14's, their CHECK lines (for review) the same kinds on the hosts the
    samples move to. Text mutants of the model, each alone (fx15's mutate15, in the mode it acts in): each field's
    caught but where another check holds the same fact (the compare's operand order is also in the popped slots'
    values, a call's effect in its phantom st0's slot, TOP in the x87 stack's depth, a push's overflow in the popped
    slots; the callee's and the handler's status, FPSTAT_MASK's and ctxfp's, behind the ret half, caught with
    `--no-fpstat-ret`). The earlier runners (fx14's, aud17a's, fx13's and its `ext_*` ones, fx14's open point) miss
    what they missed on fx14's code, rerun there, but one more: fx13's tibcall_ok, which SEH_DEEP (decision 177) masks
    now (caught with `--no-seh-deep`).
  - **The maintainer's decisions 181 to 183, FIP by its place and the scope-table check (unit fx16, 2027-01-01).**
    Decision 181 accepted FPSTAT_UNDEF's assumption (on; `--no-fpstat-undef`): 6460 -> 6494, fx15's 34 exactly.
    Decisions 182 and 183 keep FAULT_DEEP and SEH_DEEP on at their real costs (13 and 6). The integrator's ruling on
    FIP (dfequiv's FPSTAT_FIP, on, `--no-fpstat-fip`: the last x87 instruction's offset in the function proved, the
    paired callee's after a call; fnstsw's word holds none) costs twenty, 6494 -> 6474: four at the ret (0x532290,
    0x56e640, 0x59f180, 0x5ab540: the last x87 store at another offset, 0x5ab540's `fstp dword [eax + 0x18]` at
    +0x89 and +0x95, checked by hand), eleven at an edge whose block reaches a call (0x414990, 0x48eb40, 0x4cace0,
    0x4da4d0, 0x4de010, 0x547840, 0x548010, 0x55e0c0, 0x55f020, 0x55fa00, 0x5b1170: 0x547840's `fstp` after a call
    before or after the `add esp, 0xc` on the two sides), and five the same way in the strategy that proved them
    without it (0x402c50, 0x538740, 0x59f4d0, 0x5a5130, 0x5a5820); an edge liveness of FIP (dead after an x87
    instruction with a memory operand) won none back (every such edge reaches a call first, whose state after is a
    function of the FIP before), not kept. FDP's .rdata rule is the existing relocation rule (the integrator). The
    scope-table check (dfequiv's SEH_SCOPE, on, decision 183; `--no-seh-scope`): `_except_handler3`'s frames
    accepted where the table, the try levels, the filters (no EXCEPTION_CONTINUE_EXECUTION) and the handlers (walked
    as the frame's code, to its own rets) show the frame resumes only itself, the CRT's routines pinned by hashes of
    their bytes; it accepts 1 of the original's 54 frames (the SSE2 test, which calls nothing; ours: 1 of 77) and
    wins none of the six back, 6474: every frame they reach (__mtinitlocknum through __lock,
    __security_error_handler, the heap's) calls a function that makes another frame, whose pop and saved registers
    no walk shows. With SEH_SCOPE_ABI (off, the maintainer's decision: such callees keep ebx, esi, edi, ebp and pop
    their `ret N`; ExitProcess does not return) it accepts 40 of 54 (57 of 77) and wins back 0x58e9f0, 6475;
    0x521d90, 0x521e70, 0x522cf0, 0x54a230 and 0x54a400 stay refused by FAULT_DEEP (decision 182). Checked by hand
    (llvm-objdump): doexit 0x5b5710 (its `ret` without the epilog follows __crtExitProcess, which ends in
    ExitProcess), _calloc 0x5c0d0e (`and [ebp - 4], edi` with edi 0), 0x5b8e20 (an alloca's saved esp), the SSE2
    test 0x5ba0e9. In the harness P_seh_scope: the SSE2 test frame accepted, its mutants on the real exe (a handler
    resuming at a `ret 4`, a filter returning -1, the table in .data, the epilog nopped, __SEH_prolog changed)
    refused. Checks: the harness in every mode (547/653, 106 XFAIL, 7 ASSUMES by default) differs from fx15's only
    in the new cases (FX16_CASES each an expected failure where its switch is off; P_seh_scope an expected failure
    with `--no-seh-scope`); fx16's text mutants (mutate16: FIP not set, not by its offset, in fnstsw's word; the
    filter's sign, the rets' pop, the table's section, the epilog, the pins' hash, Func's pass) all caught; the
    earlier runners (fx15's mutate15, fx14's, aud17a's, fx13's and its older and `ext_*` ones) catch what they
    caught on fx15's code, but for mutate15's fs_stale_off, which FIP now masks (X_fs_stale's sides end at other
    offsets; caught with `--no-fpstat-fip`), and fs_undef_fdp, caught now with decision 181 on. The pins were
    checked against capstone's field offsets: __ValidateEH3RN's were one byte early (fixed; the IAT slots it calls
    are pinned by their imports' names, as RtlUnwind's thunk's). The audits and relocsafe_test as fx15's. Outside
    the count, against fx15's outputs: `--exact 200` 113 of 200, the same; `--exact-aligned` 166 of 315 (167):
    VFX_RotateMtxToFaceOn 0x4cf6a0 is refused with FPSTAT_UNDEF on (decision 181; proved with `--no-fpstat-undef`
    and by fx15's code: a stack store's cell, not the x87 status, in its refusal; not traced); `--selftest-nocap` 0
    and 6 lose 0x59f4d0's mutants (0x59f4d0 is one of FIP's twenty); `--selftest-preesc 3`'s samples move with
    decision 181's wins and it reports one CHECK for review: (c2) on 0x56ed30 (one of the 34), proved after an entry
    escape with every register laundered, the rule on and off; `--selftest-calleestack` names SEH_SCOPE's refusal;
    the others as fx15's.
  - **Unit aud18a's audit of fx14 to fx16, unit fx17's fixes and the maintainer's decisions 184 and 185
    (2027-01-01).** Unit aud18a (on fx16's code) found five counterexamples, each proved with every switch on and
    different when run: `fnstsw word ptr [esp]` taken for `fnstsw ax` (Y_fnstsw_mem); `fld st(0)` of a register that
    may be empty written back over it, "unchanged" while the CPU's tag word has it valid (Y_fs_empty_copy); a callee's
    #DE handing the caller's handler an x87 status not compared at the call (Y_fs_callee_fault) and a callee's `fnstsw
    ax` taken for the compare idiom across a call (Y_fs_idiom_call); the SEH chain's value copied bit by bit through a
    test and a branch (Y_chain_ctrl); ten ways past SEH_SCOPE (the P_aud18a_scope_* pins); C1 after fnstsw for the
    maintainer. Unit fx17 closed each family by construction: X87_FORMS, one table of every x87 and MMX instruction's
    effects operand form by operand form, Exec running only a form it marks as its own (fnstsw's m2 form the store it
    is; fnstcw, fnstenv, fnsave, fxsave, fisttp, fbstp, the 80-bit forms, an fs: operand, the control instructions but
    fnstsw and every MMX instruction refused); fs_val, a read of a register that may be empty written elsewhere as a
    node of it; fp_read_why, the one source of "where may the x87 state be read" for the function proved and any
    callee (the table's readers, the fault points, the traps, and the kernel's entries: `cli`, `in`, `mov eax, cr0`,
    `mov ds, ax`, whose #GP at CPL 3 hands a handler FloatSave, a hole fx17 found, with the same gap for the flags in
    FAULT_DEEP's walk: fault points now, FAULT_KERNEL); the compare idiom's scan ending at a call; the chain's value
    allowed only where moved whole (into a register, a frame cell or fs:[0]), any other use refused. The rulings: C1
    (and C0, C2, C3) after fnstsw an undefined result's symbol of the instruction and the state before it (FPSTAT_CTL,
    on); SEH_SCOPE off (`--seh-scope`). Decision 184 is what FPSTAT_CALL already did; decision 185 (FPSTAT_FIP_PAIR,
    on; `--no-fpstat-fip-pair` for FIP by the offset): FIP is the product graph's block, the instruction's opcode
    bits, operands and results and memory operand, and its order among the block's instructions with that key. Counts
    (`progress.py --no-write --list`): fx16's code 6474; with every hole fix (FPSTAT_CTL and FPSTAT_FIP_PAIR off)
    6474, the same list; with FPSTAT_CTL 6474, the same list; with decision 185 6494, the twenty FIP cost won back,
    fx16's list exactly (0x402c50, 0x414990, 0x48eb40, 0x4cace0, 0x4da4d0, 0x4de010, 0x532290, 0x538740, 0x547840,
    0x548010, 0x55e0c0, 0x55f020, 0x55fa00, 0x56e640, 0x59f180, 0x59f4d0, 0x5a5130, 0x5a5820, 0x5ab540, 0x5b1170),
    none still lost. Checked by hand (llvm-objdump): 0x5ab540's last x87 instruction `fstp dword ptr [eax + 0x18]` at
    +0x89 and +0x95, the block's one fstp of that value to that cell; 0x547840's `fstp` of the callee's result right
    after the call on one side, after the `add esp, 0xc` on the other (`[esp + 0x38]` and `[esp + 0x2c]`, the same
    cell). FPSTAT_PUSH, the other half of Y_fs_empty_copy's family (a push onto a register the caller may have left
    valid overflows and loads the indefinite: fx17's X_fs_push_full), is off: with it on, 6476, eighteen lost and none
    won (0x405430, 0x423b20, 0x42f750, 0x452620, 0x458490, 0x458b20, 0x47f420, 0x489e00, 0x5399b0, 0x53fd30, 0x56f280,
    0x59f4d0, 0x59fe50, 0x5a1610, 0x5abd80, 0x5ac5a0, 0x5ad2d0, 0x5b0360; 0x53d6c0, not counted, runs over 300 s with
    it): the two sides push the same values in another order, with commuted operands or onto another depth (the MtxMul
    family's products summed in another order, NuMtxInvRSS's `fld [eax + 0x28]; fmul [eax + 0x10]` against `fld [eax +
    0x10]; fmul [eax + 0x28]`, GUI_DrawGoldModeBar's `fld st(0)` against a reload; their x87 sequences compared with
    llvm-objdump), so a value lands in another register on each side, and 0x59f4d0's blocks 10 and 18 have each side's
    own base (fshx); each refusal is right with the overflow in the model (where the caller left that register valid,
    the value one side keeps the other overwrites with the indefinite, and a NaN operand of the larger significand is
    not replaced alike), so X_fs_push_full is open for the maintainer ([decisions.md](decisions.md), Open). The
    harness: 559 of 675, 116 expected failures, 12 ASSUMES (aud18a's five refused, AUD18A_OPEN empty; the SEH_SCOPE
    pins run with `--seh-scope` only); every mode (73 runs, each exit 0; an XPASS only where aud18a's sweep has it,
    but X_fs_push_full's with `--no-fpstat-undef`, whose symbols of each instruction refuse it) and `--mutants` 101 of
    101; relocsafe_test and dfequiv_audit_test (with `--mutants` and `--no-callee-saved`) as fx16's. Mutants (`python3
    -B`, `__pycache__` deleted): fx17's own 32, 24 caught (fs_fop_mnem2 with `--no-fpstat-fip-pair`: decision 185's
    key holds the opcode bits), each of the eight missed masked by another check (fnstsw m2's store by FPSTAT_CTL's
    C1, which holds the instruction; the paired FIP's key by flast, which holds it too; its block by the status
    unified at the edge; a callee's trap by its decode, which refuses int3; the chain's source forms by seh_why's load
    kinds, its destinations by fx14's store check, the chain's value in a global) or without a case (fs_val in fxch:
    no case swaps a register that may be empty, the Emu's fxch raises no #IS; C1's symbol by the mnemonic after a
    control instruction: no case has two of one mnemonic, all else the same, and the symbol takes the opcode bits
    whatever FPSTAT_FOP since); aud18a's 27: of the fifteen on the x87 state nine caught, fs_idiom_mask missed
    (equivalent, aud18a's reading), five on code fp_read_why replaced; its twelve on SEH_SCOPE with `--seh-scope` nine
    caught, the three aud18a reported missed; fx16's ten all caught in their modes (the seven on SEH_SCOPE with
    `--seh-scope`, scope_gate_off too, which fx16 reported missed; fip_fsw_in and fip_abs with `--no-fpstat-fip-pair`;
    fip_off on its new line, fx17's fip_off2); fx15's seventeen eleven caught (fs_stale_off, fs_mask_off and
    fs_ctx_off now), the five fx15 reported missed, fs_fop_mnem on its new lines (above); fx14's, fx14b's, fx14d's and
    fx13's as fx16's but the two on code fp_read_why replaced (fp_cmp_last_any caught on its new line;
    fp_reads_save_off, fx17's fp_read_rd caught) and fx14's seh_tmem_chain and fx13's tmem_off, whose G_chain_global
    the chain rule refuses first (the chain's value stored in a global, a use other than moved), and fx14b's
    seh_cache_kept caught now; aud17a's as fx16's. Outside the count, against fx16's outputs: `--exact 200` 113 and
    `--exact-aligned` 166, the same; `--selftest-nocap` 0 and 6 have 0x59f4d0's mutants back (fx15's outputs exactly);
    `--selftest-preesc 3`'s samples move back with the twenty ((b) 307 -> 326 proved, (c1) 9 -> 10, (c2) 15 -> 16) and
    the same CHECK on 0x56ed30; `--selftest-calleestack` as fx15's (SEH_SCOPE off); `--selftest-dforder` has more
    nodes (41866), the table injective, none of its 30 mutants proved; the others the same. The gate (`--same-exe
    --syntax64`) passes (exact 6298, the sections the same, syntax64 39 of 39); linkcheck and `scan64.py --check`
    pass.
  - **Unit aud19a's audit of fx17, unit fx18's fixes and the maintainer's decisions 186 and 187 (2027-01-01).** Unit
    aud19a (on fx17's code) found two roots, each with counterexamples proved with every switch on and different when
    run: seh_why's stack cells kept a value at its exact key only, so the chain's value or a registered record's address
    reloaded through a copy of esp (Z_chain_alias), as two unaligned halves (Z_chain_split, Z_rec_split,
    Z_rec_split_call) or moved by `pop dword ptr [m]` (Z_chain_popmem, Z_rec_popmem) lost its class; and fx17's
    move-only rule asked the chain's own class, so the chain's value a callee returns (of the TIB's class in the caller)
    was copied bit by bit past it (Z_chain_ret); Z_chain_arg (the caller hands F its live record's address) for the
    maintainer, and a callee's cpuid or rdtsc, which fault by the system's setting, not a fault point
    (P_aud19a_fault_cpuid). Unit fx18 closed both roots by construction. Root 1: one memory model for the frame cells
    (seh_why's put and load): every store (a mov, a push, a pop to memory, a string instruction's run, an x87 or SSE
    store, a callee's) updates every cell it may touch, the bytes at a known position set and every overlap weakened to
    the stricter class, one at a position the walk can't place weakening every cell and the class a cell not seen
    written may hold (@ucls); a load that overlaps a cell otherwise, or goes through a pointer the walk can't place (a
    frame-derived copy of esp included), takes the class of every cell it may read; the x87, MMX and SSE registers are
    one place (@vec); a callee writes its argument cells (OWN_ESP's offsets, or all of them), every cell where it is
    handed the frame, and below esp, with the classes it may read and return (seh_rtib's "arg" and "vec" now too). Root
    2: chain_read asks one class, that of every value that may hold the chain's (the chain's or the TIB's: fs:[0]'s
    load, a load through the TIB's address, a callee's return, code outside the code read's with SEH_OUTSIDE, a value
    rebuilt under root 1), in a register, a memory operand's load or @vec. Decision 187 (Z_chain_arg and aud18a's note,
    a write to the caller's record through esp above the arguments, Z_rec_caller_esp: ASSUMES, D187_CASES) is read so:
    the record fs:[0] holds is no cell a callee reads or writes, what a callee reads of the chain's class is a frame
    address, and below esp a callee leaves the chain's value only while a record of the frame may be registered; without
    that reading root 1 cost 0x4238e0 (its callee's callee 0x497b50 read, through an ebp the walk can't place, the
    exception frame its own callee 0x494b20 had left below esp, as the chain's value). Decision 186 (FPSTAT_PUSH on,
    FPSTAT_ENTRY): fp_tags walks each side's code over the eight registers' tags from an entry where only the registers
    the code reads before it writes them are valid, fp_ret summarising a callee's tags relative to the state it is
    handed (its callees and tail callees to eight deep), and a push onto a register empty on every path loads its value;
    X_fs_push_full ASSUMES (D186_CASES), an overflow of the function's own or a callee's refused (X_fs_slot_wrap,
    X_fs_arg_full, X_fs_callee_full, X_fs_handed_full, X_fs_tail_full, X_fs_unb_read). The ruling: cpuid and rdtsc in
    FAULT_KERNEL's list (FAULT_CPUID, on; `--no-fault-cpuid`). fx17's open points: the Emu's fxch raises #IS (masked) on
    an empty register, so fs_val in fxch has a case (X0_fs_fxch_control, proved only with it; X_fs_fxch_empty); an
    expected-failure pin counts in the harness's total. Counts (`progress.py --no-write --list`): fx17's code (aud19a's
    base) 6494; the roots with decision 187 6494, the same list (6493 with the first cell model, 0x4238e0, above); with
    decision 186 as well 6494, the same list; with the ruling too 6494, the base's list exactly (the list file byte for
    byte): all eighteen of fx17's FPSTAT_PUSH list back (without fp_ret's callee summaries six stay lost, 0x458b20,
    0x5399b0, 0x53fd30, 0x59f4d0, 0x5ac5a0 and 0x5ad2d0, each pushing after a call); the ruling free. SEH_CALLEE_FRAME
    (off; `--seh-callee-frame`: a callee OWN_ESP's walk refuses or does not follow may write any cell of the frame, not
    only its argument cells and the cells its code reaches through its esp or ebp) costs four (6490: 0x4238e0, a cell
    such a callee may write read back as the chain's value and used as an address; 0x599620, 0x5acec0 and 0x5acf70,
    DynoScene's and ConvexMesh's constructors, a frame address such a callee may leave handed to a callee while the
    constructor's record is registered), so it is off, for the maintainer ([decisions.md](decisions.md), Open). Checked
    by hand (llvm-objdump): MtxMul (0x423b20) keeps at most two registers valid and calls only after its last x87
    instruction, so each push from its empty entry loads its value whatever order the two sides sum in; 0x5ad2d0's call
    to 0x59b2d0 (`lea eax, [ecx + 0x20]; ret`) and 0x458b20's to 0x49aa30 (no x87 instruction, its callee summarised
    too) leave the tags as handed, so the `fld` after each call pushes onto an empty register. The harness: 599 of 733
    by default (134 expected failures, 15 ASSUMES); 62 of its 79 modes run on the final sets, each exits 0
    (--no-fpstat-push and --no-fpstat-entry, run alone, too); the rest not run on them (--mutants, --no-fault-cpuid,
    --seh-callee-frame among them); its sweep of the modes found two gaps in fx18's own sets, fixed: three of its cases
    refused by the main proof too (FX18_MAIN: Z_chain_pop_unknown, Z_rec_pop_unknown, Z_chain_vec; they do not isolate
    seh_why) and FX18_CASES2's must-refuse cases open with FPSTAT or FPSTAT_PUSH off. fx17's XPASS: X_fs_push_full with
    --no-fpstat-undef is refused there by the fld1's undefined C0, C2 and C3 (each instruction's own symbol), so not
    ASSUMES in that mode; FX17_CHAIN_CLOSES are refused with OE_FLOW off whatever FAULT_CTX (fx17 had them closed only
    with both off); X_fip_fault_pair with FAULT_CTX off is refused by FPSTAT_PUSH only without decision 186's entry
    state. fx18's own 30 mutants of the new code: 22 caught by default, 24 in the modes that isolate them (put_ucls_off
    with --no-seh-deep, bcls_chain_off with --no-seh-restore); missed, put_overlap_off (load's overlap rule takes the
    class of every cell a load overlaps), put_framex_off (@ucls: a cell not seen written, the return address at the ret
    too), callee_arg_off and d187_none (the chain's value or a frame address handed to a callee is refused at the call
    whatever SEH_DEEP and SEH_RESTORE), pop_framex_none and chain_read_vec (their cases FX18_MAIN's). The older runners:
    as unit aud19a's counts but: fx17's fs_push_off caught now (FPSTAT_PUSH on), its fs_push_stale, chain_read_mem and
    chain_src_addr anchored on lines the new code changed (re-anchored copies not run), chain_dst_any missed (the pin's
    store of the chain's value to a global is refused at the ret instead: after it every load may hold the chain's
    value, the return address's too); aud18a's fs_idiom_mask caught now; fx14's seh_frcall_off and seh_freed_all_off
    masked by SEH_RESTORE (seh_frcall_off's G_seh_rec_callee proved with the mutant and --no-seh-restore: caught there),
    seh_deep_both_off by root 1 (G_seh_callee_callee refused without SEH_DEEP), seh_tmem_chain and tail_tib_ok on
    changed lines; fx16's, fx15's and fx15's old runners, and aud18a's SEH_SCOPE batch, the same; fx14's old ones,
    aud17a's, fx13's and aud19a's pin mutants not run. relocsafe_test 254 of 254 (2 ASSUMES), dfequiv_audit_test 151 of
    151 (1 ASSUMES), its --mutants 70 of 70 caught, --no-callee-saved 143 of 152 (9 XFAIL), fx17's. The selftests (but
    lincross) run: as fx17's outputs but `--selftest-dforder`'s nodes (44562, 30 mutants, none proved, the table
    injective: FPSTAT_PUSH's nodes) and `--selftest-calleestack`'s reasons for the original's aligned functions whose
    SEH check refuses them (238 decoded, as before; root 2's `used other than moved` in place of some older reasons);
    `--selftest-cookie 3`, `--selftest-sse 3`, `--selftest-fs 3`, `--exact 200` and `--exact-aligned` not run. The gate
    was not run (no file it builds changed); linkcheck and `scan64.py --check` pass.
  - **Unit fx19's carrying out of the maintainer's decision 189 and the integrator's ruling on its points
    (2027-01-02).** dfequiv's SEH_CALLEE_FRAME goes on by default (`--no-seh-callee-frame` for the comparisons only),
    and decision 187 is read as written: unit fx18's wider reading (the record fs:[0] holds neither read nor written by
    a callee; what a callee reads of the chain's class taken as a frame address; what a callee leaves below esp taken as
    px when no record of the frame is registered) goes. seh_why refuses a call where the callee may read or write a
    registered record's cell, among its argument cells, through a frame address it is handed or, a callee the walk
    refuses or does not follow, one it may build, or through fs:[0] where its own check does not follow it (reccall), or
    may read the chain's or the TIB's value through a frame address it is handed (chainframe); what a callee reads it
    may leave at its class; what it leaves below esp through fs:[0] is the chain's value whatever the frame's records.
    The integrator ruled that 187's last clause covers the code proved only, not a callee the walk refuses (a narrowing,
    free: such a call is refused while a record may be registered; unit fx19 had first kept the clause for a callee, as
    ASSUMES, and measured the narrowing free). The new cases showed a hole in seh_why's early exit: a callee whose walk
    leaves the chain's value below its entry esp, returning none, left a caller with no fs: prefix unchecked; seh_rtib
    names that now ("below"), and the caller's walk runs as for a callee returning the value. The count: 6490 of 6808,
    the four of unit fx18's measurement and nothing else, with the ruling too (and without "below", and with 187's
    clause kept for a callee: the same list): 0x4238e0 (DebugSupport::Process: the chain's value a callee's callee
    leaves below esp, read back and used as an address at 0x423aa3), 0x599620 (DynoScene::DynoScene: the chain's value a
    callee the walk refuses may write into the frame, used as an address at 0x5996e9), 0x5acec0 and 0x5acf70 (the
    ConvexMesh constructors: the same value in a register at the calls at 0x5acf47 and 0x5acff7). Function by function
    with `--no-seh-callee-frame`, 0x599620 is accepted and the other three stay refused (the ConvexMesh ones by reccall
    at `call dword ptr [edx + 0xc]`: a virtual call's 64 argument bytes hold the registered record). Outside the count,
    accepted while SEH_SCOPE is off (the ruling): with `--seh-scope` the SSE2 frame 0x5ba0e9 is refused by "below"
    (__SEH_prolog leaves fs:[0]'s value below its entry esp, in cells the call does not place), for the unit that
    rebuilds SEH_SCOPE with __SEH_prolog's frame. The harness: Z_cframe_write and Z_cframe_leave (SEH_CALLEE_FRAME's two
    halves), Z_rec_callee_read, Z_rec_callee_arg, Z_chain_below, Z_chain_below_handed (each PROVEN on fx18's code and on
    the first half's), Z_rec_callee_global (PROVEN there with `--no-seh-restore`) and Z_rec_callee_above (PROVEN before
    the ruling), refused now, their controls the cost; P_seh_real's constructors refused. 607 of 749 by default (142
    expected failures, 15 ASSUMES); all 81 modes exit 0 on the final code (`--mutants` 101 of 101 caught), the same
    verdicts as before the ruling but Z_rec_callee_above's. Against unit fx18's sweep: 60 modes the same but fx19's
    cases; the 17 modes it ran empty or not at all, run on fx18's code for the comparison, the same but `--no-fpstat-ret
    --no-fpstat-undef` (failing on fx18's code: decision 186's X_fs_push_full ASSUMES again there, FPSTAT_RET comparing
    at the ret, and X0_fs_fxch_control proved; the sets follow FPSTAT_RET now) and `--seh-scope` (the SSE2 frame above;
    `--seh-scope-abi` too: P_seh_scope and aud18a's control expected failures, each of aud18a's holes refused with the
    frame); `--seh-outside`'s P_walk_depth, a failure in fx18's sweep too (its controls that call through a pointer
    refused by seh_why since fx18's root 1), an expected failure there; the two `--no-seh-callee-frame` modes have no
    counterpart (fx18's default), and fx18's code with `--seh-callee-frame` gives the final code's default verdicts.
    fx19's own 21 mutants of the new code: 9 caught (reccall_off, reccall_args_off, fxl_d187, both_d187, bcls_fx18,
    below_off, below_cells_off, unb_rec_excl, the code before the ruling, and unb_off), the same with `--no-seh-deep`,
    and unb_rec_off too with `--no-seh-restore`; missed, readable_rec_out, reccall_wr_off and ccls_d187 (equivalent: a
    registered record's cell among those the callee reads or a followed callee writes, or the chain's value in its
    argument cells, is refused at the call already), reccall_framey_off and chainframe_off (masked: a callee handed a
    frame address while a record is registered may read its next, so every frame cell may hold the chain's value and F's
    ret refuses), unb_rec_off (masked by SEH_RESTORE: the record's handler cell the callee may write is refused at the
    restore) and unb_rec_all (masked by @ucls), unb_leaves_off (masked by the ruling's refusal in Z_cframe_leave),
    reccall_viafs_off (no case: every form tried is refused first by the callee's own check or the main proof),
    below_tail_off (a tail case tried, refused with the mutant too), wr_rec_excl (equivalent: a cell a followed callee
    writes is among its argument cells, refused already) and rtib_default_fx18 (the default for a callee under its own
    walk: no case reaches it). The older runners, fx18's unrun batches (mutextra.sh's items, fx14's, fx16's old ones,
    aud17a's, fx13's, aud19a's pin mutants) on the final code: as aud19a's counts but fx14's seh_frcall_off and
    seh_freed_all_off, masked since fx18 by SEH_RESTORE and now, with `--no-seh-restore`, by the callee that may read
    the record's next through a handed frame address (G_seh_rec_callee refused at the ret; fx18's code with the mutant
    proves it); fx13's back_sign, whose catch on fx18's code is P_seh_real's ConvexMesh constructors (refused by
    decision 189 anyway); fx13's chain_store_ok, framex_ok and reg_next_any and aud19a's chain_push_esp and
    chain_dst_any, missed on fx18's code too (root 1's model refuses their cases elsewhere); fx14's seh_tmem_chain
    missed, as on aud19a's code; anchors fx18's code moved (fx13's tmem_off, aud17a's regd_any_writer, fx16's old
    seh_cache_kept; the others BAD as on aud19a's runs), and the re-anchored copies run: fx17's fs_push_stale,
    chain_read_mem and chain_src_addr caught, fx14's tail_tib_ok caught (P_seh_rules) on fx18's code and on the final
    one. The selftests, on the code before the ruling (on the final code `--exact 200`, `--exact-aligned` and ten more,
    the same outputs; `--selftest-calleejt 4`, `--selftest-calleestack`, `--selftest-cookie 3`, `--selftest-sse 3` and
    `--selftest-fs 3` not rerun there, stopped when the disk ran low): as fx17's and fx18's outputs but
    `--selftest-dforder`'s node and probe counts (they vary from run to run: fx18's code gives 44022 nodes here, 44562
    in fx18's run; the table injective, no mutant proved, no trace), `--selftest-calleestack`'s reasons for the aligned
    functions the SEH check refuses (238 decoded, as before), `--selftest-fs 3`'s funclet mutants (one more of each
    kind, every one UNPROVEN: the functions drawn from those that use fs: and prove), `--exact 200` 108 of 200 (fx17's
    113: five x87 functions, FPSTAT_PUSH's entry state, unit fx18's, the same on fx18's code) and `--exact-aligned` 165
    of 315 (fx17's 166: 0x498d50 FPSPlayer::ResetToMtx, whose callee 0x497b50 calls 0x494b20, a function with its own
    C++ EH record refused by each half of decision 189 alone, so both callees' registers may hold the chain's value,
    seh_rtib's default). The gate passes (`--same-exe --syntax64`, exact 6298 unchanged); relocsafe_test,
    dfequiv_audit_test (and its `--mutants`, `--no-callee-saved`), linkcheck and `scan64.py --check` pass.

  - **The audit aud21b, and unit rs16's fixes (2027-01-02)** (relocsafe.py "Unit rs16"; offsetmatch.py "Unit rs16";
    decisions.md). The audit aud21b read relocsafe.py and offsetmatch.py after unit rs15 and found 7 kinds of hole, 13
    expected failures in relocsafe_test.py (AUD21B_*, each with a control): an index of scale 1 with no base through a
    frame address taken for a frame object's element (I: `[ecx*1 + d]`); `pop dword ptr [esp]` placed at the esp before
    the increment in offsetmatch's walk (PM); a switch's cases read only within 64 KB of the dispatch by relocsafe's
    jump_table, so a farther case was no path of the frame walk (JT) nor of df_may_set (DT), which offsetmatch's guarded
    walk followed; the return address's mark on the status flags cleared where the five are defined though AF is left
    undefined and lahf reads it (FA); FDP and FSW left out of the x87 cells the mark is followed through (XD: an x87
    operand's address stored by fnstenv, a compare's outcome read by fnstsw); and an access through esp past `and esp,
    imm`, at a LOST depth, not judged, though `mov esp, ebp` takes the path home (AL). Unit rs16 closed them on the
    integrator's rulings, each by construction and with a switch that turns it off for comparisons: I, Acc normalises an
    index of scale 1 with no base to a base where decode() makes the access (RELOCSAFE_NO_INDEX_BASE=1); PM, pop m32's
    row carries the SDM's "after the increment" (RELOCSAFE_NO_POP_SP_AFTER=1); FA, AF its own mark (RA_AF; offsetmatch's
    "af"), read and written by _insn_status's flags as RA_FLAGS is, cleared only by an instruction that defines AF
    (RELOCSAFE_NO_RA_AF=1; RS15_pin_flags_handed_control's `xor eax, eax` became `sub eax, eax`, the control, not the
    rule); XD, _ra_x87_cells, the one rule of both walks, leaves out FIP alone (RELOCSAFE_NO_RA_FDP_FSW=1); JT and DT,
    one reading of a table: offsetmatch.table_guards walks a function once, tracking the guard on every path into each
    dispatch, and relocsafe.jump_table, image_succ (every image walk, frame_walk, df_may_set) and callee_pop_balanced
    take its entries, a dispatch with no guard refused, CallGraph.body's dwords (table_dwords) capped at JT_CAP, refused
    past it, RS8_jump_table_cap's intent (RELOCSAFE_NO_GUARDED_TABLES=1); AL, _ra_step places an access through esp at a
    LOST depth anywhere, a push there and a copy of esp made there too (before, no copy: a store through it was not
    judged either) (OFFSETMATCH_NO_LOST_ANY=1). AL alone lost two counted functions, GUI_GetLegoCount 0x45e680 and
    NuRndrSphereMtx 0x5436f0: R6 needs the pop of the CRT's _ftol2 (0x5b4d0c, `push ebp; mov ebp, esp; sub esp, 0x20;
    and esp, -16`, stores through esp, `leave; ret`), which became none. So unit rs16 modelled the aligned frame (AD):
    `and esp, imm` makes each depth D the interval (D, D + ~imm), tagged so that no assumption takes it for the entry
    esp (_at_entry; LOST past a call through a pointer), a copy of that esp keeps the interval, and _ftol2's stores are
    placed below its return address (OFFSETMATCH_NO_ALIGNED=1: LOST, as before); a push at an interval's depths now
    drops every slot it may overlap. On the way, R6's own depth walk, made to refuse an interval, refused a depth not
    known too and lost 0x510600 on one measure (fixed: only an interval refuses). The gaps: offsetmatch's seh_store and
    R6 (_esp_operand) read the table's rows, not capstone's access marks (OFFSETMATCH_NO_ACCESS_ROWS=1), and unit rs15's
    scan is a command, `tools/insn_table_check.py`: it walks every function of the report in both images as the walks
    read code and sorts each instruction by its form (on a row, refused by design, no row; exit 1 on a form with no
    row): 505782 and 504385 instructions (the guarded reading of the tables reads fewer than the 64 KB one: unit rs15's
    scan, 505948 and 504551), 373 forms, all on a row but the SEH registration, refused by design. Measured (progress.py
    --no-write --list) on the base, after the six rulings (6407: AL's two), with AL behind a switch (6409), after AD
    (6408: 0x510600, R6's depth walk's refusal, fixed) and on the final code with AL on and off: **6409 of 6808**, the
    counted and fragment lists the base's; the relocsafe list differs in one line, the first reason for 0x5608a0
    instNuGCutCamSysUpdate (another DEAD_LEFT, through the guarded tables; still rejected, dfequiv counts it).
    **Checks:** relocsafe_test.py 1063 of 1063 (40 new RS16_* cases; the 13 AUD21B cases off the expected failures, each
    failing on the code without its fix: its switch, or for the aligned store both AL's and AD's), and no failure and no
    unexpected pass under any `RELOCSAFE_*` or `OFFSETMATCH_*` switch (73 runs; the expectations of three older cases
    set on the way: RS9_om_aligned_restored's with AL but no AD, RS16_om_lost_copy's, RS16_ra_af_pushfd_control's);
    dfequiv_audit_test and dfequiv_nocap_test (by default, `--no-callee-saved`, `--mutants`) the same as unit rs15's
    line for line, and every selftest but lincross too, but `--exact-aligned`, the positive control, which proves 153 of
    315 (unit rs15: 148): CUT_ResetCharacters 0x41d9f0, CUT_EvalCharacter 0x41db20, shakeBig 0x41e270, shakeSmall
    0x41e320 and deathShockWave 0x41e3d0, exact functions, proven now that the walks read a switch by its guard (with
    RELOCSAFE_NO_GUARDED_TABLES=1 shakeBig is unproven, as before). The mutant runners (every earlier unit's, unit
    rs15's and the unit's own): each earlier runner's verdicts are unit rs15's but for 17 mutants whose anchors the unit
    rewrote, each ported to its own runner (caught there, but two: rs10's guard kept on a jcc's taken edge, sound, as a
    jcc writes no register, and rs15's pushfd of the flags, untested before too), rs15's three of T (not reached by
    default: the table half of finfo's fallback runs only with RELOCSAFE_NO_GUARDED_TABLES=1, where all three are
    caught), port11's two of seh_store's capstone path (behind OFFSETMATCH_NO_ACCESS_ROWS=1 now: ported to the row path,
    caught) and two untested before, now caught; the unit's own 72: 57 caught, 17 new cases pinning the ones its first
    cases missed, and 15 not caught, each equivalent or stricter (relocsafe's pushfd, where the frame walk loses esp and
    offsetmatch's walk answers; AF's read mask, which every flag reader the code holds has; FDP or FSW alone, never the
    only x87 cell an instruction reading the mark writes, but for a store through it, which is refused first; a copy's
    tag, which nothing reads; a slot a push at an interval may overlap, where the walk keeps none) but two: R6's depth
    walk at an aligned depth (it refuses one; a pair through find would pin it) and a push at a LOST depth that kept the
    slots (no case found that reads one back). `tools/insn_table_check.py` exits 0; `tools/gate.py --same-exe
    --syntax64` says GATE PASS (exact 6298, .text and .data the same, the 64-bit count 39, the baseline's); linkcheck
    and `scan64.py --check` pass.
  **The hook DLL hooks only what is counted** (Chris's decision, 2026-12-23, "Align with the rule";
  unit h01). Every `progress.py` run writes `build/counted.json`, the counted functions stamped with
  the report it counted (its sha256 without reccmp's per-run timestamp); `tools/hook.py` hooks a
  function that isn't exact only when it is listed there, and refuses to build from a missing or
  stale list (`tools/smoke.py` recounts first when the list is stale). So what this check rejects
  runs as the original's code until it is proven: 38 functions on 2cdc7484 (the 40 less
  `fnGUIWindowAlign` and `fnGUIWindowVAlign`, which reccmp scores partial and were never hooked),
  6402 -> 6364 hooked. It is the intersection with the old rule: functions counted only through
  dfequiv on a partial reccmp score stay unhooked. Exact functions are hooked whatever the list
  says, as it leaves out reccmp's library entries (18 hooked exact ones: std:: and D3DX header code).
  Tests: `tools/relocsafe_test.py` (85 cases: real hunks, the audits' constructed cases, each run
  on both sides under unicorn when it was built); the audits' fuzzers (build/scratch/audit/) found no
  accepted function that executes differently in the final runs (fuzzC 80000 pairs, cgfuzz
  30000 call graphs, fuzzA 20000 callees, x87mut 40000, intfuzz 40000).

- **An inline's out-of-line copy at an unmarked address (`call <OFFSETnn>`) isn't a source
  difference if its code equals our callee's.** `tools/offsetmatch.py` R8 bounds it by
  decoding and compares it. A `// FUNCTION:` marker on the header inline doesn't work: reccmp
  reports "debug data out of sync", because the inline's lines map to many addresses.

- **reccmp reads the original over *our* function's length** (confirmed 2026-11-29 by an audit,
  disassembling the originals). When ours is shorter, the original's tail is cut off and our
  closing `pop`/`ret` show as ours-only. 213 uncounted functions show it. Read a lone trailing
  `ret`/`pop` in ours-only as this artifact: the real difference is elsewhere, plus whatever
  made ours shorter. `tools/permute.py` ranks over the original's full Ghidra extent; the
  reported score doesn't.
- **A constant that falls inside our image prints as a data symbol on our side** (`and ecx,
  0x700000` shown as `mtl_store[542].desc+112` in `NuMtlRenderSorted`), so the line counts as a
  difference that no source change fixes.
- **A static function's register-passed parameters (eax/ecx/edx) don't follow source parameter
  order.** `eduiDrawDisabled`: all 24 orderings of four parameters gave the same assignment or
  worse (2026-11-29).

- **`tools/build.py` doesn't rebuild when only flags change.** After editing a
  library's flags in `PROJECTS`, touch its sources, or the old objects are compared.
- **A call into the CRT shows as `<OFFSET8>` until `src/library.h` names it.** Identify
  the routine from its code before guessing: `ReadSplineSet`'s name check looked like
  `strcmp`, but MSVC expands `strcmp` inline at `/O2`, and `0x5b5820` turned out to be
  `strstr` (the found test is `!= NULL`).

- **reccmp scans every source file under `src/`, hidden ones included** (the build skips
  dot-files). A scratch copy of `nufile.c` left there as `.min_nufile.c` duplicated
  markers, and reccmp dropped the real ones ("Dropped duplicate address"). Keep scratch
  files out of `src/`.

- **A function signature split over several lines after a marker silently drops the
  marker**, and the parser loses the next marker in the file too (no warning; the
  addresses just show as `<OFFSET>` in callers; `--verbose` says "Failed to find a match").
  Keep marked signatures on one line, however long (`NuLightFogG` hit this again,
  then `instNuGCutDebrisLocatorUpdate` and the stub `AddVariableShotDebrisEffectTimed3`).

- **`NuRndrPopCoordMode` callers keep one differing line.** The original reads
  `nurndr_coord_mode[sp - 1]` as `[eax*4 + 0x348f7f4]`, an address with no symbol. Our
  build resolves the same address to whatever global the linker put in front of the
  array (`nurndrq_skip3d`), so reccmp counts it as a difference (`NuQFntPrintCharW`
  99.79%, `NuLgtLaserDraw`).
- A `STRING` marker must be followed by a line with the literal; one in front of a macro
  that expands to `__FILE__` made reccmp drop the whole function. Put those at file
  scope with a comment instead (`listman.c`, `nufile.c`).
- Float constants in the original are only recognized via `build/orig-floats.csv`
  (`tools/floatconsts.py`), since the exe has no relocations.
- **Uninitialised globals are commons, placed in the linker's own order; `= 0` keeps a
  global in its object's `.bss`, in source order.** The original's far `.bss` range
  (`0x36xxxxx`) holds the commons, the per-object `.bss` (`0x96xxxx`) the explicitly
  initialised ones; the PS2's `.data` placement of a zero global is a hint that it had an
  initialiser. It matters when code reads one global through another's address:
  `NuQFntPrintEx`'s inlined pop reads `NuQFntModeStack - 4`, which the original labels
  `NuQFntCSModeStack[15]`; with the `qfnt` scalars as commons ours put another global in
  between (98.85%), with `= 0` on the scalars the two arrays became neighbours (100%).
- A reference to `global - offset` (e.g. `NuTrigTable - 4` from a loop counting from 1)
  isn't mapped. The code is identical, but it shows as ~92% (`NuTrigInit`) or ~97%
  (`NuPow`, which writes its ring buffers through `pow_x - 4` etc.), ~95%
  (`NuFileOpenSize`'s `file_info[fh - 1]`) and ~90% (the PC critical sections,
  `criticalsections[id - 1]`). Candidate for an upstream reccmp improvement; meanwhile
  `tools/offsetmatch.py` proves these identical (same offset from the same global in
  both builds), and progress/hooks count them as effective.
  - It also accepts offsets past a global's end. A loop end such as
    `&tinfo[3000].d3dtexture` gets named after whatever global follows the table:
    `BitCountTable[36]` in the original, `render_state+4` in ours.
  - It also accepts a function's own jump and data tables at the same offset from
    its start. reccmp numbers their `<OFFSETn>` labels differently once one other
    address goes unnamed.
  - It tries every 4-byte window that covers the changed bytes, since two addresses
    can share their top byte.

## Open questions

- **`NuPPUnpack` (46%) keeps a dead store that MSVC removes from ours.** **Answered in round 69:** the work stack pointer is stepped as an unsigned integer (`XSP.l -= 2; *XSP.hP = 0;`, the 68000's subq), which hides the target from dead-store removal; the pointer forms are dropped. The frame and registers still differ. The work
  buffer, the 0 count stored in it, and the PS2's header push and chunk-end loop are
  all dead on PC, because the loop always reads 0. Ours loses all of them. The original
  keeps the buffer, the cookie frame and the 0 store, through a pointer in `eax` (`lea
  eax, [esp+0x8e]; mov word ptr [eax], 0`). A `volatile` store keeps them but isn't
  the original's spelling. The `REG` unions alone don't stop the elimination.

- **A one-case byte switch as `movzx eax, al; sub eax, 0x82; jne`.** **Answered in round 69:** a switch with a second case above 0x82 that leaves by `continue` (FixDisplayListBuffers exact). The second value leaves no trace; extra cases that `break` give `cmp al, 0x82`.
  `FixDisplayListBuffers` (74%) tests a display list item's type that way; ours
  narrows to `cmp al, 0x82`. Casts to `int`/`unsigned`, `& 0xff`, a local `int type`,
  extra empty cases, `default:` and an inlined helper with an `int` parameter all
  gave `cmp al`.
- **When does MSVC align the frame to 8 without a `double`?**
  - `NuAnimBuffEvaluate_3` opens with `push ebp; mov ebp, esp; and esp, -8; sub esp,
    0x45c`. It has no 8-byte local, and its slots are all accounted for. Ours, same
    size, isn't aligned (32%).
  - Minimal tests (`tools/msvctest.py`) align with a 1 KB local array cleared by
    `memset`, plus a local vector filled from memory with an `fchs`/`fstp` component.
    The same with constant stores doesn't align. A `double` local, a struct with a
    `double` union, or memset of it alone don't either; plus a constant float store,
    they do.
  - The heuristic isn't pinned down, and none of the vector-copy spellings we tried
    in the function triggered it.
- **Header statics the original's linker folded (`NuMtxCopy`) can be called from any file.**
  The `0x414140` marker sits in `numtx.h`; each object that calls it gets its own copy
  in the scored exe (we link it `/OPT:NOICF`; the original folded them; corrected 2026-12-22:
  the hook DLL links `/OPT:ICF` and folds its 24 copies into one; corrected again 2026-12-22: the
  scored exe links `/OPT:ICF` too, its 25 copies fold into one, and reccmp pairs that one with
  `0x414140` at 100%, so what follows describes the NOICF link; offsetmatch's rule stays for a
  header static whose copies do not all fold). reccmp finds a function by the line of
  its marker, so with two copies it logs "Debug data out of sync", drops the match and
  `NuMtxCopy` leaves the report; callers then show our copy against the raw `0x414140`.
  `tools/offsetmatch.py` handles it (see its docstring): for every header-annotated
  function with several copies in the map whose bytes equal the original's, a differing
  `call`/`jmp rel32` to the original address and to any copy counts as identical, and the
  function itself is added as identical to one copy. `progress.py` counts these as
  effective, `hook.py` hooks them, `regress.py` doesn't flag them (reccmp's raw score for
  such a caller stays below 100%, e.g. `NuCameraSetEx` 99.5%, which is where `NuMtxCopy`
  callers show as `=`). Call `NuMtxCopy` freely (`vfx_sys.c`, `debris.c`, `nuanimbuffer.c`
  do). Limit: only copies with address-free code (no relative calls or globals inside)
  are recognised.
- **ICF in the hook DLL only (2026-12-22).** `tools/hook.py` links the DLL `/OPT:ICF`, as the
  original was linked: identical copies become one body, so a call our code makes to a per-file
  copy (`vfx_sys.c`'s `VuMtxRotateX`/`Y` against `debris.c`'s `0x4e35d0`/`0x4e36c0`, each object's
  `NuMtxCopy`, a derived class's destructor) reaches the body hooked for the original's function.
  The DLL has 193 fold groups, 72 of them holding a hooked function. No two hook-table entries
  share a body. No group spans two original functions by the hook table, reccmp's pairing or
  aligned calls. Vtable slots suggest two harmless over-folds: `SoundManager`'s deleting
  destructor (`0x4a1530`) joins `EffectsManager`'s (`0x42f240`), and `CursorTool::Initialise`
  (`0x5366d0`, a `jmp` in the original) joins the empty `ret 0xc` body. `0x414140` itself is not hooked: under NOICF it is missing from reccmp's report,
  so the DLL's one folded `NuMtxCopy` runs unhooked. `tools/build.py` keeps the scored exe
  `/OPT:NOICF`. (Corrected later on 2026-12-22: the scored exe links `/OPT:ICF` and `0x414140` is
  hooked; the next item.) ICF there cost 178 counted functions (6539 to 6361; exact 5925 to 5394), all
  of them naming and pairing artifacts of identical code:
  - `__real@00000000` folds with the wide string `L""`, so reccmp shows 0.0f as
    `L"\x00" (WIDECHAR)` (717 functions; 91 drop out of the count);
  - the `NuPCEmptyFolded` stub (`0x585070`) folds into the empty functions and loses its
    pair: 70 of its counted callers then call `Thing::Display` against an unnamed address;
  - an annotated function whose fold keeps another object's copy leaves the report, because
    only the kept copy's line numbers survive (16 counted, e.g. `LinkedList<Island>::Remove`).
  Counting through these needs a counting-tool change. MSVC 7.1's ICF folds read-only data
  too: identical vtables and constants. Linked with ICF, our `GUIInteraction`/`GUIActionList`/
  `GUIQueryList`/`GUINamedList`/`GUIWindowList` tables fold to one, as the original's do at
  `0x5d9098` (the DLL binds the annotated `GUIWindowList` table to the exe's and folds the rest). No
  code compares vtable pointers. The one function-pointer identity test,
  `charbaseIteratePOIData`'s `ChannelFn == handler`, has no folded callback.
- **ICF in the scored exe (2026-12-22, c01).** `tools/build.py` links `build/Bionicle.exe`
  `/OPT:ICF` too (Chris's decision). The fold changes no object code: every function the NOICF link
  of main and the ICF link with the changes below both have is the same code apart from addresses
  (compared symbol by symbol over the two maps). What changed is which names share an address, and
  the counting tools pair through it, each rule with the evidence it needs (docstrings of
  `tools/reccmp_fixes.py`, `tools/offsetmatch.py`, `tools/hook.py`):
  - a float constant whose address carries other folded names (`__real@00000000` with `L""` and
    std's int zeros at one address) is typed and named by its `__real@<hex>` public when the bytes
    there are that constant (`float_constant_nodes`); before, reccmp showed 0.0f as `L"\x00"`;
  - an annotated function still unpaired after reccmp's pass pairs with our address of its symbol
    (or its unique name) when the PDB shows a fold there (several publics or `S_GPROC32` names at
    that code address) and no other function is paired there (`match_folded_aliases`; 19 pairs, e.g.
    `GUINamed::~GUINamed`, `LinkedList<Island>::Remove`, `_matherr`);
  - `operator delete` (`0x5b52d2`) is a `SYMBOL` LIBRARY marker (`??3@YAXPAX@Z`): by its text it
    never paired, and with the placement deletes folded away the callers' `(2)` naming went too;
  - offsetmatch's R8 pool constants accept any `__real@` name the fold put at the address;
  - source, not tools, where the fold showed a real difference: `NuPCEmptyFolded` (`0x585070`) is
    defined in `d3dCalls.cpp` with the original's /Od body (`push ebp; mov ebp, esp; pop ebp; ret`),
    so it no longer folds into the plain `ret` functions; `GUIMovie` overrides `Initialise` (empty,
    the original's slot is `0x5af030`) and `Unload` (`0x4b4a00`, `return 0`): without them its
    vtable equalled `GUIStyle`'s and folded, where the original keeps `0x5d9210` apart.
  Count: 6539 of 6789 (NOICF) -> 6542 of 6790; reccmp exact 6088 -> 6218. Against the NOICF list no
  function is lost; gained are `GUIMovie::Unload`, `NuPCEmptyFolded` (both exact) and
  `DebrisDrawCalculateClipBoxes` (`0x4e68f0`, effective: once the `NuMtxCopy` call is named the rest
  is two moved instructions, `and eax, 0x7fffffff` past `faddp` and `push edx` past `fadds`; dfequiv
  does not prove it); 85 move from effective to exact (calls to the folded `NuMtxCopy` and to
  callees and vtables the original folded); 6 proven by dfequiv become reccmp-effective and are
  still PROVEN. `NuMtxCopy` pairs with `0x414140` at 100% and is hooked, so a plugin hooking that
  address sees every caller; so is `0x48e980` (`VuVecLength`, of which the original keeps one copy,
  player.cpp's: ours were two statics of one name, player.cpp's and GenWeapon.cpp's, and the map's
  name kept only GenWeapon's address until they folded). The map attributes every name at a folded
  address to the kept copy's object, so `hook.py` takes names and objects from the objects' own
  symbol tables there (without that the DLL did not link). Against the same source linked NOICF the
  hook table gains 9 entries and loses none: those two, `DebrisDrawCalculateClipBoxes`, and the 6
  dfequiv-proven functions now reccmp-effective; 27 entries jump to another name of their fold group
  (the same code); the DLL's objects are the same, and its unbound functions too but for the 7 now
  hooked. A header change can move MSVC's scheduling in another file: an inline
  `GUIMovie::Initialise` in `guimaker.h` swapped two loads in `frontend.cpp`'s
  `MapRoomStuff::Initialise` (fixed by defining it in `GuiMaker.cpp`; `regress.py` doesn't flag a
  drop under 0.5 points, so compare each function's code after one).

- **`ANI_Ani3ExtractAllNodeCurves` (61%): `AHdr` and `CurveScalesMins` swap registers.** **Answered in round 69:** the exact sibling's macro converts IValue0 once per arm, which leaves it in its slot and frees a register; the setup block's statement order gives the slots (87%).
  - Control flow and every expression match. The original keeps `CurveScalesMins` in
    `ebx` throughout and `AHdr` in `edi`, reloaded after the type-6 decoder. It puts
    `CurveFlags` in the dead `Frame` parameter slot and counts the node-skip loop down
    in `NodeNum`'s slot.
  - Ours swaps the two registers and spills `CurveScalesMins` instead.
  - No change from:
    - 400 permuter variants (+2%) or declaration order;
    - single-expression and helper-variable forms of the type-6 decoder (the original
      reads the key word once and converts `IValue0` before the blend);
    - statement order in the setup block.
  - The PS2 local list shows inlined helpers with their own `Keys`/`V`/`IBlend`
    locals. Writing them as `static __inline` functions is untried.

- **Popping arguments after storing a float result.** `NuAnimCurve2SetApplyToMatrix`
  (95.8%) calls `NuAnimCurve2CalcValEx(&set[i], atime, curveflags[i])` as
  `movsx ecx, al; push ecx; …; call; fstp [r.x]; add esp, 0xc`. Ours pops first:
  `add esp, 0xc; fstp`.
  - Minimal tests (`tools/msvctest.py`): any `char` argument widened to an `int` or
    enum parameter pops first. A `char` parameter (no `movsx`), a constant argument or
    two arguments store first.
  - No difference from casts, an enum comparison, a block-local `E k = f[i]`, an
    unprototyped callee, `?:`, the `if` order, or an `__inline` wrapper (which joins
    both paths on the x87 stack instead).
  - Marking `NuAnimCurve2CalcValEx` `__inline` changed nothing either.
  - `NuAnimCurve2SetApplyToJointTransLoc` shows the same at four of its nine call
    sites. The sites that match are the ones where our build also reloads a register
    between the call and the store (`call; mov esi, [..]; fstp; add`).

- **Mask before shift.** **Answered in round 69:** the PS2 declares NUMTL's `context` as `char`. A signed char operand with `(x & 4) != 0` keeps `and; shr`; an unsigned char or int operand folds every spelling to `shr; and 1` (NuMtlRenderSorted 94% to 98.5%). `NuMtlRenderSorted` (95.5%) passes context bit 2 as `xor eax, eax;
  mov al, [ctx]; and eax, edi; shr eax, 2`, with the 4 in `edi` that it also compares
  item types against. Every form we tried compiled to `shr eax, 2; and eax, 1`: `>> 2`,
  `/ 4`, `!= 0`, `? 1 : 0`, `== 4`, int, unsigned and char casts, and a temporary
  (`tools/permute.py --try`, 18 forms).

- **Which parameters a static gets in registers, with one caller.** **Answered in round 69:** a parameter with one use gets no register (a stand-in local had taken its uses: eduiDrawDisabled exact in the PS2's order); a static called straight from a function with a 16-byte-aligned frame gets at most two (MtxAdd gets its three through an inline, as the PS2 lists); a shared `goto` tail removes per-loop uses (AIScriptCheckReferenceScripts exact). DisplayListPrintItems: `((char)flags & 2)` gives the copy then byte test.
  `DisplayListPrintItems` (63%) takes `item` in `ecx` and `flags` in `eax` in the
  original; ours puts `item` and `fh` in registers (the three end up in the same
  callee-saved registers, with `flags` and `fh` swapped). Parameter orders, a `follow`
  local, loop shapes and the permuter changed nothing; its caller
  `NuDisplayListDrawRenderScene` (69%) only differs because of it.
  More `flags` uses do move it into `eax` (with `item` in `ecx`, as in the original):
  the end-type ternary in the loop condition, or an if/else for it. Then `fh` comes in
  `ebx` as a third register parameter, though. In the original `fh` is a stack
  parameter loaded into `ebp`, and `flags & 1` lives in `ebx`. MSVC seems to pass a
  parameter in a register only if the callee keeps it in `eax`/`ecx`/`edx`/`ebx`, not
  `ebp`. So the target is the callee's own allocation of `fh` versus `flags & 1`. A
  `goto` or `for (;;)` loop, `flags &= 1`, a nested if, and moving the `type`
  computation didn't produce it. (The PS2 inlines this helper with parameters
  `item, flags, nfilter, filter` and no `fh`; PS2 `NuDisplayListCaptureSortPriority`,
  the PC name of our `NuDisplayListDrawRenderScene` at `0x555eb0`, has `fh` as a local.)

- **Base or index first in `[reg + reg]`.** In `DisplayListLinkDynamicMtls` (effective)
  the original writes some `dlist->sort_pris[sp]` addresses with the base register first
  (`[edx + ecx]`) where ours puts the `sp * 36` register first: every access on the add
  path, and the check and unlink after a sort priority's `nmtls--`. The instructions are
  otherwise the same. No luck so far with a `pri` local, `(sort_pris + sp)`,
  `sp[sort_pris]`, `dlm->dyn_mtl_dlist.sort_pris`, moving the `sp` declaration, a
  `(dlist, sp)` helper or the global written directly (the last two were much worse).
  The sum operand-order rule above (the leaf referenced first goes first) may apply.

- **`NuDisplayListUpdateSpecial` (79%): the stack frame.** The original's frame is 16
  bytes bigger, with the matrices in the other order (`mtx_a` below `FabsTransform`). Of
  the nine `NuFabs` results, only `_00 _01 _02 _10 _20` land in `FabsTransform`; `_11
  _12 _21 _22` go to a separate 16-byte block (as if there were two more `_VUVEC`
  locals), and the y and z rows sum in another order. Nothing changed the layout:
  declaration order, `NUMTX` for `FabsTransform`, `NuFabs` inline in the sums (the later
  engine's version, 47%), a mix of both (45%), and the permuter.

- **`NuDisplayListRndrSpecial` (79%).** The rest is register rotation (the
  `NuVecAdd`/`NuVecScale` argument registers, `nurndr_forced_mtl` held in `ecx` across the
  loop), the forced-material compare duplicated per source (table entry or
  `nurndr_forced_mtl`), the level-of-detail pick's block order, and one in-place `add` to
  `add_item` that ours does as load/add/store. The permuter and batches of hand variants
  (index forms, increment forms, wind test forms) changed nothing.

- **`StateAnimEvaluate`: an argument the original keeps on the stack.** **Round 69:** its convention matches; 28 loop forms did not give the original's fully rotated forward loop (the index kept in bl and extended twice at the bottom). MSVC passes a
  static's arguments in the registers its allocator picks for them inside the function.
  `ebp` is never used for an argument, so a parameter allocated to `ebp` stays on the
  stack and is loaded at entry. Callers don't decide this. In the original, `newstate` gets
  `ebp`. That happens with plain `while` loops whose bodies end in `statechanged = 1`,
  and `if (statechanged == 0)` around the second loop. Hand-inverted `if`/`do`-`while`
  forms gave `newstate` `edi`. With the stack argument, two of its callers became exact
  (40–50% before). The function itself is 41%: the original rotates its loops further.
  So one mismatched callee convention can cost every caller; fix the convention first.

- **`NuMtlGetForcedVariant` (83%): an address-taken loop variable.** **Cause found in round 69:** MSVC 7.1 drops a caller's stores to an address-taken local when the callee is in the same file, before or after, and never reads through that parameter. The original's stores mean its caller did not see NuMtlCreateVariants' body. Held: build/scratch/held/r69c_NuMtlGetForcedVariant.diff. The original
  keeps its list cursor in its stack slot as well as `eax` (a `mov [esp+8], eax` after
  each `NuLstGetNext`), because the slot's address goes to `NuMtlCreateVariants` after
  the loop. Ours never stores it and passes the address of an unwritten slot. A
  `NULNKHDR *` cursor, a `while` loop, a union, a `VARIPTR`, and defining the caller
  first changed nothing (`volatile` is much worse).

- **`NuMtlInit` (59%): a zero register.** **Answered in round 69:** `n = 0` before the clearing loop, which runs on its own counter, keeps the memset's eax live, so each zero store takes a fresh `xor` (effective; Chris accepted the second counter). After `memset(mtl_store, 0, …)` the original
  clears `smtime[n]` and `smlist[n]` (a 24-iteration loop MSVC unrolls fully) from two
  fresh zero registers, `ecx` and `edx`, and keeps `eax` (still 0) for the next loop's
  counter. Ours reuses `eax` for `smlist`. Statement order, `0` vs `NULL`/`0.0f`, and
  the position of `numtl_nmtls = 0` changed nothing.

- **`NuUTF8ToUnicode` (33%)**: identical code with `ecx`/`edx` swapped for the source
  pointer and the byte temporary. The permuter's moves and hand variants (loop forms,
  check order, post-increments) don't change it; it was never exact (not a regression).

- **`nuheap.c`'s swapped registers.** `NuHeapAllocAlignedNamed` keeps `reqsize` in `eax`
  and the loop's block in `ecx`; ours swaps them, and the register-argument static
  `SplitFreeBlock` follows the caller (its parameter order changes nothing). Untried:
  other spellings of `size += align`, a `do`/`while` search loop.

- **`pop ecx` vs `add esp, 4`.** After a final call whose float result is returned, the
  original cleans the 4-byte argument with `add esp, 4` and we emit `pop ecx`
  (`NuPowFast`, `NuVecDist`, `NuVecXZDist`). `/G5`–`/G7`, `/Ox`, `/Gy`, `/GF` and
  `/Ob1` don't change it. Probably source-level, not found yet. More tried on 2026-11-30 with
  tools/msvctest.py; none gives the original's code:
  - C or C++;
  - `double` for NuFsqrt or NuVecMag;
  - a direct expression, a result local, or swapped arms;
  - an unreachable `return 0.0f`;
  - `/O1`, `/Os`, `/Ot`, `/Oi-`, `/Oa`, `/Ow`, `/Ob2`, `/GX`, `/Zi`.
  `/Op` and `/Og-` give `add esp, 4`, but also a 0x10 frame the original lacks. Now counted by
  offsetmatch rule R7 instead.
  The same family: after a call whose float result is stored, the original does
  `fstp [slot]` before `add esp, 0xc` and ours pops the arguments first
  (`NuGCutLocatorCalcMtx`, 97.2%; `NuGCutRigidCalcMtx`, 96.7%; `NuGCutCharAnimProcess`,
  98.6%). These change nothing: `if`/`else` or `?:` either way round,
  `curves + n` for `&curves[n]`, and all 120 declaration orders of the stack locals.
  Per-library `/Op`, `/G7` or `/Oy-` make things much worse. **`/Oa` and `/Ow` (aliasing)
  on DynoSDK (2026-11-29): both much worse** (`/Oa`: 98 exact functions lost, 5 up, 89 down;
  `/Ow`: 72 lost; trivial exact code such as `LinkedList<Island>::AddHead` breaks), so the
  physics SDK was built with the common flags too: its reload/spill residue is source shape.
  - One clue: in `NuGCutCharAnimProcess` one such store (`*startframe = … ? … : call`)
    does match. There, a spilled value is reloaded between the call and the `fstp`,
    and our `add esp` then comes after the store as well.
- `NuVecRotateX/Z`: x87 stack order at the end; not product order or declaration order.
- **`BinkTexturesCreateTiled` (58%).** The original computes the pitch and calls the
  static `BinkRoundSize` twice before `malloc`; ours moves both after it, next to where
  they are stored (MSVC treats the static as pure). Locals, defining `BinkRoundSize`
  after the caller, and passing the expression directly don't change it.
- **`BinkPlayerUpdate` (91.7%).** The original cleans up after `BinkPlayerBlit`'s 3
  arguments right away (`add esp, 0xc`) and after `BinkPlayerRender` later; ours merges
  them into one `add esp, 0x10`. Using the result, an empty statement between, and
  making the blit static don't help. Decompiling `BinkPlayerRender` into the same file
  didn't either.
- **`NuRainProcess` (97.1%).** In one drop's `mx` the original loads `NuCamAngx` after
  the `fild` of the random number, ours before. At the end of the loop the original does
  `lea eax, [..+0x14a]; inc word ptr [eax]`, ours `inc word ptr [..+0x14a]`. Both go
  away when `mx`'s sum is regrouped as `cos * 3 + (rand * k - 0.25f)`, but that changes
  the arithmetic, so they are register-allocation effects. Other term orders, the
  three increment forms and 319 permuter variants don't help.
- **`NuWindUpdateArray` (86.0%).** Two float locals take each other's stack slot, and the
  original keeps a value on the x87 stack where ours spills it. Declaration order, the
  order of factors in a product (`/O2` without `/Op` lets MSVC reassociate them;
  `a * b * m->c`, `a * m->c * b` and `m->c * a * b` all compile alike in a small test),
  and 500 permuter variants change nothing.
- **`NuFadeObjDraw` (96.4%).** The material test is `test byte ptr [edx + 0x42], 3`
  in the original and `mov al, …; test al, 3` in ours. The bitfield, a byte, short or
  int cast, `== 0`, the inverted `if`, nearby statement orders and 255 permuter
  variants all give the same code.
- **`instNuGCutSceneUpdate` (93.4%).** `gframe += cutscene->nframes` loads `gframe` first
  in ours and `nframes` first in the original; `nframes + gframe`, and moving it before
  `chain_index++`, don't change that. The `next_loaded = 0` before
  `instNuGCutSceneStart` is `mov esi, [flags]; and; push; mov [flags], esi` in the
  original and `and [flags], imm` in ours, which lets ours share the tail of the
  repeat/loop restart. Clearing it in both copy branches, or swapping the copy
  `if`, doesn't help; a 400-variant permuter run found nothing.
- **`instNuGCutCamSysUpdate`'s early index load.** Before `next_switch <
  camchanges->nchanges`, the original loads `camchanges` into `edx` and then widens the
  byte index; ours widens first. `(int)`, `(unsigned int)`, `!(a >= b)` and swapping
  the operands (which turns it into `cmp [edx], ecx; jle`) don't fix it.
