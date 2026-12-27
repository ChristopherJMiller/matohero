# The portable build of the game with clang (docs/clang.md). tools/build.py stays the MSVC 7.1
# matching build that reccmp and the counting tools read; this one takes its file list, projects,
# include paths and flags from it (tools/cmakegen.py) and builds into its own directory.
#
#   cmake -S . -B build-clang -G Ninja --toolchain cmake/clang-cl-i686.cmake
#   ninja -C build-clang -j4
#
# The Linux build (docs/linux.md) is the same with --toolchain cmake/clang-linux-i686.cmake into
# build-linux; its flags, port layer and link are cmake/linux.cmake's.
cmake_minimum_required(VERSION 3.25)
project(Bionicle LANGUAGES C CXX)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_C_COMPILER_ID STREQUAL "Clang" OR NOT CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
  message(FATAL_ERROR "This build is for clang; the MSVC 7.1 build is tools/build.py")
endif()
option(BH_TRY_X86_64 "Configure for 8-byte pointers anyway: the 64-bit build attempt (docs/64bit.md 5, step 6d)" OFF)
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
  if(NOT BH_TRY_X86_64)
    message(FATAL_ERROR "32-bit targets only: the game loads its data files in place")
  endif()
  message(WARNING "BH_TRY_X86_64: 8-byte pointers; the game doesn't build for them yet (docs/64bit.md 5, step 6d)")
  add_compile_definitions(BH_TRY_X86_64=1)
endif()
set(_bh_build_py_dir "${CMAKE_SOURCE_DIR}/build")
cmake_path(IS_PREFIX _bh_build_py_dir "${CMAKE_BINARY_DIR}" NORMALIZE _bh_in_build)
if(_bh_in_build OR CMAKE_BINARY_DIR STREQUAL CMAKE_SOURCE_DIR)
  message(FATAL_ERROR "build/ belongs to tools/build.py; configure into build-clang/")
endif()

find_package(Python3 COMPONENTS Interpreter REQUIRED)
set(BH_GENERATED "${CMAKE_BINARY_DIR}/bh-sources.cmake")
set(BH_LINUX OFF)
set(_bh_gen_args)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  set(BH_LINUX ON)
  set(_bh_gen_args --gnu)
endif()
execute_process(COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/cmakegen.py" ${_bh_gen_args} "${BH_GENERATED}"
                RESULT_VARIABLE _bh_rc)
if(_bh_rc)
  message(FATAL_ERROR "tools/cmakegen.py failed")
endif()
include("${BH_GENERATED}")
# Configure again when build.py's lists change or a source appears or goes.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
             "${CMAKE_SOURCE_DIR}/tools/build.py" "${CMAKE_SOURCE_DIR}/tools/cmakegen.py"
             "${CMAKE_SOURCE_DIR}/tools/blobs.py" "${CMAKE_SOURCE_DIR}/tools/vfsoverlay.py")
