# Toolchain for the Linux release build, 32-bit (docs/linux.md 4.5): the dev build's (clang-linux-i686.cmake), with
# the compilers and libraries that need glibc 2.31 at most. port/deps/sysroot.sh unpacks Debian 11's i386 glibc 2.31,
# GCC 10's libstdc++ and libgcc and the X11 libraries into build/sysroot/debian11-i386; port/deps/build.sh with
# BH_SYSROOT builds the libraries against it into build/deps-rel, with build/deps-rel/bin/i686-linux-gnu-clang and
# -clang++ (the dev shell's clang 21 and lld with --sysroot, libgcc and libstdc++ linked statically, a build ID,
# /lib/ld-linux.so.2 as the loader). The game is the same source with the same flags (cmake/linux.cmake).
#
#   port/deps/sysroot.sh
#   BH_DEPS=build/deps-rel BH_SYSROOT=build/sysroot/debian11-i386 port/deps/build.sh
#   cmake -S . -B build-linux-rel -G Ninja --toolchain cmake/clang-linux-i686-release.cmake
#   ninja -C build-linux-rel -j2
#   port/package/package.sh --release       # build/package-rel/: stripped, checked for glibc 2.31

get_filename_component(_bh_root "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
set(BH_DEPS_DIR "${_bh_root}/build/deps-rel" CACHE PATH "The release build's libraries and compilers (port/deps/build.sh, BH_SYSROOT)")

# The compiler checks' projects read this file again: they get BH_DEPS_DIR too (a -DBH_DEPS_DIR elsewhere than the
# default: port/container/release.sh's).
list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES BH_DEPS_DIR)

set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR i686)

foreach(_bh_cc i686-linux-gnu-clang i686-linux-gnu-clang++)
  if(NOT EXISTS "${BH_DEPS_DIR}/bin/${_bh_cc}")
    message(FATAL_ERROR "No ${BH_DEPS_DIR}/bin/${_bh_cc}: run port/deps/build.sh with BH_SYSROOT and BH_DEPS (docs/linux.md 4.5)")
  endif()
endforeach()
set(CMAKE_C_COMPILER "${BH_DEPS_DIR}/bin/i686-linux-gnu-clang")
set(CMAKE_CXX_COMPILER "${BH_DEPS_DIR}/bin/i686-linux-gnu-clang++")
set(CMAKE_ASM_COMPILER "${CMAKE_C_COMPILER}")

# As clang-linux-i686.cmake: static libraries for the compiler checks, no per-configuration flags.
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
