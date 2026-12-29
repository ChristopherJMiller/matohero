#!/bin/sh
# The Linux build's third-party libraries (docs/linux.md 4.2), i686, into build/deps (not the store; x86_64 below):
#
#   nix/       nix/linux-deps.nix from flake.lock's nixpkgs: Mesa (lavapipe), the Vulkan loader, X11 libraries,
#              meson, glslang, pkg-config, the audio headers, the SDL3 and FFmpeg sources (an out-link, so a GC root)
#   sdl3/      SDL 3.4.16 (nixpkgs' source): X11 video with XInput2 (dlopen) and Vulkan; audio through PipeWire, PulseAudio
#              or ALSA (all dlopen: built from their headers alone, no library linked), and SDL's disk and dummy
#              drivers (the headless runs: SDL_AUDIO_DRIVER=disk writes the output to a file)
#   dxvk/      DXVK 3.2.1 native (git tag v3.2.1, commit checked below): d3d9 only, SDL3 window system, with the
#              port's patch dxvk-pipeline-wait.patch (zlib, as DXVK; docs/linux.md 1.27): an export that waits for
#              DXVK's background shader compiles, which the game calls at the end of a level's load. A build/deps
#              from before the patch: delete dxvk/ and dxvk-build/ there and run the dxvk step
#   ffmpeg/    FFmpeg 9.0.1 (nixpkgs' source): the Bink demuxer and decoders only, no assembly
#   vkd3d/     vkd3d-shader 2.1 (git tag vkd3d-2.1, commit checked below; LGPL-2.1+): bhdx9's HLSL compiler
#              (D3DXCompileShader). libvkd3d-shader only, compiled directly (no autotools): the parsers through
#              bison and flex, the IDL headers through Wine's widl (the dev shell's), the SPIR-V grammar through
#              perl, the SPIR-V and Vulkan headers from DXVK's clone
#
# Run it in the dev shell (i686-linux-gnu-clang, cmake, ninja): port/deps/build.sh [step...], steps nix sdl3 dxvk
# ffmpeg vkd3d licenses (default: all; a step whose result is installed is skipped, delete its folder to redo it),
# and src and nonix (below; never by default).
# BH_DEPS sets the folder (default build/deps), BH_JOBS the parallelism (default 2). cmake/linux.cmake finds the
# libraries there; port/deps/run.sh runs the game with them.
#
#   licenses/  DXVK's LICENSE and vkd3d's COPYING and LICENSE, which port/package/package.sh ships: copied from the
#              clones in src/, or, in a deps folder without src/ (a copy of another tree's build/deps), downloaded
#              alone at the pinned commits (about 30 KB) and checked against their hashes:
#                BH_DEPS=DIR port/deps/build.sh licenses
#
# The release build (docs/linux.md 4.5): BH_SYSROOT=DIR (port/deps/sysroot.sh's Debian 11 sysroot, glibc 2.31) with
# BH_DEPS=build/deps-rel builds the same libraries against that sysroot, so they need glibc 2.31 at most: D/bin gets
# i686-linux-gnu-clang and -clang++, the dev shell's clang and lld with --sysroot=DIR instead of the store's glibc,
# first on PATH for every step. They link libgcc (and libstdc++, for C++) statically and keep those archives'
# symbols local (--exclude-libs), give each ELF a build ID (the package's debug files, port/package/package.sh) and
# /lib/ld-linux.so.2 as the loader. SDL3 takes the sysroot's X11 headers and libraries; the audio headers stay the
# store's (SDL3 wants PipeWire 0.3.44 or later; Debian 11 has 0.3.19).
#   BH_DEPS=build/deps-rel BH_SYSROOT=build/sysroot/debian11-i386 port/deps/build.sh
#
# The x86_64 release package: BH_ARCH=x86_64 with BH_SYSROOT (sysroot.sh --arch amd64's) and BH_DEPS=build/deps64-rel,
# the same with D/bin/x86_64-linux-gnu-clang and -clang++ and /lib64/ld-linux-x86-64.so.2 as the loader.
#   BH_ARCH=x86_64 BH_DEPS=build/deps64-rel BH_SYSROOT=build/sysroot/debian11-amd64 port/deps/build.sh
#
# Without Nix (the container build, port/container/, and tools/bh's native build; docs/linux.md 4.6): two more steps.
#   src     D/src: the DXVK and vkd3d clones (as the dxvk and vkd3d steps make them) and the SDL3 and FFmpeg release
#           tarballs of the versions nixpkgs pins, unpacked (SDL3-3.4.16, ffmpeg-9.0.1; sha256 checked below; the
#           same files as nixpkgs' sources but SDL's generated SDL_revision.h, REVISION.txt and .git-hash and
#           FFmpeg's VERSION). Needs the network; the container image runs it once.
#   nonix   D/nix as the nix step lays it out, but links to the system's tools (meson, glslang, pkg-config, bison,
#           flex, perl with JSON) and D/src's SDL3 and FFmpeg, and D/nix/audio a copy of the system's ALSA, PulseAudio
#           and PipeWire headers (BH_AUDIO_INCLUDE, default /usr/include) with their .pc files; with BH_SYSROOT only
#           (no Mesa, Vulkan loader or X11 libraries: the sysroot has the X11 ones). The clang and lld come from
#           i686-linux-gnu-clang on PATH, a script of the dev shell's form (`exec .../clang ... --ld-path=.../ld.lld`).
#   BH_DEPS=DIR BH_SYSROOT=SYSROOT port/deps/build.sh src nonix sdl3 dxvk ffmpeg vkd3d licenses
#
# The 64-bit build attempt (docs/64bit.md 5, step 7): BH_ARCH=x86_64 (default i686) builds the same libraries from
# the same sources for x86_64 into build/deps64 (BH_DEPS sets another folder), with nixpkgs' x86_64 Mesa, Vulkan
# loader and X11 libraries (nix/linux-deps.nix's arch). Its compilers, D/bin/x86_64-linux-gnu-clang
# and -clang++, are written here: the clang and lld the dev shell's i686-linux-gnu-clang runs, with the headers, C
# runtime, libgcc and libstdc++ of the shell's native compiler (cc, c++), as cmake/clang-linux-x86_64.cmake has them.
#   BH_ARCH=x86_64 port/deps/build.sh
set -e
root=$(cd "$(dirname "$0")/../.." && pwd)
A=${BH_ARCH:-i686}
case $A in
i686) D=${BH_DEPS:-$root/build/deps} ;;
x86_64) D=${BH_DEPS:-$root/build/deps64} ;;
*) echo "port/deps/build.sh: BH_ARCH is i686 or x86_64, not $A" >&2; exit 1 ;;
esac
bhcc=$A-linux-gnu-clang
J=${BH_JOBS:-2}
mkdir -p "$D"
D=$(cd "$D" && pwd)
S=${BH_SYSROOT:+$(cd "$BH_SYSROOT" && pwd)}
steps=${*:-nix sdl3 dxvk ffmpeg vkd3d licenses}

