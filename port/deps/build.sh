#!/bin/sh
# The Linux build's third-party libraries (docs/linux.md 4.2), i686, into build/deps (not the store):
#
#   nix/       nix/linux-deps.nix from flake.lock's nixpkgs: Mesa (lavapipe), the Vulkan loader, X11 libraries,
#              meson, glslang, pkg-config, the SDL3 and FFmpeg sources (an out-link, so a GC root)
#   sdl3/      SDL 3.4.16 (nixpkgs' source): X11 video (dlopen) and Vulkan; no audio backends yet (L3)
#   dxvk/      DXVK 3.2.1 native (git tag v3.2.1, commit checked below): d3d9 only, SDL3 window system
#   ffmpeg/    FFmpeg 9.0.1 (nixpkgs' source): the Bink demuxer and decoders only, no assembly
#
# Run it in the dev shell (i686-linux-gnu-clang, cmake, ninja): port/deps/build.sh [step...], steps nix sdl3 dxvk
# ffmpeg (default: all; a step whose result is installed is skipped, delete its folder to redo it). BH_DEPS sets
# the folder (default build/deps), BH_JOBS the parallelism (default 2). cmake/linux.cmake finds the libraries
# there; port/deps/run.sh runs the game with them.
set -e
root=$(cd "$(dirname "$0")/../.." && pwd)
D=${BH_DEPS:-$root/build/deps}
J=${BH_JOBS:-2}
mkdir -p "$D"
D=$(cd "$D" && pwd)
steps=${*:-nix sdl3 dxvk ffmpeg}

dxvk_tag=v3.2.1
dxvk_commit=83247ae03db742faee609d31619a86dcdbfe0a3e

step_nix() {
    [ -e "$D/nix/mesa" ] && return
    nix build --cores "$J" --max-jobs 1 --impure -o "$D/nix" --expr "
      let
        n = (builtins.fromJSON (builtins.readFile $root/flake.lock)).nodes.nixpkgs.locked;
        pkgs = import (builtins.fetchTarball {
          url = \"https://github.com/NixOS/nixpkgs/archive/\${n.rev}.tar.gz\"; sha256 = n.narHash;
        }) { system = \"x86_64-linux\"; };
      in import $root/nix/linux-deps.nix { inherit pkgs; }"
}

# The dev shell's i686 compilers for cmake and meson.
toolchains() {
    cat > "$D/i686-toolchain.cmake" <<EOF
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR i686)
find_program(CMAKE_C_COMPILER NAMES i686-linux-gnu-clang REQUIRED)
find_program(CMAKE_CXX_COMPILER NAMES i686-linux-gnu-clang++ REQUIRED)
EOF
    cat > "$D/i686-cross.txt" <<EOF
[binaries]
c = 'i686-linux-gnu-clang'
cpp = 'i686-linux-gnu-clang++'
ar = 'llvm-ar'
strip = 'llvm-strip'
pkg-config = '$D/nix/pkg-config/bin/pkg-config'

[properties]
pkg_config_libdir = ['$D/sdl3/lib/pkgconfig']

[host_machine]
system = 'linux'
cpu_family = 'x86'
cpu = 'i686'
endian = 'little'
EOF
}

step_sdl3() {
    [ -e "$D/sdl3/lib/libSDL3.so" ] && return
    x11=$D/nix/x11
    cmake -S "$D/nix/sdl3-src" -B "$D/sdl3-build" -G Ninja --toolchain "$D/i686-toolchain.cmake" \
        -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$D/sdl3" -DCMAKE_PREFIX_PATH="$x11" \
        -DX11_INCLUDE_DIR="$x11/include" -DX11_X11_INCLUDE_PATH="$x11/include" -DX11_X11_LIB="$x11/lib/libX11.so" \
        -DX11_Xext_INCLUDE_PATH="$x11/include" -DX11_Xext_LIB="$x11/lib/libXext.so" \
        -DSDL_SHARED=ON -DSDL_STATIC=OFF -DSDL_TESTS=OFF -DSDL_EXAMPLES=OFF -DSDL_INSTALL_TESTS=OFF \
        -DSDL_X11=ON -DSDL_X11_SHARED=ON -DSDL_X11_XCURSOR=OFF -DSDL_X11_XINPUT=OFF -DSDL_X11_XRANDR=OFF \
        -DSDL_X11_XFIXES=OFF -DSDL_X11_XSCRNSAVER=OFF -DSDL_X11_XSHAPE=OFF -DSDL_X11_XTEST=OFF \
        -DSDL_X11_XSYNC=OFF -DSDL_X11_XDBE=ON \
        -DSDL_WAYLAND=OFF -DSDL_KMSDRM=OFF -DSDL_OPENGL=OFF -DSDL_OPENGLES=OFF -DSDL_VULKAN=ON \
        -DSDL_ALSA=OFF -DSDL_PULSEAUDIO=OFF -DSDL_PIPEWIRE=OFF -DSDL_JACK=OFF -DSDL_SNDIO=OFF \
        -DSDL_DBUS=OFF -DSDL_IBUS=OFF -DSDL_LIBUDEV=OFF -DSDL_CAMERA=OFF -DSDL_HIDAPI_LIBUSB=OFF \
        -DSDL_LIBURING=OFF -DSDL_DISABLE_INSTALL_DOCS=ON
    ninja -C "$D/sdl3-build" -j"$J"
    ninja -C "$D/sdl3-build" install
}

step_dxvk() {
    [ -e "$D/dxvk/lib/libdxvk_d3d9.so" ] && return
    if [ ! -d "$D/src/dxvk" ]; then
        git clone --depth 1 --branch "$dxvk_tag" --recurse-submodules --shallow-submodules \
            https://github.com/doitsujin/dxvk "$D/src/dxvk"
    fi
    test "$(git -C "$D/src/dxvk" rev-parse HEAD)" = "$dxvk_commit"
    (
        export PATH="$D/nix/meson/bin:$D/nix/glslang/bin:$PATH"
        cd "$D/src/dxvk"
        meson setup "$D/dxvk-build" --cross-file "$D/i686-cross.txt" --buildtype release --prefix "$D/dxvk" \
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
        "$D/nix/ffmpeg-src/configure" --prefix="$D/ffmpeg" --enable-cross-compile --arch=x86 --cpu=pentium4 \
            --target-os=linux --cc=i686-linux-gnu-clang --cxx=i686-linux-gnu-clang++ --ar=llvm-ar --nm=llvm-nm \
            --ranlib=llvm-ranlib --strip=llvm-strip --enable-shared --disable-static --enable-pic --disable-x86asm \
            --disable-autodetect --disable-programs --disable-doc --disable-network --disable-everything \
            --disable-avdevice --disable-avfilter --disable-swscale --disable-swresample \
            --enable-demuxer=bink --enable-decoder=bink,binkaudio_rdft,binkaudio_dct --enable-protocol=file
        make -j"$J"
        make install
    )
}

for s in $steps; do
    case $s in
    nix) step_nix ;;
    sdl3 | dxvk | ffmpeg) toolchains; "step_$s" ;;
    *) echo "port/deps/build.sh: unknown step $s" >&2; exit 1 ;;
    esac
done
