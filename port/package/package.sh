#!/bin/sh
# The Linux build as a folder that runs anywhere it is copied (docs/linux.md 2.7, 4.5, 7: L5), and a tarball of it:
#
#   port/package/package.sh [--release] [--arch i686|x86_64] [OUT]
#       default OUT build/package/bionicle-heroes-linux-ARCH (--release: build/package-rel/...), and OUT.tar.xz;
#       ARCH i686 (the default) packages build-linux (--release: build-linux-rel) with build/deps (deps-rel), x86_64
#       build-linux64 (build-linux64-rel) with build/deps64 (deps64-rel); BH_BUILD and BH_DEPS override them
#
# OUT/bionicle-heroes   the launcher (port/package/bionicle-heroes): the game folder, the user's folders, DXVK's
#                       settings; run it, or `bionicle-heroes /path/to/BIONICLE Heroes` the first time
# OUT/bionicle          the exe with the system's loader (/lib/ld-linux.so.2; x86_64: /lib64/ld-linux-x86-64.so.2)
#                       and $ORIGIN/lib as its run path
#                       (patchelf on a copy: the dev build's exe keeps the store's loader)
# OUT/lib/              the libraries port/deps/build.sh built (SDL3, DXVK's d3d9, FFmpeg's three, vkd3d-shader), each
#                       under its soname; the dev build adds the i686 libstdc++ and libgcc_s the exe and DXVK were
#                       linked with (gcc 16), which the release build links statically instead
# OUT/licenses/         the libraries' licences, the game's (GPL-3.0), SOURCES.txt (where each library's source is)
# OUT/README.txt        port/package/README.txt
# OUT/install-disc.py   port/package/install-disc.py: the launcher's install of the game's data from a disc image
# OUT.debug/            not in the tarball: each ELF's debug information (objcopy --only-keep-debug), as
#                       OUT.debug/bionicle.debug, OUT.debug/lib/libSDL3.so.0.debug, ..., and by build ID
#                       (.build-id/xx/rest.debug) for those that have one; the shipped files are stripped and name
#                       theirs (gnu-debuglink). `llvm-symbolizer --obj=OUT.debug/bionicle.debug ADDRESS` symbolizes
#                       the crash report's exe addresses (port/shim/log.c), and gdb or llvm-symbolizer
#                       --debug-file-directory=OUT.debug finds them by build ID.
# OUT.glibc.txt         not in the tarball: each shipped ELF's highest GLIBC_ (and GLIBCXX_, CXXABI_, GCC_) symbol
#                       version and its NEEDED libraries.
#
# The dev build (build-linux, build/deps) needs what the store has: glibc 2.44 (libm's i386 symbol versions of 2.43
# and 2.44, sqrtf, atan2f, fmod, cosh..., in the exe, SDL3, libavutil and vkd3d-shader). --release packages the
# release build (build-linux-rel, build/deps-rel: Debian 11's glibc 2.31, docs/linux.md 4.5) and fails if any
# shipped ELF needs a GLIBC_ version above 2.31 or anything of libstdc++ or libgcc_s. Either way the system must
# have, in the package's architecture (32-bit for i686, 64-bit for x86_64), the Vulkan loader (libvulkan.so.1) with
# a Vulkan 1.3 driver, and libX11, libXext, libXi for SDL's X11 video (loaded with dlopen). Run it in the dev shell
# (patchelf, readelf, llvm-objcopy, xz), or in the container (port/container/).
set -e
root=$(cd "$(dirname "$0")/../.." && pwd)
release=
arch=i686
while [ $# -gt 0 ]; do
    case $1 in
    --release) release=1; shift ;;
    --arch) arch=$2; shift 2 ;;
    *) break ;;
    esac
done
case $arch in
i686) b=build-linux d=deps loader=/lib/ld-linux.so.2 ;;
x86_64) b=build-linux64 d=deps64 loader=/lib64/ld-linux-x86-64.so.2 ;;
*) echo "package.sh: --arch is i686 or x86_64, not $arch" >&2; exit 1 ;;
esac
if [ -n "$release" ]; then
    B=${BH_BUILD:-$root/$b-rel}
    D=${BH_DEPS:-$root/build/$d-rel}
    out=${1:-$root/build/package-rel/bionicle-heroes-linux-$arch}
    glibc_max=2.31
else
    B=${BH_BUILD:-$root/$b}
    D=${BH_DEPS:-$root/build/$d}
    out=${1:-$root/build/package/bionicle-heroes-linux-$arch}
