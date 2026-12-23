# The plugin SDK's toolchain (sdk/, docs/plugins.md 4.4), merged into the dev shell with inputsFrom.
#
# - rustc and cargo 1.100.1 from rust-overlay (pinned in flake.lock), with the std for the host,
#   i686-unknown-linux-gnu and i686-pc-windows-gnu, and rustfmt (bindgen formats its output with it).
# - i686-pc-windows-gnu links with nixpkgs' mingw-w64 gcc (i686-w64-mingw32-gcc). Rust 1.100 ships no
#   rust-mingw for this target, and a plugin's static (+crt-static) std needs mingw's libgcc_eh for
#   unwinding. That gcc's thread model is mcf, so the linker wrapper adds libmcfgthread.a after it, and
#   winpthreads for rustc's -l:libpthread.a. A plugin DLL then imports only system DLLs.
# - i686-unknown-linux-gnu links with clang 21 and lld against nixpkgs' 32-bit glibc and libgcc_s, so its
#   tests run here without a 32-bit gcc. Two stand-ins replace what that gcc would provide: crtbegin*.o
#   (only __dso_handle; lld writes .eh_frame_hdr, so no frame registration) and an empty libgcc.a (the
#   libgcc_s.so linker script names it; Rust's compiler_builtins has the helpers).
# - rust-bindgen (libclang 21) regenerates sdk/rust/bh-sys (tools/bindgen-sdk.sh).
{ pkgs, rust-bin }:
let
  rust = rust-bin.stable."1.100.1".minimal.override {
    extensions = [ "rustfmt" ];
    targets = [ "i686-unknown-linux-gnu" "i686-pc-windows-gnu" ];
  };
  llvm = pkgs.llvmPackages_21;
  clang = llvm.clang-unwrapped;
  lld = llvm.lld;

  glibc32 = pkgs.pkgsi686Linux.glibc;
  gcclib32 = pkgs.pkgsi686Linux.stdenv.cc.cc.lib; # libgcc_s.so.1
  crt32 = pkgs.runCommand "i686-linux-crt-stand-ins" { } ''
    mkdir -p $out/lib && cd $out/lib
    echo 'void *__dso_handle __attribute__((visibility("hidden"))) = &__dso_handle;' > crtbegin.c
    echo 'typedef int bh_empty;' > crtend.c
    for v in "" S T; do
      ${clang}/bin/clang --target=i686-unknown-linux-gnu -O2 -fPIC -c crtbegin.c -o crtbegin$v.o
      ${clang}/bin/clang --target=i686-unknown-linux-gnu -O2 -fPIC -c crtend.c -o crtend$v.o
    done
    rm crtbegin.c crtend.c
    printf '!<arch>\n' > libgcc.a
  '';
  linux32-cc = pkgs.writeShellScriptBin "i686-linux-gnu-cc" ''
    exec ${clang}/bin/clang --target=i686-unknown-linux-gnu --ld-path=${lld}/bin/ld.lld \
      -B${glibc32}/lib -B${crt32}/lib -L${glibc32}/lib -L${crt32}/lib -L${gcclib32}/lib \
      -Wl,--dynamic-linker=${glibc32}/lib/ld-linux.so.2 -Wl,-rpath,${glibc32}/lib:${gcclib32}/lib "$@"
  '';

  mingw32 = pkgs.pkgsCross.mingw32;
  mingw32-cc = pkgs.writeShellScriptBin "i686-windows-gnu-cc" ''
    exec ${mingw32.stdenv.cc}/bin/i686-w64-mingw32-gcc -L${mingw32.windows.pthreads}/lib "$@" \
      -L${mingw32.windows.mcfgthreads}/lib -l:libmcfgthread.a -lntdll -lkernel32
  '';
in
pkgs.mkShell {
  # Not mingw32.stdenv.cc itself: its setup hook would point CC, AR and the rest at mingw for the whole
  # shell. The wrappers name the compilers by path.
  packages = [ rust pkgs.rust-bindgen linux32-cc mingw32-cc ];
  shellHook = ''
    export CARGO_TARGET_I686_UNKNOWN_LINUX_GNU_LINKER=i686-linux-gnu-cc
    export CARGO_TARGET_I686_PC_WINDOWS_GNU_LINKER=i686-windows-gnu-cc
    export CC_i686_unknown_linux_gnu=i686-linux-gnu-cc
    export CC_i686_pc_windows_gnu=i686-windows-gnu-cc
    export BH_CLANG=${clang}/bin/clang
  '';
}