dxvk_tag=v3.2.1
dxvk_commit=83247ae03db742faee609d31619a86dcdbfe0a3e
vkd3d_tag=vkd3d-2.1
vkd3d_commit=fb7f9ff3c1f8d972ee6f1b8c6a92caf6c8ba1e10
# The src step's tarballs (nixpkgs' versions, flake.lock), from their upstream releases.
sdl3_version=3.4.16
sdl3_url=https://github.com/libsdl-org/SDL/releases/download/release-$sdl3_version/SDL3-$sdl3_version.tar.gz
sdl3_sha256=7322236cd12090c3eb40b9728be4d49c76f66ad17d04369584d4ecad5cf77c68
ffmpeg_version=9.0.1
ffmpeg_url=https://ffmpeg.org/releases/ffmpeg-$ffmpeg_version.tar.xz
ffmpeg_sha256=cf38e0e28c7e5605942c4a77755349b0145804a397af37eb1fb4c77cb237f635

step_nix() {
    [ -e "$D/nix/bison" ] && return
    nix build --cores "$J" --max-jobs 1 --impure -o "$D/nix" --expr "
      let
        n = (builtins.fromJSON (builtins.readFile $root/flake.lock)).nodes.nixpkgs.locked;
        pkgs = import (builtins.fetchTarball {
          url = \"https://github.com/NixOS/nixpkgs/archive/\${n.rev}.tar.gz\"; sha256 = n.narHash;
        }) { system = \"x86_64-linux\"; };
      in import $root/nix/linux-deps.nix { inherit pkgs; arch = \"$A\"; }"
}

# The release compilers (BH_SYSROOT): the dev shell's clang and lld, taken from its i686-linux-gnu-clang, against
# the sysroot (i686, or with BH_ARCH=x86_64 the amd64 sysroot's x86_64).
release_compilers() {
    case $(command -v $bhcc) in "$D/bin/"*) return ;; esac
    dev=$(command -v i686-linux-gnu-clang)
    clang=$(sed -n 's/^exec \([^ ]*\/clang\) .*/\1/p' "$dev")
    lld=$(sed -n 's/.*--ld-path=\([^ ]*\).*/\1/p' "$dev")
    multiarch=i386-linux-gnu loader=/lib/ld-linux.so.2
    [ "$A" = x86_64 ] && multiarch=x86_64-linux-gnu loader=/lib64/ld-linux-x86-64.so.2
    [ -x "$clang" ] && [ -x "$lld" ] && [ -e "$S/usr/lib/$multiarch/libc.so" ] ||
        { echo "port/deps/build.sh: no clang, lld or sysroot ($dev, $S)" >&2; exit 1; }
    mkdir -p "$D/bin"
    # The tree's and the sysroot's paths out of the binaries (assert's __FILE__) and the debug information: the
    # tree's files as relative paths, the sysroot's as the system's (the last matching map wins).
    flags="--target=$A-linux-gnu --sysroot=$S --ld-path=$lld -Qunused-arguments -static-libgcc \
  -Wl,--exclude-libs,ALL -Wl,--build-id -Wl,--dynamic-linker=$loader \
  -ffile-prefix-map=$root/= -ffile-prefix-map=$S="
    printf '#!/bin/sh\nexec %s %s "$@"\n' "$clang" "$flags" > "$D/bin/$bhcc"
    printf '#!/bin/sh\nexec %s++ %s -static-libstdc++ "$@"\n' "$clang" "$flags" > "$D/bin/$bhcc++"
    chmod +x "$D/bin/$bhcc" "$D/bin/$bhcc++"
    PATH=$D/bin:$PATH
}

# The x86_64 compilers (BH_ARCH=x86_64): the clang and lld of the dev shell's i686-linux-gnu-clang, for
# x86_64-unknown-linux-gnu, with the include folders the native cc and c++ search (but gcc's own, lib/gcc/...: clang
# has those headers in its resource folder), the native C runtime's folder, gcc's install folder (crtbegin.o,
# libgcc) and libstdc++'s.
native64_compilers() {
    case $(command -v x86_64-linux-gnu-clang) in "$D/bin/"*) return ;; esac
    dev=$(command -v i686-linux-gnu-clang)
    clang=$(sed -n 's/^exec \([^ ]*\/clang\) .*/\1/p' "$dev")
    lld=$(sed -n 's/.*--ld-path=\([^ ]*\).*/\1/p' "$dev")
    [ -x "$clang" ] && [ -x "$lld" ] || { echo "port/deps/build.sh: no clang or lld ($dev)" >&2; exit 1; }
    includes() { # LANG COMPILER
        "$2" -x "$1" -E -v /dev/null 2>&1 >/dev/null |
            sed -n '/^#include <...> search starts here:/,/^End of search list/p' | sed '1d;$d' |
            grep -v '/lib/gcc/' | sed 's/^ *\(.*\)$/ -isystem \1/' | tr -d '\n'
    }
    libc=$(dirname "$(cc -print-file-name=crt1.o)")
    gcc=$(dirname "$(cc -print-libgcc-file-name)")
    libstdcxx=$(dirname "$(c++ -print-file-name=libstdc++.so)")
    flags="--target=x86_64-unknown-linux-gnu --ld-path=$lld -nostdlibinc -Qunused-arguments --gcc-install-dir=$gcc \
  -B$libc -L$libc -L$libstdcxx -Wl,--dynamic-linker=$libc/ld-linux-x86-64.so.2 -Wl,-rpath,$libc:$libstdcxx"
    mkdir -p "$D/bin"
    printf '#!/bin/sh\nexec %s %s%s "$@"\n' "$clang" "$flags" "$(includes c cc)" > "$D/bin/x86_64-linux-gnu-clang"
    printf '#!/bin/sh\nexec %s++ %s%s "$@"\n' "$clang" "$flags" "$(includes c++ c++)" > "$D/bin/x86_64-linux-gnu-clang++"
    chmod +x "$D/bin/x86_64-linux-gnu-clang" "$D/bin/x86_64-linux-gnu-clang++"
    PATH=$D/bin:$PATH
}