file(GLOB_RECURSE _bh_watch CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/src/*.c" "${CMAKE_SOURCE_DIR}/src/*.cpp")

# The plugin host and the game's hook points (docs/plugins.md): src/plugin/, which tools/build.py
# never compiles, and BH_PLUGINS=1 for the game, which turns its hook macros (src/plugin/bh_hooks.h)
# from empty statements into calls. Off, the game's code is the same as without plugin support.
option(BH_PLUGINS "Build the plugin host and the hook points (docs/plugins.md)" OFF)
set(BH_PLUGIN_SRC "${CMAKE_SOURCE_DIR}/src/plugin")
set(BH_SDK_INCLUDE "${CMAKE_SOURCE_DIR}/sdk/include")
# The replay harness (docs/replay.md): port/replay, and BH_REPLAY=1 for the game, which turns its seams
# (port/replay/bh_replay.h) on. On by default in both port builds, whatever BH_PLUGINS is; with no
# BH_REPLAY_RECORD or BH_REPLAY_PLAY in the environment the game runs as without it.
option(BH_REPLAY "Build the replay harness and its seams (docs/replay.md)" ON)
# The test aids (docs/running.md, "Test aids"): port/testaids, and BH_TEST_AIDS=1 for the game, which turns its
# seams (port/testaids/bh_testaids.h) on. On by default in both port builds; with no BH_TEST_CHEATS in the
# environment the game runs as without it.
option(BH_TEST_AIDS "Build the test aids (BH_TEST_CHEATS) and their seams (docs/running.md)" ON)

if(BH_LINUX)
  include(cmake/linux.cmake)
  return()
endif()

# What cl 7.1 does by default and clang-cl does not, so both compile the same language.
set(BH_CLANG_FLAGS
  # _MSC_VER 1310 and _MSC_FULL_VER 131006030 (cl 13.10.6030, 7.1 SP1), and the compatibility
  # behaviour clang keys on that version.
  -fms-compatibility-version=13.10.6030
  # wchar_t is a typedef for unsigned short, not a builtin type (/Zc:wchar_t- was 7.1's default):
  # it changes C++ mangling.
  /Zc:wchar_t-
  # No RTTI unless /GR (7.1's default).
  /GR-
  # cl 7.1 does not use signed overflow or a null dereference to delete code the way clang does;
  # the decompiled source is written against cl's code, so clang keeps those too.
  /clang:-fwrapv
  # Keeps `if (this != NULL)` (the list constructors') and the like, as cl does.
  -fno-delete-null-pointer-checks
  # Float arithmetic stays SSE2 scalar, but no vector code of clang's own (the vectorizers, struct
  # copies through xmm registers): it moves the __declspec(align(16)) types (VuVec, VuMtx) with
  # movaps and packed operations, which fault on the unaligned NUMTXs and float arrays the source
  # reads through those types (data loaded in place, globals). cl 7.1 emitted no vector code.
  /clang:-mno-implicit-float
  # C89, as cl 7.1's C: a call to an undeclared function declares it `int f()`.
  "$<$<COMPILE_LANGUAGE:C>:-Wno-error=implicit-function-declaration>"
  # cl takes the address of a temporary (`&(a + b)`); it lives to the end of the full expression
  # in both compilers. Where the source keeps such a pointer past that, it has a named copy
  # under __clang__ instead.
  "$<$<COMPILE_LANGUAGE:CXX>:-Wno-error=address-of-temporary>"
  # C++98, as cl 7.1: an int switch takes HRESULT case labels above INT_MAX, converted.
  "$<$<COMPILE_LANGUAGE:CXX>:-Wno-error=c++11-narrowing>"
  # Noise from the source's idioms, which clang handles as cl does: the layout checks
  # (typedef char chk[(int)&((T *)0)->m == N ? 1 : -1]) fold to constants, string literals
  # convert to char *, and `this != NULL` is kept (above).
  -Wno-vla-extension-static-assert -Wno-gnu-folding-constant -Wno-writable-strings
  -Wno-tautological-undefined-compare
  # Shims for what clang rejects in 7.1's headers or in the source, force-included by this build
  # only (the MSVC build never sees it).
  "/FI${CMAKE_SOURCE_DIR}/cmake/clang-compat.h"
)
# The 2003 headers and libraries are named for a case-insensitive file system (<windows.h> is
# Windows.h, user32.lib is User32.Lib); an overlay lets clang and lld-link find them as cl did.
if(BH_MSVC71)
  include(cmake/msvc71-fixes.cmake)
  set(BH_VFS "${CMAKE_BINARY_DIR}/msvc71-vfs.yaml")
  execute_process(COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/vfsoverlay.py" "${BH_VFS}"
                          ${BH_MSVC71_REPLACE}
                          "${BH_MSVC71}/include" "${BH_MSVC71}/PlatformSDK/Include"
                          "${BH_MSVC71}/lib" "${BH_MSVC71}/PlatformSDK/Lib"
                  RESULT_VARIABLE _bh_rc)
  if(_bh_rc)
    message(FATAL_ERROR "tools/vfsoverlay.py failed")
  endif()
  list(APPEND BH_CLANG_FLAGS "SHELL:-vfsoverlay \"${BH_VFS}\"")
  set(BH_CLANG_LINK_FLAGS "/vfsoverlay:${BH_VFS}")
  # 7.1's CRT objects name a type server PDB (libcmt.pdb beside libcmt.lib) in an older format
  # than lld-link reads ("Unsupported TPI Version", an error under /DEBUG). The same libraries
  # through links in a directory without the PDBs, searched first: lld-link then finds no type
  # server and links without the CRT's types, as it does for any library without its PDB.
  file(GLOB _bh_crt_pdbs "${BH_MSVC71}/lib/*.pdb")
  file(MAKE_DIRECTORY "${CMAKE_BINARY_DIR}/msvc71-lib")
  foreach(pdb IN LISTS _bh_crt_pdbs)
    get_filename_component(_name "${pdb}" NAME_WE)
    if(EXISTS "${BH_MSVC71}/lib/${_name}.lib")
      file(CREATE_LINK "${BH_MSVC71}/lib/${_name}.lib" "${CMAKE_BINARY_DIR}/msvc71-lib/${_name}.lib" SYMBOLIC)
    endif()
  endforeach()
  # Ahead of the toolchain's /libpath (CMAKE_EXE_LINKER_FLAGS comes first on the link line).
  set(CMAKE_EXE_LINKER_FLAGS "\"/libpath:${CMAKE_BINARY_DIR}/msvc71-lib\" ${CMAKE_EXE_LINKER_FLAGS}")
endif()

# What tools/build.py generates at build time, from the same generators, into build-clang/gen
# (docs/running.md, "The standalone exe"; docs/clang.md):
# - tools/blobs.py: the original's opaque data (the D3DX effects, the font, the HLSL) as C
#   initialisers. The sources include them as build/gen/<name>.inc by a path relative to
#   themselves; a VFS overlay serves this build's copies at that path, so it never writes to
#   build/.
# - tools/pools.py --header: the big pools' extents, force-included. Under __clang__ the sources
#   declare those pools whole: clang can't put the MSVC build's reserved rest (pools.obj) after a
#   one-element head (tools/pools.py).
set(BH_GEN "${CMAKE_BINARY_DIR}/gen")
set(BH_BLOB_FILES)
set(_bh_gen_vfs_args)
foreach(name IN LISTS BH_BLOBS)
  list(APPEND BH_BLOB_FILES "${BH_GEN}/${name}.inc")
  list(APPEND _bh_gen_vfs_args --file "${BH_BLOBS_INCLUDED_FROM}/${name}.inc=${BH_GEN}/${name}.inc")
endforeach()
add_custom_command(OUTPUT ${BH_BLOB_FILES}
                   COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/blobs.py" --out "${BH_GEN}"
                   DEPENDS "${CMAKE_SOURCE_DIR}/tools/blobs.py" "${BH_BLOBS_ORIG}"
                   COMMENT "Blobs from orig/Bionicle.exe" VERBATIM)
set(BH_GEN_VFS "${CMAKE_BINARY_DIR}/gen-vfs.yaml")
execute_process(COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/vfsoverlay.py" "${BH_GEN_VFS}"
                        ${_bh_gen_vfs_args}
                RESULT_VARIABLE _bh_rc)
if(_bh_rc)
  message(FATAL_ERROR "tools/vfsoverlay.py failed")
endif()
list(APPEND BH_CLANG_FLAGS "SHELL:-vfsoverlay \"${BH_GEN_VFS}\"")
set(BH_POOLS_H "${BH_GEN}/pools.h")
add_custom_command(OUTPUT "${BH_POOLS_H}"
                   COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/pools.py" --header "${BH_POOLS_H}"
                   DEPENDS "${CMAKE_SOURCE_DIR}/tools/pools.py"
                   COMMENT "Pools' extents (tools/pools.py)" VERBATIM)
list(APPEND BH_CLANG_FLAGS "/FI${BH_POOLS_H}")
add_custom_target(bh_gen DEPENDS ${BH_BLOB_FILES} "${BH_POOLS_H}")

set(BH_OBJECTS)
foreach(t IN LISTS BH_PROJECTS)
  add_library(${t} OBJECT ${${t}_SOURCES})
  add_dependencies(${t} bh_gen)
  target_include_directories(${t} PRIVATE ${${t}_INCLUDES})
  # __FILE__ relative to the project root, as each original project compiled from its own
  # directory (".\\listman.c" there; clang drops the leading ".\\", so "listman.c" here).
  target_compile_options(${t} PRIVATE ${BH_COMMON_FLAGS} ${${t}_FLAGS}
                         "$<$<COMPILE_LANGUAGE:CXX>:${BH_CXX_FLAGS}>" ${BH_CLANG_FLAGS}
                         "/clang:-fmacro-prefix-map=${${t}_ROOT}/=")
  list(APPEND BH_OBJECTS "$<TARGET_OBJECTS:${t}>")
endforeach()

# The plugin host: the loader (LoadLibraryExW) and the game half, with the game's flags and include
# path, and BH_PLUGINS=1 for the game's projects.
if(BH_PLUGINS)
  foreach(t IN LISTS BH_PROJECTS)
    target_compile_definitions(${t} PRIVATE BH_PLUGINS=1)
  endforeach()
  add_library(bh_plugin OBJECT "${BH_PLUGIN_SRC}/loader.c" "${BH_PLUGIN_SRC}/manifest.c" "${BH_PLUGIN_SRC}/game.cpp")
  add_dependencies(bh_plugin bh_gen)
  target_compile_definitions(bh_plugin PRIVATE BH_PLUGINS=1)
  target_include_directories(bh_plugin PRIVATE ${bh_game_INCLUDES} "${BH_SDK_INCLUDE}")
  target_compile_options(bh_plugin PRIVATE ${BH_COMMON_FLAGS} "$<$<COMPILE_LANGUAGE:CXX>:${BH_CXX_FLAGS}>"
                         ${BH_CLANG_FLAGS})
  list(APPEND BH_OBJECTS "$<TARGET_OBJECTS:bh_plugin>")
endif()

# The replay harness: replay.c (the C library only), state.cpp and pads.cpp (the game's flags and include path).
if(BH_REPLAY)
  foreach(t IN LISTS BH_PROJECTS)
    target_compile_definitions(${t} PRIVATE BH_REPLAY=1)
  endforeach()
  add_library(bh_replay OBJECT port/replay/replay.c port/replay/state.cpp port/replay/pads.cpp)
  add_dependencies(bh_replay bh_gen)
  target_compile_definitions(bh_replay PRIVATE BH_REPLAY=1)
  target_include_directories(bh_replay PRIVATE ${bh_game_INCLUDES})
  target_compile_options(bh_replay PRIVATE ${BH_COMMON_FLAGS} "$<$<COMPILE_LANGUAGE:CXX>:${BH_CXX_FLAGS}>"
                         ${BH_CLANG_FLAGS})
  list(APPEND BH_OBJECTS "$<TARGET_OBJECTS:bh_replay>")
endif()

# The test aids: testaids.cpp, with the game's flags and include path.
if(BH_TEST_AIDS)
  foreach(t IN LISTS BH_PROJECTS)
    target_compile_definitions(${t} PRIVATE BH_TEST_AIDS=1)
  endforeach()
  add_library(bh_testaids OBJECT port/testaids/testaids.cpp)
  add_dependencies(bh_testaids bh_gen)
  target_compile_definitions(bh_testaids PRIVATE BH_TEST_AIDS=1)
  target_include_directories(bh_testaids PRIVATE ${bh_game_INCLUDES})
  target_compile_options(bh_testaids PRIVATE ${BH_COMMON_FLAGS} "$<$<COMPILE_LANGUAGE:CXX>:${BH_CXX_FLAGS}>"
                         ${BH_CLANG_FLAGS})
  list(APPEND BH_OBJECTS "$<TARGET_OBJECTS:bh_testaids>")
endif()

# The converting loaders that need the game's C++ headers (port/loaders, docs/64bit.md 5): the game's flags and
# include path.
add_library(bh_loaders OBJECT port/loaders/sceneblocks.cpp port/loaders/checkload.c
            port/loaders/cutscene.c port/loaders/ghg.c port/loaders/scene.c)
add_dependencies(bh_loaders bh_gen)
target_include_directories(bh_loaders PRIVATE ${bh_game_INCLUDES})
target_compile_options(bh_loaders PRIVATE ${BH_COMMON_FLAGS} "$<$<COMPILE_LANGUAGE:CXX>:${BH_CXX_FLAGS}>"
                       ${BH_CLANG_FLAGS})
list(APPEND BH_OBJECTS "$<TARGET_OBJECTS:bh_loaders>")

# The port's diagnostic lines on stderr and in BH_LOG_FILE (port/diag/diag.c, the C library only): the level-change
# lines, the replay harness's, the test aids' and the plugin host's call it.
add_library(bh_diag OBJECT port/diag/diag.c)
target_compile_options(bh_diag PRIVATE ${BH_COMMON_FLAGS} ${BH_CLANG_FLAGS})
add_dependencies(bh_diag bh_gen)
list(APPEND BH_OBJECTS "$<TARGET_OBJECTS:bh_diag>")

# Glue between clang's code and MSVC 7.1's CRT (port/msvc71): the C++ EH handler clang's tables
# name, for 7.1's.
if(BH_MSVC71)
  add_library(bh_port_msvc71 OBJECT port/msvc71/cxxframehandler3.c)
  target_compile_options(bh_port_msvc71 PRIVATE ${BH_COMMON_FLAGS} ${BH_CLANG_FLAGS})
  add_dependencies(bh_port_msvc71 bh_gen)
  list(APPEND BH_OBJECTS "$<TARGET_OBJECTS:bh_port_msvc71>")
endif()

# Import libraries for the DLLs the 2003 SDK has none for (tools/lib/*.def), as tools/build.py
# makes them, with llvm-lib.
set(BH_IMPLIBS)
foreach(def IN LISTS BH_IMPLIB_DEFS)
  get_filename_component(_name "${def}" NAME_WE)
  set(_lib "${CMAKE_BINARY_DIR}/lib/${_name}.lib")
  add_custom_command(OUTPUT "${_lib}"
                     COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/implib.py"
                             --llvm-lib "${CMAKE_AR}" "${def}" "${_lib}"
                     DEPENDS "${def}" "${CMAKE_SOURCE_DIR}/tools/implib.py"
                     COMMENT "Import library ${_name}.lib" VERBATIM)
  list(APPEND BH_IMPLIBS "${_lib}")
endforeach()
add_custom_target(bh_implibs DEPENDS ${BH_IMPLIBS})

add_executable(Bionicle WIN32 ${BH_OBJECTS})
set_target_properties(Bionicle PROPERTIES LINKER_LANGUAGE CXX
                      RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
add_dependencies(Bionicle bh_implibs)
target_link_options(Bionicle PRIVATE ${BH_LINK_FLAGS} ${BH_CLANG_LINK_FLAGS}
  # The startup link.exe 7.1 takes for /SUBSYSTEM:WINDOWS, pulled in first: lld-link looks for
  # the entry point only after the objects' references are resolved, by which time the CRT's
  # own references (_amsg_exit, from crt0dat.obj) have loaded the console startup, crt0.obj,
  # which defines the same symbols as wincrt0.obj.
  /include:_WinMainCRTStartup
  # link.exe 7.1's defaults where lld-link's differ, as the shipped exe has them: subsystem 4.0
  # (lld-link: 6.0), no DEP or terminal-server flags, no manifest, and no safe exception handler
  # table (lld-link makes one for x86 by default; the original's load config has none).
  /SUBSYSTEM:WINDOWS,4.0 /NXCOMPAT:NO /TSAWARE:NO /MANIFEST:NO /SAFESEH:NO
  "/MAP:${CMAKE_BINARY_DIR}/Bionicle.map")
target_link_libraries(Bionicle PRIVATE ${BH_SYSTEM_LIBS} ${BH_IMPLIBS})
