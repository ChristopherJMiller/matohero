# Linux: plan for the platform layer

Unit linux1, 2026-12-23, on main 78ec4d18. A design and an inventory, not code: nothing here is built yet.
Roadmap M6 ("platform layer replaced; clang build runs natively") on top of M4 (our standalone exe plays)
and M5 (the clang-cl build runs on Windows, docs/clang.md). 64-bit, macOS and plugins (docs/plugins.md) come
later; section 6 notes where these choices help or hurt them.

The short version: keep the Direct3D 9 renderer and run it on Linux through DXVK's native d3d9 (Vulkan).
Replace D3DX9, which DXVK doesn't provide, with a library of our own (`bhdx9`): an effect runtime ported from
Wine's d3dx9, HLSL compiled at run time by vkd3d-shader (the compiler Wine's d3dx9 already uses to run this
game today), and a DDS loader. Put everything else on SDL3, behind small shims of exactly the
Win32/DirectSound/DirectInput/XInput/Bink calls the game makes (counted below), so the decompiled files keep
one copy of their logic and the MSVC matching build never changes. Bink 1 movies play through FFmpeg's
decoder. The first milestone is an i686 Linux exe that opens an SDL window, creates a DXVK device and plays
the first intro movie.

## Decisions for Chris

Each with its options and my recommendation (**rec**). The sections give the reasons.