# The dev shell's i686 compilers for cmake and meson (with BH_SYSROOT, the release ones; with BH_ARCH=x86_64, the
# x86_64 ones).
toolchains() {
    if [ -n "$S" ]; then
        release_compilers
    elif [ "$A" = x86_64 ]; then
        native64_compilers
    fi
    cpu_family=x86
    [ "$A" = x86_64 ] && cpu_family=x86_64
    cat > "$D/$A-toolchain.cmake" <<EOF
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR $A)
find_program(CMAKE_C_COMPILER NAMES $bhcc REQUIRED)
find_program(CMAKE_CXX_COMPILER NAMES $bhcc++ REQUIRED)
EOF
    cat > "$D/$A-cross.txt" <<EOF
[binaries]
c = '$bhcc'
cpp = '$bhcc++'
ar = 'llvm-ar'
strip = 'llvm-strip'
pkg-config = '$D/nix/pkg-config/bin/pkg-config'

[properties]
pkg_config_libdir = ['$D/sdl3/lib/pkgconfig']

[host_machine]
system = 'linux'
cpu_family = '$cpu_family'
cpu = '$A'
endian = 'little'
EOF
}

step_sdl3() {
    [ -e "$D/sdl3/lib/libSDL3.so" ] && return
    x11=$D/nix/x11
    x11inc=$x11/include
    x11lib=$x11/lib
    if [ -n "$S" ]; then
        x11=$S/usr
        x11inc=$S/usr/include
        x11lib=$S/usr/lib/i386-linux-gnu
        [ "$A" = x86_64 ] && x11lib=$S/usr/lib/x86_64-linux-gnu
    fi
    audio=$D/nix/audio
    # The audio libraries are loaded at run time by soname: SDL's configure takes the soname from a library's
    # file name, so it is given empty files of those names (sonames/) rather than libraries to link.
    mkdir -p "$D/sonames"
    for f in libasound.so.2 libpulse.so.0 libpipewire-0.3.so.0; do : > "$D/sonames/$f"; done
    PKG_CONFIG_PATH= PKG_CONFIG_LIBDIR="$audio/lib/pkgconfig" \
    cmake -S "$D/nix/sdl3-src" -B "$D/sdl3-build" -G Ninja --toolchain "$D/$A-toolchain.cmake" \
        -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$D/sdl3" -DCMAKE_PREFIX_PATH="$x11" \
        -DPKG_CONFIG_EXECUTABLE="$D/nix/pkg-config/bin/pkg-config" \
        -DX11_INCLUDE_DIR="$x11inc" -DX11_X11_INCLUDE_PATH="$x11inc" -DX11_X11_LIB="$x11lib/libX11.so" \
        -DX11_Xext_INCLUDE_PATH="$x11inc" -DX11_Xext_LIB="$x11lib/libXext.so" \
        -DX11_Xi_INCLUDE_PATH="$x11inc" -DX11_Xi_LIB="$x11lib/libXi.so" \
        -DSDL_SHARED=ON -DSDL_STATIC=OFF -DSDL_TESTS=OFF -DSDL_EXAMPLES=OFF -DSDL_INSTALL_TESTS=OFF \
        -DSDL_X11=ON -DSDL_X11_SHARED=ON -DSDL_X11_XCURSOR=OFF -DSDL_X11_XINPUT=ON -DSDL_X11_XRANDR=OFF \
        -DSDL_X11_XFIXES=OFF -DSDL_X11_XSCRNSAVER=OFF -DSDL_X11_XSHAPE=OFF -DSDL_X11_XTEST=OFF \
        -DSDL_X11_XSYNC=OFF -DSDL_X11_XDBE=ON \
        -DSDL_WAYLAND=OFF -DSDL_KMSDRM=OFF -DSDL_OPENGL=OFF -DSDL_OPENGLES=OFF -DSDL_VULKAN=ON \
        -DSDL_AUDIO=ON -DSDL_DISKAUDIO=ON -DSDL_DUMMYAUDIO=ON -DSDL_DEPS_SHARED=ON \
        -DSDL_ALSA=ON -DSDL_ALSA_SHARED=ON -DALSA_INCLUDE_DIR="$audio/include" \
        -DALSA_LIBRARY="$D/sonames/libasound.so.2" -DASOUND_LIB="$D/sonames/libasound.so.2" \
        -DSDL_PULSEAUDIO=ON -DSDL_PULSEAUDIO_SHARED=ON -DPULSE_LIB="$D/sonames/libpulse.so.0" \
        -DSDL_PIPEWIRE=ON -DSDL_PIPEWIRE_SHARED=ON -DPIPEWIRE_0.3_LIB="$D/sonames/libpipewire-0.3.so.0" \
        -DSDL_JACK=OFF -DSDL_SNDIO=OFF \
        -DSDL_DBUS=OFF -DSDL_IBUS=OFF -DSDL_LIBUDEV=OFF -DSDL_CAMERA=OFF -DSDL_HIDAPI_LIBUSB=OFF \
        -DSDL_LIBURING=OFF -DSDL_DISABLE_INSTALL_DOCS=ON
    # Each backend must be there, loaded by soname.
    config=$(find "$D/sdl3-build" -name SDL_build_config.h | head -1)
    for b in ALSA PULSEAUDIO PIPEWIRE DISK DUMMY; do
        grep -q "define SDL_AUDIO_DRIVER_$b 1" "$config"
    done
    for b in ALSA PULSEAUDIO PIPEWIRE; do
        grep -q "define SDL_AUDIO_DRIVER_${b}_DYNAMIC \"lib" "$config"
    done
    # XInput2 (relative mouse mode), libXi loaded by soname too.
    grep -q "define SDL_VIDEO_DRIVER_X11_XINPUT2 1" "$config"
    grep -q "define SDL_VIDEO_DRIVER_X11_DYNAMIC_XINPUT2 \"libXi.so" "$config"
    ninja -C "$D/sdl3-build" -j"$J"
    ninja -C "$D/sdl3-build" install
}

