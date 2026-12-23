#!/bin/sh
# The Linux build as a folder that runs anywhere it is copied (docs/linux.md 2.7, 7: L5), and a tarball of it:
#
#   port/package/package.sh [OUT]       default OUT build/package/bionicle-heroes-linux-i686 (and OUT.tar.xz)
#
# OUT/bionicle-heroes   the launcher (port/package/bionicle-heroes): the game folder, the user's folders, DXVK's
#                       settings; run it, or `bionicle-heroes /path/to/BIONICLE Heroes` the first time
# OUT/bionicle          build-linux/bionicle with the system's loader (/lib/ld-linux.so.2) and $ORIGIN/lib as its
#                       run path (patchelf on a copy: the build tree's exe keeps the store's loader)
# OUT/lib/              the libraries port/deps/build.sh built (SDL3, DXVK's d3d9, FFmpeg's three, vkd3d-shader),
#                       and the i686 libstdc++ and libgcc_s the exe and DXVK were linked with (gcc 16: newer than
#                       most systems'), each under its soname
# OUT/licenses/         the libraries' licences, the game's (GPL-3.0), SOURCES.txt (where each library's source is)
# OUT/README.txt        port/package/README.txt
#
# What the system must have (32-bit, as Steam's runtime does): glibc 2.44 or later (the store's: libm's i386
# symbol versions of 2.43 and 2.44, sqrtf, atan2f, fmod, cosh..., are in the exe, SDL3, libavutil and vkd3d-shader;
# docs/linux.md 7), the Vulkan loader (libvulkan.so.1) with an i386 Vulkan driver, and libX11, libXext, libXi
# for SDL's X11 video (loaded with dlopen). Run it in the dev shell (patchelf, readelf, xz).
set -e
root=$(cd "$(dirname "$0")/../.." && pwd)
B=${BH_BUILD:-$root/build-linux}
D=${BH_DEPS:-$root/build/deps}
out=${1:-$root/build/package/bionicle-heroes-linux-i686}
exe=$B/bionicle
[ -x "$exe" ] || { echo "package.sh: no $exe (docs/linux.md 4.1)" >&2; exit 1; }

rm -rf "$out"
mkdir -p "$out/lib" "$out/licenses"
cp "$exe" "$out/bionicle"
# The exe's libraries from build/deps, and libstdc++/libgcc_s from its run path (the i686 gcc runtime).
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
# What those need in turn (libavformat needs libavcodec and libavutil, DXVK libstdc++).
for f in "$out"/lib/*; do
    for lib in $(needed "$f"); do
        [ -e "$out/lib/$lib" ] && continue
        case $lib in
        libc.so.* | libm.so.* | libpthread.so.* | libdl.so.* | ld-linux*) ;;
        *) copy_lib "$lib" || { echo "package.sh: $lib (for $(basename "$f")) not found" >&2; exit 1; } ;;
        esac
    done
done
patchelf --set-interpreter /lib/ld-linux.so.2 --set-rpath '$ORIGIN/lib' "$out/bionicle"
for f in "$out"/lib/*; do
    patchelf --set-rpath '$ORIGIN' "$f"
done

cp "$root/port/package/bionicle-heroes" "$out/bionicle-heroes"
chmod +x "$out/bionicle-heroes"
cp "$root/port/package/README.txt" "$out/README.txt"
cp "$root/LICENSE" "$out/licenses/GPL-3.0.txt"
cp "$D/sdl3/share/licenses/SDL3/LICENSE.txt" "$out/licenses/SDL3.txt"
cp "$D/src/dxvk/LICENSE" "$out/licenses/DXVK.txt"
cp "$D/nix/ffmpeg-src/COPYING.LGPLv2.1" "$out/licenses/FFmpeg-LGPL-2.1.txt"
cp "$D/src/vkd3d/COPYING" "$out/licenses/vkd3d.txt"
cp "$D/src/vkd3d/LICENSE" "$out/licenses/vkd3d-LGPL-2.1.txt"
sdl=$(sed -n 's/.*SDL_MICRO_VERSION *\([0-9]*\).*/\1/p' "$D/sdl3/include/SDL3/SDL_version.h" | head -1)
cat > "$out/licenses/SOURCES.txt" <<EOF
The game: GPL-3.0 (GPL-3.0.txt); its source, with port/ (the Linux layer: Wine 11.0's d3dx9 effect, texture
and constant-table code in port/bhdx9/wine, LGPL-2.1-or-later, and stb_vorbis 1.25, public domain or MIT, its
notice in port/mixer/stb_vorbis.c), is the repository this was built from (docs/linux.md lists every origin).

The libraries in lib/, built by port/deps/build.sh from these sources, unchanged:
- SDL 3.4.$sdl (zlib licence, SDL3.txt): the source nixpkgs pins (flake.lock), https://libsdl.org
- DXVK 3.2.1 (zlib licence, DXVK.txt): git tag v3.2.1, commit 83247ae03db7, https://github.com/doitsujin/dxvk
- FFmpeg 9.0.1, libavformat, libavcodec, libavutil (LGPL-2.1-or-later, FFmpeg-LGPL-2.1.txt): the source nixpkgs
  pins, configured with only the Bink demuxer and decoders, https://ffmpeg.org
- vkd3d-shader 2.1 (LGPL-2.1-or-later, vkd3d.txt and vkd3d-LGPL-2.1.txt): git tag vkd3d-2.1, commit fb7f9ff3c1f8,
  https://gitlab.winehq.org/wine/vkd3d
- libstdc++ and libgcc_s from GCC 16.2.0 (GPL-3.0 with the GCC Runtime Library Exception), https://gcc.gnu.org
The LGPL libraries are linked dynamically: any build of the same sonames can replace them.
EOF

tar -C "$(dirname "$out")" -cJf "$out.tar.xz" "$(basename "$out")"
echo "package.sh: $out ($(du -sh "$out" | cut -f1)), $out.tar.xz ($(du -sh "$out.tar.xz" | cut -f1))"
