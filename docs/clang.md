# The clang build

The second compiler (roadmap M5) is clang: one compiler for Windows and Linux, MSVC-style
`__asm { }` blocks accepted (`-fms-extensions`), and LLVM shared with the planned Rust plugin SDK
(Chris, 2026-12-23). `tools/build.py` stays the MSVC 7.1 matching build that reccmp and every
counting tool read; the clang build is CMake + Ninja and never writes to `build/`.

```sh
cmake -S . -B build-clang -G Ninja --toolchain cmake/clang-cl-i686.cmake
ninja -C build-clang -j4          # build-clang/Bionicle.exe, .pdb, .map
```

`-DBH_PLUGINS=ON` adds the plugin host and the game's hook points (docs/plugins.md 4.10); the default build has
neither. It needs clang-cl, lld-link, llvm-lib, cmake and ninja on PATH (the dev shell has them) and
`toolchain/msvc71` (`tools/setup_msvc.py`). The first target is Windows: `i686-pc-windows-msvc`
with clang-cl against the same MSVC 7.1 SP1 CRT, Dinkumware C++ headers and Platform SDK that
cl compiles with, linked by lld-link against 7.1's LIBCMT.

## One list of what is in the game

`CMakeLists.txt` runs `tools/cmakegen.py` at configure time. It imports `tools/build.py` and
writes `build-clang/bh-sources.cmake`: the sources (`build.sources()`), one object library per
project in `PROJECTS` with that project's include path (`build.include_dirs`) and flags,
`FILE_FLAGS` as per-file options, `LINK_FLAGS`, `SYSTEM_LIBS` and `tools/lib/*.def`. cl's flags go
through a table in `cmakegen.py`; a flag with no entry stops the configure, so a new flag in
`build.py` is decided there rather than dropped. A changed `build.py` or a new or removed source
reconfigures by itself. `/Op` has no clang counterpart and is dropped (clang without fast-math
already rounds each operation to its type).

## What the clang build adds

On top of `build.py`'s flags (`CMakeLists.txt`, `BH_CLANG_FLAGS`), so both compilers take the same
language:

| Flag | Why |
|---|---|
| `-fms-compatibility-version=13.10.6030` | `_MSC_VER` 1310 as cl 7.1 SP1; clang also turns off thread-safe statics for it, as 7.1 has none |
| `/Zc:wchar_t-` `/GR-` | 7.1's defaults (wchar_t a typedef, which changes mangling; no RTTI) |
| `/clang:-fwrapv` `-fno-delete-null-pointer-checks` | cl doesn't delete code on signed overflow or null dereferences; the second keeps `if (this != NULL)` (the list constructors) and `if (&ref)` (`RenderSphere`) |
| `-Wno-error=implicit-function-declaration` (C) | C89, as cl's C: an undeclared call declares `int f()` |
| `-Wno-error=address-of-temporary` `-Wno-error=c++11-narrowing` (C++) | cl takes `&(a + b)` and HRESULT case labels above INT_MAX in an int switch |
| `/FIcmake/clang-compat.h` | the compat header, below |

clang-cl's own defaults already match cl's where it matters: no type-based alias analysis,
MSVC volatile semantics, delayed template parsing.

`cmake/clang-compat.h` is force-included by the clang build only:

