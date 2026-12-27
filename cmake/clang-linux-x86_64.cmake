# Toolchain for a 64-bit Linux build attempt (docs/64bit.md 5, steps 6d and 7): clang 21 and lld for
# x86_64-unknown-linux-gnu with the dev shell's own (x86_64) glibc and libstdc++, and the x86_64 libraries
# in build/deps64 (BH_ARCH=x86_64 port/deps/build.sh). Not a working game yet: CMakeLists.txt stops on
# 8-byte pointers unless BH_TRY_X86_64 is on (docs/64bit.md says how far it gets).
#
#   BH_ARCH=x86_64 port/deps/build.sh
#   cmake -S . -B build-linux64 -G Ninja --toolchain cmake/clang-linux-x86_64.cmake -DBH_TRY_X86_64=ON
#   ninja -C build-linux64 -j2
#
# The dev shell's clang is unwrapped (the i686 build goes through nix/linux32.nix's wrappers); the
# header and library folders come from the shell's native compiler (cc, c++), asked here.

get_filename_component(_bh_root "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
set(BH_DEPS_DIR "${_bh_root}/build/deps64" CACHE PATH "The x86_64 libraries (BH_ARCH=x86_64 port/deps/build.sh)")

set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR x86_64)

find_program(CMAKE_C_COMPILER NAMES clang REQUIRED)
find_program(CMAKE_CXX_COMPILER NAMES clang++ REQUIRED)
set(CMAKE_ASM_COMPILER "${CMAKE_C_COMPILER}")
find_program(BH_NATIVE_CC NAMES cc gcc REQUIRED)
find_program(BH_NATIVE_CXX NAMES c++ g++ REQUIRED)
find_program(BH_LLD NAMES ld.lld REQUIRED)

# The include folders the native compiler searches, in its order, but gcc's own (lib/gcc/...: its
# stddef.h, cpuid.h, intrinsics), which clang has in its resource folder.
function(bh_native_includes compiler lang out)
  execute_process(COMMAND "${compiler}" -x ${lang} -E -v /dev/null OUTPUT_QUIET ERROR_VARIABLE _v)
  string(REGEX REPLACE ".*#include <\\.\\.\\.> search starts here:\n(.*)\nEnd of search list.*" "\\1" _v "${_v}")
  string(REPLACE "\n" ";" _v "${_v}")
  set(_flags "")
  foreach(_d IN LISTS _v)
    string(STRIP "${_d}" _d)
    if(_d AND NOT _d MATCHES "/lib/gcc/")
      string(APPEND _flags " -isystem \"${_d}\"")
    endif()
  endforeach()
  set(${out} "${_flags}" PARENT_SCOPE)
endfunction()

function(bh_native_dir compiler arg out)
  execute_process(COMMAND "${compiler}" ${arg} OUTPUT_VARIABLE _f OUTPUT_STRIP_TRAILING_WHITESPACE)
  get_filename_component(_d "${_f}" DIRECTORY)
  set(${out} "${_d}" PARENT_SCOPE)
endfunction()

bh_native_includes("${BH_NATIVE_CC}" c _bh_c_inc)
bh_native_includes("${BH_NATIVE_CXX}" c++ _bh_cxx_inc)
bh_native_dir("${BH_NATIVE_CC}" -print-file-name=crt1.o _bh_libc)
bh_native_dir("${BH_NATIVE_CC}" -print-libgcc-file-name _bh_gcc)
bh_native_dir("${BH_NATIVE_CXX}" -print-file-name=libstdc++.so _bh_libstdcxx)

set(_bh_target "--target=x86_64-unknown-linux-gnu -nostdlibinc -Qunused-arguments")
set(CMAKE_C_FLAGS_INIT "${_bh_target}${_bh_c_inc}")
set(CMAKE_CXX_FLAGS_INIT "${_bh_target}${_bh_cxx_inc}")
set(CMAKE_ASM_FLAGS_INIT "${_bh_target}")
set(_bh_link "--ld-path=${BH_LLD} --gcc-install-dir=${_bh_gcc} -B${_bh_libc} -L${_bh_libc} -L${_bh_libstdcxx}")
string(APPEND _bh_link " -Wl,--dynamic-linker=${_bh_libc}/ld-linux-x86-64.so.2 -Wl,-rpath,${_bh_libc}:${_bh_libstdcxx}")
set(CMAKE_EXE_LINKER_FLAGS_INIT "${_bh_link}")
set(CMAKE_SHARED_LINKER_FLAGS_INIT "${_bh_link}")

# As the i686 toolchain: compiler checks build static libraries only.
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