1. **Renderer on Linux** (2.1). (a) Keep the D3D9 renderer and link DXVK-native's d3d9 on Linux (Vulkan);
   (b) port the renderer to a portable API (SDL3 GPU, OpenGL 3.3, bgfx, Vulkan); (c) a D3D9-to-something
   translation layer of our own. **Rec: (a).** The game drives D3D9 through 65 wrappers in one file
   (d3dCalls.cpp) and mixes fixed-function stages with SM1-SM3 shaders and fx_2_0 effects; (b) and (c) would
   both mean writing a D3D9 emulator, which DXVK already is. macOS has no maintained DXVK D3D9, so a Mac port
   later would add (b) as a second backend (MojoShader over SDL3's GPU API), with the D3D9 build as reference.
2. **D3DX9 replacement** (2.2). (a) `bhdx9`, our own library: Wine's effect runtime (LGPL-2.1+) ported to run
   on any `IDirect3DDevice9`, vkd3d-shader for `D3DXCompileShader`, Wine's DDS loading and mip generation,
   trivial math, a font stub; (b) the same but an effect runtime written from scratch for the game's 7
   effects (or MojoShader's, zlib, which has no effect pools); (c) shader bytecode harvested from the
   original's own `d3dx9_30.dll` (run under Wine) as a cache. **Rec: (a)**, with (c) only as a test oracle (it
   would be data derived from the game, so never committed).
3. **Where the platform seam goes** (3.1). (a) Shims: implement the Win32/DirectX calls the game makes on top
   of SDL3, so the decompiled source compiles unchanged; (b) the engine's own seam: new `*/sdl` versions of
   the pc/ platform files, replacing them in the port build; (c) both, by subsystem. **Rec: (c)**: shims for
   the library-style APIs (DirectSound, DirectInput, XInput, Bink, D3DX, a kernel32 subset), new port files
   for the entry point, window and message loop, and `#if` seams for what they replace (`WinMain`,
   `CreateGameWindow`, `WindowProc`, `PCProcessMessages`) and a few lines more (SEH in cpuid.cpp, the
   `alternatename` pragmas). The matched files keep one copy of their logic while matching continues.
4. **Platform library** (2.3). (a) SDL3; (b) SDL2 (sdl2-compat over SDL3 in nixpkgs now); (c) raw
   X11/Wayland, ALSA/PipeWire, evdev. **Rec: (a).**
5. **Audio** (2.4). (a) A small mixer of our own (64 voices, 2 streams, movie audio) on one SDL3 audio
   stream, behind a DirectSound 8 shim; (b) the shim over OpenAL Soft (as DSOAL does); (c) miniaudio.
   **Rec: (a)**: deterministic, no device needed in tests, and the game asks little of DirectSound 3D (2.4).
6. **Bink 1 movies** (2.5). (a) FFmpeg's `bink`/`binkaudio` decoders behind the 11 Bink functions the game
   imports (LGPL-2.1+); (b) convert the 4 movies to another format at install time; (c) none on Linux.
   **Rec: (a)** for the Linux and portable builds; the Windows native build keeps the game's `binkw32.dll`.
7. **Music** (2.6). The installer converts `Audio/**/*.ogg` to `.wgt` (WAV) with `Ogg2Wav.exe`. (a) Decode
   the `.ogg` at run time (stb_vorbis or libvorbisfile) when no `.wgt` is found; (b) a converter script in
   tools/; (c) require the Windows-installed `.wgt`. **Rec: (a).**
8. **User folder on Linux** (2.7). The game writes saves, `nuconfig.txt` and input mappings under
   `%LOCALAPPDATA%\EIDOS\BIONICLE Heroes\` (`PcCompanyName` is TTales until biomain.cpp sets EIDOS).
   (a) `$XDG_DATA_HOME/EIDOS/BIONICLE Heroes/` (`~/.local/share/...`); (b) next to the game; (c) a Wine
   prefix's AppData, to share saves with a Wine install. **Rec: (a)**, with an
   environment variable to point it elsewhere (tests, and (c) by hand).
9. **Struct layout on i686 Linux** (4.3). (a) `-malign-double -mms-bitfields` on every TU; (b) on the
   decompiled source only, never on the platform layer that calls glibc, SDL, DXVK and FFmpeg; (c) neither,
   with alignment attributes on the few 8-byte members. **Rec: (b)**, plus layout asserts at the boundary.
10. **The Windows "portable" flavour** (3.3). (a) Also build the clang-cl Windows exe with each subsystem
    switchable to the new layer (SDL3 window/input/audio, bhdx9, FFmpeg) and A/B one subsystem at a time under
    Wine and Windows; (b) Linux only. **Rec: (a)**, after M5 boots; it needs prebuilt Windows SDL3 and FFmpeg
    DLLs (downloads: ask-before).
11. **Nix additions** (4.2). `pkgsi686Linux.{sdl3, dxvk_2, vkd3d, ffmpeg-headless, mesa}` plus the
    Vulkan loader. sdl3, dxvk_2 and vkd3d for i686 aren't in the binary cache (local builds); mesa's closure
    is about 1 GB. DXVK 3.x, which fixed 32-bit address-space crashes,
    isn't in our locked nixpkgs (2.7.1 is). **Rec:** add them when L0 starts, not before, with DXVK 3.x
    through a nixpkgs bump or an override (ask-before applies).

## 1. Inventory

### 1.1 The surface

The original exe imports 159 functions (`llvm-readobj --coff-imports orig/Bionicle.exe`); everything else
it calls goes through COM vtables:

| DLL | Imports | Of which the game's own code uses (not the CRT) |
|---|---:|---|
| KERNEL32 | 96 | about 45: files, threads, sync, time, affinity, version, modules, debug (1.4-1.6) |
| USER32 | 21 | all: the window, messages, cursor, message boxes, accessibility keys (1.2) |
| d3dx9_30 | 11 | all: `D3DXCreateEffect`, `D3DXCreateEffectPool`, `D3DXCreateEffectCompiler`, `D3DXCompileShader`, `D3DXCreateBuffer`, `D3DXCreateTextureFromFileInMemory`, `D3DXCreateCubeTextureFromFileInMemory`, `D3DXCreateFontA`, `D3DXMatrixOrthoLH`, `D3DXMatrixRotationX`, `D3DXMatrixScaling` |
| binkw32 | 11 | all: `BinkOpen`, `BinkClose`, `BinkDoFrame`, `BinkNextFrame`, `BinkWait`, `BinkGoto`, `BinkCopyToBufferRect`, `BinkSetSoundSystem`, `BinkOpenDirectSound`, `BinkSetVolume`, `BinkSetSoundTrack` |
| ole32 | 5 | `CoInitialize(Ex)`, `CoCreateInstance` (WMI, Game Explorer), `CoSetProxyBlanket`, `CoUninitialize` |
| SHELL32 | 3 | `SHGetFolderPathA` (user folder), `SHCreateDirectoryExA`, `ShellExecuteA` (Media Center) |
| ADVAPI32 | 3 | `RegOpenKeyExA`, `RegQueryValueExA`, `RegCloseKey` (the installer's language) |
| XINPUT1_1 | 2 | `XInputGetState`, `XInputGetCapabilities` |
| OLEAUT32 | 2 | ordinals 2 and 6: `SysAllocString`, `SysFreeString` (WMI, Game Explorer) |
| WINMM | 1 | `timeGetTime` (sound) |
| GDI32 | 1 | `DeleteObject` (CRT or unused: no call in our source) |
| DSOUND | 1 | ordinal 11, `DirectSoundCreate8` |
| DINPUT8 | 1 | `DirectInput8Create` |
| d3d9 | 1 | `Direct3DCreate9` |

The CRT is statically linked (LIBCMT); the game itself calls only standard C functions plus `_strdup`
(shadercompiler.h) and `_ftol`. There are no MSVC intrinsics, no `_snprintf`/`_stricmp` (the engine has its
own `NuStr*`), and no `wchar_t` outside nuwin32 (the engine's text is `NUWCHAR`).

### 1.2 Where it is: the engine's pc/ folders mostly hold it

The Nu2 engine is already split by platform: the PS2 prototype has `*/ps2` and `nups2`, the PC has `*/pc`
and `nuwin32` (docs/ps2-prototype.md). But a pc/ folder means "this module's PC version", not "Windows
code": clang1's Linux syntax pass (docs/clang.md) passes 14 of nu3d/pc's 33 files and 4 of gamelib/pc's 6
unchanged. What needs Windows headers (42 TUs, plus 4 for compiler reasons):

| Area | Files | What |
|---|---|---|
| nu2api/nuwin32 | pcapi.cpp (5593 lines, 168 functions), d3dCalls.cpp (2278, 116), cpuid.cpp, nudebug_pc.cpp, nvcpl.cpp | WinMain, the window and messages, DirectInput/XInput and the binding logic, config table, user folder, D3D9 device and display, effects, CPU detection |
| nu2api/nu3d/pc | 19 of 33 (the shader system: nushader*.cpp, shader_*.cpp, shadergen*.cpp, nurndritem.cpp, nurndrstencil.cpp, nuhgobj.c) | D3D9 and D3DX types through d3d9_api.h and nushader.h, which include `<windows.h>` |
| nu2api/nusound3/pc | nusound.cpp (1975, 66) | DirectSound 8 and 3D, two worker threads, Win32 file reads |
| nu2api/nufmv/pc/Bink | dsplay_bink.cpp (1181, 39) | Bink, and D3D9 drawn directly (the only file that bypasses d3dCalls.cpp) |
| nu2api/nucore/pc | nutime_pc.c, bgproc_pc.c, nuthread.c, nufile_pc.c, pcapi_cppstubs.cpp | QueryPerformanceCounter, the background loader thread, critical sections |
| nu2api/nucore | nuapi.c | `Sleep(1)` and `PCProcessMessages` while the window is inactive |
| nu2api/gamelib/pc | saveload.c, debris_d3d.cpp | the save folder; the debris effect's D3D9 calls |
| game | GuiGame.cpp | the video options menu: `pc_display.caps`, multisample types, modes |
| stubs | 7 | data placeholders declared with Windows types |

**What leaks into game code** (outside pc/ and nuwin32), all through the engine's `PC*` functions rather
than Windows itself:

- the config table: `PCGetConfigValue`/`PCSetConfigValue` (biomain.cpp 16, GuiGame.cpp 31, profile.cpp 14,
  main.cpp 2), nuconfig.c's `PCBuildUserFilePath` (6) and `PCWriteNuConfig`;
- the video menu: GuiGame.cpp reads `pc_display.caps.{Vertex,Pixel}ShaderVersion` (8),
  `pc_display.multisample_types`, and calls `PCSetVideoMode`, `PCGetRefreshRates`, `PCGetScreenWidth/Height`,
  `PCSetGamma`; apivideo.c calls `PCGetResolutionEx` (4);
- apiinput.cpp's key-binding menu: `PCGetKeyFlag` (8);
- main.cpp's `STREAM_EXT` option: `PCSetSampleFilenameExtension`;
- one Win32 call: gamesys.cpp:29 declares `Sleep` itself and calls it at 2551;
- nuvport_gen.c (nu3d) calls `d3dSetViewport`/`d3dGetViewport` (3).

None of these needs a change if the `PC*` functions and `Sleep` exist on Linux.

### 1.3 Window and message loop

All in pcapi.cpp. `WinMain` (3277) saves and disables sticky/toggle/filter keys and the screen saver
(`SystemParametersInfoA`, 16 calls), runs `CpuDetectFeatures`, `CoInitializeEx`, the command line
(`ParsePlatformArguments`), the Game Explorer check and `SetPriorityClass(HIGH)`, then calls the game's
`main`. `CreateGameWindow` (3192): a single-instance mutex (`CreateMutexA`), `RegisterClassExA`,
`LoadIconA`/`LoadCursorA`, `AdjustWindowRect`, `CreateWindowExA`, `ShowWindow`/`UpdateWindow`/
`SetForegroundWindow`. `WindowProc` (2863) handles `WM_ACTIVATE` (sets `pc_app_active`), `WM_SETCURSOR`,
`WM_DEVICECHANGE` (rescans input devices), `WM_CLOSE` (shuts down and `exit(0)`) and `WM_DESTROY`.
`PCProcessMessages` (3325) is the Peek/Translate/Dispatch loop, called from `NuFrameEnd` (nuapi.c:58)
every frame; while `pc_app_active` is 0 the game sleeps in a loop there and suspends sound. d3dCalls.cpp
resizes the window for windowed modes (`AdjustWindowRect`, `MoveWindow`, 987-992) and closes it with
`SendMessageA(WM_CLOSE)` on device failures. `PcShutdown` (2974) restores the settings and may relaunch
Windows Media Center (`ShellExecuteA` of ehshell.exe when `SM_MEDIACENTER`).

### 1.4 Input

pcapi.cpp 221-2832: `PC_INPUT_RUNTIME` (about 50 methods: device sampling, binding records, config files
`Mappings.dat` and per-config `.dat`/`.txt`, the binding capture UI) and `NuKeyboardOwner` (DirectInput
setup, mouse and keyboard polling). The game reads it all through `NuPadRead` (2764) and the `PcInput_*`
functions.

| API | Calls | Notes |
|---|---:|---|
| `DirectInput8Create` | 2 | |
| `IDirectInput8::CreateDevice`, `EnumDevices` | 3, 2 | keyboard (`GUID_SysKeyboard`), mouse, joysticks/gamepads (`DI8DEVTYPE_JOYSTICK`/`GAMEPAD`) |
| `IDirectInputDevice8::SetDataFormat`, `SetCooperativeLevel`, `Acquire`, `Unacquire` | 3, 5, 7, 5 | |
| `GetDeviceState`, `Poll`, `GetCapabilities`, `SetProperty` | 3, 4, 2, 33 | immediate state (256-byte key array, mouse state, `DIJOYSTATE`); 33 property sets are axis ranges, dead zones, axis mode |
| `XInputGetState`, `XInputGetCapabilities` | 2, 3 | 4 ports |
| WMI (`IWbemLocator`, `Win32_PNPEntity`) | 1 function | `IsXInputDevice` (2036): Microsoft's sample, to keep XInput pads out of the DirectInput list |

Keys are DirectInput key codes (`DIK_*`, PC set-1 scan codes) in the saved mappings and in `PCGetKeyFlag`;
the default pad bindings in `nuconfig.txt` use the engine's `NUSTICK1_*` names.

### 1.5 Timing, threads and sync

| What | Where | Calls |
|---|---|---|
| `QueryPerformanceCounter`/`Frequency` | nutime_pc.c (the engine clock, with the process pinned to CPU 0 around each read: `Get/SetProcessAffinityMask`, 6), d3dCalls.cpp (frame timer, 3+2), dsplay_bink.cpp (2+1) | 11 |
| `timeGetTime`, `GetTickCount` | nusound.cpp; saveload.c | 1, 3 |
| `Sleep` | dsplay_bink.cpp 3, nusound.cpp 3, gamesys.cpp 1, nuapi.c 1, bgproc_pc.c 1 | 9 |
| `CreateThread`, `ResumeThread`, `SetThreadPriority` | bgproc_pc.c (`bgThreadMain`, the background loader), nusound.cpp (`PCSoundSampleWorker`, `PCSoundStreamWorker`), pcapi.cpp | 3, 3, 4 |
| `CreateEventA`, `SetEvent`, `ResetEvent`, `WaitForSingleObject`, `WaitForMultipleObjects` | bgproc_pc.c, nusound.cpp (the stream thread waits on DirectSound position notifications) | 4, 4, 1, 3, 1 |
| critical sections | nusound.cpp 11 enter/leave pairs, bgproc_pc.c 4, nuthread.c (`NuThreadCriticalSection*`, which `PCFrameLock` uses) | 16 pairs, 8 inits |
| `GlobalMemoryStatus` | nuhgobj.c, 6 calls whose result is unused | 6 |

Three threads besides the main one; `multithreaded = 0` (main.cpp:1797, pcapi.cpp:5316, d3dCalls.cpp:883)
turns the background loader off. With it on, the device is created `D3DCREATE_MULTITHREADED`.

### 1.6 Files, paths, saves and config

- The engine's file layer opens with the CRT: `NuPSFileOpen` → `fopen` (nufile_pc.c:107), behind a device
  table whose separator is `'\\'` (nufile_pc.c:14). nufile.c and nustring.c build paths with `\\` (about 20
  places). Other `fopen` calls: saveload.c (4), `PCBuildUserFilePath` (2). That is all 7 `fopen`s.
- nusound.cpp reads samples with `CreateFileA`/`ReadFile`/`SetFilePointer` (3, 6, 5): a sample is a `.rad`
  file (16-byte header, raw PCM) inside `bionicle.dat`, found by `NuDatGetFileInfo` and read at its offset in
  the dat, or loose; streams are RIFF/WAVE files (`WavReader`, `.wgt` from biomain.cpp:52).
- nufile_pc.c: `MoveFileA`, `DeleteFileA`, `CreateDirectoryA`; pcapi.cpp: `GetFileAttributesA`,
  `CreateDirectoryA` (3), `GetModuleFileNameA`.
- **User folder:** `PcGetUserFolder` = `SHGetFolderPathA(CSIDL_LOCAL_APPDATA)` plus `EIDOS\BIONICLE Heroes\`
  (`PCSetGameNames`' company and title, biomain.cpp:191; not TTales). Saves:
  `<user>\EIDOS\BIONICLE Heroes\savegame_N\savegame.bin` and `code.bin` (saveload.c, `fopen` +
  `GetTickCount`; N is 0-2, three slots). `PCBuildUserFilePath` (3534) opens a file in the user folder (flags 1)
  or as given (0), creating the folders on failure.
- **Config:** `nuconfig.txt` (the config table, index 0x13 the shader model; controller mappings), read by
  `PCLoadNuConfig` (3479) and nuconfig.c through `PCBuildUserFilePath`, the user folder's first (flags 1),
  then the current directory's (flags 0), and written with flags 1 (the user folder); input mappings in
  `Mappings.dat` and `<name>.dat/.txt`, written with flags 0 but to a path that already starts with the user
  folder (`WriteConfiguration`'s directory), so they land there too. The `.dat`/`.txt` per configuration
  only when `PcInputWriteDatConfigs`/`PcInputWriteTextConfigs` are set, which nothing does.
- **The files' formats** (L5, 1.17): `savegame.bin` is `Profile::SaveMem` (4096 bytes) and a 4-byte checksum
  (the sum of the data as 4-byte ints): a memory-file stream written field by field (`GameToMemState`:
  version 14, then chunks with a 12-byte header, type, subversion, size), not a struct; `code.bin` is the
  4-byte `SaveHashFn` value. `Mappings.dat` is a raw dump: `VPAM`, version 4, 16 `PC_INPUT_CONFIG`s of 0xdc
  bytes (chars and ints, no pointers). `nuconfig.txt` is text.
- **Registry:** read-only, once: `PcReadRegistryLanguage` (3012) reads `LanguageVal` under an HKCR key the
  installer wrote, and maps the LCID to `NuLanguageSet`. Nothing is written.
- Case: the shipped tree mixes case (`Movies/files_EFIGSD/Bionicle_IntroV3_PC_1109.bik`); names inside
  `bionicle.dat` are looked up by the engine, so only loose files see Linux's case-sensitivity.

### 1.7 Audio

nusound.cpp, all DirectSound 8 (`DirectSoundCreate8`, primary buffer `SetFormat`, `DSSCL_PRIORITY`):

- **Samples:** one static buffer per sample (`CreateSoundBuffer`, flags 0xb8: static, 3D, frequency,
  volume), filled once; **voices:** 64 (32 one-shot, 32 loop), each a `DuplicateSoundBuffer` of a sample.
  Per voice: `Play` (looping or not), `Stop`, `SetVolume` (hundredths of a dB from a table, -10000..0),
  `SetFrequency` (pitch), `GetStatus`, `Restore` on `DSERR_BUFFERLOST`.
- **3D:** `Setup3DVoice` (656) queries `IDirectSound3DBuffer`, sets min and max distance to 1e9 (so no
  distance attenuation) and `DS3DMODE_HEADRELATIVE`, then `SetPosition` with the position already in the
  listener's space. The game computes the distance fade itself (`PCSoundPositionVolume`, 629: full volume
  inside 2, silent beyond 15). So DirectSound 3D only pans by direction. The listener gets
  `SetOrientation`, `SetRolloffFactor` and `CommitDeferredSettings`.
- **Streams:** two stereo streams (music, cut-scene audio) in `SoundQueue`, each a streaming buffer refilled
  by `PCSoundStreamWorker` on `SetNotificationPositions` events, reading the WAV through Win32 files
  (`WavReader`, 1368). Music and cut-scene audio ship as `.ogg` (170 files, 67 MB, `Audio/_Music`,
  `Audio/_Cutscenes`); the installer runs `Ogg2Wav.exe`/`oggdec.exe` to make the `.wgt` files the game reads.
- **Movies:** Bink plays its own sound (`BinkSetSoundSystem(BinkOpenDirectSound, factory)`,
  dsplay_bink.cpp:548). `factory` is the game's DirectSound object, but the start-up movies play before
  `DirectSoundCreate8` is called, so it is 0 there and binkw32 opens a DirectSound of its own (1.15).

### 1.8 Video (Bink 1)

Four movies, 173 MB, all `BIKi` (Bink 1, revision i), 29.97 fps, no alpha: two 1280x720 logos, the 640x480
attract loop and the 640x480 intro with 6 audio tracks (languages, chosen with `BinkSetSoundTrack`).
dsplay_bink.cpp opens with `BINKSNDTRACK`, decodes with `BinkDoFrame`/`BinkNextFrame`/`BinkWait`, copies
each frame with `BinkCopyToBufferRect` into locked D3D9 textures (single or tiled, `LockRect` 3), and draws
them itself: `SetRenderState` 14, `SetTextureStageState` 15, `SetSamplerState` 5, `SetFVF`, `DrawPrimitiveUP`,
`SetTransform` with `D3DXMatrixOrthoLH`, its own `BeginScene`/`EndScene`/`Present`. Movies also play on
in-game materials (`NuFmvMtl*`, rewound by `BinkGoto` from GuiMaker.cpp). The game reads only `Width`,
`Height`, `Frames` and `FrameNum` from the `BINK` struct (bink.h).

### 1.9 Rendering

**The device.** Every `IDirect3DDevice9` call except dsplay_bink.cpp's goes through d3dCalls.cpp's 65
wrappers (each stores `d3d_result` and reports to an empty check). Wrapper call sites outside d3dCalls.cpp:
`d3dSetRenderState` 206 (numtl.c 102, nurndritem.cpp 36, nurndrstencil.cpp 32, pcapi.cpp 18, nurndr.c 18),
`d3dSetSamplerState` 56, `d3dSetTextureStageState` 53 (nutex.c 29, nurndrq.c 13), `d3dSetTexture` 31,
`d3dCreateVertexDeclaration` 28 (pcapi.cpp 26), `d3dSetStreamSource` 18, `d3dGetRenderState` 14,
`d3dDrawPrimitive` 13, `d3dSetRenderTarget` 12, `d3dCreateVertexBuffer` 11, `d3dSetVertex/PixelShader
ConstantF` 11+11, `d3dSetTransform` 9, `d3dSetVertex/PixelShader` 8+8, and under 6 for the rest. The C files
(nurndrq.c, nugscn.c, nuhgobj.c, nulight.c, nutex.c) lock and release buffers through small local vtables
(`->lpVtbl->Lock`). `IDirect3D9`: adapter count, identifier (vendor/device ids: a GPU table and the Intel and
GeForce FX special cases), mode enumeration, `CheckDeviceFormat`, `CheckDeviceMultiSampleType` (4),
`CreateDevice` with hardware, mixed or software vertex processing and no `D3DCREATE_FPU_PRESERVE` (so
Windows D3D9 puts the x87 unit in 24-bit precision).

**Fixed function and shaders together.** The 2D queue (nurndrq.c), texture setup (nutex.c), stencil
shadows and debris use transforms and texture stage states; materials use shaders. Vertex declarations
(`PCCreateVertexDeclarations`, 26; nushaderdecl.cpp per material flag set) use `FLOAT1-4`, `D3DCOLOR`,
`UBYTE4(N)`; `SetFVF` only in the movie player.

**The shader model paths.** `PCInitGraphicsCaps` (pcapi.cpp:4959) picks `shader_model` from config value
0x13 or the caps: 1 = vs/ps 1.1, 2 = 2.0, 3 = 2.a (`> 2.0`), 4 = 3.0, with software vertex processing for
cards with only ps 1.0 or Intel chips, the GeForce FX 5200-5700 capped at 1, and a fatal message without
ps 1.1. It then sets hardware feature bits (0-10; 2 = multiple render targets) that the renderer checks.
`shader_model` is read in 49 places: debris_d3d.cpp, d3dCalls.cpp (effects 4-6 only from 2), nurndr.c,
nurndritem.cpp, nushaderobject_pc.cpp, shadergen.cpp. On DXVK the caps say 3.0, so the default is 4, as on
any current Windows machine; config 0x13 forces the others for tests.

**Shaders are compiled at run time.** Three paths, all D3DX:

- **Materials:** `ShaderManagerHLSLPc` (nushadermanager.cpp:198) loads the embedded shader library
  (`nu_shader_source`, 0x1c602 bytes in the exe) into the engine's own shader builder (shader_lexical,
  shader_parser, shader_dictionary, shader_compiler: names after saga-pc), which writes HLSL for each
  material key. `PCShaderCreateD3DShaders` (nushaderobject_pc.cpp) compiles it with `D3DXCompileShader`
  (entry points `vertexProgram`/`fragmentProgram`, profile from `shader_model`, flags 0x400; 0x420 for
  vs_3_0), creates the shaders, and finds each of the 98 semantics' registers through
  `ID3DXConstantTable::GetConstantByName`/`GetConstantDesc`.
- **Built-in effects:** `PCCreateEffects` (d3dCalls.cpp:1670) makes an effect pool and 6 effects from
  compiled fx_2_0 binaries embedded in the exe (magic 0xFEFF0901; 0x6c8 to 0x22a4 bytes; types 1, 3, 8 always,
  4-6 from shader model 2). Their shaders are vs/ps 1.1 (effects 1, 3, 5, 8), vs/ps 2.0 and ps 1.4 (4, 6,
  the bloom and floor effects), and 4 and 6 carry **preshaders** (`FXLC`/`CLIT`/`PRSI` chunks), so an effect
  runtime must evaluate them. `PCEFFECT::Create` (1825) then looks up 77 parameters by semantic and the
  techniques by name.
- **Generated effect:** effect 2 ("faceon") has no binary: `ShaderGenCompile` (shadergen.cpp:1001) writes
  HLSL effect text from a `PCEFFECTINFO` (tables in shadergen_tables.cpp: one technique
  `TECHNIQUE_BUILTSHADER`, one pass, `compile vs_2_0`/`ps_2_0` or `1_1`), compiles it with
  `D3DXCreateEffectCompiler` + `CompileEffect`, and loads the result with `D3DXCreateEffect`.

`ID3DXEffect` calls, all files (d3dCalls.cpp, nurndritem.cpp, debris_d3d.cpp, nushaderobject_pc.cpp):
`GetParameterBySemantic` 77, `SetVector` 22, `SetTexture` 8, `BeginPass`/`EndPass` 8 each, `SetTechnique`
6, `SetMatrix` 5, `SetMatrixTranspose` 4, `GetTechniqueByName` 4, `CommitChanges` 3, `SetMatrixArray`,
`SetVectorArray`, `SetFloatArray` 2 each, `Begin`/`End`, `GetDesc`, `OnLostDevice`/`OnResetDevice`. The
embedded data (`pc_effect_*_data`, `nu_shader_source`) are zero-filled stubs in src/stubs today: the
standalone exe (M4) needs the original's bytes, and Linux takes them the same way.

**Textures.** Scene and object files carry DDS images (`d3dCreateTextureFromMemory` 8 and
`d3dCreateCubeTextureFromMemory` 6, from nugscn.c and nuhgobj.c; loose `.dds` through nutex.c), all loaded
with D3DX's defaults. A scan of `bionicle.dat` finds 8850 DDS headers: DXT3 4732, DXT5 3924, DXT5 cube maps
171, DXT4 3, DXT3 cubes 3, DXT2 1, DXT1 1, and 15 uncompressed (16, 24 and 32 bit; 24-bit RGB is a format
D3D9 drivers and DXVK don't take, which D3DX converts on load). 7645 have no mip levels and 428 a partial
chain, so D3DX makes most mip chains at load time; one image is 1024x768. Render targets:
X8R8G8B8/A8R8G8B8, the float formats A16B16G16R16F and G16R16F, D24S8 depth (shadow map, bloom chain,
offscreen and water targets), `StretchRect` from the back buffer (4), and `SetGammaRamp`. `D3DXCreateFontA`
makes a 14-point Arial font (pcapi.cpp:3660) that is never drawn with: the game's text is its own (`NuQFnt`).

### 1.10 CPU detection, SEH, COM, the rest

- cpuid.cpp: Intel's CPUID sample as `__asm` (vendor, features, extended features), then on Intel chips
  `__try { orps xmm0, xmm0 } __except` to see whether the OS saves SSE state: the only SEH in the game.
  `cpu_sse` picks a path in nurndr.c:1517. (Since s64b the clang builds detect in C with `<cpuid.h>` and
  have no probe: docs/64bit.md 3.1.)
- COM: `CoInitialize(Ex)`, WMI for `IsXInputDevice`, `IGameExplorer::VerifyAccess` (`PcCheckGamePermissions`,
  3727: Vista parental controls). On Linux both report "not available" and the game's own fallbacks apply
  (no WMI: no pad is XInput by WMI; no Game Explorer: access granted).
- nvcpl.cpp: `LoadLibraryA("NVCPL.dll")` + `GetProcAddress`; absent elsewhere, so skipped.
- nudebug_pc.cpp: `MessageBoxA` (5 with pcapi.cpp), `OutputDebugStringA`, `DebugBreak`.
- `VerifyVersionInfoA`/`VerSetConditionMask` (`PcIsVistaOrLater`), `ExpandEnvironmentStringsA`,
  `GetSystemMetrics(SM_MEDIACENTER)`, the accessibility and power settings.

### 1.11 Compiler-level items (not APIs)

As L0 (7) built them; the Linux-only source changes are all under `#if`, and cl's objects stay
byte-identical apart from line numbers in their debug records.

- `__asm` blocks in 22 files, almost all game code (support.cpp, player.cpp, creature.cpp, camera.cpp,
  creaturemgr.cpp, levelmgr.cpp, pickup.cpp, AmbSounds.cpp, ...): mostly the inlined SSE `VuVec::Magnitude`
  sequence (`movaps; mulps; shufps; addss; movhlps; sqrtss`), plus cpuid.cpp and nurndr.c:1328. clang takes
  MSVC-style blocks with `-fms-extensions` on Linux i686 too, not on 64-bit or ARM. They address globals
  absolutely, so the game compiled `-fno-pic` and linked `-no-pie`. Since s64b (2026-12-24) every block is
  cl's only and the clang builds compile C for it (docs/64bit.md 3.1, `tools/asmeq.py`), and since s64c the
  Linux build is position-independent (clang's default: `-fPIE`, a PIE exe; 64bit.md 3.1).
- 20 `#pragma comment(linker, "/alternatename:...")` in 8 files. ELF linkers ignore them; L0 does them at
  link time with no source change (port/alternatename.cmake). nurndr.c's `_cpu_sse=?cpu_sse@@3HA` and
  `_pc_hw_feature_8` need nothing (Itanium doesn't mangle namespace-scope variables). 12 (10 symbols) are
  `--defsym`s: C
  names for C++ functions (`EdDrawCross`, `cbEdLevelDestroyOnSelect`, ...), and methods and default
  constructors the original folded into `NuEmptyFolded`/`NuZeroFolded`. The rest are vfx_ed.c's and
  vfx_sys.c's `__fastcall` stand-ins for `VuVec`/`VuMtx` methods (`VuVecScale(self, spare, result, s)`: ecx,
  edx, then the stack, the way thiscall with a returned struct takes them). Once the conventions are defined
  away, the spare argument and the result pointer no longer sit where the methods expect them, so these are
  five small functions (6 pragmas; port/shim/alternatename.cpp).
- Calling conventions: clang honours `__stdcall`, `__fastcall` and `__thiscall` on i686 Linux, but DXVK
  native's COM methods are `cdecl` (2.1). On Linux, bh-linux.h defines all three away, and
  port/include/windows.h defines away `WINAPI`, `CALLBACK` and `STDMETHODCALLTYPE`. Member functions are
  `cdecl` with `this` on the stack (Itanium ABI), and a returned struct's pointer goes before `this`.
- `__try`/`__except`: only cpuid.cpp's SSE probe (`orps xmm0, xmm0`). On Linux it is left out
  (`#ifdef _MSC_VER`): the kernel saves SSE state, so there is nothing to probe.
- Itanium-ABI layout, checked with `-fdump-record-layouts`: creaturedata.cpp's `ATTACKFUNCNAMETOFUNC` is
  0xc bytes (an 8-byte pointer to member; cl's is 0x18). `EdShootable::next` (editor.h) is at 0x18c instead
  of 0x190, because Itanium puts the second base (`CSListLink`) in `SHOOTABLEINIT`'s tail padding; the size
  (0x630) and the members after it stay the same. Both are code or run-time only, so only the checks change
  (`#ifndef _MSC_VER`).
- Inline functions called from other files: cl emits an out-of-line copy of an inline function wherever it
  doesn't inline a call, and the source relies on that. 22 functions in 10 files are defined
  `inline`/`__inline` in one .cpp and called from others through a plain declaration (BaseCamera's
  constructor, the Profile getters, `PushVec::operator-=`, `SceneManager::SphereCast`, ...); clang emits
  none of them. `-fkeep-inline-functions` is GCC's (clang ignores it), and clang-compat.h's `used` macro
  breaks libstdc++. So each of the 10 files ends in a `#ifndef _MSC_VER` block that keeps them (a `used`
  static holding each function's address; constructors and the destructor through a `used` function that
  calls them). clang emits only the base-object variants of those (C2/D2), while the other files call the
  complete-object ones (C1/D1). For classes without virtual bases the two are the same, and
  port/alternatename.cmake defines one as the other.
- `#pragma bss_seg` (the pools' heads and the feature block, tools/pools.py): clang applies it to C++
  definitions only, from C++11 on (C++98 mode ignores it), and never to a C tentative definition
  (`int x;`), in the GNU driver and clang-cl alike. L0 gave the 10 C ones `__attribute__((section))` under
  `#ifdef __clang__` and ordered the sections with a linker script, which works on ELF (all `NOLOAD`) but
  not for clang-cl: a section clang is given is an initialised one, and lld-link never puts it next to
  pools.obj's uninitialised rests (clang2 checked the map). Since clang2 both clang builds declare the
  pools whole under `__clang__`, sized by `tools/pools.py --header` (force-included), and
  PCInitGraphicsCaps clears the feature block global by global there (docs/clang.md, "The standalone
  exe's build-time pieces"): no attributes, rests or linker script.
- `#pragma comment(lib, ...)`: ELF keeps them as `.deplibs` entries, so the link uses `--no-dependent-libraries`.
- `main`: pcapi.cpp's `WinMain` calls the game's `main` (biomain.cpp), but on Linux the C runtime calls
  `main`. The link uses `-Wl,--wrap=main`, so the runtime's call goes to port/sdl/main.c's `__wrap_main`,
  which calls `WinMain`; pcapi.cpp is compiled with `-Dmain=__real_main`, so its call reaches the game's.

### 1.12 MSVC-only reliance met in L0

Left as they are (decompiled behaviour), to settle in a later stage:

- creaturedata.cpp copies pointers to member functions as 16 bytes (`MEMFN16`; six copies: the defaults,
  `xAttack`, `xAttackFunc`, `xMove`, `xMoveAnim`) into `int MoveFn[4]`-style fields. On Itanium a pointer to
  member is 8 bytes in a 0xc-byte table entry, so each copy also read the next entry's first 8 bytes, or 8
  bytes past the end for a table's last entry. The calls read the first 8 bytes, which are right. **Fixed in
  L4:** a `MEMFN_COPY(dst, src)` macro, cl's 16-byte copy under `_MSC_VER` and `memcpy` of `sizeof` the
  pointer otherwise (the rest of the field keeps what it had).
- shader_lexical.cpp `SHADER_CLASS(-128) = 4` writes 128 bytes before `shader_lexical_table` (char 0x80
  as a signed index). In the original the table is at 0x3533230, so the write lands at 0x35331b0:
  `crc16_table` (0x3532e28, 256 `unsigned int`s, filled by a static constructor before main) + 0x388, the
  low byte of `crc16_table[226]`. `ShaderLexicalClassesInit` runs when the shader manager starts, so every
  `Crc16` of a shader key in the original uses 226's entry with its low byte 4 (0x...04 instead of the
  table's value). In either clang build the write hit whatever the linker put there (in ours, not the CRC
  table). **Fixed in L4** (`#ifndef _MSC_VER`): the Linux build writes that byte of `crc16_table[226]`, so
  the shader keys are the original's. Only `NuShaderObjectKeyGenerate` uses `Crc16`. Since oob1 (1.22) both
  port builds (`#ifdef __clang__`, the clang-cl exe too) read and write every entry before the table where the
  original has it, through `ShaderLexicalClassEntry`, this write included.
- PCInitGraphicsCaps clears 0x98 bytes from `pc_hw_feature_5` (clang: `-Wfortify-source`). That works
  because of the ordered `.bhf` sections, as on Windows.
- `va_start` after a promoted parameter (nusound.cpp, dsplay_bink.cpp; `-Wvarargs`): undefined by the
  standard, but it works on i386 as it does with cl.
- `int x : 1` bit-fields set to 1 read back as -1 (GuiGame.cpp, bgproc_pc.c). cl does the same (signed int
  bit-fields), so nothing changes.
- GenWeapon.cpp jumps past initialised locals (`VuVec mom` in a `case`), which cl accepts. On Linux the
  same lines sit in a block (`#ifdef _MSC_VER`), and the behaviour is the same.

### 1.13 Met in L1

- clang moves 16-byte aligned types (`VuVec`, `VuMtx`, declared `__declspec(align(16))`) with `movaps`, but
  the game reads them through pointers to 4-aligned globals (`numtx_identity` is at a 16-byte boundary in
  the original, 0x6174e0, not in ours): `GenWeapon::Reset` faulted on the loader thread. cl never uses
  aligned moves for these copies. `-mno-implicit-float` on the game's files keeps clang from making SSE
  copies of its own, as clang2's clang-cl build does (its branch, not merged yet, counts 737 such casts in
  61 files).
- Interfaces the original uses without checking them, so that a failing stand-in crashes where Windows
  would have worked: `DirectInput8Create`'s object and devices (`NuKeyboardOwner::Setup`), DirectSound's
  factory in the sample worker (`SoundVoiceManagerPC::LoadSample`, nusound.cpp:476), the effects
  (`PCRndrBloom`, `pc_effects[8].effect`), the effect compiler's output (`ShaderGenCompile`).
- DXVK native's COM objects are called through the game's own interface declarations as C++ virtual calls:
  `__stdcall` is defined away (bh-linux.h), DXVK's `IUnknown` has no virtual destructor, so the vtables
  match. The port's own COM objects (dinput.c, dsound.c, bhdx9/core.c) are C structs whose first member
  points at a table of functions with `this` first.
- `D3DXCompileShader` is asked for `vs_1_1` (ShaderGen's vertex programs) although DXVK reports shader
  model 3: answered in 1.14.

### 1.14 Met in L2

- Shader model 1 is the game's choice, not the device's: `PCInitGraphicsCaps` (matched) takes the shader
  version from nuconfig.txt's `NU_PCSHADERVER` (config 0x13): above 0 it is used as is, -1 asks the caps, and
  anything else leaves it 0, which the "no ps 1.1" branch turns into shader model 1 with software vertex
  processing. run/game's nuconfig.txt (the installed one) says 0; the Wine prefix's user nuconfig.txt, which the
  smoke references ran with, says 4 (and 1024x768). The original on Windows would do the same with these files.
  `port/deps/run.sh`'s `BH_NUCONFIG` seeds the user folder's nuconfig.txt, and the L2 runs use the prefix's.
  With 4, every program compiles as `vs_3_0`/`ps_3_0`. With shader model 1 (the installed file), vkd3d-shader
  2.1 can't write faceon's `ps_1_1` (`tex2D` becomes `texld`, which it doesn't allow below ps_1_4), so faceon
  is NULL as under Wine, and the game reaches the main menu at 640x480 with its flythrough strongly blurred
  (not compared: no reference was made at shader model 1). Before the textures loaded (run r1), many `ps_1_1`
  material programs failed too ("Register r2 exceeds limits", `texld`) and lavapipe reported a hung device.
  A fallback to `ps_2_0` bytecode when vkd3d-shader refuses ps_1_x would be a small change in compile.c, left
  for a decision. Who writes `NU_PCSHADERVER 4` on Windows (the options menu,
  a launcher, or a harness worker by hand) wasn't checked: L4's user-folder work should find out.
- The localized intro: the installer's MSI Directory table gives the `files_<languages>` folders (Movies'
  `files_EFIGSD`, the data folder's, the outro's, `files_UK` and the rest) the target `.`, the parent itself,
  with the source name after the `|` (`.:FILES_~1|files_EFIGSD`), and the components carry the language
  conditions. So the installed game has `Movies/Bionicle_IntroV3_PC_1109.bik`, and the game only ever asks
  for `movies\X`; msiextract (tools/extract_orig.py) kept the source folders (fixed by route1: extract_orig.py
  now moves them where the installer puts them, from the MSI's Directory table). port/shim/path.c looks in a
  `files_<BH_LANGUAGE_SET, default EFIGSD>` subfolder, then any `files_*`, when a read under the game folder
  misses, which is where the installer would have put the file.
- vkd3d-shader 2.1 can't write all of an fx_2_0 effect from text: `VertexShader` and `PixelShader` are
  keywords (the faceon text names its entry points so), sampler_state initialisers aren't written, nor are
  `VertexShader = compile vs_2_0 f()` assignments. port/bhdx9/fx2.c builds around it (2.2).
- Wine's d3dx9 calls DXT through bcdec.h (decoding) and stb_dxt.h (encoding), MIT and public-domain
  libraries: not copied (the orders allow only LGPL code without asking); port/bhdx9/dxt.c is ours, under
  their names. stb_dxt's encoder does a refinement step ours doesn't, so DXT mips made at load differ in
  their low bits from Wine's, as Wine's already differ from D3DX's.
- DXVK 3.2.1 native writes its shader cache to `~/.cache/dxvk` unless `DXVK_SHADER_CACHE_PATH` is set:
  run.sh now keeps it in the run folder.

### 1.15 Met in L3

- The order at start-up: `BinkSetSoundSystem(BinkOpenDirectSound, 0)` (the game's DirectSound doesn't exist
  yet), the Eidos/TT movie, the intro, and only then `DirectSoundCreate8` (`SoundVoiceManagerPC::Init`), the
  two stream buffers and the samples. So the movies' sound can't wait for the game's DirectSound: the port's
  `BinkSetSoundSystem` starts the mixer itself.
- What the game makes (run r4, `BH_DSOUND_LOG`): a primary buffer (flags 0x11, `CTRL3D`, for the listener),
  two stream buffers (0x180: volume and position notify; 529200 bytes, 3 s of 44.1 kHz stereo, four
  notifications at the quarters), and about 160 sample buffers (0xb8; mono 16-bit, 22050 Hz mostly, some
  11025 and 44100), voices as `DuplicateSoundBuffer`s of them. Nothing uses `CTRLPAN`, stereo 3D buffers or
  8-bit data.
- Levels as the game sets them: the volume table (`SetVolumeTableIndex`) is 2000 log10(i / 16383) mB, so the
  game's linear volumes become DirectSound's decibels and the mixer's 10^(mB/2000) gives the linear gain
  back. With run/game's nuconfig.txt (`NU_PCSOUNDVOLUME 8`, `NU_PCMUSICVOLUME 10`) a menu click plays at
  -793 mB (0.40) and centred (3D at the listener: 0.707 each side, so 0.284), the title music at 0 mB after a
  fade-in from -2063 over 3 s (SoundManager's fader).
- After New Game the save slot screen draws on black, and the game's screen fade (`DAT_0065173c`, 1 = black,
  levelmgr.cpp) mutes music and effects with it: `SoundManager::ProcessEvenWhenPaused` multiplies both
  faders by 1 - fade, so the music stream restarts at -10000 and the clicks play at -10000. The original
  under Wine is silent there too (1.18).
- The streams take the stream buffer's format (config 6, 44.1 kHz stereo) whatever the file says
  (`WavReader::Open`'s format is read into `format2` and not used). One cut-scene file is mono
  (`_Cutscenes/S3/S3_Krekka_Intro`, 11.6 s), as is the installer's .wgt of it, so it plays at twice
  the speed on Windows as here (heard in the port in game: 1.18).
- The Eidos/TT movie can be skipped only in a window, and the window is counted in iterations of the movie
  loop, not in time: `cbPlayVideo` (main.cpp) runs once per iteration with `FRAMETIME` 1/60, `FMVTimer`
  (3) must have run out and `FMVSkipDelay` (`LogoSkipDelay`, 50) must not have, so Return works from
  iteration 180 to 3000. An iteration is a frame shown or a `BinkSleep(500)`, which calls `Sleep(1)` every
  other time: on Linux (1 ms sleeps) the loop ran 430 times a second, so the window closed about 7 s into
  the movie, and keys at 12, 30 and 40 s did nothing. On Windows' default 15.6 ms timer it would be about
  25 s, unless binkw32 or the game raises the timer resolution (not checked). Timing-dependent in the
  original too; the intro has no such window.

### 1.16 Met in L4

- **References in MS inline assembly.** camera.cpp's `VU_MAGNITUDE` (inside `Camera::CalcPlayerCamera`)
  does `mov eax, vec` with `vec` a reference parameter (`VuVec &TempDir`): cl loads the pointer from the
  parameter slot (the original's `mov eax, [ebp+0x14]`), clang takes the reference as the object and loads
  `TempDir.x` (a float, 0x3f5e6dd0, then `movaps` from it: SIGSEGV as soon as the hub's camera ran). The
  clang builds' copy of the macro goes through a pointer local, as the macro's nine other copies in the
  game already do: found here and by clang2 for the clang-cl exe at the same time; main keeps clang2's
  form (`BH_VU_MAGNITUDE_ADDR` under `__clang__`, docs/clang.md). Checked: no other `__asm` block names
  a reference (the rest take pointers, `this`, or locals). Since s64b the clang builds have the macro in
  C (VuVec.h's `bh_vu_magnitude`, which takes the address), and `BH_VU_MAGNITUDE_ADDR` is gone.
- **DirectInput's mouse axes are absolute.** `NuKeyboardOwner::Setup` sets `DIPROP_AXISMODE` to
  `DIPROPAXISMODE_ABS` and `UpdateMouse` takes the difference of two polls; L2's shim reported the
  motion since the last poll (relative mode's meaning), so the game saw differences of differences.
  port/shim/dinput.c now follows the property: absolute axes sum all the motion so far.
- **The exclusive mouse.** After start-up the game takes the mouse exclusively (`SetMouseCooperative(1)`:
  `DISCL_EXCLUSIVE | DISCL_FOREGROUND`): Windows hides the cursor and the motion has no screen edge.
  `SDL_SetWindowRelativeMouseMode` failed in the test runs ("That operation is not supported"): SDL3's X11 driver
  needs XInput2 for relative mode, our SDL in build/deps has none (no libXi in nix/linux-deps.nix:
  `SDL_X11_XINPUT` off), and SDL3 dropped SDL2's warp emulation. So the port follows the pointer: while
  the mouse is exclusive, the cursor is hidden, motion events are ignored, and once a frame (after the
  event pump) the pointer's position on the screen (`SDL_GetGlobalMouseState`: XQueryPointer) less the
  last one is the motion; within a quarter of the window from an edge the pointer goes back to the middle
  (port/sdl/window.c). A first try warped after every motion event and measured from the middle, which
  counted queued events against the wrong origin: the route's turns came out different and it lost its way
  at the second checkpoint. With libXi added to the deps (a store addition), SDL's own relative mode would
  take over without a change here. **L5 (linux7):** libXi and libXfixes are in nix/linux-deps.nix and SDL3 is
  built with `SDL_X11_XINPUT` (dlopen of libXi.so.6); relative mode now works, under Xvfb too (raw XInput2
  motion: xdotool's `mousemove_relative` arrives as the same deltas; an absolute `mousemove` once gives one
  large jump, which playgame only sends before the game takes the mouse), and the game log says "mouse
  exclusive (SDL's relative mode)". The pointer-following code stays as the fallback when relative mode
  fails (no libXi on the system).
- **Keyboard focus under Xvfb.** With no window manager, SDL takes key events only after a FocusIn on its
  window; a `windowfocus` sent before the window is viewable is lost, and the game then ignores every key
  (the logo can't be skipped). playgame --linux focuses the window once it is visible and again before
  each key (docs/running.md).
- **The intro is not in the Wine install** (until route1, 2026-12-23). run/game had the localized intro only
  in `Movies/files_EFIGSD`, so the original under Wine went from the logo straight to the title, while the
  Linux build found it (1.14) and played its 88 s. route1 moved it to `Movies/` in run/game and orig/game
  and taught tools/extract_orig.py the MSI's layout (docs/running.md, "What setup does"); now both play it,
  and the smoke runners let it play out (the boot's keys follow the title music, smoke.py `MusicWatch`).
- **No save by accident:** `BH_NO_SAVES=1` makes port/shim/path.c send writes of `savegame.bin` and
  `code.bin` to /dev/null (test runs; playgame --linux sets it). A failed `fopen` would not do:
  `saveloadASSave` writes through it unchecked, as the original, and the game crashed (seen once).

### 1.17 Met in L5

- **Gamepads, the game's way.** `NuKeyboardOwner::Setup`/`RescanDevices` enumerate game controllers with
  DirectInput (`EnumDevices(DI8DEVCLASS_GAMECTRL)`); `InputEnumDevices` asks `IsXInputDevice` (Microsoft's
  sample, verbatim: WMI's `Win32_PNPEntity`, a `DeviceID` containing `IG_`, its `VID_`/`PID_` against the
  product GUID's first DWORD) and puts an XInput pad at the next of ports 0-3, read with `XInputGetState`
  (pcapi.cpp `SampleDevice`), and any other joystick at ports 4-9 through a DirectInput device
  (`c_dfDIJoystick2`, `DIPROP_RANGE` -32768..32767 per axis). Its configuration is found by product ID in
  Mappings.dat, then in `PcStaticInputConfigs` ("XBOX 360 For Windows (Controller)", 0x028E045E). The port
  (port/sdl/pads.c) keeps SDL's joysticks in arrival order: those SDL knows as gamepads are XInput users 0-3
  and report 045E:028E, so the game binds its own 360 configuration whatever the pad; the rest are
  DirectInput joysticks with their real VID/PID. port/shim/wmi.c answers the WMI walk with one
  `USB\VID_045E&PID_028E&IG_0N\...` entry per XInput pad; port/shim/xinput.c and dinput.c's joystick
  device read the state from SDL. Hot plug is the game's own: SDL's added/removed events go to
  `ScheduleRescan` (WindowProc's `WM_DEVICECHANGE`), and the game re-enumerates three times, 2 s apart.
- **Who is player 1.** Before the title is dismissed the game follows any pad; at "Press any button"
  (GuiGame.cpp's key scan) the device that is pressed becomes game pad 0, and afterwards only a pad that
  presses Start or Back takes over (and only if game pad 0's device went away: `NuPadUpdatePads`). So a pad
  plugged in after the keyboard took the title does nothing until it is unplugged and plugged back with
  Start, as on Windows.
- **Tested without hardware** (SDL's virtual joysticks; /dev/uinput was not writable on the test machine): `BH_PAD_FIFO`
  takes lines (`attach`, `attachjoy VID PID AXES BUTTONS HATS`, `button`, `axis`, `hat`, `detach`) and
  `tools/playgame pad --linux ...` writes them (docs/running.md). Seen, with screenshots in
  build/scratch/linux7/play: the pad's A took the title, its d-pad moved the main menu to Load Game, A
  and Up/A confirmed the load, the left stick walked the Toa into the hub's corridor; unplugged, the game
  re-enumerated and found no pad; a pad plugged back opened the pause menu with Start and drove Options >
  Configure Controls > Accept, which wrote Mappings.dat with its 360 configuration. A virtual 4-axis,
  8-button, 1-hat joystick (1234:5678) went the DirectInput way: `CreateDevice`, `GetCapabilities` (4, 8, 1),
  `SetCooperativeLevel(9)`, and `GetDeviceState` gave lX 32767, rgbButtons[3] 0x80 and POV 9000 for the
  right hat (`BH_PAD_LOG=1` logs both kinds of state).
- **The DIK table** (tools/diktable.py, 5.4): every SDL scancode the port maps has a DIK code with the name
  dinput.h gives it, every key the game's two keyboard configurations bind is reachable, and the game's key
  names (`NuConfigKeyNames`, src/stubs/0x6115c8.c, checked against the exe) agree with the codes except
  where the original is wrong: its table is two off at 0x54-0x57 (it calls 0x55 F11 and 0x57 F13, so the F11
  key shows as "NUKEY_F13", the <> key as "NUKEY_F12", and F12 has no name) and it names NEXTTRACK at 0x98
  (the key sends 0x99). 15 named keys can't be pressed on a USB keyboard (NEC PC-98 and J3100 keys, the
  launch keys SDL 3 dropped). The table gained keypad =, F13-F24, the international and media keys
  (Microsoft's USB HID to scan code table). Mappings.dat and the user's nuconfig.txt can be checked too.
- **Saves and loads** (in a scratch `XDG_DATA_HOME`, `tools/playgame start --linux --saves DIR`): New Game,
  slot 1, Confirm Save's Yes wrote `EIDOS/BIONICLE Heroes/savegame_0/savegame.bin` (4100 bytes: version 14,
  chunks 1, 7, 5, 2, 3, 4, 6, the checksum right) and `code.bin` (4 bytes, 0); the next session's Load Game
  showed slot 1 at 0%, loaded it with no "corrupt" message and went on to the hub. The format is a field
  stream (1.6: docs/64bit.md 3.6 found it first), so a Windows save loads byte for byte; not compared with a
  save the Windows build wrote, as no Wine run may save (a save from a real Windows install would settle it).
- **The first run's shader model.** On Windows nothing sets `NU_PCSHADERVER` on a first run: the installer
  copies the same nuconfig.txt (`NU_PCSHADERVER 0`, 640x480) into each language folder (files_UK etc. on the
  disc; orig/nuconfig.txt), its MSI custom actions only set ARPINSTALLLOCATION and the all-users profile,
  and the game writes the user folder's copy only from the video options (`GUI_SetShader`, slider 0 to 0,
  else slider + 1) or when the value is -1 (`PCInitGraphicsCaps` detects the caps' shader model and calls
  `PCWriteNuConfig`). So a first run on Windows is shader model 1 with software vertex processing until the
  player raises it; the Wine prefix's 4 came from tools/gamesettings.py. On Linux shader model 1 is the
  path vkd3d-shader can't fully write (1.14), so port/shim/path.c seeds the user folder's nuconfig.txt from
  the game folder's with `NU_PCSHADERVER -1` before the game first reads it; the game then wrote 4 (shader
  model 3.0) itself. A departure from the original's first run, for the port's sake.
- **Paths.** The game's user-folder files all go to the user folder (2.7: Mappings.dat's flags-0 path
  already holds it); nothing writes the game folder or the current directory on the routes tried.
- **The replay harness** (replay1, docs/replay.md) is in both port builds (port/replay, CMake option
  `BH_REPLAY`, on by default; seams in src/ that are empty in the matching build). It records the keyboard
  and the mouse at their `GetDeviceState` reads (and since replay3 the pads: docs/replay.md, "Pads"), runs at a fixed step from `NuFrameEnd`, loads in the
  foreground and writes a state line a frame. One original fault met on the way: with `multithreaded` 0 from
  the start (the original's own `NOBGLOAD` switch does the same), `NuFrameEndBgLoadPS` reads
  `bg_list->head` in the intro's frames, before StartGame's `bgProcInit` has made the list (a null read:
  SIGSEGV at 0x8 on Linux). The harness's seam (`BH_REPLAY_BG_READY`, bgproc_pc.c) returns while the list is
  null, in its modes only; a normal run is unchanged. Each build replays its recordings identically; across
  the builds replay1 found two differences: the C library's `rand()` (MSVC's against glibc's: other
  sequences, and debris.c's `GenCodeImplode` scales it for a 31-bit RAND_MAX, so imploding debris lived up
  to 2.43 times as long on Linux), and a construction prompt shown by the clang-cl exe only. replay2 fixed
  both (1.19): MSVC's `rand()` in the Linux build, and a stand-in class's virtual slot count.

### 1.18 Met in the sound checks (sound1)

The original under Wine against the port on Linux, by recordings compared sample by sample, not by ear
(sound1, 2026-12-24; runs and scripts in build/scratch/sound1, not in the tree). The original's sound was
taken only from its own session's null sink: `pw-record --target bionicle-mute-<supervisor>` with
`stream.capture.sink`, `node.dont-reconnect` and `node.dont-fallback`, linked to that sink's monitor ports
and nothing else (`pw-link -l`), sink, stream and recorder volumes 1.0 (read from `pw-dump`), 48 kHz; the
port's from SDL's disk driver (`playgame start --linux --sound`, `audio.raw`, 44.1 kHz float). Wine's
capture runs 0.33% slow against the files (the null sink's clock), so streams were matched in 1 s windows,
each re-aligned to a fraction of a sample, and effects with the music subtracted at gain 1.

- **Levels per kind of sound** (title, main menu, save screen, hub, Piraka Bluff; Wine minus port):

  | Sound | How | Port | Wine | Difference |
  |---|---|---|---|---|
  | Title and menu music (Titles.wgt, stream) | gain against the file, 1 s windows | 1.0000, residual 0 | 1.0000 (22 of 27 windows; the rest are Wine's ~21 ms stream skips under load) | 0.00 dB |
  | Hub music (Hub_Night.wgt) | same | 1.0000 | 1.0000 | 0.00 dB |
  | Level music (Water1_Lo.wgt) | same, where Wine's stream didn't stutter | 1.0 | 1.0 | 0.00 dB |
  | Intro movie (Bink, English track) | aligned gain, 11 windows | | | -0.02 dB |
  | Eidos/TT movie | same | | | -0.00 dB |
  | Menu click (22050 Hz mono sample, -793 mB, at the listener) | 4 clicks each, RMS and peak over the click | -28.2 dB, peak -11.2 dBFS | -27.9 dB, -10.7 dBFS | aligned gain within 0.2 dB; by band: 0-1 kHz -0.02, 1-3 kHz +0.15, 3-6 kHz +0.77, 6-9 kHz +2.32, 9-11 kHz -4.8 dB, and the port's images above 11 kHz (absent in Wine) |
  | Same, after the resampler change below | | -27.8 dB, -10.7 dBFS | | 0-9 kHz within 0.04 dB; 9-11 kHz -3.0 dB (Wine's filter is steeper near its edge); above 11 kHz 49 dB less than before |
  | Save slot screen | | silent (the stream restarts at -10000, 1.15) | digital zero on the slot screen | same |
  | Hub weapon fire (3D, random sample variants) | energy and balance of the bursts | | | energy within 0.15 dB; L-R 0.6 against 0.5 dB; one fixed-position sound 1.8 dB to the left in both |

  So the game's own levels come out the same: DirectSound's millibels as gains, the streams and movies at
  unity. The one difference was the port's linear interpolation for samples below 44.1 kHz.
- **Resampling.** Linear interpolation from 22050 Hz loses 1.4 dB at a quarter of the source's rate, 3-5 dB
  from 0.35 to 0.5 of it (the clicks above: 2.3 dB at 6-9 kHz), and leaves images of the whole band above
  11 kHz only 7-27 dB down. Wine 11.0's dsound resamples with a 66-tap FIR (dlls/dsound/fir.h; measured:
  flat to 0.35 of the source rate, -0.4 dB at 0.40, -4 dB at 0.42, 75 dB or more down from 0.48). The mixer
  now interpolates samples with a Kaiser-windowed sinc (32 taps, beta 6, cut off at 0.44 of the lower of the
  source and output rates, 256 tabulated phases linearly interpolated; the kernel stretched over more frames
  when a sample plays above 44.1 kHz): flat to 0.38, -0.4 dB at 0.40, -6 dB at 0.44, images 62 dB down or
  more. Offline, white noise through the mixer at 22050 Hz (build/scratch/sound1/mixtest): before -0.5 dB at
  0.1-0.2 of the source's rate, -1.4 at 0.2-0.3, -3.2 at 0.35-0.4, -5.4 at 0.45-0.5, images at -7.5 to -27
  dB; after 0.0 dB up to 0.40, -2.8 dB at 0.40-0.45, -16.6 dB at 0.45-0.5, images about -55 dB; the same
  at 11025 and 48000 Hz. A sample at 44.1 kHz on a whole frame is still copied (the streams: Titles.wgt
  still matches its file exactly). Cost: about 0.2% of one core per playing voice (0.06% before). The
  movie's queue (48 kHz Bink audio) still interpolates linearly.
- **3D sound in the hub and Piraka Bluff.** Positional sounds play on Linux: about 290 `Play`s in the level
  run, each with its own left and right gains (`BH_DSOUND_LOG`; e.g. 0.311 and 0.253), and their volumes
  carry the game's own distance fade (-800 to -4900 mB: `PCSoundPositionVolume`), as the game gives
  DirectSound minimum and maximum distances of 1e9 and rolloff 0 (`Setup3DVoice`): DirectSound only pans.
  Against Wine, the hub's fire matched in energy and balance (table); single in-level sounds don't
  correlate between runs (random variants, different moments), so the pan was compared in the hub only.
  The pan law is Wine's (2.4), the same arithmetic, so it agrees by construction.
- **Wine's distance law against Microsoft's documentation.** Microsoft: full volume inside the minimum
  distance, half the volume (amplitude: -6 dB) per doubling beyond it; past the maximum distance the volume
  no longer decreases, or the sound is silent with `DSBCAPS_MUTE3DATMAXDISTANCE`; the rolloff factor (0 to
  10) "represents a multiple of the real-world rolloff", 0 meaning no attenuation ("Minimum and Maximum
  Distances", "Rolloff Factor", DirectSound's documentation on learn.microsoft.com). Wine 11.0
  (`DSOUND_Calc3DBuffer`) clamps the distance to [min, max] (muting beyond max with the flag), then scales
  the distance past min by the rolloff, d' = min + (d - min) x rolloff, and attenuates 20 log10(d' / min)
  dB. That is Microsoft's law for rolloff 0 and 1, but not for others: at 4 x min, rolloff 2 gives -24 dB
  by the documentation (twice the decibels) and -16.9 dB in Wine (d' = 7 min); rolloff 0.5 gives -6 dB and
  -8 dB. The documentation gives no pan law; Wine's is OpenAL Soft's constant-power pan between speakers at
  -90 and +90 degrees, with cones interpolated linearly in millibels. **The port follows Wine's**: the
  game's settings (rolloff 0, distances 1e9) make the two laws give the same result, and Wine is the
  DirectSound we can measure against (Windows' own software 3D still isn't: 8).
- **`bionicle FRENCH` (linux5's r9).** The original does the same. biomain.cpp's `main` uses its built-in
  arguments (`_noconsole newstatus path .\ Hints DFS bionicle.dat mouse music fmv attractfmv cfgc noambsfx
  stream_ext .wgt`) only when there are none; with FRENCH alone there is no `path .\` (`app_path` stays
  the developers' `\\DEV4\DRIVE\PROJECTS\BIONICLE\WORKING\DATA\`) and no `DFS bionicle.dat` (the data file
  isn't opened), so no GUI data loads, `theGuiMaker->FindFont("default")` returns NULL and `StartGame`
  reads `->qfnt` at address 0x44. The original under Wine (`playgame start -- FRENCH`, no keys) stopped at
  73 s with "page fault on read access to 0x00000044 at 0x0048979c" (`mov eax,[eax+0x44]` after the call to
  FindFont at 0x4b9190), the port with signal 11 at 0x44: the original's behaviour, left alone. French
  needs the built-in list given in full, then FRENCH: with the fix below the port runs that way through
  both movies, the intro on its audio track 2 (0 without FRENCH).
- **15 arguments or more: port only.** That full list is 16 arguments, 17 entries with the program, and
  `PcArgv` has 16. `ParsePlatformArguments` (pcapi.cpp) stores past its end, and `SetOverrides` walks it
  to a null entry. In the original the 0x190 bytes after it (to 0x34d7610) are unused and zero, so this
  works; in the port's layout the next variable followed, and with 15 arguments the walk read the text
  "/hom" as a pointer (signal 11 at 0x6d6f682f in `SetOverrides`). Fixed behind `#ifdef __clang__`:
  `PcArgv[100]`, the room the original has (MSVC output unchanged).
- **S3_Krekka_Intro.** The original plays it at twice its speed, and the port matches. The streams copy a
  file's bytes into the 44.1 kHz stereo stream buffer whatever its format (1.15; `WavReader::Open`,
  `Read`, `GetSize` and `SoundQueue::Run` are exact matches of the original's code), so the mono file's
  11.55 s play in 5.78 s, even samples left and odd right. Checked in the port in game: a game folder of
  symlinks with S3_Krekka_Intro.wgt in S3_Intro.wgt's place (the cut-scene sound that starts the level)
  and `... stream_ext .wgt Level Stronghold3`: the recording matches the file read as stereo frames from
  the stream's `Play` (gain 0.8005 = -193 mB, correlation 0.99, the rest the level's other sounds) and not
  the file at its own speed (correlation -0.04). Under Wine the stream buffer's format is all DirectSound
  sees, and the same buffer plays the stereo files at their own speed (the music above), so the original
  plays this file's bytes at 2x as well. The original wasn't heard reaching it: the cut-scene comes at the
  level's boss, and the Wine session's game folder (run/game, its working folder, where the streams open)
  is shared and can't be swapped.
- Under Wine, one run of the original (of two) hung on a black screen after entering Piraka Bluff's portal
  (over 6 minutes at 350% CPU; Escape did nothing); the other went in. Not the recording: a race in the
  game's background downloads (1.20).

### 1.19 Met in the replays across the builds (replay2)

The Linux build and the clang-cl exe under Wine replaying the same recordings (docs/replay.md, Results;
replay2, 2026-12-24). Two causes, both fixed; since then the two builds give identical state lines on both
recordings tried.

- **`rand()` and `srand()` are MSVC 7.1's** (Chris, 2026-12-24; port/shim/crt.c). The original links LIBCMT,
  the multithreaded static CRT: its `rand` (0x5b562a) and `srand` (0x5b561d) call `_getptd` (0x5b9a9b) and
  keep `_holdrand` at +0x14 in the thread's `_tiddata`, which `_getptd` sets to 1 when it makes a thread's
  block (0x5b9ae3, `mov dword [esi+0x14], 1`). So the state is per thread and starts at 1; `rand` returns
  `(_holdrand = _holdrand * 214013 + 2531011) >> 16 & 0x7fff`. The shim does the same with a `__thread`
  state, and defines both with hidden visibility: every call in the exe binds to them (in the Linux exe
  `rand` and `srand` are local symbols, not in `.dynsym`, and the three calls are direct, none through the
  PLT), and nothing is exported, so the shared libraries (SDL, DXVK, FFmpeg, Mesa) and the plugins keep
  glibc's. No plugin imports `rand` (the example plugins' .so files and DLLs, checked with nm and objdump),
  so a plugin can't draw from the game's sequence (docs/plugins.md 7.3). glibc's `rand()` had another
  generator and RAND_MAX 2^31-1; the Linux build drew other numbers from the same seeds (creatures,
  pickups, weapons, the loading screen: `RandomInt`/`RandomFloat`, support.cpp) and debris.c's
  `GenCodeImplode`, which scales `rand()` by 1503238528 (0.7 * 2^31), gave imploding debris up to 2.43
  times the original's life (docs/replay.md). bh-linux.h defines RAND_MAX 0x7fff after `<stdlib.h>`. No
  game source names RAND_MAX (`RandomInt` and `RandomFloat` take `rand() % 0x4000`; GenCodeImplode has its
  own constant), so no object compiles differently for it; it is there for new code. replay1's opt-in
  (`BH_CRT_RAND=msvc`, an interposer in port/replay/replay.c) is gone.
- **Stand-in classes that count virtual slots: the Itanium ABI's two destructor slots.** support.cpp can't
  include guimaker.h, so it declares a `GUIWindow` of its own with what `AlternateFlashGuiWindows` uses:
  the `active` bit and `Activate`, the eleventh virtual, after ten placeholders (`Slot0` standing for the
  destructor). In MSVC's ABI a virtual destructor takes one slot (the scalar deleting destructor), so the
  call is through +0x28, as in the original. In the Itanium C++ ABI of the Linux build it takes two
  (complete and deleting), so the real class has `Activate` at +0x2c, and the call through +0x28 reached
  `GUIWindow::ContainsRotRectPoint(float, float, int *)`: on Linux every flash call did nothing and the
  construction prompts (`Tooltip_ConstractToa` and its three siblings, help.cpp's `Help::Process`) never
  showed. levelmgr.cpp's `CsmVtable` (a view of the cut-scene manager, to call its slot 6,
  `ProcessEvenWhenPaused`, from `LevelManager::ResetPuzzles`) had the same flaw: on Linux the call reached
  `CutSceneManager::Process(NULL, NULL)`. Both now declare `virtual ~X();` in place of `Slot0` outside
  `_MSC_VER` (MSVC and clang-cl unchanged); the destructor is declared only (neither class is ever
  constructed, so no vtable or destructor is emitted). In the Linux exe the calls are now through +0x2c
  (`GUIWindow::Activate` in `_ZTV9GUIWindow`) and +0x1c (`CutSceneManager::ProcessEvenWhenPaused` in
  `_ZTV15CutSceneManager`). Found by `BH_REPLAY_DEBUG` (docs/replay.md): the two builds had the same
  camera matrix, targets, ability target, puzzle segment, help state and `rand()` state, and Help::Process
  took the same branch to `AlternateFlashGuiWindows(Prompt_ConstractToa, ...)`, yet on Linux the window
  stayed inactive. No other stand-in class has placeholder slots before a call (searched: the other
  `Slot30`s are in real Thing subclasses, which declare the destructor; the other hand-made vtable calls
  are COM's, which have no destructor slots). The Linux smoke route passes 18/18 with the fix (smoke_linux.py). Since
  s64p, support.cpp uses guimaker.h's real `GUIWindow` (64bit.md step 14, item 4), so only `CsmVtable` is a
  stand-in now.

### 1.20 Met in the black-screen hunt (wine1)

- **A lost acknowledgement hangs the next level change** (wine1, 2026-12-24; docs/running.md "Known: a black
  screen at a level change"). `DownloadManager::ProcessEvenWhenPaused` stores `BGProc = bgPostRequest(BGDo,
  BGAck, ...)` after `bgPostRequest` has woken the loader thread (`SetEvent`); when the loader finishes the job
  first, its `BGProc = NULL` comes before the store and the stale pointer stays for good. `MainLevelLoop` waits
  for `BGProc == NULL` before it leaves a level, so the next level change never happens: the hub keeps running
  under a full fade, a black screen. Seen directly in the original under Wine (docs/running.md, run m4):
  `BGProc` stayed non-NULL in the hub with the loader idle and the job done, the next portal went black, and
  through the black `QuitLevelNow` was 1 with `BGProc` still the stale pointer.
  A data race (undefined behaviour) that breaks the port builds as well: the Linux build's `SetEvent`
  (port/shim/sync.c) wakes the loader just the same, only with a shorter window.
  Under `__clang__`, download.cpp now sets `BGProc` to a non-NULL marker before posting (it is only ever
  tested against NULL) and leaves the loader's NULL alone; a full request list (`bgPostRequest` returns NULL)
  puts it back to NULL, so the request is retried as before. The MSVC build is unchanged. A scratch build
  configured with `-DCMAKE_C_FLAGS=-DBH_NO_BGPROC_FIX -DCMAKE_CXX_FLAGS=-DBH_NO_BGPROC_FIX` keeps the original's
  order, for the race test (next item but one).
- **A cutscene that waits for the music's seek starts when the stream's thread is done: real time, not the
  fixed step** (wine2, 2026-12-24; docs/replay.md, "Music streams"). After wine1's merge the Linux build replayed
  rec/whub2.bhr (a Wine recording, identical on all 21870 frames before) with a first difference at frame 20070,
  and hub1.bhr at 6507: the second frame in Piraka Bluff, where the recording's level intro has begun (the
  `Fadein_cutscene` window alone, the player held) and the replay's hasn't (`CustomFade` and `Fadeout_cutscene`
  still up, the player a frame further down). With wine1's fix disabled whub2 passed, so it looked like an
  effect of the code's layout (an uninitialised read), but it isn't: here the build of main itself passed hub1's
  level start and failed whub2's, the same moment with the same values. The intro is played by `CutSceneManager::Play` with streamed audio:
  `MusicPreSeek` queues the seek on stereo stream 1 (`SoundQueue::SendCommand`: set the file, set the flags and
  start), and `CutSceneManager::Process` keeps the cutscene pending while `MusicSeeking()` says the stream is
  busy (`SoundQueue::GetStatus`: commands queued, or `state` 1 while the queue's own thread, `SoundQueue::Run`,
  opens the file, seeks and fills the ring buffer), for at most the 9 s of `m_PreseekTimeout`. So the frame the
  cutscene starts on depends on how fast that thread is. In the failing replay (`BH_REPLAY_DEBUG`'s new `mus=`
  and `pend=` fields) stream 1 was still busy when frame 6507 looked and idle by its end, and the cutscene
  started in 6508. The original does the same under Wine and on Windows; outside a replay it is a frame or two
  of delay at most. Fixed in the harness (`BH_REPLAY`, so the MSVC build is unchanged): while recording or
  replaying, `GetStatus` first waits (at most 5 s) until the queue's thread has done every command sent to it,
  counted per stream outside the class (sent in `SendCommand`, done in `Run` after each command), so the game
  always sees a thread that is never late. With it the Linux build replays whub2 identical again with wine1's
  fix in, and so does a scratch build with `-ftrivial-auto-var-init=pattern` (every uninitialised local filled
  with a pattern). clang's `-Wuninitialized -Wsometimes-uninitialized -Wconditional-uninitialized` over every
  game source give 57 warnings, reads of the original's own uninitialised locals that the decompilation keeps
  (several marked as such); the pattern build shows none of them is in play here.
- **The BGProc race on purpose** (wine2): port/shim/sync.c has a test switch, off by default,
  `BH_TEST_SETEVENT_WAIT=NAME`: `SetEvent` on the named event NAME waits (at most 10 s) until a waiter has taken
  the signal and a thread waits on the event again, that is, until the woken thread has done its work. With
  `BGWorkToDo` (bgproc_pc.c's `bg_event`) every download that `DownloadManager::ProcessEvenWhenPaused` posts is
  done by the loader before `bgPostRequest` returns: the order that loses the race. Events nobody has ever
  waited on (the foreground load, `multithreaded` 0, as in a replay) are left alone. The Linux build only: the
  clang-cl exe runs on Wine's kernel32, and the MSVC build never sees port/. `tools/portal.py --linux --race`
  sets it (docs/running.md, "Portal check"). A long job (the first level's background load) can keep the loader
  busy past the 10 s; the wait then gives up and says so on stderr ("no waiter came back"). With it the scratch
  build without the fix (`BH_NO_BGPROC_FIX`) had `BGProc` stuck at the hub's first download (22 and 24 s in)
  in both of its sessions and went black at the portal; the fixed build kept `BGProc` clear through all of the
  10 downloads the switch held in its three sessions, but did not get to Piraka Bluff: the switch also holds
  the main thread through a long download that the walk to the portal sets off, so the timed walk falls short
  (docs/running.md, "Portal check", runs).

### 1.21 Met in the play testers' follow-ups (play5)

- **The Zamor meter's eighth sphere wrote past two arrays** (play5, 2026-12-24; play6 found the crash). In a
  level, pause > Options > Configure Controls > Actions killed the Linux build (SIGSEGV at 0x80000025 in
  `GUI_ControlCodeHandler`, GuiGame.cpp, drawing the `[[fire]]` icon beside "Shoot" through `icon` = 0x80000001);
  from the main menu the same screen was fine. The GUI scripts draw the level HUD's Zamor meter as eight spheres
  (`drawZamorSphere int 0` to `int 7`; the status screen's `drawZamorSpherestatus` the same), one per eighth of
  the gold price, and `GUI_DrawZamorSphere`/`GUI_DrawZamorSphereStatus` seek `ZamorPulse[param]` and
  `ZamorPulseScale[param]` every frame; both were declared `float[7]`. The original has room for the eighth:
  `ZamorPulseScale` (0x603da0) is followed by `GoldOffset` at 0x603dc0 and the exe's eighth float there is 0.0,
  `ZamorPulse` (0x650700) by `anim_rotatestatus` at 0x650720. In the Linux build's layout the eighth `ZamorPulse`
  was `TooltipIconFire` and the eighth `ZamorPulseScale` was `TooltipIconOffsetX`: each frame a level's meter
  showed wrote a float into the cached icon pointer (the front end draws no meter, hence no crash there), and the
  next `[[fire]]` drew through it. The offset survived by luck (its value and the seek's target are both 1.0).
  An out-of-bounds write, undefined behaviour that the port's layout made fatal: under `__clang__` both arrays
  have 8 elements (`ZAMOR_SPHERES`, GuiGame.cpp); the MSVC build keeps 7 and is unchanged (`tools/gate.py
  --same-exe`: .text and .data the same). Eight in the MSVC build too moves the later globals (the gate fails on
  .text and .data), so the original declared 7 as well and its eighth element falls in the 4 bytes before the
  next global. The reference replays stay identical: hub1 on the bounds build below, whub2 (21870 frames) on the Linux build.
  Reproduced and checked on Linux: with a build of the tree before the fix, the hub's Piraka Bluff portal (its
  caption shows `[[fire]]`, which caches the icon), into the level, the Actions list from the pause menu: fine
  until the first Lego pickup shows the meter, then the same path crashed (SIGSEGV in `GUI_ControlCodeHandler`,
  at `icon->image->mtl`); with the fix, the same route and state twice without a crash. The original's Actions
  list from the hub's pause menu shows as from the main menu (under Wine).
- **Player 1 is the device that takes the title** (play5, after play4's notes; not ours). `NuPadUpdatePads`
  (nupad.c) gives game pad 0 to the device that presses a button at "Press any button", and afterwards another
  device takes over only with Start or Cross, and only once player 1's device is gone. The keyboard's game
  bindings (pcapi.cpp `TranslateBindings`) belong to the keyboard ports (10, 11); in menus `CombineUiButtons`
  adds the UI keys (Return, Escape, the arrows) to every port, so the keyboard drives the menus whoever is
  player 1, but not the game. With a pad as player 1 (Linux, `playgame pad`), checked in a run: the keys do
  not move the Toa in the hub (before any pause), Escape still opens the pause menu, Resume leaves the keys dead,
  `pad detach` too; then Escape (Pause, the keyboard's Start) makes the keyboard player 1, and after Resume the
  keys walk. That is all of play4's "input stalled after Start twice": the keys had never driven the Toa in
  that session. The credits (`Credits::Process`) end on any game button of player 1: with the keyboard as
  player 1, Escape ends them and Return does not, on Linux as in the original under Wine; with a pad as
  player 1, neither key does and the pad's buttons do (play4's B). The functions involved are exact matches.
  The original cannot be given the virtual pad (it is SDL's, inside the port; Wine sees no such device), nor
  can the MSVC or clang-cl exe, so the pad cases rest on the code and the keyboard cases on both builds.
  Options > Configure Controls > Actions from the main menu showed the list each time (with the keyboard as
  player 1 the keys, with a pad as player 1 the pad's buttons, even after a 0.05 s Return); play4's shot after
  its Return is still the Controls menu, so that Return was lost, not the screen.
- **Also compared** (play5): the main menu left alone plays the intro movie after about 30 s and comes back
  about 90 s later in the original under Wine too (play3's note). "Mask of Water Lost" when a Toa died in
  Piraka Bluff (play6, who took it for the white Toa) is the blue Toa's caption: `FPSPlayer::OnDeath`, an exact
  match, picks it by the slot (0 red, 1 blue, 2 green, 3 white, 4 brown, 5 black), and the shot's HUD mask is the
  blue one.
- **An array-bounds pass** (play5): a scratch Linux build with `-fsanitize=array-bounds
  -fsanitize-recover=array-bounds -fno-sanitize-link-runtime` and a small handler of its own linked in (the
  toolchain has no i686 UBSan runtime; with `-fsanitize-trap` the game stops at the first site, in
  `PCSetQualityLevel` at boot) logged each out-of-bounds site once while replaying tests/replays/hub1 (identical,
  9142 frames). With the fix above in, 10 places remain, all in the original's own code:
  - The same in every layout (inside one struct or one array), so not the port's: lev.cpp `xUpgradeEnd`
    (`ToaWeaponLevel[-1]`, which is `ToaAbilityLevel[5]`, zeroed on the next line anyway), frontend.cpp
    (`BonusStage[-1]`, `&ZoneDirections[-1]` behind a guard), radar.cpp (`CharacterDeathTime[-1]`), numtl.c
    (`rlist_head[0][257]`, a two-dimensional array walked flat), GuiMaker.cpp `RegisterPakFile`
    (`m_PakFile[bank * 73 + n]`, a stride over `m_DataBank`).
  - Reads that land elsewhere in each layout: d3dCalls.cpp `PCSetQualityLevel` (the quality tables, `int[12]`,
    at index 21: config entry 9 is `NU_PCMOUSESENSE`, 5, taken as the quality level; nothing reads the two
    values it sets); apimenu.c (`MenuInfo[-1]`'s `memory_x`/`memory_y`, the 28 bytes before the array);
    nusound.cpp `NuSoundSetStereoStreamVolume` (`NuSound3VolumeTable[-7022]`: a negative volume reads 28 KB
    before the table, so the stream gets another volume in each layout); shader_lexical.cpp's
    `SHADER_IS_SPECIAL` (`shader_lexical_table[-128]`, the closed-group marker `\x80`: the original reads the
    byte `ShaderLexicalClassesInit` set to 4, which 1.12's fix writes into `crc16_table[226]`, but the read
    still goes 128 bytes before the port's own table, into nutex.c's `reserve_stack`, which held 0 when the
    handler printed it, so a closed group counts as an operator in the original and not on Linux. The read the
    replay met (an operator after a closed group) comes out the same: the group's precedence, 10, is above
    every operator's; only an operand right after `)`, which no well-formed condition has, would take another
    branch). Not changed here; candidates for seams. **Since oob1 (1.22)** the port builds read what the original
    reads at all four (the volume within the range 1.22 gives), and the bounds build reports only the first group.

### 1.22 The original's values for its out-of-bounds reads (oob1)

The four reads of 1.21's second group, each now given the original's value behind `#ifdef __clang__` (both
port builds; the MSVC exe is unchanged, `tools/gate.py --same-exe`). For each, the address the original reads
comes from its layout: the `// GLOBAL:` addresses in the source (reccmp's names), the original exe's bytes there
(its .data, or zero for .bss), and the original's code, searched for any reference to the bytes in question. Then
the port reads the same variable, or the same constant, by an explicit lookup: no layout trick, so the reads are in
bounds (the bounds build of 1.21 no longer reports them).

- **`NuSoundSetStereoStreamVolume`** (nusound.cpp) guards only `vol > 0x3fff`, and a negative volume reads
  `NuSound3VolumeTable` (0x34c62d0) 4 bytes a step backwards. Where it comes from (a probe build): not audio.c's
  cross-fade, whose `Music.CurVol` is clamped to 1 before `1 - CurVol` is taken, but
  `SoundManager::ProcessEvenWhenPaused` (soundmgr.cpp), which multiplies the music fader by `1 - ` the screen fade
  (`DAT_0065173c`) each frame. `ProcessCustomFade` keeps the fade at 1 or under, but `LevelManager::Initialise`
  sets it to 1.5 when it starts a front-end level (a held black), and the sound manager sees that before the next
  `ProcessCustomFade`: the fader becomes -0.5 times its seek towards 1, and `SetMusicVolume` (audio.c) passes
  16383 x the music volume x that. At the hub's start (hub1 at 58.2 s, pad1 at 56.0 s, whub2 at 80.8 s; at the title's
  start before it no music is playing) the fader is -0.4286 with the music `MUSIC_ACTIVE` at volume 1: -7022, the only
  negative volume in the recordings. That reads 0x34bf518, `_fparbuffers` + 0x838 (nufpar.c, 0x34bece0: the four
  text parsers' 4 KB file buffers), so the original's value is no constant but the text the first parser last
  read: the bytes `HEME` there, which as a float is 3284.3, so `SetVolume(3284)`, which DirectSound refuses (over
  0): the stream keeps its volume. The Linux build read 0 there (whatever lay 28 KB before its own table) and set
  the stream to full volume instead. The volume read depends on the player's music volume (0.5 reads -3511, still
  the buffers; 0.4 reads -2808, the parsers' structs) and, through the fader's seek, on the frame times (the
  replays' fixed step gives -0.4286; the range is 0 to -0.5). The fix: `NuSound3VolumeLevel` reads a negative
  entry from the original's layout of nufpar.c's .bss (`NuFParOriginalBytes`: `_fparbuffers`, `old_line_pos` and 4
  bytes of padding nothing refers to, `_fpars` (0x564 bytes each in both; its pointers are the port's own),
  `fpars`, `fparbuffers`, `fnInterpreterError`), taken from the port's own variables, which hold the same text
  (the same files, parsed in the same order), and converts it as the original's `__ftol` does (0x80000000 for a
  NaN or out of range). So a volume from -7548 to -2068 gets the original's value: at music volume 1, a fader from
  -0.126 to -0.461. Elsewhere in the 32 KB a fader of -0.5 can reach at music volume 1 (39 other globals of 15
  files: nufile.c's last buffer and flags, the string banks, critical sections, thread and file handles, the pads,
  the random seed, the trig caches; more with a music volume over 1 from an edited config) nothing is mapped: the
  port takes 0 there (`SetVolume(0)`, full volume), which is what most of that memory reads as in the original
  too (zeros, small integers and heap pointers are floats under 1), but not all of it (text, -1s). Mapping it would
  take a seam in each of those files and still leave the pointers and handles the port's own. **A decision for
  Chris** (the report).
- **apimenu.c `NewMenu`**: `MenuEnterStartNewGame` backs out of the menu it is the enter function of
  (`BackupMenu`, which sets that slot's `menu` to -1), and `NewMenu` then reads `MenuInfo[-1].memory_x` and
  `memory_y` (`MENUFNINFO` is 0x1c bytes, the two shorts at 0x14 and 0x16): 0x6093b8 and 0x6093ba in the original,
  which is `apitxt_NOTENOUGHSPACE` (0x6093b8, then 4 bytes of padding before `MenuInfo` at 0x6093c0; the exe's
  bytes `c8 dc 5d 00 00 00 00 00 e8 03`). Not a constant: `LoadTCRStrings` (main.cpp) points it at
  `PC_NOTENOUGHSPACE` in the TCR string table before the first menu, so memory_x is the low half of a heap
  address and memory_y the high half, whatever they are on that machine (as on Linux, where it was other memory:
  `dme_sy` and its neighbours). The port builds now take the same halves of the same pointer (`MenuMemory`,
  through `MENU_MEMORY_X`/`_Y`, which are the plain array reads under MSVC). The result goes nowhere: the slot is
  above the menu level after the back-out, and the next `NewMenu` there sets x and y before anything reads them.
- **shader_lexical.cpp**, the closed-group marker `\x80` (`SHADER_IS_SPECIAL`, line 511 in hub1; also any other
  character over 127, in the lexer and shader_dictionary.cpp's `IsSpecialToken`/`IsNumericToken`): the original
  reads the bytes before its table (0x3533230): from -9 to -128 the high entries of `crc16_table` (0x3532e28,
  [226] to [255]), constant once its static constructor has run, but for the low byte of [226], which
  `ShaderLexicalClassesInit` sets to 4 (1.12) before any read; from -1 to -8 `crc16_table_init`, an empty object,
  and its padding, zero. So `\x80` reads 4 (an operator) in the original. The port builds read and write every
  entry through `ShaderLexicalClassEntry`, which returns the same bytes (crc16_table's own, and an 8-byte zero gap),
  and 1.12's write is the same call now (in the clang-cl exe as well, which until now wrote the 4 into nutex.c's
  `reserve_stack` + 0x3a0, 128 bytes before its own table, and kept the CRC table's value). As 1.21 found, the read the replay meets came out the same either way.
- **d3dCalls.cpp `PCSetQualityLevel`** indexes its two `int[12]` tables (0x618c0c, 0x618c3c) with 26 - level,
  and the level is config entry 9, the mouse sensitivity (0 to 9, so 26 to 17; 21 at 5, as in the replays). In the
  original `pc_quality_table_a[i]` for i of 12 to 23 is `pc_quality_table_b[i - 12]` (30 at 21), and past
  `pc_quality_table_b` (0x618c6c to `pc_vendor_id` at 0x618cc8) lie 0x5c bytes of .data that no code or data in
  the exe refers to, constant: 12 shorts (512 down to 60), 12 floats (1/16 to 1/4), then 12, 0.32, 0.25, 1, 0 (so
  `pc_quality_table_b[21]` is 1/13's bits, 1033734617). Our MSVC build has no such data (no code uses it). The
  port builds read those bytes from the player's exe at build time (`pc_quality_after`, a tools/blobs.py blob, so
  no unreferenced exe data is in the source: the maintainer's choice, 2026-12-24) and read
  index i through `PCQualityTableEntry`, which walks table_a, table_b and the copy in the original's order, for
  levels from -20 to 26; outside that (a level the game never writes) they take 0. Nothing reads
  `pc_quality_float` or `pc_quality_value` (no reference in the exe but `PCSetQualityLevel`'s own writes).

Checked: `tools/gate.py --same-exe --syntax64` passes (exact 6282, .text and .data the same, the 64-bit count at
its baseline); the Linux and clang-cl builds build; hub1, pad1 and whub2 replay `IDENTICAL` on the Linux build
(the stream's volume is not in the state line); a build of 1.21's bounds recipe replays hub1 `IDENTICAL` and
reports only the first group's six places (lev.cpp, frontend.cpp, radar.cpp, numtl.c, GuiMaker.cpp).

### 1.23 A portal shot that led nowhere (play7, portal1)

- **Reported** (play7, 2026-12-24, the Linux build of main at 098b5bac): boot, New Game, a save in slot 1 of a
  private save folder (`start --linux --saves`), play3's hub route to Piraka Bluff's portal, the caption and the
  shoot icon on screen, `hold mouse1 1.5`: the portal "flared" but no level came. Two minutes later the hub still
  ran (55-72 fps): the Toa standing, the icon gone, three more shots did nothing, no black fade. After a restart,
  Load Game of that slot reached the level 3 times out of 3.
- **Not reproduced** (portal1, 2026-12-25). 18 runs of the Linux build with `playgame run --linux --route` (its
  new `--saves`, docs/running.md) and a monitor that read the level-change state from /proc/PID/mem every 0.05 to
  0.25 s: the tester's boot, then a New Game saved in slot 1 (14 runs), Load Game of a saved slot (2) or a New
  Game without a save folder (1), play3's walk, a screenshot-guided approach until the shoot icon showed, the
  shot, and 90 s of watch. All 17 shots reached the level (the hub gone 2 to 6 s after the shot); one walk went
  astray. Variations: the build of 098b5bac (the tester's, 6 runs) and of e9617d99 (the PIE layout); 150 s in
  the hub before the walk; 35 s standing at the portal (the idle animation playing); the shot in the frame the
  toy's idle timer ran out, so the vortex jump began with the idle animation's background load (action 7) just
  posted; 640x480. `BGProc` was NULL and the loader idle at every shot. The frame rate could not be matched:
  15-24 fps here against the tester's 55-72, with the machine under load (640x480 changed nothing). Four runs at
  the tester's own timing without the approach: one reached the level, three stopped in the select spline
  without facing the door (caption, no icon, a shot that does nothing, as in the original).
- **What the code allows.** Inside a level's select spline, facing its door (the dot of the Toa's heading with
  the door's direction above 0.85; the icon then shows), `MenuActivate` starts `FPSPlayer::VortexJump`
  (frontend.cpp, `MapRoomStuff::Process`). From then on `FPSPlayer::Terrain` calls `ChangeLevel` at most 4.6 s
  later (0.57 s, then the jump animation's 95 % or a 4 s timer), and `ChangeLevel` starts the black fade the same
  frame; it refuses only while a level change is already under way (or for a slot without a level). While
  `VortexJumping` is set the camera does not move (camera.cpp) and neither does the Toa by input, and only
  `FPSPlayer::Initialise` clears it (a soft reset, or `ResetToMtx` after a death or at a checkpoint, neither of
  which happens at the portal). `Terrain` doesn't run while a cutscene camera is in use (`FPSPlayer::Process`
  returns first), which only delays the jump.
- **What the tester's screenshots say.** In the first five after the shot (28 to 98 s after the screenshot with
  the icon) the caption is gone, so the Toa stood outside every select spline, nearer the portal than before;
  in the last three the caption is back without the icon, and the camera has moved between them, so by then no
  jump was in progress (it holds the camera). A weapon's shot that hits the portal ("flared") is what mouse1 does
  outside an unlocked level's select spline: inside it `BlockFireTimer` is set to 1 s every frame and the weapon
  doesn't fire. Two readings remain and neither is proven. (1) The shot never started a jump, the original's
  behaviour when the Toa is not inside the spline facing the door at that moment; the icon window
  (`NewLevelPressX`, frontend.guic: `Timeout 0.4` and a 0.3 s fade) can show for a moment after the facing
  ends. Against it: the screenshot with the icon was taken after the Toa had stopped (a `hold Down 1`, which
  keeps the heading), and nothing but a jump moves the Toa toward the door without input. (2) A jump started,
  carried the Toa toward the door and out of the spline, and was undone before `ChangeLevel`. Against it:
  nothing found can undo one there. No port-only cause was found and nothing was changed in the game.
- **If it comes back:** read game.log's `bh-port: level:` lines first (1.24, since lvlog1): whether the shot
  started a jump, and if not why, and what became of the jump. Then keep the session running and read the state
  before stopping it: `VortexJumping`
  (`FPSPlayer` 0x17d0, the player at 0x652cbc in the original), `Game.QuitLevelTimer` and `QuitLevelNow` (0x3cc,
  0x3d0), the level manager's `FadeOutLevelNow` (0x21e0), `MapRoom.vortexChosen` and `ChosenLevelIndx` (front end
  0x3d0 + 0x39c and 0x398) and `TheDownloadManager->BGProc` (0x40c0). A process may read the game's memory only
  if it is the game's ancestor (Yama), so start the session or run from the reading tool, as tools/portal.py
  does.

### 1.24 The level-change lines (lvlog1)

After 1.23 (a hang that left nothing to read), both port builds log the level-change chain: `bh-port: level:`
lines, the Linux build's through `bh_port_log` (port/shim/log.c) into game.log. The clang-cl exe writes the same
lines to its stderr, which a playgame Wine session doesn't capture: the game is started by `explorer /desktop`,
which gives it no standard handles, so that game.log stays empty (hub1 replayed so, lvlog1; the replay harness's
own stderr lines are lost the same way). Since winlog1 both builds also append them to the file `BH_LOG_FILE`
names (port/diag/bh_diag.h), which a Wine session sets to run/play/port.log and `playgame log` shows
(docs/running.md, "The port's log file"). The seams are `#if BH_LEVLOG` blocks (port/diag/bh_levlog.h: 1 under
`__clang__`, `-DBH_LEVLOG=0` turns them off) in player.cpp, lev.cpp and frontend.cpp; each include of the header is under `#ifdef __clang__`
(docs/clang.md: the include alone changed cl's code). They only read the game's state: the reference replays stay
`IDENTICAL`. A few lines per level change, none per frame:

| Line | Where | What it says |
|---|---|---|
| `vortex jump started` (or `restarted`, a second shot during one) | `FPSPlayer::VortexJump` | the target, `MapRoom.vortexChosen` (slot and name), and the door's distance |
| `ChangeLevel(...) accepted` / `refused: ...` | `ChangeLevel(int, int)` (and the name `ChangeLevel(char *, int)` was given) | which check refused it: no such level (slot -1), a level change under way (`Game.QuitLevelTimer`, and the slot it will load), the level being quit (`Game.QuitLevelNow`), a slot without a level. A refusal like the last one (the same slot and check: `FPSPlayer::Terrain` and `MapRoomStuff::Process` retry every frame until the level goes) is counted, and the count is given with the next line |
| `vortex jump ended ... with the level: its player freed` | `FPSPlayer::~FPSPlayer` with `VortexJumping` set | the level change (`RemoveTemporaryThings` deletes the hub's player) |
| `vortex jump cleared ... by FPSPlayer::Initialise(N)` | `FPSPlayer::Initialise` with `VortexJumping` set | 1: `FPSPlayer::Reset`; 2: `FPSPlayer::ResetToMtx` (a respawn, a checkpoint, the debug menu). The only other place that clears it; a new player (0) is not read |
| `portal shot ignored: ...` | `MapRoomStuff::Process`, on the frame of the shot (`MenuActivate`) | in a level's select spline but not facing its door (the dot and the 0.85 it needs; whether the shoot icon was still on screen); in the select spline of a level not open (locked, its puzzle not done); in no select spline while the caption (`NewLevelInfo`) or the shoot icon (`NewLevelPressX`) was still on screen. An ordinary shot elsewhere in the hub logs nothing |
| `level slot N ... selected without a vortex jump` | `MapRoomStuff::Process` | no door, or a Piraka: the `Fadeout_Vortex` window, then `ChangeLevel` |
| `LoadLevel(slot N name)` | `LoadLevel` | the level that loads (the hub too) |

A driven entry of Piraka Bluff (`playgame run --linux --route`, portal1's route and approach, the Linux build):

```
bh-port: level: LoadLevel(slot 3 frontend_hub)
bh-port: level: vortex jump started: level slot 9 Water1 (MapRoom.vortexChosen), the door 9.8 away
bh-port: level: ChangeLevel(slot 9 Water1, 0) accepted: Game.LevelSlotToLoad 9, QuitLevelTimer 10, the fade out begins
bh-port: level: ChangeLevel(slot 9 Water1, 0) refused: a level change is under way (Game.QuitLevelTimer 9, slot 9 Water1 to load)
bh-port: level: ChangeLevel(slot 9 Water1, 0) refused: the level is being quit (Game.QuitLevelNow 1) (ChangeLevel's last refusal repeated 8 times)
bh-port: level: vortex jump ended (VortexJumping 2) with the level: its player freed
bh-port: level: LoadLevel(slot 9 Water1)
```

Piraka Bluff is slot 9, `Water1` in LevelsAvail. The same route timed, without the approach (portal1's
`ngc-0.route`), stopped in the select spline a hair short of facing the door, and the shot did nothing:

```
bh-port: level: LoadLevel(slot 3 frontend_hub)
bh-port: level: portal shot ignored: in level slot 9 Water1's select spline, not facing its door (0.84, needs above 0.85)
```

The three reference replays (tests/replays, the Linux build) stay `IDENTICAL` and show the same chain in their
game.log: pad1's as above (the door 6.3 away), hub1's and whub2's each after a first shot in the select spline
not facing the door (0.59 and 0.81), then the jump.

With these lines, play7's hang (1.23) would have told its two
readings apart: no `vortex jump started` after the shot, or a `portal shot ignored` line saying why (reading 1);
or a jump started and no `ChangeLevel` after it, or one refused, and how the jump ended (reading 2).

### 1.25 Met in the 64-bit types (s64g)

Two places where the original relies on 32-bit addresses in a way the port builds can't keep (docs/64bit.md 5,
step 6a). Both are `#ifdef __clang__` seams; cl's code is the same.

- `NuRndrInitPC` (nurndr.c) clears the `first` of each of `nurndr_unk_3606ce0`'s 32 records in a loop that runs
  while the record's address is below `&nurndr_unk_36071e0`, the global the original's linker put after the
  array. A compiler and linker needn't place two globals so (comparing their addresses is undefined): the i686
  Linux build has `nurndr_unk_36071e0` below the array, so the loop cleared one record and stopped; placed
  higher with other data between, it would write over that data. The port builds end the loop at the array's
  end (`NURNDR_RECS_END`). The records are zero before the first call, so the game behaves the same.
- `NuGHGLoad` (nuhgobj.c) passes the buffer's end address as the most `NuFileLoadBuffer` may read, where every
  other caller passes the room (end minus start). As an `int` that is the address's low half on x86_64, and a
  negative number for a buffer above 2 GB, which makes every load fail. The port builds pass the room
  (`GHG_LOAD_SIZE`); a file that fits loads as before. (Only loose `.hgp` files go this way: in bionicle.dat 34,
  the test area's explosion and cutscene assets; the characters' models come from their paks.)

### 1.26 The cutscenes' uncapped step and the first frame on a cold shader cache (sh2fix)

In the all-levels play test (lvplay1) the Linux build drew Stronghold2's world black from the first moment of
play: only the Toa, the HUD and the radar, on black. It was not the renderer. The player and the camera had
fallen out of the level, so the camera was in none of the portal rooms (`NuPortalWhichRoom` -1) and
`NuPortalVisibility` hid every instance; the Toa fell with the camera, so it still drew.

- **The original's step.** `CutSceneManager::ProcessEvenWhenPaused` (cutscn.cpp) steps every cutscene
  through `NuGCutSceneSysUpdate` by `DEBUG_FRAMETIME`, the measured frame time with no cap (FRAMETIME is
  capped by `CalcFrameTimes`: 0.1 s in a level's first second, 0.5 s after). It is the only call that steps
  them, and both it and `instNuGCutSceneUpdate` match the original exactly. One long frame therefore takes a
  short cutscene past its end in one update. Stronghold2 starts the lift's cutscene `01_liftArrives` (66
  frames, about 2.2 s) with `Level_Intro`; a frame of more than about 2.2 s there ends the lift's cutscene at
  once, and the player drops through the floor (camera y 2.75, then -2.8 at the first frame of play, then
  thousands of units down). The original does the same on any frame that long at that moment.
- **Why it showed on Linux.** The level's first frame took 3.7 s: DXVK compiling the level's shaders from
  nothing on lavapipe (DXVK's shader cache is what saves it: with DXVK's cache warm there was no frame over a
  second, with only Mesa's warm the frames stayed long). Every `playgame run --linux` had its caches in its own
  new folder, so every level of the play test started cold. Under Wine the MSVC exe's first frame stays short,
  even with Mesa's cache off, so it drew the level. Turning off the bloom hid it (its pipelines were 1.5 s of
  the 3.7) and the replays never show it (their fixed 1/30 s step).
- **Why the first frame is long.** DXVK (3.2.1, with VK_EXT_graphics_pipeline_library on lavapipe) registers
  each shader when the game creates it and compiles its pipeline library on worker threads: 8 on a 32-bit
  host (its cap), 7 of them for these normal-priority jobs, at the lowest thread priority. Stronghold2 creates
  its shaders at the end of the load, so the first frame of the level waits for the libraries not yet built
  (a busy machine makes it longer). dxvk.conf has no setting that compiles them before use. With DXVK's own
  cache warm (it keeps the shaders it has compiled) no frame reaches a second, even with Mesa's cold.
  (1.27 measured otherwise: the libraries are all built before the load ends, the first frame waits for
  lavapipe's draw-time compiles, and it is Mesa's cache that shortens it.)
- **Proofs** (build/scratch/sh2fix of the unit): a 1/30 s step during cutscenes only, or the step capped at
  0.1 s, or capped for `01_liftArrives` alone, kept the player on the lift with a cold cache; capping every
  other cutscene did not; with warm caches a 3.7 s sleep injected inside `01_liftArrives` dropped him.
- **The port's cap.** The port builds (`#ifdef __clang__`, cutscn.cpp) cap the step at 0.5 s, the cap
  `CalcFrameTimes` puts on FRAMETIME in play; the lift's cutscene tolerates single steps of 2 s, so 0.5 s
  leaves room. What it costs: a frame longer than 0.5 s leaves the cutscenes behind their sound by the rest
  (a cutscene waits for its sound stream only before its first frame), where the original would jump ahead
  with the sound. Frames that long are the cold-cache first frames on lavapipe, a load's hitch or a debugger's
  stop. The replays (1/30 s) are unchanged. `BH_NO_CUTSCENE_STEP_CAP` (a scratch build's -D) keeps the
  original's step, to reproduce it.
- **The test cache.** playgame's Linux sessions and runs now share one DXVK and Mesa shader cache, kept in the
  main tree's `run/shader-cache/` (docs/running.md, "Shader caches"); `--cold-cache` or `BH_COLD_CACHE=1`
  gives a run empty caches of its own, for the cold case. With `BH_FPS_LOG` set (playgame sets 30), game.log
  gets `long frame: MS ms at S s` for each frame (or load) of a second or more.

### 1.27 The wait for DXVK's background compiles, and what the first frame really waits for (dxvkpre)

1.26 read the cold first frame of a level (2.5 to 5 s on lavapipe) as a wait for DXVK's pipeline libraries. The
maintainer's choice (2026-12-27) was a small DXVK patch and a wait for DXVK's compiler threads at the end of each
level's load, while the loading screen is still up. The patch and the wait are in, and work, but they don't
shorten the first frame: on lavapipe the libraries are all built before the load ends, and the first frame waits
for lavapipe itself.

- **The patch.** `port/deps/dxvk-pipeline-wait.patch` (zlib, as DXVK; port/deps/build.sh's dxvk step applies it
  once, for i686 and x86_64; built and tested for i686): one native export, `DXVK_D3D9WaitForPipelineWorkers(device, timeout_ms)`. It waits
  until the device's pipeline workers have no job queued or running (DXVK's own `tasksTotal`/`tasksCompleted`
  counters, with a condition variable the workers signal when the last job is done), at most `timeout_ms`, and
  returns the jobs still pending. Five files, about 60 lines; nothing else in DXVK changes. The package's
  SOURCES.txt marks the library as altered (zlib's clause 2). A build/deps from before it: delete `dxvk/` and
  `dxvk-build/` there and run `port/deps/build.sh dxvk` (only the DXVK library and its two .pc files change;
  SDL3, FFmpeg and vkd3d stay byte-identical). The dxvk step now also takes SDL3's headers from its own deps
  folder (`PKG_CONFIG_SDL3_PREFIX`): a folder copied from another tree has that tree's prefix in sdl3.pc.
- **The wait.** `LoadLevelFn` (main.cpp, the background loader's level load: `LoadingScreenLoop_New` runs it for
  every level, the hub too) ends with a call of port/shim/dxvk.c's `bh_dxvk_wait_compiles`, behind
  `#if defined(__clang__) && !defined(_MSC_VER)` (the Linux builds; the MSVC and clang-cl exes are unchanged).
  So it runs on the loader thread while the main thread goes on drawing the loading screen, and the level only
  starts when it returns; without the loader thread (`multithreaded` 0, the replays) it runs on the main
  thread inside `LoadingScreenLoop_NoBgLoad`, with the loading screen's last frame shown, and the fixed step
  leaves the replays' state lines alone. It finds the export with `dlsym` (a DXVK without the patch: one line,
  `shader compiles: DXVK has no DXVK_D3D9WaitForPipelineWorkers ...`, and no wait), waits at most
  `BH_SHADER_WAIT_MS` (default 10000; 0: no wait) and logs `shader compiles: waited MS ms at the end of the
  load` (and the jobs left when the limit ended it).
- **What it measured.** Cold caches (`playgame run --linux --cold-cache --level NAME`), the long frames from the
  level's start (a scratch build logged each of 0.1 s and more; below those of 0.5 s and more), on the 12-core
  test machine with other units building:

  | Level | Unpatched DXVK (no wait): first frame, then | With the wait: first frame, then | The wait |
  |---|---|---|---|
  | Stronghold2 | 2653 ms, then 556, 1862, 993; 2677, then 517, 1845, 961 | 2556 ms, then 537, 1778, 930 (3478 to 3621 ms in three runs an hour busier) | 0 ms (each run) |
  | Water1 | 3715 ms, then 721, 1838; 3717, then 735, 1900 | 4884 ms, then 883, 2170; 4026, then 747, 1848 | 0 ms |
  | Desert1 | 3273 ms, then 785, 1402; 3214, then 769, 1359 | 3277 ms, then 781, 1389; 3254, then 775, 1422 | 0 ms |

  The level's first frame comes 7.6 to 12 s after the start, after the loading screen; the frames after it
  are the opening cutscene's first ones. The two columns differ only by the machine's other work (the same
  exe; the unpatched library through `LD_LIBRARY_PATH`, which also showed the fallback's line). With DXVK
  held to one compiler thread (`dxvk.numCompilerThreads = 1`) the wait was 0 ms too. The loading screen is
  up around it: shots 0.3 s before and 0.3 s after the moment the wait ended showed the `--level` start's
  loading screen (the title over the loading strip, then the strip as the title faded); the level's first
  frame began about a second later.

- **Why the wait finds nothing.** A scratch build logged DXVK's pending jobs at every frame: at most 3 during
  the whole load, 0 when `LoadLevelFn` ends: lavapipe builds a pipeline library quickly (llvmpipe compiles the
  machine code later, at draw time: below), so the 8 workers keep up with the load's 88 shaders.
- **What the first frame waits for.** Stacks sampled with gdb during the first frames (a scratch build allowed
  the attach with `PR_SET_PTRACER`): the main thread was in `dxvk::Presenter::acquireNextImage` in every sample,
  waiting for a swap chain image. Lavapipe's queue thread (`vk_queue_submit_thread_func` > `lvp_execute_cmds`)
  was compiling llvmpipe's shader variants with LLVM, which llvmpipe does at draw time, for each shader and state
  the frame draws, or waiting for its rasterizer threads. While it executes, it holds lavapipe's queue lock, so
  DXVK's CS thread, creating a built-in blit pipeline for the bloom's `StretchRect`, and a worker creating an
  optimized pipeline both waited in `lvp_shader_compile` for that lock. None of this is DXVK's background work,
  so no wait for DXVK can move it into the load. A real GPU's driver compiles at pipeline creation, which DXVK's
  workers do during the load; there the wait could matter, if the workers fell behind (not measured here).
- **Which cache shortens it.** With Mesa's cache warm (playgame's shared one) and DXVK's cold (the run created
  its file), no frame of Stronghold2's start reached 0.4 s; with Mesa's cache off (`MESA_SHADER_CACHE_DISABLE`)
  and DXVK's cold, the first frame took 3.4 and 3.7 s. So Mesa's cache (llvmpipe's compiled variants) is the
  one that removes the stall, not DXVK's as 1.26 read it. A run with only DXVK's cache warm couldn't be set up
  here: while another game holds the shared DXVK cache, playgame gives each run a fresh copy of it.
- **A DXVK setting that hardly helps.** On a 32-bit host DXVK destroys each library pipeline its workers
  build (`dxvk.trackPipelineLifetime`, Auto: on for 32-bit drivers but RADV, to save address space) and builds
  it again at the first draw that needs it, on the CS thread. With `dxvk.trackPipelineLifetime = False`
  (`DXVK_CONFIG`) Stronghold2's first frame was 2550 and 2558 ms, against 2556 to 2677 ms without: within the
  runs' spread. Not set anywhere.

### 1.28 The shader precompile: each level's pipeline states drawn behind its loading screen (precomp1)

1.27 found that a level's first frames on cold caches wait for lavapipe, which compiles llvmpipe's shader
variants with LLVM when a draw first needs them, not when DXVK creates the pipeline. The maintainer's choice
(2026-12-27): record every pipeline state the game draws with, per level, and at each load of the level draw each
one once off-screen behind the loading screen, as PC games precompile their shaders; then DXVK's wait (1.27).
In the Linux builds only (port/precomp/; the MSVC and clang-cl exes are unchanged).

- **The recording.** d3dCalls.cpp's `d3dCreateDevice` hands the game a proxy `IDirect3DDevice9`
  (port/precomp/device.h, generated from DXVK's d3d9.h: all 119 methods, 32 of them hooked) in front of DXVK's,
  behind `#if defined(__clang__) && !defined(_MSC_VER)`. Every device call of the game goes through `d3d_device`,
  so the proxy sees them all; the hooks keep a shadow of the state a draw's pipeline depends on and pass the call
  on unchanged. What selects a pipeline was read from DXVK 3.2.1's d3d9 (`D3D9DeviceEx`'s pipeline state: the
  shaders, the vertex declaration's elements and the streams' strides and frequencies, the primitive type, the
  render states it turns into blend, depth/stencil, rasterizer and multisample state, and `D3D9SpecData`: the
  alpha test, fog, point sprites, clip planes, the bool constants a shader reads, the samplers' texture types and
  depth/fetch4 use, the fixed-function stages' ops and arguments) and from Mesa 26.2.3's llvmpipe and lavapipe
  (`make_variant_key` in lp_state_fs.c: the blend, depth and stencil state with its masks and the formats of the
  colour and depth buffers; lp_texture_handle.c: the sampling functions). A draw's record holds the shaders'
  bytecode hashes, the elements and strides, the primitive type, the formats of the render targets and the depth
  buffer, 44 render states, the fixed-function stages when there is no pixel shader, and the type, format and
  usage of each texture the draw samples. States whose enable is off are reset to D3D9's defaults first (no
  blend: the blend factors don't count; no depth buffer: no depth states; no alpha test, fog, stencil ...), and a
  shader's bool constants count only if it reads them, so a draw adds a record only when something that selects a
  pipeline is new. Each texture layout (type, format, width, height, depth, levels) with a sampler state
  (filters, address modes, LOD bias, max mip level) that a draw samples is a record of its own: lavapipe compiles
  a sampling function per pair when a pixel first samples it (lavapipe is bindless: llvmpipe's shader variants
  hold no sampler state), shared by all shaders, and neither DXVK's pipelines nor llvmpipe's variants depend on
  it. `StretchRect`'s formats, filter and scaling are records too (DXVK's blit pipelines). The bytecode of every
  shader a record names is kept, as the game created it.
- **The record file.** One per level, in the user folder (next to nuconfig.txt): `shaders/LEVEL.txt`;
  `BH_SHADER_RECORD_DIR` gives another folder. A version line (`BIONICLE Heroes shader states 1`; a file of
  another version is ignored and rewritten), the shaders' bytecode (`s` lines) and the records (`k` lines), hex
  words, each line ending with its CRC-32: a damaged or torn line is skipped and the rest kept. It is written to a
  temporary file, synced and renamed over the old one, merged with what the file holds (two games or a crash lose
  nothing but the last seconds): every 5 s while new states come, when the level changes and when the game ends.
  At most 8192 records a level. 125 to 195 KB a level in the five measured, 90% of it bytecode. It is made from
  the game data the player has (the shaders the game loaded), so nothing ships with the game: the first visit of
  a level records, each later load precompiles.
- **The precompile.** `LoadLevelFn` (main.cpp) calls `bh_precomp_level_loaded(CURLEV->Name)` just before
  `bh_dxvk_wait_compiles`, behind the same `#if`. It saves the record of the level that ends and hands the new
  level to the main thread, which works through it in slices of about 100 ms before its next `Present`s, so the
  loading screen stays up (slowed to a few frames a second; a single heavy state can take a second); without
  the loader thread (`multithreaded` 0, the replays) it runs there and then. The loader thread waits for it
  (at most 60 s for the main thread to start it). For each record whose shaders are in the file: the shaders
  made again from the bytecode (DXVK keeps one shader module per bytecode hash, so the game's own shaders find
  the same pipelines), 8x8 render targets and depth buffers of the recorded formats, small textures of the
  recorded types and formats, a declaration from the elements and a zeroed vertex buffer; the states set, one
  triangle drawn (of zeroed vertices, so it covers no pixel: llvmpipe builds a draw's variants when it sets the
  draw up, whatever it covers). Then each sampler record once: our own
  `vs_2_0`/`ps_2_0` pair samples a texture of the recorded layout with the recorded sampler state over the whole
  target, so a pixel samples it. Then the blits. An event query after each item waits until lavapipe has run it
  (it compiles at execution, on its queue thread), then DXVK's workers are waited for (they build the optimized
  pipelines the first draws queued; DXVK's graphics pipeline library gives a fast-linked one first) and the draws
  go once more for those. Each slice keeps the device's state in a `D3DSBT_ALL` state block with the render
  targets and the depth buffer and puts it all back, so d3dCalls' caches of the state stay true; nothing of the
  game's state (timers, random numbers, objects) is touched. game.log: `shader precompile: LEVEL: N states (S
  shaders, T samplers, B blits) in MS ms (first pass, DXVK's workers, second pass); not reproduced: ...` with
  the reasons (no bytecode, a format the device refuses, a vertex input that can't be made, a draw that
  fails, malformed or damaged lines); on a first visit `shader precompile: no record of LEVEL yet: its states
  are recorded from here on`. `BH_SHADER_PRECOMPILE=0`: no proxy, no record, no precompile (game.log says
  so). `BH_SHADER_PRECOMPILE_DEBUG=1`: counts every 5 s and each failed item.
- **The call log** (port/precomp/calllog.cpp, s64l; a debug switch of the same proxy): `BH_D3D_LOG=DIR` writes
  the device calls of every `BH_D3D_LOG_EVERY`-th frame (default 100) from `BH_D3D_LOG_FROM` seconds on (default
  0) to DIR/frame-NNNNNN.txt, one call a line, without pointers (a resource as its description, a shader as its
  bytecode's hash, the shader constants, transforms and states as values), so two builds' frames of one scene
  diff line by line; `BH_D3D_LOG_DATA=1` adds a hash of the vertices and indices each draw reads (a read-only
  Lock of the buffers). Off unless `BH_D3D_LOG` is set (and with `BH_SHADER_PRECOMPILE=0`, which removes the
  proxy). docs/64bit.md step 10 used it.
- **What it measured.** Each level twice with cold caches (`playgame run --linux --cold-cache --level NAME`, a
  route that waits 141 s: about two minutes of play after the load), `BH_SHADER_RECORD_DIR` keeping the record
  between the two runs: the first run has no record and records, the second precompiles from it with Mesa's and
  DXVK's caches empty again. Long frames from `BH_FPS_LOG` with `BH_FPS_LOG_LONG_MS=100`, counted from the load's
  end to the run's end; the 12-core test machine was busy with other units (load average about 19):

  | Level | First visit (no record): frames of 0.25 s and more after the load | Second visit: the precompile | Frames of 0.25 s and more after it | The record |
  |---|---|---|---|---|
  | Stronghold2 | 9: 3838, 771, 2531, 1399 ms in the first 5 s; 252 to 427 ms (five) at 72-74 s | 40 states, 55 samplers, 2 blits in 12.5 s | none (one of 100-250 ms) | 150 KB, 97 records |
  | Water1 | 6: 5391, 845, 2158, 289 ms; 334, 355 ms at 29-30 s | 54 states, 44 samplers, 2 blits in 11.8 s | none (one of 100-250 ms) | 170 KB, 100 |
  | Desert1 | 7: 4422, 1138, 1854, 330 ms; 312 ms at 33 s, 259, 343 ms at 48 s | 36 states, 45 samplers, 1 blit in 10.6 s | none (one of 100-250 ms) | 136 KB, 82 |
  | Jungle1 | 6: 4984, 550, 3873, 826 ms; 272, 352 ms at 66-67 s | 51 states, 50 samplers, 1 blit in 13.5 s | none | 193 KB, 102 |
  | Water3 | 6: 4001, 1267, 2256, 272 ms; 333, 430 ms at 33-34 s | 41 states, 49 samplers, 2 blits in 10.5 s | none (none of 100 ms either) | 125 KB, 93 |

  So the stalls of a first visit (the first frames, 4 to 5.4 s and then 0.5 to 3.9 s, and the hitches of 0.25
  to 0.45 s when play reaches a new part of the level) are gone on the second, cold caches and all. Jungle1
  has many frames of 100 to 250 ms in both runs (57 and 48): its frame rate, not compiles. Of the precompile's
  time the first pass took 9.5 to 12 s, DXVK's workers 0 ms, the second pass 0.9 to 1.5 s; on a quieter
  machine Stronghold2's took 8.4 s (41 states, 57 samplers). Every record was reproduced (`not reproduced:
  0`). The loading screen: shots every half second through Stronghold2's precompile showed the `--level`
  start's loading screen (the title over the loading strip) for its first second or so, then black (below,
  "A cost").
- **Checks.** The three reference replays IDENTICAL with a fresh record folder (hub1 recorded the hub; pad1 and
  whub2 then precompiled it, and whub2 Water1, from the records the round had written) and again with all the
  records present (each precompiled the hub, 75 states in 1.6 to 1.9 s, and Water1, 81 in 0.7 to 0.8 s);
  `tools/smoke_linux.py` passed without a record and with the hub's (its precompile behind the hub's loading
  screen, on the main thread between frames: 58 states in 0.9 s); the clang-cl exe's `tools/smoke.py` passed
  under Wine (the seams are off there); the MSVC gate unchanged (`--same-exe`).
- **How the first frames were cleared.** A first version keyed the draws on the sampler state too, and drew
  each sampler with 8x8 textures: the second run's load precompiled, but about 60 llvmpipe compiles still came in
  the first 2.5 s of play (Mesa's cache files' times), with frames of 0.9 s. Stacks sampled with gdb then showed
  the rasterizer threads compiling sampling functions (`get_sample_function`): lavapipe keys them on the whole
  texture handle state, the texture's size and levels included, so an 8x8 texture compiled other functions than
  the game's. With the sampler records holding the textures' real layout the first frames had none left.
- **What can't be drawn off-screen.** In the five levels and the hub: nothing (a blit from a surface onto
  another of the same kind first failed, as DXVK refuses a blit onto its own source: the precompile now gives
  the destination a surface of its own). A record whose shader's bytecode line is damaged is skipped and
  counted. Not covered: a sampling function that only a vertex texture fetch or `texldl`/`texldb`/`texldp`
  needs (the samplers' pass uses `texld`; the shaders of the five levels and the hub use only that), and the
  states of the parts of a level the recording run never reached (a later visit records them: the file grows
  with play).
- **A cost.** With warm caches (playgame's shared ones) it is short: in the replays (no loader thread: on the
  main thread at the load) the hub's 75 states and 53 samplers took 1.6 s, Water1's 81 and 52 took 0.8 s. On a
  cold cache it adds its compile time to the load (8 to 13.5 s on lavapipe on the test machine), more than the
  first frames used to spend (they compiled only what they drew and spread the rest over the level). The intro
  loading screen of a `--level` start turns black after its strip (the same with a precompile that only
  sleeps: the screen's own sequence), so most of it shows as a black screen there.

### 1.29 The out-of-bounds reads AddressSanitizer found (s64k)

The reads of docs/64bit.md 5, step 9b's ASan run (an x86_64 build), in code the i686 build shares: undefined
behaviour, whose result depends on what the port's layout puts past the array. The maintainer's decision
(2026-12-27, docs/decisions.md): each fixed at its cause in the port builds, the MSVC build unchanged
(`tools/gate.py --same-exe`), by a bound to what the original uses or by the value it reads there.

- **`PCBuildResolutionList`** (d3dCalls.cpp) starts its list with the first mode of at least 640x480 (800x600 from
  Vista on), `PCFindDisplayMode`'s index or -1, and then asks for the next size up from `modes[mode[n - 1]]`'s
  width and height. With no such mode, -1, it reads `modes[-1]`, the 16 bytes before the array (`new
  D3DDISPLAYMODE[count]`: the heap's header). Where the display lists no mode at all (the Linux builds on the tests'
  Xvfb, i686 and x86_64: ASan's report shows `new D3DDISPLAYMODE[0]`, DXVK lists no X8R8G8B8 mode there) `PCFindDisplayMode` returns -1 for any size, so the read changes nothing and the loop ends
  with one entry; with modes, all of them smaller than 640x480, the original's next index would depend on the heap
  header's bytes. Under `__clang__` the loop ends at once when the last index is -1: the same list where no mode is
  listed, the one-entry list otherwise. The list's entry is still `&modes[-1]`, as in the original; only the video
  options' `PCGetResolution` reads it, and the menu path to it isn't in the tests.
- **`AddASTDefinition`** (shader_dictionary.cpp) sorts a shader's declarations by `shader_type_order[type]`, the
  registers a type takes, an `int[11]` (0x5f05c4), and the parser (shader_parser.cpp) gives five types codes past
  it: `sampler` and `sampler2D` 11, `sampler3D` 12, `samplerCUBE` 13, `hook` 14 (`shader_type_names` has all 15).
  The vertex outputs' register packing reads the table too (ASan saw no type past it there). The original reads its
  .rdata after the table, the strings `defined` and `INDEX` (constant, read-only): 1768318308, 6579566, 1162104393
  and 88 for 11 to 14, so samplers and hooks sort before every other type, in that order. The i686 Linux build read
  its own .data there (`DAT_005f90d0`'s 1, `ToyWeapAnimList`'s 0, a string's address and 2) and sorted them among
  the floats; the x86_64 and clang-cl builds read something else again. The port builds give the table the
  original's four values (`SHADER_TYPE_ORDER_PAST`, src/stubs/0x5f05c4.cpp; the MSVC build keeps 11 entries). The
  order is a stable sort by those numbers, so the declarations of the other types keep their order among
  themselves whatever the four are: only where the samplers and hooks stand in the shader's text moves, and with it
  the samplers' register numbers, which the effect binds by name.
- **`CreatureSounds::AttachSounds`** (creaturemgr.cpp; the original's code) keeps `NumSounds` sound ids, shorts, and
  reserves and copies `NumSounds * 4` bytes, from `CreatureSFX` (`short[32]`, creaturedata.cpp): for more than 16
  sounds it copies past the array (into `CreatureData::m_ParThis` and on in the original). `LoadSounds`, the only
  reader, reads the first `NumSounds` shorts; the second half of the block is never read. Under `__clang__` the copy
  is `NumSounds * sizeof(short)` bytes; the block keeps its size.
- **Wine's d3dx box filter** (port/bhdx9/wine/d3dx_helpers.c, `box_filter_argb_pixels`; Wine 11.0's code, not the
  game's), which `D3DXFilterTexture` uses for a texture's mip levels, averages each 2x2 square of the level above,
  and for a level 1 pixel wide or high (2x1 to 1x1, or 1x2) or of odd size it reads a column or row that isn't
  there, past the end of the decompressed image (the ASan report: a 2-pixel block of 8 bytes, read at 11). The
  filter now takes the last column or row twice there (so a 2x1 level's pixel is the two pixels' mean); what it read
  before was heap memory, in the 1x1 corner of a texture's last mip levels. Recorded in 2.2's table of bhdx9's
  changes.

Checked: `tools/gate.py --same-exe --syntax64` passes (exact 6293, .text and .data the same, the 64-bit count at
its baseline, 39); hub1, pad1 and whub2 replay `IDENTICAL` on the Linux build with `BH_DAT_CHECK` on (0 `FAIL`),
`BH_DAT_CHECK_LOAD=bsa,rtl,cu2,hgp,nup` 0 `FAIL`, tools/smoke_linux.py passes; the x86_64 and clang-cl builds build,
tools/smoke.py passes on the clang-cl exe.

**An ASan build of the i686 Linux build** (docs/64bit.md 7, step 9e's recipe: the dev shell's clang has no i386
compiler-rt, so the pinned nixpkgs' is fetched, and its shared runtime linked). Before the fixes its boot reports
the first two places (`modes[-1]` after a `new D3DDISPLAYMODE[0]`: on i686 too the display lists no mode;
`shader_type_order[14]`). With them, over the three replays played to their ends (`replay.py --after -1`) and the
smoke route, ASan reports one place more, and nothing else:

- **`NuRndrFlushPrims`** (debris_d3d.cpp, the original's code) copies the queued debris vertices into the vertex
  buffer through `data`, the pointer `debris_vb->Lock` gives, without looking at the lock's result; `data` is an
  uninitialised local, so a lock that fails leaves the copy to write through whatever the stack held. In hub1 under
  ASan, at frame 6783, `data` was near 0xffffffff (ASan: `negative-size-param` on the `memcpy`, and its own check then
  ended the process), in the picture-in-picture render (`DebrisRenderToTarget` from `RenderPipWindow`). Seen once,
  in the ASan build only (whose 32-bit address space is the tightest: the shadow alone takes 512 MB), after the
  replay had left its recording (next item); listed here, checked in the port builds since drift1 (1.30).
- Not ASan's, but seen with it: the ASan build doesn't replay identically. hub1 leaves its recording at frame 3455,
  pad1 at 4764, whub2 at 15771, each first in the player's position (`p`, the last bits of x). Taken here for an
  uninitialised read its layout decides; it is a square root that build compiles otherwise (1.30). The Linux build
  replays all three identically.

### 1.30 The ASan build's replay drift, and the debris lock (drift1)

The two places 1.29's ASan run left. The maintainer's decisions (2026-12-27, docs/decisions.md): find the drift's
cause and fix it in the port builds; check the lock's result in the port builds. Both in the original's code, so
behind `__clang__` seams (the MSVC build unchanged: `tools/gate.py --same-exe`).

- **The drift is a square root, not an uninitialised read.** `RayCastCapsule` (DynoSDK/Toolkit/GeometryFuncs.cpp),
  the sphere cast against a triangle's edge that `DynoTri::SphereCast` calls, computes its discriminant as a double,
  and `sqrt(Disc)` is the only square root of a double the game computes with (the others take floats, `sqrtf` or
  `sqrtss`; `VortexJump`'s level-change log line only prints one). With errno semantics, clang's default on Linux,
  clang -O2 compiles it to `sqrtsd` and calls glibc's `sqrt` only for a negative argument (to set errno); with
  `-fsanitize=address` it doesn't (a two-line `sqrt(x) * 3.0` shows it, and `-O0` doesn't either), and every root
  is glibc's i386 `sqrt`: the x87's `fsqrt`, which rounds to the precision
  the x87 control word sets, and DXVK's D3D9 device sets that to 24 bits on the game's thread (0x007f during play,
  as Windows D3D9 does without `D3DCREATE_FPU_PRESERVE`; 1.9). A root with 24 bits where the normal build has 53,
  so the capsule's time of impact differs in its last bits: in hub1's frame 3455 the nearest triangle's time is
  0x3df966a6 in the Linux build and 0x3df966a9 in the ASan build, so the slide's remainder, and x. The port builds
  now take the root with the instruction (`__builtin_elementwise_sqrt`, as `VuVec::Magnitude`'s C does, 64bit.md
  3.1). The Linux build's values are the same as before (`sqrtsd` for a non-negative argument; a negative one, which
  gets past the check before it only when it rounds to a float zero, gives the same default NaN from either), so its
  replays don't change; an ASan or `-O0` build gets the same roots. The clang-cl build compiled it as the Linux build
  does (`sqrtsd`, the CRT's `_sqrt` for a negative argument). Not undefined behaviour: a result that depends on how a
  build compiles a library call, of the kind docs/clang.md lists for clang-cl (7.1's `sqrtf`, a CRT call that rounds
  by the x87 control word). The original takes this root with an inline `fsqrt` under the same 24-bit control word,
  as it does all its maths; the port builds do theirs in SSE (clang.md), and now this root in every one of them.
- **How it was found, and what it isn't** (hub1, frame 3455): every local initialised (all files at
  `-ftrivial-auto-var-init=pattern`, then `=zero`) replays identically, so no stack local the result depends on; an
  exe linked with the ASan runtime (its allocator, interceptors and shadow) but with no file instrumented replays past
  3455 identically, and the full ASan build without its fake stack (`detect_stack_use_after_return=0`) still
  differs, so the instrumented code; instrumenting src/game and src/gameapi, then src/gameapi, then DynoSDK alone
  still differs (a compiler launcher that adds the ASan flags to the files on a list); `BH_REPLAY_DEBUG` with the
  player's terrain character added shows everything equal at frame 3454 and only the position apart at 3455; a trace
  of the player's casts (`TerrainCharacter::Move`, `SimpleTerrCast`, `DynoScene::BionicleCast`,
  `KdTerrain::EllipseCast`) in both builds has the same rays and triangles, and times of impact an ulp or three apart
  from frame 3453 on, in the edge (capsule) cases; the two builds' code for `RayCastCapsule` differs in the call.
  `-fno-math-errno` on the ASan build also replays hub1 identically, but it changes more than the root (`sin` and
  `cos` of one angle become one `sincos`), so the seam rather than the flag.
- **An uninitialised read seen on the way** (listed here; the port builds start it as up since drift2, 1.31).
  `SimpleTerrCast` (terrchar.cpp) casts into a local
  `RayResult`, whose `HitNormal` nothing writes when nothing is hit; `DynoScene::BionicleCast` normalises it anyway,
  and `SimpleTerrCast` stores it in the terrain character's `HitNormal` after each cast (the trace shows the garbage,
  different in each build). The player doesn't read it. Two AI actions (gameaiscript.cpp, the pincer attack's landing
  at 5017 and the bounce at 5073) read it when `HitFlags` is set, which a `Move` sets from any of its casts while
  `HitNormal` is the last one's: a creature on the ground whose move hits something and whose step down then finds no
  floor would read stack garbage there. `EPoint` is the same, but it is read only after `MinDist` has been set with
  it. With every local initialised (`-ftrivial-auto-var-init=pattern`) the Linux build replays all three
  recordings identically, so they don't depend on it.
- **`NuRndrFlushPrims`** (debris_d3d.cpp, 1.29): under `__clang__` the vertices are copied, and the buffer unlocked,
  only after a lock that succeeded; the draw after it is unchanged. A failed lock leaves the buffer as it was. But the
  ASan build's failure is not a failed lock: with the drift fixed, hub1 under ASan replays identically to frame 7841
  and then stops in the same `memcpy`, inside the check, with `data` 0xffffffff; a run that logged these locks saw
  none fail (all `D3D_OK`), and stopped at frame 8185 on a fault at 0xa7 in `NuRndrQueueDrawList`'s copy (nurndrq.c,
  the same unchecked lock and copy; checked since drift2, 1.31). 0xffffffff is `(void *)-1`, `MAP_FAILED`, and 0xa7
  that pointer wrapped past the top of the address space: most likely a mapping that failed below D3D9's `Lock` (DXVK
  3.2.1 or lavapipe) and was handed on as a pointer, once the ASan process's 32-bit address space runs out (its shadow
  alone takes 512 MB; 2.1's note on 32-bit D3D9 games). The Linux build has that much more room and never got there in
  the tests; no HRESULT check can see it. With ASan's quarantine and fake stack off
  (`quarantine_size_mb=0:detect_stack_use_after_return=0`) the ASan build has the room: it replays all three
  recordings identically to their ends, and reports nothing (64bit.md section 7 has the options since drift2, 1.31).

Checked: `tools/gate.py --same-exe --syntax64` GATE PASS (exact 6293 to 6293, .text and .data the same, 39 of 39);
the Linux build replays hub1, pad1 and whub2 identically (9142, 5859 and 21870 frames); `tools/smoke_linux.py` and
the clang-cl exe's smoke pass; the x86_64 build compiles and links.

### 1.31 The hit normal of a cast that hits nothing, and the render queue's and the loaders' locks (drift2, s64m)

The two places 1.30 listed. The maintainer's decisions (2026-12-27, docs/decisions.md): where `SimpleTerrCast`
finds nothing the port builds set the unset hit normal to up, (0,1,0); `NuRndrQueueDrawList` checks its lock as
`NuRndrFlushPrims` does. Both behind `__clang__` seams (the MSVC build unchanged: `tools/gate.py --same-exe`).

- **`SimpleTerrCast`'s hit normal** (terrchar.cpp). Its local `RayResult` gets a `HitNormal` only from a hit: on a
  miss `DynoScene::BionicleCast` normalises whatever is there (and sets w to 1), and the loop stores it in the
  terrain character's `HitNormal` after every cast. Where a call's first cast misses, that is the uninitialised
  local's garbage (a later cast's miss keeps the hit before it). Under `__clang__` the local starts as `v010`,
  (0,1,0,1), so a first miss stores up; everything else is as before. Up is the game's own normal for a miss
  elsewhere: `WeaponManager::Update`'s bullet reflection takes `V010` where nothing was hit. The readers are the
  AI's pincer landing (gameaiscript.cpp, `pincer_attack_land`: the normal against the velocity) and its bounce
  (`bounce=`, the velocity reflected on the normal), both only when `HitFlags` is set. `TerrainCharacter::Move`'s
  ground path sets it from its step up, its move and its step down, and `HitNormal` is then the step down's: a
  creature whose step up or move hits something and whose step down then finds no floor read the garbage, and now
  reads up. The player reads neither. An uninitialised read, whose result depends on what the build leaves on the
  stack (undefined behaviour); the recordings don't depend on it (the Linux build replays them identically with the
  seam, as with every local initialised in 1.30).
- **Where else a cast leaves the hit normal unset** (checked, none needs a change). Every `DynoScene` cast
  (`RayCast`, `SphereCast`, `BionicleCast` and their `Old` forms) normalises `Result.HitNormal` on a miss without
  writing it, and the geoms' and the terrain's casts write it only on a hit (or a touch at the ray's end, which the
  scene then doesn't count), so every caller's fresh `RayResult` has its garbage normalised on a miss; that matters
  only where the normal is then stored or read, and only `SimpleTerrCast` stores it. The others: the
  `SceneManager` wrappers' own locals (`RayCast`'s and both `SphereCast`s'), terrchar.cpp's floor sense (through
  its two inline casts), creaturemgr.cpp's two, target.cpp's, creature.cpp's, levelmgr.cpp's ability trigger,
  `WeaponManager::FireBullet`'s and edterr.cpp's don't read the normal; pickup.cpp's bounce,
  `WeaponManager::BulletComplexMove` (its bounces, and the ground test after one of them), `Update`'s reflection
  (`C` set) and its ground hugging (a hit), `DebugSimpleTerrCast` (which doesn't store the normal) and partterr.cpp's
  `PartRayCast` (into NewTerrain.cpp's static result, zero at the start) read the normal only after a hit; inside
  DynoSDK the scene's and the geoms' `TempResult`s are copied out only on a hit.
- **`NuRndrQueueDrawList`** (nurndrq.c, the 2D and 3D queues' draw): under `__clang__` the queue's vertices are
  copied into the frame's vertex buffer, and the buffer unlocked, only after a lock that succeeded, as
  `NuRndrFlushPrims` (1.30); the draws after it are unchanged, so a failed lock draws the buffer as it was. Like
  that check it can't see the ASan build's failure in hub1, a lock that reports success with `MAP_FAILED` as its
  pointer: that is the ASan process's address space, which the ASan recipe now leaves room in (64bit.md step 9h and
  section 7, the maintainer's third decision of 2026-12-27). The other unchecked locks in the game's code were the
  scenes' and the objects' load-time copies (nugscn.c, nuhgobj.c), left as the original until s64m (below).
- **The scenes' and the objects' load-time copies** (s64m, 2026-12-28; the maintainer's third decision of that day).
  `ReadVertexBuffers` (nugscn.c, a scene's vertex and index buffers) and `NuGHGCreateBuffers` (nuhgobj.c, an
  object's) create each buffer, lock it, copy the file's bytes in and unlock it, without looking at the lock's
  result: where a lock fails, the copy goes through what the local holds, the uninitialised local's garbage for
  the first buffer or the previous buffer's pointer, no longer locked, after it (a write through a stale or wild
  pointer, undefined behaviour), and the unlock is of a buffer that isn't locked. Under `__clang__` each of the four
  loops copies, and unlocks, only after a lock that succeeded (`>= 0`), as `NuRndrFlushPrims` and
  `NuRndrQueueDrawList`; a buffer whose lock fails is left as created (its contents undefined, as D3D9 leaves a new
  buffer), so it draws wrong where the original would have written over memory. Every lock that succeeds runs as
  before: the i686 objects of the two files change (the check), every other object is identical, and the
  recordings replay identically. A buffer whose creation fails (D3D9's create leaves it `NULL`) is still
  locked through its null pointer in both, as in the original; that is a separate question (not met: the D3D9
  layer's creates haven't failed in any run).

Checked: `tools/gate.py --same-exe --syntax64` GATE PASS (exact 6293 to 6293, .text and .data the same, 39 of 39);
`tools/scan64.py --check` passes; the Linux build replays hub1, pad1 and whub2 identically with both seams (9142,
5859 and 21870 frames); `tools/smoke_linux.py` and the clang-cl exe's smoke pass; the x86_64 build compiles and
links; the ASan build, with 64bit.md section 7's options, replays all three identically to their ends and reports
nothing.

Checked (s64m, the loaders' locks): `tools/gate.py --same-exe --syntax64` GATE PASS (exact 6293 to 6293, .text and
.data the same, 39 of 39); of the i686 objects only nugscn.c.o and nuhgobj.c.o differ from the build before;
the Linux build replays hub1, pad1 and whub2 identically with the checks (9142, 5859 and 21870 frames, with
`BH_DAT_CHECK` on) and passes `tools/smoke_linux.py`; the x86_64 build passes it too, and the clang-cl exe
`tools/smoke.py`.

### 1.32 A reference segment's cutscene table carved whole, and the buffers that failed to create (s64o)

The maintainer's first two decisions of 2026-12-28 (docs/decisions.md), both behind `__clang__` seams (the MSVC
build unchanged: `tools/gate.py --same-exe`).

- **The cutscene table** (levelmgr.cpp, `LevelManager::FindPuzzleCutscenes`). A reference segment's
  `PUZZLEREFCUTSCENES` (lev.h) holds six cutscene instances and six owners: 0x30 bytes under cl, 0x60 on x86_64.
  The original carves and clears 0x28 bytes, up to `CurOwner[4]`: the PS2's table, with four owners. The PC's code
  reads and writes all six. The carve loop sets `CurOwner[1]` to `[5]` to NULL, `PuzzleSegmentWaitingToStart` takes
  `CurOwner[4]` when the first four are in use, and `ResetPuzzle` checks all six. So `CurOwner[4]` and `[5]` lie
  past the carve: a write outside the object (undefined behaviour). On i686 they fall in the 8 bytes that the next
  carve's 16-byte alignment skips: a+0x28 and a+0x30 round to the same address. They hit nothing there, but no
  clear reaches them. On x86_64 the carve was 0x50 of the 0x60, and the next carve is the table's first
  cutscene instance (`instNuGCutSceneCreate`, aligned to 16, at a+0x50). The two owners were that instance's
  `next` and `prev`: the loop's NULLs cut the active cutscene list after it, and a later `CurOwner[4] = seg` wrote
  a segment's address into the list. The port builds carve and clear `sizeof(PUZZLEREFCUTSCENES)`
  (`REFCUTS_CARVE`; under cl it stays the original's 0x28, with a check that it is). On i686 the next carve starts
  where it did, so nothing carved after the table moves, and the two owners now start as NULL. On x86_64,
  everything carved after a reference segment's table moves by 16 bytes for each such table: the cutscene
  instances, the next segment's table and `FindShootable`'s carves in `LevelManager::Initialise`. No replay
  state line and no save holds an address (the state line has the level, the time, the seeds, positions,
  health, creatures and the GUI; the saves are the game's progress), so neither sees the move. The i686 objects:
  only levelmgr.cpp.o changes (`FindPuzzleCutscenes`).
- **The buffers that failed to create** (nugscn.c `ReadVertexBuffers`, nuhgobj.c `NuGHGCreateBuffers`,
  port/loaders/ghg.c `ghg_buffers`). D3D9's `CreateVertexBuffer` and `CreateIndexBuffer` leave the buffer NULL when
  they fail. The original then locks through the null pointer: a call through a null object's vtable (undefined
  behaviour, a crash in practice). Under `__clang__` each loop skips a NULL buffer: no lock, no copy, no unlock.
  The copy and the unlock still follow only a lock that succeeded (1.31). The port builds load objects through
  port/loaders/ghg.c (`NuGHGFixup` returns `bh_ghg_fixup` there, so nuhgobj.c's `NuGHGCreateBuffers` is the cl
  build's only). Its loop now does the same; before this it didn't check the lock either.
  **What the draws do with it.** nurndritem.cpp's five draws (`PCRndrDrawItemSkin`, `PCRndrDrawItem`,
  `PCRndrDrawItemSimple`, `PCRndrDrawItemInstanced`, `PCRndrDrawItemMorph`) bind a vertex stream or an index
  buffer only if it isn't NULL, and then draw anyway. So the original draws such a geometry with the previous
  item's buffers in place of its own: the counts of one geometry over another's vertices. Under `__clang__` each
  draw returns before it binds anything when the geometry's stream-0 buffer is NULL, or its index buffer is NULL
  where that draw is indexed (`bh_geom_unbuffered`; the morph's other three streams too). The geometry is then not
  drawn. **Releases.** Every release of these buffers (nugscn.c's scene free, nuhgobj.c's object free,
  `NuPCGeomRelease`) goes through `d3dRelease`, which releases only a non-NULL object and then clears it, so a
  NULL buffer is never released. The i686 objects of the four files change (the seams); a buffer that is created
  runs as before. The D3D9 layer's creates have not failed in any run, so a test exe (not committed) failed loader
  buffers on purpose: it set every Nth buffer of the two live loops (nugscn.c's and ghg.c's) to NULL after its
  create, and logged what the loops and the draws skipped. With none failed, pad1 replays identically and nothing
  is skipped. With every fifth failed (924 buffers in pad1), pad1 runs to its end without a fault and replays
  identically (the state lines don't depend on what is drawn), and the draws skip about 282,000 geometries, nearly
  all for a NULL index buffer.

Checked (s64o): `tools/gate.py --same-exe --syntax64` GATE PASS (exact 6293 to 6293, .text and .data the same, 39
of 39) after each change; `tools/scan64.py --check` passes. With the table, and then with both changes, the Linux
build replays hub1, pad1 and whub2 identically (9142, 5859 and 21870 frames, with `BH_DAT_CHECK` on: none FAIL)
and passes `tools/smoke_linux.py` (18 of 18). The x86_64 build compiles and links, and passes
`tools/smoke_linux.py` and the title check. The clang-cl exe passes `tools/smoke.py` (18 of 18, on the smoke's
own retry: the first run's 05-shop-left was 0.211 by colour, against a maximum of 0.20).

### 1.33 The Dyno pool on 16 bytes in the clang builds (s64p)

The maintainer's decision of 2026-12-28 ([decisions.md](decisions.md)), behind a `__clang__` seam (the MSVC build unchanged:
`tools/gate.py --same-exe`). scenemgr.cpp's `physic_mem_buffer`, the Dyno SDK's pool (0x2a800 bytes on i686), is at
0x670020 in the exe, on 16 bytes. `Memory`'s carves round each address up to 16, and `Island::Evolve` gives the
solver `(PoolEnd - bump pointer) / sizeof(Constraint)` constraints, from the pool's end. The clang builds' links put
the array where they like: i686's at 12 bytes past 16 (0x...3c), the clang-cl exe's at 0x3258fbc. Their first carve
skipped 4 bytes, so they had 4 bytes less of the pool than the exe, and one constraint less of room whenever the
bytes used from the rounded start were a multiple of 160 (`sizeof(Constraint)` on i686): in the hub, 50,720 bytes
(317 times 160), 770 constraints against the exe's 771. `Agent::AddConstraints` stops adding contacts 5 short of
the room, so the clang builds could drop a contact the exe keeps. Under `__clang__` the array is
`__attribute__((aligned(16)))` (`BH_DYNO_POOL_ALIGN`): i686's is now at 0x...660, the clang-cl exe's at 0x3258fc0;
x86_64's was on 16 already (the psABI aligns a global array of 16 bytes or more on 16), and its room follows i686's
count (64bit.md step 12, item 5). The objects: scenemgr.cpp.o (i686) and scenemgr.cpp.obj (clang-cl) change, their
`.bss` aligned on 16 and 4 bytes longer; the code is the same.

Checked (s64p): `tools/gate.py --same-exe --syntax64` GATE PASS (exact 6293 to 6293, .text and .data the same,
39 of 39); `tools/scan64.py --check` passes. Step 12's probe of the solver's room, through `tools/replay.py`, gives
the exe's rooms on both Linux builds (771 in the hub, 390 at Piraka Bluff: 64bit.md step 14), and the replays
stay identical: hub1, pad1 and whub2 (with `BH_DAT_CHECK` on: none FAIL) on i686 and on x86_64. Both builds pass
`tools/smoke_linux.py` (18 of 18), and the x86_64 build the title check.

## 2. Options per subsystem

### 2.1 Rendering

| | (a) D3D9 + DXVK native | (b) portable API (SDL3 GPU / GL 3.3 / bgfx / Vulkan) | (c) our own D3D9 translation layer |
|---|---|---|---|
| Effort | The renderer compiles as is; work is D3DX (2.2), the window handle and the build | A new backend under d3dCalls.cpp **plus** dsplay_bink.cpp, the effect framework, fixed-function emulation (53 texture stage state call sites, transforms), SM1-SM3 shaders translated to SPIR-V/GLSL/MSL, D3D9 render state semantics (206 call sites) | (b)'s work, written as a D3D9 implementation: DXVK's job, redone |
| Faithfulness | DXVK is Proton's D3D9 for most D3D9 games; fixed function and SM1-3 are its normal path; the shader model logic runs as on Windows | Every state's meaning is ours to get right; the look drifts wherever the emulation is wrong | as (b) |
| Shaders | D3D9 bytecode, as on Windows (from vkd3d-shader, 2.2) | on Linux the only SM1-3 HLSL compiler is vkd3d-shader; SDL3 GPU wants SPIR-V/MSL/DXIL, so a bytecode translator (vkd3d-shader, MojoShader) sits under it as well | as (b) |
| macOS | no maintained DXVK D3D9 there (below) | best case (Metal through the API) | depends |
| ARM64 / 64-bit | DXVK is 64-bit clean; the game's 64-bit work is separate (6) | same | same |
| Plugins | `render_2d` text goes through the engine's `NuQFnt` and 2D queue, so it works on any backend | same | same |

**Rec: (a).** It is the only option whose first picture doesn't depend on a large new component, and the one
most likely to look like the original. Keep the renderer's D3D9 shape as the "engine API" for now; if a later
target can't run DXVK (macOS, below; a console), (b) becomes a backend behind d3dCalls.cpp then, with the
D3D9 build as its reference. Plugins should never see D3D9 objects (plugins.md's
`bh.render2d` already doesn't).

What DXVK native is today (checked 2026-12-23 in its repository and wiki):

- Upstream builds native libraries for 32-bit Linux as well as 64-bit (`package-native.sh` builds `lib32` with
  `-m32`); D3D9 is on by default; the library is `libdxvk_d3d9.so.0`, zlib licence. Release 3.2.1 is current
  (2026-12-08); our nixpkgs has 2.7.1 as `dxvk_2`, built native on Linux (nixpkgs master has `dxvk_3` 3.1.1).
- Window systems SDL3, SDL2 and GLFW (XCB and Wayland in the tree), chosen at run time by `DXVK_WSI_DRIVER`,
  which must be set; SDL3 is loaded with `dlopen`. With SDL, an `HWND` is the `SDL_Window *`
  (`include/native/wsi/native_sdl3.h`), so `pc_hwnd` can simply be the SDL window.
- Vulkan: 2.7 needs 1.3 with `VK_KHR_maintenance5`; 3.x needs a 1.4 driver plus transform feedback,
  robustness2 and maintenance6. DXVK itself is compiled for SSE3.
- **Calling convention:** its native `windows_base.h` defines `STDMETHODCALLTYPE`, `WINAPI` and `__stdcall`
  as nothing, so its COM methods are plain `cdecl` (Itanium) on i686. Our d3d9_api.h declares every method
  `__stdcall`; on Linux the compat header must define `__stdcall` away too (as DXVK's does), or every call
  into DXVK corrupts the stack. Since all code in the Linux exe is ours, making `__stdcall` empty everywhere
  there is consistent; `__fastcall` stays.
- **x87:** without `D3DCREATE_FPU_PRESERVE`, DXVK's `SetupFPU` sets 24-bit precision, round to nearest and
  masked exceptions on the creating thread (`fnstcw`/`fldcw` with clang), as Windows D3D9 does.
- 3.0 fixed "address space-related crashes in a number of 32-bit D3D9 games": a 32-bit process holding the
  game's 48 MB of BSS, its heaps, DXVK and a Vulkan driver is tight, so prefer 3.x (a nixpkgs bump or an
  override of `dxvk_3`).
- Prior art: Valve's Linux Portal 2 and Left 4 Dead 2 and several console-to-PC ports use DXVK native;
  among open source releases, Perimeter (GPL-3: D3D9 on DXVK native, SDL2, FFmpeg, a small Wine-derived
  D3DX subset) and storm-engine (D3D9 on DXVK native, its effects replaced by precompiled shaders);
  GeneralsX runs C&C Generals' D3D8 through DXVK with FFmpeg movies.

**macOS** has no maintained DXVK D3D9: the DXVK-macOS fork does D3D10/11 only, KosmicKrisp (Mesa's Vulkan
1.4 on Metal) lacks the transform feedback DXVK 3 requires, and CrossOver runs D3D9 games on wined3d. So a
macOS port later most likely means (b) as a second backend under d3dCalls.cpp, and then not a rewrite of the
shaders: MojoShader (zlib) translates SM1-3 bytecode to GLSL, SPIR-V and Metal and runs fx_2_0 effects with
preshaders over SDL3's GPU API, as FNA3D does. The D3D9 build would be its reference.

### 2.2 D3DX9

DXVK provides `d3d9` only. The game needs, from d3dx9_30 (1.1, 1.9):

| Piece | Calls | Replacement in `bhdx9` | Size |
|---|---|---|---|
| Effects: `D3DXCreateEffect`, `D3DXCreateEffectPool`, `ID3DXEffect` (21 methods declared, about 15 used), preshaders, state assignments, parameter blocks shared through the pool | 6 binaries + 1 generated, every material draw | port Wine's `dlls/d3dx9_36/effect.c` and its preshader evaluator to a standalone library over the D3D9 API (it only calls the device) | the largest piece: several thousand lines of Wine code, plus glue for Wine's debug, heap and list macros |
| `D3DXCompileShader` + `ID3DXConstantTable` | per material key | vkd3d-shader: HLSL to D3D9 bytecode for the 8 profiles; the constant table read back from the `CTAB` comment block | a few hundred lines |
| `D3DXCreateEffectCompiler` + `CompileEffect` | 1 (faceon) | vkd3d-shader's fx_2_0 output if complete enough; else compile the two entry points and build the one-technique, one-pass effect directly (shadergen's template is fixed) | small |
| `D3DXCreateTextureFromFileInMemory`, `...Cube...` | 14 sites | DDS only (all the game uses), with the non-Ex defaults (`D3DX_DEFAULT` size, mip levels and filters, managed pool): DXT1-5 kept compressed, 24-bit expanded to X8R8G8B8, the one non-power-of-two image (1024x768) stretched to 1024x1024, and the missing mip levels made (7645 of 8850 images have none, 428 a partial chain): decompress, filter, re-encode DXT. Port Wine's DDS and mip paths (as Perimeter took its texture loader from Wine) rather than write our own | 1000-2000 lines with the DXT encoder |
| `D3DXCreateFontA` | 1 | an object that only `Release`s (never drawn) | trivial |
| `D3DXMatrixOrthoLH`, `RotationX`, `Scaling`, `D3DXCreateBuffer` | 5 | D3DX's documented formulas; a heap buffer | trivial |

Evidence that (a) works: the smoke test runs the original exe under Wine with Wine's own `d3dx9_30`
(docs/running.md), whose effects code is the one we would port and whose `D3DXCompileShader` goes to
vkd3d-shader. So this game's material shaders, its 6 binary effects and their preshaders already run on that
code. The faceon effect probably doesn't: Wine's `ID3DXEffectCompiler` is mostly stubs, so under Wine its
`CompileEffect` likely fails and the game carries on without the effect (a NULL effect is tolerated). The
Wine smoke references may therefore lack whatever faceon draws; the Windows reference won't.

Faithfulness: vkd3d-shader's bytecode differs from Microsoft's compiler of 2006 (instruction choice,
precision hints); the results should agree to within rounding, and section 5 compares them. For a stricter
check, (c) harvests the original's bytecode: run the original under Wine with the redistributable's real
`d3dx9_30.dll` (in the game's `DirectX_9c_Runtime_aug/Apr2006_d3dx9_30_x86.cab`) and log each
`D3DXCompileShader` input and output; that gives a per-shader oracle for the smoke route's materials, kept in
build/scratch only.

vkd3d-shader (LGPL-2.1+, a standalone `libvkd3d-shader` plus the `vkd3d-compiler` CLI; 2.1 of 2026-08-24
in our nixpkgs and checked in its source):

- HLSL to D3D9 bytecode for every SM1-3 profile the game asks for (`vs_1_1` to `vs_3_0`, `ps_1_1` to `ps_3_0`,
  both `_2_a`); loops in SM2-3 since 2.0; 2.1 brings its constant table layout closer to fxc's. Still
  incomplete in places (`hlsl_fixme` paths), so some 2006-era shaders may fail: L2 finds out which.
- fx_2_0 output is partial: 2.1 writes numeric states and shader objects but not sampler-state initialisers.
  shadergen's faceon text has `sampler samplerDiffuse = sampler_state { Texture = ...; MinFilter = Linear;
  ... }` (shadergen_tables.cpp:50), so the faceon effect takes the fallback above: compile its
  `VertexShader`/`PixelShader` entry points and build the one pass and its sampler states in bhdx9.
- It also translates d3dbc to SPIR-V (since 1.11, still filling in), which matters for (b) later.

Wine's `effect.c` loads binaries tagged 0xFEFF0901, runs preshaders in `preshader.c`, supports effect pools
(the game uses one, d3dCalls.cpp:1671) and applies states in `CommitChanges`; its font is GDI-based (we
stub it). MojoShader's `mojoshader_effects.c` (zlib) parses effects and runs preshaders too, but has no
pools; it is the better choice only if bhdx9 must avoid LGPL code.

**bhdx9 as built (L2, linux4).** Where each file came from; Wine's and vkd3d's code is LGPL-2.1-or-later and
keeps its copyright and licence header, file by file (LGPL-2.1+ code can be combined into this GPLv3 tree):

| File | From | Changes |
|---|---|---|
| port/bhdx9/wine/effect.c | Wine 11.0 (tag `wine-11.0`), dlls/d3dx9_36/effect.c | `#if 0 /* bhdx9: ... */` around Wine's effect compiler (a stub; ours is core.c's), effects from files and resources and `D3DXDisassembleEffect`; text effects (`D3DCompile` to fx_2_0) return `E_NOTIMPL` under `#ifdef BHDX9`; `winternl.h` left out; `bhdx9_effect_state_index` added at the end (a state's index in its state table, for fx2.c) |
| port/bhdx9/wine/preshader.c | Wine 11.0, dlls/d3dx9_36/preshader.c | none |
| port/bhdx9/wine/shader.c | Wine 11.0, dlls/d3dx9_36/shader.c | only the profile and comment helpers and the constant table (`ID3DXConstantTable`, `D3DXGetShaderConstantTable(Ex)`); assembler, compiler entry points, preprocessor, fragment linker, texture shader and semantics queries cut (marked) |
| port/bhdx9/wine/texture.c, surface.c, util.c | Wine 11.0, dlls/d3dx9_36/ | files, resources, volume textures, saving (WIC) and normal maps under `#if 0 /* bhdx9 */`; `D3DXFilterTexture`'s volume branch fails |
| port/bhdx9/wine/d3dx_helpers.c, .h | Wine 11.0, dlls/d3dx9_36/ | WIC (images other than DDS and TGA) and saving under `#if 0`; bcdec.h and stb_dxt.h replaced by port/bhdx9/dxt.h (below); the box filter takes a level's last column and row twice where it has no second one (1.29) |
| port/bhdx9/wine/d3dx9_private.h | Wine 11.0, dlls/d3dx9_36/ | the file-include declarations under `#ifndef BHDX9` |
| port/bhdx9/include/wine/list.h, rbtree.h | Wine 11.0, include/wine/ | none |
| port/bhdx9/include/wine/debug.h, bhdx9_wine.h, debug.c | ours | Wine's debug macros (`BHDX9_DEBUG=1..3`), and what the Wine files need from Wine's Windows headers that DXVK's lack (`THIS_` for C interfaces, `_recalloc`, `InterlockedIncrement`, rectangle helpers, GDI type stand-ins) |
| port/bhdx9/dxt.c, dxt.h | ours | DXT1-5/BC4/BC5 block decoder and encoder (principal-axis fit) under bcdec's and stb_dxt's function names: Wine uses those two MIT/public-domain libraries, which were not copied (a question for Chris) |
| port/bhdx9/compile.c | ours | `D3DXCompileShader` on vkd3d-shader (the options Wine 11.0 picks for d3dx9_30: backward-compatibility semantics and half globals, stripped debug information, no truncation warnings), `CompileEffect` for the effect compiler, and `BHDX9_SHADER_LOG` (a folder for every HLSL source and vkd3d's messages) |
| port/bhdx9/fx2.c | ours | fx_2_0 from text where vkd3d-shader 2.1 refuses it (the faceon effect): the text split at its top level into the declarations and techniques, which vkd3d-shader writes as fx_2_0, and the functions, compiled per pass with `D3DXCompileShader` (entry points renamed); then the samplers' parameters and states and the passes' shader states and bytecode added to the binary in the layout effect.c's parser reads |
| port/bhdx9/core.c, math.c | ours (L1) | the effect compiler now keeps its text for compile.c |

The Wine files compile against DXVK native's headers (build/deps/dxvk/include/dxvk: mingw-w64's d3d9 and d3dx9
headers, themselves from Wine) in C, through their C interfaces, with `D3DX_SDK_VERSION 30` (cmake/linux.cmake's
`bh_dx9` target, force-including bhdx9_wine.h). debug.c asserts the vtable slots of `ID3DXEffect`,
`ID3DXConstantTable` and `ID3DXEffectCompiler` that the game's own declarations (d3dx9_api.h) call.
vkd3d-shader is libvkd3d-shader 2.1 (git tag `vkd3d-2.1`, commit fb7f9ff3c1f8), built by port/deps/build.sh
into build/deps/vkd3d and linked dynamically.

### 2.3 Window, input, threads, timing: SDL3 or raw

| | SDL3 | SDL2 | raw Linux |
|---|---|---|---|
| Window, X11 and Wayland, fullscreen modes | yes | yes | two backends to write |
| DXVK native window system | SDL3 or SDL2 WSI; `HWND` is the `SDL_Window *` | same | GLFW only otherwise |
| Gamepads with an XInput-like layout, hot plug | `SDL_Gamepad` (and the mapping database) | `SDL_GameController` | evdev + our own mappings |
| Keyboard scan codes | `SDL_Scancode` (USB HID), one 256-entry table to `DIK_*` | same | evdev codes |
| Audio device | `SDL_AudioStream` | callback | ALSA/PipeWire |
| Threads, mutexes, condition variables, timers | yes (portable to Windows and macOS) | yes | pthreads, `clock_gettime` |
| Windows and macOS | yes, so the same layer runs in the Windows portable flavour | yes | no |

**Rec: SDL3** (3.4.16 in our nixpkgs, also for i686). SDL2 in nixpkgs is now sdl2-compat over SDL3 anyway.
Raw APIs buy nothing for a 2006 game and lose the Windows test path. Threads can use SDL3's (portable) or
pthreads (Linux only); SDL3's, so the shims run on Windows too.

SDL3 notes: stable is 3.4.22 (2026-12-01), our nixpkgs has 3.4.16. Distributions ship it for i386, but
upstream CI has no 32-bit Linux job, so the i686 build is a less-travelled path. Audio is
`SDL_AudioStream`s bound to a device, which SDL mixes; no 3D. Gamepad buttons are positional (`SOUTH`,
`EAST`, ... = Xbox A, B, ...), which matches XInput's. `SDL_Scancode` is the USB HID usage. The GPU API takes
SPIR-V, DXBC (SM 5.1), DXIL, MSL or WGSL, and SDL_shadercross compiles only SM 5.1/6 HLSL, never SM1-3: (b)
on SDL_GPU needs a bytecode translator (vkd3d-shader or MojoShader).

### 2.4 Audio

The game's needs (1.7): mono and stereo 16-bit PCM samples, 64 voices with volume in hundredths of a dB,
pitch, looping and stop, head-relative positions used only to pan, two streams with position notifications,
and the movie audio. Options:

- **(a) Our own mixer** on one SDL3 audio stream (44.1 kHz stereo float), behind a DirectSound 8 shim
  (`IDirectSound8`, `IDirectSoundBuffer(8)`, `IDirectSound3DBuffer`, `IDirectSound3DListener`,
  `IDirectSoundNotify`: about 25 methods). Per voice: linear-interpolated resampling for `SetFrequency`,
  gain from millibels, a pan law from the head-relative direction. Notifications fire as the mixer's read
  position passes them. In tests the mixer runs without a device, at a fixed step, and can write the mix to a
  WAV: deterministic, which the replay harness needs. About 1000-1500 lines with the shim.
- **(b) OpenAL Soft** under the same shim (sources for voices, `AL_SOURCE_RELATIVE`, `AL_PITCH`, buffer
  queues for streams): real 3D panning (and HRTF) for free, but another LGPL dependency with its own threads
  and output timing, and harder to run deterministically. DSOAL is this design as a drop-in `dsound.dll`.
- **(c) miniaudio** (public domain, one header): a capable mixer and device layer, but it duplicates SDL3's
  device and adds little over (a) for this load.

**Rec: (a).** What DirectSound's software 3D does with a head-relative position and no distance attenuation
is a stereo pan by azimuth; the pan law is the one thing to match, by capturing the Windows build's output
for a few positions (5.4). Bink audio feeds the same mixer as a third stream.

Notes: OpenAL Soft (LGPL-2+) has head-relative sources and `AL_SOFT_deferred_updates`, DirectSound's
`CommitDeferredSettings` model; DSOAL is a Windows `dsound.dll` only. Wine's dsound is its own mixer over
mmdevapi, not reusable outside Wine (its 3D panning is adapted from OpenAL Soft's). isle-portable's shims
replace DirectSound with SDL3 plus miniaudio.

**As built (L3, linux5).** port/mixer/mixer.c mixes every playing buffer and the movie's audio to 44.1 kHz
stereo float in blocks of 512 frames (11.6 ms) on SDL3's audio thread (`SDL_OpenAudioDeviceStream` with a
callback), so play positions and notifications follow what the device takes; with no device (or
`BH_AUDIO=none`) a thread of its own renders at real time and drops the mix. Sources: any rate (8- or 16-bit, mono or stereo),
resampled with a 32-tap Kaiser-windowed sinc (linear interpolation until sound1: 1.18), a gain ramp over one block when a level changes (none at the
start of a sound), up to 128 at once. port/shim/dsound.c is the DirectSound 8 shim on it (its header lists
what it does). The levels, all in hundredths of a decibel as DirectSound's:

- **Volume:** gain = 10^(mB/2000); -10000 (`DSBVOLUME_MIN`) is silence. That is DirectSound's definition
  (Wine computes the same as 2^(mB/600)).
- **Pan** (`SetPan`, 2D buffers; the game has none): the far channel is attenuated by |pan| mB, the near one
  stays at the volume, as DirectSound's documentation and Wine's mixer do.
- **3D pan law** (the game's voices: head-relative, minimum and maximum distance 1e9, rolloff 0, so
  direction only): Wine 11.0's (`DSOUND_Calc3DBuffer`, sound3d.c, itself after OpenAL Soft), re-written in
  mixer.c, not copied. The azimuth of the position in the listener's frame (x right, y up, z ahead) puts
  the sound between two speakers at -90 and +90 degrees with the constant-power law left = sqrt(1 - a),
  right = sqrt(a), a = (azimuth + 90) / 180, mirrored behind. Measured through the shim (run as the game
  runs its voices, mix rendered offline):

  | azimuth | 0 | 30 | 45 | 60 | 90 | 120 | 180 | -45 | -90 | at the listener, or above |
  |---|---|---|---|---|---|---|---|---|---|---|
  | left dB | -3.01 | -4.77 | -6.02 | -7.78 | silent | -7.78 | -3.01 | -1.25 | 0 | -3.01 |
  | right dB | -3.01 | -1.76 | -1.25 | -0.79 | 0 | -0.79 | -3.01 | -6.02 | silent | -3.01 |

  So a sound in front or at the listener plays 3 dB down on each side (the game's `NuSoundPlayPri` sounds
  are 3D buffers left at the origin: centred, 0.707). Distance, for completeness: clamped to [min, max],
  rolloff applied, attenuation 20 log10(distance / min) dB, as Wine's (which differs from Microsoft's
  documented rolloff for factors other than 0 and 1: 1.18). Windows' own software 3D wasn't
  measured (8); its documentation doesn't give the law.
- **Frequency:** a buffer plays at `SetFrequency`'s rate (0 = its format's) against the mixer's 44.1 kHz.
- **Notifications and cursors:** a notification is signalled in the block where the play position passes
  its offset (so up to 11.6 ms late, as DirectSound's also come in mixer periods), `DSBPN_OFFSETSTOP` on
  `Stop` and when a one-shot ends (it stops at position 0, `GetStatus` says stopped). The write cursor is
  10 ms ahead of the play cursor while playing (Wine's lead).
- Offline check (build/scratch/linux5/dstest, not in the tree): the shim and the mixer linked into a test
  that makes buffers as nusound.cpp does and renders with `bh_mix_render`: volumes 0 to -9999 give
  10^(mB/2000) exactly, the pans and azimuths above, deferred 3D settings apply only at
  `CommitDeferredSettings`, a 0.1 s one-shot stops after 0.100 s and 0.051 s at double frequency, and a
  stream buffer's four quarter notifications fire at 0, 0.75, 1.5 and 2.25 s and every 3 s after.

### 2.5 Bink 1

The game uses 11 functions and 4 fields (1.8). **Rec:** a `binkw32`-shaped library on FFmpeg's libavformat
(`bink` demuxer) and libavcodec (`bink` video, `binkaudio_rdft`/`_dct`), LGPL-2.1+, dynamically linked:

- `BinkOpen` opens the file (through the path layer, 2.7), picks audio track `bink_soundtrack`, and fills the
  four fields; `BinkDoFrame` decodes; `BinkCopyToBufferRect` converts YUV 4:2:0 to the requested surface type
  (BGRA, 32-bit) into the locked texture (match Bink's conversion matrix: compare a frame against
  `binkw32.dll`'s under Wine, 5.4); `BinkWait` answers from the audio clock (or the frame clock when muted),
  `BinkNextFrame`/`BinkGoto` step and seek, `BinkSetVolume` sets the movie stream's gain in the mixer.
- `BinkSetSoundSystem`/`BinkOpenDirectSound` become no-ops that remember the mixer.
- As built (L3): `BinkSetSoundSystem` starts the mixer (1.15) and turns sound on; `BinkOpen` with
  `BINKSNDTRACK` decodes the audio stream whose FFmpeg stream `id` is the track `BinkSetSoundTrack` named (the
  intro's six tracks have IDs 0-5, the game's language values), into a mixer queue at the file's rate
  (48 kHz for the Eidos/TT movie, 44.1 kHz for the intro); `BinkSetVolume` is a linear gain (32768 = 1).
  `BinkWait` times frames by the audio: frame n is due when the mixer has played (n - 1) / fps of the track,
  so picture follows sound as in binkw32; while nothing is queued (before the first audio, or a dry spell)
  it runs on from its last reading by the wall clock; without sound it is the wall clock from `BinkOpen`.
  `BinkGoto` clears the queue and restarts both clocks. The Bink files carry their audio about 0.75 s ahead
  of the frames, so the queue doesn't run dry while frames decode.
- The Windows native build keeps `binkw32.dll` (ours to load, not to ship); the portable flavour on Windows
  uses the FFmpeg one, so both paths are tested on one machine.
- Option (b), converting the movies at install time (to VP9/Opus, say), removes FFmpeg from the game but adds
  an install step and a second decoder anyway; not worth it for four files.

FFmpeg's demuxer takes Bink 1 revisions b, f, g, h, i and k (Bink 2 is not implemented); the decoder has
revision-dependent paths around `i`, alpha planes, and audio as `binkaudio_rdft` or `_dct` per track (up to
256 tracks); all three files are LGPL-2.1+. Since 2022 `--enable-decoder=bink,binkaudio_rdft,binkaudio_dct
--enable-demuxer=bink` pulls in only blockdsp, hpeldsp and rdft, so a minimal build is small. GeneralsX and
Perimeter play their movies through FFmpeg.

### 2.6 Music (.ogg and .wgt)

`WavReader::Open` (nusound.cpp:1368) reads RIFF/WAVE. In the port's file shim, opening `X.wgt` that doesn't
exist tries `X.ogg` and serves decoded PCM through the same `ReadFile`/`SetFilePointer` calls (a decoded WAVE
image in memory, or streaming with a synthetic header). stb_vorbis or libvorbisfile (BSD-3) both decode at
run time; **rec: stb_vorbis** (MIT or public domain, one file, no new library; it lacks floor 0, used only by
pre-2004 encoders: check the game's files once, else libvorbisfile). A `.wgt` from a Windows install still
wins, so a converted install behaves exactly as on Windows.

**As built (L3).** port/mixer/ogg.c: `CreateFileA` of a `.wgt` that isn't there opens the `.ogg` beside it
with stb_vorbis 1.25 and serves the WAVE file oggdec would have written (the canonical 44-byte header,
16-bit PCM), decoding 4096 frames at a time as it is read and seeking the decoder when a read jumps (the
loops back to the start, start times). Checked once against all 170 files (build/scratch/linux5/tools/
oggcheck.c, reading through ogg.c in the stream worker's 132300-byte reads): every file opens, so all are
floor 1 (stb_vorbis refuses floor 0 at open); every header is byte-identical to the installer's `.wgt` and
every length the same (91.1 minutes in all); the samples differ from oggdec's (libvorbis) by at most 1 LSB
in 158 files and 2 LSB in 12 (15 % of samples differ, rounding); a seek into the middle and back to the start
reads the same bytes as reading through. 169 files are stereo, one mono (1.15).

### 2.7 Files, paths, saves, config

- **Paths:** one function, `bh_path_native()`, used by the `fopen` and `CreateFileA` shims and the Bink
  opener: `\` to `/`, then a case-insensitive lookup of each component under the game folder (cached per
  directory), so `Movies\files_EFIGSD\...` and the dat's own names work on a case-sensitive file system. On
  Linux `fopen` is redirected only in game TUs (a force-included `#define fopen bh_fopen`), not in the shims.
- **User folder:** `SHGetFolderPathA(CSIDL_LOCAL_APPDATA)` returns `$XDG_DATA_HOME` (default
  `~/.local/share`; a relative one is ignored, as the XDG specification says), so saves land in
  `~/.local/share/EIDOS/BIONICLE Heroes/savegame_N/`; `BH_USER_DIR` overrides it (port/shim/system.c,
  `bh_user_folder`). `savegame.bin` is a stream of fields (1.6), so it is byte-compatible with Windows saves
  whatever the struct layout; `Mappings.dat` is a raw dump of a pointer-free struct, the same on i686 Linux
  (L5 checked both: 1.17).
- **Registry:** `RegOpenKeyExA` fails, so the language stays US English unless `nuconfig.txt` or a
  command-line option sets it; a `BH_LANGUAGE` variable can stand in for the installer's key.
- **Writes into the game folder:** none. `nuconfig.txt` is read from the user folder, then the current
  directory, and written to the user folder; `Mappings.dat` (and the per-config `.dat`/`.txt`, never enabled)
  go to the user folder too: `PCBuildUserFilePath`'s flags are 0 at pcapi.cpp:429, 537 and 562, but the path
  the caller passes already starts with the user folder (seen on Linux, 1.17). So no mirror was needed: the
  game folder stays read-only, and the path layer refuses writes there (`bh_path_native` for writing), which
  nothing in the game triggers on the routes tried. The packaged launcher runs the game in
  `$XDG_STATE_HOME/bionicle-heroes` (port/package/bionicle-heroes), so a relative write would land there.
- **First run:** the user folder has no `nuconfig.txt`, so the game reads the installer's (`NU_PCSHADERVER
  0`: shader model 1, software vertex processing; 1.14) and Windows does nothing else (1.17). The port seeds
  the user folder's from the game folder's with `NU_PCSHADERVER -1` before the game first reads it
  (port/shim/path.c, `seed_nuconfig`), and the game then picks the device's best and writes it itself.

## 3. Structure

### 3.1 Shims, the engine's seam, or both

| | (a) API shims | (b) engine seam (`*/sdl` files) | (c) both, by subsystem |
|---|---|---|---|
| Decompiled files | unchanged | replaced in the port build: pcapi.cpp's input logic (about 2600 lines), nusound.cpp (1975) and dsplay_bink.cpp (1181) rewritten or copied | unchanged except a few `#if` |
| Logic copies while matching goes on | one | two (the matched file and the port's) | one |
| Fidelity | the original's logic runs; only the OS is emulated | ours | the original's logic |
| Testable against the real thing | yes: swap the shim for the real DLL on Windows/Wine | only end to end | yes |
| Fit | good for COM-style libraries with documented semantics; poor for `WinMain`, the window and `WindowProc` | good for the entry point and window | each where it fits |

**Rec: (c).** It is also what the LEGO Island port did: isle-portable's "miniwin" shims `windows`,
`ddraw`, `dsound` and `d3drm` on SDL3 and miniaudio, under the decompiled source. Concretely:

- **Shims** (port/shim/): kernel32 subset (files, threads, events, critical sections, `Sleep`, performance
  counter, `GetTickCount`, affinity no-ops, `GlobalMemoryStatus`, module and version queries, `LoadLibraryA`
  returning NULL), user32 subset (`MessageBoxA` through SDL, `GetSystemMetrics`, `SystemParametersInfoA`
  no-ops, `SetCursor`, `MoveWindow`/`AdjustWindowRect` on the SDL window), ole32/oleaut32/shell32/advapi32
  "not available" answers plus `SHGetFolderPathA`, `timeGetTime`, DirectSound 8 (2.4), DirectInput 8 and
  XInput (2.3: SDL gamepads appear as XInput ports 0-3, other joysticks as DirectInput devices, keyboard and
  mouse as `GUID_SysKeyboard`/`GUID_SysMouse` with SDL relative mouse motion), Bink (2.5), and bhdx9 (2.2).
- **Port files** (port/sdl/): the entry point (`main` calling what `WinMain` does, minus the Windows-only
  settings), `CreateGameWindow` (an SDL window whose pointer is `pc_hwnd`, which DXVK takes as the
  `HWND`), the event pump in place of `PCProcessMessages`/`WindowProc` (focus to `pc_app_active`, close,
  device changes to `ScheduleRescan`), and `CpuDetectFeatures` (`__get_cpuid`; SSE assumed on Linux).
- **`#if` seams** in src/ (allowed by the gate; each checked with build.py, reccmp and regress.py, as
  clang1 did): around `WinMain`, `CreateGameWindow`, `WindowProc` and `PCProcessMessages` in pcapi.cpp
  (whole functions, `// FUNCTION:` marker inside the `#else` side), cpuid.cpp's `__try`, the 20
  `alternatename` pragmas, and the windows.h includes (d3d9_api.h, nushader.h, nuapi.c and the pc/ files
  pick up `port/include/windows.h` on Linux simply by include path: no source change).

Later, once the matching gate is lifted, any shim can be inlined into its caller (nusound.cpp calling the
mixer directly, say); nothing in this plan makes that harder.

### 3.2 The tree

`tools/build.py` compiles every `.c`/`.cpp` under src/ (`SRC.rglob`), so new port code must live outside
src/ (or build.py must learn to skip a folder; `tools/` is not this unit's to change):

```
port/
  include/        windows.h, mmsystem.h, dsound.h, dinput.h, xinput.h, shlobj.h for non-Windows targets:
                  only the types, constants and functions the game uses; layouts asserted
  shim/           kernel32.c, user32.c, ole.c, shell.c, dsound.c, dinput.c, xinput.c, path.c
  mixer/          the audio mixer (2.4)
  bink/           the Bink API on FFmpeg (2.5)
  bhdx9/          effect.c, preshader.c (from Wine), compile.c (vkd3d-shader), dds.c, math.c
  sdl/            main.c, window.c, events.c, cpu.c (the port files of 3.1)
  test/           layout asserts, shim unit tests, screenshot and state-hash helpers
```

`port/include` is on the include path only for non-Windows targets, ahead of the system headers.

L0 has `include/` (bh-linux.h, force-included into the game; windows.h, mmsystem.h, dsound.h, shlobj.h,
wbemidl.h: the only system headers the source includes besides the C library's and `<new>`/`<vector>`;
D3D9, DirectInput, XInput and Bink are declared by the source's own d3d9_api.h, pcapi.h and bink.h), `shim/`
(kernel32.c, user32.c, system.c for COM, the registry and the shell, directx.c, bink.c, path.c, log.c,
alternatename.cpp) and `sdl/main.c` (the entry point; no SDL yet), plus port/alternatename.cmake
(port/linux.ld until clang2).

L1 adds `shim/` sync.c (threads, events, waits, critical sections), file.c, dinput.c, dsound.c and game.cpp (the
C bridge to `pc_display` and `nu_keyboard_owner` for the SDL files, compiled with the game's flags); `sdl/`
main.c, window.c, events.c and port.h; `bhdx9/` math.c and core.c; `bink/bink.c` (moved from shim/); and
`deps/` build.sh and run.sh (4.2, 7).

lvlog1 adds `diag/bh_levlog.h`, the level-change lines (1.24): a header only, which both port builds' game files
include (under `__clang__`, so not the matching build). winlog1 adds `diag/bh_diag.h` and `diag/diag.c`
(`bh_diag_printf`: the port's diagnostic lines on stderr and in `BH_LOG_FILE`; docs/running.md, "The port's log
file"), in both port builds (the Linux build's port layer, the clang-cl exe's `bh_diag` object).

### 3.3 Builds

| Build | Compiler | Platform | D3D9 | D3DX | Movies | Purpose |
|---|---|---|---|---|---|---|
| matching | MSVC 7.1 (build.py) | Win32 | d3d9.dll | d3dx9_30.dll | binkw32.dll | reccmp, counting; never changes |
| Windows native | clang-cl (CMake) | Win32 | d3d9.dll | d3dx9_30.dll | binkw32.dll | M5; the reference for the port |
| Windows portable | clang-cl (CMake) | SDL3 + shims, per subsystem | d3d9.dll or DXVK's | either | either | A/B of one subsystem at a time, under Wine and Windows |
| Linux | clang, i686-linux-gnu (CMake) | SDL3 + shims | DXVK native | bhdx9 | FFmpeg | M6 |

The Windows portable switches are CMake options (`BH_PLATFORM=win32|sdl`, `BH_D3DX=system|bhdx9`,
`BH_FMV=bink|ffmpeg`, `BH_AUDIO=dsound|mixer`); Linux has one value for each. `BH_PLUGINS` (plugins.md) is
orthogonal. The Windows portable flavour links SDL3 and FFmpeg as DLLs through import libraries made from
`.def` files (tools/implib.py already does this for the system DLLs): SDL3 itself can't be built against
the 2003 Platform SDK our clang-cl build uses, but its prebuilt DLL's C ABI is plain `cdecl`, and its public
headers need only C99 types, which clang's own `stdint.h` supplies (to be checked).

## 4. Build

### 4.1 CMake for i686 Linux

As built by L0. It uses the same `CMakeLists.txt`, which includes cmake/linux.cmake for this toolchain:

```
cmake -S . -B build-linux -G Ninja --toolchain cmake/clang-linux-i686.cmake
ninja -C build-linux -j4          # build-linux/bionicle (ELF i386), bionicle.map
```

- The compilers are `i686-linux-gnu-clang`/`clang++` (nix/linux32.nix): clang 21 with
  `--target=i686-unknown-linux-gnu`, lld, and the i686 glibc and libgcc from the store. The headers come
  from the x86_64 glibc and gcc packages already in the store, which are bi-arch and the same versions
  (glibc 2.44, gcc 16.2.0), plus a generated `gnu/stubs-32.h`, so no 32-bit dev outputs had to be
  fetched. libstdc++ is gcc's i686 runtime.
- Language flags, both for the game and the port: `-fms-extensions` (asm blocks, `__int64`,
  `__declspec`), `-fwrapv -fno-delete-null-pointer-checks -fno-strict-aliasing -fno-threadsafe-statics`,
  `-march=pentium4 -mfpmath=sse`, `-std=gnu89` (a non-static C `inline` is an external
  definition, as cl keeps one) and `-std=gnu++14 -fno-rtti`. **Not `-fms-compatibility`:** on Linux it
  leaves `__GNUC__` undefined, and glibc's headers then fail (`__extern_always_inline`; 212 TUs in the
  first pass). Nothing turned out to need it. GenWeapon.cpp's gotos got a block (1.12), and the shader
  manager's view casts that failed clang1's pass compile without it.
- The game only: `-malign-double -mms-bitfields` (4.3), the clang-cl build's warning downgrades, and
  `-include port/include/bh-linux.h`.
- Link: `-Wl,--wrap=main -Wl,--no-dependent-libraries` (a PIE since s64c), port/alternatename.cmake's `--defsym`s,
  `-lm -lpthread -ldl`. The pools' extents come from `tools/pools.py --header` (force-included; L0 linked
  `tools/pools.py --elf`'s rests with port/linux.ld, replaced by clang2), and the blobs from tools/blobs.py,
  as in the other builds.
- `cmakegen.py --gnu` writes the GNU driver's spelling of tools/build.py's cl flags (`/O2` -> `-O2`, `/Od`
  -> `-O0`, `/Ob1` -> `-finline-hint-functions`, `/GS` -> `-fstack-protector`, `/Op`, `/GF`, `/EHsc`, `/MT`
  -> nothing) and skips the link-flag table, which is lld-link's. Without `--gnu` its output is byte for
  byte what it was.

### 4.2 Nix

The nixpkgs flake.lock pinned then (b4fd65b1) has everything; what's in the public binary cache
(cache.nixos.org metadata, nothing downloaded):

| Package | i686 version | i686 in the cache | i686 size (closure) | x86_64 size (closure) |
|---|---|---|---|---|
| `glibc` | 2.44 | in the dev shell | 37 MB | |
| `sdl3` | 3.4.16 | no: built locally | | 5.0 MB (1.0 GB) |
| `dxvk_2` (native on Linux: SDL2/SDL3/GLFW WSI in its package.nix) | 2.7.1 | no: built locally | | 24 MB (1.0 GB) |
| `vkd3d` | 2.1 | no: built locally | | (41 MB) |
| `ffmpeg-headless` (lib output) | 9.0.1 | yes | 31 MB (273 MB) | (320 MB, bin) |
| `mesa` (lavapipe, llvmpipe) | 26.2.3 | yes | 295 MB (1.05 GB) | 288 MB (1.12 GB) |
| `vulkan-loader` | 1.4.357 | yes | 0.8 MB (38 MB) | in the dev shell |
| `openal-soft` (if 2.4 (b)) | 1.24.3 | yes | 3.1 MB (566 MB) | |
| `libvorbis` (if 2.6 libvorbisfile) | 1.3.7 | yes | 0.9 MB (38 MB) | |

The closures overlap heavily (X11, Wayland, PipeWire, LLVM); the i686 set is likely 1.5-2 GB in all.
sdl3, dxvk_2 and vkd3d for i686 build from source on first use (SDL3 and
vkd3d in minutes; DXVK's meson build longer). A `devShells.linux32` beside the default shell keeps the
current shell's size unchanged.

L1 (linux3) put what the port's libraries need in nix/linux-deps.nix, outside the dev shell:
`port/deps/build.sh` builds it from flake.lock's nixpkgs with `nix build --impure --expr` (an out-link in
build/deps/nix) and then builds SDL3, DXVK and FFmpeg into build/deps, not the store. Measured on the store:
1.08 GiB for Mesa's i686 closure (lavapipe), the i686 Vulkan loader and X11 libraries, meson, glslang and the
SDL3 source, plus 0.11 GiB for the FFmpeg source (its store path was there but not valid, so nix fetched it):
1.22 GiB in all, against the 4 GB budget set for it.
Built locally instead of from nixpkgs:
- SDL3 (3.4.16, nixpkgs' source): `pkgsi686Linux.sdl3` isn't cached and its build would fetch about 1.3 GiB
  of i686 build inputs (Wayland, PipeWire, ...). Ours has X11 (loaded with dlopen) and Vulkan, and since
  L3 the PipeWire, PulseAudio and ALSA audio backends (each loaded with dlopen when present, so none is
  needed at build or run time) and the disk and dummy drivers: 7 MB.
- DXVK 3.2.1 (git tag v3.2.1, commit 83247ae03db7, with its submodules): nixpkgs has only `dxvk_2` (2.7.1).
  d3d9 only, SDL3 window system: 11 MB.
- FFmpeg 9.0.1 (nixpkgs' source): the Bink demuxer and decoders only, without assembly: 3 MB, against
  `pkgsi686Linux.ffmpeg-headless`'s 217 MiB.
`port/deps/build.sh` at `-j2` took about 6 minutes from nothing, once the store paths were there.

L2 (linux4) added vkd3d-shader 2.1 (git tag `vkd3d-2.1`, commit fb7f9ff3c1f8), libvkd3d-shader only, built by
build.sh's `vkd3d` step without autotools: its two parsers through bison and flex, its IDL headers through the
dev shell's widl (Wine 11.0), the SPIR-V grammar tables through perl with JSON, the SPIR-V and Vulkan headers
from DXVK's clone: 5 MB in build/deps/vkd3d. The store gained bison 3.8.2, flex 2.6.4 and perl 5.42.3 with
JSON in nix/linux-deps.nix: about 8 MiB (1.23 GiB in all for the Linux stages).

L3 (linux5) added the ALSA, PulseAudio and PipeWire headers (the `.dev` outputs of alsa-lib 1.2.16.1,
libpulseaudio 17.0 and pipewire 1.6.9, with libcap 2.78 that pipewire's headers pull in) as one symlink tree
in nix/linux-deps.nix (`audio`). SDL3's build finds them through pkg-config files of that tree only and
records the libraries' sonames for dlopen (build.sh gives CMake empty stand-in files for the libraries
themselves, so nothing links against them and no library joins the store). Store: 6.3 MiB (1.24 GiB in all
for the Linux stages). stb_vorbis is a source file in the tree (port/mixer/stb_vorbis.c).

L5 (linux7) added libXi 1.8.3 and libXfixes 6.0.2 (i686 libraries and their `.dev` headers) to the `x11` tree
of nix/linux-deps.nix, for SDL3's XInput2 (relative mouse, 1.16), which dlopens libXi.so.6 at run time.
Store: 1.6 MiB (df's used bytes, 39193686016 before and 39195340800 after; 1.24 GiB in all for the Linux
stages). Nothing else joined the store: the package step uses the dev shell's patchelf and xz.

The x86_64 build attempt (s64h, docs/64bit.md 5, step 7): `BH_ARCH=x86_64 port/deps/build.sh` builds the same
four libraries from the same sources into build/deps64, with nix/linux-deps.nix's `arch = "x86_64"` (nixpkgs'
x86_64 Mesa with lavapipe, the Vulkan loader and the X11 libraries; the build-time tools and sources are the i686
build's). Store: 60.1 MiB fetched (275.5 MiB unpacked: Mesa 26.2.3 and four small libraries; the rest was in the
store). build/deps64 is 213 MiB, 94 of them the DXVK and vkd3d clones in src/. The i686 expression's store path is
unchanged.

L0 added only nix/linux32.nix to the default shell: two wrapper scripts and the generated stubs header (a few
KB of store paths; the i686 glibc, libgcc and libstdc++ were already in the store for sdk1's
`i686-linux-gnu-cc`, which now shares its crt stand-ins).

### 4.3 Struct layout

i386 SysV aligns `double` and `long long` to 4 inside structs; cl aligns them to 8, and lays out bit-fields
its own way. The layouts matter more than usual here:

- data files are loaded in place and fixed up (6); `Mappings.dat` is a raw struct (saves are a field stream: 1.6);
- 36 accesses in 12 files read fields by raw offset (`((char *)mtl)[0xfc]`, `MTL_U(0xb8)`);
- the layout checks (`typedef char chk[...]`) assert cl's offsets throughout.

Members found that differ without the flags: `unsigned __int64` in creature.h (`m_KnowsAbout` 0x18,
`ai_knows_about` 0x180, `ai_typemask` 0x1b0), creaturemgr.h (`m_LOSTable[48]` at 0xdf8), aisys.h's `u64`
(AIPACKET; clang1 saw `AIPACKET::pathinfo` move), numtl.h's `double align` union in `NUSHADERMTLDESC`,
pcdisplay.h's `LARGE_INTEGER`s and d3d9_api.h's `D3DADAPTER_IDENTIFIER9::DriverVersion`. Bit-fields are
everywhere (aisys.h 75, numtl.h 70, creature.h 56, shootable.h 48, nugscn.h 47, guimaker.h 38, ...); most
are same-type runs, where both rules agree, but not all were checked.

**Rec: decision 9 (b).** Compile the decompiled source with `-malign-double -mms-bitfields`, which gives
cl's rules by construction, and never the platform layer, which calls glibc, SDL3, DXVK and FFmpeg with their
own structs (`-malign-double` changes glibc's `struct stat64`, `fpos_t` and others). Structs that cross the
boundary are the D3D9 ones (all `DWORD`/`UINT`/pointers, except `D3DADAPTER_IDENTIFIER9`, whose
`DriverVersion` sits at 1056 either way but whose size pads to 1104 instead of 1100: DXVK writes 1100 bytes
into it, which is safe) and the shims' own; `port/test/layout.c` asserts each one's size and offsets from both
sides. A build-time check that no game TU calls a glibc function taking an affected struct (none do today:
the game's libc use is `stdio`/`string`/`stdlib`/`math`) keeps it so.

### 4.4 What the port needs from M4

The data stubs (pc_effect_*_data, nu_shader_source and the other zero-filled tables in src/stubs) must hold
the original's bytes before anything renders; however M4 provides them (extracted from the user's
Bionicle.exe at build time, presumably), the Linux build takes them the same way.

### 4.5 The release build (rel1)

The dev build (4.1) links against the store's glibc 2.44, and its exe, SDL3, libavutil and vkd3d-shader need
libm's i386 symbol versions of 2.43 and 2.44 (sqrtf, atan2f, log10f, fmod, cosh, ...), newer than any
distribution's. The release build is the same source and flags against Debian 11's glibc 2.31, so it runs on
glibc 2.31 and later (Debian 11, Ubuntu 20.04, the Steam runtime "sniper"); the dev build is unchanged.

```sh
port/deps/sysroot.sh                                       # build/sysroot/debian11-i386 (Docker; 80 MB)
BH_DEPS=build/deps-rel BH_SYSROOT=build/sysroot/debian11-i386 port/deps/build.sh
cmake -S . -B build-linux-rel -G Ninja --toolchain cmake/clang-linux-i686-release.cmake
ninja -C build-linux-rel -j2
port/package/package.sh --release                          # build/package-rel/
```

**The x86_64 package** (easy1) is the same source built for x86_64 (docs/64bit.md: the 64-bit build plays the
reference replays `IDENTICAL`), against Debian 11's amd64 sysroot, with only 64-bit libraries in it, so a system
needs no 32-bit libraries for it:

```sh
port/deps/sysroot.sh --arch amd64                          # build/sysroot/debian11-amd64 (79 MB)
BH_ARCH=x86_64 BH_DEPS=build/deps64-rel BH_SYSROOT=build/sysroot/debian11-amd64 port/deps/build.sh
cmake -S . -B build-linux64-rel -G Ninja --toolchain cmake/clang-linux-x86_64-release.cmake
ninja -C build-linux64-rel -j2
port/package/package.sh --release --arch x86_64            # build/package-rel/bionicle-heroes-linux-x86_64/
```

The toolchain file sets `BH_TRY_X86_64` for its own build (the dev build's x86_64 attempt stays opt-in), build.sh
writes x86_64-linux-gnu-clang(++) with `/lib64/ld-linux-x86-64.so.2`, and package.sh `--arch x86_64` takes
build-linux64-rel and build/deps64-rel and sets that loader. sysroot.sh's lists are pinned in the tree
(port/deps/sysroot-i386.txt, sysroot-amd64.txt: package, version, architecture, .deb sha256); a sysroot whose
PACKAGES.txt differs is refused. The x86_64 package is 16 MB (4.7 MB as .tar.xz), its highest GLIBC_ 2.30, as
i686's.

**From a disc image** (easy1): the launcher takes the PC disc's image as well as a game folder
(`bionicle-heroes /path/to/disc.iso`). The package's install-disc.py (Python's standard library only) reads the
image (an .iso with 2048-byte sectors, a raw MODE1/2352 .bin or its .cue, or a .zip holding one), its ISO 9660
file system (the disc's 8.3 names), the installer's database (BIONICLE.MSI: its File, Component, Directory, Media
and MsiFileHash tables) and Main.cab (MSZIP, inflated with zlib and the 32 KB window carried between blocks), and
writes what the port reads where an install puts it, into `$XDG_DATA_HOME/bionicle-heroes/game` (BH_GAME_DIR from
then on): bionicle.dat, Audio/*.ogg (170; the port decodes them itself, so the installer's conversion to .wgt is
not needed), Movies/*.bik (4) and nuconfig.txt (the same file in every language's folder), 176 files, 1,030 MB,
each checked against the File table's size and MsiFileHash's MD5. Nothing else is taken: no program, no DLL,
nothing of the copy protection. It writes DEST.partial and renames it when complete, and checks the free space
first. Tested on the "No DRM" .iso (3.8 s here) and on a MODE1/2352 .bin, its .cue and a .zip of each made from
it (no other image of the disc was at hand): the same 176 files, byte for byte those of the main tree's
orig/game; and through the launcher in clean containers (the table below).

- **Sysroot** (port/deps/sysroot.sh): 25 Debian 11 packages, i386, from deb.debian.org's bullseye suite (11.11)
  through `apt-get download` in a debian:bullseye container pinned by digest, unpacked into
  build/sysroot/debian11-i386 with absolute symlinks made relative, their versions and .deb hashes in its
  PACKAGES.txt: libc6 and libc6-dev 2.31-13+deb11u11, linux-libc-dev 5.10.223, GCC 10.2.1-6's libgcc-10-dev,
  libstdc++-10-dev, libgcc-s1 and libstdc++6, and libX11 1.7.2, libXext, libXi 1.7.10, libXfixes, libxcb, libXau,
  libXdmcp with their headers. 16 MB downloaded, nothing in the store. (bullseye-security's files are gone from
  deb.debian.org since its LTS ended; they are on archive.debian.org, which port/package/distrotest.sh uses.)
- **Compilers**: with `BH_SYSROOT`, port/deps/build.sh writes build/deps-rel/bin/i686-linux-gnu-clang and
  -clang++, the dev shell's clang 21 and lld (taken from its own wrappers) with `--target=i686-linux-gnu
  --sysroot=...` instead of the store's glibc, and puts them first on PATH for every step; the release
  toolchain file points CMake at them and at build/deps-rel (`BH_DEPS_DIR`, which cmake/linux.cmake now takes
  its library prefixes from; the dev default stays build/deps). They add `-static-libgcc` (and
  `-static-libstdc++` for C++), `-Wl,--exclude-libs,ALL`, `-Wl,--build-id`, `/lib/ld-linux.so.2` as the loader
  and `-ffile-prefix-map` for the tree and the sysroot (no path of the build machine in the binaries or the
  debug information; llvm-symbolizer shows the game's files as build-linux-rel/src/...). FFmpeg is configured
  with `--prefix=/ffmpeg` and installed through `DESTDIR`, since libavutil keeps its configure line.
- **The C++ runtime is linked statically**, into the exe and libdxvk_d3d9.so.0 (GCC 10's libstdc++.a and
  libgcc_eh.a; DXVK 3.2.1 needs only C++17 and builds against GCC 10's headers unchanged), and the package ships
  no libstdc++.so.6 or libgcc_s.so.1. A bundled libstdc++ older than the system's would be the one the process
  loads (same soname, our run path), and the system's Mesa needs the system's: lavapipe, radv and the others link
  LLVM, which wants GLIBCXX_3.4.30 and later on current distributions. `--exclude-libs` keeps the static copies'
  symbols out of the libraries' dynamic tables (DXVK exports its 14 API functions only).
- **SDL3** takes the sysroot's X11 headers and libraries (for the sonames it dlopens); the audio headers stay
  nix/linux-deps.nix's, since SDL3 wants PipeWire 0.3.44 and Debian 11 has 0.3.19 (all three backends are
  dlopened, so the headers' version doesn't bind the system's).
- **One source fix**, behind no seam since it is the Linux build's header: nudebug_pc.cpp calls `_exit`, which
  cl's `<stdlib.h>` declares and glibc's `<unistd.h>` does; glibc 2.34 and later's `<signal.h>` includes
  `<unistd.h>` (bits/sigstksz.h) and 2.31's doesn't, so port/include/bh-linux.h declares it as glibc does. The
  MSVC build never reads bh-linux.h (exact 6282 -> 6282).
- **libm**: the release build binds the GLIBC_2.0 versions of sqrtf, atan2f and log10f (the dev build 2.43's) and
  exp, exp2, log, log2 and pow at GLIBC_2.29 as before; glibc keeps the old versions as compatibility symbols, so
  on a newer system the release build still calls them. sqrtf is correctly rounded either way; atan2f and log10f
  may differ in the last bit between the two builds, which matters only for comparisons between them (replays).

What each shipped ELF needs (package.sh writes it to OUT.glibc.txt and fails `--release` above GLIBC_2.31 or on
any libstdc++/libgcc_s dependency):

| File | release: highest GLIBC_ | dev build (for comparison) |
|---|---|---|
| bionicle | 2.29 (exp, log, pow...) | 2.43, GLIBCXX_3.4, libstdc++.so.6, libgcc_s.so.1 |
| libSDL3.so.0 | 2.29 | 2.43 |
| libdxvk_d3d9.so.0 | 2.27 | 2.38, GLIBCXX_3.4.32 |
| libavformat.so.63, libavcodec.so.63, libavutil.so.61 | 2.7, 2.27, 2.29 | 2.33, 2.34, 2.44 |
| libvkd3d-shader.so.1 | 2.30 (gettid) | 2.43 |
| libstdc++.so.6, libgcc_s.so.1 | not shipped | 2.38, 2.35 (GCC 16.2.0's) |

**Stripped package.** package.sh (both modes) strips every shipped ELF (`llvm-objcopy --strip-all`) after
copying its debug information to OUT.debug/ beside the package (`--only-keep-debug`; OUT.debug/bionicle.debug,
OUT.debug/lib/*.debug, and .build-id/xx/rest.debug links for the files with a build ID, all of the release
build's) and naming it in the file (`--add-gnu-debuglink`). `llvm-symbolizer --obj=OUT.debug/bionicle.debug
ADDRESS` turns the crash report's exe addresses (port/shim/log.c) into lines, as does `llvm-symbolizer
--debug-file-directory=OUT.debug --obj=OUT/bionicle ADDRESS` by build ID.

| Package | folder before | after | .tar.xz before | after | OUT.debug |
|---|---|---|---|---|---|
| dev build (as linux7's) | 31 MB | 19 MB | 9.5 MB | 5.5 MB | 13 MB |
| release build | 29 MB | 17 MB | 9.0 MB | 4.9 MB | 13 MB |

**On other distributions** (port/package/distrotest.sh, docs/running.md): the release package in Docker, no
network, each distribution's official image with only libc6, libvulkan1, mesa-vulkan-drivers, libx11-6, libxext6
and libxi6 (i386) and what apt brought with them, a private Xvfb (the store's, mounted read only, as xdotool and
xwd), the main tree's run/game read only, a scratch HOME, the package's own launcher. Screenshots and logs in the
unit's build/scratch/rel1/dist/.

| Distribution | glibc | Mesa (lavapipe) | Result |
|---|---|---|---|
| Debian 11 | 2.31 | 20.3.5 (LLVM 11) | every library resolves (`ld-linux.so.2 --list`: lib/ and the system's libc, libm, libpthread, libdl), the launcher seeds nuconfig.txt, the window opens; DXVK skips llvmpipe ("does not support Vulkan 1.3") and the game aborts |
| Debian 12 | 2.36 | 22.3.6 (LLVM 15) | the same, DXVK skips llvmpipe for want of `shaderSampledImageArrayDynamicIndexing` |
| Debian 13 | 2.41 | 25.0.7 (LLVM 19) | logo and intro movies, title, main menu, Load Game with the Windows save (below), the hub |
| Ubuntu 24.04 | 2.39 | 25.2.8 (LLVM 20) | logo and intro movies, title, main menu, New Game, the save screen's Escape and Yes, the hub |

What each had to provide, i386 (`/pkgs.txt` in each image): Debian 11, 34 packages: libc6 2.31-13+deb11u14,
libvulkan1 1.2.162, mesa-vulkan-drivers, libllvm11, libstdc++6 10.2.1 and libgcc-s1 (for Mesa), libx11-6 1.7.2,
libx11-xcb1, libxext6, libxi6, libxcb1 and libxcb-dri3/present/randr/sync, libxshmfence1, libxau6, libxdmcp6,
libdrm2, libdrm-amdgpu1, libwayland-client0, libelf1, libexpat1, libffi7, libz3-4, libzstd1, zlib1g, libedit2,
libtinfo6, libbsd0, libmd0, libatomic1, libcrypt1, gcc-10-base. Debian 12, 38: the same set with libllvm15,
libicu72, libxml2, liblzma5, libxcb-shm0 and libxcb-xfixes0. Debian 13, 37, and Ubuntu 24.04, 37: as Debian 12
with libllvm19/libllvm20, libelf1t64, libicu74 (Ubuntu). Of these the package itself needs only libc6 (libc, libm,
libpthread, libdl, the loader) and, loaded at run time, libvulkan1, libX11, libXext and libXi; the rest are Mesa's.

So the glibc floor holds (Debian 11 loads and runs everything up to the Vulkan device), but **no distribution
with glibc 2.31 ships a Vulkan driver DXVK 3.2 accepts**: Debian 11 has Mesa 20.3, Ubuntu 20.04 Mesa 21.2.6
(focal-updates, checked with apt-cache, not run), and neither has a newer Mesa in an official archive (Debian 11
has no backport). On such systems only NVIDIA's driver (or a newer Mesa from elsewhere) runs it; inside Steam's
sniper runtime the host's driver is used. Debian 12's lavapipe is also refused (its radv and anv, with real
hardware, were not tried). openSUSE Leap 15.6 was looked at for a glibc 2.31 system with a newer Mesa: it has
glibc 2.38 and no 32-bit lavapipe. Without a usable driver DXVK throws out of `Direct3DCreate9` and the game
aborts with no message of its own; the launcher now prints one when DXVK's log says so.

**Both packages on other distributions** (easy1): the container-built packages (4.6), i686 and x86_64, in
distrotest.sh's containers as above, now also Fedora 45 (fedora:45, pinned by digest, dnf) and an x86_64 variant
of each image (DIST-x86_64: the 64-bit libraries only, no i386 architecture); every image also has python3, for
the launcher's install from a disc image. Each run is the launcher's own, driven from the title to the hub with a
screenshot before each key (smoke.py's screen recognition on the game's 640x480 window; Escape on the save
screen, Up for Yes, Return): the movies, title, main menu, New Game, the save screen's Escape, Yes, the hub.

| Distribution | glibc | Mesa (lavapipe) | i686 package | x86_64 package |
|---|---|---|---|---|
| Debian 12 | 2.36 | 22.3.6 | refused (`shaderSampledImageArrayDynamicIndexing`), the launcher says "no usable 32-bit Vulkan 1.3 driver" | the same, "64-bit" |
| Debian 13 | 2.41 | 25.0.7 | the hub | the hub (Jaller dark grey: below) |
| Ubuntu 24.04 | 2.39 | 25.2.8 | the hub, installed from the "No DRM" .iso by the launcher (176 files) | the hub |
| Fedora 45 | 2.44 | 26.3.2 | the hub | the hub, installed from the "No DRM" .iso by the launcher |

What Fedora 45 needed for the i686 package: glibc.i686, vulkan-loader.i686, mesa-vulkan-drivers.i686 (26.3.2),
libX11.i686, libXext.i686, libXi.i686 and what dnf brought with them, 30 i686 packages; for the x86_64 package the
same without .i686 (on Debian and Ubuntu: libc6, libvulkan1, mesa-vulkan-drivers, libx11-6, libxext6, libxi6).
The Nix-built x86_64 package (build/package-rel/bionicle-heroes-linux-x86_64, 4.5's commands through `tools/bh
package --arch x86_64 --via nix`) the same way: the hub on Debian 13 and on Fedora 45.

**Jaller is dark grey in the x86_64 packages**, where i686 draws him red: in every x86_64 run above (both
packages, Nix-built and container-built), and as the x86_64 dev build draws him in its smoke runs (the hub's
checkpoint 02 of 2026-12-28, beside the reference); the smoke route's checks pass it. It is the x86_64 build's,
not the release build's; not looked into here.

**The whole smoke route on the release build**: tools/smoke_linux.py passes 18/18 with the release exe on this
machine (a copy given the store's loader with patchelf, its libraries build/deps-rel through its run path, the
store's lavapipe, as playgame runs the dev build: build/scratch/rel1/relrun/bin/bionicle beside a build/deps link
to build/deps-rel, since smoke_linux.py takes no --deps), as the dev build does; colour distances 0.002-0.051.

**A save written by the original on Windows** (Wine, "Completed 0%": the main tree's
build/scratch/route1/old-save/savegame_0, copied) loads on Linux: on Debian 13 in the container above, copied
into the scratch HOME's `.local/share/EIDOS/BIONICLE Heroes/`, Load Game shows slot 1 as "Completed: 0%", Confirm
Load (Up selects Yes) loads it, "Autosave will now use Game 1", OK, and the hub; the save's files were unchanged
afterwards. savegame.bin is a field stream (1.6, 2.7), so no layout differs. The other way, a Linux save on the
original under Wine, needs a save in the Wine prefix's save folder, which must hold only nuconfig.txt: it would
take a prefix of its own (WINEPREFIX in a scratch folder, the original installed or run/game copied into it,
the Linux savegame_0 copied into its `AppData/Local/EIDOS/BIONICLE Heroes/`), under the game lock; not done.

### 4.6 Without Nix: the container build (easy1)

A player builds the release package without Nix: `tools/bh package [--arch x86_64]` (README, "Without Nix")
builds a container image from port/container/Containerfile once (Podman or Docker) and runs
port/container/release.sh in it, the clone mounted at /src and build-release/ at /out, without network, as the
caller's user. release.sh runs the same scripts as 4.5 (`build.sh`, the release toolchain file, `package.sh
--release`) into build-release/: deps-ARCH, cmake-ARCH, package/bionicle-heroes-linux-ARCH (and .tar.xz, .debug).
`tools/bh build linux` stops before the package; `tools/bh setup DISC` runs tools/extract_orig.py (in the image if
the system lacks 7z, msiextract or unar); `tools/bh doctor` says what each way of building needs and lacks, with
the package names of Debian and Ubuntu, Fedora and Arch. With Nix installed bh uses the dev shell (4.5's
commands); with neither Nix nor a container engine it runs release.sh with the system's own tools, best effort.

**The image** (2.2 GB on disk; its package list in /opt/bh/PACKAGES.txt):

- debian:trixie, pinned by digest, its packages from snapshot.debian.org at the image's own date (20261218T000000Z)
  through the apt sources and `Check-Valid-Until: no`, so every version is fixed: **clang, lld and LLVM 21.1.8**
  (`1:21.1.8-3~bpo13+2`, trixie-backports), cmake 3.31.6, ninja 1.12.1, meson 1.7.0, glslang 15.1.0, pkg-config,
  bison, flex, perl with JSON (FFmpeg and vkd3d's build), widl (mingw-w64-tools; Wine 9.8's), patchelf 0.18.0,
  binutils, Python 3.13 (tools/blobs.py, extract_orig.py), 7-Zip, msitools and unar (extract_orig.py's), and the
  ALSA, PulseAudio and PipeWire headers SDL3 is built against (1.2.14, 17.0, 1.4.2).
- The sysroots (4.5), from a debian:bullseye stage pinned by digest (`sysroot.sh --download`; bullseye is frozen
  at 11.11), checked against the pinned lists when they are unpacked into /opt/bh/sysroot.
- The libraries' sources (`build.sh src`): DXVK and vkd3d cloned at build.sh's tags and checked at its commits
  (as for the dev build), SDL3 3.4.16 and FFmpeg 9.0.1 from their upstream release tarballs (GitHub's release
  asset, ffmpeg.org) checked by sha256: the versions nixpkgs pins in flake.lock. Compared with the store's
  sources (`diff -r`): the same files but for the tarballs' generated ones (SDL's SDL_revision.h and
  REVISION.txt, FFmpeg's VERSION) and the git files (.github, .gitignore) the store's copy has.
- `build.sh nonix` makes D/nix as the dev build's nix build would (D/nix/TOOL/bin links to the system's
  meson, glslang, pkg-config, bison, flex and perl; sdl3-src and ffmpeg-src; the audio headers and their .pc
  files), so the rest of build.sh is unchanged.

**Why clang 21.1.8 from Debian:** the dev shell's is clang 21.1.8 (nixpkgs' llvmPackages_21), and the same
release from an official source with signed archive metadata and a fixed date (snapshot.debian.org) keeps the
container's output closest to the Nix build's; trixie's own clang is 19, and apt.llvm.org's packages aren't kept
by snapshot.debian.org. **It is not the same compiler** (accepted, 2026-12-29: decisions.md): Debian's build of
LLVM (its patches and options) isn't nixpkgs', and 6 of the game's 592 i686 objects differ in code from the Nix
release build's (creature.cpp, GuiGame.cpp, pickup.cpp, main.cpp's MainProcessFrame, debris.c's
DebFreeChunksInstantly: the same instructions in another order or another choice, `setne`/`sete`, `cmovne`), and
replay.c by its compiler string; on x86_64, 7 of 592 (the same five and ContactBoxBox.cpp, and replay.c's string)
against the Nix x86_64 release build's. libavutil's code is the same, SDL3 differs by the
audio headers and SDL_REVISION, DXVK and vkd3d by the container's paths in their strings (/opt/bh/src, /out).
The three reference replays play `IDENTICAL` on the container's i686 exe (hub1 9,142 frames, pad1 5,859, whub2
21,870) and on its x86_64 exe (the same three, the same counts), and tools/smoke_linux.py passes 18 of 18 on the
i686 exe (colour distances 0.004-0.060), so the difference doesn't show in play. (Both run as 4.5's release exe
was: a copy given the store's loader with patchelf and the package's lib/ as its run path.)

**Measured** (two jobs, with four other builds running): the image from scratch 2 min 35 s with the base
images already pulled, about 0.4 GB downloaded (the two base images about 100 MB, trixie's packages 238 MB, the
sysroots' .debs and indexes about 50 MB, the sources 37 MB); then `tools/bh package` on a fresh clone 3 min 46 s
for i686 and as long for x86_64 (most of it the four libraries), about 6.5 minutes from nothing to the
first package. **It reproduces:** the two builds of each package (the working tree's and the fresh clone's) are
the same, file for file, with the same .debug (the container's paths are the same each time); only the .tar.xz
differs, by the files' times. Through Nix (`tools/bh package --arch x86_64 --via nix`, which builds the x86_64
libraries too) 5 min 26 s; with the system's own tools (`--via native`, tried in a Debian 13 container with the
image's packages, the sysroot's .debs downloaded and checked by bh, the sources cloned and downloaded by build.sh)
3 min 54 s: a package of the same size and glibc table, not byte for byte the container's, since its build
paths differ and so does the layout (not played).

**Keeping it working:** everything the image takes is pinned, so it rots only where a source goes away or
changes: snapshot.debian.org and Debian's archive (bullseye moves to archive.debian.org one day: tools/bh's own
download of the .debs already falls back to it and to snapshot.debian.org, sysroot.sh's apt line would need the
same change), the two base images' digests (a registry that stops serving an old digest breaks the build: then
the pin moves to the tag's current one), GitHub, GitLab (WineHQ) and ffmpeg.org for the sources. A failed download
or a changed hash fails the build at once, which is the signal to move a pin.

**The check before each release** (by hand, 2026-12-29: decisions.md; nothing scheduled, not in
tools/verify_merge.py), about 20 minutes, in the dev shell on a machine with the game's data (run/game) for the
replays, as the game runs (headless, PLAYGAME_OWNER set):

```sh
C=build/scratch/NAME/clone; P=$C/build-release/package
git clone . $C && ln -s "$PWD/orig" $C/orig
(cd $C && tools/bh image --rebuild &&                      # every download again, no cache
    tools/bh package --via container && tools/bh package --via container --arch x86_64)
# each package's exe as the development tree runs it (as 4.5's relrun): a copy with the dev build's loader and the
# package's lib/ as its run path, beside a link to the dev libraries (playgame takes build/deps, or build/deps64
# for an exe in a folder named build-linux64; build-linux and build-linux64 must be built, for their loaders)
R=build/scratch/NAME/r32; mkdir -p $R/bin $R/build; ln -sfn "$PWD/build/deps" $R/build/deps
cp $P/bionicle-heroes-linux-i686/bionicle $R/bin/ && chmod u+w $R/bin/bionicle
patchelf --set-interpreter "$(patchelf --print-interpreter build-linux/bionicle)" \
    --set-rpath "$PWD/$P/bionicle-heroes-linux-i686/lib" $R/bin/bionicle
tools/replay.py play --linux --run --exe $R/bin/bionicle --work $R/work tests/replays/hub1.bhr.xz
R=build/scratch/NAME/r64; mkdir -p $R/build-linux64 $R/build; ln -sfn "$PWD/build/deps64" $R/build/deps64
cp $P/bionicle-heroes-linux-x86_64/bionicle $R/build-linux64/ && chmod u+w $R/build-linux64/bionicle
patchelf --set-interpreter "$(patchelf --print-interpreter build-linux64/bionicle)" \
    --set-rpath "$PWD/$P/bionicle-heroes-linux-x86_64/lib" $R/build-linux64/bionicle
tools/replay.py play --linux --run --exe $R/build-linux64/bionicle --work $R/work tests/replays/hub1.bhr.xz
```

Each replay must end `IDENTICAL`; add `--host-network` to the bh commands where the engine's network has no DNS
(below). Remove the images afterwards (`tools/bh image --remove`). Run as written for i686 on 2026-12-29 (with
`--host-network`, the image just rebuilt): the package in 3 min 37 s, the same files and .debug as the first
image's, and hub1 `IDENTICAL` on its exe.

**The host's network, opt-in** (2026-12-29: decisions.md): the image builds on the engine's default network.
Where that network has no DNS (the image build stops at the sysroot step with "Temporary failure resolving
'deb.debian.org'" and "Unable to locate package"; bh then suggests the flag), `tools/bh image --host-network` (or
`--host-network` on setup, build or package, or BH_HOST_NETWORK=1 in the environment) builds it on the host's
network; port/deps/sysroot.sh's download container and port/package/distrotest.sh's image build take
BH_HOST_NETWORK=1 the same way. `tools/bh image --dry-run` prints the engine's command line without running it.
The build itself always runs with `--network none`. Tested both ways on a machine whose default network has no DNS:
the image build without the flag fails as described, and with it builds (the same image).

## 5. Testing on Linux

### 5.1 Headless

- Xvfb plus Mesa's lavapipe (Vulkan, software) for DXVK: `VK_DRIVER_FILES` (or `VK_ICD_FILENAMES`) pointing
  at `lvp_icd.i686.json` from `pkgsi686Linux.mesa`; no GPU needed, as the smoke test uses llvmpipe today.
- The port starts windowed in tests (a `BH_WINDOWED` variable or the config's video mode): Xvfb can't change
  modes, which is why rungame needs a Wine virtual desktop today.
- The game pauses while `pc_app_active` is 0 (nuapi.c:58): the event pump treats an Xvfb window as focused,
  or a test variable forces it.
- Input by script: a `BH_INPUT_SCRIPT` file of timed key and pad events fed into the DirectInput/XInput
  shims, the port's equivalent of xdotool in rungame.

Mesa 26.3's feature list has lavapipe complete for Vulkan 1.4, including every extension DXVK 3 requires,
and llvmpipe at OpenGL 4.6. DXVK picks a CPU device when no GPU is present. Mesa's own CI replays D3D9
traces through DXVK on lavapipe and compares image checksums: the precedent for 5.3. Not found: reports of
DXVK native (rather than DXVK under Wine) on lavapipe under Xvfb. The port sets `DXVK_WSI_DRIVER=SDL3`
itself before `Direct3DCreate9`.

### 5.2 Screenshots

In-process rather than `xwd`: at `Present`, every N frames or at scripted frames, `GetRenderTargetData` of
the back buffer into a system-memory surface, written as PNG. The same code runs in every clang build (Windows
native and portable too), so screenshots compare across builds without window-system differences.

### 5.3 Comparing against Windows

One variable at a time, all on one machine:

1. **The original as reference:** Bionicle.exe under Wine with DXVK's Windows `d3d9.dll` on lavapipe (instead
   of WineD3D on llvmpipe) gives reference frames from the same rasterizer the Linux build will use.
2. **Windows native clang build** under the same Wine + DXVK: the compiler's effect alone.
3. **Windows portable flavour**, one switch at a time (`BH_AUDIO`, `BH_FMV`, `BH_PLATFORM`, `BH_D3DX`): each
   shim's effect alone.
4. **Linux build** on lavapipe: the Linux toolchain and ABI's effect alone, against 3 with everything
   switched.

Between 3 and 4 the pixels should match exactly (same DXVK, same lavapipe, same shader bytecode); between 1
and 2 they match where the clang build's floats do (docs/clang.md). The **replay harness** (docs/replay.md,
built by replay1: the keyboard and the mouse recorded at their device reads, a fixed step at `NuFrameEnd`,
`multithreaded = 0`, a per-frame state line) runs in 2-4 and reports the first frame whose state differs; the
original (1) could be replayed through the hook DLL hooking the same functions (not built). tools/smoke.py's checkpoints carry over with a
`--linux` runner.

### 5.4 Component checks

- **Shaders:** log every `D3DXCompileShader` source; compile with vkd3d-shader and with the real
  `d3dx9_30.dll` under Wine; compare constant tables exactly and outputs on lavapipe by rendering a test quad
  per shader (2.2 (c)).
- **Effects:** load the 6 binary effects and the faceon text in bhdx9, in Wine's d3dx9 and in the real
  `d3dx9_30.dll` under Wine; compare parameter lists, technique and pass state assignments, and preshader
  results for sampled inputs.
- **Textures:** every DDS in `bionicle.dat` through bhdx9 and the real `d3dx9_30.dll` (under Wine), comparing
  the generated mip levels (decoded) within a tolerance.
- **Audio:** the mixer's offline mode writes the mix of a scripted sequence (one-shots, loops, pitch, pan
  sweeps, a stream) to WAV; the same sequence through the DirectSound shim on Windows and through real
  DirectSound (Wine's, and Windows when available) gives the pan law and volume curve to match. L3 did the
  shim's half offline (2.4's dstest) and the game's half from recordings: `SDL_AUDIO_DRIVER=disk` (run.sh's
  default) writes the device's float stream to `audio.raw` in real time, and a music stream can be found in
  it sample for sample (build/scratch/linux5/tools/streamfind.c: the side channel, L - R, where the centred
  effects cancel, correlated against the `.wgt`), the rest by subtracting it (residual.py).
- **Movies:** frame N of each movie from FFmpeg vs `binkw32.dll` under Wine, compared as images (colour
  conversion), and the audio track sync.
- **Input:** a table test that every `DIK_*` the default and saved mappings use has an SDL scan code:
  tools/diktable.py (L5, 1.17), with `--mappings FILE` and `--nuconfig FILE` for a user's files.

## 6. 64-bit later

Not designed here; what the choices above do to it:

- **Helps:** SDL3, DXVK, vkd3d-shader and FFmpeg are 64-bit first; bhdx9 is ours to keep 64-bit clean.
  The shims' Win32 types are fixed-size: port/include/windows.h defined `DWORD`, `ULONG`, `LONG` and
  `HRESULT` as `long`/`unsigned long`, 4 bytes on i686 but 8 under LP64; since s64a they are `int`-based
  (docs/64bit.md 3.4).
- **The game's own blockers, unchanged by this plan:** data files loaded in place with 32-bit offsets fixed up
  into pointer fields (about 20 routines: `ANI_FixUpAddrs` (nuanimv3.c), `NuAnimData2Fixup` (nuanim.c),
  `NuGHGFixup`/`NuGHGFixupGobj` (nuhgobj.c), `NuGCutSceneFixUp` and its trigger, rigid and locator systems
  (gcutscn.c), `FixUpCreatureData` (creaturedata.cpp), `charbaseRelocateCharDef` (charbase.cpp),
  `charvfxFixup`, `charsfxFixup`, `charptlFixup`, `FixupVFX` (download.cpp), `FixUpAnims` (GenWeapon.cpp),
  `MemStateFixUpWeapon` (profile.cpp), and the loaders' inline `base + offset` in nugscn.c); raw-offset
  field accesses (4.3); `__asm` in 22 files; `unsigned int` sizes in `operator new`; 8 `long`s in headers.
  Saves are not one: they are a field stream (1.6); `Mappings.dat` is a raw struct of chars and ints.
- **Hurts slightly:** decision 9 (b) ties the i686 layout to cl's rules; on x86-64, SysV already aligns 8-byte
  types to 8, so the flags go away and the pointer-size problem replaces them.
- **The 64-bit attempt** (s64g): cmake/clang-linux-x86_64.cmake with `-DBH_TRY_X86_64=ON` configures and
  compiles the same tree for x86_64; where it stops is in docs/64bit.md (5, step 6d).
- **macOS:** the shims, the mixer, bhdx9's loaders and SDL3 carry over; rendering needs (b) as a second
  backend (2.1); ARM64 also needs the `__asm` blocks in C and 64-bit.

## 7. Staging

Sizes: S = a worker session (about 2 hours), M = about a day, L = several days. The units assume M4's exe
boots and M5's clang-cl exe at least starts; L0-L2 can begin before M5 plays.

**L0: it links (S-M each).**
1. Toolchain and nix: `cmake/clang-linux-i686.cmake`, a `linux32` dev shell, `cmakegen.py`'s GNU flag column.
2. `port/include`: the Windows, DirectSound, DirectInput, XInput and Bink declarations the game uses, from
   the inventory (1.1, winapi-by-area.txt); layout asserts against cl's sizes.
3. The compiler items: `alternatename` stand-ins, cpuid.cpp's `__try` seam, the inline keeper, the two
   Itanium layout checks; `-malign-double -mms-bitfields` split by target.
4. Every shim as a stub that logs and fails. **Done when:** all 548 TUs compile for i686 Linux, the exe
   links, starts, logs its way to `PCInitGraphicsCaps` and exits on the missing device.

**L0 as done (linux2, 2026-12-23).** All 544 TUs that `build.sources()` yields today compile (548 was
clang1's count), and `build-linux/bionicle` links. Run with no display (`env -u DISPLAY -u WAYLAND_DISPLAY`,
current directory a scratch folder, `BH_GAME_DIR` the game's folder, `BH_USER_DIR` the "application data"
folder), it gets through `WinMain`, the CPU and OS probes, the WMI GPU query (`CoCreateInstance` fails), the
critical sections, `bionicle.dat` (opened from the game folder), the registry language (not found),
`nuconfig.txt` (the user folder's is missing, so the game folder's is read), the window class, the window and
the single-instance mutex, into `PCInitGraphicsCaps`. There `Direct3DCreate9` returns NULL and
`PCGraphicsFatalDiagnostic` shows "Failed to initialize DirectX" and raises SIGABRT, as the original does.
27 stubbed functions are called, 47 calls in all, plus 7 `fopen`s. Each one logs (`bh-stub:`, the first 16 calls of each, set by
`BH_STUB_LOG_LIMIT`), and the counts are printed at exit or abort. Files go through `bh_fopen`
(port/shim/path.c): `\` becomes `/`, a drive letter is dropped, names match case-insensitively, reads fall
back to `BH_GAME_DIR`, and writes are refused inside it. What L1 needs first: a real `CreateFileA`/`ReadFile`
(NuFile's other path), `CreateDirectoryA`, threads and events (`CreateThread` returns NULL in L0: nothing
asks for one before the device), then the window and the device (5, 6).

**L1: the first picture (M each).** The smallest visible milestone: an SDL window and the first intro movie.
5. `port/sdl`: entry point, window (`pc_hwnd` = the `SDL_Window *`), event pump; kernel32 shim for real
   (files and `bh_path_native`, threads, events, critical sections, time, `Sleep`).
6. DXVK native linked; `Direct3DCreate9` and device creation windowed on lavapipe under Xvfb.
7. Bink on FFmpeg, video only (no audio yet).
8. bhdx9's trivial parts (matrices, buffer, font stub), `D3DXCreateEffect` failing cleanly
   (`PCEFFECT::Begin` checks for a NULL effect, d3dCalls.cpp:2052) and `D3DXCompileShader` failing with an
   error buffer (the caller reads `errors` unconditionally, nushaderobject_pc.cpp:221). **Done when:** the
   Eidos/TT logo movie plays in a window on Linux and an in-process screenshot shows it, then the game runs on
   until it needs an effect.

**L1 as done (linux3, 2026-12-23).** `port/deps/run.sh` (a private Xvfb, lavapipe) shows the Eidos/TT logo
movie playing in the game's window: SDL 3.4.16's X11 window, the D3D9 device from DXVK 3.2.1 native on
lavapipe (Mesa 26.2.3), the frames decoded by FFmpeg and drawn by the game's own movie player (`BinkTextures*`
into D3D textures, a quad per tile). Screenshots are taken from outside (`xwd` on the Xvfb root), not in
process. Then the game runs on, as planned, until it needs an effect: after the movies `MainLevelLoop` draws
the first frame and `PCRndrBloom` (nurndritem.cpp:937) calls `SetTechnique` on `pc_effects[8].effect`, which
is NULL because `D3DXCreateEffect` fails (L2, 9). What it took:
- kernel32 for real (port/shim/sync.c, file.c, kernel32.c): `CreateThread` on detached pthreads (created
  suspended, `ResumeThread` starts them), events (manual and auto reset, named ones shared), `WaitFor*`
  with time-outs on one lock and a monotonic condition variable, critical sections as recursive mutexes,
  `Sleep`, `QueryPerformanceCounter` in microseconds, files on file descriptors through `bh_path_native`
  (`CreateFileA`/`ReadFile`/`WriteFile`/`SetFilePointer`/`CloseHandle`), `CreateDirectoryA`,
  `SHCreateDirectoryExA`, `GetFileAttributesA`, `MoveFileA`, `DeleteFileA`. Four threads run: the spot
  manager, the background loader (`BGWorkToDo`) and two sound workers.
- port/sdl: `main` (the C runtime's, `-Wl,--wrap=main`) does `WinMain`'s work and calls the game's `main`;
  `CreateGameWindow` makes an `SDL_WINDOW_VULKAN` window (`pc_hwnd` is the `SDL_Window *`, which DXVK's SDL3
  window system takes as the `HWND`); `PCProcessMessages` pumps SDL's events (focus, close, device changes).
  pcapi.cpp keeps its four functions behind `#ifdef _MSC_VER`. `BH_WINDOWED=1` asks for a window (the
  game's default is full screen); `BH_KEEP_ACTIVE=1` keeps it running without the focus (Xvfb has no window
  manager to give it). user32's window calls (`ShowWindow`, `MoveWindow`, `IsIconic`, `GetSystemMetrics`)
  go to SDL.
- DXVK native linked directly (`Direct3DCreate9` is its export). The device is created windowed at the
  game's 640x480 (B8G8R8A8, FIFO). DXVK sets the x87 control word to 24-bit precision and round to nearest
  on the creating thread unless `D3DCREATE_FPU_PRESERVE`, as d3d9.dll does (its `SetupFPU` has a GCC
  i386 path).
- bhdx9's trivial parts (port/bhdx9): the three matrix helpers, `ID3DXBuffer`, a font that draws nothing,
  an effect compiler whose `CompileEffect` returns `E_NOTIMPL` (as Wine's), `D3DXCompileShader` failing
  with an error buffer. `D3DXCreateEffect`, the effect pool and the texture loaders fail.
- Not planned for L1 but needed to get past start-up: a DirectInput 8 whose keyboard and mouse exist and
  report nothing (`NuKeyboardOwner::Setup` uses `DirectInput8Create`'s object unchecked), and a silent
  DirectSound 8 (port/shim/dsound.c: buffers keep their bytes, play on a clock, signal position
  notifications; `SoundVoiceManagerPC::Init` stops when `DirectSoundCreate8` fails, but the sample worker
  then calls `CreateSoundBuffer` on the NULL object, as the original would on a machine without sound).
- Bink on FFmpeg (port/bink/bink.c): `BinkOpen` through libavformat's Bink demuxer, frames through
  libavcodec's decoder, `BinkCopyToBufferRect` converting YUV 4:2:0 with BT.601's studio-range matrix (a
  guess, 8), frames timed by their own clock; no audio. The intro (`movies\Bionicle_IntroV3_PC_1109.bik`)
  isn't found: run/game has it only as `Movies/files_EFIGSD/...`, the path the game doesn't ask for.
- `-mno-implicit-float` on the game's files (1.13).
- The libraries are built into build/deps by `port/deps/build.sh` (4.2).

**L2: the title screen (L, M, M-L, M).**
9. bhdx9 effects: Wine's effect runtime and preshaders ported (L).
10. bhdx9 `D3DXCompileShader` + constant tables on vkd3d-shader, and the faceon effect compiler (M).
11. bhdx9 textures: Wine's DDS path, mip generation with DXT re-encoding, the power-of-two stretch (M-L).
12. DirectInput keyboard and mouse shim (M). **Done when:** loading screen and "Press any button", and a key
    press reaches the main menu.

**L2 as done (linux4, 2026-12-23).** Headless under `port/deps/run.sh` (with `BH_NUCONFIG` set to the Wine
prefix's nuconfig.txt, 1.14) and keys sent with xdotool to the private display, the Linux build plays the
Eidos/TT movie and the intro (both skippable with Return), the legal screen, the title's "Press any button"
over the flythrough, and the main menu (New Game, Load Game, Options, Extras, Quit), moves through it with the
arrow keys, and opens the save slot screen and its "Confirm Save?" prompt. The flythrough's camera matches
a real PC screenshot (of the main menu; kept in a local scratch folder, not in the tree) and the Wine references'
title and menu (build/smoke-ref/17-title.png, 18-main-menu.png) at other moments of the same path. What it
took:
- bhdx9's effects, constant tables and textures from Wine 11.0 (2.2's table): the six fx_2_0 effects the game
  embeds load in Wine's runtime (effects 4 and 6's preshaders through preshader.c), the faceon effect's text
  compiles (fx2.c around vkd3d-shader) where Wine's `CompileEffect` is a stub, the DDS loaders make D3DX's
  mip chains.
- `D3DXCompileShader` on vkd3d-shader 2.1 with Wine's d3dx9_30 options; `BHDX9_SHADER_LOG=DIR` keeps every
  source and vkd3d's messages. `BHDX9_DEBUG=1..3` turns on Wine's ERR/FIXME, WARN and TRACE lines.
- DirectInput's keyboard and mouse report SDL's events (port/shim/dinput.c): SDL scancodes to DIK codes, the
  mouse's motion and wheel summed until the next poll, a press shorter than a frame latched until the game
  reads it.
- The intro from `Movies/files_EFIGSD` (1.14).
Not done: no sound (L3); the font that draws nothing (the game's text is its own, the D3DX font is only for
debug output); volume textures (none in the game); shader model 1 on vkd3d-shader (1.14); faceon's rendering
not compared with Windows (the Wine references don't have it).

**L3: sound (M, M).**
13. The mixer and the DirectSound 8 shim (voices, 3D pan, notifications, offline mode).
14. Streams: `.wgt`, or `.ogg` through stb_vorbis; Bink audio into the mixer.

**L3 as done (linux5, 2026-12-23).** Everything the game plays goes through our mixer to SDL3's audio, and
headless runs record it with SDL's disk driver (`audio.raw` in the run folder; never a sound card). Heard in
the recordings (runs r2-r8 in build/scratch/linux5/run):
- the Eidos/TT movie's sound from its first frame (48 kHz, -10 to -16 dB RMS; 5759 of its samples decode past
  full scale and are clipped, as 16-bit output would), then the intro's English track (track 0 of 6) until
  Return skips it. Since frames follow the audio clock, the 1708-frame movie ends with 56.96 s of its 57.0 s
  of audio played; the wall clock says 57.5 s (the audio starts about 0.5 s after `BinkOpen`, while the
  first frames and packets decode).
- the title music (`Audio/_Music/Titles.wgt`) from the stream's `Play`: frame 0 of the file lands exactly at
  the block after the call (r7: 72.052 s in the recording, `BH_DSOUND_LOG`'s stamp), and 30 s of it (ten trips
  round the 3 s stream buffer, the worker refilling a quarter per notification) match the file sample for
  sample at gain 1.0000 with zero residual: no gap, skip or repeat. It fades in from -2063 mB over 3 s.
- the same from `Titles.ogg` in a game folder with only the .ogg files (r8, build/scratch/linux5/oggame:
  symlinks, Audio from orig/game): the residual against the installer's `.wgt` is 1e-5 RMS (the 1-LSB
  decoder rounding of 2.6).
- menu clicks: each arrow key that moves the main menu's selection plays a 4762-byte 22050 Hz sample
  0.2-0.5 s after the key (the game's input and frame latency under load), centred, 0.108 s long, peak 0.27
  above the music, starting at the block after its `Play` and stopping at its end.
- the save slot screen is silent by the game's own fade (1.15).
Changes: port/mixer (mixer.c/h, ogg.c/h, stb_vorbis.c), port/shim/dsound.c rewritten on the mixer,
port/shim/file.c (the `.ogg` fallback), port/bink/bink.c (sound, the audio clock), port/deps (SDL3 audio
backends; run.sh's disk-driver default), nix/linux-deps.nix (audio headers), cmake/linux.cmake. src/ untouched;
MSVC exact unchanged (6282).
Origins (L3):

| File | Origin | Notes |
|---|---|---|
| port/mixer/stb_vorbis.c | stb_vorbis v1.25, github.com/nothings/stb (master at 21866938dc82; the file last changed in 033efa1bcb75), unchanged | public domain or MIT, its notice at the end of the file kept |
| port/mixer/mixer.c, mixer.h | ours | the 3D pan law re-written after Wine 11.0's dlls/dsound/sound3d.c (LGPL-2.1+), no code copied; the windowed-sinc resampler (sound1) is the textbook method, its passband set against Wine's measured FIR (dlls/dsound/fir.h), no code copied |
| port/mixer/ogg.c, ogg.h, port/shim/dsound.c | ours | DirectSound 8's semantics after its documentation and Wine 11.0's dsound (cursor lead, notification and one-shot behaviour, DS8's buffer checks), no code copied |

Not done in L3: a capture of the original under Wine for comparison (the game lock was in use by other units'
runs and `tools/rungame` writes into the main tree's run/; the shim's law is Wine's, so the comparison would
mostly test the game's own levels); `NuSoundPlayPri`-style and in-level 3D sounds weren't heard (the runs
end at the menus); DirectSound's hardware-voice and `DSERR_BUFFERLOST` paths don't arise. (sound1 did the
capture and the in-level sounds: 1.18.)

**L4: playable (M each).**
15. XInput and DirectInput joysticks on SDL gamepads; `DIK` table test; hot plug.
16. User folder, saves, `nuconfig.txt`, `Mappings.dat`; the registry and COM "not available" paths.
17. smoke.py on the Linux exe (headless, scripted input, screenshots). **Done when:** the gameplay smoke
    route passes its checkpoints on Linux.

**L4 as done (linux6, 2026-12-23), item 17.** Under `tools/playgame start --linux` (docs/running.md) the
Linux build goes New Game, the save screen's Cancel, the prompt's Yes, the hub's load on the background
loader thread, and the hub: it walks, turns with the mouse, shoots, enters and leaves the shop, opens the
pause and options menus, quits to the title and the main menu. `tools/smoke_linux.py` plays tools/smoke.py's
route (all 142 steps) and judges it with `smoke.check()`: all 18 checkpoints pass against the 1024x768
references of the original under Wine (build/smoke-ref), in each of four runs (two before L3's sound came in,
one after, one more after clang2's pool layout). The colour check, report-only on main, is within its 0.2 at
every scene checkpoint it covers but 03-shop-door, which sits at the limit (0.184, 0.198, 0.208, 0.221 in
the four runs: the same door from another angle; 01 0.002-0.004, 04 0.15-0.16, 05 0.13-0.16, 06 0.16-0.19,
15 0.06-0.09).
01-level is the reference's picture; the later scenes are the same places a little apart (the route's holds
drift with the frame rate, as look1 found for the original itself: the hub runs at 17-37 frames a second
on lavapipe on a 12-core test machine, 45-63 under Wine), and their sky phase differs because the Linux route is paced faster
(42 s from 01 to 02, against about 66 s in a Wine run). The hub's day/night cycle runs at real time on
Linux (one period measured: 160 s, night blue-grey fog, dawn olive, day with the cyan sky between the
trees, sunset red-brown), the same phases as the original's. What it took:
- Three of the game's own constructs, undefined or MSVC-only, fixed behind `#ifndef _MSC_VER`: the member
  pointer copies (1.12), the `table[-128]` write (1.12), a reference in MS inline assembly (1.16).
- Input: DirectInput's absolute mouse axes and the exclusive mouse (1.16).
- Nothing in bhdx9, the render states, the timing or the loader thread: the hub's textures, effects and
  shaders load with no bhdx9 error, and L1's threads, events and file I/O carried the background load. The
  stubs the log names are all start-up ones (COM, the registry, XInput's absent pads).
- For the test runs: `BH_NO_SAVES` (1.16) and `BH_FPS_LOG=N` (the pump's rate every N seconds).
  playgame --linux never plays aloud: L3's mixer runs on SDL's dummy driver, or with `--sound` on its
  disk driver into the session folder's audio.raw.
Not done (items 15 and 16): joysticks and XInput pads on SDL gamepads, the DIK table test, hot plug; saves
and loads (never made here: test runs don't save), `Mappings.dat` written by the controls menu. Done in L5.

**Items 15 and 16 as done, with packaging (linux7, 2026-12-23).** 1.17 has what was found. SDL's relative
mouse through XInput2 (1.16); gamepads as XInput pads and other joysticks as DirectInput joysticks, hot plug,
on SDL's virtual joysticks (`tools/playgame pad`); tools/diktable.py; a save written and loaded in a
scratch XDG folder (`tools/playgame start --linux --saves DIR`), Mappings.dat from the controls menu; the
first run's nuconfig.txt seed; `SHGetFolderPathA` and the seed share `bh_user_folder`. tools/smoke_linux.py
passed all 142 steps and 18 checkpoints twice, with relative mode alone and with everything here
(03-shop-door's report-only colour 0.229 and 0.203). Packaging:
port/package/package.sh makes build/package/bionicle-heroes-linux-i686/ (31 MB) and its .tar.xz (9.5 MB):
the exe with the system loader and `$ORIGIN/lib`, lib/ with SDL3, DXVK's d3d9, FFmpeg's three libraries,
vkd3d-shader and the i686 libstdc++/libgcc_s, licenses/ with each library's licence and SOURCES.txt, the
launcher `bionicle-heroes` (the game folder as an argument, remembered in
`$XDG_CONFIG_HOME/bionicle-heroes/game-folder`; DXVK's cache and log in `$XDG_CACHE_HOME/bionicle-heroes`;
runs in `$XDG_STATE_HOME/bionicle-heroes`) and a README. All its libraries resolve from lib/ but glibc's
(`ld-linux.so.2 --list`). Before a release: the build needs glibc 2.44 (libm's new i386 symbol versions:
sqrtf, atan2f, fmod, cosh ...), newer than any distribution ships, so the release build wants an older
sysroot (the Steam runtime's, glibc 2.31) or a container; the package was not run on another distribution.

**Release preparation (rel1, 2026-12-24).** 4.5 has it all: a release build against Debian 11's glibc 2.31
(port/deps/sysroot.sh, `BH_SYSROOT` in port/deps/build.sh, cmake/clang-linux-i686-release.cmake, `package.sh
--release`), whose shipped ELFs need GLIBC_2.30 at most and no libstdc++ or libgcc_s (linked statically); the
package stripped, its debug information beside it (17 MB and 4.9 MB packed, from 29 MB and 9.0 MB); run in Docker
on Debian 11 and 12 (everything loads, but their Mesa has no Vulkan driver DXVK 3.2 accepts, nor does any
glibc 2.31 distribution's), Debian 13 and Ubuntu 24.04 (title, menus, the hub); a save the original wrote under
Wine loaded on Linux. docs/release.md is the package's licence inventory with the open questions for Chris. The
dev build is unchanged but for bh-linux.h's `_exit` declaration; tools/smoke_linux.py passed on it, 18/18, and on
the release exe (with the store's loader), 18/18.

**The licences without the clones (devex2, 2026-12-24).** package.sh took DXVK's and vkd3d's licence files from
port/deps/build.sh's clones in build/deps/src, so it failed late on a build/deps copied from another tree (which
leaves src/ behind). build.sh has a `licenses` step now (in its default list): the three files into
build/deps/licenses, copied from the clones, or without them downloaded alone at the pinned commits (about 30 KB
from GitHub's and WineHQ's GitLab's raw files) and checked against their SHA-256; package.sh reads licenses/
first, then src/, and when neither has them stops before writing anything, naming the command.

**L5: equivalence (M each).** 18. DXVK-on-Wine reference runs of the original (5.3, step 1). 19. The Windows
portable flavour and the per-subsystem A/B. 20. Shader and effect comparisons (5.4). 21. Replay comparison
Linux vs Windows once the replay harness exists (docs/replay.md: replay1 built it, 2026-12-24; the first
cross-build difference is there).

About 20 units: 4 at S-M for L0, 4 M for L1, two L-sized and two M for L2, then 2-4 M per later stage.

## 8. Not checked

- The layout asserts against cl's sizes (`port/test/layout.c`, 4.3) aren't written yet. L0's headers keep
  Windows' types and `WAVEFORMATEX`'s packing, and the source's own `typedef char` checks pass with
  `-malign-double -mms-bitfields`.
- Whether vkd3d-shader compiles every material permutation the game builds (only that Wine's d3dx9 runs the
  smoke route), and how close its bytecode is to Microsoft's.
- How much of Wine's effect.c the game's effects need (state assignment types, preshader opcodes): the
  binaries were only scanned for chunk names.
- Windows' own software 3D pan law for head-relative buffers (the port uses Wine's, 2.4), and Bink's YUV
  conversion matrix.
- The original reaching S3_Krekka_Intro under Wine (1.18: the code and the port say twice the speed), and
  the movie queue's resampling (still linear) against Wine's.
- D3DX's exact mip generation for DDS files without a full chain (filter, DXT re-encoding) and its
  non-power-of-two stretch: inferred from its documented defaults, to be compared (5.4).
- Whether Wine's d3dx9 renders the faceon effect (its effect compiler is mostly stubs): what the Wine smoke
  references show there.
- Whether `pkgsi686Linux.vkd3d` builds (not in the binary cache). (DXVK native does run on lavapipe under
  Xvfb: L1; SDL3 and DXVK were built locally, 4.2.)
- L1 ran the Linux exe through the Eidos/TT movie to the first frame's bloom. (L3: the streams' workers on
  the mixer's notifications play the title music sample-exact, 7.)
- Whether SDL3's public headers compile against the 2003 Platform SDK (the Windows portable flavour).
- The Windows portable flavour's DLL sources (prebuilt SDL3 and FFmpeg for Windows): not looked up.
- ~~What `GameSystem`'s own recorder (`RecActive`, gamesys.cpp) does, for the replay harness.~~ Not a replay on
  the PC: docs/replay.md.
- The release package rendering on a glibc 2.31 system (4.5: none ships a Vulkan driver DXVK 3.2 accepts; Debian 11
  and Ubuntu 20.04 would need NVIDIA's driver or a Mesa from outside their archives), on real GPUs (radv, anv,
  NVIDIA), with sound through PipeWire, PulseAudio or ALSA, and inside Steam's sniper runtime.