clone_dxvk() {
    if [ ! -d "$D/src/dxvk" ]; then
        git clone --depth 1 --branch "$dxvk_tag" --recurse-submodules --shallow-submodules \
            https://github.com/doitsujin/dxvk "$D/src/dxvk"
    fi
    test "$(git -C "$D/src/dxvk" rev-parse HEAD)" = "$dxvk_commit"
}

clone_vkd3d() {
    if [ ! -d "$D/src/vkd3d" ]; then
        git clone --depth 1 --branch "$vkd3d_tag" https://gitlab.winehq.org/wine/vkd3d.git "$D/src/vkd3d"
    fi
    test "$(git -C "$D/src/vkd3d" rev-parse HEAD)" = "$vkd3d_commit"
}

# D/src/NAME from the tarball URL, which must have the hash SHA256.
tarball() { # URL SHA256 NAME
    [ -d "$D/src/$3" ] && return
    mkdir -p "$D/src"
    curl -fsSL -o "$D/src/$3.part" "$1"
    if ! echo "$2  $D/src/$3.part" | sha256sum -c --status -; then
        rm -f "$D/src/$3.part"
        echo "port/deps/build.sh: $1 is not the pinned file (sha256 differs)" >&2
        exit 1
    fi
    tar -C "$D/src" -xf "$D/src/$3.part"
    rm -f "$D/src/$3.part"
    [ -d "$D/src/$3" ]
}

