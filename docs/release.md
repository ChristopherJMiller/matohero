# The Linux release package: what it holds and under which licences

Unit rel1 (2026-12-24) prepared the Linux build for a release, locally: nothing has been published. How the
release build is made and tested is docs/linux.md 4.5; this file is the licence inventory of the package it makes,
for Chris's licence review (he deferred that decision, 2026-12-23). It records facts and requirements; it decides
nothing, changes no licence and adds no notice. The open questions are at the end (6).

`port/package/package.sh --release` makes build/package-rel/bionicle-heroes-linux-i686/ and its .tar.xz (17 MB,
4.9 MB packed). The dev build's package (`package.sh` without `--release`) differs only in lib/ (2, last rows).

Since easy1 (2026-12-28): `package.sh --release --arch x86_64` makes bionicle-heroes-linux-x86_64/ (16 MB, 4.7 MB
packed), the same files built for x86_64 under the same licences; both packages also hold `install-disc.py`
(port/package/install-disc.py, the launcher's install from a disc image: ours, the repository's GPL-3.0, Python's
standard library only, nothing third-party). The container build (docs/linux.md 4.6) takes SDL3 3.4.16 and FFmpeg
9.0.1 from their upstream release tarballs instead of nixpkgs' copies: the same releases, the same files but for
generated version files (SDL_revision.h, REVISION.txt; FFmpeg's VERSION).

## 1. The files

| File | What it is | Licence | Source, version |
|---|---|---|---|
| `bionicle` (3.4 MB) | the game: the decompiled source (src/), the port layer (port/), linked with the libraries below | GPL-3.0 (the repository's LICENSE), with parts under other licences: 1.1 | this repository at the commit built; cmake/clang-linux-i686-release.cmake |
| `bionicle-heroes` | the launcher, a shell script (port/package/bionicle-heroes) | the repository's (GPL-3.0) | this repository |
| `README.txt` | port/package/README.txt | the repository's (GPL-3.0) | this repository |
| `lib/libSDL3.so.0` (3.2 MB) | SDL 3.4.16, window, input, audio | zlib, with bundled parts: 1.2 | nixpkgs' SDL3 source (flake.lock's nixpkgs b4fd65b1), built by port/deps/build.sh |
| `lib/libdxvk_d3d9.so.0` (7.3 MB) | DXVK 3.2.1 native, Direct3D 9 on Vulkan | zlib, with bundled parts: 1.3 | git tag v3.2.1, commit 83247ae03db7, with its submodules, and the port's patch port/deps/dxvk-pipeline-wait.patch (an added export; docs/linux.md 1.27) |
| `lib/libavformat.so.63`, `lib/libavcodec.so.63`, `lib/libavutil.so.61` (1.5 MB) | FFmpeg 9.0.1, the Bink demuxer and decoders only | LGPL-2.1-or-later (configure: "LGPL version 2.1 or later"; no `--enable-gpl`, `--enable-nonfree` or `--enable-version3`) | nixpkgs' ffmpeg-headless source (9.0.1), configured as port/deps/build.sh's `step_ffmpeg` |
| `lib/libvkd3d-shader.so.1` (1.7 MB) | vkd3d-shader 2.1, the HLSL compiler behind bhdx9's D3DXCompileShader | LGPL-2.1-or-later, with bundled parts: 1.4 | git tag vkd3d-2.1, commit fb7f9ff3c1f8 (gitlab.winehq.org/wine/vkd3d) |
| `licenses/GPL-3.0.txt` | the repository's LICENSE | | |
| `licenses/SDL3.txt` | SDL's LICENSE.txt (zlib) | | |
| `licenses/DXVK.txt` | DXVK's LICENSE (zlib) | | |
| `licenses/FFmpeg-LGPL-2.1.txt` | FFmpeg's COPYING.LGPLv2.1 | | |
| `licenses/vkd3d.txt`, `licenses/vkd3d-LGPL-2.1.txt` | vkd3d's COPYING (its authors' notice) and LICENSE (the LGPL-2.1 text) | | |
| `licenses/SOURCES.txt` | written by package.sh: where each part's source is | | |

Not in the package: the game's data (bionicle.dat, Audio, Movies), which the user's own install provides and the
launcher only reads; the debug information (`bionicle-heroes-linux-i686.debug/`, beside the package); the system's
glibc, Vulkan loader and driver, X11 and audio libraries (docs/linux.md 4.5 lists what each tested distribution
had to provide).

### 1.1 Inside `bionicle`

