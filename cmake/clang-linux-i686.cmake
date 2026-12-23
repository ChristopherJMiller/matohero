# Toolchain for the Linux build of the game, 32-bit (docs/linux.md 4.1): clang 21 and lld for
# i686-unknown-linux-gnu with 32-bit glibc and libstdc++, through the dev shell's wrappers
# (nix/linux32.nix: i686-linux-gnu-clang, i686-linux-gnu-clang++).
#
#   cmake -S . -B build-linux -G Ninja --toolchain cmake/clang-linux-i686.cmake
#   ninja -C build-linux -j4

set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR i686)

find_program(CMAKE_C_COMPILER NAMES i686-linux-gnu-clang REQUIRED)
find_program(CMAKE_CXX_COMPILER NAMES i686-linux-gnu-clang++ REQUIRED)
set(CMAKE_ASM_COMPILER "${CMAKE_C_COMPILER}")

# Compiler checks build static libraries only; the game's link reports its own errors.
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

# The game's flags come from tools/build.py (tools/cmakegen.py --gnu) and cmake/linux.cmake: leave
# CMAKE_BUILD_TYPE empty, so no per-configuration defaults (-O3 -DNDEBUG) are added.
