# What the Linux build's third-party libraries are built from and run on (docs/linux.md 4.2; port/deps/build.sh
# builds it with `nix build --impure --expr`, from flake.lock's nixpkgs). Not part of the dev shell: the shell
# stays as it was, and these (about 1.1 GB, mostly Mesa's i686 closure) come only when port/deps/build.sh asks.
#
# - Run time, i686: Mesa (lavapipe, the Vulkan driver of the headless runs), the Vulkan loader, libX11/libxcb/
#   libXext (SDL3's X11 video, which loads them with dlopen).
# - Build time: meson and glslang (DXVK), pkg-config, the X11 headers (the x86_64 ones: the same files) and the
#   sources of SDL3 and FFmpeg as nixpkgs pins them. DXVK 3.2.1 isn't in nixpkgs (dxvk_2 is 2.7.1): its
#   source is git's, at a checked commit (port/deps/build.sh).
# - vkd3d-shader (bhdx9's HLSL compiler, L2): its source is git's too (the tag nixpkgs' vkd3d 2.1 builds),
#   built by port/deps/build.sh without autotools; it needs bison and flex (the HLSL and preprocessor
#   parsers) and perl with JSON (the SPIR-V grammar table). widl (its IDL headers) is Wine's, in the dev shell.
{ pkgs }:
let
  i686 = pkgs.pkgsi686Linux;
  headers = [ pkgs.libx11.dev pkgs.libxext.dev pkgs.libxcb.dev pkgs.libxau.dev pkgs.xorgproto ];
  libs = [ i686.libx11 i686.libxext i686.libxcb ];
  # The X11 headers and the i686 libraries in one prefix, for SDL3's configure (where libX11 and xorgproto both
  # have a header, libX11's: the first one copied).
  x11 = pkgs.runCommand "bh-i686-x11" { } ''
    mkdir -p $out/include $out/lib
    ${pkgs.lib.concatMapStrings (p: "cp -rs --no-preserve=mode --update=none ${p}/include/. $out/include/\n") headers}
    ${pkgs.lib.concatMapStrings (p: "ln -s ${p}/lib/*.so* $out/lib/\n") libs}
  '';
in
pkgs.linkFarm "bh-linux-deps" {
  mesa = i686.mesa;
  vulkan-loader = i686.vulkan-loader;
  inherit x11;
  meson = pkgs.meson;
  glslang = pkgs.glslang.bin;
  pkg-config = pkgs.pkg-config;
  sdl3-src = pkgs.sdl3.src;
  ffmpeg-src = pkgs.ffmpeg-headless.src;
  bison = pkgs.bison;
  flex = pkgs.flex;
  perl = pkgs.perl.withPackages (p: [ p.JSON ]);
}
