#!/bin/sh
# The Linux build's third-party libraries (docs/linux.md 4.2), i686, into build/deps (not the store):
#
#   nix/       nix/linux-deps.nix from flake.lock's nixpkgs: Mesa (lavapipe), the Vulkan loader, X11 libraries,
#              meson, glslang, pkg-config, the audio headers, the SDL3 and FFmpeg sources (an out-link, so a GC root)
#   sdl3/      SDL 3.4.16 (nixpkgs' source): X11 video with XInput2 (dlopen) and Vulkan; audio through PipeWire, PulseAudio
#              or ALSA (all dlopen: built from their headers alone, no library linked), and SDL's disk and dummy
#              drivers (the headless runs: SDL_AUDIO_DRIVER=disk writes the output to a file)
#   dxvk/      DXVK 3.2.1 native (git tag v3.2.1, commit checked below): d3d9 only, SDL3 window system
#   ffmpeg/    FFmpeg 9.0.1 (nixpkgs' source): the Bink demuxer and decoders only, no assembly
#   vkd3d/     vkd3d-shader 2.1 (git tag vkd3d-2.1, commit checked below; LGPL-2.1+): bhdx9's HLSL compiler
#              (D3DXCompileShader). libvkd3d-shader only, compiled directly (no autotools): the parsers through
#              bison and flex, the IDL headers through Wine's widl (the dev shell's), the SPIR-V grammar through
#              perl, the SPIR-V and Vulkan headers from DXVK's clone
#
# Run it in the dev shell (i686-linux-gnu-clang, cmake, ninja): port/deps/build.sh [step...], steps nix sdl3 dxvk
# ffmpeg vkd3d licenses (default: all; a step whose result is installed is skipped, delete its folder to redo it).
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
set -e
root=$(cd "$(dirname "$0")/../.." && pwd)
D=${BH_DEPS:-$root/build/deps}
J=${BH_JOBS:-2}
mkdir -p "$D"
D=$(cd "$D" && pwd)
S=${BH_SYSROOT:+$(cd "$BH_SYSROOT" && pwd)}
steps=${*:-nix sdl3 dxvk ffmpeg vkd3d licenses}

dxvk_tag=v3.2.1
dxvk_commit=83247ae03db742faee609d31619a86dcdbfe0a3e
vkd3d_tag=vkd3d-2.1
vkd3d_commit=fb7f9ff3c1f8d972ee6f1b8c6a92caf6c8ba1e10

step_nix() {
    [ -e "$D/nix/bison" ] && return
    nix build --cores "$J" --max-jobs 1 --impure -o "$D/nix" --expr "
      let
        n = (builtins.fromJSON (builtins.readFile $root/flake.lock)).nodes.nixpkgs.locked;
        pkgs = import (builtins.fetchTarball {
          url = \"https://github.com/NixOS/nixpkgs/archive/\${n.rev}.tar.gz\"; sha256 = n.narHash;
        }) { system = \"x86_64-linux\"; };
      in import $root/nix/linux-deps.nix { inherit pkgs; }"
}

# The release compilers (BH_SYSROOT): the dev shell's clang and lld, taken from its i686-linux-gnu-clang, against
# the sysroot.
release_compilers() {
    dev=$(command -v i686-linux-gnu-clang)
    case $dev in "$D/bin/"*) return ;; esac
    clang=$(sed -n 's/^exec \([^ ]*\/clang\) .*/\1/p' "$dev")
    lld=$(sed -n 's/.*--ld-path=\([^ ]*\).*/\1/p' "$dev")
    [ -x "$clang" ] && [ -x "$lld" ] && [ -e "$S/usr/lib/i386-linux-gnu/libc.so" ] ||
        { echo "port/deps/build.sh: no clang, lld or sysroot ($dev, $S)" >&2; exit 1; }
    mkdir -p "$D/bin"
    # The tree's and the sysroot's paths out of the binaries (assert's __FILE__) and the debug information: the
    # tree's files as relative paths, the sysroot's as the system's (the last matching map wins).
    flags="--target=i686-linux-gnu --sysroot=$S --ld-path=$lld -Qunused-arguments -static-libgcc \
  -Wl,--exclude-libs,ALL -Wl,--build-id -Wl,--dynamic-linker=/lib/ld-linux.so.2 \
  -ffile-prefix-map=$root/= -ffile-prefix-map=$S="
    printf '#!/bin/sh\nexec %s %s "$@"\n' "$clang" "$flags" > "$D/bin/i686-linux-gnu-clang"
    printf '#!/bin/sh\nexec %s++ %s -static-libstdc++ "$@"\n' "$clang" "$flags" > "$D/bin/i686-linux-gnu-clang++"
    chmod +x "$D/bin/i686-linux-gnu-clang" "$D/bin/i686-linux-gnu-clang++"
    PATH=$D/bin:$PATH
}