- The decompiled game (src/): GPL-3.0 as the repository says. It is a reconstruction of Bionicle.exe (2006,
  Traveller's Tales for Eidos; BIONICLE is the LEGO Group's): see 6, question 1.
- **The original's data, byte for byte:** tools/blobs.py writes eight blobs from the user's orig/Bionicle.exe into
  build/gen/*.inc at build time, and the sources compile them in: the six compiled D3DX effects
  (`pc_effect_1/3/4/5/6/8_data`, 0xeb0 + 0xedc + 0x22a4 + 0xb64 + 0xaf4 + 0x6c8 bytes), the built-in font
  (`sysfont`, 18,736 bytes) and the shader builder's HLSL text (`nu_shader_source`, 116,226 bytes): about 160 KB
  of Eidos's/TT's bytes in the shipped exe. The repository keeps them out of git (they are not GPL-3.0); the
  binary does not: 6, question 2.
- port/ is ours (GPL-3.0 as the repository), except:
  - port/bhdx9/wine/ (effect.c, preshader.c, shader.c, texture.c, surface.c, util.c, d3dx_helpers.c/.h,
    d3dx9_private.h) and port/bhdx9/include/wine/list.h and rbtree.h: Wine 11.0, LGPL-2.1-or-later, each file
    with its copyright and licence header (docs/linux.md 2.2 lists the changes);
  - port/mixer/stb_vorbis.c: stb_vorbis 1.25, public domain or MIT (the choice is the user's), its notice at
    the end of the file.
- Linked in statically by the release build (not by the dev build, which loads them from lib/):
  - libstdc++ and libsupc++ (operator new and delete, the C++ ABI support the game's C++ needs) and libgcc,
    libgcc_eh, crtbegin.o and crtend.o: GCC 10.2.1 as Debian 11 ships it (gcc-10 10.2.1-6), GPL-3.0 with the
    GCC Runtime Library Exception 3.1;
  - glibc 2.31's crt1.o, crti.o, crtn.o and libc_nonshared.a (Debian 11's libc6-dev 2.31-13+deb11u11):
    LGPL-2.1-or-later, each with glibc's exception for linking these files into any program ("unlimited
    permission to link the compiled version of this file with other programs, and to distribute those programs
    without any restriction coming from the use of this file").
- Headers only, no code: SDL3's and FFmpeg's (their licences above), DXVK's native Windows and Direct3D headers
  for bhdx9 (include/native: MinGW-w64's and Wine's, which are public domain/ZPL and LGPL-2.1-or-later
  respectively), port/include (ours).

### 1.2 Inside `libSDL3.so.0`

SDL's own code is zlib. Compiled into this build as well (port/deps/build.sh's configuration; the source
files' own headers):
- hidapi's Linux backend (src/hidapi, through SDL_hidapi_linux.h; SDL's controller drivers): hidapi is under
  the user's choice of GPL-3.0, a BSD-3-Clause-style licence or the original HIDAPI licence
  (src/hidapi/LICENSE.txt);
- src/libm (the e_*.c, k_*.c, s_*.c objects): Sun Microsystems' fdlibm, "Permission to use, copy, modify, and
  distribute this software is freely granted, provided that this notice is preserved";
- src/video/yuv2rgb: BSD-3-Clause, Copyright (c) 2016 Adrien Descamps;
- src/stdlib: SDL_malloc.c (Doug Lea's dlmalloc, public domain), SDL_qsort.c (Gareth McCaughan's, relicensed
  zlib), SDL_strtokr.c (CC0), SDL_murmur3.c (public domain);
- the Vulkan headers (Khronos, Apache-2.0 or MIT), declarations only.

### 1.3 Inside `libdxvk_d3d9.so.0`

DXVK's own code is zlib (Philip Rebohle, Joshua Ashton, Robin Kertels, Jeffrey Ellison and contributors).
Compiled in as well:
- dxbc-spirv (subproject; MIT, Copyright (c) 2025 Philip Rebohle) and libdisplay-info (subproject, static; MIT,
  Copyright (c) 2022 The libdisplay-info Contributors). Its PNP ID table is empty: no hwdata pnp.ids was
  present at build time, so none of hwdata's data is in the library;
- the SPIR-V headers (Khronos, MIT-style "Khronos" licence) and the Vulkan headers (Apache-2.0 or MIT), mostly
  declarations, with tables from the SPIR-V grammar;
- src/util/sha1 (Steve Reid's SHA-1, public domain);
- the HUD's font texture (src/dxvk/hud/dxvk_hud_font.cpp): Source Code Pro, Adobe Systems, SIL Open Font
  Licence 1.1 (the HUD only shows with DXVK_HUD set);
- the release build: GCC 10.2.1's libstdc++ and libgcc, statically (GPL-3.0 with the GCC Runtime Library
  Exception 3.1), as in 1.1.

### 1.4 Inside `libvkd3d-shader.so.1`

vkd3d's code is LGPL-2.1-or-later (much of it from Wine). Compiled in as well: the SPIR-V grammar table and
headers and the Vulkan headers from DXVK's clone (Khronos, MIT-style and Apache-2.0 or MIT), and the parsers
bison generated (bison's output is under the parser's licence by bison's exception).

### 1.5 The dev build's lib/

Without `--release`, lib/ also has `libstdc++.so.6` and `libgcc_s.so.1` from the store's GCC 16.2.0 (GPL-3.0 with
the GCC Runtime Library Exception 3.1), shipped as files, and nothing is linked statically.

## 2. What each licence asks of a binary release

| Licence | Parts | What a binary release must do |
|---|---|---|
| GPL-3.0 | the game (bionicle, the launcher, the README) | Give the Corresponding Source with the binary, or a written offer valid 3 years, or (for a download) equivalent access to it from the same place (section 6). It includes "the scripts used to control compilation and installation": CMakeLists.txt, cmake/, port/deps/build.sh, sysroot.sh, port/package/. The licence text with it (licenses/GPL-3.0.txt); no further restrictions on recipients; installation information only for "User Products" (not this). |
| GPL-3.0 with the GCC Runtime Library Exception 3.1 | libstdc++, libgcc (release: static in bionicle and libdxvk_d3d9.so.0; dev: the two .so files) | Linked into a program compiled by an "Eligible Compilation Process" (GCC, or a compiler not based on GCC, as clang): the combination may go under any terms, with no source obligation for the runtime parts. The dev package's two .so files, shipped on their own, are GPL-3.0 object code: GCC's source for them, or an offer. |
| LGPL-2.1-or-later | FFmpeg, vkd3d-shader (dynamic, in lib/); Wine's files in bionicle (combined into the GPL-3.0 game, which LGPL-2.1's section 3 allows) | For each library: the licence text (shipped), the library's complete source as built (the version, and port/deps/build.sh's configuration), with the binary or by an offer valid 3 years or from the same place (section 6), and the user's right to replace it (met: dynamically linked, any build of the same soname works; README says so). Changes to the library must be marked and released under the LGPL (none were made). |
| LGPL-2.1-or-later with glibc's linking exception | glibc's start files and libc_nonshared.a (static) | Nothing (the exception). |
| zlib | SDL3, DXVK, SDL's qsort | Nothing in a binary release; the notice stays in the source; altered sources must be marked as altered (none are). |
| MIT | dxbc-spirv, libdisplay-info (in DXVK); the Vulkan headers' MIT option; stb_vorbis's MIT option | "The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software": the notices go with the binary. Not shipped today: 6, question 3. |
| BSD-3-Clause | SDL's yuv2rgb; hidapi's BSD option | "Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following disclaimer in the documentation": not shipped today (question 3). |
| Sun's fdlibm notice | SDL's libm | "provided that this notice is preserved": not shipped today (question 3). |
| SIL OFL 1.1 | the HUD font in DXVK | The font's copyright notice and the licence with each copy (in a text file is enough): not shipped today (question 3). |
| Khronos (MIT-style), Apache-2.0 | SPIR-V and Vulkan headers | Mostly declarations; the MIT option for the Vulkan headers needs no more than MIT's notice where it applies (question 3). |
| Public domain, CC0 | dlmalloc, strtokr, murmur3, sha1, stb_vorbis's PD option | Nothing. |

## 3. Sources the release must offer

To meet GPL-3.0 and LGPL-2.1 together, a release would carry or offer:
- the repository at the commit built (the game, port/, the build and package scripts), which needs the user's
  Bionicle.exe to build (orig/): see question 2;
- SDL 3.4.16's source (nixpkgs' copy: build/deps/nix/sdl3-src), DXVK 3.2.1 with its submodules (dxbc-spirv,
  libdisplay-info, SPIR-V and Vulkan headers), FFmpeg 9.0.1's source (build/deps/nix/ffmpeg-src) and vkd3d 2.1's,
  as port/deps/build.sh fetched them (the container build: SDL3-3.4.16.tar.gz and ffmpeg-9.0.1.tar.xz, the
  upstream releases, sha256 in build.sh); none is changed;
- for the dev package only, GCC 16.2.0's source (libstdc++.so.6, libgcc_s.so.1);
- not needed: Debian 11's packages in the sysroot (glibc's parts are under the exception; GCC's runtime under the
  Runtime Library Exception), though their versions are recorded (port/deps/sysroot-i386.txt and
  sysroot-amd64.txt, which the sysroots must match).
SOURCES.txt names each source and version but holds no written offer; whether to ship source archives beside
the tarball or an offer is Chris's call (question 4).

## 4. Other facts a reviewer may want

- The binaries name no folder of the build machine: the release compilers map the tree's and the sysroot's paths
  away (`-ffile-prefix-map`), and FFmpeg's recorded configure line has `--prefix=/ffmpeg` (docs/linux.md 4.5).
- Window title, launcher and README name the game ("BIONICLE Heroes"); the README says the game's data must come
  from the user's own PC install.
- The package was run on Debian 11, 12 and 13 and Ubuntu 24.04 in containers (docs/linux.md 4.5): it loads on
  all four and plays on Debian 13 and Ubuntu 24.04; Debian 11's and 12's lavapipe is refused by DXVK.

## 5. Not checked

- Every source file of SDL3, DXVK, FFmpeg and vkd3d that is compiled in: the list above comes from the build's
  object files and the trees' licence files and headers, not a full scan (a tool such as `reuse lint` or
  ScanCode over the four trees would make it complete).
- Patents (Bink's codecs are decoded by FFmpeg's implementation; MP3/AAC are not built).

## 6. Open questions for Chris

1. **The decompiled game under GPL-3.0.** The repository licenses src/ as GPL-3.0; it is a reconstruction of a
   commercial game (Traveller's Tales/Eidos, 2006). Whether a binary built from it may be published, and under
   what terms, is outside what a licence inventory can settle.
2. **The original's bytes in the exe.** About 160 KB of Bionicle.exe's data (1.1) are compiled into `bionicle`.
   The GPL-3.0 Corresponding Source cannot include them (they are not ours to license), and the package would
   distribute them. An engineering alternative, not done: the port reads them at start-up from the user's own
   Bionicle.exe, which every install has in the game folder the launcher already asks for (run/game/Bionicle.exe
   in a development tree), so the shipped exe holds none of them.
3. **Notices not shipped.** licenses/ has the GPL-3.0, zlib (SDL3, DXVK) and LGPL-2.1 texts only. Missing for a
   binary release, if the parts stay: MIT (dxbc-spirv, libdisplay-info), BSD-3-Clause (yuv2rgb; hidapi's BSD
   option, or another of its three), Sun's fdlibm notice, SIL OFL 1.1 (the HUD font), the Khronos headers'
   notices, the GCC Runtime Library Exception text (GPL-3.0's text is there), and stb_vorbis's (public domain or
   MIT, so optional). Which to add, or whether to build without some parts (SDL without hidapi; DXVK's HUD
   cannot be left out by an option), is a decision.
4. **How the sources are offered**: source archives beside the release (simplest for GPL-3.0 section 6(d) and
   LGPL-2.1 section 6) or a written offer.
5. **Names**: BIONICLE and LEGO are the LEGO Group's trademarks, Eidos's and Traveller's Tales' names appear in
   the movies the user's install provides. The package, launcher and window use "BIONICLE Heroes".
6. **The dev package's libstdc++.so.6 and libgcc_s.so.1** (GPL-3.0 object code shipped as files) need GCC's
   source or an offer; the release package has neither file (static, under the exception), so this matters only
   if a dev package is ever published.
7. **The licence of sdk/template/ and sdk/examples/.** A plugin starts as a copy of the template
   (`sdk/new-plugin.sh`) or of an example, so their GPL-3.0 passes to every plugin made that way. A permissive
   licence for those two folders, 0BSD or MIT (the options put on 2026-12-24), would leave each plugin's author
   free to choose. Deferred to this review (decided 2026-12-24); they stay GPL-3.0 until then.
8. **The eight screenshots in docs/images/** show the game's art (its models, textures, HUD and fonts), captured
   from headless runs of the game (plugin-halve-damage.jpg adds a panel of plugins.log lines): `title.jpg`, `hub.jpg`, `shop.jpg`, `piraka-bluff-fight.jpg`, `linux-piraka-bluff.jpg`,
   `plugin-hello.jpg`, `plugin-halve-damage.jpg` and `plugin-gui-mod.jpg` (added by plugv2). Kept in the repository (decided 2026-12-24); whether
   they may stay in a published repository or release is for this review.
