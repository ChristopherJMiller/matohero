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

# Both the decompiled source and the port layer.
set(BH_LINUX_LANG_FLAGS
  # The `__asm { }` blocks (22 files), __int64, __declspec.
  -fms-extensions
  # cl 7.1's semantics, as in the clang-cl build: no code deleted on signed overflow or a null
  # dereference, no type-based alias analysis, no thread-safe statics.
  -fwrapv -fno-delete-null-pointer-checks -fno-strict-aliasing -fno-threadsafe-statics
  # SSE2 scalar float, as the clang-cl build (both clang builds round alike; plain x87 keeps
  # 80-bit intermediates, unlike either Windows build).
  -march=pentium4 -mfpmath=sse
  # No PIC: the __asm blocks address globals absolutely (text relocations otherwise).
  -fno-pic
  # C89 as cl 7.1's C (gnu89: a non-static inline function is also an external definition, as
  # cl keeps one for other files). C++14 as the clang-cl build (its default): the source compiles
  # as both, and clang applies #pragma bss_seg only from C++11 (tools/pools.py's sections).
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

# The game's `main` (biomain.cpp) is called by WinMain (pcapi.cpp), which the port's entry point
# calls (port/sdl/main.c): the C runtime's reference to `main` goes to the port's __wrap_main
# (-Wl,--wrap=main, below), and WinMain's, renamed __real_main, to the game's.
set_property(SOURCE "${CMAKE_SOURCE_DIR}/src/nu2api/nuwin32/pcapi.cpp" APPEND PROPERTY
             COMPILE_DEFINITIONS "main=__real_main")

# The original's data blobs (build/gen/*.inc), included by the sources by a path relative to
# themselves (tools/blobs.py, shared with tools/build.py; written only when missing or stale).
execute_process(COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/blobs.py" RESULT_VARIABLE _bh_rc)
if(_bh_rc)
  message(FATAL_ERROR "tools/blobs.py failed")
endif()

# The pools' reserved rest and the feature block's fillers (tools/pools.py), as an ELF assembly
# file; port/linux.ld orders them after their heads.
set(BH_POOLS_ASM "${CMAKE_BINARY_DIR}/gen/pools.s")
add_custom_command(OUTPUT "${BH_POOLS_ASM}"
                   COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tools/pools.py" --elf "${BH_POOLS_ASM}"
                   DEPENDS "${CMAKE_SOURCE_DIR}/tools/pools.py"
                   COMMENT "Pools (tools/pools.py --elf)" VERBATIM)

# The port layer: Win32/DirectX/Bink/D3DX stand-ins (port/shim) and the entry point (port/sdl),
# compiled without the layout flags.
file(GLOB BH_PORT_SOURCES CONFIGURE_DEPENDS "${BH_PORT}/shim/*.c" "${BH_PORT}/sdl/*.c")
add_library(bh_port OBJECT ${BH_PORT_SOURCES})
target_include_directories(bh_port PRIVATE "${BH_PORT}/include")
target_compile_options(bh_port PRIVATE -O2 -g ${BH_LINUX_LANG_FLAGS} -Wall -Wno-unused-parameter)

# Port files that use the game's structs (port/shim/*.cpp): the game's flags and include path.
file(GLOB BH_PORT_GAME_SOURCES CONFIGURE_DEPENDS "${BH_PORT}/shim/*.cpp")
add_library(bh_port_game OBJECT ${BH_PORT_GAME_SOURCES})
target_include_directories(bh_port_game PRIVATE ${bh_game_INCLUDES} "${BH_PORT}/include")
target_compile_options(bh_port_game PRIVATE -O2 -g ${BH_LINUX_LANG_FLAGS} ${BH_GAME_FLAGS})

add_executable(bionicle ${BH_OBJECTS} $<TARGET_OBJECTS:bh_port> $<TARGET_OBJECTS:bh_port_game> "${BH_POOLS_ASM}")
set_target_properties(bionicle PROPERTIES LINKER_LANGUAGE CXX RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
# /alternatename on ELF (port/alternatename.cmake): symbols the linker defines as others.
include("${BH_PORT}/alternatename.cmake")
# --no-dependent-libraries: the source's #pragma comment(lib, "dsound.lib") and the like name
# Windows libraries (ELF keeps them in .deplibs, which lld would look for).
target_link_options(bionicle PRIVATE -no-pie -Wl,--wrap=main -Wl,--no-dependent-libraries -Wl,--error-limit=0
                    "-Wl,-T,${BH_PORT}/linux.ld" ${BH_ALTERNATENAME_LINK_FLAGS}
                    "-Wl,-Map,${CMAKE_BINARY_DIR}/bionicle.map")
set_property(TARGET bionicle APPEND PROPERTY LINK_DEPENDS "${BH_PORT}/linux.ld")
target_link_libraries(bionicle PRIVATE m pthread dl)