- `__inline`, `__forceinline` and (C++) `inline` carry `__attribute__((used))`. cl emits an
  inline function out of line (a COMDAT) wherever it doesn't inline a call, and other files call
  that copy: 41 C `__inline` functions (nustring.c's `NuStrCpy`), C++ ones defined in .cpp files
  (`Profile::SetPrefSFXVolume`, `FPSPlayer::GetCharacterFromSlot`) and the targets of
  `/alternatename` directives (`VuVec`'s constructor and operators, from `vfx_ed.c`). clang
  inlines every call and keeps no copy, which left 69 undefined symbols. `used` keeps each one as
  a COMDAT of selection any, as cl's; it also keeps unused static inlines (code size only).
- `bh_lvalue(x)`: cl binds a temporary to a non-const reference (`SetPos(a + b)` for
  `SetPos(VuVec &)`), which clang never does. Those calls have `bh_lvalue(a + b)` under
  `__clang__`; the temporary lives to the end of the full expression in both.

The toolchain (`cmake/clang-cl-i686.cmake`, `cmake/clang-cl-rules.cmake`) uses `/X` and `-imsvc`
for 7.1's directories only and replaces CMake's default flags (`/DWIN32 /D_WINDOWS /GR /EHsc`,
`/MD`, per-config `/O2 /DNDEBUG`). The rest is in `CMakeLists.txt`:

- **Case.** The 2003 headers and libraries were named for a case-insensitive file system
  (`<windows.h>` is `Windows.h`, `user32.lib` is `User32.Lib`). `tools/vfsoverlay.py` writes an
  LLVM VFS overlay listing every file under 7.1's include and lib directories, case-insensitive,
  passed to clang (`-vfsoverlay`) and lld-link (`/vfsoverlay:`).
- **Header fixes.** `cmake/msvc71-fixes.cmake` patches copies of 7.1 headers in `build-clang/`
  and the overlay serves them in place of the originals (`tools/vfsoverlay.py --replace`):
  `toolchain/msvc71` stays as made. One so far: `<xstring>`'s `npos` casts to a dependent type
  without `typename`.
- **CRT debug info.** 7.1's LIBCMT objects name a type-server PDB (`libcmt.pdb`) in a format
  older than lld-link reads ("Unsupported TPI Version", an error under `/DEBUG`). The libraries
  that have a PDB are linked through symlinks in `build-clang/msvc71-lib`, searched first, so
  lld-link finds no type server and links without the CRT's types.
- **Startup.** `/include:_WinMainCRTStartup`: lld-link looks for the entry point only after the
  objects' references are resolved, by which time the CRT's own `_amsg_exit` reference has loaded
  the console startup (`crt0.obj`), which clashes with `wincrt0.obj`.
- **C++ EH.** clang's tables are for the 2005 CRT's `__CxxFrameHandler3` (FuncInfo version 3,
  magic 0x19930522); 7.1's CRT has only `__CxxFrameHandler`, whose `__InternalCxxFrameHandler`
  takes version 1 alone (`and eax, 0x1fffffff; cmp eax, 0x19930520`, else `_inconsistency()`,
  then `terminate()` and `abort()`). Aliased to it at first (`/alternatename`), the clang exe
  ended with "Runtime Error! ... terminate it in an unusual way" at the first exception
  dispatched through a frame with destructors (clang2's first run: an access violation, below).
  `port/msvc71/cxxframehandler3.c` is the handler now: it gives 7.1's a copy of FuncInfo's first
  seven fields with version 1's magic (version 3 only appends fields; the unwind and try block
  maps and the funclets' EBP convention are the same). The game throws no C++ exceptions; the
  handler runs while an SEH exception unwinds through such a frame. clang also drops a
  `__try` whose body it thinks can't fault: cpuid.cpp's SSE probe (`__asm orps xmm0, xmm0`) had
  no handler in the clang object, which mattered only on a CPU without SSE. (The clang builds have
  no probe now: the asm is in C, below.)
- **PE header.** Subsystem 4.0, no NX or terminal-server flags and no manifest, as link.exe 7.1
  wrote the shipped exe (lld-link's defaults are 6.0, NX, TSAWARE).
- Import libraries for `tools/lib/*.def` with llvm-lib (`tools/implib.py --llvm-lib`), name
  types patched as for lib.exe's.

## The standalone exe's build-time pieces (clang2, 2026-12-23)

`tools/build.py` runs two generators for the runnable exe (docs/running.md, "The standalone
exe"); the CMake build runs the same ones into `build-clang/gen`:

- **Blobs.** `tools/blobs.py --out build-clang/gen` writes the original's opaque data (the D3DX
  effects, the font, the HLSL) as C initialisers. The sources include them as
  `build/gen/<name>.inc` by a path relative to themselves; a second VFS overlay
  (`build-clang/gen-vfs.yaml`, `tools/vfsoverlay.py --file`) serves this build's copies at that
  path, so the clang build still never writes to `build/`. clang reports the real file in its
  dependencies, so ninja rebuilds on a new blob.
- **Pools.** The MSVC build declares the big pools with one element and links
  `build/gen/pools.obj`, whose `.bhp$NNb` sections the linker sorts right after each head's
  `.bhp$NNa`. clang-cl can't take part: it ignores `#pragma bss_seg` for C's tentative
  definitions (they are completed at the end of the file, after `#pragma bss_seg()`, so the
  heads land in plain `.bss`), and it puts C++ ones in *initialised* sections, which lld-link
  never places next to an uninitialised one (output sections are keyed by name and
  characteristics). So under `__clang__` each pool is declared whole, sized from tools/pools.py's
  table: `tools/pools.py --header` writes `build-clang/gen/pools.h` (`BH_POOL_BYTES_<name>`, the
  original's extent, and `BH_POOL(name, type)`, the length a declaration takes: that extent over
  the element's size, or the original's element count where pointers are 8 bytes, docs/64bit.md
  5, step 9), which the build force-includes; the externs in debris.h and nurndr.c have
  no bound there. The feature block is cleared global by global (above). The clang build links
  no object from tools/pools.py.
- **Link.** `/MERGE:.bhp=.bss /MERGE:.bhf=.bss` from `LINK_FLAGS` (cmakegen passes them on), and
  `/SAFESEH:NO`: lld-link makes a safe-handler table for x86 by default; the original's load
  config has none, as link.exe 7.1 wrote it.

For an ELF build the same holds: the blobs are plain C, and with `__clang__` the pools are whole
and the block cleared by name, so it needs neither pools.obj nor a linker script.

## Source changes

The MSVC build must not change: every change is under `#ifdef __clang__` (or in the compat header),
checked with `build.py`, reccmp and `regress.py` (no drop, exact count unchanged). Keep cl's
behaviour under clang too, even where it is undefined, and say so in a comment.

- reccmp reads the raw source: a `// STRING:`, `// GLOBAL:` or `// FUNCTION:` marker must stay
  directly above the line cl compiles, so put it inside the `#else` branch (a marker left above
  `#ifdef __clang__` lost `GUI_GetGodModeText` from the report and dropped six callers).
- New lines move `__LINE__`: in a file that calls `NuMemAlloc`/`NuMemFree` (they pass
  `__LINE__`), don't add lines above a call, or the pushed line number changes cl's code.
- A new `#include` can change cl's code even when the header is empty for cl: including
  port/diag/bh_levlog.h in frontend.cpp (for cl only its include guard and two `#if`s) swapped two
  registers in `MapRoomStuff::Initialise`, four bytes of .text, while two blank lines in its place
  changed nothing (lvlog1, 2026-12-25). Put a port-only header's include under `#ifdef __clang__` too, and
  check with `tools/gate.py --same-exe`.
- Layout checks: `typedef char chk[(int)&((T *)0)->m == N ? 1 : -1]` folds in clang too, except
  through a base class that isn't at offset 0 (clang converts the null pointer to the base first,
  which stays null, so the base's offset is lost). Those use `static_assert(__builtin_offsetof(...))`
  under `__clang__` (`FPSPlayer`'s two, `EdShootable::next`).

What needed a change, and how (TUs failing on it at first, of 548; `ninja -k 0`):

| Class | TUs | Fix |
|---|---|---|
| Layout check through a base not at offset 0 | 111 | `__builtin_offsetof` under `__clang__` (player.h, editor.h) |
| `<windows.h>` not found (case) | 42 | VFS overlay |
| `static` operator new at namespace scope (shadercompiler.h), and the calls to it | 9 | not static under `__clang__` |
| `<xstring>` dependent type without `typename` | 9 | patched copy via the overlay |
| Implicit function declaration (C99 error) | 3 | `-Wno-error`, C89 as cl |
| Conflicting C prototypes, int against unsigned long (cl: C4028) | 3 | local redeclaration skipped under `__clang__` (nugscn.c, nurndrq.c, nurndr.c) |
| Temporary bound to a non-const reference | 3 | `bh_lvalue` (GjkConvex.cpp, gameaiscript.cpp, player.cpp) |
| Address of a temporary | 2 | `-Wno-error`; where the pointer outlives the statement, a named copy under `__clang__` (gameaiscript.cpp, WeaponManager.cpp) |
| Explicit specialization after first use | 1 | declared first under `__clang__` (cutscn.cpp) |
| `delete` with only a placement `operator delete` in the class | 1 | a usual one forwarding to the global, under `__clang__` (editor.h), as cl calls |
| `const char *` conditional of literals to `char *` | 1 | cast under `__clang__` (GuiGame.cpp) |
| HRESULT case label narrowed to int | 1 | `-Wno-error` |
| Link: crt0.obj and wincrt0.obj both loaded | link | `/include:_WinMainCRTStartup` |
| Link: 7.1's type-server PDB | link | PDB-less symlinks |
| Link: 69 undefined (inline functions cl kept out of line; `__CxxFrameHandler3`) | link | `used` (compat header); port/msvc71's handler (clang2; `/alternatename` before) |

## Known differences from the MSVC build

Behaviour the source relies on that clang doesn't promise; kept as cl has it where a flag or
`__clang__` code can, listed otherwise:

- Float: cl's x87 code (with D3D9's single-precision control word) against clang's SSE2; `/Op`
  and `#pragma optimize("p")` have no clang meaning.
- Alignment: `VuVec`, `VuMtx` and a few other types are `__declspec(align(16))` (the PS2's VU0
  needed it), and the source reads plain `NUMTX`s, `float[4]` arrays and data loaded in place
  through them (`*(VuMtx *)&numtx_identity`, `*(VuMtx *)NuSpecialGetMtx(obj)`: 737 such casts in
  61 files). clang trusts the type: it copied and computed those with `movaps` and packed SSE
  operations, which fault on an address that isn't 16-aligned (clang2's runs crashed in
  GenWeapon::Reset on numtx_identity, then in ButtonWall::Init on a special object's matrix);
  cl's x87 and integer code never cared. `-mno-implicit-float` (`BH_CLANG_FLAGS`) keeps float
  arithmetic SSE2 scalar but stops clang's own vector code (the vectorizers, struct copies through
  xmm registers): packed operations on memory went from thousands to about 100, all of them the
  original's inline SSE asm (support.cpp's `VuVecMagOut`, NuVecMtxTransformOutcodePC) or loads of
  clang's constants. (Since s64b the clang builds compile C for that asm, which needs no alignment:
  below.) `tools/alignscan.py` lists aligned SSE instructions whose operand is a global
  at an address that isn't 16-aligned, alone or indexed (none); the original keeps such globals
  16-aligned (numtx_identity at 0x6174e0, Local2dPickupPos at 0x605910), our builds don't.
  Operands through a pointer show up only at run time. The game's allocator returns 16-aligned
  blocks.
- Inline assembly naming a reference: cl reads the reference's own slot (the address), clang the
  object it refers to. camera.cpp's `VU_MAGNITUDE` did `__asm mov eax, vec` on a `VuVec &`
  parameter (the original: 0x402dd3 `mov eax, [ebp+0x14]`), so under clang eax got the vector's x
  and the following `movaps` faulted on entering the hub; under `__clang__` the address went through
  a pointer local, as the other files' `VU_MAGNITUDE` do. No other `__asm` names a reference. Moot
  since s64b: the clang builds compile the C below, which takes the address.
- **The inline asm is C in both clang builds** (s64b, 2026-12-24; docs/64bit.md 3.1): every `__asm`
  in src/ is in a branch only cl compiles (the seam is `__clang__`, as clang-cl defines `_MSC_VER`).
  VuVec's magnitude is VuVec.h's `bh_vu_magnitude`, nurndr.c's transform and outcodes and cpuid.cpp's
  detection are C beside the asm. `tools/asmeq.py` checks the C against the asm on i686. The
  results are the asm's, with three differences, all outside what the game's data does: where two different NaNs
  meet (two of a vector's x, y, z NaN), the result NaN may carry the other one's payload or sign
  (LLVM may swap a commutative operation's operands; SSE returns the first operand's NaN); the C
  doesn't fault on a vector that isn't 16-aligned, where `movaps` did; and the SSE probe
  (`__try { orps }`) is gone, as every system these builds run on saves the SSE state. cpuid.cpp
  uses the compiler's `<cpuid.h>`, which clang-cl finds beside its own headers (`/X` drops only
  the `INCLUDE` paths). The magnitude's square root is `__builtin_elementwise_sqrt` (`sqrtss`):
  `sqrtf` on clang-cl is 7.1's inline `(float)sqrt((double)x)`, a CRT call that rounds by the x87
  control word, not MXCSR.
- Uninitialized reads (cl reads whatever the slot holds; clang may assume anything):
  creature.cpp:2567 `lastMask`, gameaiscript.cpp:2034 `unset`, gameaiscript.cpp:3362 `LastTime`,
  GuiGame.cpp:3892 `col`, GuiGame.cpp:5350 `level`.
- Global layout: `PCInitGraphicsCaps` clears 0x98 bytes from `&pc_hw_feature_5`, the original's
  feature block 0x3513da8-0x3513e40 (26 globals declared in pcapi.cpp, d3dCalls.cpp,
  pcapi_stubs.c and two stubs). The MSVC build lays them out as the original (`.bhf$<address>`
  sections, tools/pools.py's fillers); clang can't (below), so under `__clang__` the function
  clears the 26 globals one by one, in the original's order.
- `__FILE__` is project-relative as in cl, but `listman.c` rather than `.\listman.c` (clang drops
  the `.\`); only `NuMemAllocFn`'s debug name sees it.
- `va_start` after a promoted parameter (dsplay_bink.cpp:246, nusound.cpp:1282) and casts between
  cdecl and fastcall function pointers (frontend.cpp, LoadingScreen.cpp, main.cpp, profile.cpp)
  work as on cl but are flagged by clang.
- `#pragma inline_depth`, `#pragma optimize`, `__forceinline` and the like are there for cl's
  code and are ignored (warnings) by clang.

## Linux: what is Windows-only (first look, 2026-12-23)

Every TU with `clang --target=i686-linux-gnu -fsyntax-only -fms-extensions`, glibc and libstdc++
headers, `-std=gnu89`/`gnu++98`, the compat header and `build.py`'s include paths (clang1's
`linuxcheck.py`; no platform layer yet). 502 of 548 pass with `-malign-double -mms-bitfields`
(without them 501: i386 SysV aligns `double` and `long long` to 4 in structs, cl to 8, which
moves `AIPACKET::pathinfo` and `CreatureManager`'s size).

42 TUs need Windows headers (`windows.h`, then `mmsystem.h`, `dsound.h`, `shlobj.h`,
`wbemidl.h`):

| Area | TUs | What they use |
|---|---|---|
| nu2api/nu3d/pc | 19 | Direct3D 9 and D3DX through the engine's own declarations (d3d9_api.h, nushader.h): `HRESULT`, `DWORD`, `IUnknown`, `RECT`, `HWND`. Those two headers bring `windows.h` to 26 TUs: 18 of these, GuiGame.cpp, gamelib/pc/debris_d3d.cpp, nuwin32/d3dCalls.cpp, nucore/pc/pcapi_cppstubs.cpp and 4 stubs |
| game | 1 (GuiGame.cpp) | the D3D headers above |
| nu2api/nuwin32 | 5 (pcapi.cpp, d3dCalls.cpp, cpuid.cpp, nudebug_pc.cpp, nvcpl.cpp) | the window and `WinMain`, message boxes, accessibility keys, COM and WMI device detection, DirectInput, `VerSetConditionMask`, `LoadLibrary`, SEH (`__try`/`__except` in cpuid.cpp) |
| nu2api/nucore/pc, nucore/nuapi.c | 6 | threads, critical sections, affinity, `QueryPerformanceCounter`, Win32 files |
| nu2api/nusound3/pc | 1 (nusound.cpp) | DirectSound 8, worker threads, Win32 files, `timeGetTime` |
| nu2api/nufmv/pc/Bink | 1 | Bink, `HWND`, `Sleep` |
| nu2api/gamelib/pc | 2 (saveload.c, debris_d3d.cpp) | Win32 files and folders; the D3D headers |
| stubs | 7 | the same headers |

Not Windows but not Linux-ready either (4 TUs): two layout checks fail under the Itanium C++ ABI
(creaturedata.cpp's `ATTACKFUNCNAMETOFUNC` holds a pointer to member, 8 bytes there; editor.h's
`EdShootable::next`, a second base); GenWeapon.cpp's gotos past initialisations
(`-fms-compatibility` accepts them); gameaiscript.cpp's `&(a + b)` (as on Windows,
`-Wno-error=address-of-temporary`). The `inline` keeper in the compat header is for 7.1's headers
only (`inline namespace` in libstdc++ can't take it); a Linux link needs those functions emitted
another way.
