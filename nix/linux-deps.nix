# What the Linux build's third-party libraries are built from and run on (docs/linux.md 4.2; port/deps/build.sh
# builds it with `nix build --impure --expr`, from flake.lock's nixpkgs). Not part of the dev shell: the shell
# stays as it was, and these (about 1.1 GB, mostly Mesa's i686 closure) come only when port/deps/build.sh asks.
# `arch` is "i686" (the game's build) or "x86_64" (the 64-bit build attempt, docs/64bit.md 5 step 7: BH_ARCH=x86_64
# port/deps/build.sh, into build/deps64): the run-time libraries for that machine, the build-time ones the same
# (x86_64 programs, headers and sources). The x86_64 run-time closure was 60 MiB to fetch (Mesa and four small
# libraries; the rest was in the store).
#
# - Run time, i686 (x86_64): Mesa (lavapipe, the Vulkan driver of the headless runs), the Vulkan loader, libX11/libxcb/
#   libXext (SDL3's X11 video, which loads them with dlopen), and libXi with libXfixes (L5: XInput2, for SDL's
#   relative mouse mode; also loaded with dlopen).
# - Build time: meson and glslang (DXVK), pkg-config, the X11 headers (the x86_64 ones: the same files) and the
#   sources of SDL3 and FFmpeg as nixpkgs pins them. DXVK 3.2.1 isn't in nixpkgs (dxvk_2 is 2.7.1): its
#   source is git's, at a checked commit (port/deps/build.sh).
# - SDL3's audio backends (L3): the ALSA, PulseAudio and PipeWire headers (the x86_64 ones: the same files), in
#   one prefix with their .pc files; SDL loads the libraries with dlopen, so none is linked or needed at build time.
# - vkd3d-shader (bhdx9's HLSL compiler, L2): its source is git's too (the tag nixpkgs' vkd3d 2.1 builds),
#   built by port/deps/build.sh without autotools; it needs bison and flex (the HLSL and preprocessor
#   parsers) and perl with JSON (the SPIR-V grammar table). widl (its IDL headers) is Wine's, in the dev shell.
{ pkgs, arch ? "i686" }:
let
  host = if arch == "i686" then pkgs.pkgsi686Linux
         else if arch == "x86_64" then pkgs
         else throw "nix/linux-deps.nix: arch is i686 or x86_64, not ${arch}";
  headers = [ pkgs.libx11.dev pkgs.libxext.dev pkgs.libxcb.dev pkgs.libxau.dev pkgs.libxi.dev pkgs.libxfixes.dev
              pkgs.xorgproto ];
  libs = [ host.libx11 host.libxext host.libxcb host.libxi host.libxfixes ];
  # The X11 headers and the host's libraries in one prefix, for SDL3's configure (where libX11 and xorgproto both
  # have a header, libX11's: the first one copied).
  x11 = pkgs.runCommand "bh-${arch}-x11" { } ''
    mkdir -p $out/include $out/lib
    ${pkgs.lib.concatMapStrings (p: "cp -rs --no-preserve=mode --update=none ${p}/include/. $out/include/\n") headers}
    ${pkgs.lib.concatMapStrings (p: "ln -s ${p}/lib/*.so* $out/lib/\n") libs}
  '';
  # The audio headers in one prefix (include/ and lib/pkgconfig/), for SDL3's configure.
  audioHeaders = [ pkgs.alsa-lib.dev pkgs.libpulseaudio.dev pkgs.pipewire.dev ];
  audio = pkgs.runCommand "bh-audio-headers" { } ''
    mkdir -p $out/include $out/lib/pkgconfig
    ${pkgs.lib.concatMapStrings (p: "cp -rs --no-preserve=mode --update=none ${p}/include/. $out/include/\n") audioHeaders}
    ${pkgs.lib.concatMapStrings (p: "ln -s ${p}/lib/pkgconfig/*.pc $out/lib/pkgconfig/\n") audioHeaders}
  '';
in
pkgs.linkFarm (if arch == "i686" then "bh-linux-deps" else "bh-linux-deps-${arch}") {
  mesa = host.mesa;
  vulkan-loader = host.vulkan-loader;
  inherit x11 audio;
  meson = pkgs.meson;
  glslang = pkgs.glslang.bin;
  pkg-config = pkgs.pkg-config;
  sdl3-src = pkgs.sdl3.src;
  ffmpeg-src = pkgs.ffmpeg-headless.src;
  bison = pkgs.bison;
  flex = pkgs.flex;
  perl = pkgs.perl.withPackages (p: [ p.JSON ]);
}
