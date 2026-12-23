# The Linux i686 build of the game (docs/linux.md 4.1, cmake/clang-linux-i686.cmake), merged into the
# dev shell with inputsFrom: i686-linux-gnu-clang and i686-linux-gnu-clang++, clang 21 and lld for
# i686-unknown-linux-gnu against nixpkgs' 32-bit glibc and libstdc++.
#
# - Run time: pkgsi686Linux's glibc and gcc lib (libstdc++.so.6, libgcc_s.so.1), already in the store for
#   the plugin SDK's i686 tests (nix/rust.nix).
# - Headers: glibc's and libstdc++'s x86 headers are bi-arch (Fedora ships one glibc-headers-x86 for i686
#   and x86_64; Debian's i386 multilib adds only gnu/stubs-32.h): the x86_64 glibc.dev and gcc of the same
#   nixpkgs (same versions as the i686 libraries, asserted below), plus gnu/stubs-32.h, which an x86_64
#   glibc doesn't install. So no 32-bit gcc (about 300 MB) for two C++ headers the game includes (<new>,
#   <vector>).
# - The crtbegin*.o stand-ins and empty libgcc.a that nix/rust.nix's i686-linux-gnu-cc links with (here,
#   so both share one copy).
{ pkgs }:
let
  llvm = pkgs.llvmPackages_21;
  clang = llvm.clang-unwrapped;
  lld = llvm.lld;

  glibc32 = pkgs.pkgsi686Linux.glibc;
  gcclib32 = pkgs.pkgsi686Linux.stdenv.cc.cc.lib; # libstdc++.so.6, libgcc_s.so.1
  glibcHeaders = assert pkgs.glibc.version == glibc32.version; pkgs.glibc.dev;
  gcc = pkgs.stdenv.cc.cc;
  cxxHeaders = assert gcc.version == pkgs.pkgsi686Linux.stdenv.cc.cc.version;
    "${gcc}/include/c++/${gcc.version}";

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
  # What an i686 glibc installs and an x86_64 one doesn't (the list of stub functions, for configure
  # scripts; the same as x86_64's).
  stubs32 = pkgs.runCommand "i686-linux-glibc-stubs" { } ''
    mkdir -p $out/include/gnu
    cp ${glibcHeaders}/include/gnu/stubs-64.h $out/include/gnu/stubs-32.h
  '';

  # -nostdlibinc: no host /usr/include; clang's own headers (stddef.h, stdarg.h, float.h) stay.
  # -Qunused-arguments: the link flags below are on every compile too.
  common = ''--target=i686-unknown-linux-gnu --ld-path=${lld}/bin/ld.lld -nostdlibinc -Qunused-arguments'';
  cIncludes = ''-isystem ${stubs32}/include -isystem ${glibcHeaders}/include'';
  link = ''-B${glibc32}/lib -B${crt32}/lib -L${glibc32}/lib -L${crt32}/lib -L${gcclib32}/lib \
      -Wl,--dynamic-linker=${glibc32}/lib/ld-linux.so.2 -Wl,-rpath,${glibc32}/lib:${gcclib32}/lib'';
  cc = pkgs.writeShellScriptBin "i686-linux-gnu-clang" ''
    exec ${clang}/bin/clang ${common} ${cIncludes} ${link} "$@"
  '';
  cxx = pkgs.writeShellScriptBin "i686-linux-gnu-clang++" ''
    exec ${clang}/bin/clang++ ${common} \
      -isystem ${cxxHeaders} -isystem ${cxxHeaders}/x86_64-unknown-linux-gnu ${cIncludes} ${link} "$@"
  '';
in
pkgs.mkShell {
  packages = [ cc cxx ];
  passthru = { inherit crt32; };
}
