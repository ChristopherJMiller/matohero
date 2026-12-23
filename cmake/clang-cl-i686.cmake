# Toolchain for the clang build of the game for 32-bit Windows (docs/clang.md): clang-cl and
# lld-link from PATH (the dev shell's), against the same MSVC 7.1 SP1 CRT, C++ library headers and
# Platform SDK that tools/build.py compiles with (toolchain/msvc71, made by tools/setup_msvc.py).
#
#   cmake -S . -B build-clang -G Ninja --toolchain cmake/clang-cl-i686.cmake
#   ninja -C build-clang -j4

set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR X86)

set(BH_TARGET i686-pc-windows-msvc)
set(CMAKE_C_COMPILER clang-cl)
set(CMAKE_CXX_COMPILER clang-cl)
set(CMAKE_C_COMPILER_TARGET ${BH_TARGET})
set(CMAKE_CXX_COMPILER_TARGET ${BH_TARGET})
find_program(CMAKE_LINKER NAMES lld-link REQUIRED)
find_program(CMAKE_AR NAMES llvm-lib REQUIRED)
find_program(CMAKE_RC_COMPILER NAMES llvm-rc)
find_program(CMAKE_MT NAMES llvm-mt)

# MSVC 7.1's headers and libraries, nothing from the host: /X drops %INCLUDE%, -imsvc adds the
# 2003 directories as system headers (after clang's own resource headers: stddef.h, stdarg.h,
# float.h and intrin.h are clang's, and include MSVC's where they have one).
set(BH_MSVC71 "${CMAKE_CURRENT_LIST_DIR}/../toolchain/msvc71" CACHE PATH "MSVC 7.1 SP1 tree (tools/setup_msvc.py)")
get_filename_component(BH_MSVC71 "${BH_MSVC71}" ABSOLUTE)
set(BH_TOOLCHAIN_FLAGS "/X -imsvc \"${BH_MSVC71}/include\" -imsvc \"${BH_MSVC71}/PlatformSDK/Include\"")
set(BH_TOOLCHAIN_LINK_FLAGS "/machine:X86 \"/libpath:${BH_MSVC71}/lib\" \"/libpath:${BH_MSVC71}/PlatformSDK/Lib\"")

# Compiler checks build static libraries only: a test program linked against 2003's CRT says
# nothing about the game's link, which reports its own errors.
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

# CMake's defaults for MSVC-like compilers (/DWIN32 /D_WINDOWS /GR /EHsc, /MD, /Zi, per-config
# /O2 /DNDEBUG and incremental links) are replaced by the toolchain's alone: the game's flags
# come from tools/build.py through tools/cmakegen.py.
set(CMAKE_USER_MAKE_RULES_OVERRIDE "${CMAKE_CURRENT_LIST_DIR}/clang-cl-rules.cmake")