step_src() {
    clone_dxvk
    clone_vkd3d
    tarball "$sdl3_url" "$sdl3_sha256" "SDL3-$sdl3_version"
    tarball "$ffmpeg_url" "$ffmpeg_sha256" "ffmpeg-$ffmpeg_version"
}

# D/nix without Nix: links to the system's tools and D/src's sources, in the nix step's layout.
step_nonix() {
    [ -e "$D/nix/bison" ] && return
    [ -n "$S" ] || { echo "port/deps/build.sh: the nonix step is for the release build (BH_SYSROOT)" >&2; exit 1; }
    for d in "SDL3-$sdl3_version" "ffmpeg-$ffmpeg_version"; do
        [ -d "$D/src/$d" ] || { echo "port/deps/build.sh: no $D/src/$d (the src step)" >&2; exit 1; }
    done
    perl -MJSON -e 1 || { echo "port/deps/build.sh: perl has no JSON module" >&2; exit 1; }
    n=$D/nix.new
    rm -rf "$n"
    for t in meson:meson glslang:glslangValidator pkg-config:pkg-config bison:bison flex:flex perl:perl; do
        dir=${t%%:*} tool=${t#*:}
        path=$(command -v "$tool") || { echo "port/deps/build.sh: no $tool" >&2; exit 1; }
        mkdir -p "$n/$dir/bin"
        ln -s "$path" "$n/$dir/bin/$tool"
    done
    ln -s "../src/SDL3-$sdl3_version" "$n/sdl3-src"
    ln -s "../src/ffmpeg-$ffmpeg_version" "$n/ffmpeg-src"
    # The audio headers in a prefix of their own (as nix/linux-deps.nix's audio): never the system's include folder
    # itself on the cross build's include path.
    inc=${BH_AUDIO_INCLUDE:-/usr/include}
    mkdir -p "$n/audio/include" "$n/audio/lib/pkgconfig"
    for h in alsa pulse pipewire-0.3 spa-0.2; do
        [ -d "$inc/$h" ] || { echo "port/deps/build.sh: no $inc/$h (the ALSA, PulseAudio and PipeWire headers)" >&2; exit 1; }
        cp -a "$inc/$h" "$n/audio/include/"
    done
    for pc in alsa libpulse libpulse-simple libpipewire-0.3 libspa-0.2; do
        f=$(pkg-config --variable=pcfiledir "$pc")/$pc.pc || { echo "port/deps/build.sh: no $pc.pc" >&2; exit 1; }
        sed -e "s|^prefix=.*|prefix=$n/audio|" -e "s|^exec_prefix=.*|exec_prefix=\${prefix}|" \
            -e "s|^libdir=.*|libdir=\${prefix}/lib|" -e "s|^includedir=.*|includedir=\${prefix}/include|" \
            -e "s|$inc|\${prefix}/include|g" "$f" > "$n/audio/lib/pkgconfig/$pc.pc"
    done
    sed -i "s|$n|$D/nix|g" "$n"/audio/lib/pkgconfig/*.pc
    mv "$n" "$D/nix"
}

step_dxvk() {
    [ -e "$D/dxvk/lib/libdxvk_d3d9.so" ] && return
    clone_dxvk
    patch=$root/port/deps/dxvk-pipeline-wait.patch
    git -C "$D/src/dxvk" apply -R --check "$patch" 2>/dev/null || git -C "$D/src/dxvk" apply "$patch"
    (
        export PATH="$D/nix/meson/bin:$D/nix/glslang/bin:$PATH"
        # SDL3's headers from this folder: a deps folder copied from another tree has that tree's prefix in sdl3.pc.
        export PKG_CONFIG_SDL3_PREFIX="$D/sdl3"
        cd "$D/src/dxvk"
        meson setup "$D/dxvk-build" --cross-file "$D/$A-cross.txt" --buildtype release --prefix "$D/dxvk" \
            --libdir lib -Denable_d3d8=false -Denable_d3d10=false -Denable_d3d11=false -Denable_dxgi=false \
            -Dnative_sdl3=enabled -Dnative_sdl2=disabled -Dnative_glfw=disabled -Dnative_xcb=disabled \
            -Dnative_wayland=disabled
        ninja -C "$D/dxvk-build" -j"$J"
        ninja -C "$D/dxvk-build" install
    )
}

step_ffmpeg() {
    [ -e "$D/ffmpeg/lib/libavcodec.so" ] && return
    mkdir -p "$D/ffmpeg-build"
    (
        cd "$D/ffmpeg-build"
        # The release build installs through DESTDIR: libavutil keeps its configure line (avutil_configuration),
        # which then names no folder of the machine that built it.
        prefix=$D/ffmpeg
        [ -n "$S" ] && prefix=/ffmpeg
        cpu="--arch=x86 --cpu=pentium4"
        [ "$A" = x86_64 ] && cpu=--arch=x86_64
        "$D/nix/ffmpeg-src/configure" --prefix="$prefix" --enable-cross-compile $cpu \
            --target-os=linux --cc=$bhcc --cxx=$bhcc++ --ar=llvm-ar --nm=llvm-nm \
            --ranlib=llvm-ranlib --strip=llvm-strip --enable-shared --disable-static --enable-pic --disable-x86asm \
            --disable-autodetect --disable-programs --disable-doc --disable-network --disable-everything \
            --disable-avdevice --disable-avfilter --disable-swscale --disable-swresample \
            --enable-demuxer=bink --enable-decoder=bink,binkaudio_rdft,binkaudio_dct --enable-protocol=file
        make -j"$J"
        make install ${S:+DESTDIR=$D}
    )
}

step_vkd3d() {
    [ -e "$D/vkd3d/lib/libvkd3d-shader.so" ] && return
    clone_vkd3d
    [ -d "$D/src/dxvk/include/spirv/include/spirv/unified1" ] || step_dxvk
    S=$D/src/vkd3d
    B=$D/vkd3d-build
    rm -rf "$B"
    mkdir -p "$B/include/private" "$B/obj" "$D/vkd3d/lib" "$D/vkd3d/include"
    # What configure finds on glibc with clang.
    printf '%s\n' '#define PACKAGE_VERSION "2.1"' '#define HAVE_ATOMIC_EXCHANGE_N 1' \
        '#define HAVE_BUILTIN_ADD_OVERFLOW 1' '#define HAVE_BUILTIN_CLZ 1' '#define HAVE_BUILTIN_CTZ 1' \
        '#define HAVE_BUILTIN_POPCOUNT 1' '#define HAVE_DLFCN_H 1' '#define HAVE_GETTID 1' '#define HAVE_PTHREAD_H 1' \
        '#define HAVE_PTHREAD_SETNAME_NP_2 1' '#define HAVE_SPIRV_UNIFIED1_SPIRV_H 1' \
        '#define HAVE_SPIRV_UNIFIED1_GLSL_STD_450_H 1' '#define HAVE_STRTOF_L 1' '#define HAVE_SYNC_ADD_AND_FETCH 1' \
        '#define HAVE_SYNC_BOOL_COMPARE_AND_SWAP 1' > "$B/include/private/config.h"
    printf '#define VKD3D_VCS_ID " (git %s)"\n' "$(echo $vkd3d_commit | cut -c1-12)" \
        > "$B/include/private/vkd3d_version.h"
    for h in vkd3d_d3dcommon vkd3d_d3dx9shader vkd3d_d3d10shader vkd3d_d3d10_1shader vkd3d_d3d11shader vkd3d_d3d12 vkd3d_d3d12sdklayers \
             vkd3d_d3d12shader vkd3d_dxgibase vkd3d_dxgiformat vkd3d_dxgitype; do
        widl -I"$S/include" -h -o "$B/include/$h.h" "$S/include/$h.idl"
    done
    "$D/nix/perl/bin/perl" "$S/libs/vkd3d-shader/make_spirv" "$S/include/private/spirv.core.grammar.json" \
        > "$B/include/private/spirv_grammar.h"
    for y in hlsl preproc; do
        "$D/nix/bison/bin/bison" -d -o "$B/$y.tab.c" "$S/libs/vkd3d-shader/$y.y"
        "$D/nix/flex/bin/flex" -o "$B/$y.yy.c" "$S/libs/vkd3d-shader/$y.l"
    done
    # One object per source, $J at a time.
    ls "$S"/libs/vkd3d-common/*.c "$S"/libs/vkd3d-shader/*.c "$B"/*.tab.c "$B"/*.yy.c |
        xargs -P "$J" -I{} sh -c '"$4" -c -O2 -g -fPIC -pipe -w -D_GNU_SOURCE -D_WIN32_WINNT=0x0600 \
            -DLIBVKD3D_SHADER_SOURCE -DVKD3D_DEBUG_ENV=VKD3D_SHADER_DEBUG \
            -I"$1/include" -I"$1/include/private" -I"$2/include" -I"$2/include/private" -I"$1/libs/vkd3d-shader" \
            -I"$2" -I"$3/src/dxvk/include/spirv/include" -I"$3/src/dxvk/include/vulkan/include" -o "$2/obj/$(basename "$0" .c).o" "$0"' {} "$S" "$B" "$D" "$bhcc"
    $bhcc -shared -o "$D/vkd3d/lib/libvkd3d-shader.so.1" -Wl,-soname,libvkd3d-shader.so.1 \
        -Wl,--version-script="$S/libs/vkd3d-shader/vkd3d_shader.map" "$B"/obj/*.o -lm -lpthread -ldl
    ln -sf libvkd3d-shader.so.1 "$D/vkd3d/lib/libvkd3d-shader.so"
    cp "$S/include/vkd3d_shader.h" "$S/include/vkd3d_types.h" "$D/vkd3d/include/"
}

# D/licenses/NAME from the clone's FILE, else from URL; either way it must have the hash SHA256.
licence() { # FILE URL NAME SHA256
    [ -s "$D/licenses/$3" ] && return
    if [ -f "$1" ]; then
        cp "$1" "$D/licenses/$3.part"
    else
        echo "port/deps/build.sh: no $1: downloading $3 alone, $2"
        curl -fsSL -o "$D/licenses/$3.part" "$2"
    fi
    if ! echo "$4  $D/licenses/$3.part" | sha256sum -c --status -; then
        rm -f "$D/licenses/$3.part"
        echo "port/deps/build.sh: $3 is not the pinned commit's file (sha256 differs)" >&2
        exit 1
    fi
    mv "$D/licenses/$3.part" "$D/licenses/$3"
}

step_licenses() {
    mkdir -p "$D/licenses"
    licence "$D/src/dxvk/LICENSE" "https://raw.githubusercontent.com/doitsujin/dxvk/$dxvk_commit/LICENSE" \
        DXVK-LICENSE a5cb1a6ded7d2d7e92d550ba28edd21be2d1d4044662b399887351023e30ce64
    licence "$D/src/vkd3d/COPYING" "https://gitlab.winehq.org/wine/vkd3d/-/raw/$vkd3d_commit/COPYING" \
        vkd3d-COPYING 1f69abfaeee0131bba28ad72d87683a223743d8c9ee1da113fde10cb082f3c91
    licence "$D/src/vkd3d/LICENSE" "https://gitlab.winehq.org/wine/vkd3d/-/raw/$vkd3d_commit/LICENSE" \
        vkd3d-LICENSE dc626520dcd53a22f727af3ee42c770e56c97a64fe3adb063799d8ab032fe551
}

for s in $steps; do
    case $s in
    nix) step_nix ;;
    src) step_src ;;
    nonix) step_nonix ;;
    licenses | licences) step_licenses ;;
    sdl3 | dxvk | ffmpeg | vkd3d) toolchains; "step_$s" ;;
    *) echo "port/deps/build.sh: unknown step $s" >&2; exit 1 ;;
    esac
done
