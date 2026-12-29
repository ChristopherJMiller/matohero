#!/bin/sh
# The release build's sysroot (docs/linux.md 4.5): Debian 11's glibc 2.31, so that what is built against it runs on
# glibc 2.31 and later (Debian 11, Ubuntu 20.04, the Steam runtime "sniper" and everything newer), where the dev
# build needs the store's glibc 2.44. i386 for the i686 build (the default), amd64 for the x86_64 package.
#
#   port/deps/sysroot.sh [--arch i386|amd64] [DIR]     default DIR build/sysroot/debian11-ARCH
#   port/deps/sysroot.sh --from-debs DEBS [--arch A] DIR    the same from .debs already downloaded (no Docker)
#   port/deps/sysroot.sh --download DEBS [--arch A]    run in a debian:bullseye system: download the .debs into DEBS
#                                                       (what the Docker step runs, and port/container/Containerfile)
#
# DIR gets the packages below, unpacked as dpkg would install them (absolute symlinks made relative, so they
# resolve inside DIR), and DIR/PACKAGES.txt (each package's version and the sha256 of its .deb), which must be
# port/deps/sysroot-ARCH.txt (the pinned set: bullseye is frozen at 11.11; a difference stops the script). They come
# from deb.debian.org's bullseye suite (11.11, the last point release; bullseye-security's files are gone from
# deb.debian.org since its LTS ended) through `apt-get download` in a debian:bullseye container (the image
# pinned by digest, on Docker's default network: BH_HOST_NETWORK=1 puts it on the host's, for a machine whose
# bridge network has no DNS), so apt checks them against the archive's signed indices; Docker must
# run (its data is outside the store). Nothing goes into the store. port/deps/build.sh (BH_SYSROOT=DIR) builds the
# libraries against it, and cmake/clang-linux-i686-release.cmake (cmake/clang-linux-x86_64-release.cmake) the game.
#
# - glibc 2.31 (libc6, libc6-dev) and the kernel headers (linux-libc-dev, Linux 5.10).
# - GCC 10's libgcc and libstdc++ (crtbegin, libgcc.a, libgcc_eh.a, libstdc++.a and the C++ headers): the release
#   build links them statically into the exe and DXVK (the clang++ wrapper's -static-libstdc++ -static-libgcc),
#   so the package ships no libstdc++.so.6 or libgcc_s.so.1 to shadow a newer system one that the system's Mesa
#   (LLVM) needs. libgcc-s1 and libstdc++6 are here only for configure checks.
# - libX11, libXext, libXi, libXfixes and what their headers include (xcb, Xau, Xdmcp, the protocol headers):
#   SDL3 is built against these headers and takes the sonames from these libraries (it loads them with dlopen).
#   The audio headers stay nix/linux-deps.nix's: SDL3 wants PipeWire 0.3.44 or later, and Debian 11 has 0.3.19.
set -e
root=$(cd "$(dirname "$0")/../.." && pwd)
mode=docker
arch=i386
debs=
while [ $# -gt 0 ]; do
    case $1 in
    --arch) arch=$2; shift 2 ;;
    --download) mode=download; debs=$2; shift 2 ;;
    --from-debs) mode=unpack; debs=$2; shift 2 ;;
    *) break ;;
    esac
done
case $arch in
i386 | amd64) ;;
*) echo "sysroot.sh: --arch is i386 or amd64, not $arch" >&2; exit 1 ;;
esac
image=debian:bullseye@sha256:6f519a81440354a85eb592c5f32109ab80605f6b892455983a6f618bf87fabe9
pkgs="libc6 libc6-dev linux-libc-dev libgcc-s1 libgcc-10-dev libstdc++6 libstdc++-10-dev
      libx11-6 libx11-dev libxext6 libxext-dev libxi6 libxi-dev libxfixes3 libxfixes-dev
      libxcb1 libxcb1-dev libxau6 libxau-dev libxdmcp6 libxdmcp-dev libbsd0 libmd0"
all="x11proto-dev xtrans-dev"
list=$(for p in $pkgs; do printf '%s:%s ' "$p" "$arch"; done; echo $all)

if [ "$mode" = download ]; then
    echo 'deb http://deb.debian.org/debian bullseye main' > /etc/apt/sources.list
    [ "$(dpkg --print-architecture)" = "$arch" ] || dpkg --add-architecture "$arch"
    # Against an empty package status, so that the versions are bullseye's (11.11), not the image's own installed
    # ones (its amd64 libc6 is bullseye-security's, whose files are gone).
    : > /tmp/sysroot-status
    apt-get -o Dir::State::status=/tmp/sysroot-status update -q >/dev/null
    mkdir -p "$debs"
    cd "$debs"
    apt-get -o Dir::State::status=/tmp/sysroot-status download -q $list >/dev/null
    exit 0
fi
if [ "$mode" = unpack ]; then
    [ -n "$1" ] || { echo "sysroot.sh: --from-debs DEBS needs DIR" >&2; exit 1; }
    debs=$(cd "$debs" && pwd)
    S=$1
else
    S=${1:-$root/build/sysroot/debian11-$arch}
fi
[ -e "$S/PACKAGES.txt" ] && { echo "sysroot.sh: $S is there (delete it to redo it)"; exit 0; }
mkdir -p "$S"
S=$(cd "$S" && pwd)
if [ "$mode" = docker ]; then
    debs=$S.debs
    mkdir -p "$debs"
    net=
    [ "$BH_HOST_NETWORK" = 1 ] && net="--network host"
    docker run --rm $net -v "$debs:/debs" -v "$root/port/deps/sysroot.sh:/sysroot.sh:ro" "$image" \
        sh -ec "sh /sysroot.sh --download /debs --arch $arch; chown -R $(id -u):$(id -g) /debs"
fi
tmp=$S.x
ar=$(command -v llvm-ar || command -v ar)
for d in "$debs"/*.deb; do
    # A .deb is an ar archive: debian-binary, control.tar.*, data.tar.* (xz here).
    rm -rf "$tmp" && mkdir -p "$tmp"
    (cd "$tmp" && "$ar" x "$d")
    tar -C "$S" -xf "$tmp"/data.tar.*
    tar -xOf "$tmp"/control.tar.* ./control |
        sed -n 's/^Package: //p; s/^Version: //p; s/^Architecture: //p' | tr '\n' ' '
    sha256sum "$d" | cut -d' ' -f1
done | LC_ALL=C sort > "$S/PACKAGES.txt.new"
rm -rf "$tmp"
# Absolute symlinks (libm.so -> /lib/i386-linux-gnu/libm.so.6) point into the host: make them relative to DIR.
find "$S" -type l | while read -r l; do
    t=$(readlink "$l")
    case $t in
    /*) ln -sfn "$(realpath -m --relative-to="$(dirname "$l")" "$S$t")" "$l" ;;
    esac
done
# The pinned set: the same packages, versions and .debs as when it was made.
if ! cmp -s "$S/PACKAGES.txt.new" "$root/port/deps/sysroot-$arch.txt"; then
    diff "$root/port/deps/sysroot-$arch.txt" "$S/PACKAGES.txt.new" >&2 || true
    echo "sysroot.sh: the packages differ from port/deps/sysroot-$arch.txt (above; $S/PACKAGES.txt.new)" >&2
    exit 1
fi
mv "$S/PACKAGES.txt.new" "$S/PACKAGES.txt"
echo "sysroot.sh: $S ($(du -sh "$S" | cut -f1)), $(wc -l < "$S/PACKAGES.txt") packages (PACKAGES.txt)"
