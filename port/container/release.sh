#!/bin/sh
# The player's package without Nix (docs/linux.md 4.6): the release build of docs/linux.md 4.5 (port/deps/build.sh,
# CMake, port/package/package.sh --release) in the container (port/container/Containerfile) or with the system's
# own tools (tools/bh's native build, best effort). tools/bh runs it; it needs orig/Bionicle.exe (tools/blobs.py).
#
#   port/container/release.sh [--arch i686|x86_64] [STEP...]      steps deps build package (default all three)
#
# OUT (BH_RELEASE_OUT, default build-release; /out in the container) gets
#   deps-ARCH/      port/deps/build.sh's folder (its nonix step: the tools are the system's, not the store's)
#   cmake-ARCH/     the game's CMake build (cmake/clang-linux-ARCH-release.cmake)
#   package/bionicle-heroes-linux-ARCH/   the package, with its .tar.xz, .debug/ and .glibc.txt beside it
# BH_RELEASE_TOOLS (/opt/bh in the container) has the sysroots (sysroot/debian11-i386, -amd64) and the libraries'
# sources (src/, build.sh's src step); without it the sysroot is BH_SYSROOT (default build/sysroot/debian11-i386 or
# -amd64: port/deps/sysroot.sh, or tools/bh's download) and build.sh's src step fetches the sources into deps-ARCH.
# BH_JOBS: the parallelism (default 2).
set -e
root=$(cd "$(dirname "$0")/../.." && pwd)
arch=i686
if [ "$1" = --arch ]; then
    arch=$2
    shift 2
fi
case $arch in
i686) deb=i386 ;;
x86_64) deb=amd64 ;;
*) echo "release.sh: --arch is i686 or x86_64, not $arch" >&2; exit 1 ;;
esac
steps=${*:-deps build package}
out=${BH_RELEASE_OUT:-$root/build-release}
tools=$BH_RELEASE_TOOLS
J=${BH_JOBS:-2}
D=$out/deps-$arch
B=$out/cmake-$arch
P=$out/package/bionicle-heroes-linux-$arch
if [ -n "$tools" ]; then
    sysroot=$tools/sysroot/debian11-$deb
else
    sysroot=${BH_SYSROOT:-$root/build/sysroot/debian11-$deb}
fi
[ -e "$root/orig/Bionicle.exe" ] || { echo "release.sh: no orig/Bionicle.exe (tools/bh setup DISC)" >&2; exit 1; }
for s in $steps; do
    echo "release.sh: $arch: $s"
    case $s in
    deps)
        mkdir -p "$D"
        if [ -n "$tools" ]; then
            # The image's sources (build.sh patches DXVK's in place: in the container's own layer).
            [ -e "$D/src" ] || ln -s "$tools/src" "$D/src"
        else
            BH_DEPS=$D sh "$root/port/deps/build.sh" src
        fi
        BH_ARCH=$arch BH_DEPS=$D BH_SYSROOT=$sysroot BH_JOBS=$J \
            sh "$root/port/deps/build.sh" nonix sdl3 dxvk ffmpeg vkd3d licenses ;;
    build)
        cmake -S "$root" -B "$B" -G Ninja --toolchain "$root/cmake/clang-linux-$arch-release.cmake" \
            -DBH_DEPS_DIR="$D" > "$out/cmake-$arch.log"
        ninja -C "$B" -j"$J" ;;
    package)
        BH_BUILD=$B BH_DEPS=$D sh "$root/port/package/package.sh" --release --arch "$arch" "$P" ;;
    *) echo "release.sh: the steps are deps, build and package, not $s" >&2; exit 1 ;;
    esac
done