fi
exe=$B/bionicle
[ -x "$exe" ] || { echo "package.sh: no $exe (docs/linux.md 4.1, 4.5)" >&2; exit 1; }
# The licences licenses/ gets, checked before anything is written. DXVK's and vkd3d's come from port/deps/build.sh:
# D/licenses (its licenses step), or its clones in D/src, which a copied deps folder doesn't have.
first() { for f in "$@"; do [ -f "$f" ] && { echo "$f"; return 0; }; done; return 0; }
lic_dxvk=$(first "$D/licenses/DXVK-LICENSE" "$D/src/dxvk/LICENSE")
lic_vkd3d_copying=$(first "$D/licenses/vkd3d-COPYING" "$D/src/vkd3d/COPYING")
lic_vkd3d=$(first "$D/licenses/vkd3d-LICENSE" "$D/src/vkd3d/LICENSE")
if [ -z "$lic_dxvk" ] || [ -z "$lic_vkd3d_copying" ] || [ -z "$lic_vkd3d" ]; then
    echo "package.sh: DXVK's and vkd3d's licence files are not in $D (neither licenses/ nor the clones in src/," \
         "which a copied deps folder lacks). Get them with:" >&2
    echo "  BH_DEPS=$D port/deps/build.sh licenses     # the three files alone, about 30 KB, hash-checked" >&2
    exit 1
fi
for f in "$D/sdl3/share/licenses/SDL3/LICENSE.txt" "$D/nix/ffmpeg-src/COPYING.LGPLv2.1"; do
    [ -f "$f" ] || { echo "package.sh: no $f (BH_DEPS=$D port/deps/build.sh: its sdl3 and nix steps)" >&2; exit 1; }
done

rm -rf "$out" "$out.debug" "$out.tar.xz" "$out.glibc.txt"
mkdir -p "$out/lib" "$out/licenses" "$out.debug/lib"
cp "$exe" "$out/bionicle"
# The exe's libraries from build/deps, and (the dev build) libstdc++/libgcc_s from its run path (the i686 gcc
# runtime).
needed() { readelf -d "$1" | sed -n 's/.*(NEEDED).*\[\(.*\)\]/\1/p'; }
runpath=$(readelf -d "$exe" | sed -n 's/.*(RUNPATH).*\[\(.*\)\]/\1/p' | tr ':' ' ')
copy_lib() {
    for dir in "$D/sdl3/lib" "$D/dxvk/lib" "$D/ffmpeg/lib" "$D/vkd3d/lib" $runpath; do
        if [ -e "$dir/$1" ]; then
            cp -L "$dir/$1" "$out/lib/$1"
            chmod u+w "$out/lib/$1"
            return 0
        fi
    done
    return 1
}
for lib in $(needed "$exe"); do
    case $lib in
    libc.so.* | libm.so.* | libpthread.so.* | libdl.so.* | ld-linux*) ;;
    *) copy_lib "$lib" || { echo "package.sh: $lib not found" >&2; exit 1; } ;;
    esac
done
# What those need in turn (libavformat needs libavcodec and libavutil, the dev build's DXVK libstdc++).
for f in "$out"/lib/*; do
    for lib in $(needed "$f"); do
        [ -e "$out/lib/$lib" ] && continue
        case $lib in
        libc.so.* | libm.so.* | libpthread.so.* | libdl.so.* | ld-linux*) ;;
        *) copy_lib "$lib" || { echo "package.sh: $lib (for $(basename "$f")) not found" >&2; exit 1; } ;;
        esac
    done
done
patchelf --set-interpreter "$loader" --set-rpath '$ORIGIN/lib' "$out/bionicle"
for f in "$out"/lib/*; do
    patchelf --set-rpath '$ORIGIN' "$f"
done

# Stripped, with the debug information beside the package (OUT.debug) and named in each file (gnu-debuglink).
unstripped=$(du -sk "$out" | cut -f1)
elfs="bionicle $(cd "$out" && echo lib/*)"
for rel in $elfs; do
    f=$out/$rel
    dbg=$out.debug/$rel.debug
    llvm-objcopy --only-keep-debug "$f" "$dbg"
    llvm-objcopy --strip-all --add-gnu-debuglink="$dbg" "$f"
    id=$(readelf -n "$f" | sed -n 's/.*Build ID: *\([0-9a-f]*\).*/\1/p')
    if [ -n "$id" ]; then
        mkdir -p "$out.debug/.build-id/$(echo "$id" | cut -c1-2)"
        ln -sfn "../../$rel.debug" "$out.debug/.build-id/$(echo "$id" | cut -c1-2)/$(echo "$id" | cut -c3-).debug"
    fi
done