# The dev shell's i686 compilers for cmake and meson (with BH_SYSROOT, the release ones).
toolchains() {
    [ -n "$S" ] && release_compilers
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
    x11inc=$x11/include
    x11lib=$x11/lib
    if [ -n "$S" ]; then
        x11=$S/usr
        x11inc=$S/usr/include
        x11lib=$S/usr/lib/i386-linux-gnu
    fi
    audio=$D/nix/audio
    # The audio libraries are loaded at run time by soname: SDL's configure takes the soname from a library's
    # file name, so it is given empty files of those names (sonames/) rather than libraries to link.
    mkdir -p "$D/sonames"
    for f in libasound.so.2 libpulse.so.0 libpipewire-0.3.so.0; do : > "$D/sonames/$f"; done
    PKG_CONFIG_PATH= PKG_CONFIG_LIBDIR="$audio/lib/pkgconfig" \
    cmake -S "$D/nix/sdl3-src" -B "$D/sdl3-build" -G Ninja --toolchain "$D/i686-toolchain.cmake" \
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
        # The release build installs through DESTDIR: libavutil keeps its configure line (avutil_configuration),
        # which then names no folder of the machine that built it.
        prefix=$D/ffmpeg
        [ -n "$S" ] && prefix=/ffmpeg
        "$D/nix/ffmpeg-src/configure" --prefix="$prefix" --enable-cross-compile --arch=x86 --cpu=pentium4 \
            --target-os=linux --cc=i686-linux-gnu-clang --cxx=i686-linux-gnu-clang++ --ar=llvm-ar --nm=llvm-nm \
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
    if [ ! -d "$D/src/vkd3d" ]; then
        git clone --depth 1 --branch "$vkd3d_tag" https://gitlab.winehq.org/wine/vkd3d.git "$D/src/vkd3d"
    fi
    test "$(git -C "$D/src/vkd3d" rev-parse HEAD)" = "$vkd3d_commit"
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
        xargs -P "$J" -I{} sh -c 'i686-linux-gnu-clang -c -O2 -g -fPIC -pipe -w -D_GNU_SOURCE -D_WIN32_WINNT=0x0600 \
            -DLIBVKD3D_SHADER_SOURCE -DVKD3D_DEBUG_ENV=VKD3D_SHADER_DEBUG \
            -I"$1/include" -I"$1/include/private" -I"$2/include" -I"$2/include/private" -I"$1/libs/vkd3d-shader" \
            -I"$2" -I"$3/src/dxvk/include/spirv/include" -I"$3/src/dxvk/include/vulkan/include" -o "$2/obj/$(basename "$0" .c).o" "$0"' {} "$S" "$B" "$D"
    i686-linux-gnu-clang -shared -o "$D/vkd3d/lib/libvkd3d-shader.so.1" -Wl,-soname,libvkd3d-shader.so.1 \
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
    licenses | licences) step_licenses ;;
    sdl3 | dxvk | ffmpeg | vkd3d) toolchains; "step_$s" ;;
    *) echo "port/deps/build.sh: unknown step $s" >&2; exit 1 ;;
    esac
done
