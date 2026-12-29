# Toolchain for the Linux release build, 64-bit (docs/linux.md 4.5): clang-linux-i686-release.cmake's for x86_64.
# port/deps/sysroot.sh --arch amd64 unpacks Debian 11's amd64 glibc 2.31, GCC 10's libstdc++ and libgcc and the X11
# libraries into build/sysroot/debian11-amd64; port/deps/build.sh with BH_ARCH=x86_64 and BH_SYSROOT builds the
# libraries against it into build/deps64-rel, with build/deps64-rel/bin/x86_64-linux-gnu-clang and -clang++ (clang
# 21 and lld with --sysroot, libgcc and libstdc++ linked statically, a build ID, /lib64/ld-linux-x86-64.so.2 as the
# loader). The game is the same source with the same flags (cmake/linux.cmake) as the 64-bit build
# (cmake/clang-linux-x86_64.cmake, docs/64bit.md): this toolchain turns BH_TRY_X86_64 on for itself, the dev
# build keeps it opt-in (decision 63).
#
#   port/deps/sysroot.sh --arch amd64
#   BH_ARCH=x86_64 BH_DEPS=build/deps64-rel BH_SYSROOT=build/sysroot/debian11-amd64 port/deps/build.sh
#   cmake -S . -B build-linux64-rel -G Ninja --toolchain cmake/clang-linux-x86_64-release.cmake
#   ninja -C build-linux64-rel -j2
#   port/package/package.sh --release --arch x86_64      # build/package-rel/bionicle-heroes-linux-x86_64

get_filename_component(_bh_root "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
set(BH_DEPS_DIR "${_bh_root}/build/deps64-rel" CACHE PATH "The x86_64 release build's libraries and compilers (port/deps/build.sh, BH_ARCH=x86_64, BH_SYSROOT)")
set(BH_TRY_X86_64 ON CACHE BOOL "The 64-bit build (docs/64bit.md): on for the x86_64 release package")

# The compiler checks' projects read this file again: they get BH_DEPS_DIR too (a -DBH_DEPS_DIR elsewhere than the
# default: port/container/release.sh's).
list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES BH_DEPS_DIR)

set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR x86_64)

foreach(_bh_cc x86_64-linux-gnu-clang x86_64-linux-gnu-clang++)
  if(NOT EXISTS "${BH_DEPS_DIR}/bin/${_bh_cc}")
    message(FATAL_ERROR "No ${BH_DEPS_DIR}/bin/${_bh_cc}: run port/deps/build.sh with BH_ARCH=x86_64, BH_SYSROOT and BH_DEPS (docs/linux.md 4.5)")
  endif()
endforeach()
set(CMAKE_C_COMPILER "${BH_DEPS_DIR}/bin/x86_64-linux-gnu-clang")
set(CMAKE_CXX_COMPILER "${BH_DEPS_DIR}/bin/x86_64-linux-gnu-clang++")
set(CMAKE_ASM_COMPILER "${CMAKE_C_COMPILER}")

# As clang-linux-i686.cmake: static libraries for the compiler checks, no per-configuration flags.
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