# Each shipped ELF's highest symbol versions; --release: glibc 2.31 at most, nothing from libstdc++ or libgcc_s.
bad=
for rel in $elfs; do
    vers=$(objdump -T "$out/$rel" | grep -o '\(GLIBC\|GLIBCXX\|CXXABI\|GCC\)_[0-9.]*' | sort -uV)
    top=
    for v in GLIBC GLIBCXX CXXABI GCC; do
        t=$(echo "$vers" | grep "^${v}_" | tail -1)
        [ -n "$t" ] && top="$top $t"
    done
    echo "$rel:$top; NEEDED $(needed "$out/$rel" | tr '\n' ' ')" >> "$out.glibc.txt"
    if [ -n "$release" ]; then
        g=$(echo "$vers" | sed -n 's/^GLIBC_//p' | tail -1)
        if [ "$(printf '%s\n%s\n' "$g" "$glibc_max" | sort -V | tail -1)" != "$glibc_max" ]; then
            echo "package.sh: $rel needs GLIBC_$g (above $glibc_max)" >&2
            bad=1
        fi
        if echo "$vers" | grep -q '^\(GLIBCXX\|CXXABI\|GCC\)_' || needed "$out/$rel" | grep -q 'libstdc++\|libgcc_s'; then
            echo "package.sh: $rel needs libstdc++ or libgcc_s (the release build links them statically)" >&2
            bad=1
        fi
    fi
done
[ -z "$bad" ] || exit 1

cp "$root/port/package/bionicle-heroes" "$out/bionicle-heroes"
chmod +x "$out/bionicle-heroes"
cp "$root/port/package/README.txt" "$out/README.txt"
cp "$root/port/package/install-disc.py" "$out/install-disc.py"
cp "$root/LICENSE" "$out/licenses/GPL-3.0.txt"
cp "$D/sdl3/share/licenses/SDL3/LICENSE.txt" "$out/licenses/SDL3.txt"
cp "$lic_dxvk" "$out/licenses/DXVK.txt"
cp "$D/nix/ffmpeg-src/COPYING.LGPLv2.1" "$out/licenses/FFmpeg-LGPL-2.1.txt"
cp "$lic_vkd3d_copying" "$out/licenses/vkd3d.txt"
cp "$lic_vkd3d" "$out/licenses/vkd3d-LGPL-2.1.txt"
sdl=$(sed -n 's/.*SDL_MICRO_VERSION *\([0-9]*\).*/\1/p' "$D/sdl3/include/SDL3/SDL_version.h" | head -1)
if [ -n "$release" ]; then
    runtime="- libstdc++ and libgcc from GCC 10.2.1 (Debian 11's gcc-10 10.2.1-6; GPL-3.0 with the GCC Runtime Library
  Exception), linked statically into bionicle and libdxvk_d3d9.so.0, https://gcc.gnu.org
- glibc 2.31's start files and libc_nonshared.a (Debian 11's libc6-dev 2.31-13+deb11u11; LGPL-2.1-or-later,
  with their linking exceptions), linked into bionicle and the libraries, https://www.gnu.org/software/libc"
else
    runtime="- libstdc++ and libgcc_s from GCC 16.2.0 (GPL-3.0 with the GCC Runtime Library Exception), https://gcc.gnu.org"
fi
cat > "$out/licenses/SOURCES.txt" <<EOF
The game: GPL-3.0 (GPL-3.0.txt); its source, with port/ (the Linux layer: Wine 11.0's d3dx9 effect, texture
and constant-table code in port/bhdx9/wine, LGPL-2.1-or-later, and stb_vorbis 1.25, public domain or MIT, its
notice in port/mixer/stb_vorbis.c), is the repository this was built from (docs/linux.md lists every origin).

The libraries in lib/, built by port/deps/build.sh from these sources, unchanged but for DXVK's one patch:
- SDL 3.4.$sdl (zlib licence, SDL3.txt): the source nixpkgs pins (flake.lock), or the same release's tarball
  (port/deps/build.sh's src step), https://libsdl.org
- DXVK 3.2.1 (zlib licence, DXVK.txt): git tag v3.2.1, commit 83247ae03db7, https://github.com/doitsujin/dxvk,
  altered by the repository's port/deps/dxvk-pipeline-wait.patch (an added export, DXVK_D3D9WaitForPipelineWorkers)
- FFmpeg 9.0.1, libavformat, libavcodec, libavutil (LGPL-2.1-or-later, FFmpeg-LGPL-2.1.txt): the source nixpkgs
  pins, or the same release's tarball, configured with only the Bink demuxer and decoders, https://ffmpeg.org
- vkd3d-shader 2.1 (LGPL-2.1-or-later, vkd3d.txt and vkd3d-LGPL-2.1.txt): git tag vkd3d-2.1, commit fb7f9ff3c1f8,
  https://gitlab.winehq.org/wine/vkd3d
$runtime
The LGPL libraries are linked dynamically: any build of the same sonames can replace them.
EOF

tar -C "$(dirname "$out")" -cJf "$out.tar.xz" "$(basename "$out")"
echo "package.sh: $out ($(du -sh "$out" | cut -f1); $((unstripped / 1024)) MB before stripping), $out.tar.xz" \
     "($(du -sh "$out.tar.xz" | cut -f1)), debug information in $out.debug ($(du -sh "$out.debug" | cut -f1))"
cat "$out.glibc.txt"
