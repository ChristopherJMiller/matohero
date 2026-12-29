# 64-bit: what it would take

Chris asked what 64-bit support would involve (2026-12-23). This is the audit (unit audit64): an x86_64
compiler pass over the Linux build's sources, an inventory of the data the game loads in place and the
routines that turn its 32-bit offsets into pointers, the other 32-bit dependencies, an estimate and a
staging plan. Nothing in the source or the builds changed for it; the counts come from
`tools/syntax64.py` and `tools/scan64.py` (section 7 has the commands). docs/linux.md 6 was the
starting list.

**In short.** The port layer, the libraries and the plugin ABI are close to 64-bit clean. The game
is not: x86_64 adds about 1,200 diagnostics in code (975 lines in 116 files once the Win32 types
are fixed-size), and 463 of the 481 layout checks fail. The large item is the data loaded in
place: about 60 struct types with some 220 pointer fields across the `.dat` index, paks, anims,
objects, scenes, fonts, cutscenes, lights and splines; about 50 of them need converting loaders,
the rest can keep 32-bit offsets. Saves are written field by field and stay compatible. Everything
else (inline asm, `long`, raw offsets, allocator arithmetic, `operator new`, pools) is small or
medium, and most of it can be done on today's i686 builds with the MSVC build kept exact,
so each step is tested before an x86_64 binary exists. The first x86_64 milestone, booting to the
title, needs the boot path's loaders (the `.dat` table, paks, fonts, textures, the GUI and the
title scene) converted, not all of them.

## 1. The compiler pass

`tools/syntax64.py` takes the Linux build's own compile commands (a CMake configure of the i686
build into a temporary directory: CMakeLists.txt stops any 64-bit configure and any binary directory
under build/), and runs each twice with `-fsyntax-only`:

- as it is, for i686 (the baseline);
- for `x86_64-unknown-linux-gnu`: clang itself instead of the i686 wrapper, the x86_64 glibc and
  libstdc++ headers the wrapper already uses (nix/linux32.nix: they are bi-arch, so the store did
  not grow), `-march=x86-64` instead of `-march=pentium4`, and everything else the same:
  port/include, the force-included bh-linux.h and pools.h, the game's flags (`-fms-extensions
  -malign-double -mms-bitfields -mno-implicit-float ...`).

Both runs add `-Wpointer-to-int-cast -Wvoid-pointer-to-int-cast -Wpointer-to-enum-cast
-Wvoid-pointer-to-enum-cast -Wint-to-pointer-cast -Wint-to-void-pointer-cast -Wshorten-64-to-32
-Wformat -Wint-conversion -Wincompatible-pointer-types` and `-ferror-limit=0`. A diagnostic counts
when the baseline has none of the same kind on the same line, so the counts are what pointer width
and LP64's 64-bit `long` add, not the source's existing warnings. With `-fms-extensions` clang
makes C++'s pointer-to-smaller-int casts warnings instead of errors, so they are counted rather
than stopping the file. Diagnostics in a header are counted once (key: file, line, column, kind).

Two variants:

- **lp64**: the headers as they are. port/include/windows.h defines `DWORD`, `LONG`, `HRESULT` as
  `long` (so the source's mix of `DWORD` and `unsigned long` means what it did on Windows), which
  LP64 makes 8 bytes.
- **win32fixed**: a copy of windows.h ahead of port/include with those types `int`-based (not the
  `_PTR` ones), as a 64-bit port would make them (docs/linux.md 6). What is left is pointers and
  the source's own `long`s. This is the better measure of the pointer work.

All 576 translation units of the Linux build were checked (258 of the game, 286 src/stubs data
files, 32 of port/; the 17 port files that include SDL3, FFmpeg, DXVK or vkd3d headers need
`--deps`, here another worktree's build/deps, read only). src/stubs produced nothing.

### 1.1 By kind

| kind | lp64 total | in code | win32fixed in code |
|---|---:|---:|---:|
| pointer-to-int-cast (`(int)p`) | 891 | 531 | 531 |
| int-to-pointer-cast (`(T *)i`) | 385 | 385 | 385 |
| int-to-void-pointer-cast | 132 | 132 | 132 |
| void-pointer-to-int-cast | 54 | 54 | 54 |
| shorten-64-to-32 `long` → `int` | 86 | 86 | 49 |
| shorten-64-to-32 `unsigned long` → `unsigned int` (size_t, DWORD) | 29 | 29 | 17 |
| shorten-64-to-32 `unsigned long` → `int` | 29 | 29 | 12 |
| shorten-64-to-32 `long` → `unsigned int` | 3 | 3 | 3 |
| constant-conversion (`HRESULT` constants into `int`) | 2 | 2 | 0 |
| error: layout check fails | 463 | 0 | 0 |
| error: `operator new`/`delete` taking `unsigned int` | 12 | 12 | 12 |
| error: i386 register names (port/shim/log.c, `REG_EIP`) | 2 | 2 | 2 |
| error: bhdx9's own size check (`D3DXCONSTANT_DESC` == 48) | 1 | 1 | 1 |
| error: the guards (bh-linux.h `#error`, windows.h ILP32 check) | 2 | 1 | 1 |
| **total** | **2091** | **1267** | **1199** |

"In code" leaves out diagnostics on layout-check lines (`typedef char chk[(int)&((T *)0)->m == N ?
1 : -1]` and its macros OFFCHK, GS_OFFSET, GW_OFFSET...: their `(int)` casts warn as well as fail).
In lines: 1038 lines in 120 files (lp64), 975 lines in 116 files (win32fixed), plus 478 check
lines. No `-Wformat` diagnostic is new on x86_64.

What the pass does not see: inline asm (clang checks MS `__asm` only when it generates code: at
`-fsyntax-only` the 22 files pass, and `mov eax, ptr` truncates silently; 3.1), raw offsets written
as integers (3.2), pointers kept in `int` fields without a cast (copied by `memcpy`, through unions
such as VARIPTR, through `int MoveFn[4]`-style arrays), file-backed struct sizes (section 2), and
anything after the layout errors that only code generation reports.

### 1.2 By subsystem (lp64, in code)

| place | diagnostics | lines | notes |
|---|---:|---:|---|
| src/game | 479 | 426 | +821 on layout-check lines; GuiGame.cpp 73 lines, levelmgr.cpp 52, editor.cpp 49, help.cpp 24, support.cpp 23 |
| src/nu2api/nu3d | 371 | 225 | nugscn.c 76 lines, nuhgobj.c 42, nuanim.c, nuanimv3.c, nudlist.c, nurndritem.cpp |
| src/nu2api/nuwin32 | 73 | 70 | d3dCalls.cpp 57: `HRESULT` results into `int` (26 left in win32fixed) |
| src/nu2api/gamelib | 73 | 57 | gcutscn.c 48 lines |
| src/gameapi/edlevel | 70 | 70 | the level editor: pointers in menu values, `operator new` |
| src/nu2api/nucore | 31 | 31 | nufile.c, nuptrblock.c, the allocator |
| src/gameapi/vfx | 25 | 22 | vfx_sys.c, vfx_ed.c |
| src/gameapi/charsys | 21 | 21 | charbase.cpp |
| src/gameapi/rtl | 20 | 19 | rtl.c (lights: menu values, the light file) |
| src/gameapi/edtools | 17 | 17 | edui.c (`EDUIITEM.uval` is `unsigned int`) |
| src/gameapi/ai | 13 | 13 | aiscript.c pointer differences into `int` |
| src/nu2api/nusound3 | 13 | 12 | `HRESULT`/`DWORD` (4 left in win32fixed) |
| src/gameapi (gamelib, gui, DynoSDK, effects) | 30 | 25 | |
| src/nu2api/nufmv | 4 | 4 | the Bink player's `DWORD`s |
| port/bhdx9 | 19 | 19 | Wine's `size_t` → `UINT` and the size check: harmless |
| port/shim, port/include | 8 | 7 | log.c's registers, dsound.c/file.c `DWORD`s, the two guards |

### 1.3 What the lines do

A heuristic over each line's text (`PATTERNS` in tools/syntax64.py; first match wins), lp64, in
code, by lines:

| pattern | lines | what it takes |
|---|---:|---|
| allocator: `VARIPTR.intaddr` (`ptr.intaddr = (unsigned int)p + n`, `(Buffer->intaddr + 15) & ~15`) | 203 | VARIPTR (nutypes.h:13) is a union of pointers and `unsigned int intaddr`, used 856 times in 78 files: `intaddr` as `uintptr_t` removes most of these at once; the rest are `int` sizes computed from it |
| fix-up of a stored offset (`FIXUP(x)`, `(int)p + base`, `address_offset`) | 137 | section 2 |
| pointer kept in an `int`: callback params, user data, handles, ids (`(int)param`, `(void *)i`, `ai_x218`, `AbilityTargetId`) | 262 | where only small ints travel in a `void *` (GuiGame.cpp's `(int)param`), a cast through `intptr_t`; where a pointer travels in an `int` field, the field's type |
| editor menu values (`eduiItemSelCreate((unsigned int)ptr, ...)`) | 55 | `EDUIITEM.uval` and the create functions as `uintptr_t` |
| member offset by subtraction (`(int)&dummy.x - (int)&dummy`) | 35 | `offsetof` |
| D3D/Win32 results and handles | 59 | mostly `HRESULT` widths: gone with fixed-size Win32 types |
| raw-offset access with a cast (`PL_I(0x7f8) = (int)this`) | 16 | 3.2 |
| alignment arithmetic | 3 | `uintptr_t` |
| other | 268 | mixed: pointers in `int` struct fields and globals (`DAT_...`), pointer differences into `int`, `strlen` into `int`, pointer hashing (`NuRndrStreamSlotFind((int)geom, ...)`) |

## 2. Data loaded in place

The engine reads a data file whole into a buffer carved from the level's memory (a `VARIPTR` bump
pointer, `NuFileLoadBuffer`, or a pak item from `NuFilePakLoad`) and uses the bytes as its structs.
The pointers in them are stored in five ways: offsets from the file start (GHG, ANI4, `.qfn`),
self-relative offsets (the scene's `FIXUP`, pointer blocks, blend geometry), the exporter's
absolute addresses rebased by a delta kept in the header (cutscenes, ANI3, version-2 anims),
indices turned into pointers (materials, instances, rooms, portals, specials, cutscene locators),
and one struct rewritten in place as another (`NUFSPECIAL` into `NUSPECIAL`). On x86_64 every such
pointer field is 8 bytes: the struct no longer matches the file, later fields move, and arrays walk
at the wrong stride. No header in src/nu2api has a layout check, so the 32-bit sizes below are
computed from the declarations (cl's rules), not checked. Three read-only research passes did the
detailed reading (nu3d; nucore, cutscenes and gameapi; charsys, src/game and the save); the
references are theirs, spot-checked.

### 2.1 The two ways

- **(a) Separate structs.** An on-disk struct with `int32_t` fields where the file has pointers, and
  today's struct as the in-memory one, filled by a converting loader into memory it allocates. Needed
  where the structs are also the run-time ones with pointers among data (the renderer walks the
  scene and the objects), where the game writes real pointers into them after loading (cutscene
  characters, specials, D3D buffers in `int` slots), where one struct is rewritten in place as a
  bigger one, or where offsets don't fit 32 bits (the cutscene's `address_offset`).
- **(b) 32-bit offsets kept.** The pointer field becomes `int32_t` with an accessor
  (`base + off`, or `(char *)&f + f` for self-relative ones) and the data stays in place; the fix-up
  becomes a no-op or goes. Cheap where there are few fields and few uses.

Either way the matching build keeps its code: the new declarations and loaders are under
`#ifndef _MSC_VER`, and they run on i686 Linux too, where they can be checked against the in-place
load before any x86_64 build exists.

### 2.2 The loaders and their fix-ups

| data | loader, fix-up | structs with pointers (32-bit size: pointer fields) | stored as | 64-bit |
|---|---|---|---|---|
| bionicle.dat index | `NuDatOpenEx` nufile.c:1186 | `NUDFNODE` nufile.h:79 (8: `txt` @4); `NUDATFINFO` (16, ints only) | offset into the leaf names, `+= hdr.s8` at :1242 | (b): 1 field, 2 uses (`NuDatFileFindTree`) |
| every `.pak` (ai, cutscenes, GUI, characters) | `NuFilePakLoadKey` nufilepak.c:51, `GetItems` :120 | `NUFILEPAKITEM` nufilepak.h:37 (0x1c: `PreMove` @0x14, `PostMove` @0x18, function pointers never used) | (unused) | (b): declare them `uint32_t`; headers are all `u32` |
| pointer blocks | `NuPtrBlockRead` nuptrblock.c:11 (no NULLs), `NuPtrBlockFix` :31 | the scene's TREE, BOXT, OCLU, ABSP, NKDT, DYNO, DNO2 blocks (nugscn.c:1518-1536), ANI5, `.fnt` | self-relative slots, `*slot += (u32)slot` | (a) for NKDT and DNO2, the two the game reads (s64e, section 5); the other five kept as the file has them, unfixed; `.fnt` converted (s64d); no ANI5 in the data |
| animations (ANI3/4/5, version 2; `.bsa`) | `NuAnimData2LoadBuffEx` nuanim.c:767, `NuAnimData2Fixup` :737, `NuAnimData2FixPtrs` :60 (`NUANIM_RELOC`), `ANI_FixUpAddrs` nuanimv3.c:536 | `ANI3_ANIMHEADER` nuanimv3.h:16 (0x3c: 7, among data), `NUANIMDATAHDR` nuanim.h:149 (0xc: 1), `NUANIMDATA2` nuanim.h:137 (0x18: 3), `NUANIMCURVE2` (4: a float/pointer union in an array), `NUANIMCURVEDATA` (0xc: 3) | header-relative (ANI4), slot-relative (ANI5), absolute + delta (ANI3, v2; nuanim.c:758 writes `(int)ptr` back) | 'ANI4' (b) (s64d); version 2 (a) (s64e): the curve array can't widen in place |
| objects `.hgp` (NuGHGRead's extension; also every character pak's model) | `NuGHGLoad` nuhgobj.c:657, `NuGHGFixup` :448, `NuGHGFixupGobj` :290; header read as `int f[]` | `NUMTL` numtl.h:100 (0x214: 9, and `shader` an `int` holding a pointer, numtl.c:953), `NUJOINTDATA` (0x60), `NUPOINTOFINTEREST` (0x50), `NULAYERDATA` (0x14: 5, plus `gobjs[]` slot arrays), `NUGOBJ` (0x70), `NUGEOM` (0x98: 5, `int vbufs[]` get D3D pointers :380), `NUGEOMPRIM` (0x50), `NUBLENDGEOMPC` (0x14), `NUFACEONGEOM` (0x1c), collision headers, `NUTEXANIM` (0x20), `NUSHADOWDATA`, `NUSHADOWMESH`; texture and buffer tables reused as `void *[]` | offsets from the file start; blend geometry self-relative; materials by index | (a): about 13 structs, 45 pointer fields. s64f: (a) for all of them (port/loaders/ghg.c), section 5 |
| scenes `.gsc`/`.nup` | `NuGScnLoad` nugscn.c:455, `NuGScnLoadFix` :1415 dispatching blocks; `FIXUP` :110; `FixDisplayScene` :870; the `Read*Set` index fix-ups | display scene: `NUDISPLAYSCENE` (0x90: 25), `NUDISPLAYLISTITEM` (0x10, walked `tag++`), `NUGEOMCALLPC`, `NUGEOMDLSET`, `NUCLIPOBJECT`, `NUSPECIALOBJECT` (0xd0), `NUSORTPRI`, `NUDISPLAYLIST`, `NURNDRSTATE`, `NUGLOBALRNDRSTATE` (run-time caches); objects: `NUGEOM` (0x98, a hard-coded seek :627), `NUGEOMPRIM`, `NUFACEONGEOM`, `NUGEOMVBSET` (`u32 vb[]` get D3D pointers :1387-1400), `NUMTL`, `NUINSTANCE` (0x50), `NUSPECIAL` (written over `NUFSPECIAL`, 0x4c over 0x50: 0x58 on x86_64 overruns, :1283), `NUTEXANIM`, `NUROOM`/`NUPORTAL` (indices), the ALIB tree (4 structs), ALA3 and BINH slot arrays | self-relative (`FIXUP`), indices, positions in the file (`NuMemFileAddr`) | (a) for all but rooms and portals ((b), 4 fields, ~21 uses): about 26 types, 100 fields. **Done** for the seven kinds the readers use (s64h, step 7c: materials, objects, instances, specials, texture animations, rooms and portals, ALA3); the display scene (in no shipped file: in place where pointers are 4 bytes, a stop where they are 8, step 9) and the pointer blocks are still read in place |
| fonts `.fnt`, `.qfn`, the built-in `sysfont` (nuqfnt.c:38) | `NuQFntRead` nuqfnt.c:474, `NuQFntReadBuffer` :457 (a `void *header[2]`), `NuQFntLoadPtr` :654, `RemapAddr` :648 | `VUFNT` nuqfnt.h:59 (0x4c: 9) | pointer block; offsets from the file start (`.qfn`) | (a): 2 structs; the block's top table as `int32` |
| textures in paks (GUI `.pnt`, fonts) | `NuTexCreateNative` nutex.c:193 via GuiMaker.cpp:441-454 | `NUTEX` nutex.h:37 laid over the 0x80-byte header: the DDS size is read through `int *pal` @0x14 | size in a pointer slot | (b): read the `int32` at 0x14 |
| cutscenes `.cu2` (loose or in cutscene_cu2.pak) | `NuGCutSceneLoad` gcutscn.c:2716, `NuGCutSceneLoadAddr` :2808; `NuGCutSceneFixPtrs` :2270 (camera, locator, rigid, character, trigger walkers, `StateAnimFixPtrs` :1817); later `NuGCutSceneFixUp` :1836 with `NuGCutLocatorSysFixUp` :912, `NuGCutRigidSysFixUp` :1079, `NuGCutTriggerSysFixUp` :1748 | 12 types in gcutscn.h, 42 pointer fields: `NUGCUTSCENE` (0x70), `NUSTATEANIM`, `NUGCUTCAMSYS`, `NUGCUTLOCATORSYS`, `NUGCUTLOCATOR` (0x64), `NUGCUTLOCATORTYPE`, `NUGCUTRIGIDSYS`, `NUGCUTRIGID` (0x5c), `NUGCUTCHARSYS`, `NUGCUTCHAR` (0x64), `NUGCUTTRIGGERSYS`, `NUGCUTTRIGGER`, plus embedded `NUANIMDATA2` | exporter addresses + `address_offset` (an `int` holding `(int)cutscene - stored`, :2734); names as name-table indices; locators as indices | (a): the game writes real pointers into them afterwards (`NUGCUTCHAR.name`, `.face_anim`, cutscn.cpp:2303-2347; specials, characters, gscene), `copyAnims` (:367) moves pointers between buffers with different bases, and the delta doesn't fit an `int`; the stream buffers' layout has to be redone. s64e: (a) for every cutscene that doesn't stream (port/loaders/cutscene.c; none shipped streams), section 5 |
| light sets `.rtl` | `rtlLoadSet` rtl.c:681 (versions 2 and 3 upgraded in place) | `RTL` rtl.h:84 (0x8c: `owner_array` @0x7c, overwritten at :728), in `RTLSET` (20356 bytes) | a stale editor pointer | (a) (s64e): the file loaded after the set and copied in light by light, as the editor copies `RTL` by value |
| editor splines `.led` | `SplineEditor::ReadSplines` edspline.cpp:366 (`ReadBuffer` edbase.cpp:74 points at the file when not editing) | `EdBSpline` edspline.h:23 (60: `knots` @0x20, overwritten :388) | a stale editor pointer | (a): 1 struct; the `.job` path already allocates |

Portable already: AI data (`AISysLoadPakFile` aisys.c:3135, `AIPathSysLoad` :262: field by field,
pointers rebuilt from indices), the editor's `.job` streams (members matched by name), RNC headers,
sound headers (`DWORD`s: correct once `DWORD` is 4 bytes, 3.4), the pad recording (`gamepad_s`, no
pointers), `Mappings.dat` (`PC_INPUT_CONFIG`, no pointers), and every text format (creature data,
`.cha`, the config, scripts, string banks, texture-animation configs, nuconfig.txt).

Not checked: the types inside the scene's pointer blocks nothing reads (octree, box tree, occlusion,
the BSP kd-tree, the old dyno block; s64e found none of the first four in bionicle.dat), the NUTRIGGERSYS and cutscene stream-chunk loaders (not in src/ yet), and which of
`.led` and `.job` the shipped data still uses. (The animations were checked in s64d: every `.an3` is
'ANI4', 'ANI4' headers also sit in the paks, scenes and cutscenes, the `.bsa` files are version 2, and
neither 'ANI3' nor 'ANI5' occurs in bionicle.dat; section 5.)

### 2.3 The fix-up routines

linux.md 6 counted about 20. The file ones: `NuDatOpenEx`, `NuPtrBlockRead`, `NuPtrBlockFix`,
`NuAnimData2Fixup`, `NuAnimData2FixPtrs`, `ANI_FixUpAddrs`, `NuGHGFixup`, `NuGHGFixupGobj`,
`NuGScnLoadFix` with `FixDisplayScene` and the `Read*Set` functions, `RemapAddr`, `NuGCutSceneFixPtrs`
with its five walkers, `NuGCutSceneFixUp` with `NuGCutLocatorSysFixUp`, `NuGCutRigidSysFixUp` and
`NuGCutTriggerSysFixUp`, `rtlLoadSet`, `SplineEditor::ReadSplines` (and `NuFilePakLoadKey`'s table,
which has no fix-up but the wrong stride). The rest are not file fix-ups:

- `FixUpCreatureData` (creaturedata.cpp:2196), `charvfxFixup` (charvfx.cpp:145), `charsfxFixup`
  (charsfx.cpp:124), `charptlFixup` (charptl.cpp:189), `ToyResidentManager::FixupVFX` (download.cpp:519),
  `GenWeapon::FixUpAnims` (GenWeapon.cpp:946): names looked up into ids in structs parsed from text.
  Nothing to do beyond the structs growing (`creaturedata_s` has 58 pointer-width fields; its 0x7a0
  check fails).
- `charbaseRelocateCharDef` (charbase.cpp:1695): compacts a CHARDEF in memory; never runs (both
  callers pass a NULL buffer).
- `Profile::MemStateFixUpWeapon` (profile.cpp:1940): re-initialises the weapons from `DAT_0063a7c0`
  at the hard-coded offset `+0x2b0 + level * 0x130` (also gamesys.cpp:1342, 2175, charattrib.cpp:98,
  download.cpp:591-593, player.cpp:3416): raw offsets (3.2), into `characterattrib_s`, whose
  `pad_008[0x2a8]` stands for three pointer-holding structs that have to be declared.
- `charbaseInitCharDef` (charbase.cpp:1877-1938) keeps a pak item handle in the `CHARANIM.anim`
  pointer (:1924, read back :1933): a cast through `intptr_t` or a separate handle.

### 2.4 Size

About 60 struct types with some 220 pointer fields (the pointer blocks' contents not counted): (a)
for scenes, objects, cutscenes, fonts and splines (about 50 of them, some shared by scenes and
objects), (b) for the dat index, pak items, pointer blocks, anims, rooms and portals, lights and the
texture header. The converting
loaders are the largest single piece of a 64-bit port: by guess 2,000 to 3,000 lines, mostly in
nugscn.c, nuhgobj.c and gcutscn.c, each testable on i686 against today's load.

## 3. The rest

### 3.1 Inline asm

`__asm` in 22 files (147 lines naming it), `tools/scan64.py` "asm":

- **20 files: one sequence**, VuVec's magnitude (`mov eax, v; movaps xmm0, [eax]; mulps xmm0, xmm0;
  movaps xmm1, xmm0; shufps xmm1, xmm1, 0x55; addss xmm0, xmm1; movhlps xmm1, xmm0; addss xmm0,
  xmm1; sqrtss xmm0, xmm0`), as the `VU_MAGNITUDE`/`VU_MAGNITUDE_OF` macros (45 uses) or small
  inline functions (VuVec.cpp, support.cpp, gameaiscript.cpp, target.cpp, download.cpp ...). It
  computes `sqrtf((x*x + y*y) + z*z)` in SSE scalar order, so one C function (or SSE intrinsics)
  gives the same bits; `mov eax, v` loads a pointer into a 32-bit register, which x86_64 clang
  accepts silently and which faults on any address above 4 GB (the stack, mmap'd heaps).
- **nurndr.c:1362 `NuVecMtxTransformOutcodePC`**: about 120 lines of SSE (transform four points by
  a matrix and build frustum outcodes; `push`/`pop` of esi, edi, ebx, ecx, edx, 32-bit pointers).
  x86_64 rejects the pushes when it generates code. Rewritten with SSE intrinsics: an afternoon,
  checked against the asm on i686.
- **cpuid.cpp**: `pushfd`/`popfd`/`cpuid` (feature detection) and the `__try` SSE probe (already
  `#ifdef _MSC_VER`). On x86_64, `__get_cpuid` or constants (SSE2 is baseline).

All under `#ifndef _MSC_VER` (or `__x86_64__`), so the matching build keeps the asm. **Small.**
Doing it for the i686 Linux build first tests it on the smoke route; `-fno-pic`/`-no-pie` (the asm
addresses globals absolutely, cmake/linux.cmake) can go afterwards.

**Done** (s64b, step 3, 2026-12-24). Every `__asm` in src/ is now in a branch only cl compiles, with
C for both clang builds (clang-cl and Linux; the seam is `__clang__`, since clang-cl defines
`_MSC_VER`). cl's text is untouched, so the MSVC exe's `.text` and `.data` are byte-identical.

- **The magnitude**: one C function, `bh_vu_magnitude` (src/gameapi/DynoSDK/VuVec.h, under
  `__clang__`): `x*x + y*y`, then `+ z*z`, then the square root, each a single-precision SSE
  operation as in the asm (`#pragma clang fp contract(off)`, so nothing is fused on an FMA
  target; `__builtin_elementwise_sqrt`, which is `sqrtss` on every target, where `sqrtf` would
  call 7.1's CRT through a double on clang-cl). `VuVec::Magnitude`, the 10 `VU_MAGNITUDE` macros,
  edspline.cpp's `VU_MAGNITUDE_OF`, gameaiscript.cpp's `VUVEC_LENGTH` and the 12 `VuVecLength`-style
  inlines call it under `__clang__`. camera.cpp's seam for the reference parameter (clang.md) is
  folded in: the C takes the address.
- **nurndr.c `NuVecMtxTransformOutcodePC`**: plain C, lane by lane in the asm's order (each output
  component `((m[12+c] + m[c]*x) + m[4+c]*y) + m[8+c]*z`, stored component by component as the asm
  stores them, so even an in-place call gives the asm's result), and the outcodes from the same
  comparisons (`cmpltps` is `<`, `cmpnleps` is `!(<=)`, true for a NaN) against the same tables,
  read as the asm reads them (`pcvu_one` holds farclip by then: the caller writes it).
- **cpuid.cpp**: `bh_cpu_detect`, with the compiler's `<cpuid.h>` (its `__get_cpuid_max` does the
  EFLAGS.ID test on i686): the same leaves into the same globals, quirks kept (only Intel sets
  `cpu_sse2`, Cyrix never `cpu_sse`, AMD reads leaf 0x80000001 whenever 0x80000000 returns
  nonzero). The SSE probe (`__try { orps }`) is cl's only now: clang-cl had dropped its handler
  anyway (clang.md), and every system the port builds run on saves the SSE state.

How each was checked: `tools/asmeq.py` builds the asm and the C from the same source with the
Linux build's game flags (the asm by undefining `__clang__` after the system headers, so each
seam takes cl's branch, which clang compiles too) and compares their outputs on i686: the
magnitude over 1.8 million vectors of every kind of float (game-sized, any bit pattern, tiny and
huge, the specials), the transform over 8192 cases of 1 to 8 points (one in eight in place), each
under 7 MXCSR modes (the four roundings, FTZ, DAZ, both), and the CPU detection on this CPU and on
28,672 made-up ones (Intel, AMD, Cyrix, other vendors and near misses, 8 leaf-0 and 7
leaf-0x80000000 maxima, random leaves; the asm's `cpuid` and `popfd` replaced by stand-ins, and no
CPUID). All identical, except that where two different NaNs meet (two of x, y, z NaN) the result
may carry the other one's payload or sign: LLVM may swap the operands of a commutative add, and SSE
returns the first operand's NaN (5,586 of 1.8 million results, all NaN either way; no game value
depends on a NaN's payload). The harness notices a one-ulp change (`--c-flags="-mfma
-ffp-contract=fast"` fails it) and a changed CPUID case. The C also doesn't need 16-byte aligned
vectors, where the asm's `movaps` faulted. Both clang builds compile the C to the same scalar SSE
(`mulss`, `addss`, `sqrtss`; no x87), and no Linux translation unit that names `__asm` or includes
the asm headers has MS inline asm left in its LLVM IR (`inteldialect`). The MSVC gate: `.text` and
`.data` unchanged, exact 6282 to 6282. In the game: the clang-cl exe's smoke route under Wine and the
Linux build's (`tools/smoke_linux.py`) pass, 18 of 18 checkpoints each, and both reference replays
play `IDENTICAL` on Linux (hub1 9,142 frames, whub2 21,870).

Left as asm, listed: port/msvc71/cxxframehandler3.c (clang-cl only: a naked `__CxxFrameHandler3`
taking FuncInfo in eax, for 7.1's CRT; it has no meaning outside 32-bit Windows), port/mixer/
stb_vorbis.c's `__asm int 3` (in `#if LIBVORBIS_MDCT`, never compiled), and src/plugin/loader.c's
GNU `__asm__` for the FPU guard (`fnstcw`/`fldcw`, `stmxcsr`/`ldmxcsr`: no C for the x87 control
word, and it is right on x86_64 as it is). `tools/scan64.py` now counts the asm outside cl-only
branches (`asm-port`): 0 of src/'s 146 lines. `-fno-pic`/`-no-pie` were still on (cmake/linux.cmake)
after step 3.

**PIE** (s64c, 2026-12-24). With no asm left in the Linux build, cmake/linux.cmake drops `-fno-pic` (the
game's flags and bh_dx9's) and `-no-pie` (the link), so the exe is clang's default on Linux: `-fPIE`
code linked `-pie`, loaded at a random base. Nothing in the game needed a fixed address: the pools are
allocated at run time, the data's own pointers (vtables, tables of strings and functions) are 11,022
`R_386_RELATIVE` slots the loader fills, and there are no text relocations (no `TEXTREL`). i686 has no
PC-relative data addressing, so every function that touches a global first finds the GOT in a
register (`ebx`): `.text` grows from 2,246,376 to 2,440,952 bytes (+8.7%). The crash report
(port/shim/log.c) now prints code addresses relative to the exe (`eip 0x1af6`; the exe's base on a
line of its own; a library's as `name+offset`), so `llvm-symbolizer --obj build-linux/bionicle`
resolves them as it did; checked on a test program that crashes in a PIE. `tools/asmeq.py` builds
its C as PIC like the game and keeps `-fno-pic` for the asm side only (the asm addresses its tables
absolutely); it still passes (the magnitude, the transform and the CPU detection identical, NaN
payloads as before). The release build (cmake/clang-linux-i686-release.cmake, Debian 11's glibc
2.31) builds and packages (`port/package/package.sh --release`; the exe needs at most GLIBC_2.29, and
lists ld-linux.so.2 as NEEDED now, for `___tls_get_addr`), and the packaged exe runs to the title;
the plugin build (`-DBH_PLUGINS=ON`) builds and loads the hello plugin. The smoke route passes (18 of
18) and the three reference replays play `IDENTICAL` (hub1 9,142 frames, whub2 21,870, pad1 5,859).
Speed: not cleanly measurable on this machine. The hub1 replay took 378 s on the non-PIE build, then 414 s
and 490 s on PIE, back to back, with the load average at 22-24 from other units' builds the whole
time (lavapipe draws on the CPU, so the load sets the frame rate); the smoke's frame-rate lines on PIE
read 19.7 to 35.8 frames a second in play (running.md gives 17 to 37 for the hub on lavapipe),
against 34.9 to 63.4 in s64b's non-PIE smoke, run at another time under another load. PIE was 10% and 30% slower in those runs, which differ from each
other by 18% on the same exe, so the PIE cost (on i686 usually a few percent: a register given to
the GOT) can't be told apart from the load here; a replay's CPU time on an idle machine would settle it.

### 3.2 Raw offsets

Field accesses by byte offset instead of by name (`tools/scan64.py` "rawoff"): 145 lines written
inline in 29 files (`*(int *)((char *)DAT_00652cbc + 0x146c)`, `((unsigned char *)HiddenNode)[0x29]`,
`*(VuVec *)((char *)Opponent + 0x6d0)`), 15 macros (`PL_I(off)`, `PL_F`, `FE_I`, `MTL_F`, `MTL_I`,
`CD_LOADTYPE`, `CD_MEMSTART` ...) used on 138 lines in 7 files (nushaderobject_pc.cpp 44,
creaturemgr.cpp 43, download.cpp 16, player.cpp 13, levelmgr.cpp 11, target.cpp 9), and 51 byte
offsets used as `int` indexes (`((int *)DAT_0064dc44)[0x76c / 4]`; 39 of them in nuhgobj.c, reading
the file header, which section 2 covers). linux.md 4.3's "36 accesses in 12 files" was a narrower
pattern. About 280 lines.

Each offset is cl's layout; on x86_64 every field after the first pointer or vtable pointer moves.
Most of these objects are classes with a vtable at 0 (Creature, Player, the managers), so nearly
every offset moves. Each needs the named field: where the struct already names it, a rename;
where it is an unknown run (`Field0a4`, `unknown_0c`, `DAT_` globals), naming it first. The
matching build is unaffected by a named field at the same offset (the code is the same).
**Medium**: mechanical where the field is known, research where it isn't. The layout checks keep
each conversion honest on i686.

**Under way** (s64b, step 4, 2026-12-24). Each access is rewritten in place (same line) as the field
the struct already names at that offset; where the file lacked the struct's definition, its header is
included (no file so changed uses `__LINE__`). Every conversion leaves the MSVC exe's `.text` and
`.data` byte-identical (`tools/gate.py --same-exe`) and every object of the Linux build the same in
code and data (`tools/seccmp.py` on the object trees): the offsets are the same, only the spelling
changes. The offsets were mapped to names with clang's record layouts of the Linux build
(`-Xclang -fdump-record-layouts-complete` on the file's compile command; cl's layout on i686).

- 4a: things.cpp's `pipwindow_s` (`Flags` at 0x14, `SpecificThing` at 0x18; main.h included), the six
  bosses' `CurrentBoss->CPad.attacks` (0x590 + 0x24), creature_brutaka.cpp's FPSPlayer `GoldMode` and
  `CanGoGold` (0x1164, 0x1168), profile.cpp's `AutosaveWindow->active` (the bit-field at 0x58).
  `tools/scan64.py` rawoff: 145 lines to 128.
- 4b: creature.cpp's `ApiPos`, `ApiRadius`, `RotY` and the player's `CurrentTargetId` and `Attack`;
  player.cpp's `theSoundManager->post_cutscene_timer`, `GenWeapon::WeapAttrib` and `PushVel`; the
  download manager's `Toy.PirakaCharacterIndx` (GuiGame.cpp) and `Face.facePos` (gameaiscript.cpp).
  rawoff 128 to 114. Left raw on purpose: CalcCameraMtx's `WAttrib + 0x34` and `+ 0x30`
  (`ShoulderCamBase`): as a member access clang may assume the address in bounds (the raw form isn't,
  under `-fwrapv`), and it merges the two `NewSeekHalfLife` calls, the same behaviour in other code.
  Named, they want a run of the Linux build, not only the object comparison.
- 4c: gamesys.cpp's `PipWindow->Flags`, the level manager's `NumCheckpoints` and
  `DayNight.Alpha[5..8]`, the player's `LevelCompleteTimer`, `DAT_0064e050->active`; levelmgr.cpp's
  `GenWeapon` `FirePressed` and `Overheated`. rawoff 114 to 103.
- 4d: creaturemgr.cpp's CreatureSwitch (`Shootable->Active`, `->Name`, `Puzzle->Name`, the player's
  `InsideContext` and `ApiId`, the level manager's `CurrentContextMoveArea`, cast to the switch's own
  `contextmovedata_s *` as before), the level manager's `rtl` (download.cpp, frontend.cpp),
  `WaitIntroCutscene` (cutscn.cpp) and `FadeOutLevelNow` (lev.cpp), leveldata_s's
  `CharacterMemSize`. rawoff 103 to 92.
- 4e: download.cpp's RootMotion stores `m->_32` and `m->_30` (NUMTX). rawoff 92 to 90.
- 4f: player.cpp's climb trigger, `Trigger->Init` (ABILITYINIT) `ClimbStrafeMode`,
  `ClimbStrafeSplineLookAhead` and `GameCriticalProgress`. rawoff 90 to 84.
- 4g: creature.cpp's `CharInst->cd` (RemoveDependancies compares it, as an id, with a `bh_intptr_t`:
  the raw `int` read would have taken half the pointer on LP64) and `CharInst->cur_state.state` and
  `.cycle_time`. The Linux object differs in one instruction: `cmp %edi,0x40(%eax)` became
  `cmp 0x40(%eax),%edi`, before a `jne` (equality: the same flags either way). rawoff 84 to 82.
- 4h: chains through `char *` by name: gamesys.cpp's checkpoint names
  (`CheckpointData[j].Bounds->Name`), levelmgr.cpp's cut-scene camera
  (`Field0a4->cutscene->cameras->cutcams[Field0a0].mtx`) and its `Field0ac->cutscene->cameras`
  test. rawoff 82 to 79.

Checked in the game too: the reference replays play `IDENTICAL` on a Linux build whose objects are
4c's (code and data the same as step 3's), and the Linux smoke route passes (18 of 18) on the
build of 4h (its `.text`, `.data` and `.rodata` those of the binary the route ran).

**Finished** (s64c, 2026-12-24), under the maintainer's rule of that day, "equivalent code + runs": a
Linux object may change where the change provably does the same thing (operand order, register choice,
a merged call), as long as the smoke route and the reference replays stay the same; the MSVC exe's
`.text` and `.data` stay byte-identical as before. rawoff 79 lines to 15, rawoff-index 51 to 41, the
raw-offset macros 15 to 5 (their uses 138 lines to 94); syntax64 589 diagnostics to 584 (the pointer
casts that went with download.cpp's `CD_MEMSTART`/`CD_MEMEND` stores and `PL_I(0x7f8) = (int)this`).

- Fields named in their headers where the code read padding: creature.h's `ai_action_pos` (0x120, the
  AI processor's action position; Roodaka's jump reads it as three parameters), with a layout check
  for the clang builds only (`#ifdef __clang__`: one more typedef there and cl 7.1 compiles
  `MapRoomStuff::Initialise`, in frontend.cpp, which doesn't use it, with two loads in the other
  order), and aicreat.h's `AIPATHNODE_s::appflags` (0x29). The gate's byte comparison is the check
  that each name sits at the old offset.
