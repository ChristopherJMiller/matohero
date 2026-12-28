# The Linux build of the game (docs/linux.md 4.1), included by CMakeLists.txt for the
# cmake/clang-linux-i686.cmake toolchain. tools/cmakegen.py --gnu has written the sources, projects,
# include paths and tools/build.py's flags (translated for clang's GNU driver) into BH_GENERATED;
# this adds the language flags both clang builds share, the Linux-only ones, the port layer
# (port/) and the link.
#
#   cmake -S . -B build-linux -G Ninja --toolchain cmake/clang-linux-i686.cmake
#   ninja -C build-linux -j4          # build-linux/bionicle (ELF, i686)

enable_language(ASM)
set(BH_PORT "${CMAKE_SOURCE_DIR}/port")
if(CMAKE_SIZEOF_VOID_P EQUAL 4)
  set(BH_MARCH -march=pentium4)
else()
  set(BH_MARCH -march=x86-64)
endif()

# Both the decompiled source and the port layer.
set(BH_LINUX_LANG_FLAGS
  # __int64, __declspec, MSVC's keywords and pragmas. (The `__asm { }` blocks are cl's only since
  # step 3 of docs/64bit.md: this build compiles C for them.)
  -fms-extensions
  # cl 7.1's semantics, as in the clang-cl build: no code deleted on signed overflow or a null
  # dereference, no type-based alias analysis, no thread-safe statics.
  -fwrapv -fno-delete-null-pointer-checks -fno-strict-aliasing -fno-threadsafe-statics
  # SSE2 scalar float, as the clang-cl build (both clang builds round alike; plain x87 keeps
  # 80-bit intermediates, unlike either Windows build).
  # (x86-64 on the 64-bit build attempt, BH_TRY_X86_64: pentium4 is a 32-bit CPU.)
  ${BH_MARCH} -mfpmath=sse
  # Position-independent, clang's default on Linux (-fPIE, and -pie at the link): the -fno-pic and
  # -no-pie that were here served the __asm blocks, which addressed globals absolutely; they are C
  # in this build since step 3 of docs/64bit.md (dropped in s64c, 64bit.md 3.1).
  # C89 as cl 7.1's C (gnu89: a non-static inline function is also an external definition, as
  # cl keeps one for other files). C++14 as the clang-cl build (its default): the source compiles
  # as both.
  "$<$<COMPILE_LANGUAGE:C>:-std=gnu89>"
  "$<$<COMPILE_LANGUAGE:CXX>:-std=gnu++14>"
  # 7.1 has no RTTI unless /GR.
  "$<$<COMPILE_LANGUAGE:CXX>:-fno-rtti>"
)

# The decompiled source only (docs/linux.md 4.3, decision 9 (b)): cl's struct layout rules. i386
# SysV aligns double and long long to 4 inside structs and lays out bit-fields its own way; cl
# aligns them to 8 and packs bit-fields by type. Never the port layer, which calls glibc with
# glibc's structs.
set(BH_GAME_FLAGS
  -malign-double -mms-bitfields
  # No vector code of clang's own (struct copies through xmm registers, the vectorizers): it moves
  # the __declspec(align(16)) types (VuVec, VuMtx) with movaps, which faults on the plain NUMTXs and
  # float arrays the source reads through them (`*(VuMtx *)&numtx_identity` in GenWeapon::Reset,
  # 4-aligned here). Float arithmetic stays SSE2 scalar. clang2's clang-cl build has the same flag
  # (its docs/clang.md, not merged yet); cl 7.1 emitted no vector code.
  -mno-implicit-float
  # As the clang-cl build (CMakeLists.txt, BH_CLANG_FLAGS): C89 implicit declarations,
  # addresses of temporaries, HRESULT case labels above INT_MAX.
  "$<$<COMPILE_LANGUAGE:C>:-Wno-error=implicit-function-declaration>"
  "$<$<COMPILE_LANGUAGE:CXX>:-Wno-error=address-of-temporary>"
  "$<$<COMPILE_LANGUAGE:CXX>:-Wno-error=c++11-narrowing>"
  -Wno-vla-extension-static-assert -Wno-gnu-folding-constant -Wno-writable-strings
  -Wno-tautological-undefined-compare
  # Expected on Linux: #pragma comment(linker), __declspec(dllimport), MSVC-only pragmas.
  -Wno-ignored-pragmas -Wno-ignored-attributes -Wno-unknown-pragmas
  # -mms-bitfields on classes with bases or virtual functions: cl's rules are what is wanted.
  -Wno-incompatible-ms-struct
  "SHELL:-include \"${BH_PORT}/include/bh-linux.h\""
  # The big pools' extents (tools/pools.py --header): under __clang__ the sources declare those
  # pools whole, where tools/build.py's link reserves the rest after a one-element head.
  "SHELL:-include \"${CMAKE_BINARY_DIR}/gen/pools.h\""
)

