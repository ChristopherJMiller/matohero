# Design decisions

The project's standing decisions, newest first within each part: what was decided, why, whether it still
holds, and where the details are. All were made by the maintainer. The long history of matching rounds
behind some of them is in [roadmap.md](roadmap.md) ("Decisions"); open questions are at the end.

A decision changes only by a new decision: add the new one here with its date, and mark the old one
**superseded** with a pointer, rather than editing it away.

## The matching build and the gate

- **2026-12-23: the MSVC gate stays.** Every change keeps the matching MSVC 7.1 build's output: no function
  may drop in reccmp's report at a merge, and portability goes behind `#if` seams that leave the MSVC
  output byte-identical. *Why:* the matching build is the reference the ports are checked against, and
  the game's behaviour is only known to be the original's where the bytes are. It relaxes when a real
  change needs it, and the maintainer is asked then. The state at the decision is tagged
  `matching-baseline-2026-12-23`. *Status:* in force.
  [CONTRIBUTING.md](../CONTRIBUTING.md#the-gate), [parallel.md](parallel.md).
- **2026-12-24: the 64-bit ratchet is part of the merge gate.** `tools/syntax64.py --check` runs after reccmp
  in `tools/workspace.py merge`: the count of 64-bit problems in code may fall, never rise without a recorded
  decision. *Why:* every new pointer-size assumption makes a later 64-bit build dearer.
  *Status:* in force. [64bit.md](64bit.md) section 5.
- **2026-12-22: the counting check must be sound.** A function counts as matched only if it is exact or proven
  the same code (register renamings proved consistent, reordered code proved equivalent by
  `tools/dfequiv.py`); whatever stays unproven stops counting, even at a cost to the total. Changes to the
  counting tools need an independent audit before they merge. *Status:* in force. [roadmap.md](roadmap.md)
  ("Decisions", 2026-12-22 and 2026-12-23), [progress.md](progress.md).
- **2026-12-29: a call through a pointer stays unproven** (round 8's question A). `tools/relocsafe.py` keeps round
  3's convention for an indirect call, and the pointer's declared type is not taken as an assumption about what
  the callee reads. The code cannot prove it (the address-taken functions together read every register, and
  which ones a table holds is set at run time), so it would have been a new assumption. *Status:* in force.
  [matching.md](matching.md) (round 8).
- **2026-12-29: frame aliasing through a callee is proved, not assumed** (round 8's question C). dfequiv gets a
  sound analysis that a callee keeps no copy of its caller's frame address; the assumption "a callee keeps no
  pointer into its caller's frame" is not taken. *Status:* being built (round 9). [matching.md](matching.md)
  (round 8).
- **2026-12-29: an access anywhere reaches frame objects only.** `tools/relocsafe.py`'s frame walk takes an
  access that `decode()` cannot place (`bt`, `bts`, `btr` or `btc` on memory with a register bit offset, a VSIB
  access) as it takes an indexed frame access: it may reach any frame object, not a saved register's slot nor
  the return address, and the function's argument size is not known. The existing premise about indexed frame
  accesses (C's object model; MSVC puts no C object in a saved register's slot) now names them. *Why:* placed
  at its operand, such an access gave a callee too few bytes of arguments (the second audit of round 8). In
  the images only the C runtime's `_strcspn` and `_strpbrk` have one; the count does not move. *Status:* in
  force; listed among relocsafe's assumptions. [matching.md](matching.md) (round 8).
- **2026-12-29: the x87 exceptions are masked, a stated premise of the counting check.** `tools/relocsafe.py`
  takes an x87 instruction as never raising a floating-point exception and an x87 store as always writing its
  operand whole, as the frame walk's exact clobber (round 5) and round 8's dead push rely on: with overflow or
  underflow unmasked, `fstp` to memory stores nothing and the fault comes later, and a double too small for a
  float is a defined C conversion, so the premise that a fault is undefined behaviour does not cover it. *Why:*
  it holds for this game: `src/` never changes the control word (only the plugin loader's `fp_restore`, which
  puts back the word a plugin call found), every instruction in either image that loads one is in the C runtime
  and keeps the exceptions masked, Windows starts a process with them masked, and the game creates its Direct3D 9
  device without `D3DCREATE_FPU_PRESERVE`, so Direct3D sets the control word and assumes them masked. *Status:*
  in force; listed among relocsafe's assumptions with where it was checked. [matching.md](matching.md) (round 8).
- **2026-12-29: the SSE exceptions are not assumed masked; SSE code is a barrier.** `tools/relocsafe.py` takes
  every SSE and AVX instruction (one naming an xmm register, `stmxcsr`, a scalar conversion to a general
  register, capstone's SSE and AVX groups) as a barrier: the same text on both sides, every register in place,
  nothing moved past it. With an SSE exception unmasked, an SSE instruction may trap, and two of them, or one and
  a store, in another order trap elsewhere or leave other sticky flags. The rule that let two SSE instructions
  exchange (their sticky-flag writes commuting) is gone. *Why:* the premise could not be checked far enough.
  Neither image loads MXCSR (`ldmxcsr`, `vldmxcsr`, `fxrstor`, `xrstor`, at any offset), and Windows starts a
  thread with every SSE exception masked. Of the DLLs the game ships (the DirectX 9.0c redistributable,
  `binkw32.dll`, `BH_GameExplorerHelper.dll`), only `d3d9.dll` 5.3.1.904 loads MXCSR: 59 sites, all in its
  software vertex pipeline, each loading 0x1f80, a flush-to-zero value (0x9fbf, 0x9fff) with every exception
  masked, or the caller's value saved on entry, so MXCSR on return is MXCSR on entry. `d3dx9_30`, `xinput1_1`,
  `dinput8`, `dsound` and the shipped DLLs load none. Microsoft documents `D3DCREATE_FPU_PRESERVE` for the x87
  control word only. Not checked, and not checkable from the repository: the `d3d9.dll` that Windows XP SP2 and
  later load in place of the redistributable's, the display driver's user-mode DLL (it runs on the game's thread
  inside Direct3D calls) and the system DLLs; Wine's d3d9 is not the original's. Nothing counted needs the
  premise: with every SSE instruction a barrier the count stays 6539, and `tools/dfequiv.py`, which does not
  order SSE instructions, keeps every proof when made to (measured, not changed). *Status:* in force.
  [matching.md](matching.md) (round 8).
- **2026-12-27: one stated premise for jump tables (P).** `tools/relocsafe.py` takes a switch's bounds check
  as letting through no more indices than its jump table has: MSVC emits the check against the case range and
  one table entry per value, and every bounded table in both images ends where the layout says it should (the
  audit's scan; the CRT's `_adj_fdiv`, not counted, is the one table in `.data`). Its call graph gives each
  table only the entries the guard bounds the index to. *Status:* in force; listed among relocsafe's
  assumptions, its test `AUD8_table_guard_past_end`. [matching.md](matching.md) (round 7).
- **2026-12-27: no new assumption for a single function.** `FPSPlayer::ResetToCheckpoint(char *)` would count
  only under an assumption made for it alone; it stays partial. *Why:* each assumption widens what the check
  takes on trust for every function. *Status:* in force.
- **2026-12-22: identical-function folding in both links,** with the counting tools fixed so that folding
  costs no counted function, and the hook table also hooking the original's folded targets. *Why:* the
  original's linker folded identical functions; a hook on one must see every caller. *Status:* in force.
- **2026-12-21: behaviour over the last bytes.** The functions that do not match need not match byte for byte,
  but the game must run equivalently, because the code will be modified (plugin hooks). A change that makes
  ours do what the original does is applied even when the function's score drops (the drop is named in
  `BH_ALLOW_DROP` and noted in the docs); a shape-only change that drops a score is held. *Why:* a port is
  only as faithful as its behaviour. *Status:* in force. [matching.md](matching.md) ("Behaviour
  equivalence").
- **2026-12-22: the equivalence phase's rules.** Loads moved around a call that writes no memory count as the
  same behaviour (recorded as places a hook could expose); value-neutral store-order fixes stay; the
  original's order of loads, stores and arguments is restored in counted functions too, since a plugin hook
  could observe it. *Status:* in force. [matching.md](matching.md) ("Behaviour equivalence").
- **2026-12-17 and 2026-12-18: accepted stand-in forms.** Where the original's binary leaves no trace of a
  source construct, a small set of stand-in forms is accepted (named value locals, a `char` loop variable, a
  dead initialiser, a never-read local where the original shows the load, and others), each with no change
  of behaviour and a comment at the source. Never a change of rounding; a new kind of form is asked about
  first. *Status:* in force. [roadmap.md](roadmap.md) ("Decisions"). Added 2026-12-26: a dead initialiser
  whose only effect is the operand order of a commutative operation the original shows (MSVC orders the
  operands by first definition; `NuHeapFree`'s `prev = NULL`). [matching.md](matching.md) (round 84).
- **2026-12-17: what counts.** The statically linked CRT, import thunks, standard-library and SDK-header code
  are library code and leave the totals; compiler-generated static initialisers are not counted; the engine
  code linked after the CRT is. *Status:* in force. [progress.md](progress.md).
- **2026-12-21: `/Ob2` for edui.c only.** The original is `/Ob1` everywhere else (it calls functions `/Ob2`
  would inline). *Status:* in force (tools/build.py's `FILE_FLAGS`).
- **2026-11-28: naming-only residue** is counted under three mechanical rules (private statics, vtables by
  contents, function-relative tables), never by name. *Status:* in force.
- **2026-09-30: names come from the PS2 prototype's debug information.** Functions, struct fields, parameters
  and locals follow it; other decompilations are sources of code, not of names. *Status:* in force.
  [ps2-prototype.md](ps2-prototype.md).
- **2026-09-30: test decompiled code in the original game through a hook DLL** before the decompilation was
  complete. *Status:* kept as a tool; the standalone exe (milestone M4) replaced it for running the game.
  [running.md](running.md) ("Hook DLL").

## The port

- **2026-12-29: the container's image builds on the engine's default network;** the host's network is opt-in:
  `tools/bh image --host-network` (also on setup, build and package) or BH_HOST_NETWORK=1, which port/deps/sysroot.sh's
  download container and port/package/distrotest.sh's image build take too. *Why:* `--network host` by default
  would impose one machine's workaround (a Docker bridge without DNS) on everyone. It is for a machine whose
  container network can't resolve deb.debian.org; the build itself always runs without network. *Status:* built
  (easy1); `tools/bh image --dry-run` shows the command line; tested both ways. [linux.md](linux.md) 4.6.
- **2026-12-29: Debian's clang 21.1.8 stays in the container build,** though it is not nixpkgs' build of the same
  release: 6 of the game's 592 i686 objects and 7 of the x86_64 ones differ in code from the Nix release builds',
  and the three reference replays play `IDENTICAL` on both container-built exes. *Status:* accepted.
  [linux.md](linux.md) 4.6.
- **2026-12-29: the container build is checked by hand before each release:** the image rebuilt without the cache,
  both packages from a fresh clone, hub1 on each package's exe; nothing scheduled and nothing in
  tools/verify_merge.py. The launcher's disc install needing python3 is fine (the package's README and the README
  say so). *Status:* the command list is in [linux.md](linux.md) 4.6.
- **2026-12-28: the player's package builds without Nix,** and has an x86_64 twin. One unit (easy1) makes: a
  pinned container build of the release package (port/container/Containerfile: Podman or Docker; its base images
  pinned by digest, its Debian packages by snapshot.debian.org's date, clang 21.1.8 from Debian's own archive, the
  libraries' sources checked by hash or commit); `tools/bh` (Python's standard library only: doctor, setup, build,
  package, image), which drives the existing scripts through Nix if it is installed, else the container, else the
  system's own tools (best effort); the launcher taking a disc image as well as a game folder (the game's data
  only: no program, nothing of the copy protection); and an x86_64 player package beside the i686 one, with
  64-bit libraries only, tested on clean Debian, Ubuntu and Fedora. *Why:* a player shouldn't need Nix (or 32-bit
  Vulkan) to build and play. Contributors stay on Nix: the gate, reccmp, syntax64 and the replays keep their pinned
  tools, and `BH_TRY_X86_64` stays opt-in for the dev build (the x86_64 release toolchain turns it on for itself).
  *Status:* built and tested (linux.md 4.5, 4.6); open: the x86_64 build draws Jaller dark grey (linux.md 4.5).
  [README](../README.md#without-nix).
- **2026-12-28: whose the VFX data mod's crash is** (step 14's lists that add Water1's level-loaded VFX cutscenes to
  bionicle.cfgc's), checked on both port builds and under Wine on the MSVC exe and the original, and fixed if it is
  ours. *Status:* the data's (s64q): the list is valid in form, but `MUZZ_BLUE_ELEC`'s scene, muzz_blue_elec.nup, is
  in an older layout (material records of 176 bytes where the PC reads 0x214), and every build, the original too,
  faults drawing the material read past its set. Recorded; no code change. [running.md](running.md) ("Data mods
  without plugins"), [64bit.md](64bit.md) step 13 (c), step 15.
- **2026-12-28: nulight.h's light slot is its type,** not a view at raw offsets: the PS2 prototype's `PLIGHT`
  (`NULIGHT`, `ix`, `assigned`), one word more and the PC's links; scan64's baseline lowered (rawview-port 1 to 0).
  *Status:* built (s64q): the MSVC exe and the i686, x86_64 and clang-cl objects are unchanged. [64bit.md](64bit.md)
  step 15.
- **2026-12-28: s64p's two side effects are accepted:** support.cpp reads guimaker.h with `#define CStack GuiCStack`
  around the include (the editor's headers have a `CStack` of their own), and the clang-cl exe keeps that renamed
  stack's constructor, unused (lld-link keeps unreferenced sections when it writes debug info). [64bit.md](64bit.md)
  step 14.
- **2026-12-28: the Dyno pool starts on 16 bytes in the clang builds,** as the exe's (0x670020): scenemgr.cpp's
  `physic_mem_buffer` is aligned on 16 under `__clang__` (MSVC unchanged), so i686, clang-cl and x86_64 all give the
  solver the exe's room (771 constraints in the hub, where i686 and clang-cl had 770). The i686 and clang-cl
  objects change by that alignment. *Status:* built (s64p): the room probe over pad1 and hub1 gives the exe's
  arithmetic in both Linux builds, and the reference replays stay identical. [linux.md](linux.md) 1.33,
  [64bit.md](64bit.md) step 14.
- **2026-12-28: the `--level Hub` crash is checked against the original** under Wine (and the MSVC exe), and fixed
  at its cause if it is ours, or recorded as the original's behaviour. *Status:* the original's (s64p): `Hub` is
  bionicle.cfg's test area, with no level manager, and the original faults on the same instruction.
  [running.md](running.md) ("Test aids", `--level`), [64bit.md](64bit.md) step 14.
- **2026-12-28: a VFX cutscene is measured in play** on i686 and x86_64, its instance against its 0x1000-byte block,
  and a block that is too small is fixed. *Status:* measured (s64p): with the shipped data none
  can fire (the cutscene list the game reads names none of the VFX keys' cutscenes, and no level's cutscene has a
  key's name), so the blocks are never carved; with a test data mod that lists the white Toa's `ICEHIT` pair, both
  fired in Water1, 288 bytes of the 4096 on i686 and 384 on x86_64: no block is too small, nothing to fix.
  [64bit.md](64bit.md) step 13 (c), step 14.
- **2026-12-28: support.cpp's `GUIWindow` is the real class** (guimaker.h's), not a view at raw offsets; scan64's
  baseline lowered. *Status:* built (s64p): guimaker.h's `CStack` is read there under another name (the editor's
  headers have their own); the MSVC exe and the i686 and x86_64 objects are unchanged. [64bit.md](64bit.md) step 14.
- **2026-12-28: the Dyno solver's room for constraints on x86_64 is i686's.** The Dyno pool stays twice cl's 0x2a800
  bytes there (its records hold pointers), but the room `Island::Evolve` gives the solver, which bounds the contacts
  `Agent::AddConstraints` keeps, is capped at the room i686 would leave: the pool also counts what it would hold
  where pointers are 4 bytes (each record's i686 size, `DYNO_SIZE32`, checked where pointers are 4 bytes, and the
  length of each of i686's free lists). *Why:* with the larger pool's room (930 constraints once Water1 is loaded,
  against i686's 390) physics would keep contacts that i686 drops. *Status:* built (s64n). [64bit.md](64bit.md) 5,
  step 12.
- **2026-12-28: the AI system's buffer is twice cl's 0x20000 bytes on x86_64** (gameai.cpp): Stronghold2's and
  Jungle3's AI took 137,232 and 136,656 bytes there (124,652 and 123,536 on i686), past 0x20000. *Status:* accepted
  (built by s64n). [64bit.md](64bit.md) 5, step 12.
- **2026-12-28: the heap's block header is 48 bytes on x86_64** (`MEMBLK_HEAD`, numem.h: 40 and 8 of padding), so a
  block's data stays on 16 bytes as with i686's 32-byte header; the hub's AI pak at the end of the big buffer needs
  it. *Status:* accepted (built by s64n). [64bit.md](64bit.md) 5, step 12.
- **2026-12-28: a reference segment's cutscene table is carved by its size in the port builds.**
  `LevelManager::FindPuzzleCutscenes` carves and clears `sizeof(PUZZLEREFCUTSCENES)`, not the original's 0x28 (the
  PS2's table; the PC's is 0x30 under cl and uses all six owners). It is an undefined-behaviour fix behind a seam,
  and the i686 objects may change. *Why:* on x86_64 the last two owners were the next cutscene instance's list
  links. *Status:* built (s64o): on i686 nothing carved after the table moves (the next carve's alignment), on
  x86_64 what follows moves 16 bytes per table; no replay or save holds an address. [linux.md](linux.md) 1.32,
  [64bit.md](64bit.md) step 13.
- **2026-12-28: a vertex or index buffer that failed to create is skipped in the port builds,** in the loader loops
  of s64m's lock checks (nugscn.c, nuhgobj.c) and port/loaders/ghg.c's (the integrator's reading: a failed create
  or lock is never used, and those are the loops the port builds run). A NULL buffer is never locked, drawn or
  released: the draws return before they bind a geometry whose buffer is NULL (nurndritem.cpp), and the releases
  are NULL-safe. *Status:* built (s64o). [linux.md](linux.md) 1.32.
- **2026-12-28: the sizes scan64 can't see are swept by hand:** a size computed into a variable of another name, a
  copy loop over ints across a record that holds pointers, and a buffer of a literal extent that holds records
  with pointers. Each one wrong on x86_64 is fixed (`sizeof(T)`, the same constant under cl, `BH_LAYOUT32`
  checks). Each one checked and right is listed with its reason, and scan64 gets a pattern for any form a pattern
  can find reliably. *Status:* built (s64o): the frustum stack and a preload folder's record fixed (the Dyno
  pool, the AI buffer and two sizes are s64n's), with two raw offsets found on the way. scan64 now finds a
  call's member chain, a back offset, a stand-in class's pad and the CFG pool's sizes. [64bit.md](64bit.md)
  step 13.
- **2026-12-28: sizes written for 4-byte pointers are swept as a class.** Every allocation, pool, clear, copy, carve,
  stride or file read whose size is a literal (a cl struct size, `n * 0x..`) or `sizeof(int)` and kin, where the
  record or array holds pointers, becomes `sizeof(T)` (or the member's offset), the same constant under cl, with a
  `BH_LAYOUT32` check where cl's literal stays meaningful; scan64's `size32` kind keeps them found and joins the
  ratchet (`size32-port`), and a literal right on both sizes (no pointers, bytes, file data) goes in its allow list
  with the reason. *Why:* two of step 10's crashes were such sizes, and more remained. *Status:* built (s64m): 21
  lines in 8 files fixed, 139 allowed, `size32-port` 0. [64bit.md](64bit.md) 5, step 11.
- **2026-12-28: the scenes' and the objects' load-time vertex and index buffer locks are checked in the port
  builds** (nugscn.c, nuhgobj.c), as `NuRndrFlushPrims` and `NuRndrQueueDrawList` do: the copy and the unlock only
  after a lock that succeeded. *Status:* built (s64m). [linux.md](linux.md) 1.31.
- **2026-12-27: the raw-offset kinds are a ratchet,** as syntax64's: `tools/scan64.py --check` against
  `tools/scan64-baseline.tsv` (rawoff, rawaddr, rawoff-macro, rawoff-macro-use, rawview, in the port builds) runs in
  `tools/workspace.py merge` and in `tools/verify_merge.py`; a count may fall, never rise without a decision. The
  last lines it reports (animation curves, the spline header, the renderer's addresses) become types too.
  *Why:* the typed work (below) stays done. *Status:* built (typed4); the last lines go with step 10.
  [64bit.md](64bit.md) 5, step 9f.
- **2026-12-27: `CUTSCENE` is a typedef of `instNUGCUTSCENE_s` in every build,** cl's included: the MSVC exe's code
  and data are byte-identical and the matching count unchanged; one mangled name in the objects changes
  (`CutSceneManager::Play`). *Why:* one type everywhere. *Status:* built (typed4).
- **2026-12-27: the material's description is 8-aligned in `NUMTL` on 8-byte pointers** (`NUMTL_DESC_ALIGN`;
  `NUMTL` 584 to 592 bytes on x86_64, cl's and i686's layouts unchanged), so code that treats the description as a
  whole `NUSHADERMTLDESC` is right on both pointer sizes; the alternative, field-by-field copies around one
  pointer, was not taken. The shader compiler's reads of the description's head go by member too (`DESC_BITS`
  where the shader key wants a float's bits). *Status:* built (typed3, typed4). [64bit.md](64bit.md) steps 9c, 9f.
- **2026-12-27: the Linux build precompiles each level's shaders, on by default.** The pipeline states a level
  draws are recorded per level (`<user folder>/shaders/LEVEL.txt`) and drawn off-screen at its next load, behind
  the loading screen (`BH_SHADER_PRECOMPILE=0` turns it off). The level-load screen stays black, as in the original
  (the hub-to-level load is black there too, about 5 s; a cold-cache precompile makes it about 11 s, warm caches add
  1 to 2 s). *Why:* lavapipe compiles shader variants at draw time; a level's first visit stalls. *Status:* built
  (precomp1). [linux.md](linux.md) 1.28.
- **2026-12-27: the DXVK patch that waits for its background compiles stays,** with its wait at the end of a level
  load, though on lavapipe it waits 0 ms (Mesa's own cache is what removes the stall there). *Why:* on a GPU driver
  that compiles in DXVK's workers it hides the stall. *Status:* built (dxvkpre). [linux.md](linux.md) 1.27.
- **2026-12-27: fields other files reach are read by member, not through offset maps.** The call sites that
  reached the camera, the game AI and the level editor at cl's offsets (s64i's `CAM_AT`, `GAI_AT`, `LEVED_AT`,
  which mapped an offset to the member on x86_64) take the members, so a wrong field is a compile error and the
  layout follows the struct on both pointer sizes; the maps are removed. Where a file can't see the owner's type,
  the owner's file gives the member's address (edcontrol.cpp for lev.cpp's `GS_LEVED_SCENE`, editor.cpp for
  levelmgr.cpp's `EDSHOOTABLE_POS`); where the typed form would change cl's code, cl keeps its own text behind
  `#ifdef __clang__`. *Why:* a map catches a wrong offset only at run time, and only on x86_64. *Status:* built
  (typed1); scan64's rawaddr-port 78 to 10 lines (the renderer's and loaders' left). [64bit.md](64bit.md) 5,
  step 8d.
- **2026-12-27: `Creature` holds the real `APIOBJECT` and `AIPACKET` in the port builds** (`__clang__` only), as
  the PS2 does (`apiobj` at 0x28, `ai` at 0xa8), with cl's flat names for their fields placed on the same fields
  (by `offsetof`); the MSVC build keeps its layout, and the checks of cl's offsets hold on i686. gameai.cpp,
  gameaiscript.cpp and creature.cpp take the members (`CREATURE_APIOBJ`, `CREATURE_AI`) instead of
  `(char *)creature + 0x28` / `+ 0xa8`; `GameAI`'s eight script processors and packets are the types themselves
  there too. *Why:* the two blocks grow on x86_64 (0x80 to 0xa0, 0x1f8 to 0x2a8), and the AI system writes them
  through its own types. *Status:* built (typed1). [64bit.md](64bit.md) 5, step 8d.
- **2026-12-27: the display scene gets a converting loader on every port target,** i686 included (`NUDISPLAYSCENE` and
  its record kinds, step 6c's table), checked there by `BH_DAT_CHECK` against the original's in-place fix-up of a copy,
  as the other scene loaders are; the port never writes the loaded file, and the original's order of steps is kept.
  *Why:* step 8b read the x86_64 boot's stop in `ButtonWall::Init` as a display scene read in place. *Status:* built
  (s64k), on the next decision: no file in bionicle.dat has a display scene (no DISP block in any scene, no object of
  the version that has one), and that stop was a raw offset (s64j). [64bit.md](64bit.md) 5, step 9.
- **2026-12-27: the display scene's converter is written anyway, for mods,** and tested against made-up blocks
  (the data has none to test it on), in place of the in-place case and the 8-byte stop. *Status:* built (s64k):
  port/loaders/scene.c's `bh_disp_convert`, for scenes and objects, with the original's `FixDisplayScene` run on the
  converted records; tools/dispscene.py checks it without game data, against the original's in-place fix-up on
  i686, and the x86_64 conversion against it. [64bit.md](64bit.md) 5, step 9d.
- **2026-12-27: the out-of-bounds reads AddressSanitizer finds in shared code are fixed in the port builds,** each at
  its cause, behind a seam (the MSVC build byte-identical), each documented as an undefined-behaviour fix: a bound
  to what the original effectively uses, or the value the original reads there. *Why:* in another layout the
  bytes past the end are other data (or unmapped), so the port's behaviour would depend on its layout. *Status:*
  built (s64k): the resolution list, the shader types' order, the creature sounds' copy, and Wine's d3dx box filter
  (bhdx9). [linux.md](linux.md) 1.29, [64bit.md](64bit.md) 5, step 9e.
- **2026-12-27: the ASan build's replay drift is traced to its cause and fixed there in the port builds, and
  `NuRndrFlushPrims` checks its vertex-buffer lock in the port builds** (skipping the copy when the lock fails),
  each behind a seam, documented in linux.md. *Why:* a drift that depends on the build could make real play
  differ; the unchecked lock writes through an uninitialised pointer when it fails. *Status:* built (drift1): the
  drift was no read but a square root the ASan build left to glibc's x87 code (`RayCastCapsule`), now the
  instruction in every port build; the lock's result checked (the ASan build's failure there was its address space
  running out below a lock that reports success). [linux.md](linux.md) 1.30, [64bit.md](64bit.md) step 9g.
- **2026-12-27: where `SimpleTerrCast` finds nothing, the port builds set the unset hit normal to up, (0,1,0),**
  at its cause (the cast's local starts as up, behind a seam), rather than leave it listed. *Why:* the AI's landing
  and bounce read it, and an uninitialised local's value depends on the build's stack. *Status:* built (drift2);
  no other cast's miss leaves an unset normal that is read (checked). [linux.md](linux.md) 1.31.
- **2026-12-27: `NuRndrQueueDrawList` checks its vertex-buffer lock in the port builds,** as `NuRndrFlushPrims` does:
  the copy and the unlock only after a lock that succeeded. *Status:* built (drift2). [linux.md](linux.md) 1.31.
- **2026-12-27: the i686 ASan recipe takes the largest quarantine that still runs the three reference replays to
  their ends,** measured with the fake stack on and off, rather than none. *Why:* the quarantine is what finds a
  use after free, and the fake stack a use after return; the 32-bit address space limits them. *Status:* built
  (drift2): `quarantine_size_mb=256:max_uar_stack_size_log=16`, ASan's whole quarantine with its fake stack made 16
  times smaller (710 KB a thread, about 500 MiB less): all three replays identical to their ends, no report. ASan's
  defaults are at the edge (one hub1 run of three stopped; the largest free range falls to a few MiB); with the full
  fake stack 192 MB was the largest quarantine that left room, with it off 256 MB. The smaller fake stack is a third
  choice besides on and off, to be confirmed. [64bit.md](64bit.md) section 7, step 9h.
- **2026-12-27: gdb is in the dev shell** (flake.nix, from the pinned nixpkgs): watchpoints and a heap walk at a
  crash found the x86_64 boot's overflows. *Status:* built (s64i). [64bit.md](64bit.md) 5, step 8.
- **2026-12-27: the pointer-to-int casts are changed as a class.** The 240 lines the compiler pass listed take
  `bh_intptr_t`/`bh_uintptr_t` (`int`/`unsigned int` under cl, so cl's output is unchanged), and the carves of
  `n * 4` bytes for arrays of pointers take the pointer's `sizeof`; checked with the gate file by file. *Status:*
  built (s64i; tools/syntax64.py 419 diagnostics to 39). [64bit.md](64bit.md) 5, step 8a.
- **2026-12-27: the shader compiler's arenas are sized by measurement on x86_64,** their peak plus a stated margin, or
  twice cl's size where the measurement needs it (s64h's doubling was an upper bound). *Status:* built (s64i):
  `arena_a` 0x4400, `arena_b` 0x3400 and the compiler's stack 0x34000, cl's sizes times the measured ratios (1.38,
  1.29, 1.38) rounded up to 1 KB, which keeps the original's headroom; the stack of a compiler that doesn't own its
  source, never built, stays doubled. [64bit.md](64bit.md) 5, step 8c.
- **2026-12-27: the scenes' materials that run past their MS00 block are converted from their own bytes** (61 test
  scenes, 373 materials): the port writes neither the original's fix-ups into the next block nor that block's into
  the materials. *Status:* accepted (as s64h built it). [64bit.md](64bit.md) 5, step 7c.
- **2026-12-27: the port builds cap the cutscenes' step at 0.5 s** (`__clang__` only, cutscn.cpp), where the
  original steps them by the raw frame time: one frame of more than about 2.2 s at Stronghold2's start drops the
  player out of the level. *Cost:* a frame longer than 0.5 s leaves the cutscenes behind their sound by the rest.
  *Status:* built (sh2fix). [linux.md](linux.md) 1.26.
- **2026-12-27: the x86_64 libraries are built from the pinned nixpkgs.** For the 64-bit build attempt,
  `BH_ARCH=x86_64 port/deps/build.sh` builds SDL3, DXVK native's d3d9, FFmpeg's Bink decoder and vkd3d-shader from the
  same sources as the i686 ones into a deps folder of their own (build/deps64; build/deps is never touched), against
  x86_64 Mesa (lavapipe only), the Vulkan loader and the X11 libraries of flake.lock's nixpkgs (60 MiB fetched).
  *Status:* built (s64h). [64bit.md](64bit.md) 5, step 7.
- **2026-12-27: `BH_TRY_X86_64` stays,** opt-in (off by default): it configures the x86_64 build attempt
  (cmake/clang-linux-x86_64.cmake) while the game doesn't run there yet. *Status:* in force. [64bit.md](64bit.md) 5,
  steps 6d and 7.
- **2026-12-27: s64f's objects accepted as built.** The `.hgp` models by a converting loader (port/loaders/ghg.c); the
  old 0xc0-byte material records get the file's own 0x214 bytes, without the original's overlap into the next
  record; NU21 display scenes (none shipped) are fixed up in place, with a line on stderr. *Status:* accepted.
  [64bit.md](64bit.md) 5, step 5.
- **2026-12-27: s64e accepted as built.** The converting loaders run on every port target, i686 included; the port
  never writes the loaded file; `ANI_FixUpAddrs`' rebased branch is kept; port/loaders/ and `BH_DAT_CHECK_LOAD` stay.
  *Status:* accepted. [64bit.md](64bit.md) 5, step 5.
- **2026-12-24: `Creature::TerrCharMem` is the `TerrainCharacter` itself in the port builds** (`__clang__` only);
  the MSVC build keeps the 0x210-byte char array, and the checks of cl's layout hold on i686. *Status:* built
  (s64d). [64bit.md](64bit.md) 3.2.
- **2026-12-24: four pieces of the 64-bit work are accepted as built and not to be redone:** the material's
  shader-description macros (`NUMTL.desc`, `MTL_F`/`MTL_I`) wait for step 5's material loader; the two clang-only
  workarounds for cl 7.1's load reordering (creature.h's check under `__clang__`, download.cpp's `CD_LOADTYPE`);
  the vertex-stride read of a `NUGEOM` waits for the loader step; aicreat.h's partial AI types. *Status:* in
  force. [64bit.md](64bit.md) 3.2.
- **2026-12-24: port objects may change when the code is provably equivalent ("equivalent code + runs").** From
  64-bit step 4 on, a change for the port builds may alter their objects (operand order, a merged pure call,
  register choice, a widened load whose extra bits are unused) when each difference is shown to be the same
  behaviour, listed with why, and the smoke route and the reference replays stay identical. The MSVC output
  stays byte-identical as always. *Status:* in force. [64bit.md](64bit.md) 3.2.
- **2026-12-24: the C versions of the inline asm may differ from the asm in NaN payloads** (the only difference
  `tools/asmeq.py` found on 1.8 million inputs). *Status:* accepted. [64bit.md](64bit.md).
- **2026-12-24: the four out-of-bounds reads give the original's values in the port builds,** each through an
  explicit lookup (a negative music volume, `MenuInfo[-1]`, the shader lexer's negative indices,
  `PCSetQualityLevel` past its tables). The music volume's lookup covers the range the game reaches; beyond it the
  port takes 0, which is also what the original reads there in most cases. Unreferenced exe data such a lookup
  needs comes from the player's exe at build time like the other blobs (`pc_quality_after`), not from the source.
  *Status:* in force. [linux.md](linux.md) 1.22.
- **2026-12-24: the port builds fix the game's own level-change race.** The original can store a stale
  background-job pointer and wait for it for ever at the next level change (a black screen). The port
  builds carry a fix behind a seam (the MSVC build keeps the original's code); tests of the original under
  Wine keep the original's workaround: check `BGProc` before the level change (`tools/portal.py`) and restart
  when it is stuck. The fix's evidence is accepted as it stands: wine2's portal runs, in which the clang-cl
  exe (6 of 6) and the Linux build (7 of 7) entered the level with `BGProc` never stuck, the original lost the
  race in 5 of 6, and a build without the fix went black when the race was forced (2 of 2). *Status:* in
  force. [running.md](running.md) ("Known: a black screen at a level change"), [linux.md](linux.md) 1.20.
- **2026-12-24: the Linux build uses MSVC 7.1's `rand()`.** The C library's generator is the one the original
  shipped with, so random sequences, and the debris that depends on `rand()`'s range, are the original's.
  *Status:* in force. [replay.md](replay.md), [linux.md](linux.md) 1.19.
- **2026-12-24: old distributions without a 32-bit Vulkan 1.3 driver are not supported;** the package's README
  and launcher say so. *Status:* in force. [linux.md](linux.md) 4.5.
- **2026-12-24: the mixer keeps its windowed-sinc resampler,** and the 3D distance law stays Wine's (the game's
  settings give the same result either way). *Status:* in force. [linux.md](linux.md) 1.18.
- **2026-12-23: the Linux platform layer.** Keep the Direct3D 9 renderer and run it on DXVK's native d3d9
  (Vulkan); replace D3DX9 with `bhdx9` (Wine's effect and texture code with vkd3d-shader); SDL3 under small
  shims of exactly the Win32, DirectSound, DirectInput, XInput and Bink calls the game makes; a mixer of our
  own; Bink 1 movies through FFmpeg; the music's `.ogg` decoded at run time; the user folder under XDG; the
  MSVC layout flags (`-malign-double -mms-bitfields`) on the decompiled code only. *Why:* the decompiled files
  keep one copy of their logic and the matching build never changes. *Status:* built.
  [linux.md](linux.md#decisions-for-chris).
- **2026-12-23: a first run on Linux seeds the video settings with shader version "auto"** (shader model 3),
  where the original's first run fell back to shader model 1 only because nothing set it. A user setting, not
  game logic. *Status:* in force. [linux.md](linux.md) 1.17.
- **2026-12-23: the second compiler is clang** (clang-cl for Windows, clang for Linux), built with CMake and
  Ninja; `tools/build.py` stays the MSVC build. *Why:* it accepts MSVC's `__asm` blocks, one compiler serves
  Windows and Linux, and LLVM is shared with the Rust plugin SDK. The clang builds keep cl 7.1's semantics
  where the code relies on them (`-fwrapv`, `-fno-delete-null-pointer-checks`) and use SSE2 floats (an x87
  option for comparisons is a follow-up). *Status:* in force. [clang.md](clang.md).
- **2026-12-23: the original's data blobs are not committed.** The shader bytecode, the built-in font and the
  shader builder's HLSL are extracted at build time from the user's own `orig/Bionicle.exe` (`tools/blobs.py`).
  *Status:* in force. [running.md](running.md) ("The standalone exe").
- **2026-12-23: third-party code.** Code under LGPL-2.1+, MIT, zlib, BSD or public domain may be ported or
  bundled, with its notices kept and its origin recorded in the docs; anything else is asked about first.
  *Status:* in force. [release.md](release.md).

## Plugins and the SDK

- **2026-12-28: the plugin ABI on x86_64** is among the next units ([64bit.md](64bit.md) section 5 item 8): the
  ABI's x86_64 layout table, sdk/check.sh for x86_64-unknown-linux-gnu, the x86_64 build with plugins and the
  editor's reachability. *Status:* built (plug64): the ABI unchanged (i686's plugins load as before); one library
  per architecture, a library built for the other refused with a message that says what to build; the interactive
  editor unreachable in the shipped game, so it waits. [64bit.md](64bit.md) step 16, [plugins.md](plugins.md)
  4.13, [sdk/README.md](../sdk/README.md).
- **2026-12-24: plugin API v1 (ABI 0.2) as built.** `damage_applied` fires for hits the game ignores too; a
  hit's aggressor is a creature handle, 0 if none; a player's settings for a plugin live in
  `plugin-config/<id>.toml` beside `plugins.log`. A test plugin for the API comes with the next stage (v2).
  *Status:* in force. [plugins.md](plugins.md) 4.11.
- **2026-12-23: the plugin design.** Hook points compiled into the game, and compiled out of the matching
  build; a core function table plus subsystem tables found by name and version; a hand-written C header as
  the ABI's source of truth, with Rust bindings generated by bindgen; no hot reload in v1; load order from
  the plugins' manifests; data mods as a file overlay on `bionicle.dat`. *Status:* v0 and v1 built.
  [plugins.md](plugins.md#decisions-for-chris).
- **2026-12-23: the Rust SDK** targets `i686-pc-windows-gnu` (the clang-cl exe) and `i686-unknown-linux-gnu`
  (the Linux build), with mingw-w64 in the dev shell; plugins in C work from the header alone.
  *Status:* built. [sdk/README.md](../sdk/README.md).

## Testing

- **2026-12-28: tools/smoke.py's flaky checkpoints are measured before smoke.py changes,** and the change is
  the maintainer's pick from the measured options; smoke.py stays as it is until then. *Why:* 05-shop-left
  (0.211 against 0.20) and 13-movements (0.055 against 0.05) each failed once on the clang-cl exe; a threshold
  raised without knowing the cause would hide a real difference. *Status:* measured (endings1: both timing, the
  day/night's phase and a key lost in a menu change, not the clang-cl build); changed as below.
  [clang.md](clang.md) ("The smoke route's two flaky checkpoints").
- **2026-12-28: 05-shop-left has its own colour maximum, 0.25** (`COLOUR_MAX_AT` in tools/smoke.py; every other
  scene checkpoint keeps 0.20), and the route pauses before and after its Down in the pause menu before
  13-movements (Escape, 2 s, Down, 1 s, Return, 2 s). *Why:* 05 is shot at the end of the hub's fade into dawn, and a
  game clock slowed by load puts it in the night (0.200-0.221); 0.25 still fails a frame with no 3D (0.43) and day
  against sunset (0.35). 13's one failure was the Actions page, a lost key; the pause menu stops the day/night clock,
  so the 2 s added move no scene shot. *Status:* built.
- **2026-12-28: the Intro, the Outro and the Credits are play-tested on the port builds,** against the MSVC exe under
  Wine, each the game's own way where a test can (the boot, Extras) and with `--level` where it can't (the Outro, which
  the shipped game plays only after Vezon at 100%). *Why:* they were the only levels of the list nothing had tried,
  and the availability table claimed nothing about them. *Status:* done (endings1): no difference from the MSVC exe on
  i686 or x86_64. [running.md](running.md) ("Test aids", the Intro, the Outro and the Credits).
- **2026-12-28: playgame refuses `--level Intro`** (`start` and `run`, Wine and Linux, every exe; any case) before it
  starts anything, with a message that slot 0 is no level and that the intro is the start-up movie (the boot, or the
  title's attract loop). *Why:* bionicle.cfg's `Intro` names no Level.cfg, and the original, the MSVC exe and both
  Linux builds all crash in `LoadLevel` on its NULL level; the name reads as a way to see the intro. *Status:* built
  (endings1). [running.md](running.md) ("Test aids", `--level`).
- **2026-12-28: playgame refuses `--level Hub`** (`start` and `run`, Wine and Linux, every exe) before it starts
  anything, with a message that it is the developers' test area, which crashes the original too, and that the hub
  is `frontend_hub`. *Why:* the name reads as the hub, and every build crashes in it (64bit.md step 14). *Status:*
  built (s64q). [running.md](running.md) ("Test aids", `--level`).
- **2026-12-28: a check that the x86_64 title is drawn and not black,** runnable alone (`tools/title_linux.py`: the
  boot to the title, screenshots, their brightness and the logo against the original's title) and a step of
  `tools/verify_merge.py` where build-linux64 is configured (`title64`: the build, then the check; skipped with a
  line saying so elsewhere). *Why:* the x86_64 title once drew black (64bit.md step 9b) and nothing would have
  noticed it coming back. *Status:* built (s64m). [running.md](running.md) ("The title check").
- **2026-12-27: the Linux test runs share one persistent DXVK and Mesa shader cache** (`run/shader-cache/`),
  in place of an empty one per run; `--cold-cache` gives a run empty ones for the cold case. *Why:* on lavapipe
  a level's first frame on a cold cache takes seconds, which changes what timed cutscenes do. *Status:* built
  (sh2fix). [running.md](running.md) ("Shader caches").
- **2026-12-25: test aids come from the game itself.** Play-testers stalled in the first level (its crab swarms
  kill a Toa in 8-10 s while Hewkii builds for 12-16 s), so the port builds have a switch for the original's own
  debug flags rather than a new code path: an environment variable, `BH_TEST_CHEATS`, off in normal play, read
  once at start, and never active in recordings or replays. Four aids (`invincible` = NoPlayerDeath, `hero` =
  PermGoldMode, `unlock`, `alltoa`), and a fifth since (below); an unknown word is left out with a line in the
  log. No saves are written while an aid is on, unless the list has the word `saves`, for a test of the saves
  themselves (the save at a level's end, then Load Game) in a private save folder. *Why:* the game's own logic and
  HUD then handle the aid, so a test with it still tests the game; and progress made with the aids stays out of
  saves unless a test needs it. *Status:* in force. [running.md](running.md) ("Test aids").
- **2026-12-25: a level is finished by the original's own way.** Nobody had seen a level's end (navigation
  stopped the testers), so the save a completed level writes and Load Game's view of it were never tested. The
  maintainer asked for the original's own way to finish a level as one more aid word, preferring the game's own
  end-of-level code over setting profile bits. The original has no key for it; its debug flag `AutoComplete` ends
  each level 2 s into it through the same path as the level's end trigger (the level-complete screen, the stats,
  the autosave), so the aid `finish` sets that flag, under the same rules as the other aids. The debug menu's
  "Level Completion" sliders and `Nearly Complete`, which set the profile directly, were not used. *Why:* the
  save and the reload then test the game's own completion. *Status:* in force. [running.md](running.md)
  ("Test aids").
- **2026-12-24: the original game is compared in the hub and the menus only.** Comparisons at a level's entry
  use our MSVC exe (`build/Bionicle.exe`, the original's code) instead, since the original loses the
  level-change race most of the time under Wine; a stuck verdict on the original (`BGProc` stuck,
  `tools/portal.py`) is the original's behaviour and is accepted, not a failure. *Status:* in force.
  [AGENTS.md](../AGENTS.md), [running.md](running.md) ("Known: a black screen at a level change").
- **2026-12-24: pads are in recordings.** The maintainer asked for them after the first reference recordings
  (which had none): since recording format version 2 the harness records what the game reads of its XInput pads
  and DirectInput joysticks (the enumeration, the capabilities, each frame's state, the device changes) and a
  replay gives the game those answers without asking the machine, so a session played with a pad replays on
  either port build with no pad attached. Version 1 recordings still replay, with no pads. *Why:* the game is
  played with a pad as much as with the keyboard, and its pad code (binding, the port mapping, hot plug) is
  part of what a replay checks. *Status:* in force. [replay.md](replay.md) ("Pads"),
  [tests/replays/README.md](../tests/replays/README.md).
- **2026-12-24: the reference replays are checked at every merge:** `tools/verify_merge.py` replays each of
  `tests/replays/` on the new Linux build, and each must be `IDENTICAL`. Since replay5 each replay is one
  `playgame run --linux` (`tools/replay.py play --run`), with no Linux lock, so the check doesn't queue behind a
  tester's session. *Status:* in force. [CONTRIBUTING.md](../CONTRIBUTING.md#parallel-work-and-merging).
- **2026-12-24: replays settle the music streams.** While recording or replaying, the sound queue waits for
  its stream thread to finish the commands sent to it (at most 5 s), so a level's intro no longer starts a
  frame early or late with the machine's load. *Why:* the replays split at the first frames of a level on
  that alone (wine2). *Status:* in force. [replay.md](replay.md).
- **2026-12-24: replays settle the sample voices too,** as a safety margin (the maintainer's choice, though
  replay3 found the game's logic never reads them): while recording or replaying, a voice's DirectSound status is
  the one a mixer in step with the fixed step would give, and the loops' hold time runs on the frames' clock.
  *Status:* in force. [replay.md](replay.md) ("Real time and threads").
- **2026-12-24: a recording notes the user folder's Mappings.dat, and a replay only warns** when the
  replaying machine's differs (custom controller bindings change what the recorded keys and pads do); no
  refusal. *Status:* in force. [replay.md](replay.md) ("Pads").
- **2026-12-24: the game's writes of Mappings.dat go to the null device while recording or replaying,** as the
  saves do (and the per-configuration .dat and .txt files, which the game never turns on); its reads stay, with
  replay4's note and warnings. *Why:* a recording that presses Accept on the controls screen wrote the file into
  the user folder (or the Wine prefix), where it changes every later session's bindings. *Status:* in force.
  [replay.md](replay.md) ("Pads").
- **2026-12-25: nuconfig.txt is treated as Mappings.dat is:** while recording or replaying the game's writes of it
  go to the null device (the controls screen's Accept rewrote it), and a recording's header notes its settings
  that change play (the mouse's sensitivity and Invert Y; replay6 added widescreen, which the game's logic reads too; texture
  quality is left out, as hub1 replays identical with it changed), and a replay only warns when the replaying machine's differ; no refusal. Recordings
  without the note replay as before, with one line saying so. *Status:* in force. [replay.md](replay.md)
  ("nuconfig.txt").
- **2026-12-24: a queued `playgame start --wait` lives as long as its command:** killed or interrupted while
  queued for the lock, it starts nothing later. *Why:* plugv2's killed start took the Linux lock later on its own
  and held it 80 minutes at the title. *Status:* in force. [running.md](running.md).
- **2026-12-24: `playgame start --detach` is the queued start that outlives its caller,** for scripts that queue a
  session and return: it goes on in the background and starts the session when its turn comes, and `kill PID`
  cancels it; the default stays the one above. *Status:* in force. [running.md](running.md).
- **2026-12-25: `playgame stop` also cancels your own queued `start --detach`** in that session folder (the same
  owner), never anyone else's, and says what it cancelled. *Status:* in force. [running.md](running.md).
- **2026-12-25: the port's diagnostic lines also go to a file the environment names** (`BH_LOG_FILE=PATH`,
  appended, flushed at each line, and to stderr as before), and playgame's Wine sessions set it to their folder's
  port.log, which `playgame log` shows. *Why:* under Wine the game runs under `explorer /desktop` without standard
  handles, so the clang-cl exe's level-change, replay and test-aid lines reached no log. *Status:* in force.
  [running.md](running.md) ("The port's log file").
- **2026-12-25: smoke references are updated from the main tree only:** `tools/smoke.py --update-ref` refuses
  where build/smoke-ref is a symlink (a workspace's link to the main tree's). *Status:* in force.
  [parallel.md](parallel.md).
- **2026-12-24: `tools/workspace.py merge` commits what its checks read:** it stages every change made in staging
  (and refuses a new file outside `src/`, `tools/`, `docs/` until it is added or removed). *Why:* a ratchet fix
  made in staging's `port/` passed `--continue` and was left out of the commit. *Status:* in force.
  [parallel.md](parallel.md).
- **2026-12-24: the playgame MCP server stays off for now.** Nothing in the repository turns it on; an agent
  that wants it adds it to its own client, e.g. `claude mcp add --env PLAYGAME_OWNER=NAME playgame -- python3
  tools/mcp/playgame_mcp.py` from the dev shell. *Status:* in force.
  [CONTRIBUTING.md](../CONTRIBUTING.md#running-the-game-in-tests).
- **2026-12-24: game runs are software-rendered only.** No test uses or probes a GPU: Mesa's llvmpipe for
  OpenGL (Wine), lavapipe for Vulkan (DXVK), and the reference screenshots are software-rendered too.
  *Why:* reproducible pictures, and test machines whose GPU must not be disturbed (a VM host crashed on a GPU
  fault while Wine probed its virtual GPU). The same holds for every tool that starts Wine, the build and
  reccmp included (`tools/softgpu.py`). *Status:* in force. [running.md](running.md).
- **2026-12-24: reference replay recordings live in the repo,** xz-compressed, in `tests/replays/`.
  *Status:* in force. [tests/replays/README.md](../tests/replays/README.md).
- **2026-12-24: the replay harness is on by default in both port builds** (CMake option `BH_REPLAY`); without
  its environment variables the game runs as before. Gamepads are not recorded yet. *Status:* in force, but for
  the gamepads: superseded by "pads are in recordings" (2026-12-24, above). [replay.md](replay.md).
- **2026-12-23: the headless harness shows the game as on period hardware:** 1024x768, shader model 3.0, high
  textures, the GPU reported as a GeForce 7800 GT, and Microsoft's own `d3dx9_30.dll` from the game's
  redistributable under Wine. *Why:* with the shipped settings neither the original nor ours drew the scene
  as real PC screenshots show it. *Status:* in force. [running.md](running.md) ("Video settings").
- **2026-12-23: the smoke route pins the hub's day/night phase by timing** (the boot anchors on the title
  music) and checks colours, rather than comparing phase-aware, which would hide wrong colours.
  *Status:* in force. [running.md](running.md) ("Scripted smoke route").
- **2026-12-23: no save games in the shared Wine prefix,** and the reference screenshots come from a fresh
  install's state; a test that must save uses a copy of the prefix or a scratch user folder.
  *Status:* in force. [running.md](running.md).
- **2026-12-15: the game runs headless,** on a private Xvfb, never on a desktop session. *Status:* in force.
  [AGENTS.md](../AGENTS.md).
- **2026-11-29: the smoke route's references come from the unhooked original** (`tools/smoke.py --original
  --update-ref`). *Status:* in force. [running.md](running.md).

## The repository

- **2026-12-28: a unit stops when the shared work disk has under 5 GB free** (10 GB earlier the same day), and keeps its
  runs small: one copy of the Wine prefix at a time, deleted once its runs are done, screenshots as JPEG, the exe
  copies removed after use, the free space checked before each run. *Why:* another project's growth took the disk
  under 10 GB and stopped a unit that wrote little. *Status:* in force.
- **2026-12-24: the repository is written for people first.** A README for players and modders, an
  availability table that claims only what was tested, CONTRIBUTING.md with the tenets and the planning,
  AGENTS.md for coding agents, this file, and nothing specific to one machine in any of them. Helpers that
  workers kept rewriting move into `tools/`. *Status:* in force.
- **2026-12-24: the seven screenshots in `docs/images/` stay.** They show the game's art; the licence review
  lists them. *Status:* in force. [release.md](release.md) section 6.
- **2026-12-24: the licence of `sdk/template/` and `sdk/examples/` is left to the licence review.** Plugins
  copy them, so a permissive licence (0BSD or MIT were the options) would let a plugin take any licence; they
  stay GPL-3.0 until then. *Status:* open. [release.md](release.md) section 6.
- **2026-12-23: the licence stays GPL-3.0 for now;** whether the SDK and plugins get an exception or another
  licence is settled before any SDK or plugin is published. *Status:* open. [plugins.md](plugins.md)
  decision 10, [release.md](release.md) section 6.
- **2026-11-29: `main` is pushed as work lands;** never force-pushed, never rewritten; worker branches are not
  pushed. Superseded the first rule (2026-09-30) that commits stay local. *Status:* in force.
- **2026-09-30: GPL-3.0,** so that code can be ported from opensagadev/saga, a GPL-3.0 decompilation of a game
  on the same engine. *Status:* in force (see the open questions below).
- **Standing: ask before** large downloads, deleting anything outside `build/`, licence changes, and
  publishing anything (a release, a package, a post to another project). *Status:* in force.
  [roadmap.md](roadmap.md) ("Working rules").

## Open

- **Publishing a binary release** of the port: the decompiled game under GPL-3.0, the original's bytes compiled
  into the exe, which notices to ship, and how the sources are offered. [release.md](release.md) section 6.
- **The plugin SDK's licence,** and the template's and the examples' (above).
- **When the MSVC gate relaxes** (above): asked when a change needs it.