- Types the files didn't have, declared from aisys.h's (the game files can't include it next to the
  game headers' forward declarations) with their real member types, so they hold on LP64 too:
  aicreat.h's `AISTATE_s`, `AIACTION_s`, `AISCRIPTACTIONDEF_s`, `AIGROUP_s`, `AIPACKET_s` (its path
  fields), `AIMESSAGE` (`val`), and `AISYS_s` (moved from creaturemgr.cpp, for creature.cpp's
  `aisys->creatures`). From elsewhere: `Rigid::Body` (levelmgr.cpp, 5 lines), `NUFMVMTL` (GuiMaker.cpp's
  movie material), `HITTARGET`/`Creature` behind `DamageFnDataParent` (target.cpp), `ABILITYTRIGGER`
  behind `prog->Task` (GuiGame.cpp), the cut-scene character's `CharDef->obj` (cutscn.cpp), the
  camera's `NuCam`/`MtxLastFrame` (main.cpp), the light's `view`/`warpTransform` floats
  (nurndrshadow.c).
- Flag words as their bit-fields: `GamePad->AnyButtonPressed` and `MenuCancel`, the shop room's
  `bActive` and `bit3`, `ICut->is_playing`/`is_paused`, the puzzle segment's `Completed`/`Automatic`,
  `RigidBody::InScene`/`Sleeping`, the collision spline's `NotWater` ... `PuzzleTurnOn` (levelmgr.cpp's
  `CS_*` macros), the target list's `Targetable` ... `Critter` (target.cpp's `TFL`). cl 7.1 compiles a
  one-bit test in a condition as the mask test (tried on its own first: a bit read as a value, say
  returned, can compile differently); each file here compiled the same.
- The macros gone: player.cpp's `FE_I` and `PL_I` (the front end's rooms' `Active`, `MainHub`,
  `NewSessionStart`; the terrain character's `ParentPlayer`, `Health`), levelmgr.cpp's `PL_I`/`PL_F`
  (`InsideContext`, `Flags2`, `DeathTime`, `CharacterDeathTime[]`, `SfxIdCheckpoint`, `GoldMode`,
  `CurrentLegoCount`), AmbSounds.cpp's `PL_F` (`GetPos()`), levelmgr.cpp's `CS_*`, target.cpp's
  `TFL`, download.cpp's `CD_MEMSTART`, `CD_MEMEND` and `CD_ISBOSSMASK`. download.cpp keeps
  `CD_LOADTYPE` for `ProcessEvenWhenPaused`'s 7 uses: with all 16 of the file's uses named, cl
  compiles `SpineResidentManager::ProcessLink`, which uses none, with two loads swapped (not the
  line numbers, not the macro table: any two of the three groups of uses named compile the same,
  all three don't).
- Also by name: the Roodaka jump, `WasMagnetisedMtx` and `CameraMtx` rows, the opponent's
  `GetPos()` and terrain matrix (`TERRCHAR`), `Target->Mtx`, the AI path info's `onpath`, the
  locators' `pos` (`AILOCATOR`), `CharAttrib`'s head-explosion names, `Mtl->attrib` as a word,
  `ShoulderCamBase` (CalcCameraMtx, left raw in 4b).

Every change left the MSVC objects' code and data the same (each file compiled alone and compared,
then `tools/gate.py --same-exe`). Of the Linux build's 582 objects 579 are the same in code and data as
step 1's (the PIE build), and three differ, each checked instruction by instruction:

- creature.cpp, `ResetDynamicCreature`: `row->alive |= 1 << (ai_groupix - ai_group->nacross *
  ai_formz)` multiplies the 32-bit word at `nacross` (`imul 0x8(%eax),%edi`) where it had loaded the
  byte (`movzbl`). Only the low 6 bits of the product reach the shift (`shl %cl`, `test $0x20,%cl`),
  and those depend only on the low byte of each factor, which is `nacross`; the 3 bytes after it are
  the struct's own padding, which clang now knows is there. Registers otherwise.
- gamesys.cpp, `GameSystem::Process` and `InterpretPad`: the shop room's `bit3` and `bActive` load
  the bit-field's 32-bit unit (`movl 0x3a8`) where the raw code loaded its first byte (`movzbl`),
  then keep only bit 3 or bit 0 as before. Two bytes shorter, so one alignment pad is 16 bytes
  shorter, and every later function's address in the object moves by 0x10 (the `GOTOFF .text` lea's
  and the call and branch targets; no other instruction changes).
- player.cpp, `FPSPlayer::CalcCameraMtx`: with `ShoulderCamBase` named, clang keeps `WAttrib` in a
  register instead of a stack slot, swaps two locals' stack slots, and the two `NewSeekHalfLife`
  calls share one call site (the same arguments chosen by the branch; the weight `CALCPOW_0_1f` still
  read after the first call). The loads, stores and calls are the same, in the same order.

Checked in the game: the Linux build of all this passes the smoke route (18 of 18) and
plays the three reference replays `IDENTICAL` (hub1 9,142 frames, whub2 21,870, pad1 5,859); the clang-cl
exe's smoke route under Wine passes too (18 of 18; the Wine prefix's save folder still holds only nuconfig.txt).

What's left (rawoff 15 lines in 5 files, `scan64.py --list rawoff`; rawoff-index 41; the macros):

- File data read in place (step 5): nuanim.c's packed curves read their scales as the first floats
  of `key_array` (9 lines), edspline.cpp the spline count as `((int *)voidptr)[2]` (2), nuhgobj.c the
  object file's header as an `int` array (39 rawoff-index lines). All 4-byte fields, so right on
  LP64 as they are; they get names with their loaders.
- The material's shader description (`NUMTL.desc`, `NUSHADERMTLDESC` held as ints because its double
  would pad NUMTL): nurndr.c's three bytes at 0xfc-0xfe, nushaderobject_pc.cpp's `MTL_F`/`MTL_I`/
  `MTL_U` (44 lines) and creaturemgr.cpp's `MTL_I` (43). Their fields are unknown (`unknown_038[]`,
  ...) and NUMTL is loaded in place from the object files (section 2): naming them belongs to the
  NUMTL conversion.
- `Creature::TerrCharMem` (0x210 bytes holding a `TerrainCharacter`): player.h's `TerrMtx()`
  (`this + 0x6b0`) and creature.h's `GetPos()` (`TerrCharMem + 0xf0`, not counted by the scan).
  TerrainCharacter holds pointers (`Body` at 0x24), so on LP64 it outgrows 0x210 and its `Mtx` moves:
  the char array has to become the type (a header change cl may compile differently, so not here).
  **Done** (s64d, below).
- nurndritem.cpp's `((int *)item->unknown_20)[0x22]`: the vertex stride, 0x88 into a NUGEOM, past the
  fields nugeom's header declares (no PS2 name for it). **Done** (s64g, step 6a, below): `stride`.
- download.cpp's `CD_LOADTYPE` (above: cl).
- nugscn.c's `void *unknown_00[0x2c / 4]` (the D3D buffers' vtable slots before `Lock`) and
  nurndrshadow.c's `[0x48 / 4]` (a texture's `GetSurfaceLevel`): COM vtable slots by index, the same
  slots on any pointer size; they count as rawoff-index only because the index is written as bytes / 4.

**`TerrCharMem`** (s64d, 2026-12-24; the maintainer's decision of that day: the type under `__clang__`
only, the MSVC build keeps the char array). In the port builds `Creature::TerrCharMem` is the
`TerrainCharacter` itself, so its size and fields follow the pointer width:

- The struct moved, unchanged, from game/terrchar.h to its own header, game/terrchartype.h, which
  terrchar.h includes where the struct was (cl reads the same declarations in the same order) and
  creature.h includes in the port builds (terrchar.h can't be included there: it includes creature.h
  through gamesys.h). Under cl, creature.h still declares the char array.
- The uses take the address through a macro, `CREATURE_TERRCHAR(cr)` (`&cr->TerrCharMem` in the port
  builds, the original's `(TerrainCharacter *)cr->TerrCharMem` under cl), and `CREATURE_TERRPOS(cr)` for
  the position (`TerrCharMem.Mtx` row 3; cl: `TerrCharMem + 0xf0`): 27 places in 12 files, the four
  `TERRCHAR(c)` macros among them, each line edited in place. `GetPos()`, player.h's `TerrMtx()` and
  `TerrChar()` name the fields under `__clang__`. Where the player's terrain character was found by
  the player's own offsets (`(char *)DAT_00652cbc + 0x6e0`, `+ 0x6b0`, `+ 0x5f0`, `+ 0x6d0` for the
  matrix's third row: debug.cpp, frontend.cpp, pickup.cpp, gameaiscript.cpp's `PLAYER_TERRCHAR`),
  player.h's `FPSPLAYER_TERRCHAR`, `FPSPLAYER_TERRMTX` and `FPSPLAYER_TERRPOS` name it in the port builds and
  are those expressions under cl; creaturemgr.cpp's `cr + 0x6d0` and gameaiscript.cpp's `cr + 0x6a0` (a
  creature's position and matrix) take the creature macros.
- The player's view of the terrain character in the same union (`TerrEdgeFlag`, which is `OnGround`,
  `TerrainType`, the climbing and walking bits, `TerrRadiusVecY`, `TerrRadiusOffsetY`; FPSPlayer's code
  reads them as its own members, about 70 uses) is placed in the port builds by the struct's own offsets
  (`__builtin_offsetof(TerrainCharacter, OnGround)` ... as the pads), so it stays over the same fields on
  any pointer size; under cl its pads are the constants they were.
- Layout checks, port builds only (a new typedef can change cl 7.1's code, 3.2 above), all cl's i686
  offsets: TerrainCharacter's `Body` 0x24, `OnGround` 0x80, `Mtx` 0xc0, `RadiusVec` 0x140, `ParentCreature`
  0x20c and its size 0x210 (terrchartype.h); `Creature::TerrCharMem` 0x5e0, its `Mtx` 0x6a0, and the view's
  fields at 0x5e0 plus 0x80, 0x94, 0x144, 0x154 (creature.h); FPSPlayer's `TerrCharMem` 0x5f0 and its `Mtx`
  0x6b0 (player.h, with `-Winvalid-offsetof` off around its checks: FPSPlayer isn't standard-layout).

The MSVC exe's `.text` and `.data` are byte-identical (`tools/gate.py --same-exe`, exact 6282 to 6282), and
so are all 582 objects of the Linux build, code and data, against main's (`tools/seccmp.py`): under
`-fno-strict-aliasing` the member and the cast char array give clang the same address arithmetic, so no
difference had to be argued under the equivalent-code rule. `tools/scan64.py` now counts the raw offsets
outside cl-only branches as well (`rawoff-port`, like `asm-port`) and the raw-offset addresses that aren't
dereferenced on their line (`rawaddr`: `(T *)((char *)p + 0x..)`, which `rawoff` doesn't match): rawoff
stays 15 lines (`TerrMtx()`'s is cl's only now), rawoff-port 15 to 14, rawaddr-port 97 to 87. What rawaddr
lists next: the player's `Creature` subobject as `(char *)DAT_00652cbc + 0x10` (19 lines with `this` and
`Player`), its `TargetInfo` at 0x890 (8), the API object and AI packet macros (`+ 0x28`, `+ 0xa8`: 7), the
bosses' `Opponent + 0x3c` (15),
download.cpp's and charattrib.cpp's `characterattrib_s` offsets (0x260, 0x2a0, 0x2b0).

### 3.3 Layout checks

481 check lines in 33 files (gamesys.h 215, download.cpp 42, creature.h 23, levelmgr.h 22,
creaturedata.cpp 21, ...); 463 fail on x86_64 (all in src/game, 2 in gameapi/ai). They state cl's
32-bit offsets, which is what the raw offsets and the in-place data need, so on x86_64 they can't
hold. Plan: keep them for 32-bit builds (`#if` on the pointer size, one macro), and add 64-bit
checks only for the structs whose layout still matters there: the on-disk structs of section 2 and
the save. **Small**, once the raw offsets are gone (until then the checks are what protects them).

**Done** (s64h, step 7a). nutypes.h's `BH_LAYOUT32(cond)` is the condition where pointers are 4 bytes (cl, clang-cl,
the i686 Linux build) and 1 where they are 8; the 478 lines that failed on x86_64 take it in place (219 `typedef char`
and `char (*)[...]` lines, and `GS_OFFSET`, `GW_OFFSET` and `OFFCHK` at their definitions), so cl's and the i686
checks are what they were and x86_64 skips them. None is checked against the 64-bit layout: they state the game's
structs, whose layout matters on x86_64 only where the data is the file's, and there the converters check it (ghg.c's
views against the renderer's structs on every target, scene.c's x86_64 sizes). What they protected on i686 is
unprotected on x86_64: the raw offsets left (scan64's rawoff-port 13, rawaddr-port 87 lines) read cl's offsets there.

### 3.4 `long` and the Win32 types

LP64 makes `long` 8 bytes; Windows (and the i686 builds) 4.

- port/include/windows.h: `DWORD`, `LONG`, `ULONG`, `HRESULT` (and the `_PTR` types, rightly) are
  `long` (its own comment: kept so the source's mix of `DWORD` and `unsigned long` means what it
  did; a 64-bit port makes them fixed-size). The ILP32 check (windows.h:17) and bh-linux.h's
  `#error` stop the build first. The win32fixed variant shows what fixed sizes remove: 68
  diagnostics on 63 lines (d3dCalls.cpp's and nusound.cpp's `HRESULT`s, `GetTickCount`, `DWORD`
  fields). The sound loaders read `.rad` and WAVE headers into `DWORD` arrays and `WAVEFORMATEX`
  (nusound.cpp:424, :1348, :1376-1379): right only with a 4-byte `DWORD`.
  **Done** (s64a, step 2): `DWORD`, `LONG`, `ULONG` and `HRESULT` are `int`-based, `INT_PTR` and
  `UINT_PTR` `intptr_t`/`uintptr_t`, `GUID.Data1` `unsigned int`. The link reported no mismatch:
  each C++ function is declared with the same spelling wherever it is declared. On i686 every
  object of the game compiles to the same code and data as before (only five mangled names change,
  consistently: `BinkFindFormats`, `BinkCreateTexture` and three `WavReader` methods); the port's
  log formats that printed a `DWORD` with `%lu` now use `%u`.
- The source's own `long`: 48 lines in headers (pcapi.h 42: its DirectInput COM interface
  `virtual long __stdcall ...`; library.h 4; nurndr.h 2) and 52 in .c/.cpp (27 in three src/stubs
  DirectInput data formats with `unsigned long` fields; pcapi.cpp 9; nugscn.c, nuhgobj.c, nurndrq.c,
  nutex.c, nulight.c: hand-written COM vtable views, `long (__stdcall *Lock)(...)`). The COM views
  matter: DXVK native returns a 32-bit `HRESULT`, and a `long` return read on x86_64 takes the
  upper half of rax as well, so `if (hr < 0)` can lie. They become `HRESULT`/`DWORD` (fixed-size).
  In C++, `DWORD` as `unsigned int` mangles differently from `unsigned long`, so declarations that
  mix the two have to agree (the link reports each).
  **Done** (s64a, step 2): pcapi.h's DirectInput interfaces and `DIPROP*` views, the C views'
  `Lock`/`Unlock`/`Release` (nugscn.c, nuhgobj.c, nurndrq.c, nutex.c, nulight.c, nurndrshadow.c) and
  the prototypes of the D3D wrappers and `Sleep` are `bh_long32_t`/`bh_ulong32_t` (`long` under
  `_MSC_VER`, `int` elsewhere); pcapi.cpp's results and XInput prototypes `HRESULT`/`DWORD`. What
  is left of `long`: library.h's CRT globals, the three DirectInput data formats in src/stubs, and
  the plugin host's own.
- **Small** (about 100 lines, plus the link errors the change uncovers).

### 3.5 Allocator arithmetic, pools and memory budgets