# The game's own <windows.h>, <dsound.h>, ... (port/include), after each project's include path.
foreach(t IN LISTS BH_PROJECTS)
  add_library(${t} OBJECT ${${t}_SOURCES})
  target_include_directories(${t} PRIVATE ${${t}_INCLUDES} "${BH_PORT}/include")
  # __FILE__ relative to the project root, as each original project compiled from its own
  # directory (".\\listman.c" there; "listman.c" here, as in the clang-cl build).
  target_compile_options(${t} PRIVATE ${BH_COMMON_FLAGS} ${${t}_FLAGS}
                         "$<$<COMPILE_LANGUAGE:CXX>:${BH_CXX_FLAGS}>" ${BH_LINUX_LANG_FLAGS} ${BH_GAME_FLAGS}
                         "-fmacro-prefix-map=${${t}_ROOT}/=")
  list(APPEND BH_OBJECTS "$<TARGET_OBJECTS:${t}>")
endforeach()

# The original's data blobs (build/gen/*.inc), included by the sources by a path relative to
# themselves (tools/blobs.py, shared with tools/build.py; written only when missing or stale).
execute_process(COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/blobs.py" RESULT_VARIABLE _bh_rc)
if(_bh_rc)
  message(FATAL_ERROR "tools/blobs.py failed")
endif()

# The big pools' extents, force-included (BH_GAME_FLAGS). No section tricks: under __clang__ the
# pools are declared whole and PCInitGraphicsCaps clears the feature block global by global
# (tools/pools.py, docs/clang.md), so this build needs neither the rests nor a linker script.
set(BH_POOLS_H "${CMAKE_BINARY_DIR}/gen/pools.h")
add_custom_command(OUTPUT "${BH_POOLS_H}"
                   COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/pools.py" --header "${BH_POOLS_H}"
                   DEPENDS "${CMAKE_SOURCE_DIR}/tools/pools.py"
                   COMMENT "Pools' extents (tools/pools.py --header)" VERBATIM)
add_custom_target(bh_gen DEPENDS "${BH_POOLS_H}")
foreach(t IN LISTS BH_PROJECTS)
  add_dependencies(${t} bh_gen)
endforeach()

# The port's libraries (docs/linux.md 4.2): SDL3, DXVK native's d3d9 and FFmpeg's Bink decoder, i686,
# built into build/deps by port/deps/build.sh (each prefix can be set to another build; the release toolchain,
# cmake/clang-linux-i686-release.cmake, sets BH_DEPS_DIR to build/deps-rel).
set(BH_DEPS_DIR "${CMAKE_SOURCE_DIR}/build/deps" CACHE PATH "port/deps/build.sh's folder (BH_DEPS)")
set(BH_SDL3_PREFIX "${BH_DEPS_DIR}/sdl3" CACHE PATH "SDL3 for i686 (include/, lib/)")
set(BH_DXVK_PREFIX "${BH_DEPS_DIR}/dxvk" CACHE PATH "DXVK native for i686 (lib/libdxvk_d3d9.so)")
set(BH_FFMPEG_PREFIX "${BH_DEPS_DIR}/ffmpeg" CACHE PATH "FFmpeg for i686 (libavformat, libavcodec)")
find_library(BH_SDL3_LIB SDL3 PATHS "${BH_SDL3_PREFIX}/lib" NO_DEFAULT_PATH REQUIRED)
find_library(BH_DXVK_D3D9_LIB dxvk_d3d9 PATHS "${BH_DXVK_PREFIX}/lib" NO_DEFAULT_PATH REQUIRED)
set(BH_VKD3D_PREFIX "${BH_DEPS_DIR}/vkd3d" CACHE PATH "vkd3d-shader for i686 (lib/libvkd3d-shader.so)")
find_library(BH_VKD3D_SHADER_LIB vkd3d-shader PATHS "${BH_VKD3D_PREFIX}/lib" NO_DEFAULT_PATH REQUIRED)
foreach(_lib avformat avcodec avutil)
  find_library(BH_${_lib}_LIB ${_lib} PATHS "${BH_FFMPEG_PREFIX}/lib" NO_DEFAULT_PATH REQUIRED)
  list(APPEND BH_FFMPEG_LIBS "${BH_${_lib}_LIB}")
endforeach()

# The port layer: Win32/DirectX stand-ins (port/shim), D3DX (port/bhdx9), Bink (port/bink), the audio mixer and
# the music decoder (port/mixer), the entry point, the window and the event pump (port/sdl) and the diagnostic lines'
# BH_LOG_FILE (port/diag), compiled without the layout flags.
file(GLOB BH_PORT_SOURCES CONFIGURE_DEPENDS "${BH_PORT}/shim/*.c" "${BH_PORT}/sdl/*.c" "${BH_PORT}/bhdx9/core.c"
     "${BH_PORT}/bhdx9/math.c" "${BH_PORT}/bink/*.c" "${BH_PORT}/mixer/*.c" "${BH_PORT}/diag/*.c")
add_library(bh_port OBJECT ${BH_PORT_SOURCES})
target_include_directories(bh_port PRIVATE "${BH_PORT}/include" "${BH_SDL3_PREFIX}/include" "${BH_FFMPEG_PREFIX}/include")
target_compile_options(bh_port PRIVATE -O2 -g ${BH_LINUX_LANG_FLAGS} -Wall -Wno-unused-parameter)
# stb_vorbis as it comes (its own warnings aren't ours to fix).
set_source_files_properties("${BH_PORT}/mixer/stb_vorbis.c" PROPERTIES COMPILE_OPTIONS "-w")

# bhdx9's effects, constant tables, compiler and textures (port/bhdx9: the Wine files in wine/ and ours beside
# them), against DXVK native's Windows and DirectX headers (mingw-w64's d3d9 and d3dx9 headers, with their C
# interfaces) instead of port/include, and vkd3d-shader's.
file(GLOB BH_DX9_SOURCES CONFIGURE_DEPENDS "${BH_PORT}/bhdx9/wine/*.c" "${BH_PORT}/bhdx9/debug.c"
     "${BH_PORT}/bhdx9/compile.c" "${BH_PORT}/bhdx9/fx2.c" "${BH_PORT}/bhdx9/dxt.c")
add_library(bh_dx9 OBJECT ${BH_DX9_SOURCES})
target_include_directories(bh_dx9 PRIVATE "${BH_PORT}/bhdx9/include" "${BH_PORT}/bhdx9/wine"
                           "${BH_DXVK_PREFIX}/include/dxvk" "${BH_VKD3D_PREFIX}/include")
target_compile_options(bh_dx9 PRIVATE -O2 -g -std=gnu11 ${BH_MARCH} -mfpmath=sse -fwrapv
                       -fno-strict-aliasing "SHELL:-include \"${BH_PORT}/bhdx9/include/bhdx9_wine.h\""
                       -Wall -Wno-unused-parameter -Wno-missing-declarations -Wno-pragma-pack
                       -Wno-unused-but-set-variable -Wno-unused-variable)

# The shader precompile (port/precomp, docs/linux.md 1.28): a proxy of DXVK's d3d9 device, C++ against DXVK native's
# headers as bhdx9.
add_library(bh_precomp OBJECT "${BH_PORT}/precomp/precomp.cpp" "${BH_PORT}/precomp/calllog.cpp")
target_include_directories(bh_precomp PRIVATE "${BH_DXVK_PREFIX}/include/dxvk")
target_compile_options(bh_precomp PRIVATE -O2 -g -std=gnu++17 -fno-rtti -fno-exceptions ${BH_MARCH} -mfpmath=sse
                       -fwrapv -fno-strict-aliasing -Wall -Wno-unused-parameter -Wno-pragma-pack)

# Port files that use the game's structs (port/shim/*.cpp): the game's flags and include path.
file(GLOB BH_PORT_GAME_SOURCES CONFIGURE_DEPENDS "${BH_PORT}/shim/*.cpp")
add_library(bh_port_game OBJECT ${BH_PORT_GAME_SOURCES})
target_include_directories(bh_port_game PRIVATE ${bh_game_INCLUDES} "${BH_PORT}/include")
target_compile_options(bh_port_game PRIVATE -O2 -g ${BH_LINUX_LANG_FLAGS} ${BH_GAME_FLAGS})
add_dependencies(bh_port_game bh_gen)

# The plugin host (docs/plugins.md): loader.c and manifest.c as the port layer is compiled (they call
# glibc and dlopen, and include no game header), game.cpp with the game's flags; BH_PLUGINS=1 for the
# game's projects, which turns the hook macros into calls.
if(BH_PLUGINS)
  foreach(t IN LISTS BH_PROJECTS)
    target_compile_definitions(${t} PRIVATE BH_PLUGINS=1)
  endforeach()
  add_library(bh_plugin_host OBJECT "${BH_PLUGIN_SRC}/loader.c" "${BH_PLUGIN_SRC}/manifest.c")
  target_compile_definitions(bh_plugin_host PRIVATE BH_PLUGINS=1)
  target_include_directories(bh_plugin_host PRIVATE "${BH_SDK_INCLUDE}")
  target_compile_options(bh_plugin_host PRIVATE -O2 -g ${BH_LINUX_LANG_FLAGS} "$<$<COMPILE_LANGUAGE:C>:-std=gnu11>"
                         -Wall -Wno-unused-parameter)
  add_library(bh_plugin_game OBJECT "${BH_PLUGIN_SRC}/game.cpp")
  add_dependencies(bh_plugin_game bh_gen)
  target_include_directories(bh_plugin_game PRIVATE ${bh_game_INCLUDES} "${BH_PORT}/include")
  target_compile_options(bh_plugin_game PRIVATE ${BH_COMMON_FLAGS} "$<$<COMPILE_LANGUAGE:CXX>:${BH_CXX_FLAGS}>"
                         ${BH_LINUX_LANG_FLAGS} ${BH_GAME_FLAGS})
  list(APPEND BH_OBJECTS "$<TARGET_OBJECTS:bh_plugin_host>" "$<TARGET_OBJECTS:bh_plugin_game>")
endif()

# The replay harness (docs/replay.md): replay.c as the port layer is compiled (it calls only the C library),
# state.cpp with the game's flags; BH_REPLAY=1 for the game's projects, which turns its seams on.
if(BH_REPLAY)
  foreach(t IN LISTS BH_PROJECTS)
    target_compile_definitions(${t} PRIVATE BH_REPLAY=1)
  endforeach()
  target_compile_definitions(bh_port_game PRIVATE BH_REPLAY=1)  # shim/game.cpp: the device change's seam
  add_library(bh_replay OBJECT "${BH_PORT}/replay/replay.c")
  target_compile_definitions(bh_replay PRIVATE BH_REPLAY=1)
  target_compile_options(bh_replay PRIVATE -O2 -g ${BH_LINUX_LANG_FLAGS} -Wall -Wno-unused-parameter)
  add_library(bh_replay_game OBJECT "${BH_PORT}/replay/state.cpp" "${BH_PORT}/replay/pads.cpp")
  add_dependencies(bh_replay_game bh_gen)
  target_compile_definitions(bh_replay_game PRIVATE BH_REPLAY=1)
  target_include_directories(bh_replay_game PRIVATE ${bh_game_INCLUDES} "${BH_PORT}/include")
  target_compile_options(bh_replay_game PRIVATE ${BH_COMMON_FLAGS} "$<$<COMPILE_LANGUAGE:CXX>:${BH_CXX_FLAGS}>"
                         ${BH_LINUX_LANG_FLAGS} ${BH_GAME_FLAGS})
  list(APPEND BH_OBJECTS "$<TARGET_OBJECTS:bh_replay>" "$<TARGET_OBJECTS:bh_replay_game>")
endif()

# The test aids (docs/running.md, "Test aids"): testaids.cpp with the game's flags; BH_TEST_AIDS=1 for the game's
# projects, which turns its seams on.
if(BH_TEST_AIDS)
  foreach(t IN LISTS BH_PROJECTS)
    target_compile_definitions(${t} PRIVATE BH_TEST_AIDS=1)
  endforeach()
  add_library(bh_testaids OBJECT "${BH_PORT}/testaids/testaids.cpp")
  add_dependencies(bh_testaids bh_gen)
  target_compile_definitions(bh_testaids PRIVATE BH_TEST_AIDS=1)
  target_include_directories(bh_testaids PRIVATE ${bh_game_INCLUDES} "${BH_PORT}/include")
  target_compile_options(bh_testaids PRIVATE ${BH_COMMON_FLAGS} "$<$<COMPILE_LANGUAGE:CXX>:${BH_CXX_FLAGS}>"
                         ${BH_LINUX_LANG_FLAGS} ${BH_GAME_FLAGS})
  list(APPEND BH_OBJECTS "$<TARGET_OBJECTS:bh_testaids>")
endif()

# The converting loaders that need the game's C++ headers (port/loaders, docs/64bit.md 5): the game's flags.
add_library(bh_loaders OBJECT "${BH_PORT}/loaders/sceneblocks.cpp" "${BH_PORT}/loaders/checkload.c"
            "${BH_PORT}/loaders/cutscene.c" "${BH_PORT}/loaders/ghg.c" "${BH_PORT}/loaders/scene.c")
add_dependencies(bh_loaders bh_gen)
target_include_directories(bh_loaders PRIVATE ${bh_game_INCLUDES} "${BH_PORT}/include")
target_compile_options(bh_loaders PRIVATE ${BH_COMMON_FLAGS} "$<$<COMPILE_LANGUAGE:CXX>:${BH_CXX_FLAGS}>"
                       ${BH_LINUX_LANG_FLAGS} ${BH_GAME_FLAGS})
list(APPEND BH_OBJECTS "$<TARGET_OBJECTS:bh_loaders>")

add_executable(bionicle ${BH_OBJECTS} $<TARGET_OBJECTS:bh_port> $<TARGET_OBJECTS:bh_dx9> $<TARGET_OBJECTS:bh_port_game>
               $<TARGET_OBJECTS:bh_precomp>)
set_target_properties(bionicle PROPERTIES LINKER_LANGUAGE CXX RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
# /alternatename on ELF (port/alternatename.cmake): symbols the linker defines as others.
include("${BH_PORT}/alternatename.cmake")
# --wrap=main: the C runtime calls the game's `main` (biomain.cpp); the call goes to port/sdl/main.c's
# __wrap_main, which does what WinMain does (pcapi.cpp's is Windows-only) and calls the game's main as
# __real_main.
# --no-dependent-libraries: the source's #pragma comment(lib, "dsound.lib") and the like name
# Windows libraries (ELF keeps them in .deplibs, which lld would look for).
target_link_options(bionicle PRIVATE -Wl,--wrap=main -Wl,--no-dependent-libraries -Wl,--error-limit=0
                    ${BH_ALTERNATENAME_LINK_FLAGS}
                    "-Wl,-Map,${CMAKE_BINARY_DIR}/bionicle.map")
# SDL3, DXVK and FFmpeg by their own folders (run path), and everything they load at run time (the Vulkan
# loader and driver, X11) from the environment (port/deps/run.sh).
target_link_libraries(bionicle PRIVATE "${BH_SDL3_LIB}" "${BH_DXVK_D3D9_LIB}" ${BH_FFMPEG_LIBS} "${BH_VKD3D_SHADER_LIB}"
                      m pthread dl)
set_target_properties(bionicle PROPERTIES BUILD_RPATH
                      "${BH_SDL3_PREFIX}/lib;${BH_DXVK_PREFIX}/lib;${BH_FFMPEG_PREFIX}/lib;${BH_VKD3D_PREFIX}/lib")