- VARIPTR's `unsigned int intaddr` (above, 203 lines): **medium**, mostly one type change. What
  survives it (`tools/scan64.py` "mask32", "stride4"): 127 alignment masks on `intaddr`
  written as unsigned 32-bit constants (`(p->intaddr + 15) & 0xfffffff0`: creaturedata.cpp 31,
  lev.cpp 29, frontend.cpp 13, ...), which zero-extend and so clear the upper half even of a 64-bit
  value (`~0xf` and `~(align - 1)` sign-extend and are fine), and 28 carves of `n * 4` bytes, among
  them arrays of pointers (`charptrArray`, `BIOSPLINE **`: creaturedata.cpp:2091-2104,
  charattrib.cpp:190-199, levelmgr.cpp 9, gameai.cpp:965, scenemgr.cpp:155), which overflow at 8
  bytes a pointer. `DAT_0064eccc` is declared `unsigned int` and read as a VARIPTR (56 uses), and
  soundmgr.cpp:948 copies `0x198c` bytes of `NUSOUND_FILENAME_INFO`s (which hold a `char *`):
  `sizeof` instead.
  **Done** for the masks (s64h, step 7d): the 130 on addresses (`0xfffffff0`, `0xfffffffc`, `0xffffffc0`, `~3u`)
  are `~(bh_uintptr_t)0xf` and the like, the same constants under cl; scan64's one mask32 line left masks an index
  (debris_pc.c:585). **Done** (s64i, step 8a): the carves of pointer arrays (`sizeof(T *)`; stride4 28 to 4, and
  the `4 * n` and `n * 0xc` forms the pattern misses, step 8b) and soundmgr.cpp's copy (`sizeof`); `DAT_0064eccc` is a
  `bh_uintptr_t`. Found by running, beside them: `NuMemAllocFn`'s debug bytes and the shader compiler's arenas (step
  7d, measured in step 8c), `NextFreeMemWatch`'s reserve (step 8b). **Done** as a class (s64m, step 11): every size
  written as a literal or `sizeof(int)` for a record or array with pointers (allocations, pools, clears, copies,
  carves and strides; 21 lines), and scan64's `size32` kind in the ratchet. **Swept by hand** (s64o, step 13)
  for the forms scan64 can't see: a size in a variable of another name, an int copy loop over a record with
  pointers, a buffer declared with a literal extent that holds records with pointers (the frustum stack, a
  preload folder's record; the rest checked right, each listed there).
- The eight pools are declared under `__clang__` with tools/pools.py's extents **in bytes**
  (`NURNDRITEM nurndr_items[BH_POOL_BYTES_nurndr_items / sizeof(NURNDRITEM)]`, pools.h): elements
  with pointers grow on x86_64, so the same bytes give fewer elements than the code indexes (0x4000
  render items). They have to be sized by element count. `nurndr_dwa_pool` (31 MB of `char`) is a
  bump arena of pointer-holding records: it needs a 64-bit budget. **Small.** **Done** (s64j, step 9b): `BH_POOL(name,
  type)` (tools/pools.py's header) declares the original's element count where pointers are 8 bytes; `nurndr_dwa_pool`
  is indexed in bytes, and its records are written at cl's size (0x208), so its extent stands.
- Budgets in the data: the config files give byte sizes for character, weapon, Piraka and idle-anim
  memory (`Game.CharPermMemSize[]`, `WeapPermMemSize[]`, `PirakaMemSlotSize` lev.cpp:1746,
  `IdleAnimMemSize`, the level's `CharacterMemSize` lev.h:653; used at download.cpp:1105-1601), sized
  for 32-bit objects and anims: a 64-bit build scales them.
- Fixed budgets: the big buffer (`PC_BIGBUFFSIZE`, main.cpp:2119, the level buffer's bump allocator)
  and the 64 MB heap (pcapi.cpp:5396) are sized for 32-bit data. Data converted to 64-bit in-memory
  structs grows, so the budgets have to grow with it; how much is measurable only by running.
- `operator new`/`delete` declared with `unsigned int` sizes: 10 declarations in 8 files (12 errors
  counted, two from calls). `size_t` (the same type on MSVC). **Small.**
  **Done** (s64a, step 2d): every declaration takes `size_t`; editor.cpp's 35 member offsets by
  subtraction from a local `dummy` are `offsetof(EdShootable, ...)` (the same constants on all three
  compilers: the objects are unchanged).

### 3.6 The save

`savegame.bin` (saveload.c:132-147 load, :160-184 save) is `Profile::SaveMem` (`char[4096]`,
profile.h:130) plus a 4-byte checksum (the sum of the data as 4-byte ints, apisave.c:64, checked at
:149): 4100 bytes. `SaveMem` is a memory-file stream: version 14, then chunks (a 12-byte `PHDR`,
profile.h:25) whose fields are written one at a time with `NuFileWriteInt`, `WriteFloat` and
`WriteChar` (profile.cpp:1957-1972: header, pending unlocks, preferences, level, character and mask
unlocks, an end marker). No struct is written raw, and there is no pointer, `long` or `size_t` in
the stream; the Profile's pointers lie after `SaveMem` and are never saved. `code.bin` is 4 bytes
(profile.cpp:2082-2092). So an x86_64 build reads and writes the same bytes as the original
(`int` stays 32-bit, little-endian), with nothing to do. `Mappings.dat` and the per-config `.dat`
files are raw `PC_INPUT_CONFIG` (pcapi.h:149, 0xdc bytes, no pointers): compatible too.
(linux.md 2.7, 4.3 and 6 call the saves raw structs; the bytes are a stream of fields.) **Nothing.**

### 3.7 Bink and other dependencies

- Bink: the port decodes with FFmpeg (port/bink), fine on 64-bit; binkw32.dll is Windows-only and
  unused on Linux. The game's Bink player (src/nu2api/nufmv) has 4 lines (`DWORD`s).
- SDL3, DXVK native, vkd3d-shader, FFmpeg: 64-bit first. port/deps/build.sh builds them for i686
  only today; an x86_64 build needs a second prefix (x86_64 Mesa/lavapipe and the Vulkan loader for
  the headless runs). Whether that grows the store was not checked.
- bhdx9 (Wine's d3dx9 and ours): 18 `size_t` → `UINT` conversions (harmless) and debug.c's
  `D3DXCONSTANT_DESC` size check (48 is the i686 size; the struct has pointers).
- port/shim: log.c's crash handler reads `REG_EIP`/`REG_ESP` (x86_64: `REG_RIP`/`REG_RSP`);
  dsound.c and file.c 4 `DWORD` lines. The shims define Win32 types themselves, so they follow
  windows.h. **Small.**
- The toolchain: nix/linux32.nix's wrapper has an x86_64 twin that should need nothing new in the
  store (clang-unwrapped, the same bi-arch headers, the x86_64 glibc and libstdc++ the dev shell
  already has; not built), and a
  cmake/clang-linux-x86_64.cmake. CMakeLists.txt's pointer-size stop goes. -malign-double has no
  effect there and `-mms-bitfields` still gives cl's bit-field packing; `-mno-implicit-float` works
  on x86_64 (checked: struct copies go through general registers, float math stays SSE).
- x32 (ILP32 on x86_64) would avoid all of this but has no SDL3/DXVK/Mesa builds and is often
  disabled in kernels; not an option.

### 3.8 The plugin ABI

sdk/include/bh_plugin.h is pointer-width clean by design (docs/plugins.md 3.3): fixed-size integers,
`float`, data and function pointers, handles as `uint32_t` (`bh_creature`), no `long`, `size_t`,
`bool` or enums. What depends on the pointer size is only the layout: `bh_str` (`ptr`, `len`) is 8
bytes on i686 and 16 on x86_64 (`len` at 8), and the tables (`bh_core` 32 → 56 bytes as of ABI 0.3,
`bh_game_v0`, `bh_render2d_v0`, `bh_creature_v0`, `bh_level_v0`, `bh_gui_v0`, `bh_plugin_desc` 28 → 48,
and the GUI payloads that hold a `bh_str`) double their pointer slots and align to 8. The tables carry
their own `size`, so `BH_HAS` works on both. tools/bindgen-sdk.sh already generates
bindings_x86_64.rs (for the mock host) and checks that the two bindings differ only in layout tests.
For a 64-bit host: an x86_64 table in sdk/tests/abi_layout.c (it `#error`s on anything but i686),
sdk/check.sh for x86_64-unknown-linux-gnu (and x86_64-pc-windows-* if Windows 64 ever matters),
and plugins built per architecture (a 32-bit plugin can't load into a 64-bit game). `bh_str` by
value is fine: each target's C compiler and Rust's `extern "C"` agree with themselves. **Small.**
**Done** (plug64, step 16): the x86_64 table and check.sh's x86_64 steps; the x86_64 build with
`-DBH_PLUGINS=ON` loads the examples built for x86_64 and passes `tools/replay.py test-plugins` as i686 does,
after one fix in the host (a GUI parameter's number test cut the pointer to 32 bits); a 32-bit plugin is
refused by name and architecture. The ABI itself is unchanged.

### 3.9 Vtables and pointers to members

- Vtable pointers are 8 bytes: covered by the layout checks and the raw offsets (3.2, 3.3). The
  hand-written vtable calls index by slot (`(*(void ***)tex)[0x48 / 4]`, nurndrshadow.c:43): the
  index stays right on x86_64. levelmgr.cpp's view of CutSceneManager's vtable is a declared class,
  so the compiler lays it out.
- creaturedata.cpp's member-function pointers (linux.md 1.12, `MEMFN_COPY`): Itanium's pointer to
  member is 16 bytes on x86_64, which is exactly the `int MoveFn[4]`/`int MoveAnimFn[4]`/`int Fn[4]`
  fields in lev.h:185, 311-312; the Linux `memcpy` of `sizeof` the pointer copies all 16. The calls
  cast the field back. Nothing to do on x86_64 Linux; the table entries (`ATTACKFUNCNAMETOFUNC`, 0xc
  bytes on i686) become 0x18, which only the checks notice. (MSVC x64 sizes pointers to members
  8-24 bytes by inheritance; a Windows 64 build would need the field checked.)
- The other 40-odd pointer-to-member uses (`VuVec &(VuVec::*Assign)(...) = &VuVec::operator=`, the
  `bh_keep_` keepers) are ordinary C++.

### 3.10 Alignment

`VuVec`, `VuMtx` and 9 other types are `__declspec(align(16))`, and the source reads plain `NUMTX`s,
float arrays and in-place data through them (clang.md: 737 casts in 61 files); `-mno-implicit-float`
keeps clang from moving them with `movaps`, and it works the same on x86_64. glibc's malloc and the
stack are 16-aligned on x86_64. What changes: a converting loader (section 2, option (a)) allocates
its in-memory structs and can align them; data left in place (option (b)) keeps the file's
alignment, as today. The magnitude asm's `movaps [eax]` needs 16-aligned vectors either way (its C
replacement doesn't).

### 3.11 Pointers as numbers

Beyond truncation, a few places use pointer values: `NuRndrStreamSlotFind((int)geom, ...)` keys a
cache on a pointer, `Game.RemoveDependancies(2, (int)cr)` passes one as an id, GUI callbacks carry
small ints in `void *`. Truncated keys on x86_64 could collide (two objects 4 GB apart); with
`uintptr_t` they don't. Sorting or hashing by pointer would change order between i686 and x86_64,
which the smoke route's checkpoints would show; not checked.

## 4. Estimate

| area | size | counts |
|---|---|---|
| Toolchain, CMake, guards, x86_64 deps | small | 1 toolchain file, 2 guards, port/deps/build.sh second prefix |
| Win32 types and `long` | small | 63 lines from fixed-size types, ~100 `long` lines, COM views |
| Inline asm | small | 20 files of one sequence (45 macro uses), nurndr.c's ~120-line transform, cpuid.cpp |
| `operator new`, offsets by subtraction, port layer | small | 10 declarations, 35 lines, ~30 port lines |
| Plugin ABI | small | an x86_64 layout table, per-arch plugins |
| Pools and budgets | small to medium | 8 pools by count; big buffer and heap sizes (measured by running) |
| VARIPTR and allocator arithmetic | medium | 203 lines (856 `intaddr` uses in 78 files), 127 32-bit masks, 28 `n * 4` carves |
| Pointers in `int` fields, params, menu values | medium | ~585 lines (262 + 55 + 268 "other"), about 110 files |
| Raw offsets | medium | ~280 lines in ~35 files, some fields unnamed |
| Layout checks | small | 463 failing; gate on pointer size, new checks for on-disk structs |
| Data loaded in place (section 2) | **large** | ~60 struct types, ~220 pointer fields, 11 file kinds; ~50 types need converting loaders (2,000-3,000 lines, a guess) |
| Save | none | a field stream, byte-compatible (3.6) |

Altogether about 1,600 changed lines outside the loaders (plus what the link and the first runs
uncover), mostly mechanical, and the loaders on top. Most of it can be done and tested on i686
(section 5).

## 5. Staging

Each step keeps the MSVC build exact (`tools/build.py`; the type changes are typedefs of the same
types under `_MSC_VER`, 7.1 has no `<stdint.h>`) and the i686 Linux build passing the smoke route
(`tools/smoke_linux.py`), and lowers `tools/syntax64.py`'s count, which serves as the ratchet.

1. **Ratchet.** `tools/syntax64.py` (and `scan64.py`) as they are; record the counts per step
   (below).
2. **Types on i686.** `bh_intptr_t`/`bh_uintptr_t` (int/unsigned int under `_MSC_VER`,
   `intptr_t`/`uintptr_t` otherwise) for VARIPTR's `intaddr`, `EDUIITEM.uval` and the other
   pointer-holding fields and params; `size_t` in `operator new`; `offsetof` for the
   subtractions; fixed-size Win32 types in port/include/windows.h and the COM views'
   `HRESULT`s (fixing the `DWORD`/`unsigned long` mixes the link reports). Nothing changes on i686;
   these patterns cover about 600 of the 1,038 lines. **Done** (s64a): 624 lines, to 414 (below).
3. **Asm in C** for non-MSVC builds (3.1), tested on the i686 smoke route. **Done** (s64b): every
   `__asm` in src/ is cl's only (3.1); the C checked against the asm by `tools/asmeq.py`. Then the
   Linux build position-independent (s64c, 3.1: `-fno-pic`/`-no-pie` gone, `.text` +8.7%).
4. **Raw offsets to named fields** (3.2), file by file, the layout checks still on. **Done** as far
   as names and types exist (s64b, 4a to 4h: rawoff 145 lines to 79; s64c: to 15, under "equivalent
   code + runs"); 3.2 says what's left and why (file data for step 5, NUMTL's shader description,
   `TerrCharMem`).
5. **Loaders, on i686 first** (section 2): each converting loader (or 32-bit-offset accessor) is
   written so it also runs on i686, where the on-disk and in-memory layouts are known to be the
   same, and is checked there (the smoke route; a dump of the loaded structures compared with the
   in-place load). Boot order: the `.dat` index and the pak item table (both (b), one or two
   fields), the fonts (`sysfont`, `.fnt`), the GUI paks' textures, then the title screen's scene
   and objects with their anims (which files it loads was not checked), then the characters (paks
   of objects and anims), the levels (scenes and their pointer blocks), cutscenes, lights and
   splines. **Begun** (s64c): the `.dat` index and the pak item table (below); s64d: the fonts, the
   native textures and the 'ANI4' animations (below).
6. **The x86_64 build**: toolchain, x86_64 deps, the guards gone, layout checks gated, pools by
   count. Milestone: **boots to the title** (`tools/playgame start --linux` with an x86_64 exe,
   `BH_NO_SAVES=1`): needs step 5's boot-path loaders and the movie (Bink via FFmpeg) and sound.
   A test mode that maps the game's heaps above 4 GB catches truncations the pass missed at the
   first use rather than at random. **Begun** (s64g): the renderer's types, the characters'
   memory measured, the scenes' in-place structs counted, a toolchain and an opt-in configure: the compile
   stops at the layout checks alone (section 5, step 6). **Continued** (s64h, step 7 below): the checks
   gated, the x86_64 libraries built, the exe linked, the scenes' records converted; the exe boots
   and plays the movies, and stops loading the front end's GUI script (step 7d). **Continued** (s64i, step 8 below): the
   pointer casts as a class; the boot runs the front end's level manager and stops at the display scene, which is
   still read in place (step 8b); the shader compiler's arenas sized by measurement (step 8c). **Continued** (s64j,
   step 9 below): no file has a display scene (the stop was a raw offset); the debris arrays, the pools and the
   material's fields read by offset made right for 8-byte pointers; the exe runs the front end (the title's music, the
   attract loop's movies) without a crash, but the title draws black (step 9b). **Continued** (s64k, steps 9d and
   9e): the display scene converted after all, for mods (tested on made-up scenes), and the out-of-bounds reads ASan
   found fixed in the port builds. **Continued** (s64l, step 10 below): the black title's cause found (a fade's raw
   offsets, fixed in step 9c) and the shutdown's heap overrun fixed; the exe boots to the title with its music and
   movies and quits cleanly.
7. **New game to the hub**, then the smoke route on x86_64 against the same references (the
   checkpoints already tolerate the differences between our builds). **Done** (s64l, step 10 below): New Game reaches the hub after three fixes (a raw
   offset scan64 missed, the memory pools' element sizes, the particle chunks' DMA chain), and the smoke route
   passes, 18 of 18. **Continued** (s64n, step 12 below): Piraka Bluff plays, its fights too, also in the
   AddressSanitizer build, after five fixes (the Dyno pool's size, two sizes written for 4-byte pointers, the heap
   blocks' 16-byte alignment that the hub's AI pak needs, a stand-in class's field offset); the other 24 levels load
   and play a short route after a sixth (the AI system's buffer); the saves are byte-identical (item 8); the three
   reference replays are identical to i686's after a seventh (a target's flag read at cl's offset); the solver's room
   for contacts is i686's. **Continued** (s64r, step 17 below): every character was drawn with the wrong lights (the
   light set's index stepped past its pointers 4 bytes each), which the route's checks passed; fixed, and the route
   now checks Jaller's red.
8. **The rest**: a check that x86_64 saves are byte-identical (3.6; **done**, s64n, step 12 below: the same bytes
   as i686's at New Game and at a level's end, and each build loads the other's), the plugin ABI's x86_64
   table (**done**, plug64, step 16 below: the table, the plugin build on x86_64 and its replay test), the editor
   (src/gameapi/edlevel, edtools and editor.cpp held 136 of the lines at step 1, 1 today; **checked**, step 16:
   its load-time half runs in every level and is played on x86_64 already; the interactive editor is reachable
   only from a GUI action no shipped script calls, so it can wait).

**The ratchet** (s64a, step 1). `tools/syntax64.py --check` runs the pass (lp64, with build/deps) and
compares the diagnostics in code, and the lines they are on, with `tools/syntax64-baseline.tsv`; it
fails if either total went up and names the files that rose. The baseline has one row per file and no
totals, so two branches that lower different files usually merge cleanly (git still conflicts
when the rows they change are adjacent: take either side, then `--update` on the merged tree).
`--update` records a lower count; `--force` records a rise that was decided. Layout-check lines
are not counted (they fail on x86_64 by design until step 6 gates them). Every translation unit
has to be checked (build/deps, or `--deps`), or the check refuses. It takes about 16 s at `-j3`
with other builds running. **`tools/workspace.py merge` runs it** after reccmp and regress (Chris,
2026-12-24), with the main tree's build/deps: a merge whose count rose fails there, like a reccmp drop.

**The raw-offset ratchet** (typed4; Chris, 2026-12-27). `tools/scan64.py --check` counts the raw-offset lines the
port builds compile (outside cl-only branches), five of scan64's kinds: `rawoff-port`, `rawaddr-port`,
`rawoff-macro-port`, `rawoff-macro-use-port` and `rawview-port` (section 3.2, step 9c). It compares them with
`tools/scan64-baseline.tsv`, one row per kind and file, and fails if any kind's total went up, naming the files
that rose. `--update` records a lower count and `--force` a rise that was decided, as syntax64's. It reads only
the source (no build, no dev shell, under a second). `tools/workspace.py merge` runs it after syntax64's check.
Since step 11 (s64m, 2026-12-28) a sixth kind, `size32-port`, holds the sizes written for 4-byte pointers the same
way; the lines right on both sizes are its allow list's, each with its reason.

Each step 2 change is a typedef that is the same type under `_MSC_VER` (the MSVC and clang-cl
exes keep their `.text` and `.data` byte for byte; only the debug directory differs) and the same
size on i686 Linux, where every game object compiles to the same code and data (compared
section by section with the objects from before the change). The `bh_` types are in nutypes.h:
`bh_intptr_t`/`bh_uintptr_t` (`int`/`unsigned int` under `_MSC_VER`, `intptr_t`/`uintptr_t`
elsewhere) for integers that hold a pointer, `bh_long32_t`/`bh_ulong32_t` (`long`/`unsigned long`
under `_MSC_VER`, `int`/`unsigned int` elsewhere) for the Win32 and COM results the source declares
as `long`. A variable that was `int` becomes `bh_intptr_t` and one that was `unsigned int`
`bh_uintptr_t`, so signedness never changes; a size computed as the difference of two addresses
gets an explicit `(int)` (or `(unsigned int)`) cast where it is stored, which cl compiles as the
implicit conversion. Where a small int travels in a pointer (a GUI action's `param`, a weapon
callback's `Data`), it is read back as `(int)(bh_intptr_t)param`; where an int is read back from a
field that now holds a pointer (`uval`, a VFX key's `handle`), the read is an explicit `(int)`.
In .c/.cpp files lines are only edited in place (the one exception, the stub
src/stubs/0x648c40.cpp, gained an `#include` above its marker), so `__LINE__` and the reccmp
markers stay.

Counts per step (syntax64: lp64, in code; scan64: its lines):

| step | commit | diagnostics | lines | files | `long` lines (h + c) | `operator new` unsigned |
|---|---|---:|---:|---:|---:|---:|
| 1, the ratchet | main d817f1bf | 1267 | 1038 | 120 | 48 + 58 | 10 |
| 2a, fixed-size Win32 types (port/include) | s64a | 1198 | 974 | 115 | 48 + 58 | 10 |
| 2b, VARIPTR `intaddr` and the allocator's addresses | s64a | 999 | 775 | 99 | 50 + 58 | 10 |
| 2c, the COM views and Win32 prototypes (`bh_long32_t`) | s64a | 984 | 760 | 99 | 6 + 33 | 10 |
| 2d, `size_t` in `operator new`; `offsetof` for editor.cpp's member offsets | s64a | 903 | 714 | 92 | 6 + 33 | 0 |
| 2e, the editor menus' `EDUIITEM.uval` (`bh_uintptr_t`; `(int)` where an int is read back) | s64a | 802 | 613 | 85 | 6 + 33 | 0 |
| 2f, target ids, `RemoveDependancies`' ids, ints in GUI `param`s, the loading screen's buffer, VFX handles; pointer differences as `(int)` | s64a | 589 | 414 | 72 | 6 + 33 | 0 |
| 3, the asm in C for the clang builds (scan64 `asm-port`: 146 lines to 0) | s64b | 589 | 414 | 72 | 6 + 36 | 0 |
| 4a, raw offsets to named fields in 9 files (scan64 rawoff: 145 lines to 128) | s64b | 589 | 414 | 72 | 6 + 36 | 0 |
| 4b, raw offsets to named fields in 4 more files (rawoff: 128 to 114) | s64b | 589 | 414 | 72 | 6 + 36 | 0 |
| 4c, gamesys.cpp and levelmgr.cpp (rawoff: 114 to 103) | s64b | 589 | 414 | 72 | 6 + 36 | 0 |
| 4d, creaturemgr.cpp, cutscn.cpp, download.cpp, frontend.cpp, lev.cpp (rawoff: 103 to 92) | s64b | 589 | 414 | 72 | 6 + 36 | 0 |
| 4e, download.cpp's matrix stores (rawoff: 92 to 90) | s64b | 589 | 414 | 72 | 6 + 36 | 0 |
| 4f, player.cpp's climb trigger (rawoff: 90 to 84) | s64b | 589 | 414 | 72 | 6 + 36 | 0 |
| 4g, creature.cpp's CharInst (rawoff: 84 to 82) | s64b | 589 | 414 | 72 | 6 + 36 | 0 |
| 4h, chains through `char *` in gamesys.cpp and levelmgr.cpp (rawoff: 82 to 79) | s64b | 589 | 414 | 72 | 6 + 36 | 0 |
| 3.1, PIE: the Linux build position-independent (`-fno-pic`, `-no-pie` gone; no source change) | s64c | 589 | 414 | 72 | 6 + 36 | 0 |
| 4i, the rest of the raw offsets that have a name or a type to take (rawoff: 79 to 15; rawoff-index 51 to 41; macros 15 to 5) | s64c | 584 | 409 | 72 | 6 + 36 | 0 |
| 5a, the `.dat` index's names as offsets, the pak items' unused function pointers as 32-bit slots | s64c | 583 | 408 | 72 | 6 + 36 | 0 |
| 4j, `Creature::TerrCharMem` the `TerrainCharacter` itself in the port builds (scan64 rawoff-port: 15 to 14; rawaddr-port: 97 to 87) | s64d | 583 | 408 | 72 | 6 + 36 | 0 |
| 5b, the fonts (sysfont, `.qfn`) by converting loaders; the native textures' size by name; the check's file list | s64d | 582 | 407 | 72 | 6 + 36 | 0 |
| 5c, the 'ANI4' animations' arrays as offsets from the header (`ANI3_PTR`) | s64d | 570 | 401 | 72 | 6 + 36 | 0 |
| 5d, the scenes' pointer blocks the game reads (NKDT, DNO2) and the light sets (`.rtl`) by converting loaders | s64e | 570 | 401 | 72 | 6 + 36 | 0 |
| 5e, the version 2 animations (`.bsa`, the cutscenes' face animations) by a converting loader; `BH_DAT_CHECK_LOAD` | s64e | 569 | 400 | 72 | 6 + 36 | 0 |
| 5f, the cutscenes (versions 0x204, 0x205) by a converting loader | s64e | 569 | 400 | 72 | 6 + 36 | 0 |
| 5g, the objects (`.hgp`, the character paks' models) by a converting loader; the original's fix-up cl's only | s64f | 520 | 367 | 72 | 6 + 36 | 0 |
| 5g, a cutscene played through the converters (tools/portal.py `--after-lit`); the cutscene memory per level (no code change) | s64f | 520 | 367 | 72 | 6 + 36 | 0 |
| 6a, the renderer's ints that hold a pointer (`NUGEOM`, `NUGEOMVBSET`, the PC views, `NUMTL.shader` and the shader chain, the stream records) | s64g | 460 | 312 | 60 | 6 + 36 | 0 |
| 6b, the characters' memory at 64-bit sizes (no code change) | s64g | 460 | 312 | 60 | 6 + 36 | 0 |
| 6c, what the scene loader still reads in place (no code change) | s64g | 460 | 312 | 60 | 6 + 36 | 0 |
| 6d, a first x86_64 build (cmake/clang-linux-x86_64.cmake, `BH_TRY_X86_64`); 14 compile errors fixed | s64g | 446 | 298 | 58 | 6 + 36 | 0 |
| 7a, the layout checks gated on 4-byte pointers (`BH_LAYOUT32`) | s64h | 446 | 298 | 58 | 6 + 36 | 0 |
| 7b, the x86_64 libraries (build/deps64) and the link (no game code changed) | s64h | 446 | 298 | 58 | 6 + 36 | 0 |
| 7c, the scenes' in-place records converted (port/loaders/scene.c) | s64h | 440 | 296 | 58 | 6 + 38 | 0 |
| 7d, the addresses' 32-bit alignment masks (123 lines) and readcfg.cpp's address local | s64h | 438 | 294 | 57 | 6 + 36 | 0 |
| 7d, the boot: `NuMemAllocFn`'s debug bytes, the other masks and casts on its path, the shader arenas | s64h | 419 | 277 | 57 | 6 + 36 | 0 |
| 8a, the pointer casts as a class (`bh_intptr_t`/`bh_uintptr_t`, 55 files); the pointer arrays' carves by `sizeof` (scan64 stride4: 28 to 4) | s64i | 39 | 39 | 21 | 6 + 36 | 0 |
| 8b, the x86_64 boot through the level manager: the field offsets and carves on its path (scan64 rawaddr-port: 87 to 78) | s64i | 39 | 39 | 21 | 6 + 36 | 0 |
| 8c, the shader compiler's arenas sized by measurement | s64i | 39 | 39 | 21 | 6 + 36 | 0 |
| 8d, typed member access in place of the offset maps; `Creature`'s `APIOBJECT` and `AIPACKET` (scan64 rawaddr-port: 78 to 10) | typed1 | 39 | 39 | 21 | 6 + 36 | 0 |
| 8e, `Creature`'s `TargetInfo`, `AILOCATOR`s and `RTLDATA`, `HITTARGET`'s `TargetInfo` and `AICREATURE`'s `AIPATHINFO` as the types | typed2 | 39 | 39 | 20 | 6 + 36 | 0 |
| 9a, the display scene counted (none in the data): in place where pointers are 4 bytes, a stop where they are 8 | s64j | 39 | 39 | 21 | 6 + 36 | 0 |
| 9b, the x86_64 boot: the debris arrays by their elements' size; the pools by element count (`BH_POOL`); the material's fields by `NUMTL_AT` (scan64 rawaddr-port: 78 to 74) | s64j | 39 | 39 | 21 | 6 + 36 | 0 |
| 9c, member access for what scan64 missed: the front end's unlock tables, src/game's `char *` arithmetic, the material (`NUMTL_AT` gone); scan64's new patterns (rawoff-port, new patterns: 82 to 29) | typed3 | 39 | 39 | 20 | 6 + 36 | 0 |
| 9d, the display scene converted (`bh_disp_convert`; tools/dispscene.py) | s64k | 39 | 39 | 21 | 6 + 36 | 0 |
| 9e, the out-of-bounds reads ASan found, fixed in the port builds (linux.md 1.29) | s64k | 39 | 39 | 21 | 6 + 36 | 0 |
| 9f, the raw-offset ratchet (`tools/scan64.py --check`); the AI system's types in the game files; the shader compiler's and the shader key's description reads, the game pad's word, the cutscene menus by member (rawoff-port 29 to 14, rawview-port 14 to 1, rawoff-macro-port 7 to 0) | typed4 | 39 | 39 | 20 | 6 + 36 | 0 |
| 9g, the ASan build's drift (a double square root's libm call) and the debris lock checked | drift1 | 39 | 39 | 20 | 6 + 36 | 0 |
| 9h, the hit normal of a cast that finds nothing and the render queue's lock, in the port builds; the i686 ASan recipe's options measured | drift2 | 39 | 39 | 20 | 6 + 36 | 0 |
| 10a, the last raw offsets by member or as file data's structs; scan64's bases with subscripts (rawoff-port 14, 24 with them, to 0; rawaddr-port 8, 11 with them, to 0) | s64l | 39 | 39 | 20 | 6 + 36 | 0 |
| 10b, the time bars' text pointers by `sizeof(char *)` (the shutdown's heap error) | s64l | 39 | 39 | 20 | 6 + 36 | 0 |
| 10c, the memory pools' elements by `sizeof`; the particle chunks' DMA chain with whole addresses (New Game to the hub) | s64l | 39 | 39 | 20 | 6 + 36 | 0 |
| 11a, scan64's `size32` kind (sizes written for 4-byte pointers) in the ratchet (size32-port 21) | s64m | 39 | 39 | 20 | 6 + 36 | 0 |
| 11b, the 21 sizes by `sizeof` or the member's offset (size32-port 21 to 0) | s64m | 39 | 39 | 20 | 6 + 36 | 0 |
| 11c, the x86_64 title check (tools/title_linux.py; verify_merge's `title64`) | s64m | 39 | 39 | 20 | 6 + 36 | 0 |
| 11d, the scenes' and objects' load-time locks checked in the port builds | s64m | 39 | 39 | 20 | 6 + 36 | 0 |
| 12a, a level on x86_64: the Dyno pool's size, a puzzle reference's children and the background request's copy by `sizeof`, the heap blocks on 16 bytes, the construction prompt's window, the AI system's buffer, a held target's flag by member | s64n | 39 | 39 | 20 | 6 + 36 | 0 |
| 12b, the saves against i686's; the reference replays on x86_64 and the debug line's target flags by member | s64n | 39 | 39 | 20 | 6 + 36 | 0 |
| 12c, the Dyno solver's room as i686's on x86_64 (the pool counts i686's carves by each record's i686 size) | s64n | 39 | 39 | 20 | 6 + 36 | 0 |
| 13a, a reference segment's cutscene table carved and cleared whole in the port builds (linux.md 1.32) | s64o | 39 | 39 | 20 | 6 + 36 | 0 |
| 13b, a vertex or index buffer that failed to create skipped by the loaders and its geometry not drawn (linux.md 1.32) | s64o | 39 | 39 | 20 | 6 + 36 | 0 |
| 13c, the sweep of the forms scan64 can't see: the magnetised velocity and the Lego bullets' objects by member, a preload folder's record by its size, the frustum stack sized for its frustums | s64o | 39 | 39 | 20 | 6 + 36 | 0 |
| 13d, scan64's patterns for a call's member chain, a back offset, a stand-in class's pad and the CFG pool (rawoff-macro-port 0 to 1, rawoff-macro-use-port 0 to 4, rawview-port 1 to 2: s64n's lines, fixed on its branch) | s64o | 39 | 39 | 20 | 6 + 36 | 0 |
| 14a, the Dyno pool on 16 bytes in the clang builds, as the exe's (linux.md 1.33) | s64p | 39 | 39 | 20 | 6 + 36 | 0 |
| 14b, `--level Hub` recorded as the original's crash (running.md; no code change) | s64p | 39 | 39 | 20 | 6 + 36 | 0 |
| 14c, a VFX cutscene measured in play (no code change) | s64p | 39 | 39 | 20 | 6 + 36 | 0 |
| 14d, support.cpp's `GUIWindow` by guimaker.h's class (rawview-port 2 to 1) | s64p | 39 | 39 | 20 | 6 + 36 | 0 |
| 15a, playgame refuses `--level Hub` (running.md; no game code) | s64q | 39 | 39 | 20 | 6 + 36 | 0 |
| 15b, the VFX data mod's crash found to be the data's (an older-layout scene; no code change); `tools/datfile.py patch` | s64q | 39 | 39 | 20 | 6 + 36 | 0 |
| 15c, nulight.h's light slot by the PS2 prototype's types (rawview-port 1 to 0) | s64q | 39 | 39 | 20 | 6 + 36 | 0 |
| 16a, the plugin ABI's x86_64 layout table; sdk/check.sh for x86_64-unknown-linux-gnu | plug64 | 39 | 39 | 20 | 6 + 36 | 0 |
| 16b, the plugin host on x86_64 (a GUI parameter's number test on the whole pointer, a library for the other architecture refused by name); the x86_64 plugin build's replay test (the plugin build's pass: 39 lines, as the baseline) | plug64 | 39 | 39 | 20 | 6 + 36 | 0 |
| 16c, the editor's reach in the shipped game (no code change) | plug64 | 39 | 39 | 20 | 6 + 36 | 0 |

Step 3 changes no count: the pass doesn't see inline asm (1.1), so its measure is scan64's `asm-port`
(asm the clang builds compile), 146 lines in 22 files before and 0 after. (The `long` lines in .c
files are 36 by then: three more in the plugin host, src/plugin/manifest.c, merged after step 2.)

What step 2 leaves (414 lines in 72 files): by syntax64's heuristic, 288 of the 589 diagnostics are
fix-ups of stored offsets, and 154 of the lines are in three loaders (nugscn.c 75, nuhgobj.c 42,
gcutscn.c 37): step 5's work, where a type change alone would hide a file layout. The rest is
small: int fields that hold a pointer in a struct whose layout is a step 4 matter (creature.h's
`ai_pathinfo`, the render items' `vb`/`ib`, `NAMEID.Id` in support.cpp's power table, a jiggy's
`Id`), callbacks whose shared type has int parameters (`GUI_ControlCodeHandler`), download.cpp's
`CD_MEMSTART`/`CD_MEMEND` raw-offset stores (named since s64c), `strlen` results, and port/bhdx9/wine (Wine's code).

**Step 5, the first loaders** (s64c, 2026-12-24). The port builds (`__clang__`: clang-cl and Linux) read
both as the files hold them, so the structs are the same on every target; the MSVC build keeps the
original's code (its objects the same).

- The `.dat` index (nufile.h, nufile.c): `NUDFNODE.txt` stays the file's offset into the leaf names
  (an `int`) instead of becoming a pointer once the index is read, so a node is the file's 8 bytes on
  every target and the tree is used where it was read. `NUDFNODE_TXT(ndh, ix)` gives a node's name
  (the leaf names' address plus the offset; NULL for the root, as the original's fix-up leaves it); its
  one reader, `NuDatFileFindTree`, uses it, and `NuDatOpenEx`'s fix-up loop is `NUDFNODE_FIX`, nothing
  in the port builds. Under cl both macros are the original's expressions.
- The pak item table (nufilepak.h): `NUFILEPAKITEM`'s `PreMove` and `PostMove`, function pointers
  nothing reads, are `unsigned int` slots, so the item stays the file's 0x1c bytes (a size check, port
  builds only). The Linux objects are the same as before (nothing used them).
- The check: with `BH_DAT_CHECK=FILE`, each index the port builds open is checked against the in-place
  load and dumped to FILE (`NuDatCheckIndex`, nufile.c): the original's fix-up applied to a copy of the
  tree must give every node the same name pointer as `NUDFNODE_TXT`, and every file's path, rebuilt
  from the tree, must find its own index through `NuDatFileFindTree`. On i686 (the Linux build, during its smoke route,
  which passes 18 of 18): bionicle.dat's index (5,618 files, 5,970 nodes) checks `OK`, all 5,970 names
  the same pointers as in place and all 5,618 files found by path, and the dump's 11,588 node and file
  lines are the same as an independent read of the file's index (a script in the unit's scratch
  folder, not kept). The pad1 replay plays `IDENTICAL` on this build; hub1 and whub2 weren't run on it (the machine
  restarted during hub1, and afterwards had too little disk free to go on).

**Step 5 continued: the fonts and the native textures** (s64d, 2026-12-24), in section 5's order, each
written so it runs on i686 too and checked there.

- What the PC game loads (bionicle.dat read, not assumed): the built-in `sysfont` (a pointer block in the
  exe's data, from the original at build time) and the GUI's fonts as `.qfn` files (`gui\fonts\*.qfn`,
  their textures `.dds` beside them; NuQFntLoadPtr). NuQFntRead's `<name>_pc.fnt` exists for no font in
  the dat, and GUIFont's `fnt` is always NULL, so NuQFntCreate (an old-style `NUFNT`) never runs; both
  paths are converted anyway where they share code (a `.fnt` is a pointer block like sysfont).
- The fonts (nuqfnt.h, nuqfnt.c): `VUFNT_FILE` is a VUFNT as the files hold it, its nine pointers 32-bit
  slots (0x4c bytes on every target; a check that a VUFNT is that size on i686, where cl's code uses the
  bytes in place). In the port builds NuQFntReadBuffer reads the block with `NuQFntFromBlock` instead of
  fixing it up (`NuPtrBlockFix`): the block's first two slots give the VUFNT_FILE and the texture, each of
  the VUFNT's pointers is the slot's address plus the offset it holds (NULL for 0), and the VUFNT is a new
  one from the buffer, before NuQFntReadPS's `psdata`; the block isn't written, so sysfont could be read
  again. NuQFntLoadPtr reads a `.qfn` with `NuQFntFromQfn`: `chars` and `index_table` are the file's
  address plus their offsets (the original's `RemapAddr`), the other pointers keep the file's values as in
  place (stale exporter addresses, which the loader replaces, but `fnt` and `header`, which nothing
  reads), and the VUFNT is allocated after the file, with the buffer left 16-aligned after it for
  `psdata` as the original leaves it after the file. So the in-memory VUFNT is the converting loader's on
  i686 as well, and the buffer's later allocations sit 0x50 bytes further on per font.
- The native textures (nutex.h, nutex.c): NuTexCreateNative takes a DDS file as a `NUTEX` and reads the
  data's size through its `pal` (0x14 on i686), which lies over the DDS header's linear size;
  `NUTEX_NATIVE` declares the 0x80-byte header (with a check that `pal` is `linearsize` on i686), and the
  port builds read the field by name (`NUTEX_NATIVE_SIZE`; cl's text under cl): (b), one field.
- The check, `BH_DAT_CHECK=FILE` as for the `.dat` index: each font is compared with the original's
  in-place load of a copy of its file (`NuPtrBlockFix` on a copy of the block, `RemapAddr` on a copy of the
  `.qfn`): its eleven numbers equal, and each pointer NULL in both, at the same offset of its own copy, or
  the same value (a `.qfn`'s stale ones); a block's pointer table may list only the slots the loader
  converts (the two at the start and the VUFNT's nine). Each font's numbers, glyphs (`C`) and index
  (`I`) are appended to FILE and end `OK` or `FAIL`; each native texture appends its header and, on i686,
  the size as the original reads it against `NUTEX_NATIVE`'s (`T`).
- Which files a part of the game reads, for the loaders still to come: with `BH_DAT_CHECK` the port builds
  also append a line for every file the game opens (`O`, its mode) or loads whole (`L`, the bytes read, 0
  when it failed), with the time in seconds (NuFileOpen, NuFileLoadBuffer).
- Checked on i686 (s64d): the three reference replays with `BH_DAT_CHECK` set, each `IDENTICAL`, load
  sysfont, `franklin.qfn` and `bioglyph.qfn` (the GUI's other fonts weren't loaded): all `OK`, and their
  numbers, glyphs and index the same as an independent parse of the files in bionicle.dat (a script,
  not the game's code); one native texture (sysfont's, 128x128, the only one these runs create) `OK`.
  The files the replays read (the trace, the same in the three but for two `.an3` in whub2): the dat,
  116 `.dds` and 24 `.guic` opened, 32 paks loaded whole, the scenes (`frontend_hub.nup`, `MapRoom.nup`,
  `misc/things.nup`, two material `.nup`s, `water1.nup`), the hub's and water1's `.job`, `.rtl` and
  `cutscene_cu2.pak`, `misc/GOLDtemp.CU2` and particles (`.ptl`, `.par`); no `_pc.fnt` and no PC `.fpk`
  is in the dat (both loads return 0 bytes; the dat has only the PS2 `.fpk`s).

**Step 5 continued: the 'ANI4' animations** (s64d, 2026-12-24), the anims of section 5's next group (the title's
scene and objects with their anims), the one piece of it that is (b).

- What the data holds (bionicle.dat read): all 1,147 `.an3` files are 'ANI4', and 'ANI4' headers sit inside
  the paks (12,402 occurrences of the marker), the cutscenes (`.cu2`, 11,937) and the scenes (`.nup`, 11);
  no 'ANI3' and no 'ANI5' marker anywhere, so `NuAnimData2Fixup`'s pointer-block branch ('ANI5') and the 'ANI3'
  relocation never run on the shipped data. The `.bsa` files (160) are version 2 (`NUANIMDATA2`, relocated by
  `address_offset`), the cutscenes versions 0x204 and 0x205: other steps.
- `ANI3_ANIMHEADER` (nuanimv3.h): in the port builds its seven array fields are `int`s as the file holds
  them, offsets from the header (0 for none), so the header is the file's 0x3c bytes on every target (a
  size check); `ANI3_PTR(hdr, field, type)` reads one as its pointer (the header's address plus the
  offset, NULL for 0; under cl the field itself). Its readers: the three players in nuanimv3.c (16
  lines), nuanimbuffer.c's `NuAnimCurve2SetApplyToMatrix_3` and three cutscene functions in gcutscn.c
  (`curvesetflags`), each line edited in place.
- `ANI_FixUpAddrs` (port builds): a header fixed against its own address (an `.an3`, a pak's anim, a
  scene's) is left as the file has it; one fixed against a cutscene's base (`Offset` its
  `anim_address_offset`, with `RelocateFlag`) has each nonzero field made relative to the header (plus
  `Offset` minus the header's address), so `ANI3_PTR` gives the original's pointer either way. (A
  header fixed against its own address a second time stays as it is, where the original would add the
  address again.)
- The check, `BH_DAT_CHECK`: each header fixed up appends its numbers and its fields (`A file ...`, or
  `A rebased ...` for a cutscene's), and on i686 each array's pointer as `ANI3_PTR` gives it against the
  original's in-place fix-up (the file's value plus `Offset`), ending `OK` or `FAIL`.
- Checked on i686 (s64d): in the three reference replays (`IDENTICAL`) 1,059 to 1,061 headers are fixed
  up, all `OK` and all against their own address, each one of the headers an independent parse of
  bionicle.dat finds; no cutscene header was rebased in these runs, so that branch is checked by
  reading only (s64e: it is unreachable from src/, step 5e).
- The three steps together: the Linux build passes the smoke route with `BH_DAT_CHECK` set (18 of 18
  checkpoints; its fonts, texture and 539 anims `OK`), the clang-cl exe the Wine smoke (`tools/smoke.py
  --exe`, 18 of 18), and the reference replays stay `IDENTICAL` after the fonts and after the anims
  (s64d; `TerrCharMem` leaves every Linux object byte-identical).

**Step 5 continued: the front end's scenes and light sets** (s64e, 2026-12-26), section 5's next group (the
front end: frontend_hub.nup, MapRoom.nup and misc/things.nup, with their light sets; the editor's `.job`
streams are read field by field and portable already, 2.2). The new loaders that need the game's C++ headers
live in port/loaders/ (an object library of the two port builds, `bh_loaders`; bh_loaders.h declares them).

- What the data holds (bionicle.dat read): the scenes' pointer blocks are DNO2 in 76 `.nup` files (68 at
  version 9, 8 at version 8), NKDT in 40 (38 at version 3, 2 at version 2) and DYNO in 36; no scene holds a
  TREE, BOXT, OCLU or ABSP block. For every version 9 DNO2 and every NKDT the block's table lists exactly the
  struct's pointer fields and its arrays' entries'. The front end's three scenes hold a DNO2 each,
  frontend_hub.nup also an NKDT. The light sets: 33 `.rtl` files at version 5 (20356 bytes), 6 at version 4,
  2 at version 3.
- Who reads the blocks: NKDT is the terrain's kd-tree (`DynoScene::LoadTerrainFromGscene`: the `KdTerrain`
  constructor copies its fields), DNO2 the physics set (`LoadFromDynoBlock2`, `LoadPlatforms`, `CreateShape`
  and the `Platform` and `ConvexMesh` constructors, which keep pointers into its arrays). Nothing reads the
  other five.
- The scenes' blocks (port/loaders/sceneblocks.cpp, called from `NuGScnLoadFix`'s `GSCN_BLOCK_*` seams in
  nugscn.c; (a)): NKDT gives a `KdTerrainDescriptor` of the port builds' own, its four arrays (vertices,
  quads, nodes, buckets) where the file has them; DNO2 a `DynoSetData` with new arrays of bodies (a name
  each), platforms (vertices, indices) and convex meshes (vertices, polygons, indices), the constraints,
  geoms and transforms where the file has them. Both come from the scene's buffer
  (`NuGScnBufferAllocAligned`), so the scene's later allocations sit higher by their size. Each pointer is
  the one the original's `NuPtrBlockRead` gives: a slot the table lists is its own address plus the offset
  it holds (a 0 too, as in place: the original has no NULL check), one it doesn't list keeps its value. The
  five blocks nothing reads are kept as the file has them, unfixed (a `P` line under the check).
- A version 8 DNO2 (the 8 in levels\testarea\cutscene_assets, which no route loads) has an older header:
  its table also lists four slots past the version 9 fields, its counts are all 0, `LoadPlatforms` reads
  only `NumPlatforms` there and `LoadFromDynoBlock2` needs version 9; those four stay unconverted and the
  check says so (`an older layout: the others unread`) without failing.
- The light sets (rtl.c's `RtlLoadFile`, (a)): `RTL.owner_array`, a stale editor pointer `rtlLoadSet`
  overwrites, is the one pointer in a light (at 0x7c of the file's 0x8c). The port builds load the file
  after the set (16-aligned), upgrade versions 2 and 3 on the file's bytes as the original does in the set
  (version 2's fog defaults, the fogs moved after light 127, lights 64 to 127 cleared), then copy it in
  light by light (the 0x7c bytes before `owner_array`) and the fogs after. The editor copies `RTL` by value
  (clipboard, undo), so a self-relative field was not an option. The file goes after the set in the caller's
  buffer when that has room for a whole one (20356 bytes; the original needs only the set), else into a
  heap block freed after the copy, with a line on stderr; on i686 the set is the original's byte for byte.
- The check, `BH_DAT_CHECK`: `K` and `D` lines give each block's numbers and pointers (offsets from the
  block, `raw` for a slot the table doesn't list) and its arrays' entries; on i686 each is compared with the
  original's `NuPtrBlockRead` of a copy of the block, and the slots converted must be the table's. `R` lines
  give each set's lights and fogs in use, compared with the original's load of a copy of the file.
- Checked on i686 (s64e): the three reference replays stay `IDENTICAL` with the check on, 0 `FAIL`; they
  load 6 DNO2 blocks (frontend_hub, MapRoom, things, the two toy material scenes, and water1 in hub1 and
  pad1) and 2 NKDT blocks (frontend_hub, water1), all `OK` and each the same as an independent parse of the
  scene in bionicle.dat, and 2 light sets (frontend_hub.rtl, 65 lights; water1.rtl, 35), `OK` and the same
  as an independent parse of the file.

**Step 5 continued: the version 2 animations** (s64e, 2026-12-26), the `.bsa` files and the cutscenes'.

- What the data holds: all 160 `.bsa` files are version 2 (an `NUANIMDATAHDR`, its `animdata` at file
  offset 0x10), loaded by charbase.cpp (a character's `anims[n].bsa`) and cutscn.cpp (a cutscene
  character's face animation, `name.bsa` beside the cutscene). Version 2 data also sits in the cutscenes:
  97 of their characters' face animations (the cutscenes' other 22,631 animations are 'ANI4'), fixed up by
  `NuAnimData2FixPtrs`.
- The converter (nuanim.c's `NuAnimData2Convert`, (a): the curve array mixes floats and pointers and can't
  widen in place): a `NUANIMDATA2` of the port builds' own, its curve array (a float or a pointer each) and
  each flagged curve's `NUANIMCURVEDATA`, with the pointers the original's relocation gives (NULL kept);
  the flags and each curve's mask, key index and key arrays stay where the file has them, and the file is
  not written. `NuAnimData2Fixup` converts the header's `animdata` (`NuAnimData2FixFile`; the header's
  first 12 bytes keep their offsets on every target, the 4 before the data unused), and
  `NuAnimData2FixPtrs`' version 2 branch converts (its 'ANI4' branch is s64d's). The memory comes from the
  loader's buffer after the file: `NuAnimData2LoadBuffEx`'s, or the cutscene's (gcutscn.c's
  `GCutSceneFixPtrsIn` around `NuGCutSceneFixPtrs` in `NuGCutSceneLoad` and `NuGCutSceneLoadAddr`, which
  then move the buffer past it); elsewhere (a streamed cutscene, none shipped; versions before 10, none
  shipped) from the heap, with a message on stderr if a buffer is full.
- The check, `BH_DAT_CHECK`: a `B` line for each animation's numbers, flags and curves flagged, one per
  curve (`mask`, `ixs`, `keys` as offsets in the file, or the constant), and its size; on i686 each is
  compared with the original's relocation of a copy of the file.
- `BH_DAT_CHECK_LOAD=KINDS` (port/loaders/checkload.c; docs/running.md): with `BH_DAT_CHECK` set too, the
  port builds load every file of the kinds named (`bsa`, `rtl`, `cu2`; later `hgp`, 5g, and `nup`, 7c) from bionicle.dat, once the dat is
  set (`NuDatSet`), each through the game's loader into a buffer of their own with the check on, then
  exit; a test mode for the kinds that hardly any route reaches (the reference replays load no `.bsa`, and
  of the 2,351 cutscenes only the front end's, water1's and misc\goldtemp.cu2).
- `ANI_FixUpAddrs`' rebased branch (s64d's `A rebased`): every caller of `NuGCutSceneFixPtrs` in src/
  passes `RelocateFlag` 0, so a cutscene's 'ANI4' headers are fixed against their own address
  (`NuAnimData2FixPtrs` moves the pointer, then fixes the header against itself); the rebased branch
  would take `RelocateFlag` 1, which nothing in src/ passes (the stream-chunk loader, not in src/, may;
  no shipped cutscene streams).
- Checked on i686 (s64e): `BH_DAT_CHECK_LOAD=bsa,rtl,cu2` loads all 160 `.bsa` files, each `OK` and the
  same as an independent parse; all 41 light sets (`R`), each `OK` and the same as an independent parse of
  the file (versions 3, 4 and 5); and all 2,351 cutscenes (1,342 `.cu2` files and 1,009 items of the 32
  cutscene_cu2.pak files) through `NuGCutSceneLoad` and `NuGCutSceneLoadAddr`: their 97 version 2
  animations `OK` and the same as the parse, from the cutscene's buffer (none from the heap), and their
  22,631 'ANI4' headers `OK`, all `A file`, the same multiset as the parse's. The reference replays stay
  `IDENTICAL` (with step 5f's build).

**Step 5 continued: the cutscenes** (s64e, 2026-12-26), versions 0x204 and 0x205 (version 10 on: the first
branch of `NuGCutSceneLoad` and all of `NuGCutSceneLoadAddr`).

- What the data holds (bionicle.dat read): 2,351 cutscenes, 1,342 `.cu2` files and 1,009 items of the 32
  cutscene_cu2.pak files (cutscn.cpp loads a level's from its pak with `NuGCutSceneLoadAddr`); 732 at
  version 0x204 and 1,619 at 0x205; 4 preloaded, none streamed (`is_streaming`), so the stream buffers,
  `copyAnims` and the chunk loader (not in src/) are never used by the shipped data. Their animations:
  22,631 'ANI4' headers and 97 version 2 (step 5e). In a version 0x204 file the camera system ends before
  `camanim2` (read from version 5 on), so the bytes there are the next struct's.
- The converter (port/loaders/cutscene.c, `bh_cutscene_convert`, (a); `bh_cutscene_load` adds
  `NuGCutSceneRemapFocusIdToLocaterNum` and the check, and is the port builds' `NuGCutSceneLoadAddr` and
  `NuGCutSceneLoad` for a cutscene that doesn't stream): reading the file's fields at cl's
  i686 offsets, it fills the structs that hold pointers (`NUGCUTSCENE`, the camera, locator, rigid,
  character and trigger systems, their locators, locator types, rigids, characters and triggers, and
  every `NUSTATEANIM`) from the buffer after the file, with the pointers `NuGCutSceneFixPtrs` gives: the
  systems by `address_offset`, names as 1-based indices into the name table, the animations through
  `NuAnimData2FixPtrsDelta` (nuanim.c: `NuAnimData2FixPtrs` for a pointer already moved, with a delta
  that need not fit an `int`), the triggers' state animations by `address_offset` and the others by
  `anim_address_offset`, a preloaded cutscene's animations left as the file has them. The arrays without
  pointers (cameras, the characters' extras, the box, the names, the state animations' frames and states,
  the animations' data) stay in the file, which is not written; fields the fix-up leaves alone (the
  specials, characters, rigids' and characters' locators, stream buffers) keep the file's value.
- The converted structs take room in the caller's buffer (the level's cutscene memory) that the
  original doesn't need: a median 644 bytes a cutscene, at most 8,024; 2.56 MB over all 2,351, at most
  about 88 KB for one level's. A cutscene that streams (`is_streaming`, none shipped) keeps the in-place
  load, whose stream buffers, `copyAnims` and chunk loader (not in src/) use the file's layout; so does
  the check's copy (`bh_cutscene_inplace`). Step 5e's `GCutSceneFixPtrsIn` now serves only these two.
- The check, `BH_DAT_CHECK`: each cutscene loaded is compared on i686 with the original's in-place load of
  a copy of the file (`NuGCutSceneLoadAddr` with `bh_cutscene_inplace` set, its own check lines off): every
  pointer at the same place in the file or the same value, every other field byte for byte, the version
  2 animations by their numbers and flags, the look-at table entry by entry. A `U` line gives each
  cutscene's numbers (version, frames, cameras, locators, locator types, rigids, characters, triggers,
  where the names, the box and the extras lie, look-ats) and the bytes converted, ending `OK` or `FAIL`.
- Checked on i686 (s64e): all 2,351 cutscenes `OK`, each `U` line the same as an independent parse of the
  file; their 22,631 'ANI4' headers `OK` (the same multiset as the parse's) and 97 version 2 animations
  `OK` and the same as the parse (`BH_DAT_CHECK_LOAD=cu2`). Two bugs put into the converter for a test (a
  rigid's `first_locator`, a trigger's name) gave 1,680 `FAIL`. The reference replays stay `IDENTICAL`
  with the check on, 0 `FAIL`: pad1 and hub1 load 97 cutscenes through the converter (the front end's
  and water1's cutscene_cu2.pak, misc\goldtemp.cu2; 81,820 bytes converted), each `OK` and the same as the
  parse, and convert 2 version 2 animations (one in water1's level_outro.cu2, one in a pak), `OK`.
- The three steps together (s64e): the Linux build passes the smoke route with the check on (18 of 18
  checkpoints, 0 `FAIL`; its 54 cutscenes `OK`), the clang-cl exe the Wine smoke (`tools/smoke.py --exe`,
  18 of 18), and `tools/gate.py --same-exe --syntax64` passes after each step (exact 6,282, the MSVC exe's
  code and data unchanged).

**Step 5 continued: the objects** (s64f, 2026-12-27), the `.hgp` models (NuGHGRead turns any extension into
`.hgp`): the characters', the toys' and the cutscenes'. With them every loader the boot and the hub reach has its
pointer structures converted but the scenes themselves (NuGScnLoad: the display scene, its geometry and materials).

- What the data holds (bionicle.dat read): 190 objects, 34 `.hgp` files (cutscene characters and props) and 156
  items of 156 character, toy and face paks (one each; charbase.cpp's `NuGHGFixup` on the pak's item), all at
  version "NU20", so none has the display scene a later version adds (`FixDisplayScene`), and none has collision
  data, face-on geometry or shadow meshes. Over all of them: 733 materials, 3,920 joints, 497 points of interest,
  329 layers, 1,016 gobjs (0x70 bytes in the file: the renderer's `NUGOBJ`, the PC view `NUGOBJPC` names three of
  its fields) with 2,155 geometries, one primitive each, 81 blend shapes (386 targets), 40 texture animations
  (190 texture ids), 1,016 shadow casters (ellipsoids and cylinders), 1,696 textures (132 cube maps), 2,142
  vertex buffers and 189 index buffers.
- The converter (port/loaders/ghg.c, `bh_ghg_fixup`, (a)): the port builds' `NuGHGFixup` (nuhgobj.c's seam; the
  original's body is cl's only, so its 64-bit lines leave the count) and what `NuGHGLoad` and charbase.cpp call,
  with the file's or the pak's name for the check. Reading the file's fields at cl's i686 offsets it fills, from
  the caller's buffer after the object, every struct that holds a pointer: the materials (`NUMTL`, the pointers
  the fix-up leaves kept as the file has them), joints, points of interest, layers and their per-joint gobj
  arrays, gobjs, geometries (`NUGEOMPC`, room for more than 20 vertex buffers if a file had them), primitives,
  blend shapes with their target offsets made addresses, face-on geometry (the renderer's `NUFACEONGEOM`),
  collision headers, texture animations with their texture ids (bit 15 set, as the original sets it in the
  file), shadow casters and meshes, and the Direct3D texture and vertex buffer arrays, which the original lays
  over the file's tables. What has no pointers stays in the file (matrices, joint and point indices, the strings,
  the vertex, index and texture data, the shadows' shapes, the blend targets), and the file is not written. Then
  it does what the original does with the object, in its order: the materials added (`NuMtlAdd`) and updated, their
  passes linked by index, the texture animations' environments (from the buffer, as before) and list, the textures
  and buffers made from the file's blocks (`NuGHGCreateTextures` and `NuGHGCreateBuffers` read without writing
  the tables: the first texture is never a cube map, because the original stores the first slot's NULL over its
  id before it reads it), the geometry bound (`NuGHGBindLayers`). A display scene (a later version; none
  shipped) is fixed up in place by the scene loader's code, with a line on stderr. A buffer too full for the
  structs gives the rest from the heap, with a line on stderr.
- Materials in an older record: 22 of the objects (the Piraka's and level 2's faces, three villagers, the silver
  Rahkshi, five test-area props; 149 materials) hold their materials as 0xc0-byte records, one after the other
  and then the strings, so the original's 0x214-byte `NUMTL` read there runs on into the next record, the strings
  and the first joints. The converter's materials keep the file's bytes there; the original's see what its own
  fix-up and the other materials' writes put there in place (a joint's name as an address, a neighbour's list
  links), and its writes past the record (the last material's `shader`, `NuMtlUpdate`'s results for it: its
  `unknown_b4` is the strings' first bytes) land in the strings and joints. The port no longer has those
  overwrites; what the record itself holds is the same.
- The memory: the converted structs take room the original doesn't need, a median 3,376 bytes an object, at most
  44,680, 1.55 MB over all 190.
- The check, `BH_DAT_CHECK`: each object is compared on i686 with the original's relocation of a copy of the file
  (NuGHGFixup's statements that change the file, its own `NuGHGFixupGobj` for the gobj chains; nothing it does
  with the object): every pointer at the same place in the file or the same value, every other field byte for
  byte, a material in an older record over its record (the rest against the file). A `G` line gives each
  object's numbers (joints, layers, materials, linked passes, older records, points of interest and their
  indices, texture animations and ids, shadow casters and meshes, gobjs, geometries, primitives, vertex buffer
  slots, blend shapes and targets, face-on geometry, textures and cube maps, vertex and index buffers, the
  strings' size), the bytes converted and what is left in the buffer, ending `OK` or `FAIL` (with the first
  difference's line in ghg.c). `BH_DAT_CHECK_LOAD=hgp` converts and checks every object in bionicle.dat (the
  `.hgp` files placed as `NuGHGLoad` places them, the paks' items as charbase.cpp does), without what the game
  does with them (the materials, textures and buffers need the renderer, which isn't up when the dat is set).
- Checked on i686 (s64f): `BH_DAT_CHECK_LOAD=hgp`: all 190 objects `OK`, each `G` line the same as an independent
  parse of the file; two bugs put into the converter for a test (a joint's name left as the file's offset, a
  primitive's flag not set) gave 190 `FAIL`. With `bsa,rtl,cu2,hgp` together 0 `FAIL` (190 `G`, 2,351 `U`, 22,631
  `A` lines). `tools/gate.py --same-exe --syntax64`: exact 6,293 as before, the MSVC exe's code and data the
  same, syntax64 569 to 520 diagnostics on 400 to 367 lines (nuhgobj.c's fix-up is cl's only). The reference
  replays stay `IDENTICAL` with the check on, 0 `FAIL`: each converts 26 objects (the Toa's, their faces' and
  weapons', the Piraka's, the creatures' of the hub and Piraka Bluff), all `OK`, with the 97 cutscenes of the
  hub and the level; tools/smoke_linux.py passes.
- A cutscene played through the converters (s64f): Piraka Bluff's opening cutscene (water1's
  `cutscenes/level_intro.CU2`: version 0x204, 395 frames, 2 cameras, 2 characters) plays at the level's entry.
  `BH_DAT_CHECK=FILE tools/portal.py --linux --entries 1 --after-lit 44` (docs/running.md, "Portal check") boots
  the Linux build, walks to the portal, shoots it and takes a shot every 2 s after the level shows: the level
  was lit 5 s after the shot, the first five shots (10 s) are the cutscene, letterboxed (its two characters,
  the cameras' cuts), the sixth the fade to black with the level's caption, and from the seventh the level runs
  with its "Piraka Bluff" caption, the Toa at the start. With
  it the game converted and checked the hub's 53 cutscenes and the level's 43 (`U`, all `OK`, `level_intro`
  among them), 26 objects (`G`, all `OK`), 16 version 2 and 1,061 'ANI4' animations: 0 `FAIL`. The reference
  replays play the same cutscene (whub2 notes it; hub1 and pad1 enter the same level) and stay `IDENTICAL`, so
  no new recording was made.
- The cutscene memory per level (s64f). A level's cutscenes have no buffer of their own: `CutSceneManager`
  (cutscn.cpp:1185) gives them the big buffer, the level's bump allocator (`PC_BIGBUFFSIZE`, 0x4100000 bytes in
  both builds, main.cpp:993), from where the level's loads have got to; the level's cutscene_cu2.pak is loaded
  whole there and each cutscene loaded from it (`LoadFunc`, cutscn.cpp:2245), the converter's structs after the
  pak, so ours take the pak and the converted structs where the original takes the pak. (The weapons' effect
  cutscenes and their objects go to the buffers `LoadingGlobal` names, the weapons' and characters' memory.) The
  table: each level's cutscene_cu2.pak, every item converted (`BH_DAT_CHECK_LOAD=cu2`, the bytes from the `U`
  lines), with the level's files in bionicle.dat for scale.

| level (`levels\`) | cutscenes | the pak: the original's cutscene memory | ours: the pak and the converted structs | added | largest cutscene's structs | the level's files in bionicle.dat |
|---|---:|---:|---:|---:|---:|---:|
| bigbad | 20 | 1,357,676 | 1,390,200 | 32,524 (2.4%) | 5,552 | 5,662,814 |
| credits | 1 | 104,888 | 106,796 | 1,908 (1.8%) | 1,908 | 2,087,368 |
| desert1 | 37 | 845,672 | 890,700 | 45,028 (5.3%) | 4,896 | 12,521,209 |
| desert2 | 38 | 480,388 | 518,428 | 38,040 (7.9%) | 4,396 | 14,112,312 |
| desert3 | 47 | 660,668 | 708,696 | 48,028 (7.3%) | 4,376 | 13,538,667 |
| desert4 | 15 | 653,164 | 676,208 | 23,044 (3.5%) | 7,356 | 9,592,623 |
| hub\frontend_hub | 53 | 140,840 | 169,728 | 28,888 (20.5%) | 4,580 | 13,495,720 |
| jungle1 | 35 | 904,328 | 942,016 | 37,688 (4.2%) | 3,216 | 14,952,485 |
| jungle2 | 32 | 514,144 | 542,544 | 28,400 (5.5%) | 2,956 | 13,578,357 |
| jungle3 | 37 | 788,108 | 850,732 | 62,624 (7.9%) | 4,532 | 14,048,871 |
| jungle4 | 19 | 753,720 | 783,964 | 30,244 (4.0%) | 3,148 | 7,993,678 |
| mountain1 | 42 | 691,060 | 736,188 | 45,128 (6.5%) | 4,348 | 14,630,571 |
| mountain2 | 40 | 594,656 | 640,840 | 46,184 (7.8%) | 4,572 | 10,957,540 |
| mountain3 | 55 | 878,912 | 953,628 | 74,716 (8.5%) | 6,604 | 11,744,518 |
| mountain3_all | 12 | 239,676 | 269,816 | 30,140 (12.6%) | 6,604 | 13,321,182 |
| mountain4 | 25 | 871,004 | 920,976 | 49,972 (5.7%) | 3,308 | 5,800,760 |
| mountaintest | 12 | 239,676 | 269,816 | 30,140 (12.6%) | 6,604 | 13,188,175 |
| outro | 1 | 318,448 | 326,472 | 8,024 (2.5%) | 8,024 | 24,181,683 |
| pirakabeach | 36 | 206,988 | 236,064 | 29,076 (14.0%) | 2,540 | 9,185,219 |
| stronghold1 | 49 | 580,344 | 617,796 | 37,452 (6.5%) | 3,268 | 11,805,163 |
| stronghold2 | 55 | 657,180 | 698,620 | 41,440 (6.3%) | 3,180 | 11,434,479 |
| stronghold3 | 48 | 503,296 | 556,248 | 52,952 (10.5%) | 3,960 | 13,833,492 |
| stronghold4 | 22 | 652,780 | 686,068 | 33,288 (5.1%) | 3,124 | 7,165,874 |
| testarea\testlevel | 5 | 104,772 | 112,744 | 7,972 (7.6%) | 3,440 | - |
| volcano1 | 30 | 856,676 | 893,788 | 37,112 (4.3%) | 3,472 | 18,302,225 |
| volcano2 | 42 | 483,844 | 525,912 | 42,068 (8.7%) | 3,788 | 11,805,720 |
| volcano3 | 47 | 949,256 | 1,002,112 | 52,856 (5.6%) | 3,144 | 12,672,979 |
| volcano4 | 20 | 1,037,564 | 1,071,160 | 33,596 (3.2%) | 3,708 | 7,617,065 |
| water1 | 43 | 565,288 | 616,832 | 51,544 (9.1%) | 5,164 | 13,384,077 |
| water2 | 33 | 839,288 | 879,756 | 40,468 (4.8%) | 4,320 | 12,650,318 |
| water3 | 39 | 369,000 | 406,924 | 37,924 (10.3%) | 2,876 | 10,000,594 |
| water4 | 19 | 607,996 | 633,972 | 25,976 (4.3%) | 3,836 | 5,352,442 |
| all 32 | 1009 | 19,451,300 | 20,635,744 | 1,184,444 (6.1%) | 8,024 | |

- Measured in the game (the `U` and `G` lines say what is left in the buffer after each; s64f's portal run, with
  the background loader on): at the hub's cutscenes the big buffer had 17,753,555 bytes left after the pak and
  17,701,048 after its 53 cutscenes (29,259 bytes converted, alignment included); at Piraka Bluff's (water1)
  16,975,843 after the pak and 16,900,476 after its 43 cutscenes (51,921 converted). The reference replays,
  which load in the foreground (`nobgload`), had more room: 21,895,368 and 18,997,644 bytes left after the
  hub's and the level's cutscenes, the same bytes converted. The original has that room
  plus what the port's converters took from the buffer in the level (at Piraka Bluff, besides the cutscenes, the
  two creatures' models converted before them: 28,552 bytes). The heap fallback was never taken: no `U` or `G`
  line says "from the heap" and no game log has the converters' "the buffer is full" (the portal run, the
  replays, the smoke route, `BH_DAT_CHECK_LOAD`). The other levels weren't entered (the hub's route reaches
  only Piraka Bluff's portal); the most any level's converted cutscenes add is 74,716 bytes (mountain3), under
  half a percent of the 16.9 MB left at Piraka Bluff, and no level's files exceed Piraka Bluff's by more than
  11 MB (outro, 24.2 MB; volcano1, the largest playable, 18.3 MB), so even with all of them in the big buffer
  every level would keep megabytes. The budgets that are tight are the characters': a creature's slot had
  288-420 KB left after its model (the vahki, visorak, bohrak kal), a weapon's about 1.5 MB; on x86_64 the
  converted structs grow (pointers of 8 bytes), so step 6 measures them again with the 64-bit sizes.

**Step 6, the renderer's types** (s64g, 2026-12-27; 6a). The renderer's structs that the object loader also
sees (port/loaders/ghg.c fills them through its PC views, nuhgobj.h) had `int` fields where the other side
holds a pointer; in the port builds each such field is now pointer-sized (`bh_intptr_t`/`bh_uintptr_t`, `int`/
`unsigned int` under cl), so the MSVC build is the same and the i686 builds compile to the same code. The views
and the renderer's structs are one memory each on i686: `NUGOBJPC` is `NUGOBJ`, `NUGEOMPC` is `NUGEOM`,
`NUPRIMPC` `NUGEOMPRIM`, `NUFACEONGEOMPC` `NUFACEONGEOM`, and `NUBLENDGEOMPC` is a geometry's
`NUGEOMDLSET`/`NUGEOMVBSET` (its `vbuf` the set's `vb[3]`, which nugobj.c releases).

- What the data holds (bionicle.dat read): every geometry has at most 2 vertex buffers (2,155 in the objects,
  66,353 in the 251 scenes); the PC `NUGEOM`'s 0x98 bytes after the 8 buffer slots hold a vertex type per
  buffer (0x68, the draw reads the first) and the first buffer's vertex size (0x88); one scene geometry has a
  vertex buffer set (`n` 4, 19 ints after 0x2c).
- `NUGEOM` (nugscn.h): `unknown_20` (an allocation `NuPCGeomRelease` frees), `ib` and the 8 `vb` slots
  pointer-sized; in the port builds the rest named (`vbtype[8]`, `stride`; nurndritem.cpp's
  `((int *)g)[0x1a]` and `[0x22]` became `GEOM_VTXTYPE`/`GEOM_STRIDE`, the raw reads under cl).
  `NUGEOMVBSET`'s `vb` slots and the two after them pointer-sized, the int the morph's draw reads after the
  set (0x2c + 4n on i686) through `NUGEOMVBSET_COUNT`. The PC views to match: `NUGEOMPC`'s `unknown_20` and
  `vbufs[8]`, `NUBLENDGEOMPC`'s `offsets` (each target's address once fixed) and `vbuf`, `NUFACEONGEOMPC`'s
  `data`, `NUGOBJPC`'s first two words (`NUGOBJ`'s `sysnext`, `syslast`). ghg.c checks on every port target
  that each view's field has the renderer's offset and size, and on i686 the 0x98 bytes and the set's 0x2c;
  its geometries keep the file's 0x20 run apart and clamp a count of vertex buffers above 8 (none in the data),
  with a line on stderr.
- The material's shader (numtl.h): `NUMTL.shader` holds a `PCSHADEROBJECT *` (`NuPCShaderCreate`'s result,
  `NuPCShaderRelease`'s argument), so `bh_intptr_t`, and with it the shader manager's chain that carries the
  description and the material in ints (`FindOrCreateShader`, `CreateShader`, `AdaptDescriptor`, the filter's
  `unknown_04`, `Initialize`, `NuShaderObjectKeyGenerate4`, the compiler's parsed nodes `unknown_20c` and
  its output buffer in `Build`/`CompileToBuffer`): nushader.h's `NUSHADER_INTPTR`, `int` under cl.
- The render streams (nurndr.c): the stream records (`NURNDR_STREAMREC`, 0x144 bytes on i686, a pool of
  3,000) hold matrix pointers, so the port builds size the pool and step through it by the record
  (`NURNDR_STREAMREC_SIZE`; checked to be 0x144 on i686); the slots' tags (the geometry's address) are
  `bh_intptr_t`, as `NuRndrStreamSlotFind`'s tag. Pointer stores and compares through `int` widened in
  place: the render queue's command bounds (nurndrq.c), `NuRndrStreamInit`'s buffer (nudlist_pc.c), the
  stencil ring's alignment and bound (nurndrstencil.cpp, `INT_PTR`, which that file has under cl), the
  scene's buffer stores (nugscn.c `FixGeomCallBuffers`, `FixGeomBuffers`), the object's buffers
  (nuhgobj.c `NuGHGBindGobj`), the outcode kept in a render item's pointer, and nudlist.h's material passed
  where an int is ignored.
- Two port fixes (docs/linux.md 1.25): `NuRndrInitPC`'s loop over `nurndr_unk_3606ce0` ran to the next
  global's address, which the port builds' linkers place elsewhere (the i686 Linux build: below the array,
  so one pass); it ends at the array's end. `NuGHGLoad` passed the buffer's end address as the most to read
  (every other caller of `NuFileLoadBuffer` passes the room); the port builds pass the room.
- Checked (s64g): `tools/gate.py --same-exe --syntax64`: exact 6,293 as before, the MSVC exe's code and data
  the same, syntax64 520 to 460 diagnostics on 367 to 312 lines (72 files to 60); scan64's rawoff 15 to 14 lines (the
  stride) and one more check line. The i686 Linux build's objects are the same as before but for ghg.c,
  nuhgobj.c (the load's size) and nurndr.c (the loop's end); the reference replays stay `IDENTICAL` with
  `BH_DAT_CHECK` on and 0 `FAIL` (190 objects `OK` with `BH_DAT_CHECK_LOAD=bsa,rtl,cu2,hgp`, their `G`
  lines the same as s64f's), tools/smoke_linux.py passes.
- What's left in the renderer (syntax64): nugscn.c (the scene loader's fix-ups, 6c below), nuanim.c and
  nuanimv3.c (the 'ANI4' fix-up's address passed as an int, which the port builds only subtract the
  header's from, the 'ANI3' branch, which no shipped file takes, and
  the version 2 check's relocation of a copy, run on i686), nugscn_gen.c's display-scene specials
  (an animation index in a pointer field; no shipped scene has a display scene), nuqfnt.c's `RemapAddr`
  (inline, unused on PC), nutex.c's `strlen` results.

**Step 6b, the characters' memory at 64-bit sizes** (s64g, 2026-12-27; no code change). Where a character's
memory goes (charbase.cpp `charbaseInitCharDef`): its pak loaded whole into the slot, the model's converted structs
after it (port/loaders/ghg.c), the version 2 animations' (`.bsa`) from the heap (`NuAnimData2Fixup` is given no
buffer), the 'ANI4' animations in place (offsets since s64d, the same size on every target). The pak item table
is 32-bit slots (5a). So what grows in a slot on x86_64 is the model's structs.

- The measure: a model of ghg.c's allocations (each struct 16-aligned, in the converter's order) over every
  object in bionicle.dat, with the structs' sizes as clang lays them out for i686 and for x86_64 (a compile of
  the headers for both targets). On i686 it gives the `G` lines' bytes converted for all 190 objects
  (`BH_DAT_CHECK_LOAD=hgp`), to the byte. On x86_64 the 190 take 347,836 bytes more (1.55 MB to 1.90 MB): at
  most 10,416 for one object (the Piraka's LOD models, 36,616 to 47,032), a creature's 2,304 to 3,116, a
  weapon's at most 808, a face's 1,704, a spine's 812, the Toa's and the Piraka's bodies 1,908 and 1,748.
- The creatures' slots (`CharacterResidentManager::PermCre`, two per class, bionicle.cfg's
  `PERMCHARACTERMEM_PC`; each class's six from `CREATUREREMAP`). "left": the slot after the pak and the model,
  measured in the reference replays (the `G` lines) where the creature was loaded, else computed (c) from the
  pak's size, the model's structs and the 200 to 236 bytes the measured ones take besides (alignment, the
  pak's handle); x86_64: that less the model's growth.

| class (slot) | creature | pak | model's structs, i686 | x86_64 | left, i686 | left, x86_64 |
|---|---|---:|---:|---:|---:|---:|
| Bohrok (1,000,000) | 4_kohrak_kal | 601,296 | 12,484 | 15,600 | 385,984 | 382,868 |
| Bohrok (1,000,000) | 5_pahrak_kal | 613,504 | 12,452 | 15,536 | 373,808 | 370,724 |
| Bohrok (1,000,000) | 3_lehvak_kal | 600,176 | 12,468 | 15,568 | 387,120 (c) | 384,020 (c) |
| Bohrok (1,000,000) | 6_nuhvok_kal | 626,768 | 12,452 | 15,552 | 360,544 (c) | 357,444 (c) |
| Bohrok (1,000,000) | 1_tahnok_kal | 628,592 | 12,484 | 15,600 | 358,688 (c) | 355,572 (c) |
| Bohrok (1,000,000) | 2_gahlok_kal | 616,784 | 12,468 | 15,568 | 370,512 (c) | 367,412 (c) |
| Visorak (1,000,000) | 1_vohtarak | 572,288 | 9,976 | 12,280 | 417,504 | 415,200 |
| Visorak (1,000,000) | 2_boggarak | 570,688 | 9,976 | 12,280 | 419,104 | 416,800 |
| Visorak (1,000,000) | 4_suukorak | 565,760 | 9,976 | 12,280 | 424,028 (c) | 421,724 (c) |
| Visorak (1,000,000) | 5_roporak | 563,200 | 9,976 | 12,280 | 426,588 (c) | 424,284 (c) |
| Visorak (1,000,000) | 3_keelerak | 574,416 | 9,976 | 12,280 | 415,372 (c) | 413,068 (c) |
| Visorak (1,000,000) | 6_oohnorak | 556,800 | 9,976 | 12,280 | 432,988 (c) | 430,684 (c) |
| Vahki (1,100,000) | 3_vorzakh | 799,904 | 11,928 | 14,664 | 287,936 | 285,200 |
| Vahki (1,100,000) | 6_rorzakh | 788,608 | 11,912 | 14,632 | 299,280 | 296,560 |
| Vahki (1,100,000) | 1_nuurakh | 787,424 | 11,928 | 14,664 | 300,412 (c) | 297,676 (c) |
| Vahki (1,100,000) | 2_bordakh | 763,504 | 11,928 | 14,664 | 324,332 (c) | 321,596 (c) |
| Vahki (1,100,000) | 4_keerakh | 786,960 | 11,912 | 14,632 | 300,892 (c) | 298,172 (c) |
| Vahki (1,100,000) | 5_zadakh | 817,280 | 11,928 | 14,664 | 270,556 (c) | 267,820 (c) |

- The weapons' slots (`WeaponResidentManager::PermWeap`, `PERMWEAPONMEM_PC` doubled: 2,000,000 bytes each, six
  of them): at least 1,457,172 bytes left on x86_64 over the 50 weapon models (`hr_weapon_green_1`, a
  539,424-byte pak; the replays measured 1,457,640 on i686). The Piraka buffer (`PIRAKAMEM_PC`, 1,500,000: the
  Piraka's material scene, a face, a spine, the seventh weapon) isn't filled in the replays; its models grow by
  at most 1,704 (a face), 812 and 808, and its material scene is a scene (6c). The idle buffer (`IDLEBUFFER_PC`,
  60,000: the toys' idle animations) holds only `.an3` files ('ANI4'): no growth. A level's character buffer
  (`CHARMEM_PC`) is set only in three test levels (testarea\testlevel, mountaintest, mountain3_all: 5 MB; the
  others have the line commented out, so 0), so the levels' creatures go to the big buffer with the level, which
  keeps megabytes (5g).
- So every character fits its slot on x86_64, the tightest a Vahki's (5_zadakh, 267,820 bytes left of
  1,100,000): no budget needs to grow for the converted structs.

**Step 6c, what the scene loader still leaves in the file** (s64g, 2026-12-27; no code change). s64e converted
the scenes' pointer blocks the game reads (NKDT, DNO2); the rest of `NuGScnLoadFix`'s blocks were read against
bionicle.dat's 251 scenes (`.nup`, all version NU20) for the structs `NuGScnRead`'s readers use in place that hold
a pointer. Seven of the blocks the scenes hold do; on x86_64 each misreads, because the reader steps through the
file by the struct's size (which grows) or writes 8-byte pointers into 4-byte slots:

| block | struct (reader) | scenes | count | i686 | x86_64 | on x86_64 |
|---|---|---:|---:|---:|---:|---|
| MS00 | `NUMTL` (`ReadMaterialSet`) | 251 | 15,665 | 0x214 | 584 | stepped by its size: every material after the first misread |
| OBJ0 | `NUGEOM` (`ReadObjSet`) | 249 | 66,353 | 0x98 | 208 | stepped by 0x98: its buffers, types and stride run into what follows |
| OBJ0 | `NUGEOMPRIM` | 249 | 66,353 | 0x50 | 88 | stepped by its size |
| OBJ0 | `NUFACEONGEOM` | 24 | 1,164 | 0x1c | 40 | stepped by its size |
| OBJ0 | `NUGEOMVBSET` (`FIXUP`, self-relative) | 1 | 1 | 48 | 96 | 8-byte buffer slots in 4-byte ones |
| INST | `NUINSTANCE` (`ReadInstanceSet`) | 251 | 46,890 | 0x50 | 88 | stepped by its size |
| SPEC | `NUSPECIAL` over `NUFSPECIAL` (`ReadSpecialSet`) | 251 | 14,884 | 0x4c over 0x50 | 88 over 0x50 | each special runs over the next record |
| TAS0 | `NUTEXANIM` (`ReadTexAnimSet`) | 135 | 1,082 | 0x20 | 64 | stepped by its size |
| PORT | `NUROOM`, `NUPORTAL` (`ReadPortalSet`) | 28 | 795 each | 24, 0x20 | 40, 40 | stepped by `NUROOM`'s size; indices made pointers in place |
| ALA3 | the animation slots (`ReadAnimationLibraryANI3`) | 7 | 21 | 4 | 8 | pointers in 4-byte slots |

- Right on x86_64 as they are: TST0 (the texture pointers laid over the 0x14-byte descriptions: 8 bytes fit, and
  the reads stay ahead of the writes), VBIB (the buffer arrays are allocated), SST0 (the splines are allocated),
  BNDS, INID, IABL (`NUINSTANIM`, 96 bytes on both, no pointers), NTBL, and the blocks it doesn't read (SLGT,
  TREF, TAXD and TAND's two ints, DYNO). No shipped scene has DISP (the display scene), ALIB, BINH/BIN0, PLGT,
  TREE, BOXT, OCLU, ABSP, MS02, TST2 or TAS2.
- 61 scenes' MS00 blocks are shorter than their count of 0x214-byte materials (the last ones in shorter records,
  the reader running on into the next block, as 22 objects' materials do, 5g): a converter keeps the file's bytes
  there, as ghg.c does.
- The memory: converted, these structs take 34.4 MB over the 251 scenes (28.8 MB in the files); a level's scene
  at most 1.72 MB (jungle1, 1.43 MB in place), from the big buffer with the level, which had 16.9 MB left at
  Piraka Bluff (5g).
- What it takes: a converting loader like the objects' (port/loaders/ghg.c, 1,339 lines), the scene's readers'
  port branch filling the structs from the file and `NuGScnLoadFix`'s fix-ups left to cl, checked on i686 against
  the original's in-place load as ghg.c is (`BH_DAT_CHECK`). Not done here; done in step 7c.

**Step 6d, a first x86_64 build** (s64g, 2026-12-27). The same CMake files with a 64-bit toolchain, into
build-linux64:

```sh
cmake -S . -B build-linux64 -G Ninja --toolchain cmake/clang-linux-x86_64.cmake -DBH_TRY_X86_64=ON
ninja -C build-linux64 -k 0 -j2
```

- The toolchain (cmake/clang-linux-x86_64.cmake): the dev shell's clang and lld for x86_64-unknown-linux-gnu,
  with the glibc and libstdc++ the shell's native compiler (`cc`, `c++`) has, asked at configure time (their
  include folders but gcc's own, the C runtime's folder, gcc's install folder for `crtbegin.o`, the dynamic
  loader). A C and C++ program built with it links and runs, with 8-byte pointers. `BH_TRY_X86_64` (CMakeLists.txt,
  off by default) turns the stop on 8-byte pointers into a warning and defines `BH_TRY_X86_64`, which lets
  port/include/bh-linux.h's i686-only `#error` and windows.h's ILP32 check pass; cmake/linux.cmake takes
  `-march=x86-64` there for pentium4 (`BH_MARCH`). The i686 Linux build's objects are the same, the MSVC exe
  too (`tools/gate.py --same-exe`).
- Where it stops, in order:
  1. **Compiling: the layout checks**, and nothing else. Of 588 translation units 136 fail (78 of the stubs,
     52 of src/game, 3 of src/gameapi, 3 port ones on the game's headers), on 478 check lines in 32 files
     (35,648 errors, a header's counted in each file that includes it): the cl offsets
     and sizes the headers assert (`typedef char check_...[... ? 1 : -1]`, gamesys.h's `GS_OFFSET` and
     GenWeapon.h's `GW_OFFSET` 217 of them), which fail by design on x86_64 (5, the ratchet). Besides them
     the first run had 14 errors (two more units failed), fixed here as small things: support.cpp's
     `IfEqThenZero` takes the target ids as `bh_intptr_t` (10 calls in `FPSPlayer::RemoveTargetIdRef`),
     player.cpp's `GenerateTargetMtx(..., 0, ...)` names the id overload's `bh_intptr_t` (ambiguous with the
     `VuVec *` one on x86_64), port/shim/log.c's crash report reads `REG_RIP`/`REG_RSP` there,
     port/bhdx9/debug.c's check of `D3DXCONSTANT_DESC`'s 48 bytes is for 4-byte pointers. (cl's code and the i686 objects are the same.) After them the 136 fail on the
     checks alone (clang without its error limit), and tools/syntax64.py's x86_64 pass finds no other error.
  2. **Linking: the x86_64 libraries.** build/deps holds SDL3, DXVK native's d3d9, FFmpeg and vkd3d-shader for
     i686 only (port/deps/build.sh), and they need x86_64 Mesa (lavapipe), the Vulkan loader and X11 libraries
     from nixpkgs to be built for x86_64: not fetched (a download to ask about first). The link was not reached.
  3. **Booting**: after the link, the data still read in place on x86_64 (the scenes, 6c; section 2's other
     kinds not yet converted), the pools by count and the heaps above 4 GB (section 4, step 6).
- Next: the layout checks gated on 4-byte pointers (`sizeof(void *) != 4 || ...`, as the converters' are)
  or given their x86_64 values where a port check needs them; the x86_64 libraries; then the link. Done in step 7.

**Step 7a, the layout checks gated** (s64h, 2026-12-27). nutypes.h's `BH_LAYOUT32(cond)`: the condition where
pointers are 4 bytes, 1 where they are 8 (3.3). The 478 failing lines take it in place, so cl's output, the clang-cl
exe and the i686 objects are the same (`tools/gate.py --same-exe`: exact 6,293; the 588 Linux objects the same), and
every x86_64 translation unit compiles.

**Step 7b, the x86_64 libraries and the link** (s64h, 2026-12-27; the maintainer's decision of that day: the x86_64
libraries from the pinned nixpkgs, in a deps folder of their own).

```sh
BH_ARCH=x86_64 port/deps/build.sh          # build/deps64 (about 10 min at -j2)
cmake -S . -B build-linux64 -G Ninja --toolchain cmake/clang-linux-x86_64.cmake -DBH_TRY_X86_64=ON
ninja -C build-linux64 -j2
tools/playgame run --linux --exe build-linux64/bionicle --timeout 60    # build/deps64 by default
```

- port/deps/build.sh's `BH_ARCH=x86_64` (default i686, whose path writes the same toolchain and cross files):
  the same steps from the same sources (SDL 3.4.16, DXVK 3.2.1's d3d9, FFmpeg 9.0.1's Bink decoder, vkd3d-shader
  2.1) into build/deps64, compiled by D/bin/x86_64-linux-gnu-clang and -clang++, which the script writes: the clang
  and lld of the dev shell's i686-linux-gnu-clang for x86_64-unknown-linux-gnu, with the native compiler's headers,
  C runtime, libgcc and libstdc++, as cmake/clang-linux-x86_64.cmake takes them. FFmpeg is configured
  `--arch=x86_64` (still `--disable-x86asm`); meson's cross file says `x86_64`.
- nix/linux-deps.nix takes `arch` (i686 the default; its store path is unchanged): the run-time libraries are
  `pkgs` for x86_64 (Mesa 26.2.3 with lavapipe, the Vulkan loader 1.4.357, libX11, libXext, libxcb, libXi,
  libXfixes), the build-time ones the same. Fetched: 60.1 MiB (275.5 MiB unpacked; Mesa, libdisplay-info,
  libxcb-keysyms, libxshmfence, lm-sensors). build/deps64: 213 MiB, 94 of them the DXVK and vkd3d clones.
- Vulkan is lavapipe only: port/deps/run.sh and tools/playgame take `lvp_icd.i686.json`, else, in an x86_64 deps
  folder, `lvp_icd.x86_64.json` (no other driver file is named). playgame's default deps for an exe in
  `build-linux64` is build/deps64 (`--deps` as before; other exes unchanged).
- cmake/clang-linux-x86_64.cmake sets `BH_DEPS_DIR` to build/deps64. **The link had no error**: with the checks
  gated and the x86_64 libraries, build-linux64/bionicle links (a PIE, 64-bit), and every library it needs resolves.

**Step 7c, the scenes' records converted** (s64h, 2026-12-27). The seven kinds of record of 6c's table, which
`NuGScnLoadFix`'s readers used where the file has them, go through converters on every port target
(port/loaders/scene.c, 6c's "what it takes"); the other blocks are as 6c left them.

- How: nugscn.c's readers take each record through a `GSCN_` macro where the original took its address in the file
  (the identity under cl, so the MSVC build is the same), and seek by the record's size in the file
  (`GSCN_SIZE(T, 0x214)`: `sizeof(T)` under cl). A converter returns a struct of the port's own from the scene's
  buffer (`bh_scene_alloc`, 16-aligned; the heap with a line on stderr if the buffer is full) with the file's fields
  widened: a pointer field holds the file's 4-byte value (an offset, an index, a flag) until the reader replaces
  it, as the original's in-place record does, and the ids the buffer fix-up compares with -1 are sign-extended. Then
  the reader's own code runs on the struct, in the original's order (the material list, the texture animations'
  environments, the buffers bound at the end), and the file is not written. By kind:
  - MS00 `NUMTL`: ghg.c's material conversion (`bh_mtl_from_file`, now shared).
  - OBJ0 `NUGEOM`, `NUGEOMPRIM`, `NUFACEONGEOM` one by one as the reader meets them; the `NUGEOMVBSET`
    (`FIXUP`, an offset from the geometry's field in the file) from the last geometry's place in the file, with
    its ints after 0x2c (one per pose) up to the end of the size the reader reads.
  - INST `NUINSTANCE`, TAS0 `NUTEXANIM`, PORT `NUROOM` and `NUPORTAL` as arrays; TAS0's texture ids, which the
    reader ORs 0x8000 into, copied as far as the animations' runs reach (the reader's `base` is the copy).
  - SPEC: the original writes its 0x4c-byte specials over the file's 0x50-byte records from the block's start; the
    port's are an array of their own, each special's `flags` (which the reader doesn't write) the file's bytes where
    the original's special lies (0x4c n + 0x48 from the block's start), so the value is the original's.
  - ALA3: the slots made addresses (each offset from its slot) into an array of pointers; the reader's loop keeps
    them (`GSCN_ALA3_SLOT`).
  - The arrays without pointers stay in the file: the face-ons, the portals' points and planes, the rooms' index
    arrays, the name table.
- The check (`BH_DAT_CHECK=FILE`, on i686, where the file's layout is the structs'): each converted record is
  compared byte for byte with the file's when it is made (the conversion), and after the blocks each record as the
  readers left it with the original's in-place fix-up of a copy of the file (scene.c's `gscn_reloc`: what the seven
  readers write into the file, and TST0's texture array into the materials, without what they call besides), word
  by word: a pointer matches when it points to the same place (into the copy's record: our converted one; into the
  copy's texture ids: our copy; elsewhere in the copy: the file). Left out: a material's `snext` and `slast`
  (`NuMtlInsert`'s list), a texture animation's `env`, an instance's `anim` once IABL set it, and what the game
  moves meanwhile when a level loads in the background (the hub's in the smoke route): a listed material's layer
  offsets (`NuMtlAnimate`) and an animated tid (bit 15) with the description's copy of it (`NuTexAnimProcess`). An `S` line per
  scene: the records per kind, `FAIL n` per kind, the converted bytes here and on x86_64, the scene buffer's room
  left after the blocks, `OK` or `FAIL`.
- `BH_DAT_CHECK_LOAD=nup` (checkload.c): every scene in bionicle.dat through nugscn.c's `bh_gscn_check_load`, which
  loads it as `NuGScnRead` does and reads its NTBL and the seven kinds' blocks through the same readers (no
  textures, buffers, splines or animations; the materials are taken out of the game's list again and the texture
  animations out of theirs), with the check: **251 scenes OK**, 15,665 materials, 66,353 geometries and as many
  primitives, 1,164 face-on geometries, 1 vertex buffer set, 46,890 instances, 14,884 specials, 1,082 texture
  animations, 795 rooms and 795 portals, 21 animation slots (6c's counts). All five kinds together
  (`bsa,rtl,cu2,hgp,nup`): every line `OK`, 0 `FAIL`.
- The overlap (61 scenes, 373 materials): where MS00's materials run past the block's end (6c), the original's
  material fix-ups write into the next block's bytes and that block's fix-ups into the materials. The port writes
  neither (each record is converted from the file's own bytes), as the objects' old materials are (s64f, accepted);
  the check compares each record with the original's fix-up of its own bytes (the materials fixed up in copies) and
  the S line counts them (`mtl-overlap`). The 61 are test scenes: 58 under levels\testarea (51 of them in
  cutscene_assets; whether a cutscene loads them was not checked), mountaintest, mountain3_all and a weapon's
  broken_export; no scene the reference replays load has it.
- The memory: the converted records take 29.5 MB over the 251 scenes on i686 and 35.1 MB at x86_64's sizes (6c
  estimated 34.4 MB before alignment). They come from the scene's buffer, beside the file, which stays there. A
  level's scene takes at most 1.47 MB (jungle1; 1.75 MB at x86_64's sizes). The table below covers each level entered
  with `tools/playgame run --linux --level L` with `BH_DAT_CHECK` on. "Room left" is the scene buffer's room after
  the blocks, the least over the level's scenes. The x86_64 figure subtracts the extra bytes of every scene converted
  so far, so it is a lower bound.

| Level | the level's scene: converted (i686) | at x86_64's sizes | the buffer's room left, least | on x86_64, at least | check |
|---|---:|---:|---:|---:|---|
| Hub | 56,512 | 66,624 | 28,344,716 | 28,295,404 | OK* |
| pirakabeach | 527,696 | 625,776 | 23,124,892 | 22,987,612 | OK |
| Volcano1 | 1,198,928 | 1,403,424 | 11,523,468 | 11,279,772 | OK* |
| Volcano2 | 608,320 | 735,104 | 18,163,308 | 17,997,324 | OK* |
| Volcano3 | 871,136 | 1,049,248 | 17,576,924 | 17,359,612 | OK* |
| Volcano4 | 370,208 | 439,456 | 22,923,324 | 22,814,876 | OK* |
| Water1 | 1,121,296 | 1,326,400 | 15,935,980 | 15,691,676 | OK* |
| Water2 | 1,154,016 | 1,401,472 | 17,204,236 | 16,917,580 | OK* |
| Water3 | 490,144 | 587,216 | 19,332,668 | 19,196,396 | OK* |
| Water4 | 244,624 | 290,320 | 24,467,116 | 24,382,220 | OK* |
| Stronghold1 | 877,280 | 1,036,176 | 17,530,876 | 17,332,780 | OK* |
| Stronghold2 | 886,144 | 1,051,792 | 18,124,060 | 17,919,212 | OK* |
| Stronghold3 | 992,208 | 1,175,072 | 15,434,172 | 15,212,108 | OK* |
| Stronghold4 | 332,768 | 392,512 | 22,655,084 | 22,556,140 | OK* |
| Mountain1 | 969,824 | 1,141,424 | 15,191,436 | 14,980,636 | OK* |
| Mountain2 | 810,448 | 975,744 | 18,754,716 | 18,550,220 | OK* |
| Mountain3 | 906,064 | 1,080,768 | 18,587,420 | 18,373,516 | OK* |
| Mountain4 | 297,968 | 351,248 | 24,488,636 | 24,396,156 | OK* |
| Jungle1 | 1,468,640 | 1,752,928 | 14,943,404 | 14,619,916 | OK* |
| Jungle2 | 1,243,968 | 1,480,896 | 15,350,060 | 15,073,932 | OK* |
| Jungle3 | 1,015,200 | 1,206,368 | 15,794,444 | 15,564,076 | OK* |
| Jungle4 | 249,136 | 294,768 | 22,093,692 | 22,008,860 | OK* |
| Desert1 | 819,936 | 960,944 | 17,631,836 | 17,451,628 | OK |
| Desert2 | 1,094,896 | 1,286,048 | 15,273,164 | 15,042,812 | OK* |
| Desert3 | 861,824 | 1,021,968 | 16,712,716 | 16,513,372 | OK* |
| Desert4 | 1,105,792 | 1,327,392 | 19,475,292 | 19,214,492 | OK* |
| BigBad | 335,440 | 401,984 | 25,525,900 | 25,420,156 | OK* |
| Bonus1 | 363,888 | 438,160 | 19,144,028 | 19,030,556 | OK* |
| Bonus2 | 271,344 | 327,472 | 23,984,380 | 23,889,052 | OK* |
| Bonus3 | 411,216 | 498,768 | 23,090,348 | 22,963,596 | OK* |

`OK*`: the check's only differences were in misc/things.nup, an animated material's tid (the first three of each
scene printed, each one), which NuTexAnimProcess moves while the level loads and which the check leaves out since
then (947bd7e9); run again with it, Hub and Volcano1 are `OK`. Hub through `--level` loads Levels/TestArea/FrontEnd
and stops 5 s in, in `FindColSplineMessages` (levelmgr.cpp:625), the same with the exe from before this step: not
the converter's. The hub's own scene (frontend_hub, 0.90 MB converted) had 21.6 MB left in the hub1 replay. Over the
30 levels' scenes: 21,956,864 bytes converted, 26,127,472 at x86_64's sizes; the least room, 11.5 MB at Volcano1,
leaves the scenes' x86_64 growth (0.2 MB there) far inside the buffer.

**Step 7d, a first x86_64 boot** (s64h, 2026-12-27). `tools/playgame run --linux --exe build-linux64/bionicle`
(build/deps64, lavapipe), run to its first crash each time and fixed where the fix was small and clearly right. cl's
output stays the same (the gate) and so do the i686 objects:

1. Signal 11 at 0xf278a038 in `GameSystem::NextFreeMemWatch` (gamesys.cpp), before the first frame:
   `(intaddr + 3) & 0xfffffffc` cleared the address's upper half, because an unsigned int constant widens with
   zeros. The compiler pass doesn't flag it. The 123 masks on addresses with `0xfffffff0` and `0xfffffffc` (122 on
   `VARIPTR.intaddr` in 19 files, plus gamesys.cpp's `addr`) became `& ~(bh_uintptr_t)0xf` and
   `& ~(bh_uintptr_t)3`, which are the same unsigned int constant under cl. readcfg.cpp's `Func_49f990` now keeps
   its address in a `bh_uintptr_t`. The same form came up later: five `& 0xffffffc0` (effectsmgr.cpp,
   frontend.cpp three times, charbase.cpp) and nusound.cpp's two `& ~3u`.
2. `malloc(): corrupted top size` at the first fopen after `NuDatOpenEx`. `NuMemAllocFn` (numem.c) adds 0x2d bytes
   for its debug head, the tail's mark and the file name's terminator, which are cl's sizes. On x86_64 the head is
   40 bytes, not 32, so the tail's file name ran 8 bytes past the block. Walking glibc's heap under gdb found it:
   `MEMBLKTAIL01nufile.c` lay over the next chunk's size. The fix is `MEMBLK_EXTRA`, the structs' sizes (0x2d under cl).
3. `NuSoundInitPS` (nusound.cpp): `(unsigned int)info->buff->voidptr` and `& ~3u` truncated the address. Both are
   now `bh_uintptr_t`.
4. `charbaseInit` (charbase.cpp) lays out 15 arrays one after another with
   `ALIGN4((unsigned int)prev + n * sizeof(T))`. These casts, and edgra.c's alignment of `mtxbuffer` (the same form),
   are now `bh_uintptr_t`.
5. The shader compiler, in `AddASTDefinition` (shader_dictionary.cpp), while compiling the first material's shader in
   `CreatureManager::Initialise`: a variable had a garbage type. The dictionary keeps its variables
   (`ShaderSourceNode`, 32 bytes on i686 and 48 on x86_64) in a 0x2800-byte arena, which ran 2,493 bytes past its
   end into the next arena (176 variables). nushader.h's `BH_ARENA(size)` doubles the child arenas' sizes where
   pointers are 8 bytes: the dictionary's two arenas and the compiler's stack. Their bytes come from the front of
   the game's buffer. Nothing of this kind stores more than twice its cl size.

After these fixes the x86_64 exe **boots**. It creates the D3D9 device on DXVK and lavapipe, starts the sound and
its loader thread, sets up the characters' memory and the shaders, then plays the publisher movie to its end
(58 s, 1,708 frames) and starts the intro movie. At 120 s, the run's timeout, it was still running with no crash.

With tools/smoke_linux.py (`--exe build-linux64/bionicle`) it plays both movies to their end (the intro 88 s) and
crashes in `StartGame`, loading the front end's GUI script (`GUIMaker::LoadDataSet`, `ParseFile`, the script's
language line `fnGUILanguage`, GuiParser.cpp:1522). There `NuStringTableGetByName("VK_LETTERS")` (nustring.c:1128)
compares a string id that points to 0x7fff00007fff (signal 11 in `NuStrICmp`, nustring.c:279), so a string bank's
`NUSTRING` array holds garbage. That is where this attempt stops. The string loader is not converted data (it parses
a text file into its arrays at run time). Under gdb, at the crash, both banks the front end loads were filled: bank 2
from gui\strings_TCR_all.csv (134 strings) and bank 0 from gui/strings_bio.csv (429 strings, the first one
`LOADING`), with 58 MB of the big buffer left. So the buffer isn't short, and which entry was overwritten, and by
what, is still to find: an x86_64-only overflow like 2 and 5, or a carve sized for 4-byte pointers (3.5's "stride4").

- Next for x86_64: that crash, then the rest of the boot's path. Done in step 8.

**Step 8a, the pointer casts as a class** (s64i, 2026-12-27; the maintainer's decision of that day). The 240 lines
the compiler pass listed as a pointer kept in an int (casts both ways, 55 files) take `bh_intptr_t`/`bh_uintptr_t`:
an int field, parameter or local that holds a pointer is declared with the type (a GUI action's prescan callback,
the PIP windows' and squiggles' ids, `JIGGY.Id`, the download requests' `BGParamA`/`B`, a creature's
`ai_pathinfo`, `GenSplineFind`'s result, the sound keys, the heap's and the scratch stack's addresses); a small int
that travels in a pointer is read back as `(int)(bh_intptr_t)p`; an address stored into a 32-bit file field (the
scenes' texture animations and portals, the cutscenes' name and locator indices, the animations' relocations) is
`(int)(bh_intptr_t)`, which is where the converting loaders already left them; the fix-up macros (nugscn.c's `FIXUP`,
`NUANIM_RELOC`, gcutscn.c's `address_offset`) add in `bh_intptr_t`. support.cpp's power table keeps each
multiplier's address in `NAMEID.Id`, an int: where pointers are 8 bytes the id is the multiplier's offset from
`CALCPOW_0_0f` (`POW_ID`, `POW_ADDR`, support.h), never -1. The carves of `n * 4` bytes for arrays of pointers
(charattrib.cpp, creaturedata.cpp, credits.cpp, gameai.cpp, levelmgr.cpp, scenemgr.cpp, debris.c) take
`(int)sizeof(T *)`, and soundmgr.cpp's `0x198c`-byte copies `sizeof(DefaultSoundStreams)`; scan64's stride4 falls
from 28 to 4 (an int, a short and a float array, and nuhgobj.c's cl-only line). cl's output is unchanged (the gate)
and so is every i686 object (tools/seccmp.py, the 589 objects' code and data); syntax64 falls from 419 diagnostics
on 277 lines to 39 on 39, none of them a pointer cast: 38 are a 64-bit `long` or `size_t` value stored into an int
(18 of them Wine's types in port/bhdx9; in the game `strlen` results and the like) and one is the i686 guard
(bh-linux.h).

**Step 8b, the x86_64 boot through the level manager** (s64i, 2026-12-27). Run by run (`tools/playgame run --linux
--exe build-linux64/bionicle`), and under gdb (now in the dev shell) where the crash didn't name its cause. Each fix
keeps cl's expression where pointers are 4 bytes (the gate) and leaves the i686 objects the same:

1. The string table (step 7d's stop). A watchpoint on the TCR strings bank's first `NUSTRING` found the writer:
   `GameSystem::MemWatchStart` storing a `MEMWATCH`'s `Next`. `NextFreeMemWatch` reserves `Length + 0x21` bytes for
   a watch, cl's 32-byte `MEMWATCH` and the name's terminator; on x86_64 the struct is 64 bytes, so the store landed
   in the next allocation, the bank's array. `sizeof(MEMWATCH) + 1` (gamesys.cpp).
2. `UpdateBionicleUnlocksAchievments` (profile.cpp), from the loader thread's `NewGame`: gamesys.h's `LEVELSAVAIL`,
   a view of lev.h's `LevelsAvailData`, had a pad where that has `char *RemapName[50]`, so every later field moved
   on x86_64. The pointers declared.
3. `LookupDebrisEffectPageIgnore` (debris.c) read `0xcdcd...` entries: `debtab`, an array of pointers, was cleared as
   `EDPP_MAX_TYPES * 4` bytes. The pointer's size; the same for creaturedata.cpp's and charattrib.cpp's name arrays.
4. `NuPortalNumRooms` from `SetupRoomVisList`: the level data (`DAT_006509e8`, a `leveldata_s`) read at cl's
   offsets, the scene at 0xc in 39 places and the skydome, the gold amount, the lights, the tints, the cutscenes and
   the character count in 7 more. By name; gamesys.cpp, which doesn't see `leveldata_s`, through gamesys.h's
   `GS_LEV_*` (lev.cpp's accessors where pointers are 8 bytes).
5. `VFX_GetByName(0x3f800000)` from `GenWeapon::InitWeapon`: `characterattrib_s` (player.h) had a pad where the toy,
   face and spine attribute blocks are (each a `CHARDEF *` and ints), and the weapons' blocks were reached as
   `+ 0x2b0 + level * 0x130`. The blocks are members (TOYATTRIB, FACEATTRIB and SPINEATTRIB move from download.h to
   GenWeapon.h), and the weapon at a level is `CHARATTRIB_WEAPON_AT` (`_DL` in download.cpp's operand order).
6. `NuGScnNumSpecials` on a NULL scene, from the shootables' editor walk: lev.cpp stores the level's scene at
   `theLevelEditor + 0x60`. The same class beside it: the camera's matrices and flags (`DAT_0063a2cc + 0xd0` to
   `+ 0x1e8`, 7 files) and the game AI's two systems (`DAT_0064dc80 + 0x10`, `+ 0x1564`, 10 files). gamesys.h's
   `LEVED_AT`, `CAM_AT` and `GAI_AT` are cl's `p + off` where pointers are 4 bytes; where they are 8 the owner's
   file maps the offset to the member (edcontrol.cpp, camera.cpp, gameai.cpp) and stops with a line on stderr for
   an offset it doesn't know.
7. `GenerateBioSpline` (support.cpp), from `FindContextCamera`: the points start 0x50 bytes after the spline's
   header, cl's `sizeof(BIOSPLINE)`; on x86_64 the header is 0x60, so the first point overwrote `SegMagSqr`.
   `BIOSPLINE_HEAD` and, for `GenerateCollSpline` (0x80 on x86_64), `COLLSPLINE_HEAD`. With it, `FindShootable`'s
   `EdShootable` position (`+ 0x1a0`, `EDSHOOTABLE_POS`) and the cutscene rigids' stride by the element.
8. `ResetShootable`: the shootables' object arrays carved as `4 * n` bytes, a form the stride4 pattern doesn't
   match; the same in the level progress splines and the static mask pickups, and ButtonWall's `NUHSPECIAL`s as
   `n * 0xc`. The element's size.

After these the loader thread runs `LevelManager::Initialise` to its end for the front end (`frontend_hub`: the
puzzles, shootables, context cameras, checkpoints, progress, context movement, the light set) and stops in
`ButtonWall::Init` (frontend.cpp), building the unlock room: the special it centres on came from
`FindSpecialObj` (nuspecial.c), which walks the scene's display list. The display scene is the part of the scene
file the loader still reads in place (step 7c), so its 0xd0-byte `NUSPECIALOBJECT` records are walked at x86_64's
size and the special's pointer is the file's bytes (0x584c4269584c425a). That is where this attempt stops. (Step 9a
found otherwise: no scene has a display scene; the special was overwritten through a raw offset.)

- Next for x86_64: the display scene by a converting loader (step 6c's table: `NUDISPLAYSCENE` and the eight record
  kinds under it, with the `NUSPECIALOBJECT`s the front end needs first), then the rest of the front end's path.
  The same classes are still in the source and will show on the way: field addresses at cl's offsets (scan64
  rawaddr-port, 78 lines: the creature's AI object at `+ 0x28`/`+ 0xa8`, the player's creature at `+ 0x10`, its
  target at `+ 0x890`), typed reads from `char *` globals at cl's offsets (`DAT_006c89f4 + 0x68`, `DAT_00648c40 +
  0x40`), and the budgets (3.5).

**Step 8c, the shader compiler's arenas measured** (s64i, 2026-12-27; the maintainer's decision of that day). Step
7d doubled the three child arenas (`BH_ARENA`) as an upper bound. A temporary build (not committed) noted each
arena's top after every bump (`operator new` over the arena, the string copies, the child carves) and printed the
peaks at each `CompileEffect`, on both targets, over the same boot (to the x86_64 build's stop in step 8b) and on
i686 also over the hub1 replay (which stayed `IDENTICAL`). Peaks in bytes:

| arena | holds | cl's size | i686 peak | x86_64 peak | ratio | x86_64 size now |
|---|---|---:|---:|---:|---:|---:|
| the compiler's `stack` (it owns its source) | the parsed shader source | 0x25800 (153,600) | 148,920 | 205,748 | 1.382 | 0x34000 (212,992) |
| the dictionary's `arena_b` | its variables and definitions | 0x2800 (10,240) | 9,859 | 12,675 | 1.286 | 0x3400 (13,312) |
| the dictionary's `arena_a` | one compile's expansion (reset by each `CompileEffect`) | 0x3000 (12,288) | 7,659 | 10,143 | 1.38 | 0x4400 (17,408) |

The stack and `arena_b` fill before the first compile ends and never grow after it (85 compiles in the boot, 96 in
hub1), so their peaks are the same in every run; `arena_a`'s depends on the shader. The two builds compile the
materials in a different order after the first four (the loader thread), so `arena_a`'s ratio is taken from those
four, 1.379 to 1.382 each; its x86_64 peak is from a different set of 75 compiles. Each x86_64 size is cl's size
times the arena's ratio, rounded up to 1 KB: the original's own headroom over its i686 peak (3.1% for the stack,
3.9% for `arena_b`, 60% for `arena_a` over these shaders) carried over. A run with the new sizes reaches step 8b's
stop with the same peaks. The stack of a compiler that doesn't own its source (0x14000) is never built in these runs
and stays at twice cl's. The three arenas now take 243,712 bytes of the game's buffer on x86_64, against 352,256
with the doubling and 176,128 on i686.

**Step 8d, typed member access in place of the offset maps** (typed1, 2026-12-27; the maintainer's two decisions of
that day, [decisions.md](decisions.md)). Step 8b's `CAM_AT`, `GAI_AT` and `LEVED_AT` found a field at run time, on
x86_64 only; the call sites now name the members, and the maps are gone:

- The camera (`DAT_0063a2cc`): `InterestMtx2D`, `CamDrawMtx`, `OldCamDrawMtx`, `Enabled`, `IsColliding` in pickup.cpp,
  GenWeapon.cpp, target.cpp, debug.cpp, main.cpp and download.cpp, in every build (cl's code the same); camera.h
  checks the two matrices that had no check (0xd0, 0x150).
- The game AI (`DAT_0064dc80`): `aisys` (0x10) and `aimessagesys` (0x1564) by name in nine files (six of them now
  include gameai.h, on a blank line). In the port builds `GameAI`'s eight script processors and packets are
  `AISCRIPTPROCESS[8]` and `AIPACKET[8]`, not cl's char arrays (which fit i686 only).
- `Creature` holds the real `APIOBJECT` at 0x28 and `AIPACKET` at 0xa8 in the port builds, as the PS2 does. The two
  and the three types inside them move from aisys.h to ai/aisys/aiobj.h, which C and C++ both include. Each block is a
  union of the type and cl's flat names for its fields (`ApiOwner`, `ai_aiscript`, `ai_x1b9` ...), placed by
  `__builtin_offsetof` on the type's own fields (as `TerrCharMem`'s view in step 4j), so on x86_64 they move with
  the type: `APIOBJECT` 0x80 to 0xa0 and `AIPACKET` 0x1f8 to 0x2a8 bytes. `CREATURE_APIOBJ` and `CREATURE_AI` give
  `&cr->apiobj` and `&cr->ai`, and are cl's `(char *)cr + 0x28` and `+ 0xa8` under cl, whose layout doesn't change.
  Port-only checks hold every placed name at cl's offset on i686, with `apiobj`, `ai` and `AiLocatorMem` (0x2a0).
- The level editor's scene, which lev.cpp sets: lev.cpp can't include edcontrol.h (lev.h's `MemoryBuffer` and
  `CStack` are not edbase.h's), so gamesys.h's `GS_LEVED_SCENE` is edcontrol.cpp's `&theLevelEditor.Scene` in the
  port builds; edcontrol.h checks `Scene` at 0x60.
- The rest of rawaddr: the player's creature (`+ 0x10`, player.h's `FPSPLAYER_CREATURE`), its `Target` (`+ 0x890`),
  the bosses' `Opponent + 0x3c` (`ApiPos`), `WasMagnetisedMtx`, `TargetMtx`, `AIMESSAGE`'s `val`, `RtlDataMem`, the
  front end's `PlayGround` and `ForceCameraMtx`, a background request's `wkspace`, the credits' `CameraMtx`
  (`DAT_00648c40`). gamesys.cpp now includes lev.h, so `GS_LEV_*` name the level data's fields in every build (lev.cpp's
  accessors went). The terrain's platforms (`DAT_006c89f4 + 0x68`, records of 0x6c, the instance at 0x4a) are the
  PS2's `TERRSET` and `TERRPLATTYPE` (orig/ps2proto), declared as far as the platform's instance in gameai.h with
  checks of cl's offsets (`TERR_PLAT_INSTANCE`).

Where the member would change cl's code, cl keeps its own text behind `#ifdef __clang__`: `FPSPLAYER_CREATURE` (a
`static_cast` to the base tests the pointer for null under cl, and four functions dropped: CreatureManager::Process,
LevelManager::PuzzleSegmentInProgress, Action_StrafeAttack, Action_RoodakaMove), and, by design, the macros whose
member cl can't see or whose text has two operand orders: `CREATURE_APIOBJ`/`CREATURE_AI`, `GS_LEVED_SCENE`,
`EDSHOOTABLE_POS`, `CHARATTRIB_WEAPON_AT`/`_DL` (the last two were keyed on the pointer's size, now on `__clang__`)
and `TERR_PLAT_INSTANCE`. With `Creature`'s two blocks, `GameAI`'s arrays and aicreat.h's partial AI types, three
layout branches are port-only as well.

The MSVC exe's `.text` and `.data` stay byte-identical (exact 6293 at each step). On i686, 581 of the 590 objects
are the same; nine differ in equivalent code: creature.cpp (register choice), gameai.cpp (`CheckAIArea`'s two zero
stores in the other order: `GameAI` is 8-aligned with typed `AIPACKET`s), lev.cpp and levelmgr.cpp (the
accessors' calls), edcontrol.cpp and editor.cpp (the accessors), profile.cpp (`MemStateFixUpWeapon`'s loop
unrolled), download.cpp and gamesys.cpp (register and stack-slot choice). hub1, pad1 and whub2 stay `IDENTICAL`.

- Next for x86_64, measured the same way: three more of `Creature`'s char blocks are smaller than their type there,
  `Target` (0x60; `TargetInfo` is 0x58 on i686, 0x90 on x86_64), `AiLocatorMem` (0x3c; `AILOCATOR` 0x48) and
  `RtlDataMem` (0x144; `RTLDATA` 0x178), so each wants the type itself in the port builds, as `apiobj` and `ai`
  (step 8e). rawaddr-port's 10 lines are nu2api's: debris_pc.c's `uv1deb` after its header, nuhgobj.c's `NUPRIMPC` carves,
  nurndritem.cpp's and d3dCalls.cpp's `unknown_1c`/`unknown_34` runs and nushaderobject_pc.cpp's material
  parameters (`mtl + 0x198` to `+ 0x1b0`), in the renderer and the loaders.
**Step 9a, the display scene: none in the data** (s64j, 2026-12-27). The maintainer's decision of that day gave the
display scene (`NUDISPLAYSCENE` and the record kinds under it, 6c's table) a converting loader on every port target,
on step 8b's reading of the x86_64 stop in `ButtonWall::Init`. What the data and the game say:

- No file in bionicle.dat has a display scene. A search of the whole dat (831 MB, 5,618 files, none packed) finds no
  `DISP` tag anywhere; 6c's survey of the 251 scenes lists none; the objects' display scene (a version after NU20) is
  in none of the 190 objects (5g).
- Under gdb the x86_64 front end's four scenes each have `display_list` NULL after `NuGScnLoadFix`, and no
  `NuSpecialFind` call meets a scene with a display list, so `FindSpecialObj` never runs.
- `ButtonWall::Init`'s special came from `FrontEnd::AllObj`, which lev.cpp's unlock commands overwrite: `xUnlockBonus`,
  `xUnlockMask` and `xUnlockAchieve` (the configuration's unlock block, `cfgtab_UnlockBonus`) store their names and
  strings at cl's offsets into the front end, `*(char **)((char *)DAT_0064dc44 + index * 20 + 0x3ac0)` for the
  achievements' table (`UnlockableAchieveData`, 0x3abc on i686), which on x86_64 lies over `AllObj`. A watchpoint on
  `AllObj[2].special_obj` caught `xUnlockAchieve`'s store; the "special" 0x584c4599584c458a is two halves of string
  addresses (step 8b saw 0x584c4269584c425a). A raw offset, the class unit typed1 converts (3.2); scan64 doesn't list
  these lines (its patterns don't match `+ index * 20 + 0x..`), nor gamesys.cpp's `CHARWALL` (`+ 0x1e08`).

So no display scene is converted: there is nothing to convert or to check against. The port builds make the case
explicit instead (port/loaders/scene.c):

- nugscn.c's DISP case takes the block through `GSCN_DISP` (cl: `NuMemFileAddr`, unchanged): `bh_gscn_disp` counts it,
  and where pointers are 4 bytes leaves it to the original's `FixDisplayScene` in place (there the file's layout is
  the structs'), with a line on stderr; where they are 8 it stops with a line on stderr, since cl's layout can't be
  read in place there. An object's display scene (ghg.c) goes the same way (`bh_display_scene_in_place`).
- The check: the S line says `disp N in-place` for a scene with display scenes, and `bh_gscn_check_load` counts DISP
  blocks too, so `BH_DAT_CHECK_LOAD=nup` names every scene that has one. Over bionicle.dat: 251 scenes `OK`, none
  with `disp`.
- Whether to write the converter anyway, for data the game doesn't ship (it could be checked only against made-up
  blocks), is the maintainer's (docs/decisions.md, open).

**Step 9b, the x86_64 boot from `ButtonWall::Init`** (s64j, 2026-12-27). Run by run under gdb on a private Xvfb (step
8's recipe) and, for the heap corruption, an AddressSanitizer build. The raw offsets are the class unit typed1
converts (3.2): they were worked around in a scratch build only, to see further, and are left in the source, but for
the material's, which the integrator gave this unit once typed1 had merged:

1. `ButtonWall::Init` (step 8b's stop): lev.cpp's `xUnlockBonus`, `xUnlockMask` and `xUnlockAchieve` store into the
   front end's unlock tables at cl's offsets (`(char *)DAT_0064dc44 + index * 20 + 0x3ac0`; `UnlockableCharData` at
   0x301c, `UnlockableMaskData` at 0x32ec, `UnlockableAchieveData` at 0x3abc on i686), which on x86_64 lie over
   `AllObj` (step 9a). **Left** (a raw offset); the scratch build reads them by member.
2. `DebFreeAllChunksInstantly` (debris.c), from `PlayLevel`'s reset once the front end has loaded: `debtab` entries
   made of a chunk's floats (0x40c0000040a00000). `DebrisSetup2` carved its arrays with cl's sizes (0x58 for two
   `DEBRIS_CHUNK_CONTROL`s a chunk, 8 for two pointers, 100 for a `particlechunkrendertype`, 0x2f0 for a
   `debkeydatatype`, 0x420 for a `debinftype`) and `DebrisTrashableSetup` cleared them so, so each array ran into the
   next. **Fixed:** the element's size (the same constants under cl); the null effect type, cl's 0x420 bytes read as
   a `debinftype`, is copied field by field around `DmaDebTypePointer` where pointers are 8 bytes (debris.h's
   `DEBRIS_NULLEFFECTTYPE`, with a check of the x86_64 offsets).
3. `PCShaderSetMaterialParameters` (nushaderobject_pc.cpp), at the first picture-in-picture render: `MTL_TEX(0x104)`.
   The PC material's shader fields are read at cl's offsets through macros, `MTL_F`, `MTL_I` and `MTL_U` (47 lines),
   creaturemgr.cpp's `MTL_I`, effectsmgr.cpp's `MTL_INT` and `MTL_FLOAT`, and nurndr.c:760's `[0xfc]`: on x86_64
   `NUMTL`'s fields from `power` (0x60) are 40 bytes further on, 44 from `alpha` (0x74, after `anim_textures`) and 48
   from `desc_1c0` (0x1c0, after `shader`). scan64 lists only nurndr.c's two lines and the four `mtl + 0x198`-style
   ones: its patterns don't see a macro's uses. **Fixed** in nu2api: numtl.h's `NUMTL_AT(off)`, cl's offset (the
   identity where pointers are 4 bytes) or the same field's offset in this layout (`offsetof` of `power`, `alpha` or
   `desc_1c0` plus the distance from it), in the three macros, nushaderobject_pc.cpp's five direct reads and nurndr.c's
   (scan64 rawaddr-port 78 to 74, rawoff-port 13 to 11). **Left:** creaturemgr.cpp's `MTL_I` and effectsmgr.cpp's
   `MTL_INT` and `MTL_FLOAT` (src/game; they can take `NUMTL_AT`); the scratch build shifts them.
4. `munmap_chunk(): invalid pointer` in DXVK's command thread, or a crash in `malloc`, in three of four runs (in the
   front end or at its exit): a heap overrun. The ASan build (`-fsanitize=address -fsanitize-recover=address`) found
   the writer: `NuRndrGScnObjClipFlag` writing render items past `nurndr_items`' end, and `PCSelectEffect` reading
   them. The eight pools are declared under `__clang__` with the original's extents in bytes (3.5's pool bullet):
   0x4000 render items of 56 bytes, 11,468 of x86_64's 80, and the code takes 0x4000 from the top. **Fixed:**
   tools/pools.py's header gives each pool's element count in the original too (`BH_POOL_COUNT_<name>`, the extent
   over cl's element size) and `BH_POOL(name, type)`, the declared length: the extent over the element's size where
   pointers are 4 bytes, as before, the count where they are 8. `nurndr_items` (0x4000), `nurndr_itemdata` (0x4001)
   and `debris_batches` (0x200) are the ones whose element grows; `nurndr_dwa_pool` is indexed in bytes and its
   records are cl-sized (0x208 each), so its extent stands.
   ASan's other reports in that run are reads, in code the i686 build shares (not checked there):
   `PCBuildResolutionList` reads `modes[-1]` when no 640x480 mode is listed, `AddASTDefinition` reads
   `shader_type_order` (11 entries) at a node's type of 14, `CreatureSounds::AttachSounds` copies `NumSounds * 4`
   bytes of an array of shorts (the original's code: it reads past `CreatureSFX`), and Wine's d3dx box filter
   (port/bhdx9/wine) reads past a decompressed block.

After these the scratch build (1 and 3's src/game lines worked around) runs the front end without a crash for as long
as it was run (205 and 215 s; 480 s under gdb before the pools were fixed): the logo, the intro,
`LoadLevel(frontend_hub)`, the title with its music, then the attract loop's intro again. The title draws black,
though the movies show, so tools/smoke_linux.py's boot never sees it and the route to the hub wasn't run. DXVK's HUD
(`DXVK_HUD=drawcalls,submissions`, drawn into the screenshots) counts 319 draw calls a frame in 7 render passes at the
title: the game draws, and nothing it draws shows. One run of two still ended with `munmap_chunk(): invalid pointer`
at its shutdown, after the quit.

- Next for x86_64: member access for the unlock tables (1) and `NUMTL_AT` in creaturemgr.cpp and effectsmgr.cpp (3),
  neither in scan64's lists; then why the title's 319 draws show nothing (its scene and its GUI both: the shader
  constants, the vertex data or other reads at cl's offsets on the render path); the heap error at shutdown; then
  New Game to the hub (section 5, item 7).

**Step 8e, the rest of `Creature`'s blocks as their types** (typed2, 2026-12-27; step 8d's decisions). In the
port builds each char array below is the type it holds, as `apiobj` and `ai` are; cl keeps its arrays and its
layout. On i686 each type is at cl's offset and as big as cl's block (`TargetInfo`'s 0x58 and the 8 bytes of
alignment before what follows make cl's 0x60), which port-only checks hold. One macro per block gives its
address: the member in the port builds, cl's cast of the array under cl.

| block | at (cl) | cl's bytes | type | i686 | x86_64 | the address |
|---|---:|---:|---|---:|---:|---|
| `Creature::Target` (the player's at 0x890) | 0x880 | 0x60 | `TargetInfo` | 0x58 | 0x90 | `CREATURE_TARGET(cr)` |
| `HITTARGET::Target` | 0x80 | 0x60 | `TargetInfo` | 0x58 | 0x90 | `HITTARGET_TARGET(h)` |
| `Creature::AiLocatorMem` | 0x2a0 | 0x3c | `AILOCATOR` | 0x3c | 0x48 | `CREATURE_LOCATOR(cr)` |
| `Creature::OpponentLastSeenLocatorMem` | 0xde8 | 0x3c | `AILOCATOR` | 0x3c | 0x48 | `CREATURE_LASTSEEN(cr)` |
| `Creature::RtlDataMem` | 0x2e0 | 0x144 | `RTLDATA` | 0x144 | 0x178 | `CREATURE_RTL(cr)` |
| aicreat.h's `AICREATURE::pathinfo` | 0x30 | 0x18 | `AIPATHINFO` | 0x18 | 0x20 | the member |

With them `Creature` is 0xf40 bytes on i686 and 0x1170 on x86_64, `FPSPlayer` 0x1fc0 and 0x2300 (its `Target` at
0x890 and 0xa30), `HITTARGET` 0xe0 and 0x120, and aicreat.h's partial `AICREATURE` 0xa4 and 0xc0, aisys.h's sizes
on both (it was 0xb8 on x86_64, and creature.cpp and creaturemgr.cpp index `aisys->creatures` with it).

- creature.h includes shootable.h (`TargetInfo`) and rtl/rtl.h in the port builds, as player.h does.
  `AILOCATOR` moves from aisys.h to ai/aisys/aiobj.h in every build; aicreat.h's partial `AILOCATOR` (its
  `pathinfo` a char array) is cl's only, and aicreat.h includes aiobj.h at its top in the port builds.
- About 90 sites in ten files take the macros (creature.cpp, creaturemgr.cpp, creature_roodaka.cpp, cutscn.cpp,
  gameaiscript.cpp, GenWeapon.cpp, levelmgr.cpp, player.cpp, WeaponArc.cpp, WeaponManager.cpp);
  `CREATURE_LOCATOR` and `CREATURE_LASTSEEN` were gameaiscript.cpp's.
- Reads that went around the blocks: `Creature::TargetDamage` compares its aggressor with
  `CREATURE_TARGET(DAT_00652cbc)`, not `(char *)DAT_00652cbc + 0x890` (every build; cl's code the same), and
  `FrontEnd::Process` reads the fire target's `Creature` bit and `DamageFnDataParent`, and that creature's `Set`,
  position and `RadiusOffset.y`, by member in the port builds, where cl keeps `Target[0x24] & 8`, `+ 0x40`,
  `+ 0x430` and `+ 0x6d0` to `+ 0x734` on a `char *` (scan64 counts none of these: a `char *` plus an offset,
  no cast).
- Where the member's form differs from cl's text, cl keeps its own behind `#ifdef __clang__`, by design (cl's
  member is the char array): creaturemgr.cpp's `CREATURE_TARGET_FLAG` (`AbilityTarget`; cl's `& 0x200` of the
  word at 0x24), `Creature::ChooseOpponent`'s copy of the opponent's path info (the `AIPATHINFO` member; cl's
  `PATHINFO24` copy), `Creature::ResetAICreature`'s two path infos (`&respawn_locator->pathinfo`,
  `&aicreat->pathinfo`; cl's casts) and `FrontEnd::Process`'s three. No seam was needed to keep cl's code:
  the one typed form cl compiles (`TargetDamage`'s) gives it the same bytes.

The MSVC exe's `.text` and `.data` stay byte-identical (exact 6293 at each of the four steps; syntax64 39). On
i686 all 590 objects are the same as before, code and data (each type is where cl's block was, at its size,
and clang compiles the bit-field tests as the byte and word tests they were), so the exe's `.text`, `.rodata`
and `.data` are too; hub1, pad1 and whub2 stay `IDENTICAL` and smoke_linux passes. The x86_64 build compiles and
links at each step, and the clang-cl exe (which takes the port's side of every seam) passes the Wine smoke.

- Probed the same way (each block's size on i686 and x86_64 against its type's): no other char array of
  `Creature`, `FPSPlayer`, `HITTARGET`, `TargetManager` or the weapons holds a known type; `FPSPlayer`'s
  `pad_f50` (0x190 bytes after its `Creature`) and `pad_1120` (0x40) hold nothing named yet, and the rest are
  alignment. aicreat.h's other partial AI types keep cl's layout and are wrong on x86_64: `AISYS_s`
  (`aipathsys`, `ncreatures`, `creatures` behind a 0xc-byte pad, at 0x10, 0x18, 0x20 there where aisys.h's are
  at 0x18, 0x20, 0x28; `done_reset` behind a 0x1362-byte pad), `AIPATHNODE_s` (`miny`, `maxy`, `appflags` at 0x18, 0x20, 0x29
  behind a pad, 0x1c, 0x24, 0x2d there, and 0x58 bytes where aisys.h's is 0x70: creature.cpp indexes `nodes[]`
  with it), and creaturemgr.cpp's `LOSPATHNODE` (`p` at 4 where aisys.h's `AIPATHNODE` has it at 8, the same
  0x58). `AIPATHCNX_s` (0x2c; aisys.h's is 0x24 on i686 too) is only read through a pointer. They want aisys.h's
  types in the game files, or more of them in aiobj.h: the next step for the AI on x86_64 (done in step 9f).

**Step 9c, member access for what scan64 missed, and the material by member** (typed3, 2026-12-27; the maintainer's
decision of that day: typed member access in place of offset maps, `NUMTL_AT` included, so that a wrong field is a
compile error and the layout follows the struct on both pointer sizes). Step 9b's items 1 and 3, and the like:

1. lev.cpp's `xUnlockBonus`, `xUnlockMask` and `xUnlockAchieve` store through `((FrontEnd *)DAT_0064dc44)->`
   `UnlockableCharData[index]` (`Ability[i]`, `Name`, `DescString`, `StatsString`, `ImagePath`),
   `UnlockableMaskData[index]` and `UnlockableAchieveData[index]`. frontend.h checks cl's offsets (`AllObj` 0x2f04,
   the three tables 0x301c, 0x32ec and 0x3abc, `UNLOCKBONUSDATA` 20 bytes with `Ability` at 0x10).
2. The rest of src/game's `char *` arithmetic with constants, by member, each with a check of cl's offset where
   pointers are 4 bytes. In gamesys.cpp, `CHARWALL` is the character wall's `CurrentCData`
   (`FrontEnd::UnlockRoom.CharWall`, cl's `+ 0x1e08`) with the `creaturedata_s` fields it reads. The sort alphas are
   `LevelManager::DayNight.Alpha`, `WINDOW_ACTIVE` is `GUIWindow::active`, and `DAT_0064dc44[2]` is
   `FrontEnd::MainHub`. In levelmgr.cpp, the fade's front end is a `FrontEnd`, the cutscene camera goes through
   `instNUGCUTSCENE`, and the context's targets are `TARGETHOLDER`s. `FindSplineGrowables` reads an `EdBSpline`:
   `EdKnot`, `EdPnt` and `EdBSpline` move to edlevel/edsplinedata.h, apart from the editor, which levelmgr.cpp can't
   include. Also by member: GuiGame.cpp's credits (`Credits`) and mask blips (`FPSPlayer::CharacterDeathTime`);
   frontend.cpp's `CurrentContextMoveArea`; its `CONTEXTVIEW` and `PLAYERVIEW` by their types (`CONTEXTMOVEDATA`,
   `FPSPlayer::InsideContext` and `ForcedVelocityScale`); WeaponManager.cpp's recoil (the creature's terrain
   character); cutscn.cpp's `m_LevelCompleteMsg` and `CharDef->obj`; creature_brutaka.cpp's player creature; and
   gameai.cpp's `ApiId`. download.cpp's `+ 0x2e4c` was typed1's (`PlayGround`). typed2 covers `FrontEnd::Process`'s
   target and creature.
3. The material. `NUMTL`'s copy of its shader description used to be ints. It is now the description's parts by
   type:
   - `desc`, an `NUSHADERMTLDESCHEAD`: the description's first 0x100 bytes, ints, floats and bytes only, so the same
     on both pointer sizes. The fields cl reads by offset are named from the shader parameter each one feeds
     (`layer_tex[4]`, `layer_diffuse[4]`, `layer_alpha[4]`, `layer_k_diffuse[4]`, the three layers' combine bytes,
     `specular_tex` to `vtf_normal_tex`, the colours, the specular, surface, environment, Fresnel and refraction
     factors, `layer_tid`, `layer_uv`; 0xa0 to 0xcf keep `unknown_` names);
   - `shader_flags` and `shader`;
   - `anim`, the layers' `NUSHADERLAYERANIM`s (before, `desc_1c0`).

   `NUSHADERMTLDESC` begins with the same fields (numtl.h's `NUSHADERMTLDESC_HEAD`), and its `unknown_104` is a
   `bh_intptr_t`, like `NUMTL.shader`. Where pointers are 8 bytes, `desc` is 8-aligned (`NUMTL_DESC_ALIGN`), so the
   four parts lie where the description's fields do. `MTLDESC(mtl)`, the description whole, is then right on both
   pointer sizes: it is what `NuShaderMtlDescInit`, `NuMtlSetShaderDescPS`'s copy and `NuPCShaderCreate` take.
   numtl.h checks this in the clang builds, and cl's offsets. Before, on x86_64, the description in a `NUMTL` was
   4 bytes off the description's own layout past its head. A whole copy wrote `shader` from the wrong bytes, and
   `NuMtlAnimate` read the layers' animation 4 bytes off. `NUMTL` is now 592 bytes on x86_64 (584 before:
   scene.c's `X64_MTL`), and ghg.c's `bh_mtl_from_file` copies the description's part on its own.
   These users now go by member:
   - nushaderobject_pc.cpp: `MTL_F`, `MTL_I`, `MTL_U` and the five direct reads, `mtl + 0x198` to `+ 0x1b0`,
     are gone; `MTL_TEX` takes the field;
   - nurndr.c's combine bytes and flags;
   - creaturemgr.cpp's `MTL_I`, effectsmgr.cpp's `MTL_INT` and `MTL_FLOAT`, and creature.cpp's glass colour;
   - the other `desc[0]` and `desc[0x1f]` readers (nugscn.c, nuhgobj.c, nurndritem.cpp, ghg.c), and nurndritem.cpp's
     `special_id` (`+ 0x9e`, which moves on x86_64);
   - shaderSemantics.cpp's combine bytes, and the description's old `unknown_` names in nuqfnt.c, nustream.c,
     numtl.c, nutexanm.c, shaderSemantics.cpp, shader_compiler.cpp and nushaderkey.cpp.

   `NUMTL_AT` is gone. The shader compiler's and the shader key's `DESC_*` macros still read the description by
   offset. Every offset they read is in the head, below 0x100, so they are right on both pointer sizes as they are.
4. tools/scan64.py now finds the forms it missed:
   - an index term: `*(T *)((char *)p + i * 20 + 0x3ac0)`, `(char *)p + 0x113c + t * 4`;
   - a `char *` variable plus a constant, read as another type: `*(int *)(fe + 8)`, `cp[0x24]`;
   - an `int *` placeholder indexed by a constant: `DAT_0064dc44[2]`;
   - `(char *)p + 0x890` on its own;
   - the macros whose body is any of these, object-like or with more parameters (rawoff-macro-port, and
     rawoff-macro-use-port for those the clang builds define);
   - `rawview`: structs whose first member is a pad, views of another type at raw offsets.

   tools/scan64_test.py holds its cases (42).

The MSVC exe's `.text` and `.data` stay byte-identical at each of the three source commits (exact 6293, syntax64
39). No `#ifdef __clang__` seam was needed: every member form gives cl its own bytes. On i686 (each commit's
objects against the one before):
- commit 1: no object differs;
- commit 2: two differ, in equivalent code. In gamesys.o, `GameSystem::Process` tests `GUIWindow::active` by a
  16-bit load. In levelmgr.o, `ProcessFaceOn3D` tests `cameras` once instead of twice and adds the duplicated
  player-camera block's terms in the other order, and `FindSplineGrowables` folds an add out of three loads;
- commit 3: two of the port's loaders differ (591 objects with typed2). ghg.o's `bh_mtl_from_file` copies the
  0x148 bytes in two `memcpy`s of 0x44 and 0x104, which are contiguous there: the same bytes to the same place.
  The line numbers `BAD` passes to `ghg_bad`'s message move 2 lines on. scene.o's `gscn_alloc` gets the x86_64 size
  0x250 instead of 0x248, which its 16-byte rounding makes the same 0x250.

hub1, pad1 and whub2 stay `IDENTICAL` with `BH_DAT_CHECK`, and smoke_linux passes. The x86_64 build compiles and
links at each step; a 150-second run of it plays the opening movies without a crash (the title is later). The
clang-cl exe passes the Wine smoke.

scan64 with the new patterns (old patterns on main before this step, then new patterns on main, then after this
step with typed2 merged):

| kind | main, old | main, new | after |
|---|---:|---:|---:|
| rawoff-port | 11 | 82 | 29 |
| rawaddr-port | 6 | 15 | 10 |
| rawoff-macro-port | - | 17 | 7 |
| rawoff-macro-use-port | - | 173 | 48 |
| rawview-port | - | 16 | 14 |

What is left in the port builds:
- rawoff-port 29: nuanim.c's packed curves (9) and edspline.cpp's spline count (2), which are file data;
  shader_compiler.cpp's bytes of the description's head (13; the UV sets at 0xaa to 0xae, the combine and bitangent
  bytes); apiinput.cpp's mouse bytes (3); creature.cpp's `ai_group + 0xc + j * 4` and creaturemgr.cpp's
  `PLAYER_IN_AREA` (`AIAREA + 0x30`).
- rawoff-macro-port 7: download.cpp's `CD_LOADTYPE`, gamesys.cpp's `GAMEPAD_FLAGS` (a pointer-free prefix of
  0x3c bytes), and the shader compiler's and the shader key's `DESC_*`.
- rawview-port 14: aicreat.h's partial AI types, creature.cpp's and creaturemgr.cpp's views of the path system,
  gameai.cpp's of the editor's locators and creatures, gamesys.cpp's of the cutscene lists, and nulight.h's.

The AI's (creaturemgr.cpp's `AIEDITOR_ACTIVE` too, `aieditor + 0x24c74`) want aisys.h's types in the game files
(step 8e's last bullet). Step 9f did these, the shader compiler's reads, `CD_LOADTYPE` and `GAMEPAD_FLAGS`.

**Step 9d, the display scene's converter** (s64k, 2026-12-27). The maintainer's decision of that day
(docs/decisions.md): the converter is written anyway, for mods, and tested against made-up blocks, since no shipped
file has a display scene (step 9a). port/loaders/scene.c's `bh_disp_convert` replaces step 9a's in-place case and
its 8-byte stop: nugscn.c's DISP case (`GSCN_DISP`) and an object's display scene (ghg.c) take the display scene
through it on every port target, i686 included, and the original's `FixDisplayScene` then runs on what it returns.

- What it converts: each record `FixDisplayScene` walks (or `NuDisplaySceneAdd` after it), a kind of its own in the
  check, with cl's i686 size and x86_64's: `ds` (`NUDISPLAYSCENE`, 0x90, 264), `item` (`NUDISPLAYLISTITEM`, 0x10, 24;
  every item up to the 0x8e that ends them, or `nitems` if that is more), `clipobj` (`NUCLIPOBJECT`, 0xc, 24),
  `specobj` (`NUSPECIALOBJECT`, 0xd0, 240), `sortpri` (`NUSORTPRI`, 0x24, 72, and the single items its first and
  last point to), `dlistp` (the array of pointers to the materials' lists), `dlist` (`NUDISPLAYLIST`, 0x44, 112),
  `rstate` (`NURNDRSTATE`, 0x34, 64), `gstate` (`NUGLOBALRNDRSTATE`, 0x198, 472), `gcall` (`NUGEOMCALLPC`, 0x38, 64),
  `dlset` (`NUGEOMDLSET`, 0x10, 32) and `dlsetp` (its array of pointers), with the geometry, primitives, face-ons and
  materials the items reach as the scene kinds `geom`, `prim`, `faceon` and `mtl` (a material item to one of the
  scene's or object's materials takes that material's converted struct; one to the display scene's own data, a
  material of its own). What has no pointer stays where the file has it, as for the other kinds: the name, the
  index, flag and float arrays (`mtl_used`, `clip_used`, the visibility flags, which the game writes at run time,
  as the original does), the face-ons' arrays, the blend data.
- How: two passes over the file. The first finds the records as `FixDisplayScene`'s walk does, each once (a geometry
  two calls share is one record); the second fills each struct of the port's own with the file's fields, and each
  pointer field that `FixDisplayScene` fixes up with the same kind of value the file has there, an offset from the
  field (`FIXUP`; for a walked item's next, from the item), but measured in the port's layout: the converted
  target's address less the converted field's (a target that isn't a converted record, the file's own address).
  `FixDisplayScene` itself, cl's code, then turns those offsets into the same pointers as on the file, in its own
  order of steps (`NuMtlUpdate`, the geometry's materials, the materials' lists, `NuDisplaySceneAdd`). A geometry's
  primitive and set are converted only where its flags say `FixDisplayGeomCall` fixes them up (bit 0 clear). A
  pointer into a record past its start (none in the made-up scenes; the layouts put the fields elsewhere where
  pointers are 8 bytes) takes the record's start there, with a line on stderr. The file is not written.
- The check (`BH_DAT_CHECK`, i686): each converted record is compared with the original's in-place fix-up of the
  file's copy (scene.c's `disp_reloc`, a mirror of `FixDisplayScene`'s `FIXUP`s and of what `NuDisplaySceneAdd`
  writes into the records), a pointer matching when it points to the same place, and the S line counts the kinds
  and the display scenes (`disp N`; step 9a's `in-place` is gone). The fields the original's own lists write
  (`NUSORTPRI`'s global next, a display scene's bounds and materials taken from the caller, a special's animation)
  are left out of the comparison, as for the other kinds.
- The test, tools/dispscene.py (no game data; section 7): tools/dispscene/dispscene.c builds two scenes in memory
  in cl's layout, an `MS00` block and a `DISP` block with every kind above (a material item to the scene's
  materials and one to its own, a shared geometry, a geometry with a fixed-up and one with a file set, a face-on,
  items past the end marker), and one with an empty item list, and is linked with nugscn.c, nudlist.c,
  nudlist_pc.c, nurndrstat.c, scene.c and ghg.c (each compiled with the build's own command). It checks each scene
  twice under `BH_DAT_CHECK` (against scene.c's mirror and against the original's `FixDisplayScene` run in place on
  the copy): 4 S lines `OK`, every kind counted; dumps each record's fields (a pointer as the record it points to)
  for the i686 converted scene, the original's in-place fix-up of the file itself and the x86_64 converted scene
  (built with build-linux64's commands, if configured): the three the same, 46 records; and changes one converted
  field (`BH_DISPSCENE_BREAK=1`) to see the check fail. `DISPSCENE PASS`.
- Over bionicle.dat nothing changes: `BH_DAT_CHECK_LOAD=bsa,rtl,cu2,hgp,nup` 0 `FAIL` (251 scenes, none with `disp`),
  and hub1, pad1 and whub2 replay `IDENTICAL` with `BH_DAT_CHECK` on, 0 `FAIL`.
- `NUGEOMCALLPC` moved to nugscn.h for scene.c, under `__clang__`: in cl's build a type more in that header changes
  the code of a file that includes it (vfx_ed.c's `EffectsEdDrawTimeline`, two loads swapped; the gate caught it),
  so cl's build keeps it in nugscn.c.

**Step 9e, the out-of-bounds reads** (s64k, 2026-12-27). The four reads of step 9b's ASan run, fixed at their causes
in the port builds (the maintainer's decision of that day), each documented in [linux.md](linux.md) 1.29 as an
undefined-behaviour fix; then an AddressSanitizer build of the i686 Linux build over the smoke route and the three
replays (section 7's recipe; the pinned nixpkgs' i386 compiler-rt, its shared runtime). Before the fixes its boot
reports the first two (on i686 too the display lists no mode, and the hook type reads past the table); with them, over
the three replays played to their ends and the smoke route, one place more, the original's unchecked vertex-buffer
lock in `NuRndrFlushPrims`, seen once off the recording (listed in linux.md 1.29; checked since step 9g). The ASan
build leaves each recording in the player's position (taken then for an uninitialised read its layout decides; a
square root, step 9g); the Linux build replays them identically.

**Step 9f, the AI's types in the game files, the description's head by member, and the raw-offset ratchet**
(typed4, 2026-12-27; the maintainer's decisions of that day: typed member access everywhere, the shader compiler's
description reads as members with a bits cast where the key takes a float's bits, and scan64's raw-offset kinds in
the merge ratchet).

1. **The ratchet.** `tools/scan64.py --check` against `tools/scan64-baseline.tsv` (section 5, "The raw-offset
   ratchet"), run by `tools/workspace.py merge` after syntax64's check, and by `tools/verify_merge.py` after
   every merge to main (the maintainer's decision of 2026-12-27); tools/scan64_test.py has its cases.
2. **The AI system's types.** aisys.h's `AISYS_s`, `AICREATURE_s`, the path system (`AIPATHSYS_s`, `AIPATH_s`,
   `AIPATHNODE_s`, `AIPATHCNX_s`), `AIAREA_s`, `AIGROUP_s` with its `AIROW_s`, `AISTATE_s`, `AIACTION_s`,
   `AISCRIPTACTIONDEF_s` and `AIEDITOR` move to ai/aisys/aiobj.h, in every build (aisys.h includes it, and keeps
   the `AIAREA` and `AISYS` typedefs: the game files have names of their own for those). aicreat.h includes
   aiobj.h in the port builds, with checks of cl's offsets; its partial views are cl's only, with the real types'
   tags and member names, so the game files' text is one for both. Their places on x86_64, which the partial views
   missed:

   | type | field | cl (i686) | x86_64 |
   |---|---|---:|---:|
   | `AISYS_s` | `aipathsys`, `ncreatures`, `creatures` | 0xc, 0x10, 0x14 | 0x18, 0x20, 0x28 |
   | `AISYS_s` | `goody_ix` (`done_reset` after it); size | 0x1379; 0x138c | 0x1af1; 0x1b18 |
   | `AIPATHNODE_s` | `p`, `miny`, `maxy`, `appflags`; size (the `nodes[]` stride) | 4, 0x18, 0x20, 0x29; 0x58 | 8, 0x1c, 0x24, 0x2d; 0x70 |
   | `AIPATH_s` | `nodes`, `routes` (the hidden-node table) | 0x7c, 0x84 | 0x80, 0x90 |
   | `AIPATHSYS_s` | `paths` | 4 | 8 |
   | `AIGROUP_s` | `members`, `alive`, `rows`; `AIROW_s` size, its `alive` | 0xc, 0x4c, 0x54; 0x34, 0x2d | 0x10, 0x90, 0x98; 0x40, 0x39 |

   - creature.cpp: the hidden-node search's `HIDPATH` and `HIDPATHNODE` are `AIPATH_s` and `AIPATHNODE_s` (its
     table, aisys.h's `routes`, is `unsigned char`: the test is `(signed char)... != -1`, as cl's `char`);
     `ResetDynamicCreature`'s `DYNROW` is the group's `rows[ai_formz]` and the path info's three words its
     members (its `dir` was byte 8, the `cnx` pointer's low byte on x86_64); the dead creature's group reads
     `rows[i].alive` and clears `members[j]` (`+ 0x81 + i * 0x34`, `+ 0xc + j * 4` before).
   - creaturemgr.cpp: `LOSPATHNODE`, `LOSPATH`, `LOSPATHSYS` and `LOSLOCATOR` are gone (aicreat.h's types);
     `PLAYER_IN_AREA` reads `AIAREA`'s `checks` and `AIEDITOR_ACTIVE` the editor's `active` bit, in the port builds
     (cl keeps its text: the area pointers are creaturemgr.h's `AIAREA`, which is aisys.h's in the port builds only,
     and the editor is a `char *` there).
   - gameai.cpp: `EDLOCATOR` and `EDCREATURE`, the AI editor's records that `GlobalCharacterRender` reads, are the
     PS2's (orig/ps2proto/stdump/types.h), with `EDAIPATHINFO` and `EDAIAREA`.
3. **The description's head.** numtl.h's `NUSHADERMTLDESC_HEAD` names the UV set bytes (`surface_uvset` at 0xa9,
   before `unknown_0a9`, to `vtf_normal_uvset` at 0xae) and gives the shader key's two runs array views in unions:
   `colour_words[4]` over the four colours at 0x68, `factor_words[12]` over 0x78 to 0xa7 (the factors, an unknown
   int and `refraction_alpha`). shader_compiler.cpp's `DESC_FLOAT`, `DESC_INT` and 13 byte reads, and
   nushaderkey.cpp's `DESC_BYTE`, `DESC_INT`, `DESC_UINT` and `DESC_FLOAT` are the fields; where the key takes a
   float's bits (`layer_alpha`, `layer_k_diffuse`, the two VTF factors), `DESC_BITS(field)` reads them as an
   `unsigned int` (a bits cast: the original's int reads; the port builds don't assume strict aliasing). The head
   has no pointer, so these were right on both sizes before too; now a wrong field is a compile error.
4. **The rest that was cheap.** gamesys.h's `gamepad_s` has its bits and a `Flags` word in a union in the port
   builds, which `InterpretPad` ORs the keyboard's menu bits into (`GAMEPAD_FLAGS(p)`; cl reads its word at 0x3c:
   the member added under cl moved two stores in GuiGame.cpp's `GUI_StatusMaskIcon` and two loads in download.cpp's
   `SpineResidentManager::ProcessLink`, docs/matching.md's header hazard). download.cpp's `CD_LOADTYPE` is
   `creaturedata_s::LoadType` in the port builds (cl keeps its text, which its note explains). cutscn.h's
   `CUTSCENE` is a typedef of `instNUGCUTSCENE` in every build: gamesys.cpp's cutscene menus read its `name`,
   `cframe`, `cutscene->nframes` and `icameras` (a cinematic has cameras) and walk the level's `CutInfo`'s
   `cutSceneInfo` list, and its four views (`CUTSCENE`, `CUTSCENEDATA`, `CUTSCENENODE`, `CUTSCENELIST`) are gone.
   BoxGeom.cpp's hit normal is the transform's row `m[axis]`.

The MSVC exe's `.text` and `.data` stay byte-identical at each source commit (exact 6293, syntax64 39). cl's text
is kept behind `#ifdef __clang__` in five places: `PLAYER_IN_AREA`, `AIEDITOR_ACTIVE`, `CD_LOADTYPE`,
`GAMEPAD_FLAGS` with `gamepad_s`'s union, and creaturemgr.h's `AIAREA`; aicreat.h's partial views are cl's. On
i686 (each commit's objects against main's before this step):
- the AI types: two objects differ. creature.o's `ResetDynamicCreature` computes the row's address once and
  stores through it (the same stores to the same bytes, other registers); creaturemgr.o's `SpawnList::Add` has
  `AICREATURE_s` in its mangled name (its code and its callers' the same);
- the description's head: no object differs;
- the rest: no function's code differs; `CutSceneManager::Play`'s mangled name has `instNUGCUTSCENE_s` (cutscn.o
  and its callers in frontend.o, gameaiscript.o and levelmgr.o).

hub1, pad1 and whub2 stay `IDENTICAL` with `BH_DAT_CHECK`, and smoke_linux passes. The x86_64 build compiles and
links at each step, and the clang-cl exe passes the Wine smoke.

scan64 (the port builds' kinds, main before this step and after):

| kind | before | after |
|---|---:|---:|
| rawoff-port | 29 | 14 |
| rawaddr-port | 10 | 8 |
| rawoff-macro-port | 7 | 0 |
| rawoff-macro-use-port | 48 | 0 |
| rawview-port | 14 | 1 |

What is left in the port builds, none of it a known type's field:
- rawoff-port 14: nuanim.c's packed curves (9) and edspline.cpp's spline count (2), file data; apiinput.cpp's mouse
  bytes (3), through `PcCtlMouse`, a byte pointer the decompiled code never sets.
- rawaddr-port 8: debris_pc.c's batch past its 0x20-byte header, nuhgobj.c's primitives (the object data's 0x98 and
  0x50), nurndritem.cpp's and d3dCalls.cpp's `unknown_1c + 0x10` and `unknown_34 + 0x80` (render item fields of no
  known type), nurndrstencil.cpp's 64-byte vertices and shader_lexical.cpp's table.
- rawview-port 1: nulight.h's `NULIGHTSLOT`, whose first 0x94 bytes are the slot's own light data (not a view of
  another type, and pointer-free).

**Step 9g, the ASan build's drift and the debris lock** (drift1, 2026-12-27; [linux.md](linux.md) 1.30). The drift
was no read: `RayCastCapsule`'s square root of a double, which clang inlines as `sqrtsd` at -O2 but not with
`-fsanitize=address` (nor at -O0), where it is glibc's x87 `sqrt` at the 24-bit precision D3D9 sets. The port builds
take it with the instruction, so the ASan build gets the Linux build's values; `NuRndrFlushPrims` copies only after a
lock that succeeded. With them the ASan build replays pad1 and whub2 identically to their ends, and hub1 to frame
7841, where its 32-bit address space runs out below a vertex-buffer lock that reports success (linux.md 1.30); with
ASan's quarantine and fake stack off (section 7) it replays all three identically to their ends, with no report.

**Step 9h, the hit normal and the queue's lock in the port builds; the i686 ASan recipe's options measured** (drift2,
2026-12-28; [linux.md](linux.md) 1.31). `SimpleTerrCast`'s local hit normal starts as up where its first cast finds
nothing, and `NuRndrQueueDrawList` copies only after a lock that succeeded; the Linux build replays the three
recordings identically with both. The maintainer's decision for the recipe: the largest quarantine that still runs the
three replays to their ends, with the fake stack on and off. What runs out is the largest free range of the 32-bit
address space, not its 4 GiB: the ASan allocator takes memory in aligned 1 MiB regions with holes of 1 to 8 MiB
between them (midway through pad1 with the recipe's options, 2613 MiB in 1762 mappings left 1482 MiB free, 938 MiB of
it in such holes and 389 MiB in one range at the bottom), so a large mapping fails once that range is gone (most
likely the mapping below D3D9's lock that step 9g's run saw fail). Its two big users are the quarantine and the fake
stack. hub1 with each set of options (the ASan build of step 9e; every run identical to its end, 9142 frames, and no
report; VmPeak and VmHWM from /proc, the address space and the resident memory at their peaks; CPU the process's user
and system time, for the runs that sampled it; the normal Linux build for comparison):

| options added | quarantine | fake stack | VmPeak | VmHWM | CPU |
|---|---:|---|---:|---:|---:|
| none: ASan's defaults | 256 MB | 11 MB a thread | 3155 MiB | 1458 MiB | 1449 s |
| `quarantine_size_mb=192` | 192 MB | 11 MB a thread | 2965 MiB | 1380 MiB | 1479 s |
| `quarantine_size_mb=128` | 128 MB | 11 MB a thread | 2792 MiB | 1180 MiB | |
| `quarantine_size_mb=64` | 64 MB | 11 MB a thread | 2574 MiB | 943 MiB | |
| `quarantine_size_mb=0` | none | 11 MB a thread | 2345 MiB | 693 MiB | |
| `max_uar_stack_size_log=16` | 256 MB | 710 KB a thread | 2680 MiB | 1448 MiB | 1461 s |
| `detect_stack_use_after_return=0` | 256 MB | none | 2649 MiB | 1556 MiB | 1441 s |
| `quarantine_size_mb=128:detect_stack_use_after_return=0` | 128 MB | none | 2299 MiB | 1109 MiB | |
| `quarantine_size_mb=64:detect_stack_use_after_return=0` | 64 MB | none | 2071 MiB | 932 MiB | |
| `quarantine_size_mb=0:detect_stack_use_after_return=0` | none | none | 1839 MiB | 635 MiB | |
| the normal Linux build, no ASan | | | 1186 MiB | 529 MiB | 1391 s |

The fake stack costs 506 MiB of address space wherever it is on: on Linux the runtime makes it for every thread at the
thread's start (`max_uar_stack_size_log=20`, 11300 KB each), DXVK's and lavapipe's threads included, which never run
instrumented code. The quarantine costs about 3.5 MiB of address space for each MB it holds (232, 460 and 810 MiB for
64, 128 and 256 MB, the fake stack off), most likely because it counts the bytes asked for, not the blocks' redzones
and size classes, and the 32-bit allocator doesn't give one size class's memory to another. CPU differs by a few
percent at most, and the ASan build takes only 4 to 6 % more than the normal build: most of it is lavapipe's drawing,
which isn't instrumented (other units' games ran alongside; the wall times, 170 to 350 s, followed their load).
What each finds:

- **The quarantine** (`quarantine_size_mb`) keeps freed heap blocks poisoned until that many MB more have been
  freed: a read or write through a pointer to a block in it is a heap-use-after-free, with the stacks of the
  allocation and the free. Smaller, a use long after its free finds the block handed out again and is not seen; at
  0 a freed block goes back to the allocator at once, and a use is seen only until the next allocation of its size.
- **The fake stack** (`detect_stack_use_after_return`) gives each instrumented function's frame a slot of its own,
  poisoned after the function returns until the slot comes round again: a use of a returned function's local through
  a pointer is a stack-use-after-return. Off, such a read sees whatever the real stack holds there. At
  `max_uar_stack_size_log=16` each thread has 16 times fewer slots, so a slot comes round 16 times sooner, and a
  frame that finds its size class full runs on the real stack, unchecked.
- Neither changes the rest: the heap, stack and global overflows (the redzones), use after scope (the compiler's
  `-fsanitize-address-use-after-scope`, on by default), double and invalid frees, the interceptors' checks.

The largest free range through hub1 (sampled every 30 s, the stack's gap left out) shows the margin: with ASan's
defaults it is 1 to 18 MiB from frame 2236 on, so any larger mapping fails from then (two runs of three got through:
3155 and 3129 MiB at the peak; step 9g's stopped at 7841); with `quarantine_size_mb=192` it falls to 171 MiB; with
`quarantine_size_mb=256:max_uar_stack_size_log=16` to 326 MiB. The recipe (section 7) takes that: the whole
quarantine, the largest, and the use-after-return checks with a shorter memory, 475 MiB below the defaults' peak. pad1
and whub2 with it: identical to their ends too (5859 and 21870 frames; 2661 and 2674 MiB at the peak), with no report.
With the fake stack off instead (`detect_stack_use_after_return=0`) the quarantine is the same and the address space
31 MiB less; with the full fake stack the largest quarantine that left room is 192 MB.

**Step 10, the x86_64 title, the last raw offsets, the shutdown and New Game to the hub** (s64l, 2026-12-27; the
maintainer's decisions of that day: why the title draws nothing, fixed at the cause; the shutdown heap error; then New
Game to the hub; the raw-offset class finished).

1. **The raw offsets.** The 22 lines scan64 still listed in the port builds are by member, or by the file data's
   struct:
   - nuanim.c's packed curves (9 lines): the scales at the head of a curve's key array are `NUANIMKEYSCALES`
     (`grad_scale`, `value_scale`, `value_min`, `time_scale`; `KEY_SCALES(curve)`), file data without pointers. The
     type is declared in nuanim.c, not nuanim.h: in the header it moved two loads in cl's
     `MapRoomStuff::Initialise` (frontend.obj, which includes nuanim.h; docs/matching.md's header hazard), and the
     gate caught it.
   - edspline.cpp's two counts: the block's metadata, edbase.h's `BlockMetaData` (what `WriteMetaData` writes:
     1, the records' size, their count, an extra word).
   - debris_pc.c: a batch's particles are its `uv1debdata`'s `debris` (after the DMA and GIF tags); nuhgobj.c: a
     geometry's primitives follow it in the file (`geom + 1`, `prim + 1`: the in-place fix-up, which runs only on
     cl's layout); nurndritem.cpp: the matrix's second row (`_10`); d3dCalls.cpp: `NURNDRITEMGEOM`'s `viewproj`;
     nurndrstencil.cpp: the chunk's first vertex by index; shader_lexical.cpp (port only): crc16_table's end and
     the gap by `sizeof`. None of these has a pointer before the field, so they were right on x86_64 already.
   - apiinput.cpp's mouse bytes: `PcCtlMouse` is a `PC_DI_MOUSE_STATE` (pcapi.h; its buttons at 0xc).
   - Found later in this step: scan64's patterns took only an identifier chain as the base, so `(char *)p[i] + 0x58`
     went unlisted. A base may now have subscripts (tools/scan64_test.py, 56 cases), and the 13 lines that found are
     by member: download.cpp's `BeginFire` (`CharInst + 0x44`, `cur_state.state`) and the toy's idle reset
     (`BodyCharInst[Body] + 0x58`, `cur_state.cycle_time`: it stopped New Game, 4 below); levelmgr.cpp's
     `FindColSplineMessages` (`COLLSPLINE`'s `Name` and `Message`, an `AIMESSAGE` whose `name` follows its list
     link), the growable splines' `EdBSpline` `numKnots` and the tint splines' `BIOSPLINE` `Max`; player.cpp's
     `GenWeapon::WasDead` (`+ 0x828`); target.cpp's `PUZZLESEGMENT` `Parent` and `PUZZLE` `FromRef` (`+ 0x130`,
     `+ 0x4d` bit 2); nurndritem.cpp's skin matrices by index into the item's `NUMTX` array.
   - **Left:** nulight.h's `NULIGHTSLOT` `unknown_00[0x94]`, the slot's light data: nothing decompiled reads it, and
     the PS2's `PLIGHT` (0x90 bytes) doesn't say what the PC's four more bytes are.

   scan64's port kinds (main before this step, in brackets with the subscript patterns; after;
   tools/scan64-baseline.tsv lowered):

   | kind | before | after |
   |---|---:|---:|
   | rawoff-port | 14 (24) | 0 |
   | rawaddr-port | 8 (11) | 0 |
   | rawoff-macro-port | 0 | 0 |
   | rawoff-macro-use-port | 0 | 0 |
   | rawview-port | 1 | 1 |

2. **The black title.** It no longer happens on main: run to the title (`tools/playgame run --linux` with a route
   that waits 130 s and takes a screenshot every 20 s), main's x86_64 exe draws the title over the hub's scene with
   "Press any button", as the i686 build does. Its cause was fixed in step 9c, though nobody knew it was the cause.
   The commits between step 9b's scratch build and main, each built for x86_64 from a `git archive` in a scratch
   folder and run with the same route:

   | build | the title |
   |---|---|
   | 947b1f0e (step 9b, then typed3's unlock tables by member) | black: a nearly opaque black over the faint scene |
   | dc69f731 (then typed3's other src/game raw offsets by member) | drawn |
   | 947b1f0e with only `LevelManager::ProcessCustomFade`'s front end by member | drawn, with "Press any button" |
   | 5bc45aa6, main c7387edc, this step | drawn |

   The cause: `LevelManager::ProcessCustomFade` (levelmgr.cpp) read the front end at cl's offsets, `*(int *)(FE +
   8)` for `MainHub`, `+ 0x758` for `MapRoom.AboutToPlayACutScene` and `+ 0x2f68` for `ChangingLevel`. On x86_64
   these are at 12, 3120 and 15424 (gdb's `ptype /o FrontEnd` on the x86_64 exe), so the fade read other fields,
   found the front end "changing level" and kept the screen faded to black over a title it drew in full (step 9b's
   319 draw calls). typed3 made them `FE->MainHub`, `FE->MapRoom.AboutToPlayACutScene` and `FE->ChangingLevel`. No
   code change in this step.

   The D3D9 call log (port/precomp/calllog.cpp; `BH_D3D_LOG=DIR`, docs/linux.md 1.28) compared the two builds at
   the title: every 50th frame's device calls from 120 s on, without pointers (resources as their descriptions,
   shaders as their bytecode's hash). Two frames of the title with the same number of calls (22,288 lines, 328
   draws), i686 and x86_64, have the same calls in the same order: the states, shaders, declarations, strides,
   textures and draws. Only the values that follow the camera's slow pan differ (the two frames are a few
   hundredths of a second apart in its phase), and the resolution where the runs' windows differed. With
   `BH_D3D_LOG_DATA=1` (a hash of the vertices and indices each draw reads) the meshes' data match too: of two
   pairs of frames, 219 and 224 of the 233 and 238 buffer draws (`DrawPrimitive`, `DrawIndexedPrimitive`) are the
   same line in both builds, and the 14 others in each are the dynamic vertex buffers' quads of the animated front
   end pieces, whose data changes from frame to frame in either build.

3. **The shutdown heap error.** `munmap_chunk(): invalid pointer` (or a crash in DXVK's frees) when the game quits,
   in some runs only: in this step's, a quit at 300 s, after the attract loop's intro movie, had it, and quits at
   the title (190 s) or in the first movie (25 s) didn't. The AddressSanitizer build (section 7, step 9) quit at
   300 s reported one error, a heap overflow: `_NuTimeBarSlotBegin` (nutimebar.c), called from `DebrisDraw`'s
   `_NuTimeBarSlotBegin(0, 12, "deb")`, wrote 8 bytes after a 128-byte block allocated by `CreateTimeBar`. A time
   bar set's `txt`, its slots' names (`char *`), got `maxslots * sizeof(unsigned int)` bytes, carved or allocated,
   and cleared as many. Where pointers are 8 bytes, slots 8 to 15 lay past the array and slot 12 past the block,
   over the next chunk's header, which glibc's free found at the shutdown. **Fixed:** `sizeof(char *)` in the three
   places (the same constant under cl). The fixed ASan build quit at 300 s reports nothing.

4. **New Game to the hub** (tools/smoke_linux.py with `--exe build-linux64/bionicle`: the boot by screens, then
   the smoke route). Three stops, each fixed:
   - Right after New Game, in the first frame that drew the player: signal 11 at 0x7fff00000099 in
     `charbaseEvalAnimEntry`, from `ToyResidentManager::RenderCharInst`. The toy's idle reset (download.cpp)
     cleared `*(float *)((char *)BodyCharInst[Body] + 0x58)`, cl's `cur_state.cycle_time`; on x86_64 + 0x58 is
     the low half of `cur_state.entry`, so the entry became 0x7fff00000000. A raw offset scan64 didn't see (1
     above).
   - At the hub's load: a general-protection fault in `Creature::UpdateAnimState`, reading `AttachedTo`
     (+ 0x10f8 on x86_64), which only an AI script sets. The creatures live in a memory pool (`NUMEMBLK`) created
     with cl's element size as a literal, 0xf40, and `Creature::operator new` cleared 0xf40 bytes; a `Creature` is
     4,464 bytes on x86_64, so each ran 560 bytes into the next, and its tail was never cleared. Six more pools
     had the same literal: the dynamic Lego blocks (0x90; 176 bytes on x86_64), the arc targets (0x10; 32), the
     cutscene sounds (0x20; 48), the radar blips (0x30; 64), the shock waves (0x40; 96) and the game progress
     records (0x10; 32), each cleared with `sizeof` after allocation, so each clear overran its element. **Fixed:**
     `sizeof(T)` in `NuMemBlkSize` and `NuMemBlkCreateEx`, in `operator new`'s clear and in `Creature`'s index
     (`m_id`); each pool's creator checks that `sizeof` is cl's size (`BH_LAYOUT32`).
   - In the hub's first fight, at the first attack: a fault at 0xf30da697 in `NuPartDrawChunk` (debris_pc.c),
     walking a particle effect's chunks. `LinkDmaParticalSets` (pcapi.cpp) chains them through their PS2 DMA
     tags, the next chunk's address in the tag's second word, `tag[1] = (int)table[i + 1]`, and `NuPartDrawChunk`
     reads it back as a pointer at `tag + 4`: on x86_64 the truncated address, with the next word, 0, as its upper
     half. **Fixed** where pointers are 8 bytes (a `__SIZEOF_POINTER__` seam): the address is stored whole, over
     `tag[2]`, a VIF word no PC code reads.

   With the three, **the x86_64 exe passes the smoke route, 18 of 18 checkpoints**, against the same references as
   the i686 build (the original under Wine), with the same tolerances: the boot by screens (title, menu, New Game,
   the save screen's Escape and its Yes), the hub's courtyard (01: the Toa from behind with his weapon, five hearts
   and the mask icon), the shop's door, the shop and its left side (02 to 05), the fight (06: the Toa before the
   mask shop's wall, after it), the pause menu and its pages (07 to 14), the game resumed (15), the quit prompt, the
   title and the main menu (16 to 18). The session then ended by playgame's stop, without a heap error. The
   AddressSanitizer build of the same tree passes the route too, 18 of 18, with no report. The i686 objects of src/
   are the same as main's throughout (each fix the same constant under cl, or a seam's 4-byte branch).

   Next for x86_64 (section 5, items 7 and 8): a level beyond the hub (Piraka Bluff's fights, as on i686), with the
   AddressSanitizer build; the other allocations sized by a literal element size where pointers grow (the class of
   this step's pools: an array of records with pointers, allocated as `n * 0x..`); the saves' byte check (3.6).

**Step 11, sizes written for 4-byte pointers, a title check, and the load-time locks** (s64m, 2026-12-28; the
maintainer's decisions of that day: sweep the sizes as a class, with a scan64 kind that keeps them found; a check
that the x86_64 title draws and isn't black, in the merge's checks; the scenes' and objects' load-time locks
checked like the render queue's).

1. **The kind** (tools/scan64.py `size32`; tools/scan64_test.py, 34 lines and the allow list's cases). A size
   written for cl's layout: the size of an allocation, a clear, a copy, a pool's element or a file read (the size
   arguments of `NuMemAlloc*`, `malloc`/`calloc`/`realloc`, `memset`, `memcpy`, `memmove`, `NuMemMove`,
   `NuMemSet128`, `NuMemBlkSize`/`NuMemBlkCreateEx`, `NuLstCreate`, `NuFileRead`, `NuMemFileRead`, `fread`, the
   AI and scene buffers' allocators and the GUI's and editor's: `SIZE_ARGS`), a buffer carve or stride
   (`intaddr += 0x1400`, `intaddr + j * 0x80`, `intaddr = (...) + 0x58`, `ptr->s8 += 0x10`, not the alignment's
   `(intaddr + 15) & ~15`) or a size variable (`datasize = n * 0x48`), written as a literal of 4 or more, a count
   times one (`n * 0x34`, `n * 4`, `n << 2`) or `sizeof(int)`, `sizeof(unsigned int)`, `sizeof(long)`. A count
   times `sizeof(T)` for another T, and literals added (a string's `+ 1`, slack), are not. It finds step 10's
   pools and time bars as they were (the selftest's first cases). In src/ it lists 163 lines: 3 in cl-only
   branches, 139 checked right on both sizes, each in `SIZE32_ALLOW` with its reason (char arrays and strings,
   ints, floats, vectors and matrices, vertex and pixel bytes, the file data's own records and headers, byte
   budgets and slack, the character modules' handles, which hold no pointer), and **21 lines in 8 files that were
   wrong on x86_64**. `size32-port` (not allowed, outside cl-only branches) joins the ratchet's kinds
   (tools/scan64-baseline.tsv: 21 recorded as a decided rise, then 0). The selftest also fails on a stale allow
   entry (one that no longer matches a size32 line of its file), so a fixed line leaves the list.
2. **The sizes**, each now `sizeof(T)` or the member's offset (the same constant under cl: the MSVC exe and every
   i686 object of src/ identical), with a `BH_LAYOUT32` check of cl's value. The x86_64 sizes are gdb's on
   build-linux64/bionicle.

   | where | what | cl | x86_64 | on x86_64 |
   |---|---|---:|---:|---|
   | cutscn.cpp `xfnCutsceneList` | the cutscene table, 0x100 `preLoadCSInfo` (five pointers) | 0x1400 | 10240 | room for 128; the shipped cutscenes.cfg lists one, so only a mod with more ran over |
   | cutscn.cpp (the magnet's timer) | `memset(AIMagnetCreature, 0, 16)`, four `Creature *` | 16 | 32 | the last two pointers survived the clear: stale creatures |
   | frontend.cpp `InitSlots` | three `FENDMEMSLOT`s (three `VARIPTR`s each) | 0x3c | 120 | the second and third slots lay over the first slot's buffer, carved next |
   | lev.cpp `xPuzzleReference` | a reference puzzle's `PUZZLESFROMREF` (`PUZZLE *child[50]`), carved and cleared | 0xc8 | 400 | children 25 to 49 over the next carve, uncleared |
   | levelmgr.cpp `GameProgressInit` | `GameProgress`'s clear (its pool was fixed in step 10) | 0x10 | 32 | half of each record left as the pool had it |
   | levelmgr.cpp `FindPuzzleCutscenes` | a segment's `PUZZLEREFCUTSCENES`, up to `CurOwner[4]` (as the original, which reads `CurOwner[4]` and `[5]` past its carve) | 0x28 | 80 | `RefCuts[5]` and every `CurOwner` past the carve |
   | levelmgr.cpp (a type 3 trigger) | the trigger's `TargetInfo`, carved and cleared | 0x58 | 144 | the target's last 56 bytes (`Shootable`, `Parent` ...) over the next carve, uncleared |
   | audio.c (an edited sound) | the revert copy of a `SoundInfo` (ends with `char *fname`) | 0x40 | 72 | the copy lost `fname`'s upper half |
   | nudlist.c (a sort priority removed) | the four fields that move up (`sort_pri`, `items`, `sys_next`, `sys_last`): `offsetof(NUSORTPRI, dlist_next)` | 16 | 32 | the global links stayed behind |
   | nudlist.c `NuDisplayListManagerInit` | the new and deleted materials, 0x40 `NUMTL *` each | 0x100 | 512 | the two arrays overlapped, and the second the flags after it |
   | nudlist.c (dynamic materials) | each material's display list, the 8 items `NuDisplayListCreateMtlDlist` writes (its own carve was `sizeof` already), and the 0x40 of them | 0x80, 0x2000 | 192, 12288 | each list over the next slot's, the last 4 KB past the buffer |
   | nudlist_pc.c `NuDisplayListLinkItem`, `LinkItems` | the buffer's advance past the items written (two, one) | 0x20, 0x10 | 48, 24 | the next item over the jump item's tail |
   | nutexanm.c `NuTexAnimProgParseFile` | a program assembled without a buffer: cl's 0x1ba bytes of header, the rest code | 0x400 | 0x408 | the code's room 8 bytes short |

   None of them was seen to break the smoke route (step 10 passed it without them); they are the class step 10's
   two crashes came from, on paths the route doesn't take or doesn't notice. Two forms needed care under cl: the
   member offsets in C files take `<stddef.h>` (nutypes.h includes it only for the other compilers), and cl 7.1's
   C++ doesn't fold `offsetof(T, a[4])` in a constant expression, so the reference cutscenes' size is
   `offsetof(PUZZLEREFCUTSCENES, CurOwner) + 4 * sizeof(PUZZLESEGMENT *)`. And `FENDMEMSLOT`'s check is in
   levelmgr.cpp: as a typedef in frontend.cpp it moved two loads in cl's `MapRoomStuff::Initialise` (the header
   hazard of step 10, docs/matching.md), and the gate caught it.

   scan64 (the ratchet's kinds; `size32` in all of src/ in brackets):

   | kind | before | after |
   |---|---:|---:|
   | size32-port | 21 (163, 139 allowed) | 0 (142, 139 allowed) |
   | rawoff-port, rawaddr-port, rawoff-macro-port, rawoff-macro-use-port | 0 | 0 |
   | rawview-port | 1 | 1 |

3. **The title check** (tools/title_linux.py, docs/running.md "The title check"; `title64` in
   tools/verify_merge.py). The x86_64 title had drawn black once (steps 9b and 10: a fade that read the front end
   at cl's offsets), and nothing in the merge's checks would have seen it come back: the smoke route runs the i686
   build. The check boots the x86_64 exe to the title without the intro movies (the title's music 3 to 4 s after
   the start), takes three screenshots 6 to 8 s after the music and passes if one is lit (mean gray at least 0.06,
   standard deviation at least 0.02) and shows the logo (its region against the original's title by normalised
   cross-correlation, at most 0.3; brightness doesn't move that measure, so the mean is the black test and the
   logo the drawing test). About 15 s, the build aside. Measured: the x86_64 build PASS (mean 0.32, logo 0.18 to
   0.19), the i686 build PASS (0.32, 0.18 to 0.19), the black-title commit 947b1f0e built for x86_64 (section 7's
   recipe) FAIL (mean 0.000, logo 0.500: the whole screen black), the full boot with the movies (`--movies`)
   PASS (the music 152 s after the start, 163 s in all). In tools/verify_merge.py, `title64` builds build-linux64 (ninja) and runs the check where
   build-linux64 is configured, after the smoke run; elsewhere it prints `title64   skipped: build-linux64 is not
   configured (...)`.
4. **The load-time locks** (docs/linux.md 1.31): `ReadVertexBuffers`' vertex and index buffers (nugscn.c, a
   scene's) and `NuGHGCreateBuffers`' (nuhgobj.c, an object's) copy, and unlock, only after a lock that succeeded,
   under `__clang__`. The original copies through whatever the lock left in the local: garbage before the first
   lock, the last buffer's (unlocked) memory after it. The i686 objects of the two files change (the decided
   checks; every lock that succeeds runs as before), the rest are identical.

Checked after each step: `tools/gate.py --same-exe --syntax64` GATE PASS (exact 6293 to 6293, .text and .data the
same, syntax64 39 of 39), `tools/scan64.py --check` (size32-port 21, then 10, then 0), tools/scan64_test.py (160
cases); the i686 objects of src/ compared section by section with main's (the sizes: 0 of 592 differ; the locks:
nugscn.c.o and nuhgobj.c.o); the x86_64 build compiles and links, and passes tools/smoke_linux.py with the sizes
(18 of 18). After the last change: the i686 build passes tools/smoke_linux.py (18 of 18) and replays hub1, pad1
and whub2 identically (9142, 5859 and 21870 frames) with `BH_DAT_CHECK` on (every check OK, none FAIL); the
x86_64 build passes tools/smoke_linux.py (18 of 18) and the title check; the clang-cl exe passes tools/smoke.py
(18 of 18).

Next for x86_64 (section 5, items 7 and 8): a level beyond the hub with the AddressSanitizer build (s64n's); the
sizes scan64 can't see (a size computed into a variable of another name, a copy loop in ints over a record with
pointers, a buffer declared with a literal extent that holds records); the saves' byte check (3.6).

**Step 12, a level on x86_64, the saves and the replays** (s64n, 2026-12-28; the maintainer's decisions of that day:
Piraka Bluff on x86_64, with the AddressSanitizer build, each stop fixed at its cause; then the other levels as time
allows; the saves byte for byte against i686's, each loading the other's; the reference replays on x86_64, how far
each matches i686 and why it stops).

1. **To Piraka Bluff and through it.** `tools/playgame run --linux --level Water1 --cheats invincible --route FILE`
   (a route of shots, walks, turns and fire: the level's fights) on the x86_64 exe, each stop under gdb (section 7,
   step 8); then the hub1 replay (4 below) for what a crash doesn't show. Five causes, each fixed in its own commit:
   - **The Dyno pool.** 4 s into the load, a fault in `BroadPhase::AddCollider` (a collider pointer from the list
     was garbage). The Dyno SDK carves its scenes, bodies, shapes, colliders and broad-phase pairs, all with
     pointers, from `physic_mem_buffer` (scenemgr.cpp, 0x2a800 = 174,080 bytes) with a bump allocator that has no end
     check; past the end it carved `physic_mem`, the bump pointer after the pool, and the collider list over it. Measured
     from the bump pointer (`Memory_MemPool`, read from /proc/PID/mem every half second through the load and the
     fights), Piraka Bluff's scene takes 111,620 bytes on i686 and 184,352 on x86_64 (a `RigidBody` is 96 bytes on
     i686 and 128 on x86_64, a `Collider` 24 and 32, a `Constraint` 160 and 176). **Fixed:** the pool is twice the
     size where pointers are 8 bytes (`BH_DYNO_POOL_BYTES`; 0x2a800 under cl and on i686). Each frame's solver
     takes the pool's free room for its constraints (Island.cpp: `MaxConstraints` is the room over
     `sizeof(Constraint)`, and an agent stops adding contacts 5 short of it): after the level's load that is 390 on
     i686 and 930 on x86_64, so x86_64 would keep contacts that i686 drops; it takes i686's room since (5 below).
   - **A puzzle reference's children.** In `LevelManager::RenderPuzzle` a child of a puzzle reference read
     0xcdcdcdcdcdcdcdcd. `xPuzzleReference` (lev.cpp) carved 0xc8 bytes for `PUZZLESFROMREF`, 50 `PUZZLE`
     pointers: 400 bytes on x86_64, so children 25 to 49 lay in the next carve. **Fixed:** `sizeof(PUZZLESFROMREF)`
     (0xc8 under cl). One of the sizes written for 4-byte pointers, step 11's class: s64m found the same line,
     and the merge keeps one fix (theirs adds the size check).
   - **The background request's parameters.** 6 s in, a write through a NULL slot in `RadarMap::BGLoadMapSegment`
     on the background thread. `DownloadManager` posted its request with `bgPostRequest(..., &BGInfo, 0x10)`, which
     copies 16 bytes; `DOWNLOADINFO` (a function pointer, an int and two pointer-sized parameters) is 32 bytes on
     x86_64, so `BGParamB`, the radar map's slot, arrived as 0. **Fixed:** `sizeof(DOWNLOADINFO)` in both branches
     (0x10 under cl). The same class as the puzzle's (`bgPostRequest` isn't among the calls whose size argument
     step 11's scan64 `size32` reads).
   - **The hub's AI.** hub1's first difference on x86_64 (frame 2654): no creature in the hub where i686 has one.
     The hub's AI system had loaded nothing (`ncreatures` 0). `AISysLoad` (aisys.c) loads the level's `ai.pak` at
     the end of the big buffer, `(size + 0x10) & ~0xf` bytes below it, and `NuFilePakLoadKey` aligns that address
     up to 16, so a pak fits only if the buffer's end is on 16 bytes (or its size's remainder by 16 is 8 or less).
     The big buffer comes from `NuMemAllocFn`, whose data follows a `MEMBLK_HEAD` debug header: 32 bytes on i686, which
     keeps malloc's 16-byte alignment (the end at 0x...030), 40 on x86_64 (the end at 0x...038). The hub's
     44,620-byte pak met 44,616 bytes, its load failed, and the hub's `.ai2`, which is only in the pak, wasn't
     found: no paths, locators or creatures. **Fixed:** 8 bytes of padding in `MEMBLK_HEAD` where pointers are 8
     bytes, so every heap block's data is on 16 bytes, as on i686.
   - **The construction prompt's window.** hub1's next difference (frames 7859, 9005, 9073-9074, in Piraka Bluff):
     only the state line's `gui`; with `BH_REPLAY_GUI=1` on both builds, the construction prompt
     `Tooltip_ConstractToa` closed one or two frames later on x86_64 each of the three times it showed. Its flash
     (`AlternateFlashGuiWindows`, support.cpp) reads the window through a stand-in class (guimaker.h can't be
     included there) with `active` after `char pad[0x54]`: 0x58 on cl and i686, but 0x5c on x86_64, where the real
     class has it at 0xa0 (gdb on the x86_64 exe: `previous` at 0x98). So the flash read a bit of the child list
     for `active`. **Fixed:** `pad[0x98]` where pointers are 8 bytes. (docs/replay.md's replay2 found the same
     helper's vtable slot one off on i686; this is its field.)

   With the five, **Piraka Bluff plays on x86_64**: the level route (286 s: the opening, the HUD and the radar,
   the crabs' and the lasers' fights, a hint, the pause menu, Quit to the hub's portal room) with no crash line;
   the hub's portal (`tools/portal.py --linux --exe build-linux64/bionicle --after-lit 60`: the walk from the
   spawn, the shot into Piraka Bluff's portal, the level lit 23 s later and its opening cut-scene filmed); and the
   AddressSanitizer build (the first four fixes; the fifth changes a read only) through the same level route for
   285 s, the score from 700 to 3070: no error, only five new[]/delete mismatches, the shader compiler's three at
   the boot (`ShaderCompilerBufferAllocator`) and `PCDISPLAY::Shutdown`'s two at the exit (d3dCalls.cpp), pairs
   in the original's code that the i686 recipe (section 7, step 9) turns off with `alloc_dealloc_mismatch=0`. hub1,
   which enters Piraka Bluff through the portal and plays its first part, replays identically to i686 (4 below).

   The cl output is unchanged throughout (`tools/gate.py --same-exe --syntax64`: GATE PASS, exact 6293; syntax64
   39 on 39) and no i686 object differs from main's (`objcopy --strip-debug` of all 592 compared: each fix is the
   same constant under cl and on i686, or a seam's 4-byte branch).

2. **The levels.** Each of the other 24 levels on its own (`playgame run --linux --level NAME --cheats
   invincible`, no lock), with one route for all: ten shots 4 s apart from the load on (its intro cut-scene or
   the level), then walks, turns and fire with five more shots; a level passes when the route ends with the game
   running, every shot drawn (checked on a montage) and no crash line in its log.

   | Levels | x86_64 |
   |---|---|
   | Volcano1-4, Water2-4, Stronghold1, 3 and 4, BigBad, Mountain1-4, Jungle1, 2 and 4, Desert1-3 | pass |
   | Stronghold2, Jungle3 | SIGSEGV 12 s into the load (the AI buffer, below); with its fix, pass |
   | Desert4 | pass (its first run lost the race for a display with the run started beside it, `SDL_Init: No available video device`; run again alone) |

   - **The AI system's buffer.** Both crashes were in `AISysLoadPakFile` (aisys.c), the first creature's name
     read to address 0: the creatures' carve had returned NULL. A level's AI (its paths, areas, locators,
     creatures and anti-nodes, records with pointers) is carved from a buffer of 0x20000 bytes
     (`GameAI::LoadLevelData`) with no check but that NULL; an `AICREATURE` is 164 bytes on i686 and 192 on
     x86_64. Measured with gdb after the load: Stronghold2's AI takes 124,652 bytes on i686 and 137,232 on
     x86_64, Jungle3's 123,536 and 136,656 (Piraka Bluff's 100,232 on x86_64 fits). **Fixed:** the buffer is
     twice the size where pointers are 8 bytes (`BH_AI_BUFFER_BYTES`; 0x20000 under cl and on i686), from the
     65 MB level buffer.

3. **The saves.** Each build with saves allowed in a folder of its own (`playgame start --linux --saves DIR`, or
   `playgame run --linux --saves DIR` driven by a script while the Linux lock was taken; every key on a save screen
   only after a screenshot showed that screen), both builds at the same two points:

   | save | i686 | x86_64 |
   |---|---|---|
   | New Game: the save screen's SLOT 1, Confirm Save? Yes | `savegame.bin` 4100 bytes, `code.bin` 4 | the same bytes, both files |
   | Piraka Bluff finished (`--level Water1 --cheats finish,saves`), then the hub's Save Game screen, SLOT 1, Yes | 4100 and 4 bytes (11 bytes of `savegame.bin` differ from the New Game save) | the same bytes, both files |

   So the saves are byte-identical, as 3.6 expected (the save is a stream of 4-byte fields, with no pointer in
   it). Each build then loaded a copy of the other's level-end save: the Load Game screen showed SLOT 1 as
   "Completed: 1%", Confirm Load? Yes, the autosave note, the hub, and the pause menu's "Game Progress : 1%".
   Loading left the save files as they were.

   No tool is added for this: the check is a one-off (the format gives byte identity by construction), and a
   script that drives it needs screen templates of the level-end save screen and of a used slot, which can't be
   committed (they are the game's pictures), so it lives in the worker's scratch folder.

4. **The replays.** The three reference replays on the x86_64 exe (`tools/replay.py play --linux --run --exe
   build-linux64/bionicle --after -1`), each state line compared with the i686 build's (both build lines now
   name their target: replay.c's `BH_REPLAY_BUILD` says `clang x86_64-linux-gnu` on x86_64):

   | Replay | x86_64 against i686 | On the way |
   |---|---|---|
   | hub1 (9142 frames) | **identical** to the end | at first the Dyno pool's crash entering Piraka Bluff (frame 6505); then the hub's creature missing from 2654 (the AI pak); then the construction prompt's `gui` at 7859, 9005 and 9073-9074 |
   | whub2 (21870 frames) | **identical** to the end | (first run with the five fixes: identical through 17513 frames, then replay.py's 30-minute session ended under load; `--timeout 90`) |
   | pad1 (5859 frames) | **identical** to the end | identical to frame 4767 with each fix above; then a target let go (below) |

   (hub1 and whub2 ran on the exe with every fix but the last, pad1's `TARGET_GONE`, which changes one read;
   pad1 on the exe with all of them.)

   After the merge of main's step 11 the three part on x86_64 at Piraka Bluff's entry (hub1 at frame 6509, pad1
   at 3889, whub2 at 20072: a GUI window that i686 opens there), the merged exe without item 5's cap too: a
   reference segment's cutscene carve, which step 11 sized by member up to `CurOwner[4]` (0x50 of x86_64's 0x60
   bytes), and `FindPuzzleCutscenes`' writes of `CurOwner[4]` and `[5]` past it clear the next cutscene instance's
   links (s64o's finding; step 13 carves the whole record). With s64o's commit for it applied to this step's exe
   (for the check, not in this branch) the three are identical to the end again.

   - **The harness's debug line** (`BH_REPLAY_DEBUG`, port/replay/state.cpp) read a target's flag word (the
     auto-aim list's hash `tl` and the ability targets `aN`) at 0x24 in `TargetInfo`, cl's offset; on x86_64 the
     word is at 0x30, after three 8-byte pointers, so the two builds' debug lines parted at pad1's frame 1802 over
     nothing. **Fixed:** the word after `Max` by `offsetof` (a macro, so the i686 object is the same: a static
     function there changed clang's register allocation in the whole function); with it pad1's debug lines are
     the same in both builds up to frame 4765.
   - **pad1's frame 4768: a target let go.** The state line's first difference is the player's position at 4768;
     the debug lines (harness fixed) are the same through 4765, then the player's terrain matrix differs at 4766,
     its pitch at 4767. A gdb trace of every cast in frames 4765-4766 (`DynoScene`'s ray, sphere and Bionicle
     casts and `TerrainCharacter::SimpleTerrCast`, each call's inputs and outputs) has the same calls with the
     same results in both builds up to one ray cast that only x86_64 makes, from `TargetManager::FindBestTarget`
     called by `FPSPlayer::ProcessTarget` (player.cpp: the target search when no target is held); i686 still
     held the target it found a frame earlier. `ProcessTarget` lets a target go when `TARGET_GONE` says its
     creature isn't targetable, and that macro read the creature's flag word at the raw offset 0xf20, cl's
     place of `Flags2` (`Targetable` is its 0x4000); on x86_64 `Flags2` is further on, so the read took another
     field and let the target go. **Fixed:** `((Creature *)...)->Flags2` (the same offset under cl and on i686;
     no object differs). With it pad1 is identical to the end.
   - **Not the cause** (ruled out on the way): floating point and the C library (a gdb trace of the main
     thread's libm calls in frames 4764-4768: the game's `sinf`, `cosf` and `atan2f` take the same arguments and
     give the same results in both builds until the frame after the parting; the results that differ are the port
     mixer's `acos` and `pow`, port/mixer/mixer.c's 3D pan and millibel gain, double functions that i686's glibc
     computes on the x87 at the 24-bit precision DXVK sets: sound, not game state), and the Dyno solver's
     constraint room, then larger on x86_64 with this step's pool (`Agent::AddConstraints` is not called in pad1's
     first 4770 frames in either build; i686's room since, 5 below). No difference in these replays is floating
     point's.

5. **The solver's room as i686's** (the maintainer's decision of 2026-12-28: the pool stays twice cl's, the contact
   limit is i686's). **Built:** the pool also counts what it would hold where pointers are 4 bytes
   (gameapi/DynoSDK/Toolkit/Memory.h, `Memory_Pool32`): i686's bump pointer, moved by each record's i686 size the way
   `Alloc` (in 16-byte classes, off the class's free list when i686's has a block), `Alloc16` and `AllocLarge` move
   it, from a start on 16 bytes (the exe's pool is at 0x670020), and the length of each of i686's free lists. Where
   pointers are 8 bytes every carve takes the i686 size as a second argument (`DYNO_SIZE32_ARG`, `DYNO_SIZE32_OF`):
   the pooled classes' `new` and `delete` (`DynoMem<T>`) the record's `DynoSize32<T>`, which each record's header
   gives after the record with `DYNO_SIZE32(T, n)`, a size checked against `sizeof(T)` where pointers are 4 bytes (27
   records: the scene, its bodies, masses, shapes, joints, colliders, islands, agents, materials, platforms and
   special objects, the broad phase with its encounters, pairs and end points, the editor's rigid bodies,
   `Constraint`); the large carves the count times it; a compound shape's child list 4 bytes a child; the
   one-argument forms their own size (the contact builders' `Memory::Alloc(sizeof(ContactPoint2))`, 0x60 bytes in
   both layouts, checked there; the arrays of vectors). `EllipseGeom`'s `new` and `delete` are `SphereGeom`'s, as in
   the exe (the same 16-byte class, checked). `Island::Evolve` takes the lesser of its own room and i686's, `(0x2a800
   - count) / 160` in i686's 32-bit arithmetic. The MSVC build and the i686 objects are the same (the sizes and their
   checks are constants; the count, the second arguments and the cap are behind the seam).

   Checked with a gdb script at `DynoScene::SolveConstraints`'s first instruction (the solver, just after
   `Island::Evolve` sets the room), on both builds over the same replay, logging each new room: on i686 the bump
   pointer from the pool's start rounded up to 16 bytes, on x86_64 the count. Over pad1 and hub1 (241 calls each, two
   rooms each: the solver runs while a scene's bodies settle) the count is i686's byte for byte: 50,720 bytes in the
   hub (pad1 from frame 1800, hub1 from 2652) and 111,616 in Piraka Bluff (from 3885 and 6505; the 111,620 of 1
   above, read from the unrounded start). The rooms: 390 in both builds in Piraka Bluff (x86_64's own 930), but 771
   on x86_64 against i686's 770 in the hub (x86_64's own 1433). That one is the pool's start: i686's static array
   lies where its link puts it, now 12 bytes past 16 (0x...3c; the clang-cl exe's too, 0x3258fbc; x86_64's own pool
   is on 16), so its first carve skips 4 bytes, and its room is one constraint less than the exe's whenever the bytes
   used from the rounded start are a multiple of 160 (50,720 is 317 times 160). The count models the exe's start, the
   one fixed point; i686's room is the exe's when its pool starts on 16 bytes too (a decision for the maintainer: it
   changes the i686 object). **Decided and built** in step 14: every build's pool starts on 16, and the rooms are
   the exe's.

**Step 13, a reference segment's cutscene table, the buffers that failed to create, and the sizes scan64 can't
see** (s64o, 2026-12-28; the maintainer's three decisions of that day: the table carved by its size, a buffer that
failed to create skipped, and step 11's three follow-up forms swept by hand, with a scan64 pattern for any form a
pattern can find reliably).

1. **The table** (levelmgr.cpp `FindPuzzleCutscenes`; [linux.md](linux.md) 1.32). The original carves and clears
   0x28 bytes for a `PUZZLEREFCUTSCENES` of 0x30 under cl (the PS2's table had four owners; the PC's has six). The
   port builds carve and clear the whole struct. On i686 the next carve rounds up to the same 16-byte boundary,
   so nothing carved after the table moves. On x86_64 the old carve was 0x50 of 0x60, and `CurOwner[4]` and `[5]`
   were the next cutscene instance's `next` and `prev`. Now everything carved after a reference segment's table
   moves by 16 bytes for each table: its cutscene instances, the next segment's table and `FindShootable`'s
   carves. No replay state line or save holds an address, so neither sees the move (the three replays are
   identical).
2. **The buffers that failed to create** (nugscn.c, nuhgobj.c, port/loaders/ghg.c, nurndritem.cpp; linux.md
   1.32). The loaders skip a NULL buffer (no lock, copy or unlock). The five draws return before they bind
   anything for a geometry whose stream-0 buffer is NULL, or whose index buffer is NULL where the draw is
   indexed (`bh_geom_unbuffered`). Every release goes through the NULL-safe `d3dRelease`. port/loaders/ghg.c's
   loop is the one the port builds run for objects (`NuGHGFixup` returns `bh_ghg_fixup`), so it is in scope
   (the integrator's reading of the decision: a failed create or lock is never used).
3. **The sweep** (by hand, with throwaway scripts over src/; build/scratch only). For each of step 11's three
   forms: what was found wrong on x86_64, and what was checked and found right, with the reason.

   **(a) A size computed into a variable of another name**, or passed through a wrapper that scan64's
   `SIZE_ARGS` doesn't list. Every assignment of a literal or a count times a literal was followed to its use as
   a size, carve or allocation argument, and every allocator-like function (`*Alloc*`) was checked for literal
   size arguments.

   | where | size | verdict |
   |---|---|---|
   | cutscn.cpp `CutSceneManager::xfnDir` | `Func_49f790(8, 16)`, a `preLoadCSDir` (two pointers) from the CFG pool | **wrong on x86_64**: its `Next` went over the first 8 bytes of the folder name, which is carved next. Now `sizeof(preLoadCSDir)`, with a `BH_LAYOUT32` check that it is 8 |
   | frontend.cpp `CShopRoom::ReadShopCFG` | `Func_49f790(0xc60, 16)` | right: six `TOACFG`s of 33 `TOAUPGRADEINFO`s (ints and a float), 528 bytes each on both sizes; in `SIZE32_ALLOW` |
   | main.cpp:680, the pad recorder | `n * 0x4b0` (inside the alignment's parentheses, which scan64's carve pattern skips) | right: its consumer is a stub (`NuPCEmptyFolded`) and the mode a debug one |
   | gamesys.cpp `PadRecBufferSize` | 0x54600 | right: file data (Test.Rec's frames) |
   | debris.c, the debris chunks | `debrischunks * 0x430`, `* 0x1b0` | right: `uv1debdata` and `uv1debdatag` hold ints and floats |
   | nurndr.c, the dwa pool | `* 0x208` | right: `DEFORMERWEIGHTSARRAY` holds ints and floats (3.5) |
   | the wrappers' callers: `VFX_Init`, `AIPathCnxControlSysCreate`, `CreateAIMessageSys`, `NuFadeObjSetup`, `NuFrustrumAllocate`, `CreateTimeBar`, `SerialiseBuffer`, the parser's arena, `NuPSFileRead` | counts and byte budgets | right: a count times `sizeof(T)` inside, or bytes |
   | `DebReAlloc(..., 0x280)` (nurain.c) | 0x280 | right: a count of debris, not bytes |
   | lev.cpp `PUZZLESFROMREF`, download.cpp's `DOWNLOADINFO` copy | literal sizes | wrong on x86_64; fixed by `sizeof` on s64n's branch (step 12) |

   **(b) A copy loop over ints or other 4-byte words across a record that holds pointers.** Every loop that
   copies through `int *`, `unsigned int *`, `float *` or `DWORD *` views, and every `*d++ = *s++` over them, was
   checked against what the record holds. None is wrong. The finds were floats' sign bits as ints (absolute
   values), matrix and vector copies (vfx_ed.c:1516 and kin: floats), pcapi.cpp's tag copies (already behind a
   seam), `ai_knows_about` (an `__int64` copied as one) and rtl.c's light-set write, sized by `sizeof`.

   **(c) A buffer declared with a literal size that holds records with pointers.** Each `char`/`unsigned char`
   array of a literal extent that is carved into records was checked. Where the records hold pointers, the
   buffer's peak was measured on i686 (an instrumented exe, not committed; the levels by `playgame run --level`,
   the hub by hub1's replay).

   | buffer | holds | verdict |
   |---|---|---|
   | nuportal_gen.c `fstackmem[9182]` | `NUFRUSTRUM`s (0xa0 bytes on i686; 168, aligned to 176, on x86_64) and their planes; unchecked on PC | **wrong on x86_64** in what it holds: 16 bytes fewer per frustum's room, with no check. Peak 2464 bytes (hub1), 1120 (the levels). Now 9182 plus 16 bytes for each of the 57 frustums that fit cl's size (`FSTACKMEM_SIZE`, 9182 on i686), so the same frustums fit |
   | scenemgr.cpp `physic_mem_buffer[0x2a800]` | the Dyno scene's bodies, shapes, colliders and pairs, then its constraints in what is left | wrong on x86_64 (peak 111624 of 174080 on i686 in Water1; x86_64 Water1 overruns it at the start, in `AddCollider`); fixed on s64n's branch (`BH_DYNO_POOL_BYTES`, step 12) |
   | gameai.cpp, the AI system's buffer (0x20000) | paths, areas, locators, creatures | wrong on x86_64; fixed on s64n's branch (`BH_AI_BUFFER_BYTES`, step 12) |
   | readcfg.cpp `DataPool[0x1b800]` | strings, the shop's `TOACFG`s (no pointers) and the preload folders' records (two pointers, 8 more bytes each on x86_64: (a) above) | right: `readcfgAlloc` checks its end and fails rather than overrun, and the peak (104928 of 112640 in hub1, 92643 in Stronghold2) grows on x86_64 only by those records' 8 bytes |
   | effectsmgr.cpp's VFX cutscene blocks (`VFX_Init(..., 20, 0x1000, ...)`, a memblk of 0x1000-byte blocks) | one `instNUGCUTSCENE` and its systems each, carved with no end check | right on x86_64 by a bound: VFX.cfg's 42 cutscene keys name 32 cutscenes; the 31 in bionicle.dat are at most 2164 bytes each (the other isn't there, and its key finds nothing). Each in-file rigid, character or locator is at least 0x5c bytes, and each makes an instance record of at most 32 bytes on x86_64 (64 with a look-at), so an instance is at most about 2 KB there (336 for the scene, 24 or less for each system). No VFX cutscene fired in the runs. **Measured** (step 14): with the shipped data none can fire. The cutscene list the game reads (bionicle.cfgc's, cutscenes.cfg's with its beam lines commented out) has only `BROOTAKA_SWORD`, which no key names, and no level's cutscene has a key's name, so every key's handle stays NULL (Water1: 8 cutscenes asked for, none loaded, no instance). With a test data mod that adds `ringwave_iceblast` and `streak` (the white Toa's `ICEHIT`) to the list, both fired in Water1: 288 bytes of the 4096-byte block on i686, 384 on x86_64. **The mod's crash is the data's** (step 15): with `MUZZ_BLUE_ELEC`'s line too, the original and the MSVC exe under Wine fault as the port builds do, at Water1's loading screen. Its scene, muzz_blue_elec.nup, is in an older layout (material records of 176 bytes; the PC reads 0x214 a material), so the second of its two materials is read from the blocks after the set, and its render list (`rs`) is 0xffffffff from them: the next frame's `NuMtlRenderItems` draws it (the original and the MSVC exe fault one call earlier, in `NuTexSetMtl`). The other four level-loaded scenes are of the PC's layout and load and play |
   | pcapi.cpp `pc_scratchpad` (0x4000), shader_parser.cpp's `block[300]`, the system font's buffer, nurndr.c's `nurndr_vtxbuf` (0x2000), the text buffers | floats, matrices, chars, file data | right: no pointers |

   **Found beside the three forms** (raw offsets scan64 missed until 4 below):
   - creature.cpp `Creature::DefaultMoveMagnetism`: `*(VuVec *)(*(char **)((char *)TERRCHAR(this).Body + 0x10) +
     0x20)`, the body's rigid mass's linear velocity on i686. On x86_64, 0x10 is the body's `Geometry`. **Wrong
     on x86_64**: now `Body->MyRigidMass->LinearVelocity`, with `BH_LAYOUT32` checks of both offsets.
   - WeaponManager.cpp, the Lego bullets: `(NUHSPECIAL *)((char *)TheEffectsManager - 4) + (LegoIndx + Lego * 6)`
     is `&LegoObj[LegoIndx + (Lego - 1) * 6]` on i686 (`LegoObj` at 0x44, 12 bytes each). **Wrong on x86_64**
     (0x88 and 24 there): now by `LegoObj` under `__clang__`, with a check.
   - creature.cpp, twice: `(FPSPlayer *)((char *)Opponent - 0x10)`, the player from its `Creature` base. Right on
     both sizes (the base is at 16 in both); `static_cast` under `__clang__`.

   The i686 objects are unchanged by all of (a) to (c): the exe's .text, .data and .rodata are byte-identical to
   13b's.
4. **scan64's patterns** (tools/scan64.py, tools/scan64_test.py: 16 cases, 160 to 176). Each form that a
   pattern finds without false hits:
   - a base that is a call's result with a member chain (`TI(Id)->DamageFnDataParent` in player.cpp's
     `TARGET_GONE`, s64n's; `TERRCHAR(this).Body` above): `BASE` in the rawoff, rawaddr and indexed forms.
   - an address back from a pointer (`(char *)p - 0x10`, `(T *)((char *)p - 4) + i`): `CHAR_MINUS`, as rawaddr
     (rawoff when dereferenced).
   - a view's first pad named `pad` or `unknown...` past an access specifier or a preprocessor line (support.cpp's
     stand-in `GUIWindow`, `class GUIWindow { public: char pad[0x54];`, s64n's): `VIEW_SKIP`, `views()`.
   - the CFG pool's allocators (`readcfgAlloc`, `Func_49f790`) in `SIZE_ARGS`.
   The ratchet records the rise these patterns find on main: player.cpp's macro (rawoff-macro-port 1, its uses
   4) and support.cpp's view (rawview-port 2 with nulight.h's). s64n fixes both on its branch, so the counts fall
   to 0 when it is merged (`--update` then records it). Not a pattern: (a)'s variables and (b)'s loops (a size
   variable's use, and what a copied record holds, need the types), and (c)'s buffers (whether a `char` array is
   carved into records with pointers needs its users).

Checked after each step: `tools/gate.py --same-exe --syntax64` GATE PASS (exact 6293 to 6293, .text and .data the
same, syntax64 39 of 39); `tools/scan64.py --check` (13d: after the recorded rise); the i686 objects compared with
main's (13a: levelmgr.cpp.o; 13b: nugscn.c.o, nuhgobj.c.o, nurndritem.cpp.o, ghg.c.o; 13c and 13d: none); the
x86_64 build compiles and links. 13a and 13b: the i686 build replays hub1, pad1 and whub2 identically (9142, 5859
and 21870 frames, with `BH_DAT_CHECK` on: none FAIL) and passes tools/smoke_linux.py (18 of 18); with every fifth
loader buffer failed on purpose (a test exe), pad1 replays identically and nothing faults. The i686 exe of 13c and
13d is 13b's (.text, .data and .rodata byte-identical), so those runs stand for it. The x86_64 build passes
tools/smoke_linux.py (18 of 18) and the title check after 13b and after 13d. After the last src/ change the
clang-cl exe passes tools/smoke.py (18 of 18 on the smoke's own retry; the first run's 05-shop-left was 0.211 by
colour, against a maximum of 0.20).

Next for x86_64: the saves' byte check (3.6); a run that fires a VFX cutscene, to measure what the bound in (c)
gives.

**Step 14, the Dyno pool on 16 bytes, `--level Hub`, a VFX cutscene measured, and the flash helper's window by its
type** (s64p, 2026-12-28; the maintainer's four decisions of that day: the pool aligned on 16 bytes in the clang
builds, with step 12's room probe rerun; the `--level Hub` crash checked against the original; a VFX cutscene made
to fire and measured; support.cpp's stand-in `GUIWindow` replaced by the real class).

1. **The Dyno pool on 16 bytes** (scenemgr.cpp `physic_mem_buffer`; [linux.md](linux.md) 1.33). Under `__clang__` the
   array is `__attribute__((aligned(16)))` (`BH_DYNO_POOL_ALIGN`, empty under cl), as the exe's at 0x670020. i686's
   pool moved from 12 bytes past 16 to 0x...660, the clang-cl exe's from 0x3258fbc to 0x3258fc0; x86_64's was on
   16 already (the psABI aligns a global array of 16 bytes or more on 16). The objects: scenemgr.cpp.o on i686 and
   scenemgr.cpp.obj in the clang-cl build, each with its `.bss` aligned on 16 and 4 bytes longer; the code is the
   same. Step 12's probe (a gdb Python breakpoint at `DynoScene::SolveConstraints`), run this time through
   `tools/replay.py` so that each run also gives the replay's verdict:

   | replay, build | frame | room | bytes used from the pool's start | i686 start's misalignment / x86_64's own room |
   |---|---:|---:|---:|---:|
   | pad1, i686 | 1800 (the hub) | **771** (770 before) | 50,720 | 0 (4 before) |
   | pad1, i686 | 3885 (Piraka Bluff) | 390 | 111,616 | 0 |
   | pad1, x86_64 | 1800 | 771 | 50,720 (i686's count) | 1433 |
   | pad1, x86_64 | 3885 | 390 | 111,616 | 930 |
   | hub1, i686 | 2652 / 6505 | 771 / 390 | 50,720 / 111,616 | 0 |
   | hub1, x86_64 | 2652 / 6505 | 771 / 390 | 50,720 / 111,616 | 1433 / 930 |

   The exe's arithmetic gives the same rooms: (0x2a800 - 50,720) / 160 = 771 and (0x2a800 - 111,616) / 160 = 390
   (390.4). Each replay calls the solver 241 times, with two rooms. The four replays under the probe are
   identical to the references (hub1 9142 frames, pad1 5859; i686 with `BH_DAT_CHECK` on, none FAIL), and so is
   whub2 (21870 frames) on both builds: the hub's one more constraint of room changes nothing they record.
2. **`--level Hub`** ([running.md](running.md), "Test aids"). The original's behaviour, not ours: bionicle.cfg's
   `Hub` (slot 1) is the developers' test area `Levels/TestArea/FrontEnd/Level.cfg`, with the extra things
   `HubCode` (for which `AddLevelExtraThing` creates nothing) and `Camera` but no `Standard`, so no level manager
   exists and `GameAI::Reset` calls `DAT_006517c0->FindColSplineMessages()` through NULL
   (`NumEdgeCollisionSplines` is at 0x970). Under Wine the original page-faults reading 0x970 at 0x470294
   (`FindColSplineMessages`+4, `mov eax, [edi+0x970]`, edi 0), and the MSVC exe on the same instruction (0x47e184).
   The hub is `frontend_hub` (slot 3): `--level frontend_hub` went into the portal room on the original under Wine
   and on the i686 build. No code change; whether playgame should refuse `Hub` is the maintainer's call.
3. **A VFX cutscene measured** (step 13 (c)'s row). With an instrumented exe (not committed: a log line after the
   `instNuGCutSceneCreate` of `VFX_Process`'s cutscene key, giving the bytes carved from the block's start and the
   instance's `MemSize`, and lines at the request, the list's parse and each load) through Water1 with `--cheats
   invincible,alltoa` and a route of walks, fire and Toa changes (Num 0):
   - **With the shipped data no VFX cutscene can fire.** A key's cutscene is loaded on request by name
     (`VFX_RequestCutscenes` for a loaded weapon's bullet VFX and a creature's death VFX, then
     `CutSceneManager::LoadVFXCutscene`), from the cutscene list. The list the game reads is bionicle.cfgc's (the
     condensed config: `cfgc` in the default line), which is cutscenes.cfg's `CUTSCENELIST` with its eleven beam
     weapon lines commented out: it has only `BROOTAKA_SWORD`, which no VFX key names. No level's `CUTSCENE` (792
     names) has a key's name either (`VFX_CutsceneLoaded` is told of every cutscene loaded). Water1 asks for 8
     (`red_streak`, `electric_red_centerfan`, `blastsphere`, `ringwavetex` of `FRAGBOMBEXPLO`; `MUZZ_BLUE_ELEC`
     twice; `ringwave_iceblast` and `streak` of `ICEHIT`), finds none in the list, and makes no instance, on both
     builds. So in a normal game the 20 blocks are never carved.
   - **Made to fire with a data mod** (a test one, under build/scratch only: a `BH_PLUGINS=ON` exe and a plugin
     folder whose `data/bionicle.cfgc` adds `CUTSCENE "X" "X.cu2" "" "X.gsc"` for `ringwave_iceblast` and `streak`;
     both files are in the dat, in `Levels\TestArea\cutscene_assets\`). They are the white Toa's detonation
     (`White1`'s `DETONATEVFX ICEHIT`) and load into the weapon's buffer. Both fired in Water1: on i686 16
     instances, each 288 bytes of its 4096-byte block; on x86_64 32 instances, each 384 bytes. The blocks are
     right on both, as step 13's bound said (at most about 2 KB on x86_64 for the largest file). Adding the
     level-loaded four of `FRAGBOMBEXPLO` and `MUZZ_BLUE_ELEC` (scenes only) crashed the i686 build 3 s into the
     loading screen (SIGSEGV in `NuRndrItem` under `LoadingScreenLoop_MainIntro`); not followed, since the
     shipped game never lists them.
4. **The flash helper's window by its type** (support.cpp `AlternateFlashGuiWindows`). support.cpp includes
   gui/guimaker/guimaker.h for the real `GUIWindow`, in place of the stand-in (a pad to `active`, ten placeholder
   virtuals before `Activate`). guimaker.h's `CStack` and the editor's (edlevel/edbase.h, through edspline.h) are
   two templates of one name, guimaker.h's with a `this != NULL` test in its constructor, which is why the stand-in
   existed: guimaker.h's is read in support.cpp under another name (`#define CStack GuiCStack` around the include;
   support.cpp uses neither). scan64's rawview-port falls from 2 to 1 (nulight.h's view is left), recorded in
   tools/scan64-baseline.tsv. support.cpp.o is the same on i686 and x86_64 (debug info stripped), and so are both
   exes. The clang-cl object changes: clang-cl emits guimaker.h's unused inline functions as COMDATs, and the
   renamed stack's constructor is one no other object has, so lld-link, which doesn't drop unreferenced sections
   when it writes debug info, keeps it: one dead function in the clang-cl exe.

Checked after each step: `tools/gate.py --same-exe --syntax64` GATE PASS (exact 6293 to 6293, .text and .data the
same, syntax64 39 of 39) and `tools/scan64.py --check` (14d: after the recorded fall); the i686 objects compared
with main's (14a: scenemgr.cpp.o; 14d: none), the clang-cl objects (14a: scenemgr.cpp.obj; 14d: support.cpp.obj).
On 14a's exes: the three reference replays identical on i686 (with `BH_DAT_CHECK` on: none FAIL) and on x86_64,
`tools/smoke_linux.py` 18 of 18 on both, the x86_64 title check. 14b and 14c change no code, and 14d's stripped
exes are 14a's, so those runs stand for them. After the last src/ change the clang-cl exe passes `tools/smoke.py`
(18 of 18, no retry).

Next for x86_64: nulight.h's view (rawview-port 1); whether the level-loaded VFX cutscenes' crash with a data
mod's list is ours (it needs a mod on both builds to compare, since the original reads no loose files).

**Step 15, `--level Hub` refused, the VFX data mod's crash found to be the data's, and the light slot by its type**
(s64q, 2026-12-28; the maintainer's three decisions of that day: playgame refuses `--level Hub`; whose the crash of
step 14's mod lists with the level-loaded VFX cutscenes is; nulight.h's `NULIGHTSLOT` by its real type).

1. **playgame refuses `--level Hub`** (`start` and `run`, Wine and Linux, every exe, any case) before it starts
   anything, with a message that names the developers' test area, its crash on the original too, and `frontend_hub`
   ([running.md](running.md), "Test aids"; its `--help` says so). Nothing else of playgame changes: `--level
   frontend_hub` (the portal room) and `--level Water1` (played) still start, one Linux run each.
2. **The data mod's crash is the data's.** Step 14's v3 and v4 lists (not kept; v3 rebuilt as v5's lines plus
   `red_streak`, `electric_red_centerfan`, `blastsphere`, `ringwavetex` and `MUZZ_BLUE_ELEC`, the five Water1 loads
   into the level's memory) crashed the i686 build 3 s into Water1's loading screen.
   - **The list is valid in form.** Each line is `CUTSCENE "X" "X.cu2" "" "X.gsc"`, as the original's own `ICE_BEAM`
     line (cutscenes.cfg) for a cutscene whose files are a .cu2 and a .nup: `xfnCutscene` takes a word by its
     extension (.cu2 the cutscene, .gsc the scene, .ghg a character) and `NuGScnRead` loads a .gsc as the .nup of
     that name. Every name is a VFX key's (the loader's log matched each to a key), every file is in the dat, and
     every scene is a `NU20` file.
   - **But one scene is in an older layout.** muzz_blue_elec.nup's material set (`MS00`) says 2 materials in a
     block of 384 bytes: 16 bytes, then records of 176 bytes. The PC's `ReadMaterialSet` takes 0x214 bytes a
     material (ringwavetex.nup: 1 in 560 = 16 + 0x214 + 12). The second material is read from the blocks after the
     set (`OBJ0`, `INST`, `SPEC`), its first 20 bytes are 0xff, and `NuMtlInsert` links it into `smlist[0]` with
     `rs`, its render list, 0xffffffff. The next frame's `NuMtlRenderItems` draws that list. Found with gdb on the
     i686 build: the crash under `NOBGLOAD` too (the load in the frame loop: no race), then a watchpoint on the material
     (`bh_mtl_from_file` copies the file's bytes, `NuMtlInsert` links it). The other four level-loaded scenes are of
     the PC's layout.
   - **The same data on every build.** The mod's bionicle.cfgc went into a copy of the dat (`tools/datfile.py
     patch`, below), read through the game's `path` switch; under Wine `WINEDEBUG=trace+file` showed the copy
     opened. Water1 with `--level`:

     | exe | list | result |
     |---|---|---|
     | i686 (s64p's instrumented `BH_PLUGINS=ON` exe, the mod folder; and this branch's, the dat's copy) | v3 | SIGSEGV at 0x7 (`item` 0xffffffff, `flags` at 8) in `NuRndrItem`, from `NuMtlRenderItems` and `LoadingScreenLoop_MainIntro` |
     | x86_64 (the same two ways) | v3 | SIGSEGV at 0x10000000b (0xffffffff zero-extended, `flags` at 0xc), the same chain |
     | the MSVC exe under Wine | v3 | page fault reading 0 at `NuTexSetMtl`+0x12a (0x58ac9a), 78 s in, called from `NuMtlRenderItems`+0x3d with ESI (`rs`) 0xffffffff, ECX (`tid`) 0x8000, EDX (`anim_textures`) 0 |
     | the original under Wine | v3 | the same at 0x54c09a (its `NuTexSetMtl`+0x12a), the same registers |
     | i686 (s64p's exe) | v3 without `MUZZ_BLUE_ELEC` | plays: the four `FRAGBOMBEXPLO` scenes load, `ICEHIT` fires (16 instances) |
     | the MSVC exe under Wine | v3 without `MUZZ_BLUE_ELEC` | plays (3 minutes) |
     | i686 (s64p's exe) | only `MUZZ_BLUE_ELEC` added to the shipped list | the crash |

     The exes under Wine fault one call before the port builds, on the same material: they read the scene in
     place, so that record is the bytes of the blocks after it, which the loader goes on working on, and its
     `anim_textures` is NULL when it is drawn (EDX); the port's loader copies each material out of the file
     (`bh_gscn_mtl`), so its copy keeps `ReadTextureSet`'s textures and the draw goes on to the item.
   - **In the dat:** 61 of the 251 scenes have the older records (a material set whose count doesn't fit its
     block): 51 in `Levels\TestArea\cutscene_assets\`, among them the scenes of five cutscenes VFX keys name
     (`MUZZ_BLUE_ELEC`, `ice_beamflash`, `electric_surround`, `green2_spikes`, `star_green`) and `BROOTAKA_SWORD`'s,
     whose shipped line names no scene; the rest in test folders, none a level's own. So the game's behaviour with
     that data, the original's as well: no code change. Recorded in step 13 (c)'s row and [running.md](running.md)
     ("Data mods without plugins").
   - **`tools/datfile.py patch [--dat DAT] --out NEWDAT PATH=FILE...`**, new: a copy of the dat in which PATH holds
     FILE (FILE appended, a new header, the start pointed at it), never in the dat's folder. For a data mod on an
     exe without the plugins' overlay: the game takes the copy's folder with `path`, an absolute path of at most 63
     characters (it is copied into the 64-byte `app_path`; a relative `..\` is folded away by `NuFileReldirFix`).
3. **The light slot by its type** (nulight.h). `NULIGHTSLOT`'s 0x94-byte pad is now the PS2 prototype's `PLIGHT`
   (`NULIGHT` `l`, 0x88 bytes: type, flags, ambient, diffuse and specular colours, range, falloff, attenuation, a
   matrix, inner and outer; then `ix` and `assigned`), one word more (`unknown_90`) and the PC's `next` and `last`:
   0x9c bytes, held by a size typedef. `NULIGHT` and `NULIGHTTYPE` are the prototype's (stdump's types.h), with no
   pointers, so every build lays the slot out alike. In the PC exe only `NuLightInit` touches the slots (it clears
   and links them: no other instruction refers to the array, its two list heads or its count), so where the PC's
   word sits is a guess, and the header says so. scan64's rawview-port falls from 1 to 0, recorded in
   tools/scan64-baseline.tsv: every port kind of scan64's ratchet is now 0.

Checked after each step: `tools/gate.py --same-exe --syntax64` GATE PASS (exact 6293, `.text` and `.data` the
same, syntax64 39 on 39), `tools/scan64.py --check` OK (lower at (3), recorded), and every i686 and x86_64 object
the same as main's with debug info stripped (0 of 592, 0 of 594); for (3) the clang-cl objects of nulight.h's four
users the same with main's header and with this one (debug sections stripped, the time stamp zeroed). On the
branch's exes: i686 `tools/smoke_linux.py` PASS (18 of 18) and hub1, pad1 and whub2 `IDENTICAL` (9142, 5859 and
21870 frames), each with `BH_DAT_CHECK` and no failed check; x86_64 `tools/title_linux.py` PASS and
`tools/smoke_linux.py --exe build-linux64/bionicle` PASS (18 of 18). Not run: the three replays on x86_64 and the
clang-cl exe's `tools/smoke.py` (the machine's free disk fell under the runs' floor mid-suite, by others' use);
this step changes no code they run but playgame's `--level` check, which neither passes. `tools/linkcheck.py`
passes.

Next for x86_64: nothing left from this step; scan64's port kinds are all 0.

**Step 16, the plugin ABI on x86_64, and the editor checked** (plug64, 2026-12-28; the maintainer's decision of
that day: the next units include the plugin ABI on x86_64, section 5 item 8).

1. **The ABI's x86_64 table.** sdk/tests/abi_layout.c states the x86_64 layout beside the i686 one, which is
   unchanged: each struct's size, alignment and member offsets as clang computes them for x86_64-unknown-linux-gnu
   (145 numbers, as i686's). Where a pointer is, they double and align to 8: `bh_str` 16 bytes (`len` at 8),
   `bh_core` 56, `bh_plugin_desc` 48, `bh_gui_action` 64, `bh_gui_query` 80; the structs without pointers
   (`bh_vec3`, `bh_damage`, `bh_pad`, `bh_input`, the shootable and puzzle payloads) are i686's. tools/bindgen-sdk.sh
   --check compares each table with bindgen's layout for its architecture (bindings_x86.rs, bindings_x86_64.rs).
   sdk/check.sh compiles the header and abi_layout.c for x86_64-unknown-linux-gnu, runs the manifest test built for
   x86_64, and stages the Rust examples (hello, hello-panic, halve-damage, event-logger, gui-demo, test-api) and a
   plugin made by sdk/new-plugin.sh from the template (its mock-host test first) for x86_64-unknown-linux-gnu, each
   library checked as an x86-64 ELF64 that exports only `bh_plugin_entry`. The ABI itself is unchanged: no table,
   order or size of i686's moved, so plugins built for i686 load as before.
2. **The x86_64 game with plugins.** The x86_64 toolchain with `-DBH_PLUGINS=ON` (a folder of its own,
   build-linux64-plug) builds. Its compile showed two pointer-to-int casts in the host, src/plugin/game.cpp's
   `gui_param`: the test that a GUI action's parameter is a number (the parser stores `NuAToI`'s value in the
   pointer, sign-extended through `bh_intptr_t`) cut the pointer to 32 bits, so on x86_64 a window, an icon or a
   string whose address has its low 32 bits within 64 KB of 0 or of 4 GB would have been taken for a number. It
   now tests the whole pointer (`bh_uintptr_t`) and reads the number back through `bh_intptr_t`. On i686 the
   object's code is the same (`.text` byte for byte; the clang-cl build's types are cl's). No run can show the
   difference (it needs such an address), so it was found by the compiler alone. syntax64's ratchet configures the
   build without plugins and never saw these lines: its pass over the plugin build's compile commands
   (`tools/syntax64.py --compdb build-linux-plug/compile_commands.json`) now counts 39 lines in code, the baseline's
   39 in the same files, so the host and the game's hook points add none.
   - **Loading.** The examples built for x86_64 (`sdk/stage.sh x86_64-unknown-linux-gnu DIR hello hello-panic
     halve-damage event-logger test-api gui-demo gui-mod`) load at the boot, all seven, with their configs, their
     subscriptions, gui-demo's actions and query and gui-mod's file overlay, and shut down cleanly.
   - **`tools/replay.py test-plugins --linux --run --exe X --plugins DIR tests/replays/hub1.bhr.xz`** on x86_64
     (X the plugin exe in a folder named build-linux64 beside a build/deps64 link, so playgame takes the x86_64
     libraries): **TEST-PLUGINS PASS**, with i686's numbers (docs/plugins.md 7.4): "5 hits on the player, damage
     50 -> 25 (50%); events: creature_removed 2, creature_spawned 8, damage_applied 12, level_exit 1, level_start
     2"; "9142 frames; the first hit at frame 8511; health differs on 632 frames, nothing else; the rand() state
     compared on 9142 frames"; test-api's "4 ok lines, 1 creature handles stale after removal, 2 hits cancelled,
     the panic disabled it", and gui-mod's script calling gui-demo's action "with the number 7". Its replay without
     plugins (`BH_NO_PLUGINS=1`) is identical to the recording, 9142 frames. The same test on the i686 plugin
     build, after the host's changes, passes with the same lines, and the two builds' replays are identical, state
     and debug lines (the `rand()` state among them), every frame of all three (`tools/replay.py compare`); the
     third replay's plugins.log is the same line for line but for its folders. So the plugins see and change the
     same things on the same frames in the 64-bit game.
   - **A 32-bit plugin offered to the 64-bit game** was refused already: `dlopen` fails and the host logs
     glibc's reason, "wrong ELF class: ELFCLASS32", and goes on without it, no crash. The reason now names the
     architectures and what to build (src/plugin/loader.c: after a failed `dlopen`, the library's ELF header's
     class and machine, if they aren't the game's):
     `host: refused hello: DIR/hello/libhello.so is a 32-bit library (i686), and this game is 64-bit (x86_64):
     build the plugin for x86_64-unknown-linux-gnu (sdk/stage.sh x86_64-unknown-linux-gnu DIR)`. The i686 game
     offered an x86_64 library says the same the other way round. Any other failure keeps `dlerror`'s text.
     Both ways run (playgame run, 15 s each): two i686 libraries in the x86_64 game and an x86_64 one in the i686
     game, each refused with that line while an event-logger of the game's own architecture beside them loads; a
     file that isn't ELF still gets glibc's "file too short".
3. **The editor.** Two halves:
   - **The load-time half runs in every game.** `NuMain` initialises the level editor and registers its classes at
     the boot (main.cpp:1043, `theLevelEditor.Initalise`, `InitEditorClasses`), and every level's load reads the
     level's `.job` file through it (main.cpp:1134, `LevelEditor::Load`: the "Editors" stream, whose classes make
     the level's shootables, `EdShootable`, editor.cpp). So edlevel's stream, registry and class code and
     editor.cpp's helpers are on the play path, and x86_64 has played them since step 12: the 25 levels' openings,
     the reference replays identical to i686's, test-api's shootable checks (Water1's 259, on x86_64 as well: item 2). Its one syntax64 line
     is editor.h:38, `EdShootable`'s `operator new(size_t)` passing the size to `PoolAlloc(unsigned int)`: a
     struct's size, which fits.
   - **The interactive editor is unreachable in the shipped game.** Its frame (`edmainProcess`, `edmainRender`:
     edtools' menus, cursor and camera, edlevel's tools, the Game Flags, Game Changes and Timings menus, vfx_ed.c's
     effect editor, the `.job` save) runs only while `gui_input_blocked_65251c` is set (main.cpp:1443, 1334). Only
     `GUIMaker::Process` sets it, when `editor_launched` is, and only the GUI action `StartEditor`
     (`GUI_StartEditor`, GuiActions.cpp) sets that. No shipped GUI script calls it (the four `.guic` files in
     bionicle.dat, extracted with tools/datfile.py; strings_bio.csv has an `EDITOR` string, "Editor (dbg)", that no
     script uses), and nothing else reaches those flags: no key, switch or config line. A data mod's script could
     (a plugin build overlays `.guic` files), which nobody has tried. One edtools piece runs without it: the debug
     camera (`DbugCamera2`, and the player put where it is) moves with edcam.c from the second pad, once one of the
     debug switches (`DEBUG`, `DBUG`, `DBUGDRAW`, `STEP@`, `loz`, `lozcd`) sets `GameDebug.Enabled` and pad 2
     turns it on. **So the interactive editor can wait.** Its x86_64 risks, for when it matters: syntax64's rows
     are editor.h's one line in those files (above) and two in vfx_ed.c, the effect editor it opens (an effect
     key's handle passed as an `int`, a `strlen` into an `int`); scan64's kinds in those files: no asm the port
     builds compile (edspline.cpp's 20 asm lines are cl's), no raw offsets or views, no `size32-port` line (24
     `size32` lines, all on its allow list), 10 layout checks (gated by `BH_LAYOUT32` where they hold pointers),
     one union of a pointer and an int (edbase.h:239), 11 `fnptr_int` matches (`(int)` casts of font metrics, not
     pointers) and 5 `memfn` keepers (ordinary C++).

Checked: `tools/gate.py --same-exe --syntax64` GATE PASS after the host's change (exact 6293, `.text` and `.data`
the same, syntax64 39 on 39), `tools/scan64.py --check` OK, `sdk/check.sh` all passed (its i686 steps as before, its
x86_64 steps new). The builds without plugins compile none of the changed files (src/plugin/ is in the plugin builds
only), so their objects are main's; on the branch's i686 exe hub1, pad1 and whub2 replay `IDENTICAL` (9142, 5859 and
21870 frames) with `BH_DAT_CHECK` (1565 checks OK, none bad), and test-plugins passes on the i686 plugin build (above).
`tools/linkcheck.py` passes. **Not run:** `tools/smoke_linux.py` (i686 and x86_64), `tools/title_linux.py` and the
clang-cl plugin exe's smoke under Wine: the machine's free disk fell under the runs' 10 GB floor (by others' use) as
the i686 smoke started, so it was stopped. None of them runs a changed line but the clang-cl exe's host, whose
changed code there is the same (`bh_uintptr_t` is cl's `unsigned int`; the loader's change is outside `_WIN32`); it
was built (build-clang-plug) but not run.

Next for x86_64: the interactive editor if it ever matters (above); Windows 64 plugins only with a Windows 64 game.

**Step 17, the characters' lights: the light set's index on 8-byte pointers, and a hue check in the smoke route**
(s64r, 2026-12-29; the maintainer's decision of that day: the smoke route must catch it).

1. **What x86_64 drew.** Every character dark, the scenery, the HUD and the menus as on i686: Jaller (the player, a
   red Toa) dark grey in each scene checkpoint of the smoke route (01, 02, 03, 05, 06, 15), the shop's keeper (red,
   behind the counter) black in 04-shop and dark in 05, 06 and 15. Nothing else differed (item 5). The route passed: its
   4x3 colour check scored the x86_64 frames 0.056-0.152 (02: 0.070, under 0.2), where the fixed build scores
   0.006-0.047. The game's state doesn't depend on the lights, so the replays, which compare it, were identical.
2. **The cause.** A character is lit by the level's real-time light set (gameapi/rtl, the level's `.rtl`):
   `rtlApplySetScale` picks the strongest lights of the set at the character's position into an `RTLDATA` (the
   player's `ToyResidentManager::RtlLights`, a creature's `RtlDataMem`), whose colours and directions
   `RenderCharInst` hands to `LevelManager::SetLights`, `NuRndrSetDirectionalLights` and the render items'
   `light_col` (the shader's constants). Pickups, weapons and a few level objects ask the set the same way; the
   scenery drew as on i686. The set's lights near a position come from its index, which `IndexLights` builds after
   the set at the level's load: a grid of at most 16 x 16 cells, an array of `unsigned char *` (one a cell), then
   each cell's byte list (a count, then the lights' indices). It stepped the buffer past the array with `ptr->u32 += cnt_x * cnt_z`, 4 bytes a pointer. With 8-byte
   pointers the lists began halfway through the array: the later cells' pointers were written over the first
   cells' lists, and lists over some of those pointers. Measured with a print after the index was built (not kept),
   frontend_hub's set (65 lights, 16 x 16 cells): on x86_64 152 of the 256 lists bad (a count past the lights, or an
   index past them) and 15 pointers outside the index; on i686 none. A bad list gives a character no light (a count
   read as negative ends the walk at once) or the wrong ones, so it drew with what was left. The loader
   (`RtlLoadFile`, step 5) and the set were right; the index is built in memory, so no check of the file's
   conversion (`BH_DAT_CHECK`) could see it.
3. **The fix** (rtl.c): `ptr->u8 += index->cnt_z * index->cnt_x * sizeof(*index->buckets)`, the pointers' size.
   The MSVC exe is byte-identical (`tools/gate.py --same-exe`), the i686 object of rtl.c too (debug info stripped,
   before and after), and the clang-cl object's code and data (`llvm-objdump -s` of its sections; the COFF time
   stamp differs). With `cnt_x` first, clang's i686 code swapped `imul`'s operands (the same product), hence the
   factors' order. The array still starts on 4 bytes, as cl's code puts it: x86-64 loads a pointer from any address.
4. **scan64** (tools/scan64.py, the `size32` kind of step 11): a new form, `carve:word`, a VARIPTR's 4-byte pointer
   stepped by a count (`ptr->u32 += n`, `.s32`, `.f32`, `+=` or `-=`): n 4-byte slots, whatever they hold. Step 11's
   forms took a carve's size from a literal or `sizeof(int)` and missed this one. It finds IndexLights's line as it
   was (a selftest case) and one other in src/, nufile.c's `hdr.s32 += 2` past the dat header's version and file
   count (ints of the file: allowed). A lone `++` steps over the one int read or written there and isn't counted.
   `size32-port` stays 0.
5. **The other shots** (both builds' smoke runs of the same day, each checkpoint against the other's, as the route
   compares them with the references). Before the fix the only differences were the two characters: Jaller in every
   scene checkpoint (the share of red pixels where he stands, item 6's measure, 0.005-0.110 on x86_64 against
   0.71-0.85 on i686 at 01, 02, 03, 05, 06 and 15) and the shop's keeper (04, and in the background of 05, 06 and
   15). After it: colour distances 0.005-0.048 at 01 to 05, the red share within 0.05 of i686's at every scene
   checkpoint, the menus' text distances 0.004-0.039; 06 (0.126) and 15 (0.068) differ by the hub's dawn haze, thicker
   in the i686 run (the game clock's phase under load: another unit's replay ran beside it), and 15 by a slightly
   other view. No other material, colour or character differs.
6. **The check** (tools/smoke.py `HUE_CHECKS`, `hue_check`; [running.md](running.md), "Hue check"). In
   02-hub-shop-back, the share of the pixels of Jaller's helmet and body (a 140 x 380 region at 90,360 of the 1024 x
   768 frame) where r - g > 0.12 must be at least half the reference's (0.850). The hub's warm tint keeps r - g
   near 0.09 on the grey Toa, so the threshold sits above it. The share in each run's 02 (the fix changes no code
   of the MSVC, clang-cl and i686 builds, item 3, so their runs before it and after it are of the same code):

   | build | runs | Jaller red | the route |
   |---|---|---|---|
   | the original under Wine (the reference, 2026-12-23) | 1 | 0.850 | |
   | MSVC exe under Wine | main's of 12-28 (smoke47), this branch's, two | 0.850; 0.852, 0.851 | the second 18 of 18; the first failed 16-quit-prompt's text check, 0.050 of 0.05 (the hub behind the prompt seen from another spot) |
   | clang-cl exe under Wine | main's plugin exe of 12-28 (smoke47), this branch's | 0.853, 0.852 | pass, 18 of 18 |
   | i686 Linux | six of main's, 12-23 to 12-28; this branch's | 0.850-0.857; 0.851 | pass |
   | i686 release exe (easy1's Nix and container builds, 12-29) | 2 | 0.853, 0.861 | |
   | x86_64 before the fix | main's of 12-28 (x64check, smoke47), main's code built here | 0.005, 0.005, 0.005 | **fails at 02** (here; the other 17 pass) |
   | x86_64 after the fix | this branch's, two | 0.848, 0.850 | pass, 18 of 18 (both) |

   The good runs keep 0.848-0.861, the broken 0.005; the threshold is 0.425. Moved over the frame, the region keeps
   Jaller enough: on the reference, 60 px left or right of him still 0.495-0.66 (0.85 in place), and the broken frame
   stays under 0.04 anywhere near. In the route's other light (the day at 01, the shop's dawn at 05, 06, 15) the same
   region holds 0.73-0.79 on the reference and 0.08-0.11 on the broken build, so a phase moved by load (05-shop-left's
   case) leaves the check far from its threshold.

Checked: `tools/gate.py --same-exe --syntax64` GATE PASS (exact 6298 on 6298, `.text` and `.data` the same, syntax64
39 on 39); `tools/scan64.py --check` OK and tools/scan64_test.py 184 of 184; rtl.c's i686 object the same, the
clang-cl object's code and data the same (item 3). On the branch's exes: `tools/smoke_linux.py` PASS on i686 (18 of
18) and on x86_64 (18 of 18, twice), and the x86_64 exe of main's code FAIL at 02 alone; hub1, pad1 and whub2
`IDENTICAL` on both (9142, 5859 and 21870 frames); `tools/title_linux.py` on x86_64 PASS; `tools/smoke.py` on the
clang-cl exe PASS (18 of 18) and on build/Bionicle.exe PASS (18 of 18; an earlier run failed 16-quit-prompt alone, by
0.050 of 0.05, the item 6 table). `tools/linkcheck.py` passes.

Next for x86_64: nothing left from this step. The route checks one character's hue; the shop's keeper (04-shop)
could have a check of its own if another character's look ever needs one.

## 6. Risks

- **What the compiler can't see.** Pointers kept in `int` without a cast (memcpy, VARIPTR,
  `int x[4]` arrays, unknown struct runs such as `unknown_0c`, `Field0a4`, `DAT_` globals): found only
  by running. The heaps-above-4-GB mode turns them into early crashes.
- **Unknown layouts.** Raw offsets and in-place data into structs the decompilation only partly
  names; each needs the field identified before it can move.
- **Memory budgets** sized for 32-bit data (big buffer, heap, pools, level slots such as
  `0x200000`-byte loading-screen memory): converted data grows, and running out shows only in
  levels.
- **The matching build.** Every change has to leave cl's output identical; type changes through
  typedefs do, code changes go under `#ifndef _MSC_VER`. A missed one costs exactness, which
  tools/build.py reports.
- **Behaviour drift**: pointer keys and orders (3.11); float code is already SSE2 scalar in the
  i686 Linux build, so x86_64 doesn't change rounding.
- **Saves**: none found; the stream format is width-independent (3.6). The risk is only a future
  change that writes a struct raw.
- **Store**: the x86_64 deps' closure (Mesa, the Vulkan loader, X11 for x86_64) was 60.1 MiB to fetch
  (275.5 MiB unpacked; step 7b); the compiler pass needed nothing new.
- **Masks and casts the pass doesn't flag**: `(addr + 0xf) & 0xfffffff0` compiles without a diagnostic and
  clears an x86_64 address's upper half (step 7d fixed the 123 on `intaddr`); other 32-bit constants applied to
  addresses would show only by running.

## 7. Reproducing

In the dev shell, from the repository root (nothing is built; the configure goes to a temporary
directory):

```sh
# The compiler pass (about 10 s at -j5): writes build/scratch/audit64/syntax64-<variant>/
# summary.txt, diags.tsv (every diagnostic: kind, code/check, pattern, place, file, line) and the raw
# output. --deps: port/deps/build.sh's prefix, for the 17 port files that include SDL3, FFmpeg, DXVK
# or vkd3d headers (without it they are listed as not checked).
python3 tools/syntax64.py -j 5 --deps build/deps --out build/scratch/audit64/syntax64-lp64-deps
python3 tools/syntax64.py -j 5 --deps build/deps --variant win32fixed \
    --out build/scratch/audit64/syntax64-win32fixed-deps
# Lines rather than diagnostics:
awk -F'\t' 'NR>1 && $3=="code"{print $6":"$7}' \
    build/scratch/audit64/syntax64-lp64-deps/diags.tsv | sort -u | wc -l
# The ratchet (section 5): the lp64 count in code against tools/syntax64-baseline.tsv; --update
# records a lower one.
python3 tools/syntax64.py --check -j 3
# The text counts (asm, raw offsets, checks, long, operator new, unions, pointers to members):
python3 tools/scan64.py
python3 tools/scan64.py --list rawoff      # every match of one kind
python3 tools/scan64.py --list rawoff-port # those the clang builds compile (outside cl-only branches)
python3 tools/scan64.py --list rawaddr-port # raw-offset addresses, (T *)((char *)p + 0x..), likewise
python3 tools/scan64.py --list asm-port    # asm the clang builds compile (0 since step 3)
python3 tools/scan64_test.py              # the raw-offset and size32 patterns' and the ratchet's cases (9c, 9f, 11)
python3 tools/scan64.py --list size32-port    # sizes written for 4-byte pointers the clang builds compile (step 11)
python3 tools/scan64.py --list size32-allowed # those checked right on both sizes, each with its reason
# The raw-offset ratchet (section 5): the port builds' raw-offset kinds against tools/scan64-baseline.tsv;
# --update records a fall, --update --force a decided rise
python3 tools/scan64.py --check
# Step 3's check, the asm against its C on i686 (a few seconds; tools/asmeq/ has the programs):
python3 tools/asmeq.py
# Step 7: the x86_64 libraries, build and run (7b), the scenes' check on i686 (7c; an S line per scene in FILE):
BH_ARCH=x86_64 port/deps/build.sh
cmake -S . -B build-linux64 -G Ninja --toolchain cmake/clang-linux-x86_64.cmake -DBH_TRY_X86_64=ON
ninja -C build-linux64 -j2
tools/playgame run --linux --exe build-linux64/bionicle --timeout 60
BH_DAT_CHECK=FILE BH_DAT_CHECK_LOAD=nup tools/playgame run --linux --timeout 600
# Step 8: the x86_64 exe under gdb on a private Xvfb (port/deps/run.sh; BH_EXE is a two-line script of your own
# that runs `exec gdb -nx -batch -x CMDS --args build-linux64/bionicle "$@"`, CMDS a gdb command file ending in
# `run`, then `bt`, `info locals` and the like for the crash; gdb turns ASLR off, so addresses repeat between runs
# and a `watch -l *(long *)ADDR`, set from a breakpoint's commands once the memory exists, finds the writer of a
# corrupted word):
BH_EXE=WRAPPER BH_DEPS=build/deps64 BH_NO_SAVES=1 SDL_AUDIO_DRIVER=dummy port/deps/run.sh OUT 400
# Step 9: an AddressSanitizer build of the x86_64 exe (BH_EXE=build-linux64-asan/bionicle as above, with
# ASAN_OPTIONS=halt_on_error=0:detect_leaks=0:log_path=FILE; if the compiler's resource directory lacks the x86_64
# compiler-rt archives, point -resource-dir at a directory that has them):
CFLAGS="-fsanitize=address -fsanitize-recover=address -fno-omit-frame-pointer" CXXFLAGS="$CFLAGS" \
  LDFLAGS=-fsanitize=address cmake -S . -B build-linux64-asan -G Ninja --toolchain cmake/clang-linux-x86_64.cmake \
  -DBH_TRY_X86_64=ON
ninja -C build-linux64-asan -j2
# Step 9e: the same for the i686 Linux build. The dev shell's clang has no i386 compiler-rt: the pinned nixpkgs'
# (2.5 MiB from its binary cache) goes into a resource directory of your own, RDIR, with the clang's include/
# beside it (RDIR/include -> $(clang -print-resource-dir)/include, RDIR/lib/linux -> the store path's lib/linux).
# Its static runtime doesn't link with lld (R_386_TLS_GOTDESC), so the shared one, found through the rpath:
REV=$(python3 -c 'import json; print(json.load(open("flake.lock"))["nodes"]["nixpkgs"]["locked"]["rev"])')
nix build --out-link CRT "github:NixOS/nixpkgs/$REV#pkgsi686Linux.llvmPackages_21.compiler-rt"
F="-fsanitize=address -fsanitize-recover=address -fno-omit-frame-pointer -resource-dir=RDIR"
CFLAGS="$F" CXXFLAGS="$F" LDFLAGS="-fsanitize=address -shared-libsan -Wl,-rpath,RDIR/lib/linux -resource-dir=RDIR" \
  cmake -S . -B build-linux-asan -G Ninja --toolchain cmake/clang-linux-i686.cmake
ninja -C build-linux-asan -j2
# then the replays and the smoke route on it, with ASAN_OPTIONS=detect_leaks=0:alloc_dealloc_mismatch=0:
# halt_on_error=0:quarantine_size_mb=256:max_uar_stack_size_log=16:log_path=FILE (and ASAN_SYMBOLIZER_PATH, the dev
# shell's llvm-symbolizer). ASan's defaults (a 256 MB quarantine, and an 11 MB fake stack for each of the game's 46
# threads) take hub1 to the edge of the 32-bit process's room: one run of three stopped at frame 7841 (step 9g).
# max_uar_stack_size_log=16 makes each fake stack 710 KB, about 500 MiB less, and keeps the whole quarantine and the
# use-after-return checks (step 9h: what each option costs and what it finds; step 9g's quarantine_size_mb=0:
# detect_stack_use_after_return=0 leaves both checks out). --after -1 plays a replay on past a first difference:
tools/replay.py play --linux --run --after -1 --exe build-linux-asan/bionicle tests/replays/hub1.bhr.xz
tools/smoke_linux.py --exe build-linux-asan/bionicle --wait
# Step 9d: the display scene's converter on made-up scenes, without game data (i686, and x86_64 if build-linux64 is
# configured; DISPSCENE PASS):
python3 tools/dispscene.py
# Step 10: the D3D9 call log of two builds at the same scene (docs/linux.md 1.28): every 50th frame from 120 s on,
# with the draws' vertex and index hashes; then a diff of two frames with the same number of lines:
BH_D3D_LOG=OUT32 BH_D3D_LOG_EVERY=50 BH_D3D_LOG_FROM=120 BH_D3D_LOG_DATA=1 \
  tools/playgame run --linux --exe build-linux/bionicle --timeout 200
BH_D3D_LOG=OUT64 BH_D3D_LOG_EVERY=50 BH_D3D_LOG_FROM=120 BH_D3D_LOG_DATA=1 \
  tools/playgame run --linux --exe build-linux64/bionicle --timeout 200
wc -l OUT32/frame-*.txt OUT64/frame-*.txt
# Step 10: an older commit built for x86_64 beside the tree (its own folder; the game data and the x86_64
# libraries linked in), to bisect a change of behaviour:
mkdir -p DIR && git archive COMMIT | tar -x -C DIR && ln -s "$PWD/orig" DIR/orig && mkdir -p DIR/build && \
  ln -s "$PWD/build/deps64" DIR/build/deps64
cmake -S DIR -B DIR/build-linux64 -G Ninja --toolchain cmake/clang-linux-x86_64.cmake -DBH_TRY_X86_64=ON
ninja -C DIR/build-linux64 -j2
# Step 10: New Game to the hub and the smoke route on x86_64 (one checkpoint after another, as on i686):
tools/smoke_linux.py --exe build-linux64/bionicle --wait
# Step 11: the x86_64 title drawn and not black (about 15 s; tools/verify_merge.py's title64 runs it):
tools/title_linux.py --exe build-linux64/bionicle --wait
# Step 12: a level on x86_64 (no lock; ROUTE a playgame route of shots, walks, turns and fire), and the
# AddressSanitizer exe through it (built as in step 9 and copied to a folder of its own named build-linux64, beside
# a build/deps64 link, so playgame finds the x86_64 libraries; the new[]/delete mismatches it reports, the shader
# compiler's at the boot and the display's at the exit, are the original's code):
tools/playgame run --linux --exe build-linux64/bionicle --level Water1 --cheats invincible --route ROUTE --timeout 420
ASAN_OPTIONS=halt_on_error=0:detect_leaks=0:log_path=FILE tools/playgame run --linux \
    --exe DIR/build-linux64/bionicle --level Water1 --cheats invincible --route ROUTE --timeout 420
# Step 12: the Dyno pool's use: a script that starts `playgame run`, makes itself the subreaper
# (prctl(PR_SET_CHILD_SUBREAPER)) and reads Memory_MemPool's target from /proc/PID/mem every half second (nm's
# address plus the PIE's load address from /proc/PID/maps)
# Step 12: the solver's room against i686's: a gdb Python breakpoint at DynoScene::SolveConstraints's first
# instruction (its address from gdb.lookup_global_symbol, set once main is reached: the exe is position-independent)
# that logs the frame ('replay.c'::frame), the scene's MaxConstraints and Memory_MemPool->addr less the pool's start
# rounded up to 16 ('scenemgr.cpp'::physic_mem_buffer) on i686, Memory_Pool32.addr on x86_64, each time they change, run
# in both builds over the same replay (the exe given to playgame run is a script that starts gdb on it)
# Step 12: the reference replays on x86_64 (--after -1 plays on past a first difference; BH_REPLAY_GUI=1 names the
# GUI windows in the log when they change, BH_REPLAY_DEBUG=1 adds the debug fields; compare two logs with
# tools/replay.py compare):
tools/replay.py play --linux --run --exe build-linux64/bionicle --after -1 --log LOG tests/replays/hub1.bhr.xz
# Step 14: step 12's room probe through replay.py, which then gives the replay's verdict too: the exe given is a
# folder of its own, DIR/build-linux/bionicle (build-linux64 for x86_64), a two-line script that runs
# `exec gdb -nx -batch -x CMDS --args COPY "$@"` on a copy of the exe, beside a DIR/build/deps (deps64) link, so
# playgame finds the libraries; CMDS sources the probe and arms it at main, and the probe writes its last line
# from gdb.events.exited, so the game ends as a replay does:
tools/replay.py play --linux --run --exe DIR/build-linux/bionicle --log LOG tests/replays/pad1.bhr.xz
# Step 14: a VFX cutscene in play: an instrumented BH_PLUGINS=ON exe, and a plugin folder MODS/NAME with a
# plugin.toml (id, name, version, abi "0.3") and data/bionicle.cfgc, the dat's (tools/datfile.py extract) with
# CUTSCENE lines added under the cutscene list's DIR; ROUTE walks, fires and changes Toa (Num 0):
tools/playgame run --linux --exe DIR/build-linux/bionicle --plugins MODS --cheats invincible,alltoa \
    --level Water1 --route ROUTE --timeout 300
# Step 15: the same data mod on an exe without the plugins' overlay (the MSVC exe or the original under Wine, a
# build without BH_PLUGINS): a copy of the dat with the file replaced, in a folder DIR that also links run/game's
# Audio and Movies, read through the game's `path` (absolute, at most 63 characters; docs/running.md):
tools/datfile.py patch --out DIR/bionicle.dat bionicle.cfgc=FILE
WINEDEBUG=-all,trace+file tools/playgame start --wait --exe build/Bionicle.exe --level Water1 -- path 'Z:\...\DIR'
tools/playgame run --linux --exe build-linux64/bionicle --level Water1 -- path /.../DIR
# Step 16: the plugin ABI on x86_64: the SDK's check (the x86_64 table, the x86_64 libraries), the x86_64 plugin
# build, the examples staged for it, and the replay test, the exe copied into DIR/build-linux64/ beside a
# DIR/build/deps64 link (replay.py has no --deps); the plugin build's own syntax64 pass:
sdk/check.sh
cmake -S . -B build-linux64-plug -G Ninja --toolchain cmake/clang-linux-x86_64.cmake -DBH_TRY_X86_64=ON -DBH_PLUGINS=ON
ninja -C build-linux64-plug -j2
sdk/stage.sh x86_64-unknown-linux-gnu OUT64 halve-damage event-logger test-api gui-demo gui-mod
tools/replay.py test-plugins --linux --run --exe DIR/build-linux64/bionicle --plugins OUT64 tests/replays/hub1.bhr.xz
tools/playgame run --linux --exe build-linux64-plug/bionicle --deps build/deps64 --plugins OUT32 --timeout 60
tools/syntax64.py --compdb build-linux-plug/compile_commands.json --out DIR
# Step 16: the editor's GUI action in the game's scripts:
tools/datfile.py extract --out DIR gui/frontend.guic gui/game_global.guic gui/game_credits.guic gui/game_language.guic
```

The numbers above are from main at 1bb3d1fb with clang 21.1.8.
